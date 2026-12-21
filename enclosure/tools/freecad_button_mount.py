"""Build native assembly/exploded views in an isolated virtual display, never RDP."""
import os,json,traceback,math
from pathlib import Path
import FreeCAD as App
import FreeCADGui as Gui
import Part
from PySide import QtCore,QtGui
BASE=Path(os.environ['BUTTON_REPAIR_DIR'])
def run():
    checks=json.loads((BASE/'validation/button_mount_checks.json').read_text());assert checks['passed']
    doc=App.newDocument('Petey_P4_Rear_Load_Buttons')
    doc.Label='Petey P4 V10 - rear-loaded buttons and removable keeper'
    shapes={n:Part.read(str(BASE/'STEP'/(n+'.step'))) for n in
            ('frame','keeper','button','back_reference','fit_wall_5mm','fit_keeper')}
    colors={'frame':(.46,.57,.64),'keeper':(.2,.65,.42),'button':(.95,.49,.15),'back_reference':(.38,.42,.47)}
    def group(name,label,visible=True):
        g=doc.addObject('App::Part',name);g.Label=label
        g.Placement=App.Placement(App.Vector(),App.Rotation(App.Vector(0,0,1),-90))
        g.ViewObject.Visibility=visible
        return g
    def item(g,name,kind,label,offset=(0,0,0)):
        o=doc.addObject('Part::Feature',name);o.Label=label;o.Shape=shapes[kind].copy()
        g.addObject(o);o.Placement.Base=App.Vector(*offset)
        color=colors.get(kind,(.52,.57,.63));o.ViewObject.ShapeColor=color
        o.ViewObject.DiffuseColor=[color]*len(o.Shape.Faces);o.ViewObject.LineColor=(.12,.12,.12)
        o.ViewObject.DisplayMode='Flat Lines'
        return o
    ys=(-9.3,-17.65,-26)
    service=group('AssemblyExploded','ASSEMBLY - rear open; keys first, keeper second')
    item(service,'ServiceFrame','frame','1 Front frame - rear loading slots open')
    for i,y in enumerate(ys):item(service,f'LoadKey{i+1}','button',f'2 Button {i+1} - long stem out, lower into wall from rear',(0,y,-8))
    item(service,'LoadKeeper','keeper','3 Keeper - seat from rear until back face flush',(0,0,-15))
    assembled=group('ClosedCase','CLOSED CASE - rear cover captures keeper',False)
    item(assembled,'InstalledFrame','frame','New front frame')
    item(assembled,'InstalledKeeper','keeper','Keeper captured between front stops and existing rear cover')
    for i,y in enumerate(ys):item(assembled,f'InstalledKey{i+1}','button',f'New button {i+1}',(0,y,0))
    item(assembled,'ReusedRear','back_reference','Existing GPIO-open rear - unchanged')
    fit=group('FitSample','FIT SAMPLE - exact 5 mm rim, one middle button',False)
    item(fit,'SampleWall','fit_wall_5mm','Print sample wall first - exact 5 mm rim')
    item(fit,'SampleKeeper','fit_keeper','Print keeper sample; hold rear face flush by hand')
    item(fit,'SampleKey','button','Use ONE production button for fit sample',(0,ys[1],0))
    proof=group('SweptPaths','PROOF VOLUMES - references only, not print parts',False)
    for i,y in enumerate(ys):
        o=doc.addObject('Part::Feature',f'KeyInsertionSweep{i+1}');proof.addObject(o)
        o.Shape=Part.read(str(BASE/'STEP/key_loading_sweep.step'));o.Placement.Base=App.Vector(0,y,0)
        o.Label=f'Entire loading/removal path - button {i+1}';o.ViewObject.Transparency=75
    o=doc.addObject('Part::Feature','KeeperInsertionSweep');proof.addObject(o)
    o.Shape=Part.read(str(BASE/'STEP/keeper_loading_sweep.step'));o.Label='Entire keeper loading/removal path';o.ViewObject.Transparency=75
    info=doc.addObject('App::FeaturePython','ReadFirst');info.Label='READ FIRST - matched frame + keeper + THREE new buttons'
    notes={
      'Parts':'Print 1 front frame, 1 keeper and 3 V10 buttons. Reuse rear, stand and plaque. Do not mix old button STLs with this mounting.',
      'Assembly':'With rear removed, lower each button into open wall channels from the rear, long stem outward. PCB/display module can remain installed. Seat keeper from same direction, rear face flush; close existing rear with four screws. No glue or new screws.',
      'Keeper':'Green strip is a required moving-part retainer. Two shoulders seat against front frame, rear cover captures its back face. This is not a case-positioning tab.',
      'MeasuredRim':'5.0 mm measured rim allowance: 4.5 mm outward stem sits on a recessed collar, now accessible from rear. Exposure 1.5 mm at nominal rest, 0.85 mm after modeled 0.65 mm press; 0.8 mm at inward collar stop.',
      'Contact':'Nominal contact tip keeps 0.25 mm air from vendor switch face. Low-profile pad clears PCB throughout modeled travel including +/-0.2 mm vertical play. Real switch stroke is unmeasured.',
      'FirstPrint':'Fit_Check contains an exact 5 mm wall and keeper sample. Print those plus ONE new button to check loading, keeper seating and free motion first. This does not test the electronic switch.',
      'PhysicalCheck':'Geometric assembly and travel checked, not physically printed. With actual PCB installed, use light pressure to verify a click before the collar stop. If a button binds or does not click, stop and adjust; do not force it or lever the screen/ribbon.',
      'Views':'AssemblyExploded is visible by default. Hide it and show ClosedCase to inspect assembled. FitSample and SweptPaths are optional references. Print the named STLs only.',
      'Preserved':'Straight-sided front SD access, open BAT/RTC, rear GPIO access, 4 mm battery lead return, tab-free mating rim and existing rear shape are retained.',
      'Printing':'Geometry only. Jim slices with his saved presets. No G-code, slicing or preset changes supplied.'}
    for name,value in notes.items():info.addProperty('App::PropertyString',name,'Assembly notes');setattr(info,name,value);info.setEditorMode(name,1)
    doc.recompute();Gui.activateWorkbench('PartWorkbench')
    view=Gui.activeDocument().activeView()
    az,el=math.radians(90),math.radians(-30)
    forward=App.Vector(math.cos(el)*math.cos(az),math.cos(el)*math.sin(az),math.sin(el))
    right=App.Vector(-math.sin(az),math.cos(az),0)
    view.setCameraOrientation(App.Rotation(right,forward.cross(right),forward,'ZXY').Q)
    view.fitAll();Gui.updateGui()
    loop=QtCore.QEventLoop();QtCore.QTimer.singleShot(700,loop.quit);loop.exec_();Gui.updateGui()
    view.saveImage(str(BASE/'pictures/FreeCAD_Exploded.png'),1600,1050,'White')
    service.ViewObject.Visibility=False;assembled.ViewObject.Visibility=True
    view.fitAll();Gui.updateGui();view.saveImage(str(BASE/'pictures/FreeCAD_Closed.png'),1600,1050,'White')
    assembled.ViewObject.Visibility=False;service.ViewObject.Visibility=True
    view.fitAll();Gui.updateGui()
    view.saveImage(str(BASE/'pictures/FreeCAD_Exploded.png'),1600,1050,'White')
    target=BASE/'Petey_P4_Rear_Load_Buttons.FCStd'
    doc.saveAs(str(target));App.closeDocument(doc.Name)
    reopened=App.openDocument(str(target))
    assert reopened.ServiceFrame.Shape.isValid() and reopened.InstalledKeeper.Shape.isValid()
    assert abs(reopened.ServiceFrame.Shape.Volume-shapes['frame'].Volume)<1e-6
    assert abs(reopened.InstalledKeeper.Shape.Volume-shapes['keeper'].Volume)<1e-6
    assert abs(reopened.ReusedRear.Shape.Volume-shapes['back_reference'].Volume)<1e-6
    assert all(abs(reopened.getObject(f'InstalledKey{i+1}').Shape.Volume-shapes['button'].Volume)<1e-6 for i in range(3))
    (BASE/'validation/freecad_mount_checks.json').write_text(json.dumps({'passed':True,
       'frame_matches_step':True,'keeper_matches_step':True,'rear_unchanged':True,
       'installed_button_features':3,'installed_buttons_match_step':True,'assembly_and_closed_views':True},indent=2))
    App.closeDocument(reopened.Name)
try:run()
except Exception:(BASE/'validation/freecad_mount_error.txt').write_text(traceback.format_exc())
finally:QtCore.QTimer.singleShot(500,QtGui.QApplication.instance().quit)
