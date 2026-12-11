#include "gsm_ota_transport.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>

#include "esp_app_desc.h"
#include "esp_app_format.h"
#include "esp_http_client.h"
#include "esp_image_format.h"
#include "esp_log.h"
#include "mbedtls/sha256.h"

#include "sdkconfig.h"

static const char *TAG = "GSM_OTA_TX";
#define GSM_OTA_PORT              8081
#define GSM_OTA_CHUNK_SIZE        4096U
#define GSM_OTA_TIMEOUT_MS        20000
#define GSM_OTA_RESPONSE_MAX      512U

static bool image_metadata(
    const gsm_firmware_image_t *image,
    char *version,
    size_t version_capacity,
    char *sha_hex,
    size_t sha_capacity)
{
    if (image == NULL || image->data == NULL ||
        image->size < sizeof(esp_image_header_t) +
                      sizeof(esp_image_segment_header_t) +
                      sizeof(esp_app_desc_t) ||
        version == NULL || version_capacity == 0U ||
        sha_hex == NULL || sha_capacity < 65U) {
        return false;
    }

    const esp_image_header_t *header =
        (const esp_image_header_t *)image->data;
    if (header->magic != ESP_IMAGE_HEADER_MAGIC ||
        header->segment_count == 0U) {
        ESP_LOGE(TAG, "Invalid ESP image header");
        return false;
    }

    const esp_image_segment_header_t *first_segment =
        (const esp_image_segment_header_t *)(image->data +
                                             sizeof(esp_image_header_t));
    const size_t app_desc_offset =
        sizeof(esp_image_header_t) + sizeof(esp_image_segment_header_t);
    if (first_segment->data_len < sizeof(esp_app_desc_t) ||
        app_desc_offset > image->size ||
        sizeof(esp_app_desc_t) > image->size - app_desc_offset ||
        first_segment->data_len > image->size - app_desc_offset) {
        ESP_LOGE(TAG, "First image segment or app descriptor exceeds image bounds");
        return false;
    }

    const esp_app_desc_t *app_desc =
        (const esp_app_desc_t *)(image->data + app_desc_offset);

    if (memchr(app_desc->project_name, '\0', sizeof(app_desc->project_name)) == NULL ||
        memchr(app_desc->version, '\0', sizeof(app_desc->version)) == NULL ||
        app_desc->project_name[0] == '\0' ||
        app_desc->version[0] == '\0') {
        ESP_LOGE(TAG, "Missing or unterminated ESP-IDF application metadata");
        return false;
    }

    if (strcmp(app_desc->project_name, "gsm_valve") != 0) {
        ESP_LOGE(TAG, "Wrong firmware project name: %s",
                 app_desc->project_name);
        return false;
    }

#ifdef CONFIG_GSM_PROGRAMMER_EMBEDDED_FW_VERSION
    if (CONFIG_GSM_PROGRAMMER_EMBEDDED_FW_VERSION[0] != '\0' &&
        strcmp(app_desc->version,
               CONFIG_GSM_PROGRAMMER_EMBEDDED_FW_VERSION) != 0) {
        ESP_LOGE(TAG, "Firmware version does not match programmer configuration");
        return false;
    }
#endif

    snprintf(version, version_capacity, "%s", app_desc->version);

    uint8_t digest[32];
    if (mbedtls_sha256(image->data, image->size, digest, 0) != 0) {
        ESP_LOGE(TAG, "SHA-256 calculation failed");
        return false;
    }

    for (size_t i = 0; i < sizeof(digest); ++i) {
        snprintf(&sha_hex[i * 2U], 3U, "%02x", digest[i]);
    }
    sha_hex[64] = '\0';
    return true;
}

static bool http_request(
    const char *url,
    const char *method,
    const char *token,
    const uint8_t *body,
    size_t body_size,
    int *status_out,
    char *response,
    size_t response_capacity)
{
    esp_http_client_config_t config = {
        .url = url,
        .method = strcmp(method, "POST") == 0
                    ? HTTP_METHOD_POST : HTTP_METHOD_GET,
        .timeout_ms = GSM_OTA_TIMEOUT_MS,
        .buffer_size = 1024,
        .buffer_size_tx = 1024
    };

    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (client == NULL) {
        return false;
    }

    esp_err_t err = esp_http_client_set_header(
        client, "X-OTA-Token", token);
    if (err != ESP_OK) {
        esp_http_client_cleanup(client);
        return false;
    }

    int64_t response_length = 0;
    if (body != NULL && body_size > 0U) {
        if (esp_http_client_set_header(
                client, "Content-Type", "application/octet-stream") != ESP_OK ||
            esp_http_client_open(client, (int)body_size) != ESP_OK) {
            esp_http_client_cleanup(client);
            return false;
        }

        size_t sent = 0U;
        while (sent < body_size) {
            size_t remaining = body_size - sent;
            size_t chunk = remaining > GSM_OTA_CHUNK_SIZE
                               ? GSM_OTA_CHUNK_SIZE : remaining;
            int written = esp_http_client_write(
                client, (const char *)(body + sent), (int)chunk);
            if (written <= 0) {
                esp_http_client_close(client);
                esp_http_client_cleanup(client);
                return false;
            }
            sent += (size_t)written;
        }
    } else if (esp_http_client_open(client, 0) != ESP_OK) {
        esp_http_client_cleanup(client);
        return false;
    }

    response_length = esp_http_client_fetch_headers(client);
    if (response_length < 0) {
        esp_http_client_close(client);
        esp_http_client_cleanup(client);
        return false;
    }

    int status = esp_http_client_get_status_code(client);
    if (status_out != NULL) {
        *status_out = status;
    }

    if (response != NULL && response_capacity > 0U) {
        int n = esp_http_client_read(
            client, response, (int)(response_capacity - 1U));
        if (n < 0) {
            n = 0;
        }
        response[n] = '\0';
    }

    esp_http_client_close(client);
    esp_http_client_cleanup(client);
    return true;
}

bool gsm_ota_transport_upload(const gsm_firmware_image_t *image)
{
#if !defined(CONFIG_GSM_PROGRAMMER_AP_PASSWORD) || \
    !defined(CONFIG_GSM_PROGRAMMER_OTA_TOKEN)
    ESP_LOGE(TAG, "GSM OTA credentials are not configured");
    return false;
#else
    const char *password = CONFIG_GSM_PROGRAMMER_AP_PASSWORD;
    const char *token = CONFIG_GSM_PROGRAMMER_OTA_TOKEN;

    if (image == NULL || image->data == NULL || image->size == 0U ||
        image->size > (size_t)INT_MAX) {
        ESP_LOGE(TAG, "Embedded image is empty or exceeds HTTP client length limit");
        return false;
    }

    if (password[0] == '\0' || token[0] == '\0' ||
        strlen(password) < 8U || strlen(token) < 32U ||
        strlen(token) > 95U) {
        ESP_LOGE(TAG, "GSM OTA credentials are missing or invalid");
        return false;
    }

    char version[33] = {0};
    char sha_hex[65] = {0};
    if (!image_metadata(image, version, sizeof(version),
                        sha_hex, sizeof(sha_hex))) {
        return false;
    }

    char url[96];
    snprintf(url, sizeof(url),
             "http://192.168.4.1:%d/api/ota", GSM_OTA_PORT);

    esp_http_client_config_t config = {
        .url = url,
        .method = HTTP_METHOD_POST,
        .timeout_ms = GSM_OTA_TIMEOUT_MS,
        .buffer_size = 1024,
        .buffer_size_tx = 1024
    };
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (client == NULL) {
        return false;
    }

    bool headers_ok =
        esp_http_client_set_header(client, "Content-Type",
                                   "application/octet-stream") == ESP_OK &&
        esp_http_client_set_header(client, "X-OTA-Token", token) == ESP_OK &&
        esp_http_client_set_header(client, "X-Board-ID",
                                   CONFIG_GSM_PROGRAMMER_EXPECTED_BOARD_ID) == ESP_OK &&
        esp_http_client_set_header(client, "X-Firmware-Version", version) == ESP_OK &&
        esp_http_client_set_header(client, "X-Firmware-SHA256", sha_hex) == ESP_OK;

    if (!headers_ok ||
        esp_http_client_open(client, (int)image->size) != ESP_OK) {
        esp_http_client_cleanup(client);
        return false;
    }

    size_t sent = 0U;
    while (sent < image->size) {
        size_t remaining = image->size - sent;
        size_t chunk = remaining > GSM_OTA_CHUNK_SIZE
                           ? GSM_OTA_CHUNK_SIZE : remaining;
        int written = esp_http_client_write(
            client, (const char *)(image->data + sent), (int)chunk);
        if (written <= 0) {
            esp_http_client_close(client);
            esp_http_client_cleanup(client);
            return false;
        }
        sent += (size_t)written;
    }

    int64_t response_length = esp_http_client_fetch_headers(client);
    int upload_status = esp_http_client_get_status_code(client);
    char response[GSM_OTA_RESPONSE_MAX] = {0};
    int response_len = esp_http_client_read(
        client, response, sizeof(response) - 1U);
    if (response_len > 0) {
        response[response_len] = '\0';
    }
    esp_http_client_close(client);
    esp_http_client_cleanup(client);

    if (response_length < 0 || upload_status < 200 || upload_status >= 300 ||
        strstr(response, "ready_to_reboot") == NULL) {
        ESP_LOGE(TAG, "Receiver did not accept image (HTTP %d)",
                 upload_status);
        return false;
    }

    char reboot_url[112];
    snprintf(reboot_url, sizeof(reboot_url),
             "http://192.168.4.1:%d/api/ota/reboot", GSM_OTA_PORT);
    int reboot_status = 0;
    char reboot_response[128] = {0};
    if (!http_request(reboot_url, "POST", token, NULL, 0U,
                      &reboot_status, reboot_response,
                      sizeof(reboot_response)) ||
        reboot_status < 200 || reboot_status >= 300) {
        ESP_LOGE(TAG, "Receiver reboot request failed (HTTP %d)",
                 reboot_status);
        return false;
    }

    ESP_LOGI(TAG, "GSM-VALVE accepted image; reboot requested");
    return true;
#endif
}
