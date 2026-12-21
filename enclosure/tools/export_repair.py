"""Export only the 25 November frame/key corrections, preserving the v7 body/stand work."""
from pathlib import Path
import sys,json
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import petey_p4_case as pc
from build123d import import_step,export_step,export_stl,Pos,RectangleRounded

OUT = pc.OUT/'Petey_P4_Repair_20261125'
OUT.mkdir(parents=True,exist_ok=True)
for folder in ('STEP','validation','pictures','source'):
    (OUT/folder).mkdir(exist_ok=True)
old_dir = pc.HERE/'out/daily_v7'
old_path = old_dir/'frame.step'
old_key_path = old_dir/'key.step'
if not old_path.exists():
    old_path,old_key_path = pc.HERE.parent/'STEP/frame_before.step',pc.HERE.parent/'STEP/key_before.step'
old = import_step(old_path)
old_key = import_step(old_key_path)
new = pc.frame()
key = pc.key()
x0,x1,y0,y1 = pc.BAT_PASS
bat_cut = pc.slab(Pos((x0+x1)/2,(y0+y1)/2)*RectangleRounded(x1-x0,y1-y0,1),
                  pc.PLATE_BACK-0.5,pc.PLATE_FRONT+0.5)
wall_cut = pc.bx(pc.CAV[0],pc.CAV[1],-50.6,-49.6,pc.PLATE_FRONT,pc.LEDGE_Z+0.01)
gx0,gx1,gy0,gy1=pc.GPIO_PASS
gpio_cut=pc.bx(gx0,gx1,gy0,gy1,pc.PLATE_BACK-.5,pc.PLATE_FRONT+.5)
fills = [pc.bx(x-.85,x+.85,y-3.85,y+3.85,pc.PLATE_BACK,pc.PLATE_BACK+1.7)
         for x,y in pc.LEGACY_SEAM_TABS]
expected = old.fuse(*fills).cut(bat_cut,wall_cut,gpio_cut)
rows=[]
def check(name,good,detail=''):
    rows.append({'check':name,'pass':bool(good),'detail':detail})
    print(('PASS ' if good else 'FAIL ')+name+' '+str(detail),flush=True)
def diff(a,b): return pc.vol(a-b)+pc.vol(b-a)
check('repaired frame is one valid solid',new.is_valid and len(new.solids())==1)
check('new key is one valid solid',key.is_valid and len(key.solids())==1)
check('frame changes restricted to BAT/GPIO cuts, 1 mm wall relief and filled locator sockets',diff(new,expected)<0.001,diff(new,expected))
check('entire GPIO slot open through frame with no membrane',pc.vol(new & gpio_cut)<.001)
g=pc.COMPONENTS['J3_ASM']
check('J3 GPIO footprint has a complete through-plate path',
      pc.vol(new & pc.bx(g[0],g[1],g[2],g[3],pc.PLATE_BACK-.1,pc.PLATE_FRONT+.01))<.001)
bat = pc.COMPONENTS['J2_ASM']; rtc=pc.COMPONENTS['H8_ASM']; spk=pc.COMPONENTS['H4_ASM']
def access(v):
    return pc.bx(v[0],v[1],v[2],v[3],pc.PLATE_BACK-0.1,pc.PLATE_FRONT+0.01)
check('old frame obstructed the actual J2 battery footprint',pc.vol(old & access(bat))>1,pc.vol(old & access(bat)))
check('J2 BAT has a complete through-plate path',pc.vol(new & access(bat))<0.001)
check('H8 RTC access retained',pc.vol(new & access(rtc))<0.001)
check('H4 speaker access retained',pc.vol(new & access(spk))<0.001)
check('Wi-Fi end wall is 1 mm less intrusive',abs(pc.CAV[2]-(-49.6)+1)<1e-8 and pc.vol(new & wall_cut)<0.001)
check('end-wall trim leaves 2 mm before the nearest M2 insert bore',abs((-50.6)-(-54+pc.INSERT_BORE/2)-2)<1e-8)
check('all four failed locator sockets filled',all(pc.vol(s-new)<0.001 for s in fills))
internal = pc.bx(-pc.HALF_W,-29,-3,3,pc.KEY_Z-3,pc.KEY_Z+3)
check('button geometry inside the case unchanged',diff(key & internal,old_key & internal)<0.001)
check('outer button stem is exactly 1 mm longer',abs(old_key.bounding_box().min.X-key.bounding_box().min.X-1)<1e-7)
check('button protrudes 1.5 mm at rest',abs(-pc.HALF_W-key.bounding_box().min.X-1.5)<1e-7)
check('button remains 0.85 mm outside after a 0.65 mm press',abs(-pc.HALF_W-(key.bounding_box().min.X+.65)-.85)<1e-7)
for y in pc.KEY_Y:
    for move in (0,.65):
        k=Pos(move,y,0)*key
        check(f'button at Y {y} clears frame at travel {move}',pc.vol(k & new)<0.001)
glass = pc.import_brep(pc.GLASS_LCD)
check('display and flex have no frame collision',pc.vol(new & glass)<0.001)
check('display/frame clearance remains at least 0.25 mm',new.distance_to(glass)>=.25-1e-6,new.distance_to(glass))
for i,k in enumerate(pc.ribbon_keepouts()):
    check(f'FPC keepout {i+1} retained',pc.vol(new & k)<.001)
for label,part in [('frame',new),('key',key)]:
    b=pc.print_orient(label,part).bounding_box()
    check(label+' fits 220 x 220 x 250',b.size.X<=220 and b.size.Y<=220 and b.size.Z<=250,str(b.size))
result={'passed':all(r['pass'] for r in rows),'checks':rows,
        'coordinates':'X positive = 40-pin side; Y positive = USB end; Z positive = out of glass',
        'battery_connector':{'ref':'J2','bbox':bat},'rtc_connector':{'ref':'H8','bbox':rtc},
        'gpio_opening':{'x':[gx0,gx1],'y':[gy0,gy1],'access':'Remove back; inner frame fully open'},
        'battery_opening':{'x': [x0,x1],'y':[y0,y1],'corner_radius_mm':1,
                           'centre_from_header_outer_edge_mm':pc.HALF_W-(x0+x1)/2,
                           'centre_from_usb_outer_end_mm':pc.HALF_L-(y0+y1)/2},
        'wall':{'old_inner_y':-49.6,'new_inner_y':-50.6,'outer_y':-pc.HALF_L},
        'key':{'old_external_protrusion_mm':.5,'new_external_protrusion_mm':1.5,
               'contact_pin_and_flange':'unchanged'}}
(OUT/'validation/repair_checks.json').write_text(json.dumps(result,indent=2))
if not result['passed']: raise SystemExit('Refusing export: repair checks failed')
for name,part,filename in [('frame',new,'01_frame_BAT_RTC_wall_relief'),('key',key,'03_key_long_stem_print3')]:
    stl=OUT/(filename+'.stl')
    export_stl(pc.baked(pc.print_orient(name,part)),stl,tolerance=.01,angular_tolerance=.15)
    pc.snap_stl(stl)
    export_step(pc.baked(part),OUT/'STEP'/(name+'_repair.step'))
for name,part in [('frame_before',old),('key_before',old_key),('bat_cut',bat_cut),('wall_cut',wall_cut),('gpio_cut',gpio_cut)]:
    export_step(pc.baked(part),OUT/'STEP'/(name+'.step'))
print('REPAIR EXPORT COMPLETE',OUT,flush=True)
