# P6-06a Ferry crossings and mark sizes

Status: **r2, 2026-12-16** (r1 approved by the lead, with 4.1 added by the lead; r2 adds 15, drawing only, on the world critic's F1 to F4 and F6). A small follow-up to P6-03 (road network) and P6-05 (land marks) on Paul's decisions of 2026-12-15 (proposals "Paul's answers of 2026-12-15: the two new P6 items…"; design 12 "Islands beyond bridge range"). Baseline: P6-06, generator **0.49.0**, schema 26, world report v8, history report v23, 165 streams. This stage is generator **0.50.0**, schema **27** (no DDL change: a new code in `road.trace`, new meanings of `land_mark.strength` for two sources), world report **v9**, history report v23 unchanged, 165 streams, no new event kind, site kind or table. No history byte changes. Everything in P6-03 r2 and P6-05 r2 not named here stands.

Read: P6-03 r2 (2, 5, 6, 9, 10, 11, 13, 14, 15, 16, 17, 20, 21, 24, 32); P6-05 r2 (4, 5, 8, 9, 10, 13, 14.1, 16.1, 17, 19); `docs/reviews/p6-03-impl-notes.md` ("Untraced roads", "Lake strait bridges"); `docs/reviews/p6-05-land-marks-world-critic.md` F3, F4; `worldgen/src/derive/routes.cpp` (`road()`), `marks.cpp` (`derive_marks`).

## 1. Purpose

(a) A recorded road (event 142) whose two towns lie on different land bodies, where no tier of P6-03 6.3 finds a way even with bridges of at most `bridge_cells`, is today stored with `trace` 0 and no cells. This stage traces it as a **ferry road**: a land leg to a landing, a crossing over lake or sea, and a land leg from the far landing. History is not changed, and a road still never runs over water except on a bridge (P6-03 6.5) or on this crossing, which is a boat, not a road. The lead measured no tier-0 road in 120 default worlds at 1024 or in the 2048 sample, so in shipped worlds this rule writes **no row**; it exists for the rare world and for other tunings, and is tested on hand grids and a non-shipped data root. (b) A raid's land mark (M6) is sized by its dead, like a battlefield's, and a hidden refuge's (M9) by how long it stood, like a sanctum's (M10) (world critic F3). (c) Drawing only: the shown mark of a stack is the youngest (critic F4).

## 2. Ferry roads (amends P6-03 6.3, 6.5, 9.2, 10)

### 2.1 When

For a row of kind 1 or 2 with body(a) ≠ 0, body(b) ≠ 0 and body(a) ≠ body(b): the tiers 1 to 4 run as in P6-03 (with bridge moves when `bridge_cells` > 0). When every tier fails, or at once when `bridge_cells` = 0: if `ferry_permille` > 0 (2.6) the ferry of 2.2 to 2.4 is traced; otherwise, or when the ferry fails, the row stays `trace` 0 as today. A road whose ends share a land body never takes a ferry. Trails and sea routes are unchanged.

### 2.2 The ferry search (landings)

One Dijkstra of P6-03 5 (order (d, cell index), lexicographic (cost, predecessor) update, `max_settled`) from a to b over three disjoint cell sets: A = land cells of body(a), W = water cells (`water` ≥ 2, lake and sea alike), B = land cells of body(b). Moves (8-neighbour order, P1-00 2.3):

| From | To | Corner rule | Weight |
| --- | --- | --- | --- |
| A | A | land corner rule (P6-03 2) | `step_cost(u, v, false, false)` (P6-03 4.2: grade, wander, shore surcharge, rivers; no shared discount), × `steep_factor` when region(v) is in neither P nor the realm land (P6-03 6.3) |
| A | W | none | L × `ferry_permille` |
| W | W | **water corner rule**: refused when both corner cells have `water` ≤ 1 | L × `ferry_permille`, × `shared_permille` div 1000 when v has the bit `SHARED_FERRY` (2.4) |
| W | B | none | L × `ferry_permille` |
| B | B | land corner rule | as A to A |

L = 5 orthogonal, 7 diagonal. No other move exists (W to A and B to W are refused), so every path is A-cells, then one run of W-cells, then B-cells. The search fails when the heap empties or `max_settled` is reached; the row is then `trace` 0. **La** = the last A-cell of the path, **Lb** = the first B-cell; the **crossing** = the W-cells between them, in path order (at least one). No random draw: the wander term is stream 162's existing lattice (P6-03 4.1). The crossing has no length limit; `max_settled` bounds the search. With shipped values a water step costs 20,000 or 28,000, about two to four flat land steps, so a ferry runs to the narrows near the towns.

### 2.3 Legs and chain

Leg A is traced from a to La and leg B from Lb to b, each exactly as a road of P6-03 6.3 with the row's P, realm land, works cells and ground cells (the rows before this one; leg B does not see leg A), the end cells of its own two ends, no bridge moves (each leg lies on one body), the tiers 1 to 4 and the smoothing of 9.4 and 9.5. A leg whose two ends are one cell is that cell, with no search. If either leg fails at every tier the row is `trace` 0 with no cells. The stored chain is leg A (a … La), the crossing, leg B (Lb … b); it is 8-connected and simple (the three parts lie on disjoint cell sets). The crossing is not smoothed. The row's `trace` is **4** (ferry) whatever tiers its legs took; the legs' tiers are not stored.

### 2.4 Shared cells (amends P6-03 9.2)

After a ferry row is traced, its land cells (both legs) get the road bit and enter the near field like any road's, so they are ground for later roads (L-N9). Its crossing cells get only the new bit **`SHARED_FERRY` = 8**: they are not ground, not shared for bridges or trails, not in the near field; the ferry search alone reads the bit (2.2), so a later ferry between the same shores tends to take the same crossing. A later road reaching the island over land still cannot use the crossing.

### 2.5 Row values (amends P6-03 10)

As a road of kind 1 or 2 in every column but `trace` 4; `cells`, `points` the whole chain of 2.3. `trace` 4 is the only way to tell a ferry from a bridge: a bridge is part of a row of trace 1 to 3, straight and at most `bridge_cells` long; a crossing is the one water run of a trace-4 row, of any shape and length.

### 2.6 Tuning (amends P6-03 11)

One optional field, last in `derive.routes`: **`ferry_permille`**, optional int(1000, 100000), absent 0 (off; P6-03's rule). Shipped **4000**; `RoutesTuning{}` equals the shipped file. The test roots `geo`, `geo-small` and `worldgen/tests/data/routes` leave it absent, so their rows do not change. A new test root **`worldgen/tests/data/ferry`** differs from the shipped data only in `derive/routes.toml` (`bridge_cells` 0, `ferry_permille` 4000). Loader message as P6-03 11. No data check. Range: a water step weighs at most 7 × 100,000 (< 2^20).

### 2.7 Meta, schema, reader (amends P6-03 13, 14, 15)

- Meta key **`routes.ferry_permille`**: the run's value, 0 when the field is absent, always written by `routes`; read by W1; absent = 0; not canonical or outside 0 and 1000 to 100000 = `meta_value_invalid`.
- **Schema 27** (hard rule 7: `road.trace` is a code readers check). No DDL change; the empty world keeps its page count. `SCHEMA_VERSION`, `PRAGMA user_version` and `meta.schema_version` 27; readers refuse 26 (`world schema version 26, this build reads 27`). `schema.md`: `road.trace` 0 to 4, 4 ferry; the `land_mark.strength` units of 3.1; a changelog row.
- **W1**: `trace` 0 to 4; 4 only on kinds 1 and 2, and only when `routes.ferry_permille` > 0. Message unchanged.
- **W7** (kinds 1, 2): a row of trace 4 has exactly one maximal run of water cells, with a land chain cell before and after it; every step between two cells of the run keeps the water corner rule; the steps into and out of the run keep no corner rule; any length and shape. Rows of trace 1 to 3 as before (bridges); a row of trace 4 holds no bridge. Message unchanged.
- **W8**: as before, for trace 1 or 2 only (trace 4, like 3, is not checked; invariant 7 replays it).
- **`RoadIndex`**: `Crossing` gains `ferry = 3`; `crossing(cell)` gives `bridge` when any row of trace 1 to 3 bridges the cell, else `ferry` when the cell is on the crossing of a trace-4 row, else as before. `width_at(cell)` ignores crossing cells (0 when no other row has the cell). New: `struct FerryCrossing { std::int32_t landing_a, first_water, last_water, landing_b; }; std::optional<FerryCrossing> ferry(std::int64_t id) const;` (cells; empty for rows not of trace 4). `from_rows` needs the `water` layer for `ferry` (test seam gains an optional water span; without it `ferry` gives empty).

### 2.8 Report v9 `[routes]` (amends P6-03 16)

Header `# worldgen report v9`. In `[routes]`: `roads_by_trace = <t0>/<t1>/<t2>/<t3>/<t4>`; two new lines after `bridges`: `ferries = <rows of trace 4>` and `ferry_cells = <sum over trace-4 rows of their crossing cells>`. `road_cells`, `road_cells_shared_permille`, `road_beach_permille`, `fords`, `bridges` count land cells of trace-4 rows and never their crossing cells; `road_detour_*` and `points_bytes` count the whole chain. Every other line of v8 is unchanged.

### 2.9 Drawing and viewer (amends P6-03 17.3, 17.4, 18; P6-05 16.1)

- Pass 4, 5 (roads) and pass 1 (old roads, by the land rule p mod 6 < 4) draw a trace-4 row's land cells only. New pass 3a, after trails and before roads: the crossing of each trace-4 row in force as cased dashes of 15.2. Pass 1 draws the crossing of an old ferry road (a trace-4 row in `old_roads(year)`) by 15.3. (r2: the r1 rule of uncased `ROUTE_FERRY` dashes at p mod 4 < 2 and of no old crossing is withdrawn; `ROUTE_FERRY` is removed.)
- Viewer, above `VECTOR_ZOOM`: the crossing as the screen-space cased dashes of 15.2; below it the raster overlay. Hover on a drawn crossing cell (a dash cell of 15.2; every crossing cell above `VECTOR_ZOOM`), after road cells and before trails: `ferry on the road from <A> to <B>, built by <realm>[ with <realm>] in <year>`. A drawn old crossing cell reads as the old road's text. A trace-4 road's hover on its legs adds ` (with a ferry)`. Key list row `ferry` while `Roads` is on and the world has one, with the icon of 15.2.
- Headless check **R6** (`--expect-ferry`): the overlay equals `draw_routes`; a crossing cell's hover names the towns and the builder; `crossing` gives ferry there; the screen-space dashes of 15.2 and the old crossing of 15.3 (15.5). Check world: the scan script searches seeds 0 to 499 at 512 with the `ferry` data root (witness `ferry`); if none holds a ferry, seed 57 at 1024 with that root (2.10), run for R6 only.

### 2.10 Shipped and test outcomes

With shipped data no sampled world writes a trace-4 row: every two-body road bridges within 156 cells (P6-03 validation). With the `ferry` root (bridge off), seed 57 at 1024 turns roads 7, 12, 20 and 23 (to island town 82; impl notes) into ferries; validation confirms it at the start of the stage.

## 3. Mark sizes (amends P6-05 4.2, 8, 13)

### 3.1 Sources

| # | Was | Now | `strength` (unit) | Radius |
| --- | --- | --- | --- | --- |
| M6 raid (48, `dead` ≥ `raid_min_dead`) | might, `ravage_*` | its `dead` | dead (people) | `rad(raid, dead)` |
| M7 overrun (49) | might, `ravage_*` | **unchanged**: a 49 records no dead (only `survivors`), and its town also gets a ruin mark (M5) sized by its peak | might | `rad(ravage, might)` |
| M8 ravaged region (43 rule 7) | might of the monster cause, radius 0 | **unchanged** (a region mark has no radius) | might | 0 |
| M9 hidden refuge (42) | years hidden, `end_year − year + 1` (capped by the race's `hidden_years`) | **years stood** | years | `rad(refuge, years)` |
| M10 refuge site (kind 7, not evil) | the site's span | **unchanged**; it is already "years stood" | years | `rad(refuge, span)` |

**Years stood**, one definition for M9, M10 and M13: max(1, end − start), with start the mark's year (the 42's year; the site's `origin_year`) and end the place's end (for M9 the 42's `settlement`'s `ruined_year`, for M10 and M13 the site's `ended_year`), or E when NULL. M10 and M13 already compute exactly this (`marks.cpp`); only M9 changes. A refuge hidden in E − 2 stands 2 years.

### 3.2 Tuning (`derive.marks`)

Three new required fields after `raid_min_dead`, before `ravage_base`: **`raid_base`** int(1, 64) shipped 1, **`raid_unit`** int(1, 100000) shipped 4, **`raid_max`** int(1, 128) shipped 12. `ravage_*` stay (M7 only) and `refuge_*` stay at 6, 25, 20. 35 fields and 35 `marks.*` meta keys (L-K1 form). `marks_radii` checks the raid group in field order: `raid_base <a> is above raid_max <b>`. Every test root with `derive/marks.toml` gains the shipped raid values except `worldgen/tests/data/marks`, which takes 1, 4, 5 (caps reached). `MarksTuning{}` equals the shipped file.

### 3.3 Example radii (16 m cells)

| Raid dead (lead's percentiles over 7,393 marks) | p10 15 | p25 30 | p50 54 | p75 90 | p90 165 | p99 304 | max 1,007 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `rad(raid)` = min(12, 1 + isqrt(dead div 4)) | 2 | 3 | 4 | 5 | 7 | 9 | 12 (cap from 484 dead) |
| today, by might | 3 (ogre, 200) to 10 (zhakul, 7,000); dragon 9 | | | | | | |

| Refuge, years stood (112 marks) | p10 222 | p25 426 | p50 825 | p75 1,445 | p90 2,224 | max 2,579 |
| --- | --- | --- | --- | --- | --- | --- |
| `rad(refuge)` = min(20, 6 + isqrt(years div 25)) | 8 | 10 | 11 | 13 | 15 | 16 |
| today, years hidden | 9 for the three quarters at 300; 8 for orcs at 100 | | | | | |

The largest raid radii stay near today's (9 at p99 against 9 to 10 for the mightiest monsters); the common ones spread from 2 to 7. Refuges spread from one size to 8 to 16, inside today's `refuge_max` 20.

### 3.4 Covered land (estimate)

Covered land is a union, and every raided town also carries ruin, sack or plague marks. At about 62 raid marks a world on roughly 30 towns, raids cover some 2,400 cells (about 5 per mille of land); the new radii have a mean square close to today's (about 22 against 16 to 36), so `covered_land_permille` should move by at most 3 per mille either way. Refuges grow from about 254 to a median of 380 cells, about one mark a world: under 1 per mille. Median 76.5 (A) stays far below LM4's 150; `at_max_permille` rises a little (no raid reaches today's cap, since 7,000 might gives 10 of 12; under 1% of raids reach 484 dead) and LM5's 300 holds (38 to 42 measured). Validation measures both.

### 3.5 Readers

`LandMarkIndex::load` recomputes by `derive_marks` (P6-05 10, L5), so the stage and the reader change together; a 0.49.0 world is refused by its schema (2.7), so no reader carries the old rule. `[land_marks]` lines keep their format (values move). `land_mark_source_word` unchanged.

## 4. The shown mark of a stack (drawing only; amends P6-05 14.1, 16.1)

`draw_land_marks`: among the point marks covering a cell, the shown mark is the first by (kind priority, then larger `year`, then larger id); region marks likewise, only where no point mark is shown. The half-strength rule reads the shown mark's year, so a town raided until 2188 shows its 2188 raid. The weights, the edge ring and the functions `shown_land_marks` and `land_mark_pixel` are those of 15.1; this order is unchanged by them. The viewer's hover lists covering marks youngest first (larger `year`, then larger id), at most four. `LandMarkIndex` does not change (`at_cell` stays ascending id; callers order). No world byte moves; marker goldens do.

### 4.1 Books left in a ruin (viewer only; amends P6-06 12)

The hover of a ruined settlement drawn on the map appends, after its present text, the copies of state 2 (left) whose `site` belongs to that settlement (`site.settlement`), in row id order: `; books: <title> (left at <site name>)`, at most three, then ` and <k> more`, under P6-06's year rule (a copy shows from its event's and its book's year on). An ended wild tower has no glyph and no hover; its copies stay in the caster's browser entry. Headless check C4: the first such copy of a check world is named in its ruin's hover (reported, not failed, when the world has none).

## 5. Identity

Against 0.49.0 on the same seed and parameters, with shipped data: `hash --detail` differs only in `file`, `schema`, `table meta` and `table land_mark`; `table road` and every derived table but `land_mark` are identical (no trace-4 row in any shipped sample), and both history reports differ only in `generator_version`. In a world with a ferry (non-shipped tuning) `table road` and, through P6-04's road reads, `derived_site`, `site_layout`, `dungeon` and `event_site` may also differ; the engineer confirms that `sites_place.cpp` never places a site on a crossing cell (`water` ≥ 2), or makes it skip them.

## 6. Invariants (added to P6-03 21 and P6-05 17)

1. A trace-4 row: kind 1 or 2, ends on different bodies, `routes.ferry_permille` > 0; its chain is leg A, one water run, leg B; La and Lb are the result of 2.2 and the legs of 2.3 (replayed by the reference).
2. P6-03 invariant 5 restated: tier 0 only for an end on no body, a failed search at every tier on one body, or ends on different bodies with neither a bridge nor (ferry on) a ferry search and legs that succeed.
3. Every M6 mark has `strength` = its 48's `dead` and radius `rad(raid, dead)`; every M9 mark `strength` = years stood (3.1).
4. Identity (5) on every shipped seed sampled.
5. Drawing (15): every dash of a crossing lies on crossing cells and no case cell is a crossing cell; the first dash starts on crossing position 0 and, when there are two or more, the last ends on position m − 1; a ring cell is a land cell whose shown mark has radius ≥ 2, is not of kind 8, and that has a 4-neighbour on the map which that mark does not cover. No world byte depends on any of it.

## 7. Targets (1024 defaults, A = seeds 0 to 99, B = 100 to 199; X = 2048 seeds 0 to 9)

| # | Target | Bound |
| --- | --- | --- |
| FE1 | no ferry and no tier-0 row in shipped worlds | hard on A, B, X: `roads_by_trace` ends `/0` and starts `0/`; `table road` identical to 0.49.0 |
| FE2 | ferry root | seed 57 at 1024: roads 7, 12, 20, 23 trace 4; `check-world` clean; crossing lengths reported |
| MS1 | raid radii spread | pooled, no single radius holds more than 35% of M6 marks (histogram against 0.49.0 reported) |
| MS2 | floor, poorest world | every world with at least 10 M6 marks shows at least 3 distinct M6 radii |
| MS3 | refuge radii spread | pooled, no single radius holds more than 50% of M9 marks |
| MS4 | extent and caps | LM4 (median `covered_land_permille` ≤ 150) and LM5 (`at_max_permille` ≤ 300 pooled) still hold; the change of the median from 0.49.0 reported |
| MS5 | time | `generate` seed 0 at 1024 within 0.49.0's processor time + 0.1 s |

Calibration: at most one round, on `raid_unit` only, if MS1 or MS2 misses. Any other miss goes to the lead.

## 8. Determinism notes

Integers only; the ferry search uses P6-03 5's total order and weights below 2^30 with shipped values; directed moves are fixed by cell class, so the path is fixed by the costs; `SHARED_FERRY` is a bit of the existing mask by cell. No new stream and no draw (the wander lattice is read, not drawn anew). M6 and M9 read integers from the tables; "years stood" uses E from the history tables (P6-05 2). The drawing's new order is a total order on (priority, year, id).

## 9. Tests, references, goldens

- **CTest entries** (new; no test is added to an existing long entry): `worldgen-tests-ferries` (`derive_ferries_p606a_test.cpp`: data and meta of `ferry_permille` and the raid fields, `marks_radii`, schema 26 refused, W1 and W7 on corrupt copies, `RoadIndex::crossing`, `width_at`, `ferry`, report v9, ferry pass and youngest-shown drawing on a canvas); `worldgen-tests-ferries-unit` (`derive_ferries_p606a_unit_test.cpp`: hand grids); `worldgen-tests-ferries-golden`; `worldgen-tests-ferries-property` (shipped seeds 0 to 9 at 512: FE1, identity, invariants 3 and 4); `worldgen-tests-slow-ferries` (seed 57 at 1024 with the `ferry` root; shipped 0 and 1 at 1024); `worldgen-cli-tests-ferries` (`cli_ferries_test.cpp`: `report` v9 on a ferry world, `render --markers`). Adapter `worldgen/tests/derive/p6_06a_api.hpp`.
- **Hand grids** in `worldgen/tests/data/routes/grids.txt`: `ferry-lake` (island in a lake beyond `bridge_cells`), `ferry-sea` (offshore island), `ferry-off` (field absent: tier 0), `ferry-bridge` (a bridge in reach wins), `ferry-none` (bodies split by a river corner pinch with no water path: tier 0), `ferry-twice` (two roads to one island; the second reuses the crossing via `SHARED_FERRY`), `ferry-ties` (two equal crossings; smaller predecessor wins), `ferry-shore-town` (La = a, a one-cell leg). Marks grids in `worldgen/tests/data/marks/grids.txt`: raids at `dead` 0, 1, 15, 484 and 1,007; an overrun (might kept); a 42 whose town stands to E, is ruined, and is ruined in the hiding year; stacked raids across `OLD_RUIN_YEARS`.
- **References**: `p6_03_routes_reference.py` gains the ferry (switch `use_050()`), `p6_05_land_marks_reference.py` the raid and refuge rules, `p4_markers_reference.py --version 0.50.0` the ferry pass and the youngest-shown order, `p3_data_reference.py` the new fields, `p3_report_reference.py` the stamps (0.50.0, schema 27, report v9). Written from this text, not the C++.
- **Goldens**: new `worldgen/tests/golden/p6-06a-ferries.txt` (constants, grid rows, reader lines, `[routes]` lines and draw hashes of the ferry grids, marks grid rows, radius vectors of 3.3, the ferry world seed 57 at 1024's `table road` hash); new identity golden `p6-06a-identity.txt` recorded from 0.49.0 (shipped 0 and 1 at 1024, `roads-sea` 8 at 512): every `hash --detail` line but `file`, `schema`, `table meta`, `table land_mark`, and both history reports without `generator_version`. Re-recorded by their references: `p6-05-marks.txt` (rows and drawing hashes), `p6-03-routes.txt` (the `[routes]` lines, v9), `p4-04-markers.txt` and every case's `markers.txt`; by L-M1 the version lines and the world-file hashes (`p0-`, `p1-`, `p3-worlds.txt`, `p3-01-data.txt`, `p3-07-report.txt` and the others P6-06 16 names). Older identity tests that compare `table land_mark` (`p6-04a-identity.txt`, `p6-06-identity.txt`) or the `[routes]` block against an earlier version drop those lines from the comparison; their golden files do not move.
- **Drawing (r2, 15)**: the hand cases of 15.6 go into `derive_ferries_p606a_unit_test.cpp` and `p6-06a-ferries.txt`; the drawing goldens that move are listed in 15.5. Every test that hard-codes the weights 6 and 3, the old corrupted colour or `ROUTE_FERRY` takes the values of 15 (P6-05's hand canvas tests among them).
- **Hash case**: none added. Every case reads the shipped `game/data`, which writes no ferry; the land mark changes reach every history case. Cross-compiler coverage of ferries comes from `-ferries-golden` on every preset.

## 10. For later stages and the 3D track

- **3D track**: do not level crossing cells (`width_at` 0); place a landing (jetty, boat) at `ferry(id)`'s landings beside `first_water` and `last_water`; `crossing(cell)` gives `ferry`. Land marks are read through `LandMarkIndex` as before; only radii change.
- **P6-07 quest hooks**: P6-03 20's "islands whose road stays untraced (trace 0)" now reads trace-4 rows ("the ferry to the island") and, rarely, trace 0.
- **P6-08 settlement plans**: a town whose road leaves by ferry, with La inside its footprint, gets a landing stage at La facing `first_water` (from `RoadIndex::ferry`; a town at Lb likewise with `last_water`).

## 11. Readings (for `proposals.md`)

- **F-R1** "Farther offshore than a bridge can reach" = ends on different land bodies and no tier finds a way with bridges of at most `bridge_cells` (P6-03 N-R11, L-N8).
- **F-R2** The ferry belongs to the road's own row (`trace` 4), not to a sea route row: history recorded a road, and one row per 142 stays (P6-03 invariant 1).
- **F-R3** A crossing has no length limit; it is not ground, not a bridge and not levelled.
- **K-R1** (the lead's reading) A refuge's "how long it stood" is from its hiding, or its sanctum's founding, to its town's ruin, the site's end or E; M9 takes M10's existing definition.
- **K-R2** Overruns record no dead, so M7 keeps the monster's might and `ravage_*`; M8 is a region mark and unchanged.
- **K-R3** The youngest shown mark is a drawing rule; the table and `LandMarkIndex` keep their order.

## 12. Proposals entry (for the lead to file as one entry, "P6-06a Ferry crossings and mark sizes")

"Schema 27 (P6-06a). `road.trace` gains 4, a ferry road: a recorded road to a town on another land body that no bridge of at most `bridge_cells` reaches is traced as a land leg, one crossing of lake or sea and a land leg, chosen by an integer least-cost search with water at `ferry_permille` (4000) times a flat land step; the crossing is not ground and has no length limit; meta key `routes.ferry_permille`; history unchanged; no shipped world sampled has one. A raid's land mark is sized by its dead (`raid_base` 1, `raid_unit` 4, `raid_max` 12) and a hidden refuge's by the years its town stood, the sanctums' measure; overruns keep the monster's might. The drawing shows the youngest of stacked marks. World report v9 (`roads_by_trace` with five counts, `ferries`, `ferry_cells`). Generator 0.50.0. Readings F-R1 to F-R3, K-R1 to K-R3."

## 13. Questions for Paul

None. K-R1 is the lead's reading of Paul's "how long it stood" and stands unless he objects.

## 14. Notes for the lead

1. P6-03 32 item 4 and 20 (island roads to history or trace 0) and the impl notes' "Untraced roads" rule 1 (two bodies always tier 0) are superseded by 2 and by L-N8; P6-03's text is not edited here.
2. P6-05 2 and 4.2 call M9's strength "years hidden"; the code agrees (`marks.cpp`, `end_year − year + 1`). The facts of the brief match the code: years hidden are capped by `hidden_years`, while the M10/M13 span is already years stood.
3. P6-03 33 item 1 (the stale `crossing` comment in `route_index.hpp`) is fixed with 2.7's change.
4. Work split: generator engineer (2, 3, 4 library), test writer (6, 9), viewer engineer (2.9, 4 hover, R6), auditor (8), validation (7), world critic (map crops of stacked raids and refuges; ferry crops from the `ferry` root).

## 15. Drawing that can be seen (r2; drawing only; amends 2.9, 4, P6-03 17.3, 17.4, P6-05 14.1)

The world critic (`docs/reviews/p6-06a-ferries-and-mark-sizes-world-critic.md`) finds the sizes and ferries right in the data but invisible: tints too faint for a radius to read (F1), the crossing a few dark dots (F2), old roads that stop dead at a shore (F3). All arithmetic below is integer; L(c) = floor((77 R + 150 G + 29 B) / 256) (P4-03 r4 7.5); blend(c, t, a) = (c (16 − a) + t a + 8) div 16 per channel, a in sixteenths, as today.

### 15.1 Land marks: stronger fill and an edge ring

**Weights** (sixteenths; "old" = the shown mark's `year` is `OLD_RUIN_YEARS` or more before the drawn year):

| Constant | Was | Now |
| --- | --- | --- |
| `MARK_TINT` (fill, kinds 1 to 7, point and region marks) | 6 | **8** |
| `MARK_TINT_OLD` | 3 | **4** |
| `MARK_RING` (new) | | **12** |
| `MARK_RING_OLD` (new) | | **6** |
| `MARK_COLOUR_CORRUPTED` | (90, 20, 90) | **(40, 10, 55)**, fill **9**, old **5** (`MARK_TINT_CORRUPTED`, `MARK_TINT_CORRUPTED_OLD`), no ring |

These are the viewer's smooth-mode values of P6-05b (8/16, 4/16; the dark violet at 9/16 and 5/16), so the library and the viewer agree and the viewer's rescaling (`× 4 / 3`, the corrupted swap in `smooth_mark_tints`) goes. Other mark colours are unchanged.

**Shown mark and ring.** New public functions in `worldgen/inspect/markers.hpp`, used by `draw_land_marks` and by the viewer:

```
struct ShownLandMarks { std::vector<std::int64_t> id; std::vector<std::uint8_t> ring; };  // per cell, row-major
ShownLandMarks shown_land_marks(const LandMarkIndex&, std::span<const std::uint16_t> region_layer,
                                std::uint32_t width, std::uint32_t height, std::int64_t year);
Rgb land_mark_pixel(Rgb base, int kind, bool old, bool ring) noexcept;
```

- `id[c]`: the shown mark of section 4 (point marks first; a region mark only on a hatch cell, (x + y) mod 4 = 0, of a cell with no point mark), 0 when none or when `region_layer[c]` = 0 (ocean).
- `ring[c]` = 1 exactly when `id[c]` ≠ 0 names a point mark m with `radius` ≥ 2 and `kind` ≠ 8, and some 4-neighbour (x ± 1, y), (x, y ± 1) **on the map** is not covered by m (`mark_covers`). A neighbour off the map counts as covered, so no ring runs along the map's border. The ring is m's own edge, not the edge of the area where m is shown: where another mark is shown, m's ring is hidden, and the shown mark's ring may cross another mark's fill. On ocean cells nothing is drawn, so at a coast the ring runs only where the disc's edge lies on land and none runs along the shore. Lakes inside a region are land (L-K2). Radius 0 (region marks) and 1 have no ring.
- `land_mark_pixel(base, kind, old, ring)`: t = the kind's colour; without ring, blend(base, t, fill weight of the table). With ring, p = blend(base, t, old ? 6 : 12); if |L(p) − L(base)| ≥ **`MARK_RING_CONTRAST` = 32**, p; otherwise, when L(base) ≥ 128, each channel of p × 8 div 16 (darker), else each channel c of p as c + (255 − c) × 8 div 16 (lighter). Either branch leaves the ring about 47 or more luma from the base (up to floor rounding), so a mark whose colour matches the realm under it still shows its edge.
- `draw_land_marks` draws, for every cell with `id` ≠ 0 in ascending cell index, every pixel of its scale × scale block as `land_mark_pixel(pixel, kind, old, ring[c])`, read and written once (a ring cell is blended at the ring weight only, not over its fill). Nothing else changes: priority, youngest first (4), region hatching, the ocean untouched.

**Viewer.** In raster mode (below `VECTOR_ZOOM`, and with `--raster-lines`) the map equals `draw_land_marks` pixel for pixel, as the L checks already require; the viewer takes cells, marks and ring flags from `shown_land_marks` and its pixels from `land_mark_pixel` (it can no longer decode tints from a picture over black, since a ring pixel depends on its base). In smooth mode the fill keeps the feathering of P6-05b, which lies inside the ring; the ring is a line **2 px** wide at every zoom along the circle of radius (radius + 0.5) cells about the centre of the mark's cell, drawn only over pixels whose cell is land and has that mark as its shown mark, in the colour of `land_mark_pixel` with the pixel beneath as base (display arithmetic; floats allowed). Kind 8 keeps its soft feathered edge and no ring. The land-mark key rows show the fill at the new weights, with no ring.

### 15.2 Ferry crossing: the road goes on by boat

The crossing of a trace-4 row: its water cells c_0 … c_{m−1} in chain order (2.3; c_0 beside La, c_{m−1} beside Lb), m ≥ 1. **Dash cells** by crossing position i:

| m | Dashes | Dash positions |
| --- | --- | --- |
| 1 to 3 | one of 1 cell | {0} |
| 4 to 7 | two of 1 cell | {0, m − 1} |
| ≥ 8 | k = (m + 4) div 6 of 2 cells; T = m − 2k | dash j (0 ≤ j < k) covers s_j and s_j + 1, s_j = 2j + floor(j T / (k − 1)) |

So gaps are at least 4 cells once dashes are 2 long (k = 2 for m 8 to 13, gaps 4 to 9; k = 3 from 14), the first dash always starts beside La and, with two or more, the last always ends beside Lb. Examples: m = 9 → {0, 1, 7, 8}; m = 12 → {0, 1, 10, 11}; m = 14 → {0, 1, 6, 7, 12, 13}.

**Library, pass 3a** (after trails, before roads; with `options.roads`): the list = the dash cells of every trace-4 row in force, in ascending row id then chain order, each cell once; the **no-case set** = the list and every crossing cell (dash or gap) of those rows. Then the cased rule of P6-03 17.3 with the road's colours: on every 8-neighbour of a listed cell that is on the image and not in the no-case set, `ROUTE_ROAD_EDGE` when the neighbour is dry (`water` = 0) and `ROUTE_BRIDGE_EDGE` when wet; then `ROUTE_ROAD_CORE` on every listed cell. Gap cells stay as drawn before (water). Passes 4 and 5 then draw the legs and overwrite the case at the landings as for any road. The crossing is the road's width (one core cell in a one-cell case), light core and dark case, and differs from a bridge by its gaps, from sea routes (white, uncased, 4 on 2 off), trails (dots of `ROUTE_TRAIL`) and old roads (grey). `ROUTE_FERRY` and its constant line in `p6-06a-ferries.txt` are removed.

**Viewer, above `VECTOR_ZOOM`.** The crossing stroke runs from La to Lb (viewer notes, reading 1); let P be its screen length in pixels after smoothing, z the zoom (pixels per cell), U = P − z (half a cell at each landing belongs to the leg), D = the route widths' `dash_on` (8 (1 + t) px, as old roads and sea routes). Measured from z / 2 along the stroke:

| U | Dashes |
| --- | --- |
| U ≥ 3 D | k = floor((U + D) / (2 D)) dashes of D; gap g = (U − k D) / (k − 1) (≥ D); dash j from j (D + g) |
| 4 px ≤ U < 3 D | two dashes of U / 4, at 0 and at 3 U / 4 |
| U < 4 px | one dash over U |

Each dash is drawn as a casing segment of the road's `casing` width in `ROUTE_BRIDGE_EDGE`, then a core segment of the road's `core` width in `ROUTE_ROAD_CORE`, flat ends; all crossings' casings before their cores, as one pass 3a pair. `FERRY_DASH_PX`, `FERRY_DASH_ON_PX` and `FERRY_DASH_OFF_PX` go. **Key row `ferry`**: on the lake ground square of 21 × 21 px (as now), two dashes side by side, each a core of 6 × 3 px in `ROUTE_ROAD_CORE` inside a 1 px `ROUTE_BRIDGE_EDGE` case (8 × 5 px), 5 px apart, centred.

### 15.3 Old ferry

An old ferry road (trace 4, in `old_roads(year)`, drawn only with `options.old_roads`) is drawn in pass 1: its land cells by the existing rule (p mod 6 < 4 by chain position; cased), and its crossing's dash cells of 15.2, added to pass 1's list; pass 1's no-case set gains every crossing cell of those rows. Colours are the old road's (`ROUTE_OLD_ROAD` core, `ROUTE_OLD_ROAD_EDGE` case on dry and wet neighbours alike). Roads in force still draw over it. In the viewer the old crossing is a stroke of its own, drawn in pass 1 with the dash rule of 15.2 and the old-road widths (`old_case`, `old_core`) and colours. An old road thus continues across the water as faint grey dashes instead of stopping at the shore.

### 15.4 Not changed

- **F4** (straight crossings): the crossing's shape is the search's path (2.2), not a drawing choice; with the cased road dashes it no longer reads as a sea route.
- **F2's landing marks**: not added; the dashes start beside each landing, and landings are for the 3D track and P6-08 (10).
- **F5** (few refuges): would change world bytes and is not a defect of this stage.
- **F6** (stack order unseen): glyphs stay above tints by design (P6-04 16, P6-05 15); the ring now shows the shown mark's extent and the hover gives the order (4). The critic rechecks.
- **F7** (ferry detours): only the test root has ferries; shipped data bridges these roads.

### 15.5 Effects

- **No world byte, table, meta key or report line moves** against r1 as built; generator 0.50.0, schema 27, world report v9 and history report v23 stay. 5 holds unchanged.
- **Goldens re-recorded by their references** (`p6_05_land_marks_reference.py`, `p4_markers_reference.py`, `p6_06a_ferries_reference.py`, written from this text): `p4-04-markers.txt` (every `overlay` line: land marks on every world case) and the `markers.txt` hashes of `world-hashes.sh`; in `p6-05-marks.txt` the `code colour 8` line and the `landmarks canvas` lines (the `groups canvas` lines move only where they draw land marks); in `p6-06a-ferries.txt` the `draw` lines of the ferry grids, the marks-grid drawing hashes and the removal of `constant route_ferry`, with new lines for the constants of 15.1 and the cases of 15.6. **`p6-03-routes.txt` does not move**: its fixtures hold no trace-4 row, and passes 1 to 5 are unchanged for every other row (the lead's brief listed it). `p6-04-sites.txt` and `p6-04a-prizes.txt` draw no land marks or ferries and do not move.
- **Headless checks**: R6 (the overlay with cased dashes; at zoom 8 one casing and one core item of the road's widths, dash count, first dash within 1 px of z / 2 from La and the last of z / 2 from Lb, gaps ≥ D, none longer than D; the old crossing of road r9 at seed 251 in a year after its end, overlay equal to `draw_routes`); L0 to L3 (the raster equality now holds with rings; the decode table is replaced by `shown_land_marks`); new **L4**: on the main check world, the first ring cell of a shown point mark of radius ≥ 2 equals `land_mark_pixel(…, ring = true)` in raster mode, and in smooth mode at zoom 8 a ring line of 2 px passes within 1 px of the circle at that cell; M1 (the `ferry` icon); Z8 (the ferry is no longer a 2 px item; its widths are the road's).

### 15.6 Hand cases (for the reference and the unit test)

Marks, on a flat land canvas of one colour unless named: (a) a mark of radius 2 at (10, 10): ring cells exactly (8, 10), (12, 10), (10, 8), (10, 12), (9, 9), (11, 9), (9, 11), (11, 11), fill on the five others; (b) radius 12: ring = the covered cells with an uncovered 4-neighbour, counted and hashed; (c) two overlapping marks of different priority, and of one kind and different years: rings cut where the other is shown; (d) a mark whose disc crosses the map's edge: no ring on the border column or row; (e) a mark at a coast: no pixel on ocean cells, no ring along the shore; (f) an old mark: fill 4, ring 6; (g) the contrast rule both ways: a famine mark on a base of its own colour (light, darkened) and a sacked mark on a dark base of its own colour (lightened); (h) radius 1 and a corrupted mark of radius 5: no ring.

Ferries, on a strait grid: crossings of m = 1, 2, 3, 9 and 12 cells, giving dashes {0}, {0}, {0}, {0, 1, 7, 8}, {0, 1, 10, 11}, with m = 5 ({0, 4}) and m = 14 added; no case cell on a gap cell; the case on a dry neighbour in `ROUTE_ROAD_EDGE`; an old ferry at a year after its road's end in old-road colours, its land legs dashed by p mod 6 < 4 and its crossing by 15.2; the same grid with `old_roads` off (nothing drawn).

## Revision notes

- r2 (2026-12-16): section 15, drawing only (critic F1 to F4, F6; the lead's decisions 1 to 4): mark fill 8/16 and old 4/16, a corrupted wood in the viewer's colour, an edge ring at 12/16 (6/16 old) with an integer contrast rule, `shown_land_marks` and `land_mark_pixel`; ferry crossings as cased road dashes fitted to the crossing (cells and pixels), `ROUTE_FERRY` removed; old ferries drawn as old-road dashes; edits in 2.9, 4, 6 (invariant 5) and 9. No world byte moves.
- r1, lead's approval (2026-12-16): 4.1 added (P6-06's viewer notes, open item 2).
- r1 (2026-12-16): first text, from Paul's decisions of 2026-12-15, P6-03 r2, P6-05 r2, the P6-03 impl notes, the P6-05 critic's F3 and F4, the code of `routes.cpp` and `marks.cpp`, and the lead's measurements on 120 default worlds.
