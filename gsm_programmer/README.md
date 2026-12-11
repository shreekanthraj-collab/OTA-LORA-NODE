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

Configure the GSM-VALVE AP password and OTA token in menuconfig. Never commit real credentials to Git. The configured console must provide standard input to the application; verify whether the physical programmer exposes native USB Serial/JTAG or a USB-UART bridge before selecting the console interface and baud rate.

## Operator sequence

1. Power the programmer and connect its data-capable USB console.
2. Wait for the prompt and type the exact command `FLASH`.
3. At the second prompt, type the exact confirmation `YES`.
4. Only after both commands does the programmer connect to the configured GSM-VALVE AP and begin the upload.
5. Any other input, missing embedded image, missing credentials or Wi-Fi failure exits without sending firmware.

There is no automatic upload at power-up. The EN reset button is not a flash trigger.

## Receiver contract

- SSID: `GSM-VALVE-EOL`
- Receiver: `192.168.4.1:8081`
- Upload: `POST /api/ota`
- Reboot: `POST /api/ota/reboot`
- Required headers: `X-OTA-Token`, `X-Board-ID`, `X-Firmware-Version`, `X-Firmware-SHA256`

## Current implementation boundary

The programmer now has an explicit two-step serial confirmation, Wi-Fi station association, image embedding (when the binary is present), image metadata checks, SHA-256 calculation, bounded HTTP upload, receiver acceptance checking and reboot request. OLED/buzzer feedback, console-hardware confirmation, build/CI validation and physical OTA/rollback testing remain outstanding.

SHA-256 provides transfer-integrity checking, not firmware-origin authentication. Signed-image verification / Secure Boot remains required for production.
