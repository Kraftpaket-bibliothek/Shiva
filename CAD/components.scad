// ============================================================================
// Electronic & Mechanical COTS Components (Visualization & Clearance Check)
// ============================================================================

include <params.scad>

module n20_motor() {
    color("Silver") {
        // Gearbox + motor body
        translate([-n20_l / 2, -n20_w / 2, -n20_h / 2])
            cube([n20_l, n20_w, n20_h]);
        // Output shaft
        translate([n20_l / 2, 0, 0])
            rotate([0, 90, 0])
                cylinder(h = n20_shaft_l, d = n20_shaft_d);
    }
}

module drive_wheel() {
    color("DarkSlateGray")
        rotate([0, 90, 0])
            cylinder(h = wheel_width, d = wheel_od, center = true);
}

module lipo_battery() {
    color("Gold", 0.9)
        translate([0, 0, lipo_z])
            cube([lipo_l, lipo_w, lipo_h], center = true);
}

module xiao_esp32s3() {
    color("MidnightBlue")
        translate([-8, 0, deck_z + deck_thickness + xiao_h / 2])
            cube([xiao_l, xiao_w, xiao_h], center = true);
}

module drv8833_driver() {
    color("Crimson")
        translate([12, -5, deck_z + deck_thickness + drv_h / 2])
            cube([drv_l, drv_w, drv_h], center = true);
}

module imu_module() {
    color("ForestGreen")
        translate([10, 12, deck_z + deck_thickness + imu_h / 2])
            cube([imu_l, imu_w, imu_h], center = true);
}

module tof_sensor_ring() {
    for (angle = [0, 90, 180, 270]) {
        rotate([0, 0, angle])
            translate([tof_mount_r, 0, deck_z + deck_thickness + tof_h / 2])
                color("Purple")
                    cube([tof_t, tof_w, tof_h], center = true);
    }
}

module top_caster_ball() {
    color("LightSteelBlue")
        translate([0, 0, caster_top_z])
            sphere(d = caster_ball_d);
}

module all_components() {
    // Right motor & wheel
    translate([motor_x_center, motor_y_offset, axle_z])
        n20_motor();
    translate([wheel_x, motor_y_offset, axle_z])
        drive_wheel();

    // Left motor & wheel (mirrored)
    translate([-motor_x_center, -motor_y_offset, axle_z])
        rotate([0, 0, 180])
            n20_motor();
    translate([-wheel_x, -motor_y_offset, axle_z])
        drive_wheel();

    lipo_battery();
    xiao_esp32s3();
    drv8833_driver();
    imu_module();
    tof_sensor_ring();
    top_caster_ball();
}

if (is_undef(IS_ASSEMBLY)) {
    all_components();
}
