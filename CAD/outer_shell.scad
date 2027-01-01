// ============================================================================
// Outer Spherical Shell (2-Half Split Design)
// Print in clear PETG/resin or use a 68mm clear polycarbonate craft sphere.
// ============================================================================

include <params.scad>

module outer_shell_bottom() {
    difference() {
        union() {
            // Main lower hemisphere
            difference() {
                sphere(d = shell_od);
                sphere(d = shell_id);
                translate([0, 0, shell_od / 2])
                    cube([shell_od + 2, shell_od + 2, shell_od], center = true);
            }
            // Inner alignment lip (male)
            difference() {
                cylinder(h = shell_seam_h, r = (shell_id / 2) + shell_seam_lip - shell_tol);
                translate([0, 0, -0.1])
                    cylinder(h = shell_seam_h + 0.2, r = shell_id / 2);
            }
        }
    }
}

module outer_shell_top() {
    difference() {
        // Main upper hemisphere
        difference() {
            sphere(d = shell_od);
            sphere(d = shell_id);
            translate([0, 0, -shell_od / 2])
                cube([shell_od + 2, shell_od + 2, shell_od], center = true);
        }
        // Female groove to accept bottom lip
        translate([0, 0, -0.05])
            difference() {
                cylinder(h = shell_seam_h + shell_tol, r = (shell_id / 2) + shell_seam_lip + shell_tol);
                translate([0, 0, -0.1])
                    cylinder(h = shell_seam_h + shell_tol + 0.2, r = (shell_id / 2) - 0.1);
            }
    }
}

// Preview both halves when opened directly
if (is_undef(IS_ASSEMBLY)) {
    color("LightCyan", 0.35) {
        outer_shell_bottom();
        translate([0, 0, 12]) // Exploded slightly for inspection
            outer_shell_top();
    }
}
