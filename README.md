# Petey

Petey is a desk companion I built: a small salvaged-robot character on a touch
screen that tells time, runs timers, plays arcade games, tunes a radio, shows
my cameras and lab status, and answers questions by voice using an AI model
that runs on my own network. Nothing about it needs a cloud service.

This is the second hardware version. It runs on a Waveshare
**ESP32-P4-WIFI6-Touch-LCD-4.3** (800x480, ESP32-P4 with an ESP32-C6 handling
Wi-Fi). The first version ran on an ESP32-S3 3.5-inch board; when that board
died I moved everything over. The old firmware is kept in [`legacy-s3/`](legacy-s3/README.md).

![Petey listening](evidence/voice-listening.png)

## What it does

- **Character.** A full-body 2D rig drawn in code: blinking, breathing, gaze,
  arms, and poses for idle, listening, thinking, speaking, happy, sleepy and
  error. His voice grill follows the real level of the audio leaving the speaker.
- **Voice.** Tap Talk, or say the wake word (off until you turn it on; it runs
  on the board with ESP-SR). Speech goes to a transcription service on my LAN,
  simple requests are handled on the device, and everything else goes to a
  local AI service. Replies are spoken with Piper. Typed replies stay silent.
  See [docs/VOICE_PORT.md](docs/VOICE_PORT.md).
- **Local commands.** Four timers, an alarm and a stopwatch that survive a
  restart, plus time, date and volume, all handled without the network.
- **Bunker Arcade.** Seven touch games with saved best scores and synthesized
  sound. See [docs/ARCADE.md](docs/ARCADE.md).
- **Radio.** FM, NOAA weather and airband AM from an SDR on a small server,
  with a spectrum and waterfall. See [docs/RADIO.md](docs/RADIO.md).
- **Lab Command.** A status board for a home network, fed by a small collector
  on the LAN. It is generic: you give it a feed of hosts and groups.
- **Cameras and sensors.** Ring camera viewing through a small bridge, a nearby
  aircraft view, and weather.
- **Napping.** After a few idle minutes he dozes, dims, and shows a clock.
- **System vitals.** Frame rate, per-core load, temperature and memory, on the
  screen and in the serial log.

## How it is put together

- ESP-IDF 6.0.1, native (not Arduino), with LVGL 9.5.
- `main/` board and display startup. `src/ui` the LVGL screens. `src/services`
  Wi-Fi, audio, HTTP, voice flow and workers. `include/core` portable logic
  (timers, commands, games, state) that also builds on a PC.
- `tools/` build and flash helpers and the **host harness**: the same C++ UI
  and LVGL code rendered on the PC, so I can run checks and take screenshots
  without the board.
- `backend/` the small LAN services (radio, aircraft, weather, Ring bridge).
- `enclosure/` the 3D printed case, with its source and STLs.
- `docs/` bring-up notes, voice flow, validation and what was and was not
  proven on hardware.

Getting 60 fps out of this took real work. The short version: LVGL queues one
draw per shape, so the number of objects mattered more than pixels. Baking
static parts into single images and keeping the moving parts small took idle
load from about 62% per core to roughly 30-45%. The measurements are in
[docs/EXPERIENCE_UPDATE.md](docs/EXPERIENCE_UPDATE.md) and
[docs/P4_VS_S3.md](docs/P4_VS_S3.md).

## Build

Windows, PowerShell, ESP-IDF 6.0.1 (the helpers expect the PlatformIO tool
locations; pass `-IdfPath` if yours is elsewhere).

```powershell
.\tools\setup.ps1
.\tools\build.ps1
.\tools\flash.ps1
python tools\host_check.py
```

Copy `include/Secrets.example.h` to `include/Secrets.h` and fill it in: Wi-Fi,
the addresses of your transcription, text-to-speech and local AI services, and
tokens. `Secrets.h` is ignored by git. Without it the firmware still builds
but has nothing to connect to. `build.ps1` only compiles; flashing is a
separate step.

## Honest limits

- Developed and tested on one board. The docs say what was measured on
  hardware and what was only checked on the PC.
- The local AI, transcription and speech services are my own and are not set
  up for you here. The wire formats are in the docs.
- The case needs a physical fit check after any change.
- Several features (Ring cameras, Lab Command, Radio) assume my network and
  need your own backend to be useful.
