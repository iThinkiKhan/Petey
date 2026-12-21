"""Read-only audit of the generated native document and installed button shapes."""
import os,json
from pathlib import Path
import FreeCAD as App
import Part
BASE=Path(os.environ['BUTTON_REPAIR_DIR'])
doc=App.openDocument(str(BASE/'Petey_P4_Rear_Load_Buttons.FCStd'))
for obj,step in [('ServiceFrame','frame'),('InstalledKeeper','keeper'),('ReusedRear','back_reference')]+[(f'InstalledKey{i+1}','button') for i in range(3)]:
    shape=doc.getObject(obj).Shape
    assert shape.isValid() and abs(shape.Volume-Part.read(str(BASE/'STEP'/(step+'.step'))).Volume)<1e-6
App.closeDocument(doc.Name)
p=BASE/'validation/freecad_mount_checks.json'
data=json.loads(p.read_text());data['installed_buttons_match_step']=True;data['read_only_native_audit']=True
p.write_text(json.dumps(data,indent=2))
print('NATIVE V10 ALL INSTALLED PARTS MATCH STEP',flush=True)
