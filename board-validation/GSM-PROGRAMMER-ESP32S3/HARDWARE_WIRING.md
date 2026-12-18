# Hardware Wiring and Electrical Checks

## Button wiring
| Button | GPIO | Pressed state | Idle state | External resistor |
|---|---:|---:|---:|---|
| SELECT | 0 | 0 (GND) | 1 | 4.7 kΩ pull-up to 3.3 V |
| UP | 1 | 1 (3.3 V) | 0 | 4.7 kΩ pull-down to GND |
| DOWN | 2 | 1 (3.3 V) | 0 | 4.7 kΩ pull-down to GND |

Firmware debounce: 40 ms. Validate each button by observing both press and release transitions in the serial log. Idle readings alone do not prove a button works.

## OLED wiring
- VCC: 3.3 V
- GND: GND
- SDA: GPIO8
- SCL: GPIO9
- Expected address: 0x3C
- Display: 128x32 SSD1306-compatible (controller marking not independently confirmed)

## Other signals
- Buzzer GPIO21: do not assume active polarity or drive capability until measured.
- Status LED GPIO48: do not assume active level until measured.
- EN: hardware reset only.

## Electrical safety
- Keep actuator and motor power disconnected during programmer UI tests.
- Do not connect 5 V to ESP32 GPIO or OLED signal pins.
- Check common ground and supply voltage before I2C diagnosis.
- Do not hold GPIO0/SELECT during reset or power-up.
- Record meter readings and wiring changes in each test run.
