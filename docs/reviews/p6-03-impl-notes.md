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
