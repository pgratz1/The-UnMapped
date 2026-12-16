# P6-06a Ferry crossings and mark sizes

Status: **r1, 2026-12-16, approved by the lead** (with 4.1 added by the lead). A small follow-up to P6-03 (road network) and P6-05 (land marks) on Paul's decisions of 2026-12-15 (proposals "Paul's answers of 2026-12-15: the two new P6 items…"; design 12 "Islands beyond bridge range"). Baseline: P6-06, generator **0.49.0**, schema 26, world report v8, history report v23, 165 streams. This stage is generator **0.50.0**, schema **27** (no DDL change: a new code in `road.trace`, new meanings of `land_mark.strength` for two sources), world report **v9**, history report v23 unchanged, 165 streams, no new event kind, site kind or table. No history byte changes. Everything in P6-03 r2 and P6-05 r2 not named here stands.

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

- Colour **`ROUTE_FERRY`** (58, 34, 16). Pass 4, 5 (roads) and pass 1 (old roads) draw a trace-4 row's land cells only. New pass 3a, after trails and before roads: for each trace-4 row in force, its crossing cells at chain positions p with p mod 4 < 2, in `ROUTE_FERRY`, with no case (short dark dashes on the water, distinct from the white sea-route dashes). An old ferry's crossing is not drawn.
- Viewer, above `VECTOR_ZOOM`: the crossing as screen-space 2 px dashes, 4 on 4 off, in `ROUTE_FERRY`; below it the raster overlay. Hover on a drawn crossing cell, after road cells and before trails: `ferry on the road from <A> to <B>, built by <realm>[ with <realm>] in <year>`. A trace-4 road's hover on its legs adds ` (with a ferry)`. Key list row `ferry` while `Roads` is on and the world has one.
- Headless check **R6** (`--expect-ferry`): the overlay equals `draw_routes`; a crossing cell's hover names the towns and the builder; `crossing` gives ferry there. Check world: the scan script searches seeds 0 to 499 at 512 with the `ferry` data root (witness `ferry`); if none holds a ferry, seed 57 at 1024 with that root (2.10), run for R6 only.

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

`draw_land_marks`: among the point marks covering a cell, the shown mark is the first by (kind priority, then larger `year`, then larger id); region marks likewise, only where no point mark is shown. The half-strength rule reads the shown mark's year, so a town raided until 2188 shows its 2188 raid. The viewer's hover lists covering marks youngest first (larger `year`, then larger id), at most four. `LandMarkIndex` does not change (`at_cell` stays ascending id; callers order). No world byte moves; marker goldens do.

### 4.1 Books left in a ruin (viewer only; amends P6-06 12)

The hover of a ruined settlement drawn on the map appends, after its present text, the copies of state 2 (left) whose `site` belongs to that settlement (`site.settlement`), in row id order: `; books: <title> (left at <site name>)`, at most three, then ` and <k> more`, under P6-06's year rule (a copy shows from its event's and its book's year on). An ended wild tower has no glyph and no hover; its copies stay in the caster's browser entry. Headless check C4: the first such copy of a check world is named in its ruin's hover (reported, not failed, when the world has none).

## 5. Identity

Against 0.49.0 on the same seed and parameters, with shipped data: `hash --detail` differs only in `file`, `schema`, `table meta` and `table land_mark`; `table road` and every derived table but `land_mark` are identical (no trace-4 row in any shipped sample), and both history reports differ only in `generator_version`. In a world with a ferry (non-shipped tuning) `table road` and, through P6-04's road reads, `derived_site`, `site_layout`, `dungeon` and `event_site` may also differ; the engineer confirms that `sites_place.cpp` never places a site on a crossing cell (`water` ≥ 2), or makes it skip them.

## 6. Invariants (added to P6-03 21 and P6-05 17)

1. A trace-4 row: kind 1 or 2, ends on different bodies, `routes.ferry_permille` > 0; its chain is leg A, one water run, leg B; La and Lb are the result of 2.2 and the legs of 2.3 (replayed by the reference).
2. P6-03 invariant 5 restated: tier 0 only for an end on no body, a failed search at every tier on one body, or ends on different bodies with neither a bridge nor (ferry on) a ferry search and legs that succeed.
3. Every M6 mark has `strength` = its 48's `dead` and radius `rad(raid, dead)`; every M9 mark `strength` = years stood (3.1).
4. Identity (5) on every shipped seed sampled.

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

## Revision notes

- r1, lead's approval (2026-12-16): 4.1 added (P6-06's viewer notes, open item 2).
- r1 (2026-12-16): first text, from Paul's decisions of 2026-12-15, P6-03 r2, P6-05 r2, the P6-03 impl notes, the P6-05 critic's F3 and F4, the code of `routes.cpp` and `marks.cpp`, and the lead's measurements on 120 default worlds.
