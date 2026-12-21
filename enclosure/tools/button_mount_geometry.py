"""Rear-loadable button mount; keeper is trapped by the unchanged rear cover."""
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import petey_p4_case as pc
from build123d import Pos,extrude

KEY_PROJECTION=pc.KEY_OUT  # retains 1.5 mm with measured 5.0 mm rim versus nominal 4.9 mm
LOAD_CLEAR=.15
PORT_SIDE_CLEAR=.20
EAR_Y=[(a+b)/2 for a,b in zip(sorted(pc.KEY_Y),sorted(pc.KEY_Y)[1:])]
KEY_FLOOR=pc.KEY_Z-.8
PAD_TOP=KEY_FLOOR-.2
ROOF=pc.KEY_Z+2.4  # 0.2 mm above collar
COLLAR_OUT,COLLAR_IN=-32.8,-31.9  # 0.9 mm collar, 0.2 mm entry clearance to outer pocket stop
OUTER_STOP=-33-COLLAR_OUT
INNER_STOP=-31.2-COLLAR_IN

def union(parts):return parts[0].fuse(*parts[1:])

def key():
    k=pc.bx(COLLAR_OUT,COLLAR_IN,-2.6,2.6,KEY_FLOOR,pc.KEY_Z+2.2)
    k+=pc.cyl_x(0,pc.KEY_Z,1.5,-pc.HALF_W-KEY_PROJECTION,COLLAR_OUT+.01)
    # Flat printable contact pad stays below the PCB even with 0.2 mm vertical play.
    k+=pc.bx(-31.91,-30.65,-.7,.7,KEY_FLOOR,pc.KEY_Z+.4)
    return k & pc.bx(-40,-29,-3,3,KEY_FLOOR,pc.KEY_Z+3)

def loading_cut():
    z0=pc.PLATE_BACK-.1
    cuts=[pc.bx(-33-LOAD_CLEAR,-31.2+LOAD_CLEAR,-29.6-LOAD_CLEAR,-6+LOAD_CLEAR,z0,-10.4+.01)]
    for y in pc.KEY_Y:
        cuts.extend([pc.bx(-pc.HALF_W-1,-32.9+LOAD_CLEAR,y-1.8-PORT_SIDE_CLEAR,y+1.8+PORT_SIDE_CLEAR,z0,pc.KEY_Z),
                     pc.bx(-31.3-LOAD_CLEAR,-30.45+LOAD_CLEAR,y-1.35-PORT_SIDE_CLEAR,y+1.35+PORT_SIDE_CLEAR,z0,pc.KEY_Z),
                     pc.cyl_x(y,pc.KEY_Z,1.35,-31.3,pc.CAV[0]+.05)])
    for y in EAR_Y:
        cuts.append(pc.bx(-35-LOAD_CLEAR,-32.9+LOAD_CLEAR,y-.8-LOAD_CLEAR,y+.8+LOAD_CLEAR,z0,-10.4))
    return union(cuts)

def roof_guides():
    return union([pc.bx(-33,-31.2,y-2.8,y+2.8,ROOF,-5.39) for y in pc.KEY_Y])

def frame(old):return old.fuse(roof_guides()).cut(loading_cut())

def keeper(old):
    z0=pc.PLATE_BACK
    parts=[pc.bx(-33,-31.2,-29.6,-6,z0,-10.4+.01)]
    for y in pc.KEY_Y:
        parts.extend([pc.bx(-pc.HALF_W-1,-32.9,y-1.8,y+1.8,z0,PAD_TOP),
                      pc.bx(-31.3,-30.45,y-1.35,y+1.35,z0,PAD_TOP)])
    for y in EAR_Y:parts.append(pc.bx(-35,-32.9,y-.8,y+.8,z0,-10.4))
    k=old & union(parts)
    for y in pc.KEY_Y:
        k=k.cut(pc.cyl_x(y,pc.KEY_Z,2.0,-pc.HALF_W-1,-32.9),
                pc.cyl_x(y,pc.KEY_Z,1.45,-31.3,pc.CAV[0]+.05))
    pads=[pc.bx(-32.8,-31.4,y-2.4,y+2.4,z0,PAD_TOP) for y in pc.KEY_Y]
    return k.fuse(*pads)

def key_loading_sweep(depth=14):
    k=key()
    # Exact vertical sweeps of the D-profile stem, rectangular collar and contact pad.
    mid=pc.bx(-pc.HALF_W-KEY_PROJECTION,COLLAR_OUT+.01,-1.5,1.5,pc.KEY_Z-depth,pc.KEY_Z)
    collar=pc.bx(COLLAR_OUT,COLLAR_IN,-2.6,2.6,KEY_FLOOR-depth,pc.KEY_Z+2.2)
    pad=pc.bx(-31.91,-30.65,-.7,.7,KEY_FLOOR-depth,pc.KEY_Z+.4)
    return k.fuse(Pos(0,0,-depth)*k,mid,collar,pad)

def key_press_sweep(start=OUTER_STOP,end=INNER_STOP):
    k=pc.bx(COLLAR_OUT+start,COLLAR_IN+end,-2.6,2.6,KEY_FLOOR,pc.KEY_Z+2.2)
    k+=pc.cyl_x(0,pc.KEY_Z,1.5,-pc.HALF_W-KEY_PROJECTION+start,COLLAR_OUT+.01+end)
    k+=pc.bx(-31.91+start,-30.65+end,-.7,.7,KEY_FLOOR,pc.KEY_Z+.4)
    return k & pc.bx(-41,-28,-3,3,KEY_FLOOR,pc.KEY_Z+3)

def keeper_loading_sweep(part,depth=14):
    bottom=[]
    for f in part.faces():
        b=f.bounding_box()
        if abs(b.min.Z-pc.PLATE_BACK)<1e-7 and abs(b.max.Z-pc.PLATE_BACK)<1e-7:
            bottom.append(extrude(f,amount=depth,dir=(0,0,-1)))
    assert bottom
    return part.fuse(*bottom)
