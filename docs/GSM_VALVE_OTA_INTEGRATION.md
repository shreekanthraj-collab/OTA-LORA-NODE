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

## GSM-VALVE receiver contract

The receiver is implemented on GSM-VALVE branch `feat/gsm-valve-wifi-ota-receiver-20261211`, PR #28:

- SoftAP SSID: `GSM-VALVE-EOL`
- SoftAP address: `192.168.4.1`
- SoftAP WPA2 password: provisioned as `CONFIG_GSM_VALVE_OTA_AP_PASSWORD`
- OTA HTTP listener: TCP port `8081`
- Upload endpoint: `POST /api/ota`
- Status endpoint: `GET /api/ota/status`
- Reboot endpoint: `POST /api/ota/reboot`

The GSM programmer must not assume the AP password or OTA token. They are provisioning secrets and must be supplied securely to the programmer build and receiver build. The receiver refuses to start with placeholder credentials.

### Required upload headers

- `Content-Type: application/octet-stream`
- `X-OTA-Token: <provisioned 32-95 character token>`
- `X-Board-ID: GSM-VALVE-ESP32S3`
- `X-Firmware-Version: <exact esp_app_desc.version>`
- `X-Firmware-SHA256: <64-character hexadecimal SHA-256>`

The body is the raw ESP-IDF application image. It must be streamed in bounded chunks; do not load a large image into RAM.

After a successful `POST /api/ota` response (`ready_to_reboot`), the GSM programmer must call `POST /api/ota/reboot` with `X-OTA-Token`. It must report success only after checking both HTTP status codes.

## Required GSM programmer implementation

1. Keep this as a GSM-specific programmer firmware/module; do not add a runtime LoRa/GSM target selector.
2. Embed the GSM-VALVE ESP-IDF application binary as a build input.
3. Validate the GSM image, extract its exact embedded firmware version, and calculate SHA-256 before upload.
4. Connect to `GSM-VALVE-EOL` using provisioned credentials.
5. Stream the image to `http://192.168.4.1:8081/api/ota` with the required headers.
6. On accepted upload, call `/api/ota/reboot`; display transfer, validation, and reboot-request status separately.
7. Add host tests for GSM image metadata, hash formatting, and HTTP status handling.
8. Run ESP-IDF build/CI and perform physical-board upload, rejection, safety-interlock, reboot, and rollback tests.

## Security and acceptance notes

- SHA-256 detects transfer corruption; it does not prove firmware authenticity. Signed-image verification / Secure Boot remains a production requirement.
- Never store or print the OTA token in logs or display it on the OLED.
- Never bypass GSM-VALVE's motor, fault, or battery safety interlocks.
- Do not mark physical OTA or rollback as passed until tested on the actual boards.
