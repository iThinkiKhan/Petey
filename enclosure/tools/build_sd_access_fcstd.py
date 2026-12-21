"""Build the front-only SD revision in FreeCADCmd; restore complete GUI material assets."""
from pathlib import Path
import os,json,zipfile,xml.etree.ElementTree as ET,traceback
import FreeCAD as App
import Part
BASE=Path(os.environ['SD_REPAIR_DIR'])
SOURCE=Path(os.environ.get('SD_SOURCE_CASE',str(BASE/'source/previous_case.FCStd')))
GUI_SOURCE=Path(os.environ.get('SD_GUI_SOURCE',str(BASE/'source/gui_layout_template.zip')))
def run():
    with zipfile.ZipFile(GUI_SOURCE) as z:
        root=ET.fromstring(z.read('GuiDocument.xml'))
        refs={n.attrib['file'] for n in root.iter() if n.attrib.get('file')}
        assets={n:z.read(n) for n in refs}
        template=z.read('GuiDocument.xml')
    (BASE/'source').mkdir(exist_ok=True)
    with zipfile.ZipFile(BASE/'source/gui_layout_template.zip','w',zipfile.ZIP_DEFLATED) as z:
        z.writestr('GuiDocument.xml',template)
        for n,data in assets.items():z.writestr(n,data)
    for vp in root.findall('./ViewProviderData/ViewProvider'):
        name=vp.attrib.get('name')
        if name in ('FrameReview','BatteryReview','RepairedFrame','BATReference','RTCReference','BATCutZone','WallTrimZone','GPIOCutZone'):
            prop=vp.find('./Properties/Property[@name="Visibility"]/Bool')
            if prop is not None:prop.set('value','true' if name in ('FrameReview','RepairedFrame') else 'false')
    doc=App.openDocument(str(SOURCE))
    frame=Part.read(str(BASE/'STEP/frame_repair.step'))
    before_back=doc.RepairedBack.Shape.Volume
    doc.RepairedFrame.Shape=frame
    doc.RepairedFrame.Label='Front frame - straight-sided SD finger recess; rear unchanged'
    doc.FrameReview.Label='Front frame - SD access from front lip'
    doc.FrameReview.Visibility=True;doc.BatteryReview.Visibility=False
    doc.Label='Petey P4 - front-only SD finger recess'
    doc.ReadFirst.addProperty('App::PropertyString','SDAccess','Repair notes')
    doc.ReadFirst.SDAccess='Front frame only: 16 mm wide straight-sided recess from screen-side front lip into the existing wide SD recess. Same outer-recess depth; inner screen-support land retained. Rear case unchanged. Actual finger reach/card release feel untested.'
    doc.ReadFirst.Buttons='Print THREE 03_key_long_stem_print3.stl replacements for original buttons. Outer stems +1 mm: 1.5 mm nominal outside projection, 0.85 mm after modeled 0.65 mm press. Collar and contact pin unchanged. CAD checked, physical fit untested.'
    doc.ReadFirst.Scope='Front frame has straight-sided SD access. Replace original keys with the included long-key STL (print 3). Reuse rear, stand and plaque. Rear GPIO, 4 mm battery lead return and tab-free rim stay unchanged.'
    doc.ReadFirst.setEditorMode('SDAccess',1)
    doc.recompute()
    target=BASE/'Petey_P4_SD_Finger_Access.FCStd'
    doc.saveAs(str(target));App.closeDocument(doc.Name)
    with zipfile.ZipFile(target) as z:entries={n:z.read(n) for n in z.namelist()}
    entries.update(assets);entries['GuiDocument.xml']=ET.tostring(root,encoding='utf-8',xml_declaration=True)
    temp=target.with_suffix('.layout.tmp')
    with zipfile.ZipFile(temp,'w',zipfile.ZIP_DEFLATED) as z:
        for n,data in entries.items():z.writestr(n,data)
    os.replace(temp,target)
    check=App.openDocument(str(target))
    assert check.RepairedFrame.Shape.isValid()
    assert abs(check.RepairedFrame.Shape.Volume-frame.Volume)<1e-6
    assert abs(check.RepairedBack.Shape.Volume-before_back)<1e-6
    assert check.FrameReview.Visibility and not check.BatteryReview.Visibility
    with zipfile.ZipFile(target) as z:assert all(n in z.namelist() for n in refs)
    App.closeDocument(check.Name)
    (BASE/'validation/freecad_sd_checks.json').write_text(json.dumps({'passed':True,
        'frame_reopens_and_matches_step':True,'rear_shape_unchanged':True,
        'front_frame_visible_by_default':True,'gui_material_assets_complete':True,
        'material_asset_count':len(refs)},indent=2))
try:run()
except Exception:
    (BASE/'validation/freecad_sd_error.txt').write_text(traceback.format_exc())
    raise
