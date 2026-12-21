"""Build and reopen the single current CAD master in an isolated virtual display."""
from pathlib import Path
import os,json,traceback
import FreeCAD as App
import FreeCADGui as Gui
import Part,Mesh
from PySide import QtCore,QtGui
BASE=Path(os.environ['PETEY_CASE_DIR'])
def run():
    doc=App.newDocument('Petey_Case');doc.Label='Petey - PETG case and buttons / PLA stand and plaque'
    shapes={n:Part.read(str(BASE/'STEP'/(n+'.step'))) for n in ('frame','rear','button')}
    assert all(s.isValid() and len(s.Solids)==1 for s in shapes.values())
    geometry=json.loads((BASE/'source/assembly_geometry.json').read_text())
    groups=[];colors={'frame':(.44,.56,.64),'rear':(.45,.55,.49),'button':(.94,.52,.18)}
    def group(name,label):
        g=doc.addObject('App::Part',name);g.Label=label;groups.append(g);return g
    def item(g,name,kind,offset=(0,0,0)):
        o=doc.addObject('Part::Feature',name);o.Shape=shapes[kind].copy();g.addObject(o)
        o.Placement.Base=App.Vector(*offset);o.ViewObject.ShapeColor=colors[kind]
        o.ViewObject.LineColor=(.12,.12,.12);o.ViewObject.DisplayMode='Flat Lines'
        return o
    def populate(g,prefix,explode=False):
        item(g,prefix+'Front','frame')
        item(g,prefix+'Rear','rear',(0,0,-26 if explode else 0))
        for i,y in enumerate((-9.3,-17.65,-26)):
            o=item(g,prefix+f'Button{i+1}','button',(0,y,-8 if explode else 0))
            if not explode:
                o.addProperty('App::PropertyFloatConstraint','Press_mm','Button movement',
                    'Mechanical travel along stem; 0 outward, 1.9 inward. Loose parts have no return spring.')
                o.Press_mm=(1.2,0,1.9,.1)
                o.setExpression('Placement.Base.x','-1.2 mm + Press_mm * 1 mm')
    closed=group('ClosedCase','01 Assembled case - button Press_mm controls');populate(closed,'Installed')
    exploded=group('CaseExploded','02 Rear and buttons removed - load from below');populate(exploded,'Service',True)
    desk=group('Desk','03 Case on stand');populate(desk,'Desk')
    def placement(rows):
        m=App.Matrix()
        for i,row in enumerate(rows):
            for j,v in enumerate(row):setattr(m,f'A{i+1}{j+1}',v)
        return App.Placement(m)
    desk.Placement=placement(geometry['desk_matrix'])
    base=group('DeskBase','03b Stand and plaque - show with Desk')
    def meshitem(g,name,path):
        o=doc.addObject('Mesh::Feature',name);o.Mesh=Mesh.Mesh(str(path));g.addObject(o)
        assert o.Mesh.isSolid();o.ViewObject.ShapeColor=(.62,.65,.58);return o
    stand=meshitem(base,'Stand',BASE/'Parts/06_PLA_stand.stl')
    stand.Placement.Base=App.Vector(*geometry['stand_mesh_to_original'])
    plaque=meshitem(base,'Plaque',BASE/'Parts/07_PLA_plaque.stl')
    plaque.Placement=placement(geometry['plaque_matrix'])
    prints=group('PrintLayout','04 Individual models - reference spacing only')
    preview=[('01_PETG_front.stl',0,0),('02_PETG_rear.stl',90,0),
        ('03_PETG_button_1.stl',120,180),('04_PETG_button_2.stl',135,180),
        ('05_PETG_button_3.stl',150,180),('06_PLA_stand.stl',0,150),
        ('07_PLA_plaque.stl',130,150)]
    for i,(filename,x,y) in enumerate(preview):
        o=meshitem(prints,f'PrintPart{i+1}',BASE/'Parts'/filename)
        o.Label=filename;o.Placement.Base=App.Vector(x,y,0)
    info=doc.addObject('App::FeaturePython','ReadFirst');info.Label='Current material and assembly notes'
    notes={
        'Print':'Seven individual STLs, model only. PETG: front, rear and buttons 1, 2 and 3. PLA: stand and plaque, separately for Jim\'s custom colors. All supplied bed faces at Z=0. Jim chooses print groups, presets and colors. No combined print file.',
        'Buttons':'3.2 mm original-profile bed band; 2.8 mm upper groove around a 0.9 mm collar = 1.9 mm mechanical travel. Added travel is outward; inward stop and switch contact tip unchanged. 0.2 mm roof/support clearance retained.',
        'Assembly':'Before fitting electronics, heat-set four M2 inserts into the front corner seats, flush with its rear mating face. Load buttons from below, long stems outward. Fit rear using four M2x16 screws into the inserts. No separate keeper. Gently test switch clicks before final tightening.',
        'Hardware':'Four M2 heat-set inserts: 3 mm long x 3 mm OD. Front pilot diameter 2.8 mm, depth 4 mm; install flush, not at the hole bottom. Rear clearance diameter 2.6 mm, head recess diameter 4.5 mm x 1.3 mm deep. M2x16 screw length measured under the head; at least 0.5 mm tip clearance verified. These features already exist in the current print models; no geometry change or reprint needed for inserts.',
        'Status':'Previous PETG coupon approved by Jim. This case adds 0.4 mm bed band and 0.4 mm outward travel; CAD checked, revised full case not yet physically tested.',
        'Preserved':'Ribbon keepouts, straight front-only SD recess, BAT and RTC openings, rear/inner GPIO access, 4 mm battery-wire corner return, permanent 26 x 26 x 4.2 speaker cradle, knurled sides, smooth rear, no positioning tabs.',
        'Viewing':'Show ClosedCase, CaseExploded, PrintLayout, or Desk plus DeskBase. Select an installed button and edit Press_mm 0 to 1.9. Loose coupon has no switch or spring.',
        'Editing':'Exact solid snapshot plus current Python generator and required STEP inputs. Stand/plaque meshes unchanged.'}
    for name,value in notes.items():info.addProperty('App::PropertyString',name,'Instructions');setattr(info,name,value);info.setEditorMode(name,1)
    doc.recompute()
    for g in groups:g.ViewObject.Visibility=g in (desk,base)
    Gui.activateWorkbench('PartWorkbench');view=Gui.activeDocument().activeView()
    view.viewAxonometric();view.fitAll();Gui.updateGui()
    view.saveImage(str(BASE/'assembly_preview.png'),1400,1100,'White')
    target=BASE/'Petey_Case.FCStd';doc.saveAs(str(target));App.closeDocument(doc.Name)
    doc=App.openDocument(str(target))
    for name,kind in [('InstalledFront','frame'),('InstalledRear','rear'),('InstalledButton1','button')]:
        o=doc.getObject(name);assert o.Shape.isValid() and abs(o.Shape.Volume-shapes[kind].Volume)<1e-6
    o=doc.getObject('InstalledButton1');o.Press_mm=0;doc.recompute();start=o.Shape.BoundBox.Center
    o.Press_mm=1.9;doc.recompute();assert (o.Shape.BoundBox.Center-start-App.Vector(1.9,0,0)).Length<1e-6
    assert all(doc.getObject(f'PrintPart{i+1}').Mesh.isSolid() for i in range(7))
    print('NATIVE REOPEN, EXACT SOLIDS, PRINT MESH AND 1.9 MM MOTION VERIFIED',flush=True)
    App.closeDocument(doc.Name)
try:run()
except Exception:
    print(traceback.format_exc(),flush=True)
    (BASE/'native_error.txt').write_text(traceback.format_exc())
    for name in list(App.listDocuments()):App.closeDocument(name)
finally:QtCore.QTimer.singleShot(300,QtGui.QApplication.instance().quit)
