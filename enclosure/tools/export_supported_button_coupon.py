"""V14 model-only handoff: wider groove and coupon, with the inward stop fixed."""
from pathlib import Path
import sys,json,shutil
sys.path.insert(0,str(Path(__file__).resolve().parent))
import supported_button_groove as b
from build123d import import_step,export_step,export_stl,Pos
pc=b.pc
OUT=pc.HERE.parent if (pc.HERE.parent/'STEP/frame_before_mount.step').exists() else pc.HERE/'current'
refs=OUT/'STEP'
old=import_step(refs/'frame_before_mount.step')
back=import_step(refs/'rear.step')
oldfront=import_step(refs/'front_baseline_v11.step')
oldcoupon=import_step(refs/'coupon_front_baseline_v11.step')
rearcoupon=import_step(refs/'coupon_rear.step')
front=b.frame(old);button=b.key();sample=b.coupon_front(front)
load=b.key_loading_sweep();press=b.key_press_sweep();close=b.support_closing_sweep()
for directory in ('STEP','Coupon','After_Coupon_Passes','validation','pictures','source/tools','Reuse_Parts'):
    (OUT/directory).mkdir(parents=True,exist_ok=True)
rows=[]


def vol(s):return pc.vol(s)


def check(name,ok,detail=''):
    rows.append({'check':name,'pass':bool(ok),'detail':detail})
    print(('PASS ' if ok else 'FAIL ')+name+' '+str(detail),flush=True)


def hits(shape,exclude=()):
    bb=shape.bounding_box();result=[]
    for ref,v in pc.COMPONENTS.items():
        if ref in exclude:continue
        if bb.min.X<v[1] and bb.max.X>v[0] and bb.min.Y<v[3] and bb.max.Y>v[2] and bb.min.Z<v[5] and bb.max.Z>v[4]:
            amount=vol(shape&pc.bx(*v))
            if amount>.001:result.append((ref,amount))
    return result


for name,shape in [('front',front),('rear',back),('button',button),('coupon_front',sample),('coupon_rear',rearcoupon)]:
    check(name+' one valid solid',shape.is_valid and len(shape.solids())==1)
    bb=pc.print_orient(name,shape).bounding_box()
    check(name+' fits 220 x 220 x 250',bb.size.X<=220 and bb.size.Y<=220 and bb.size.Z<=250)
check('groove width increased from 1.8 to 2.4 mm',abs(b.POCKET_WIDTH-2.4)<1e-7)
check('same 0.9 mm brim leaves 1.5 mm geometric axial travel',abs(b.INNER_STOP-b.OUTER_STOP-1.5)<1e-7)
check('inward stop remains +0.7 mm from nominal key pose',abs(b.INNER_STOP-.7)<1e-7)
check('widening adds only outward travel',abs(b.OUTER_STOP+.8)<1e-7)
check('new front adds no material to V11',vol(front-oldfront)<.001)
check('new coupon adds no material to V11',vol(sample-oldcoupon)<.001)
allowed=b.union([pc.bx(-33.61,-32.99,y-2.801,y+2.801,b.WIDE_START-.001,b.ROOF+.001) for y in pc.KEY_Y])
check('front material removal confined to outward groove widening',vol((oldfront-front)-allowed)<.001)
bed_band=pc.bx(-40,40,-65,65,pc.PLATE_BACK,b.WIDE_START)
check('first 2.8 mm above bed exactly matches V11 front',vol((front&bed_band)-(oldfront&bed_band))+vol((oldfront&bed_band)-(front&bed_band))<.001)
check('coupon bed-support band exactly matches V11',vol((sample&bed_band)-(oldcoupon&bed_band))+vol((oldcoupon&bed_band)-(sample&bed_band))<.001)
check('widened operating pocket starts 2.8 mm above print bed',abs(b.WIDE_START-pc.PLATE_BACK-2.8)<1e-7)
check('front and unchanged rear do not overlap',vol(front&back)<.001)
check('unchanged rear support closing sweep clears front',vol(front&close)<.001)
check('closing supports clear all PCB components',not hits(close),hits(close))
glass=pc.import_brep(pc.GLASS_LCD)
check('display clearance remains at least 0.25 mm',front.distance_to(glass)>=.25-1e-6)
for i,air in enumerate(pc.ribbon_keepouts()):check(f'FPC allowance {i+1} retained',vol(front&air)<.001)

# Tests at positions across the entire pressing axis, separate from insertion.
# Inward geometry and contact tip are unchanged; no switch stroke is inferred.
for i,y in enumerate(pc.KEY_Y):
    loading=Pos(0,y,0)*load;pressing=Pos(0,y,0)*press
    check(f'button {i+1} installation sweep clears front',vol(front&loading)<.001)
    check(f'button {i+1} installation sweep clears PCB',not hits(loading),hits(loading))
    check(f'button {i+1} installation sweep clears display',vol(glass&loading)<.001)
    for dx in (b.OUTER_STOP,-.5,0,.25,.5,.65,b.INNER_STOP):
        k=Pos(dx,y,0)*button
        check(f'button {i+1} axial pose {dx:.2f} clears front and rear',vol(front&k)<.001 and vol(back&k)<.001)
        check(f'button {i+1} axial pose {dx:.2f} retained by rear support',vol(back&(Pos(dx,y,-.22)*button))>.001)
        check(f'button {i+1} axial pose {dx:.2f} retained by roof',vol(front&(Pos(dx,y,.22)*button))>.001)
    check(f'button {i+1} continuous 1.5 mm press sweep clears front and rear',vol(front&pressing)<.001 and vol(back&pressing)<.001)
    for dz in (-.2,0,.2):
        shifted=Pos(0,y,dz)*press
        check(f'button {i+1} press at vertical play {dz} clears case',vol(front&shifted)<.001 and vol(back&shifted)<.001)
        check(f'button {i+1} press at vertical play {dz} clears other PCB parts',not hits(shifted,(f'KEY{i+1}_ASM',)),hits(shifted,(f'KEY{i+1}_ASM',)))
    for stop in (b.OUTER_STOP-.02,b.INNER_STOP+.02):
        check(f'button {i+1} positive axial stop {stop:.2f}',vol(front&(Pos(stop,y,0)*button))>.001)
    check(f'button {i+1} rear closes with key at outward stop',vol(close&(Pos(b.OUTER_STOP,y,0)*button))<.001)
    check(f'button {i+1} no nominal switch preload',vol((Pos(0,y,0)*button)&pc.bx(*pc.COMPONENTS[f'KEY{i+1}_ASM']))<.001)
    for dx,dy in ((-.15,-.15),(-.15,.15),(.15,-.15),(.15,.15)):
        check(f'button {i+1} rear alignment {dx},{dy} clears press',vol((Pos(dx,dy,0)*b.rear_supports())&pressing)<.001)

y=pc.KEY_Y[1]
check('5 mm exact gross-rim coupon',abs(sample.bounding_box().size.X-5)<1e-7)
check('coupon mating parts do not overlap',vol(sample&rearcoupon)<.001)
check('coupon full installation sweep clear',vol(sample&(Pos(0,y,0)*load))<.001)
check('coupon full pressing sweep clear with rear fitted',vol(sample&(Pos(0,y,0)*press))<.001 and vol(rearcoupon&(Pos(0,y,0)*press))<.001)
for stop in (b.OUTER_STOP-.02,b.INNER_STOP+.02):
    check(f'coupon has axial stop {stop:.2f}',vol(sample&(Pos(stop,y,0)*button))>.001)
check('same inward-stop tip position as V11',abs(button.bounding_box().max.X+b.INNER_STOP-(-29.95))<1e-7)
check('at least 0.8 mm external projection at inward stop for measured rim',abs(pc.CAV[0]-5-(button.bounding_box().min.X+b.INNER_STOP)-.8)<1e-7)
check('outward stop gives 2.3 mm external projection for measured rim',abs(pc.CAV[0]-5-(button.bounding_box().min.X+b.OUTER_STOP)-2.3)<1e-7)
for ref in ('J2_ASM','H8_ASM','J3_ASM'):
    v=pc.COMPONENTS[ref]
    check(ref+' frame access preserved',vol(front&pc.bx(v[0],v[1],v[2],v[3],pc.PLATE_BACK-.1,pc.PLATE_FRONT+.01))<.001)
report={'passed':all(r['pass'] for r in rows),'checks':rows,
    'groove':{'old_width_mm':1.8,'width_mm':2.4,'brim_thickness_mm':.9,'geometric_travel_mm':1.5,'outward_stop_mm':b.OUTER_STOP,'inward_stop_mm':b.INNER_STOP,'inward_stop_unchanged':True,'original_bed_band_height_mm':2.8},
    'reused':'Exact V11 button and rear coupon/rear case. V12 rear relief was withdrawn and is not used.',
    'physical_status':'NEW COUPON TEST REQUIRED. Full case remains on hold until actual stem-axis sliding works with rear fitted. CAD proves nominal geometry only, not printed fit or actual switch stroke.',
    'test':'Reprint only the new front coupon. Use V11 rear coupon and button. Pull the round stem gently outward, then press it inward along its axis; approximately 1.5 mm total mechanical travel is expected. The installation slot direction is separate; no spring or switch is in the coupon.'}
(OUT/'validation/supported_groove_checks.json').write_text(json.dumps(report,indent=2))
if not report['passed']:raise SystemExit('WIDE GROOVE VALIDATION FAILED; refusing export')
for name,shape,folder,filename in [
    ('frame',front,OUT/'After_Coupon_Passes','01_front_SUPPORTED_2p4mm'),
    ('coupon_front',sample,OUT/'Coupon','01_front_coupon_SUPPORTED_2p4mm')]:
    export_step(pc.baked(shape),OUT/'STEP'/(name+'.step'))
    target=folder/(filename+'.stl');export_stl(pc.baked(pc.print_orient(name,shape)),target,tolerance=.01,angular_tolerance=.15);pc.snap_stl(target)
for name,shape in [('rear',back),('button',button),('coupon_rear',rearcoupon),('frame_before_mount',old),('front_baseline_v11',oldfront),('coupon_front_baseline_v11',oldcoupon)]:
    export_step(pc.baked(shape),OUT/'STEP'/(name+'.step'))
for original,dest in [('02_rear_integral_button_supports.stl','After_Coupon_Passes/02_rear_REUSE_V11.stl'),('03_button_print3.stl','After_Coupon_Passes/03_button_print3_REUSE_V11.stl'),('Coupon/02_coupon_rear_support.stl','Coupon/02_rear_coupon_REUSE_V11.stl'),('Coupon/03_coupon_button.stl','Coupon/03_button_REUSE_V11.stl')]:
    source=OUT/dest
    assert source.is_file(),f'Missing frozen reusable mesh: {source}'
print('V14 WIDE GROOVE COUPON EXPORTED',OUT,flush=True)
