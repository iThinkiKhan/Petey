"""Check binary STLs for open or non-manifold edges and degenerate triangles.

    python tools/stl_check.py out/print_*.stl
"""
import sys
from collections import Counter

import numpy as np


def load(path):
    data = open(path, 'rb').read()
    n = int.from_bytes(data[80:84], 'little')
    rec = np.frombuffer(data[84:84 + n * 50], dtype=np.dtype([('n', '<f4', 3), ('v', '<f4', (3, 3)), ('a', '<u2')]))
    return rec['v'].astype(np.float64)


def check(path):
    tri = load(path)
    key = np.round(tri * 1e4).astype(np.int64)            # weld at 0.1 micron
    verts, inv = np.unique(key.reshape(-1, 3), axis=0, return_inverse=True)
    faces = inv.reshape(-1, 3)
    degenerate = int(np.sum((faces[:, 0] == faces[:, 1]) | (faces[:, 1] == faces[:, 2]) | (faces[:, 0] == faces[:, 2])))
    edges = Counter()
    for a, b, c in faces:
        for u, v in ((a, b), (b, c), (c, a)):
            edges[(min(u, v), max(u, v))] += 1
    bad = [(e, k) for e, k in edges.items() if k != 2]
    print(f'{path}: {len(faces)} triangles, {len(bad)} bad edges, {degenerate} degenerate')
    for (u, v), k in bad[:12]:
        p = (verts[u] + verts[v]) / 2e4
        print(f'   used {k}x at ({p[0]:.2f}, {p[1]:.2f}, {p[2]:.2f}), length {np.linalg.norm(verts[u] - verts[v]) / 1e4:.3f}')
    return not bad and not degenerate


if __name__ == '__main__':
    ok = all([check(p) for p in sys.argv[1:]])
    print('ALL MESHES CLOSED' if ok else 'MESH PROBLEMS')
    sys.exit(0 if ok else 1)
