"""Validate and overwrite the one current printable Petey case master."""
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent))
import supported_button_groove as b
from build123d import import_step,export_step,export_stl,Pos
pc=b.pc
OUT=pc.HERE.parent if (pc.HERE.parent/'STEP/frame_before_mount.step').exists() else pc.HERE/'current'
refs=OUT/'STEP'
baseline=import_step(refs/'frame_before_mount.step')
oldfront=import_step(refs/'front_baseline_v11.step')
oldrear=import_step(refs/'rear.step')
front=b.frame(baseline);rear=b.rear(oldrear);button=b.key()
load=b.key_loading_sweep();press=b.key_press_sweep();closing=b.support_closing_sweep()
glass=pc.import_brep(pc.GLASS_LCD)
checks=[]
def check(name,ok):
    checks.append((name,bool(ok)))
    if not ok:print('FAIL:',name,flush=True)
def vol(s):return pc.vol(s)
def hits(shape,exclude=()):
    box=shape.bounding_box();found=[]
    for name,v in pc.COMPONENTS.items():
        if name in exclude:continue
        if box.min.X<v[1] and box.max.X>v[0] and box.min.Y<v[3] and box.max.Y>v[2] and box.min.Z<v[5] and box.max.Z>v[4]:
            if vol(shape&pc.bx(*v))>.001:found.append(name)
    return found

for name,shape in [('front',front),('rear',rear),('button',button)]:
    check(name+' one valid solid',shape.is_valid and len(shape.solids())==1)
    bb=pc.print_orient(name,shape).bounding_box()
    check(name+' fits printer',bb.size.X<=220 and bb.size.Y<=220 and bb.size.Z<=250)
check('3.2 mm bed band',abs(b.WIDE_START-pc.PLATE_BACK-3.2)<1e-7)
check('2.8 mm operating groove',abs(b.POCKET_WIDTH-2.8)<1e-7)
check('1.9 mm axial button travel',abs(b.INNER_STOP-b.OUTER_STOP-1.9)<1e-7)
check('original inward switch stop',abs(b.INNER_STOP-.7)<1e-7)
check('extra travel outward only',abs(b.OUTER_STOP+1.2)<1e-7)
band=pc.bx(-40,40,-65,65,pc.PLATE_BACK,b.WIDE_START)
check('first 3.2 mm bed geometry matches original strong profile',vol((front&band)-(oldfront&band))+vol((oldfront&band)-(front&band))<.001)
check('front adds no material outside original design',vol(front-oldfront)<.001)
allowed=b.union([pc.bx(-34.01,-32.99,y-2.801,y+2.801,b.WIDE_START-.001,b.ROOF+.001) for y in pc.KEY_Y])
check('front changes confined to upper outward groove',vol((oldfront-front)-allowed)<.001)
check('rear only gains integral capture posts',vol(oldrear-rear)<.001 and vol((rear-oldrear)-b.capture_extensions())<.001)
check('front and rear do not overlap',vol(front&rear)<.001)
check('rear assembly sweep clears front',vol(front&closing)<.001)
check('rear assembly sweep clears board',not hits(closing))
check('display has at least 0.25 mm clearance',front.distance_to(glass)>=.25-1e-6)
check('rear clear of display',vol(rear&glass)<.001)
for i,air in enumerate(pc.ribbon_keepouts()):
    check(f'front ribbon keepout {i}',vol(front&air)<.001)
    check(f'rear ribbon keepout {i}',vol(rear&air)<.001)
for i,y in enumerate(pc.KEY_Y):
    loading=Pos(0,y,0)*load;pressing=Pos(0,y,0)*press
    check(f'key {i+1} installation sweep clears front',vol(front&loading)<.001)
    check(f'key {i+1} installation sweep clears board',not hits(loading))
    check(f'key {i+1} installation sweep clears display',vol(glass&loading)<.001)
    for dx in (b.OUTER_STOP,-1,-.8,-.5,0,.25,.5,b.INNER_STOP):
        key=Pos(dx,y,0)*button
        check(f'key {i+1} pose {dx:.2f} clears case',vol(front&key)<.001 and vol(rear&key)<.001)
        check(f'key {i+1} pose {dx:.2f} captured below',vol(rear&(Pos(dx,y,-.22)*button))>.001)
        check(f'key {i+1} pose {dx:.2f} captured above',vol(front&(Pos(dx,y,.22)*button))>.001)
    check(f'key {i+1} full axial sweep clears case',vol(front&pressing)<.001 and vol(rear&pressing)<.001)
    for dz in (-.2,0,.2):
        shifted=Pos(0,y,dz)*press
        check(f'key {i+1} vertical play {dz} clears case',vol(front&shifted)<.001 and vol(rear&shifted)<.001)
        check(f'key {i+1} vertical play {dz} clears other board parts',not hits(shifted,(f'KEY{i+1}_ASM',)))
    for stop in (b.OUTER_STOP-.02,b.INNER_STOP+.02):
        check(f'key {i+1} axial stop {stop}',vol(front&(Pos(stop,y,0)*button))>.001)
    check(f'key {i+1} rear closes with key outward',vol(closing&(Pos(b.OUTER_STOP,y,0)*button))<.001)
    check(f'key {i+1} no nominal switch preload',vol((Pos(0,y,0)*button)&pc.bx(*pc.COMPONENTS[f'KEY{i+1}_ASM']))<.001)
    for dx,dy in ((-.15,-.15),(-.15,.15),(.15,-.15),(.15,.15)):
        check(f'key {i+1} rear tolerance {dx},{dy}',vol((Pos(dx,dy,0)*b.rear_supports())&pressing)<.001)
check('same inward tip position',abs(button.bounding_box().max.X+b.INNER_STOP+29.95)<1e-7)
check('0.8 mm button exposure at inward stop through measured rim',abs(pc.CAV[0]-5-(button.bounding_box().min.X+b.INNER_STOP)-.8)<1e-7)
for name in ('J2_ASM','H8_ASM','J3_ASM'):
    v=pc.COMPONENTS[name]
    check(name+' through-access preserved',vol(front&pc.bx(v[0],v[1],v[2],v[3],pc.PLATE_BACK-.1,pc.PLATE_FRONT+.01))<.001)
from case_fasteners import checks as fastener_checks
for name,ok in fastener_checks(pc,front,rear):check(name,ok)
print(f'{sum(ok for _,ok in checks)}/{len(checks)} CAD checks passed',flush=True)
assert all(ok for _,ok in checks),'Case validation failed; export refused'
(OUT/'Parts').mkdir(exist_ok=True)
for name,shape in [('frame',front),('rear',rear),('button',button)]:
    export_step(pc.baked(shape),refs/(name+'.step'))
    filename={'frame':'01_PETG_front.stl','rear':'02_PETG_rear.stl','button':'03_PETG_button_1.stl'}[name]
    target=OUT/'Parts'/filename
    export_stl(pc.baked(pc.print_orient(name,shape)),target,tolerance=.01,angular_tolerance=.15)
    pc.snap_stl(target)
import shutil
for filename in ('04_PETG_button_2.stl','05_PETG_button_3.stl'):
    shutil.copyfile(OUT/'Parts/03_PETG_button_1.stl',OUT/'Parts'/filename)
print('CURRENT CASE EXPORTED:',OUT,flush=True)
