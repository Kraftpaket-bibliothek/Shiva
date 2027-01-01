// ============================================================================
// Inner Cradle (3D-Printable Structural Frame)
// Holds: LiPo battery (bottom), 2x N20 motors, horizontal electronics deck,
//        4x ToF sensor brackets, and top spring-caster mast.
// ============================================================================

include <params.scad>

module motor_cradle_clip() {
    wall = 1.6;
    difference() {
        cube([n20_l + 2, n20_w + 2 * wall, n20_h + 2 * wall], center = true);
        cube([n20_l + 2.5, n20_w + 0.3, n20_h + 0.3], center = true);
    }
}

module electronics_deck() {
    difference() {
        // Circular horizontal deck at equator
        translate([0, 0, deck_z])
            cylinder(h = deck_thickness, r = deck_r);

        // Wire pass-through slots from battery/motors below
        for (sx = [-1, 1]) {
            translate([sx * 10, 0, deck_z - 0.1])
                cylinder(h = deck_thickness + 0.2, d = 5.0);
        }
    }

    // 4x vertical ToF sensor brackets at 0, 90, 180, 270 deg
    for (angle = [0, 90, 180, 270]) {
        rotate([0, 0, angle]) {
            translate([tof_mount_r - tof_t / 2 - 1.5, 0, deck_z + deck_thickness + tof_h / 2])
                cube([1.6, tof_w + 2, tof_h], center = true);
        }
    }
}

module battery_tray() {
    wall = 1.6;
    tray_z = lipo_z - lipo_h / 2 - wall;
    difference() {
        translate([0, 0, tray_z + (lipo_h + wall) / 2])
            cube([lipo_l + 2 * wall, lipo_w + 2 * wall, lipo_h + wall], center = true);
        translate([0, 0, lipo_z + 0.5])
            cube([lipo_l + 0.4, lipo_w + 0.4, lipo_h + 1.0], center = true);
    }
}

module support_struts() {
    // Two vertical struts connecting battery tray -> motor mounts -> deck
    for (sy = [-1, 1]) {
        translate([0, sy * (lipo_w / 2 + 1.5), (deck_z + lipo_z) / 2])
            cube([8.0, 2.5, deck_z - lipo_z], center = true);
    }
}

module top_caster_tower() {
    // Hollow tower rising from deck to hold a spring + 6mm caster ball
    tower_h = caster_top_z - (deck_z + deck_thickness);
    translate([0, 0, deck_z + deck_thickness]) {
        difference() {
            cylinder(h = tower_h, d = caster_post_d);
            translate([0, 0, 2.0])
                cylinder(h = tower_h, d = caster_ball_d + 0.4);
        }
    }
}

module inner_cradle() {
    color("Orange", 0.85) {
        electronics_deck();
        battery_tray();
        support_struts();
        top_caster_tower();

        // Motor mounts
        translate([motor_x_center, motor_y_offset, axle_z])
            motor_cradle_clip();
        translate([-motor_x_center, -motor_y_offset, axle_z])
            motor_cradle_clip();
    }
}

if (is_undef(IS_ASSEMBLY)) {
    inner_cradle();
}
