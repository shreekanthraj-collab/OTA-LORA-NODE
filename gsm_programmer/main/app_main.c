#include "esp_log.h"

#include "gsm_ota_transport.h"

static const char *TAG = "GSM_PROGRAMMER";

/*
 * This separate project deliberately does not initialize or alter the
 * existing LoRa programmer. Wi-Fi association and the physical start
 * trigger are integrated in the next step after the GSM test-rig controls
 * are confirmed. No automatic upload is initiated merely by powering up.
 */
void app_main(void)
{
    ESP_LOGI(TAG, "ORB DRIVE GSM OTA programmer firmware");
    ESP_LOGI(TAG, "Separate GSM application; LoRa programmer is unchanged");
    ESP_LOGW(TAG, "Upload is not auto-started; start-control integration pending");
}
