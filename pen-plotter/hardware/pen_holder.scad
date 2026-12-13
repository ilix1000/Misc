// Pen holder for turning a Creality Ender-3 V4 into a pen plotter.
//
// It sticks flat against the side of the toolhead (VHB / double-sided tape)
// and is held tight with two zip ties that pass through the channels on the
// outside of the plate. The pen sits in a sleeve on an arm and is locked
// with an M3 screw (a captive M3 nut sits in the slot on top of the boss).
//
// Print: flat on the bed with the BACK of the plate down, PLA or PETG,
// 0.2 mm layers, 4 walls, 30 % infill, no supports.
//
// Measure your pen and change pen_d. Everything else adapts.

/* [Pen] */
pen_d        = 10.0;  // pen barrel diameter where it will be clamped (mm)
pen_clear    = 0.4;   // extra room so the pen slides in
sleeve_h     = 28;    // length of the sleeve that grips the pen
sleeve_wall  = 3;

/* [Mount plate] */
plate_w      = 32;    // front-to-back width of the plate
plate_h      = 44;    // height of the plate
plate_t      = 4;     // thickness
arm_gap      = 4;     // space between plate and sleeve (room for fingers / the screw)

/* [Zip ties] */
tie_w        = 5.5;   // zip tie width + clearance
tie_t        = 2.2;   // zip tie thickness + clearance
tie_z        = [9, 35];   // heights of the two zip-tie channels

/* [Clamp screw] */
m3_hole      = 3.4;
nut_flat     = 5.7;   // M3 nut across flats + clearance
nut_t        = 2.6;

$fn = 64;

sleeve_od = pen_d + pen_clear + 2*sleeve_wall;
sleeve_x  = plate_t + arm_gap + sleeve_od/2;   // pen centre, measured from toolhead face
sleeve_y  = plate_w/2;
boss      = 10;                                // clamp boss size

module plate() {
    cube([plate_t, plate_w, plate_h]);
    // ridges on the outside that carry the zip-tie channels
    for (z = tie_z)
        translate([plate_t, 0, z - (tie_w + 4)/2])
            cube([tie_t + 2, plate_w, tie_w + 4]);
}

module tie_channels() {
    // cut last, so they also pass through the arm
    for (z = tie_z)
        translate([plate_t, -1, z - tie_w/2])
            cube([tie_t, plate_w + 2, tie_w]);
}

module arm() {
    // solid web from the plate to the sleeve, at the top of the plate
    translate([0, sleeve_y - sleeve_od/2, plate_h - sleeve_h])
        cube([sleeve_x, sleeve_od, sleeve_h]);
}

module sleeve_body() {
    translate([sleeve_x, sleeve_y, plate_h - sleeve_h]) {
        cylinder(d = sleeve_od, h = sleeve_h);
        // clamp boss on the outside of the sleeve
        translate([0, -boss/2, sleeve_h/2 - boss/2 - 2])
            cube([sleeve_od/2 + 6, boss, boss + 4]);
    }
}

module sleeve_cuts() {
    translate([sleeve_x, sleeve_y, plate_h - sleeve_h]) {
        // pen bore
        translate([0, 0, -1]) cylinder(d = pen_d + pen_clear, h = sleeve_h + 2);
        // screw hole, radial, pointing away from the toolhead
        translate([0, 0, sleeve_h/2])
            rotate([0, 90, 0]) cylinder(d = m3_hole, h = sleeve_od/2 + 10);
        // nut slot, open at the top of the boss
        translate([sleeve_od/2 + 1.5, -nut_flat/2, sleeve_h/2 - nut_flat/2])
            cube([nut_t, nut_flat, sleeve_h]);
    }
}

difference() {
    union() { plate(); arm(); sleeve_body(); }
    sleeve_cuts();
    tie_channels();
    // keep the toolhead face flat: nothing pokes out behind the plate
    translate([-50, -50, -50]) cube([50, 200, 200]);
}
