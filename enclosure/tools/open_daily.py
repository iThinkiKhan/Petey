"""Open the delivered document for Jim in the cad-workstation GUI; leave it open."""
import os, json, math
from pathlib import Path
import FreeCAD as App
import FreeCADGui as Gui
from PySide import QtCore
target = Path(os.environ['PETEY_REVIEW_FILE'])
def open_review():
    doc = App.openDocument(str(target))
    az,el = math.radians(-65),math.radians(55)
    f = App.Vector(math.cos(el)*math.cos(az),math.cos(el)*math.sin(az),math.sin(el))
    right = App.Vector(-math.sin(az),math.cos(az),0)
    Gui.activeDocument().activeView().setCameraOrientation(App.Rotation(right,f.cross(right),f,'ZXY').Q)
    Gui.activeDocument().activeView().fitAll()
    Gui.getMainWindow().show()
    Gui.getMainWindow().raise_()
    Gui.getMainWindow().activateWindow()
    Gui.updateGui()
    Gui.activeDocument().activeView().saveImage(str(target.parent/'FreeCAD_Open_Review.png'),1400,1000,'White')
    (target.parent/'validation/freecad_opened.json').write_text(json.dumps({
        'file': str(target), 'document': doc.Name,
        'objects': len(doc.Objects), 'rear_grain_view_visible': doc.getObject('Pocket').ViewObject.Visibility,
        'stand_visible': doc.getObject('DeskBase').ViewObject.Visibility,
    },indent=2))
QtCore.QTimer.singleShot(1500,open_review)
