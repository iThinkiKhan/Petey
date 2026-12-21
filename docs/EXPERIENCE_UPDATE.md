# Experience update — November 16, 2026

Requested by Jim: Hey computer, remove C6/P4 version mismatches, preserve P4
recovery, show model warmth and improve the arcade. No new use of the C6's
spare capacity is selected.

## Implementation

The ESP-SR 2.6.2 `wn9_computer_tts` detector replaces `wn9_hiesp`. It detects
Computer, including the ending of Hey computer; it does not require Hey.
The requested change enables hands-free once when the saved microphone is on.
Detection still pauses during voice turns, games and Gladiator control.
The detector task waits for fed audio instead of polling an empty AFE buffer.
An actual spoken wake test and false-trigger evaluation require Jim's voice.

The antenna and Home caption use current router residency for Local AI's configured
Qwen3.6-35B-A3B-Q4_K_M model. The collector's new authenticated `/petey/ai`
endpoint reads `/v1/models` without inference. P4 probes every two seconds,
expires samples after 15 seconds and never infers warmth from another model,
connectivity or a previous answer. States: loaded = green; loading = pulsing
amber; sleeping/unloaded = blue; offline = red; unknown/stale = gray.

Arcade adds pause/resume with frozen game time, progress goals, graded results,
rounded bright tiles, sliding merge trajectories and bounce, card reveal
animation, Meteor Overdrive, one-step Merge undo and a one-use Match peek.
No cloud game service, advertising or purchases are involved.

The C6 image is built from the installed, pinned ESP-Hosted 2.13.1 sources,
matching the P4 host. ESP-IDF 6.0.1, C6 target, 4 MB layout, DIO flash,
SDIO packet mode; the application fits a 0x1e0000 OTA slot. The copied source
uses modern CMake component registration to handle the Windows path's spaces.
No managed component was edited. A separate `tools/c6_updater` project and
`build-c6-updater` output prevent interference with the normal P4 build. Only
its application is temporarily flashed at 0x10000; P4 bootloader, partition
table, model partition and NVS are retained. The maintenance build validates the
image target/mode/identity, guards the attempt in P4 NVS, sends via SDIO OTA,
requests activation only after OTA_END succeeds and restarts to query the
running version. Normal builds omit the embedded image and OTA path.

## Validation

Native LVGL UI/rules/interaction checks and backend unit tests exercise
readiness expiry, model selection, pause time, Overdrive charging, merge
movement/undo, one-use peek, game completion and persisted records.
Native screenshots are layout evidence, not observations of the physical panel.
The combined seven-game native checks passed after the games chat's changes,
including full-screen drag input and upgrade choices. Backend tests (6) and
live endpoint authentication/model selection passed. The live router reported
Qwen sleeping without an inference request.

The normal P4 firmware and Computer model were restored and hash verified.
On the board: Home ready at 2.713 s, Computer wake engine at 2.728 s,
C6 2.13.1 at 4.919 s, DHCP 192.168.1.104 at 7.400 s, lab feed at 7.550 s,
clock synchronized at 10.684 s. Both codecs were ready, saved volume was 80%,
and the saved stopwatch resumed. The 40-second boot record has no mismatch,
panic or empty-AFE warning. Wake processing appears in the live task load.
Actual spoken detection/false triggers and physical panel appearance still
need Jim's voice/eyes. Machine-readable record:
[`evidence/experience-validation.json`](../evidence/experience-validation.json).

## C6 hardware result

The SDIO OTA completed on Jim's board. The original factory image did not
support the firmware-version query and reported no transport size. All
1,250,288 bytes of the new C6 application were accepted; after the P4 restart,
the C6 answered **2.13.1** and reported **1536-byte** transport buffers matching
the host. The post-update boot contains no version-mismatch warning.
`c6-update-boot.log` is the local serial evidence.

Both components come from the pinned ESP-Hosted 2.13.1 package. That package's
host boot banner internally reports 2.13.0; the C6 reports 2.13.1. The transport
accepts this patch-level pairing without a mismatch warning. No vendor version
checks were suppressed or modified.

C6 application SHA-256:
`076afd4e0a1985665bced5b8fd99d7beed26064dd14941909c08ec208cb68a44`.

## Recovery

Full pre-update P4 flash: `%LOCALAPPDATA%\Petey\Recovery\P4-before-experience-20261116-full.bin`,
33,554,432 bytes, SHA-256
`0a5f2929689cc638b9a9b52bd019ddf8b8793ffd0ad0c3a8804f9a9ff98d4d07`.
Its bootloader, partition, model and app regions match the saved original build
byte for byte; the full read also preserves NVS preferences and timers.
It does not contain the separate C6 flash.

`v2-before-experience-20261116` preserves the original build files;
`v2-experience-20261116` preserves the normal updated P4 image, model,
bootloader, partition table and flash arguments, with `sha256.json`.
`Experience-20261116-Recovery.md` beside them documents restoration.
All configured P4 images and backups stay private on Jim's PC.

Sources: [Espressif wake models](https://github.com/espressif/esp-sr/blob/master/wakeword_list.md),
[ESP-Hosted 2.13.1 OTA example](https://components.espressif.com/components/espressif/esp_hosted/versions/2.13.1/examples/host_performs_slave_ota?language=en),
[Waveshare board documentation](https://docs.waveshare.com/ESP32-P4-WIFI6-Touch-LCD-4.3).
