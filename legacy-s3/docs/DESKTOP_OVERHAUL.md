# Petey desktop overhaul

Recorded 2026-11-08. Status: product direction and migration brief; no P4 firmware
was built at the time of this brief. Implementation now lives in
[Desktop Assistant V2](../../README.md), the separate
version folder explicitly requested by Jim later on 2026-11-08. See its port
status for current build evidence; physical validation awaits the board.

## Jim's decisions

- The original board broke; the replacement has been ordered and has not arrived.
- Petey becomes a desktop assistant. Drop the badge role.
- The priority is **a voice companion with useful desk tools**.
- Purchased listing: [Amazon B0GQQDZ6DQ](https://www.amazon.com/dp/B0GQQDZ6DQ).

The remaining experience and implementation choices below are proposals. They
do not imply that the replacement is connected or that any feature has passed
hardware testing.

## Replacement hardware

The listing identifies an ESP32-P4/ESP32-C6 board with a 4.3-inch 480 x 800
touchscreen and audio input/output. Its description appears to match the
Waveshare **ESP32-P4-WIFI6-Touch-LCD-4.3**. Confirm the manufacturer, model and
revision on arrival before selecting firmware.

Waveshare documents a MIPI-DSI/ST7701 display, GT911 touch, ES8311 speaker codec,
ES7210 input with dual microphones, 32 MB PSRAM and 32 MB flash. Its ESP32-C6
provides wireless connectivity to the P4 over SDIO. These are the expected board
resources, not measurements of Jim's unit.

Sources: [official hardware documentation](https://docs.waveshare.com/ESP32-P4-WIFI6-Touch-LCD-4.3),
[official source and examples](https://github.com/waveshareteam/ESP32-P4-WIFI6-Touch-LCD-4.3).

Waveshare recommends ESP-IDF for this board. The repository currently distinguishes
Rev1.3 and Rev3.x IDF configurations; its Arduino 3.3.11 profile requires silicon
Rev3.1 or newer. Read the actual chip revision before picking that profile.
Use the exact board's BSP and hosted-radio example as the starting point.
Do not reuse the S3 pin map, partition table or upload target.

## Proposed daily experience

Petey should feel like a companion sitting on the desk. His face and voice are
the main experience; tools are quick actions within reach.

Use **800 x 480 landscape** as the first layout to prototype. Keep orientation
as a software/layout choice until the physical panel and enclosure can be tried.

- **Home:** large expressive face, clock/date, current timer or next reminder,
  and a short service-status indication. Tap Petey to talk. Keep keyboard input,
  microphone enable/disable, speaker volume and Stop easy to reach.
- **Conversation:** show the recognized words and readable reply alongside the
  face. Distinguish Listening, Transcribing, Thinking and Speaking. A new turn
  supersedes the previous one; Stop prevents late replies from resuming playback.
- **Tools:** named timers, stopwatch, focus sessions, quick notes, reminders and
  calculations. Touch and spoken commands invoke the same local actions.
- **Settings:** network, audio, brightness/night behavior and service diagnostics.
  A muted speaker and a disabled microphone have separate, visible states.

Keep Home calm between interactions. A timer completion or reminder can ask for
attention without displacing an active conversation. Homelab status can remain
an optional glance or tool; it does not define the home screen.

Begin with **tap-to-talk and half-duplex audio**: listen, then speak. Dual
microphones alone do not establish room-distance recognition, acoustic echo
cancellation or interruption by voice during playback. Evaluate wake word and
hands-free follow-up only after measuring the actual audio path. Touch Stop
should interrupt playback in the first usable version.

## What to carry forward

The existing implementation already has substantial desk behavior. Reuse it
selectively in this canonical project instead of creating another full copy.

| Existing source | Decision for the desktop version |
| --- | --- |
| `include/core/Companion.h`, `src/ui/DeskFace.cpp` | Carry forward Petey's moods and expression behavior; redesign composition and sizing. |
| `include/core/InteractionPipeline.h`, `AssistantCommand.h`, `SpeechCommands.h` | Preserve shared input routing, local tools and correlated cancellation; remove badge dependencies. |
| `include/core/TimerBank.h`, `FocusTimer.h`, `Experience.h` | Reuse relevant deterministic behavior after isolating it from the old aggregate model. |
| `LocalAiProtocol.h`, `TranscriptProtocol.h`, `BridgeProtocol.h`, `Wav.h` | Preserve existing service contracts and input bounds; separate transport from Arduino APIs. |
| `PersistentState.h`, `Storage.h` | Review and version the desktop schema; retain useful notes/reminders without carrying event state into it. |
| `services/local-ai-service`, `services/petey-asr`, `services/petey-tts` | Reuse the LAN service architecture; verify deployed versions and availability before integration. |
| `tools/host_check.py`, protocol fixtures and core checks | Retain useful behavior/contract coverage. Give the desktop layout new visual baselines. |

These headers are reuse candidates, not all independently portable modules.
For example, the current companion and interaction code depend on `Model`,
whose settings include Desk/Badge mode and event policy. Extract the desired
behavior rather than importing that entire mode system into the new app.

## What to rebuild or retire

Rebuild the display/touch driver, audio capture/playback, hosted wireless
transport, SD mounting, power observations, startup, persistence integration
and firmware update path around the P4 BSP and ESP-IDF. Retain useful concurrency
rules: one LVGL owner, workers for blocking I/O, bounded queues and explicit
ownership of audio buffers.

Redesign the UI for the larger desktop display. The S3's full-screen QSPI refresh
workarounds and byte-swap settings describe its old panel; they are not P4 tuning
parameters. Select LVGL and its display adapter together from a working P4
example, then port widgets against that API rather than forcing the old LVGL 8
configuration onto a different display stack.

Retire Badge/Desk mode switching, public identity and contact QR pages, event
Wi-Fi policy, Halloween/trick-or-treat behavior, badge scans and wearable motion
behavior from the desktop product. Keep older sources and evidence as history
until the replacement has feature parity for the desk behavior Jim wants.

Assume USB-powered desk use initially. Do not carry over AXP2101 battery readings,
long-press power behavior, IMU presence or RTC behavior from the broken board.
Describe unsupported observations as unavailable.

## Voice and compute boundary

Preserve the existing split:

1. Petey captures bounded audio and sends it to the LAN transcription service.
2. Recognized text reaches the shared local command router.
3. Local tools execute on Petey. Unresolved conversational text reaches Local AI.
4. Replies appear on screen; the LAN Piper service supplies spoken output.
5. Cancellation/generation checks apply throughout, including queued playback.

The P4 is the interface and local-tool processor. Deeper model inference and
conversation memory belong on the compute host. Memory retrieval and multi-turn
conversation continuity need explicit backend support; do not label them working
because the face can show a reply. Preserve existing service contracts for the
first port, then version them deliberately if streaming or longer conversations
require changes.

The historical record supports real Local AI text replies and speaker playback.
The last README still lists a command spoken into Petey's physical microphone
as an outstanding end-to-end test. LAN service deployment records are historical,
not a current health check. The overhaul must establish the whole acoustic path.

See [AI host history](AI_HOST.md), [ASR](../services/petey-asr/README.md),
[Piper TTS](../services/petey-tts/README.md) and [deferred requests](LOCAL_AI_DEFERRED.md).

## Implementation milestones

| Milestone | Work | Acceptance evidence |
| --- | --- | --- |
| 1. Before arrival | Prototype desktop Home/Conversation/Tools, isolate reusable core logic, review exact P4 examples and choose a revision-aware build configuration. | Rendered layouts, local tool/contract checks and a reproducible build when a toolchain is established. Hardware results remain pending. |
| 2. Board bring-up | Identify model/chip revision; preserve recovery information; prove display colors, touch mapping, speaker, microphones, hosted Wi-Fi and SD separately. | Recorded board identity, dependency versions, boot logs, touch-edge checks and a real recorded/playback clip. |
| 3. First useful companion | Join the existing LAN services to the new audio and UI path; port timers, notes and calculations; implement cancel, mic disable and service failure states. | Speak a local timer command, ask a real question and hear its answer, cancel work mid-turn, and use local tools with services offline. |
| 4. Daily reliability | Durable reminders/notes, clock recovery, restart behavior, dim/night settings, update/recovery and long-running use. | Reboot and network-recovery checks, overlapping timer/voice use, and measured memory/touch/audio behavior over a desk session. |
| 5. Optional hands-free work | Evaluate wake word, voice activity detection, echo handling and conversation continuity. | Actual false-trigger, recognition and playback-interruption measurements in Jim's room. |

For reminders and timers, define restart semantics before implementing persistence:
save deadlines when time is trustworthy, show overdue items after reboot, and
report uncertainty when clock validity is missing. The old countdowns reset on
reboot; durable desktop timers are new work.

## Current checkpoint

At the planning checkpoint, the product direction and migration plan were recorded. Existing S3 firmware,
credentials, service deployments and hardware evidence have not been altered.
No new toolchain installation, firmware build, hardware probing or flashing was
performed for this brief. The subsequent implementation is tracked in
[the V2 port status](../../docs/PORT_STATUS.md).
