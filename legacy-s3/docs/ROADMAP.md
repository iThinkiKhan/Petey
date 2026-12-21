# Follow-through after first hardware validation

> **Superseded direction, 2026-11-08:** the original S3 board broke and a P4/C6
> replacement is on order. Use [Desktop overhaul](DESKTOP_OVERHAUL.md) for the
> active roadmap. This page retains the earlier S3 and wearable plans as history.

Current priority and verified integration status: [Local AI on AI host](AI_HOST.md).
Real text replies, Local AI API telemetry and physical request supersession are now
verified. The [asynchronous extension](LOCAL_AI_DEFERRED.md) is implemented and locally
verified; deployment and physical validation remain. Next are actual ASR, deliberate memory
retrieval, richer collectors and the remaining electrical/touch validation.

## First: make this build comfortable on the actual 3.5B

1. Flash and verify touch release, all edges, LCD colors and scan-to-QR readability.
2. Record/play a short local phrase; tune ES8311 gain and the silence threshold.
3. Run simultaneous UI/radio/audio tests and measure internal heap low-watermarks.
4. Validate charging telemetry, RTC retention, battery dimming and USB transitions.
5. Tune refresh/DMA behavior from measured frame time and touch latency.

## Then: daily usefulness

- Connect Jim's compute host to the existing tap protocol plus optional TTS.
- Keep personality, notes/tasks, calculations and deterministic skills on Petey;
  route ASR, deeper reasoning, memory retrieval and collectors through Local AI.
- Add a notification feed with source-age/expiry and public/private classification.
- Add a bounded timer duration picker and user labels on touch; spoken timers
  already cover 1 second through 24 hours.
- Extend the desk tools from actual daily use, rather than filling a menu with stubs.

## Portable refinements

- Measure battery runtime and size power profiles from measurements.
- Let the user opt into lower animation/scan rates on battery.
- Consider display sleep and MCU light sleep; persist real deadlines before deep sleep.
- Add event-specific project text/images via a bounded SD asset loader.
- Bring in real Gladiator/Nightrider demos only after their protocols and firmware
  are available. Current pages are conversation starters, not invented integrations.
- Add BLE/ESP-NOW badge exchanges with an explicit bounded message schema and
  discovery window; do not couple discovery to the UI implementation.
- Try a small motion game after orientation and responsiveness are characterized.

## Deliberately open

No enclosure, lanyard placement, cradle wiring, automatic mode switching,
camera pipeline, microphone wake model, over-the-air updater or expansion sensor
is assumed. `Mode`, hardware snapshots and shared peripheral ownership leave
room for these without splitting Petey into separate applications.
