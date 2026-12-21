"""V12 previews rendered from exported solids, including a print-only coupon plate."""
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent))
import render as r
from build123d import import_step, Pos
pc=r.pc
out=pc.HERE/'out/daily_v12/Petey_P4_Button_Clearance_20261125'
p={n:import_step(out/'STEP'/(n+'.step')) for n in ('frame','rear','button','coupon_front','coupon_rear','rear_supports')}
blue,gray,orange=(111,143,163),(115,139,125),(235,142,48)
y=pc.KEY_Y[1]
items=[(p['coupon_front'],blue),(Pos(0,y,-6)*p['button'],orange),(Pos(0,0,-15)*p['coupon_rear'],gray)]
r.panel(r.render(items,180,-28,20),'V12: pocket + button + rear-cover support',
    ['Slide the orange button into the blue pocket from below; long stem outward.',
     'The rear-cover support closes the pocket bottom. No separate keeper.']).save(out/'pictures/Coupon_Assembly.png')
section=pc.bx(-39,-29,y-.15,y+.15,pc.BACK_Z,pc.RIM_Z)
items=[(p['coupon_front']&section,blue),(p['coupon_rear']&section,gray),((Pos(0,y,0)*p['button'])&section,orange)]
r.panel(r.render(items,-90,0,28),'Coupon section - seated button and integral support',
    ['V12 support top is 0.4 mm lower: 0.8 mm total vertical room for the collar.',
     'Physical retest required: fit rear fully and check free sliding. No spring or switch.']).save(out/'pictures/Coupon_Section.png')
items=[(p['frame'],blue)]+[(Pos(0,yy,-8)*p['button'],orange) for yy in pc.KEY_Y]+[(Pos(0,0,-26)*p['rear'],gray)]
r.panel(r.render(items,180,-28,7),'V12: individual button pockets, no loose keeper',
    ['Print a matched front and rear, plus three buttons. Stand and plaque are unchanged.',
     'All three retaining supports are part of the rear shell.']).save(out/'pictures/Case_Exploded.png')
# Model-only layout preview. These parts are independent meshes at Z=0,
# displayed together for identification, not sliced or packaged with settings.
wall=pc.print_orient('coupon_front',p['coupon_front'])
rear=pc.print_orient('coupon_rear',p['coupon_rear'])
key=pc.print_orient('button',p['button'])
items=[(Pos(-13,0,0)*wall,blue),(Pos(0,0,0)*rear,gray),(Pos(13,0,0)*key,orange)]
r.panel(r.render([(rear,gray)],-60,40,22),'Reprint ONLY this revised rear coupon',
    ['Reuse the existing V11 front coupon and button. The support top is relieved.',
     'Model only; use your saved presets. Full case print remains on hold.']).save(out/'pictures/Coupon_Reprint_This_Only.png')
print('V12 ACTUAL-GEOMETRY PREVIEWS COMPLETE',flush=True)
