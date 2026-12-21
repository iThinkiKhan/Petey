"""Build a review sheet from actual LVGL badge captures; no mockup rendering."""
from pathlib import Path
import argparse
import hashlib
import json
root = Path(__file__).resolve().parents[1]
from PIL import Image, ImageDraw, ImageFont
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--record-baseline', action='store_true', help='Record after reviewing the rendered badge gallery')
args = parser.parse_args()

out = root/'evidence/badge-polish'
out.mkdir(exist_ok=True)
files = ['home','patch-ready','treats','connect','patch-playing','patch-over','finale-2700','burst-bats',
         'carve-cut','carve-dark','crystal-fortune','moods','settings-steppers','project-1','project-2','project-3',
         'project-4','project-5','exit','signals','moods-hello','low-battery','public-note']
labels = {'home':'Meet Jim','patch-ready':'Pumpkin Patch','treats':'Treats','connect':'Scan to connect',
          'patch-playing':'Game in play','patch-over':'Game over','finale-2700':'Finale takeover','burst-bats':'Bat burst',
          'carve-cut':'Carve a pumpkin','carve-dark':'Lights out','crystal-fortune':'Crystal ball','settings-steppers':'Settings (gear)'}
# Frames from the burst and treats reviews are named without "polish".
def source(name):
    plain=root/f'evidence/badge-{name}.ppm'
    return plain if plain.exists() and not (root/f'evidence/badge-polish-{name}.ppm').exists() else root/f'evidence/badge-polish-{name}.ppm'
try:
    font = ImageFont.truetype('C:/Windows/Fonts/segoeui.ttf', 17)
except OSError:
    font = ImageFont.load_default()
sheet = Image.new('RGB',(4*344,((len(files)+3)//4)*532+52),'#0b1118')
draw = ImageDraw.Draw(sheet)
draw.text((12,14),'PETEY / Badge Mode / Actual firmware UI rendered on PC',font=font,fill='#a2b1bd')
hero = Image.new('RGB',(4*344,532),'#0b1118')
hd = ImageDraw.Draw(hero)
hashes = {}
for i,name in enumerate(files):
    page = Image.open(source(name)).convert('RGB')
    hashes[name] = hashlib.sha256(page.tobytes()).hexdigest()
    page.save(out/f'{name}.png')
    x,y=(i%4)*344+12,(i//4)*532+52
    sheet.paste(page,(x,y));draw.text((x,y+489),labels.get(name,name.replace('-',' ').title()),font=font,fill='#f1f5f4')
    if i<4:
        hero.paste(page,(12+i*344,12));hd.text((12+i*344,501),labels[name],font=font,fill='#f1f5f4')
sheet.save(out/'gallery.png');hero.save(out/'badge-review.png')
print(f'Rendered {len(files)} badge states for visual review.')
baseline = root/'tools/badge-baseline.json'
if args.record_baseline:
    baseline.write_text(json.dumps(hashes,indent=2)+'\n',encoding='utf-8')
    print('Recorded reviewed badge screenshot baseline.')
elif baseline.exists():
    expected = json.loads(baseline.read_text(encoding='utf-8'))
    changed = sorted(name for name in hashes.keys() | expected.keys() if hashes.get(name)!=expected.get(name))
    (out/'screenshot-checks.json').write_text(json.dumps({'screens':len(hashes),'changed':changed},indent=2)+'\n',encoding='utf-8')
    if changed:
        raise SystemExit('Badge screenshot changes require review: '+', '.join(changed))
    print(f'{len(hashes)} badge screenshots match the reviewed baseline.')
