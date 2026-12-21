"""FreeCAD CLI macro: inspect the coupon with transparent walls and native travel control."""
from pathlib import Path
import os,json,traceback,shutil
import FreeCAD as App
import FreeCADGui as Gui
from PySide import QtCore,QtGui
runtime=Path(os.environ['PETEY_REVIEW_RUNTIME'])


def inspect():
    try:
        modal=QtGui.QApplication.activeModalWidget()
        doc=App.ActiveDocument
        Gui.activeDocument().activeView().saveImage(str(runtime/'Coupon_Review.png'),1400,1000,'White')
        info={'opened':doc is not None,'document':doc.Name if doc else None,
              'display':os.environ['DISPLAY'],'active_modal':modal.windowTitle() if modal else None,
              'temp_path':App.getTempPath() if hasattr(App,'getTempPath') else os.environ['TMPDIR'],
              'cache_path':App.ConfigGet('UserCachePath'),
              'review_copy_only':True,'original_model_modified':False,
              'motion_control':'Select SeatedCouponButton and edit Press_mm from 0 to 1.5'}
        (runtime/'ready.json').write_text(json.dumps(info,indent=2))
        shutil.copy2(runtime/'Coupon_Review.png',runtime.parent/'latest_rdp_review.png')
        shutil.copy2(runtime/'ready.json',runtime.parent/'latest_rdp_ready.json')
    except Exception:(runtime/'error.txt').write_text(traceback.format_exc())


try:
    doc=App.openDocument(os.environ['PETEY_REVIEW_MODEL'])
    doc.Label='Petey V14 - supported base / coupon motion review'
    for name in ('CouponExploded','CouponClosed','CouponPressed','CaseExploded','ClosedCase'):
        doc.getObject(name).ViewObject.Visibility=(name=='CouponClosed')
    doc.getObject('SeatedCouponPocket').ViewObject.Transparency=65
    doc.getObject('SeatedCouponRear').ViewObject.Transparency=35
    doc.getObject('SeatedCouponButton').Label='MOVE THIS BUTTON - Press_mm 0 to 1.5'
    doc.recompute()
    Gui.activateWorkbench('PartWorkbench')
    view=Gui.activeDocument().activeView();view.viewAxonometric();view.fitAll()
    view.getCameraNode().height.setValue(view.getCameraNode().height.getValue()*1.15)
    Gui.getMainWindow().showMaximized()
    Gui.Selection.clearSelection();Gui.Selection.addSelection(doc.Name,'SeatedCouponButton')
    Gui.updateGui()
    QtCore.QTimer.singleShot(2000,inspect)
except Exception:(runtime/'error.txt').write_text(traceback.format_exc())
