# P6-08 viewer notes

## L-P20 plot colours by use (spec r3c, 2026-12-18)

Drawing only: no world byte, table or tuning changed (`world-hashes.sh expect linux-gcc-release`, 23 cases).

- One table in the library, `worldgen/include/worldgen/inspect/plan_index.hpp`: the `PLAN_*` colours of 21 and
  `plan_plot_colour(use)`: seat (11) (140, 40, 40), temple (12) (120, 70, 160), guild house (13) (210, 120, 40),
  order house (14) (30, 110, 110), library (15) (200, 90, 140), square (210, 200, 170), burial ground
  (90, 90, 100), any other plot (110, 60, 40). `render --plan` (`plans_draw.cpp`) and the viewer's
  `build_plan_shapes` (`gdext/src/viewer/plan_shapes.cpp`) both read it; the viewer keeps no copy of the numbers.
- Legends: `plan_plot_legend()` gives the eight plot rows (`seat plot`, `temple plot`, `guild house plot`,
  `order house plot`, `library plot`, `other plot`, `square`, `burial ground`); `plan_legend()` (every row of 21)
  holds them in place of the single `plot` row. The viewer's key list shows the eight rows as swatches after the
  land-mark rows while the Plans box is on and the world has plans; the headless check's expected key list
  (`expected_marker_legend`) has them.
- Nothing pinned plan pixels or legend text (the `draw` lines of `p6-08-plans.txt` are keyed draws, not images).
  The Python reference's `draw` command colours plots the same way (`p6_08_plans_reference.py`), no golden moved.
- Pictures at scale 4 (1024 worlds): `~/.cache/the-unmapped/out/p6-08/colours/png/`.
- Seed 0 settlement 68 (human city) has one plot, the square: it is not a capital (its civilization's capital is
  61) and its only site is a sanctum (kind 5), which is no landmark of 11.2. No human or orc city in seeds 0 to 8
  and 10 has four landmark kinds (at most three: seed 10 settlement 74, seed 2 settlement 94); elf and goblin
  capitals often have four or five (seed 0 settlement 1, seed 8 settlement 7).
