"""V12: rear supports relieved after Jim's V11 coupon clamped the button."""
from pathlib import Path
import sys
sys.path.insert(0, str(Path(__file__).resolve().parent))
import button_mount_geometry as previous
from build123d import Pos, Axis, chamfer
pc = previous.pc
key = previous.key
key_loading_sweep = previous.key_loading_sweep
key_press_sweep = previous.key_press_sweep
KEY_FLOOR = previous.KEY_FLOOR
PAD_TOP = previous.PAD_TOP-.4  # 0.6 mm below nominal key floor; V11 had 0.2
SUPPORT_X = (-32.7, -31.5)    # relieve both sides by 0.1 mm
SUPPORT_LEAD = .2            # break all four top edges; retain a flat bearing land
ROOF = previous.ROOF
OUTER_STOP, INNER_STOP = previous.OUTER_STOP, previous.INNER_STOP


def union(parts):
    return parts[0].fuse(*parts[1:])


def pocket_cut(y):
    # Wider entrance below the operating collar pocket; the upper pocket retains
    # the original positive axial stops. No ear slots or shared keeper channel.
    return union([
        pc.bx(-33.15, -31.05, y-2.8, y+2.8, pc.PLATE_BACK-.1, -10.39),
        pc.bx(-33, -31.2, y-2.8, y+2.8, -10.4, ROOF),
        pc.bx(-pc.HALF_W-1, -32.75, y-2, y+2, pc.PLATE_BACK-.1, pc.KEY_Z),
        pc.bx(-31.45, -30.30, y-1.55, y+1.55, pc.PLATE_BACK-.1, pc.KEY_Z),
        pc.cyl_x(y, pc.KEY_Z, 1.35, -31.3, pc.CAV[0]+.05),
    ])


def frame(baseline):
    # Fill the legacy shared blind collar void, then make individual seated pockets.
    filled = baseline.fuse(pc.bx(-33, -31.2, -29.6, -6, -10.4, -5.4))
    return filled.cut(*[pocket_cut(y) for y in pc.KEY_Y])


def rear_supports():
    parts = []
    for y in pc.KEY_Y:
        # The feet overlap the existing rear wall and floor. Above the seam only
        # the narrow support enters its pocket. V12 lowers its top 0.4 mm and
        # relieves the sides after the physical V11 coupon jammed on closure.
        parts.extend([
            pc.bx(-34.4, -31.4, y-2.4, y+2.4,
                  pc.BACK_Z+pc.BACK_T-.1, pc.PLATE_BACK-.3),
            chamfer(pc.bx(*SUPPORT_X, y-2.4, y+2.4,
                          pc.BACK_Z+pc.BACK_T-.1, PAD_TOP).edges().filter_by_position(
                              Axis.Z, PAD_TOP-.001, PAD_TOP+.001), SUPPORT_LEAD),
        ])
    return union(parts)


def rear(baseline):
    return baseline.fuse(rear_supports())


def support_closing_sweep(depth=18):
    # Every added support is a vertical prism; extend its bottom for the complete
    # straight closing path. Existing rear geometry never crosses the seam.
    parts = []
    for y in pc.KEY_Y:
        parts.extend([
            pc.bx(-34.4, -31.4, y-2.4, y+2.4,
                  pc.BACK_Z+pc.BACK_T-.1-depth, pc.PLATE_BACK-.3),
            pc.bx(*SUPPORT_X, y-2.4, y+2.4,
                  pc.BACK_Z+pc.BACK_T-.1-depth, PAD_TOP),
        ])
    return union(parts)


def coupon(front, back):
    y = pc.KEY_Y[1]
    # Exact section of production geometry, with 0.1 added to the outer skin
    # to represent Jim's measured 5.0 mm instead of nominal 4.9 mm gross rim.
    region = pc.bx(-35.8, -30.8, y-5.5, y+5.5, pc.BACK_Z, pc.RIM_Z)
    skin = pc.bx(-35.8, -35.69, y-5.5, y+5.5, pc.PLATE_BACK, pc.RIM_Z)
    front_sample = (front & region).fuse(skin).cut(pocket_cut(y),
        pc.cyl_x(y, pc.KEY_Z, 1.8, -36.8, -32.9))
    rear_sample = back & region
    return front_sample, rear_sample
