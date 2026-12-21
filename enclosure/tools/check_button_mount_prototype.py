"""Fast geometry review before committing the new mounting to production source."""
import button_mount_geometry as b
from build123d import import_step,Pos
pc=b.pc
base=pc.HERE/'out/daily_v9/Petey_P4_SD_Access_20261125/STEP'
old=import_step(base/'frame_repair.step');back=import_step(base/'back_repair.step')
f=b.frame(old);r=b.keeper(old);k=b.key();ls=b.key_loading_sweep();rs=b.keeper_loading_sweep(r);ps=b.key_press_sweep()
for name,s in [('frame',f),('keeper',r),('key',k),('load sweep',ls),('keeper sweep',rs)]:
    print(name,s.is_valid,len(s.solids()),pc.vol(s),flush=True)
print('keeper/frame',pc.vol(r & f),'keeper/back',pc.vol(r & back),'keeper path/frame',pc.vol(rs & f),flush=True)
for y in pc.KEY_Y:
    print('key',y,'load/frame',pc.vol((Pos(0,y,0)*ls)&f),'load/other keys',
          sum(pc.vol((Pos(0,y,0)*ls)&(Pos(0,yy,0)*k)) for yy in pc.KEY_Y if yy!=y),
          'keeper path/key',pc.vol(rs & (Pos(0,y,0)*k)),
          'press/frame',pc.vol(f & (Pos(0,y,0)*ps)),
          'press/keeper',pc.vol(r & (Pos(0,y,0)*ps)),flush=True)
    for dy in (-.15,.15):
        print(' keeper Y shift',dy,'press collision',pc.vol((Pos(0,dy,0)*r)&(Pos(0,y,0)*ps)),flush=True)
print('body done',flush=True)
