#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    const uint8_t *data;
    size_t size;
} gsm_firmware_image_t;

/**
 * Uploads the embedded GSM-VALVE ESP-IDF image to the authenticated
 * GSM-VALVE receiver and requests reboot only after receiver acceptance.
 * Credentials are supplied through menuconfig and are never logged.
 */
bool gsm_ota_transport_upload(const gsm_firmware_image_t *image);
