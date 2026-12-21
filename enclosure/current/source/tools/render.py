"""Draw labelled overview pictures of the P4 case with a small numpy z-buffer renderer.

    .venv/Scripts/python.exe tools/render.py
"""
import math
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import petey_p4_case as pc  # noqa: E402
from build123d import Pos, Rot  # noqa: E402


def mesh(shape, tol=0.06):
    v, t = shape.tessellate(tol, 0.3)
    return np.array([(p.X, p.Y, p.Z) for p in v], dtype=np.float64), np.array(t, dtype=np.int64)


def view_basis(az, el):
    """Camera looks from azimuth az (degrees, from +X toward +Y) and elevation el toward the origin."""
    a, e = math.radians(az), math.radians(el)
    f = np.array([math.cos(e) * math.cos(a), math.cos(e) * math.sin(a), math.sin(e)])   # toward the camera
    r = np.cross([0, 0, 1], f)
    r /= np.linalg.norm(r)
    u = np.cross(f, r)
    return r, u, f


def render(items, az, el, scale=6.0, pad=14, bg=(250, 250, 248), viewport=None):
    """items: list of (shape, rgb). Returns a PIL image."""
    r, u, f = view_basis(az, el)
    light = np.array([0.35, 0.45, 0.82])
    light = (light[0] * r + light[1] * u + light[2] * f)
    light /= np.linalg.norm(light)
    meshes = []
    lo, hi = np.array([1e9, 1e9]), np.array([-1e9, -1e9])
    for shape, col in items:
        v, t = mesh(shape)
        p = np.stack([v @ r, v @ u, v @ f], axis=1)
        lo, hi = np.minimum(lo, p[:, :2].min(0)), np.maximum(hi, p[:, :2].max(0))
        meshes.append((v, t, p, col))
    if viewport is not None:
        # Fixed projected bounds keep comparison panels at the same origin.
        lo,hi=np.array(viewport[0],dtype=float),np.array(viewport[1],dtype=float)
        assert np.all(hi>lo)
    w, h = int((hi[0] - lo[0]) * scale) + 2 * pad, int((hi[1] - lo[1]) * scale) + 2 * pad
    zbuf = np.full((h, w), -1e9)
    img = np.empty((h, w, 3), dtype=np.float64)
    img[:] = bg
    for v, t, p, col in meshes:
        sx = (p[:, 0] - lo[0]) * scale + pad
        sy = h - ((p[:, 1] - lo[1]) * scale + pad)
        tri = v[t]
        nrm = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0])
        ln = np.linalg.norm(nrm, axis=1)
        ln[ln == 0] = 1
        nrm = nrm / ln[:, None]
        facing = nrm @ f
        shade = 0.42 + 0.58 * np.clip(nrm @ light, 0, 1)
        for i in np.nonzero(facing > 1e-6)[0]:
            a, b, c = t[i]
            x0, y0, x1, y1, x2, y2 = sx[a], sy[a], sx[b], sy[b], sx[c], sy[c]
            xa, xb = max(int(min(x0, x1, x2)), 0), min(int(max(x0, x1, x2)) + 1, w - 1)
            ya, yb = max(int(min(y0, y1, y2)), 0), min(int(max(y0, y1, y2)) + 1, h - 1)
            if xa > xb or ya > yb:
                continue
            den = (y1 - y2) * (x0 - x2) + (x2 - x1) * (y0 - y2)
            if abs(den) < 1e-12:
                continue
            gx, gy = np.meshgrid(np.arange(xa, xb + 1) + 0.5, np.arange(ya, yb + 1) + 0.5)
            l0 = ((y1 - y2) * (gx - x2) + (x2 - x1) * (gy - y2)) / den
            l1 = ((y2 - y0) * (gx - x2) + (x0 - x2) * (gy - y2)) / den
            l2 = 1 - l0 - l1
            z = l0 * p[a, 2] + l1 * p[b, 2] + l2 * p[c, 2]
            sub = zbuf[ya:yb + 1, xa:xb + 1]
            m = (l0 >= -1e-6) & (l1 >= -1e-6) & (l2 >= -1e-6) & (z > sub)
            sub[m] = z[m]
            img[ya:yb + 1, xa:xb + 1][m] = np.array(col) * shade[i]
    # outline: darken where depth jumps
    d = zbuf.copy()
    d[d < -1e8] = d[d > -1e8].min() - 30
    edge = np.zeros_like(d, dtype=bool)
    edge[:-1, :] |= np.abs(d[1:, :] - d[:-1, :]) > 0.7
    edge[:, :-1] |= np.abs(d[:, 1:] - d[:, :-1]) > 0.7
    img[edge] *= 0.35
    return Image.fromarray(np.clip(img, 0, 255).astype(np.uint8))


def font(size):
    for name in ('arialbd.ttf', 'arial.ttf', 'DejaVuSans.ttf'):
        try:
            return ImageFont.truetype(name, size)
        except OSError:
            pass
    return ImageFont.load_default()


def panel(im, title, notes=(), width=None):
    """Put a title above and note lines below a rendered view."""
    f1, f2 = font(26), font(19)
    width = max(width or 0, im.width, 40 + max([int(f1.getlength(title))] + [int(f2.getlength(n)) for n in notes]))
    top, bottom = 46, 12 + 26 * len(notes)
    out = Image.new('RGB', (width, im.height + top + bottom), (250, 250, 248))
    out.paste(im, ((width - im.width) // 2, top))
    dr = ImageDraw.Draw(out)
    dr.text((14, 8), title, font=f1, fill=(20, 20, 20))
    for i, n in enumerate(notes):
        dr.text((14, im.height + top + 4 + 26 * i), n, font=f2, fill=(50, 50, 50))
    return out


def grid(panels, cols, gap=18):
    rows = [panels[i:i + cols] for i in range(0, len(panels), cols)]
    w = max(sum(p.width for p in row) + gap * (len(row) - 1) for row in rows)
    h = sum(max(p.height for p in row) for row in rows) + gap * (len(rows) - 1)
    out = Image.new('RGB', (w + 2 * gap, h + 2 * gap), (250, 250, 248))
    y = gap
    for row in rows:
        x = gap
        for p in row:
            out.paste(p, (x, y))
            x += p.width + gap
        y += max(p.height for p in row) + gap
    return out


FRAME, BACK, KEYC, STAND, GRIP = (236, 150, 40), (70, 110, 190), (230, 60, 60), (120, 170, 110), (150, 110, 190)
GLASS, LCD, PCB, PARTS, CELL = (40, 40, 46), (150, 150, 155), (40, 120, 70), (205, 205, 205), (190, 190, 200)


def main():
    parts = pc.build()
    glass, lcd, pcb, blocks = pc.board_models()
    board = [(glass, GLASS), (lcd, LCD), (pcb, PCB)] + [(b, PARTS) for b in blocks]
    keys = [Pos(0, ky, 0) * parts['key'] for ky in pc.KEY_Y]
    case = [(parts['frame'], FRAME), (parts['back'], BACK)] + [(k, KEYC) for k in keys] + [(glass, GLASS)]
    cell = pc.battery_model()

    def moved(items, pose):
        return [(pose * s, c) for s, c in items]

    out = pc.OUT
    # 1. overview sheet
    exploded = ([(Pos(0, 0, 34) * glass, GLASS), (Pos(0, 0, 34) * lcd, LCD), (Pos(0, 0, 34) * pcb, PCB)]
                + [(Pos(0, 0, 34) * b, PARTS) for b in blocks]
                + [(parts['frame'], FRAME)] + [(Pos(-14, 0, 0) * k, KEYC) for k in keys]
                + [(Pos(0, 0, -26) * cell, CELL), (Pos(0, 0, -52) * parts['back'], BACK)])
    p1 = panel(render(exploded, -62, 24, 4.6), '1. Exploded: screen + board, frame, battery, back',
               ['Orange frame: glass drops in from the front, 4 x M2.5 screws into the board standoffs.',
                'Blue back: holds the 3000 mAh cell and the speaker, 4 x M2x16 into inserts in the frame.',
                'Red: three loose button plungers.'])
    p2 = panel(render(case, -118, 28, 6.0), '2. Assembled, front (keys + microSD edge)',
               ['71.4 x 119 x 26 mm. Rim stands 0.4 mm proud of the glass.',
                'Left edge here: 3 buttons, microSD slot with finger scoop, mic port.'])
    rear = [(Rot(0, 180, 0) * s, c) for s, c in case]
    p3 = panel(render(rear, -62, 30, 6.0), '3. Assembled, back',
               ['Speaker grill slots at the USB end, 4 case screws in the corners.'])
    end = panel(render(case, 90, 8, 7.0), '4. USB end', ['Two USB-C openings, sized for the plug boot.'])
    side = panel(render(case, 180, 6, 6.0), '5. Button edge', ['Buttons (red), microSD scoop, mic slot (right).'])
    grid([p1, p2, p3, end, side], 2).save(out / 'p4_case_overview.png')

    # 2. modes sheet
    on_stand = moved(case, pc.case_on_stand()) + [(parts['stand'], STAND)]
    m1 = panel(render(on_stand, -125, 18, 5.0), 'Desk: case drops into the stand',
               ['Landscape, leaning back 20 degrees. USB ends stay clear at both sides.'])
    m1b = panel(render(on_stand, 55, 22, 5.0), 'Desk, from behind', ['Narrow back rest leaves the speaker grill open.'])
    grips = [(parts['grip'], GRIP), (Rot(0, 0, 180) * parts['grip'], GRIP)]
    land = Rot(0, 0, 90)
    m2 = panel(render(moved(case + grips, land), -100, 38, 5.0), 'Controller: a grip slides over each end',
               ['Two identical grips. Screen, buttons, microSD, mics and both USB ports stay open.'])
    m3 = panel(render(moved([(Rot(0, 180, 0) * s, c) for s, c in case + grips], land), -80, 35, 5.0),
               'Controller, back', ['Palm humps; the gap in the hump is the sound channel over the grill.'])
    m4 = panel(render(moved(case, land), -100, 38, 5.0), 'Pocket: the bare case', ['71.4 x 119 x 26 mm.'])
    grid([m4, m1, m1b, m2, m3], 2).save(out / 'p4_case_modes.png')

    # 3. inside views
    inside_frame = panel(render([(parts['frame'], FRAME)], -62, 50, 6.0), 'Frame, from the front (as printed)',
                         ['Glass ledge, standoff pads, header pocket, battery and speaker plug windows.'])
    inside_back = panel(render([(parts['back'], BACK), (cell, CELL)], -62, 50, 6.0), 'Back, open side up (as printed)',
                        ['Cell inside its fence, wire end toward the far corner; speaker goes over the grill slots.'])
    grip_print = panel(render([(pc.print_orient('grip', parts['grip']), GRIP)], -55, 30, 6.0), 'Grip as printed',
                       ['End cap on the bed, no supports.'])
    stand_print = panel(render([(parts['stand'], STAND)], -125, 25, 5.0), 'Stand as printed', ['Base on the bed.'])
    grid([inside_frame, inside_back, grip_print, stand_print], 2).save(out / 'p4_case_parts.png')
    print('wrote', [p.name for p in out.glob('p4_case_*.png')])


if __name__ == '__main__':
    # Keep the original entry point useful as the current enclosure evolves.
    import render_daily
