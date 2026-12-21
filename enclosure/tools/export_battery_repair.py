"""Move the battery lead corner on the exact smooth-back revision Jim printed."""
from pathlib import Path
import sys,json,hashlib,math
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import petey_p4_case as pc
from build123d import import_step,export_step,export_stl,Vector,Edge,Wire,Plane,Circle,sweep

out=pc.OUT/'Petey_P4_Repair_20261125'
old_path=pc.HERE/'out/daily_v6/back.step'
if not old_path.exists(): old_path=pc.HERE.parent/'STEP/back_before.step'
old=import_step(old_path)
x0,x1,y0,y1=pc.BAT_POCKET
z0,z1=pc.BACK_Z+pc.BACK_T-.01,-17.0
fill=pc.bx(-12,x1+1.2,y0-1.2,y0,z0,z1)
cut=pc.battery_wire_cut()
gpio_cut=pc.gpio_rear_cut()
tabs=[pc.bx(x-.6,x+.6,y-3.5,y+3.5,pc.PLATE_BACK,pc.PLATE_BACK+1.4)
      for x,y in pc.LEGACY_SEAM_TABS]
new=old.fuse(fill).cut(cut,gpio_cut,*tabs)

# An explicitly illustrative lead envelope, not a measured battery or bend specification.
# It exits the +Y seal near +X, curves outside the cell, then rises through J2 access.
p0=Vector(12.4,21.4,-17.5);p1=Vector(12.4,21.8,-17.5)
p2=Vector(16.4,25.8,-17.5);p3=Vector(22.5,25.8,-17.5)
p4=Vector(25.5,25.8,-14.5);p5=Vector(25.5,25.8,-12.5)
edges=[Edge.make_line(p0,p1),
       Edge.make_three_point_arc(p1,Vector(16.4-4/math.sqrt(2),21.8+4/math.sqrt(2),-17.5),p2),
       Edge.make_line(p2,p3),
       Edge.make_three_point_arc(p3,Vector(22.5+3/math.sqrt(2),25.8,-14.5-3/math.sqrt(2)),p4),
       Edge.make_line(p4,p5)]
lead=sweep(Plane(origin=p0,z_dir=(0,1,0))*Circle(1.2),Wire(edges))
frame=import_step(out/'STEP/frame_repair.step')
rows=[]
def check(name,ok,detail=''):
    rows.append({'check':name,'pass':bool(ok),'detail':detail})
    print(('PASS ' if ok else 'FAIL ')+name+' '+str(detail),flush=True)
def diff(a,b):return pc.vol(a-b)+pc.vol(b-a)
check('smooth-back STL matches the exact v6 print',
      hashlib.sha256((pc.HERE/'out/daily_v6/02_back.stl').read_bytes()).hexdigest()==
      hashlib.sha256((pc.HERE/'references/printed_20261123/Petey_P4_Back_Smooth_Rear_Knurled_Sides.stl').read_bytes()).hexdigest())
check('back is one valid solid',new.is_valid and len(new.solids())==1)
check('old lower wire opening fenced',pc.vol(fill-new)<.001)
check('new +X/+Y corner clear',pc.vol(cut & new)<.001)
return_zone=pc.bx(x1,x1+1.2,y1-pc.BAT_WIRE_RETURN,y1+1.2,pc.BACK_Z+pc.BACK_T,z1)
check(f'complete corner and {pc.BAT_WIRE_RETURN:g} mm return along bottom fence removed',pc.vol(return_zone & new)<.001)
remaining_fence=pc.bx(x1,x1+1.2,y1-pc.BAT_WIRE_RETURN-.5,y1-pc.BAT_WIRE_RETURN-.05,z0+.1,z1)
check(f'long fence remains immediately beyond {pc.BAT_WIRE_RETURN:g} mm return',pc.vol(remaining_fence-new)<.001)
floor_zone=pc.bx(x1-pc.BAT_WIRE_GAP,x1+1.3,y1-pc.BAT_WIRE_RETURN-.1,y1+1.3,pc.BACK_Z,pc.BACK_Z+pc.BACK_T)
check('rear floor under corner unchanged from printed baseline',diff(old & floor_zone,new & floor_zone)<.001)
check('all four failed locator tabs removed',all(pc.vol(new & t)<.001 for t in tabs))
rim_lands=[pc.bx(x-.6,x+.6,y-3.5,y+3.5,pc.PLATE_BACK-.04,pc.PLATE_BACK-.001)
           for x,y in pc.LEGACY_SEAM_TABS]
check('continuous mating rim with no residual tab recesses',all(pc.vol(r-new)<.001 for r in rim_lands))
scope=fill.fuse(cut,gpio_cut,*tabs)
check('all changes limited to wire fences, rear GPIO opening and locator tabs',pc.vol((old-new)-scope)+pc.vol((new-old)-scope)<.001)
g=pc.COMPONENTS['J3_ASM']
header_path=pc.bx(g[0],g[1],g[2],g[3],pc.BACK_Z-.1,pc.PLATE_BACK+.1)
check('J3 GPIO has a full path through the rear shell',pc.vol(new & header_path)<.001)
check('GPIO opening also aligns with the open inner frame',pc.vol(frame & header_path)<.001)
rim=pc.bx(33.7,35.7,-35,25,pc.BACK_Z+1,pc.PLATE_BACK)
check('GPIO-side outside wall preserved',diff(old & rim,new & rim)<.001)
check('battery pocket and speaker remain collision free',pc.vol(new & pc.battery_model())<.001 and pc.vol(new & pc.speaker_model())<.001)
check('back clears repaired frame',pc.vol(new & frame)<.001,pc.vol(new & frame))
check('illustrative 2.4 mm lead envelope clears back',pc.vol(new & lead)<.001,pc.vol(new & lead))
check('illustrative lead envelope clears frame',pc.vol(frame & lead)<.001,pc.vol(frame & lead))
for i,k in enumerate(pc.ribbon_keepouts()):
    check(f'lead clears FPC keepout {i+1}',pc.vol(k & lead)<.001,pc.vol(k & lead))
b=pc.print_orient('back',new).bounding_box()
check('model fits printer volume',b.size.X<=220 and b.size.Y<=220 and b.size.Z<=250)
report={'passed':all(r['pass'] for r in rows),'checks':rows,
        'wire_exit':'Screen-facing, USB right: bottom right of battery; inside portrait, speaker top: top right.',
        'source_corner':[x1,y1], 'gap_mm':pc.BAT_WIRE_GAP,'bottom_edge_return_mm':pc.BAT_WIRE_RETURN,
        'rear_gpio_opening':{'x':list(pc.GPIO_REAR_PASS[:2]),'y':list(pc.GPIO_REAR_PASS[2:]),'corner_radius_mm':1,'size_mm':[10,55],'access':'With rear shell installed; aligned to inner frame and J3'},
        'lead_reference':'Illustrative 2.4 mm envelope with 4/3 mm bends; actual wire size, length and bend suitability unmeasured.',
        'reuse_print':f'Remove battery and PCB/display before trimming the 10 mm end-fence opening, the complete corner, and {pc.BAT_WIRE_RETURN:g} mm along the adjoining bottom long fence. Existing opposite gap can remain open. Keep shell floor.'}
(out/'validation/battery_checks.json').write_text(json.dumps(report,indent=2))
if not report['passed']:raise SystemExit('Battery repair checks failed')
for n,s in [('back_before',old),('back_repair',new),('battery_reference',pc.battery_model()),
            ('speaker_reference',pc.speaker_model()),('lead_reference',lead),('battery_wire_cut',cut),('rear_gpio_cut',gpio_cut)]:
    export_step(pc.baked(s),out/'STEP'/(n+'.step'))
stl=out/'02_back_BAT_wire_bottom_right.stl'
export_stl(pc.baked(pc.print_orient('back',new)),stl,tolerance=.01,angular_tolerance=.15)
pc.snap_stl(stl)
print('BATTERY REPAIR EXPORTED',out,flush=True)
