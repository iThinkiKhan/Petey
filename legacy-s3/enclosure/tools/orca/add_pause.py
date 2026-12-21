"""Add a custom G-code colour-change block to plate 1 of an OrcaSlicer project 3MF.

    python3 add_pause.py project.3mf <top_z>

The block runs before the layer whose top is <top_z>. It lifts and parks the nozzle, pauses
the job in OctoPrint (@pause is handled by OctoPrint, not the printer), and after Resume
puts the nozzle back at the same height.
"""
import shutil
import sys
import zipfile
from xml.sax.saxutils import quoteattr

path, top_z = sys.argv[1], float(sys.argv[2])
BLOCK = '\n'.join([
    '; Petey colour change: black below this layer, white from here up',
    'G91',
    'G1 Z10 F900          ; lift',
    'G90',
    'G1 X5 Y200 F6000     ; park at the left edge, clear of the parts',
    '@pause               ; OctoPrint pauses: swap to white, purge, then Resume',
    'G91',
    'G1 Z-10 F900         ; back down to the same height',
    'G90',
])
xml = ('<?xml version="1.0" encoding="utf-8"?>\n<custom_gcodes_per_layer>\n<plate>\n<plate_info id="1"/>\n'
       '<layer top_z="%s" type="4" extruder="1" color="" extra=%s gcode=%s/>\n'
       '<mode value="SingleExtruder"/>\n</plate>\n</custom_gcodes_per_layer>\n'
       % (('%.3f' % top_z).rstrip('0').rstrip('.'), quoteattr(BLOCK), quoteattr(BLOCK)))
tmp = path + '.tmp'
with zipfile.ZipFile(path) as src, zipfile.ZipFile(tmp, 'w', zipfile.ZIP_DEFLATED) as dst:
    for item in src.infolist():
        if item.filename != 'Metadata/custom_gcode_per_layer.xml':
            dst.writestr(item, src.read(item.filename))
    dst.writestr('Metadata/custom_gcode_per_layer.xml', xml)
shutil.move(tmp, path)
print('added pause before the layer ending at', top_z)
