"""Put the three current coupon meshes into one model-only STL, flat on the bed."""
from pathlib import Path
import sys,hashlib
import numpy as np
sys.path.insert(0,str(Path(__file__).resolve().parent))
import render as r
from build123d import Vector
root=r.pc.HERE
current=root if (root/'Coupon').is_dir() else root.parent if (root.parent/'Coupon').is_dir() else root/'current'
output=root/'PRINT_THIS_COUPON.stl' if current==root/'current' else current/'PRINT_THIS_COUPON.stl'
dtype=np.dtype([('n','<f4',3),('v','<f4',(3,3)),('a','<u2')])
names=['01_front_coupon_SUPPORTED_2p4mm.stl','02_rear_coupon_REUSE_V11.stl','03_button_REUSE_V11.stl']
parts=[];next_x=0.0
for name in names:
    data=(current/'Coupon'/name).read_bytes()
    count=int.from_bytes(data[80:84],'little')
    assert len(data)==84+50*count
    triangles=np.frombuffer(data,dtype=dtype,count=count,offset=84).copy()
    points=triangles['v'].astype(np.float64)
    lower,upper=points.min(axis=(0,1)),points.max(axis=(0,1))
    assert abs(lower[2])<1e-5,'Source part is not flat on Z=0'
    points+=np.array([next_x-lower[0],-lower[1],0])
    triangles['v']=points.astype(np.float32)
    parts.append(triangles)
    next_x+=upper[0]-lower[0]+8.0
combined=np.concatenate(parts)
header=b'PETEY COMPLETE COUPON: FRONT + REAR + ONE BUTTON; MODEL ONLY'.ljust(80,b' ')
output.write_bytes(header+len(combined).to_bytes(4,'little')+combined.tobytes())

# Require precisely three disconnected, closed input pieces, all on the bed.
vertices,inverse=np.unique(np.round(combined['v'].astype(float)*1e4).astype(np.int64).reshape(-1,3),axis=0,return_inverse=True)
parent=list(range(len(vertices)))
def find(a):
    while parent[a]!=a:parent[a]=parent[parent[a]];a=parent[a]
    return a
for a,b,c in inverse.reshape(-1,3):
    parent[find(b)]=find(a);parent[find(c)]=find(a)
assert len({find(i) for i in range(len(vertices))})==3
bounds=combined['v'].reshape(-1,3)
extent=bounds.max(axis=0)-bounds.min(axis=0)
assert extent[0]<=220 and extent[1]<=220 and extent[2]<=250
for piece in parts:assert abs(piece['v'][:,:,2].min())<1e-5

class Mesh:
    def __init__(self,piece):self.points=piece['v'].reshape(-1,3)
    def tessellate(self,*args):
        return [Vector(*(float(n) for n in p)) for p in self.points],np.arange(len(self.points)).reshape(-1,3)
colors=[(111,143,163),(115,139,125),(235,142,48)]
picture=r.panel(r.render([(Mesh(p),c) for p,c in zip(parts,colors)],-60,40,17),
    'Complete coupon - all THREE pieces in one STL',
    ['Front pocket + rear support + one button. All flat faces are on the bed.',
     'Import as model only and use your PETG preset. No G-code or slicer settings.'])
picture.save(current/'print_preview.png')
print('Complete set:',output,flush=True)
print('Three pieces; size mm:',[round(float(n),2) for n in extent],flush=True)
print('SHA256:',hashlib.sha256(output.read_bytes()).hexdigest(),flush=True)
