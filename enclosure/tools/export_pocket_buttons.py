"""Export the V11 keeper-free mount and exact 5 mm production-section coupon."""
from pathlib import Path
import sys, json, shutil
sys.path.insert(0, str(Path(__file__).resolve().parent))
import pocket_button_geometry as b
from build123d import import_step, export_step, export_stl, Pos
pc = b.pc
OUT = pc.HERE/'out/daily_v11/Petey_P4_Button_Pockets_20261125'
baseline = pc.HERE/'out/daily_v10/Petey_P4_Button_Mount_20261125/STEP'
if not baseline.exists(): baseline = pc.HERE.parent/'STEP'
for directory in ('STEP', 'validation', 'pictures', 'Coupon', 'source/tools', 'Reuse_Parts'):
    (OUT/directory).mkdir(parents=True, exist_ok=True)
old = import_step(baseline/'frame_before_mount.step')
oldback = import_step(baseline/'back_reference.step')
front, back, button = b.frame(old), b.rear(oldback), b.key()
sample_front, sample_rear = b.coupon(front, back)
load, press, close = b.key_loading_sweep(), b.key_press_sweep(), b.support_closing_sweep()
supports = b.rear_supports()
rows = []


def check(name, ok, detail=''):
    rows.append({'check': name, 'pass': bool(ok), 'detail': detail})
    print(('PASS ' if ok else 'FAIL ')+name+' '+str(detail), flush=True)


def volume(shape): return pc.vol(shape)


def hits(shape, exclude=()):
    bb = shape.bounding_box(); result = []
    for ref, v in pc.COMPONENTS.items():
        if ref in exclude: continue
        if bb.min.X < v[1] and bb.max.X > v[0] and bb.min.Y < v[3] and bb.max.Y > v[2] and bb.min.Z < v[5] and bb.max.Z > v[4]:
            amount = volume(shape & pc.bx(*v))
            if amount > .001: result.append((ref, amount))
    return result


for name, shape in [('front', front), ('rear', back), ('button', button), ('coupon_front', sample_front), ('coupon_rear', sample_rear)]:
    check(name+' is one valid solid', shape.is_valid and len(shape.solids()) == 1)
    bb = pc.print_orient(name, shape).bounding_box()
    check(name+' fits 220 x 220 x 250 printer', bb.size.X <= 220 and bb.size.Y <= 220 and bb.size.Z <= 250)
check('front and rear have no assembled interference', volume(front & back) < .001)
check('integral supports close and withdraw without crossing front', volume(front & close) < .001)
check('added rear geometry consists only of integral supports', volume((back-oldback)-supports) < .001)
check('approved rear geometry removed: zero', volume(oldback-back) < .001)
check('added supports and their entire closing path clear PCB components', not hits(close), hits(close))
check('battery envelope clear of supports', volume(supports & pc.bx(*pc.BAT_POCKET, pc.BACK_Z+pc.BACK_T, pc.BACK_Z+pc.BACK_T+pc.BAT[2])) < .001)
glass = pc.import_brep(pc.GLASS_LCD)
check('new front and rear clear vendor display/flex', volume(front & glass) < .001 and volume(back & glass) < .001)
check('existing display clearance retained', front.distance_to(glass) >= .25-1e-6)
for i, air in enumerate(pc.ribbon_keepouts()):
    check(f'FPC allowance {i+1} retained', volume(front & air) < .001 and volume(supports & air) < .001)
for i, y in enumerate(pc.KEY_Y):
    loading, pressing = Pos(0, y, 0)*load, Pos(0, y, 0)*press
    placed = Pos(0, y, 0)*button
    check(f'button {i+1} entire bottom insertion/removal clears front', volume(front & loading) < .001)
    check(f'button {i+1} insertion clears installed board components', not hits(loading), hits(loading))
    check(f'button {i+1} insertion clears display/flex', volume(glass & loading) < .001)
    check(f'button {i+1} entire travel clears front and rear', volume(front & pressing) < .001 and volume(back & pressing) < .001)
    check(f'rear closes without pinching button {i+1}', volume(close & placed) < .001)
    check(f'button {i+1} no switch preload at nominal rest', volume(placed & pc.bx(*pc.COMPONENTS[f'KEY{i+1}_ASM'])) < .001)
    for dz in (-.2, 0, .2):
        shifted = Pos(0,y,dz)*press
        check(f'button {i+1} travel at vertical play {dz} clears case', volume(front & shifted) < .001 and volume(back & shifted) < .001)
        check(f'button {i+1} travel at vertical play {dz} clears PCB', not hits(shifted, (f'KEY{i+1}_ASM',)), hits(shifted, (f'KEY{i+1}_ASM',)))
    for dx in (b.OUTER_STOP-.02, b.INNER_STOP+.02):
        check(f'button {i+1} positive axial stop {dx}', volume(front & (Pos(dx,y,0)*button)) > .001)
    check(f'button {i+1} roof prevents upward escape', volume(front & (Pos(0,y,.22)*button)) > .001)
    check(f'button {i+1} integral rear support prevents downward escape', volume(back & (Pos(0,y,-.22)*button)) > .001)
    check(f'button {i+1} pocket constrains lateral motion', all(volume(front & (Pos(0,y+dy,0)*button)) > .001 for dy in (-.32,.32)))
    for dx, dy in ((-.15,-.15),(-.15,.15),(.15,-.15),(.15,.15)):
        check(f'button {i+1} rear alignment {dx},{dy} clears travel', volume((Pos(dx,dy,0)*supports) & pressing) < .001)
for dx, dy in ((-.15,-.15),(-.15,.15),(.15,-.15),(.15,.15)):
    check(f'support entry alignment {dx},{dy} clears front', volume(front & (Pos(dx,dy,0)*close)) < .001)
y = pc.KEY_Y[1]
check('coupon mating parts clear each other', volume(sample_front & sample_rear) < .001)
check('coupon is exactly 5 mm across gross rim', abs(sample_front.bounding_box().size.X-5) < 1e-7)
check('coupon has full bottom-loading path', volume(sample_front & (Pos(0,y,0)*load)) < .001)
check('coupon rear support has full closing path', volume(sample_front & close) < .001)
check('coupon assembled button full travel is free', volume(sample_front & (Pos(0,y,0)*press)) < .001 and volume(sample_rear & (Pos(0,y,0)*press)) < .001)
check('coupon contains exact production support', volume((supports & pc.bx(-36,-30.8,y-5.5,y+5.5,pc.BACK_Z,pc.RIM_Z))-sample_rear) < .001)
measured_exposure = pc.CAV[0]-5-button.bounding_box().min.X
check('5 mm rim gives 1.5 mm projection at rest', abs(measured_exposure-1.5) < 1e-7)
check('5 mm rim gives 0.85 mm projection after modeled press', abs(measured_exposure-.65-.85) < 1e-7)
for ref in ('J2_ASM','H8_ASM','J3_ASM'):
    v=pc.COMPONENTS[ref]
    check(ref+' through-frame access retained', volume(front & pc.bx(v[0],v[1],v[2],v[3],pc.PLATE_BACK-.1,pc.PLATE_FRONT+.01)) < .001)
report = {'passed': all(row['pass'] for row in rows), 'checks': rows,
    'assembly': 'Remove rear; slide buttons from below/rear along +Z into individual pockets with long stems outward. Fit new rear: its three integral supports close the pocket bottoms. Fasten four existing case screws. No separate keeper.',
    'coupon': 'Print coupon front, coupon rear and ONE production button. Hold mating faces closed by hand, gently slide button inward/outward and verify capture; no spring or electronic switch is in coupon.',
    'button': {'rim_allowance_mm': 5, 'nominal_exposure_mm': measured_exposure, 'modeled_press_mm': .65, 'exposure_after_press_mm': measured_exposure-.65, 'nominal_switch_gap_mm': .25, 'stem_collar_to_tip_mm':4.5, 'vertical_clearance_each_side_mm':.2},
    'physical_limits': 'Swept-volume geometric validation only. PETG printed fit, actual switch stroke/click and durability are untested. Coupon tests mechanical fit, not switch actuation.'}
(OUT/'validation/pocket_button_checks.json').write_text(json.dumps(report, indent=2))
if not report['passed']: raise SystemExit('Validation failed; no models exported')
for name, shape, folder, filename in [
    ('frame',front,OUT,'01_front_pocket_frame'),('rear',back,OUT,'02_rear_integral_button_supports'),
    ('button',button,OUT,'03_button_print3'),
    ('coupon_front',sample_front,OUT/'Coupon','01_coupon_pocket_5mm'),
    ('coupon_rear',sample_rear,OUT/'Coupon','02_coupon_rear_support')]:
    export_step(pc.baked(shape),OUT/'STEP'/(name+'.step'))
    target=folder/(filename+'.stl')
    export_stl(pc.baked(pc.print_orient(name,shape)),target,tolerance=.01,angular_tolerance=.15)
    pc.snap_stl(target)
for name,shape in [('key_loading_sweep',load),('key_press_sweep',press),('rear_supports',supports),('support_closing_sweep',close),('frame_before_mount',old),('back_reference',oldback)]:
    export_step(pc.baked(shape),OUT/'STEP'/(name+'.step'))
print('V11 POCKET BUTTONS EXPORTED',OUT,flush=True)
