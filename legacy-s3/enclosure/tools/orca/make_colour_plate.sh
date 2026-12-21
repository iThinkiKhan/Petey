#!/bin/bash
# Build the two-colour plate (Petey badge door + kiosk badge) as an OrcaSlicer project with
# the colour-change pause already in it, then slice a copy to prove where the pause lands.
# Nothing is sent to OctoPrint.
set -e
W=~/projects/petey-case/plate
U=~/.var/app/com.orcaslicer.OrcaSlicer/config/OrcaSlicer/user/default
cd "$W"
rm -rf cwork csliced ccfg && mkdir -p cwork csliced ccfg
cp "$W/Petey badge door (logo up).stl" "$W/Kiosk badge (logo up).stl" cwork/
python3 "$W/flatten_presets.py" "$W/ccfg" "$U/machine/EnderNeo SAFE.json" "$W/Petey colour plate 0.20.json" \
  "$U/filament/Generic PLA @System - First Print.json"
ORCA="flatpak run com.orcaslicer.OrcaSlicer"
NAME="Colour_Plate_PeteyDoor+KioskBadge_pause-built-in.3mf"
timeout 300 xvfb-run -a $ORCA --load-settings "$W/ccfg/machine.json;$W/ccfg/process.json" \
  --load-filaments "$W/ccfg/filament.json" --arrange 1 --orient 0 --outputdir "$W/cwork" \
  --export-3mf "$NAME" "cwork/Petey badge door (logo up).stl" "cwork/Kiosk badge (logo up).stl" \
  > cwork/export.log 2>&1 || true
# Embed the colour change: lift, park, pause in OctoPrint, return. It runs before the layer
# whose top is 2.2 mm, the first layer of the white marks (both badges swap at 2.0 mm).
python3 "$W/add_pause.py" "$W/cwork/$NAME" 2.2
# Orca's CLI will not slice with post_process set: slice a copy without it, then run the
# same safety check on the G-code by hand (check_gcode.py).
python3 "$W/strip_post.py" "$W/cwork/$NAME" "$W/cwork/slice-copy.3mf"
timeout 900 xvfb-run -a $ORCA --slice 0 --outputdir "$W/csliced" "$W/cwork/slice-copy.3mf" > cwork/slice.log 2>&1 || true
python3 "$W/check_gcode.py" csliced/plate_1.gcode 2.2
ls -la cwork csliced
