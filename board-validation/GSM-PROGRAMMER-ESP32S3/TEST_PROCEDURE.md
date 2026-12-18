# Repeatable Board Test Procedure

This procedure separates quick repeat tests from firmware-change regression and deployment acceptance. Record every execution in a new `test-runs/run-NNN/` directory. Never overwrite a previous run.

## Level 1 — Quick test (every board power-up)
1. Record board ID/revision, date, operator, firmware version, commit and application SHA-256.
2. Inspect board, connectors, button resistors and OLED wiring.
3. Confirm no actuator/motor power is connected.
4. Power programmer over USB.
5. Open serial monitor at 115200 baud.
6. Confirm ESP32-S3 boot, application banner and no reset loop.
7. Record idle GPIO0/GPIO1/GPIO2 values.
8. Press and release each button; confirm expected debounced PRESSED and RELEASED log events.
9. Record OLED initialization and visible output.
10. Mark each check PASS, FAIL or NOT TESTED with evidence.

## Level 2 — Full firmware regression (after every firmware change)
Complete Level 1, then:
1. Verify firmware manifest, target, flash configuration, image size and SHA-256.
2. Verify five-item menu navigation and SELECT/BACK behaviour.
3. Verify connection screen and diagnostic screen.
4. Verify Wi-Fi scan/association to the intended GSM-VALVE AP only when receiver is available.
5. Verify receiver identity/status read without uploading firmware.
6. Test invalid/missing package and credential rejection using safe test fixtures.
7. Run automated host tests and ESP-IDF build/partition checks.
8. Save build logs, test logs, artifact identifiers and hashes.

## Level 3 — Deployment acceptance (controlled authorization required)
Complete Levels 1 and 2, then use a separate approved test plan for:
1. Genuine GSM-VALVE image and manifest compatibility.
2. Matching AP password and OTA token provisioned through protected, untracked configuration.
3. Receiver-side board/version/hash validation.
4. Wrong-token, wrong-board, corrupt-image and interrupted-transfer rejection.
5. Physical OTA upload and receiver reboot/version confirmation.
6. Recovery package review and controlled recovery test, if specifically authorized.
7. LoRa/EOL regression and actuator safety-interlock validation.

## Stop conditions
Stop and record FAIL if wiring differs from the profile, GPIO levels are unsafe, OLED bus is electrically abnormal, image/manifest hashes disagree, target identity is uncertain, credentials are placeholders, or the receiver safety interlock is not confirmed.

## Result vocabulary
- PASS: observed and supported by saved evidence.
- FAIL: test ran and did not meet its acceptance criterion.
- BLOCKED: could not run due to a dependency or unresolved issue.
- NOT TESTED: deliberately not run.
Never convert BLOCKED or NOT TESTED into PASS.
