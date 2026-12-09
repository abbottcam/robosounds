// Lens Slate case for the LilyGo T5 4.7" E-Paper ESP32-S3 (V2.3, no touch),
// built slim: the battery and 4-pin sockets removed, battery soldered on,
// flat back for Velcro.
//
// Two parts that press together:
//   FRONT  - frame over the screen; its walls wrap the screen and board.
//   BACK   - tray with the floor and battery space; its lip slides up inside
//            the front walls and holds the board in place.
// Plus WINDOW_TEST: just the front plate, a 15-minute print to check that
// the window lines up with the screen before printing the full case.
//
// Coordinates: x along the board's length from the USB-C end (x = 0) to the
// far end; y across from the button edge (y = 0); z up towards the
// viewer, with z = 0 at the underside of the circuit board. The screen's
// ribbon-cable end (wide border) is at the USB-C end.
//
// Sources: board outline and button positions from LilyGo's EPD47-S3.dxf
// (matched against a photo of the V2.3 board); screen outline and visible
// area from the ED047TC1 datasheet. Values marked MEASURE are estimates:
// check them on the real board and edit here.
//
// Export a part: openscad -D 'part="front"' -o front.stl lens-slate-case.scad
//                (part = "front", "back", "button", "window_test" or "assembly")

part = "assembly";

/* [Board] */
board_l = 118.3;       // length (measured 118.29; DXF outline 118.1)
board_w = 63.2;        // width  (measured 63.13-63.27; DXF outline 63.1)
pcb_t = 1.6;           // board thickness (standard; only the total below matters)
stack_t = 4.04;        // measured: back of the board to the top of the screen
                       // glass (the screen sits on a layer of mounting foam)

/* [Screen] */
panel_l = 113.9;       // datasheet outline
panel_w = 62.5;
panel_t = stack_t - pcb_t;  // screen glass + its mounting foam
panel_off_x = 4.4;     // gap from the board's USB-C end to the screen glass: the
                       // glass looks flush with the far end, 118.3 - 113.9 = 4.4
panel_off_y = 0.3;     // MEASURE: gap from the button edge to the screen glass
aa_l = 103.68;         // visible area (datasheet)
aa_w = 58.32;
aa_border_usb = 9.02;  // the screen's cable end, with the wide border printed
                       // "LILYGO", is at the USB-C end (seen on the real board).
                       // Datasheet: 113.9 - 103.68 - 1.2 = 9.02 mm on that end,
                       // 1.2 mm on the other.
window_margin = 0.6;   // extra opening around the visible area

/* [Back side] */
parts_h = 3.5;         // MEASURE: tallest part on the back once the sockets are
                       // off (USB-C port / ESP32 module, about 3.2 mm)
battery_t = 5.0;       // battery thickness (5 mm: e.g. 503450 / 505060)
battery_l = 50;        // along the board
battery_w = 34;        // across the board
battery_x = 62;        // battery start, from the USB-C end (flat area at the far end)
battery_y = 22;        // battery start, from the button edge
under_battery = 2.0;   // MEASURE: tallest part under the battery (small chips)
battery_gap = 0.5;     // room for the cell to swell a little with age

/* [Case] */
wall = 1.4;            // side walls
front_t = 1.4;         // plate over the screen border
// The screen's ribbon cable folds round the board edge at the USB-C end and
// stands proud of the glass; a pocket under the plate clears it.
fold_h = 0.6;          // measured: 4.64 (back of board to top of fold) - 4.04
fold_w = 36;           // width of the pocket across the board (fold is ~29 mm, centred)
fold_clear = 0.2;
back_t = 1.2;          // floor (flat, for the Velcro)
clear = 0.3;           // gap around board and screen
fit = 0.0;             // gap between the back lip and the front walls (on a
                       // Bambu P2S: 0.15 very loose, 0.05 still a bit loose)
skirt = 2.0;           // how far the front walls reach below the board
cable_clear = 1.0;     // extra room at the USB-C end, where the screen's ribbon
                       // cable folds round the board edge
corner_r = 3;

bump_d = 1.6;
// Click points on the short ends (across the width, from the button edge),
// kept clear of the USB-C opening (usb_y +/- usb_open_w / 2).
end_snap_y = [board_w * 0.18, board_w * 0.82];          // click bumps on the back lip (reach = bump_d/2 - 0.1)

/* [Openings] */
usb_y = 23.7;          // USB-C centre, from the button edge
usb_z = -1.6;          // USB-C centre height (port sits under the board)
usb_open_w = 12.5;     // fits the plug's moulding, not just the port
usb_open_h = 6.5;
btn_rst_x = 31.0;      // REST, pin hole
btn_boot_x = 40.6;     // STR_IO0 (BOOT), pin hole: only needed for uploads
btn_user_x = 48.8;     // SENSOR_VN (IO21): page flip / hold for edit mode
btn_z = -1.4;          // MEASURE: button plunger height (below the board)
pin_hole_d = 1.8;
btn_gap_w = 5;         // width of the gaps cut in the back lip at the buttons
// Push-button for SENSOR_VN: a printed pin through the side wall. A collar
// sits in a recess on the inside of the wall so it can't fall out.
btn_protrude = 0.0;    // MEASURE: how far the button plunger sticks out past
                       // the board edge (0 = flush, negative = set back)
btn_shaft_d = 5.6;     // the part you press (and the shaft through the wall)
btn_hole_d = 6.0;      // hole in the wall
btn_tip_d = 2.6;       // tip that presses the board's button
btn_collar_d = 7.5;    // collar on the inside
btn_collar_t = 0.6;
btn_recess_d = 8.0;    // recess for the collar, cut into the wall's inside
btn_recess = 0.8;      // recess depth (collar thickness + room to move)
btn_cap = 1.5;         // how far the button stands out of the case
btn_rest_gap = 0.1;    // gap between pin tip and plunger at rest

$fn = 48;

// ----- derived ---------------------------------------------------------------

inner_l = board_l + 2 * clear + cable_clear;
inner_w = board_w + 2 * clear;
outer_l = inner_l + 2 * wall;
outer_w = inner_w + 2 * wall;
x0 = -clear - cable_clear - wall;  // outer left edge (USB-C end)
y0 = -clear - wall;
top_z = pcb_t + panel_t + front_t;
cavity = max(parts_h, under_battery + battery_t + battery_gap);
floor_z = -cavity - back_t;    // underside of the case
lip_h = skirt;                 // back lip rises to the board's underside
lip_t = 1.0;

echo(str("Case size: ", outer_l, " x ", outer_w, " x ", top_z - floor_z, " mm"));
echo(str("Space behind the board: ", cavity, " mm"));

module rounded_box(l, w, h, r) {
  linear_extrude(h)
    offset(r) offset(-r) square([l, w]);
}

// Outer shell outline between two heights.
module shell_block(z1, z2) {
  translate([x0, y0, z1]) rounded_box(outer_l, outer_w, z2 - z1, corner_r);
}

// The space the board, screen and walls' inner faces enclose.
module inner_block(z1, z2, grow = 0) {
  translate([-clear - cable_clear - grow, -clear - grow, z1])
    rounded_box(inner_l + 2 * grow, inner_w + 2 * grow, z2 - z1, max(0.5, corner_r - wall));
}

// Pocket under the front plate at the USB-C end, over the cable fold: from
// the end wall to where the glass starts, centred across the board.
module fold_pocket() {
  translate([-clear - cable_clear - 0.01, (board_w - fold_w) / 2, top_z - front_t - 0.01])
    cube([clear + cable_clear + panel_off_x + 0.01, fold_w, fold_h + fold_clear + 0.01]);
}

module window() {
  wx = panel_off_x + aa_border_usb - window_margin;
  wy = panel_off_y + (panel_w - aa_w) / 2 - window_margin;
  translate([wx, wy, top_z - front_t - 1])
    cube([aa_l + 2 * window_margin, aa_w + 2 * window_margin, front_t + 2]);
}

module usb_opening() {
  translate([x0 - 1, usb_y - usb_open_w / 2, usb_z - usb_open_h / 2])
    rotate([0, 90, 0]) translate([-usb_open_h, 0, 0])
      linear_extrude(wall + clear + 3)
        offset(1.5) offset(-1.5) square([usb_open_h, usb_open_w]);
}

module pin_hole(x) {
  translate([x, y0 - 1, btn_z]) rotate([-90, 0, 0]) cylinder(d = pin_hole_d, h = wall + 3);
}

// Hole + inside recess for the push-button. It crosses the joint between
// the two parts, so it is cut from both.
module button_hole() {
  translate([btn_user_x, y0 - 1, btn_z]) rotate([-90, 0, 0])
    cylinder(d = btn_hole_d, h = wall + 2);
  translate([btn_user_x, -clear - btn_recess, btn_z]) rotate([-90, 0, 0])
    cylinder(d = btn_recess_d, h = btn_recess + 0.01);
}

// The push-button, standing on its outer end for printing. From the outside
// in: cap + shaft through the wall, collar, tip that reaches the plunger.
module button_pin() {
  shaft = btn_cap + wall - btn_recess;                        // outside face to recess floor
  tip = max(0.2, clear + btn_recess - btn_collar_t - btn_protrude - btn_rest_gap);
  cylinder(d = btn_shaft_d, h = shaft);
  translate([0, 0, shaft]) cylinder(d = btn_collar_d, h = btn_collar_t);
  translate([0, 0, shaft + btn_collar_t]) cylinder(d = btn_tip_d, h = tip);
}

// --- FRONT -------------------------------------------------------------------

module front() {
  difference() {
    shell_block(-skirt, top_z);
    // room for screen + board (walls wrap them)
    inner_block(-skirt - 1, top_z - front_t);
    window();
    fold_pocket();
    usb_opening();
    pin_hole(btn_rst_x);
    pin_hole(btn_boot_x);
    button_hole();
    // snap dimples for the back lip
    for (x = [outer_l * 0.25, outer_l * 0.75], side = [0, 1])
      // centre nudged 0.1 mm into the wall: a sphere centred exactly on the
      // face leaves edges shared by four faces, which slicers flag as errors
      translate([x0 + x, side ? inner_w - clear + 0.1 : -clear - 0.1, -skirt / 2])
        sphere(d = 1.2);
    // and on the two short ends
    for (y = end_snap_y, end = [0, 1])
      translate([end ? board_l + clear + 0.1 : -clear - cable_clear - 0.1, y, -skirt / 2])
        sphere(d = 1.2);
  }
}

// --- BACK --------------------------------------------------------------------

module back() {
  difference() {
    union() {
      // tray: floor + walls up to the front's skirt
      difference() {
        shell_block(floor_z, -skirt);
        // The wall comes in under the lip (fit + lip_t), so the lip is
        // printed on top of it rather than floating beside it.
        inner_block(floor_z + back_t, 0, -fit - lip_t);
      }
      // lip: slides up inside the front walls, top supports the board's edge
      difference() {
        inner_block(-skirt - 0.01, 0, -fit);
        inner_block(-skirt - 1, 1, -fit - lip_t);
      }
      // snap bumps
      for (x = [outer_l * 0.25, outer_l * 0.75], side = [0, 1])
        translate([x0 + x, side ? inner_w - clear - fit - 0.1 : -clear + fit + 0.1, -skirt / 2])
          sphere(d = bump_d);  // nudged 0.1 mm into the lip like the dimples
      for (y = end_snap_y, end = [0, 1])
        translate([end ? board_l + clear - fit - 0.1 : -clear - cable_clear + fit + 0.1, y, -skirt / 2])
          sphere(d = bump_d);
      // battery locating ribs (low, so the cell can't slide)
      for (dx = [-1.2, battery_l + 0.2])
        translate([battery_x + dx, battery_y, floor_z + back_t]) cube([1, battery_w, 1.2]);
    }
    usb_opening();
    button_hole();
    // lip cut-outs where parts sit at the board edge
    translate([-clear - cable_clear - 2, usb_y - usb_open_w / 2, -skirt - 1])
      cube([3 + fit + lip_t, usb_open_w, skirt + 2]);
    // Gaps in the lip for the button bodies (which hang below the board).
    // They start at the inside face of the wall, so the outside stays solid;
    // the buttons are reached through the front frame's holes.
    for (x = [btn_rst_x, btn_boot_x])
      translate([x - btn_gap_w / 2, -clear, -skirt - 3]) cube([btn_gap_w, fit + lip_t + 1, skirt + 4]);
    // the push-button's gap is wider and deeper, so its collar can move in
    translate([btn_user_x - (btn_recess_d + 1) / 2, -clear, btn_z - btn_recess_d / 2 - 0.5])
      cube([btn_recess_d + 1, fit + lip_t + 1, btn_recess_d + 1]);
  }
}

// --- parts -------------------------------------------------------------------

module window_test() {
  difference() {
    translate([x0, y0, 0]) rounded_box(outer_l, outer_w, front_t, corner_r);
    translate([0, 0, -top_z + front_t]) window();
  }
}

if (part == "front") rotate([180, 0, 0]) front();        // print face down
else if (part == "back") back();                         // print floor down
else if (part == "window_test") window_test();
else if (part == "button") button_pin();                 // print standing up
else if (part == "assembly") {                           // assembly preview
  color("dimgray") front();
  color("silver") translate([0, 0, -6]) back();
  color("orange") translate([btn_user_x, y0 - btn_cap, btn_z]) rotate([-90, 0, 0]) button_pin();
}
