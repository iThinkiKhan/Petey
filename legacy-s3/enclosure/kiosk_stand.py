"""SOIT event kiosk stand for a bare Galaxy Tab A7 10.4 (SM-T500/T505), landscape.

An open frame, printed upright on its feet with no supports:
  * two side cheeks carry the load from the back rest to the feet;
  * full-width cross members join them: the chin panel (with the badge pocket and the lip),
    the slot floor, a lattice back plate that runs from the table to the top of the rest,
    and a tie bar across the rear feet.
Every cross member rises from the bed or leans at most 25 degrees, so nothing is printed
over air. The only bridges are the slot floor (8.5 mm) and the cable clip roofs (6 mm).

The two-colour SOIT badge presses into the chin. It is built exactly like Petey's badge door
(2.0 mm body, 0.6 mm mark on top), so it shares that door's plate and the @pause at 2.20.

Before the big print, print the fit coupons: the slot, lip, key relief and a badge-pocket
corner from the real geometry, plus one cable clip.

Frame: X runs front-to-back (0 = front foot, + toward the back), Z is up, Y is across the
stand. Along the slope, s runs up the screen and t runs out of it (t < 0 is behind the chin
face).

Run:  .venv/Scripts/python.exe kiosk_stand.py
"""
from __future__ import annotations

import math
import sys
from dataclasses import dataclass

from build123d import (Axis, Box, Circle, Compound, Mesher, Plane, Polygon, Pos, Rectangle, RectangleRounded, Rot,
                       chamfer, export_gltf, export_step, extrude, fillet, mirror, offset)

import petey_case as pc
from petey_case import bx, union, xz_prism

OUT = pc.OUT / 'kiosk'

# Galaxy Tab A7 10.4 (2020 and 2022), Samsung's published size.
TAB_L, TAB_H, TAB_T = 247.6, 157.4, 7.0
TAB_R = 9.0                     # corner radius, for pictures only
TAB_MASS = 0.476                # kg, Wi-Fi

# Filament estimate: PLA, 3 perimeters (1.2 mm) and 5 top/bottom layers at 0.2 (1.0 mm),
# 15 % gyroid. Shell = surface area x 1.2 capped at the volume, the rest at infill density.
PLA_G_MM3, SHELL, INFILL = 1.24e-3, 1.2, 0.15


@dataclass
class K:
    tilt: float = 65.0          # screen angle from the table: steep, for people standing at it
    width: float = 125.0        # stand width; the tablet overhangs ~61 mm each side
    chin: float = 57.0          # slope length from the front foot to the slot floor
    lip: float = 6.0            # lip height above the slot floor (covers 6 of the 10.6 mm bezel)
    panel: float = 4.0          # chin panel and lip thickness
    slot_clear: float = 1.5     # slot is TAB_T + this; flat walls print up to 0.25 fat each side
    rest: float = 100.0         # back rest length above the slot floor (64% of the tablet)
    plate: float = 4.0          # back plate thickness
    floor_t: float = 5.0        # slot floor thickness
    depth: float = 165.0        # front foot to rear foot
    cheek_t: float = 8.0        # side cheek thickness (Y)
    cheek_w: float = 12.0       # side cheek member width, in profile
    cheek_corner_r: float = 6.0     # inside corners of the cheek frame
    gusset: float = 4.0         # 45-degree fillet where each cross member meets a cheek
    cable_boss_r: float = 9.0   # boss over the cable notch in each cheek's foot
    rear_bar: tuple = (20.0, 10.0)  # tie bar across the rear feet: length along X, height
    key_relief: float = 45.0    # slot floor only touches |y| < this, so edge keys are never pressed
    # Lattice in the back plate: diamonds (45-degree roofs print upright without support)
    lattice_a: float = 8.0      # diamond half-diagonal
    lattice_bar: float = 8.0    # bar width between diamonds
    lattice_margin: float = 8.0  # solid border inside the cheeks and around the floor
    # Badge: same construction as Petey's door
    badge_w: float = 62.0
    badge_h: float = 46.0
    badge_r: float = 6.0
    badge_t: float = 2.0
    logo_h: float = 1.05          # 5 layers, same as Petey (layers end at 0.25 + 0.2n)
    mark: float = 56.0          # SOIT mark square size (Petey's door uses 40)
    badge_gap: float = 0.35     # per side, same as Petey's door gap
    badge_s: float = 29.0       # badge centre, up the chin from the front foot
    boss: float = 2.0           # extra thickness behind the pocket (backing = panel - badge_t + boss)
    # Cable clip through each cheek's foot
    cable_x: float = 68.0       # right under where the USB-C cable drops from the port
    cable_bore: float = 6.0     # takes up to ~5.5 mm cable
    cable_mouth: float = 4.2    # lips a 4-5 mm USB-C cable squeezes past


def frame(k: K):
    a = math.radians(k.tilt)
    u = (math.cos(a), math.sin(a))          # up the screen, in (X, Z)
    n = (-math.sin(a), math.cos(a))         # out of the screen, toward the viewer
    def st(s, t):
        return (s * u[0] + t * n[0], s * u[1] + t * n[1])
    return u, n, st


def slot_geom(k: K):
    t_front = -k.panel                          # lip's inner face
    t_back = t_front - (TAB_T + k.slot_clear)   # back rest face
    return t_front, t_back


def s_at_table(k: K, t):
    """Slope position where the line of constant t meets the table (Z = 0)."""
    a = math.radians(k.tilt)
    return -t * math.cos(a) / math.sin(a)


def profile_points(k: K):
    u, n, st = frame(k)
    tf, tb = slot_geom(k)
    tr = tb - k.cheek_w                         # back of the cheek's rest member
    return {
        'A': (0.0, 0.0),                        # front foot
        'B': st(k.chin + k.lip, 0.0),           # lip top, front
        'C': st(k.chin + k.lip, tf),            # lip top, back
        'D': st(k.chin, tf),                    # slot floor, front
        'E': st(k.chin, tb),                    # slot floor, back
        'G': st(k.chin + k.rest, tb),           # top of the rest, face
        'H': st(k.chin + k.rest, tr),           # top of the rest, back
        'R': (k.depth, 0.0),                    # rear foot
    }


def outline(k: K):
    P = profile_points(k)
    return Polygon(*[P[c] for c in 'ABCDEGHR'], align=None), P


def band(k: K, s0, s1, t0, t1):
    """Quad in (X, Z) spanning s0..s1 up the slope and t0..t1 across it."""
    u, n, st = frame(k)
    return Polygon(st(s0, t0), st(s1, t0), st(s1, t1), st(s0, t1), align=None)


def full(face, k: K, inset=0.0):
    hw = k.width / 2 - inset
    return xz_prism(face, -hw, hw)


def cable_section(k: K):
    """Keyhole in (X, Z): lead-in, lips, then a round-topped bore. Open at the bottom."""
    x, b, m = k.cable_x, k.cable_bore / 2, k.cable_mouth / 2
    pts = [(x - m - 0.9, -0.01), (x - m, 0.9), (x - m, 1.6), (x - b, 2.5), (x - b, 3.0)]
    arc = [(x - b * math.cos(i * math.pi / 12), 3.0 + b * math.sin(i * math.pi / 12)) for i in range(1, 12)]
    right = [(2 * x - px, pz) for px, pz in reversed(pts)]
    return Polygon(*(pts + arc + right), align=None)


def badge_plane(k: K, t=0.0):
    """Plane on the chin face at the badge centre: x across (viewer's right), y up the slope."""
    u, n, st = frame(k)
    cx, cz = st(k.badge_s, t)
    return Plane(origin=(cx, 0, cz), x_dir=(0, -1, 0), z_dir=(n[0], 0, n[1]))


def lattice(k: K, s0, s1):
    """Diamond windows through the back plate between s0 and s1."""
    u, n, st = frame(k)
    tf, tb = slot_geom(k)
    a, b = k.lattice_a, k.lattice_bar
    pitch = 2 * a + b * math.sqrt(2)
    y_max = k.width / 2 - k.cheek_t - k.lattice_margin
    half = pitch / 2
    cuts = []
    rows = int((s1 - s0) / half) + 2
    for i in range(-rows, rows + 1):
        sc = (s0 + s1) / 2 + i * half
        if sc - a < s0 or sc + a > s1:
            continue
        cols = int(y_max / half) + 2
        for j in range(-cols, cols + 1):
            if (i + j) % 2:
                continue
            yc = j * half
            if abs(yc) + a > y_max:
                continue
            cx, cz = st(sc, tb - k.plate - 1.0)
            pl = Plane(origin=(cx, yc, cz), x_dir=(0, 1, 0), z_dir=(n[0], 0, n[1]))
            d = Polygon((a, 0), (0, a), (-a, 0), (0, -a), align=None)
            cuts.append(extrude(pl * d, amount=k.plate + 2.0))
    return cuts


def gussets(face, k: K, out):
    """45-degree fillet strips where a full-width member meets each cheek's inside face:
    the member's section grown by `gusset`, extruded `gusset` inboard while tapering back to
    the section. Clipped to the stand outline, so none reach into the tablet slot."""
    g = k.gusset
    yi = k.width / 2 - k.cheek_t
    grown = offset(face, amount=g).face()
    pl = Plane(origin=(0, yi + 0.01, 0), x_dir=(1, 0, 0), z_dir=(0, -1, 0))
    one = extrude(pl * grown, amount=g + 0.01, taper=45) & xz_prism(out, -k.width, k.width)
    return [one, mirror(one, about=Plane.XZ)]


def stand(k: K):
    out, P = outline(k)
    u, n, st = frame(k)
    tf, tb = slot_geom(k)
    hw = k.width / 2
    top = k.chin + k.rest

    # Side cheeks: the outline as a ring cheek_w wide. The window's corners are rounded so
    # the apex, the feet and the chin corner have no sharp inside corner to start a crack.
    raw = [(v.X, v.Y) for v in offset(out, amount=-k.cheek_w).face().outer_wire().vertices()]
    pts = [q for i, q in enumerate(raw)                     # drop slivers under the slot notch
           if math.dist(q, raw[i - 1]) > 1.0]
    window = Polygon(*pts, align=None).face()
    window = window.fillet_2d(k.cheek_corner_r, window.vertices())
    ring = out - window
    # Boss over the cable notch, so the foot keeps its full depth above the clip
    ring = ring + (out & Pos(k.cable_x, k.cheek_w) * Circle(k.cable_boss_r))
    cheek = xz_prism(ring, hw - k.cheek_t, hw)
    parts = [cheek, xz_prism(ring, -hw, -hw + k.cheek_t)]

    # Cross members, each also gusseted into both cheeks
    s_foot = s_at_table(k, tf)
    s0 = s_at_table(k, tb - k.plate)
    L, h = k.rear_bar
    c = k.gusset * 0.75
    members = [
        # Chin panel and lip, from the table to the lip top
        Polygon(P['A'], P['B'], P['C'], st(s_foot, tf), align=None),
        # Slot floor, with 45-degree fillets underneath into the chin panel and back plate
        # (inside the chin box, so nothing reaches into the tablet's slot)
        Polygon(st(k.chin, tf + 0.01), st(k.chin, tb - 0.01), st(k.chin - k.floor_t - c, tb - 0.01),
                st(k.chin - k.floor_t, tb + c), st(k.chin - k.floor_t, tf - c),
                st(k.chin - k.floor_t - c, tf + 0.01), align=None),
        # Back plate: table to the top of the rest
        Polygon(st(s_at_table(k, tb), tb), st(top, tb), st(top, tb - k.plate), st(s0, tb - k.plate), align=None),
        # Tie bar across the rear feet
        out & Pos(k.depth - L / 2, h / 2) * Rectangle(L, h),
    ]
    for face in members:
        parts.append(full(face, k))
        parts += gussets(face, k, out)
    # Boss behind the badge pocket, so the pocket floor is backed
    bh, bw = k.badge_h / 2 + 3.0, k.badge_w / 2 + 3.0
    parts.append(xz_prism(band(k, k.badge_s - bh, k.badge_s + bh, tf + 0.01, tf - k.boss), -bw, bw))

    body = union(parts)
    # Soften the outside (lip, top of the rest, apex) and round the slot's inside corners
    def ys_near(pt, tol=0.6):
        return [e for e in body.edges().filter_by(Axis.Y)
                if abs(e.center().X - pt[0]) < tol and abs(e.center().Z - pt[1]) < tol]
    for key, r in (('B', 1.5), ('C', 1.0), ('G', 1.5), ('H', 3.0)):
        es = ys_near(P[key])
        if es:
            body = fillet(es, r)

    cut = []
    # Key relief: the slot floor drops 2 mm outside |y| < key_relief
    relief = band(k, k.chin - 2.0, k.chin + 0.01, tf + 0.01, tb - 0.01)
    cut.append(xz_prism(relief, k.key_relief, hw + 1))
    cut.append(xz_prism(relief, -hw - 1, -k.key_relief))
    # Badge pocket, as deep as the badge body, so its face is flush and the mark stands proud
    pocket = RectangleRounded(k.badge_w + 2 * k.badge_gap, k.badge_h + 2 * k.badge_gap, k.badge_r + k.badge_gap)
    cut.append(extrude(badge_plane(k, -k.badge_t) * pocket, amount=k.badge_t + 0.5))
    # Lattice: above the slot floor, and in the strut hidden behind the chin
    m = k.lattice_margin
    cut += lattice(k, k.chin + m + 2.0, top - m)
    cut += lattice(k, s0 + 6.0, k.chin - k.floor_t - m)
    # Cable clip through each cheek's foot
    cut.append(xz_prism(cable_section(k), -hw - 1, hw + 1) & bx(k.cable_x - 6, k.cable_x + 6, -hw - 1, hw + 1, -1, 8))
    return body - union(cut)


def badge(k: K):
    """Badge body and SOIT mark, in print position: body on the bed, mark on top at Z 2.0."""
    body = extrude(RectangleRounded(k.badge_w, k.badge_h, k.badge_r), amount=k.badge_t)
    body = chamfer(body.edges().group_by(Axis.Z)[-1], 0.5)
    faces = pc.mark_faces(None, width=k.mark, center=(0.0, 0.0))
    sketch = faces[0]
    for f in faces[1:]:
        sketch = sketch + f
    mark = Pos(0, 0, k.badge_t) * extrude(sketch, amount=k.logo_h)
    return body, mark


def tablet(k: K):
    """The tablet resting in the slot, leaning on the back rest."""
    u, n, st = frame(k)
    tf, tb = slot_geom(k)
    slab = Box(TAB_H, TAB_L, TAB_T)                         # local X up the screen, Z out of it
    slab = fillet(slab.edges().filter_by(Axis.Z), TAB_R)
    ox, oz = st(k.chin + TAB_H / 2, tb + TAB_T / 2)
    return Pos(ox, 0, oz) * Rot(0, -k.tilt, 0) * slab


def coupons(k: K, s):
    """Cut from the real stand so they test the real tolerances, printed the same way up.
    A: lip, slot, floor, key-relief step, a badge-pocket corner and the foot of the rest.
    B: one cable clip."""
    hw = k.width / 2
    a = s & bx(-5.0, 45.0, 14.0, hw + 1, 38.0, 82.0)
    b = s & bx(k.cable_x - 9, k.cable_x + 9, hw - k.cheek_t - 0.1, hw + 1, -1.0, 12.0)
    return a, b


def on_bed(part):
    bb = part.bounding_box()
    return Pos(-(bb.min.X + bb.max.X) / 2, -(bb.min.Y + bb.max.Y) / 2, -bb.min.Z) * part


def filament_g(part):
    v, a = part.volume, part.area
    shell = min(v, a * SHELL)
    return PLA_G_MM3 * (shell + (v - shell) * INFILL)


def stability(k: K, stand_g, stand_part):
    """Push into the glass at the tablet's top edge that tips the stand backwards (N)."""
    u, n, st = frame(k)
    tf, tb = slot_geom(k)
    m_s = stand_g / 1000
    cs = stand_part.center()
    ct = st(k.chin + TAB_H / 2, tb + TAB_T / 2)
    m = m_s + TAB_MASS
    cx = (m_s * cs.X + TAB_MASS * ct[0]) / m
    resist = m * 9.81 * (k.depth - cx) / 1000
    top = st(k.chin + TAB_H, tb + TAB_T)
    f = (-n[0], -n[1])                                      # a tap pushes into the glass
    arm = f[0] * top[1] + f[1] * (k.depth - top[0])         # moment about the rear foot, per newton
    return resist / (arm / 1000), top[1]


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    k = K()
    s = stand(k)
    body, mark = badge(k)
    tab = tablet(k)
    ca, cb = coupons(k, s)
    g_stand, g_coupons = filament_g(s), filament_g(ca) + filament_g(cb)
    print(f'stand    vol {s.volume/1000:6.1f} cm3  ~{g_stand:4.0f} g PLA  valid {s.is_valid}  solids {len(s.solids())}')
    print(f'coupons  ~{g_coupons:4.0f} g PLA  solids {len(ca.solids())} + {len(cb.solids())}')
    print(f'badge    vol {body.volume/1000:6.2f} cm3  mark {mark.volume:.0f} mm3')

    ok = True
    def report(label, bad, detail=''):
        nonlocal ok
        ok &= not bad
        print(f'  {"FAIL" if bad else "ok  "} {label} {detail}')
    print('Checks')
    report('stand is one solid', len(s.solids()) != 1 or not s.is_valid)
    report('each coupon is one solid', len(ca.solids()) != 1 or len(cb.solids()) != 1)
    report('tablet clear of the stand', pc.overlap(s, tab) > 0, f'({pc.overlap(s, tab):.2f} mm3)')
    placed_badge = badge_plane(k, -k.badge_t).location * body
    placed_mark = badge_plane(k, -k.badge_t).location * mark
    report('badge clear of its pocket', pc.overlap(s, placed_badge) > 0)
    mbb = mark.bounding_box()
    report('mark fits on the badge face', mbb.size.X > k.badge_w - 6 or mbb.size.Y > k.badge_h - 4,
           f'(mark {mbb.size.X:.1f} x {mbb.size.Y:.1f} on {k.badge_w} x {k.badge_h})')
    sb = s.bounding_box()
    report('stand fits the 220 x 220 bed', max(sb.size.X, sb.size.Y) > 215,
           f'({sb.size.X:.0f} x {sb.size.Y:.0f}, {sb.size.Z:.0f} tall)')
    # Joints: material left in each cheek's foot above the cable notch, and the gusset fillets
    hw = k.width / 2
    sec = s & bx(k.cable_x - 0.05, k.cable_x + 0.05, hw - k.cheek_t, hw, -1, 60)
    lig = sec.bounding_box().max.Z - (k.cable_bore / 2 + 3.0)     # top of the section minus the groove roof
    report('cheek foot above the cable notch at least the member width', lig < k.cheek_w - 0.5,
           f'({lig:.1f} mm of cheek over the clip, member {k.cheek_w})')
    yi = hw - k.cheek_t
    probe = s & bx(0, k.depth, yi - k.gusset + 0.5, yi - 0.5, -1, 200)
    report('gusset fillets at the cheek joints', probe.volume < 500, f'({probe.volume/1000:.1f} cm3 per side)')
    f_tip, top_z = stability(k, g_stand, s)
    report('tip-over push at the top edge above 3 N', f_tip < 3.0,
           f'({f_tip:.1f} N; screen top {top_z:.0f} mm off the table)')

    # Print files: stand and coupons upright as modelled, badge flat
    pc.export_print_stl(on_bed(s), OUT / 'print_kiosk_stand_upright.stl')
    pc.export_print_stl(on_bed(ca), OUT / 'print_kiosk_fit_coupon_A_slot.stl')
    pc.export_print_stl(on_bed(cb), OUT / 'print_kiosk_fit_coupon_B_cable.stl')
    bm = body + mark
    bb = bm.bounding_box()
    centre = Pos(-(bb.min.X + bb.max.X) / 2, -(bb.min.Y + bb.max.Y) / 2, -bb.min.Z)
    pc.export_print_stl(centre * bm, OUT / 'print_kiosk_badge.stl')
    m = Mesher()
    m.add_shape(pc.baked(centre * body), part_number='kiosk_badge_body', linear_deflection=0.01, angular_deflection=0.15)
    m.add_shape(pc.baked(centre * mark), part_number='kiosk_badge_mark', linear_deflection=0.01, angular_deflection=0.15)
    m.write(str(OUT / 'print_kiosk_badge_2color.3mf'))

    # Shared colour-change plate: Petey's door beside the kiosk badge, both logo-up at Z 0
    p = pc.P()
    door, logo = pc.badge_door(p), pc.badge_logo(p)
    whole = door + logo
    d_door = pc.print_orient_door(door, whole)
    d_logo = pc.print_orient_door(logo, whole)
    dx = d_door.bounding_box().size.X / 2 + 12
    bx_ = k.badge_w / 2 + 12
    plate = Mesher()
    for name, part, off in (('petey_door_body', d_door, (-dx, 0)), ('petey_door_logo', d_logo, (-dx, 0)),
                            ('kiosk_badge_body', centre * body, (bx_, 0)), ('kiosk_badge_mark', centre * mark, (bx_, 0))):
        plate.add_shape(pc.baked(Pos(off[0], off[1], 0) * part), part_number=name,
                        linear_deflection=0.01, angular_deflection=0.15)
    plate.write(str(OUT / 'print_colour_plate_door_and_badge.3mf'))

    # Views
    for name, part in (('kiosk_stand', s), ('kiosk_badge_body', placed_badge), ('kiosk_badge_mark', placed_mark),
                       ('kiosk_tablet', tab), ('kiosk_coupon_a', ca), ('kiosk_coupon_b', cb)):
        export_gltf(pc.baked(part), OUT / f'{name}.glb', binary=True, linear_deflection=0.05, angular_deflection=0.2)
    export_step(Compound(children=[pc.baked(s), pc.baked(placed_badge), pc.baked(placed_mark)]),
                OUT / 'kiosk_stand_assembly.step')
    export_step(pc.baked(s), OUT / 'kiosk_stand.step')
    print('ALL CHECKS PASS' if ok else 'CHECKS FAILED')
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
