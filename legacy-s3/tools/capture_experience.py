"""Render review sheets and compare deterministic LVGL captures to reviewed hashes."""
import argparse
import hashlib
import json
from pathlib import Path
root = Path(__file__).resolve().parents[1]
from PIL import Image, ImageDraw, ImageFont

parser = argparse.ArgumentParser()
parser.add_argument('--record-baseline', action='store_true', help='Record only after visually reviewing the generated sheet')
args = parser.parse_args()
out = root/'evidence'
files = sorted(out.glob('experience-*.ppm'))
if not files:
    raise SystemExit('Run host_check.py first')
try:
    font = ImageFont.truetype('C:/Windows/Fonts/segoeui.ttf', 16)
except OSError:
    font = ImageFont.load_default()
sheet = Image.new('RGB', (5*344, ((len(files)+4)//5)*528+52), '#0b1118')
draw = ImageDraw.Draw(sheet)
draw.text((16, 15), 'PETEY / Real LVGL pages on PC / All homelab and Local AI values are simulator fixtures', font=font, fill='#a2b1bd')
hashes = {}
for i, path in enumerate(files):
    image = Image.open(path).convert('RGB')
    image.save(path.with_suffix('.png'))
    hashes[path.stem] = hashlib.sha256(image.tobytes()).hexdigest()
    x, y = (i%5)*344+12, (i//5)*528+52
    sheet.paste(image, (x, y))
    draw.text((x, y+488), path.stem.replace('experience-', ''), font=font, fill='#f1f5f4')
sheet.save(out/'experience/gallery.png')
hero = Image.new('RGB', (3*344, 536), '#0b1118')
hd = ImageDraw.Draw(hero)
for i, name in enumerate(('offline', 'homelab-warning', 'local-ai-slow')):
    hero.paste(Image.open(out/f'experience-{name}.png'), (12+i*344, 12))
    hd.text((12+i*344, 501), name.replace('-', ' ').title(), font=font, fill='#f1f5f4')
hero.save(out/'experience/milestone.png')
baseline = root/'tools/experience-baseline.json'
if args.record_baseline:
    baseline.write_text(json.dumps(hashes, indent=2)+'\n', encoding='utf-8')
    print(f'Recorded {len(hashes)} screenshot baselines.')
elif baseline.exists():
    expected = json.loads(baseline.read_text())
    changed = [name for name in hashes.keys() | expected.keys() if hashes.get(name) != expected.get(name)]
    (out/'experience/screenshot-checks.json').write_text(json.dumps({'screens': len(hashes), 'changed': changed}, indent=2)+'\n')
    if changed:
        raise SystemExit('Screenshot changes require review: '+', '.join(changed))
    print(f'{len(hashes)} deterministic screenshots match the reviewed baseline.')
else:
    print('Review evidence/experience/gallery.png, then record a baseline.')
