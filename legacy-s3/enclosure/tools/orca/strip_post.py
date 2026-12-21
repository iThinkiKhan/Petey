"""Copy an OrcaSlicer project 3MF with its post-process scripts removed.

    python3 strip_post.py project.3mf copy.3mf

Orca's command line refuses to slice a project that has post_process set. The project Jim
opens keeps it, so his own slices still run the start-G-code safety check; the verification
slice uses this copy, and check_gcode.py runs that check on its G-code instead.
"""
import json
import sys
import zipfile

src, dst = sys.argv[1:3]
with zipfile.ZipFile(src) as zin, zipfile.ZipFile(dst, 'w', zipfile.ZIP_DEFLATED) as zout:
    for item in zin.infolist():
        data = zin.read(item.filename)
        if item.filename == 'Metadata/project_settings.config':
            cfg = json.loads(data)
            print('post_process in project:', cfg.get('post_process'))
            cfg['post_process'] = []
            data = json.dumps(cfg, indent=4).encode()
        zout.writestr(item, data)
