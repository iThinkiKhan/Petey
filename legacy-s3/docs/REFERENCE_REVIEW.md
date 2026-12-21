# What Petey takes forward

Reviewed the supplied `Frank 3.0` and `DeskDisplay` implementations before choosing
Petey's structure. They are references, not runtime dependencies.

## Frank 3.0 actually contains Frank OS v4.3

The directory label and source banner differ. Its `src/main.cpp` implements an
ESP32-S3 with an ILI9341, XPT2046 resistive touch, INMP441 microphone and MAX98357
speaker amplifier. It draws a landscape robot face with moving pupils, blinking,
state colors, a thinking expression, animated speaking mouth and breathing halo.
Tap/long-press/double-tap gestures control recording, menus and interruption.

It captures 16 kHz mono WAV, measures room noise, triggers on audio energy, applies
a silence timeout, and discards clips with little activity. Separate brain and
robot FreeRTOS tasks handle network requests and UI/audio work. It retains six
conversation pairs with a 30-minute idle session timeout, several personality
prompts, selectable providers and provider-specific models. The source sends
requests directly to Gemini, OpenAI and Anthropic; TTS uses `connecttospeech`
with a Google Translate endpoint fallback.

**There is no local bridge in the supplied Frank folder.** No missing protocol
was invented. Petey's bridge compatibility comes from the newer DeskDisplay
copy, which includes both device transport and host implementation.

Useful behaviors: a recognizable companion, state feedback, interruptibility,
silence-delimited speech, conversational context and personality owned by a future
bridge. Petey reimplements the expressive face in LVGL and moves provider/model
selection and conversation memory off the MCU. The old global state, cloud-key
model, megabyte JSON/base64 construction, hardcoded touch calibration and
blocking calibration/join at boot are discarded. Noise-triggered upload is not
enabled in the first Petey build.

## DeskDisplay

This is a landscape 320×240 touch desk console on the same earlier ILI9341/XPT2046
class of hardware. It has clock/date, live Wi-Fi signal history, homelab and
Gladiator status, a labeled simulated showcase, four named timers, a stopwatch,
public SOIT display with QR, remembered public mode and a confirmed return to desk.
Its touch stack calibrates and transforms raw resistive samples. A 320×24 stripe
canvas hashes changed bands to reduce slow SPI writes. Those are sound solutions
to the old display, not requirements of the 3.5B.

Its `Network.cpp` already isolates HTTP/DNS/TLS work from the UI using a snapshot
queue, bounded payloads, retries and source-age checks. `Telemetry.h` accepts v1
homelab/robot data and v2 TCP-service-monitor data. Old readings expire instead
of looking live. Its development tools include serial smoke tests, controller
memory captures, isolated electrical probes and calibration tests. The validation
notes explicitly distinguish electrical samples, controller captures and physical
user confirmation; Petey preserves that distinction.

The voice worker captures 16 kHz WAV and calls a local bearer-authenticated
`POST /voice`. It handles tap requests and a special Dave wake protocol, recording
up to 8 seconds with preroll for wake detection. `/health` must advertise
`wake_protocol: 1` before ambient clips are sent for server-side phrase detection.
This is not an on-device wake-word model. The code has no speaker output.

`bridge/server.py` transcribes with faster-whisper, accepts exact activation
phrases, recognizes local device commands, routes general prompts to a selected
local API, and only calls a separately enabled cloud backend after explicit
`ask cloud`. It keeps provider-separated conversation histories and exposes
authenticated health, telemetry and service snapshots. `desk_tools.py` adds:

- Finite, configured TCP service checks; TCP success is not application health.
- Optional SQLite notes/tasks with bounded entries and explicit commands.
- A constrained arithmetic evaluator that does not evaluate arbitrary code.

Those compute-host features stay available as reference code for Jim's future
bridge. Petey does not provision a server, database, model, cloud provider,
background service or firewall rule.

## Reuse decisions

| Area | Decision in Petey | Why |
|---|---|---|
| Frank expressions / personality | Reimplement with LVGL eyes, mouth, state color and motion | Preserve identity, fit portrait hardware |
| FocusTimer / TimerBank / Stopwatch | Reuse the small platform-independent classes | Wrap-safe elapsed time, proven bounds, four shared slots |
| Spoken command parsing | Adapt existing whole-phrase allowlist | Device commands stay deterministic; no serial/shell passthrough |
| Voice HTTP protocol | Preserve tap WAV, bearer token, transcript/answer and bounds | Existing bridge compatibility, future compute independent |
| Voice responses | Add optional same-origin 16 kHz WAV fetch | Native speaker support without cloud TTS on the badge |
| Network worker pattern | Reimplement snapshot ownership / retry / deadline pattern | Responsive UI with Wi-Fi unavailable |
| Telemetry contract | Adapt strict v1/v2 parsing and freshness | No invented live readings |
| Public page and QR | Expand into Badge personality using shared services | Portability becomes part of the companion |
| Bright yellow/cyan dark theme | Evolve into amber/cyan portrait LVGL screens | Familiar technical character, larger controls |
| XPT2046 calibration | Discard | Capacitive AXS touch is already in panel coordinates |
| Stripe hashing / low SPI clock | Discard | Native QSPI at 32 MHz, one full-screen PSRAM frame; measured, see ARCHITECTURE.md |
| INMP441/MAX98357 pin mapping | Discard | ES8311 clocked codec and onboard amplifier |
| Fixed bench static IP | Discard | Separate DHCP desk/event Wi-Fi profiles |
| Always-on Dave wake upload | Defer | Tap-first bridge boundary; no ambient upload required |
| Serial electrical diagnostics | Replace with new status and bring-up plan | Old wiring/GRAM tests cannot validate this board |

## Duplicates and old assumptions

Both projects manage Wi-Fi, clock/system state, recording, gestures, status colors,
and assistant control. Petey consolidates these in shared services. It has one
timer bank and one LVGL owner across both personalities. It does not keep two
main loops, two Wi-Fi connections, or parallel sets of public/private drivers.

The two supplied configurations target hand-wired 240×320 panels rotated to
landscape. Native USB and earlier UART pin assumptions also differ. No old GPIO
assignments, touch calibration values, static IPs, secrets or claimed bench-test
results are transferred to the new firmware.

The resulting structure stays small enough to follow: ordinary service classes,
bounded copied snapshots, and one application controller. There is no plugin
loader, generic event bus, DI framework, or speculative enclosure/cradle logic.
