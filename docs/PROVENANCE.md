# Port provenance

This port was started on
2026-11-08. It is a new hardware/product version within the canonical Petey
project, not a restored or migration staging copy.

## Existing Petey code

`include/core/FocusTimer.h`, `TimerBank.h` and `Wav.h` were copied from the
corresponding `legacy-s3/include/core/` headers in this workspace.
`AssistantCommand.h` was ported from the same directory, removing the public
badge, exhibit, QR and legacy wake-control commands. New V2 state, character,
UI and board startup are implemented separately and have no Desk/Badge mode.

The original source and current port hashes are recorded in `source-provenance.json`. Existing
sources and credential files have not been rewritten by this port.

## Vendor references

Waveshare reference source:
https://github.com/waveshareteam/ESP32-P4-WIFI6-Touch-LCD-4.3

Reviewed commit: `dc42db9b728a67ed767893ebed5f3dc9dc499d36`.
Local read-only reference checkout: `../../references/waveshare-p4-4.3`.
The startup configuration follows `examples/esp-idf/08_lvgl_demo_v9`; silicon
profiles follow its defaults and `config/ci/rev1_3.defaults`. The external
reference is covered by its own Apache-2.0 license; managed components retain
their individual licenses. No vendor firmware binaries were copied.

Firmware dependency pins are in `main/idf_component.yml` and the generated
component-manager lock file. The PC renderer uses LVGL 9.5.0, commit
`85aa60d18b3d5e5588d7b247abf90198f07c8a63` (MIT license), checked by the host helper.

## Wi-Fi and audio continuation

The Wi-Fi port uses the reviewed `04_wifistation` example's ESP-IDF API flow and
the exact-board schematic's C6 SDIO mapping. Audio follows `06_I2SCodec` and the
managed BSP/esp_codec_dev APIs. Production service transport is newly implemented
for ESP-IDF; protocol bounds and routing derive from the existing Petey ASR,
Local AI/deferred and Piper contracts without importing the old badge model.

Pinned additions: esp_wifi_remote 1.6.5, esp_hosted 2.13.1 and ArduinoJson 7.4.2.
The hosted component's registry metadata records its source commit as
`0e8d0e3f0c2723deaf15441200cb4d8c53fea230`. All managed components retain their own
licenses and integrity hashes in `dependencies.lock`.
