"""Review sheets of the Desk companion from actual LVGL captures; no mockups.

Run tools/host_check.py first. Compares each screen to tools/desk-baseline.json;
--record-baseline records it, only after the sheets have been looked at.
"""
from pathlib import Path
import argparse
import hashlib
import json
root = Path(__file__).resolve().parents[1]
from PIL import Image, ImageDraw, ImageFont
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--record-baseline', action='store_true', help='Record after reviewing the rendered sheets')
args = parser.parse_args()
out = root/'evidence/desk-companion'
out.mkdir(exist_ok=True)
states = ['content','listening','thinking','speaking','delighted','concerned','sleepy','surprised','happy','tasks','tasks-empty']
labels = {'content':'At rest','listening':'Listening','thinking':'Asking Local AI','speaking':'Speaking a reply',
          'delighted':'Timer done','concerned':'Homelab problem','sleepy':'Late at night','surprised':'Reminder due',
          'happy':'Task ticked off','tasks':'Tasks','tasks-empty':'Tasks, empty'}
try:
    font = ImageFont.truetype('C:/Windows/Fonts/segoeui.ttf', 17)
except OSError:
    font = ImageFont.load_default()
hashes = {}
def sheet(prefix, cell_w, cell_h, columns, title, name):
    rows = (len(states)+columns-1)//columns
    image = Image.new('RGB', (columns*(cell_w+24)+12, rows*(cell_h+44)+52), '#0b1118')
    draw = ImageDraw.Draw(image)
    draw.text((12, 14), title, font=font, fill='#a2b1bd')
    for i, state in enumerate(states):
        page = Image.open(root/f'evidence/{prefix}-{state}.ppm').convert('RGB')
        hashes[f'{prefix}-{state}'] = hashlib.sha256(page.tobytes()).hexdigest()
        page.save(out/f'{prefix}-{state}.png')
        x, y = (i % columns)*(cell_w+24)+12, (i//columns)*(cell_h+44)+52
        image.paste(page, (x, y))
        draw.text((x, y+cell_h+8), labels[state], font=font, fill='#f1f5f4')
    image.save(out/name)
sheet('desk-wide', 480, 320, 3, 'PETEY / Desk companion, landscape / Actual firmware UI rendered on PC / Homelab values are fixtures', 'landscape.png')
sheet('desk-companion', 320, 480, 4, 'PETEY / Desk companion, portrait / Actual firmware UI rendered on PC', 'portrait.png')
print(f'Rendered {len(hashes)} Desk companion screens for visual review.')
baseline = root/'tools/desk-baseline.json'
if args.record_baseline:
    baseline.write_text(json.dumps(hashes, indent=2)+'\n', encoding='utf-8')
    print('Recorded reviewed Desk screenshot baseline.')
elif baseline.exists():
    expected = json.loads(baseline.read_text(encoding='utf-8'))
    changed = sorted(name for name in hashes.keys() | expected.keys() if hashes.get(name) != expected.get(name))
    if changed:
        raise SystemExit('Desk screenshot changes require review: '+', '.join(changed))
    print(f'{len(hashes)} Desk screenshots match the reviewed baseline.')
else:
    print('Review evidence/desk-companion/*.png, then record a baseline.')
