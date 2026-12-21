"""Build Petey_Master.FCStd from the exported STEP files. Runs inside the FreeCAD GUI,
so colours are stored; on CAD Lab it runs headless under a virtual display:

    FREECAD_USER_HOME=/tmp/fcuser xvfb-run -a freecad ~/projects/petey-case/freecad_master.py

The document is a snapshot of petey_case.py, not a parametric model: every part is an
exact solid (not a mesh), grouped as the badge build, the desk build and the parts in
their print orientations. Links share one copy of each part between the builds.
"""
import datetime
import os
import traceback

import FreeCAD as App
import FreeCADGui as Gui
import Part

HOME = os.path.expanduser('~/projects/petey-case')
STEP = os.path.join(HOME, 'step')
OUT = os.path.join(HOME, 'Petey_Master.FCStd')
LOG = os.path.join(HOME, 'freecad_master.log')

PLA = (0.13, 0.13, 0.14)
COLORS = {'Board': (0.16, 0.26, 0.40), 'Speaker': (0.55, 0.42, 0.25), 'Battery': (0.74, 0.77, 0.80),
          'Carrier': PLA, 'BadgeShell': PLA, 'BadgeDoor': PLA, 'BadgeLogo': (0.95, 0.95, 0.92),
          'DeskStand': PLA}
BADGE = ['Board', 'Speaker', 'Carrier', 'BadgeShell', 'BadgeDoor', 'BadgeLogo', 'Battery']
DESK = ['Board', 'Speaker', 'Carrier', 'DeskStand', 'Battery']
PRINTS = ['Print_Carrier', 'Print_BadgeShell', 'Print_BadgeDoor', 'Print_BadgeLogo', 'Print_DeskStand',
          'Print_SnapCouponA_Shell', 'Print_SnapCouponB_Door']
TILT = 20.0


def color(obj, rgb):
    obj.ViewObject.ShapeColor = rgb


def feature(doc, name, shape, rgb, label=None):
    o = doc.addObject('Part::Feature', name)
    o.Shape = shape
    if label:
        o.Label = label
    color(o, rgb)
    return o


def board_shape():
    """Waveshare's board without the optional camera module (Petey has none fitted)."""
    s = Part.read(os.path.join(STEP, 'Waveshare_ESP32-S3-Touch-LCD-3.5B.stp'))
    keep = [x for x in s.Solids if abs(x.BoundBox.ZMin + 12.3) > 0.05]
    return Part.makeCompound(keep)


def floor_placement(shapes, rot, offset):
    """Rotation plus a translation that rests the group on Z = 0 at the given X/Y offset."""
    bb = None
    for s in shapes:
        c = s.copy()
        c.Placement = App.Placement(App.Vector(), rot)
        bb = c.BoundBox if bb is None else bb.united(c.BoundBox)
    move = App.Vector(offset[0] - bb.Center.x, offset[1] - bb.Center.y, -bb.ZMin)
    return App.Placement(move, rot), bb


def build():
    doc = App.newDocument('Petey_Master')
    lib = doc.addObject('App::DocumentObjectGroup', 'Library')
    lib.Label = 'Parts in the board frame (hidden; the builds link to these)'
    src = {'Board': feature(doc, 'Board', board_shape(), COLORS['Board'], 'Board (Waveshare 3.5B)')}
    for name in BADGE + DESK:
        if name in src:
            continue
        src[name] = feature(doc, name, Part.read(os.path.join(STEP, name + '.step')), COLORS[name])
    for o in src.values():
        lib.addObject(o)
        o.ViewObject.Visibility = False

    def assembly(label, names, rot, offset):
        part = doc.addObject('App::Part', label.replace(' ', ''))
        part.Label = label
        pl, bb = floor_placement([src[n].Shape for n in names], rot, offset)
        part.Placement = pl
        for n in names:
            link = doc.addObject('App::Link', label.replace(' ', '') + '_' + n)
            link.LinkedObject = src[n]
            link.Label = n
            part.addObject(link)
        return part, bb

    badge, bbb = assembly('Badge build', BADGE, App.Rotation(App.Vector(1, 0, 0), 90), (0, 0))
    desk_rot = App.Rotation(App.Vector(0, 0, 1), -90).multiply(App.Rotation(App.Vector(0, 1, 0), 90 - TILT))
    desk, dbb = assembly('Desk build', DESK, desk_rot, (bbb.XLength / 2 + 70, 0))

    prints = doc.addObject('App::Part', 'PrintOrientations')
    prints.Label = 'Print orientations (each part as it sits on the bed)'
    x = -bbb.XLength / 2
    y = 150.0
    for name in PRINTS:
        shape = Part.read(os.path.join(STEP, name + '.step'))
        rgb = COLORS['BadgeLogo'] if name == 'Print_BadgeLogo' else PLA
        o = feature(doc, name, shape, rgb)
        bb = shape.BoundBox
        if name == 'Print_BadgeLogo':
            o.Placement = doc.getObject('Print_BadgeDoor').Placement
        else:
            o.Placement = App.Placement(App.Vector(x - bb.XMin, y - bb.Center.y, 0), App.Rotation())
            x += bb.XLength + 15
        prints.addObject(o)

    info = doc.addObject('Spreadsheet::Sheet', 'Info')
    info.Label = 'Info (read me)'
    rows = [
        ('Petey enclosure', 'snapshot built ' + datetime.date.today().isoformat()),
        ('Source', 'legacy-s3/enclosure/petey_case.py - edit P there, rerun, rebuild this file'),
        ('Board', 'Waveshare ESP32-S3-Touch-LCD-3.5B, official STEP'),
        ('Battery', 'MakerFocus 103665, 65 x 36 x 10 mm'),
        ('Speaker', '15 x 11 x 5 mm, stuck to the board beside the microSD socket'),
        ('Badge', '60.3 x 91.7 x 26.7 mm, glass front to logo'),
        ('Desk', '20 deg landscape tilt'),
        ('Printer', 'Ender-3 Neo, PLA; holes compensated per printer-calibration.md'),
        ('Door colour', 'pause before the 2.20 mm layer (README: Print)'),
        ('Print files', '~/Desktop/3D-Printer-Incoming/Petey/'),
    ]
    for i, (a, b) in enumerate(rows, start=1):
        info.set('A%d' % i, a)
        info.set('B%d' % i, b)
    info.setColumnWidth('A', 140)
    info.setColumnWidth('B', 520)

    doc.recompute()
    view = Gui.getDocument(doc.Name).activeView()
    view.viewIsometric()
    view.fitAll()
    doc.saveAs(OUT)
    return doc


with open(LOG, 'w') as log:
    try:
        d = build()
        log.write('saved %s with %d objects\n' % (OUT, len(d.Objects)))
    except Exception:
        log.write(traceback.format_exc())
os._exit(0)
