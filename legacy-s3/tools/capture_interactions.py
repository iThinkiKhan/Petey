"""Review actual firmware Play and text-input screens rendered by host_check.py."""
from pathlib import Path
import sys
import hashlib
import json
import argparse
root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root/'.host'))
from PIL import Image, ImageDraw, ImageFont
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--record-baseline',action='store_true')
args=parser.parse_args()
names=['play-menu','play-numbers','play-memory-watch','play-memory-turn','play-story','play-story-choice','play-complete','play-public','voice-keyboard']
out=root/'evidence/interactions';out.mkdir(exist_ok=True)
sheet=Image.new('RGB',(3*344,3*530),'#0b1118');draw=ImageDraw.Draw(sheet)
font=ImageFont.truetype('C:/Windows/Fonts/segoeui.ttf',16)
hashes={}
for i,name in enumerate(names):
    page=Image.open(root/f'evidence/{name}.ppm').convert('RGB');page.save(out/f'{name}.png')
    hashes[name]=hashlib.sha256(page.tobytes()).hexdigest()
    x,y=(i%3)*344+12,(i//3)*530+12;sheet.paste(page,(x,y));draw.text((x,y+486),name,font=font,fill='#a2b1bd')
sheet.save(out/'review.png')
baseline=root/'tools/interaction-baseline.json'
if args.record_baseline:
    baseline.write_text(json.dumps(hashes,indent=2)+'\n',encoding='utf-8')
elif baseline.exists():
    expected=json.loads(baseline.read_text())
    changed=[k for k in hashes if hashes[k]!=expected.get(k)]
    if changed: raise SystemExit('Screens changed: '+', '.join(changed))
print('Reviewed 9 real firmware interaction screens.')
