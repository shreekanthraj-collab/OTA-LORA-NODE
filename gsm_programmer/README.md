# ORB DRIVE GSM OTA Programmer

This is a separate ESP-IDF application for the dedicated GSM-VALVE OTA programmer. The existing root ESP-IDF project remains the LoRa-node programmer and is not changed by this project.

## Hardware constraints

- ESP32-S3, 16 MB flash.
- No SELECT button is assumed on the dedicated GSM programmer.
- Hardware reset is connected to EN and is reset-only; it never starts an update.
- No microSD hardware: no SD pins, drivers, mounts or file browser.
- This GSM application does not select or upload LoRa firmware.
- OLED, buzzer and status LED support is not yet implemented; do not assume those parts are fitted or connected.

## Build

Use ESP-IDF 5.x with the ESP32-S3 target:

```sh
cd gsm_programmer
idf.py set-target esp32s3
idf.py menuconfig
idf.py build
```

The target image is expected at `gsm_programmer/firmware/gsm_valve.bin`. It must be the actual ESP-IDF application binary built from the GSM-VALVE project, not an Arduino `.ino` source file. If it is absent, the project builds without upload capability and exits safely at startup.

Configure the GSM-VALVE AP password and OTA token in menuconfig. Never commit real credentials to Git. The programmer console is configured for UART0 at 115200 baud, using the CH340 USB-to-UART bridge identified in Windows Device Manager (COM10). UART0 TX/RX are configured on GPIO43/GPIO44; verify the board's actual CH340-to-ESP32-S3 routing before powering or testing serial input.

## Operator sequence

1. Power the programmer and connect its data-capable USB console.
2. Wait for the prompt and type the exact command `FLASH`.
3. At the second prompt, type the exact confirmation `YES`.
4. Only after both commands does the programmer connect to the configured GSM-VALVE AP and begin the upload.
5. Any other input, missing embedded image, missing credentials or Wi-Fi failure exits without sending firmware.

There is no automatic upload at power-up. The EN reset button is not a flash trigger.

## Receiver contract (verified against GSM-VALVE receiver)

- SoftAP SSID: `gsm-node`
- SoftAP address: `192.168.4.1`
- HTTP server: port `80`
- Upload: `POST http://192.168.4.1/ota`
- Reboot: `POST http://192.168.4.1/api/ota/reboot`
- Optional status: `GET http://192.168.4.1/api/ota/status`
- Required upload headers: `X-OTA-Token`, `X-Board-ID`, `X-Firmware-Version`, `X-Firmware-SHA256`
- Required reboot header: `X-OTA-Token`
- Board ID: `GSM-VALVE-ESP32S3`
- Both AP password and OTA token must be provisioned independently on the receiver and programmer with matching protected values. Empty defaults intentionally fail closed.

The local push endpoint uses HTTP on the isolated WPA2-protected maintenance SoftAP and additionally authenticates every upload/reboot request with the OTA token. The OTA manager's `require_https` setting governs its URL-download path; it does not convert this local HTTP push endpoint to HTTPS. Do not expose this maintenance AP or HTTP endpoint to an untrusted network.

## Current implementation boundary

The programmer implements explicit two-step serial confirmation, Wi-Fi station association, optional embedded image support, ESP image metadata checks, SHA-256 calculation, bounded HTTP upload, receiver acceptance checking and authenticated reboot request. CI passing without `firmware/gsm_valve.bin` proves only the safe no-image build path; it does not prove an OTA-capable programmer image has been built. OLED/buzzer feedback, physical UART input confirmation on COM10, and physical OTA/rollback testing remain outstanding. The trusted CI workflow publishes the compiled programmer binary as a downloadable build artifact.

SHA-256 provides transfer-integrity checking, not firmware-origin authentication. Signed-image verification / Secure Boot remains required for production.
