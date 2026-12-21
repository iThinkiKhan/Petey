# Local voice bridge contract

The supplied **DeskDisplay** is the authoritative local bridge implementation:
`../DeskDisplay/src/Voice.cpp`, `../DeskDisplay/bridge/server.py`, and its assistant
documentation (paths relative to the workspace root). Frank's supplied copy calls
cloud providers directly. Petey uses the newer bridge boundary and leaves compute
deployment to Jim.

## Compatible request

```http
POST /voice HTTP/1.0
Authorization: Bearer <configured device token>
Content-Type: audio/wav
Content-Length: <exact bytes>
X-Desk-Activation: tap
X-Petey-Protocol: 1

<RIFF WAV: PCM, 16000 Hz, mono, signed 16-bit little endian>
```

The endpoint path is whatever `PETEY_VOICE_URL` contains; `/voice` is the existing
default. A clip contains at most 128,000 samples / 256,044 bytes including the
44-byte WAV header. Petey only submits speech-containing tap recordings. It
does not enable DeskDisplay's Dave wake protocol or send ambient clips.

`X-Petey-Protocol` is additive; the old bridge ignores it. No provider, model or
cloud credentials belong on the MCU. Conversation/personality/ASR routing stays
on the bridge you implement.

## Compatible response

HTTP 200, fixed `Content-Length`, maximum 2,048 bytes, JSON:

```json
{
  "activation": "reply",
  "transcript": "set tea timer for five minutes",
  "answer": "Timer request received."
}
```

`activation` may be absent for older tap-only bridges; when present it must be
`reply`. Transcript must fit in 191 bytes and answer in 768 bytes. Invalid types,
control characters, overly deep JSON or oversize responses are rejected as a
whole. The initial fonts support ASCII; unsupported UTF-8 glyphs are visibly
replaced, not interpreted as commands or markup.

Whole-phrase transcripts are run through the deterministic device-command
allowlist once. Arbitrary text becomes only the assistant reply. Device commands
never reach the serial maintenance parser. The device applies its own timer
bounds and mode restrictions even if a bridge claims a command was accepted.

## Optional Petey speech extension

Add one field to the normal JSON reply:

```json
{
  "activation": "reply",
  "transcript": "hello",
  "answer": "Hello Jim.",
  "audio_path": "/speech/opaque-id.wav"
}
```

Petey requests that path using the **same origin and bearer token** as its voice
endpoint. Only `/speech/` followed by a bounded simple filename ending in `.wav`
is accepted. Absolute URLs, traversal, nested paths and query strings are rejected.
Redirects are disabled. Serve fixed-length RIFF PCM at **16 kHz / mono / 16 bit**.
Maximum PCM is 768,000 bytes (24 seconds), and the total WAV is bounded to 769,024
bytes including chunk metadata. RIFF size, format, chunk lengths and padding are
checked. Speech failures retain the text reply. Older bridges simply omit the field.

This is a transport extension, not an installed TTS implementation. There is no
Google Translate fallback or cloud request from Petey.

## Speaking answers Petey wrote itself

Most of what Petey says it composed on the board: a timer confirmation, a
refusal, a direction. Those answers never reach a bridge, so `audio_path` cannot
carry them. Petey resolves them itself, in this order, and stops at the first
that produces audio:

1. **The SD phrase library.** `/sdcard/petey/library/speech/<name>.wav`, where
   the name is derived from the answer text by `petey::speech::fileName`
   ([`include/core/SpeechLibrary.h`](../include/core/SpeechLibrary.h)):
   lowercase, every run of non-alphanumerics becomes one `-`, truncated to 40
   characters, then `-` and eight lowercase hex digits of CRC-32 over the whole
   normalized phrase, then `.wav`. `tools/render_speech.py` writes exactly these
   names; the host harness re-derives every one of them from the rendered
   `index.txt` so the two cannot drift apart.
2. **`PETEY_TTS_URL`**, if configured and the LAN is up.
3. **Nothing.** The answer is already on the screen. Silence is the honest
   result and is not reported as a fault.

There is deliberately no phrase table in the firmware. The answer string is the
only key, so adding an answer to the router cannot leave a table stale.

## Optional synthesizer endpoint

Set `PETEY_TTS_URL` to a full URL on your bridge. Blank means Petey speaks only
its pre-rendered phrases, which already covers the whole offline answer set.

```http
POST /v1/speak HTTP/1.0
Authorization: Bearer <configured device token>
Content-Type: text/plain
Content-Length: <exact bytes>
X-Petey-Protocol: 1

Timer started
```

The body is the answer text itself, at most 768 bytes of printable ASCII. There
is no JSON here on purpose: no answer can be malformed by its own punctuation.

Respond HTTP 200 with a fixed `Content-Length` and a RIFF WAV body: PCM,
16000 Hz, mono, signed 16-bit little endian, at most 769,024 bytes including
chunk metadata (24 seconds of PCM). The same RIFF, format, chunk-length and
padding checks as `/speech/` apply, and a rejected body is logged with its
reason rather than failing silently. Connect timeout 2.5 seconds, response wait
6 seconds, body deadline 6 seconds. Cancelling increments the generation and
abandons both the request and any playback already started.

Trim leading silence. Measured on Windows SAPI, an untrimmed phrase carries
about 130 ms of it, and that is latency on every single thing Petey says;
`tools/render_speech.py` cuts it to 15 ms for the pre-rendered library.

## Timeouts, cancellation and auth

Connect timeout: 2.5 seconds; voice HTTP response wait: 45 seconds; JSON body
deadline: 5 seconds. Speech response wait: 4 seconds; body deadline: 6 seconds.
TLS handshake timeout: 8 seconds. Lower-level DNS timing can exceed a socket
timeout, so all requests remain in workers. TLS verification is never disabled.

Cancel or switching to Badge increments a generation. The main task rejects
every response from an earlier generation, including its transcript command.
Pending I²S playback checks cancellation between small blocks. An in-progress
HTTP upload may complete; cancellation does not retract it.

Use HTTP on your trusted LAN or configure a PEM CA for HTTPS. The firmware
requires a token to enable voice. Do not distribute configured firmware binaries.

## Optional telemetry

Set `PETEY_TELEMETRY_URL` to the existing bridge `/telemetry` or another compatible
aggregator. Petey accepts the old v1 homelab/robot object and v2
`services:{up,total,check:"tcp_connect"}` object. Source age must be ≤10 seconds;
display freshness expires at 15 seconds including that age, or on disconnect.
Telemetry uses the same configured bearer token/CA. There is no robot-control API.

## Contract fixture

```powershell
$env:PETEY_TEST_TOKEN = '<a test token of at least 24 characters>'
python tools/mock_bridge.py --bind <PC-LAN-IP>
```

This optional process returns a labeled fixed text reply and a brief PCM test
tone. It does no transcription. `--transcript "set timer 5 seconds"` deliberately
tests a device command. With no transcript argument, it causes no device command.
The automated fixture tests use a temporary loopback listener and shut it down.
