"""Export assembled views as STEP for FreeCAD: badge upright and desk on its base.

Each file holds the printed parts, the battery and speaker placeholders, and a light
board model (Waveshare's glass/LCD solid plus blocks for the components), placed the
way the device is used, with Z up and resting on Z = 0.
"""
import math
import sys
from pathlib import Path

from build123d import Box, Compound, Pos, Rot, export_step, import_step

here = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(here))
import petey_case as pc  # noqa: E402


def board_display():
    solids = pc.board_solids()
    glass = max(solids, key=lambda s: s.volume)
    out = [glass]
    for s in solids:
        if s is glass or s.volume <= 4.0:
            continue
        b = s.bounding_box()
        out.append(s if s.volume > 3000 else Pos(b.center()) * Box(b.size.X, b.size.Y, b.size.Z))
    return out


def on_floor(shapes, pose):
    placed = [pose * s for s in shapes]
    z0 = min(s.bounding_box().min.Z for s in placed)
    return [pc.baked(Pos(0, 0, -z0) * s) for s in placed]


def main():
    p = pc.P()
    k = pc.keepouts(p)
    board = board_display()
    carrier = pc.carrier(p)
    # Base case: carrier, battery holder and lid. Event mode adds the event box and colour cover.
    base = [carrier, pc.battery_holder(p), pc.battery_lid(p), k['battery'], pc.speaker_model(p)]
    event = base + [pc.event_case(p), pc.event_cover(p), pc.event_logo(p)]
    desk = base + [pc.desk_stand(p)]
    out = pc.OUT
    export_step(Compound(children=on_floor(event + board, Rot(90, 0, 0))), out / 'assembly_badge.step')
    export_step(Compound(children=on_floor(desk + board, Rot(0, 90 - p.tilt, 0))), out / 'assembly_desk.step')
    print('wrote assembly_badge.step (event mode, hanging), assembly_desk.step')


if __name__ == '__main__':
    main()
