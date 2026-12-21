# Provenance and licenses

Official Type B reference: `waveshareteam/ESP32-S3-Touch-LCD-3.5B`, commit
`840daf2df7cb6b1f023fafc435371016e66f2ae0`, retrieved 2026-09-13.
Repository root license is copied as `lib/WAVESHARE-LICENSE` (Apache-2.0).

Vendored subsets from its `Arduino/libraries/`:

| Directory | Version in vendor metadata | Notes |
|---|---|---|
| `GFX_Library_for_Arduino` | 1.6.0 | Source + library metadata/license. Petey adds `library.json` to compile only GFX base, QSPI and AXS15231B; unused legacy SPI backends are incompatible with Arduino 3.3.11 and not needed. |
| `XPowersLib` | 0.2.9 | Source + metadata/license. No source changes. |
| `SensorLib` | 0.3.1 | Source + metadata/license. No source changes. |
| `es8311` | Waveshare snapshot | Espressif Apache-2.0 notices retained. Petey rejects short I²C register reads. |

Original upstream copyright/license files and in-source notices are retained.
Petey uses the vendor LCD initialization rather than substituting a similarly
named board driver. The full downloaded example tree remains in `references/`.

PlatformIO-resolved dependencies retain their own licenses in `.pio/libdeps/`:
LVGL 8.4.0 (MIT), ArduinoJson 7.4.2 (MIT), NimBLE-Arduino 2.3.6 (Apache-2.0 and
included component notices). Arduino core and Espressif runtime licensing is
supplied with their pinned packages. Host tools Zig and Pillow are optional,
installed separately, and not linked into firmware.

`FocusTimer.h`, `TimerBank.h` and `AssistantCommand.h` originate in Jim's supplied
DeskDisplay project. The network/telemetry and bridge logic is adapted from the
same reference; no credentials or private configurations were copied. The face
and page implementations are new Petey code inspired by the supplied projects.
