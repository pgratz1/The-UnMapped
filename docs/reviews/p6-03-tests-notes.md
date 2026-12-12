# P6-03 road network: test writer's notes

Spec `docs/specs/p6-03-road-network.md` r1. Written from the spec alone, without the implementation, on 0.44.0.

## What exists

- **Reference** `worldgen/tests/reference/p6_03_routes_reference.py` (Python 3, standard library and the earlier
  references' keyed draw and blob codec). Commands: `golden [--check] [--inputs DIR]`, `vectors`, `identity`,
  `inputs` (generates the 0.44.0 input worlds and the `roads-small` and `roads-sea` data roots under
  `~/.cache/the-unmapped/out/p6-03/tests/`), `fixture-tuning`, `rows`, `check-world <db> [--tuning shipped|small|DIR]
  [--cli PATH]` (recomputes the `road` table, compares every row, runs W1 to W8 and the invariants, and with `--cli`
  the report's `[routes]` lines), `selfcheck` (0 failures).
- **Fixtures** `worldgen/tests/data/routes/grids.txt` (hand-made grids: ties, corners, seacorner, coast, lake, hill,
  pass, cut, steep, split, lakesplit, river, network, trails, sea) and `worldgen/tests/data/routes/derive/routes.toml`
  (the interim values of 11).
- **Goldens** `worldgen/tests/golden/p6-03-routes.txt` (constants, fields, colours, keys, cost, wander and codec
  vectors, grid probes, works, candidates, rows, reader lines on corrupt copies, `[routes]` lines and draw hashes of
  every grid, 32 x 24 canvas hashes, and the world cases `roads-small` 0 to 4 and `roads-sea` 8 at 512 and shipped 0
  and 1 at 1024) and `worldgen/tests/golden/p6-03-identity.txt` (every layer and every table but `meta` of shipped
  0 and 1 at 1024 and `roads-sea` 8 at 512, from 0.44.0).
- **C++** under `worldgen/tests/derive/`: `p6_03_api.hpp` (constants, worlds, the switch `UNMAPPED_P603_API`, stubs),
  `p6_03_api_impl.hpp` (the only file calling new API; every name a GUESS), `p6_03_checks.hpp` (the port of the
  reference; no new API), `p6_03_property_common.hpp`, and the test files of the entries below.

| Entry | File | Runs before integration |
| --- | --- | --- |
| `worldgen-tests-routes` | `derive_routes_p603_test.cpp` | the fixture tuning file's values |
| `worldgen-tests-routes-unit` | `derive_routes_p603_unit_test.cpp` | every hand-checked case on the port |
| `worldgen-tests-routes-golden` | `derive_routes_p603_golden_test.cpp` | the port against every golden vector, grid, reader and canvas line |
| `worldgen-tests-routes-property-a` | `derive_routes_p603_property_a_test.cpp` | nothing |
| `worldgen-tests-routes-property-b` | `derive_routes_p603_property_b_test.cpp` | nothing |
| `worldgen-tests-slow-routes` | suite `routes-slow` in the property-b and golden files | nothing |
| `worldgen-cli-tests-routes` | `tools/worldgen-cli/tests/cli_routes_test.cpp` | nothing |

## Readings

- **T-1** Tuning: a data root without `derive/routes.toml` is read at the interim values of 11 by the reference; the
  shipped file and its copies in the fixture roots are the engineer's.
- **T-2** `decode_points` refuses a direction code above 7 (13.2 lists codes 0 to 7 only).
- **T-3** `max_settled`: the target counts as a settled cell; the search fails when `max_settled` cells were settled
  and none was the target (probe `max-settled`: 2 fails, 3 succeeds on a one-step path).
- **T-4** Sea routes: the first and last steps (land quay to ocean and back) are not under the corner rule; two
  harbours sharing one quay give a one-cell route. W7 likewise skips the corner rule on a step with a land end.
- **T-5** Works cells: a pair of path regions with no `region_border` row gives no works cells.
- **T-6** The golden's rows hash: the sha256 of the rows in id order, one line each, sixteen columns separated by one
  space, NULL for a NULL, `points` in lower-case hex, LF after each line.
- **T-7** W6 coverage: the k-th non-trail row must be the k-th 142 or 147 by event id; a 142 or 147 with no row is
  reported at `r<rows + 1>`.
- **T-8** Hand grids are square (`map_size` is one number).
- **T-9** 24.1 names one property file for `-property-a` and `-b`; shards select by file, so it is two files with a
  shared header. The slow suite `routes-slow` lives in the property-b and golden files.
- **T-10** `open_at_end` counts rows with `ended_year` NULL; "settlements that ever stood" are those with no ruin year
  or founded before their ruin year; the draw years of a world case are E div 2, 3E div 4 and E on a zero buffer at
  scale 1.
- **T-11** Hand-grid roads name one region for a single-region road; the trail box and pairs follow 8.1 to 8.3.

## Ambiguities for the lead

- **A-1** With the interim values, shipped seed 0 at 1024 gives 7 of 8 roads at tier 2, every one because of
  `walk_area` 0 cells (about 35% of land; P1-07 kept the stored cells from the old relief), none because of grade.
  RN2 (tier 1 at least 85%) looks out of reach unless soundness reads the true slope; a calibration or spec matter,
  not a test one. Detour p50 2,252 per mille and 67 untraced trails on the same world.
- **A-2** 15 W3 says "`partner` (0 when absent)"; the reference reads a missing participant as 0 for builder too.
- **A-3** 14 `crossing` for a cell on both a sea route and a land row: read as the land row's crossing.
- **A-4** The data check's message for a missing kind `derive` is not given; the test only requires a message naming
  `derive`.
- **A-5** "schema 21 refused" (24.2 item 9): the test accepts a refusal by `WorldReader::open` or by `RoadIndex::load`.

## Not covered yet, and why

- The library API: every name in `p6_03_api_impl.hpp` is a guess (`worldgen/derive/routes.hpp`: `RoutesTuning`,
  `CostGrid::build`, `step_cost`, `LandRule`, `Box`, `SharedCells`, `TraceResult`, `trace_land`, `trace_sea`,
  `RouteInputs`, `TrailPair`, `trail_candidates`, `check_routes_data`; `inspect/route_index.hpp`: `RoadRow`,
  `RoadIndex::load`, `from_rows` (a test seam for the canvas), `draw_routes(rgb, w, h, k, index, water, year,
  MarkerOptions)`, `MarkerOptions::{roads, trails, sea_routes, old_roads}`; `history::load_history`).
- Invariant 5 (each lower tier fails) and 6 (the pairs are 8.1's in order) are covered through invariant 7's replay,
  not on their own.
- The 2D viewer's headless checks and `scan_check_worlds.sh` (viewer engineer).
- The `p4_markers_reference.py --version 0.45.0` drawing and `p3_data_reference.py`'s kind `derive` and stream 162
  (24.3): not done; the port draws 17.4 and the golden holds its canvas hashes.

## Older goldens and tests at integration (left as they are: changing them now breaks the 0.44.0 entries)

- Version literals 0.44.0 / schema 21 to 0.45.0 / 22 (L-M1, version constants only): the adapters
  `worldgen/tests/history/*_api.hpp` that name the generator, `timeline_support.hpp`, `p3_01_history_data.hpp`,
  `cli_p1_07_identity_test.cpp`, `cli_passes_test.cpp`, `cli_history_settings_test.cpp`, `cli_conventions_test.cpp`,
  `cli_history_conflict_test.cpp`, and the goldens `p3-07-report.txt`, `p4-04-markers.txt`, `p4-05-browser.txt`,
  `p6-02-roads.txt` through their references (`STAMP_*` constants of `p3_report_reference.py`, `p4_markers_reference.py`,
  `p6_02_roads_reference.py`).
- World report v3 to v4 (more than the version: the `[routes]` block and the `road` line of the table list):
  `inspect_report_test.cpp`, `p1_07_mountain_height_test.cpp`, `inspect_geography_test.cpp`,
  `inspect_geography_slope_test.cpp`, `p0_04_reference.hpp`, `p0_world_check.py`, `cli_report_test.cpp`,
  `cli_slope_report_test.cpp`, `cli_geography_test.cpp`.
- Counts that move: tables (+1), pages of an empty world (56), streams (162), `meta.stages` (+`routes`).
- `p1-07-identity.txt`'s `schema` line moves with the new table.

## Integration steps

1. Add the shipped `game/data/derive/routes.toml` and its fixture copies; adapt `p6_03_api_impl.hpp` to the real names.
2. Define `UNMAPPED_P603_API` in `p6_03_api.hpp` and in `cli_routes_test.cpp`.
3. Re-run `p6_03_routes_reference.py golden --check` on the new tuning if calibration moved it (re-record from the
   reference only), and `check-world` on shipped 10 to 29 at 1024 and 0 to 9 at 512.
4. Make the older literals and goldens above 0.45.0.
