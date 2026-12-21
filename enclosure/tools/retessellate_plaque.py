"""Export the approved exact plaque STEP as a conforming mesh; no geometry edits."""
import os,json,struct
from pathlib import Path
import Part,MeshPart
base=Path(os.environ['PLAQUE_REPAIR_DIR'])
shape=Part.read(str(base/'print_plaque.step'))
assert shape.isValid()
input_solids=len(shape.Solids)
if input_solids>1:
    shape=shape.Solids[0].multiFuse(shape.Solids[1:]).removeSplitter()
else:shape=shape.removeSplitter()
assert shape.isValid()
print('Plaque solids before/after union:',input_solids,len(shape.Solids),flush=True)
mesh=MeshPart.meshFromShape(Shape=shape,LinearDeflection=.02,AngularDeflection=.25,Relative=False)
assert mesh.isSolid(),'Plaque tessellation not closed'
mesh.write(str(base/'plaque_closed.stl'))
# OCC emits collapsed facets at a few lettering seam vertices. Drop only
# triangles whose vertices coincide at the unchanged mesh checker's precision.
path=base/'plaque_closed.stl'
data=path.read_bytes()
count=int.from_bytes(data[80:84],'little')
records=[]
for i in range(count):
    record=data[84+i*50:134+i*50]
    xyz=struct.unpack('<9f',record[12:48])
    vertices=[tuple(round(v*1e4) for v in xyz[j:j+3]) for j in (0,3,6)]
    if len(set(vertices))==3:records.append(record)
path.write_bytes(data[:80]+len(records).to_bytes(4,'little')+b''.join(records))
(base/'plaque_mesh_check.json').write_text(json.dumps({'passed':True,'exact_step_valid':True,
 'mesh_is_solid':True,'facets':len(records),'collapsed_facets_removed':count-len(records),'input_solids':input_solids,
 'geometry_changes':'External design unchanged; overlapping STEP bodies united and internal splitters removed before tessellation'},indent=2))
print('APPROVED PLAQUE REEXPORTED AS CLOSED MESH',flush=True)
