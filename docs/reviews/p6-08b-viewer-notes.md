# P6-08b viewer notes

Drawing and viewer only (spec `docs/specs/p6-08b-richer-race-kits.md` sections 8, 16, 20; lead ruling L-B12). No
world byte, table or tuning changed: `tools/ci/world-hashes.sh expect linux-gcc-release` gives 23 ok.

## What changed

- **Viewer drawing** (`gdext/src/viewer/plan_shapes.*`): `build_plan_shapes` follows the drawing order of
  `plans_draw.cpp` (footprint, surface, districts, lot rows, streets, bridges, walls, gates, plots, tunnels, quays,
  landings), with colours only from the table of `plan_index.hpp` and ruins only through `plan_decay_style`. The
  8.3 patterns are worked out in sample units (the samples of P6-08 8, one per metre, as the library takes them), so
  they stay the same at every zoom. Districts of use 6 get a dashed outline and no fill. Warrens are hatched only
  where they lie inside the surface polygon (the fan triangles of the district clipped by those of the surface) and
  get an outline elsewhere. Lot rows get a 7/16 fill, an outline and dividers (`lot_quads`). Access lanes are drawn
  in `PLAN_ACCESS`, tunnels dashed, plots below ground as a 2 px outline in their use colour, and civic plots
  filled. Every shape now carries its plan, seq and part kind. A test seam, `plan_part_shapes(index, row, part,
  decay)`, and `plan_shape_cover_m2` are used by U7.
- **Key list**: while the Plans box is on, the rows `lot row`, `access lane`, `tunnel`, `hall below` and `below`
  (from `plan_legend()`) come first, then the 15 rows of `plan_plot_legend()` (civic plots last). The headless
  check's expected list (`viewer_check.cpp`) matches.
- **Hover** (`ViewerModel::describe_plans`): a lot row covering the cell adds `; lots: <n> (<race key>)`; a plot below
  ground adds ` (below)` after its use word (and after its name, when it has one, so `; seat: <name>` of U1 is
  unchanged). Civic plots read `; <use word>`. `plan_text` already supplies `, <n> lots` and `, civic: ...`.
- **Scan script**: new witnesses `access_lane`, `tunnel` and `recentred`, taken from the v14 `[plans]` lines.

## L-B12: rivers inside a plan's box

Rule: inside the plan's box, the background is the **bare composite map** of P6-05b
(`render_composite_map_bare`). A river cell (water 1) is drawn as the land it lies on: the hypsometric colour of its
own elevation, with its own hillshade. Every other cell, lakes and sea included, gets exactly the colour the map
composite gives it. The only river in the picture is then the plan's own band, `plan_river` outside open water, at
its true half width from `derive.plans.river_hw_*`. This rule is integer only and needs no new library code.

- `render --plan` (`tools/worldgen-cli/cli.cpp`) passes the bare map to `render_plan`. The header comment of
  `render_plan` states the rule. `plans_draw.cpp` is unchanged.
- In the viewer, from `PLAN_ZOOM` with the Plans box on, the map's river lines are cut out of every visible plan box
  (`LayerMapView::plan_river_boxes`, clipped per segment). Each plan's channels of spec 6 that cross its box are
  drawn, clipped to the box, as `PLAN_RIVER` bands of width 2 × hw with round ends (`PlanShape::Kind::river`, built
  at load from the elevation, water, river and flow_dir layers and the meta tuning). They are drawn with the map's
  rivers, below the routes and the plans. The smooth map's tiles already show river cells as bare land. With
  `--raster-lines` the raster tiles keep their blue river cells: that option restores per-cell drawing by design.
- Seed 0 at 1024, settlement 68 (`render --plan 68 --scale 4`): the 16 m blue cells are gone and only the narrow
  bands remain, and no lot sits on water. All 14 pictures of the integration set are redrawn in
  `~/.cache/the-unmapped/out/p6-08b/viewer/png/`.
- Goldens: none pins plan pixels or legend text. The reference's `draw_plan` (`p6_08_plans_reference.py`) already
  colours its background by height and water and draws only the true band as river, so nothing changed or was
  re-recorded.

## Checks

On the existing check worlds. Every one has a witness except U7 (seeds 90, 272 and the ruin-books world have no
walled ruin of decay 3 or 4, and they print a note). Seed 161 and seed 39 hold one, so no check world was added.

- **U4** (`--expect-lots`, on seed 90): a standing town's hover holds `, <n> lots` with n = `PlanIndex::lots`, the
  viewer's index agrees, and a lot row's hover names `; lots: <n> (<race>)`.
- **U5**: a standing town's hover names a civic plot (`; hall`). It fails with `--expect-lots` and otherwise prints a
  note.
- **U6**: every plot below ground has no fill shape and exactly one outline (11, 24, 17, 19, 23 and 24 plots on the
  worlds).
- **U7**: walls of ruin p19 (seed 161, decay 4) cover 136 m² against 356 at decay 0. Ruin p23 (seed 39) covers 52
  against 138. Ruin p10 (ferry world, decay 3) covers 246 against 338.
- **L-B12**: at zoom 12, centred on a plan whose box holds a river band, no map river segment lies inside the box (0
  on every world; 41 with the cut switched off, so the check detects the defect).
- **Z4** now hides the plans while it measures river widths at zoom 512, since a plan box there takes the line out.

## Times (linux-gcc-release, machine shared with an audit)

`gdext-headless-check` took 94 s, `gdext-terrain-check` 403 s of its 900 s, and `gdext-terrain-tests` 102 s. The plans
entries in the extension tree passed, as did the main tree's plans entries, both partition entries and
`worldgen-tests-markers` (120 s together). Generating the world hashes took 159 s. The lint is clean, and the library,
CLI and extension build without warnings.
