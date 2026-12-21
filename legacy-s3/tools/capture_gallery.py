"""Convert host LVGL captures to PNG and assemble a review sheet."""
from pathlib import Path
root = Path(__file__).resolve().parents[1]
from PIL import Image, ImageDraw, ImageFont
files = ['desk-home','desk-timers','desk-radio','desk-setup','desk-idle',
         'desk-voice','badge-home','badge-qr','badge-projects','badge-moods',
         'badge-radio-fixture','settings','badge-exit']
out = root / 'evidence'
sheet = Image.new('RGB', (5*352, 3*536+60), '#081018')
draw = ImageDraw.Draw(sheet)
try: font = ImageFont.truetype('C:/Windows/Fonts/segoeui.ttf', 18)
except OSError: font = ImageFont.load_default()
draw.text((16, 12), 'PETEY  /  Actual LVGL firmware pages rendered on PC  /  Radio sample uses test fixtures', font=font, fill='#a2b1bd')
for i, name in enumerate(files):
    img = Image.open(out / (name+'.ppm'))
    img.save(out / (name+'.png'))
    x, y = (i%5)*352+16, (i//5)*536+60
    sheet.paste(img, (x,y))
    draw.text((x,y+490),name,font=font,fill='#f1f5f4')
sheet.save(out/'ui-review.png')
