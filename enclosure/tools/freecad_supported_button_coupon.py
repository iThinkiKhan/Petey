"""Create V14 native CAD in a separate virtual display, without RDP input."""
from pathlib import Path
import os, json, math, traceback
import FreeCAD as App
import FreeCADGui as Gui
import Part
from PySide import QtCore,QtGui
BASE=Path(os.environ['POCKET_BUTTON_DIR'])


def run():
    (BASE/'validation/freecad_error.txt').unlink(missing_ok=True)
    (BASE/'validation/freecad_checks.json').unlink(missing_ok=True)
    audit=json.loads((BASE/'validation/supported_groove_checks.json').read_text())
    assert audit['passed']
    doc=App.newDocument('Petey_P4_Supported_Groove_V14')
    doc.Label='Petey P4 V14 - supported print base, 2.4 mm upper groove'
    shapes={n:Part.read(str(BASE/'STEP'/(n+'.step'))) for n in ('frame','rear','button','coupon_front','coupon_rear')}
    colors={'frame':(.44,.56,.64),'rear':(.45,.55,.49),'button':(.94,.52,.18),'coupon_front':(.44,.56,.64),'coupon_rear':(.45,.55,.49)}
    def group(name,label,visible=False):
        g=doc.addObject('App::Part',name);g.Label=label
        g.ViewObject.Visibility=visible
        return g
    def item(g,name,kind,label,offset=(0,0,0)):
        o=doc.addObject('Part::Feature',name);o.Label=label;o.Shape=shapes[kind].copy()
        g.addObject(o);o.Placement.Base=o.Placement.Base+App.Vector(*offset)
        assert (o.Shape.BoundBox.Center-(shapes[kind].BoundBox.Center+App.Vector(*offset))).Length<1e-6
        color=colors[kind];o.ViewObject.ShapeColor=color;o.ViewObject.DiffuseColor=[color]*len(o.Shape.Faces)
        o.ViewObject.LineColor=(.12,.12,.12);o.ViewObject.DisplayMode='Flat Lines'
        return o
    ys=(-9.3,-17.65,-26.0)
    sample=group('CouponExploded','ASSEMBLY - reprint FRONT only; reuse rear and button',True)
    item(sample,'CouponPocket','coupon_front','1 NEW front coupon - groove widened to 2.4 mm')
    item(sample,'CouponKey','button','2 Button - slide from below, long stem outward',(0,ys[1],-6))
    item(sample,'CouponRear','coupon_rear','3 REUSE V11 rear coupon - unchanged',(0,0,-15))
    sampleclosed=group('CouponClosed','STROKE OUT - button pulled to outward stop')
    item(sampleclosed,'SeatedCouponPocket','coupon_front','Exact 5 mm pocket section')
    item(sampleclosed,'SeatedCouponButton','button','Button OUT - press along stem, not insertion slot',(-.8,ys[1],0))
    item(sampleclosed,'SeatedCouponRear','coupon_rear','Rear support captures button')
    moving=doc.getObject('SeatedCouponButton')
    start_x=moving.Placement.Base.x
    moving.addProperty('App::PropertyFloatConstraint','Press_mm','Coupon motion','Inward movement along stem, 0 to 1.5 mm; CAD demonstration only')
    moving.Press_mm=(0.0,0.0,1.5,.1)
    moving.setExpression('Placement.Base.x',f'{start_x:.10f} mm + Press_mm * 1 mm')
    pressed=group('CouponPressed','STROKE IN - 1.5 mm inward from outward stop')
    item(pressed,'PressedCouponPocket','coupon_front','New 2.4 mm groove')
    item(pressed,'PressedCouponButton','button','Button IN - original inward stop retained',(.7,ys[1],0))
    item(pressed,'PressedCouponRear','coupon_rear','Unchanged V11 rear coupon')
    exploded=group('CaseExploded','FULL CASE AFTER COUPON PASSES - exploded')
    item(exploded,'ServiceFrame','frame','New front - three individual bottom-loading pockets')
    for i,y in enumerate(ys):item(exploded,f'LoadKey{i+1}','button',f'Button {i+1} - load from below',(0,y,-8))
    item(exploded,'ServiceRear','rear','New rear - three integral retaining supports',(0,0,-26))
    closed=group('ClosedCase','FULL CASE AFTER COUPON PASSES - closed')
    item(closed,'InstalledFrame','frame','New pocket front')
    item(closed,'InstalledRear','rear','New rear with integral supports')
    for i,y in enumerate(ys):item(closed,f'InstalledKey{i+1}','button',f'Installed button {i+1}',(0,y,0))
    info=doc.addObject('App::FeaturePython','ReadFirst');info.Label='READ FIRST - 2.4 mm groove / new front coupon only'
    notes={
        'Coupon':'Print ONLY Coupon/01_front_coupon_SUPPORTED_2p4mm.stl. Reuse the V11 rear coupon and button; reference copies are supplied. Fit them with mating faces fully seated, gently pull the long stem out, then press inward along the stem. It must slide with rear fitted. No switch or spring is in the coupon.',
        'Groove':'The brim groove is now 2.4 mm along the stem instead of 1.8 mm. The 0.9 mm brim has 1.5 mm nominal geometric axial travel. Only the outward wall moved; original inward stop and switch contact tip are retained. The V12 rear-support relief was withdrawn and is not used.',
        'PrintBase':'V14 restores the exact V11 bed-contact geometry through the first 2.8 mm of height. The wider operating groove starts above that band, removing material from the upper wall. The installation throat at the bed is its original width.',
        'FullCase':'Do not print full case until physical coupon passes. Front uses the widened groove; V11 rear and buttons are unchanged. Other preserved cuts and finish remain. Actual switch stroke/click still needs gentle verification before final tightening.',
        'Assembly':'Remove rear. Insert each button along +Z from below/rear into its pocket. Install new rear: integral supports close pocket bottoms. Tighten four existing case screws gently. No separate keeper, glue or new hardware. Reverse to service.',
        'Dimensions':'5 mm measured gross rim: 2.3 mm outside projection at outward stop, 0.8 mm at inward stop. 1.5 mm total mechanical travel. Nominal original pose retains 0.25 mm air to vendor switch; that pose is not a spring-return position in the loose coupon.',
        'Verification':'Exact swept loading/removal, rear closing, axial travel, stops, alignment allowance and board/FPC clearances are checked. Actual PETG fit, switch stroke/click and durability have not been physically tested. Do not force an unclicking button or lever the screen/ribbon.',
        'Views':'Default CouponExploded. Hide it and show CouponClosed or CouponPressed individually. SeatedCouponButton in CouponClosed has a native Press_mm property (0 to 1.5) to move along the stem. This is a CAD demonstration, not proof of physical fit. Whole-case views are provisional. Only STLs are print parts.',
        'Preserved':'Front-only straight SD finger recess, BAT/RTC openings, rear GPIO window, 4 mm battery-wire corner return, smooth rear and knurled sides, screw/rim alignment without tabs. Stand/plaque unchanged.',
        'Printing':'Geometry only. PETG using Jim\'s saved slicer presets. Supplied flat faces on bed. No G-code or preset changes.'}
    for name,value in notes.items():info.addProperty('App::PropertyString',name,'Instructions');setattr(info,name,value);info.setEditorMode(name,1)
    doc.recompute();Gui.activateWorkbench('PartWorkbench')
    view=Gui.activeDocument().activeView()
    view.setCameraType('Orthographic')
    view.viewAxonometric()
    def aim(group):
        view.fitAll()
        node=view.getCameraNode()
        node.height.setValue(node.height.getValue()*1.25)
        Gui.updateGui()
    def capture(name,group):
        aim(group)
        loop=QtCore.QEventLoop();QtCore.QTimer.singleShot(800,loop.quit);loop.exec_();Gui.updateGui()
        (BASE/'validation'/(name+'.camera.txt')).write_text(view.getCamera()+'\n'+str([(o.Name,str(o.Shape.BoundBox)) for o in group.Group]))
        view.saveImage(str(BASE/'pictures'/name),1400,1000,'White')
    capture('FreeCAD_Coupon.png',sample)
    sample.ViewObject.Visibility=False;exploded.ViewObject.Visibility=True;capture('FreeCAD_Case.png',exploded)
    exploded.ViewObject.Visibility=False;sample.ViewObject.Visibility=True;aim(sample)
    target=BASE/'Petey_P4_Supported_Groove_V14.FCStd'
    doc.saveAs(str(target));App.closeDocument(doc.Name)
    reopened=App.openDocument(str(target))
    tests={}
    for name,kind in [('CouponPocket','coupon_front'),('CouponRear','coupon_rear'),('InstalledFrame','frame'),('InstalledRear','rear'),('CouponKey','button'),('SeatedCouponButton','button'),('PressedCouponButton','button')]+[(f'InstalledKey{i+1}','button') for i in range(3)]:
        shape=reopened.getObject(name).Shape
        tests[name]=shape.isValid() and abs(shape.Volume-shapes[kind].Volume)<1e-6
        offset=App.Vector(0,ys[1],-6) if name=='CouponKey' else App.Vector(-.8,ys[1],0) if name=='SeatedCouponButton' else App.Vector(.7,ys[1],0) if name=='PressedCouponButton' else App.Vector(0,ys[int(name[-1])-1],0) if name.startswith('InstalledKey') else App.Vector(0,0,-15) if name=='CouponRear' else App.Vector()
        tests[name+'_position']=(shape.BoundBox.Center-(shapes[kind].BoundBox.Center+offset)).Length<1e-6
    assert all(tests.values()),tests
    mover=reopened.getObject('SeatedCouponButton')
    base=mover.Shape.BoundBox.Center
    mover.Press_mm=1.5;reopened.recompute()
    assert (mover.Shape.BoundBox.Center-base-App.Vector(1.5,0,0)).Length<1e-6
    mover.Press_mm=0;reopened.recompute()
    (BASE/'validation/freecad_checks.json').write_text(json.dumps({'passed':True,'native_reopened':True,'features_match_exported_steps':tests,'coupon_and_complete_case_views':True,'native_press_property_verified_mm':1.5},indent=2))
    App.closeDocument(reopened.Name)


try:run()
except Exception:
    (BASE/'validation/freecad_error.txt').write_text(traceback.format_exc())
    for name in list(App.listDocuments()):App.closeDocument(name)
finally:QtCore.QTimer.singleShot(500,QtGui.QApplication.instance().quit)
