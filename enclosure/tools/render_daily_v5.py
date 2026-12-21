"""Render the actual v5 solids for review; no slicer settings or G-code."""
from pathlib import Path
import sys
sys.path.insert(0, str(Path(__file__).resolve().parent))
import render as r
from build123d import import_step, Pos, Rot
pc = r.pc
p = {n: import_step(pc.OUT / (n + '.step')) for n in ('frame','back','key','stand','board_reference','battery_reference','speaker_reference','ribbon_keepout','flex_actual','texture_fine','texture_mottled')}
r.FRAME, r.BACK, r.KEYC, r.STAND = (61,68,77),(80,88,98),(46,51,56),(180,181,184)
keys = [(Pos(0,y,0)*p['key'],r.KEYC) for y in pc.KEY_Y]
case = [(p['frame'],r.FRAME),(p['back'],r.BACK),(p['board_reference'],(27,30,35))] + keys

def moved(items,pose):
    return [(pose*s,c) for s,c in items]

docked = moved(case,pc.case_on_stand())+[(p['stand'],r.STAND)]
r.panel(r.render(docked,-125,22,8),'Petey Daily v5 - pebbled case and open cradle',
        ['20 degree lean. Slim rails, rounded base, full screen and port access.',
         'Illustrative colours. PETG geometry is unprinted; verify actual ribbon and battery fit.']).save(pc.OUT/'Petey_Daily_v5_Desk.png')
rear_case = moved(case,Rot(0,180,0)*Rot(0,0,90))
views = [
    r.panel(r.render(docked,-125,22,5),'Assembled on the desk', ['Case lifts out freely; the stand supports the bezel and back.']),
    r.panel(r.render(docked,55,25,5),'Open from behind', ['Two rails leave the speaker grille clear.']),
    r.panel(r.render(rear_case,-65,55,5),'Texture built into the case', ['Rounded pebbles across the lower sides and two rear grip fields.']),
    r.panel(r.render([(p['stand'],r.STAND)],-125,25,5),'The stand on its own', ['82 x 92 mm base, two 8 mm rails; four rubber-foot recesses underneath.']),
]
r.grid(views,2).save(pc.OUT/'Petey_Daily_v5_Overview.png')
r.panel(r.render(rear_case,-65,55,8),'Texture detail - no added handles',
        ['Rounded grain is 0.3 mm high inside shallow panels. Peaks keep the original outline.',
         'Seam, fasteners, speaker outlet and internal ribbon allowances stay clear.']).save(pc.OUT/'Petey_Daily_v5_Texture.png')
frame = r.panel(r.render([(p['frame'],r.FRAME),(p['flex_actual'],(190,110,45))],-62,50,6),
                'Ribbon relief retained', ['Vendor-modeled flex shown in amber. Verify the actual natural bend.'])
inside = r.panel(r.render([(p['back'],r.BACK),(p['battery_reference'],r.CELL),(p['speaker_reference'],(35,35,40))],-62,50,6),
                 'Permanent speaker cradle and soft battery ties',
                 ['Bond only the speaker outer frame; keep the diaphragm and grille clear.'])
r.grid([frame,inside],2).save(pc.OUT/'Petey_Daily_v5_Inside.png')
print('Rendered v5 desk, overview, texture and inside views')

# Compare the two real sample geometries with their production texture facing out.
sample_views = []
for name,title,note in [
    ('texture_fine','Fine uniform grain - used on the case','Even 2.4 mm spacing with small natural variation.'),
    ('texture_mottled','Mottled grain - alternative sample','More variation in pebble size and position.')]:
    sample_views.append(r.panel(r.render([(Rot(0,180,0)*p[name],r.BACK)],-65,60,18),title,
                               [note,'32 x 26 mm sample. Print texture face down, like the back.']))
r.grid(sample_views,2).save(pc.OUT/'Petey_Daily_v5_Texture_Samples.png')
