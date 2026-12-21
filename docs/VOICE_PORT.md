# Wi-Fi and voice implementation

## Ownership and routing

The main task holds the BSP's LVGL lock while consuming UI actions and worker
events. Workers never touch widgets or the shared model.

- `WifiService` initializes the hosted radio on its own task, then publishes
  network snapshots. Empty credentials stay offline. NVS errors are reported;
  the application does not automatically erase data. Reconnect delays grow
  from one second to a 30-second cap.
- `AssistantRuntime` owns one worker for codecs and HTTP. A one-slot request
  queue holds the latest turn, and a bounded event queue returns correlated
  results. Atomic turn, microphone and speaker controls cross task boundaries.
- `AssistantFlow` implements the portable service sequence. The same flow runs
  against fake I/O in the native suite. `HttpTransport` is also tested directly
  with SDK stubs; tests do not include the real credential header.

For a spoken turn, the worker captures WAV, obtains a transcript and checks the
local command allowlist. A local result goes to the UI owner for execution and
can then use Piper to speak the local answer. Unresolved speech goes to Local AI
as **text**, not WAV. A typed turn uses the same local router and otherwise sends
text to Local AI; typed replies do not automatically play sound.

The old backend sources remain under `legacy-s3/services/`. No server
deployment was required for these existing contracts.

## Board and audio defaults

The hosted radio is pinned to C6, SDIO slot 1, CLK18, CMD19, D0–D3 on GPIO14–17,
and reset GPIO54. Compile-time assertions catch accidental changes to that map.
The board's microSD slot uses separate pins; V2 does not mount it yet.

Audio uses the board BSP and esp_codec_dev. Both codecs share the board I2S clock
at 16 kHz, 16-bit stereo. Capture selects channel 0 and writes explicit little-endian
mono PCM into the existing WAV contract; playback duplicates mono into stereo.
Channel ordering must be checked on the physical board.

The desk microphone gain is 30 dB. Voice detection uses three times the quietest
20 ms block before speech is confirmed, bounded between 60 and the configured
ceiling (450 by default). A single tap transient cannot end a turn early.
`PETEY_MIC_CHANNEL`, `PETEY_MIC_GAIN_DB` and `PETEY_CAPTURE_THRESHOLD` can be
overridden in the private header for tuning. Speaker startup restores the saved
level. Jim selected 100% on the physical board.

Requested capture discards the first 100 ms, then records up to eight seconds,
ending after one second of quiet following detected speech. At least 100 ms of
active audio is required before upload. These are bring-up defaults, not measured
room-distance recognition parameters.

Input and output are muted between operations. Microphone disable prevents new
capture and invalidates the current turn. A disabled microphone is a software
control, not a physical disconnect. There is no always-listening or wake-word
mode in this port. Audio stays in a bounded PSRAM buffer and is cleared after a
turn; it is not written to SD or logged.

Settings' speaker check plays a 300 ms tone. Mic check records three seconds and
replays it locally, without HTTP. The expression preview stops the current turn
and never starts audio.

## Service contracts and cancellation

- ASR: authenticated `POST /v1/transcribe`, fixed-length WAV, decimal
  `X-Petey-Request-ID`, matching V1 transcript, maximum 191 printable text bytes.
- Local AI: authenticated V1 JSON with `capabilities: text.reply` and
  `Prefer: respond-async`. Accept a correlated private answer or bounded pending
  acknowledgement. Derive job URLs from the configured origin and validated
  opaque ID; require a stable ID across polls. Attempt DELETE on retirement.
- Piper: authenticated `POST /v1/speak` with bounded plain text; accept fixed-length
  uncompressed PCM16 / 16 kHz / mono WAV, up to 769,024 bytes.

The HTTP adapter refuses redirects, chunked or unknown-length success bodies,
oversized/truncated data, wrong media types and HTTPS without a root CA. The
current private setup uses the existing trusted-LAN HTTP endpoints. HTTPS also
needs valid device time; clock synchronization is not implemented yet.

Stop/new input invalidates the generation immediately. UI updates and playback
reject old results; capture, body transfer, poll waits and playback check their
generation. A socket open/header wait may take its timeout to return, so the next
queued turn can wait for that old call to unwind. Codec reads/writes have a
vendor one-second timeout. Cancellation cannot recall audio already uploaded.

ASR and Piper each have a 12-second HTTP budget. Local AI submission has eight
seconds, polls have three seconds, the overall deferred loop stops after 110
seconds, and job retirement gets one second. Repeated pending responses do not
extend the absolute deadline. Local controls stay on the UI task throughout.

Failure to synthesize or play speech preserves the readable answer. Failure of
ASR/Local AI produces a bounded message and leaves local tools available. An API
health response is not proof that the model inference host is available.

## Sources and reproduction

The port follows the reviewed Waveshare Wi-Fi/audio examples and BSP, the
[ESP-IDF HTTP client API](https://docs.espressif.com/projects/esp-idf/en/v6.0.1/esp32p4/api-reference/protocols/esp_http_client.html)
and [ESP-Hosted](https://github.com/espressif/esp-hosted-mcu).
The radio map was checked against the
[exact-board schematic](https://files.waveshare.com/wiki/ESP32-P4-WIFI6-Touch-LCD-4.3/ESP32-P4-WIFI6-Touch-LCD-4.3-schematic.pdf).
Dependencies are pinned in `main/idf_component.yml` and `dependencies.lock`.

```powershell
.\.venv\Scripts\python.exe tools\host_check.py
.\tools\build.ps1
.\tools\build.ps1 -Profile rev1
.\.venv\Scripts\python.exe tools\live_services_check.py
.\build-host\bin\desktop-host.exe --validate-live-audio
```

The live script uses fixed synthetic test input. It never prints tokens, prompts,
answers, transcripts or headers. Raw response fixtures remain ignored and local;
the shareable summary records status, sizes and timings. `--validate-live` checks
Local AI's answer too, once a live model request succeeds.
