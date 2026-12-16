# P6-06a ferries and mark sizes: viewer notes

Viewer engineer, 2026-12-16. Spec `docs/specs/p6-06a-ferries-and-mark-sizes.md` r1, sections 2.9, 4 and 4.1;
generator 0.50.0, schema 27, on branch `p6/06a-viewer` from 1e5194b7 (the library part). Nothing under
`worldgen/` or `tools/worldgen-cli/` changed; no golden moved.

## Built (all under `gdext/`)

- **Ferry strokes.** `RouteStyle::ferry` (`route_strokes.hpp`). `HistoryState::build_route_strokes` gives a
  ferry road (trace 4) three geometries, each smoothed once: leg A (a ... La) and leg B (Lb ... b) as road
  strokes (old-road strokes for an old ferry road, whose crossing is not drawn), and the crossing from La to Lb
  as a ferry stroke, so the dashes meet both legs and no road line or bridge case runs across the water.
  `ferry_span(row)` (chain positions of the first and last water cell, from `RoadIndex::ferry`),
  `on_crossing(row, cell)` and `has_ferry()` are public.
- **Drawing above `VECTOR_ZOOM`.** Pass 3a of `LayerMapView::route_draw_items`, after trails and before roads:
  one item of `FERRY_DASH_PX` (2 px), dashes of `FERRY_DASH_ON_PX` 4 px and gaps of `FERRY_DASH_OFF_PX` 4 px
  at every zoom, in `ROUTE_FERRY`, no case. Below it the tiles show the overlay of the library's `draw_routes`
  (unchanged code: the library already draws pass 3a); `--raster-lines` keeps that at every zoom.
- **Hover** (`HistoryState::route_text`). Crossing cells are never road, casing or old-road cells. After the
  road text and before trails: a drawn crossing cell (p mod 4 < 2; any crossing cell when the routes are drawn
  in screen space, as for trails and sea routes) reads `ferry on the road from <A> to <B>, built by <realm>[
  with <realm>] in <year>[ (and <n> more)]`. A ferry road's land legs add ` (with a ferry)` to the road text
  (before ` (and <n> more)`).
- **Key list.** Row `ferry` (icon: dashes of two cells and gaps of two, `ROUTE_FERRY`) after `road`, while
  `Roads` is on and the world has a ferry road.
- **Land marks.** `land_mark_text` lists the covering marks youngest first (larger year, then larger id), at
  most four, then `; and <k> more`. The drawn mark comes from the library's `draw_land_marks`, which already
  shows the youngest.
- **Books in a ruin.** `HistoryState::left_books_text(settlement)`: `; books: <title> (left at <site name>)`
  for the copies of state 2 whose `site` has `site.settlement` = the ruin, in row id order, at most three,
  then ` and <k> more`, under P6-06's year rule (`copy_shown`); appended last to a ruin's (and old ruin's)
  hover, after the ruin's dungeon text.

## Readings

1. The crossing stroke runs from La to Lb (the landings are land cells of the legs too), so the dashes start
   at the shore; spec 2.9's "the crossing" is read as the water run with its two joins.
2. "Hover on a drawn crossing cell" uses the same rule as trails and sea routes: the dash cells below the
   cross-over, every crossing cell above it (the screen-space dashes no longer follow the cells).
3. A crossing cell next to a landing reads as the road (road cells are hovered by their 8-neighbourhood, as
   before); the ferry text shows from one cell off the shore.
4. A cell shared by a bridge and a ferry is a road cell of the bridging row (impl notes R5), so its hover
   names the road; `crossing()` gives bridge there.
5. The key row needs a ferry road anywhere in the world, not one in force at Y (spec: "the world has one").
6. The ruin's books list counts every copy left at the ruin's sites that shows at Y; an ended wild tower's
   copies stay in the browser only (spec 4.1).

## Checks

New:

- **R6** (`--expect-ferry`; reported when a world has none; `check_ferry` in `viewer_check.cpp`): the first
  ferry road at E when in force, else in its first year: the overlay equals `draw_routes` from the check's own
  `RoadIndex` and water layer; dash cells in `ROUTE_FERRY`, gaps as the map (cells no other route meets); a
  dash cell with no land road cell in its 8-neighbourhood hovered as `ferry on the road from ..., built by
  ...` and `RoadIndex::crossing` = ferry there; a leg cell named by this road alone ends its road text with
  ` (with a ferry)`; the key row `ferry`, and the `Roads` box removes the dashes, the row and the hover and
  all come back. At zoom 8 on the crossing: exactly one ferry item of 2 px, no dash longer than 4 px, no road
  core within half a cell of an inner crossing cell, a gap cell named under the screen-space hover; with
  `set_screen_space_routes(false)` (`--raster-lines`) nothing drawn in screen space and every dash cell back
  in the tiles.
- **C4** (`viewer_check_spellbooks.cpp`, with C0 to C3): the first copy left at a site of a ruin drawn at E;
  the ruin's hover ends with the check's own books list. Reported when none.

Changed, because the spec changed what they see:

- **R0** and **R5** take the first road that is not a ferry road (a crossing is no road core, and an old
  ferry's crossing is not drawn as old road). No check world has a ferry, so their picks are unchanged.
- **L0** and **L3**: `hover_part` reads the cell's marks in the hover's new order (youngest first). L0 also
  checks a stacked cell: the first point mark's centre under marks of two or more years lists them youngest
  first. L3 failed at seed 90 after the change (refuge mark 116 is no longer among the four youngest at its
  centre, now that younger raid marks cover it more widely); it now takes the first cell of the refuge disc,
  row by row, whose hover lists the mark.
- R3, R4, Z0 to Z8 and L1, L2 needed no change (no ferry in their worlds; Z8's "other routes at least 2 px"
  admits the 2 px ferry item).

## Check worlds

The shipped data writes no ferry road. The scan (`scan_check_worlds.sh`, new witnesses `ferry` from `[routes]
ferries` and `book_left_ruin`) over seeds 0 to 499 at 512 with the data root `worldgen/tests/data/ferry`
(about 26 minutes at three jobs on a loaded machine) found a ferry only in seeds 251 and 321. **Seed 251 at
512** with that root is the ferry world (`headless_check.cmake` 2h, `FERRY_DATA_DIR`), run with
`--expect-history library --expect-ferry`; the fallback seed 57 at 1024 is not needed. R6 at seed 251: road
r9 from s13 to s29, built 5232 (not in force at E), landings (354, 232) and (363, 241), 8 crossing cells, 4
dash and 4 gap cells, the hover `ferry on the road from Snakog Hole to Kukreet Pit, built by The Slik-Bok Horde
with The Gneetgnug Horde in 5232`, the leg cell (315, 151) with ` (with a ferry)`, 30 dashes at zoom 8.

The other check worlds (90, 272, 161, 39) pass all their checks at 0.50.0 after the L3 change and are kept.
None has a copy left in a ruin, so C4 is reported in each (seeds 87, 137, 199, 279, 281, 373 and 469 of the
scan have one; seed 87 has six at the ruin Raerco).

## Timings (`linux-gcc-release`, other agents' suites running)

`gdext-headless-check` 134 s (seven viewer runs, the ferry world added; 145 s in the first run), 
`gdext-terrain-check` 614 s (timeout 900), `gdext-terrain-tests` 163 s, `gdext-prop-room-check` 5.6 s,
`gdext-vr-script-check` 0.4 s; all five passed. The extension built with no warning.

## Screenshots (`~/.cache/the-unmapped/out/p6-06a/viewer/`)

- `ferry-low-zoom.png` (seed 251, year 5232, zoom 1.9) and `ferry-low-zoom-crop.png` (the lake, enlarged):
  the raster dashes, dark cell pairs from the north shore to the island town.
- `ferry-high-zoom.png` (zoom 12): the road ends at the shore, the crossing is thin dark dashes over the lake
  to the island town's glyph; the key row `ferry` under `road`.
- `raid-stack.png` and `raid-stack-status2.png` (seed 90 at E, cell (272, 291), raids of radius 5, 4 and 6):
  the hover `marked: ravaged (raid, 5818); marked: famine (famine, 5566); marked: ravaged (raid, 5333); marked:
  ravaged (raid, 5040)`. The tints themselves are faint at this zoom (world critic P6-05 F1).
- `ruin-books.png` and `ruin-books-status2.png` (seed 87 at E, the ruin Raerco under the pointer): `...; books:
  The Little Mysteries (left at The House of Efosie), The Dew-Book (left at The House of Efosie), The Long
  Remembering (left at The House of Efosie) and 3 more`. The status line lies below a 1600 by 900 window (the
  left pane's key list is taller), so these were taken in a 5200 by 1800 window and the line cropped in two
  rows.


## Window fit and follow-ups (2026-12-16)

**Cause of the overflow.** The left pane was a plain `VBoxContainer` (`Sidebar`) holding the key list, an
`ItemList` with `auto_height` (since P4-04, ddb5581f, 2026-11-23), so the pane's minimum height was the whole
key list: 1,623 px with every Markers box on and 42 rows (seed 39). The `HSplitContainer` takes the largest
minimum height of its children and the screen, a full-rect `Control`, grows to its minimum whatever the
window's size, so everything below the window's bottom (the lower part of the map area: year bar, hover and
status lines) was cut off. The key list passed 900 px as the P6 stages added rows (routes, sites, land
marks). The right pane had the same fault on its Legend tab: `LegendTitle`, an autowrapped `Label`, laid out at
width 0 while the tab had never been shown, asked for 1,245 px.

**Fix.**
- `game/viewer/viewer.tscn`: the left pane is a `ScrollContainer` `%SidebarScroll` (vertical only, 340 px)
  around `Sidebar`; `LayerList` and `MetaTree` keep 160 and 120 px when the pane scrolls. The mouse wheel over
  the pane scrolls it; the map zooms only on wheel events it receives itself.
- `LegendTitle` wraps to at most three lines with an ellipsis, the whole title as its tooltip.
- The hover line (`CellLabel`) wraps to at most four lines and always keeps their height (`_ready` measures
  four lines of the label's own font), so a long hover never grows the screen or moves the map.
- Key list: an icon whose colour has a contrast ratio below 2 against the list's panel (WCAG 2 relative
  luminance, the panel's `StyleBoxFlat` colour) is drawn on a 21 x 21 square of the ground it stands on in the
  map (`ViewerModel::get_marker_legend` gives each route, harbour and land-mark row a `ground`): `ferry` on
  the map's lake water (64, 128, 204), `sacked mark` and `corrupted mark` on the water layer's land (214, 200,
  160). The harbour's dark blue reaches a ratio of 2 on the theme's panel and keeps its plain icon (M1 fails
  if it is grounded). Map colours are unchanged.
- A ruin's hover: the cause sentence loses its full stop before the dungeon and books parts (`...were lost;
  books: ...`, `...; dungeon: ...`); the M-check's expected ruin text follows.

**Checks W0 to W2** (`viewer_check_layout.cpp`, last, on every world with a history). The headless display
server has no window (its root viewport has no size), so the check sets the screen's size with
`Control::set_size`, as `run_check_deferred` already does at the project's size, and lays it out
synchronously; a screen whose minimum size exceeds the given size grows past it, which is the fault. W0: at
1600 x 900 and 1280 x 720, Markers on with every box (42 key rows on seed 39), each right-pane tab: the screen
keeps the size, and the left and right panes, the year bar and each of its controls, the hover line and the
status line lie inside the window rectangle. W1: a ruin's hover set with `hover_cell` shows at least one line
inside the window. W2: at 1280 x 720 a wheel event pushed through the viewport over the left pane scrolls it
(0 to 90 px of 1,878) and starts no zoom, and the same event over the map does (so the event reaches the
controls headless). On the scene before the fix (`git show HEAD:game/viewer/viewer.tscn`, the new code) all
three failed: W0 `Sidebar at (0, 0) size (340, 1623) is not inside the window at 1600x900`, W1 the hover line
at y 1521, W2 `the left pane is a VBoxContainer, not a ScrollContainer`. M1 now expects the grounded rows at
21 x 21 with the ground colour at their corner.

**C4 and the ruin-books world.** `--expect-ruin-books` makes C4 fail when no copy is left in a ruin drawn at E.
The scan of seeds 0 to 499 at 512 (made with the ferry data root, whose history and books are those of the
shipped data; the seven `book_left_ruin` seeds rescanned with `game/data` gave the same witness lines) has
seven seeds with such a copy, and none holds every witness of a check world (39 needs `mark_blight` with
`book_sanctum` and `book_plundered`; 272 `book_plundered`; 161 `exile`; 90 `MAIN`), so **seed 87 at 512** is
a sixth history world (`headless_check.cmake` 2i), run `--expect-history library --expect-ruin-books`: C4 at
the ruin Raerco (s2), `...and 74 were lost; books: The Little Mysteries (left at The House of Efosie), ...
and 3 more`; C0 to C2 pass there, C3 is reported.

**Results** (`linux-gcc-release`): `gdext-headless-check` passed (eight viewer runs), `gdext-terrain-check`
630 s, `gdext-terrain-tests` 152 s, `gdext-prop-room-check` and `gdext-vr-script-check` passed.

**Screenshots** (under `xvfb-run`, `--resolution` and `--size` equal): `fit-1600x900.png` and
`fit-1280x720.png` (seed 87 at E, zoom 6, pointer on Raerco): the whole screen inside the window, the year bar
and both lines visible; at 1600 the hover shows the books in full in three lines, at 1280 four lines end in an
ellipsis after the second book. `ferry-key-crop.png` (seed 251, a 1600 x 1900 window, the key list): the
`ferry` row on water, `sacked mark` and `corrupted mark` on land.

## Open

- No shipped world has a ferry; the ferry world runs on a test data root that must be kept in step with
  `game/data` (impl notes reading 2).
- At 1280 x 720 a ruin's hover with books needs five lines; the hover line shows four and ends the fourth with
  an ellipsis (at 1600 x 900 the Raerco hover fits in three).

## Drawing that can be seen (spec r2 section 15, 2026-12-16)

Library (`worldgen/src/inspect/marks_draw.cpp`, `routes_draw.cpp`, `markers.hpp`; integers only, no world byte
moves): `MARK_TINT` 8, `MARK_TINT_OLD` 4, `MARK_RING` 12, `MARK_RING_OLD` 6, `MARK_RING_CONTRAST` 32, the corrupted
wood (40, 10, 55) at `MARK_TINT_CORRUPTED` 9 and `_OLD` 5; `shown_land_marks` and `land_mark_pixel` as 15.1, with
`draw_land_marks` built on them; three small public helpers beside them, `land_mark_colour`, `land_mark_fill` and
`ferry_dash_cell` (the dash rule of 15.2, so the viewer's hover and checks use the library's rule); pass 3a draws
the dash cells as a cased road with every crossing cell in the no-case set, pass 1 an old ferry's dash cells in
old-road colours; `ROUTE_FERRY` is gone. Hand cases (a) to (h) of 15.6 and the ferry cases (m = 1, 2, 3, 5, 9, 12,
14, and every m from 8 to 200 for first, last and gap) are in `worldgen/tests/p6_06a_engineer_test.cpp`.

Viewer: the mark overlay comes from `shown_land_marks` (per shown cell kind, age, ring flag; the ring marks and
each cell's ring slot), raster cells are `land_mark_pixel`, the smooth fill keeps P6-05b's feathering from
`land_mark_colour`/`land_mark_fill` (the `x 4 / 3` scaling and the corrupted swap are gone), the ring is a 2 px line
(`mark_ring_draw_items`, outer edge on the circle of radius + 0.5 cells) drawn after the rivers and before the
routes; ferry dashes by `LayerMapView::ferry_dash_spans` in the road's casing and core widths, an old ferry's
crossing as style `old_ferry` in pass 1; the key row `ferry` is the icon of 15.2 on the lake, always grounded
(`ground_always`); the land-mark key rows show the fill on the map's land at its weight.

### Readings

1. **Ring clipping in the smooth map.** The circle of radius + 0.5 cells runs over cells outside the disc near
   the diagonals (for radius 4 at 45 degrees it crosses cell (3, 3), which the disc does not cover), so the literal
   rule "only over pixels whose cell has that mark as its shown mark" breaks every ring of radius up to about 9
   into four arcs. A piece of the line is drawn where the cell under it is land and it, or the cell just inside
   the line (radius − 0.75 cells, always covered), shows the mark. Rings still cross lakes, which are land (L-K2).
2. **15.6 (d).** "No ring on the border column" is read as: the map's edge is no edge of the mark (an off-map
   neighbour counts as covered); where the disc's own edge meets the border, the border cell is a ring cell.
3. **L4** takes the first ring cell on an axis of its mark (the circle lies along that cell's outer edge; near
   the diagonals it passes up to 0.4 cells outside a ring cell, about 3 px at zoom 8).
4. **M1**: a row other than `ferry` counts as grounded when its icon's corner is opaque; with the fills on land
   no land-mark row is grounded any more (sacked and corrupted were).

### Checks (`linux-gcc-release`)

All five `gdext` entries pass: `gdext-headless-check` 100 s, `gdext-terrain-check` 422 s, `gdext-terrain-tests`
105 s, `gdext-prop-room-check` 3 s, `gdext-vr-script-check` 0.2 s. R6 at seed 251: 8 crossing cells, 4 dash cells in
`ROUTE_ROAD_CORE`; at zoom 8 a casing of 6.3 px and a core of 3.2 px, 4 dashes of D = 11.2 px, the first and last
4.0 px from the landings, shortest gap 16.3 px; the old crossing at 6000 (ended 5796) equals `draw_routes`, 4 dash
cells in `ROUTE_OLD_ROAD`, 2 old-ferry items. L4 passes on all four history worlds. The engineer test and the
lint (with its self-test) pass. The full worldgen suite was not run (the drawing goldens move with the reference).

### Look (`~/.cache/the-unmapped/out/p6-06a/drawing/`)

- `cmp-d1.png` (seed 9 at (722, 530), the critic's c1 left, now right): the stacked raids now show as nested
  rings around the ruin; their sizes can be told apart.
- `cmp-ferry-zoom.png` (seed 251, 5780 and 6000, worldgen-cli at scale 4): the crossing of 8 cells is two cased
  road stubs at the landings with a 4-cell gap; it reads as a road that goes on over the water, but at map scale it
  can also read as a road broken at the shore. The old ferry is grey stubs.
- `v9-s251-y5780-z12.png`, `v7-crop.png` (viewer, zoom 12): the ferry is a clear cased dashed road across the
  lake; the old ferry continues as grey dashes. Best of the set.
- `cmp-d4.png`, `zoom-s10-551.png` (seed 10 at (551, 379), five stacked marks, all old at 6000): weak. An old
  ring (6/16) on a light yellow realm passes the contrast test against the base (46 luma) but is only about 23
  luma from the old fill beside it, so the edge barely shows. The rule compares the ring with the base, not with
  the fill.
- `v4-s10-z8-crop.png` (viewer, zoom 8, the same place): the ring of the larger mark is hidden wherever the
  smaller younger mark is shown, so it shows as broken arcs outside the inner ring (spec: "where another mark is
  shown, m's ring is hidden"). As written; it looks like a dashed circle.
- `v1-s9-low.png` (zoom 1.5): marks are still hard to size at whole-map scale (one or two pixels of ring).

### Open

- Old rings on light realms (above) and the broken outer rings of concentric stacks, for the critic's recheck.
- Smooth-mode rings cross lakes (lakes are land by L-K2).
