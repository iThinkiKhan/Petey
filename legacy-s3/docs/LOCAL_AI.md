# Petey ↔ Local AI V1 client contract

**Live integration:** AI host (CT 108, `192.168.1.23:8000`) now serves authenticated
text interactions and its own V3 API-health observation. See [deployment and
verified limits](AI_HOST.md). Speech/transcription and the wider homelab
collectors below remain contracts or simulator capabilities, not live services.

**New source, rollout pending:** [deferred text replies](LOCAL_AI_DEFERRED.md) add
optional HTTP 202 acknowledgement and bounded authenticated polling/cancellation.
The local adapter has completed a real 24-second inference request. This extension
is installed on Petey; deployment to CT 108 remains pending.

Petey attempts local reflexes, known command grammar and its small reference set
first. A complex text request enters `Asking Local AI` immediately, with controls still
active. The text client has a 15-second acceptance deadline, extended to 120 seconds
from the original start only after a valid deferred acknowledgement. Request generations
invalidate cancelled, superseded and late responses. Badge Mode cannot initiate
private requests or accept private replies. The voice worker has finite recognition,
routing and network waits while retaining ownership of the original recording.

## Optional text endpoint

Set `PETEY_LOCAL_AI_URL` in the existing ignored secrets header to the full
`/v1/interactions` URL. It defaults to blank. Authentication uses the existing
`PETEY_BRIDGE_TOKEN`; HTTPS uses `PETEY_ROOT_CA`, validates certificates, and does
not follow redirects. No credentials were changed by this work.

```json
{"version":1,"request_id":7,"capabilities":"text.reply","text":"A question requiring Local AI"}
```

Requests contain at most 191 text bytes. Response: HTTP 200, fixed Content-Length,
at most 2,048 bytes of JSON. This V1 display supports printable ASCII and newline
in reply text; the current LVGL font set is not a multilingual text renderer.

```json
{"version":1,"request_id":7,"kind":"answer","privacy":"private","text":"A semantic answer."}
```

Text is at most 768 bytes. `request_id` must match the pending request. `privacy`
is explicitly `public` or `private`. Remote `actions` and `screen` keys are rejected
by this consumer, because it has not advertised those capabilities. Local AI chooses
its own compute/model/tool routing. It never owns Petey's screen layout or personality.

`audio_path` is an optional same-origin `/speech/...wav` semantic attachment. Its
syntax is checked. The text worker does not play it; the voice worker supports it
for semantic Local AI and legacy replies using the WAV extension in `BRIDGE.md`.

## Canonical speech input

The voice worker now uses the unmodified recording as an `audio/wav` body,
signed PCM16, 16 kHz, mono, 100 ms to eight seconds / at most 256,044 bytes. Headers:

```text
X-LocalAI-Request-Id: 7
X-LocalAI-Capabilities: text.reply,audio.wav
```

Optional `PETEY_TRANSCRIBE_URL` accepts that same WAV and metadata before deeper
escalation. It must return HTTP 200, fixed Content-Length and at most 2,048 bytes:

```json
{"version":1,"request_id":7,"kind":"transcript","text":"set timer five minutes"}
```

`text` is 1–191 printable ASCII bytes. The request ID must match; `answer` and
`actions` are rejected. Petey routes that transcript through its local handlers
and sends the original WAV to Local AI only if needed. The simulator exposes
`/v1/transcribe` with an explicitly synthetic command and original WAV hash.
See [interaction ownership and the legacy bridge exception](INTERACTIONS.md).

The recording remains owned by the capture session until submission/terminal
completion or explicit cancellation. Transcription may aid local routing, command
recognition, retrieval or display, but never replaces the original waveform. AFE
and recognition operate on a separate view/copy. Do not write private recordings
to SD by default. The voice worker preserves the WAV through the shared router's
decision and any Local AI submission, then clears it on terminal completion/cancel.

The simulator accepts this richer audio contract and returns `original_sha256` as
test evidence that all recording bytes arrived. This digest is test metadata,
not an authentication mechanism or a personal-memory store.

## Telemetry and notifications

GET `/telemetry`, HTTP 200, fixed-length JSON up to 6,144 bytes:

```json
{
  "version":3,
  "items":[
    {"id":0,"health":"healthy","detail":"3 / 3 nodes; CPU 24%","percent":24,
     "observed_at":1789300000,"age_ms":1000}
  ]
}
```

IDs: 0 nodes, 1 guests, 2 NAS, 3 Internet, 4 LAN, 5 services, 6 backups, 7 Local AI.
No duplicates; maximum eight categories. Missing categories retain their last
observation and age naturally. `health`: `healthy`, `warning`, `failed`, `unknown`.
Detail is at most 71 printable ASCII characters. `percent` is optional and 0–100.
Observation time is positive Unix seconds; age is 0–604,800,000 ms. The collector
must preserve upstream age rather than retimestamping stale input as fresh.

An optional `notifications` array may accompany telemetry. GET `/notifications`
is also exposed by the simulator; production currently consumes the bundled array.

```json
{"notifications":[{"id":"backup-1","source":"Backup service","timestamp":1789300000,
"expires":1789303600,"severity":"warning","read":false,"privacy":"private",
"text":"Backup needs attention."}]}
```

At most eight active notifications; ID/source up to 32 characters, text up to 112,
expiry within seven days of timestamp. Severity uses the health vocabulary. Invalid
or missing privacy is rejected. Expired items are ignored; future timestamps are
rejected against the synchronized device clock. Overfull insertion fails atomically
instead of evicting an unread notification. Duplicate IDs preserve local read state.

## Simulator

```powershell
$env:PETEY_TEST_TOKEN = 'a-disposable-test-token-at-least-24-characters'
python tools/local_ai_simulator.py --port 8766
```

The default bind is loopback. A deliberately chosen LAN bind is available through
`--bind`. This is a development fixture, never an installed background service.
It logs neither credentials nor speech and persists no personal input.

Use `/v1/interactions?scenario=fast|slow|failed|personal|audio|malformed|long`.
`--delay` controls the slow response, bounded to 20 seconds. Telemetry supports
`?scenario=warning` or `stale`. `/speech/fixture.wav` supplies a generated tone;
it is not TTS. `/health` declares fixture status. All personal/homelab content is
synthetic. `--export evidence/local-ai-fixtures` writes deterministic contract files
that the C++ harness consumes, without starting a server.
