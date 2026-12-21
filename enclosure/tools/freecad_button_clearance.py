"""Create V12 native CAD in a separate virtual display, without RDP input."""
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
    audit=json.loads((BASE/'validation/pocket_button_checks.json').read_text())
    assert audit['passed']
    doc=App.newDocument('Petey_P4_Button_Clearance_V12')
    doc.Label='Petey P4 V12 - rear-support relief; physical retest required'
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
    sample=group('CouponExploded','COUPON RETEST - reprint revised REAR ONLY',True)
    item(sample,'CouponPocket','coupon_front','1 Pocket section - exactly 5 mm gross rim')
    item(sample,'CouponKey','button','2 Button - slide from below, long stem outward',(0,ys[1],-6))
    item(sample,'CouponRear','coupon_rear','3 Revised rear - top lowered 0.4 mm; relieved sides and edges',(0,0,-15))
    sampleclosed=group('CouponClosed','COUPON CLOSED - hold mating faces together to test')
    item(sampleclosed,'SeatedCouponPocket','coupon_front','Exact 5 mm pocket section')
    item(sampleclosed,'SeatedCouponButton','button','Production button in pocket',(0,ys[1],0))
    item(sampleclosed,'SeatedCouponRear','coupon_rear','Rear support captures button')
    exploded=group('CaseExploded','FULL CASE ON HOLD - exploded reference')
    item(exploded,'ServiceFrame','frame','New front - three individual bottom-loading pockets')
    for i,y in enumerate(ys):item(exploded,f'LoadKey{i+1}','button',f'Button {i+1} - load from below',(0,y,-8))
    item(exploded,'ServiceRear','rear','New rear - three integral retaining supports',(0,0,-26))
    closed=group('ClosedCase','FULL CASE ON HOLD - closed reference')
    item(closed,'InstalledFrame','frame','New pocket front')
    item(closed,'InstalledRear','rear','New rear with integral supports')
    for i,y in enumerate(ys):item(closed,f'InstalledKey{i+1}','button',f'Installed button {i+1}',(0,y,0))
    info=doc.addObject('App::FeaturePython','ReadFirst');info.Label='READ FIRST - V11 clamped; V12 retest before full print'
    notes={
        'Coupon':'Reuse the V11 front coupon and button. Print ONLY Coupon/02_coupon_rear_support_RELIEVED.stl. Fit it while keeping mating faces aligned and closed; check free axial sliding and capture. No spring or switch in coupon.',
        'FailureAndFix':'Jim reported V11 button moves with rear removed, locks when rear fitted. V12 lowers the support top by 0.4 mm, relieves each side 0.1 mm and breaks its top edges 0.2 mm. This is a candidate correction, not a physically proven fit.',
        'FullCase':'FULL CASE PRINT ON HOLD until revised coupon moves freely with rear fully fitted. Front and button geometry remain exactly V11. Rear has revised integral supports. Stand/plaque unchanged.',
        'Assembly':'Remove rear. Insert each button along +Z from below/rear into its pocket. Install new rear: integral supports close pocket bottoms. Tighten four existing case screws gently. No separate keeper, glue or new hardware. Reverse to service.',
        'Dimensions':'5 mm measured gross rim: 4.5 mm outward stem; 1.5 mm nominal projection; 0.85 mm after modeled 0.65 mm press. Switch gap 0.25 mm. Pocket vertical room now 0.8 mm total: 0.2 above and 0.6 below nominal collar; the loose key can settle down onto its support.',
        'Verification':'Exact swept loading/removal, rear closing, axial travel, stops, alignment allowance and board/FPC clearances are checked. Actual PETG fit, switch stroke/click and durability have not been physically tested. Do not force an unclicking button or lever the screen/ribbon.',
        'Views':'Default CouponExploded. Hide it and show CouponClosed, CaseExploded or ClosedCase individually. All are native solid assemblies. STLs are the print files; proof/reference STEP files are not print parts.',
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
    target=BASE/'Petey_P4_Button_Clearance_V12.FCStd'
    doc.saveAs(str(target));App.closeDocument(doc.Name)
    reopened=App.openDocument(str(target))
    tests={}
    for name,kind in [('CouponPocket','coupon_front'),('CouponRear','coupon_rear'),('InstalledFrame','frame'),('InstalledRear','rear'),('CouponKey','button')]+[(f'InstalledKey{i+1}','button') for i in range(3)]:
        shape=reopened.getObject(name).Shape
        tests[name]=shape.isValid() and abs(shape.Volume-shapes[kind].Volume)<1e-6
        offset=App.Vector(0,ys[1],-6) if name=='CouponKey' else App.Vector(0,ys[int(name[-1])-1],0) if name.startswith('InstalledKey') else App.Vector(0,0,-15) if name=='CouponRear' else App.Vector()
        tests[name+'_position']=(shape.BoundBox.Center-(shapes[kind].BoundBox.Center+offset)).Length<1e-6
    assert all(tests.values()),tests
    (BASE/'validation/freecad_checks.json').write_text(json.dumps({'passed':True,'native_reopened':True,'features_match_exported_steps':tests,'coupon_and_complete_case_views':True},indent=2))
    App.closeDocument(reopened.Name)


try:run()
except Exception:
    (BASE/'validation/freecad_error.txt').write_text(traceback.format_exc())
    for name in list(App.listDocuments()):App.closeDocument(name)
finally:QtCore.QTimer.singleShot(500,QtGui.QApplication.instance().quit)
