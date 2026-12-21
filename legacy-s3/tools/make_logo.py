"""Render Jim's SOIT logo from its PDF into firmware images.

The logo PDF is vector: a navy square, an orange roof chevron stroked with round
caps, and "SO / IT" set in an embedded Space Grotesk Bold subset. This reads
those shapes straight out of the PDF (the glyph outlines from the embedded
TrueType font) and draws them at each size the badge needs, supersampled, so
no rasterizer has to be installed. Writes include/ui/SoitLogo.h (RGB565 in
the panel's byte order) and preview PNGs under evidence/logo.
"""
from pathlib import Path
import argparse
import re
import struct
import zlib
from PIL import Image, ImageDraw

root = Path(__file__).resolve().parents[1]
NAVY, ORANGE, WHITE = (0x15, 0x36, 0x6A), (0xF4, 0xA7, 0x20), (0xFF, 0xFF, 0xFF)

def streams(pdf):
    return [zlib.decompress(m.group(1)) for m in re.finditer(rb'stream\r?\n(.*?)\r?\nendstream', pdf, re.S)]

def glyph_contours(font, gid):
    """Quadratic TrueType outline of one simple glyph, as flattened contours."""
    count = struct.unpack('>H', font[4:6])[0]
    tables = {font[12+16*i:16+16*i].decode('latin1'): struct.unpack('>II', font[20+16*i:28+16*i]) for i in range(count)}
    head, _ = tables['head']
    units, long_loca = struct.unpack('>H', font[head+18:head+20])[0], struct.unpack('>h', font[head+50:head+52])[0]
    loca, _ = tables['loca']; glyf, _ = tables['glyf']
    if long_loca:
        start, end = struct.unpack('>II', font[loca+4*gid:loca+4*gid+8])
    else:
        start, end = (2*v for v in struct.unpack('>HH', font[loca+2*gid:loca+2*gid+4]))
    g = font[glyf+start:glyf+end]
    contours = struct.unpack('>h', g[:2])[0]
    if contours <= 0:
        raise ValueError(f'glyph {gid} is not a simple glyph')
    ends = struct.unpack(f'>{contours}H', g[10:10+2*contours])
    at = 10+2*contours; at += 2+struct.unpack('>H', g[at:at+2])[0]
    total = ends[-1]+1; flags = []
    while len(flags) < total:
        f = g[at]; at += 1; flags.append(f)
        if f & 8:
            repeat = g[at]; at += 1; flags += [f]*repeat
    def coords(short_bit, same_bit):
        nonlocal at
        out, value = [], 0
        for f in flags:
            if f & short_bit:
                d = g[at]; at += 1; value += d if f & same_bit else -d
            elif not f & same_bit:
                value += struct.unpack('>h', g[at:at+2])[0]; at += 2
            out.append(value)
        return out
    xs = coords(2, 16); ys = coords(4, 32)
    result, first = [], 0
    for last in ends:
        pts = [(xs[i], ys[i], flags[i] & 1) for i in range(first, last+1)]; first = last+1
        # Insert the implied on-curve midpoints, then flatten each quadratic.
        full = []
        for i, p in enumerate(pts):
            q = pts[(i+1) % len(pts)]; full.append(p)
            if not p[2] and not q[2]:
                full.append(((p[0]+q[0])/2, (p[1]+q[1])/2, 1))
        start_i = next(i for i, p in enumerate(full) if p[2])
        full = full[start_i:]+full[:start_i]
        path, i = [full[0][:2]], 0
        while i < len(full):
            p0 = full[i]; p1 = full[(i+1) % len(full)]
            if p1[2]:
                path.append(p1[:2]); i += 1
            else:
                p2 = full[(i+2) % len(full)]
                for k in range(1, 9):
                    t = k/8
                    path.append(((1-t)**2*p0[0]+2*(1-t)*t*p1[0]+t*t*p2[0], (1-t)**2*p0[1]+2*(1-t)*t*p1[1]+t*t*p2[1]))
                i += 2
        result.append(path)
    return units, result

def render(pdf_path, size, light=False):
    pdf = pdf_path.read_bytes(); font = streams(pdf)[1]
    scale = 8; s = size*scale
    # The light version, for navy pages, swaps the square and the letters.
    ground, letters = (WHITE, NAVY) if light else (NAVY, WHITE)
    image = Image.new('RGB', (s, s), ground); draw = ImageDraw.Draw(image)
    # Chevron: (30,53)-(60,28.5)-(90,53) in the square's 120 units, width 8, round caps and join.
    k = s/120; w = 8*k
    points = [(30*k, 53*k), (60*k, 28.5*k), (90*k, 53*k)]
    draw.line(points, fill=ORANGE, width=round(w), joint='curve')
    for x, y in points:
        draw.ellipse([x-w/2, y-w/2, x+w/2, y+w/2], fill=ORANGE)
    # Text from the page stream: size 135.2 in a space 3.125 x the page's,
    # on a square 1950 page units wide. Glyphs 0x16 S, 0x12 O, 0x0C I, 0x17 T.
    unit = s/1950; em = 135.2*3.125*unit
    for gid, tx, ty in [(0x16, 207.125, 377.1875), (0x12, 207.125+100.131195, 377.1875),
                        (0x0C, 236.20313, 525.39063), (0x17, 236.20313+53.892792, 525.39063)]:
        units, contours = glyph_contours(font, gid)
        ox, oy, f = tx*3.125*unit, ty*3.125*unit, em/units
        shapes = [[(ox+x*f, oy-y*f) for x, y in c] for c in contours]
        # TrueType outers wind clockwise with y up; holes the other way.
        def area(c): return sum(c[i][0]*c[(i+1) % len(c)][1]-c[(i+1) % len(c)][0]*c[i][1] for i in range(len(c)))
        outer = [c for c in shapes if area(c) > 0]; holes = [c for c in shapes if area(c) <= 0]
        for c in outer: draw.polygon(c, fill=letters)
        for c in holes: draw.polygon(c, fill=ground)
    return image.resize((size, size), Image.LANCZOS)

def c_array(name, image):
    w, h = image.size; data = bytearray()
    for r, g, b in image.getdata():
        v = ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)
        data += bytes([v >> 8, v & 0xFF])   # LV_COLOR_16_SWAP: big-endian RGB565
    rows = ',\n'.join('    '+','.join(f'0x{b:02X}' for b in data[i:i+24]) for i in range(0, len(data), 24))
    return (f'inline const uint8_t {name}Pixels[{len(data)}]={{\n{rows}}};\n'
            f'inline const lv_img_dsc_t {name}={{{{LV_IMG_CF_TRUE_COLOR,0,0,{w},{h}}},{len(data)},{name}Pixels}};\n')

if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('pdf', nargs='?', default=r'G:\My Drive\SOIT\SOIT Profile Image (2).pdf')
    args = parser.parse_args()
    # Navy on white pages, white on navy ones.
    sizes = {'soitLogo28': (28, False), 'soitLogo64': (64, False), 'soitLogoLight28': (28, True), 'soitLogoLight64': (64, True)}
    preview = root/'evidence/logo'; preview.mkdir(parents=True, exist_ok=True)
    parts = ['#pragma once\n// Generated by tools/make_logo.py from Jim\'s SOIT logo PDF. Do not edit.\n',
             '#include <lvgl.h>\n#include <cstdint>\nnamespace petey {\n']
    for name, (size, light) in sizes.items():
        image = render(Path(args.pdf), size, light)
        image.resize((size*4, size*4), Image.NEAREST).save(preview/f'{name}.png')
        parts.append(c_array(name, image))
    parts.append('}\n')
    (root/'include/ui/SoitLogo.h').write_text(''.join(parts), encoding='utf-8')
    render(Path(args.pdf), 480).save(preview/'soit-logo-480.png')
    print('Wrote include/ui/SoitLogo.h and previews in evidence/logo.')
