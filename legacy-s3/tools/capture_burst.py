"""Animate the badge's pumpkin bursts from actual LVGL frames.

Runs the host harness with PETEY_BURST_FRAMES=1, which renders a five-tap
sequence (single taps, a combo, then a pumpkin party) every 40 ms, and turns
those frames into evidence/badge-polish/burst.gif plus a contact sheet. Frame
timing is the firmware's own model time; the board's real frame rate is lower
and is measured separately on the device.
"""
from pathlib import Path
import os
import subprocess
import sys
root = Path(__file__).resolve().parents[1]
from PIL import Image

env = dict(os.environ, PETEY_BURST_FRAMES='1')
subprocess.run([sys.executable, str(root / 'tools/host_check.py')], cwd=root, env=env, check=True,
               stdout=subprocess.DEVNULL)
frames = [Image.open(p).convert('RGB') for p in sorted((root / 'evidence/burst').glob('frame-*.ppm'))]
if not frames:
    raise SystemExit('No burst frames were rendered.')
out = root / 'evidence/badge-polish'
out.mkdir(exist_ok=True)
frames[0].save(out / 'burst.gif', save_all=True, append_images=frames[1:], duration=40, loop=0, optimize=True)
picks = frames[::6][:24]
sheet = Image.new('RGB', (6 * 330, ((len(picks) + 5) // 6) * 490), '#0b1118')
for i, frame in enumerate(picks):
    sheet.paste(frame, ((i % 6) * 330 + 5, (i // 6) * 490 + 5))
sheet.save(out / 'burst-sheet.png')
print(f'Animated {len(frames)} frames ({len(frames) * 40} ms) into {out / "burst.gif"}.')
