"""Draw true-scale 2D cross-sections of the enclosure parts (and the board) as PNGs.

    python tools/section.py x=13.5 "y=-44,-38" "z=-26,-10" out/sec_finger.png
    python tools/section.py y=41.4 ...     (plane normal to Y)

The first argument picks the cutting plane; the next two are the window along the
plane's two in-plane axes; 25 px per mm.
"""
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw
from build123d import Plane, Pos, Box

here = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(here))
import petey_case as pc  # noqa: E402

COLORS = {'carrier': (110, 110, 118), 'badge_shell': (160, 160, 168), 'badge_door': (80, 80, 88),
          'badge_logo': (235, 235, 225), 'desk_stand': (130, 120, 110), 'board': (59, 95, 138),
          'battery': (190, 200, 150), 'speaker': (200, 150, 90), 'inner_cover': (95, 95, 140),
          'event_case': (176, 120, 80), 'battery_holder': (160, 160, 168), 'battery_lid': (80, 80, 120), 'event_cover': (58, 99, 184)}


def slab_section(solid, axis, v, lo, hi):
    """Faces of `solid` lying in the plane axis=v, as lists of 2D polygons (outer, holes)."""
    t = 0.004
    big = 400
    box = {'x': Pos(v, 0, 0) * Box(t, big, big), 'y': Pos(0, v, 0) * Box(big, t, big),
           'z': Pos(0, 0, v) * Box(big, big, t)}[axis]
    cut = solid & box
    if cut is None:
        return []
    idx = {'x': (1, 2), 'y': (0, 2), 'z': (0, 1)}[axis]
    polys = []
    for f in cut.faces():
        n = f.normal_at()
        comp = {'x': abs(n.X), 'y': abs(n.Y), 'z': abs(n.Z)}[axis]
        if comp < 0.99:
            continue
        c = f.center()
        if (c.X, c.Y, c.Z)[{'x': 0, 'y': 1, 'z': 2}[axis]] < v:     # keep one side of the slab
            continue
        def pts(w):
            out = []
            for e in w.edges():
                for s in np.linspace(0, 1, 12):
                    p = e @ s
                    out.append(((p.X, p.Y, p.Z)[idx[0]], (p.X, p.Y, p.Z)[idx[1]]))
            return out
        polys.append((pts(f.outer_wire()), [pts(w) for w in f.inner_wires()]))
    return polys


def main():
    plane = sys.argv[1]
    axis, v = plane.split('=')[0], float(plane.split('=')[1])
    u0, u1 = map(float, sys.argv[2].split('=')[1].split(','))
    w0, w1 = map(float, sys.argv[3].split('=')[1].split(','))
    out = Path(sys.argv[4])
    names = sys.argv[5].split(',') if len(sys.argv) > 5 else ['carrier', 'badge_shell', 'badge_door', 'badge_logo', 'board']
    p = pc.P()
    solids = {}
    for n in names:
        if n == 'board':
            solids[n] = pc.board_solids()
        elif n == 'battery':
            solids[n] = [pc.battery_model(p, p.back_z)]
        elif n == 'speaker':
            solids[n] = [pc.speaker_model(p)]
        else:
            solids[n] = [getattr(pc, n)(p)]
    s = 25
    W, H = int((u1 - u0) * s), int((w1 - w0) * s)
    img = Image.new('RGB', (W, H), (245, 244, 240))
    d = ImageDraw.Draw(img)
    def tr(pt):
        return ((pt[0] - u0) * s, (w1 - pt[1]) * s)
    for n, lst in solids.items():
        for sol in lst:
            bb = sol.bounding_box()
            lo = (bb.min.X, bb.min.Y, bb.min.Z)[{'x': 0, 'y': 1, 'z': 2}[axis]]
            hi = (bb.max.X, bb.max.Y, bb.max.Z)[{'x': 0, 'y': 1, 'z': 2}[axis]]
            if not (lo - 0.01 <= v <= hi + 0.01):
                continue
            for outer, holes in slab_section(sol, axis, v, u0, u1):
                d.polygon([tr(q) for q in outer], fill=COLORS.get(n, (120, 120, 120)), outline=(20, 20, 20))
                for h in holes:
                    d.polygon([tr(q) for q in h], fill=(245, 244, 240), outline=(20, 20, 20))
    # 1 mm grid ticks along the border
    for i in range(int(u0), int(u1) + 1):
        x = (i - u0) * s
        d.line([(x, 0), (x, 6 if i % 5 else 14)], fill=(0, 0, 0))
    for j in range(int(w0), int(w1) + 1):
        y = (w1 - j) * s
        d.line([(0, y), (6 if j % 5 else 14, y)], fill=(0, 0, 0))
    d.text((18, 4), f'{plane}  window {sys.argv[2]} {sys.argv[3]}  (ticks 1 mm)', fill=(0, 0, 0))
    img.save(out)
    print('wrote', out, img.size)


if __name__ == '__main__':
    main()
