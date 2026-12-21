# SOIT event kiosk stand

A table stand for the bare Galaxy Tab A7 10.4 (SM-T500/T505, 247.6 × 157.4 × 7.0 mm) in
landscape. The screen leans back 25° (65° from the table) so people standing at the table can
read and tap it. The bottom of the screen is 60 mm above the table and the top is 192 mm.
The SOIT mark sits on the chin below the screen, facing visitors.

Source: `kiosk_stand.py` (it reuses Petey's SOIT mark and export helpers from
`petey_case.py`). Output goes to `out/kiosk/`.

```bash
.venv/Scripts/python.exe kiosk_stand.py
```

## Shape

It's an open frame, not a solid block: about **150 g of PLA**, where the first solid
version needed about 260 g. An earlier 110 g version looked too delicate; this is the
middle ground.

- **Side cheeks:** two cheeks (8 mm thick, with 12 mm members) carry the load from the back
  rest to the feet.
- **Chin panel:** 4 mm, full width. It carries the badge pocket and the lip.
- **Back plate:** 4 mm, with small diamond windows and 8 mm bars between them. It runs
  from the table to the top of the rest.
- **Slot floor and tie bar:** a 5 mm slot floor, and a tie bar across the rear feet.

It prints upright, standing on its feet. Every cross member rises from the bed or leans at
most 25°, and the diamond windows have 45° roofs, so it needs **no supports**. The only
bridges are the roofs of the cable clips (6 mm).

## Joints

Every place two members meet is reinforced, and the build checks the two that matter most:

- **Cross member to cheek:** the chin panel, slot floor, back plate and tie bar each
  meet the cheeks through a 4 mm 45° fillet all the way round (`gusset`). The build
  confirms these fillets are present.
- **Inside the cheek frame:** the apex, both feet and the corner under the slot are
  rounded to 6 mm (`cheek_corner_r`), so there's no sharp inside corner to start a crack.
- **Slot floor:** 3 mm 45° fillets underneath tie it into the chin panel and back plate.
  They sit inside the chin box, so nothing reaches into the tablet's slot. They also
  turn the floor's underside into a supported 45° slope instead of a bridge.
- **Cable notch:** a 9 mm boss over each clip (`cable_boss_r`) leaves 15 mm of cheek above
  the groove, more than the 12 mm member elsewhere, so the notch doesn't weaken the foot.
  The build checks this too.

All the fillets lean at 45° or steeper when printed upright, so none of them need
support.

## Order of prints

1. **Fit coupons first** (about 12 g, well under an hour). They are cut straight from the
   stand model, so they test the real tolerances, and they print the same way up.
   - `print_kiosk_fit_coupon_A_slot.stl` (27 × 49 × 29 mm) has the lip, the slot, the
     floor with its key-relief step, the foot of the back rest, and one corner of the badge
     pocket. Push the tablet's bottom edge into the slot: it should drop in and lean back
     with a little play. Once the badge is printed, set a badge corner into the pocket
     corner: it should go in without force.
   - `print_kiosk_fit_coupon_B_cable.stl` is one cable clip. Press your charge cable in:
     it should click past the lips and stay put.
2. **Colour plate:** `print_colour_plate_door_and_badge.3mf`, Petey's door and the kiosk
   badge together. The coupons can ride on this plate too. They'll come out white above
   2 mm, which doesn't matter for a test.
3. **Stand:** `print_kiosk_stand_upright.stl`, once the coupons pass.

If a coupon is off, say which way. `slot_clear`, `badge_gap` and `cable_mouth` in `K`
move in 0.1 mm steps, and a rebuild is one command.

## The shared colour plate

The badge is built exactly like Petey's badge door: a 2.0 mm black body with a 0.6 mm white
mark on top. Open `print_colour_plate_door_and_badge.3mf` in OrcaSlicer. It already has both
parts side by side. Slice at 0.2 mm layers and add the same custom G-code pause at the layer
Orca labels **2.20**, the same block Petey's README gives (`@pause`, not `M601`). One swap
does both parts.

## The stand

- **Settings:** PLA, 0.2 mm layers, 3 walls, 15% gyroid infill, no supports.
- **Brim:** add a 5 mm brim. The footprint is a thin rectangle of feet, 165 × 125 mm, and
  the part is 137 mm tall.
- **Walls:** the panels are 4 mm, which prints nearly solid at 3 perimeters, so the infill
  setting barely changes the weight.

## Assemble

1. Press the badge into the chin pocket (0.35 mm clearance per side, the same as Petey's
   door). Fix it with a few dots of CA glue or a strip of thin VHB tape. The black face
   sits flush and the white mark stands 0.6 mm proud.
2. Stick an 8–10 mm rubber bumper under each corner foot.
3. Stand the tablet in the slot, with the **power and volume keys on the top edge**. The
   slot floor only touches the middle 90 mm, so the keys aren't pressed even if it goes in
   the other way up. Both short ends are open, so the USB-C port and speakers stay clear.

## Power cable

The USB-C port is on a short end, about 61 mm past the side of the stand. Use a
**right-angle USB-C cable** with the plug pointing down, and drop the cable straight to the
table. Clip it into the notch under the foot of the near cheek. Then run it under the frame
and clip it through the far cheek too, or take it straight off the back. The clips line up
with where the cable comes down, and the lips take a 4–5 mm cable. A pull on the cable then
drags on the stand instead of the port.

## Stability

A push into the glass at the very top edge needs about 4.2 N to tip the stand backwards.
Normal taps are well under 1 N. It won't tip forwards, because the tablet's weight sits
behind the front foot. For a busy table, a strip of museum putty under the rear feet stops
it walking.

## Fit numbers

| Parameter | Value | Why |
|---|---|---|
| Slot | 8.5 mm for a 7.0 mm tablet | Flat walls print up to 0.25 fat; the tablet leans on the back |
| Lip | 6 mm | Covers 6 of the 10.6 mm bottom bezel; no screen is hidden |
| Back rest | 100 mm up the slope | Supports 64% of the tablet's height |
| Badge pocket | 62.7 × 46.7 × 2.0, with 4 mm backing | Badge 62 × 46, door-gap clearance |
| Key relief | Floor drops 2 mm beyond ±45 mm | Keeps the edge keys clear in either orientation |

Every number is a field of `K` in `kiosk_stand.py`. For example, `tilt` sets the angle
(try 55 for a seated crowd) and `width` sets the width. The filament figure is the
script's estimate (shell at 1.2 mm plus 15% infill); OrcaSlicer's number is the real one.
