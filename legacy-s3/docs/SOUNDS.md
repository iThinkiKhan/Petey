# Badge sounds: picking your own

Petey ships with 38 synthesized clips across 18 effects. Every play picks a
variant from a shuffled bag, so each variant plays once before any repeats and
the same one never plays twice running. Each play also picks a pitch on a
musical step. Any effect can be replaced with real recordings from the SD card.
Up to eight variants per effect are allowed, and they are dealt the same way.

## Curated online replacements

`assets/sfx/` contains 16 CC0 WAVs replacing 15 effects. Pop, best (the victory
cue), and sparkle remain built in. The [source ledger](../assets/sfx/SOURCES.md)
links every original clip and license page. The WAVs are already converted for
Petey with restrained peaks and a 140 Hz to 3.2 kHz passband. The same files are
in `dist/sd/petey/sfx/` for direct card copying. To transfer them over USB while
the card is inside Petey, use the bundled PlatformIO Python:

```powershell
& C:/Users/<you>\.platformio\penv\Scripts\python.exe tools\upload_sfx.py --port COM34
```

The USB transfer verifies each WAV's length, CRC32, and format before making it
active; an existing file is kept with a `.previous` suffix (numbered for later
revisions). `fxreload` then
loads the new sounds without rebooting. If the board's port changes, replace
`COM34` with its current port. No firmware rebuild is needed for later SD WAV
swaps. `tools/curate_sfx.py` documents the source-to-effect mapping and can
rebuild these files from their online originals with `numpy`, `scipy`, and
`soundfile` installed.

## How

1. Download WAVs and name each after the effect it replaces, for example
   `cackle.wav`, `cackle-2.wav` and `cackle-3.wav`. Any sample rate, bit depth
   and mono or stereo are fine. Export MP3s as WAV first; in Audacity that is
   File > Export > WAV.
2. Put them in one folder and run:

   ```text
   python tools/prepare_sfx.py <that folder>              # builds dist/sd/petey/sfx
   python tools/prepare_sfx.py <that folder> --card E:\   # or straight onto the card
   ```

   Each file is converted to 16 kHz mono, trimmed of silence, capped at 6 s,
   levelled to match the other sounds and faded at the ends.
3. Put the `petey` folder at the card's root and restart Petey. On boot the
   serial console says `SFX: N sounds loaded from the card`. An effect with any
   card files uses only those; the rest keep their built-in sounds.

The badge speaker is small. Sounds with a strong middle, from about 300 Hz to
3 kHz, carry best. Very deep booms and very high whistles mostly vanish or
sting.

## The effects

| File | When it plays | Keep it | Ideas to search for |
|---|---|---|---|
| `pop` | Most taps on Petey's face (a pumpkin burst) | 0.1–0.4 s | cartoon pop, bubble pop, cork pop |
| `peek` | The surprise second wave of a burst | ≤ 0.4 s | boing, spring, bounce |
| `party` | Every fifth quick tap: PUMPKIN PARTY | ≤ 1.5 s | party horn, short fanfare, ta-da |
| `boo` | Ghost bursts; Meet Petey's Boo; the crystal ball gazing | ≤ 1.2 s | ghost boo, spooky wooo |
| `candy` | Candy corn showers; Treat; the finale's candy rain | ≤ 1 s | candy wrapper, marimba run, happy chime |
| `sparkle` | Hello, some combos, Surprise me, a crystal ball fortune | ≤ 1 s | magic sparkle, twinkle, fairy dust |
| `bats` | Bat bursts | ≤ 1 s | bat wings flutter, bat squeaks |
| `crank` | The jack-in-the-box winding up; the carving lights switch | ≈ 0.3 s | wind-up toy, jack in the box crank |
| `cackle` | The witch springs out | 1–2 s | witch cackle, witch laugh |
| `takeover` | The full-screen moon moment | 1–1.5 s | thunder crack, horror sting, organ sting |
| `smash` | Smashing a pumpkin in the game; carving a feature | ≤ 0.3 s | squish, splat, pumpkin smash |
| `ghost` | Catching a ghost in the game | ≤ 0.5 s | whoosh, ghost whoosh |
| `buzz` | Hitting a bat in the game | ≤ 0.4 s | wrong answer buzzer |
| `golden` | The rare golden pumpkin | ≤ 0.6 s | coin, bell ding, treasure |
| `start` | A game round starting | ≤ 0.6 s | ready go, start beep |
| `end` | Time's up | ≤ 1 s | time's up jingle |
| `best` | A new best score tonight | ≤ 1.5 s | victory fanfare, triumph trumpet |
| `eek` | Petey is startled by a shouted Boo | ≤ 0.6 s | startled yelp, gasp |

## Tune on the actual speaker

The serial console can now play one named effect at a fixed variant and pitch.
This is useful because ordinary taps shuffle variants and pitches, making two
listening passes hard to compare. In the console, enter:

```text
badge
sfxvol 48
sfx pop 1 100
sfx pop 2 100
sfx cackle 1 100
```

`sfxvol` saves the setting and plays a reference pop. `sfx` takes a name from
the table, an optional 1-based variant, and an optional pitch percentage from
70 to 130. If an effect has fewer variants than requested, playback wraps to
one it does have. A card WAV with that name replaces the built-in variants on
boot; check the `SFX: N sounds loaded from the card` console message. Keep the
same volume, variant and pitch while comparing changes. Listen first to one
sound at a time, then to rapid taps and the finale where sounds overlap.

Start at a comfortable low setting and increase only as needed. The built-in
clips now target roughly the curated WAVs' active loudness and at most 0.36
full-scale peak. The mixer derives a soft peak ceiling from the ES8311 volume
register: at the saved 48%, the codec adds about 8 dB, so PCM is limited to
about 12000/32767 before the codec. The ceiling follows volume changes, which
keeps rapid taps and layered finale effects from clipping digitally. Compare
volume settings with the same clip and pitch. If sound stays gravelly even at a
low volume with a single clip, compare a card recording with a built-in effect
to isolate the speaker and enclosure. A clean test tone at several pitches from the
existing `tone` command can locate a speaker resonance or a frequency range
that disappears. For example, `tone 1000 6000 20 440`, then repeat at 300, 600,
900, 1500 and 2500 Hz without changing amplitude or volume. The no-argument
`tone` command uses a very hot diagnostic level; do not use it for frequency
comparisons. A phone recording from a fixed distance is useful for A/B
comparisons, but cannot calibrate absolute sound pressure.

## Licences

Petey plays these in public, so use sounds you are clearly allowed to use:

- Freesound.org with the "Creative Commons 0" licence filter. No attribution is
  needed.
- Pixabay sound effects (Pixabay Content License).
- Your own recordings.

Avoid clips taken from films, TV, games or YouTube.

To hear the built-in set, run `PETEY_SFX_PREVIEW=1 python tools/host_check.py`.
It writes every variant to `evidence/sfx`.
