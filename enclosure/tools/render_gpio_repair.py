"""Render current repair solids without controlling a desktop or opening a CAD GUI."""
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent))
import render as r
from build123d import import_step,Rot
out=r.pc.OUT/'Petey_P4_Repair_20261125'
p={n:import_step(out/'STEP'/(n+'.step')) for n in
   ('back_repair','battery_reference','speaker_reference','lead_reference')}
pose=Rot(0,0,-90)
items=[(pose*p[n],c) for n,c in [('back_repair',(100,110,122)),
       ('battery_reference',(184,188,195)),('speaker_reference',(35,38,43)),
       ('lead_reference',(235,117,35))]]
r.panel(r.render(items,-45,45,8),
        'Current repair: rear GPIO open, 4 mm lead return, no positioning tabs',
        ['Actual exported solids. Orange lead is illustrative; battery ties and screw supports remain.']).save(out/'pictures/Current_Back_Repair.png')
pose=Rot(0,180,0)*Rot(0,0,90)
r.panel(r.render([(pose*p['back_repair'],(100,110,122))],-65,45,8),
        'Smooth rear: 10 x 55 mm GPIO access, aligned with the inner frame',
        ['Knurled sides and speaker grille retained. No printer presets or G-code included.']).save(out/'pictures/Current_Rear_GPIO.png')
print('CURRENT REPAIR PREVIEWS RENDERED',flush=True)
