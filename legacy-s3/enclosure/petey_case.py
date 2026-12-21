"""Petey enclosure: a common board carrier, a badge back with battery door, and a desk stand.

Everything is modelled in Waveshare's own STEP frame for the ESP32-S3-Touch-LCD-3.5B
so the board model can be checked against every part:

    X  short axis (glass 61.00). +X is the PWR/RESET/BOOT, speaker and microSD edge.
    Y  long axis (glass 92.44).  -Y is the USB-C end, +Y the antenna end.
    Z  out of the glass. Glass front Z=+1.1, glass back Z=0, board back toward -Z.

Badge mode is portrait with USB-C at the bottom, so the lanyard is on the +Y end.
Desk mode is the firmware's landscape rotation: -X edge up, USB-C on the left.

Run:  .venv/Scripts/python.exe petey_case.py          (build, check, export)
      .venv/Scripts/python.exe petey_case.py --fast   (skip the board interference check)
"""
from __future__ import annotations

import argparse
import json
import math
import sys
import time
from dataclasses import dataclass
from pathlib import Path

from build123d import (Align, Axis, Box, Circle, Compound, Cone, Cylinder, Face, Kind, Location, Mesher,
                       Part, Plane, Polygon, Polyline, Pos, Rectangle, RectangleRounded, Rot, SlotOverall,
                       Solid, Sphere, Vector, Wire, chamfer, export_gltf, export_step, export_stl, extrude,
                       fillet, import_step, loft, make_face, mirror, revolve)

HERE = Path(__file__).resolve().parent
OUT = HERE / 'out'
BOARD_STEP = HERE.parents[1] / 'references' / 'waveshare-3.5b' / 'drawings' / 'ESP32-S3-Touch-LCD-3.5B.stp'
MARK_JSON = HERE / 'assets' / 'soit_mark.json'

# ---------------------------------------------------------------------------
# Board facts, measured from Waveshare's STEP (see README for the table).
# ---------------------------------------------------------------------------
GLASS_W, GLASS_L, GLASS_R = 61.0, 92.44, 6.0
LCD_X, LCD_Y, LCD_Z = 26.68, (-42.96, 39.97), -2.3   # LCD body behind the glass: half-width, Y span, bottom
STANDOFFS = [(sx * 24.25, sy * 36.0) for sx in (-1, 1) for sy in (-1, 1)]
STANDOFF_END_Z = -10.4             # M2 SMT standoffs end here
HEADER = (-26.29, -19.69, -20.61, 20.59, -11.5)   # 2x16 female header box, lowest Z
USB_Z = -7.62                      # USB-C receptacle centre line; mouth at Y=-40.0
PWR_Y, RESET_Y, BOOT_Y = -25.0, -16.5, -8.0      # side-push switches, tips at X=26.85
SWITCH_Z, SWITCH_TIP_X = -7.3, 26.85
SD_Y, SD_Z = (20.1, 31.1), -7.85   # microSD card, end at X=29.65
MIC = (-19.85, -15.65, -38.5, -35.5, -7.4)       # MEMS mic box on the board back, face Z
LED_X, LED_Z = (-10.0, 10.0), -6.9               # charge / power LEDs at the USB end
BAT_HDR = (-25.95, -20.75, -29.08, -21.43)       # MX1.25 BAT header, opening toward -X
SPK_HDR = (19.25, 24.45, -4.52, 3.14)            # MX1.25 SPK header, opening toward +X
# Free board-back area between the SPK header and the microSD socket. Jim's speaker is
# stuck down here with adhesive; anything inside this zone, up to SPK_BELOW tall, is allowed.
SPK_ZONE = (9.0, 27.2, 3.25, 16.5)
SPK_BELOW = 6.5                                   # 5 mm speaker plus up to 1.5 mm of tape
# The carrier's speaker window, seen from the rear in landscape (USB left), loses 3 mm along
# its bottom lip: that is its -X edge, the one toward the battery holder (Jim, 2026-10-22). The
# plate then runs under the speaker, and there is material for the M2 heat-set inserts.
SPK_WINDOW_X0_RAISE = 3.0
SPK_WINDOW_RAISE = 0.0                            # low-Y edge, unchanged
# The cavity's USB-end wall moves out this far across the ribbon (|X| < 12.5), clear of the screw
# corners (Jim, 2026-10-22: lengthen it a bit; the ribbon end still fit slightly tight).
RIBBON_END_EXTRA = 0.6
# M2 heat-set inserts, M2 x D3 x L3 (Jim's coupon, 2026-10-22: 2.8 is the right bore, upright, in
# PLA on the Ender-3 Neo). Every rear-screw and cover-screw pilot is now an insert bore from
# its entry face, 4.0 deep (a 3 mm insert plus room to sink), then the screw's own 2.6 clearance
# for the tip that comes through.
INSERT_BORE = 2.8
INSERT_LEN = 3.0
INSERT_DEPTH = 4.0
# Gap between the collar's top and the mic's face. 0.15 printed as a ride-up at the USB end.
MIC_FACE_GAP = 0.4
# Battery plug passthrough in the carrier plate, over the BAT header. It runs along the
# plug's push direction (X), from 0.45 into the -X wall to past the header's far end, and is
# centred on the header in Y with 1.4 beside the plug each side (Jim, 2026-10-21).
BAT_THRU = (-28.6, -17.0, -29.6, -20.9)
# The cell goes in wire end toward USB. Its wire drops off the cell's end into this slot in
# the plate, along the -X wall, and runs under the cell to the passthrough.
WIRE_SLOT = (-28.6, -26.6, -39.0, -29.5)

# ---------------------------------------------------------------------------
# Enclosure parameters. Battery and speaker values are placeholders until the
# new cells arrive; every pocket and check is derived from them.
# ---------------------------------------------------------------------------
@dataclass
class P:
    # Outline: the carrier sits 0.35 inside the glass so the glass edge floats.
    reveal: float = 0.35
    wall: float = 2.0
    rim_z: float = -0.3            # carrier top, just under the glass
    plate_front_z: float = -11.0   # mid-plate face toward the board
    plate_t: float = 1.5           # mid-plate thickness -> carrier back at -12.5
    # Screws
    # Holes are compensated for Jim's Ender-3 Neo in PLA (gladiator-cad measurements/
    # printer-calibration.md): round features print ~0.25 small, M2 needs a 2.6 hole to pass,
    # and bed-face hole entries get a 0.35 x 45 degree relief for elephant's foot.
    board_hole: float = 2.6        # M2 clearance (tested winner on this printer)
    board_clear: float = 2.8       # carrier's board-screw holes: extra float to find the standoffs
    lcd_corner_gap: float = 0.8    # air around the LCD body's corners at the USB end (was 0.15)
    head_d: float = 4.5            # prints ~4.25: clears an ISO 7380 (3.5) or pan (4.0) M2 head
    head_depth: float = 1.25
    pilot: float = 2.0             # prints ~1.75 for an M2 to self-tap into
    ef: float = 0.35               # elephant's-foot relief at bed-face hole entries
    rear_screws: tuple = ((-19.0, 41.9), (19.0, 41.9), (-20.5, -42.1), (20.5, -42.1))
    # Lanyard loop (top end of the battery holder)
    tunnel_r: float = 1.5          # lanyard loop: takes a 3 mm cord or a split ring
    # Battery: MakerFocus 3000 mAh 103665, listed 65 x 36 x 10 mm (+/-2), Local AI JST 1.25.
    # It lies along the -X wall of the badge back; the speaker sits beside it.
    bat_t: float = 10.0            # measured by Jim: 65 x 36 x 10
    bat_w: float = 36.0            # along X
    bat_l: float = 65.0            # along Y
    bat_clear: float = 0.4         # each side, in plane
    bat_z_clear: float = 0.5       # between cell and door: supported, not squeezed
    bat_y0: float = -37.2          # pocket bottom edge (Y); the top-left bay takes the leads
    # Speaker: box speaker, port on the long x short face
    spk: tuple = (15.0, 11.0, 5.0)  # long, short, thickness (measured by Jim); stuck on the board
    # Badge back
    shell_wall: float = 1.8        # top and bottom ends (door tongues cut into these)
    shell_side: float = 1.4        # long sides, thin so the cell and speaker fit side by side
    door_t: float = 2.0
    door_gap: float = 0.35         # flat walls print up to +0.25 overall
    logo_h: float = 1.05           # 5 layers: layers end at 0.25 + 0.2n, so the top lands on 3.05
    # Desk stand
    tilt: float = 20.0             # screen leans back from vertical
    chin: float = 22.0             # stand face below the screen, along the slope
    stand_depth: float = 58.0
    stand_top: float = 16.0        # stand thickness behind the top edge (the case's back sits in it)
    stand_lip: float = 2.5         # cradle wall around the case: above its top edge and at both ends
    stand_fit: float = 0.4         # air around the case in the cradle pocket
    stand_reveal: float = 0.0      # the carrier's back rests on the stand face

    @property
    def back_z(self):
        return self.plate_front_z - self.plate_t

    @property
    def out_w(self):
        return GLASS_W - 2 * self.reveal

    @property
    def out_l(self):
        return GLASS_L - 2 * self.reveal

    @property
    def out_r(self):
        return GLASS_R - self.reveal

    @property
    def shell_back_z(self):
        return self.back_z - (self.bat_t + self.bat_z_clear + self.door_t)

    @property
    def door_in_z(self):
        return self.shell_back_z + self.door_t


# ---------------------------------------------------------------------------
# Helpers
# ---------------------------------------------------------------------------
def outline(p: P, inset=0.0):
    return RectangleRounded(p.out_w - 2 * inset, p.out_l - 2 * inset, max(p.out_r - inset, 0.4))


def inner(p: P, grow=0.0):
    """Badge-shell opening: thinner long sides than ends, optionally shrunk further by `grow`."""
    ix, iy = p.shell_side + grow, p.shell_wall + grow
    return RectangleRounded(p.out_w - 2 * ix, p.out_l - 2 * iy, max(p.out_r - (ix + iy) / 2, 0.4))


def slab(face, z0, z1):
    return Pos(0, 0, min(z0, z1)) * extrude(face, amount=abs(z1 - z0))


def bx(x0, x1, y0, y1, z0, z1):
    return Pos((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2) * Box(abs(x1 - x0), abs(y1 - y0), abs(z1 - z0))


def cyl_z(x, y, r, z0, z1):
    return Pos(x, y, min(z0, z1)) * Cylinder(r, abs(z1 - z0), align=(Align.CENTER, Align.CENTER, Align.MIN))


def entry_relief(x, y, r, z_face, into=1, ef=0.35):
    """45 degree countersink at a hole's bed-face entry; `into` is +1/-1 along Z into the part."""
    c = Cone(r + ef, r, ef, align=(Align.CENTER, Align.CENTER, Align.MIN))
    return Pos(x, y, z_face - 0.001 * into) * (c if into > 0 else Rot(180, 0, 0) * c)


def teardrop(r):
    """Circle with a 45 degree roof toward local +Y, so horizontal holes print without support."""
    return Circle(r) + Rot(0, 0, 45) * Rectangle(r, r, align=(Align.MIN, Align.MIN))


def through_y(face_xz, y0, y1):
    """Extrude a sketch drawn in (X, Z) along Y from y0 to y1."""
    plane = Plane(origin=(0, max(y0, y1), 0), x_dir=(1, 0, 0), z_dir=(0, -1, 0))
    return extrude(plane * face_xz, amount=abs(y1 - y0), dir=(0, -1, 0))


def through_x(face_yz, x0, x1):
    """Extrude a sketch drawn in (Y, Z) along X from x0 to x1."""
    plane = Plane(origin=(min(x0, x1), 0, 0), x_dir=(0, 1, 0), z_dir=(1, 0, 0))
    return extrude(plane * face_yz, amount=abs(x1 - x0), dir=(1, 0, 0))


def at(u, v, face):
    return Pos(u, v) * face


def union(parts):
    parts = [q for q in parts if q is not None]
    out = parts[0]
    for q in parts[1:]:
        out = out + q
    return out


# ---------------------------------------------------------------------------
# Carrier: the permanent part. Board screws in from the back; lanyard anchors
# live here so the door never carries load.
# ---------------------------------------------------------------------------
def pwr_key(p: P):
    """Printed flexure key over the PWR switch: a cantilever along the X+ wall."""
    x_out = p.out_w / 2
    x_in = x_out - p.wall
    key_t = 1.0
    y_free, y_root = PWR_Y + 2.5, PWR_Y - 10.0
    z0, z1 = SWITCH_Z - 2.0, SWITCH_Z + 2.0
    slot = 0.5
    cut = []
    # C-shaped slot through the wall: top, bottom and free end
    cut.append(bx(x_in - 0.1, x_out + 0.1, y_root, y_free + slot, z1, z1 + slot))
    cut.append(bx(x_in - 0.1, x_out + 0.1, y_root, y_free + slot, z0 - slot, z0))
    cut.append(bx(x_in - 0.1, x_out + 0.1, y_free, y_free + slot, z0 - slot, z1 + slot))
    # Thin the key from inside so it bends
    cut.append(bx(x_in - 0.1, x_out - key_t, y_root, y_free, z0, z1))
    # Locator dimple on the outside
    dimple = Pos(x_out, PWR_Y, SWITCH_Z) * Rot(0, 90, 0) * Cylinder(1.5, 0.5)     # 0.25 deep, backed by the nub
    cut.append(dimple)
    # Plunger nub reaching toward the switch tip, 45 degree underside for printing
    gap = 0.3
    nub_x0 = SWITCH_TIP_X + gap
    # The 45 degree underside stops above the key's lower slot so the key stays free.
    low = z0 + 0.2
    prof = Polygon((nub_x0, SWITCH_Z + 0.6), (x_out - key_t + 0.01, SWITCH_Z + 0.6), (x_out - key_t + 0.01, low),
                   (nub_x0 + (SWITCH_Z - 0.6 - low), low), (nub_x0, SWITCH_Z - 0.6), align=None)
    nub = extrude(Plane(origin=(0, PWR_Y + 1.8, 0), x_dir=(1, 0, 0), z_dir=(0, -1, 0)) * prof, amount=3.6, dir=(0, -1, 0))
    return union(cut), nub


def carrier(p: P):
    back, pf, rim = p.back_z, p.plate_front_z, p.rim_z
    hw, hl = p.out_w / 2, p.out_l / 2
    iw, il = hw - p.wall, hl - p.wall

    body = slab(outline(p), back, rim)
    body = chamfer(body.edges().group_by(Axis.Z)[-1], 0.4)     # glass-side reveal
    body = chamfer(body.edges().group_by(Axis.Z)[0], 0.5)      # joint reveal with the rear module
    body -= slab(outline(p, p.wall), pf, rim + 1)

    add = []
    # Standoff pads: the board's M2 standoffs land here
    for x, y in STANDOFFS:
        add.append(cyl_z(x, y, 3.0, pf, STANDOFF_END_Z))
    # Top corner blocks (antenna end): the rear screw pilots live here.
    for s in (-1, 1):
        # Above the board edge only past the LCD (Y > 39.97); below the PCB they may reach further in.
        add.append(bx(s * 14.0, s * (iw + 0.5), 40.4, il + 0.5, pf, rim))
        add.append(bx(s * 20.0, s * (iw + 0.5), 39.2, il + 0.5, pf, -6.8))
    # Bottom corner blocks (USB end), clear of the FPC (|X|<10.25) and the plug path
    # Their tops stay 0.8 under the LCD body (Z -2.3), which overhangs the PCB at this end.
    for s in (-1, 1):
        add.append(bx(s * 12.5, s * (iw + 0.5), -(il + 0.5), -39.5, pf, LCD_Z - p.lcd_corner_gap))
    # Mic boot: a collar that meets the mic face, fed by a duct from the end face
    mx0, mx1, my0, my1, mz = MIC
    add.append(bx(mx0 - 0.15, mx1 + 0.15, my0 - 0.2, my1 + 0.2, pf, mz - MIC_FACE_GAP))
    add.append(bx(mx0 - 0.15, mx1 + 0.15, -(il + 0.5), my0, pf, mz - MIC_FACE_GAP))
    body = body + union(add)

    cut = []
    # Ribbon end: a little more length for the LCD flex, between the corner blocks
    cut.append(bx(-12.4, 12.4, -(il + RIBBON_END_EXTRA), -il + 0.5, pf, rim + 1))
    # Header clearance (it hangs 1.1 below the standoffs)
    hx0, hx1, hy0, hy1, hz = HEADER
    cut.append(bx(hx0 - 0.4, hx1 + 0.4, hy0 - 0.4, hy1 + 0.4, hz - 0.3, pf + 1))
    # LCD corners at the USB end: the LCD body runs past the PCB here, and its square corners
    # sat 0.15 from the wall's rounded inside corners. Printed, that jammed and held the USB
    # end about 2 mm up (2026-10-20). Square the inside corners out around them.
    lx, ly, g = LCD_X, LCD_Y[0], p.lcd_corner_gap
    for s in (-1, 1):
        cut.append(bx(s * (lx - 3.0), s * (lx + g), ly - g, ly + 2.5, LCD_Z - g, rim + 1))
    # Board screws: clearance + counterbore from the back
    for x, y in STANDOFFS:
        cut.append(cyl_z(x, y, p.board_clear / 2, back - 1, STANDOFF_END_Z + 1))
        cut.append(cyl_z(x, y, p.head_d / 2, back - 1, back + p.head_depth))
        cut.append(entry_relief(x, y, p.head_d / 2, back, 1, p.ef))
    # Rear-module screws: pilot holes from the back into the corner blocks
    for x, y in p.rear_screws:
        cut.append(cyl_z(x, y, INSERT_BORE / 2, back - 1, back + INSERT_DEPTH))
        cut.append(cyl_z(x, y, p.board_hole / 2, back, back + 8.0))
        cut.append(entry_relief(x, y, INSERT_BORE / 2, back, 1, p.ef))
    # USB-C: plug overmold opening and a relief in the plate where the plug passes
    cut.append(through_y(Pos(0, USB_Z) * SlotOverall(13.6, 7.8), -hl - 1, -il + 0.5))
    cut.append(bx(-7.0, 7.0, -(il + 0.5), -39.8, pf - 0.6, pf + 1))
    # Status LED windows
    for x in LED_X:
        cut.append(through_y(Pos(x, LED_Z) * Circle(0.7), -hl - 1, -il + 0.5))
    # Mic: cavity over the mic face, duct down and out through the end face
    cut.append(bx(mx0 + 0.35, mx1 - 0.35, my0 + 0.35, my1 - 0.35, -9.6, mz + 0.1))
    duct_x = (mx0 + mx1) / 2 + 1.0
    cut.append(through_y(Pos(duct_x, -9.0) * teardrop(0.6), -hl - 1, (my0 + my1) / 2))
    # microSD slot with a chamfered mouth for a fingernail
    sd = Pos((SD_Y[0] + SD_Y[1]) / 2, SD_Z) * SlotOverall(SD_Y[1] - SD_Y[0] + 1.0, 2.2)
    cut.append(through_x(sd, iw - 1, hw + 1))
    cut.append(Pos(hw + 0.01, (SD_Y[0] + SD_Y[1]) / 2, SD_Z) * Rot(0, 90, 0) *
               extrude(SlotOverall(SD_Y[1] - SD_Y[0] + 3.0, 4.2), amount=1.0, taper=45))
    # RESET and BOOT: pin holes (paper clip / SIM tool)
    for y in (RESET_Y, BOOT_Y):
        cut.append(through_x(Pos(y, SWITCH_Z) * teardrop(0.75), iw - 1, hw + 1))
    # PWR flexure key
    key_cut, key_nub = pwr_key(p)
    cut.append(key_cut)
    # Connector reliefs: thin the side walls where the BAT / SPK plugs and wires turn down.
    skin = iw + p.wall - 0.65
    # BAT: the cell's own plug goes straight onto the board, no extension. It passes through
    # the plate here (Jim, 2026-10-21) and is pushed home from behind; the opening leaves
    # room around the plug for fingers or tweezers, and its wires turn down along the wall.
    cut.append(bx(-(iw - 0.5), -skin, BAT_HDR[2] - 1.0, BAT_HDR[3] + 1.0, pf, -5.9))
    cut.append(bx(*BAT_THRU, back - 1, pf + 0.5))
    cut.append(bx(*WIRE_SLOT, back - 1, pf + 0.01))
    # SPK: room for the plug and its short lead to turn toward the speaker beside it
    cut.append(bx(iw - 0.5, skin, SPK_HDR[2] - 1.0, SPK_HDR[3] + 1.0, pf, -5.9))
    # Speaker window: the board-mounted speaker reaches past the plate and plays into the
    # open back (or the stand's or event case's chamber behind it). Jim's speaker sits in the
    # +X/+Y corner of the zone, right at the PCB edge, so the window runs out toward the +X wall
    # and the SD end; its -X edge sits at the zone edge, just clear of the battery holder.
    zx0, zx1, zy0, zy1 = SPK_ZONE
    cut.append(bx(zx0 + SPK_WINDOW_X0_RAISE, hw - p.shell_side, zy0 - 0.2 + SPK_WINDOW_RAISE, zy1 + 1.2, back - 1, pf + 0.5))
    # Vents on the -X side (top edge in desk mode)
    for y in (8.0, 11.0, 14.0, 17.0, 20.0):
        cut.append(through_x(Pos(y, -5.8) * SlotOverall(4.6, 0.9, rotation=90), -hw - 1, -iw + 0.5))
    # The lanyard lives on the event case now (four corner tunnels), not the carrier.
    body = body - union(cut)
    body = body + key_nub
    return body


# ---------------------------------------------------------------------------
# Rear-module layout shared by the badge back and the desk stand
# ---------------------------------------------------------------------------
def shell_inner_half(p: P):
    return p.out_w / 2 - p.shell_side, p.out_l / 2 - p.shell_wall


def bat_pocket(p: P):
    """Cell pocket against the -X wall of the badge back; the desk stand uses the same spot."""
    iw, _ = shell_inner_half(p)
    return (-iw, -iw + p.bat_w + 2 * p.bat_clear, p.bat_y0, p.bat_y0 + p.bat_l + 2 * p.bat_clear)


def bat_bay(p: P):
    """Top-left bay where the cell's lead meets the pigtail coming through BAT_PASS."""
    iw, _ = shell_inner_half(p)
    return (-iw, -12.0, bat_pocket(p)[3], 38.4)


def battery_model(p: P, z_front):
    x0, x1, y0, y1 = holder_pocket(p)
    c = p.bat_clear
    return bx(x0 + c, x1 - c, y0 + c, y1 - c, z_front - p.bat_t, z_front)


FINGER_T, FINGER_W, FINGER_E = 1.2, 5.0, 0.45   # snap finger thickness, width, engagement
FINGER_X = (-13.5, 13.5)
FINGER_Y = (-42.2, -41.2)                      # leaf spring, 1.0 thick (outboard, inboard face)
# The snaps are leaf springs: thin walls anchored to a centre block, free at their outer
# ends, flexing sideways. On the printer they bend along the layer lines; the first
# version stood upright and snapped across them. The hooks sit where the door pockets are.
LEAF_ROOT = 2.0                                # centre block half-width
LEAF_HOOK = (11.0, 15.5)                       # hook span from the centre (|X|), inside the pockets
# The door's pocket mouth sits 0.15 inboard of the finger face: 0.3 of nominal hook overlap,
# which elephant's foot on the door's bed face brings back to about 0.45.
FINGER_MOUTH = 0.15
POCKET_OUT = -43.0                             # door pocket outboard wall; the leaf swings to -42.65


def door_tongue_profile(p: P, grow=0.0):
    """Tongue on the door's inner half (Y, Z), sliding into a groove in the top wall."""
    di, il = p.door_in_z, p.out_l / 2 - p.shell_wall
    edge = il - p.door_gap
    tip = il + 0.85 + grow
    return Polygon((edge - 0.6, di + grow), (tip, di + grow), (tip, di - 0.1 - grow),
                   (edge + (tip - edge) - (1.05 + 2 * grow), di - 1.15 - 2 * grow),
                   (edge - 0.6, di - 1.15 - 2 * grow), align=None)


def yz_prism(profile_yz, x0, x1):
    """Extrude a (Y, Z) polygon along X between x0 and x1."""
    plane = Plane(origin=(min(x0, x1), 0, 0), x_dir=(0, 1, 0), z_dir=(1, 0, 0))
    return extrude(plane * profile_yz, amount=abs(x1 - x0), dir=(1, 0, 0))


def xz_prism(profile_xz, y0, y1):
    plane = Plane(origin=(0, max(y0, y1), 0), x_dir=(1, 0, 0), z_dir=(0, -1, 0))
    return extrude(plane * profile_xz, amount=abs(y1 - y0), dir=(0, -1, 0))


TONGUE_X = ((-14.0, -4.0), (4.0, 14.0))


def root_gusset(corner, a, b, z0, z1):
    """Triangular fillet standing along Z: right angle at `corner` (X, Y), legs `a` and `b`."""
    (x, y), (ax, ay), (bx_, by_) = corner, a, b
    if ax * by_ - ay * bx_ < 0:                  # wind counter-clockwise so it extrudes toward +Z
        (ax, ay), (bx_, by_) = (bx_, by_), (ax, ay)
    return slab(Polygon((x, y), (x + ax, y + ay), (x + bx_, y + by_), align=None), z0, z1)


def badge_shell(p: P):
    sf, sb, di = p.back_z, p.shell_back_z, p.door_in_z
    hw, hl = p.out_w / 2, p.out_l / 2
    iw, il = shell_inner_half(p)
    bx0, bx1, by0, by1 = bat_pocket(p)
    zx0, zx1, zy0, zy1 = SPK_ZONE
    top = di + 1.2                     # interior features stop short of the door ledge

    body = slab(outline(p), sb, sf)
    body = chamfer(body.edges().group_by(Axis.Z)[-1], 0.5)   # joint reveal with the carrier
    body = fillet(body.edges().group_by(Axis.Z)[0], 1.0)     # soft back edge
    body -= slab(inner(p), sb - 1, sf + 1)

    add = []
    # Door ledge with a 45 degree support chamfer toward the front; none where the cell
    # lies against the -X wall (the door is carried by the ends and the +X side there).
    ledge = slab(inner(p, -0.01), di, di + 1.0) - slab(inner(p, 1.2), di - 1, di + 2)
    wedge = slab(inner(p, -0.01), di + 1.0, di + 2.2) - \
        (Pos(0, 0, di + 1.0) * extrude(inner(p, 1.2), amount=1.2, taper=-45))
    add.append((ledge + wedge) - bx(bx0 - 1.0, bx1, by0, by1, sf + 1, di - 1))
    # Rear screw tabs (heads sit on the tab, inside the back). Each is a corner pad running
    # into both walls; a round boss alone only touched the end wall along a narrow chord.
    for x, y in p.rear_screws:
        sx, sy = math.copysign(1, x), math.copysign(1, y)
        add.append(cyl_z(x, y, 2.6, sf - 2.0, sf))
        add.append(bx(x - sx * 2.6, sx * (iw + 0.3), y - sy * 2.6, sy * (il + 0.3), sf - 2.0, sf))
    # Floor webs on the carrier face wherever the inside is otherwise air: beside the cell
    # (+X), and above it beside the lead bay. The ribs and posts stand on them, so nothing
    # hangs off one wall. They stop 1 mm short of the leaf springs, which must stay free,
    # and leave the speaker chamber open.
    web = 1.2
    fx0 = bx1 + 0.15
    bw0, by_0, by_1 = bx1 + 0.05, zy0 - 1.2, zy1 + 1.2
    floor = bx(fx0, iw + 0.3, FINGER_Y[1] + 1.0, il + 0.3, sf - web, sf)
    floor += bx(-9.2, fx0 + 0.01, by1 + 0.15, il + 0.3, sf - web, sf)
    add.append(floor - bx(bw0 + 0.8, iw + 1.0, by_0, by_1, sf - web - 1, sf + 1))
    # Snap leaf springs: a solid centre block on the bottom wall, and a thin wall running
    # out to each side, free along its length. Each carries a hook at its free end that
    # reaches into the door's pocket; the rest of the leaf stops just short of the door.
    add.append(bx(-LEAF_ROOT, LEAF_ROOT, -(il + 0.3), FINGER_Y[1], sf, di + 0.3))
    for sgn in (-1, 1):                          # root fillets, short of the leaves
        add.append(root_gusset((sgn * (LEAF_ROOT - 0.01), -(il + 0.2)), (sgn * 1.5, 0), (0, 1.3), sf, di + 0.3))
    h0, h1 = LEAF_HOOK
    for sgn in (-1, 1):
        add.append(bx(sgn * (LEAF_ROOT - 0.1), sgn * h0, FINGER_Y[0], FINGER_Y[1], sf, di + 0.3))
        add.append(bx(sgn * h0, sgn * h1, FINGER_Y[0], FINGER_Y[1], sf, di - 0.9))
        hook = Polygon((FINGER_Y[1] - 0.01, di - 0.9), (FINGER_Y[1] + FINGER_E, di - 0.9 + FINGER_E),
                       (FINGER_Y[1] - 0.01, di - 0.9 + 2 * FINGER_E + 0.1), align=None)
        add.append(yz_prism(hook, min(sgn * h0, sgn * h1), max(sgn * h0, sgn * h1)))
    # Cell stops: posts from the bottom and top walls, ribs from the +X wall
    add.append(bx(-1.25, 1.25, FINGER_Y[1] - 0.1, by0, sf, top))                # off the leaf block
    add.append(bx(-26.0, -23.6, -(il + 0.3), by0 - 0.15, sf, top))
    add.append(bx(-9.2, -8.0, by1, il + 0.3, sf, top))
    for x, sgn in ((-9.2, -1), (-8.0, 1)):       # root fillets; the bay ends below them
        add.append(root_gusset((x - sgn * 0.01, il + 0.2), (sgn * 2.5, 0), (0, -2.5), sf, top))
    rib = 1.6
    for y in (-30.0, -14.0, zy1 + 4.5):
        add.append(bx(fx0, iw + 0.3, y - rib / 2, y + rib / 2, sf, top))
        for sgn in (-1, 1):
            add.append(root_gusset((iw + 0.2, y + sgn * (rib / 2 - 0.01)), (0, sgn * 2.5), (-2.5, 0), sf, top))
    # Speaker duct behind the carrier's window: three walls running the full tray depth to the
    # cover, open to the +X wall where the grille is (2026-10-21, was a 2.2 deep box with a
    # floor). The cover closes it in desk mode; in event mode the inner cover and the event
    # case have ports over it, so the event case's box resonates with the speaker. The -X wall
    # doubles as a full-height guide for the cell.
    add.append(bx(bw0, iw + 0.3, by_0 - 1.0, by_0, sf, di))
    add.append(bx(bw0, iw + 0.3, by_1, by_1 + 1.0, sf, di))
    add.append(bx(bw0, bw0 + 0.8, by_0 - 1.0, by_1 + 1.0, sf, di))
    body = body + union(add)

    cut = []
    # Door tongue grooves in the top wall
    for x0, x1 in TONGUE_X:
        groove = Polygon((il - 0.2, di + 0.2), (il + 1.1, di + 0.2), (il + 1.1, di - 0.2),
                         (il - 0.2, di - 1.5), align=None)
        cut.append(yz_prism(groove, x0 - 0.4, x1 + 0.4))
    # Ledge relief where the leaf springs swing (their free ends move toward the wall)
    for sgn in (-1, 1):
        cut.append(bx(sgn * 8.0, sgn * (LEAF_HOOK[1] + 1.0), -(il + 0.1), FINGER_Y[0], di - 0.1, di + 2.5))
    # Screw holes through the tabs
    for x, y in p.rear_screws:
        cut.append(cyl_z(x, y, p.board_hole / 2, sf - 3, sf + 1))
        cut.append(entry_relief(x, y, p.board_hole / 2, sf, -1, p.ef))
        # Keep the screwdriver path clear of the door ledge above each tab
        cut.append(cyl_z(x, y, 2.6, di - 1.0, di + 2.5))
    # Speaker grille: a row of holes in the +X wall, level with the chamber
    zc = sf - 1.3
    n = int((zy1 - zy0 - 2.0) / 1.9)
    for i in range(n + 1):
        y = (zy0 + zy1) / 2 + (i - n / 2) * 1.9
        cut.append(through_x(Pos(y, zc) * Rot(0, 0, 180) * teardrop(0.6), iw - 0.5, hw + 1))
    # Thumb scoop at the bottom centre of the rim
    cut.append(Pos(0, -hl + 0.9, sb - 9.0 + 2.4) * Rot(90, 0, 0) * Cylinder(9.0, 3.2))
    body = body - union(cut)
    return body


LETTER_GROW = 0.2     # every letter outline moves out by this much, so no stem is a single thin bead


def grow_ring(ring, d):
    """Offset a closed polygon outward by d (inward when d < 0) with mitred corners."""
    ring = [q for i, q in enumerate(ring) if math.hypot(q[0] - ring[i - 1][0], q[1] - ring[i - 1][1]) > 0.05]
    n = len(ring)
    area = sum(ring[i][0] * ring[(i + 1) % n][1] - ring[(i + 1) % n][0] * ring[i][1] for i in range(n))
    sgn = 1.0 if area > 0 else -1.0          # counter-clockwise: the outward normal is to the right
    out = []
    for i in range(n):
        ax, ay = ring[i - 1]
        bx, by = ring[i]
        cx, cy = ring[(i + 1) % n]
        def nrm(x0, y0, x1, y1):
            L = math.hypot(x1 - x0, y1 - y0) or 1.0
            return sgn * (y1 - y0) / L, -sgn * (x1 - x0) / L
        n1, n2 = nrm(ax, ay, bx, by), nrm(bx, by, cx, cy)
        mx, my = n1[0] + n2[0], n1[1] + n2[1]
        ml = math.hypot(mx, my)
        if ml < 1e-9:
            out.append((bx + n1[0] * d, by + n1[1] * d))
            continue
        mx, my = mx / ml, my / ml
        k = min(1.0 / max(mx * n1[0] + my * n1[1], 0.5), 1.3)     # mitre length, capped
        out.append((bx + mx * d * k, by + my * d * k))
    return out


def mark_faces(p: P, width=40.0, center=(0.0, 8.0)):
    """SOIT mark as faces in door-view coordinates (u right, v up), size = logo square width."""
    m = json.loads(MARK_JSON.read_text())
    cx, cy = 0.5, 0.523
    def uv(x, y):
        return ((x - cx) * width + center[0], -(y - cy) * width + center[1])
    faces = []
    ch = m['chevron']
    pts = [uv(*q) for q in ch['points']]
    w = ch['width'] * width
    faces += stroke(pts, w)
    for letter in m['letters']:
        f = None
        for c in letter['outers']:
            g = make_face(Polyline(*grow_ring([uv(*q) for q in c], LETTER_GROW), close=True))
            f = g if f is None else f + g
        for c in letter['holes']:
            f = f - make_face(Polyline(*grow_ring([uv(*q) for q in c], -LETTER_GROW), close=True))
        faces.append(f)
    return faces


def stroke(pts, w):
    """Round-capped, round-joined monoline stroke through pts."""
    out = []
    for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
        L = math.hypot(x1 - x0, y1 - y0)
        ang = math.degrees(math.atan2(y1 - y0, x1 - x0))
        out.append(Pos((x0 + x1) / 2, (y0 + y1) / 2) * Rot(0, 0, ang) * Rectangle(L, w))
    for x, y in pts:
        out.append(Pos(x, y) * Circle(w / 2))
    return out


def petey_wordmark(cap=6.4, w=1.5, track=2.6, center=(0.0, -32.0)):
    """PETEY in a monoline with the chevron's round caps."""
    H = cap - w                      # centreline height
    lw = 0.62 * cap                  # letter width (centreline)
    r = H * 0.27
    def P_(x):
        bowl = [(x, H), (x + lw - r, H)]
        for i in range(1, 12):
            a = math.pi / 2 - math.pi * i / 11
            bowl.append((x + lw - r + r * math.cos(a), H - r + r * math.sin(a)))
        bowl += [(x, H - 2 * r)]
        return [[(x, 0), (x, H)], bowl]
    def E_(x):
        return [[(x + lw, H), (x, H), (x, 0), (x + lw, 0)], [(x, H / 2), (x + 0.82 * lw, H / 2)]]
    def T_(x):
        return [[(x, H), (x + lw, H)], [(x + lw / 2, H), (x + lw / 2, 0)]]
    def Y_(x):
        return [[(x, H), (x + lw / 2, H * 0.45), (x + lw, H)], [(x + lw / 2, H * 0.45), (x + lw / 2, 0)]]
    glyphs = [P_, E_, T_, E_, Y_]
    total = len(glyphs) * lw + (len(glyphs) - 1) * track
    x = -total / 2
    faces = []
    for g in glyphs:
        for path in g(x):
            faces += stroke([(u + center[0], v + center[1] - H / 2) for u, v in path], w)
        x += lw + track
    return faces


def badge_logo(p: P):
    faces = mark_faces(p) + petey_wordmark()
    sketch = faces[0]
    for f in faces[1:]:
        sketch = sketch + f
    # Door view looks at the back from -Z: u (right) is -X, v (up) is +Y.
    mirrored = mirror(sketch, about=Plane.YZ)
    return Pos(0, 0, p.shell_back_z - p.logo_h) * extrude(mirrored, amount=p.logo_h)


def badge_door(p: P):
    di, sb = p.door_in_z, p.shell_back_z
    il = p.out_l / 2 - p.shell_wall
    door = slab(inner(p, p.door_gap), sb, di)
    door = chamfer(door.edges().group_by(Axis.Z)[0], 0.5)        # outer face edge
    for x0, x1 in TONGUE_X:
        door += yz_prism(door_tongue_profile(p), x0, x1)
    cut = []
    # Undercut pockets the snap fingers hook into (open on the inner face)
    for xc in FINGER_X:
        m = FINGER_Y[1] + FINGER_MOUTH           # mouth edge, inboard side
        prof = Polygon((POCKET_OUT, di + 0.1), (m - 0.1, di + 0.1), (m + 1.1, di - 1.1),
                       (POCKET_OUT, di - 1.1), align=None)
        cut.append(yz_prism(prof, xc - FINGER_W / 2 - 0.3, xc + FINGER_W / 2 + 0.3))
    # Nail lip at the thumb scoop: chamfer the inner bottom edge
    lip = Polygon((-(il - p.door_gap) - 0.1, di + 0.1), (-(il - p.door_gap) + 1.0, di + 0.1),
                  (-(il - p.door_gap) - 0.1, di - 1.0), align=None)
    cut.append(yz_prism(lip, -6.0, 6.0))
    return door - union(cut)


# ---------------------------------------------------------------------------
# Base case (2026-10-21): the carrier plus a battery holder on the battery side of its back,
# with a snap-on lid. The rest of the back stays bare, with the speaker window open.
# Event mode adds a box on the speaker side (sound box, two lanyard tunnels) and a full-size
# colour cover screwed over the holder and the box. The holder's own corners carry the other
# two lanyard tunnels.
# ---------------------------------------------------------------------------
HOLDER_X1 = 9.45                   # holder's +X outer face (its +X wall runs from the pocket at 8.05)
HOLDER_X1_SPK = 8.95               # thinner beside the speaker window, which starts at 9.0
HOLDER_SPK_Y = (1.5, 19.2)
HOLDER_RIB_Y = (-30.0, -8.0, 25.0)     # buttresses on the holder's +X face, clear of the window
HOLDER_POCKET_SHIFT = 1.0          # the cell pocket sits 1 mm further from the USB end than in the tray
LID_TONGUE_X = ((-14.0, -5.0), (-2.0, 6.0))
LID_LEAF_XB = 6.05                 # the lid's single leaf spring: anchor block centre, against the +X wall
LID_SCOOP_X = -19.0                # thumb scoop and nail lip at the USB end
HOLDER_SCREWS = ((-19.0, 41.9), (-20.5, -42.1))   # the carrier's two -X rear pilots
EVENT_SCREWS = ((19.0, 41.9), (20.5, -42.1))      # ... and the two +X ones, for the event box
SCREW_SEAT_Z = -21.5               # holder and event-box screw heads (M2x16) sit this deep
SCREW_LEN = 16.0
COVER_SCREWS = ((-24.5, 37.8), (24.5, 37.8), (-24.0, -39.8), (24.0, -39.8))   # M2x6, flush heads
COVER_SCREW_LEN = 6.0
COVER_PILOT_END = -19.5            # cover pilots run from the back face to here
# Lanyard: one U-shaped loop through a block in the holder's top end, both openings on the
# top edge. It sits over the badge's centre of mass in event mode (X -3.6: the battery side
# is heavier), so it hangs straight; from X 0 it would hang about 4.5 degrees off.
LANYARD_X = -3.6
LANYARD_LEG = 3.0                  # half the spacing of the loop's two legs
LANYARD_Z = -15.0                  # as near the carrier as the block allows (centre of mass Z -12)
SOUND_VENT_Y = tuple(-8.0 + 3.0 * i for i in range(9))   # vent slots in the event box's +X wall


def holder_pocket(p: P):
    x0, x1, y0, y1 = bat_pocket(p)
    return x0, x1, y0 + HOLDER_POCKET_SHIFT, y1 + HOLDER_POCKET_SHIFT


def holder_clip(p: P, grow=0.0, z0=-80.0, z1=10.0):
    """Everything on the battery side of the holder's +X face."""
    return bx(-p.out_w / 2 - 5, HOLDER_X1 + grow, -p.out_l / 2 - 5, p.out_l / 2 + 5, z0, z1)


def lanyard_loop(p: P, r=None):
    """U-shaped cord loop: two legs down from the top edge and a bend joining them inside the
    block. Teardrop roof toward -Z (up as the holder prints). With `r`, a plain round bore."""
    hl = p.out_l / 2
    rr = p.tunnel_r if r is None else r
    prof = (Rot(0, 0, 180) * teardrop(rr)) if r is None else Circle(rr)
    yb = hl - 4.0                                  # centre of the bend
    t = None
    for x in (LANYARD_X - LANYARD_LEG, LANYARD_X + LANYARD_LEG):
        leg = through_y(Pos(x, LANYARD_Z) * prof, yb, hl + 2.0)
        t = leg if t is None else t + leg
    start = Plane(origin=(0, yb, 0), x_dir=(1, 0, 0), z_dir=(0, -1, 0))
    bend = revolve(start * (Pos(LANYARD_X - LANYARD_LEG, LANYARD_Z) * prof),
                   axis=Axis((LANYARD_X, yb, 0), (0, 0, 1)), revolution_arc=180)
    if bend.bounding_box().max.Y > yb + 0.5:       # make sure it bends into the block
        bend = revolve(start * (Pos(LANYARD_X - LANYARD_LEG, LANYARD_Z) * prof),
                       axis=Axis((LANYARD_X, yb, 0), (0, 0, 1)), revolution_arc=-180)
    t += bend
    if r is None:
        for x in (LANYARD_X - LANYARD_LEG, LANYARD_X + LANYARD_LEG):
            t += Pos(x, hl, LANYARD_Z) * Rot(90, 0, 0) * Sphere(rr + 0.5)   # soft entries
    return t


def corner_screw_cuts(p: P, x, y, bed_z):
    """A screw into a carrier pilot through a solid corner block: clearance from the bed face,
    head seat at SCREW_SEAT_Z, and a bore above it for the head and the driver."""
    return [cyl_z(x, y, p.board_hole / 2, bed_z + 1, SCREW_SEAT_Z),
            entry_relief(x, y, p.board_hole / 2, bed_z, -1, p.ef),
            cyl_z(x, y, 2.6, p.shell_back_z - 1, SCREW_SEAT_Z)]


def cover_insert_bore(x, y, face_z):
    """A heat-set insert bore going into the block from its rear face, and the clearance for the
    tip of the cover's M2x6 beyond it."""
    return [cyl_z(x, y, INSERT_BORE / 2, face_z - 1, face_z + INSERT_DEPTH),
            cyl_z(x, y, 1.3, face_z, COVER_PILOT_END)]


def wire_drop(p: P, grow=0.0):
    """Where the cell's wire leaves its end (wire end toward USB) and drops into the slot."""
    bx0, bx1, by0, by1 = holder_pocket(p)
    return bx(bx0 + 0.15 - grow, -25.3 + grow, by0 - 1.8 - grow, by0 + 0.01, p.back_z + 0.01, p.back_z - 5.5 - grow)


def battery_holder(p: P):
    """The battery side of the 2026-10-20 badge back, as its own part: the same 36.8 x 65.8
    pocket (Jim: those dimensions are perfect), the case outline on three sides, a straight
    +X wall beside the speaker window, a seat for the snap-on lid, solid corner blocks, and
    the lanyard loop in a block at the top end. Two M2x16 into the carrier's -X corner pilots. Prints carrier
    face down."""
    sf, sb, di = p.back_z, p.shell_back_z, p.door_in_z
    hw, hl = p.out_w / 2, p.out_l / 2
    iw, il = shell_inner_half(p)
    bx0, bx1, by0, by1 = holder_pocket(p)
    top = di + 1.2                                # inside features stop short of the lid

    body = slab(outline(p), sb, sf) & holder_clip(p)
    body = fillet([e for e in body.edges().filter_by(Axis.Z) if abs(e.center().X - HOLDER_X1) < 0.01], 1.5)
    body = chamfer(body.edges().group_by(Axis.Z)[-1], 0.5)   # joint reveal with the carrier
    body = fillet(body.edges().group_by(Axis.Z)[0], 1.0)     # soft back edge
    body -= slab(inner(p), sb - 1, sf + 1) & holder_clip(p, z0=sb - 1, z1=sf + 1) & bx(-hw, bx1, -hl, hl, sb - 1, sf + 1)
    # The +X wall stops at the lid's inner face: the lid runs out over it, flush with its face
    body -= bx(bx1 - 0.01, HOLDER_X1 + 1, -il, il, sb - 1, di)
    body -= bx(HOLDER_X1_SPK, HOLDER_X1 + 1, HOLDER_SPK_Y[0], HOLDER_SPK_Y[1], sb - 1, sf + 1)

    add = []
    # Lid seat: ledge and support wedge along the end walls (none along the cell, as in the tray)
    ledge = slab(inner(p, -0.01), di, di + 1.0) - slab(inner(p, 1.2), di - 1, di + 2)
    wedge = slab(inner(p, -0.01), di + 1.0, di + 2.2) - \
        (Pos(0, 0, di + 1.0) * extrude(inner(p, 1.2), amount=1.2, taper=-45))
    seat = (ledge + wedge) & bx(-hw, bx1 + 0.3, -hl, hl, sb, sf)
    add.append(seat - bx(bx0 - 1.0, bx1 + 1, by0, by1, sf + 1, di - 1))
    # Solid corner blocks up to the lid: screws, lanyard tunnels and cover pilots. The USB-end
    # one also stops the cell; the antenna-end one sits beyond the bay.
    add.append(bx(-hw - 1, -13.6, -hl - 1, by0 - 0.15, sf, di) & slab(outline(p), di, sf))
    add.append(bx(-hw - 1, -16.5, 35.5, hl + 1, sf, di) & slab(outline(p), di, sf))
    add.append(bx(LANYARD_X - 6.5, LANYARD_X + 6.5, 35.5, il + 0.3, sf, di))     # lanyard block
    # Antenna-end pocket wall, and a floor web over the bay behind it
    add.append(bx(bx0 - 0.3, bx1 + 0.3, by1, by1 + 1.6, sf, top))
    add.append(bx(-iw - 0.3, bx1 + 0.3, by1 + 1.5, il + 0.3, sf - 1.2, sf))
    for x, sgn in ((bx0, 1), (bx1, -1)):
        add.append(root_gusset((x + sgn * 0.01, by1 + 1.59), (sgn * 2.5, 0), (0, 2.5), sf, top))
    # Single leaf spring for the lid: the coupon-tested leaf, anchored against the +X wall,
    # with a cell stop on its anchor block
    xb, h0, h1 = LID_LEAF_XB, LEAF_HOOK[0], LEAF_HOOK[1]
    add.append(bx(xb - LEAF_ROOT, bx1 + 0.3, -(il + 0.3), FINGER_Y[1], sf, di + 0.3))
    add.append(root_gusset((xb - LEAF_ROOT + 0.01, -(il + 0.2)), (-1.5, 0), (0, 1.3), sf, di + 0.3))
    add.append(bx(5.0, 7.0, FINGER_Y[1] - 0.1, by0 - 0.15, sf, top))
    add.append(bx(xb - (LEAF_ROOT - 0.1), xb - h0, FINGER_Y[0], FINGER_Y[1], sf, di + 0.3))
    add.append(bx(xb - h0, xb - h1, FINGER_Y[0], FINGER_Y[1], sf, di - 0.9))
    hook = Polygon((FINGER_Y[1] - 0.01, di - 0.9), (FINGER_Y[1] + FINGER_E, di - 0.9 + FINGER_E),
                   (FINGER_Y[1] - 0.01, di - 0.9 + 2 * FINGER_E + 0.1), align=None)
    add.append(yz_prism(hook, xb - h1, xb - h0))
    # Buttresses tying the free +X wall to the carrier face
    for y in HOLDER_RIB_Y:
        rib = Polygon((HOLDER_X1 - 0.01, sf), (HOLDER_X1 + 2.5, sf), (HOLDER_X1 - 0.01, sf - 7.5), align=None)
        add.append(xz_prism(rib, y - 0.6, y + 0.6))
    body = body + union(add)

    cut = []
    for x0, x1 in LID_TONGUE_X:                  # lid tongue grooves in the antenna-end wall
        groove = Polygon((il - 0.2, di + 0.2), (il + 1.1, di + 0.2), (il + 1.1, di - 0.2),
                         (il - 0.2, di - 1.5), align=None)
        cut.append(yz_prism(groove, x0 - 0.4, x1 + 0.4))
    cut.append(bx(xb - 8.0, xb - (h1 + 1.0), -(il + 0.1), FINGER_Y[0], di - 0.1, di + 2.5))   # leaf swing
    cut.append(wire_drop(p))
    for x, y in HOLDER_SCREWS:
        cut += corner_screw_cuts(p, x, y, sf)
    cut.append(lanyard_loop(p))
    for x, y in COVER_SCREWS[0::2]:                # insert bores in the corner blocks, from the lid face
        cut += cover_insert_bore(x, y, di)
    cut.append(Pos(LID_SCOOP_X, -hl + 0.9, sb - 9.0 + 2.4) * Rot(90, 0, 0) * Cylinder(9.0, 3.2))
    return body - union(cut)


def battery_lid(p: P):
    """Snap-on lid over the holder: two tongues into the antenna-end wall, one click at the USB
    end. Holes over the two cover pilots, for event mode."""
    sb, di = p.shell_back_z, p.door_in_z
    il = p.out_l / 2 - p.shell_wall
    lid = slab(inner(p, p.door_gap), sb, di) & holder_clip(p, z0=sb - 1, z1=di + 1)
    lid = chamfer(lid.edges().group_by(Axis.Z)[0], 0.5)        # outer face edge
    for x0, x1 in LID_TONGUE_X:
        lid += yz_prism(door_tongue_profile(p), x0, x1)
    cut = []
    xc = LID_LEAF_XB - FINGER_X[1]                # pocket for the leaf's hook
    m = FINGER_Y[1] + FINGER_MOUTH
    prof = Polygon((POCKET_OUT, di + 0.1), (m - 0.1, di + 0.1), (m + 1.1, di - 1.1), (POCKET_OUT, di - 1.1), align=None)
    cut.append(yz_prism(prof, xc - FINGER_W / 2 - 0.3, xc + FINGER_W / 2 + 0.3))
    lip = Polygon((-(il - p.door_gap) - 0.1, di + 0.1), (-(il - p.door_gap) + 1.0, di + 0.1),
                  (-(il - p.door_gap) - 0.1, di - 1.0), align=None)
    cut.append(yz_prism(lip, LID_SCOOP_X - 6.0, LID_SCOOP_X + 6.0))
    for x, y in COVER_SCREWS[0::2]:
        cut.append(cyl_z(x, y, p.board_hole / 2, sb - 1, di + 1))
    return lid - union(cut)


def event_case(p: P):
    """Event box on the speaker side: the case outline from the holder's +X face out, open
    toward the holder and the carrier, so the speaker window plays into it. Vents in its +X
    wall, two solid corner blocks, two M2x16 into the carrier's +X
    pilots. The colour cover closes its back. Prints front face down."""
    sf, sb = p.back_z, p.shell_back_z
    hw, hl = p.out_w / 2, p.out_l / 2
    iw, il = shell_inner_half(p)
    x0 = HOLDER_X1 + 0.3
    clip = bx(x0, hw + 1, -hl - 1, hl + 1, sb - 1, sf + 1)
    body = slab(outline(p), sb, sf) & clip
    body = chamfer(body.edges().group_by(Axis.Z)[-1], 0.5)   # joint reveal with the carrier
    body = fillet([e for e in body.edges().group_by(Axis.Z)[0] if e.center().X > x0 + 0.5], 1.0)
    body -= slab(inner(p), sb - 1, sf + 1) & bx(x0 - 1, iw, -il, il, sb - 1, sf + 1)
    add = []
    for sy in (-1, 1):                           # corner blocks
        add.append(bx(16.5, hw + 1, sy * 35.5, sy * (hl + 1), sb, sf) & slab(outline(p), sb, sf))
    for y in (-25.0, 28.0):                      # cross ribs from the +X wall, short of the holder
        add.append(bx(20.0, iw + 0.3, y - 0.6, y + 0.6, sb, sf))
    for sy in (-1, 1):                           # stiffen the free ends of the end walls
        add.append(bx(x0, x0 + 2.5, sy * (il - 2.0), sy * (il + 0.3), sb, sf))
    body = body + union(add)
    cut = []
    for x, y in EVENT_SCREWS:
        cut += corner_screw_cuts(p, x, y, sf)
    for x, y in COVER_SCREWS[1::2]:                # insert bores in the corner blocks, from the open back
        cut += cover_insert_bore(x, y, sb)
    zc = (sf + sb) / 2
    for y in SOUND_VENT_Y:
        cut.append(through_x(Pos(y, zc) * SlotOverall(5.0, 1.2, rotation=90), iw - 0.5, hw + 1))
    return body - union(cut)


def event_cover(p: P):
    """Full-size colour cover for event mode: the case outline, 2 mm, screwed over the holder,
    its lid and the event box with four flush M2x6. Prints logo up."""
    zi = p.shell_back_z
    zo = zi - p.door_t
    plate = slab(outline(p), zo, zi)
    plate = chamfer(plate.edges().group_by(Axis.Z)[0], 0.5)     # outer face edge
    cut = []
    for x, y in COVER_SCREWS:
        cut.append(cyl_z(x, y, p.board_hole / 2, zo - 1, zi + 1))
        cut.append(cyl_z(x, y, p.head_d / 2, zo - 1, zo + p.head_depth))
        cut.append(entry_relief(x, y, p.board_hole / 2, zi, -1, p.ef))
    return plate - union(cut)


def event_logo(p: P):
    return Pos(0, 0, -p.door_t) * badge_logo(p)


# ---------------------------------------------------------------------------
# Desk stand: a 20 degree wedge the base case leans in. The holder sits in a pocket, the
# carrier's back rests on the face, and the speaker window opens into a chamber that runs
# forward under the chin to the grille.
# ---------------------------------------------------------------------------
def stand_frame(p: P):
    """Key points of the stand profile in the board's X-Z plane."""
    th = math.radians(p.tilt)
    face = p.back_z - p.stand_reveal
    top_x = -(p.out_w / 2 + p.stand_lip)
    f = (p.out_w / 2 + p.chin, face)                       # front foot, on the desk
    fwd = (math.sin(th), math.cos(th))                     # world forward, in (X, Z)
    b = (f[0] - p.stand_depth * fwd[0], f[1] - p.stand_depth * fwd[1])
    t = (top_x, face)
    t2 = (top_x, face - p.stand_top)
    return f, t, t2, b


def desk_stand(p: P):
    f, t, t2, b = stand_frame(p)
    hw, hl = p.out_w / 2, p.out_l / 2
    hls = hl + p.stand_lip
    face, sb = f[1], p.shell_back_z
    body = xz_prism(Polygon(f, t, t2, b, align=None), -hls, hls)

    def near(pt):
        return [e for e in body.edges().filter_by(Axis.Y)
                if abs(e.center().X - pt[0]) < 0.5 and abs(e.center().Z - pt[1]) < 0.5]
    body = fillet(near(t2), 6.0)
    body = fillet(near(b), 4.0)
    body = fillet(near(f), 1.2)
    body = fillet([e for e in body.edges() if abs(abs(e.center().Y) - hls) < 0.01], 1.0)
    cut = []
    # Holder pocket (squarer corners than the outline, with room for the buttresses)
    g = p.stand_fit
    for r in (p.out_r + g, p.out_r - 0.65):
        cut.append(slab(RectangleRounded(p.out_w + 2 * g, p.out_l + 2 * g, r), sb - 0.3, face + 1) &
                   holder_clip(p, grow=g, z0=sb - 1, z1=face + 2))
    for y in HOLDER_RIB_Y:
        cut.append(bx(HOLDER_X1, HOLDER_X1 + 2.5 + g + 0.3, y - 0.6 - g, y + 0.6 + g, face - 8.0, face + 1))
    # Speaker: a chamber behind the carrier's window, running forward under the 1.2 chin skin
    zx0, zx1, zy0, zy1 = SPK_ZONE
    deep, gy = 3.2, 12.0
    gx0, gx1 = hw + 2.2, f[0] - 5.0
    cut.append(bx(zx0, hw - 0.25, zy0 - 0.2, zy1 + 1.2, face - deep, face + 1))
    cut.append(bx(hw - 1.2, gx1 + 0.8, -gy - 0.8, zy1 + 1.2, face - deep, face - 1.2))
    n = int(2 * gy / 2.1)
    for i in range(n + 1):
        y = (i - n / 2) * 2.1
        cut.append(bx(gx0, gx1, y - 0.45, y + 0.45, face - 1.3, face + 1))
    # Adhesive bumper recesses on the base
    th = math.radians(p.tilt)
    up = (-math.cos(th), math.sin(th))                     # world up, in (X, Z)
    fwd = (math.sin(th), math.cos(th))
    for d in (10.0, p.stand_depth - 10.0):
        for y in (-hl + 10, hl - 10):
            px, pz = f[0] - d * fwd[0], f[1] - d * fwd[1]
            plane = Plane(origin=(px - up[0] * 0.8, y, pz - up[1] * 0.8), z_dir=(up[0], 0, up[1]))
            cut.append(extrude(plane * Circle(5.0), amount=2.0))
    return body - union(cut)


def speaker_model(p: P, envelope=False):
    """Jim's speaker, stuck on the board back beside the microSD socket. The envelope is the
    whole free zone at full allowed height; the nominal box is for pictures."""
    zx0, zx1, zy0, zy1 = SPK_ZONE
    pcb_back = -6.4
    if envelope:
        return bx(zx0, zx1, zy0, zy1, pcb_back - SPK_BELOW, pcb_back - 0.05)
    long, short, t = p.spk
    cx, cy = (zx0 + zx1) / 2, (zy0 + zy1) / 2
    return bx(cx - long / 2, cx + long / 2, cy - short / 2, cy + short / 2, pcb_back - 0.5 - t, pcb_back - 0.5)


# ---------------------------------------------------------------------------
# Build + checks
# ---------------------------------------------------------------------------
def board_solids():
    shape = import_step(BOARD_STEP)
    return [s for s in shape.solids() if abs(s.bounding_box().min.Z + 12.3) > 0.05]   # no camera fitted


def overlap(a, b, tol=0.02):
    ba, bb = a.bounding_box(), b.bounding_box()
    if (ba.max.X < bb.min.X or bb.max.X < ba.min.X or ba.max.Y < bb.min.Y or bb.max.Y < ba.min.Y
            or ba.max.Z < bb.min.Z or bb.max.Z < ba.min.Z):
        return 0.0
    v = (a & b).volume
    return v if v > tol else 0.0


def keepouts(p: P):
    """Things that must stay clear: plugs, cards and the parts' own contents."""
    k = {}
    k['usb_plug'] = through_y(Pos(0, USB_Z) * SlotOverall(12.4, 6.6), -60, -40.2)
    k['sd_card'] = bx(26.95, 36.0, SD_Y[0], SD_Y[1], SD_Z - 0.45, SD_Z + 0.45)
    k['bat_plug'] = bx(-28.3, -25.1, BAT_HDR[2] + 0.9, BAT_HDR[3] - 0.9, -9.4, -6.8)
    k['spk_plug'] = bx(24.2, 27.4, SPK_HDR[2] + 0.9, SPK_HDR[3] - 0.9, -9.4, -6.8)
    k['battery'] = battery_model(p, p.back_z)
    k['speaker'] = speaker_model(p, envelope=True)
    # Jim's speaker as stuck down: 15 x 11 in the zone's +X/+Y corner, with the tape allowance
    zx0, zx1, zy0, zy1 = SPK_ZONE
    k['speaker_body'] = bx(zx1 - p.spk[0], zx1, zy1 - p.spk[1] - 0.3, zy1, -6.4 - SPK_BELOW, -6.45)
    mx0, mx1, my0, my1, mz = MIC
    k['mic'] = bx(mx0, mx1, my0, my1, mz, mz + 1.0)
    # The cell's plug travels in from behind, through the tray and the plate, to the header
    k['bat_plug_path'] = bx(-28.3, -25.1, BAT_HDR[2] + 0.9, BAT_HDR[3] - 0.9, p.shell_back_z, -6.8)
    k['switch_travel'] = bx(SWITCH_TIP_X, SWITCH_TIP_X + 0.25, PWR_Y - 0.8, PWR_Y + 0.8, SWITCH_Z - 0.4, SWITCH_Z + 0.4)
    # Side access that nothing outside the case may block: a paper clip at RESET and BOOT,
    # a thumb on PWR, and a fingernail at the microSD slot
    hw = p.out_w / 2
    k['side_access'] = union([through_x(Pos(y, SWITCH_Z) * Circle(1.2), hw - 0.5, hw + 15) for y in (RESET_Y, BOOT_Y)] +
                             [bx(hw - 0.5, hw + 15, PWR_Y - 4.0, PWR_Y + 4.0, SWITCH_Z - 2.5, SWITCH_Z + 2.5),
                              bx(hw + 0.1, hw + 15, SD_Y[0] - 1.0, SD_Y[1] + 1.0, SD_Z - 2.5, SD_Z + 2.5)])
    # The speaker window, open behind the carrier; the cell's wire in its slot and where it
    # drops off the cell's end
    zx0, zx1, zy0, zy1 = SPK_ZONE
    k['spk_window_open'] = bx(zx0 + 0.05, hw - p.shell_side - 0.05, zy0, zy1 + 1.0, p.shell_back_z - 5, p.back_z)
    k['wire_path'] = (bx(WIRE_SLOT[0] + 0.2, WIRE_SLOT[1] - 0.2, WIRE_SLOT[2] + 0.2, WIRE_SLOT[3] - 0.2,
                         p.back_z + 0.02, p.plate_front_z - 0.02) + wire_drop(p, grow=-0.2))
    # Event mode: every screw's shank core, the four lanyard bores, the speaker's sound path
    zo = p.shell_back_z - p.door_t
    cores = [cyl_z(x, y, 0.8, SCREW_SEAT_Z, SCREW_SEAT_Z + SCREW_LEN) for x, y in HOLDER_SCREWS + EVENT_SCREWS]
    cores += [cyl_z(x, y, 0.8, zo + p.head_depth, zo + p.head_depth + COVER_SCREW_LEN) for x, y in COVER_SCREWS]
    k['screw_cores'] = union(cores)
    k['tunnel_bores'] = lanyard_loop(p, r=1.2)
    k['sound_path'] = bx(HOLDER_X1 + 3.0, 27.0, 4.0, 16.0, p.shell_back_z + 0.5, p.back_z)
    return k


def run_checks(p: P, parts, board):
    ok = True
    def report(label, v, allow=0.0):
        nonlocal ok
        bad = v > allow
        ok &= not bad
        print(f'  {"FAIL" if bad else "ok  "} {label}: {v:.3f} mm3')
    print('Interference checks')
    if board is not None:
        for name in ('carrier',):
            total, worst = 0.0, []
            for s in board:
                v = overlap(parts[name], s)
                if v:
                    total += v
                    worst.append((v, s.bounding_box()))
            report(f'{name} vs board', total)
            for v, b in sorted(worst, key=lambda w: -w[0])[:6]:
                print(f'       {v:7.3f} at X[{b.min.X:.2f},{b.max.X:.2f}] Y[{b.min.Y:.2f},{b.max.Y:.2f}] Z[{b.min.Z:.2f},{b.max.Z:.2f}]')
        # Zero overlap is not enough: this printer grows walls by up to 0.25, so a 0.15 gap to
        # the glass/LCD solid printed as a jam (2026-10-20). That solid has no snug fits.
        lcd = max(board, key=lambda s: s.volume)
        gap = parts['carrier'].distance_to(lcd)
        bad = gap < 0.29
        ok &= not bad
        print(f'  {"FAIL" if bad else "ok  "} carrier gap to glass/LCD: {gap:.2f} mm (need 0.29: the glass rests 0.3 over the rim)')

    k = keepouts(p)
    report('carrier vs USB-C plug', overlap(parts['carrier'], k['usb_plug']))
    report('carrier vs microSD card path', overlap(parts['carrier'], k['sd_card']))
    report('carrier vs BAT plug', overlap(parts['carrier'], k['bat_plug']))
    report('carrier vs SPK plug', overlap(parts['carrier'], k['spk_plug']))
    report('carrier vs PWR switch travel', overlap(parts['carrier'], k['switch_travel']))
    report('battery plug reaches the header through the carrier', overlap(parts['carrier'], k['bat_plug_path']))
    report('battery plug passes through the holder', overlap(parts['battery_holder'], k['bat_plug_path']))
    report("cell's wire has its slot and drop", overlap(parts['carrier'], k['wire_path']) +
           overlap(parts['battery_holder'], k['wire_path']))
    report('carrier vs speaker on the board', overlap(parts['carrier'], k['speaker_body']))
    gap = parts['carrier'].distance_to(k['mic'])
    bad = gap < 0.29
    ok &= not bad
    print(f'  {"FAIL" if bad else "ok  "} carrier gap to the mic: {gap:.2f} mm (need 0.29: 0.15 printed as a ride-up at the USB end)')
    # Base case: carrier, battery holder, lid
    report('carrier vs battery holder', overlap(parts['carrier'], parts['battery_holder']))
    report('holder vs lid', overlap(parts['battery_holder'], parts['battery_lid']))
    report('holder vs battery', overlap(parts['battery_holder'], k['battery']))
    report('lid vs battery', overlap(parts['battery_lid'], k['battery']))
    report('holder vs speaker', overlap(parts['battery_holder'], k['speaker']))
    report('holder leaves the speaker window open', overlap(parts['battery_holder'], k['spk_window_open']))
    # Event mode: the event box, the colour cover over everything
    for a_, b_ in (('event_case', 'carrier'), ('event_case', 'battery_holder'), ('event_case', 'battery_lid'),
                   ('event_cover', 'battery_holder'), ('event_cover', 'battery_lid'), ('event_cover', 'event_case')):
        report(f'{a_} vs {b_}', overlap(parts[a_], parts[b_]))
    report('event box vs speaker', overlap(parts['event_case'], k['speaker']))
    report('event box leaves RESET, BOOT, PWR and microSD reachable', overlap(parts['event_case'], k['side_access']))
    report('event box vs USB-C plug', overlap(parts['event_case'], k['usb_plug']))
    hits = sum(overlap(parts[n], k['screw_cores']) for n in
               ('carrier', 'battery_holder', 'battery_lid', 'event_case', 'event_cover'))
    report('all screws pass clear into their pilots', hits)
    report('lanyard loop open (2.4 bore)', overlap(parts['battery_holder'], k['tunnel_bores']))
    report('lanyard loop clear of every screw', overlap(k['tunnel_bores'], k['screw_cores']))
    report('lanyard loop clear of the lid and cover', overlap(parts['battery_lid'], k['tunnel_bores']) +
           overlap(parts['event_cover'], k['tunnel_bores']))
    report('sound path: speaker window into the event box', overlap(parts['event_case'], k['sound_path']) +
           overlap(parts['battery_holder'], k['sound_path']))
    bite = SCREW_SEAT_Z + SCREW_LEN - p.back_z
    bad = not (2.5 <= bite <= 7.5)
    ok &= not bad
    print(f'  {"FAIL" if bad else "ok  "} M2x{SCREW_LEN:.0f} holder and event-box screws bite {bite:.1f} mm into the 8 mm pilots')
    tip = p.shell_back_z - p.door_t + p.head_depth + COVER_SCREW_LEN
    bad = tip > COVER_PILOT_END
    ok &= not bad
    print(f'  {"FAIL" if bad else "ok  "} M2x{COVER_SCREW_LEN:.0f} cover screws: holder bite {tip - p.door_in_z:.1f} mm, event box {tip - p.shell_back_z:.1f} mm')
    # Heat-set inserts: each screw's tip must come out past its insert's far end, so all 3 mm of
    # the insert's thread is used, and must not hit the bottom of its hole
    far = {'carrier (M2x16)': (SCREW_SEAT_Z + SCREW_LEN, p.back_z + INSERT_LEN, p.back_z + 8.0),
           'holder cover pilots': (tip, p.door_in_z + INSERT_LEN, COVER_PILOT_END),
           'event box cover pilots': (tip, p.shell_back_z + INSERT_LEN, COVER_PILOT_END)}
    for name, (t, insert_end, floor) in far.items():
        bad = not (insert_end <= t <= floor)
        ok &= not bad
        print(f'  {"FAIL" if bad else "ok  "} M2 insert in the {name}: screw tip {t - insert_end:+.2f} mm past the insert, {floor - t:.2f} mm off the hole floor')
    # Desk mode: the base case leans in the stand
    for other in ('carrier', 'battery_holder', 'battery_lid'):
        report(f'desk stand vs {other}', overlap(parts['desk_stand'], parts[other]))
    report('desk stand vs speaker', overlap(parts['desk_stand'], k['speaker']))
    report('desk stand vs USB-C plug', overlap(parts['desk_stand'], k['usb_plug']))
    report('desk stand leaves RESET, BOOT, PWR and microSD reachable', overlap(parts['desk_stand'], k['side_access']))
    # Assembly paths: zero overlap in place is not enough; each loose part must also get there.
    def sweep(model, dz, shrink_y=0.0):
        b = model.bounding_box()
        z0, z1 = (b.min.Z, b.max.Z + dz) if dz > 0 else (b.min.Z + dz, b.max.Z)
        return bx(b.min.X, b.max.X, b.min.Y + shrink_y, b.max.Y - shrink_y, z0, z1)
    door_side = p.shell_back_z - p.back_z - 1.0
    report('battery drops into the holder', overlap(parts['battery_holder'], sweep(k['battery'], door_side)))
    hits = 0.0
    for dz in (0.5, 2.0, 5.0, 10.0, 15.0):
        for n in ('carrier', 'battery_holder', 'battery_lid'):
            hits += overlap(parts['desk_stand'], Pos(0, 0, dz) * parts[n])
    report('base case drops into the stand', hits)
    if board is not None:
        # The board (with its speaker) goes into the carrier glass-up from above; the microSD
        # card has to be out while it does.
        hits = 0.0
        movers = [q for q in board if not (q.bounding_box().min.X > 14.0 and q.bounding_box().min.Y > 20.0
                                           and q.bounding_box().max.Y < 31.2 and q.bounding_box().max.X > 29.0)]
        movers.append(k['speaker_body'])
        for dz in (0.5, 1.5, 3.0, 5.0, 8.0, 12.0):
            for q in movers:
                hits += overlap(parts['carrier'], Pos(0, 0, dz) * q)
        report('board and speaker drop into the carrier', hits)
    return ok


def print_orient(name, part, p: P):
    """Rotate each part onto its print face, sitting on Z=0."""
    if name == 'carrier':
        q = part                                  # back face down
    elif name in ('badge_shell', 'battery_holder'):
        q = Rot(180, 0, 0) * part                 # front face (carrier side) down
    elif name == 'battery_lid':
        q = Rot(180, 0, 0) * part                 # inner face down, like the door
    elif name == 'event_case':
        q = Rot(180, 0, 0) * part                 # front face (carrier side) down
    elif name in ('event_cover', 'event_cover_print'):
        q = Rot(180, 0, 0) * part                 # inner face down, logo up
    elif name in ('badge_door', 'badge_door_print', 'badge_logo'):
        q = Rot(180, 0, 0) * part                 # inner face down, logo up
    elif name == 'desk_stand':
        f, t, t2, b = stand_frame(p)
        ang = math.degrees(math.atan2(b[1] - t2[1], b[0] - t2[0]))
        q = Rot(0, ang, 0) * part                 # flat back down
        if q.bounding_box().max.Z - q.bounding_box().min.Z > 70:
            q = Rot(0, 180, 0) * q
    else:
        q = part
    bb = q.bounding_box()
    return Pos(-(bb.min.X + bb.max.X) / 2, -(bb.min.Y + bb.max.Y) / 2, -bb.min.Z) * q


def baked(part):
    """Flatten any compound-level location into the solids before export."""
    # Move each solid's placement into its geometry: build123d's glTF writer leaves a located
    # shape's translation in Z-up coordinates under its Y-up rotation.
    from OCP.BRepBuilderAPI import BRepBuilderAPI_Transform
    from OCP.TopLoc import TopLoc_Location
    solids = []
    for s in part.solids():
        trsf = s.wrapped.Location().Transformation()
        moved = BRepBuilderAPI_Transform(s.wrapped.Located(TopLoc_Location()), trsf, True).Shape()
        solids.append(Solid(moved))
    return Compound(children=solids) if len(solids) > 1 else solids[0]


def snap_coupons(parts):
    """A corner of the shell with one finger, and the matching corner of the door: a
    ten-minute print that tests the click and pull-off before committing to the full parts."""
    xc = FINGER_X[1]
    # The shell piece carries the whole right-hand leaf, from its centre block out, plus a
    # length of ledge beyond it for the door piece to rest on.
    win = bx(-LEAF_ROOT - 0.3, xc + 6.5, -47.0, -36.0, -40.0, 0.0)
    shell = parts['badge_shell'] & win
    door = parts['badge_door'] & bx(xc - 5.5, xc + 5.5, -45.0, -37.5, -40.0, 0.0)
    return shell, door


def snap_stl(path):
    """Round STL vertices to 1 micron. The print transforms leave bed-face vertices at
    about -1e-15 instead of 0, which FreeCAD's mesh check reports as self-intersections."""
    import numpy as np
    data = bytearray(Path(path).read_bytes())
    n = int.from_bytes(data[80:84], 'little')
    rec = np.frombuffer(data, dtype=np.dtype([('n', '<f4', 3), ('v', '<f4', (3, 3)), ('a', '<u2')]),
                        count=n, offset=84).copy()
    rec['v'] = np.round(rec['v'].astype(np.float64), 3).astype(np.float32) + np.float32(0.0)
    data[84:84 + n * 50] = rec.tobytes()
    Path(path).write_bytes(bytes(data))


def export_print_stl(part, path):
    export_stl(baked(part), path, tolerance=0.01, angular_tolerance=0.15)
    snap_stl(path)


def print_orient_door(part, whole):
    """Same transform as the printed door, so body and logo stay registered."""
    q, w = Rot(180, 0, 0) * part, Rot(180, 0, 0) * whole
    bb = w.bounding_box()
    return Pos(-(bb.min.X + bb.max.X) / 2, -(bb.min.Y + bb.max.Y) / 2, -bb.min.Z) * q


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--fast', action='store_true', help='skip the board STEP interference check')
    args = ap.parse_args()
    OUT.mkdir(exist_ok=True)
    p = P()
    parts = {}
    for name, fn in (('carrier', carrier), ('badge_shell', badge_shell), ('badge_door', badge_door),
                     ('badge_logo', badge_logo), ('desk_stand', desk_stand), ('battery_holder', battery_holder),
                     ('battery_lid', battery_lid), ('event_case', event_case), ('event_cover', event_cover),
                     ('event_logo', event_logo)):
        t = time.time()
        parts[name] = fn(p)
        q = parts[name]
        print(f'{name:12s} {time.time()-t:5.1f}s  vol {q.volume:8.0f} mm3  solids {len(q.solids())}  valid {q.is_valid}')
    parts['badge_door_print'] = parts['badge_door'] + parts['badge_logo']
    parts['event_cover_print'] = parts['event_cover'] + parts['event_logo']
    board = None if args.fast else board_solids()
    ok = run_checks(p, parts, board)
    k = keepouts(p)
    extras = {'battery_badge': k['battery'], 'speaker': speaker_model(p)}
    for name, part in {**parts, **extras}.items():
        export_gltf(baked(part), OUT / f'{name}.glb', binary=True, linear_deflection=0.02, angular_deflection=0.2)
    # Two-part 3MF of the door (body + logo) for slicers that assign filament per part
    m = Mesher()
    for name in ('badge_door', 'badge_logo'):
        m.add_shape(baked(print_orient_door(parts[name], parts['badge_door_print'])), part_number=name,
                    linear_deflection=0.01, angular_deflection=0.15)
    m.write(str(OUT / 'print_badge_door_2color.3mf'))
    m = Mesher()
    for name in ('event_cover', 'event_logo'):
        m.add_shape(baked(print_orient_door(parts[name], parts['event_cover_print'])), part_number=name,
                    linear_deflection=0.01, angular_deflection=0.15)
    m.write(str(OUT / 'print_event_cover_2color.3mf'))
    for name in ('badge_door', 'badge_logo'):
        export_gltf(baked(print_orient_door(parts[name], parts['badge_door_print'])), OUT / f'print_{name}.glb',
                    binary=True, linear_deflection=0.02, angular_deflection=0.2)
    # badge_shell (the 2026-10-20 battery tray) is no longer printed; it still makes snap coupon A
    for name in ('carrier', 'battery_holder', 'battery_lid', 'desk_stand', 'event_case', 'event_cover_print'):
        q = print_orient(name, parts[name], p)
        export_print_stl(q, OUT / f'print_{name}.stl')
        export_gltf(baked(q), OUT / f'print_{name}.glb', binary=True, linear_deflection=0.02, angular_deflection=0.2)
        export_step(baked(parts[name]), OUT / f'{name}.step')
    shell_c, door_c = snap_coupons(parts)
    for name, q in (('snap_coupon_shell', print_orient('badge_shell', shell_c, p)),
                    ('snap_coupon_door', print_orient('badge_door', door_c, p))):
        export_print_stl(q, OUT / f'print_{name}.stl')
    print('dimensions (board frame): base case glass-front to battery lid', round(1.1 - p.shell_back_z, 2),
          'mm; event mode to logo', round(1.1 - (p.shell_back_z - p.door_t - p.logo_h), 2),
          'mm; carrier alone', round(1.1 - p.back_z, 2), 'mm')
    print('ALL CHECKS PASS' if ok else 'CHECKS FAILED')
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
