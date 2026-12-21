# Waveshare ESP32-S3-Touch-LCD-3.5B

Authoritative references:

- [Type B documentation](https://docs.waveshare.com/ESP32-S3-Touch-LCD-3.5B)
- [Type B resources and schematic](https://docs.waveshare.com/ESP32-S3-Touch-LCD-3.5B/Resources-And-Documents)
- [Official Arduino examples](https://github.com/waveshareteam/ESP32-S3-Touch-LCD-3.5B/tree/840daf2df7cb6b1f023fafc435371016e66f2ae0/Arduino)
- [Official ESP-IDF factory BSP](https://github.com/waveshareteam/ESP32-S3-Touch-LCD-3.5B/tree/840daf2df7cb6b1f023fafc435371016e66f2ae0/ESP-IDF/01_factory/components/esp_bsp)

The actual source used is retained under `../../references/waveshare-3.5b/` at
commit `840daf2df7cb6b1f023fafc435371016e66f2ae0`.

| Peripheral | 3.5B connection | Source |
|---|---|---|
| LCD QSPI | CS 12, SCLK 5, D0 1, D1 2, D2 3, D3 4 | `09_lvgl_arduino_v8` |
| Backlight PWM | GPIO 6 | Arduino LVGL example / IDF display BSP |
| Shared I²C | SDA 8, SCL 7, 400 kHz | Board examples |
| LCD reset | TCA9554 at 0x20, bit 1 | Arduino LVGL example / factory `main.cpp` |
| AXS capacitive touch | I²C 0x3B, 14-byte response | `esp_lcd_touch_axs15231b` library |
| ES8311 codec | I²C 0x18 | `04_es8311_example` |
| I²S | MCLK 44, BCLK 13, WS 15, ESP TX 16, ESP RX 14 | ES8311 Arduino and IDF BSP |
| QMI8658 | I²C 0x6B | `06_qmi8658_example` |
| PCF85063 | I²C 0x51 | `05_pcf85063_example` / SensorLib |
| AXP2101 | I²C 0x34 | `02_axp2101_example` |
| microSD | SDMMC 1-bit: CLK 11, CMD 10, D0 9 | `07_sd_test` |

`include/Board.h` is the single Petey pin definition and asserts that selected
MCU pins are unique. The display uses the Type B library's AXS15231B initialization
table and QSPI transaction format. Reset is a read-modify-write of the expander,
preserving unrelated bits. Capacitive touch uses canonical portrait coordinates.
The Desk landscape option rotates the AXS display controller and maps those
same canonical touch packets to 480 × 320 coordinates in the UI thread. Badge
Mode stays at the panel's portrait orientation.

Petey intentionally changes the sample touch parser: an empty, failed, released
or invalid packet yields released; the sample's early return could retain an old
touch. It also accepts x/y=0 rather than dropping valid screen-edge input.

Audio matches the example's 16 kHz, 16-bit, stereo I²S transport with 256× MCLK.
Petey uploads the left channel as mono and duplicates mono playback into both
slots. The IDF codec example does not define an MCU-controlled PA pin, so Petey
does not invent one; output volume/mute is handled by ES8311. Gain and channel
selection need an intelligible recording test on the actual board.

PMIC telemetry enables battery detection and ADC measurements but leaves rail
voltages, charging current, cutoff and backup-cell charging policy as found.
At boot Petey sets AXP2101 register 0x22 to enable long-press PWRON shutdown
with power-off rather than restart, and register 0x27 to a six-second OFFLEVEL.
Both writes preserve unrelated bits and are read back; `status` reports
`power_diag key_off_ready=1` only after verification. On 2026-09-30 Jim tested
the board unplugged with its battery attached: holding PWR for about six
seconds turned the screen and power LED off; a short press restarted it.
Unlike the general PMIC example, it does not enable every unused rail or assume
a battery capacity. Verify charging behavior and RTC retention on the chosen
board/battery before treating portability as validated.

RTC is stored in UTC, never initialized from a hardcoded date or compilation
timestamp. A valid retained clock seeds system time; SNTP updates it later.
microSD is mounted without formatting or test-file writes. Camera/expansion
interfaces remain available for future work and are not initialized.
