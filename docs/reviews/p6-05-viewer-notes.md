# P6-05 land marks: viewer notes

Viewer engineer, 2026-12-14. Spec `docs/specs/p6-05-land-marks.md` sections 15 and 16. Generator 0.47.0, schema 24. No change under `worldgen/`: `LandMarkIndex`, `draw_land_marks`, `site_groups`, `burial_glyph_offset` and the code words were enough. No code of the 3D track changed; `gdext-terrain-check` (seed 43) passes as before.

## Built

- **Load.** `HistoryState` loads `LandMarkIndex::load(reader, &history, &sites)` after `SiteIndex`. A failure leaves the rest loaded and shows `land marks: <code>: <message>` under the file name, as the routes' and sites' errors are shown.
- **Overlay.** The marks tint map cells, so they are drawn like the routes: into the map's tiles, not as glyphs. `HistoryState::update_land_marks` runs `draw_land_marks` for Y over a black buffer and decodes each tinted cell into (tint colour, strength 6 or 3). The decoding is exact, since (t × a + 8) div 16 differs for all sixteen pairs of kind and strength; an unknown value throws. `LayerMapView` applies the tint to whatever view is shown, with the library's formula, then lays the route cells over it. The order is the CLI's: land marks, routes, derived sites, markers. The overlay is recomputed only when the marks in force at Y, the marks 1,500 years old at Y, or the box change. Only changed tiles are uploaded.
- **Box and key.** `Land marks` (`MarkLandMarks` in `viewer.tscn`) comes after `Tombs and graves` and is on by default (`MarkerOptions::land_marks`). The key list gains the rows `<kind> mark` for the eight kinds (a full swatch in the kind's colour) and `old mark (1500 years or more)` (a checkered swatch). They show while the box is on and the world has marks.
- **Hover.** The order is history glyphs, then derived and group glyphs, then the cell. The cell text ends with `; marked: <kind> (<source>[ of <region name at Y>], <year>)` for up to four covering marks, smallest id first, then `; and <k> more` (`HistoryState::land_mark_text`).
- **Grouped sites (15.1, Paul's ruling).**
  - `LayerMapView::SITE_GROUP_ZOOM` = 6 screen pixels per cell (the spec's initial value, not changed).
  - The model lists `site_groups(Y)` as marker entries of type `group`, first in `get_markers()`. Each entry has glyph 32 `site group`, the fill from the spec and its count.
  - Each grouped derived entry carries form 2, and a group entry form 1. The view draws form 1 below the zoom and form 2 at or above it, so crossing the zoom is a redraw of glyphs only: no map tile is uploaded and no model call is made.
  - Hit tests and hover follow the same rule.
  - A group's hover is `<n> sites: <b> battlefields, <r> barrows, <g> graves, <first> to <last>; zoom in to see them`.
  - Below the zoom, a count label (the theme's font, black with a white outline) is drawn beside each group glyph.
- **Burial headstone (15.2).** A derived tomb entry's `x, y` is `burial_glyph_offset(tomb, settlement)` when it is a burial ground, with the row's cell kept as `cell_x, cell_y`. Drawing, hit test and hover use the offset cell.
- **Browser.** An event's detail gains one `marked: <kind> at (x, y), <r> cells` line (or `, the whole region`) for each mark of `of_event`. The `cell` link centres the map on the mark.
- **Checks.**
  - New: L0 to L3, S5, S6 and M28 (`check_land_marks`), with the options `--expect-land-marks`, `--expect-blight-mark`, `--expect-region-mark`, `--expect-refuge-mark`, `--expect-site-group` and `--expect-burial-offset`.
  - Amended: `image_with_markers` draws the land marks first, from the index, whatever the box says. Every `markers-<Y>.png` comparison therefore covers them (M28).
  - Amended: H6 expects the marks suffix after the holding text.
  - Amended: `expected_marker_rows` and `expected_marker_legend` hold the group entries and the mark rows.
  - Amended: S0 skips the group entries when it asks that derived entries come first. Its hit test is at zoom 8, at or above `SITE_GROUP_ZOOM`.
  - Amended: the route checks R0 to R5 run with the Land marks box off, since they compare tiles with the image cell by cell.
- **Bench.** `--bench` adds `zoom across SITE_GROUP_ZOOM`: 40 zoom changes about the first group, with the tiles uploaded. The windowed pass also times the next `frame_post_draw` after a zoom change.
- **Scan witnesses.** `gdext/scripts/scan_check_worlds.sh` adds the following, from the world report's `[land_marks]` or the tables:
  - `mark_<kind>` for the eight kinds;
  - `mark_region_ravage` and `mark_region_deep`;
  - `mark_blight`, `mark_dark_sanctum` and `mark_relic`;
  - `site_group:<largest>`;
  - `burial_offset`.

## Check worlds (512)

| Seed | Role | New |
| --- | --- | --- |
| 90 | real world | L0, S5 (4 groups, largest 9), S6, M28 |
| 272 | vassal and sea world | L0, S5 (largest 10), S6, M28 |
| 161 | refuge, exile and sea-route world | L0, L2 (a ravaged region), L3, S5, S6 |
| 3 | blight world (new) | L1 (blight e981, a wood of 30 cells round its tower), with L0, L3, S5 and S6 run but not required |

None of the three worlds holds a blight. In the scan of seeds 0 to 249 at 0.47.0, no seed holds a blight together with seed 161's requirements (a refuge, an order in exile and a sea route). Seed 120 has no order in exile and no region mark, and seed 55 has no sea route. Spec 16 allows a fourth world, so seed 3 is it: the smallest seed with `blights_marked` above 0. It runs `--expect-history library --expect-blight-mark` alone. `headless_check.cmake` requires a battlefield mark in seed 90, a refuge mark and a region mark in seed 161, and a blight's mark in seed 3. S5 and S6 are asserted by the viewer, since the report counts neither. No sampled world has a mark of a deep horror's region (`mark_region_deep`).

## Results (`linux-gcc-release`, a machine at load 9 to 16 on 6 cores)

- `ctest -R gdext`: all five pass.
  - `gdext-headless-check` took 148 s with four history worlds. In an earlier run at load 16, the 512 world's viewer step passed the old 120 s step timeout. The viewer step now has 240 s, and the CTest entry 600 s (was 300).
  - `gdext-terrain-check`: see the report.
  - The other three are unchanged.
- **Bench, seed 90 at 512, headless:**
  - Year changes 0 to 6000 and back: mean 2.4 ms, slowest 35.6 ms. The marker step, including the land-mark key, was at most 26 ms.
  - Zoom across `SITE_GROUP_ZOOM`, 40 times: mean 0.019 ms, max 0.027 ms, 0 map tiles uploaded.
- **Bench under `xvfb-run` (software renderer):**
  - A frame with no change already takes 38.8 ms on average, so the frame times measure llvmpipe more than the viewer.
  - `set_year` to the next drawn frame: mean 41.8 ms.
  - A zoom across the constant to the next drawn frame: mean 58.2 ms, max 65.1 ms.
  - The work of the viewer itself is under 1 ms for a zoom and 2 ms on average for a year change.

## Readings

1. The marks text is added to the cell hover only, not to a glyph's hover. Many checks compare glyph texts exactly, and spec 16 puts marks after the glyphs.
2. The key rows read `<kind word> mark`. The spec names the kinds but not the labels.
3. The group hover uses the singular for a count of 1 (`1 barrow`) and keeps `0 graves`, as the spec's form lists all three counts.
4. The tint is applied to every view, not only to the territory composite, as `render --layer <x> --markers` does.

## Not done

- No `mark_region_deep` witness in any check world.
- `SITE_GROUP_ZOOM` is left at 6, waiting for Paul's review.
