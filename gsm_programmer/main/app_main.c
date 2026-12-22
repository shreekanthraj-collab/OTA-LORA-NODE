#include <stdio.h>
#include <string.h>

#include "esp_event.h"
#include "driver/uart_vfs.h"
#include "driver/uart.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_app_desc.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "nvs_flash.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/queue.h"

#include "sdkconfig.h"
#include "gsm_ota_transport.h"
#include "programmer_oled.h"

static const char *TAG = "GSM_PROGRAMMER";
typedef enum {
    BUTTON_EVENT_UP,
    BUTTON_EVENT_DOWN,
    BUTTON_EVENT_SELECT
} button_event_t;

static QueueHandle_t s_button_events;
static EventGroupHandle_t s_wifi_events;
#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAILED_BIT    BIT1
#define WIFI_MAX_RETRIES  15

#ifdef GSM_PROGRAMMER_HAS_IMAGE
extern const uint8_t gsm_valve_bin_start[] asm("_binary_gsm_valve_bin_start");
extern const uint8_t gsm_valve_bin_end[]   asm("_binary_gsm_valve_bin_end");
#endif

static void wifi_event_handler(void *arg, esp_event_base_t event_base,
                               int32_t event_id, void *event_data)
{
    static unsigned retries;
    (void)arg;
    (void)event_data;

    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        if (retries++ < WIFI_MAX_RETRIES) {
            ESP_LOGW(TAG, "GSM-VALVE AP disconnected; retry %u/%u",
                     retries, WIFI_MAX_RETRIES);
            esp_wifi_connect();
        } else {
            xEventGroupSetBits(s_wifi_events, WIFI_FAILED_BIT);
        }
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        retries = 0;
        xEventGroupSetBits(s_wifi_events, WIFI_CONNECTED_BIT);
    }
}

static bool connect_to_gsm_valve_ap(void)
{
#if !defined(CONFIG_GSM_PROGRAMMER_AP_PASSWORD)
    ESP_LOGE(TAG, "GSM-VALVE AP password is not configured");
    return false;
#else
    if (CONFIG_GSM_PROGRAMMER_AP_PASSWORD[0] == '\0' ||
        strlen(CONFIG_GSM_PROGRAMMER_AP_PASSWORD) < 8U) {
        ESP_LOGE(TAG, "Configure the GSM-VALVE AP password in menuconfig");
        return false;
    }

    s_wifi_events = xEventGroupCreate();
    if (s_wifi_events == NULL) {
        return false;
    }

    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "NVS init failed: %s", esp_err_to_name(err));
        return false;
    }

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t init_config = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init_config));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID,
                                                wifi_event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP,
                                                wifi_event_handler, NULL));

    wifi_config_t wifi_config = {0};
    snprintf((char *)wifi_config.sta.ssid, sizeof(wifi_config.sta.ssid), "%s",
             CONFIG_GSM_PROGRAMMER_AP_SSID);
    snprintf((char *)wifi_config.sta.password, sizeof(wifi_config.sta.password), "%s",
             CONFIG_GSM_PROGRAMMER_AP_PASSWORD);
    wifi_config.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
    wifi_config.sta.pmf_cfg.capable = true;
    wifi_config.sta.pmf_cfg.required = false;

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "Connecting to configured GSM-VALVE service AP");
    EventBits_t bits = xEventGroupWaitBits(
        s_wifi_events, WIFI_CONNECTED_BIT | WIFI_FAILED_BIT,
        pdFALSE, pdFALSE, pdMS_TO_TICKS(30000));

    if ((bits & WIFI_CONNECTED_BIT) == 0) {
        ESP_LOGE(TAG, "Could not connect to GSM-VALVE AP");
        esp_wifi_stop();
        return false;
    }
    ESP_LOGI(TAG, "Connected to GSM-VALVE AP");
    return true;
#endif
}


#define BTN_SELECT_GPIO GPIO_NUM_0
#define BTN_UP_GPIO     GPIO_NUM_1
#define BTN_DOWN_GPIO   GPIO_NUM_2
#define BUTTON_DEBOUNCE_MS 40

typedef struct {
    gpio_num_t pin;
    bool active_low;
    bool stable_pressed;
    bool candidate_pressed;
    TickType_t candidate_since;
    const char *name;
} operator_button_t;

static operator_button_t s_buttons[] = {
    { BTN_SELECT_GPIO, true,  false, false, 0, "SELECT" },
    { BTN_UP_GPIO,     false, false, false, 0, "UP" },
    { BTN_DOWN_GPIO,   false, false, false, 0, "DOWN" }
};

static void operator_button_task(void *arg)
{
    (void)arg;
    for (;;) {
        TickType_t now = xTaskGetTickCount();
        for (size_t i = 0; i < sizeof(s_buttons) / sizeof(s_buttons[0]); ++i) {
            operator_button_t *button = &s_buttons[i];
            int level = gpio_get_level(button->pin);
            bool pressed = button->active_low ? (level == 0) : (level != 0);
            if (pressed != button->candidate_pressed) {
                button->candidate_pressed = pressed;
                button->candidate_since = now;
            } else if (pressed != button->stable_pressed &&
                       (now - button->candidate_since) >=
                           pdMS_TO_TICKS(BUTTON_DEBOUNCE_MS)) {
                button->stable_pressed = pressed;
                ESP_LOGI(TAG, "Physical button %s: %s",
                         button->name, pressed ? "PRESSED" : "RELEASED");
                if (pressed && s_button_events != NULL) {
                    button_event_t event;
                    bool send_event = true;
                    if (strcmp(button->name, "UP") == 0) {
                        event = BUTTON_EVENT_UP;
                    } else if (strcmp(button->name, "DOWN") == 0) {
                        event = BUTTON_EVENT_DOWN;
                    } else if (strcmp(button->name, "SELECT") == 0) {
                        event = BUTTON_EVENT_SELECT;
                    } else {
                        send_event = false;
                    }
                    if (send_event &&
                        xQueueSend(s_button_events, &event, 0) != pdTRUE) {
                        ESP_LOGW(TAG, "Button event queue full; discarded %s",
                                 button->name);
                    }
                }
            }
        }
        static unsigned diagnostic_ticks;
        if (++diagnostic_ticks >= 100U) {
            diagnostic_ticks = 0U;
            ESP_LOGI(TAG,
                     "Button monitor alive: SELECT(GPIO0)=%d UP(GPIO1)=%d DOWN(GPIO2)=%d; task stack high-water=%u words",
                     gpio_get_level(BTN_SELECT_GPIO),
                     gpio_get_level(BTN_UP_GPIO),
                     gpio_get_level(BTN_DOWN_GPIO),
                     (unsigned)uxTaskGetStackHighWaterMark(NULL));
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

static bool init_operator_buttons(void)
{
    const uint64_t mask = (1ULL << BTN_SELECT_GPIO) |
                          (1ULL << BTN_UP_GPIO) |
                          (1ULL << BTN_DOWN_GPIO);
    gpio_config_t config = {
        .pin_bit_mask = mask,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    esp_err_t err = gpio_config(&config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Button GPIO configuration failed: %s", esp_err_to_name(err));
        return false;
    }
    /*
     * The button scanner publishes debounced press events. The OLED task is
     * the sole owner of menu state and consumes this queue.
     */
    s_button_events = xQueueCreate(8, sizeof(button_event_t));
    if (s_button_events == NULL) {
        ESP_LOGE(TAG, "Could not create operator button event queue");
        return false;
    }

    /*
     * ESP_LOGI formatting and UART console output need more stack than the
     * original 2 KiB allocation. Keep this task independent of the blocking
     * operator-console fgets() in app_main().
     */
    if (xTaskCreate(operator_button_task, "operator_buttons", 4096,
                    NULL, 5, NULL) != pdPASS) {
        ESP_LOGE(TAG, "Could not create operator button task");
        return false;
    }
    ESP_LOGI(TAG, "Buttons initialized: SELECT GPIO0 active-low; UP GPIO1 and DOWN GPIO2 active-high; external resistors; debounce %u ms",
             BUTTON_DEBOUNCE_MS);
    return true;
}


typedef enum {
    OLED_VIEW_MENU,
    OLED_VIEW_UPDATE,
    OLED_VIEW_CONNECTION,
    OLED_VIEW_FW_INFO,
    OLED_VIEW_DIAGNOSTICS
} oled_view_t;

static const char *s_menu_items[] = {
    "GSM UPDATE", "CONNECTION", "FW INFO", "DIAGNOSTICS"
};

static void render_operator_oled(unsigned menu_index, oled_view_t view)
{
    char line[22];
    programmer_oled_clear();

    if (view == OLED_VIEW_MENU) {
        programmer_oled_text(0, 0, "ORB DRIVE GSM OTA");
        snprintf(line, sizeof(line), "> %s", s_menu_items[menu_index]);
        programmer_oled_text(0, 1, line);
        programmer_oled_text(0, 2, "STATUS: READY");
        programmer_oled_text(0, 3, "UP DOWN SELECT");
    } else {
        switch (view) {
        case OLED_VIEW_UPDATE:
            programmer_oled_text(0, 0, "GSM UPDATE");
            programmer_oled_text(0, 1, "UART: TYPE FLASH");
            programmer_oled_text(0, 2, "THEN CONFIRM YES");
            programmer_oled_text(0, 3, "SELECT: BACK");
            break;
        case OLED_VIEW_CONNECTION:
            programmer_oled_text(0, 0, "CONNECTION");
            programmer_oled_text(0, 1, "TARGET AP 192.168.4.1");
            programmer_oled_text(0, 2, "CONNECTS ON UPDATE");
            programmer_oled_text(0, 3, "SELECT: BACK");
            break;
        case OLED_VIEW_FW_INFO: {
            const esp_app_desc_t *app = esp_app_get_description();
            programmer_oled_text(0, 0, "FIRMWARE INFO");
            snprintf(line, sizeof(line), "PROGRAMMER %.10s", app->version);
            programmer_oled_text(0, 1, line);
#ifdef GSM_PROGRAMMER_HAS_IMAGE
            programmer_oled_text(0, 2, "TARGET IMAGE: READY");
#else
            programmer_oled_text(0, 2, "TARGET IMAGE: MISSING");
#endif
            programmer_oled_text(0, 3, "SELECT: BACK");
            break;
        }
        case OLED_VIEW_DIAGNOSTICS:
            programmer_oled_text(0, 0, "DIAGNOSTICS");
            snprintf(line, sizeof(line), "SEL:%d UP:%d DN:%d",
                     gpio_get_level(BTN_SELECT_GPIO),
                     gpio_get_level(BTN_UP_GPIO),
                     gpio_get_level(BTN_DOWN_GPIO));
            programmer_oled_text(0, 1, line);
#ifdef GSM_PROGRAMMER_HAS_IMAGE
            programmer_oled_text(0, 2, "IMAGE: EMBEDDED");
#else
            programmer_oled_text(0, 2, "IMAGE: NOT FOUND");
#endif
            programmer_oled_text(0, 3, "SELECT: BACK");
            break;
        default:
            break;
        }
    }
    programmer_oled_flush();
}

static void operator_oled_task(void *arg)
{
    (void)arg;
    unsigned menu_index = 0U;
    oled_view_t view = OLED_VIEW_MENU;

    /* Draw the home screen immediately; do not wait for the first button. */
    render_operator_oled(menu_index, view);

    for (;;) {
        button_event_t event;
        if (xQueueReceive(s_button_events, &event, pdMS_TO_TICKS(250)) != pdTRUE) {
            continue;
        }

        if (view != OLED_VIEW_MENU) {
            if (event == BUTTON_EVENT_SELECT) {
                view = OLED_VIEW_MENU;
                ESP_LOGI(TAG, "OLED: returned to main menu");
            }
            render_operator_oled(menu_index, view);
            continue;
        }

        switch (event) {
        case BUTTON_EVENT_UP:
            menu_index = (menu_index + 3U) % 4U;
            ESP_LOGI(TAG, "Menu UP: index=%u item=%s",
                     menu_index, s_menu_items[menu_index]);
            break;
        case BUTTON_EVENT_DOWN:
            menu_index = (menu_index + 1U) % 4U;
            ESP_LOGI(TAG, "Menu DOWN: index=%u item=%s",
                     menu_index, s_menu_items[menu_index]);
            break;
        case BUTTON_EVENT_SELECT:
            view = (oled_view_t)(OLED_VIEW_UPDATE + menu_index);
            ESP_LOGI(TAG, "Menu SELECT: opening %s", s_menu_items[menu_index]);
            break;
        default:
            break;
        }
        render_operator_oled(menu_index, view);
    }
}

static bool init_operator_oled(void)
{
    esp_err_t err = programmer_oled_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "OLED initialization failed: %s", esp_err_to_name(err));
        return false;
    }
    if (xTaskCreate(operator_oled_task, "operator_oled", 3072,
                    NULL, 4, NULL) != pdPASS) {
        ESP_LOGE(TAG, "Could not create OLED task");
        return false;
    }
    ESP_LOGI(TAG, "OLED menu ready: queued UP/DOWN navigation and SELECT action");
    return true;
}

static bool init_operator_console(void)
{
    esp_err_t err = uart_driver_install(UART_NUM_0, 256, 0, 0, NULL, 0);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAG, "UART0 console driver install failed: %s", esp_err_to_name(err));
        return false;
    }
    uart_vfs_dev_use_driver(UART_NUM_0);
    ESP_LOGI(TAG, "Operator console ready on UART0 at 115200 baud (CH340)");
    return true;
}

/*
 * Read directly from the UART driver instead of stdio fgets(). On ESP-IDF,
 * stdin may be configured as a non-blocking console VFS, which can make
 * fgets() return before a complete operator command has arrived.
 */
static bool read_operator_line(const char *prompt, char *buffer, size_t capacity)
{
    size_t length = 0U;

    if (buffer == NULL || capacity < 2U) {
        return false;
    }
    memset(buffer, 0, capacity);
    uart_write_bytes(UART_NUM_0, prompt, strlen(prompt));

    for (;;) {
        uint8_t ch;
        int received = uart_read_bytes(UART_NUM_0, &ch, 1U,
                                       pdMS_TO_TICKS(30000));
        if (received < 0) {
            ESP_LOGE(TAG, "UART0 read failed");
            return false;
        }
        if (received == 0) {
            uart_write_bytes(UART_NUM_0, "\r\n", 2U);
            ESP_LOGW(TAG, "Operator input timed out; no firmware was sent");
            return false;
        }

        if (ch == '\r' || ch == '\n') {
            if (length == 0U) {
                /* Ignore the LF half of a CRLF pair and empty lines. */
                continue;
            }
            uart_write_bytes(UART_NUM_0, "\r\n", 2U);
            buffer[length] = '\0';
            return true;
        }

        if (ch == 0x08U || ch == 0x7FU) {
            if (length > 0U) {
                --length;
                buffer[length] = '\0';
                uart_write_bytes(UART_NUM_0, "\b \b", 3U);
            }
            continue;
        }

        if (ch < 0x20U || ch > 0x7EU) {
            continue;
        }
        if (length >= capacity - 1U) {
            uart_write_bytes(UART_NUM_0, "\r\n", 2U);
            ESP_LOGW(TAG, "Operator command too long; rejected");
            return false;
        }

        buffer[length++] = (char)ch;
        uart_write_bytes(UART_NUM_0, (const char *)&ch, 1U);
    }
}

static bool read_operator_confirmation(void)
{
    char command[24];

    if (!read_operator_line(
            "\r\nType FLASH to prepare the GSM-VALVE update: ",
            command, sizeof(command))) {
        return false;
    }
    if (strcmp(command, "FLASH") != 0) {
        ESP_LOGW(TAG, "FLASH command not matched; cancelled with no firmware sent");
        return false;
    }

    if (!read_operator_line(
            "Confirm target update by typing YES: ",
            command, sizeof(command))) {
        return false;
    }
    if (strcmp(command, "YES") != 0) {
        ESP_LOGW(TAG, "YES confirmation not matched; cancelled with no firmware sent");
        return false;
    }
    return true;
}

void app_main(void)
{
    ESP_LOGI(TAG, "ORB DRIVE dedicated GSM-VALVE OTA programmer");
    ESP_LOGI(TAG, "LoRa programmer application is separate and unchanged");
    ESP_LOGI(TAG, "Hardware EN reset is reset-only; it never starts flashing");

    if (!init_operator_buttons()) {
        ESP_LOGE(TAG, "Operator buttons unavailable; stopping safely");
        return;
    }

    if (!init_operator_oled()) {
        ESP_LOGW(TAG, "OLED unavailable; continuing with serial console and buttons");
    }

    if (!init_operator_console()) {
        ESP_LOGE(TAG, "Operator console unavailable; stopping safely");
        return;
    }

#ifndef GSM_PROGRAMMER_HAS_IMAGE
    ESP_LOGE(TAG, "No embedded GSM image. Add firmware/gsm_valve.bin and rebuild.");
    return;
#else
    if (!read_operator_confirmation()) {
        return;
    }

    const size_t image_size = (size_t)(gsm_valve_bin_end - gsm_valve_bin_start);
    if (image_size == 0U) {
        ESP_LOGE(TAG, "Embedded GSM image is empty");
        return;
    }

    if (!connect_to_gsm_valve_ap()) {
        return;
    }

    const gsm_firmware_image_t image = {
        .data = gsm_valve_bin_start,
        .size = image_size
    };

    ESP_LOGI(TAG, "Starting explicitly confirmed GSM-VALVE OTA (%u bytes)",
             (unsigned)image_size);
    if (!gsm_ota_transport_upload(&image)) {
        ESP_LOGE(TAG, "GSM-VALVE OTA failed; inspect receiver and credentials");
        return;
    }
    ESP_LOGI(TAG, "Receiver accepted update and reboot was requested");
#endif
}
