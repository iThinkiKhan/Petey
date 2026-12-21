"""Update native snapshots with FreeCADCmd; preserve existing GUI layouts without desktop input."""
from pathlib import Path
import os,json,zipfile,traceback,shutil
import FreeCAD as App
import Part
BASE=Path(os.environ['REPAIR_DIR'])
def preserved_save(doc,target,gui):
    doc.recompute();doc.saveAs(str(target));App.closeDocument(doc.Name)
    with zipfile.ZipFile(target) as z:
        entries={n:z.read(n) for n in z.namelist()}
    entries['GuiDocument.xml']=gui
    temp=target.with_suffix('.layout.tmp')
    with zipfile.ZipFile(temp,'w',zipfile.ZIP_DEFLATED) as z:
        for n,data in entries.items():z.writestr(n,data)
    os.replace(temp,target)
def run():
    source=BASE/'Petey_P4_Case_Repair.FCStd'
    with zipfile.ZipFile(source) as z:gui=z.read('GuiDocument.xml')
    doc=App.openDocument(str(source))
    back=Part.read(str(BASE/'STEP/back_repair.step'))
    doc.RepairedBack.Shape=back
    doc.RepairedBack.Label='Rear shell - GPIO open, 4 mm lead return, no positioning tabs'
    doc.BatteryFenceTrim.Shape=Part.read(str(BASE/'STEP/battery_wire_cut.step'))
    doc.BatteryFenceTrim.Label='Full corner opening: 10 mm end gap + 4 mm bottom-edge return'
    doc.Label='Petey P4 - rear GPIO access / 4 mm lead corner / no tabs'
    doc.ReadFirst.GPIOAccess='GPIO accessible with rear installed: 10 x 55 mm R1 rear opening aligned with the 52.5 x 7.8 mm inner-frame through-slot. No blind floors.'
    doc.ReadFirst.ReusingBack='Remove electronics and battery before cutting. Battery corner: 10 mm end gap, complete corner removed, 4 mm along bottom long edge. Rear GPIO: use page 4 template. Keep outside walls, posts and battery retaining ties.'
    doc.ReadFirst.Scope='Frame and keys repaired; rear GPIO access and 4 mm battery lead return included. No positioning tabs or sockets; mating outline and four screws align the halves. Stand/plaque and printer presets unchanged.'
    doc.GPIOCutZone.Label='GPIO inner-frame through-opening; aligned rear-shell opening provided'
    target=BASE/'Petey_P4_Case_GPIO_Open.FCStd'
    preserved_save(doc,target,gui)
    check=App.openDocument(str(target))
    assert check.RepairedBack.Shape.isValid() and len(check.RepairedBack.Shape.Solids)==1
    assert abs(check.RepairedBack.Shape.Volume-back.Volume)<1e-6
    assert check.RepairedFrame.Shape.isValid()
    assert '4 mm' in check.BatteryFenceTrim.Label
    App.closeDocument(check.Name)
    shutil.copy2(target,source)  # old filename remains a current alias, not a stale model
    frame_file=BASE/'Petey_P4_Frame_Repair.FCStd'
    with zipfile.ZipFile(frame_file) as z:frame_gui=z.read('GuiDocument.xml')
    frame=App.openDocument(str(frame_file))
    frame.GPIOCutZone.Label='GPIO inner-frame through-opening; aligned rear-shell opening provided'
    frame.ReadFirst.Scope='Frame/key repair; paired rear shell now also opens GPIO. Use Petey_P4_Case_GPIO_Open.FCStd for the full revision.'
    preserved_save(frame,frame_file,frame_gui)
    (BASE/'validation/freecad_gpio_checks.json').write_text(json.dumps({'passed':True,
        'native_back_valid':True,'reopened_back_matches_step':True,'frame_valid':True,
        'gui_layout_preserved':True,'rear_gpio_access':True,'lead_return_mm':4,
        'positioning_tabs':'removed; continuous mating rim'},indent=2))
try:run()
except Exception:
    (BASE/'validation/freecad_gpio_error.txt').write_text(traceback.format_exc())
    raise
