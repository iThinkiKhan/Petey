"""Actual solid renders for the assembly guide; no desktop interaction."""
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent))
import render as r
from build123d import import_step,Pos
pc=r.pc
out=pc.HERE/'out/daily_v10/Petey_P4_Button_Mount_20261125'
p={n:import_step(out/'STEP'/(n+'.step')) for n in ('frame','keeper','button','fit_wall_5mm','fit_keeper')}
frame_col,keeper_col,key_col=(111,143,163),(54,157,105),(235,142,48)
parts=[(p['frame'],frame_col)]+[(Pos(0,y,-8)*p['button'],key_col) for y in pc.KEY_Y]+[(Pos(0,0,-15)*p['keeper'],keeper_col)]
r.panel(r.render(parts,180,-30,8),'V10: load buttons from rear, then fit keeper',
        ['Blue: front frame. Orange: 3 new buttons. Green: removable keeper.',
         'Rear cover is removed for assembly; it captures the keeper when closed.']).save(out/'pictures/Assembly_Exploded.png')
region=pc.bx(-40,-29,-31,-5,-30,1)
parts=[(p['frame']&region,frame_col)]+[((Pos(0,y,-4)*p['button'])&region,key_col) for y in pc.KEY_Y]+[((Pos(0,0,-10)*p['keeper'])&region,keeper_col)]
r.panel(r.render(parts,0,-25,12),'Rear-open loading channels and keeper - detail',
        ['Buttons lower into wall pockets; no collar has to squeeze through a round hole.']).save(out/'pictures/Loading_Detail.png')
y=pc.KEY_Y[1]
parts=[(p['fit_wall_5mm'],frame_col),(Pos(0,y,-7)*p['button'],key_col),(Pos(0,0,-12)*p['fit_keeper'],keeper_col)]
r.panel(r.render(parts,180,-25,22),'Print this 5 mm wall sample first',
        ['Fit_Check: wall + keeper sample, plus ONE production button.',
         'Hold keeper flush by hand and check free loading/motion; no switch is included.']).save(out/'pictures/Fit_Sample.png')
section=pc.bx(-39,-29,y-.15,y+.15,pc.KEY_Z-4,pc.KEY_Z+3)
parts=[(p['frame']&section,frame_col),(p['keeper']&section,keeper_col),((Pos(0,y,0)*p['button'])&section,key_col)]
r.panel(r.render(parts,-90,0,40),'Installed middle button - actual section',
        ['Keeper supports collar from below. Frame provides positive axial stops.',
         '5 mm rim allowance: 1.5 mm exposed at rest; 0.85 mm after modeled press.']).save(out/'pictures/Button_Installed_Section.png')
print('BUTTON MOUNT PREVIEWS COMPLETE',flush=True)
