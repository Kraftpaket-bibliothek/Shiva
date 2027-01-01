// ============================================================================
// Detailed 3D Callout Labels & Leader Lines for OpenSCAD Preview
// ============================================================================

include <params.scad>

module leader_line(p1, p2, d = 0.5) {
    hull() {
        translate(p1) sphere(d = d);
        translate(p2) sphere(d = d);
    }
}

module callout(label_text, target_pt, label_pt, halign = "left", text_size = 2.8) {
    // Target dot + leader line
    color("DimGray") {
        translate(target_pt) sphere(d = 1.4);
        leader_line(target_pt, label_pt, d = 0.5);
    }

    // Upright 3D text facing -Y (front cutaway view)
    text_offset_x = (halign == "left") ? 1.5 : ((halign == "right") ? -1.5 : 0);
    color("Black")
        translate([label_pt[0] + text_offset_x, label_pt[1], label_pt[2]])
            rotate([90, 0, 0])
                linear_extrude(height = 0.6, center = true)
                    text(
                        label_text,
                        size = text_size,
                        font = "Liberation Sans:style=Bold",
                        halign = halign,
                        valign = "center"
                    );
}

module all_labels() {
    // Top
    callout(
        "Top Spring Caster (6mm Ball)",
        [0, 0, caster_top_z],
        [4, 0, 42],
        halign = "left"
    );

    // Right side (top to bottom)
    callout(
        "Outer Shell (68mm Clear Sphere)",
        [32, 0, 14],
        [40, 0, 26],
        halign = "left"
    );
    callout(
        "DRV8833 Motor Driver",
        [12, -5, deck_z + deck_thickness + drv_h],
        [42, 0, 12],
        halign = "left"
    );
    callout(
        "6-Axis IMU (MPU6050 / ICM-42688)",
        [10, 12, deck_z + deck_thickness + imu_h],
        [42, 0, -2],
        halign = "left"
    );
    callout(
        "1S 500mAh LiPo (Low-CG Counterweight)",
        [14, 0, lipo_z],
        [40, 0, -24],
        halign = "left"
    );

    // Left side (top to bottom)
    callout(
        "XIAO ESP32S3 (MCU + WiFi/BLE)",
        [-8, 0, deck_z + deck_thickness + xiao_h],
        [-42, 0, 20],
        halign = "right"
    );
    callout(
        "4x VL53L0X ToF Sensors (0/90/180/270 deg)",
        [-tof_mount_r, 0, deck_z + deck_thickness + tof_h / 2],
        [-44, 0, 6],
        halign = "right"
    );
    callout(
        "N20 Gearmotor + 22mm Wheel (x2)",
        [-wheel_x, -motor_y_offset, axle_z],
        [-42, 0, -14],
        halign = "right"
    );

    // Bottom
    callout(
        "3D-Printed Inner Cradle",
        [0, 11, lipo_z - lipo_h / 2 - 1],
        [-4, 0, -40],
        halign = "right"
    );
}

if (is_undef(IS_ASSEMBLY)) {
    all_labels();
}
