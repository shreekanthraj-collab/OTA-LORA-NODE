# Known Issues and Open Risks

Last updated: 2026-12-18

| ID | Issue | Evidence / impact | Next action | Status |
|---|---|---|---|---|
| K-001 | OLED init fails at first command | Boot log: SSD1306 init failed at command 0: ESP_FAIL | Check supply, ground, SDA/SCL continuity, I2C address/ACK, then driver configuration | OPEN |
| K-002 | Physical button transitions not yet captured | Only idle levels SELECT=1, UP=0, DOWN=0 recorded | Press and release each button while serial monitor is active | OPEN |
| K-003 | Menu has four entries in current PR patch | GSM UPDATE, CONNECTION, FW INFO, DIAGNOSTICS | Design five-item menu with FULL RECOVERY; keep recovery disabled until separately implemented and tested | OPEN |
| K-004 | Documentation contains stale UP GPIO3 references | README and integration document patches conflict with latest GPIO1 firmware/wiring | Correct docs to GPIO1 and preserve change history | OPEN |
| K-005 | End-to-end physical OTA not proven | CI no-image build is compile-only; no physical receiver transfer evidence | Test only after package, credentials and receiver compatibility are verified | OPEN |
| K-006 | Full recovery not implemented/validated | Bootloader/partition recovery design only | Define safe recovery package and offsets; do not write receiver flash without separate authorization | OPEN |
| K-007 | Buzzer and LED electrical behaviour unknown | GPIO assignments only | Measure driver/polarity and test safely | OPEN |

## Important boundaries
- Normal OTA must update the application through the receiver's existing OTA partition mechanism.
- Full recovery is a separate destructive maintenance operation; bootloader/partition writes must never be part of routine OTA.
- Keep the LoRa programmer and GSM-VALVE receiver firmware unchanged during programmer UI work.
- SHA-256 verifies integrity, not firmware origin/authenticity. Production authenticity requires signed-image verification / Secure Boot design.
