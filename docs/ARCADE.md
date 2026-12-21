# Bunker Arcade: P4 after hours

The Arcade tab contains the original four games and three additions from
November 16, 2026. Touch any card to launch fullscreen. Exit returns to the
menu. Pause freezes game time; Resume continues without spawning enemies or
consuming power-ups for the time spent paused. Again starts a fresh run.
Timers and lab polling continue, and the wake word is held while a game owns
the screen.

## New games

| Game | Controls | Keep coming back for |
| --- | --- | --- |
| Neon Drift | Drag horizontally anywhere on the road. Hold BOOST to spend charge; release to recharge. A second finger can steer while boosting. | A bending perspective highway, escalating traffic, near-lane dodging, distance and pass points. Green cells repair one hull point and refill boost. Three hull points; a brief invulnerability window follows a crash. |
| Reactor Break | Tap to launch, then drag anywhere to move the paddle. | Five-ball multiball, paddle-angle aiming, hit combos, endless waves and armored top rows after wave one. Catch cyan drops for a wider paddle, pink for multiball and green for repair. A life is lost only when the entire volley drains. |
| Swarm Protocol | Drag to move; weapons aim and fire automatically. | Up to 64 pursuers and 48 bullets, faster pink enemies, increasing spawn rate and armor. Kills unlock choices: faster fire, more damage, or two hull points plus a wider hit area. Upgrade selection freezes the world. |

Scores are saved at game over in the existing `petey/arcade` NVS blob. The
loader accepts the previous four-record blob and extends it to seven records
when next saved, preserving the original record ordering. Settings, timers
and speech models use their existing storage.

## Rendering and simulation

`include/core/ArcadePlus.h` implements fixed-size, allocation-free simulations.
`src/ui/ArcadePlus.cpp` draws one shared full-resolution 800 x 416 RGB565
buffer (665,600 pixel bytes, plus allocator alignment). Its painter retains
400 x 208 logical game coordinates while rasterizing curves, thin lines and
fractional details at native resolution; the image no longer needs scaling.
Its art target is 30 Hz; input and simulation run at each UI tick. This is a
target, not a measured hardware frame-rate claim. Explosions use bounded
96-spark pools; traffic is depth sorted. Brick physics uses at most 8 ms
substeps to avoid tunneling, and frame deltas are capped at 50 ms after stalls.

The full-size LVGL stage receives pointer input, preserving the established
drag and simultaneous boost/steering behavior.

## Sound and artwork update (November 17, 2026)

Neon Drift now has a pink motorcycle, chrome exhausts, and a black leather-clad
rider with a helmet, zipper, gloves and boots. The rider leans into steering;
boost adds exhaust flames. Parallax mountains, lit towers, road surface detail,
vehicle shadows and layered lighting fill the scene. Reactor Break has beveled
metal bricks, glow trails and a detailed paddle; Swarm Protocol has illustrated
robots and enemies over a plated arena. Meteor Storm uses shaded, cratered
comet sprites, Scrap Merge has scratched metal tile overlays, Mutant Match has
eight illustrated creatures and DNA card backs, and Quick Draw has an industrial
arena, score LEDs and a reflective signal lens. Shared artwork is prepared once.

`core/ArcadeSound.h` supplies a bounded UI-to-worker event queue and a six-voice
16 kHz synthesizer. Fourteen cue types cover launches, taps, merges, pairs,
mismatches, explosions, damage, power-ups, shots, rebounds, the draw signal,
results and boost. The bike adds a continuous revving exhaust tone. The worker
alone writes the codec, in 20 ms blocks, using the existing speaker mute and
volume settings. It stops game sound on pause/exit, rejects stale sessions,
and gives timer/lab chimes and speech priority. There is no network dependency.

After Jim reported static, the raw-noise explosion/damage voices were replaced
with pitched impacts. Oscillators now interpolate between wavetable entries,
use 6 ms attacks and 15 ms releases, and preserve a 5 ms fade when a busy voice
is replaced. Native tests check sample-exact output across arbitrary block
boundaries and reject broadband-static impact waveforms. The serial log reports
`Arcade audio: ... synth max ... scheduling gap max ...` after the first second
and every 15 seconds of active game audio, to expose real playback starvation.

## Verification

Run `.venv\Scripts\python.exe tools\host_check.py`. It builds the actual C++
UI with LVGL 9 and checks:

- Traffic collisions across millisecond rollover, one-hit immunity, cells,
  boost consumption, steering limits and the last-hull game-over condition.
- Paddle reflection, brick destruction, multiball, one life per lost volley,
  widening/repair drops, wave advancement and bounded pool simulation.
- Auto-aim projectile hits, level choices, frozen upgrade time and hit immunity.
- Twelve seeded 90-second runs for each simulation, checking finite positions,
  health/charge bounds, brick counts and all fixed pools.
- Menu launches, pause/resume, game-over records, restart, upgrade buttons and
  actual LVGL finger drags starting on the right half of the playfield, plus
  simultaneous boost and steering with independent release.
- All fourteen sound cues, finite tails, bounded sample amplitude, engine fade,
  queue saturation, stale-session rejection, audio pause/exit lifecycle, clean
  impact waveforms, block-size invariance and smooth saturated-voice replacement.
- The existing arcade, assistant, HTTP, timers, lab and controller regressions.

Native screenshots: [menu](../evidence/arcade.png),
[racer](../evidence/drift.png), [brick breaker](../evidence/reactor.png),
[survival](../evidence/swarm.png), [upgrade choice](../evidence/swarm-upgrade.png).
The native renderer uses XRGB8888 display pixels; the game image itself uses
RGB565 on both native and firmware builds. Physical sound quality, game frame
rate under load and long on-device play sessions require a hardware playtest.
The native harness also exports `evidence/arcade-sounds.wav` for listening.
