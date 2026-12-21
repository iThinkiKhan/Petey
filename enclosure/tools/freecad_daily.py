"""Run with PETEY_DAILY_DIR pointing to the exported STEP folder, inside FreeCAD GUI.

Uses only FreeCAD's built-in API. All solids remain individually selectable. The FCStd
is an exact-solid snapshot; change petey_p4_case.py and rebuild to change dimensions.
"""
import os, json, traceback, math
from pathlib import Path
import FreeCAD as App
import FreeCADGui as Gui
import Part
from PySide import QtCore

BASE = Path(os.environ['PETEY_DAILY_DIR'])
BUILT_DOC = None
COLORS = {'frame': (0.23, 0.26, 0.29), 'back': (0.31, 0.34, 0.38),
          'key': (0.18, 0.20, 0.22), 'stand': (0.70, 0.71, 0.73),
          'texture_fine': (0.31,0.34,0.38), 'texture_mottled': (0.31,0.34,0.38),
          'board_reference': (0.07, 0.08, 0.10), 'battery_reference': (0.70, 0.72, 0.75),
          'speaker_reference': (0.12, 0.12, 0.14), 'ribbon_keepout': (1.0, 0.2, 0.2),
          'flex_actual': (0.95, 0.63, 0.10)}
LABELS = {'frame': 'Front frame - relieved ribbon bay', 'back': 'Service back - battery and speaker',
          'stand': 'Open two-rail cradle - 20 degrees',
          'key': 'Captive button - flat print face',
          'texture_fine': 'Fine uniform grain - production surface sample',
          'texture_mottled': 'Mottled grain - alternative feel sample',
          'board_reference': 'Vendor-based board reference (not a print)',
          'battery_reference': 'ASSUMED 103665 battery - confirm size',
          'speaker_reference': 'Measured speaker 26 x 26 x 4.2 mm',
          'ribbon_keepout': 'Reserved FPC space - VERIFY ACTUAL BEND',
          'flex_actual': 'Vendor-modeled flex segments and P2 connector'}

def run():
    global BUILT_DOC
    doc = App.newDocument('Petey_P4_Daily_v5')
    BUILT_DOC = doc.Name
    doc.Label = 'Petey P4 Daily v5 - pebbled case and minimal stand'
    doc.Comment = 'UNPRINTED. Confirm actual FPC bend clearance before the full case. Exact solid snapshot; source generator included.'
    shapes = {n: Part.read(str(BASE / (n + '.step'))) for n in COLORS if (BASE / (n + '.step')).exists()}
    groups = []
    def group(name, label):
        g = doc.addObject('App::Part', name)
        g.Label = label
        groups.append(g)
        return g
    def add(g, name, shift=(0,0,0), rot=None, shape=None, label=None):
        obj = doc.addObject('Part::Feature', g.Name + '_' + name)
        obj.Shape = shapes[name].copy() if shape is None else shape
        obj.Label = label or LABELS.get(name, name)
        obj.Placement = App.Placement(App.Vector(*shift), rot or App.Rotation())
        obj.ViewObject.ShapeColor = COLORS.get(name, (0.6, 0.65, 0.75))
        obj.ViewObject.LineColor = (0.12, 0.12, 0.12)
        obj.ViewObject.DisplayMode = 'Flat Lines'
        g.addObject(obj)
        return obj
    contents = ['frame', 'back', 'board_reference', 'battery_reference', 'speaker_reference']
    def populate(g):
        for n in contents:
            add(g, n)
        for i, y in enumerate((-9.3, -17.65, -26)):
            add(g, 'key', (0,y,0), label='Button %d' % (i+1))
    assembled = group('Pocket', '01 Pocket assembly')
    populate(assembled)
    assembled.Label = '01 Pocket assembly - rear grain review'
    assembled.Placement = App.Placement(App.Vector(),App.Rotation(App.Vector(0,1,0),180).multiply(App.Rotation(App.Vector(0,0,1),90)))
    exploded = group('Exploded', '02 Exploded - service modules')
    offsets = {'frame': 0, 'board_reference': 28, 'back': -58, 'battery_reference': -26,
               'speaker_reference': -58}
    for n in contents:
        add(exploded, n, (0,0,offsets[n]))
    for y in (-9.3,-17.65,-26):
        add(exploded, 'key', (-14,y,0))
    desk = group('Desk', '03 Desk mode')
    populate(desk)
    matrix = App.Matrix()
    rows = json.loads((BASE / 'desk_transform.json').read_text())
    for i in range(3):
        for j in range(4):
            setattr(matrix, 'A%d%d' % (i+1,j+1), rows[i][j])
    desk.Placement = App.Placement(matrix)
    standgroup = group('DeskBase', '03b Desk cradle - show with Desk mode')
    add(standgroup, 'stand')
    printed = group('Prints', '05 Individual print orientations - NOT a combined plate')
    for i, n in enumerate(('frame','back','key','stand','fit_frame','fit_back','texture_fine','texture_mottled')):
        shape = Part.read(str(BASE / ('print_' + n + '.step')))
        add(printed, n, ((i % 3) * 145, (i // 3) * 145, 0), shape=shape,
            label=LABELS.get(n,n) + (' (print 3)' if n=='key' else ''))
    review = group('RibbonReview', '06 FPC review - frame, modeled flex and reserved air')
    add(review, 'frame')
    if 'flex_actual' in shapes:
        add(review, 'flex_actual')
    if 'ribbon_keepout' in shapes:
        o = add(review, 'ribbon_keepout')
        o.ViewObject.Transparency = 65
    samples = group('TextureSamples','07 Fine and mottled grain samples - texture facing viewer')
    for x,name in ((-20,'texture_fine'),(20,'texture_mottled')):
        add(samples,name,(x,0,0),rot=App.Rotation(App.Vector(0,1,0),180))
    info = doc.addObject('App::FeaturePython', 'ReadFirst')
    info.Label = 'READ FIRST - unprinted; verify actual ribbon bend'
    notes = {
      'Status': 'CAD checked, NOT physically fitted. Full-case print held pending actual FPC clearance check.',
      'Dimensions': '71.4 x 119 x 26 mm; each STL individually fits 220 x 220 x 250 mm.',
      'Speaker': 'Permanent integral cradle for 26 x 26 x 4.2 mm speaker. Bond solid outer frame to floor lands; no retainer screws.',
      'Battery': '103665 36 x 65 x 10 mm remains an assumption. Soft straps and pull tab; no compression.',
      'Texture': 'Rounded pebbles in 0.3 mm recessed grip panels; peaks remain at the original case surface. Fine uniform grain on case.',
      'Samples': '09 fine uniform (main case) and 10 mottled (alternative). Both print textured face down like the back; compare PETG feel first.',
      'Stand': '82 x 92 mm rounded base, two 8 mm rails, 20 degree lean. Four recesses for optional D8 x 1.5 mm rubber feet.',
      'Editing': 'Exact BREP solids, no native parametric history. Edit supplied Python generator and regenerate.',
      'Viewing': 'Select a top-level group and press Space to hide/show. Show one mode at a time; V,F fits the view.',
      'Ribbon': 'Red volumes reserve space, not measured FPC thickness or manufacturer bend-radius certification.',
    }
    for n,v in notes.items():
        info.addProperty('App::PropertyString', n, 'Read before printing')
        setattr(info,n,v)
        info.setEditorMode(n,1)
    doc.recompute()
    def visible(glist):
        for g in groups:
            g.ViewObject.Visibility = g in glist
        Gui.activeDocument().activeView().viewAxonometric()
        if desk in glist:
            az,el = math.radians(-125),math.radians(22)
            f = App.Vector(math.cos(el)*math.cos(az),math.cos(el)*math.sin(az),math.sin(el))
            right = App.Vector(-math.sin(az),math.cos(az),0)
            up = f.cross(right)
            Gui.activeDocument().activeView().setCameraOrientation(App.Rotation(right,up,f,'ZXY').Q)
        elif assembled in glist:
            az,el = math.radians(-65),math.radians(55)
            f = App.Vector(math.cos(el)*math.cos(az),math.cos(el)*math.sin(az),math.sin(el))
            right = App.Vector(-math.sin(az),math.cos(az),0)
            Gui.activeDocument().activeView().setCameraOrientation(App.Rotation(right,f.cross(right),f,'ZXY').Q)
        Gui.activeDocument().activeView().fitAll()
        Gui.updateGui()
    for tag, gs in [('assembled', [assembled]), ('exploded', [exploded]), ('desk', [desk,standgroup]),
                    ('stand_only',[standgroup]), ('ribbon_review', [review]), ('texture_samples',[samples])]:
        visible(gs)
        Gui.activeDocument().activeView().saveImage(str(BASE / ('freecad_' + tag + '.png')), 1400,1000,'White')
    visible([assembled])
    report = []
    for n,s in shapes.items():
        report.append({'part': n, 'valid': s.isValid(), 'solids': len(s.Solids), 'volume_mm3': s.Volume})
    assert all(r['valid'] and r['solids'] > 0 for r in report), report
    doc.recompute()
    doc.saveAs(str(BASE / 'Petey_P4_Daily_v5.FCStd'))
    (BASE / 'freecad_checks.json').write_text(json.dumps(report, indent=2))
    (BASE / 'freecad_done.txt').write_text('OK\n')

try:
    run()
except Exception:
    (BASE / 'freecad_error.txt').write_text(traceback.format_exc())
finally:
    def finish():
        # Close the document while the GUI/OpenGL context is still alive.
        if BUILT_DOC and BUILT_DOC in App.listDocuments():
            App.closeDocument(BUILT_DOC)
        Gui.getMainWindow().close()
    # Interactive use must leave the user's other documents and window alone.
    if os.environ.get('PETEY_CAD_BATCH') == '1':
        QtCore.QTimer.singleShot(1500, finish)
