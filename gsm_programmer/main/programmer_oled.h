#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

esp_err_t programmer_oled_init(void);
void programmer_oled_clear(void);
void programmer_oled_text(uint8_t x, uint8_t page, const char *text);
void programmer_oled_flush(void);
