# AI host integration — 2026-09-14

**2026-09-30 update:** The isolated
[Petey Piper service](../services/petey-tts/README.md) is active on AI host at
port 8003. The board's ignored `Secrets.h` points `PETEY_TTS_URL` to it. An
authenticated sample returned 16 kHz mono PCM, and Jim confirmed clear,
audible playback from Petey after speech peak limiting. The statements below
that TTS was blank describe the original September 14 checkpoint.

The real Local AI service runs in **the local AI host,
192.168.1.23:8000**. The service already existed when inspected; it was an early
text adapter, not the Petey simulator. Its reviewed source is now also in
[`services/local-ai-service`](../services/local-ai-service/). Deployed and local Python source
hashes matched at that deployment, recorded in
`evidence/ai-host-inspection/petey-local-ai-deployed.sha256`. The local source now also
contains the [September 15 deferred extension](LOCAL_AI_DEFERRED.md), now deployed
and live-verified. All three live application source hashes match the local
source in `evidence/deferred-device-20260915/server-source-check.json`.
The original deployed hashes and measurements below describe September 14.

| Component | Observed location and role |
|---|---|
| Local AI application | `/opt/local_ai/app/{main,petey,inference}.py` |
| Process | `local-ai-service.service`, user `localai`, existing venv, Uvicorn port 8000 |
| Configuration | `/etc/local_ai/local_ai.env`; existing token and model routes retained |
| Database | Existing PostgreSQL listener and database health code; personal memory is not yet wired into interactions |
| Inference resource | `http://192.168.1.87:8080`; llama.cpp router with configured fast/deep models |
| Simulator | `tools/local_ai_simulator.py`; separate loopback test fixture, no production role |

## Working contract

- `POST /v1/interactions`: authenticated V1 text requests and correlated private
  semantic replies. Petey's ignored `Secrets.h` now points here.
- `GET /health`: authenticated API readiness and `text.reply` capability. This is
  API readiness, not a promise that a model is loaded or able to answer.
- `GET /telemetry`: authenticated V3 observation for **category 7, Local AI, only**.
  The detail explicitly says `Text API ready; compute not checked`. No Proxmox,
  storage, backup, network or other service health is fabricated. Missing
  categories keep Petey's existing unavailable/cached semantics.
- Local AI's text service still rejects WAV interactions with HTTP 415. An isolated
  [Petey LAN recognizer](../services/petey-asr/README.md) now accepts authenticated
  WAV on port 8002 and returns Petey's V1 transcript contract. Petey's current
  board image points `PETEY_TRANSCRIBE_URL` there. An isolated
  [Piper synthesizer](../services/petey-tts/README.md) now serves
  `PETEY_TTS_URL` on port 8003. Recognized words reach Local AI as deferred text
  requests; a recording without a transcript still follows the audio fallback.

The adapter now authenticates before reading JSON, requires fixed-length bodies
up to 1,024 bytes, rejects coercible IDs/versions and extra fields, and accepts
1–191 printable ASCII input bytes. Validation errors do not echo private input.
Replies are converted to printable ASCII/newline and bounded to 768 characters
and 2,048 JSON bytes, with a fixed Content-Length.

There are at most two concurrent inference calls in this single-worker service.
Busy requests fail immediately. A shared six-second model deadline and a
6.5-second adapter budget fit inside the firmware's eight-second HTTP wait.
The existing deep-to-fast resource fallback remains, sharing that deadline.
Plain-text requests disable model thinking and cap output at 192 tokens using
the [llama.cpp request interface](https://github.com/ggml-org/llama.cpp/blob/master/tools/server/README.md).
The application neither grants model tool execution nor claims personal-memory
retrieval that has not happened.

Cold model loads and long answers can still exceed the synchronous budget. They
return 503 while Petey keeps its local tools available. A bounded asynchronous
interaction protocol is the next step for deeper work; extending socket waits
alone would not provide the desired interaction experience.

## Evidence and recovery

The previous service produced no response within an 18-second test window. The
staged implementation returned a real model answer in 4.472 seconds, and the
deployed LAN endpoint returned HTTP 200 in 4.172 seconds. The latter included a
235-byte fixed-length, correlated, private reply that passes the actual C++
firmware parser. These are individual measurements with a loaded model, not a
latency guarantee or an acoustic test.

- 13 service tests passed inside AI host's existing venv. They use an in-process
  HTTP transport and mocked inference, without accessing personal memory.
- 222 native firmware/actual-LVGL host checks and 15 simulator HTTP tests passed.
- All 42 reviewed interaction, experience and Badge screenshot baselines matched.
- Configured `petey` firmware compiled successfully. Firmware binaries and
  `Secrets.h` contain credentials and remain local; no distributable was updated.
- The configured firmware was pushed over the existing OTA path from
  `192.168.1.162`; final device diagnostics confirm boot in slot `app1` on COM34.
  AI host logs show HTTP/1.0 telemetry requests from `192.168.1.176` returning 200.
  Device diagnostics independently show received telemetry with advancing age.
- The first on-device text request failed during a cold model start. The next
  request progressed from `Asking Local AI` to `Reply`, generation 4, with 183 answer
  bytes. Server logs confirm real interaction HTTP 200 responses from Petey.
- On the physical board, a local `calculate 12 * 8` request superseded an active
  Local AI turn, produced a two-byte reply, and remained unchanged after the old
  remote request completed. Diagnostics log states and sizes, not conversation
  content. The on-screen keyboard/touch path itself was host-tested, not manually
  operated during this check.
- `evidence/ai-host-inspection/` contains before/deployed source hashes, build
  and test logs, real synthetic-question HTTP responses and latency metadata.
- `tools/fixtures/ai-host/` holds the nonpersonal captured responses used by
  offline firmware parser regression tests.

Before deployment, original source hashes were checked to avoid overwriting
concurrent edits. Only `petey.py` and `inference.py` were replaced. Original
files remain at `/opt/local_ai/backups/petey-20260914-S7HbCr`; the database, service
unit, credentials and inference host configuration were not replaced.

To restore the adapter on AI host if needed:

```sh
cp -a /opt/local_ai/backups/petey-20260914-S7HbCr/petey.py /opt/local_ai/app/petey.py
cp -a /opt/local_ai/backups/petey-20260914-S7HbCr/inference.py /opt/local_ai/app/inference.py
systemctl restart local-ai-service
```

The workstation's previous Petey configuration is retained under ignored
`.host/secrets-before-local-ai.h`. No SSH permissions were changed: inspection and
deployment used the existing authenticated Proxmox console. Temporary transfer
listeners closed after delivering the source, existing token and test evidence.

The physical diagnostics also captured intermittent I2C write errors and bus
recoveries around boot. Later samples showed a functioning UI loop and no display
fault, but this does not establish electrical reliability. The diagnostic records
are retained; no sensor/radio recovery settings were changed to conceal the issue.

## Next integration steps

1. Finish physical touch/Type, local timers during inference, stale telemetry
   after disconnect, and Badge validation; investigate the captured I2C errors.
2. Complete the remaining physical touch checks for the deployed
   [bounded deferred protocol](LOCAL_AI_DEFERRED.md), preserving request generations
   and cancellation throughout the firmware and service.
3. Install and validate an ASR resource behind Local AI's canonical `/v1/transcribe`
   contract. Do not treat the text inference router as an audio recognizer.
4. Connect deliberate Local AI memory/resource retrieval and real homelab collectors.
   Then add local category detail views with explicit observation context.

