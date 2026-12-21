# Petey enclosure

A printable enclosure for the Waveshare ESP32-S3-Touch-LCD-3.5B. The glass stays the
whole front surface. There is no bezel: the carrier sits 0.35 mm inside the glass
outline and 0.3 mm below it, so the glass edge floats over a shadow line.

The **base case** is kept as small as possible. It is the carrier plus a
battery holder on the battery side of its back, with a snap-on lid. The rest of
the back is bare, and the speaker plays out of its open window. It runs the same
on a desk or in a pocket. Everything extra goes in the optional **event case**:
- a box on the speaker side, which is the speaker's sound box,
- a full-size colour cover screwed over the back.

| Part | Used in | Prints | Notes |
|---|---|---|---|
| `carrier` | always | back face down | The board screws to it. The battery plug passes through its plate onto the board. |
| `battery_holder` | always | carrier face down | The printed badge back's 36.8 × 65.8 pocket, and the lanyard loop in its top edge. 2 × M2×16 to the carrier. |
| `battery_lid` | always | inner face down | Snaps on: two tongues at the top, one click at the bottom. |
| `event_case` | event | front face down | Box on the speaker side: sound box and vent slots. 2 × M2×16 to the carrier. |
| `event_cover` + `event_logo` | event | logo up, two colours | Full-size colour cover with the SOIT mark and PETEY. 4 × M2×6, flush heads, into the holder and the event box. |
| `desk_stand` | desk | flat back down | 20° wedge. The holder sits in a pocket and the speaker plays into the chin. |

Every part prints without supports. `out/` holds the print files:
`print_*.stl` are already in print orientation, `print_event_cover_2color.3mf`
has the cover body and logo as separate parts, and `*.step` files are in the
assembled position. `assembly_badge.step` (event mode, hanging) and
`assembly_desk.step` show each build the way it is used, with the board,
battery and speaker in place, for a look in FreeCAD. `badge_assembly_how_to.png`
is the labelled assembly picture. `badge_shell` and `badge_door` (the
2026-10-20 battery tray and door) are no longer printed; they still define the
snap coupon.

A copy of everything is on CAD Lab in
`~/Desktop/3D-Printer-Incoming/Petey/`. The print files there are named for
their orientation.

## What it looks like

**Front.** The same in every mode: the glass, with the carrier 0.35 mm inside its
outline. Portrait, USB-C at the bottom:

- **Bottom edge:** the USB-C opening, the charge and power LED windows either side of it, and the mic port.
- **Right edge (seen from the front):** a flush PWR key, RESET and BOOT pin holes and the microSD slot.
- **Left edge:** a small vent row.

**Back, base case.** The battery holder covers the half behind the GPIO header,
with its lid flush on top. The other half is the bare carrier with the speaker
window open. 26.1 mm from glass to lid.

**Back, event mode.** One flat colour cover over the whole back, with four flush
screw heads, at 28.7 mm. There are vent slots on the speaker-side edge. It hangs
USB down from one lanyard loop in the top edge: two 3 mm openings, 6 mm apart.

**Desk.** The firmware's landscape rotation: USB-C on the left, and the button/SD
edge along the bottom, 21 mm above the desk, so PWR, RESET, BOOT and the card
stay reachable. The holder sits in a pocket in the stand. The speaker window
opens into a chamber that fires forward through the chin under the screen.

## FreeCAD master

`Petey_Master.FCStd` has the whole design in one FreeCAD document. It lives on
CAD Lab at `~/projects/petey-case/Petey_Master.FCStd`, with a shortcut in
`~/Desktop/3D-Printer-Incoming/Petey/`; a copy is in `out/`. Every part is an
exact solid, not a mesh, so measuring and sectioning give true numbers.

In the model tree:

- **Badge build**: the badge standing up, facing you in the front view.
- **Desk build**: the landscape desk stand next to it.
- **Print orientations**: each part as it sits on the bed, in a row behind.
- **Info**: a sheet with the key numbers.
- **Library**: the hidden source parts the two builds link to.

Getting around:

- Press **0** for the isometric view, **1** for front, **4** for rear.
- Select an item in the tree and press **Space** to hide or show it. Hiding
  *Board* or *Carrier* in a build shows what's inside.
- **View → Clipping plane** cuts a section through everything.
- **Tools → Measure** gives distances between picked edges and faces.

It is a snapshot, not a parametric model. Changes go through `petey_case.py`;
then rebuild it:

```bash
.venv/Scripts/python.exe tools/export_master.py
scp out/master/*.step labuser@192.168.1.21:projects/petey-case/step/
scp tools/freecad_master.py labuser@192.168.1.21:projects/petey-case/
ssh labuser@192.168.1.21 "cd ~/projects/petey-case && FREECAD_USER_HOME=/tmp/fcuser xvfb-run -a freecad freecad_master.py"
```

That runs FreeCAD on a virtual screen with its own settings, so nothing
appears in the RDP session. Close the file in FreeCAD first if it's open.

## Build

```bash
cd legacy-s3/enclosure
.venv/Scripts/python.exe petey_case.py          # build, check against the board STEP, export (about 1 min)
.venv/Scripts/python.exe petey_case.py --fast   # skip the 17 MB board check
```

The venv uses PlatformIO's Python 3.11 with `pip install build123d`. The board
model is Waveshare's own STEP, pinned in
`../../references/waveshare-3.5b/drawings/`.

Every build intersects the parts with the board, the plugs, the card path, the
PWR switch travel, the battery and the speaker, and with each other. It also
sweeps the battery and speaker along the way they go in, so a pocket that fits
but can't be reached fails too. It prints `ALL CHECKS PASS` or names the
collision. `tools/section.py` draws true-scale
cross-sections, and `out/viewer.html` (served from `out/`) is the 3D review page.

## Battery and speaker

The battery is the MakerFocus 3.7 V 3000 mAh **103665**, measured at
65 × 36 × 10 mm (the same as MakerFocus lists). It has a Local AI JST 1.25 plug.
It lies in the holder behind the carrier plate, over the GPIO header, along the
left edge (seen from the front), **wire end toward USB**. Jim confirmed on
2026-09-27 that the cell works plugged straight into the board. Since 2026-10-21
it is plugged in that way, with no extension lead:

- **Plug opening:** the cell's own plug goes through an opening in the carrier
  plate, 11.6 × 8.7 mm. It runs along the plug's push direction and is centred
  on the BAT connector.
- **Wire slot:** the wire drops off the cell's end into a 2 mm slot in the plate
  along the wall, and runs under the cell to the plug.

The speaker is a 15 × 11 × 5 mm box, stuck to the back of the board with
adhesive. It sits in the free spot Waveshare left between the SPK header and the
microSD socket, and it stays there. The carrier plate has a window over that
whole spot, opened out on 2026-10-20 toward the side wall and the SD end, where
Jim's speaker sits. Since 2026-10-22 the window's bottom lip (seen from the rear in
landscape, USB left; its -X edge, toward the battery holder) is 3 mm higher
(`SPK_WINDOW_X0_RAISE`), so the plate runs under the speaker and leaves material for the
M2 heat-set inserts. That puts the lip about 0.2 mm from the 15 × 11 speaker as modelled.
The speaker may be up to 6.5 mm tall including its tape. Where the sound goes depends on the mode:

- **Base case:** the window is open, and the speaker plays straight out of the back.
- **Desk:** a chamber in the stand carries the sound to the chin.
- **Event mode:** the event box is a closed sound box behind the window, venting
  through 9 slots in its speaker-side wall.

The speaker lead never leaves the carrier.

| Parameter | Now | Meaning |
|---|---|---|
| `bat_t`, `bat_w`, `bat_l` | 10 × 36 × 65 | Cell thickness, width across the badge, length (measured) |
| `bat_clear`, `bat_z_clear` | 0.4, 0.5 | Air around the cell, and between the cell and the lid |
| `holder_pocket` | Y −36.2 … 29.6 | The cell pocket: the tray's, 1 mm further from the USB end |
| `spk` | 15 × 11 × 5 | Speaker size (measured), for pictures only |
| `SPK_ZONE`, `SPK_BELOW` | 18.2 × 13.3, 6.5 | Free board area and height the speaker may use |

The cell has 0.4 mm of air on each side, the same as the badge back Jim
printed. Jim says that fit is right.

## Hardware

- 4 × M2×5 button head (ISO 7380): board to carrier, into the board's own
  standoffs. The heads sit flush in counterbores, so the battery lies flat.
- 2 × M2×16 pan or button head: battery holder to the carrier's two -X corner
  pilots. Their heads sit deep in the holder's corner blocks, under the lid.
  7 mm of thread in the carrier.
- Event mode: 2 more M2×16 (event box to the two +X corner pilots), and
  4 × M2×6 for the colour cover, whose heads sit flush in counterbores.
- No battery extension: the cell's own plug goes onto the board.
- Optional: 4 × 10 mm adhesive bumpers for the stand's recesses.

All the rear screws self-tap into 2.0 mm pilots, which print about 1.75.

## Printer calibration

Every fit-critical number is set for Jim's Ender-3 Neo in PLA, using the
measured results in CAD Lab's
`~/projects/gladiator-cad/measurements/printer-calibration.md` (fit coupon
v2, 2026-09-18). Round features print about 0.25 mm small, flat walls print
0.10–0.25 mm large, and the first layer pinches holes.

| Feature | Designed | Why |
|---|---|---|
| M2 clearance (rear screws) | 2.6 | Tested winner; 2.2 and 2.4 would not pass a screw |
| M2 clearance (board screws in the carrier) | 2.8 | More float to find the board's standoffs (2026-10-20) |
| Air around anything touching the glass/LCD | 0.3 min | A 0.15 gap at the LCD corners printed as a jam (2026-10-20); the build now fails below 0.29 |
| M2 self-tapping pilot | 2.0 | Prints about 1.75 |
| Screw-head counterbore | 4.5 | Prints about 4.25; takes a button or pan head |
| Bed-face hole entries | 0.35 × 45° relief | Elephant's foot, same as the Gladiator parts |
| Door gap | 0.35 | Flat walls grow on both the door and its opening |
| Door snap mouth | 0.3 hook overlap | First-layer squish on the door adds about 0.15 |
| USB-C opening | 13.6 × 7.8 | Prints about 13.35 × 7.55, clear of large plugs |

If the printer is later tuned to print round features true, reduce the round
values together (hole, pilot, counterbore) by 0.2.

## Print

The Petey files are in `~/Desktop/3D-Printer-Incoming/Petey/` on CAD Lab.
Slice them in OrcaSlicer with the `EnderNeo` profile, which sends to OctoPrint.

### Ready-made plates

**Current files (2026-10-21)** are in CAD Lab's
`~/Desktop/3D-Printer-Incoming/Petey/2026-10-21_minimal-base/`:

| File | Part | Prints |
|---|---|---|
| `Petey_Carrier-v3_print-back-face-down.stl` | carrier | back face down |
| `Petey_BatteryHolder_print-carrier-face-down.stl` | battery holder | carrier face down |
| `Petey_BatteryLid_print-inner-face-down.stl` | battery lid | inner face down |
| `Petey_DeskStand_print-flat-back-down.stl` | desk stand | flat back down |
| `Petey_EventBox_print-front-face-down.stl` | event box | front face down |
| `Petey_EventCover_2color-parts_logo-up.3mf` / `…pause-before-2.25-layer.stl` | colour cover | logo up |

Slice them with Jim's own preset, with **supports off**. The colour cover's logo
starts at 2.0 mm, so with that preset's 0.25 mm first layer the colour change
goes before the layer labelled **2.25**, as on the old door. The plates below are
from 2026-10-20 and are superseded.

**Use Jim's own "0.20mm Standard - FIrst Layer Comp" preset.** The plate presets
below (no brim, 0.2/0.3 mm first layer) let a part tear off the bed twice on
2026-10-20. With Jim's preset (0.25 mm first layer), the colour change for a
2.0 mm break goes before the layer labelled **2.25**. The checked file is
`~/Desktop/3D-Printer-Outgoing/3color_PAUSE-at-2.25.gcode`: Jim's own slice
with only the `@pause` block added.

Three OrcaSlicer projects, with settings attached, in print order. Open one, slice, and send.

| Plate | Parts | Settings | Orca's estimate |
|---|---|---|---|
| `Petey_Plate0_COUPON_SnapA+B_PRINT-FIRST_…3mf` | snap coupons A and B | door settings (0.2 mm layers, 0.2 mm first layer); A keeps the shell's 0.16 mm layers | 12 m, 1.3 g |
| `Petey_Plate1_BLACK_Carrier+BadgeBack_…3mf` | carrier, badge back | 0.16 mm layers, 0.3 mm first layer, 3 walls, 20% gyroid, **no supports** | 3 h 16 m, 30 g |
| `Petey_Plate2_COLOUR_Door+KioskBadge_pause-at-2.20_…3mf` | badge door, kiosk badge | 0.2 mm layers, **0.2 mm first layer**, 3 walls, 20% gyroid, **no supports** | 1 h 4 m, 19 g |

All three use the **EnderNeo SAFE** printer and "Generic PLA @System - First
Print". Their start G-code is the SAFE preset's, byte for byte (marker
`JIM_ENDER3_SAFE_START_V1`), and they run `check-ender3-start.py` as a
post-process, so your own slices are checked too. A verification slice of each
passes that check. They were rebuilt on 2026-10-20; the September plates had
the old start G-code and are in `_archive/withdrawn-20261020-petey-old-startcode/`.
When Orca asks whether to load the project's presets, say yes.
Before slicing, check that the process box reads "Petey badge black 0.16" or
"Petey colour plate 0.20". If it shows your everyday preset, Orca slices with
that instead, and the colour plate loses its pause without any warning (that
happened on 2026-10-20). Ready-checked G-code for plates 1 and 2 is also in
`~/Desktop/3D-Printer-Outgoing/` as `Petey_2_CASE_…` and `Petey_3_COLOUR_…`.

The coupon plate prints each piece the way its full part prints. B's pockets
are on its bed face, so the plate uses the door's 0.2 mm first layer; A is
set to 0.16 mm layers on its own, like the badge back.

The colour plate has the colour change built in. At the start of the layer
labelled 2.20 it lifts, parks at the left edge, and sends `@pause` to OctoPrint.
Swap to white, purge until it runs clean, and press **Resume**. Slicing shows
full plates through 2.0 mm and only the marks from 2.2 mm up. Other two-colour
parts can join that plate if their colour also changes at 2.0 mm.

Two traps if you slice the loose files with your everyday preset instead
("0.20mm Standard - FIrst Layer Comp"):

- **Supports are on in that preset.** Tree supports would fill the case's
  holes, tunnels and snap pockets. Turn them off for every Petey part.
- **Its first layer is 0.25 mm.** With 0.2 mm layers after it, no layer ends at
  2.0 mm, so there is no layer labelled 2.20. Put the pause before layer 2.25.
  Layer 2.05 is still the black body top; 2.25 is the first marks-only layer.

`tools/orca/` rebuilds the plates on CAD Lab (`make_coupon_plate.sh`,
`make_black_plate.sh`, `make_colour_plate.sh`) with Orca's own command line.
Orca's CLI won't slice a project with a post-process set, so each script slices
a copy without it and runs the same check with `check_gcode.py`, which also
confirms where the pause lands. It reads Jim's presets
without changing them and leaves the OctoPrint API key out of the project files.

Settings: PLA, 0.4 mm nozzle, 3 walls, 20% gyroid infill (15% for the stand),
no supports. Everything fits the 220 × 220 bed.

**Print the snap coupon first** (Plate 0, about eleven minutes).
`Petey_SnapCoupon_A-shell` is the middle of the badge back's bottom wall, with
the spring block and one leaf spring. `Petey_SnapCoupon_B-door` is the matching
corner of the door. Press B onto A with B's straight edge against A's wall: it
should click, and pull off with a fingernail. If it's too stiff or too loose,
tell me which. `FINGER_MOUTH` in `petey_case.py` moves the click in 0.05 mm
steps. Piece B hasn't changed since the first coupon. The leaf-spring coupon passed on 2026-10-20: it clicks, holds, and
pulls off by hand, so `FINGER_MOUTH` stays at 0.15.

- **Carrier:** 0.16 mm layers. The rim prints last and is the edge you see
  under the glass.
- **Badge shell:** 0.16 mm layers. The snap springs are the two thin walls
  along the bottom end. Keep the fan on.
- **Door, two colours:** 0.2 mm layers, black first. The logo starts at
  exactly 2.0 mm, so the first white layer is the one Orca labels **2.20**. In
  the preview, select that layer on the slider, click the **+**, and choose
  *Add custom G-code*. Paste this:

  ```gcode
  G91
  G1 Z10 F900        ; lift
  G90
  G1 X5 Y200 F6000   ; park at the front left
  @pause             ; OctoPrint pauses here
  G91
  G1 Z-10 F900       ; back down after Resume
  G90
  ```

  Don't use Orca's plain *Add pause*. It sends `M601`, which this Marlin 2.1.1
  build may not implement, and OctoPrint has no park scripts set. `@pause` is
  handled by OctoPrint itself. When it stops: swap to white, push filament
  through until it runs clean white, clear the ooze, then press **Resume** in
  OctoPrint. The block returns the nozzle to the same height.
- **Desk stand:** 0.2 mm layers, flat back on the bed.

After the coupon, print the carrier and test it with the board: fit, USB-C,
the PWR key, microSD, and the pin holes. It is the cheapest part to reprint.

## Assemble

`out/badge_assembly_how_to.png` shows these steps.

1. Take the microSD card out; it would catch the wall on the way in. The speaker
   stays stuck to the board and plugged into SPK. Drop the board in glass-up
   (the speaker goes into the plate's window), flip it, and fit the four M2×5
   screws. Snug is enough. Put the card back in through the slot.
2. Screw the battery holder on with the two M2×16s.
3. Push the cell's plug through the opening in the plate, onto the board's BAT
   socket. Lay the wire in the slot along the wall, then lay the cell in the
   pocket, wire end toward USB.
4. Hook the lid's two top tongues in, then press the bottom until it clicks. To
   open it, put a fingernail in the thumb scoop and pull. This is the whole
   base case; for the desk, lean it in the stand with the holder in the pocket.
5. **Event mode.** Screw the event box onto the speaker side with two M2×16s.
   Screw the colour cover over everything with the four M2×6s. Clip the
   lanyard (or a split ring) through the loop in the top edge.

## How the parts work

- **Lid snap.** Two tongues at the antenna end slide into grooves in the holder's
  end wall. At the USB end, one hook catches an undercut pocket on the lid's
  underside. The hook rides on the same leaf spring as the tested snap coupon:
  a 1.0 mm wall about 13 mm long, anchored to a block against the holder's +X
  wall and free along its length. It flexes sideways, so on the printer it
  bends along the layer lines. FINGER_MOUTH 0.15 passed on the coupon
  (2026-10-20).
- **Holder strength.** Nothing hangs off one wall.
  - The corner blocks are solid up to the lid.
  - The antenna-end pocket wall has root fillets, and a floor web covers the bay
    behind it.
  - Three buttresses tie the long free +X wall to the carrier face.
- **Lanyard.** One U-shaped 3 mm loop goes through a solid block in the holder's
  top end, with both openings on the top edge, 6 mm apart, and rounded entries.
  A 3 mm post between the legs takes the pull, and the block takes it into the
  holder's end and long walls. It never goes through the lid or the cover. The
  loop sits over the centre of mass in event mode: estimated from the parts'
  volumes, a 56 g cell and the board's STEP solids, that is X −3.6 (battery side).
  Hung from X 0 it would tilt about 4.5°; without the event case it tilts about
  1.5°. If it still hangs off, move `LANYARD_X` toward the low side.
- **Event box.** It is open toward the holder and the carrier, so the speaker
  window plays into it; the colour cover closes its back. Cross ribs and end
  posts stiffen it. It covers nothing on the carrier's sides.
- **Battery.** It rests flat on the carrier plate in the holder's pocket.
  There is 0.5 mm of air to the lid: supported, not squeezed, with room to
  swell.
- **PWR key.** A 1 mm cantilever cut into the side wall, with a plunger 0.3 mm
  from the switch. RESET and BOOT are pin holes (a paper clip or SIM tool), so
  they cannot be pressed by accident.
- **Mic.** A collar sits under the mic face and a duct runs to the port on the
  bottom edge, matching where Waveshare's own case puts it. The collar stops 0.4 mm
  short of the face (it was 0.15; 2026-10-21): at 0.15 a printed collar can touch the
  mic and hold the USB end of the board up. The build checks that the carrier keeps 0.29
  from the mic.
- **Ribbon end.** The carrier's cavity is 0.6 mm longer at the USB end across the
  ribbon (|X| < 12.4, `RIBBON_END_EXTRA`, 2026-10-22). The screw corners are untouched.

## Changes

### Carrier v2 (2026-10-20)

The first printed carrier wouldn't let the board sit down at the USB end. The
glass stood about 2 mm proud there, and only one board screw would reach its
standoff. The LCD body runs past the PCB at that end, and its square corners
sat 0.15 mm from the wall's rounded inside corners. With the walls printed
slightly fat, they jammed. Version 2:

- squares out those two inside corners, with 0.8 mm of air around the LCD corners;
- drops the USB-end corner blocks to 0.8 mm under the LCD (was 0.4);
- runs the speaker window out to the badge back's inner wall (+X) and to its
  chamber wall (+Y). Jim's speaker sits right in that corner of the zone;
- opens the board-screw holes to 2.8.

### Minimal base case (2026-10-21)

Jim: keep the base case's footprint minimal and put anything extra in the
optional event case.

- **Battery holder:** replaces the full-size tray. It has the printed badge
  back's pocket, screws into the two battery-side corner pilots, and has its own
  snap lid.
- **Carrier:** the battery opening runs along the plug's push direction and is
  centred on the connector, with a wire slot down to the cell's end. The speaker
  window's -X edge moved 0.2 mm to clear the holder.
- **Event case:** a box on the speaker side only, plus a full-size colour cover
  held by four screws. Its snap springs could not print standing up behind the
  holder, so the cover is screwed. That also makes event mode 28.7 mm thick
  instead of 39.
- **Lanyard:** a single loop in the holder's top edge, over the centre of mass, so it hangs level (replaced four corner tunnels the same day).

### Event case and tray idea (2026-10-21, replaced the same day)

Jim's redesign:

- **The battery moves into the primary case.** The battery tray (the old badge
  back) and the colour cover are now part of the everyday case, and the desk
  stand is a cradle for that whole case.
- **No battery extension.** The cell plugs straight onto the board through an
  opening in the carrier plate.
- **New event case.** It adds the lanyard (four corners), the speaker's sound
  box, and a seat for the colour cover.
- **Carrier.** The carrier's own lanyard tunnels and the old pigtail route
  (passage and standoff-pad trims) are gone.
- **Tray.** Its speaker chamber became a full-depth duct, so the tray needs
  reprinting. The 2026-10-20 tray still works in desk mode, but it can't feed
  the event case. Its corner screw pads stand about 0.5 mm past the rounded
  outline (four small nubs on the carrier face); the cradle pocket clears them.

## Known trade-offs and things to verify

- **Mic port direction.** The mic is assumed to be top-port, facing the board
  back. The model has no port detail.
- **Antenna.** The top of the cell ends about 8 mm below the ceramic antenna
  and 5 mm behind it. Compare Wi-Fi RSSI in the case against the bare board.
- **Speaker port.** The sound chambers assume the speaker's sound comes out
  of the face away from the board, the usual arrangement for an adhesive-backed
  box speaker.
- **Thin skins.** The carrier's side wall is 0.65 mm where the BAT and SPK
  plugs need room for their leads to turn. The badge back's long sides are
  1.4 mm. Both are structurally fine, but may show slightly on the outside.
- **Camera.** The optional OV camera module will not fit. It would hit the
  carrier plate.
- **Snap feel.** The fingers are PLA-safe, but the click needs a real print
  to tune. `FINGER_E` sets the engagement.

## Reference geometry (from Waveshare's STEP)

These are in the STEP frame: X is the short axis, +X is the button/SD edge,
−Y is the USB end, and the glass front is at Z = +1.1.

| Feature | Position |
|---|---|
| Glass | 61.00 × 92.44, R6, 1.1 thick |
| LCD body behind the glass | X ±26.68, Y −42.96…39.97, Z 0…−2.3 |
| PCB | X ±27.26, Y ±39.01, Z −4.8…−6.4 |
| M2 standoffs | (±24.25, ±36.0), ends at Z −10.4 |
| 2×16 header | X −26.29…−19.69, bottom at Z −11.5 (the lowest part) |
| USB-C | centre Z −7.62, mouth at Y −40.0 (6.2 in from the glass edge) |
| PWR / RESET / BOOT | Y −25.0 / −16.5 / −8.0, side-push, tips at X 26.85, Z −7.3 |
| microSD | Y 20.1…31.1, Z −7.85, card end at X 29.65 |
| Mic | X −19.85…−15.65, Y −38.5…−35.5, face at Z −7.4 |
| Charge / power LEDs | X ±10, Y −37…−38.7 |
| BAT / SPK headers | MX1.25 horizontal, openings toward −X / +X |
| Antenna | ceramic chip at X ±4.5, Y 36.5…38.5 |
