# GSM Programmer Board Profile

Status: baseline under validation
Last updated: 2026-12-18

## Board
- MCU: ESP32-S3-WROOM-1 / ESP32-S3 DevKit
- Flash: 16 MB
- PSRAM: 8 MB detected in the recorded boot session
- USB serial: COM5 on the Windows test PC; Python miniterm at 115200 baud
- Programmer project: `gsm_programmer/`
- Repository baseline: `OTA-LORA-NODE`
- Firmware branch: `feat/gsm-esp32-s3-ota-programmer-20261211`
- Firmware commit: `fd8c0564387784d5ac6e1393590b6dd2a94f7654`

## Recorded wiring configuration
| Function | GPIO / connection | Electrical convention |
|---|---|---|
| SELECT | GPIO0 | Active-low, press to GND, external 4.7 kΩ pull-up to 3.3 V |
| UP | GPIO1 | Active-high, press to 3.3 V, external 4.7 kΩ pull-down |
| DOWN | GPIO2 | Active-high, press to 3.3 V, external 4.7 kΩ pull-down |
| OLED SDA | GPIO8 | I2C |
| OLED SCL | GPIO9 | I2C |
| OLED supply | 3.3 V and GND | 128x32, expected address 0x3C |
| Buzzer | GPIO21 | Electrical polarity/driver not verified |
| Status LED | GPIO48 | Active level/driver not verified |
| Reset | EN | Reset only; never a flash trigger |

The pin assignments and external resistor arrangement are the recorded wiring baseline; button electrical operation is not yet validated by press/release logs. GPIO0 is a strapping pin. Do not hold SELECT while resetting or powering up. Firmware should not enable internal pulls on the three button inputs. Debounce target is 40 ms.

## Observed baseline
- Firmware commit `fd8c056...` was flashed to the board.
- Bootloader, partition table, initial OTA data and programmer application were written; esptool reported hash verification for all four components.
- ESP32-S3 booted and UART0 console appeared at 115200 baud.
- Idle GPIO readings observed: SELECT=1, UP=0, DOWN=0. These readings confirm idle levels only.
- OLED initialization failed at command index 0 with ESP_FAIL.
- Physical button press transitions have not yet been captured in the recorded test.
- No GSM-VALVE receiver OTA has been performed.

## Change control
Any wiring or board revision change must create a new board profile revision and a new test run. Never silently overwrite this baseline.
