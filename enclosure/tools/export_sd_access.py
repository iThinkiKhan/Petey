"""Add straight-sided front-only SD access and include the corrected longer buttons."""
from pathlib import Path
import json,sys,shutil
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import petey_p4_case as pc
from build123d import import_step,export_step,export_stl,Pos
BASE=pc.OUT/'Petey_P4_Repair_20261125'
OUT=pc.HERE/'out/daily_v9/Petey_P4_SD_Access_20261125'
for d in ('STEP','validation','pictures','source/tools'):(OUT/d).mkdir(parents=True,exist_ok=True)
old_frame_path=BASE/'STEP/frame_repair.step'
old_back_path=BASE/'STEP/back_repair.step'
reference_dir=BASE/'STEP'
if not old_frame_path.exists():
    reference_dir=pc.HERE.parent/'STEP'
    old_frame_path=reference_dir/'frame_before_sd.step'
    old_back_path=reference_dir/'back_repair.step'
old_frame=import_step(old_frame_path)
old_back=import_step(old_back_path)
cut=pc.sd_finger_cut()
frame=pc.frame()
back=old_back
key=import_step(reference_dir/'key_repair.step')
rows=[]
def check(name,ok,detail=''):
    rows.append({'check':name,'pass':bool(ok),'detail':detail})
    print(('PASS ' if ok else 'FAIL ')+name+' '+str(detail),flush=True)
def diff(a,b):return pc.vol(a-b)+pc.vol(b-a)
check('frame is one valid solid',frame.is_valid and len(frame.solids())==1)
check('back is one valid solid',back.is_valid and len(back.solids())==1)
check('only SD recess changes the current frame',diff(frame,old_frame-cut)<.001)
check('rear case geometry exactly unchanged',diff(back,old_back)<.001)
check('finger corridor clear through both halves',pc.vol(cut & frame)<.001 and pc.vol(cut & back)<.001)
check('scallop is centred on SD slot',abs(pc.SD_FINGER_Y-sum(pc.COMPONENTS['SD1_ASM'][2:4])/2)<.05)
check('scallop opens from the front lip',abs(pc.SD_FINGER_TOP-pc.RIM_Z)<1e-8)
check('straight recess is 16 mm wide and 8 mm deep',abs(pc.SD_FINGER_WIDTH-16)<1e-8 and abs(pc.SD_FINGER_DEPTH-8)<1e-8)
check('front and back still meet without overlap',pc.vol(frame & back)<.001)
floor=pc.bx(-pc.HALF_W,pc.HALF_W,-pc.HALF_L,pc.HALF_L,pc.BACK_Z,pc.BACK_Z+pc.BACK_T)
check('rear floor unchanged',diff(back & floor,old_back & floor)<.001)
check('recess stays 5.6 mm in front of rear-case seam',abs(pc.SD_FINGER_TOP-pc.SD_FINGER_DEPTH-pc.PLATE_BACK-5.6)<1e-8)
removed=old_frame-frame
check('new material removal is above the existing SD scoop',removed.bounding_box().min.Z>=-4.3-1e-6)
guard=pc.bx(pc.SD_FINGER_INNER_X+.01,-31.2,-5.2,13.5,-4.3,pc.LEDGE_Z)
check('inner screen-side support land retained',diff(frame & guard,old_frame & guard)<.001)
for y in pc.KEY_Y:
    for travel in (0,.65):
        check(f'button {y} clears frame at travel {travel}',pc.vol((Pos(travel,y,0)*key) & frame)<.001)
original_key=import_step(reference_dir/'key_before.step')
check('packaged long key matches canonical model',diff(key,pc.key())<.001)
inside=pc.bx(-pc.HALF_W,-29,-3,3,pc.KEY_Z-3,pc.KEY_Z+3)
check('button collar and contact pin unchanged from original',diff(key & inside,original_key & inside)<.001)
protrusion=-pc.HALF_W-key.bounding_box().min.X
old_protrusion=-pc.HALF_W-original_key.bounding_box().min.X
check('outer stem is exactly 1 mm longer',abs(protrusion-old_protrusion-1)<1e-8)
check('nominal outside projection is 1.5 mm',abs(protrusion-1.5)<1e-8)
check('outside projection after modeled 0.65 mm press is 0.85 mm',abs(protrusion-.65-.85)<1e-8)
flange=key & pc.bx(-40,-29,2,2.5,pc.KEY_Z-.7,pc.KEY_Z+1.5)
outer_stop=-33-flange.bounding_box().min.X
inner_stop=-31.2-flange.bounding_box().max.X
check('stem stays 0.8 mm outside at geometric inward collar stop',abs(protrusion-inner_stop-.8)<1e-8)
for y in pc.KEY_Y:
    for travel in (outer_stop,inner_stop):
        check(f'button {y} clears at collar limit {travel:.3f}',pc.vol((Pos(travel,y,0)*key) & frame)<.001)
glass=pc.import_brep(pc.GLASS_LCD)
check('display and FPC clear frame',pc.vol(frame & glass)<.001)
check('display clearance at least 0.25 mm',frame.distance_to(glass)>=.25-1e-6)
for i,k in enumerate(pc.ribbon_keepouts()):
    check(f'FPC allowance {i+1} remains clear',pc.vol(frame & k)<.001 and pc.vol(back & k)<.001)
for ref in ('J2_ASM','H8_ASM','J3_ASM'):
    v=pc.COMPONENTS[ref]
    p=pc.bx(v[0],v[1],v[2],v[3],pc.PLATE_BACK-.1,pc.PLATE_FRONT+.01)
    check(ref+' frame access retained',pc.vol(frame & p)<.001)
v=pc.COMPONENTS['J3_ASM']
p=pc.bx(v[0],v[1],v[2],v[3],pc.BACK_Z-.1,pc.PLATE_FRONT+.01)
check('GPIO remains open through rear and frame',pc.vol(frame & p)<.001 and pc.vol(back & p)<.001)
check('battery and speaker remain clear',pc.vol(back & pc.battery_model())<.001 and pc.vol(back & pc.speaker_model())<.001)
for label,part in [('frame',frame),('back',back)]:
    b=pc.print_orient(label,part).bounding_box()
    check(label+' fits printer volume',b.size.X<=220 and b.size.Y<=220 and b.size.Z<=250)
report={'passed':all(r['pass'] for r in rows),'checks':rows,
        'finger_recess':{'width_mm':16,'depth_from_front_lip_mm':8,'centre_y':pc.SD_FINGER_Y,
                         'top_z':pc.SD_FINGER_TOP,'bottom_z':pc.SD_FINGER_TOP-pc.SD_FINGER_DEPTH,
                         'shape':'straight-sided rectangular recess',
                         'distance_to_rear_seam_mm':5.6,'inner_x':pc.SD_FINGER_INNER_X},
        'scope':'Only the front frame changes. Rear shell exactly unchanged. GPIO, battery exit, no-tabs and longer keys retained.',
        'buttons':{'original_projection_mm':old_protrusion,'long_key_projection_mm':protrusion,
                   'modeled_press_mm':.65,'projection_after_modeled_press_mm':protrusion-.65,
                   'geometric_collar_limits_mm':[outer_stop,inner_stop],
                   'physical_fit':'Long keys have not been tried in the printed case. Gap, switch stroke and real seating remain physical checks.'},
        'physical_fit':'CAD checked; actual index-finger reach and card-release feel not physically tested.'}
(OUT/'validation/sd_access_checks.json').write_text(json.dumps(report,indent=2))
if not report['passed']:raise SystemExit('SD access checks failed')
for n,s,filename in [('frame',frame,'01_frame_SD_finger_access')]:
    export_step(pc.baked(s),OUT/'STEP'/(n+'_repair.step'))
    stl=OUT/(filename+'.stl')
    export_stl(pc.baked(pc.print_orient(n,s)),stl,tolerance=.01,angular_tolerance=.15)
    pc.snap_stl(stl)
key_stl=OUT/'03_key_long_stem_print3.stl'
export_stl(pc.baked(pc.print_orient('key',key)),key_stl,tolerance=.01,angular_tolerance=.15)
pc.snap_stl(key_stl)
for n,s in [('sd_finger_cut',cut),('frame_before_sd',old_frame),('back_repair',back)]:
    export_step(pc.baked(s),OUT/'STEP'/(n+'.step'))
for n in ('key_repair','key_before','battery_reference','speaker_reference','lead_reference'):
    shutil.copy2(reference_dir/(n+'.step'),OUT/'STEP'/(n+'.step'))
print('SD ACCESS EXPORTED',OUT,flush=True)
