"""Render straight-sided front-only SD access without desktop interaction."""
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent))
import render as r
from build123d import import_step,Pos
pc=r.pc
out=pc.HERE/'out/daily_v9/Petey_P4_SD_Access_20261125'
old=import_step(out/'STEP/frame_before_sd.step')
new=import_step(out/'STEP/frame_repair.step')
back=import_step(out/'STEP/back_repair.step')
key=import_step(out/'STEP/key_repair.step')
region=pc.bx(-40,-25,-13,20,-23,1)
def detail(frame):
    return [(frame & region,(115,146,166)),(back & region,(87,96,108)),
            (Pos(0,pc.KEY_Y[0],0)*key,(185,189,195))]
panels=[]
for title,f in [('Before: front rim blocks the approach',old),('After: straight sides open the front lip',new)]:
    panels.append(r.panel(r.render(detail(f),180,20,15),title,
                  ['SD edge detail; the rest of the case is hidden. Rear shell unchanged.']))
r.grid(panels,1).save(out/'pictures/SD_Access_Before_After.png')
r.panel(r.render([(new,(115,146,166))],160,28,8),
        'Front frame: 16 mm straight-sided SD finger access',
        ['Only the front frame changes. Keep the existing rear, buttons, stand and plaque.']).save(out/'pictures/SD_Front_Frame.png')
print('SD ACCESS PREVIEWS RENDERED',flush=True)

# Actual central key/wall sections, at the same modeled 0.65 mm inward press.
original_key=import_step(out/'STEP/key_before.step')
y=pc.KEY_Y[0]
section=pc.bx(-39,-29,y-.12,y+.12,pc.KEY_Z-3,pc.KEY_Z+3)
wall=new & section
panels=[]
for label,k,amount in [('Original key at 0.65 mm press',original_key,-.15),
                       ('Long key at 0.65 mm press',key,.85)]:
    items=[(wall,(115,146,166)),((Pos(.65,y,0)*k) & section,(229,137,45))]
    note=f'{abs(amount):.2f} mm '+('behind' if amount<0 else 'outside')+' modeled outer wall.'
    panels.append(r.panel(r.render(items,-90,0,35),label,
                  [note,'Section view; actual switch actuation has not been measured.']))
r.grid(panels,2).save(out/'pictures/Button_Travel_Comparison.png')
