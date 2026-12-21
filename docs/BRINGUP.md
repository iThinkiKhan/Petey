# Arrival-day bring-up

Current update (November 16): the C6 has now been updated over SDIO to
ESP-Hosted 2.13.1 and verified after restart with matching 1536-byte transport
buffers and no version-mismatch warning. The P4 was fully backed up first.
See [experience update and recovery](EXPERIENCE_UPDATE.md). The arrival-day
observations below describe the original factory C6 firmware.

## Jim's board, November 13, 2026

The CH343 bridge on COM17 reported ESP32-P4 v3.2 and 32 MiB flash. Its factory
project was `esp32-p4-lcd-4-3-brookesia`. A full P4 recovery image is at
`%LOCALAPPDATA%\Petey\Recovery\P4-80f1b2d78e75-factory-20261113.bin`.
Length is 33,554,432 bytes. SHA-256 is
`bd4d50ba3faed245e4f48760039ae285b78c4d57d95e76e431e668ca6989061a`.

The Rev3 bootloader, partition table and application passed write verification.
The board reported home ready at 1.87 seconds, and both audio codecs ready at
2.00 seconds. The GT911 returned its chip ID. The C6 joined the desk LAN at
`192.168.1.104` after 12.22 seconds, and the desk clock synchronized at 15.47
seconds. All five pings from the PC returned. The current DHCP address is in Settings.

The C6 factory firmware did not report its transport version or buffer sizes.
The host logged a compatibility warning. The P4 write did not update the C6.
Jim tapped Petey, spoke the tea-timer command and saw the countdown start.
That exercised touch, onboard microphone capture, LAN transcription and local
command routing. Jim heard no acknowledgement. A PC request for the exact
acknowledgement returned 2.18 seconds of non-silent 16 kHz mono PCM.
Jim reported the output seemed very quiet. The next Rev3 application replaced
the fixed 45% setting with a saved 10–100% volume control. Its flash hash passed
verification, and the board reported 70%, speaker on, both codecs ready, and a
new DHCP lease at the same address. **Settings → Speaker check** plays a local tone.
At 70%, Jim heard Petey answer “what time is it?” from his seat and described the
reply as still quiet. Jim then selected 100% and confirmed the test tone sounded
good there. A later Talk attempt displayed the no-clear-speech message.

After increasing ES7210 gain to 30 dB and tuning onset detection for quieter
speech, the P4 restored 100% volume on boot. A requested Talk turn captured
2,300 ms with 640 ms above threshold, returned codec status 0 and completed
playback of 22,259 mono samples (1.39 seconds). The serial trace contains
level and duration measurements only. Jim confirmed a quick spoken answer and
found it too loud at 100%. Synthesized replies now receive a 6 dB trim before
playback. Speaker check and local mic replay use the selected master level.
After the speech-level update, the board booted with a saved master setting of
80% and rejoined the LAN. On November 14, Jim confirmed the time query responded
quickly and the spoken reply sounded good at 80%.

The native renderer and command/transport tests passed. From the PC, Piper
synthesized a test phrase and ASR returned a five-minute tea timer request.
Local AI's first model request returned HTTP 503 after 100.45 seconds. A repeat
returned an answer in 1.03 seconds. The firmware parsers accepted the live
responses. [LAN check results](../evidence/services-validation.json)

## Polish pass on the board, November 16, 2026

Flashed several times while measuring; the final image (2,679,504-byte app plus
a 291 KB wake word model at 0x810000) passed write verification. From the
serial log of the final build:

- Home ready at 2.8 s with the backlight eased to the saved 80%; lab feed
  current (31/38 up) at 12.6 s; desk clock synchronized at 14.7 s.
- `Wake word ready: "Hi ESP" (wn9_hiesp), 1024-frame blocks from both
  microphones` at 2.75 s. The engine loads and runs. **Nobody has said the
  phrase to it under test**, and it is off until switched on in Settings.
- `Timers restored: 0 live, none finished while off, stopwatch running`: a
  stopwatch someone started on the board during the session came back after a
  reflash, so persistence works on the hardware.
- Idle Home: 20-31 frames per second presented (rain at 15 steps a second plus
  Petey's own movement), 13-17 ms mean render, about 2 ms of that in the
  display driver, cores about 30-45% / 25-30%, internal heap 139 KB free
  (lowest 123 KB), PSRAM 25.8 MB free, die 40 C.

Not verified on the board, because they need eyes, ears or a voice: how the
new screens, dimming and nap look on the panel; the timer bell, the "heard"
blip and the lab alert tone; a spoken turn end to end after the capture
changes; wake word detection and false triggers. The previous image is kept at
`%LOCALAPPDATA%\Petey\Recovery\v2-before-polish-20261116` and this one at
`%LOCALAPPDATA%\Petey\Recovery\v2-polish-20261116` (both with `flash_args`).

## Bench checks

The November 14 dark theme passed native UI/interaction checks and the Rev3
firmware build. The application flash passed hash verification. The board
reported Home ready, restored 80% speaker volume, initialized both audio codecs,
joined 192.168.1.104 and synchronized its clock. Home, tools, Settings and the
keyboard were visually reviewed using the actual LVGL native renderer.
The screen images use simulated status values. Physical theme appearance awaits
Jim's review on the panel.


1. **Identify and preserve recovery.** Confirm the exact board label and revision,
   P4 silicon revision, flash capacity, USB ports and speaker connector. Record
   the factory behavior and preserve a private recovery backup before replacing
   firmware. Keep the C6's factory image intact until its version is identified.
2. **Choose the build.** Rev3.x uses `tools/build.ps1`; Rev1.x uses
   `tools/build.ps1 -Profile rev1`. Both use separate sdkconfig/build directories.
   `-ResetConfig` regenerates defaults while retaining a timestamped previous
   configuration. Do not reuse the S3 upload environment or its old COM port.
3. **Display and touch.** Confirm 800 x 480 landscape, colors, all touch corners,
   keyboard rows, release behavior and button hit areas. Tap the character and
   verify Stop, navigation and local timers remain responsive. A visual host
   screenshot is a layout reference, not physical evidence.
4. **Hosted Wi-Fi.** Confirm C6 startup/firmware compatibility, station join,
   DHCP address and changing signal observations. Interrupt AP availability in
   a controlled test to check retry and recovery while local tools continue. If
   SDIO startup fails, compare exact-board pins and C6 firmware before changing
   libraries or touching another peripheral's pins. No automatic C6 update is
   implemented in V2.
5. **Speaker alone.** Use Settings → Speaker check. Check audible, clean playback
   and mute/Stop. Tune the codec's initial volume from the actual speaker; do not
   import the S3's raw ES8311 register/gain workaround.
6. **Microphone locally.** Use Settings → Mic check. It records three seconds and
   replays without upload. Compare channels 0 and 1 if necessary, check clipping,
   quiet-room levels and ordinary desk speech, then tune gain and the activity
   threshold. Verify microphone disable prevents a new check/capture.
7. **Speech routing.** Speak “set tea timer for five minutes.” Confirm the displayed
   transcript, local timer and spoken acknowledgement. This crosses the physical
   mic and LAN ASR path, which the PC synthetic check cannot validate.
8. **Conversation.** Once Local AI's model host is responding, ask a short question
   and hear the answer. Exercise a deferred turn, Stop during capture/inference/
   playback, a new typed local command during inference, and separate speaker
   mute. Confirm no late reply resumes a cancelled turn.
9. **Failures and sustained use.** Interrupt LAN/ASR/Piper/model availability in
   controlled tests, confirm readable errors or text-only fallback, then combine
   animation, radio, audio and timers for a desk session. Record frame time,
   touch latency, audio dropouts, task/heap headroom and reset behavior.

Raw recordings should remain transient. Keep configured images and private
backups local. Timers, the stopwatch, microphone, speaker, brightness and wake word
preferences use P4 NVS and survive a restart.
