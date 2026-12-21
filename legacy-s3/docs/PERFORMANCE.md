# Display performance

Petey's panel only accepts whole-screen writes of 320 × 480 pixels. Every
frame is therefore a 307 KB transfer, whatever changed. Two costs make up a
frame: **transfer**, sending the frame to the panel, and **drawing**, LVGL
rendering into the frame in PSRAM.

## Measured on the board (September 25)

The serial `bench` command times whole-screen frames with parts switched off:
the sky, the pumpkin body, the carved features, the particles, and then the page
with its text or its buttons hidden. `bench party` does the same mid-party.
`status` reports `render_diag` with the mean frame and transfer since the last
report. "Resting" means the badge home with Petey idle, at 10 Hz.

| | Before | First pass | Second pass |
|---|---|---|---|
| Transfer | 34–48 ms, back to back with drawing | 26–31 ms, on the other core, overlapped | 20.7 ms at a true 40 MHz |
| Resting home, whole-screen frame | 74 ms | 45 ms | same |
| Resting home, typical frame (only what changed) | 74 ms | 28–36 ms mean, 83,400 px | 15.3 ms mean, 30,700 px |
| Pumpkin party, whole-screen frame | 88 ms | 59 ms | 52 ms |
| Five-tap party as it really runs | about 88 ms (11 fps) | 44.5 ms mean (22 fps) | 41–50 ms mean, see below |
| Finale as it really runs | | 37.8 ms mean | 31.5 ms mean |
| Finale moon takeover, whole-screen frame | | | 29.5 ms, then only the witch and bats |

`render_diag` now also reports `mean_pixels`, the pixels LVGL repainted per
frame, and `mean_wait_us`, the time a frame waited for the panel. The five-tap
party is the one case still bound by drawing: at its peak it repaints about
110,000 pixels, 70% of the screen. Its windows were measured while the I2C bus
was faulting (see VALIDATION.md, "Layout-sensitive"), and the controller
rebuilds stall the loop, so that figure is noisy.

A whole-screen frame of the resting home breaks down like this:

| Part | Drawing |
|---|---|
| Background fill (PSRAM writes) | 12.7 ms |
| Text | 11.7 ms |
| Buttons | ~6 ms |
| Pumpkin body | ~6 ms |
| Carved features | ~5 ms |
| Other boxes, logo, gear | ~3 ms |
| Particles, at a party's peak | ~13 ms |

## What changed

1. **The transfer overlaps drawing.** Portrait frames alternate between two
   PSRAM framebuffers. A panel worker on core 0 sends one while LVGL draws the
   next.
2. **The transfer itself is faster.** `Arduino_ESP32QSPI::writeBytes` used to
   hand the PSRAM frame to the SPI driver in 2 KB pieces. For each piece the
   driver allocated and filled an internal bounce buffer, one after another. It
   now copies each piece into the library's two internal DMA buffers while the
   previous piece is on the wire. Chip select stays low for the whole frame, so
   the panel still sees one continuous write.
3. **LVGL direct mode in portrait.** Only invalidated areas are drawn, in place,
   and LVGL copies the previous frame's changes into the other buffer before
   each frame. A blink, a caption or the candle flicker no longer costs a
   whole-screen render. Landscape still renders whole frames and rotates them.
4. **Bursts invalidate tiles, not the screen.** Each frame repaints only the
   40 px tile rows that particles or the witch occupy now or occupied last frame.
5. **No constant restyle.** The status label was restyled ten times a second,
   and every style write repaints. That no longer happens.

6. **Resting Petey repaints only the part of the face that moved.** The face
   object is the whole home sky, 320 × 262. A blink, a glance as the badge
   tilts, or a candle flicker used to repaint all of it, several times a
   second. Now a blink or glance repaints the eyes, a flicker the carving, and
   only a squash, shake, lid or lights-out repaints the head. `render_diag`'s
   `mean_pixels` at rest went from 83,400 to 30,700, and the resting frame from
   27.9 to 15.3 ms of drawing, well inside the transfer.
7. **Particles are sprites.** Mini pumpkins, candy corn, bats and ghosts are
   drawn once at boot, at a few sizes and angles, into PSRAM images with alpha,
   and blitted. Each burst tick computes its particles once and draws exactly
   those in every repainted area, skipping any that miss the area.
   Particles at a party's peak cost 8.3 ms instead of 13.2.
8. **Burst tiles are runs.** Each 40 px tile row repaints its runs of touched
   tiles, not the span from the first to the last.
9. **The finale's moon takeover repaints only the witch and the bats** after
   the lightning flash and one whole paint. It had been invalidated by the
   burst tiles alone, which froze it on the white flash: the "slow witch on a
   white background".
10. **The panel clock is 40 MHz.** The ESP32-S3's SPI clock is 80 MHz divided
    by a whole number, so the 32 MHz asked for before really ran at 26.7 MHz
    (the new `panel_diag` line shows the clock actually set). 40 MHz is exact:
    a whole-screen transfer went from 27–29 ms to 20.7 ms, and every frame that
    waits on the transfer with it. Jim watched the panel and saw no speckle;
    80 MHz does speckle.

The host harness runs the same double-buffered direct mode. It checks that
partial redraws match a full repaint through bursts, the party, the finale
(the flight, the moon crossing and the bats), a game round, carving, the
crystal ball, a scare and the radar. A sweep steps every burst kind and ending,
then a resting face that blinks and follows the tilt, at the real 30 ms pace.
Any on-screen change that fails to invalidate its area fails the build. Each
new check was confirmed by shrinking its area on purpose and watching it fail.

## Tried and dropped

**Rendering 24-row bands in internal RAM and copying them into the PSRAM
frame.** Every object is drawn once per band, about 20 times a frame, and the
pumpkin and particles are dozens of custom draw calls. Whole-screen frames went
from 45 to 71 ms, and a party from 61 to 121 ms. It also took 15 KB of scarce
internal RAM. Direct mode gets the partial-redraw benefit without the band
overhead.

## Next candidates

- **A cached pumpkin body.** The resting body, unsquashed, could be one image
  (~6 ms).
- **Text.** At 11.7 ms per whole-screen frame, labels that never change could
  be rendered once into the background.
