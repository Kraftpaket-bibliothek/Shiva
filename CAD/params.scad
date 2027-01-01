// ============================================================================
// Shiva — Tennis-Ball Rolling Robot (Parametric Dimensions)
// All units in millimeters (mm).
// ============================================================================

$fn = 64; // Smoothness for curves (increase to 96-128 for final STL export)

// --- 1. Outer Shell (Tennis Ball ~65-68 mm) ---
shell_od        = 68.0;
shell_wall      = 2.5;
shell_id        = shell_od - 2 * shell_wall; // 63.0 mm
shell_seam_lip  = 1.2;  // Tongue-and-groove lip thickness
shell_seam_h    = 2.5;  // Height of overlap lip
shell_tol       = 0.25; // Print clearance between shell halves

// --- 2. Inner Cradle Envelope ---
radial_clearance = 1.5;
cradle_max_r     = (shell_id / 2) - radial_clearance; // 30.0 mm

// --- 3. Drive Motors (2x N20 Micro Metal Gearmotors) & Wheels ---
// N20 body: 12mm wide x 10mm tall x 24mm long (gearbox + motor)
n20_w           = 12.0;
n20_h           = 10.0;
n20_l           = 24.0;
n20_shaft_l     = 9.0;
n20_shaft_d     = 3.0;

// Staggered slightly in Y so two 24mm motors fit inside the 63mm sphere
motor_y_offset  = 6.5;
motor_x_center  = 2.0;  // Motor body shifted inward toward center
axle_z          = -14.0;

wheel_od        = 22.0;
wheel_width     = 5.0;
wheel_x         = 16.5; // Distance from X=0 to wheel center

// --- 4. LiPo Battery (1S 3.7V 500mAh — Bottom Counterweight) ---
lipo_l          = 30.0;
lipo_w          = 20.0;
lipo_h          = 8.0;
lipo_z          = -23.0; // Center Z of battery (low CG!)

// --- 5. Horizontal Electronics Deck ---
deck_z          = 4.0;   // Bottom of electronics deck (near equator)
deck_thickness  = 2.0;
deck_r          = 28.0;  // 56 mm diameter (clears 63 mm inner sphere)

// --- 6. Electronic Modules (for fitment check) ---
// Seeed Studio XIAO ESP32S3
xiao_l          = 21.0;
xiao_w          = 17.5;
xiao_h          = 4.5;

// DRV8833 Dual Motor Driver
drv_l           = 18.0;
drv_w           = 15.0;
drv_h           = 3.5;

// 6-Axis IMU (MPU6050 / ICM-42688 breakout)
imu_l           = 15.0;
imu_w           = 15.0;
imu_h           = 3.0;

// VL53L0X / VL53L4CD ToF Laser Distance Sensor
tof_w           = 13.0;
tof_h           = 10.5;
tof_t           = 2.5;
tof_mount_r     = 24.5;  // Radial distance of ToF PCB face

// --- 7. Top Spring-Loaded Caster ---
caster_ball_d   = 6.0;
caster_post_d   = 8.0;
caster_top_z    = (shell_id / 2) - (caster_ball_d / 2); // Ball touches top inner wall
