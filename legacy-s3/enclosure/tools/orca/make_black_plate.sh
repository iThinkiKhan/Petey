#!/bin/bash
# Build the Petey black plate (carrier + badge back) as an OrcaSlicer project, then slice a
# copy to check it and read the estimates. EnderNeo SAFE start G-code, checked after the slice.
# Nothing is sent to OctoPrint.
set -e
W=~/projects/petey-case/plate
U=~/.var/app/com.orcaslicer.OrcaSlicer/config/OrcaSlicer/user/default
IN=~/Desktop/3D-Printer-Incoming/Petey
cd "$W"
rm -rf work sliced cfg && mkdir -p work sliced cfg
cp "$IN/Petey_Carrier_print-back-face-down.stl" "work/Petey Carrier (back face down).stl"
cp "$IN/Petey_BadgeShell_print-carrier-side-down.stl" "work/Petey Badge back (carrier side down).stl"
# Resolve the presets into standalone copies the CLI accepts (Jim's own presets are only read).
python3 "$W/flatten_presets.py" "$W/cfg" "$U/machine/EnderNeo SAFE.json" "$W/Petey badge black 0.16.json" "$U/filament/Generic PLA @System - First Print.json"
ORCA="flatpak run com.orcaslicer.OrcaSlicer"
# 1. Project file: both parts arranged on the plate with the settings attached
timeout 300 xvfb-run -a $ORCA --load-settings "$W/cfg/machine.json;$W/cfg/process.json" \
  --load-filaments "$W/cfg/filament.json" --arrange 1 --orient 0 --outputdir "$W/work" \
  --export-3mf "Petey_Plate_Black_Carrier+BadgeBack.3mf" \
  "work/Petey Carrier (back face down).stl" "work/Petey Badge back (carrier side down).stl" > work/export.log 2>&1 || true
# 2. Slice that project to prove it slices and to read time and filament
# Orca's CLI will not slice with post_process set: slice a copy without it, then run the
# same safety check on the G-code by hand (check_gcode.py).
python3 "$W/strip_post.py" "$W/work/Petey_Plate_Black_Carrier+BadgeBack.3mf" "$W/work/slice-copy.3mf"
timeout 900 xvfb-run -a $ORCA --slice 0 --outputdir "$W/sliced" "$W/work/slice-copy.3mf" > work/slice.log 2>&1 || true
python3 "$W/check_gcode.py" sliced/plate_1.gcode
ls -la work sliced
