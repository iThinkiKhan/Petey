# Offline speech experiment

This is an isolated integration prototype on branch `offline-speech-prototype`
in its own repository. The supplied Petey workspace has no Git repository or
hardware branch to fork. No production build file includes this experiment.

`CommandGate.h` is host-tested: twelve useful commands, an explicit wake window,
confidence threshold, cooldown, and Badge/speaker suppression. `MultiNetAdapter`
uses ESP-SR's model interface and accepts only an exact AFE frame. It does not
open I2S, configure ES8311, change VAD, allocate a model partition or flash.
The ESP-SR adapter is **not compiled or acoustically validated yet**; no claim
of working offline recognition on this board is made.

The intended path is original microphone PCM → a retained recording and a
separate AFE input → WakeNet → MultiNet → command ID → Petey's local router.
Keep the original recording alive for unknown speech to be escalated later.
Never substitute the AFE output for that canonical recording.

Espressif documents English MultiNet on ESP32-S3 with 16 kHz, signed 16-bit mono
AFE input. The detector's frame size must match AFE fetch output; command IDs
begin at one. This prototype uses the documented dynamic command API. See the
[command recognition guide](https://docs.espressif.com/projects/esp-sr/en/latest/esp32s3/speech_command_recognition/README.html)
and [model interface](https://github.com/espressif/esp-sr/blob/master/include/esp32s3/esp_mn_iface.h).

Use an English MultiNet6/7 model and a supported WakeNet model. Start from
Espressif's [English command example](https://docs.espressif.com/projects/esp-sr/en/latest/esp32s3/getting_started/readme.html),
replace only its application-side command sink with this adapter, and pin the
SDK/model combination after that separate build succeeds. The component pins
[ESP-SR 2.5.2](https://components.espressif.com/components/espressif/esp-sr/versions/2.5.2/readme?language=en).
Allocate model storage in the experiment using measured model size;
[Espressif's loading guide](https://docs.espressif.com/projects/esp-sr/en/latest/esp32s3/flash_model/README.html)
explains the separate model partition. Do not copy its partition example onto
the active hardware image.

Before integration: stabilize capture/playback; verify channel order and level;
measure AFE/MultiNet PSRAM, task stack and frame time alongside LVGL; test every
command with Wi-Fi disabled, multiple speakers and ambient desk noise; measure
false activations; confirm playback cannot trigger commands; test Badge Mode
and cancellation. Require no missed audio frames and no UI latency regression.
The 0.8 confidence threshold is provisional and needs acoustic calibration.
