# Printed case: T5 4.7" S3 (V2.3, no touch), slim build

For the board with the **battery socket and both 4-pin sockets removed**, a **503450**-size LiPo
(5 × 34 × 50 mm, ~1000 mAh) **soldered on**, and a **flat back for Velcro**.

![Case parts](preview.png)

Size: **122.7 × 66.6 × 14.1 mm**, using measurements from the real board (V2.4): the board and
screen together are 4.04 mm thick, and the screen's ribbon-cable fold at the USB-C end stands
0.6 mm proud of the glass (the front frame has a pocket for it).

## Bambu Studio project

`lens-slate-case.3mf` has the front frame, back tray and two push-buttons (one spare) laid out on
one 256 × 256 mm plate (P2S / P1 / X1), each as a separate object. The window test isn't
included (the window position is confirmed); its STL is still in `stl/` if you change the window. Open it in Bambu Studio, pick your filament and plate, and slice. To
print only some parts, select the others in the object list and delete them (or right-click
→ disable). Rebuild it after re-exporting the STLs with:

```
python3 tools/make_3mf.py lens-slate-case.3mf "Front frame=stl/front.stl" "Back tray=stl/back.stl" "Button=stl/button.stl" "Button (spare)=stl/button.stl"
```

## Parts (in `stl/`)

| File | What it is | Print |
|---|---|---|
| `window_test.stl` | Just the front plate (about 15 min) | **Print this first** and lay it on the screen: the opening should frame the picture evenly |
| `front.stl` | Frame over the screen | Face down, no supports |
| `back.stl` | Tray with the flat back | Floor down, no supports |
| `button.stl` | Push-button for the page / edit button (5.6 mm, stands 1.5 mm proud; print 2) | Standing up, as exported |

Suggested settings: PETG (better for the flexible button tab and for heat in a car) or PLA,
0.2 mm layers, 3 walls, 20% infill.

## Assembly

1. Desolder the battery socket and the two 4-pin sockets.
2. Solder the battery's **red wire to BAT+ and black to BAT−**, one wire at a time, keeping the
   other wire's end taped. Hot glue or Kapton tape over the joints for strain relief.
3. Place the battery in the back tray between the two ribs (a small piece of double-sided foam
   tape holds it; don't clamp it).
4. Lay the front frame face down and drop the **button** into its hole in the side wall from
   the inside, collar inwards (the collar stops it falling out).
5. Lay the board and screen into the front frame, screen down.
6. Press the back on. Small bumps click into dimples to hold it.
7. Velcro on the back.

**Buttons:** the printed push-button on the side presses SENSOP_VN, the page / edit button
(IO21). The two small holes next to it are REST and STR_IO0 (BOOT). Press those with a paperclip
(you only need BOOT for uploads).

## Measure these, then re-export

Open `lens-slate-case.scad` in [OpenSCAD](https://openscad.org) (free). The values marked
`MEASURE` are estimates:

| Setting | What to measure |
|---|---|
| `stack_t` | Back of the board to the top of the screen glass (measured 4.04) |
| `panel_off_x` | Gap from the board's USB-C end to the screen glass |
| `panel_off_y` | Gap from the button edge to the screen glass |
| `parts_h` | Tallest part on the back once the sockets are off |
| `under_battery` | Tallest part under where the battery sits |
| `btn_z` | Height of the button plungers below the board |
| `btn_protrude` | How far the SENSOP_VN plunger sticks out past the board edge (0 = flush) |

Change a value, press F6, then **File → Export → STL**. Or from the command line:

```
openscad -D 'part="front"' -o front.stl lens-slate-case.scad
```

Other useful settings: `battery_t` (a 4 mm cell makes the case ~1 mm thinner), `fit` (raise to
0.2–0.25 if the parts are too tight, lower to 0.1 if loose), `wall`, `front_t`, `back_t`.

## Not checked yet

Designed from LilyGo's drawings and the screen datasheet, not test-fitted on a real board.
Print the window test first, and expect to adjust `fit` and the `MEASURE` values once.
