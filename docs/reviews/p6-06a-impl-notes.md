# P6-06a ferries and mark sizes: implementation notes

Spec: `docs/specs/p6-06a-ferries-and-mark-sizes.md` r1. Generator 0.50.0,
schema 27, world report format v9. Library part only (sections 2 except the
viewer half of 2.9, 3, and 4 without 4.1).

## What is built

- `routes`: the field `ferry_permille` (1000 to 100000, default 4000; absent
  = 0 = no ferries, the earlier rule), the meta key `routes.ferry_permille`
  (always written), `trace_ferry` (`routes_trace.cpp`, the P6-03 search with
  classes A, W and B), the legs traced as roads with no bridge, the chain
  leg A + crossing + leg B stored with trace 4, `SHARED_FERRY` (8) for its
  wet cells, and the counts `ferries` and `ferry_cells` in the stage stats.
  `Tracer` in `routes.cpp` is split into `road_rule`, `tiers`, `road`,
  `ferry`, `leg` and `mark_road`.
- Reader checks: W1 accepts trace 4 on kinds 1 and 2 when the meta value is
  above 0; W7 checks a trace-4 chain (one water run with land on both sides,
  the water corner rule inside the run, no corner rule on the steps in and
  out; crossing cells exempt from the ground and land corner checks).
- `RoadIndex`: `Crossing::ferry`, `FerryCrossing`, `ferry(id)`, the water
  layer passed to `from_rows`, `width_at` skipping crossing cells; `load`
  reads and checks `routes.ferry_permille`.
- Drawing: crossing cells of a trace-4 row are drawn as dashes in
  `ROUTE_FERRY` (58,34,16), skipped by the road and old-road passes.
- `marks`: fields `raid_base` 1, `raid_unit` 4, `raid_max` 12 (35 fields
  and meta keys); M6 takes its radius from the raid's dead; M9's strength is
  the years the refuge stood; `draw_land_marks` shows the youngest of
  stacked marks (rank, then larger year, then larger id).
- Report v9: `roads_by_trace` with five counts, `ferries`, `ferry_cells`;
  crossing cells are not counted as road cells, fords or bridges.
- Data: `game/data/derive/routes.toml` and `marks.toml`; the `raid` group
  in every test root that has `marks.toml` (geo, geo-small, routes, sites;
  marks root with 1/4/5); the new root `worldgen/tests/data/ferry/` (a full
  copy of `game/data` with `bridge_cells = 0`).
- `docs/specs/schema.md`: version 27, `road.trace` 4, `land_mark.strength`.
- Engineer test `worldgen/tests/p6_06a_engineer_test.cpp` (in `-other`).

## Readings

1. `ferry_permille` is an optional field whose absent value (0) lies outside
   its accepted range; added `Field::optional_off` to the schema layer for
   that. No separate data check.
2. The ferry root is a full copy of `game/data` (the CLI takes one data
   root), with only `bridge_cells = 0` changed. It must be kept in step with
   `game/data` by whoever changes shipped data.
3. The ferry dashes are drawn when `options.roads` is on; the dash phase
   counts positions along the whole chain, not from the first wet cell.
4. `RoadIndex::from_rows` with a water span has no river layer: water value
   1 cells read as fords, as `load` would with no river.
5. On a cell where a trace 1 to 3 row bridges and a ferry crosses,
   `crossing()` answers bridge. A trace-4 row's land cells count as a land
   row everywhere else.
6. A leg that needs tier 4 is not counted in `roads_whole_map` (that count
   is per row; the whole ferry row is tier 4 by definition).
7. The ferry search applies the steep factor from the road's regions and the
   builder's realm only; earlier road cells (L-N9 ground) are not exempt in
   the search, they are in the legs.
8. Crossing cells are the chain's cells with water 2 or more; report and
   drawing skip them as road cells; bridge statistics skip ferry rows.
9. Section 5, sites: every placement level in `sites_place.cpp` requires
   `water == 0`, so no site lands on a crossing cell; no change was needed.
   `RoadCells::beside` and the gate anchor read the whole chain, crossing
   cells included, unchanged.
10. M9's settlement is the event's settlement column, else its settlement
    participant; years stood = `ruined_year` (or E) minus the event year,
    at least 1.
11. `docs/specs/schema.md` had no entries for schema 24 to 26; only 27 was
    added, with a note.
12. A bad `routes.ferry_permille` in meta makes `RoadIndex::load` fail with
    `meta_value_invalid`.

## Measurements (linux-gcc-release, load average about 10.8 on 6 cores)

FE2, seed 57 at 1024 with the ferry root: `roads_by_trace` 0/17/2/1/4, no
trace-0 row. Roads 7, 12, 20 and 23 are trace 4, all to the island town 82:
r7 and r12 share a 3-cell lake crossing (landings (739,567) and (743,571);
r12 reuses r7's crossing), r20 crosses 9 cells ((791,576) to (781,576)),
r23 12 cells ((784,604) to (797,604)). `ferries` 4, `ferry_cells` 27; the
reader checks pass. Crop `~/.cache/the-unmapped/out/p6-06a/impl/fe2-57-crop.png`
(not kept in the repo): dark dashes across the lake to the island town.

Identity, shipped data, seeds 0 to 9 at 1024 against the 0.49.0 CLI: only
`file`, `table land_mark` and `table meta` differ in `hash --detail`
(the `schema` line hashes the DDL, which schema 27 does not change, so it is
identical; the version lives in `meta`); `table road` identical; the history summaries differ only
in `generator_version`.

Raid marks (M6, 687 marks): radius histogram 0.49.0 3:281 4:100 5:298 7:7
9:1 (most common 433 per mille); 0.50.0 1:4 2:66 3:152 4:198 5:121 6:59
7:58 8:22 9:6 10:1 (most common 288 per mille). Each world with at least 10
raids has 6 to 9 distinct radii. Refuges (M9, 7 marks): 0.49.0 8:1 9:6;
0.50.0 9:1 10:1 11:3 12:1 15:1.

`covered_land_permille` 0.49.0 [50,151,130,39,54,85,122,99,69,58], 0.50.0
[51,152,131,39,54,87,123,99,71,59]. Processor time 278.9 s and 279.6 s for
the ten worlds (+0.25%, within noise under load).

## Full suite

`ctest -LE slow -j 2` on linux-gcc-release, 2,428 s under load: 136 of 164
entries pass, 28 fail, all in expected classes, none a defect:

- version and schema pins: `GENERATOR_VERSION == "0.49.0"`, the adapters'
  `GENERATOR_SPEC` and `SCHEMA_SPEC`, `user_version` and `schema_version`
  26, "this build reads 26", the `user_version 27` refusal case, the
  version line of `worldgen-cli --version`, and the adapter bounds such as
  `fa03aapi::engine_is_038()` (guilds-golden then asks for the 0.37.0
  field `drive_permille`);
- report format: `# worldgen report v8` and the seed-0 report texts;
- golden hashes: world files (`p0-worlds.txt` through `hash --expect`,
  exit 5), `table meta` and `table land_mark` hashes, history report hashes
  (they carry `generator_version`), territory, marker overlay and browser
  hashes, the pipeline test-pattern hashes;
- data-root content hashes (`p3-01-data.txt`: the new marks and routes
  fields);
- count pins: the marks fixture's field set (`derive_marks_p605_test.cpp`
  20.4, which now holds `raid_base`, `raid_unit` and `raid_max` per spec 3.2).

The new engineer test passes (5 cases, 75 assertions).

## What integration must do

- Re-record the goldens that carry the generator or schema version, the
  report format, `land_mark` table hashes and the data-root content hashes
  (new marks and routes fields, the ferry root).
- Update count pins: 35 marks fields and meta keys, the routes meta keys,
  five `roads_by_trace` counts.
- The test writer's references (routes ferry search, M6, M9, youngest mark).
- Viewer: the half of 2.9, 4.1 and check R6.
- Keep `worldgen/tests/data/ferry/` in step with `game/data`.
