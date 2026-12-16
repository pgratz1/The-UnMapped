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

## Round three (implementation at 3f045060: look rounds two to four, L-N7 to L-N9, audit fixes)

Branch `p6/03-tests` merged `p6/03-road-network` at 3f045060 (merge dd38debc, no conflicts). The rules were written
from the impl notes' sections "Look round two" to "Look round four" and the lead rulings there (the spec r1 is behind
them); no implementation source was read for a rule (only the public headers and the data kind's field list).

**Reference** (`p6_03_routes_reference.py`): `bridge_cells` (0 to 160) replaces `lake_bridge_cells`; the smoothing
fields `smooth_trail_permille`, `smooth_cost_permille`, `near_cells`; the optional switches `shared_wander_permille`,
`shared_walk`, `shared_ground` (absent = 1000, 0, 0, the earlier rule); the data check `routes_smoothing`; J1 to J3;
the smoothing of look round two (rules 1 and 4 to 8, the near field of roads, trail offsets scaled); L-N7 realm land
(builder and allies in the 142's year, `region_control`, never a vassal row; tier 4's steep factor outside P and the
realm land); L-N8 long bridges over lake or sea (water 2 or 3, landing on another land body, never on a trail); L-N9
ground (earlier road rows' cells; W8 accepts a foreign land cell on an earlier kind 1 or 2 row when
`routes.shared_ground` is 1); the drawing of look round two (seven colours, cased lines, cased broken old roads, sea
route ends run to the harbour glyph). Grid syntax gains `control` and `alliance|vassal` lines. `p3_data_reference.py`
fills the three optional fields for the kind `derive`.

**Reference against the implementation:** `check-world --tuning shipped --cli` on seeds 0 to 9, 23, 27 and 148 at
1024 and seed 3 at 2048 (built CLI at 3f045060 plus the merge): every `road` row cell for cell, the meta keys
`routes.bridge_cells`, `routes.shared_ground`, `routes.trails_untraced` and the report's `[routes]` lines: 0
differences in all 14 worlds. Also 0 differences on geo-phrase-512.

**Goldens re-recorded from the references only:** `p6-03-routes.txt` (grid `smooth`, canvas and world cases moved);
`p3-01-data.txt` (the three data roots; the CLI's `content_hash` of game/data agrees); `p4-04-markers.txt` (overlays
with the new drawing; `t2-markers table road`); `p3-07-report.txt`, `p4-01-timeline.txt`, `p4-05-browser.txt` (only
the fixtures' `table road` lines, from round two's road DDL in `p3_report_reference.py` that had not been recorded).
The generator version is still 0.45.0, so no version-stamp golden moved.

**C++ tests:** the port (`p6_03_checks.hpp`, `p6_03_api*.hpp`) follows the reference; new or changed cases: optional
fields' ranges and absence, `routes_smoothing` (161 against 10 refused, 160 accepted, any value with smoothing off),
the old name refused, shipped switches and `bridge_cells` 156, `RoutesTuning{}` equal to the shipped file including
the switches, meta keys `routes.bridge_cells` and `routes.shared_ground` (bad values refused by `RoadIndex::load`);
W8 amended on a world (a trail on foreign ground that is an earlier road passes with the key 1, strays with 0 or
absent; port and reader agree); `realm_regions` against the port on every road row and on hand rows (alliance either
end, its years, region years, vassal not counted); unit cases on the hand grids: sea bridge, a strait of nine bridged
at `bridge_cells` 9 and refused by a reader limit of 8, `water_bridges` at the 156 limit, no trail over water,
realm land (builder, ally, vassal, alliance years, region years) changing tier 3 into tier 1, joining (a later road
rides the earlier road's cells across a foreign region at tier 1 with `shared_ground` 1 and only by the box with 0;
library `trace_land` with the same ground equals the port), J1 (`shared_wander_permille` scales only shared cells);
the per-row smoothing check passes the near field and the trail flag to the port and the library. The C++ markers
overlay (`markers_support.hpp`) now draws `draw_routes` under the glyphs, as the golden does. The engineer's
`p6_03_engineer_test.cpp` step cost: 6500 at `RoutesTuning{}` (J1), 7475 at `shared_wander_permille` 1000. The
CLI routes test reads `ROUTE_ROAD_CORE` from the port and knows the new meta keys.

**Readings (round three):**
- R3-1: rule 8 (loop removal) can cut a fixed bridge neighbour or shared cell out with a loop, so the per-row check
  requires only the ends and the bridge water cells to remain in order (seen on shipped seeds 5 and 9 at 512).
- R3-2: W8-path (an event region swapped on a world) usually finds no row now, since interior path regions are
  realm land; the case reports a MESSAGE then, and W8 is covered by the L-N9 case on the world and by the grids.

**Defects found in the implementation:** none.

**Rule text insufficient:** none (the smoothing rules of look round two are long but complete; the reference matches
on 14 worlds without reading the C++).

**Not covered:** J2 (`shared_walk`) on its own (only through the world comparisons); tier 4's steep factor with
realm land on a hand grid; L-N9's smoothing `side_ok` refusal on its own; seed 3 at 2048 is in the comparison but
not in a test.

**Entries still failing on `linux-gcc-release`, only for the hashes validation records** (the shipped data's content
hash moved with the engineer's `routes.toml`): `worldgen-tests-other` (`db_determinism_test.cpp` golden world hashes,
`stages_pipeline_test.cpp` no-data hashes) and `worldgen-cli-tests-other` (`cli_golden_test.cpp` and
`cli_p1_generate_test.cpp` against `p0-worlds.txt`).
