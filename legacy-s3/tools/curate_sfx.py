"""Build Petey's CC0 SD sound set from the sources listed below.

Install Python dependencies with `pip install numpy scipy soundfile`, then run
`python tools/curate_sfx.py`. Downloads are cached under ignored `dist/`.
The finished 16 kHz mono PCM WAVs live in assets/sfx/ and dist/sd/petey/sfx/.
"""
from __future__ import annotations

from dataclasses import dataclass
from fractions import Fraction
from pathlib import Path
import hashlib
import html
import math
import re
import shutil
import urllib.request
import zipfile

import numpy as np
import soundfile as sf
from scipy import signal


ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "dist/sfx-sources/curated"
OUTPUT = ROOT / "assets/sfx"
CARD = ROOT / "dist/sd/petey/sfx"
RATE = 16000


@dataclass(frozen=True)
class Cue:
    name: str
    page: str
    source: str
    pack: str = ""
    start: float = 0.0
    length: float = 1.0


# Keep pop, best (victory), and sparkle in firmware: Jim likes those sounds.
# A single concrete source per cue avoids the old pile-up of random synth layers.
CUES = (
    Cue("party", "https://opengameart.org/content/magic-spell-sfx", "magical_7_0.ogg", length=1.45),
    Cue("boo", "https://opengameart.org/content/ghost", "ghost.wav", length=1.05),
    Cue("candy", "https://opengameart.org/content/magic-spell-sfx", "magical_2.ogg", length=0.85),
    Cue("bats", "https://opengameart.org/content/large-wings-flap", "wings_flap_large.ogg", length=1.0),
    Cue("peek", "https://opengameart.org/content/boing", "boing.flac", length=0.4),
    Cue("crank", "https://kenney.nl/assets/rpg-audio", "creak3.ogg", pack="rpg-audio", length=0.34),
    Cue("cackle", "https://opengameart.org/content/witch-cackle", "witch_cackle-1_0.ogg", length=1.16),
    Cue("takeover", "https://kenney.nl/assets/sci-fi-sounds", "explosionCrunch_002.ogg", pack="sci-fi-sounds", length=1.0),
    Cue("smash", "https://opengameart.org/content/break-pumpkin", "pumpkin_break_01_0.ogg", length=0.3),
    Cue("smash-2", "https://opengameart.org/content/break-pumpkin", "pumpkin_break_02.ogg", length=0.3),
    Cue("ghost", "https://opengameart.org/content/magic-spell-sfx", "magical_3.ogg", length=0.5),
    Cue("buzz", "https://kenney.nl/assets/interface-sounds", "error_003.ogg", pack="interface-sounds", length=0.4),
    Cue("golden", "https://kenney.nl/assets/impact-sounds", "impactBell_heavy_002.ogg", pack="impact-sounds", length=0.6),
    Cue("start", "https://kenney.nl/assets/interface-sounds", "confirmation_001.ogg", pack="interface-sounds", length=0.29),
    Cue("end", "https://kenney.nl/assets/interface-sounds", "confirmation_004.ogg", pack="interface-sounds", length=0.49),
    Cue("eek", "https://opengameart.org/content/ghost-breath", "ghostbreath.flac", start=0.3, length=0.6),
)


def get(url: str) -> bytes:
    request = urllib.request.Request(url, headers={"User-Agent": "Petey-SFX-Curator/1.0"})
    with urllib.request.urlopen(request, timeout=30) as response:
        return response.read()


def source_path(cue: Cue) -> Path:
    path = SOURCE / (cue.pack or "oga") / cue.source
    if path.exists():
        return path
    path.parent.mkdir(parents=True, exist_ok=True)
    if cue.pack:
        zip_path = SOURCE / f"{cue.pack}.zip"
        if not zip_path.exists():
            page = get(cue.page).decode("utf-8")
            match = re.search(r"https://kenney\.nl/media/pages/assets/[^'\"]+\.zip", page)
            if not match:
                raise RuntimeError(f"Download link not found on {cue.page}")
            zip_path.write_bytes(get(html.unescape(match.group())))
        with zipfile.ZipFile(zip_path) as archive:
            path.write_bytes(archive.read(f"Audio/{cue.source}"))
    else:
        path.write_bytes(get(f"https://opengameart.org/sites/default/files/{cue.source}"))
    return path


def prepare(cue: Cue, path: Path) -> np.ndarray:
    audio, original_rate = sf.read(path, dtype="float32", always_2d=True)
    mono = audio.mean(axis=1)
    first = int(cue.start * original_rate)
    last = min(len(mono), first + int(cue.length * original_rate))
    mono = mono[first:last]
    if len(mono) < original_rate // 20:
        raise ValueError(f"{cue.name}: source segment is too short")
    ratio = Fraction(RATE, original_rate)
    mono = signal.resample_poly(mono, ratio.numerator, ratio.denominator)
    # Remove frequencies this small speaker cannot use, including sub-bass
    # that can consume amplifier headroom and the brittle top end.
    high = signal.butter(2, 140, btype="highpass", fs=RATE, output="sos")
    low = signal.butter(2, 3200, btype="lowpass", fs=RATE, output="sos")
    mono = signal.sosfilt(high, mono)
    mono = signal.sosfilt(low, mono)
    peak = float(np.max(np.abs(mono)))
    if not math.isfinite(peak) or peak < 1e-5:
        raise ValueError(f"{cue.name}: source is silent or invalid")
    active = mono[np.abs(mono) > peak * 0.02]
    rms = float(np.sqrt(np.mean(active * active))) if len(active) else 0.0
    # The board currently boosts effects in the codec. Cap PCM peaks at 0.28
    # so its saved ~48% setting has space for the codec's +8 dB gain.
    gain = min(0.085 / max(rms, 1e-6), 0.28 / peak, 8.0)
    mono *= gain
    fade_in = min(len(mono) // 4, int(0.006 * RATE))
    fade_out = min(len(mono) // 4, int(0.04 * RATE))
    mono[:fade_in] *= np.linspace(0, 1, fade_in, endpoint=False)
    mono[-fade_out:] *= np.linspace(1, 0, fade_out)
    return np.clip(mono, -1, 1)


def main() -> None:
    OUTPUT.mkdir(parents=True, exist_ok=True)
    CARD.mkdir(parents=True, exist_ok=True)
    rows = []
    for cue in CUES:
        audio = prepare(cue, source_path(cue))
        destination = OUTPUT / f"{cue.name}.wav"
        sf.write(destination, audio, RATE, subtype="PCM_16")
        shutil.copy2(destination, CARD / destination.name)
        digest = hashlib.sha256(destination.read_bytes()).hexdigest()
        rows.append(f"| `{destination.name}` | [{cue.source}]({cue.page}) | {len(audio)/RATE:.2f} s | `{digest[:12]}` |")
        print(f"{destination.name:16s} {len(audio)/RATE:5.2f}s peak={np.max(np.abs(audio)):.3f}")
    header = """# Petey CC0 sound replacements

These files replace the built-in effects when copied to `/petey/sfx/` on the
SD card. They are 16 kHz, mono, signed PCM16 WAV. Pop, best (victory), and
sparkle stay built in because Jim liked them. Each linked source page states
CC0; Kenney's downloaded packs also contain `License.txt`. Source archives
are cached in the ignored `dist/sfx-sources/` directory. The short hashes below
identify the exact converted files.

| Petey file | Original clip and license page | Duration | SHA-256 prefix |
|---|---|---:|---|
"""
    (OUTPUT / "SOURCES.md").write_text(header + "\n".join(rows) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
