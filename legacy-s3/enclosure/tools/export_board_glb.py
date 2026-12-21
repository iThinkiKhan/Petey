"""Export Waveshare's board STEP as two light GLBs for the enclosure viewer:
board_glass.glb (cover glass + LCD) and board.glb (PCB and the larger parts)."""
from pathlib import Path
from build123d import import_step, export_gltf, Compound
here = Path(__file__).resolve().parents[1]
src = here.parents[1] / 'references' / 'waveshare-3.5b' / 'drawings' / 'ESP32-S3-Touch-LCD-3.5B.stp'
shape = import_step(src)
solids = [s for s in shape.solids() if abs(s.bounding_box().min.Z + 12.3) > 0.05]   # no camera fitted
glass = max(solids, key=lambda s: s.volume)
# PCB and spacer keep their shape; components become their bounding blocks.
from build123d import Box, Pos
def block(s):
    b = s.bounding_box()
    if s.volume > 3000:
        return s
    return Pos(b.center().X, b.center().Y, b.center().Z) * Box(b.size.X, b.size.Y, b.size.Z)
rest = [block(s) for s in solids if s is not glass and s.volume > 4.0]
export_gltf(glass, here / 'out' / 'board_glass.glb', binary=True, linear_deflection=0.05, angular_deflection=0.3)
export_gltf(Compound(rest), here / 'out' / 'board.glb', binary=True, linear_deflection=0.1, angular_deflection=0.8)
print('ok', len(rest))
