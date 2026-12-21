#!/bin/bash
# Build the Petey snap coupon plate (A: shell leaf spring, B: door corner) as an OrcaSlicer
# project, then slice a copy to check it. Each piece prints the way its full part does: the
# plate uses the door's 0.2 mm first layer, because B's pockets are on its bed face and the
# click depends on that squish, and A keeps the shell's 0.16 mm layers. No colour change.
# Nothing is sent to OctoPrint.
set -e
W=~/projects/petey-case/plate
U=~/.var/app/com.orcaslicer.OrcaSlicer/config/OrcaSlicer/user/default
IN=~/Desktop/3D-Printer-Incoming/Petey
cd "$W"
rm -rf kwork ksliced kcfg && mkdir -p kwork ksliced kcfg
cp "$IN/Petey_SnapCoupon_A-shell_print-as-oriented.stl" "kwork/Snap coupon A (shell).stl"
cp "$IN/Petey_SnapCoupon_B-door_print-as-oriented.stl" "kwork/Snap coupon B (door).stl"
python3 "$W/flatten_presets.py" "$W/kcfg" "$U/machine/EnderNeo SAFE.json" "$W/Petey colour plate 0.20.json" \
  "$U/filament/Generic PLA @System - First Print.json"
ORCA="flatpak run com.orcaslicer.OrcaSlicer"
NAME="Petey_SnapCoupons_A+B.3mf"
timeout 300 xvfb-run -a $ORCA --load-settings "$W/kcfg/machine.json;$W/kcfg/process.json" \
  --load-filaments "$W/kcfg/filament.json" --arrange 1 --orient 0 --outputdir "$W/kwork" \
  --export-3mf "$NAME" "kwork/Snap coupon A (shell).stl" "kwork/Snap coupon B (door).stl" \
  > kwork/export.log 2>&1 || true
python3 "$W/object_setting.py" "$W/kwork/$NAME" "Snap coupon A (shell).stl" layer_height 0.16
# Orca's CLI will not slice with post_process set: slice a copy without it, then run the
# same safety check on the G-code by hand (check_gcode.py).
python3 "$W/strip_post.py" "$W/kwork/$NAME" "$W/kwork/slice-copy.3mf"
timeout 900 xvfb-run -a $ORCA --slice 0 --outputdir "$W/ksliced" "$W/kwork/slice-copy.3mf" > kwork/slice.log 2>&1 || true
python3 "$W/check_gcode.py" ksliced/plate_1.gcode
ls -la kwork ksliced
