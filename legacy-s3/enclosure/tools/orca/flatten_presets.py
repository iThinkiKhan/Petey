"""Resolve Orca presets through their "inherits" chain into standalone JSON the CLI can use.

    python3 flatten_presets.py <out_dir> <machine.json> <process.json> <filament.json>

Looks parents up by "name" in Orca's installed system profiles; the child always wins.
Jim's own preset files are only read.
"""
import glob
import json
import os
import sys

SYS = '/var/lib/flatpak/app/com.orcaslicer.OrcaSlicer/current/active/files/share/OrcaSlicer/profiles'
USER = os.path.expanduser('~/.var/app/com.orcaslicer.OrcaSlicer/config/OrcaSlicer/user/default')

index = {}
for path in glob.glob(SYS + '/**/*.json', recursive=True) + glob.glob(USER + '/**/*.json', recursive=True):
    try:
        d = json.load(open(path))
    except Exception:
        continue
    if isinstance(d, dict) and 'name' in d:
        kind = path.split('/')[-2]
        index.setdefault((kind, d['name']), path)


def resolve(path, kind, depth=0):
    d = json.load(open(path))
    parent = d.get('inherits')
    if parent:
        ppath = index.get((kind, parent))
        if ppath is None:
            raise SystemExit('parent %r of %s not found' % (parent, path))
        base = resolve(ppath, kind, depth + 1)
        base.update(d)
        d = base
    return d


out = sys.argv[1]
for src, kind in zip(sys.argv[2:5], ('machine', 'process', 'filament')):
    parent = json.load(open(src)).get('inherits')
    d = resolve(src, kind)
    # every value is resolved; the parent name stays so Orca's compatibility checks pass
    if parent:
        d['inherits'] = parent
    else:
        d.pop('inherits', None)
    # Keep credentials out of project files: Orca keeps the key in Jim's own printer preset.
    for secret in ('printhost_apikey', 'printhost_password', 'printhost_user', 'printhost_cafile'):
        d.pop(secret, None)
    # The EnderNeo SAFE preset says 235 x 235; the Ender-3 Neo's real bed is 220 x 220.
    if kind == 'machine':
        d['printable_area'] = ['0x0', '220x0', '220x220', '0x220']
    d['from'] = 'User'
    d['type'] = kind
    json.dump(d, open(os.path.join(out, kind + '.json'), 'w'), indent=1)
    keys = ('layer_gcode', 'use_relative_e_distances', 'retraction_length', 'printable_area') if kind == 'machine' \
        else ('layer_height', 'wall_loops', 'enable_support', 'sparse_infill_density', 'elefant_foot_compensation') \
        if kind == 'process' else ('nozzle_temperature', 'hot_plate_temp', 'filament_type')
    print(kind, d.get('name'), {k: d.get(k) for k in keys})
