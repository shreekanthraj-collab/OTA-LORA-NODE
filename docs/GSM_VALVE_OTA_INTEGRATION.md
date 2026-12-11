# GSM-VALVE wireless OTA programmer integration

Status: programmer integration in progress. No microSD hardware is fitted to this programmer.

## Hardware and frozen GPIO ownership

The programmer is an ESP32-S3 with 16 MB flash. The current hardware design uses:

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

Firmware images are embedded into the programmer firmware at build time. The existing LoRa image remains embedded as it is today. The GSM-VALVE image must be produced as a genuine ESP-IDF application binary from the GSM-VALVE ESP-IDF project and included as a separate build input. An Arduino `.ino` source file is not an OTA application binary and cannot be sent directly to the receiver.

Before embedding both images, verify their sizes and the programmer's actual partition table / app partition capacity. The ESP32-S3's 16 MB flash size alone does not establish how much space is available to the running programmer application.

## Existing LoRa-node path to preserve

The current firmware embeds `firmware/node/orbdrive_firmware.bin` and uses:

- SSID: `lora-node`
- Password: `node@1234`
- Node address: `192.168.4.1`
- HTTP endpoint: `POST /ota` on TCP port 80

The GSM target implementation must be additive. Do not remove or silently change this existing LoRa path.

## GSM-VALVE receiver contract

The receiver is implemented on GSM-VALVE branch `feat/gsm-valve-wifi-ota-receiver-20261211`, PR #28:

- SoftAP SSID: `GSM-VALVE-EOL`
- SoftAP address: `192.168.4.1`
- SoftAP WPA2 password: provisioned as `CONFIG_GSM_VALVE_OTA_AP_PASSWORD`
- OTA HTTP listener: TCP port `8081`
- Upload endpoint: `POST /api/ota`
- Status endpoint: `GET /api/ota/status`
- Reboot endpoint: `POST /api/ota/reboot`

The programmer must not assume the AP password or OTA token. They are provisioning secrets and must be supplied securely to both builds. The receiver refuses to start with placeholder credentials.

### Required upload headers

- `Content-Type: application/octet-stream`
- `X-OTA-Token: <provisioned 32-95 character token>`
- `X-Board-ID: GSM-VALVE-ESP32S3`
- `X-Firmware-Version: <exact esp_app_desc.version>`
- `X-Firmware-SHA256: <64-character hexadecimal SHA-256>`

The body is the raw ESP-IDF application image. It must be streamed in bounded chunks; do not load a large image into RAM.

After a successful `POST /api/ota` response (`ready_to_reboot`), the programmer must call `POST /api/ota/reboot` with `X-OTA-Token`. It must report success only after checking both HTTP status codes.

## Required programmer implementation

1. Add a target selection flow while preserving the current LoRa target behavior.
2. Keep the LoRa image embedded and add the GSM-VALVE ESP-IDF binary as a separate embedded build input.
3. Validate the selected GSM image, extract its exact embedded firmware version, and calculate SHA-256 before upload.
4. Connect to `GSM-VALVE-EOL` using provisioned credentials.
5. Stream the image to `http://192.168.4.1:8081/api/ota` with the required headers.
6. On accepted upload, call `/api/ota/reboot`; display transfer, validation, and reboot-request status separately.
7. Add host tests for target-profile selection, metadata formatting, hash formatting, and HTTP status handling.
8. Run ESP-IDF build/CI and perform physical-board upload, rejection, safety-interlock, reboot, and rollback tests.

## Security and acceptance notes

- SHA-256 detects transfer corruption; it does not prove firmware authenticity. Signed-image verification / Secure Boot remains a production requirement.
- Never store or print the OTA token in logs or display it on the OLED.
- Never bypass GSM-VALVE's motor, fault, or battery safety interlocks.
- Do not mark physical OTA or rollback as passed until tested on the actual boards.
