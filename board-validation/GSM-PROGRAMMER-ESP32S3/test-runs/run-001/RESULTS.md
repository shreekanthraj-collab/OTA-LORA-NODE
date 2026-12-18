# Test Run 001 — Initial Recorded Baseline

- Date: 2026-12-18 (record assembled from the captured 2026-12-17 hardware session; individual measurement dates need confirmation)
- Board: ESP32-S3 programmer, 16 MB flash
- Firmware commit: `fd8c0564387784d5ac6e1393590b6dd2a94f7654`
- Build package: `gsm-programmer-flash-package-fd8c0564387784d5ac6e1393590b6dd2a94f7654`
- Application SHA-256: `347392B1A371459AE68920741A4F7552AC793649326B88BE3AB5B4DBD9873FBA`
- Serial port: COM5; 115200 baud, 8-N-1
- Actuator/motor power: disconnected for programmer UI validation

## Results
| Test | Result | Evidence |
|---|---|---|
| Flash four programmer components | PASS | esptool reported hash verification for bootloader, partition table, OTA data and app |
| ESP32-S3 boot | PASS | Boot log reached app_main and programmer banner |
| UART console | PASS | Python miniterm connected at COM5/115200 and prompt/logs received |
| GPIO initialization | PASS | Firmware logs SELECT GPIO0 active-low, UP GPIO1 and DOWN GPIO2 active-high |
| Idle GPIO readings | PASS (idle only) | SELECT=1, UP=0, DOWN=0 observed repeatedly |
| OLED initialization | FAIL | `SSD1306 init failed at command 0: ESP_FAIL` |
| Physical button press/release | NOT TESTED | No press/release transition evidence captured |
| Five-item menu | NOT TESTED | Current source patch contains four entries |
| Wi-Fi connection to gsm-node | NOT TESTED | No receiver association evidence |
| Physical receiver OTA | NOT TESTED | No OTA upload performed |
| Full recovery | NOT TESTED | No recovery write performed |

## Evidence to retain
Attach the original esptool console output, serial boot log and wiring photographs to this run folder when available. Do not replace this record; create run-002 for the next execution.

This is a baseline record compiled from previously captured logs and actions. It is not a fresh test performed on 2026-12-18.
