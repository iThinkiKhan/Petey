"""List the objects in a 3MF with volume, size and placement (for comparing parts)."""
import sys
import xml.etree.ElementTree as ET
import zipfile

import numpy as np

path = sys.argv[1]
z = zipfile.ZipFile(path)
root = ET.fromstring(z.read('3D/3dmodel.model'))
ns = {'m': 'http://schemas.microsoft.com/3dmanufacturing/core/2015/02'}
objs = {}
for o in root.iter('{%s}object' % ns['m']):
    mesh = o.find('m:mesh', ns)
    if mesh is None:
        continue
    v = np.array([[float(x.get(a)) for a in 'xyz'] for x in mesh.find('m:vertices', ns)])
    t = np.array([[int(x.get(a)) for a in ('v1', 'v2', 'v3')] for x in mesh.find('m:triangles', ns)])
    tri = v[t]
    vol = np.einsum('ij,ij->i', tri[:, 0], np.cross(tri[:, 1], tri[:, 2])).sum() / 6
    objs[o.get('id')] = (o.get('name'), vol, v.min(0), v.max(0), len(t))
for oid, (name, vol, lo, hi, n) in objs.items():
    size = hi - lo
    print('id %-3s %-40s vol %9.2f  size %6.2f x %6.2f x %5.2f  z %.2f..%.2f  tris %d' % (
        oid, name, vol, size[0], size[1], size[2], lo[2], hi[2], n))
build = root.find('m:build', ns)
for item in build:
    print('build item', item.get('objectid'), item.get('transform'))
