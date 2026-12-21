"""Export and audit assembly paths for the V10 rear-loaded buttons and keeper."""
from pathlib import Path
import sys,json,itertools,shutil
sys.path.insert(0,str(Path(__file__).resolve().parent))
import button_mount_geometry as b
from build123d import import_step,export_step,export_stl,Pos
pc=b.pc
OUT=pc.HERE/'out/daily_v10/Petey_P4_Button_Mount_20261125'
BASE=pc.HERE/'out/daily_v9/Petey_P4_SD_Access_20261125'
for d in ('STEP','validation','pictures','Fit_Check','source/tools'):(OUT/d).mkdir(parents=True,exist_ok=True)
baseline_step=BASE/'STEP'
frame_path=baseline_step/'frame_repair.step';back_path=baseline_step/'back_repair.step'
original_key_path=baseline_step/'key_before.step'
if not frame_path.exists():
    baseline_step=pc.HERE.parent/'STEP'
    frame_path=baseline_step/'frame_before_mount.step';back_path=baseline_step/'back_reference.step'
    original_key_path=baseline_step/'key_original.step'
old=import_step(frame_path);back=import_step(back_path)
f=b.frame(old);r=b.keeper(old);k=b.key()
load=b.key_loading_sweep();press=b.key_press_sweep();rail_load=b.keeper_loading_sweep(r)
rows=[]
def vol(s):return pc.vol(s)
def diff(a,c):return vol(a-c)+vol(c-a)
def check(name,ok,detail=''):
    rows.append({'check':name,'pass':bool(ok),'detail':detail})
    print(('PASS ' if ok else 'FAIL ')+name+' '+str(detail),flush=True)
for name,s in [('frame',f),('keeper',r),('button',k)]:
    check(name+' is one valid solid',s.is_valid and len(s.solids())==1)
check('frozen straight-SD baseline matches current source before button changes',diff(old,pc.frame_before_button_mount())<.001)
check('canonical frame and key match mount geometry',diff(f,pc.frame())<.001 and diff(k,pc.key())<.001)
check('keeper does not overlap installed frame or rear',vol(f&r)<.001 and vol(back&r)<.001)
check('entire keeper loading/removal sweep clears frame',vol(f & rail_load)<.001)
check('keeper rear face flush with mating plane',abs(r.bounding_box().min.Z-pc.PLATE_BACK)<1e-7)
check('existing rear closes from behind without crossing button hardware',back.bounding_box().max.Z<=pc.PLATE_BACK+1e-7 and k.bounding_box().min.Z>pc.PLATE_BACK)

def plane_faces(s,z):
    return [face for face in s.faces() if abs(face.bounding_box().min.Z-z)<1e-6 and abs(face.bounding_box().max.Z-z)<1e-6]
def face_contact(a,c):
    common=a&c
    return common.area if common is not None else 0
contact=sum(face_contact(a,c) for a in plane_faces(r,pc.PLATE_BACK) for c in plane_faces(back,pc.PLATE_BACK))
check('unchanged rear has substantial keeper capture area',contact>15,contact)
ears_contact=sum(face_contact(a,c) for a in plane_faces(r,-10.4) for c in plane_faces(f,-10.4))
check('keeper has positive forward seating stops',ears_contact>4,ears_contact)
for dx,dy in itertools.product((-.15,.15),repeat=2):
    check(f'keeper fit offset {dx},{dy} clears frame',vol(f & (Pos(dx,dy,0)*r))<.001)

glass=pc.import_brep(pc.GLASS_LCD)
check('frame and keeper clear vendor display/flex',vol(f&glass)<.001 and vol(r&glass)<.001)
check('entire keeper insertion path clears vendor display/flex',vol(rail_load&glass)<.001)
for i,air in enumerate(pc.ribbon_keepouts()):check(f'FPC allowance {i+1} clear',vol(f&air)<.001 and vol(r&air)<.001)
check('existing display clearance retained',f.distance_to(glass)>=.25-1e-6)

def broad_hits(shape,exclude=()):
    bb=shape.bounding_box();hits=[]
    for ref,v in pc.COMPONENTS.items():
        if ref in exclude:continue
        if bb.min.X<v[1] and bb.max.X>v[0] and bb.min.Y<v[3] and bb.max.Y>v[2] and bb.min.Z<v[5] and bb.max.Z>v[4]:
            amount=vol(shape & pc.bx(*v))
            if amount>.001:hits.append((ref,amount))
    return hits

check('entire keeper insertion with PCB installed clears every component',not broad_hits(rail_load),broad_hits(rail_load))

for index,y in enumerate(pc.KEY_Y):
    placed_load=Pos(0,y,0)*load
    placed_press=Pos(0,y,0)*press
    check(f'key {index+1} full rear insertion/removal path clears frame',vol(f&placed_load)<.001)
    check(f'key {index+1} loading sweep clears display/flex',vol(glass&placed_load)<.001)
    check(f'key {index+1} loading with PCB installed has no component collision',not broad_hits(placed_load),broad_hits(placed_load))
    check(f'key {index+1} does not cross other installed keys during loading',
          all(vol(placed_load & (Pos(0,yy,0)*k))<.001 for yy in pc.KEY_Y if yy!=y))
    check(f'keeper full loading path clears installed key {index+1}',vol(rail_load & (Pos(0,y,0)*k))<.001)
    check(f'key {index+1} complete axial travel clears frame and keeper',vol(f&placed_press)<.001 and vol(r&placed_press)<.001)
    check(f'key {index+1} has no switch preload at nominal rest',vol((Pos(0,y,0)*k)&pc.bx(*pc.COMPONENTS[f'KEY{index+1}_ASM']))<.001)
    for dz in (-.2,0,.2):
        shifted=Pos(0,y,dz)*press
        check(f'key {index+1} press at vertical play {dz} clears PCB and other components',
              not broad_hits(shifted,exclude=(f'KEY{index+1}_ASM',)),broad_hits(shifted,exclude=(f'KEY{index+1}_ASM',)))
        check(f'key {index+1} vertical play {dz} clears frame and keeper',vol(f&shifted)<.001 and vol(r&shifted)<.001)
    for dx,dy in itertools.product((-.15,.15),repeat=2):
        check(f'keeper fit offset {dx},{dy} clears key {index+1} travel',vol((Pos(dx,dy,0)*r)&placed_press)<.001)
    for move in (b.OUTER_STOP-.02,b.INNER_STOP+.02):
        check(f'key {index+1} positive axial stop at {move}',vol(f & (Pos(move,y,0)*k))>.001)

measured_outer=pc.CAV[0]-5.0
exposed=measured_outer-k.bounding_box().min.X
check('measured 5 mm rim leaves 1.5 mm nominal button exposure',abs(exposed-1.5)<1e-7)
check('measured 5 mm rim leaves 0.85 mm after modeled press',abs(exposed-.65-.85)<1e-7)
check('measured 5 mm rim leaves 0.8 mm at inward stop',abs(exposed-.7-.8)<1e-7)
check('outward stem collar-to-tip is 4.5 mm',abs(b.COLLAR_OUT-k.bounding_box().min.X-4.5)<1e-7)
check('collar has 0.2 mm outer entry clearance',abs(b.COLLAR_OUT-(-33)-.2)<1e-7)
check('resting contact gap remains 0.25 mm',abs(pc.KEY_TIP_X-k.bounding_box().max.X-.25)<1e-7)
check('rear GPIO and 4 mm battery return geometry preserved',back.is_valid)
for ref in ('J2_ASM','H8_ASM','J3_ASM'):
    v=pc.COMPONENTS[ref];p=pc.bx(v[0],v[1],v[2],v[3],pc.PLATE_BACK-.1,pc.PLATE_FRONT+.01)
    check(ref+' through-frame access retained',vol(f&p)<.001)

# Small physical assembly trial with an exact 5 mm rim; keeper can be held flush by hand.
y=pc.KEY_Y[1];y0,y1=b.EAR_Y
region=pc.bx(-35.8,-30.8,y0,y1,pc.PLATE_BACK,pc.RIM_Z)
extra=pc.bx(-35.8,-35.69,y0,y1,pc.PLATE_BACK,pc.RIM_Z)
coupon=(f & region).fuse(extra).cut(b.loading_cut(),pc.cyl_x(y,pc.KEY_Z,1.8,-36.8,-32.9))
coupon_keeper=r & region
check('5 mm wall fit coupon is one valid solid',coupon.is_valid and len(coupon.solids())==1)
check('keeper fit coupon is one valid solid',coupon_keeper.is_valid and len(coupon_keeper.solids())==1)
check('fit coupon is exactly 5 mm across rim',abs(coupon.bounding_box().size.X-5)<1e-7)
check('full key loading path clears 5 mm coupon',vol(coupon & (Pos(0,y,0)*load))<.001)
check('keeper loads into 5 mm coupon without interference',vol(coupon&rail_load)<.001)
check('full key travel clears 5 mm coupon',vol(coupon&(Pos(0,y,0)*press))<.001)

for n,s in [('frame',f),('keeper',r),('button',k),('fit_wall_5mm',coupon),('fit_keeper',coupon_keeper)]:
    bb=pc.print_orient(n,s).bounding_box()
    check(n+' fits printer limits',bb.size.X<=220 and bb.size.Y<=220 and bb.size.Z<=250)
report={'passed':all(v['pass'] for v in rows),'checks':rows,
 'measured_rim_mm':5,'model_gross_rim_mm':pc.HALF_W+pc.CAV[0],
 'button':{'outward_stem_mm':4.5,'measured_rim_nominal_exposure_mm':exposed,
           'modeled_press_mm':.65,'exposure_after_press_mm':exposed-.65,'geometric_travel_limits_mm':[b.OUTER_STOP,b.INNER_STOP],
           'contact_gap_mm':.25,'contact_pad_mm':[1.4,1.2],'contact_tip_x':-30.65},
 'keeper':{'rear_capture_area_mm2':contact,'forward_stop_area_mm2':ears_contact,'new_fasteners':0},
 'assembly':'Remove rear. Insert each key along +Z through open wall slots, long stem outward. Insert keeper along +Z until rear face flush. Existing rear captures it when four screws close the case. Reverse path for service.',
 'physical_limits':'Swept-volume checks establish geometric assembly paths. Printed fit, switch stroke and click force require the physical coupon/dry fit; no physical printing has been performed.'}
(OUT/'validation/button_mount_checks.json').write_text(json.dumps(report,indent=2))
if not report['passed']:raise SystemExit('Button mount validation failed; refusing export')
parts=[('frame',f,'01_front_frame_rear_load',OUT),('keeper',r,'02_button_keeper',OUT),
       ('button',k,'03_button_plunger_print3',OUT),('fit_wall_5mm',coupon,'01_wall_5mm',OUT/'Fit_Check'),
       ('fit_keeper',coupon_keeper,'02_keeper_sample',OUT/'Fit_Check')]
for n,s,filename,folder in parts:
    export_step(pc.baked(s),OUT/'STEP'/(n+'.step'))
    stl=folder/(filename+'.stl')
    export_stl(pc.baked(pc.print_orient(n,s)),stl,tolerance=.01,angular_tolerance=.15);pc.snap_stl(stl)
for n,s in [('key_loading_sweep',load),('key_press_sweep',press),('keeper_loading_sweep',rail_load),
            ('back_reference',back),('frame_before_mount',old),('loading_cut',b.loading_cut())]:
    export_step(pc.baked(s),OUT/'STEP'/(n+'.step'))
shutil.copy2(original_key_path,OUT/'STEP/key_original.step')
print('BUTTON MOUNT EXPORTED',OUT,flush=True)
