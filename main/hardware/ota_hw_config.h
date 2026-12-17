/**
 * @file ota_hw_config.h
 * @brief ORB DRIVE OTA module hardware and frozen interface configuration.
 */

#ifndef OTA_HW_CONFIG_H
#define OTA_HW_CONFIG_H

#ifdef __cplusplus
extern "C" {
#endif

#define OTA_MCU_ESP32S3
#define OTA_FLASH_SIZE_MB        16U

/* OLED: shared programmer wiring; panel geometry is board-specific. */
#define OTA_OLED_CONTROLLER_SSD1306
#define OTA_OLED_WIDTH           128U
#define OTA_OLED_HEIGHT          64U
#define OTA_GPIO_OLED_SDA        8
#define OTA_GPIO_OLED_SCL        9
#define OTA_OLED_I2C_ADDRESS     0x3CU
#define OTA_OLED_I2C_FREQUENCY   400000U

#define OTA_GPIO_BUZZER          21

/*
 * Shared LoRa/GSM programmer button pin convention.
 * SELECT: active-low with external pull-up.
 * UP/DOWN: active-high with external pull-downs.
 * GPIO0 is an ESP32-S3 strapping pin: do not hold SELECT during reset.
 */
#define OTA_GPIO_BTN_SELECT      0
#define OTA_GPIO_BTN_UP          3
#define OTA_GPIO_BTN_DOWN        2

#define OTA_GPIO_STATUS_LED      48

/* Hardware reset button is connected to ESP32-S3 EN; reset only. */

#define OTA_WIFI_AP_SSID         "lora-node"
#define OTA_WIFI_AP_PASSWORD     "node@1234"
#define OTA_WIFI_CHANNEL         1
#define OTA_WIFI_MAX_CLIENTS     1

#define OTA_NODE_IP              "192.168.4.1"
#define OTA_NODE_OTA_PATH        "/ota"

#ifdef __cplusplus
}
#endif

#endif /* OTA_HW_CONFIG_H */
