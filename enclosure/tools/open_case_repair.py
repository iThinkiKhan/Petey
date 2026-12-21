"""Open the delivered repair in cad-workstation's visible FreeCAD session; leave it open."""
import os,json,traceback
from pathlib import Path
import FreeCAD as App
import FreeCADGui as Gui
from PySide import QtCore
BASE=Path(os.environ['PETEY_REVIEW_WORK'])
TARGET=Path(os.environ['PETEY_REVIEW_FILE'])
def open_review():
    try:
        doc=App.openDocument(str(TARGET))
        App.setActiveDocument(doc.Name)
        Gui.activateWorkbench('PartWorkbench')
        view=Gui.activeDocument().activeView()
        view.viewAxonometric();view.fitAll()
        if os.environ.get('PETEY_REVIEW_CORNER')=='1':
            forward=App.Vector(1,-1,1);forward.normalize()
            right=App.Vector(1,1,0);right.normalize()
            view.setCameraOrientation(App.Rotation(right,forward.cross(right),forward,'ZXY').Q)
            Gui.updateGui()
            center=App.Vector(21.8,-14.9,-20)
            eye=center+view.getCameraOrientation().multVec(App.Vector(0,0,100))
            node=view.getCameraNode()
            node.position.setValue(eye.x,eye.y,eye.z)
            node.height.setValue(40)
        Gui.getMainWindow().showMaximized()
        Gui.getMainWindow().raise_();Gui.getMainWindow().activateWindow()
        Gui.updateGui()
        assert doc.RepairedBack.Shape.isValid() and doc.RepairedFrame.Shape.isValid()
        view.saveImage(str(BASE/'FreeCAD_Opened_Case_Repair.png'),1400,1000,'White')
        (BASE/'freecad_case_opened.json').write_text(json.dumps({
            'opened':True,'file':doc.FileName,'document':doc.Name,
            'display':os.environ.get('DISPLAY'),
            'corner_detail':os.environ.get('PETEY_REVIEW_CORNER')=='1',
            'back_visible':doc.BatteryReview.ViewObject.Visibility,
            'frame_review_available':bool(doc.FrameReview),
            'frame_valid':doc.RepairedFrame.Shape.isValid(),
            'back_valid':doc.RepairedBack.Shape.isValid()},indent=2))
    except Exception:
        (BASE/'freecad_case_open_error.txt').write_text(traceback.format_exc())
QtCore.QTimer.singleShot(1600,open_review)
