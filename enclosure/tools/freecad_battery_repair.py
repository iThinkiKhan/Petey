"""Add the corrected smooth back and explicitly oriented battery lead to the repair review."""
import os,json,traceback
from pathlib import Path
import FreeCAD as App
import FreeCADGui as Gui
import Part
from PySide import QtCore
BASE=Path(os.environ['REPAIR_DIR'])
def run():
    doc=App.openDocument(str(BASE/'Petey_P4_Frame_Repair.FCStd'))
    doc.Label='Petey P4 - rear GPIO access / 4 mm lead corner / no tabs'
    doc.FrameReview.Visibility=False
    group=doc.addObject('App::Part','BatteryReview')
    group.Label='Battery placement - screen-facing coordinates, USB right'
    def feat(name,file,color,label,trans=0):
        o=doc.addObject('Part::Feature',name);group.addObject(o)
        o.Shape=Part.read(str(BASE/'STEP'/file));o.Label=label
        o.ViewObject.ShapeColor=color;o.ViewObject.LineColor=(.16,.16,.16)
        o.ViewObject.DiffuseColor=[color]*len(o.Shape.Faces)
        o.ViewObject.DisplayMode='Flat Lines';o.ViewObject.Transparency=trans
        return o
    feat('RepairedBack','back_repair.step',(.52,.56,.61),'Rear shell - GPIO open, 4 mm lead return, no positioning tabs')
    feat('BatteryReference','battery_reference.step',(.73,.75,.79),'103665 battery reference - wire exits bottom right in screen coordinates')
    feat('SpeakerReference','speaker_reference.step',(.16,.17,.19),'26 x 26 x 4.2 speaker reference')
    feat('LeadReference','lead_reference.step',(.95,.39,.09),'ILLUSTRATIVE lead envelope to BAT - not a print part or measured wire')
    cut=feat('BatteryFenceTrim','battery_wire_cut.step',(.18,.75,.35),'Full corner opening: 10 mm end gap + 4 mm bottom-edge return',70)
    info=doc.ReadFirst
    info.Scope='Frame and keys repaired; optional smooth-back repair now included. Stand/plaque and printer presets unchanged.'
    info.addProperty('App::PropertyString','BatteryOrientation','Repair notes')
    info.BatteryOrientation='Screen facing, USB right: wire at bottom RIGHT of battery. Inside rear shell, speaker top: TOP RIGHT. Orient the cell so its leads naturally leave this corner; keep the pouch flat and unbent.'
    info.addProperty('App::PropertyString','ReusingBack','Repair notes')
    info.ReusingBack='Remove battery/PCB. Open the green 10 mm end-fence segment, remove the entire adjoining corner and return 4 mm along the bottom long fence. Keep floor and outside wall. Opposite old gap can stay open. Soft retaining ties remain.'
    info.addProperty('App::PropertyString','GPIOAccess','Repair notes')
    info.GPIOAccess='GPIO accessible with rear installed: 10 x 55 mm R1 rear opening aligned with the 52.5 x 7.8 mm through-slot in the inner frame. No blind floors.'
    info.addProperty('App::PropertyString','LeadCaution','Repair notes')
    info.LeadCaution='Orange lead is an illustrative 2.4 mm clearance envelope with 4/3 mm bends, not measured wiring. Confirm actual length, wire thickness, connector polarity and natural slack; no tension or pinch.'
    for n in ('BatteryOrientation','ReusingBack','GPIOAccess','LeadCaution'):info.setEditorMode(n,1)
    doc.recompute()
    Gui.activeDocument().activeView().viewTop()
    Gui.activeDocument().activeView().fitAll();Gui.updateGui()
    Gui.activeDocument().activeView().saveImage(str(BASE/'pictures/Battery_Inside_Speaker_Top.png'),1000,1400,'White')
    group.Placement=App.Placement(App.Vector(),App.Rotation(App.Vector(0,0,1),-90))
    doc.recompute();Gui.activeDocument().activeView().viewTop()
    Gui.activeDocument().activeView().fitAll();Gui.updateGui()
    Gui.activeDocument().activeView().saveImage(str(BASE/'pictures/Battery_Screen_Coordinates.png'),1400,1000,'White')
    view=Gui.activeDocument().activeView()
    forward=App.Vector(1,-1,1);forward.normalize()
    right=App.Vector(1,1,0);right.normalize()
    view.setCameraOrientation(App.Rotation(right,forward.cross(right),forward,'ZXY').Q)
    Gui.updateGui()
    camera=view.getCameraOrientation()
    center=App.Vector(21.8,-14.9,-20)
    eye=center+camera.multVec(App.Vector(0,0,100))
    camera_node=view.getCameraNode()
    camera_node.position.setValue(eye.x,eye.y,eye.z)
    camera_node.height.setValue(30)
    Gui.updateGui()
    view.saveImage(str(BASE/'pictures/Battery_Corner_4mm_Detail.png'),1400,1000,'White')
    view.viewTop();view.fitAll();Gui.updateGui()
    target=BASE/'Petey_P4_Case_GPIO_Open.FCStd'
    doc.saveAs(str(target))
    expected=doc.RepairedBack.Shape.Volume
    App.closeDocument(doc.Name)
    reopened=App.openDocument(str(target))
    assert reopened.RepairedBack.Shape.isValid()
    assert abs(reopened.RepairedBack.Shape.Volume-expected)<1e-6
    assert reopened.RepairedFrame.Shape.isValid()
    (BASE/'validation/freecad_battery_checks.json').write_text(json.dumps({'passed':True,
        'reopened_back_matches_step':True,'frame_valid':True,
        'wire_corner':'screen-facing bottom right / inside portrait top right',
        'features':sum(o.TypeId=='Part::Feature' for o in reopened.Objects)},indent=2))
    App.closeDocument(reopened.Name)
try:run()
except Exception:(BASE/'validation/freecad_battery_error.txt').write_text(traceback.format_exc())
finally:QtCore.QTimer.singleShot(1000,Gui.getMainWindow().close)
