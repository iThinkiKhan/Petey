"""Current button mount: 3.2 mm bed band, 1.9 mm travel, integral rear capture."""
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent))
import wide_button_groove as original
pc=original.pc
previous=original.previous
key=original.key
key_loading_sweep=original.key_loading_sweep
KEY_FLOOR,PAD_TOP,ROOF=original.KEY_FLOOR,original.PAD_TOP,original.ROOF
POCKET_OUT,POCKET_IN=-34.0,-31.2
POCKET_WIDTH=POCKET_IN-POCKET_OUT
OUTER_STOP=POCKET_OUT-previous.COLLAR_OUT
INNER_STOP=POCKET_IN-previous.COLLAR_IN
BED_BAND=3.2
WIDE_START=pc.PLATE_BACK+BED_BAND
union=original.union


def key_press_sweep(start=OUTER_STOP,end=INNER_STOP):
    return previous.key_press_sweep(start,end)


def capture_extensions():
    # A straight post rises from each existing rear support through the outer
    # stem-loading slot. It passes the stronger bed band during rear assembly,
    # supports the outward-shifted collar/stem, and has no printed overhang.
    return union([pc.bx(-34.3,-33.3,y-1.6,y+1.6,
        pc.PLATE_BACK-.31,PAD_TOP) for y in pc.KEY_Y])


def rear(baseline):return baseline.fuse(capture_extensions())


def rear_supports():return original.rear_supports().fuse(capture_extensions())


def support_closing_sweep(depth=18):
    posts=union([pc.bx(-34.3,-33.3,y-1.6,y+1.6,
        pc.BACK_Z+pc.BACK_T-.1-depth,PAD_TOP) for y in pc.KEY_Y])
    return original.support_closing_sweep(depth).fuse(posts)


def pocket_cut(y):
    return union([
        # Original V11 loading throat below the operating pocket: restore its
        # first-layer footprint, without widening the cut down to the bed.
        pc.bx(-33.15,-31.05,y-2.8,y+2.8,pc.PLATE_BACK-.1,-10.39),
        pc.bx(-33,-31.2,y-2.8,y+2.8,-10.4,WIDE_START+.01),
        pc.bx(POCKET_OUT,POCKET_IN,y-2.8,y+2.8,WIDE_START,ROOF),
        pc.bx(-pc.HALF_W-1,-32.75,y-2,y+2,pc.PLATE_BACK-.1,pc.KEY_Z),
        pc.bx(-31.45,-30.30,y-1.55,y+1.55,pc.PLATE_BACK-.1,pc.KEY_Z),
        pc.cyl_x(y,pc.KEY_Z,1.35,-31.3,pc.CAV[0]+.05),
    ])


def frame(baseline):
    filled=baseline.fuse(pc.bx(-33,-31.2,-29.6,-6,-10.4,-5.4))
    return filled.cut(*[pocket_cut(y) for y in pc.KEY_Y])


def coupon_front(front):
    y=pc.KEY_Y[1]
    region=pc.bx(-35.8,-30.8,y-5.5,y+5.5,pc.PLATE_BACK,pc.RIM_Z)
    skin=pc.bx(-35.8,-35.69,y-5.5,y+5.5,pc.PLATE_BACK,pc.RIM_Z)
    return (front&region).fuse(skin).cut(pocket_cut(y),
        pc.cyl_x(y,pc.KEY_Z,1.8,-36.8,-32.9))
