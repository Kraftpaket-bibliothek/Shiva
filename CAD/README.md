# Shiva — OpenSCAD CAD Model

Parametric 3D CAD for the **68 mm tennis-ball-sized rolling robot**.

## Files

- [`params.scad`](./params.scad) — Central dimensions for the shell, inner cradle, N20 motors, LiPo battery, ESP32-S3, and sensors.
- [`outer_shell.scad`](./outer_shell.scad) — Two-half 68 mm spherical shell with a tongue-and-groove snap/alignment seam.
- [`inner_cradle.scad`](./inner_cradle.scad) — 3D-printable internal frame: bottom LiPo counterweight tray, staggered N20 motor mounts, horizontal electronics deck, 4× ToF sensor brackets (0°/90°/180°/270°), and top spring-caster tower.
- [`components.scad`](./components.scad) — Reference geometry for COTS parts (XIAO ESP32S3, DRV8833, IMU, 4× VL53L0X ToF sensors, 2× N20 motors + 22 mm wheels, 500 mAh LiPo, 6 mm caster ball) to verify clearances.
- [`labels.scad`](./labels.scad) — Detailed 3D callout labels and leader lines for every subsystem.
- [`assembly.scad`](./assembly.scad) — Complete assembly view (set `CUTAWAY_SHELL = true` and `SHOW_LABELS = true` to inspect internal fitment with labels).

## Quick Start

1. Install [OpenSCAD](https://openscad.org/) (or the OpenSCAD CLI).
2. Open `assembly.scad` to inspect the full robot in cutaway mode.
3. To export STLs for 3D printing:
   - Open `inner_cradle.scad` → **Render (F6)** → **Export as STL**.
   - Open `outer_shell.scad` → export the top and bottom shell halves separately (clear PETG or SLA resin recommended if using internal ToF sensors).
