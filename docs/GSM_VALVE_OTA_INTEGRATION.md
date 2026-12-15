# GSM-VALVE wireless OTA programmer integration

Status: GSM-specific programmer integration in progress. The LoRa programmer is a separate, dedicated module. No microSD hardware is fitted to either design unless separately confirmed.

## System arrangement

There are two separate OTA programmer modules:

1. **LoRa OTA programmer** — dedicated to LoRa nodes. Keep its existing firmware, hardware and upload behavior unchanged.
2. **GSM OTA programmer** — dedicated to GSM-VALVE. Develop and build this as a separate programmer firmware/module; it does not need a LoRa/GSM target-selection menu.

Do not combine the two target workflows into one runtime selector. Keep the implementations isolated so a GSM change cannot break the deployed LoRa programmer.

## GSM programmer hardware and frozen GPIO ownership

The GSM programmer is based on ESP32-S3 with 16 MB flash. The documented design uses:

| Function | GPIO |
|---|---:|
| OLED SDA | 8 |
| OLED SCL | 9 |
| Buzzer | 21 |
| SELECT button | 0 |
| UP button | 1 |
| DOWN button | 2 |
| Status LED | 48 |
| Hardware reset | ESP32-S3 EN |

These assignments must remain unchanged. The reset button is connected to EN and is not a software-controlled GPIO.

The current test rig may have only the buzzer and hardware reset physically connected. Do not assume that the OLED, navigation buttons, or LED are fitted until verified on the bench.

## Firmware storage model — no microSD

There is no microSD module in this design. Do not add SD, SD_MMC, SPI-SD, card-detection, mount, or file-browser code, and do not reserve GPIOs for an SD interface.

The GSM firmware image is embedded into the GSM programmer firmware at build time as a separate input. The LoRa programmer keeps its existing embedded LoRa image and build independently. The GSM-VALVE image must be a genuine ESP-IDF application binary produced by the GSM-VALVE ESP-IDF project. An Arduino `.ino` source file is not an OTA application binary and cannot be sent directly to the receiver.

For the GSM programmer, verify the embedded image size and actual partition table / app partition capacity. The ESP32-S3's 16 MB flash size alone does not establish how much space is available to the running programmer application.

## GSM-VALVE receiver contract — verified against GSM-VALVE PR #28

The receiver is implemented on GSM-VALVE branch `feat/gsm-valve-wifi-ota-receiver-20261211`, PR #28. The current source configures:

- SoftAP SSID: `gsm-node`
- SoftAP address: `192.168.4.1`
- SoftAP WPA2 password: provisioned as `CONFIG_GSM_VALVE_OTA_AP_PASSWORD`
- HTTP server: TCP port `80`
- Upload endpoint: `POST /ota`
- Status endpoint: `GET /api/ota/status`
- Reboot endpoint: `POST /api/ota/reboot`
- Receiver board ID: `GSM-VALVE-ESP32S3`

The programmer uses the matching SSID and endpoint. The AP password and OTA token are separate provisioning secrets. Provision the same protected values on both boards; never commit them to Git or print them in logs.

### Required upload headers

- `Content-Type: application/octet-stream`
- `X-OTA-Token: <provisioned 32-95 character token>`
- `X-Board-ID: GSM-VALVE-ESP32S3`
- `X-Firmware-Version: <exact esp_app_desc.version>`
- `X-Firmware-SHA256: <64-character hexadecimal SHA-256>`

The body is the raw ESP-IDF application image. It is streamed in bounded chunks; do not load the complete image into RAM.

After a successful upload response containing `ready_to_reboot`, the programmer calls `POST /api/ota/reboot` with `X-OTA-Token`. The programmer checks for successful HTTP status codes on both requests.

The receiver closes admission to new uploads after its independent 120-second upload window. Its SoftAP and EOL HTTP server remain running after that deadline. An upload already in progress is allowed to finish. This window behavior is implemented in GSM-VALVE PR #28; physical timing and transfer behavior still require bench validation.

## Current programmer implementation

1. Keep this as a GSM-specific programmer firmware/module; do not add a runtime LoRa/GSM target selector.
2. Embed the genuine GSM-VALVE ESP-IDF application binary at `gsm_programmer/firmware/gsm_valve.bin`.
3. Validate the ESP image header and application descriptor, require project name `gsm_valve`, extract its firmware version, and calculate SHA-256 before upload.
4. Connect to `gsm-node` using the separately provisioned AP password.
5. Require the operator to type `FLASH` and then `YES` on the USB serial console before attempting the upload.
6. Stream the image to `http://192.168.4.1/ota` with the required headers.
7. After receiver acceptance, call `http://192.168.4.1/api/ota/reboot` with the OTA token.
8. Keep this GSM project and workflow separate from the root LoRa programmer project.

## Build and validation boundary

The GSM programmer PR's CI run #17 passed its ESP-IDF 5.3.1 build. That run did not contain `firmware/gsm_valve.bin`; it proves only that the safe no-image programmer build compiles. It does not prove the image-embedded build or a physical OTA transfer.

Before hardware use:

- Supply a genuine GSM-VALVE `.bin` and rebuild with it embedded.
- Confirm image size against the programmer's actual app partition and partition table.
- Confirm the physical USB console path and standard-input configuration.
- Verify matching AP password and OTA token through protected local provisioning.
- Bench-test accepted upload, wrong-token rejection, wrong-board rejection, corrupt-hash rejection, active-upload deadline behavior, actuator/battery safety interlocks, reboot, and rollback.
- Do not mark physical OTA or rollback as passed until tested on the actual boards.

## Security

- SHA-256 detects transfer corruption; it does not prove firmware authenticity. Signed-image verification / Secure Boot remains a production requirement.
- Never store or print the OTA token in logs or display it on the OLED.
- Never bypass GSM-VALVE's motor, fault, or battery safety interlocks.
- The maintenance AP uses local HTTP on the WPA2-protected AP. Do not expose it to an untrusted network.
