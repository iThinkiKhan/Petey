"""V14 coupon print part and actual solid end states; no desktop input."""
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent))
import render as r
from build123d import import_step,Pos
pc=r.pc
out=pc.HERE.parent if (pc.HERE.parent/'STEP/frame.step').exists() else pc.HERE/'current'
(out/'pictures').mkdir(parents=True,exist_ok=True)
p={n:import_step(out/'STEP'/(n+'.step')) for n in ('frame','rear','button','coupon_front','coupon_rear')}
blue,green,orange=(111,143,163),(115,139,125),(235,142,48)
wall=pc.print_orient('coupon_front',p['coupon_front'])
r.panel(r.render([(wall,blue)],-60,40,23),'Print ONLY this new front coupon',
    ['Original print-bed support restored for 2.8 mm; wider groove starts above it.',
     'Reuse the V11 rear coupon and button. Flat supplied face on bed; model only.']).save(out/'pictures/Print_This_Front_Only.png')
y=pc.KEY_Y[1]
section=pc.bx(-40,-29,y-.15,y+.15,-11.0,-4.8)
panels=[]
for dx,label in [(-.8,'OUT: pull the stem outward first'),(.7,'IN: press stem toward inside')]:
    items=[(p['coupon_front']&section,blue),(p['coupon_rear']&section,green),((Pos(dx,y,0)*p['button'])&section,orange)]
    panels.append(r.panel(r.render(items,-90,0,52,viewport=((-39,-11),(-29,-4.8))),label,
        ['Orange slides horizontally in this section.',
         'The rear retains it; the coupon has no spring.']))
r.grid(panels,2).save(out/'pictures/Press_Travel_Section.png')
items=[(p['coupon_front'],blue),(Pos(0,y,-6)*p['button'],orange),(Pos(0,0,-15)*p['coupon_rear'],green)]
r.panel(r.render(items,180,-28,21),'V14 assembly: new front, same rear and button',
    ['Install through open slot, seat rear, then test pressing along stem.',
     'Full case remains on hold until the physical coupon passes.']).save(out/'pictures/Coupon_Assembly.png')
print('V14 ACTUAL SOLID PREVIEWS COMPLETE',flush=True)
