# Petey V1 (ESP32-S3 badge firmware)

This is the first Petey: a PlatformIO/Arduino firmware for the Waveshare
**ESP32-S3-Touch-LCD-3.5B** (320x480 portrait, ESP32-S3R8, 16 MB flash, 8 MB
octal PSRAM). It is not for the non-B 3.5 board.

The board broke, so the current work moved to the ESP32-P4 build in the
[repository root](../README.md). This folder is kept as history and as a source
of ideas. It is not maintained and I have not rebuilt it since the move.

What it did: touch and voice desk companion, offline-first UI (LVGL), local
timers and commands, text replies from a local AI service, LAN speech-to-text
and Piper text-to-speech, a badge mode with a contact QR, battery telemetry,
and a 3D printed case and kiosk stand (`enclosure/`).

Start with:

- [architecture](docs/ARCHITECTURE.md) and [hardware](docs/HARDWARE.md)
- [local AI client contract](docs/LOCAL_AI.md) and [deferred replies](docs/LOCAL_AI_DEFERRED.md)
- [validation record](docs/VALIDATION.md) for what was actually measured
- [desktop overhaul brief](docs/DESKTOP_OVERHAUL.md), the move to the P4

Credentials live in an ignored `include/Secrets.h` (see
`include/Secrets.example.h`). Device logs, firmware backups and the generated
SD audio library are not in this repository.
