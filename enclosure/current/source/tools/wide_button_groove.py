"""V13: widen the collar groove along the stem; retain the V11 inward stop."""
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent))
import button_mount_geometry as previous
pc=previous.pc
key=previous.key
key_loading_sweep=previous.key_loading_sweep
KEY_FLOOR=previous.KEY_FLOOR
PAD_TOP=previous.PAD_TOP  # V11 rear, unchanged; V12 support change withdrawn
ROOF=previous.ROOF
POCKET_OUT,POCKET_IN=-33.6,-31.2
POCKET_WIDTH=POCKET_IN-POCKET_OUT
OUTER_STOP=POCKET_OUT-previous.COLLAR_OUT
INNER_STOP=POCKET_IN-previous.COLLAR_IN


def union(parts):return parts[0].fuse(*parts[1:])


def key_press_sweep(start=OUTER_STOP,end=INNER_STOP):
    return previous.key_press_sweep(start,end)


def pocket_cut(y):
    return union([
        pc.bx(POCKET_OUT-.15,POCKET_IN+.15,y-2.8,y+2.8,pc.PLATE_BACK-.1,-10.39),
        pc.bx(POCKET_OUT,POCKET_IN,y-2.8,y+2.8,-10.4,ROOF),
        pc.bx(-pc.HALF_W-1,-32.75,y-2,y+2,pc.PLATE_BACK-.1,pc.KEY_Z),
        pc.bx(-31.45,-30.30,y-1.55,y+1.55,pc.PLATE_BACK-.1,pc.KEY_Z),
        pc.cyl_x(y,pc.KEY_Z,1.35,-31.3,pc.CAV[0]+.05),
    ])


def frame(baseline):
    filled=baseline.fuse(pc.bx(-33,-31.2,-29.6,-6,-10.4,-5.4))
    return filled.cut(*[pocket_cut(y) for y in pc.KEY_Y])


def rear_supports():
    # Reproduce the V11 support for sweep/capture checks only. The exported rear
    # and rear coupon are frozen exact V11 reference geometry, not regenerated.
    parts=[]
    for y in pc.KEY_Y:
        parts.extend([
            pc.bx(-34.4,-31.4,y-2.4,y+2.4,pc.BACK_Z+pc.BACK_T-.1,pc.PLATE_BACK-.3),
            pc.bx(-32.8,-31.4,y-2.4,y+2.4,pc.BACK_Z+pc.BACK_T-.1,PAD_TOP),
        ])
    return union(parts)


def support_closing_sweep(depth=18):
    parts=[]
    for y in pc.KEY_Y:
        parts.extend([
            pc.bx(-34.4,-31.4,y-2.4,y+2.4,pc.BACK_Z+pc.BACK_T-.1-depth,pc.PLATE_BACK-.3),
            pc.bx(-32.8,-31.4,y-2.4,y+2.4,pc.BACK_Z+pc.BACK_T-.1-depth,PAD_TOP),
        ])
    return union(parts)


def coupon_front(front):
    y=pc.KEY_Y[1]
    region=pc.bx(-35.8,-30.8,y-5.5,y+5.5,pc.PLATE_BACK,pc.RIM_Z)
    skin=pc.bx(-35.8,-35.69,y-5.5,y+5.5,pc.PLATE_BACK,pc.RIM_Z)
    return (front&region).fuse(skin).cut(pocket_cut(y),
        pc.cyl_x(y,pc.KEY_Z,1.8,-36.8,-32.9))
