"""Read native fit command identifiers in an isolated FreeCAD instance."""
import FreeCADGui as Gui
from PySide import QtCore,QtGui
print('FIT_COMMANDS', [c for c in Gui.listCommands() if 'View' in c and ('Fit' in c or 'Sel' in c)], flush=True)
QtCore.QTimer.singleShot(500,QtGui.QApplication.instance().quit)
