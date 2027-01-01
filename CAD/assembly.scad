// ============================================================================
// Full Robot Assembly (Cutaway or Complete View)
// Open this file in OpenSCAD to inspect the full robot!
// ============================================================================

IS_ASSEMBLY = true;

include <params.scad>
use <outer_shell.scad>
use <inner_cradle.scad>
use <components.scad>
use <labels.scad>

// Set to true to slice the outer shell in half so you can see inside clearly
CUTAWAY_SHELL = true;
// Set to true to display detailed 3D callout labels and leader lines
SHOW_LABELS = true;

module full_assembly() {
    inner_cradle();
    all_components();

    if (SHOW_LABELS) {
        all_labels();
    }

    color("LightCyan", 0.25) {
        if (CUTAWAY_SHELL) {
            difference() {
                union() {
                    outer_shell_bottom();
                    outer_shell_top();
                }
                // Remove front half (-Y) for cutaway inspection
                translate([0, -shell_od / 2, 0])
                    cube([shell_od + 2, shell_od, shell_od + 2], center = true);
            }
        } else {
            outer_shell_bottom();
            outer_shell_top();
        }
    }
}

full_assembly();
