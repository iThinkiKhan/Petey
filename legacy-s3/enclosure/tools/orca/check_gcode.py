"""Check a sliced Petey plate before it goes to the printer.

    python3 check_gcode.py plate.gcode [pause_top_z]

Runs Jim's start-G-code safety check, prints Orca's time and filament estimates and the
layer heights used, and, given pause_top_z, confirms the @pause lands right before the layer
whose top is that height. Exits non-zero if anything is wrong.
"""
import re
import subprocess
import sys
from pathlib import Path

path = Path(sys.argv[1])
pause_z = float(sys.argv[2]) if len(sys.argv) > 2 else None
text = path.read_text(errors='ignore')
ok = True

guard = subprocess.run(['/usr/bin/python3', str(Path.home() / 'bin/check-ender3-start.py'), str(path)],
                       capture_output=True, text=True)
print(guard.stdout.strip())
ok &= guard.returncode == 0

for key in ('estimated printing time (normal mode)', 'filament used [g]', 'filament used [mm]'):
    m = re.search(r'^; %s = (.+)$' % re.escape(key), text, re.M)
    print('%s: %s' % (key, m.group(1) if m else '?'))
for key in ('layer_height', 'initial_layer_print_height', 'enable_support', 'printer_settings_id'):
    m = re.search(r'^; %s = (.+)$' % key, text, re.M)
    print('%s = %s' % (key, m.group(1) if m else '?'))

layers = [(float(z), float(h)) for z, h in re.findall(r'^;Z:([\d.]+)\n;HEIGHT:([\d.]+)', text, re.M)]
print('layers %d, first %s, heights used %s' % (len(layers), layers[0] if layers else None,
                                               sorted({h for _, h in layers})))

pauses = [m.start() for m in re.finditer(r'^@pause', text, re.M)]
if pause_z is None:
    if pauses:
        print('UNEXPECTED @pause in a single-colour plate')
        ok = False
else:
    if len(pauses) != 1:
        print('expected exactly one @pause, found %d' % len(pauses))
        ok = False
    else:
        before = text[:pauses[0]]
        z = re.findall(r'^;Z:([\d.]+)', before, re.M)[-1]
        after = re.search(r'^G1 Z([\d.]+)', text[pauses[0]:], re.M)
        print('@pause sits in the layer at Z %s (wanted %.2f)' % (z, pause_z))
        if abs(float(z) - pause_z) > 1e-6:
            ok = False
        # nothing at that layer may print before the pause
        last_layer = before.rfind(';LAYER_CHANGE')
        if re.search(r'^G1 [^\n]*E[\d.]+', before[last_layer:], re.M):
            print('extrusion before the pause on that layer')
            ok = False

print('PLATE CHECK PASSED' if ok else 'PLATE CHECK FAILED')
sys.exit(0 if ok else 1)
