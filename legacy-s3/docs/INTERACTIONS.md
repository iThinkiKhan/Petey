# Local interactions, Play and SD libraries

Touch, on-screen text, serial text, offline command recognition, LAN transcription
and Local AI replies enter `core/InteractionPipeline.h`. The synchronous router has
no HTTP, filesystem calls, audio drivers, queues or waits. It executes known local
tools immediately and returns service effects to App. Replies are correlated
content; they never become commands. New input cancels the previous remote turn.

## Try it locally

Home → Play opens three complete activities:

- **Star counters:** three addition puzzles, three difficulty levels, encouraging
  retries and a completion celebration.
- **Little lights:** timed patterns, ordered input, increasing sequence length and
  replay. Input during a demonstration is ignored; completed rounds cannot be
  replayed for extra stars.
- **A tiny garden:** three branching story chapters with a response to each choice.

Say or type `play numbers`, `play memory`, `play story`, `choose one`, `choose two`,
`choose three`, `next`, `replay`, or `stop play`. Number puzzles also accept a typed
numeric answer. Touch buttons invoke the same handlers. Completed adventures,
stars and number difficulty persist on SD. These are cooperative activities,
without penalties, rankings, purchases or network dependence.

Play is a closed local interaction context. Unknown requests stay on Petey and
its recordings cannot be sent to ASR, a legacy bridge or Local AI. Badge Mode permits
these public activities, but retains its existing microphone and private-data
restrictions. Talk → Type opens a bounded 191-character on-screen keyboard; the
serial command `say <text>` uses the same pipeline.

## Voice ownership and escalation

The voice worker owns the unchanged Audio capture/playback API. The original
PCM16 / 16 kHz / mono WAV stays in its buffer through recognition, local routing
and any escalation. Neither the AFE output nor a transcript replaces that WAV.
It is erased on a terminal local result, remote result, failure or cancellation,
before the buffer is reused for optional same-origin reply audio. Recordings are
not saved on SD by default.

1. Capture with the existing microphone and VAD parameters.
2. Try the optional local AFE → WakeNet → MultiNet recognizer.
3. If necessary and configured, obtain a transcript from `PETEY_TRANSCRIBE_URL`.
4. Publish the recognized command to App and await its generation-matched local
   routing decision. Local commands finish here; local handling suppresses remote
   answer playback as well as further requests.
5. Unresolved speech goes to `PETEY_LOCAL_AI_URL` as the **original WAV**, using the
   semantic V1 contract. A legacy `PETEY_VOICE_URL` remains a fallback.

The legacy endpoint combines transcription and reasoning in one call. Without a
separate transcription endpoint, it necessarily performs that combined call before
Petey can route the returned transcript. It still cannot override a local command
or play its remote answer after that command is handled. Use the separate ASR and
Local AI endpoints to avoid this legacy cost. No Local AI server implementation or
credentials were changed.

The UI shows Listening, Local processing, Asking Local AI and Reply/Speaking. HTTP
calls run in workers with bounded waits; local touch/text remain available while
they run. Cancel invalidates the generation immediately; a blocking HTTP send may
take its existing socket timeout to unwind. The router handoff itself times out
after five seconds and does not upload on a missing acknowledgment.

## Offline speech lab target

`petey` keeps acoustic recognition disabled pending board measurements.
`speech-lab` enables the compiled ESP-SR adapter while sharing the normal firmware.
Neither target changes the flash partition layout or the ES8311/I2S implementation.
The older isolated `experiments/offline-speech` prototype remains available.

The adapter uses the ESP-SR libraries shipped in pinned pioarduino **55.03.311**.
`tools/prepare_sd.py` prepares `evidence/sd-ready/petey/library`, containing the
framework's exact 3,340,296-byte model pack and a small editable facts library.
Its SHA-256 is recorded in `manifest.json`; firmware checks the model pack's size,
table bounds and pinned CRC before giving it to ESP-SR. Other model versions are
rejected. Copy `petey` to the SD root and reboot the lab firmware.

```powershell
python tools/prepare_sd.py
platformio run -e speech-lab
```

In the lab target, the first Talk loads models from
`/sdcard/petey/library/srmodels.bin` into PSRAM. Tap Talk, then say **“Hi ESP”** and
one of the 22 phrases in `core/SpeechCommands.h`. Commands include timers,
stopwatch, home, status, brightness, mute, identity and Play choices. A WakeNet
detection and a known MultiNet result at confidence ≥ 0.80 are both required.
Missing, mismatched or failed model setup cannot claim recognizer readiness;
touch, text and configured LAN speech continue to work. Restart after installing
or correcting the model pack. This is constrained English command recognition,
not general offline dictation or always-listening voice.

The implementation follows the installed headers and Espressif's
[AFE/MultiNet input requirements](https://docs.espressif.com/projects/esp-sr/en/latest/esp32s3/speech_command_recognition/README.html).
Hardware recognition accuracy, latency, stack headroom and PSRAM headroom have not
been measured. Compilation is not an acoustic validation claim. Local commands
remain opt-in until that bench validation is complete.

## Durable SD state

| Directory | Ownership and lifetime |
|---|---|
| `petey/state` | Two versioned, checked state slots: preferences backup, notes, reminders/alarms and Play progress. Never evicted. |
| `petey/library` | User-managed facts and pinned speech models. Never evicted. |
| `petey/cache` | Existing 100 MiB / 64-entry cache, LRU eviction of owned keys only. |

NVS remains the immediate boot source for essential settings. SD restores settings
only if NVS has none and no settings were edited during this boot. Utilities and
Play progress restore asynchronously. Early session entries are merged; if they
cannot fit, live entries and the previous SD records are retained and saving is
disabled for that session instead of silently overwriting either set.

State writes are debounced, queued to the storage worker, flushed, synced and read
back. Each slot checks its sequence, payload length and checksum. A truncated or
corrupt newest slot falls back to the previous valid slot. If both existing slots
are unreadable, they are preserved and saving is disabled. The UI reports pending,
saved or unavailable state. Failed saves retain the last record and retry after a
delay. This protects individual records; physical FAT power-loss testing remains
necessary. No card was formatted by this implementation.

Relative reminders use monotonic time during a live session. Once saved with a
valid clock, they restore by their absolute deadline and wait for clock sync;
overdue reminders fire once. A reminder saved without a clock restores **paused**
at its last saved remaining duration. `resume reminders` starts it explicitly.
UTC alarms always require a valid clock. Timers and stopwatch remain session
tools; notifications and raw recordings remain transient.
Use `done 1`, `delete note 1`, `clear completed notes` and `cancel reminder 1`
to maintain the numbered slots shown in Desk tools.

`facts.json` is version 1 with at most eight `{question, answer}` entries: 64-byte
ASCII keys and 256-byte ASCII/newline answers. Keys are normalized and matched
exactly after built-in commands. Invalid libraries are rejected as a whole. Facts
cannot override built-in command behavior, trigger actions or bypass Badge privacy.
Edit the file and reboot to reload. There is no arbitrary executable resource pack.

## Validation

```powershell
python tools/host_check.py
python tools/capture_interactions.py
python -m unittest discover -s tools -p 'test_*.py'
```

The host suite renders the actual LVGL screens and checks source equivalence,
activity progression, replay/double-award guards, public-mode isolation, durable
state round trips, torn-write and corrupt-record recovery, clock restoration,
transcript correlation, model bounds and local routing throughput. HTTP simulator
tests check the canonical WAV hash and the transcript-only protocol. The simulator
is explicitly a fixture, not ASR or TTS. Review screenshots are under
`evidence/interactions`; build and test logs are under `evidence/interaction-*`.

No firmware was flashed, serial session opened, or I2C/display/touch/Audio/VAD
driver rewritten for this work. Concurrent OTA and hardware edits were retained.

### Verified 2026-09-14

- 213 host checks and 15 HTTP simulator tests passed.
- 9 interaction, 19 experience and 14 Badge screenshots matched reviewed baselines;
  the rendered Badge QR decoded correctly.
- Both `petey` and `speech-lab` compiled successfully with unchanged source hashes
  throughout the final build. Log: `evidence/interaction-release-build.txt`.
- 10,000 local routing requests took 3 ms on the host; this is not a board latency measurement.
- Copy-ready libraries: [petey-sd-library.zip](../evidence/petey-sd-library.zip).
- [Actual firmware interaction screens](../evidence/interactions/review.png).
