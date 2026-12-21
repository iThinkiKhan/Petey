"""Export the STEP files the FreeCAD master is built from, into out/master/.

Board-frame parts (Waveshare's frame, assembled positions) and print-frame parts
(each lying on its print face, centred, Z = 0). tools/freecad_master.py assembles
them into Petey_Master.FCStd on CAD Lab.
"""
import sys
from pathlib import Path

from build123d import export_step

here = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(here))
import petey_case as pc  # noqa: E402


def main():
    p = pc.P()
    out = pc.OUT / 'master'
    out.mkdir(parents=True, exist_ok=True)
    parts = {'carrier': pc.carrier(p), 'badge_shell': pc.badge_shell(p), 'badge_door': pc.badge_door(p),
             'badge_logo': pc.badge_logo(p), 'desk_stand': pc.desk_stand(p)}
    parts['badge_door_print'] = parts['badge_door'] + parts['badge_logo']
    k = pc.keepouts(p)
    frame = {'Carrier': parts['carrier'], 'BadgeShell': parts['badge_shell'], 'BadgeDoor': parts['badge_door'],
             'BadgeLogo': parts['badge_logo'], 'DeskStand': parts['desk_stand'], 'Battery': k['battery'],
             'Speaker': pc.speaker_model(p)}
    for name, q in frame.items():
        export_step(pc.baked(q), out / f'{name}.step')
    shell_c, door_c = pc.snap_coupons(parts)
    printed = {
        'Print_Carrier': pc.print_orient('carrier', parts['carrier'], p),
        'Print_BadgeShell': pc.print_orient('badge_shell', parts['badge_shell'], p),
        'Print_BadgeDoor': pc.print_orient_door(parts['badge_door'], parts['badge_door_print']),
        'Print_BadgeLogo': pc.print_orient_door(parts['badge_logo'], parts['badge_door_print']),
        'Print_DeskStand': pc.print_orient('desk_stand', parts['desk_stand'], p),
        'Print_SnapCouponA_Shell': pc.print_orient('badge_shell', shell_c, p),
        'Print_SnapCouponB_Door': pc.print_orient('badge_door', door_c, p),
    }
    for name, q in printed.items():
        export_step(pc.baked(q), out / f'{name}.step')
    print('wrote', len(frame) + len(printed), 'STEP files to', out)


if __name__ == '__main__':
    main()
