# V2 port status

Jim's P4 v3.2 board was flashed and joined the desk LAN on November 13. See
[the hardware and recovery record](BRINGUP.md) for observed startup, radio
warnings, clock sync and outstanding physical checks. The November 10 baseline follows.

## Implemented and built

- Native ESP-IDF 6.0.1 / LVGL 9.5 application with Waveshare BSP 1.0.1.
- Hosted C6 Wi-Fi: explicit SDIO slot/pins/reset, DHCP, asynchronous startup and
  reconnect backoff. Firmware pins esp_wifi_remote 1.6.5 and esp_hosted 2.13.1.
- ES7210 stereo capture selecting one microphone channel for 16 kHz PCM16 mono
  WAV; ES8311 stereo playback of mono replies; half-duplex, mute and bounded buffers.
- LAN ASR, local spoken-command routing, Local AI text/deferred polling and cleanup,
  and Piper synthesis. Typed remote replies are shown silently.
- Cancel/new-input/mic-disable generation checks, separate speaker mute and a
  bounded event queue. Only the UI owner changes the model and LVGL objects.
- Local speaker tone and three-second microphone replay checks, with no upload.
- Full-body procedural character rig, desktop pages, keyboard, timers and stopwatch.

The vendor display baseline does not enable PPA acceleration. Frame rate and
processor load are now measured on the board and logged (see the README's
"What the measurements changed" and the November 16 record in BRINGUP.md). A
wake word engine is built in and loads on the board; its detection rate and
false triggers have not been measured. No microphone quality or
echo-cancellation result is claimed.

## Verification

**Both full firmware builds pass:** Rev3.x with 250 MHz PSRAM and Rev1.x with
200 MHz PSRAM. Both fit their 8 MiB application partition. Current image sizes,
dependency versions and hashes are in [validation.json](../evidence/validation.json).
Configured images contain private LAN credentials and remain local.

`tools/host_check.py` compiles the actual C++ UI with LVGL 9 and runs checks for:

- Timers, limits, clock rollover, pending-turn local tools and alert coexistence.
- ASR → local command and ASR → Local AI → speech flow; typed silent replies.
- Deferred job correlation, changed-job rejection, cleanup and absolute deadline.
- Cancellation during capture, after transcription, while polling and before
  playback; stale-session rejection; mute and readable fallback after TTS failure.
- Strict correlated JSON, prohibited extra command fields, embedded NUL rejection,
  PCM channel conversion, voice-activity bounds and WAV validation.
- Actual LVGL button/keyboard routing and injected assistant-control callbacks.
- The actual ESP HTTP adapter against native SDK stubs: auth and request-ID headers,
  fixed lengths, response caps, truncation, redirects, TLS configuration,
  cancellation and bodyless HTTP 204 cleanup.

The host helper hashes project headers to prevent Zig from reusing stale C++
objects after a header-only change. It does not include private secrets in the
host-test configuration. The PC renderer uses 32-bit pixels; firmware uses RGB565.

Reviewed [Home](../evidence/home.png), [Tools](../evidence/tools.png),
[Settings](../evidence/settings.png) and [Keyboard](../evidence/keyboard.png).
[Listening fixture](../evidence/voice-listening.png) exercises the actual UI with
synthetic state, not a physical microphone. [Animation](../evidence/character-preview.gif)
remains a labeled expression preview.

## Live AI host checks from the PC

See [services-validation.json](../evidence/services-validation.json).

| Check | Result |
| --- | --- |
| Authenticated Local AI API health | HTTP 200; advertises deferred replies |
| Piper fixed test phrase | HTTP 200; valid 16 kHz mono WAV |
| ASR of that generated phrase | HTTP 200; correlated transcript |
| Firmware parsers on live ASR/Local AI/Piper responses | Pass; recognized five-minute timer routes locally |
| Real deferred Local AI model request | HTTP 200 after 86.66 seconds; correlated answer |
| Immediate repeat model request | HTTP 200 after 2.06 seconds; different arithmetic answer |
| Piper synthesis of the actual model answer | Pass; 1.463 seconds of compatible audio |
| Authenticated deferred-job retirement | HTTP 204 for both model requests |
| Compute-router model preflight from AI host | Jim's output confirms the Qwen model is advertised |

This establishes live LAN inference and audio contracts after Jim's manual
AI host update. His terminal output reports the model preflight, environment
backup and successful local-ai-service restart despite malformed shell paste fragments.
The PC checks do not inspect the running service's environment or establish a
physical microphone conversation. The slower first reply and faster repeat are
consistent with model loading; the cause was not independently measured.
See [the MoE reconnection](LOCAL_AI_MOE_RECONNECT.md) for endpoint/model evidence.

## Remaining gates

Use [the bring-up sequence](BRINGUP.md) when the board arrives. Validate panel,
touch mapping, C6 firmware compatibility, real microphone channels/levels,
speaker volume, and concurrent UI/radio/audio behavior, then complete a physical
microphone-to-speaker conversational turn. Cold model loading may approach the
existing 100-second inference budget.

Done on November 16: persistent timers and stopwatch, saved brightness, nap and
quiet-hours dimming, timer and alert sounds, hands-free wake word (off by
default), P4 Core vitals. Later product work includes notes/reminders,
OTA/recovery, a wake phrase of Petey's own and final character art. The C6
still runs its factory firmware (the host logs a version mismatch at boot);
updating it would add Bluetooth and is not attempted without Jim's go-ahead.
