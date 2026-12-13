# P6-03 road network: implementation notes

Generator engineer, 2026-12-11. Spec `docs/specs/p6-03-road-network.md`, parts A and B of section 26.
Generator 0.45.0, schema 22 (table `road`), world report v4, 162 streams. No history byte changes.

## What was built

- Part A: the stage `routes` after `history` (`worldgen/src/derive/routes.cpp`, `routes_trace.cpp`, `routes_trails.cpp`, `routes_points.cpp`, `route_checks.cpp`; public `worldgen/derive/routes.hpp`, `worldgen/stages/routes.hpp`); the required fixed-id tuning kind `derive` with id `routes` (`game/data/derive/routes.toml`, interim values, also copied into the `geo` and `geo-small` test data roots); stream 162 `derive.routes.wander`; table `road` (`DDL_ROAD`, `RoadTableRow`, `StageWriter::write_road`, `read_road_rows`); `inspect::RoadIndex` (`worldgen/inspect/route_index.hpp`), the one reader (lead ruling 1); reader checks W1 to W8 in `road_table_problem`, run by `RoadIndex::load`; report v4 with `[routes]`; `docs/specs/schema.md` at version 22.
- Part B: `draw_routes` (`worldgen/src/inspect/routes_draw.cpp`): old roads, sea dashes, trail dots, casing, core, all under the glyphs; P6-02's link API removed (lead ruling 2); `worldgen-cli render ... --markers` draws the routes from `RoadIndex`.
- Engineer smoke test `worldgen/tests/p6_03_engineer_test.cpp` (codec example, four step-cost examples, a flat diagonal trace, shipped tuning equals `RoutesTuning{}`).

Run: `worldgen-cli generate --seed 42 --map-size 1024 --out w.db` (routes runs by default, last of the nine stages); `worldgen-cli report --db w.db` prints `[routes]`; `worldgen-cli render --db w.db --composite territory --markers`.

## Readings (I-n)

Marked **ruling** where the lead should decide.

- **I-1** The stage reads the history rows as the pipeline captured them when written (`CommittedRows` gains events, participants, values, settlements, relations and sites), not a reader over the file. They are the stored rows byte for byte; on a resumed run they would have to be read from the file (no resume path exists for `routes` yet).
- **I-2** W6: a missing `road_built` or `sea_route_opened` row is reported at the first trail row, or at `r<size+1>` when the table has no trail; the spec names no row.
- **I-3** **ruling** `trails_untraced` in report v4 cannot be computed by a reader without the tuning (the candidate list depends on `trails_max` and `trail_margin`). The report recomputes the candidates with the compiled defaults `RoutesTuning{}`, which equal the shipped file (smoke test). After calibration changes the shipped values, the key will be wrong unless the defaults follow. Alternative: store the count in `meta` or drop the key.
- **I-4** The sea corner rule (W7 and the search) applies only to ocean-to-ocean diagonal steps; the first step off the quay and the last step onto the target are exempt, as the move rule of the spec lists them separately.
- **I-5** E for the stage is `history_params().span`; open rows read `ended_year` NULL.
- **I-6** Roles and values of 142 and 147 are found by name through `compiled_event_catalogue()`, not by fixed numbers.
- **I-7** A relation row's `since_event` is matched to the road's `built_event` for `ended_year` and `ending_event`; a trail ends by the smaller-id rule of 8.3.
- **I-8** Paul's open questions Q-P6-03-1 to 5 are built with their "meanwhile" choices behind the tuning values of `routes.toml` (no hidden constants beyond `BRIDGE_CLASS` 3 and `PASS_ROAD_MOTIVE` 4, both named in the header).

## Could not be built as written / for others

- Removing the link API (17.1) breaks the `gdext` viewer build (`viewer_model.cpp`, `history_state.cpp`, `viewer_check.cpp` use `RoadLinkMarker`, `draw_road_links`, `MARKER_ROAD`, `MARKER_SEA_ROUTE`, `YearMarkers::roads`). Part D, the viewer engineer's.
- Test files edited only to compile: `worldgen/tests/markers_support.hpp` (link dump and call removed), `worldgen/tests/p6_02_engineer_test.cpp` (the `draw_road_links` case removed), `tools/worldgen-cli/tests/cli_markers_test.cpp` (the call removed, a comment left for the test writer).
- `MarkerIndex::region_seeds_` is now unused (kept; no warning).

## Measurements (seeds 0 to 19 at 1024, `linux-gcc-release`)

| Item | Value |
| --- | --- |
| roads traced of roads recorded (kinds 1, 2, 4) | 278 of 278; tiers 1/2/3: 172/104/1, none untraced |
| land polyline cells on sea or lake | 0 (W7 passes on all 20 reports and both renders) |
| detour ratio (octile length over octile distance), roads | median 1.150, p90 2.37, max 10.89 (seed 0 road 2, tier 2) |
| detour median by tier | tier 1 1.04, tier 2 1.77, tier 3 4.02 |
| road cells shared with another road | median 310 per mille (0 to 440) |
| trails per settlement | median 3 in every world (= `trails_max`); 96 to 186 trails a world; 6 to 108 candidate pairs untraced; 3 to 20 settlements unjoined |
| sea routes | 1 in 20 worlds (seed 13) |
| `road` table bytes (dbstat) | median 16,384 (12,288 to 20,480), 0.24% of the file |
| processor time added | median 0.46 s, max 0.61 s a world (0.44.0 at about 26.5 s) |
| determinism | seed 0 generated twice identical; seed 13 with `--threads 1` identical to the default |

History identity: seeds 0 to 9 (and 10 to 19) at 1024, every line of `hash --detail` other than `file`, `schema`, `table meta` and the new `table road` is identical to the 0.44.0 build.

Look at the images: `~/.cache/the-unmapped/out/p6-03/impl/s42.territory.markers.png`, `s13.territory.markers.png`. Roads follow valleys and cross rivers at bridges; trails dot between neighbouring towns; the cased roads read well on the territory fill.

### Finding for calibration: tier 2 is common and long

104 of 278 roads (37%) fail tier 1 and take tier 2, with a median detour of 1.77. A temporary diagnostic (removed) showed that tier-2 paths cross many cells with `walk_area` 0 whose grade is under `grade_max_permille`: the tier-1 soundness rule `walk_area > 0` refuses the small walkable pockets that P1-05 R5 drops below `walk_min_cells` and the cliff-edge links, so tier 1 fails between two towns that a gentle path joins. Trying soundness by grade alone moved seed 1 to all tier 1, but seeds 0, 7 and 9 kept 4 to 9 tier-2 roads. The spec rule is built as written; the calibration agent or the spec writer may want to revisit it (or `end_radius`, `cut_radius`).

## Existing suite

`ctest --preset linux-gcc-release`: 90 of 132 entries pass, 42 fail (all 31 failing library entries and 11 CLI entries; none crashed, no timeout). The causes, by count of failing checks in the log:

1. **Required kind `derive` missing** (621 messages): test data roots assembled by the tests (elevation, climate, resources, biomes and regions tuning tests, P1 support headers, `p3_01_history_support.hpp`, the relations and alliances data tests, `data_history_*`) do not hold `derive/routes.toml`, and the loader refuses a root without a required kind. The shipped root and the `geo` and `geo-small` fixture roots were given the file. Every hand-made root needs it (test writer), unless the lead rules the kind optional for roots that stop before `routes`.
2. **`meta.stages` and the stage list** (the most frequent word in the log): worlds generated by default now run `routes`, so expected stage lists and whole-world hashes differ.
3. **Version-carrying values**: generator 0.45.0, schema 22, the content hash of the data root (new kind), the page count, the stream count 162, the report header v4 (`history_report_fixtures_test.cpp`, `timeline_golden_test.cpp`, `browser_report_test.cpp`, `cli_p1_07_identity_test.cpp`, `p6_01_followups_property_test.cpp`, `db_writer_reader_test.cpp`).
4. **`markers.txt` and the markers support** after the link API was removed.

No failure points at a changed history byte; the identity sweep above confirms it.

## Follow-up: L-N1 to L-N3

Generator engineer, 2026-12-11, after the lead's rulings on this branch.

### L-N1: tier 1 without `walk_area`

The rule as built (`trace_land`, `worldgen/src/derive/routes_trace.cpp`): at **tier 1** a step u -> v is allowed when v is land (`water` <= 1: not lake, not sea), v satisfies the tier's region rule (idx(v) defined and idx(v) in {idx(u), idx(u) + 1}), the corner rule holds, and **either v is a works or end cell (6.2) or g_raw(u, v) <= `grade_max_permille`** (the existing tuning value, 280, with g_raw of 4.2: |h(v) - h(u)| * 1000 div R on the stored elevation units, exactly as before). `walk_area` is not read at tier 1. The step's cost is 4.2's with no steep factor. Spec 6.3 already names `grade_max_permille` as tier 1's slope limit, so no new tuning value was needed.

**Tiers 2 and 3 are unchanged**: a step there is steep (cost times `steep_factor`) unless v is a works or end cell or (`walk_area`(v) > 0 and g_raw <= `grade_max_permille`), as 6.2 says. So 6.2's "sound" now describes tiers 2 and 3 only; the spec text should say so (for the spec writer).

**Trails** use tier 1 only (8.2), so the new rule applies to them too: a trail now enters gentle ground outside any walk area. Over seeds 0 to 19 the trails rose from 2,839 to 3,008 and the untraced candidate pairs fell from 697 to 251 in all. If the lead wants trails kept to walk areas, that is a separate rule.

### L-N2: `trails_untraced` in `meta`

The stage writes `meta.routes.trails_untraced` (canonical decimal) with the count of 8.1's candidate pairs whose trace failed, from the run's own tuning; it is written with every other meta key in ascending key order at finalize. New writer API `WorldWriter::set_stage_meta_integer(key, value)` (refuses an invalid key, a key without '.', a `param.` key and the keys the writer owns) and `StageContext::set_meta_integer`; the key constant is `derive::META_TRAILS_UNTRACED`. The report reads it (`meta_value_invalid` when a world that ran `routes` lacks it or holds a non-canonical value) and no longer builds `trail_candidates` or reads `region_border` for it. The other `[routes]` values were checked: each is computed from the stored `road` rows, the `water` and `river` layers and the history tables; the only compiled constant read is `BRIDGE_CLASS` 3 (not tuning). Spec 13 (meta) and 16 should name the key.

### L-N3

No change: the kind `derive` stays required.

### Measurements (seeds 0 to 19 at 1024, `linux-gcc-release`, 5 parallel; before = 44d252b3, after = this change, time against 0.44.0 in the same run)

| Item | Before | After |
| --- | --- | --- |
| roads by tier 0/1/2/3 | 0/172/104/1 | 0/216/60/1 |
| detour, all roads: median / p90 / max (per mille) | 1150 / 2365 / 10887 | 1150 / 2266 / 10887 |
| detour median by tier 1 / 2 / 3 | 1038 / 1759 / 4018 | 1069 / 1895 / 4352 |
| road cells shared, median per mille | 309.5 | 298.5 |
| cells on lake or sea | 0 (W7 passes, 40 reports without error) | 0 |
| trails / untraced pairs, 20 worlds | 2,839 / 697 | 3,008 / 251 |
| processor time added over 0.44.0, median / max | 0.60 / 0.83 s | 0.55 / 0.69 s |

The three largest detours after the change:

| Seed, road | Straight (o/5 cells) | Length (len/5) | Tier | Why |
| --- | --- | --- | --- | --- |
| 0, road 2 | 42.6 | 463.8 (ratio 10.9) | 2 | The towns' regions 36 (The Lonely Heaths) and 45 (South Heath) share a border with `walk_pairs` 0 and no pass; history recorded the walk chain 36-47-49-50-45, which loops about 100 cells south. |
| 9, road 10 | 104.2 | 539.4 (5.2) | 2 | Regions 20 (Northeast Peaks) and 29 share a closed border; the recorded chain 20-12-24-26-29 goes round by the east (x to 848). |
| 18, road 5 | 137.2 | 597.2 (4.35) | 3 | First border of the chain (27-17) is closed with no pass; tier 3 is needed and its box covers the recorded regions' wide bounds. |

Maximum detour stays above 4 (10.9) and comes from the recorded-regions constraint: in each case the straight line crosses a border history found closed (no walk link, no pass), so history's region path goes round it and the road follows that path. Seed 19 road 4 (4.24) is the same pattern (23-18 closed, chain 23-25-18). Whether a road may cut such a border (it is closed by P1-05's walk rule, not by the slope limit alone) is the lead's ruling; the constraint is unchanged here.

History identity: seeds 0 to 4 at 1024, every line of `hash --detail` but `file`, `schema`, `table meta` and `table road` equals the 0.44.0 build's. Lint: 0 findings.

## Untraced roads (tier 4)

Generator engineer, 2026-12-12, after calibration's RN1 list (`p6-03-calibration.md`). Generator stays 0.45.0, schema 22; no tuning value or field added.

### Diagnosis: every tier-0 row has an end town on a lake island

A land body is a component of land cells (`water` <= 1) under the land trace's own steps (8 neighbours, the corner rule). In every listed case the two towns lie on different land bodies, the smaller one bounded only by lake cells (`water` 2), so no path exists at any tier and none can without entering a lake.

| Seed / size | Roads | Island town | Island (cells, bbox, regions) | Narrowest lake gap (4-steps over lake) |
| --- | --- | --- | --- | --- |
| 57 / 1024 | 7, 12, 20, 23 | 82 Git (781,593) | 6,474 cells, (717,542)-(818,723), regions 23, 34, 38, 43 | 1 cell, at (783,610) |
| 103 / 1024 | 15 | 108 Twiathlie (818,625) | 2,545 cells, (779,590)-(829,670), regions 33, 35 | 5 cells, at (773,632) |
| 3 / 2048 | 54, 63 | 322 and 325 | 1,709 cells, (1444,894)-(1498,941), regions 49, 59, 66 | 1 cell, at (1483,902) |

(The other ends, 59, 75, 78, 118, 2 and 308, are on the mainland body.) So the defect is not in the trace and not a missing fallback: P6-02 records a road between region chains whose regions hold land on both sides of a lake, to a town that stands on an island in it. Under Paul's rule (no road on lake or sea) these rows stay tier 0. Remedies are the lead's: P6-02 refusing a road to a town whose land body differs (changes history bytes), or a ruling that a road may bridge a lake gap of one cell (seeds 57 and 3; seed 103 needs five).

### The rule as built (for the test writer's reference)

For a road or pass road (6.1) from town cell a to town cell b:

1. **Land bodies.** Before any search, label the land bodies: scan cells in ascending index; each unlabelled land cell starts a breadth-first fill over 8-neighbour steps onto land cells, a diagonal step refused when both of its corner cells (u.x + dx, u.y) and (u.x, u.y + dy) have `water` != 0 (the search's corner rule; it is symmetric). Lake and sea cells have body 0. If body(a) != body(b) or body(a) = 0, the row is **tier 0** (`trace` 0, `cells` 0, no points) and no search runs. This changes no row: every tier fails between two bodies.
2. **Tiers 1, 2, 3** exactly as 6.3 and L-N1 (unchanged; tier 3 boxed by the regions of P grown by `tier3_margin`).
3. **Tier 4 (whole map).** When tier 3 fails: the cells allowed are all land cells of the map (no box, no region rule, no order); the move rule is land, the corner rule and `max_settled`; a step's weight is tier 3's (4.2's cost, times `steep_factor` when the step is not sound by 6.2: v a works or end cell, or `walk_area`(v) > 0 and g_raw <= `grade_max_permille`), then **times `steep_factor` again when region(v) is not in P** (so a steep step outside P costs `steep_factor`^2 times). Works and end cells as for tiers 1 to 3. Shared discount as for every road (9). Search and tie-break as 5.
4. **Stored `trace`.** A path found at tier 4 is stored as **`trace` 3** (the open tier), so 10's range 0 to 3, W1 and report v4's `roads_by_trace` are unchanged. A trace-3 row whose cells leave the tier-3 box was found at tier 4. `RoutesStats::roads_whole_map` counts them (not stored).
5. **End cells.** No wider search for an enterable end cell was built: W7 requires a road to begin and end on its towns' own cells, every town cell in the listed cases is land, and a town whose own cell is enclosed by water is an island under rule 1.

Trails and sea routes are unchanged.

### Measurements (`linux-gcc-release`; before = 1d5b8b27, after = this change)

| Item | Before | After |
| --- | --- | --- |
| seeds 0 to 39 at 1024: roads by tier 0/1/2/3 | 0/536/63/2 | 0/536/63/2 |
| rows changed (all kinds, 6,612 rows) | | 0 |
| detour p50 / p90 (per mille, roads) | 1158 / 2160 | 1158 / 2160 |
| world files byte-identical (seeds 0 to 39, 57, 103 at 1024, 3 at 2048) | | 43 of 43 |
| processor time, median of seeds 0 to 39 | 27.45 s | 27.47 s |
| tier-0 rows (seeds 57, 103 at 1024; 3 at 2048) | 7 | 7 (all island ends) |

`hash --detail` on seeds 0 to 4: identical to the build before. Tier 4 was exercised with a temporary build that started at tier 4 (reverted): seed 0 traced all 8 roads (stored trace 3) and seed 57 all but its 4 island rows, and `report` (which runs `road_table_problem`) passed on both. No world in the samples needs tier 4. Lint: 0 findings.

### Longest detour (seed 148, road 7, ratio 17.7, tier 2)

Towns at (487,315) in region 5 and (485,347) in region 11; the border 5-11 has `walk_pairs` 0 and no pass, and the straight line runs through region 10, which is not on the recorded chain 5-7-12-13-11 (borders 13, 113, 110 and 27 walk pairs) that loops west to x = 244. It is the recorded-regions constraint, accepted under L-N4; nothing else is wrong with the trace.

### Seen in passing

`RoutesTuning{}` still holds `grade_max_permille` 280 while the shipped file holds 360 since calibration; the engineer smoke test's "shipped tuning equals `RoutesTuning{}`" case will fail unless the default follows (not changed here).

## Lake strait bridges (L-N5)

Generator engineer, 2026-12-12, from lead ruling L-N5 (put to Paul as Q-P6-03-6). Generator stays 0.45.0, schema 22. New field `lake_bridge_cells` (8; 0 to 32, 0 = off) of `derive.routes`, in the shipped file and the three test data roots (`routes`, `geo`, `geo-small`); new meta key `routes.lake_bridge_cells`. Also: `RoutesTuning{}`'s `grade_max_permille` is now 360, equal to the shipped file (the struct's convention is that its defaults equal the shipped file; the test data roots keep 280).

### The rule as built (for the test writer's reference)

For a road or pass road (6.1) from town cell a to town cell b, with the land bodies of "Untraced roads" rule 1:

1. **When.** If body(a) = 0 or body(b) = 0: tier 0, no search. If body(a) = body(b): exactly as before (no lake bridge at any tier; such rows keep their bytes). If body(a) != body(b): tier 0 when `lake_bridge_cells` = 0; otherwise the tiers 1 to 4 run as before with lake bridges allowed (B = `lake_bridge_cells`). Trails and sea routes never bridge a lake.
2. **The bridge move.** From a settled land cell u, for each step direction code d = 0..7 in ascending order (P1-00 2.3: DX = 1,1,0,-1,-1,-1,0,1, DY = 0,1,1,1,0,-1,-1,-1), walk c_j = u + j (DX[d], DY[d]) for j = 1, 2, ..., B + 1, with prev = u at the start; stop at the map's edge. At each c_j: at tiers 1 and 2, if idx(c_j) is neither idx(prev) nor idx(prev) + 1, stop (idx = position in P, -1 outside). If water(c_j) = 2: stop when j > B, or c_j is outside the tier's box (tier 3), or (tiers 1, 2) idx(c_j) < 0; else add the lake cell's weight, prev = c_j and go on. Otherwise (c_j not lake): if j >= 2 and c_j is an allowed land cell of the tier (land, in the box, idx >= 0 at tiers 1 and 2) and the ordinary entry rule of the tier admits the step prev -> c_j (tier 1: special cell or grade <= `grade_max_permille`; region order), offer c_j with the run's lake weights plus that entry's weight; stop. So a bridge is 1 to B lake cells in a straight line between two land cells; a run that meets the ocean, river (water 1) at j = 1, or a 9th lake cell offers nothing.
3. **Weights.** A lake cell c reached by a step of length L (5 straight, 7 diagonal): w = L * 1000 + `bridge_cost`; then w = w * `shared_permille` div 1000 if c is a shared road cell (9); then w = w * `steep_factor` at tier 4 when region(c) is not in P. The landing cell v (from the last lake cell p): exactly the ordinary step weight of the tier for p -> v (4.2's `step_cost` with the grade from p's height to v's, the steep factor of 6.2 at tiers 2 to 4, tier 4's outside-P factor), with **no corner rule** on any step of the run (entry, along, landing). The move's weight is the sum; the search offers it to v with predecessor u, exactly as an ordinary step (5: the offer is taken when (d, pred) is lexicographically smaller; ordinary steps of u are offered before its bridge moves, directions ascending; the order of offers cannot change the result, since (cost, pred) is a strict total order and an ordinary step and a bridge from one u never reach the same cell).
4. **Chain.** Read back from b through the predecessors; between a cell and a predecessor that is not an 8-neighbour, the straight run's cells are inserted. If the chain then holds a cell twice (two bridges crossing one lake cell), that tier fails and the next tier runs. Bounds: `max_settled` as for every search; a bridge scan reads at most 8 (B + 1) cells per settled cell.
5. **Stored.** The lake cells are in `points` and `cells` like any cell; `trace` as for a land road (tier 4 stored as 3). `RoutesStats::roads_lake_bridged` and `lake_bridge_cells` count them (not stored).

### Reader (W7, ground) and the other readers

- The limit B_r is meta `routes.lake_bridge_cells` (canonical decimal, at most 32; absent = 0, so a world without the key allows no lake cell; any other text is `meta_value_invalid`), never the data present when the reader runs (L-N2).
- For a row of kind 1 or 2: for each maximal run of consecutive chain positions i0..i1 whose cells all have water 2, the run is a **lake bridge** when i0 >= 1, i1 + 1 < cells, i1 - i0 + 1 <= B_r, water(cells[i0 - 1]) <= 1, water(cells[i1 + 1]) <= 1, and every step cells[m - 1] -> cells[m] for m = i0 .. i1 + 1 has the same (dx, dy). Then: a cell with water > 1 fails W7 unless it lies on a lake bridge (so trails, any ocean cell and any lake cell off a valid run fail as before); the corner rule is not applied to a diagonal step whose either end lies on a lake bridge. The sea-route corner rule applies only to rows of kind 4 (unchanged).
- `RoadIndex::crossing` gives `bridge` for a lake cell of a land row; report v4's `bridges` counts lake bridge cells with the river bridges (no new line). `draw_routes` needs no change: the core is drawn on the cell and the casing never on water, so a lake bridge looks like a river bridge.

### Measurements (`linux-gcc-release`; before = 7523acdf, i.e. the eng-r3 "after" worlds of the same binary)

| Item | Result |
| --- | --- |
| seeds 0 to 39 at 1024: road rows changed (all kinds, 6,612 rows) | 0 |
| roads by tier 0/1/2/3, seeds 0 to 39 | 0/536/63/2 (unchanged) |
| processor time, median of seeds 0 to 39 (and seed 3 at 2048) | 27.04 s (27.47 s before) |
| seed 57 / 1024, roads 7, 12, 20, 23 (to island town 82) | all tier 1: 465, 392, 316 and 88 cells; lake cells 3, 3, 8, 8 (runs of 3 at (740,568), diagonal; 8 at (789,572); 8 at (782,579)) |
| seed 103 / 1024, road 15 (to town 108) | tier 1, 255 cells, two runs: 7 lake cells at (776,661) to the island and 1 at (697,754), a same-body inlet the cheapest chain also bridges (the rule allows any lake bridge on a road whose ends differ in body) |
| seed 3 / 2048, roads 54, 63 (to towns 322, 325) | still tier 0: the island (body of 1,709 cells) reaches only two islets of 2 and 8 cells by a 1-cell run; its shortest straight lake run to the mainland is 13 cells (from (1484,935)), above 8. The diagnosis's "gap 1 cell" was to those islets |
| `report` (reader checks) | passes on seeds 57, 103, 3 at 2048 and 0 to 4 |
| lint | 0 findings |

World files of seeds 0 to 39 differ from the build before only in `meta` (the content hash of the data root and the new key `routes.lake_bridge_cells`). Picture: `~/.cache/the-unmapped/out/p6-03/eng-r4/seed57-bridge.png` (territory with markers at scale 4, cells (725,550) to (805,625)); both bridges of town 82 are old roads at the present and draw as continuous lines over the lake. The golden file's world cases already failed before this change (L-N1, integration notes); the hand grids' "tier 0 on a lake-split landmass" case through the test API now gets `lake_bridge_cells` 8 from `RoutesTuning{}` and may bridge, which is the test writer's to amend, with `p6_03_checks.hpp`'s and the Python reference's field lists (new field) and grade default.

## Smoothing (L-N6)

> **Superseded in part by "Look round two" below:** rule 1 is replaced, rule 4 is replaced, rule 5's end tangents are amended, rule 6 gains three refusals, rule 7 is replaced and a rule 8 is added; rules 0, 2 and 3 stand. The tuning gains three fields and `smooth_offset_permille` ships at 350. The measurements and pictures of this section describe the earlier rule.

Generator engineer, 2026-12-12, from lead ruling L-N6 (Paul: roads "a little more organic than straight lines"). Generator stays 0.45.0, schema 22. Code: `worldgen/src/derive/routes_smooth.cpp` (`derive::smooth_land`, public in `worldgen/derive/routes.hpp`; scratch `SmoothScratch` in `routes_internal.hpp`), called from `Tracer::road` and `Tracer::trail` in `routes.cpp`. Sea routes are not smoothed.

### Tuning (`derive.routes`, appended after `lake_bridge_cells`)

| Field | Type | Shipped | Test roots `geo`, `geo-small`, `routes` | Meaning |
| --- | --- | --- | --- | --- |
| `smooth_cells` | int(0, 64) | 24 | **0** | N, spacing of the side points in cells; **0 = off**: every chain is stored exactly as the search found it |
| `smooth_pull_cells` | int(0, 1024) | 256 | 256 | P, the longest straight pull in traced positions |
| `smooth_pull_permille` | int(0, 1000) | 50 | 50 | the extra cost a straight pull may add |
| `smooth_offset_permille` | int(0, 500) | 250 | 250 | A, the largest side offset in per mille of N |

The test roots are switched off so that the existing fixture goldens stay valid (the test writer adds an "on" root). `RoutesTuning{}` equals the shipped file again (it also had `wander_cells` 8 and `wander_permille` 300 against the shipped 16 and 900; now 16 and 900). No data check beyond the bounds. No meta key: no reader needs the values (every check of 15 holds for a smoothed chain).

### Where it runs (rule 0)

For a road (6.3, every tier including 4) the chain that `trace_land` returns at the first tier that finds one is smoothed with the `LandRule` of that tier (before tier 4 is stored as 3), the same `SharedCells` the search used, and K_w = `stream_key(seed, "derive.routes.wander")`; the smoothed chain is the row's `cells` and `points` and is what `mark` adds to the shared cells, so later roads and trails share the smoothed cells (9). For a trail (8.2) the same with the trail's rule. Tier 0 rows and sea routes are untouched. `trace` is the tier the search found (smoothing never changes it). If N = 0 or the chain has fewer than 3 cells the chain is returned unchanged.

Notation: c[0..m-1] the traced chain; orig(x) = the position of cell x in c, or -1; idx, cell_ok (land, inside the rule's box if boxed, idx >= 0 unless tier >= 3), special(v) (works or end cell) as in the search; water, beach (land with an ocean 8-neighbour), shared(v) = `SharedCells::at(v)`. Cell (x, y) as a point is (256 x, 256 y) (fixed point FP = 256). floor_div is floor division; `octile5(dx, dy)` = 5 max(|dx|,|dy|) + 2 min(|dx|,|dy|). Chebyshev distance cheb.

### Rule 1: fixed positions

Position i is fixed when any holds: i = 0 or i = m - 1; water(c[i]) != 0, or water(c[i-1]) != 0, or water(c[i+1]) != 0 (river fords and bridges, lake-bridge runs, and the cell either side); c[i] is a works cell (`rule.works`: pass path cells and cut cells); shared(c[i]) (a cell of an earlier eligible row: shared stretches and junctions stay cell for cell). End cells (`rule.ends`) are not fixed.

### Rule 2: spans

Walk b = 1..m-1; at each fixed b with previous fixed a (a = 0 at the start): if b - a >= 2 the span (a, b) is smoothed (rules 3 to 7) and appends its cells after c[a] up to and including c[b]; else c[b] is appended. Spans run in ascending order. The occupancy set occ starts as every cell of c.

### Rule 6: validity of a piece (used by rules 3 and 7)

A piece is a cell sequence q[0..L] that replaces traced positions i..j (q[0] = c[i], q[L] = c[j], i < j, each step an 8-neighbour step). It is valid when, for every p = 1..L:
- cell_ok(q[p]);
- if p < L: let o = orig(q[p]); refuse when occ holds q[p] and not (i < o < j); refuse when o = -1 and (water(q[p]) != 0 or beach(q[p]) or shared(q[p])) (no new ford, lake, beach or shared cell);
- the step u = q[p-1] -> v = q[p]: refused by the corner rule (diagonal and both corner cells (ux+dx, uy), (ux, uy+dy) have water != 0); at tiers 1 and 2 refused unless idx(v) is idx(u) or idx(u) + 1; then accepted when orig(u) >= 0 and orig(v) = orig(u) + 1 (a traced step); otherwise accepted only when special(v) or g_raw(u, v) <= `grade_max_permille` (at every tier: walk_area is not read; a new step is never steep).

### Rule 3: key positions of a span (a, b)

W[k] = the sum of w(c[t-1], c[t]) for t = a+1..k (W[a] = 0), w the search's weight at the row's tier: tier 1 `step_cost(u, v, shared(v), false)`; tiers 2 to 4 `step_cost(u, v, shared(v), !sound)` with sound = special(v) or (walk(v) > 0 and g_raw <= `grade_max_permille`), times `steep_factor` at tier 4 when idx(v) < 0.

line(x, y) for cells x != y: D = cheb(x, y), dx, dy the offsets; for k = 0..D the cell (x.x + floor_div(2 k dx + D, 2 D), x.y + floor_div(2 k dy + D, 2 D)); D + 1 cells.

keys = [a]; i = a; while i < b: candidates in this order: b if b - i <= P; then i + k N for k = floor(P / N) down to 1, each only if i + k N < b. The first candidate j whose line(c[i], c[j]) is valid (rule 6 with i, j) and whose cost (sum of w over its steps) satisfies cost * 1000 <= (W[j] - W[i]) * (1000 + `smooth_pull_permille`) is the next key; if none passes, the next key is min(b, i + N). Append it and continue from it.

### Rule 4: control polygon for a factor f in {2, -2, 1, -1, 0}

amax = N * 256 * A div 1000 (integer division, all positive); lo = amax div 2. For each consecutive key pair (K, K') (cells (px, py), (qx, qy), dx = qx - px, dy = qy - py in cells): append the key point (256 px, 256 py); parts = max(1, (octile5(dx, dy) + (5 N) div 2) div (5 N)); len = max(1, isqrt(dx^2 + dy^2)) (`isqrt_u64`, floor); for r = 1..parts-1:
- bx = 256 px + floor_div(r * 256 dx, parts), by likewise;
- the anchor cell (X, Y) = (floor_div(bx + 128, 256), floor_div(by + 128, 256));
- o = lo + pick(draw(K_w, 1, X, Y, 0), amax - lo + 1); if pick(draw(K_w, 1, X, Y, 1), 2) = 1 then o = -o (`history::draw` and `history::pick`; w0 = 1 keeps these draws apart from the wander lattice's w0 = 0);
- o = floor_div(o * f, 2);
- the point (clamp(bx + floor_div(-dy * o, len), 0, 256 (n-1)), clamp(by + floor_div(dx * o, len), 0, 256 (n-1))).
After the last pair append the last key point. key_at[k] = the polygon index of key k.

### Rule 5: the curve of polygon pieces j0..j1 (from key_at[k] to key_at[k+1])

For each piece j (V_j -> V_{j+1}): chord(j) = max(1, octile5 of V_{j+1} - V_j in fixed point). Tangents (fixed point): m0 = V_{j+1} - V_j if j = 0, else floor_div((V_{j+1} - V_{j-1}) * chord(j), chord(j-1) + chord(j)) per coordinate; m1 = V_{j+1} - V_j if j + 1 is the polygon's last index, else floor_div((V_{j+2} - V_j) * chord(j), chord(j) + chord(j+1)). S = 4 (max(|dX|, |dY|) div 256 + 1) with dX, dY = V_{j+1} - V_j (integer division of a non-negative value). For s = 0..S (s = 1..S for every piece after the first of the run): h00 = 2s^3 - 3s^2 S + S^3, h10 = s^3 - 2s^2 S + s S^2, h01 = -2s^3 + 3s^2 S, h11 = s^3 - s^2 S; per coordinate num = h00 V_j + h10 m0 + h01 V_{j+1} + h11 m1, cell = clamp(floor_div(num + 128 S^3, 256 S^3), 0, n - 1); push the cell (x, y).

push(c): if the list is not empty and cheb(last, c) > 1, first push_one each interior cell of line(last, c) in order; then push_one(c). push_one(c): if c equals the last cell, nothing; else if c is already in the list at position p, truncate the list to positions 0..p (loop removal); else, while the list has at least 2 cells and cheb(second-to-last, c) <= 1, remove the last cell (corner thinning); append c.

### Rule 7: pieces between keys

For k = 0..(keys - 2), i = keys[k], j = keys[k+1]: for f = 2, -2, 1, -1, 0 in that order, build the polygon of f (rule 4, over the whole key list of this call) and the curve of its pieces key_at[k]..key_at[k+1] (rule 5); the first curve that starts at c[i], ends at c[j] and is valid (rule 6 with i, j) is accepted: occ drops c[i+1..j-1] and gains the curve's cells, and the curve's cells after c[i] are appended. If none is accepted: at the top level (the keys of rule 3) and when j - i > N, the piece is split with the keys i, i+N, i+2N, ... (< j), j and rule 7 runs on that key list (not split further); otherwise c[i+1..j] are appended unchanged (reverted).

### What it guarantees

Every stored chain still meets W2 (simple: occ and loop removal), W7 (land, corner rule; lake bridges are fixed), W8 (region order at tiers 1 and 2 by rule 6), 21.3 and 21.4 (no new steep step; a tier-3 chain keeps its box). Invariant 7 (optimality) no longer holds as written: the reference replays the search and then this rule. Invariants 5 and 6 are unchanged (the tier and the trail pairs come from the search).

### Measurements (seeds 42, 13, 7 at 1024, `linux-gcc-release`; before = smoothing off)

| Item | Seed 42 | Seed 13 | Seed 7 |
| --- | --- | --- | --- |
| rows (all kinds) / rows whose stored cells differ from smoothing off | 204 / 190 | 160 / 142 | 134 / 117 |
| chains changed by their own smoothing (the rest move because shared ground moved) | 146 | 113 | 98 |
| pieces: smoothed with offset / half / none / reverted | 422 / 0 / 1 / 138 | 298 / 1 / 0 / 100 | 371 / 1 / 2 / 136 |
| road detour p50 / p90 per mille, off -> on | 1335/1837 -> 1280/1832 | 1100/1548 -> 1127/1469 | 1544/1726 -> 1299/1587 |
| road cells shared, per mille, off -> on | 518 -> 506 | 298 -> 290 | 438 -> 419 |
| cells on water outside the L-N5 lake bridges | 0 (`report`, which runs W1 to W8, passes) | 0 | 0 |
| processor time of `generate`, off -> on | 27.10 -> 27.17 s | 27.41 -> 27.41 s | 26.94 -> 26.96 s |

The stage's whole time is about 0.7 s a 1024 world (seed 42: `--until history` 26.41 s against 27.17 s); smoothing adds under 0.1 s. Most reverted pieces are short pieces near towns and fords (a failing piece longer than N is split first); the first failing rule of a full-offset attempt, seed 42: grade 55, new river cell 36, region or box 26, beach 24, shared 19, occupied 2, region order 1.

**Switch off.** Seeds 0 to 9 at 1024, the build before this change (7c37650c, its shipped data) against this build with `smooth_cells = 0`: every `road` row identical (136 to 216 rows a world) and every `hash --detail` line but `file` and `table meta` identical. `--threads 1` against the default (seed 42 at 512, smoothing on): identical files. Lint: 0 findings.

**Pictures** (`docs/reviews/images/p6-03/smooth-off-s42-{flat,hill,coast}.png` before, `smooth-s42-{flat,hill,coast}.png` after; territory with markers, 128 cells at 4x). The ruler runs and hard 45-degree kinks are gone from the long roads of all three crops: the flat crop's north-south road and its trails bend gently, the hill crop's long diagonal winds in soft bends of a few hundred metres, the coast road curves with the shore and still keeps inland of the beach. Still visible: (1) a kink where a road meets a fixed cell (a junction with an earlier road, a ford, a pass) since the curve's tangent is not carried across fixed cells; (2) short straight stretches where a piece reverted (often beside a river it may not cross elsewhere) or where the road runs along a region border it may not leave at tiers 1 and 2; (3) a single-cell stair step now and then where the rasteriser's thinning leaves an orthogonal step between diagonals; (4) roads that share an earlier road keep that road's cells exactly, so a shared trunk is as smooth as its first road and no smoother. Parameter rounds: 16/150 (too small an offset, still ruled), 24/250 and 32/200 with uniform offsets (straight pulls showed, offsets too often near zero), then offsets of half to all of A with a keyed side, and the opposite side tried second (chosen: 24/250).

### For the spec writer, the test writer and the auditor

- Spec 21 invariant 7 (optimality) must read "the chain of 5 under its tier's rule, then smoothed by L-N6"; the Python reference's replay must add rules 1 to 7. The existing `worldgen-tests-routes`, `-routes-golden`, `-routes-property-a` and `-b` fail on worlds generated with the shipped tuning for exactly this reason (the replay of the unsmoothed search differs from the stored row; fixture roots have smoothing off and their cases pass). Not edited (no golden or reference edits).
- Spec 12 says stream 162 has one draw; L-N6 adds `draw(K_w, 1, X, Y, k)` for k = 0, 1 on the same key (no new stream; w0 = 1 separates it from the lattice).
- Spec 11 gains four fields; the fixture roots carry them with `smooth_cells = 0`.
- Auditor: the Hermite sums are checked products (the largest term is about 2^47 at n = 1024); every division is `floor_div`; `pick` turns draws into indices; the per-cell scratch is reset from touched lists, and the result depends on nothing but the chain, the grid, the rule, the shared mask and the key.

## Look round two (world critic F1 to F7)

Generator engineer, 2026-12-12, from `p6-03-road-network-world-critic.md`. Generator stays 0.45.0, schema 22; no history byte changes (only table `road`, `meta`'s content hash and the drawing). Code: `routes_smooth.cpp` (rules below), `routes.cpp` (near field, `LandRule::trail`), `routes_draw.cpp` and the colours in `inspect/markers.hpp`.

### Why the runs were not smoothed (diagnosis)

- **Seed 13's ruler road and the straight trails were smoothed, but too little to see:** the road's offsets were 3 to 6 cells on a side-point spacing of 24 with a side drawn independently per point, so runs of same-side points gave a 6-cell bow over 100 cells (the road moved from x 864 to 858 and back over 124 cells). Trails got the same small bow on 30 to 50 cells.
- **Seed 7's 45-degree diagonal:** every river cell and its two chain neighbours were fixed; that road crosses a stream every 10 to 25 cells, so it was cut into short spans between collinear fords and each span came out straight.
- **Kinks at passes and junctions:** works cells (a cut's 13 by 13 square, a pass path) were fixed with the search's stair steps, and every curve started and ended with its chord as tangent, so a piece entered a fixed cell at an angle.
- **Jitter on hill roads (seed 7 orange):** pieces whose curves failed the grade rule were kept as traced (8-connected search steps).
- **F2 parallels:** not a smoothing effect in the main. In seed 148 (480,640) road 14 (path regions 33, 36) runs 1 to 7 cells beside roads 6 and 12 (paths 33, 42, 43): the region order of tiers 1 and 2 (W8) forbids it the other road's cells in region 42. Smoothing added some side-by-side runs where a new cell came next to an earlier road; the rule below stops that. No road in the eight critic worlds comes back within 3 cells of itself after 15 or more cells; seed 7's "loop" is road 4's detour round the head of a river (two bridges at `bridge_cost` 12000 avoided), shared by roads 5 and 8.

### Tuning (`derive.routes`, appended after `smooth_offset_permille`, in this order)

| Field | Type | Shipped | Test roots `geo`, `geo-small`, `routes` | Meaning |
| --- | --- | --- | --- | --- |
| `smooth_offset_permille` | (existing) | **350** (was 250) | 250 | A |
| `smooth_trail_permille` | int(0, 1000) | 800 | 800 | a trail's amax in per mille of a road's |
| `smooth_cost_permille` | int(0, 1000) | 200 | 200 | X, the most a smoothed piece may cost above its traced cells |
| `near_cells` | int(0, 16) | 2 | **0** | R, how far a road's new cells keep from earlier road cells; 0 = off |

`RoutesTuning{}` equals the shipped file. The test roots keep `smooth_cells = 0`, so their rows are unchanged; with `smooth_cells = 0` (any other value of the new fields) every chain is stored as the search found it, exactly as before (the search is untouched; rule 8 runs only inside smoothing). No new data check; no new meta key.

### The near field (roads only)

near(v), per cell, starts at 255. When a road or pass-road row (kinds 1 and 2) is marked as shared ground (rows in the order of 9, after its own smoothing) and R > 0: for every cell c of the row and every cell v with cheb(v, c) <= R, near(v) = min(near(v), cheb(v, c)). The search does not read it. A road's smoothing reads it through `SharedCells::near`; a trail's has none. (A search discount near roads was tried and dropped: it lowered the shared share by 60 to 110 per mille and did not reduce parallels.)

### Rule 1 (replaces L-N6 rule 1): fixed positions

Position i is fixed when i = 0 or i = m - 1; or water(c[i]) >= 2 (a lake-bridge cell; a land chain never holds an ocean cell), and then also i - 1 and i + 1; or shared(c[i]). River cells and works cells are no longer fixed.

### Rule 6 (amends L-N6 rule 6): validity of a piece q[0..L] for positions i..j

As before, with these changes, in this order of evaluation (only the result matters):
- the refusal of a new cell (p < L, orig(q[p]) = -1) is now: water(q[p]) >= 2, or beach, or shared, or (the row is a road, R > 0 and near(q[p]) <= R). A new river cell (water 1) is allowed here;
- after the steps: wet = the number of p in 1..L with water(q[p]) = 1, wet_b = those of them with river class >= `BRIDGE_CLASS` (3); twet, twet_b the same over the traced cells c[i+1..j]; refuse when wet > twet or wet_b > twet_b;
- cost = the sum over p = 1..L of w(q[p-1], q[p]) (rule 3's w); refuse unless cost * 1000 <= (W[j] - W[i]) * (1000 + X), compared exactly (128 bits), W the prefix sums of rule 3 of the span being smoothed (every piece of rules 3 and 7 lies inside one span).
Rule 3's pull test uses this rule 6, then its own `smooth_pull_permille` test, unchanged.

### Rule 4 (replaces L-N6 rule 4): control polygon for mode in {2, -2, 0, CLAMP}

amax0 = N * 256 * A div 1000; for a trail amax0 = amax0 * `smooth_trail_permille` div 1000. Per polygon: count = 0, negative = false. For each consecutive key pair (K, K') (cells (px, py), (qx, qy), dx = qx - px, dy = qy - py): append the key point (256 px, 256 py); oct = octile5(dx, dy); parts = max(1, (oct + (5 N) div 2) div (5 N)); if parts = 1 and 2 oct >= 5 N then parts = 2; seg = min(oct div parts, 5 N); amax = amax0 * seg div (5 N); lo = amax div 2; len = max(1, isqrt(dx^2 + dy^2)); from = c[K]; last = idx(c[K]) and end = idx(c[K']) (tiers 1 and 2 only). For r = 1..parts-1:
- bx = 256 px + floor_div(r * 256 dx, parts), by likewise; (X, Y) = (floor_div(bx + 128, 256), floor_div(by + 128, 256));
- mag = lo + pick(draw(K_w, 1, X, Y, 0), amax - lo + 1); d1 = draw(K_w, 1, X, Y, 1); if count = 0 then negative = (pick(d1, 2) = 1), else if pick(d1, 4) != 0 then negative = not negative (the side turns at three side points in four); count = count + 1; o = -mag if negative else mag. (The draws are made in every mode, so the side sequence is the same in all modes.)
- place(off) = (clamp(bx + floor_div(-dy * off, len), 0, 256 (n-1)), clamp(by + floor_div(dx * off, len), 0, 256 (n-1)));
- mode 2, -2 or 0: the point place(floor_div(o * mode, 2));
- CLAMP: for off in o, -o, floor_div(o, 2), floor_div(-o, 2), 0 in order: pt = place(off), cell = (floor_div(pt.x + 128, 256), floor_div(pt.y + 128, 256)); off = 0 is accepted outright; another off is accepted when every cell x of line(from, cell) after its first cell (just cell when from = cell) has cell_ok(x), has orig(x) >= 0 or (water(x) = 0, not beach, not shared), and at tiers 1 and 2 idx(x) >= cur and idx(x) <= end, where cur starts at last and becomes idx(x) after each cell; on acceptance with off != 0, last = cur; on any acceptance from = cell; the point is pt.
After the last pair append the last key point; key_at[k] = the polygon index of key k. (Stream 162, key words w0 = 1 with k = 0 and 1, unchanged; no new stream.)

### Rule 5 (amends L-N6 rule 5): end tangents

The curve takes two optional points B (before) and A (after). For piece j: pv = V[j-1] if j > 0, else B if given, else none; nx = V[j+2] if j + 1 is not the polygon's last index, else A if given, else none. m0 = V[j+1] - V[j] when pv is none, else floor_div((V[j+1] - pv) * chord(j), dp + chord(j)) with dp = max(1, octile5(V[j] - pv)); m1 = V[j+1] - V[j] when nx is none, else floor_div((nx - V[j]) * chord(j), chord(j) + dn) with dn = max(1, octile5(nx - V[j+1])), per coordinate. (With B and A absent this is L-N6's rule 5.) Steps, rasterisation and push as before.

### Rule 7 (replaces L-N6 rule 7): pieces, levels 0 to 2

chunks(keys, level): T = max(1, N div 2), F = max(2, N div 4). At entry: B = the point of the built chain's cell at index |result| - 1 - T if |result| > T + 1, else index 0, given only when |result| >= 2; A = the point of c[min(m - 1, keys.back() + T)], given only when keys.back() < m - 1. Polygons are built when first needed, per mode, over this call's whole key list. For k = 0..|keys| - 2, i = keys[k], j = keys[k+1], outer = (k = 0 or k = |keys| - 2), the first of these that accepts or splits ends the piece:
1. level < 2: for the tangent modes joined (B and A as above) then chord (neither; only when outer), and in each for mode 2, -2, CLAMP: the curve of polygon pieces key_at[k]..key_at[k+1]; accepted when it starts at c[i], ends at c[j] and is valid (rule 6 with i, j). Acceptance as before (occ drops c[i+1..j-1] and gains the curve; the curve after c[i] is appended).
2. level = 0 and j - i > N: split with the keys i, i + N, i + 2N, ... (< j), j and run chunks(sub, 1).
3. j - i <= N: mode 0, joined then chord (both tried whatever outer is); accepted as in 1.
4. level < 2 and j - i > F: split with the keys i, i + F, i + 2F, ... (< j), j and run chunks(sub, 2).
5. revert: append c[i+1..j].
Rule 2 calls chunks(keys of rule 3, 0) for each span.

### Rule 8 (new): loops

After rule 2 has built the whole chain (only when smoothing runs: N > 0 and m >= 3): out = empty. For each cell v of the chain in order: best = the smallest q among the positions in out of v's eight neighbours with q + 4 <= |out| and loop_step_ok(out[q], v); when there is one, out keeps positions 0..best only; then v is appended. loop_step_ok(u, v): water(u) = 0 and water(v) = 0; the corner rule (not both (ux + dx, uy) and (ux, uy + dy) water); at tiers 1 and 2 idx(v) is idx(u) or idx(u) + 1; and special(v) or g_raw(u, v) <= `grade_max_permille`. out is the stored chain.

### Drawing (`draw_routes`, 17.4 as changed)

Colours: road core (250, 236, 196), road case (58, 34, 16), bridge case (24, 20, 18), trail (140, 88, 38), sea (238, 242, 246) unchanged, old road (178, 164, 142) with case (92, 84, 74). A cased line of a cell list: a mask of the listed cells; for each listed cell (list order) and each of its 8 neighbours (order E, SE, S, SW, W, NW, N, NE) inside the image and not listed: on a dry neighbour the case colour; on a water neighbour of a listed water cell the bridge case; nothing on a water neighbour of a dry cell; then the core on every listed cell. Passes: (1) old roads of the year (rows in `old_roads` order): the cells at chain positions p with p mod 6 < 4 on land and every cell on water, one cased line (case and bridge case both the old-road case); (2) sea routes in force: dashes as before, and at each end cell e, e + (0, k) for k = 1..`SITE_GLYPH_OFFSET` - 1 (rows below n only) in the sea colour, reaching the harbour glyph; (3) trails as before in the new colour; (4, 5) roads and pass roads in force, each cell once, one cased line (road case, bridge case). Signature and order of calls unchanged, so the CLI and the viewer agree; the extension needs no rebuild beyond its usual one (no signature change). Tests that compare drawn pixels with the old colours or with an uncased old road need the new values.

### Measurements (seeds at 1024, `linux-gcc-release`; before = the critic's worlds at 58f9ce5f, after = this change)

| Seed | detour p50 / p90, before -> after | shared per mille | parallel-run cells | pieces (accepted with offset / clamped / straight / reverted) after |
| --- | --- | --- | --- | --- |
| 13 | 1127/1469 -> 1143/1492 | 290 -> 282 | 10 -> 66 | 238 / 8 / 240 / 165 |
| 7 | 1299/1587 -> 1450/1698 | 419 -> 428 | 120 -> 161 | 215 / 4 / 254 / 373 |
| 148 | 1122/4393 -> 1189/4403 | 499 -> 494 | 156 -> 119 | 220 / 4 / 225 / 186 |
| 57 | 1236/1845 -> 1288/1875 | 367 -> 366 | 249 -> 252 | 346 / 5 / 342 / 216 |
| 63 | 1170/1901 -> 1188/1921 | 453 -> 463 | 233 -> 219 | 371 / 3 / 399 / 436 |
| 42 | 1280/1832 -> 1312/1830 | 506 -> 502 | 229 -> 243 | 315 / 8 / 304 / 269 |

Parallel-run cells (my measure of F2): over roads and pass roads in row order, the cells not on an earlier road whose Chebyshev distance to the nearest earlier road cell is 3 to 10, counted in runs of at least 10 consecutive such cells. Piece counts now include level-1 and level-2 pieces (L-N6 counted fewer, larger pieces; before: 138 / 100 / 136 reverted on seeds 42 / 13 / 7). Cells on water outside the L-N5 bridges: 0 in every world (`report` runs W1 to W8 and exits 0; lake cells only on seed 57's two bridges, 22 cells); `road_beach_permille` 0 or 1 as before; loops cut by rule 8: 1 to 27 a world. Stage time, seed 42: `generate` 27.14 s against `--until history` 26.53 s of processor time, so the whole stage takes about 0.6 s. Seed 42 at 512: `--threads 1`, the default and a `linux-clang-release` build give the same file. Lint: 0 findings.

Detour: seed 7's median is 1.45, above the 1.40 aim (the search alone gives 1.54 there; L-N6 had 1.30 by pulling straight between fixed fords, which is what made the ruler diagonals). Raising `smooth_pull_permille` to 100 or lowering A to 300 does not bring it down; the other five worlds are 1.14 to 1.31.

### Pictures (`docs/reviews/images/p6-03/r2-*.png`, same windows as the critic's, plus `r2-s63-harbour.png`)

- `r2-s13-ruler`: the long road now winds gently over its whole length; the jog at the border crossing is softened to a bend but still visible; the trails are curved dotted lines, no ruler left.
- `r2-s7-diagonal`: the 45-degree road is a winding road crossing the streams where it likes; the pass at the bottom still shows a stair of a few cells (the cut corridor's steep ground refuses every curve, so the traced cells stay).
- `r2-s148-parallel`: unchanged in substance: between the X and the square two roads still run 1 to 3 cells apart (road 14, regions 33 and 36, beside roads 6 and 12, regions 33, 42 and 43, which W8 forbids it to join); south of the square the trunk is single. Fixing this needs a spec decision (for example: a tier-1 or tier-2 road may step onto shared road cells of a region outside its path).
- `r2-s57-lake`: the lake bridge north of the lake town is a cased road with a black case over the water: reads as a bridge.
- `r2-s42-oldroad`, `r2-s63-sea`: old roads are broken grey-brown cased lines, distinct from the dotted brown trails and the thin black borders; some old roads still show straight 45-degree legs with corners (reverted or straight pieces).
- `r2-s7-orange`: the roads read on orange (cream core, near-black case); the hill road on the left keeps cell-scale notches where the grade rule refuses every curve.
- `r2-s63-harbour`: the sea route now runs from the anchor glyph.

## Audit advisories A1 to A5

From `docs/reviews/p6-03-road-network-audit.md`; A4 (lint scope) is the auditor's and A6 (spec text) the spec writer's. No world byte changes: seeds 0 to 9 at 1024 and seed 3 at 2048 hash the same before and after.

- **A1 (overflow at the tuning extremes).** The smoothing's pull test `cost * 1000 <= (W_j - W_i) * (1000 + smooth_pull_permille)` is now compared exactly in 128 bits (`U128`, `mul_u64_wide`), so it cannot overflow at any tuning value; both sides are non-negative (a negative one is a FatalError `routes: smoothing with a negative path cost`, which cannot happen). Every path and piece sum (the search's offers, the lake-bridge sums, the smoothing's `W` and line costs) goes through `path_add` (`routes_internal.hpp`, defined in `routes_trace.cpp`), which raises spec 11's `routes: path cost overflow` instead of the generic `checked_add` message. Spec 11's range of w must be restated by the spec writer with the tier-4 factor applied twice (w < about 2.1 x 10^14 at the bounds) and the lake-bridge weight.
- **A2 (plain products in the curve).** The bound is written beside them in `routes_smooth.cpp` (`N_MAX`, `S_MAX`) and asserted: smoothing refuses a map wider than 8192 cells (`routes: smoothing on a map wider than 8192 cells`; the CLI's largest is 2048) and a piece of more than 2^15 steps (`routes: smoothing piece of more than 2^15 steps`, unreachable for n <= 8192). With S <= 2^15 every Hermite weight is below 2^47; products with control coordinates stay in `checked_mul`.
- **A3 (unbounded smoothing work).** New data check on `derive.routes`, for the test writer exactly: check name `routes_smoothing`; it fails when `smooth_cells > 0` and `smooth_pull_cells > 16 * smooth_cells`, with the message `smooth_pull_cells <P> is above 16 times smooth_cells <N>` (in the loader's check form, like `routes_costs`). `smooth_cells = 0` (off) accepts any `smooth_pull_cells`. Shipped (24, 256) and the fixture roots (0, 256) pass. It bounds the work to at most 16 straight lines of at most `smooth_pull_cells` cells per advance of `smooth_cells` positions, about 16,384 cell checks per `smooth_cells` positions at the bounds (P 1024, N 64).
- **A5 (null dereference).** `routes.cpp` now fails through the stage's error path: a tier-3 box over a path region with no `region` row gives `routes: a road path names region <r>, which has no row`; a trail end whose settlement region is below 1 or above the largest region id gives `routes: a trail end names region <r>, which does not exist`.

## Realm land (L-N7) and long bridges (L-N8)

Generator engineer, 2026-12-12, from Paul's answers to Q-P6-03-4 and Q-P6-03-6 (lead rulings L-N7 and L-N8). Generator stays 0.45.0, schema 22; no history byte changes (only table `road` and `meta`). Code: `routes.cpp` (realm land, bridge setup), `routes_trace.cpp` (`realm_regions`, the move rule and the bridge move), `routes_smooth.cpp` (the same region rule), `route_checks.cpp` (W7, W8), `route_index.cpp`, `routes_report.cpp`, `kinds_roads.cpp`; the pipeline keeps the rows of `region_control` for the stage (`StageContext::region_controls`).

### Rule L-N7: realm land (for the test writer's reference)

1. **Realm land** of a road or pass road row (kinds 1, 2): with Y = the 142's year (`built_year`) and c = its `builder`: the civilizations C = {c} and every civilization at the other end of a `relation` row of kind `alliance` with c at either end, `since` <= Y and (`until` NULL or Y < `until`). Vassal rows do not count (the timeline's `allies_of` does not count them either). The realm land is the set of regions r with a `region_control` row (r, from, to, civ) with civ in C, `from_year` <= Y and (`to_year` NULL or Y < `to_year`). Empty when c < 1. Library: `derive::realm_regions(control, relations, builder, year)`, ascending ids.
2. **Allowed regions**, tiers 1 to 3: a land cell whose region is in P or in the realm land (tier 3 also inside its box, which stays the bounds of P's regions grown by `tier3_margin`). Tier 3 no longer admits a region outside both. Tier 4: any land cell; a step onto a cell whose region is in neither costs `steep_factor` times (the old "not in P" now reads "in neither").
3. **Order**, tiers 1 and 2: a step u -> v (or a bridge from takeoff cell u to landing cell v) is in order when region(u) or region(v) is realm land, or both are in P with idx(v) in {idx(u), idx(u) + 1}. Since every allowed cell outside the realm land is in P, this is the old rule exactly when the realm land is empty.
4. **Trails** keep 8.2 (no realm land): a trail has no builder, its regions are its two towns', and the parallels it could make are short (`trail_max_cells`).
5. **Smoothing** reads the same rules: rule 6's step test, rule 8's `loop_step_ok` and rule 4c's `side_ok`, where a cell of realm land is free of the order and does not move `cur`, and a cell outside it must have idx >= cur and, when the next key's idx is defined, idx <= that idx.
6. **W8** (trace 1 or 2): the first cell's region is P_0 and the last's P_m; every land cell's (water 0 or 1) region is in P or the realm land, computed from the world's `region_control` and `relation` rows with the row's `builder` and `built_year`; between consecutive land cells (the water cells of a bridge are skipped, so a bridge's takeoff and landing are consecutive) whose regions are both not realm land, the position in P rises by 0 or 1. Trails: as before (realm land empty).

### Rule L-N8: long bridges

1. **Tuning.** `lake_bridge_cells` is renamed `bridge_cells` (range 0 to 160, shipped 156 = 2.5 km at 16 m; 0 = off); the test roots keep 8 under the new name. Meta key `routes.bridge_cells` replaces `routes.lake_bridge_cells`; the reader accepts 0 to 160 (`BRIDGE_CELLS_MAX`).
2. **When.** As L-N5: only a road whose two town cells lie on different land bodies; never a trail.
3. **The move.** As L-N5 rule 2 with these changes: a run cell is any water cell of `water` 2 or 3 (lake or sea, mixed); a run cell has no region rule at any tier (tier 3: inside the box); the landing cell v must be on another land body than the takeoff cell u (body(v) != body(u); an islet between the two ends may serve as a stepping stone); the order at tiers 1 and 2 is tested from u to v (3 above), the grade and the weight from the last water cell to v as before. Weights as L-N5 3; tier 4 multiplies a water cell by `steep_factor` when its region is in neither P nor the realm land (an ocean cell has region 0, so always at tier 4).
4. **Bound.** A scan reads at most B + 1 cells in each of 8 directions and stops at the first land cell, so only shore cells facing water scan further; bridges are searched only for the rows whose ends lie on different bodies. Chain read-back and the repeated-cell failure as L-N5 4.
5. **Reader (W7).** A maximal run of consecutive water cells (water >= 2) of a kind 1 or 2 row is a bridge when it has a chain cell before and after it, both land, at most B_r cells (meta), and every step from the cell before to the cell after has the same (dx, dy); the corner rule is skipped on its steps. The reader does not test the land bodies. `RoadIndex::crossing` and report v4's `bridges` count sea bridge cells as bridges; the drawing needs no change.

### Measurements (`linux-gcc-release`; before = HEAD 9a6d091f's binary with its data root, after = this change; `~/.cache/the-unmapped/out/p6-03/eng-r8/`)

| Item | Before | After |
| --- | --- | --- |
| seeds 0 to 39 at 1024: roads by tier 0/1/2/3 | 0/536/63/2 | 0/546/53/2 |
| rows changed (6,612 rows; by kind 1/2/3/4) | | 753 (197 / 0 / 556 / 0; trails follow the moved shared cells) |
| detour p50 / p90 (per mille, pooled over the roads) | 1200 / 2140 | 1190 / 2104 |
| road cells shared (per mille, pooled) | 324 | 316 |
| parallel-run cells (Look round two's measure, summed) | 4,736 | 4,768 |
| untraced (tier 0) roads, seeds 0 to 39 | 0 | 0 |
| processor time, median of seeds 0 to 39 | 26.93 s | 27.04 s |
| `report` exit 0 | 40 of 40 | 40 of 40 (and 57, 103, 148, 3 at 2048) |

- **Seed 3 at 2048, roads 54 and 63** (towns 322, 325 on the island): tier 0 before; now traced (trace 1) over one straight run of 19 lake cells, N-S at x = 1473 from y = 957 (the cheapest crossing by cost; the 13-cell run named earlier is not the cheapest once the land on both sides is counted). Untraced roads at 2048: 2 -> 0. Processor time 114.5 s -> 113.0 s.
- **Seed 57:** roads 7 and 12 keep their 3-cell bridge; 20 and 23 now cross 11 and 12 lake cells further south (the realm land opens a shorter land approach); detour p50 1288 -> 1174.
- **Seed 103, road 15:** the same-body inlet bridge of L-N5 is gone (a bridge must land on another body); the island is now reached by one 36-cell lake bridge at (805,745) instead of 7 cells and a long land detour; detour p50 1675 -> 1539.
- **Seed 148:** in the critic's window roads 6 and 12 (builder 7) now run through region 36, held by civ 10, allied with 7 since 5129, and road 14 (also builder 7) shares their trunk: the side-by-side pair is gone (window parallel cells 119 -> 102 for the world). Road 14 itself barely moves (151 -> 152 cells): region 42, which it could not enter, is held by no one in 5817, so it stays barred. Road 7 (builder 3, year 5209): 475 -> 70 cells, detour 16.6 -> 2.46: region 11 is held by civ 4, allied with 3, so the road crosses the closed border 5-11 directly (tier 2, a steep step) instead of looping west along the recorded chain 5-7-12-13-11. World detour p90 4403 -> 2651.
- `--threads 1` gives the same file on seeds 148 and 57. Stage time, seed 148: 26.81 s full against 26.05 s `--until history`. Lint: 0 findings.
- Pictures: `docs/reviews/images/p6-03/r3-s148-parallel.png` (same window as r2: one trunk through the allied green region where two roads ran side by side) and `r3-s3-bridge.png` (cells (1416,880) to (1543,1007): the island's road as one straight bridge south to the mainland; drawn as an old road, both rows having ended).
- For the test writer: the hand grids' tier-3 cases through a region outside P change (tier 3 now keeps to P and the realm land), the data roots' field is `bridge_cells`, and the meta key is `routes.bridge_cells`.

## Look round three: joining roads

Generator engineer, 2026-12-12, from Paul's look at three crops ("two roads that run side by side a few cells apart look strange, they should be merged into one road"). Generator stays 0.45.0, schema 22; no history byte changes (only table `road`, `meta`'s content hash and the drawing). Code: `routes_trace.cpp` (`step_cost`, the soundness of tiers 2 to 4, the loader), `routes_smooth.cpp` (`weight`, the modes of rule 7), `kinds_roads.cpp`, `routes.hpp`, `game/data/derive/routes.toml`. Scratch: `~/.cache/the-unmapped/out/p6-03/eng-r9/`.

### Cause found

A debug dump of every road's chain before and after smoothing showed that the side-by-side runs are already in the **traced** chains; smoothing (and `near_cells`) is not what holds them apart. Two mechanisms:

1. **Tier 2 refuses a tier-1 road's cells.** Tier 1 reads only the grade (L-N1), so a tier-1 road may run over cells of `walk_area` 0; a later road found only at tier 2 counts every such cell as unsound (`steep_factor` 8 times) and traces its own line beside it. Seed 27 (road 7, tier 2, 3 to 4 cells beside road 6 for 57 cells: 44 of road 6's cells there have `walk_area` 0) and seed 37 (road 12, tier 2, beside road 10, which crosses 359 cells of `walk_area` 0).
2. **The wander field beats the shared discount.** Smoothing moves an earlier road up to 8 cells off the search's cheap line; the wander term (up to 900 per mille on F) can make the earlier road's smoothed cells, even at `shared_permille` 650, dearer than the cheap line beside them, which the later road then follows.
3. **Not fixed: region order and steep hillsides.** Seed 23 (road 22 beside road 1): road 1 runs through region 29, which road 22 (path 39, 33, 21, builder 7, year 4301) may not enter (W8, L-N7); in region 33 the two run along a steep hillside 5 rows apart (about 125 elevation units a row, `walk_area` 0) and a trace forced through road 1's cell (475, 625) costs 1.7% more than the direct one even with rule J1 (1,946,286 against 1,914,417). Lowering `shared_permille` to 550 did not join them either and raised the detour median to 1240.

### The rule as built (for the test writer's reference)

- **J1 (step weight, every land trace and the smoothing's weight).** In `step_cost(grid, u, v, shared, steep, t)`: wander' = floor(wander(v) * `shared_wander_permille` / 1000) when `shared` is true, else wander(v); F = 1000 + (beach(v) ? `shore_permille` : 0) + wander'. Everything else as before (the shared factor `shared_permille` and the steep factor are applied after, in the same order). `shared` is the trace's own `SharedCells::at(v)`: road bits for roads and pass roads, road and trail bits for trails. Sea routes (`sea_step_cost`) are unchanged.
- **J2 (soundness, tiers 2 to 4, search and smoothing).** A step u -> v onto land is sound when special(v), or (walkable(v) and grade(u, v) <= `grade_max_permille`), where walkable(v) = `walk_area`(v) > 0, or (`shared_walk` = 1 and `shared.at(v)`). The bridge landing (L-N8) uses the same `enter`. Tier 1 is unchanged (it never read `walk_area`).
- **J3 (smoothing, rule 7 item 1).** The polygon modes tried, in order, are 2, -2, 1, -1, CLAMP (was 2, -2, CLAMP); mode 1 and -1 are the polygon of rule 4 with the points place(floor_div(o * mode, 2)), that is half the offset to either side. Everything else in rule 7 is unchanged (joined then chord for outer pieces, mode 0 in its own polygon, the splits, the revert). The side draws are the same in every mode, so no draw moves.
- Order: unchanged (rows in the order of 9; "earlier" means an earlier row in that order, ended or not, so a later road reuses an abandoned road's cells). No new stream, no new key; stream 162 as before.

### Tuning (`derive.routes`, after `near_cells`, both optional)

| Field | Type | Absent | Shipped | Meaning |
| --- | --- | --- | --- | --- |
| `shared_wander_permille` | int(0, 1000) | 1000 | 0 | J1: share of the wander term kept on a shared cell |
| `shared_walk` | int(0, 1) | 0 | 1 | J2: a cell of an earlier row is walkable at tiers 2 to 4 |

Both fields are `Field::optional`, absent giving the earlier rule, so the test roots `geo`, `geo-small` and `routes` load unchanged and trace exactly as before. `RoutesTuning{}` equals the shipped file (0 and 1). No new data check (the integer ranges suffice); no meta key. J3 has no field: with `smooth_cells = 0` smoothing does not run, so the rows of the test roots are unchanged.

### Measurements (seeds 0 to 39 at 1024, `linux-gcc-release`; before = `eng-r8/r1`, after = `eng-r9/s4`)

| Item | Before | After |
| --- | --- | --- |
| roads by tier 0/1/2/3 | 0/546/53/2 | 0/546/53/2 |
| untraced roads | 0 | 0 |
| detour p50 / p90 (per mille, pooled) | 1190 / 2104 | 1219 / 2106 |
| road cells shared (per mille, pooled) | 316 | 359 |
| parallel-run cells (look round two's measure, summed) | 4,768 | 3,258 |
| runs of at least 40 cells 3 to 8 cells from an earlier road (lead's `par.py`) | 3 (3 worlds) | 1 (seed 23, road 22, 41 cells) |
| the same, runs of at least 20 / at least 10 cells | 19 / 142 | 12 / 88 |
| rows changed (by kind 1/2/3/4) | | 3,672 of 6,612 (448 / 1 / 3,223 / 0) |
| `report` exit 0 | 40 of 40 | 40 of 40 (and 57, 103, 148, and 3 at 2048) |
| processor time, median | 27.04 s | 27.10 s |

Every `hash --detail` line other than `file`, `table road` and `table meta` is identical to `eng-r8/r1` in all 44 worlds (no history byte moved). `--threads 1` gives the same file on seeds 27 and 148. Lint: 0 findings. Seed 3 at 2048: tiers unchanged, the 19-cell bridge unchanged, parallel cells 663 -> 464. Seed 148: one trunk as before (parallel cells 102 -> 70), but the detour p90 rose 2651 -> 3413: roads 3, 5 and 11 now follow earlier roads further (road 5: 364 -> 449 cells, detour 4.40 -> 5.52).

### Pictures (`docs/reviews/images/p6-03/r4-*.png`, before | after, 128 by 128 cells at 4x)

- `r4-s27-coast` (198, 329): the three abreast lines are one road. It is still a ruler-straight 45-degree leg with a sharp corner into a straight north-south leg (goal 2 not met; see below).
- `r4-s23-box` (423, 566): unchanged in substance: the two old roads still form the thin box (cause 3 above); a trail at the lower right moved.
- `r4-s37-tangle` (538, 283): the old-road doubling north of the diamond town is shorter but a knot of old roads remains at the orange region's north-west corner; the mountain road's stair steps are unchanged.
- `r4-s148-parallel` (480, 640): still one trunk; nearly identical.

### What is not fixed

- **Coast pieces stay straight (seed 27).** Road 6 (tier 1) follows a steep coastal hillside along the contour; smoothing's debug trace shows the 45-degree piece (positions 239 to 263) refused by the grade limit at every offset, full and half, and the north-south piece (287 to 311) refused by the cost cap at every offset. J3 bent one more piece there (215 to 239, at half offset, where the full bend crossed one river cell more). `smooth_cost_permille` 400 gave only small wiggles on the north-south leg and left the diagonal and the corner; not taken. Neither the shore rule nor `near_cells` is involved.
- **Mountain stair steps (seed 37, road 10).** 49 of its 6-cell level-2 pieces revert because every straight or bent piece fails the grade limit; the steps are switchback legs of 4 to 6 cells, with only 2 true right angles in the chain, so cutting corners (tried: it dropped 3% of right angles over seeds 0 to 39) does not change the picture. Left as it is without loosening the grade.
- **Seed 23's box** (cause 3) needs a spec decision on region order (a road may step onto an earlier road's cells outside its path and realm land), and W8 would change with it.
- `near_cells` stays 2: it never caused a parallel in the cases examined.

## Look round four: joining outside the allowed ground (L-N9)

Generator engineer, 2026-12-12, from lead ruling L-N9 (Paul on seed 23's box: the two roads "should be merged into one road"). Generator stays 0.45.0, schema 22; no history byte changes (only table `road` and `meta`: its content hash and the new key `routes.shared_ground`). Code: `routes.hpp` (`LandRule::ground`, `on_ground`, `in_order`, `RoutesTuning::shared_ground`, `META_SHARED_GROUND`, `RoadCheckLayers::shared_ground`), `routes.cpp` (sets the rule, writes the meta key), `routes_trace.cpp` (`cell_ok`, the loader), `routes_smooth.cpp` (`cell_ok`, `side_ok`), `route_checks.cpp` (W8), `route_index.cpp` (reads the meta key), `kinds_roads.cpp`, `game/data/derive/routes.toml`. Scratch: `~/.cache/the-unmapped/out/p6-03/eng-r10/` (`sweep.sh`, `foreign.py`, `parN.py`; worlds in `a1/`).

### The rule as built (for the test writer's reference)

1. **Earlier road cells.** When a road, pass road or trail row is traced, its *ground cells* are every cell (land and bridge water cells) of every row of kind 1 or 2 that comes before it in the row order of 9 (roads and sea routes by opening event id, then trails), ended or not, untraced rows contributing nothing. The cells are the earlier rows' final, smoothed cells, the ones stored. Since every road row precedes every trail, a trail's ground cells are all the road rows' cells; trails and sea routes never contribute ground cells. In the code this is the shared mask's bit `SHARED_ROAD`, set after each row in order (one thread, so independent of `--threads`).
2. **Allowed cells, tiers 1 to 3.** A land cell is allowed when it is in the box (tier 3 and trails, unchanged) and its region is in P or the realm land (L-N7; a trail: its two towns' regions), **or it is a ground cell**. A *foreign* cell is an allowed land cell whose region is in neither: it can only be a ground cell. Tier 4 is unchanged (any land, a cell outside P and the realm land at `steep_factor` times, ground cell or not).
3. **On and off steps.** No separate rule: every step u -> v needs v allowed, so a road leaves its regions only by stepping onto a ground cell, moves through foreign land only from ground cell to ground cell, and comes back onto P, the realm land or another ground cell. A bridge landing (L-N8) uses the same test.
4. **Order, tiers 1 and 2.** A step (or a bridge from takeoff to landing) with u or v foreign is free of the order; otherwise L-N7 3 as before (free when either is realm land, else idx rises by 0 or 1). A ground cell whose region is in P keeps the order like any other cell of P.
5. **Weights.** Unchanged: a ground cell is a shared cell, so `shared_permille` and J1 apply as before; the soundness of J2 as before.
6. **Smoothing.** A foreign cell of the traced chain is a ground cell, hence a shared cell, hence fixed by rule 1 (this was already so; nothing new). The smoothing's `cell_ok` admits a foreign cell only when it is a traced cell of this row; rule 4c's `side_ok` refuses any foreign cell (at tiers 1 to 3). So a smoothed piece never puts a new cell on foreign ground, and the order test of rule 6 and `loop_step_ok` uses 4 above.
7. **W8 as amended** (trace 1 or 2 roads, and trails): with meta `routes.shared_ground` = 1, the reader keeps, in id order, the set of all cells of the rows of kind 1 and 2 read so far. A land cell (water 0 or 1) whose region is in neither P nor the realm land (trails: neither of its two regions) is valid only when it is in that set; for two consecutive land cells (bridge water cells skipped) the order test applies only when both regions are in P and neither is realm land. The first and last cell rules are unchanged. With the key 0 or absent, W8 is the L-N7 rule exactly.
8. **Switch.** `shared_ground` in `derive.routes`, `Field::optional`, integer 0 to 1 (the range is its data check), absent = 0 (the rule before, so the test roots `geo`, `geo-small` and `routes` trace unchanged); shipped 1; `RoutesTuning{}` has 1. The stage writes meta `routes.shared_ground` (0 or 1) beside `routes.bridge_cells` (L-N2 pattern); the reader accepts 0 or 1 and treats absence as 0, any other text as `meta_value_invalid`.

### Measurements (`linux-gcc-release`; before = `eng-r9/s4`, after = `eng-r10/a1`; seeds 0 to 39 at 1024 unless stated)

| Item | Before | After |
| --- | --- | --- |
| roads by tier 0/1/2/3 | 0/546/53/2 | 0/548/51/2 |
| untraced roads | 0 | 0 |
| detour p50 / p90 (per mille, pooled) | 1219 / 2106 | 1218 / 2103 |
| road cells shared (per mille, pooled) | 359 | 416 |
| parallel-run cells (look round two's measure, summed) | 3,258 | 2,691 |
| `par.py` runs of at least 40 / 20 / 10 cells | 1 / 12 / 88 | 0 / 9 / 77 |
| rows with a land cell outside their allowed regions (44 worlds) | 7 of 8,028 (all trace 3) | 214 of 8,033 (126 trails) in 41 worlds |
| longest run of such cells | 105 (seed 3 at 2048, trace 3) | 534 (seed 3 at 2048, road 44, trace 1); 465 at 1024 (seed 13, road 12) |
| such cells at trace 1 or 2 not on an earlier road | 0 | 0 |
| rows changed (by kind 1/2/3/4) | | 944 of 6,618 (98 / 0 / 846 / 0) |
| `report` exit 0 | 44 of 44 | 44 of 44 (with 57, 103, 148, and 3 at 2048) |
| processor time, median | 27.10 s | 27.11 s |

Every `hash --detail` line other than `file`, `table road` and `table meta` is identical to `eng-r9/s4` in all 44 worlds. `--threads 1` gives the same file on seeds 23 and 148; `linux-clang-release` gives the same file as `linux-gcc-release` on seeds 23 and 27. Lint: 0 findings. `report` runs W7 and W8, so no water cell lies outside a bridge and every foreign cell is on an earlier road. Seed 3 at 2048: tiers 60/2/4 -> 62/2/2, parallel cells 464 -> 370, detour p90 1949 -> 2354 (roads now follow earlier roads through foreign land rather than tier 3 lines), the 19-cell bridge unchanged. Seed 57: unchanged. Seed 103: detour p50 1548 -> 1476. Seed 148: roads 5 and 11 and five trails changed, the window crop is the same picture, parallel cells 70 -> 70, detour p90 3413 -> 3464. Seed 27: road 21 and three trails changed; the coast window crop is pixel-identical to round three.

- **Seed 23, road 22:** 116 of its 119 cells in the window now lie on road 1 (before: a separate line 3 to 5 cells beside it); `par.py` no longer finds any run of 40 cells.

### Pictures (`docs/reviews/images/p6-03/`, before | after, 128 by 128 cells at 4x)

- `r5-s23-box` (423, 566): the thin box is gone; one line leaves the junction and runs south to the town. A short spur at the corner west of the junction remains where the trace turns.
- `r5-shared-ground` (seed 35, 380, 700): road 5 used to run its own line east of the old (grey, ended) road, forming a long loop; it now runs on the old road north across the orange region, which is not its ground, and the loop is gone.

### What is not fixed

- The coast pieces of seed 27 and the stair steps of seed 37 (look round three) are untouched.
- A later road may now ride a long way on another realm's old road (465 cells at 1024, 534 at 2048); that is the ruling's intent, but detour p90 on seed 3 at 2048 rose by a fifth.
- Tier 4 does not treat ground cells as allowed (the ruling names tiers 1 to 3); an open-tier road still pays `steep_factor` on a foreign ground cell.
- A later road cannot walk an earlier road's bridge as ordinary steps: bridge water cells are only crossed by the bridge move of L-N8 (a road between land bodies), which has no region rule anyway.
