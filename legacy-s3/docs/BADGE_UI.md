# Badge Mode finish pass

![Actual badge firmware screens](../evidence/badge-polish/badge-review.png)

## September 25: jack-o'-lantern Petey and pumpkin bursts

For the trunk-or-treat, the Badge home is now a navy night sky with Petey drawn
as a lit jack-o'-lantern. He keeps his moving pupils, his blinks and the tilt
tracking, and the carved features glow with a slow candle flicker. The whole sky
is the touch target. A tap squashes the head, then pumpkins burst out of it and
rain down across the screen. Quick taps chain into a combo ("Again! Again!",
"Combo x3!"), and every fifth tap is a PUMPKIN PARTY with candy corn. Shaking
the badge also throws pumpkins. When nobody has touched the badge for 20 seconds, Petey
winks and pops a few small pumpkins out of his head to catch the eye of passers-by.
Those do not count toward the running "N PUMPKINS POPPED" tally under him.

A speech bubble rotates short lines every 4 seconds ("Tap my face!", "Trick or
tech?", "I'm Petey. Jim built me!") and shows his reaction during a burst.
Under "Hi, I'm Jim." the tagline rotates every 5 seconds through spooky service
puns. A public notice still takes that slot. On Meet Petey, Boo sends ghosts,
Treat rains candy corn and Hello throws sparkles, each with its own expression.
Bursts draw only on these two pages; opening Settings ends one.

Particles are a pure function of the burst seed and elapsed time
(`include/core/Burst.h`), so the board and the host harness draw the same frame
at the same instant. The head and particles are drawn in `src/ui/BadgeEffects.cpp`
from the shapes in `src/ui/BadgeArt.h`.

### BOO scare

"Say BOO" is a switch behind the gear, off by default. When it is on, the audio
worker measures the microphone on Petey's face and Meet Petey pages. It uses only
two numbers per 16 ms block, loudness and zero crossings, and nothing is recorded
or sent. The header says "SAY BOO!" while it listens, and every other idle line
invites a shout.

A BOO (`include/core/BooDetector.h`) is a shout that:

- is voiced (few zero crossings),
- starts 12 dB above the room's slowly followed level,
- lasts 140 ms–1 s,
- and peaks well above the room.

The host checks accept a shouted BOO and a BOO over a crowd. They reject a quiet
room, a clap (too short), a hiss (not voiced), three seconds of music (too long)
and a whisper (too quiet).

Petey jumps, shakes with darting eyes, yelps (the new `eek` sound, two
variants) and throws a few pumpkins. The mic is closed while he makes any sound
and for 350 ms after, so he cannot scare himself, and scares are at least 2 s
apart. The serial `status` prints `boo_diag` with the room level and why recent
shouts were rejected, for tuning at the event; the serial `boo` command sets off
a scare without the microphone.

### Fourth pass: a picker for carving, a gear that opens, fair sounds, a radar

- **Carving.** Carving is chosen, not cycled: Jim found tap-to-cycle "like a slot
  machine". Touching a feature, or its tab, only opens that part's choices. Eight
  swatches then show each option as it will look, and the one on the pumpkin is
  outlined. A repeat of the same touch within 350 ms is ignored as a bounce.
  - **Eyes:** triangle, round, angry, happy, star, heart, X-ed out, googly (they
    jiggle).
  - **Noses:** triangle, round, skull, heart, pig snout, red clown ball, a carrot
    poking out sideways, a curly moustache.
  - **Mouths:** grin, fangs, zigzag, laugh, tongue out, O, buck teeth, stitched
    shut.

  Along with lights on/off and shuffle, that is 512 faces.
- **Gear.** The gear now opens reliably. The hold is timed by the UI, not LVGL's
  press events, and a release followed by a press within 300 ms counts as the
  same hold, so a dropped touch sample cannot reset it. The hold is 1.2 s, and a
  ring fills round the gear while held. The touch target is 56 × 36 plus 8 px.
  The serial `status` shows `gear_diag presses=… longest_hold_ms=…`, and the
  serial `settings` command opens Settings from a laptop.
- **Fairer, fuller sound.**
  - **Fair picks:** the audio worker deals variants from a shuffled bag, so every
    variant plays before any repeats and never the same twice running. Pitch
    steps are uniform.
  - **Even loudness:** every clip is levelled by loudness, about −14 dBFS body,
    with a soft limiter, rather than by peak, which had left short sounds thin.
    Overlapping effects are soft-limited in the mixer.
  - **Second wave:** the surprise second wave boings instead of repeating the pop.
  - **Your own sounds:** real sounds can replace any effect.
    `tools/prepare_sfx.py` converts downloaded WAVs, and the card takes up to
    eight variants per effect. See [SOUNDS.md](SOUNDS.md).
- **Ghost detector.** It is now a radar. A green scope sweeps every 2.4 s. Wi-Fi
  networks are ghosts and Bluetooth devices are bats, placed by signal strength
  (stronger is nearer the middle) and lit as the sweep passes. It shows counts
  and "Something is right next to you!", and never a name. While open, it scans
  on its own every 8 s, alternating Wi-Fi and Bluetooth.
- **Test harness.** Zig's cache did not notice header-only edits, so the harness
  had been running a stale binary. `host_check.py` now puts a digest of every
  project header in the compile flags. In the third pass, a misplaced early
  return had also skipped the sound, cue and SD round-trip checks. Both are
  fixed: 348 checks now pass, all running.

### Third pass: varied sound, a calmer bubble, a locked gear, Treats

This supersedes the second pass where they differ: More is now Treats, the
settings sit behind the gear, and the sound set below replaces the first one.

**Sound as varied as the visuals.** Jim found the first cackle bird-like and the
touch "ring" uncomfortably high.

- **Cackle.** The cackle is now formant-synthesized: a buzzy vocal source through
  vowel filters, with breathy "h" onsets, vibrato and pitch jitter. It comes in
  three laughs: "heh-heh-heh-HAAH", "ah-ha-ha-ha" and "hee-hee-HEH".
- **Pitch range.** Every tonal effect now sits between about C4 and C6, with
  marimba, soft bell and brass timbres and a gentle 3 kHz low-pass. Measured
  spectral centroids are 300–1,000 Hz for the tonal sounds.
- **Variety.** There are 36 clips across 17 effects. Each play picks a variant at
  random and a pitch on a musical step. The surprise second wave has its own pop,
  timed to its arrival.
- **Your own recordings.** Card overrides may be `<name>.wav` plus `<name>-2.wav`
  to `-4.wav`. A card set replaces all of that effect's built-in variants.
- **Boot.** Synthesis takes about 3 s at the loop's priority, so the screen keeps
  drawing. The worst boot frame was 107 ms, where it had been 1.1 s.

**The speech bubble settles.** A reaction replaces an idle line at once, but
another reaction waits until the current one has been readable for 1.8 s. Combo
counts, the party and the finale always come through. Idle lines rotate every
6 s.

**Settings hide behind the gear.** A small gear in the header's top-right corner
opens Settings only after a 1.5 s hold. A tap does nothing, and the icon turns
orange while held so Jim can feel it working. The header's "TRUNK OR TREAT" tag
made room for it. The Settings page has no sliders and does not scroll:
brightness and sound volume are −/+ steppers of 10%. It also has sounds on/off,
auto dim, the Wi-Fi profile, Desk Mode (still confirmed) and Done. Any page left
alone for 45 s returns to Petey's face, so Settings are never left open on the
chest. A game in play is exempt.

**Treats** replaces More, with four tiles:

- **Carve a pumpkin.** Tap the eyes, nose or mouth to carve the next shape, with
  a squelch and flying pulp. There are 6 eye cuts (including angry), 3 noses and
  5 mouths (including fangs). "Lights out!" darkens the skin so the carving
  blazes, and "Surprise me" always carves a new face.
- **Crystal ball.** Tap it and the mist swirls for 1.4 s before one of 20 spooky
  tech fortunes appears ("A ghost in your router? Jim can help."). It never
  repeats the last fortune.
- **Meet Petey.** Unchanged.
- **Ghost detector.** The nearby-signals page, renamed for the event.

The logo is navy on white pages and white on navy ones. `tools/make_logo.py`
writes both versions.

### Second pass, same day: lucky dip, finale, game, sound

**Taps are a lucky dip.** Every tap still answers at once, with a squash and a
sound. What it sets off is drawn at random: pumpkins, bats, ghosts, a candy corn
shower or sparkles. Half of the ordinary bursts send a surprise second wave a
quarter to half a second later. After the "surprised" beat, which also varies in
length, Petey laughs, winks or goes dizzy. Combos still build, and every fifth
quick tap is a party.

**Jack-in-the-box finale.** A hidden countdown, 9–20 taps at first and then
14–29, ends in the finale. Nobody can tell which tap it will be:

1. The head trembles ("Uh oh...").
2. The lid pops, and a witch on a broomstick springs out of the top of the
   pumpkin. Bats and pumpkins go with her.
3. She loops round the screen while Petey's eyes follow her.
4. At 2.3 s a lightning flash hands the whole screen, dock included, to a full
   moon crossed by her silhouette. "HAPPY HALLOWEEN! from Jim & Petey" and the
   SOIT logo show for 1.2 s.
5. The lid drops back on with a bounce and candy corn rains.

Taps during the finale do not interrupt it.

**Pumpkin Patch** replaces the Projects tab ("Game"). A round is 20 seconds of
whack-a-pumpkin on a 3 × 3 patch:

| Target | Points |
|---|---|
| Pumpkin | +1 |
| Ghost (quick) | +3 |
| Golden pumpkin (rare) | +5 |
| Bat (don't tap) | −2, never below zero |

Taps register on press. Each round is planned from one seed. Every smashed
pumpkin adds to the popped tally. Tonight's best score is kept, and it lapses 12
hours after it was set. Project stories moved under More, next to Meet Petey.

**Sound effects.** The 17 badge sounds are synthesized in firmware
(`include/core/Sfx.h`) into PSRAM at boot, which takes 655 ms on the board. A tap
never waits on the SD card. A WAV named after an effect in `/petey/sfx/` on the
card (16 kHz mono 16-bit, up to 6 s) replaces the built-in one at mount. So a
real recorded cackle can go in as `cackle.wav` without a rebuild. The audio
worker mixes up to four effects at once, with pitch variation, and the codec
stays muted between them.

The idle peek is silent. Effects have their own switch and volume under More,
and letting go of the volume slider plays a sample pop. Jim found the Desk
voice's volume curve too loud for effects. Effects therefore use a quieter
codec range, `0xBC`–`0xE4`, with a default of 45%, which is `0xCE`. Run
`PETEY_SFX_PREVIEW=1 python tools/host_check.py` to write every sound to
`evidence/sfx` for listening.

**Saved through battery swaps.** The popped tally and tonight's best score live
in their own NVS namespace. They are saved after taps pause for 2.5 s, and at
least every 20 s during a long run of taps. Verified on the board: 262, then 778,
then 1,378 pumpkins, with best 26, survived three reflash reboots.

**Logo.** The header mark and the Connect page use Jim's SOIT logo.
`tools/make_logo.py` renders it from his PDF by reading the vector shapes and the
embedded Space Grotesk glyph outlines. It writes `include/ui/SoitLogo.h` at 28 and
64 px.

**Frame rate.** Every frame repaints all 153,600 pixels. Portrait frames now
alternate between two PSRAM buffers. A panel worker on the other core sends one
while LVGL draws the next (`src/services/Display.cpp`); landscape is unchanged.
The serial `bench` command measured this on the board:

| | Before | Now |
|---|---|---|
| Resting face | 74 ms (13.5 fps) | 48 ms (21 fps) |
| Party | 88 ms (11 fps) | 64 ms (16 fps) |

The resting badge also no longer repaints ten times a second. A style write to
the status label every 100 ms had been forcing each of those repaints.

```text
python tools/capture_burst.py   # evidence/badge-polish/burst.gif and burst-sheet.png
python tools/make_logo.py "<path to SOIT logo PDF>"
```

Serial: `bench` and `bench party` time frames with parts switched off, `tap`
taps Petey's face, and `status` includes `badge_diag` with the tally and volume.

The badge now presents Jim's identity first, with a compact SOIT wordmark,
larger name, consistent spacing and a bright orange/navy palette. Petey's
animated face remains part of the identity. Unknown power and offline-network
diagnostics no longer occupy the public header; known low battery is still visible.

The persistent navigation is **Badge / Projects / Connect / More**. Connect opens
the offline QR directly. More contains brightness, auto dim, nearby signals,
Meet Petey, the Wi-Fi profile switch and the confirmed return to Desk Mode.
Badge settings omit speaker/test-chime controls that are irrelevant to a silent
public display. Desk settings retain those controls.

Project stories use a consistent card, complete readable descriptions, a progress
indicator and previous/next navigation. All five titles and descriptions fit in
their intended areas. Project artwork remains optional; a native circuit motif
provides a finished fallback without SD assets. Meet Petey offers three large
touch choices—Boo, Treat and Hello—that work while the badge stays on Jim's chest.
The home face also responds to a tap without leaving the identity screen.

The contact page preserves the QR's white quiet zone and high contrast. The
rendered firmware QR decodes to the configured SOIT website. The public/private
rendering boundary and the Desk Mode confirmation are retained. Public notices
keep their age indicator and truncate with an ellipsis rather than overlapping
the contact controls.

## Validation

- 338 host checks pass (third pass). The second pass had 318. They cover every tap variant turning up at random, the
  finale always arriving within 29 taps, its sound schedule, every burst leaving
  the screen before it ends, the takeover covering the whole screen, and game
  scoring, including bats, repeat hits and empty holes. Tonight's best lapsing,
  the sound settings' SD round trip, and every built-in sound being present,
  unclipped and click-free are covered too.
- Nineteen badge states are rendered, reviewed and recorded as the screenshot
  baseline, including the game, the finale takeover and a bat burst. The 19-state
  experience gallery was re-recorded for the new header logo.
- The third pass was flashed to Petey on COM34 (app image SHA-256
  `e4fe5b55592076ef66ac7f96171e3e37827cc522d8e1767a41db1fcc0a62c1c6`). Display
  fault none. At rest, frames average 39–43 ms with a 51 ms worst case, and the
  touch sampling gap is 9 ms. The tally (2,393 popped, best 26) and Jim's volume
  of 8% survived the reboots. The second pass was image
  `a5b01ae8643c6344358ac717f292e798177b130de240c61548457a936cd24265`:
  display fault none, sounds ready in 655 ms, and the tally restored after
  reboot. Jim has played it on the board, and the first sound level was too loud.
  He approved the Desk interface on the same day.
- Not yet verified by ear or eye after the last flash: the new effect volume
  curve and default, and whether the double-buffered portrait flush shows any
  tearing on the panel.

See [the full badge gallery](../evidence/badge-polish/gallery.png) and the logs
under `evidence/badge-polish` for the final build and check results.

To reproduce:

```text
python tools/host_check.py
python tools/capture_badge.py
python tools/capture_experience.py
python tools/capture_gallery.py
python tools/verify_qr.py
```

The captures are actual LVGL rendering at 320 × 480, not website mockups.
Power and notification examples are test fixtures. Physical touch feel,
display appearance and scanning under event lighting still need a board review.
