"""Extract the P2 display connector in the case frame from Waveshare's STEP."""
from pathlib import Path
import json
from build123d import import_step, export_brep, Compound
root = Path(__file__).resolve().parents[3]
print('Reading vendor STEP', flush=True)
model = import_step(root / 'references/waveshare-p4-4.3/drawings/ESP32-P4-WIFI6-Touch-LCD-4.3.stp')
print('STEP read; finding PCB and P2', flush=True)
pcb = next(s for s in model.children if 'PCB_ASM' in s.label)
p2 = next(s for s in pcb.children if s.label == 'P2_ASM')
world = (model.location * pcb.location) * Compound(p2.wrapped)
b = world.bounding_box()
row = {'part': 'P2_ASM', 'bbox': [b.min.X,b.max.X,b.min.Y,b.max.Y,b.min.Z,b.max.Z]}
here = Path(__file__).resolve().parents[1]
export_brep(world, here / 'display_connector.brep')
(here / 'out/daily_v2/display_connector_bbox.json').write_text(json.dumps(row,indent=2))
print(row, flush=True)
