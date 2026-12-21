"""Dimensioned repair template: vector PDF, printed at Actual Size on Letter paper."""
from pathlib import Path
import json,sys,textwrap
from reportlab.pdfgen import canvas
from reportlab.lib.pagesizes import letter
from reportlab.lib.units import mm
from reportlab.lib.colors import HexColor,white
from pypdf import PdfReader

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'out/daily_v8/Petey_P4_Repair_20261125'
checks=json.loads((OUT/'validation/repair_checks.json').read_text())
assert checks['passed']
PDF=OUT/'BAT_RTC_Cut_Guide.pdf'
c=canvas.Canvas(str(PDF),pagesize=letter)
c.setTitle('Petey P4 repair - BAT, open GPIO, battery orientation, wall relief and buttons')
c.setAuthor('Petey enclosure repair - 25 November 2026')
INK=HexColor('#202b35');GREY=HexColor('#929ba3');LIGHT=HexColor('#e9edf0')
GREEN=HexColor('#146c43');PALE=HexColor('#dff3e6');ORANGE=HexColor('#d77b13');BLUE=HexColor('#236c9b')
PURPLE=HexColor('#793e9c')
def text(x,y,s,size=9,bold=False,color=INK):
    c.setFillColor(color);c.setFont('Helvetica-Bold' if bold else 'Helvetica',size)
    c.drawString(x*mm,y*mm,s)
def lines(x,y,items,size=9,step=4.8):
    for i,s in enumerate(items):text(x,y-i*step,s,size)
def para(x,y,s,width=36,size=9,step=4.7):
    ls=textwrap.wrap(s,width=width);lines(x,y,ls,size,step);return y-len(ls)*step
def line(x0,y0,x1,y1,color=INK,width=.6):
    c.setStrokeColor(color);c.setLineWidth(width);c.line(x0*mm,y0*mm,x1*mm,y1*mm)
def arrow(x0,y0,x1,y1,color=INK):
    import math
    line(x0,y0,x1,y1,color)
    a=math.atan2(y1-y0,x1-x0)
    for d in (-.42,.42):line(x1,y1,x1-2*math.cos(a+d),y1-2*math.sin(a+d),color)
def rect(x,y,w,h,fill=None,stroke=INK,r=0,width=.6):
    c.setStrokeColor(stroke);c.setLineWidth(width)
    c.setFillColor(fill or white)
    if r:c.roundRect(x*mm,y*mm,w*mm,h*mm,r*mm,stroke=1,fill=bool(fill))
    else:c.rect(x*mm,y*mm,w*mm,h*mm,stroke=1,fill=bool(fill))
def circle(x,y,r,color=GREY):
    c.setStrokeColor(color);c.setLineWidth(.5);c.circle(x*mm,y*mm,r*mm,stroke=1,fill=0)
def footer(page):
    text(18,11,'Petey P4 / 25 Nov 2026 / models and paper guide only - no G-code',8,color=GREY)
    text(190,11,str(page),8,color=GREY)

text(18,263,'Keep RTC. Open BAT and GPIO.',17,True)
text(18,254,'PAGE 1: print at Actual Size / 100%. Turn OFF Fit to Page.',10,True)
text(18,247,'Use the rear of the empty frame: USB end UP, 40-pin-header side LEFT.',9.5)
text(18,241,'Existing RTC and speaker openings must align with the grey outlines below.',9.5)

cx,cy=78,143
rect(cx-35.7,cy-59.5,71.4,119,stroke=INK,r=5.1,width=1)
# Existing holes and openings viewed from REAR: horizontal coordinate is -X.
def rear_rect(x0,x1,y0,y1,fill=LIGHT,stroke=GREY,r=0):
    rect(cx-x1,cy+y0,x1-x0,y1-y0,fill,stroke,r)
rear_rect(15.9,29.9,-40.4,-31)
rear_rect(-30,-16,27.5,35)
for x,y in [(-27,-54),(27,-54),(-28.3,53),(28.3,53)]:circle(cx-x,cy+y,1.4)
for x,y in [(-25,-43.75),(25,-43.75),(-25,48.25),(25,48.25)]:circle(cx-x,cy+y,1.55)
rear_rect(20,32,20.5,30.5,PALE,GREEN,1)
rear_rect(21.9,29.7,-31.4,21.1,HexColor('#eee2f5'),PURPLE)
text(50,cy-6,'GPIO',7,True,PURPLE)
bx,by=cx-26,cy+25.5
c.setDash(2,2);line(bx-8,by,bx+8,by,GREEN);line(bx,by-7,bx,by+7,GREEN);c.setDash()
text(cx-12,cy+64,'USB END',10,True)
text(cx-14,cy-65,'WI-FI END',9,True)
c.saveState();c.translate((cx-41)*mm,(cy-26)*mm);c.rotate(90)
c.setFont('Helvetica-Bold',8);c.setFillColor(INK);c.drawString(0,0,'40-PIN HEADER SIDE');c.restoreState()
c.saveState();c.translate((cx+41)*mm,(cy-26)*mm);c.rotate(90)
c.setFont('Helvetica-Bold',8);c.setFillColor(INK);c.drawString(0,0,'BUTTON / microSD SIDE');c.restoreState()
text(46.2,cy-35.7,'KEEP RTC',6.6,True)
text(94.5,cy+30.5,'SPK',7,True)
line(cx-32,cy+34,cx-20,cy+34,GREEN)
line(cx-32,cy+31.8,cx-32,cy+35.5,GREEN)
line(cx-20,cy+31.8,cx-20,cy+35.5,GREEN)
text(cx-31.5,cy+36,'12.0 mm',8,True,GREEN)
line(cx-34,cy+20.5,cx-34,cy+30.5,GREEN)
text(cx-48,cy+24,'10.0',7.7,True,GREEN)

text(132,216,'NEW BAT / J2',11,True,GREEN)
y=208
y=para(132,y,'Green: new 12 x 10 mm BAT opening. Keep corners rounded (about R1).',32)
y-=4
y=para(132,y,'Its centre is 34.0 mm from the OUTSIDE USB-end edge and 9.7 mm from the OUTSIDE header-side edge.',32)
y-=4
y=para(132,y,'Nearest cut edges: 29.0 mm from USB end; 3.7 mm from header side.',32)
y-=4
y=para(132,y,'Before cutting: remove the screen/PCB module and battery. Keep the module together; protect the natural ribbon bend.',32)
y-=4
y=para(132,y,'Confirm J2/BAT on your board. Mark the hole slightly undersize, then file to the outline and test the plug.',32)
arrow(129,213,bx+5,by+1,GREEN)
text(18,68,'SCALE CHECK - this line must measure exactly 50 mm:',9,True)
line(18,60,68,60,INK,1.2);line(18,58,18,62);line(68,58,68,62)
text(34,54,'50 mm',9,True)
lines(18,41,[
    'Check the 50 mm line and existing mounting-hole alignment before using the paper as a template.',
    'Purple GPIO slot: remove its blind floor completely, 52.5 x 7.8 mm. Keep surrounding rails.',
    'Page 2: wall/buttons. Page 3: battery corner. Page 4: matching rear GPIO opening.'],9,5)
footer(1);c.showPage()

text(18,263,'Longer buttons and the 1 mm wall trim',17,True)
text(18,253,'PAGE 2: explanatory views. Do not use these as cutting templates.',9.5,True)
text(18,245,'Button side-section, enlarged 6x',10,True)
ox,oy,s=43,218,6
def rr(u,v,w,h,fill,stroke=INK):rect(ox+u*s,oy+v*s,w*s,h*s,fill,stroke,width=.6)
rr(0,-3,4.9,6.2,LIGHT)
rr(0,-1.8,2.8,3.6,white,white)
rr(2.7,-2.5,1.8,5,white,white)
rr(4.4,-1.15,.5,2.3,white,white)
rr(5.3,-1.15,4.3,2.3,GREY)
# Actual central section of the D-flat plunger: long stem, collar, contact pin.
rr(-1.5,-.8,4.31,2.3,HexColor('#82b6d4'))
rr(2.8,-.8,1,3,HexColor('#82b6d4'))
rr(3.79,-.8,1.26,1.7,HexColor('#82b6d4'))
c.setDash(2,2);line(ox-.5*s,oy-.8*s,ox-.5*s,oy+1.5*s,ORANGE);c.setDash()
text(22,239,'OUTSIDE',9,True)
text(83,239,'PCB SWITCH',9,True)
text(23,196,'Long stem OUT',9,True,BLUE)
text(58,190,'Collar INSIDE',9,True,BLUE)
text(80,196,'Short pin to switch',9,True,BLUE)
text(132,236,'Replace just the plungers',10,True)
para(132,228,'New outer stem: +1.0 mm. It protrudes 1.5 mm at rest, versus 0.5 mm before.',33)
para(132,205,'Contact pin and collar are unchanged. The 0.25 mm switch gap stays unchanged.',33)
text(18,178,'Wi-Fi-end inner wall - remove 1 mm of inward projection',11,True,ORANGE)
lines(18,171,[
    'Screen side facing you: USB ports RIGHT, RTC opening at bottom LEFT.',
    'Trim the inner face toward the outer end: old 9.9 mm end-wall depth becomes 8.9 mm.',
    'Keep the mounting-plate floor, outer rim and screw supports. This is NOT a through-slot.'],9,5)
fx,fy,sc=105,91,1.2
rect(fx-59.5*sc,fy-35.7*sc,119*sc,71.4*sc,stroke=INK,r=5.1*sc,width=1)
rect(fx-49.6*sc,fy-30.8*sc,(55.4+49.6)*sc,61.6*sc,stroke=GREY,width=.5)
rect(fx-50.6*sc,fy-30.8*sc,sc,61.6*sc,fill=HexColor('#f6d4a5'),stroke=ORANGE,width=.5)
def front_rect(x0,x1,y0,y1,fill,stroke):
    rect(fx+y0*sc,fy-x1*sc,(y1-y0)*sc,(x1-x0)*sc,fill,stroke,width=.6)
front_rect(15.9,29.9,-40.4,-31,LIGHT,GREY)
front_rect(20,32,20.5,30.5,PALE,GREEN)
front_rect(21.9,29.7,-31.4,21.1,HexColor('#eee2f5'),PURPLE)
text(fx-9*sc,fy-26*sc,'GPIO',8,True,PURPLE)
text(fx-38.5*sc,fy-24.5*sc,'RTC',8,True)
text(fx+21.4*sc,fy-26*sc,'BAT',8,True,GREEN)
for x,y in [(-27,-54),(27,-54),(-28.3,53),(28.3,53)]:circle(fx+y*sc,fy-x*sc,1.4*sc)
for x,y in [(-25,-43.75),(25,-43.75),(-25,48.25),(25,48.25)]:circle(fx+y*sc,fy-x*sc,1.55*sc)
for x in (-8.6,8.6):line(fx+59.5*sc,fy-x*sc-3,fx+59.5*sc,fy-x*sc+3,BLUE,2)
text(179,94,'USB',8,True,BLUE)
text(20,106,'1 mm',8,True,ORANGE);arrow(29,104,fx-50.1*sc,fy+5,ORANGE)
text(72,138,'SCREEN-SIDE REFERENCE VIEW',8.5,True)
lines(18,34,[
    'Print 3 longer plungers; no new back is required to use them.',
    'If locator sockets are unusable, trim the four matching back tabs flush with the mating rim.',
    'Keep the screw posts. The four case screws retain the two halves.'],9,5)
footer(2);c.showPage()

text(18,263,'Battery wire: the corrected corner',17,True)
text(18,253,'Inside the open rear shell, speaker at TOP: wire at battery TOP RIGHT.',10,True)
text(18,246,'Same corner in screen-facing landscape with USB RIGHT: battery BOTTOM RIGHT.',9.5)
bcx,bcy,bs=84,163,1.3
def br(x0,x1,y0,y1,fill=None,stroke=GREY):
    rect(bcx+x0*bs,bcy+y0*bs,(x1-x0)*bs,(y1-y0)*bs,fill,stroke,width=.7)
rect(bcx-35.7*bs,bcy-59.5*bs,71.4*bs,119*bs,stroke=INK,r=5.1*bs,width=1)
br(-21.9,14.9,-44,21.8,HexColor('#e2e6e9'),INK)
br(-13,13,25,51,HexColor('#bac0c5'),INK)
text(69,213,'SPEAKER',8,True)
text(62,145,'BATTERY',10,True)
br(4.9,16.1,21.8,23.0,HexColor('#c6edce'),GREEN)
br(14.9,16.1,17.8,23.0,HexColor('#c6edce'),GREEN)
arrow(12.4*bs+bcx,18*bs+bcy,12.4*bs+bcx,27.5*bs+bcy,ORANGE)
text(139,219,'WIRE EXIT',10,True,ORANGE)
arrow(139,216,bcx+13*bs,bcy+23*bs,ORANGE)
y=204
y=para(139,y,'Green: open 10 mm of end fence, remove the complete corner, and return 4 mm down the adjoining long fence.',25)
y-=4
y=para(139,y,'Remove battery and screen/PCB module before trimming. Keep the floor and outer case wall.',25)
y-=4
y=para(139,y,'Old opposite opening can stay open. Keep the soft retaining ties.',25)
text(18,73,'Reuse your printed back',11,True)
lines(18,65,[
    'Orient the cell so its leads naturally leave the marked corner. Keep the pouch flat and unbent.',
    'Route gently toward J2/BAT, above the speaker cradle edge, with slack and no pinching.',
    'The orange FreeCAD lead is illustrative; actual lead length and bend suitability are unmeasured.',
    'Optional 02_back_BAT_wire_bottom_right.stl includes the full corner and 4 mm return.',
    'Smooth rear and knurled sides remain; old gap fenced, no locator tabs. No new stand needed.'],9,5)
footer(3);c.showPage()

text(18,263,'Rear GPIO access - through the back',17,True)
text(18,254,'PAGE 4: print at Actual Size / 100%. Turn OFF Fit to Page.',10,True)
text(18,247,'OUTSIDE of the empty rear shell: speaker/grille TOP, header side LEFT.',9.5)
text(18,241,'Align the four screw holes and speaker grille. Remove electronics before cutting.',9.5)
cx,cy=78,143
rect(cx-35.7,cy-59.5,71.4,119,stroke=INK,r=5.1,width=1)
for x,y in [(-27,-54),(27,-54),(-28.3,53),(28.3,53)]:circle(cx-x,cy+y,2.25)
for i in range(6):
    yy=30.75+i*2.9
    rear_rect(-8,8,yy-.8,yy+.8,LIGHT,GREY,.8)
rear_rect(20.8,30.8,-32.65,22.35,HexColor('#eee2f5'),PURPLE,1)
text(cx-18,cy+64,'SPEAKER END',9,True)
text(cx-15,cy-65,'WI-FI END',9,True)
text(132,216,'NEW REAR GPIO',11,True,PURPLE)
y=208
y=para(132,y,'Cut the purple 10 x 55 mm through-opening with R1 corners. It aligns with the inner frame slot and J3 header.',32)
y-=4
y=para(132,y,'Opening centre: 64.65 mm from the OUTSIDE speaker/USB end; 9.9 mm from the OUTSIDE header-side edge.',32)
y-=4
y=para(132,y,'Keep the outer walls, screw supports and battery ties. Start undersize and file smooth.',32)
y-=4
y=para(132,y,'GPIO is now accessible with the case assembled. Actual plugs must also fit the 7.8 x 52.5 mm inner-frame slot.',32)
arrow(129,213,cx-25.8,cy-5.15,PURPLE)
text(18,68,'SCALE CHECK - this line must measure exactly 50 mm:',9,True)
line(18,60,68,60,INK,1.2);line(18,58,18,62);line(68,58,68,62)
text(34,54,'50 mm',9,True)
lines(18,41,[
    'This page applies to the rear shell; page 1 applies to the separate inner frame.',
    'Use the matching updated back STL if you prefer reprinting. No positioning tabs are present.',
    'GPIO opening is aligned through both halves. Verify connector fit without forcing it.'],9,5)
footer(4);c.save()

r=PdfReader(str(PDF))
assert len(r.pages)==4
assert all(abs(float(p.mediabox.width)-letter[0])<.01 and abs(float(p.mediabox.height)-letter[1])<.01 for p in r.pages)
assert '12.0 mm' in r.pages[0].extract_text() and '50 mm' in r.pages[0].extract_text()
(OUT/'validation/pdf_checks.json').write_text(json.dumps({'passed':True,'pages':4,'page_size':'US Letter',
    'template_scale':'1:1 on page 1; verify 50 mm reference line after printing',
    'rear_view_axes':'page right = negative board X; page up = positive board Y',
    'new_opening_mm':[12,10],'centre_from_usb_mm':34,'centre_from_header_side_mm':9.7},indent=2))
print(PDF)
