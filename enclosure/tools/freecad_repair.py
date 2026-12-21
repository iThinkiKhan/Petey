"""Frame-only repair review. Run in an isolated FreeCAD worker with REPAIR_DIR set."""
import os,json,traceback
from pathlib import Path
import FreeCAD as App
import FreeCADGui as Gui
import Part
from PySide import QtCore
BASE=Path(os.environ['REPAIR_DIR'])
def run():
    doc=App.newDocument('Petey_P4_Frame_Repair')
    doc.Label='Petey P4 - BAT + RTC / 1 mm end-wall trim / longer keys'
    scene=doc.addObject('App::Part','FrameReview')
    scene.Label='Frame - screen-side orientation: USB right, RTC bottom left'
    scene.Placement=App.Placement(App.Vector(),App.Rotation(App.Vector(0,0,1),-90))
    def feat(parent,name,shape,color,label,mode='Flat Lines',trans=0):
        o=doc.addObject('Part::Feature',name);o.Shape=shape;o.Label=label;parent.addObject(o)
        o.ViewObject.ShapeColor=color;o.ViewObject.LineColor=color if mode=='Wireframe' else (.12,.12,.12)
        o.ViewObject.DiffuseColor=[color]*len(shape.Faces)
        o.ViewObject.DisplayMode=mode;o.ViewObject.Transparency=trans
        return o
    frame=Part.read(str(BASE/'STEP/frame_repair.step'))
    feat(scene,'RepairedFrame',frame,(.55,.59,.63),'Reprint frame - BAT and RTC open; locator sockets removed')
    check=json.loads((BASE/'validation/repair_checks.json').read_text())
    def box(v):
        x0,x1,y0,y1,z0,z1=v
        return Part.makeBox(x1-x0,y1-y0,z1-z0,App.Vector(x0,y0,z0))
    feat(scene,'BATReference',box(check['battery_connector']['bbox']),(.12,.64,.34),'J2 BAT connector footprint - reference only','Wireframe')
    feat(scene,'RTCReference',box(check['rtc_connector']['bbox']),(.16,.45,.76),'H8 RTC connector footprint - reference only','Wireframe')
    feat(scene,'BATCutZone',Part.read(str(BASE/'STEP/bat_cut.step')),(.15,.7,.35),'New BAT through-opening 12 x 10 - empty space',trans=75)
    feat(scene,'WallTrimZone',Part.read(str(BASE/'STEP/wall_cut.step')),(.95,.55,.12),'Remove 1 mm from inner Wi-Fi-end wall only',trans=65)
    feat(scene,'GPIOCutZone',Part.read(str(BASE/'STEP/gpio_cut.step')),(.6,.28,.75),'GPIO inner-frame through-opening; aligned rear-shell opening provided','Wireframe')
    buttons=doc.addObject('App::Part','ButtonComparison');buttons.Label='Buttons - old and 1 mm longer (hide frame, show this, fit view)'
    old=Part.read(str(BASE/'STEP/key_before.step'));new=Part.read(str(BASE/'STEP/key_repair.step'))
    o=feat(buttons,'OldKey',old,(.6,.6,.6),'Old key: 0.5 mm nominal protrusion')
    o=feat(buttons,'NewKey',new,(.2,.5,.75),'New key: 1.5 mm nominal protrusion; print 3')
    o.Placement.Base=App.Vector(0,8,0)
    buttons.ViewObject.Visibility=False
    info=doc.addObject('App::FeaturePython','ReadFirst');info.Label='READ FIRST - reuse existing case, see the cutting PDF'
    for n,val in {
        'Changes':'BAT opening added, RTC opening kept; GPIO slot fully through, no floor; inner Wi-Fi-end wall -1 mm; failed locator sockets filled for reprint only.',
        'ReusingPrint':'Cut existing frame using the 100% scale PDF. Existing locator sockets may remain unused; trim matching back tabs flush if needed.',
        'ReprintFrame':'The replacement frame has NO locator sockets. Remove the four old back tabs flush before fitting this new frame; keep screw posts and the rim.',
        'Buttons':'Only the outside stem grew 1 mm. Collar and contact pin stay unchanged. Dry fit freely before refitting PCB.',
        'Orientation':'Screen-facing view with USB right, RTC bottom left. PDF page 1 is the rear view with USB at top.',
        'Scope':'Only replacement frame and plungers supplied. Existing back, stand, plaque and printer presets are not replaced.',
        'PhysicalFit':'CAD checked; new cut and longer buttons have not been physically tested. Remove PCB/display module and battery before cutting.'
    }.items():
        info.addProperty('App::PropertyString',n,'Repair notes');setattr(info,n,val);info.setEditorMode(n,1)
    doc.recompute()
    Gui.activeDocument().activeView().viewTop();Gui.activeDocument().activeView().fitAll();Gui.updateGui()
    Gui.activeDocument().activeView().saveImage(str(BASE/'pictures/Frame_Repair_Review.png'),1400,1000,'White')
    assert all(o.Shape.isValid() for o in doc.Objects if o.TypeId=='Part::Feature')
    doc.saveAs(str(BASE/'Petey_P4_Frame_Repair.FCStd'))
    App.closeDocument(doc.Name)
    reopened=App.openDocument(str(BASE/'Petey_P4_Frame_Repair.FCStd'))
    assert reopened.RepairedFrame.Shape.isValid()
    assert abs(reopened.RepairedFrame.Shape.Volume-frame.Volume)<1e-6
    (BASE/'validation/freecad_checks.json').write_text(json.dumps({'passed':True,'frame_valid':True,
        'reopened_frame_matches_step':True,'features':sum(o.TypeId=='Part::Feature' for o in reopened.Objects)},indent=2))
    App.closeDocument(reopened.Name)
try:run()
except Exception:(BASE/'validation/freecad_error.txt').write_text(traceback.format_exc())
finally:QtCore.QTimer.singleShot(1000,Gui.getMainWindow().close)
