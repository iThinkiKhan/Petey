# Petey architecture

Arduino 3.3.11 on ESP-IDF 5.5, built with pinned PlatformIO/pioarduino, provides
the peripheral APIs. LVGL 8.4 is a deliberate choice: the official Type B source
includes a working LVGL 8 path, and this version has the required controls,
software rendering, QR generation and modest footprint.

```mermaid
flowchart TD
  Touch[AXS capacitive touch] --> Display[Display / LVGL owner]
  Display --> UI[Desk and Badge pages]
  UI --> Actions[Bounded action queue]
  Serial[Bounded USB console] --> App[App / shared state]
  Actions --> App
  App --> Timers[Four timers + stopwatch]
  App --> Preferences[NVS settings]
  App --> Network[Wi-Fi / diagnostics / telemetry worker]
  App --> BLE[Lazy BLE worker]
  App --> Voice[Voice worker + ES8311 audio]
  App --> Sensors[PMIC / IMU / RTC / SD worker]
  Network --> Snapshots[Copied value snapshots]
  BLE --> Snapshots
  Voice --> Snapshots
  Sensors --> Snapshots
  Snapshots --> App
  App --> UI
```

## Ownership

| Owner | Responsibilities | Communication |
|---|---|---|
| Arduino application task | LVGL, display, touch, timer ticks, mode, local commands | UI action ring, 12 entries; no remote strings become console commands |
| Network worker | Wi-Fi association, scans, network checks, telemetry HTTP | One-slot value snapshot; atomic profile/scan/check requests |
| BLE worker | Lazy NimBLE initialization; finite passive observation | One-slot snapshot; atomic request |
| Voice worker | Codec, I²S channels, capture, bridge request, optional TTS | One-slot snapshot; atomic request, permit and generation |
| Peripheral worker | PMIC polling, IMU samples, RTC, optional SD mount | One-slot hardware snapshot |

All LVGL objects are created, updated and deleted on one task. Workers never
touch widgets. No shared mutable Arduino `String` crosses a worker boundary.
The I²C bus has one recursive mutex around complete multi-transaction operations;
touch only waits briefly and returns released if it cannot obtain a sample.

The main application loop does not connect sockets or read audio. It draws the
initial page before starting optional services and never waits for USB or Wi-Fi.
The UI action ring defers mutations until after LVGL callbacks return, so a
button cannot delete its screen in the middle of dispatch.

## Memory and rendering

- One 320×480 RGB565 frame in PSRAM: 307,200 bytes. Every flush writes the whole
  screen. Partial stripes in internal SRAM render roughly a thousand times
  cheaper and were tried on the board, but this panel tears the top of the
  screen on any window that is not the entire display, as arbitrary rectangles
  and as full-width row bands, at 80 MHz and at 32 MHz alike. Waveshare ships
  their LVGL example with `DIRECT_RENDER_MODE` defined, so one full-screen
  window is the only shape their QSPI driver is ever exercised with. Do not
  reintroduce partial refresh without a panel in front of you.
- `LV_COLOR_16_SWAP` produces big-endian RGB565 directly, so the flush calls
  `draw16bitBeRGBBitmap` and the transfer is a plain DMA of the frame rather
  than a per-pixel CPU byte swap into a staging buffer. Arduino_GFX finishes the
  transfer before `lv_disp_flush_ready`; a separate sampler queues touch changes
  through it. This is not asynchronous double buffering.
- LVGL's blend and fill loops are pinned in IRAM via `LV_ATTRIBUTE_FAST_MEM`,
  and the image is built at `-O2`. Because the panel forces a whole-screen
  repaint on every change, those loops are the frame time: measured on the
  board, they took the repaint from 119 ms to 65 ms for about 16 KiB of
  internal RAM.
- A fixed 128 KiB LVGL TLSF pool in PSRAM, allocated and checked before `lv_init`.
  Host builds use LVGL's static pool and retain memory accounting.
- One lazy PSRAM audio allocation, 769,024 bytes: reused for capture or a bounded
  speech response, rather than base64 or additional whole-response copies.
- Fixed worker snapshots, 12 AP rows, 8 BLE rows, maximum 40 retained NimBLE results.
- Fonts and generated shapes/QR are compiled into flash. No SD card is required.

Touch is sampled on its own task every 8 ms and face/state updates run at 10 Hz.
No redraw is requested for unchanged text, and the face pushes only the eye,
pupil, mouth and colour values that actually changed, because LVGL invalidates
on every style write even when the value is identical. That matters more here
than anywhere else: one unnecessary style write repaints all 153,600 pixels.

All six board peripherals reach the I²C bus through `I2cBus`, including the
sensor libraries, which are given callbacks rather than `Wire`. Every transfer
checks each step and abandons rather than issuing a receive for a write that did
not happen, every outcome is counted, and a sustained run of failures rebuilds
the controller, which is the only thing that clears the wedge it latches. The
maintenance console can isolate the bus at runtime — `sensors`, `recover`,
`radio`, `sensorms`, `touchms` and `settleus` — which is how the faults in
VALIDATION.md were attributed. `help` lists them.

Measured on a board rather than inferred, via the serial `status` command, which
resets its peaks on every report so each reading describes the interval just
measured: a whole-screen repaint costs about 65 ms, of which about 34 ms is the
QSPI transfer, and the screen repaints under one time per second while idle.

## Modes and power

`Mode` selects UI/navigation and policy; it does not duplicate services.
Changing mode cancels the voice generation, changes microphone permission,
clears private reply/notice state, and remembers the mode after a short write
debounce. A touch confirmation protects accidental Badge-to-Desk transitions;
it is not an authentication lock. The maintenance console can explicitly switch.

Timers continue across modes; Badge suppresses their alerts and sound. Both
personalities share the same network profile, but Setup can explicitly switch
between desk and event credentials. This avoids assuming how a cradle or power
source maps to a network.

Brightness policies are a pure function of mode, settings, activity and valid
PMIC observations. Badge dims; Desk dims and later blanks the backlight. The
first touch after blanking wakes without dispatching a hidden button. The MCU,
RTC and timers stay active; this is not deep sleep. A future sleep policy must
preserve countdown deadlines before shutting down the CPU.

## Voice lifecycle

Disabled / Idle → Listening → Processing → optional Speaking → Reply, with Error
and cancellation paths. Only the voice worker touches I²S after initialization.
Mic RX is enabled for a requested capture, disabled for idle and playback, and
samples are converted from the codec's stereo bus to mono. The first few blocks
are discarded after enabling RX. The codec and both channels share one clock.

A monotonically increasing generation invalidates work on cancellation or mode
change. The HTTP request may finish later, but the main task accepts only the
current generation; a late command cannot start a timer or return to a private
page. Cancel cannot recall audio already sent. Optional TTS stays on the same
origin and uses fixed-length uncompressed PCM; text-only bridges remain useful.

## Extending it

Add a page in `ui/` and an `ActionType` only when there is behavior to dispatch.
Add a sensor using the shared I²C owner/lock and a small value snapshot. Keep
network work in a worker and give external observations a timestamp/expiry.
Store larger graphics on SD later, with a bounded decoder/cache and a worker
that does not stall touch. The current SD service only mounts and reports media;
there is no asset loader or arbitrary file browser yet.

Camera, ESP-NOW, badge peers, incoming notification subscriptions, deep sleep,
automatic cradle detection and on-device wake words are extension work, not
placeholder subsystems claiming to function in this version.
