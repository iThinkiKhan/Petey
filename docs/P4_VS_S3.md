# What the P4 changes for Petey

Comparison for Jim's previous S3 3.5B configuration and the expected replacement.
Board specifications are documented values; performance on the replacement is
unmeasured until it arrives.

| Resource | Previous Petey / S3 | Expected P4 replacement | Practical consequence |
| --- | --- | --- | --- |
| Main application CPU | Two Xtensa LX7 cores, up to 240 MHz | Two high-performance RISC-V cores, up to 400 MHz | More CPU headroom; the clock ratio alone is not an application speed benchmark. |
| External RAM | 8 MB PSRAM | 32 MB PSRAM | Four times the space for frames, graphics and audio buffers. |
| Flash | 16 MB | 32 MB | Twice the capacity for code and character assets; larger libraries can also use SD. |
| Display | 320 x 480, QSPI | 480 x 800 native, MIPI-DSI | 2.5 times the pixels; more room for a body and readable tools together. |
| Graphics facilities | CPU-driven UI in the existing implementation | PPA, 2D DMA and JPEG codec among P4 facilities | Useful acceleration where the software path actually enables it. |
| Wireless | Integrated on S3 | ESP32-C6 coprocessor over SDIO | More porting work: this is a hosted wireless stack. |

Sources: [Espressif S3 datasheet](https://www.espressif.com/sites/default/files/documentation/esp32-s3_datasheet_en.pdf),
[Espressif P4 datasheet](https://www.espressif.com/sites/default/files/documentation/esp32-p4_datasheet_en.pdf),
[Waveshare board documentation](https://docs.waveshare.com/ESP32-P4-WIFI6-Touch-LCD-4.3).
The old board's RAM, flash and display configuration are recorded in
`legacy-s3/include/Board.h` and `legacy-s3/platformio.ini`.

## A full character is a reasonable goal

The most useful gain is a richer display and animation system running alongside
audio and touch. Petey can have a head and body, arms, gaze, blinking, breathing,
idle gestures, reactions and speaking poses. A layered 2D character allows those
behaviors to combine without pre-rendering every possible combination.

Three approaches fit that direction:

1. **Procedural 2D rig:** move code-drawn shapes or image layers. Small asset
   footprint, controllable expression transitions and a good way to prototype.
   The first V2 implementation uses this approach with LVGL objects.
2. **Layered illustrated sprites:** replace the shapes with drawn head/body/limb
   assets and expression frames. This can give Petey a much more finished identity
   while retaining the same state and animation controller.
3. **Pre-rendered animation sequences:** store richer clips on SD or flash.
   Useful for special gestures, but decoding, storage bandwidth and transitions
   need measurement. Hardware JPEG acceleration only helps a compatible path.

This is still an MCU. The documented graphics blocks do not provide the familiar
desktop 3D GPU pipeline. A rendered 3D-looking character can be achieved with
pre-rendered assets; a complex real-time 3D avatar would be a different engineering
effort. Large conversational models stay on Jim's compute host.

## Work within a frame and memory budget

An 800 x 480 RGB565 framebuffer is 768,000 bytes (750 KiB). Two take about
1.46 MiB; three take about 2.20 MiB. At 32-bit color, one frame is about 1.46 MiB.
At 30 frames per second a full RGB565 repaint represents 23.04 MB/s of pixel
data before other work. These are arithmetic budgets, not benchmark results.

For scale, 60 uncompressed full-screen RGB565 frames consume about 44 MiB,
more than 32 MB PSRAM. Use shared layers, bounded frame caches or compressed
assets rather than loading a long full-screen movie into RAM.

The first rig requests updates every 33 ms, an approximately 30 Hz **target**.
The host GIF previews that cadence. Neither establishes P4 frame rate. The first
hardware tests should measure touch latency, animation frame time, DMA/PSRAM
behavior and audio dropouts with the hosted radio active.

The old S3's roughly 65 ms full-screen repaint measurement described its QSPI
panel and implementation. It should not be extrapolated to this P4 display.

## Audio can improve independently of the character

The new board's dual-microphone front end gives us something to evaluate for desk
use. It does not by itself prove room-distance speech, wake-word reliability or
echo cancellation. First prove recording, transcription and playback; then measure
hands-free recognition. Visible animation states must reflect real service events.
The current expression preview is labeled and independent of audio capture.
