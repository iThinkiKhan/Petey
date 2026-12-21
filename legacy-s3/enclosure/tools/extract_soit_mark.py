"""Extract Jim's SOIT mark from its PDF into outlines the enclosure can emboss.

Reads the same vector source as tools/make_logo.py: the orange roof chevron
(a round-capped stroke) and the "SO / IT" letters from the embedded Space
Grotesk Bold subset. Writes enclosure/assets/soit_mark.json in the logo's own
unit square: x right, y down, 0..1 across the navy square. The navy square is
the door itself, so it is not exported.
"""
from pathlib import Path
import argparse
import json
import sys

here = Path(__file__).resolve()
sys.path.insert(0, str(here.parents[2] / 'tools'))
from make_logo import streams, glyph_contours  # noqa: E402  (shared PDF reader)

# Placement constants copied from make_logo.render(): text size 135.2 in a
# space 3.125x the page's, on a square 1950 page units wide.
GLYPHS = [(0x16, 207.125, 377.1875), (0x12, 207.125 + 100.131195, 377.1875),
          (0x0C, 236.20313, 525.39063), (0x17, 236.20313 + 53.892792, 525.39063)]


def area(c):
    return sum(c[i][0] * c[(i + 1) % len(c)][1] - c[(i + 1) % len(c)][0] * c[i][1] for i in range(len(c))) / 2


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('pdf', nargs='?', default=r'G:\My Drive\SOIT\SOIT Profile Image (2).pdf')
    args = parser.parse_args()
    font = streams(Path(args.pdf).read_bytes())[1]
    em = 135.2 * 3.125 / 1950
    letters = []
    for gid, tx, ty in GLYPHS:
        units, contours = glyph_contours(font, gid)
        ox, oy, f = tx * 3.125 / 1950, ty * 3.125 / 1950, em / units
        shapes = [[(round(ox + x * f, 6), round(oy - y * f, 6)) for x, y in c] for c in contours]
        # TrueType outers wind clockwise with y up, which is positive area once y points down.
        letters.append({'outers': [c for c in shapes if area(c) > 0],
                        'holes': [c for c in shapes if area(c) <= 0]})
    mark = {
        'source': Path(args.pdf).name,
        'units': 'fraction of the logo square, x right, y down',
        'chevron': {'points': [[30 / 120, 53 / 120], [60 / 120, 28.5 / 120], [90 / 120, 53 / 120]],
                    'width': 8 / 120, 'caps': 'round', 'join': 'round'},
        'letters': letters,
    }
    out = here.parents[1] / 'assets' / 'soit_mark.json'
    out.write_text(json.dumps(mark, indent=1), encoding='utf-8')
    print('wrote', out)


if __name__ == '__main__':
    main()
