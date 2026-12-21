"""Give one object in an OrcaSlicer project 3MF its own value for a process setting.

    python3 object_setting.py project.3mf "<object name>" <key> <value>

The same as right-clicking the object in Orca and adding the setting to it.
"""
import shutil
import sys
import xml.etree.ElementTree as ET
import zipfile

path, name, key, value = sys.argv[1:5]
CFG = 'Metadata/model_settings.config'
with zipfile.ZipFile(path) as z:
    entries = {i.filename: z.read(i.filename) for i in z.infolist()}
root = ET.fromstring(entries[CFG])
found = 0
for obj in root.findall('object'):
    names = [m.get('value') for m in obj.findall('metadata') if m.get('key') == 'name']
    if name not in names:
        continue
    for m in obj.findall('metadata'):
        if m.get('key') == key:
            obj.remove(m)
    obj.insert(1, ET.Element('metadata', key=key, value=value))
    found += 1
if found != 1:
    raise SystemExit('expected one object named %r, found %d' % (name, found))
entries[CFG] = b'<?xml version="1.0" encoding="UTF-8"?>\n' + ET.tostring(root)
tmp = path + '.tmp'
with zipfile.ZipFile(tmp, 'w', zipfile.ZIP_DEFLATED) as dst:
    for n, data in entries.items():
        dst.writestr(n, data)
shutil.move(tmp, path)
print('%s: %s = %s' % (name, key, value))
