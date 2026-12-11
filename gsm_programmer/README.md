# ORB DRIVE GSM OTA Programmer

This is a separate ESP-IDF application for the dedicated GSM-VALVE OTA programmer. The existing root ESP-IDF project remains the LoRa-node programmer and is not changed by this project.

## Hardware constraints

- ESP32-S3, 16 MB flash.
- Preserve the documented OLED, buzzer, button and status-LED GPIO assignments if those components are fitted.
- Hardware reset is connected to EN, not a GPIO.
- No microSD hardware: no SD pins, drivers, mounts or file browser.
- This GSM application does not select or upload LoRa firmware.

## Build

Use ESP-IDF 5.x with the ESP32-S3 target:

```sh
cd gsm_programmer
idf.py set-target esp32s3
idf.py menuconfig
idf.py build
```

The optional target image is expected at `gsm_programmer/firmware/gsm_valve.bin`. It must be the actual ESP-IDF application binary built from the GSM-VALVE project, not an Arduino `.ino` source file. If it is absent, the project can still compile, but it cannot perform an OTA upload.

Configure the GSM-VALVE AP password and OTA token in menuconfig. Never commit real credentials to Git.

## Receiver contract

- SSID: `GSM-VALVE-EOL`
- Receiver: `192.168.4.1:8081`
- Upload: `POST /api/ota`
- Reboot: `POST /api/ota/reboot`
- Required headers: `X-OTA-Token`, `X-Board-ID`, `X-Firmware-Version`, `X-Firmware-SHA256`

## Current implementation boundary

The GSM HTTP transport validates the ESP-IDF image descriptor, checks the project name, computes SHA-256, streams the image in bounded chunks, checks the receiver's `ready_to_reboot` response, and then requests reboot. Wi-Fi association, physical start-control integration, UI feedback, and hardware validation remain separate follow-up work. The application intentionally does not auto-upload on power-up.

SHA-256 provides transfer-integrity checking, not firmware-origin authentication. Signed-image verification / Secure Boot remains required for production.
