# P6-06a ferry crossings and mark sizes: test writer's notes

Spec: `docs/specs/p6-06a-ferries-and-mark-sizes.md` r1. Written from the spec alone, on the P6-06 base (generator 0.49.0,
schema 26); branch `p6/06a-impl` was not read.

## Files

- References: `p6_03_routes_reference.py` (the ferry behind `use_050()`: `ferry_search`, `split_ferry_path`,
  `trace_leg`, `ferry_road`, `ferry_of_row`, `crossing_cells`, `ferry_chain_problem`; W1, W7, W8, `[routes]` v9, draw
  pass 3a; `check-world` picks the rules by the world's version), `p6_05_land_marks_reference.py` (M6, M9, the raid
  group, 35 fields, youngest shown; `use_050()`), `p4_markers_reference.py --version 0.50.0` (the two above in the chain,
  the order (priority, larger year, larger id)), `p3_data_reference.py` (`kinds_050`, CURRENT 0.50.0),
  `p3_report_reference.py` (`STAMP_050`: 0.50.0, schema 27), `p6_02_roads_reference.py`, `p4_browser_reference.py`,
  `p4_timeline_reference.py` (version stamps), new `p6_06a_ferries_reference.py` (golden, identity, vectors, inputs,
  check-world, world, selfcheck).
- Data: `ferry_permille = 4000` in `game/data/derive/routes.toml`; the raid fields in every `marks.toml` (1, 4, 12; the
  marks root 1, 4, 5); the new root `worldgen/tests/data/ferry` (the shipped data, `bridge_cells = 0`); ferry grids in
  `worldgen/tests/data/routes/grids.txt`; marks grids `raid-dead`, `refuge-years`, `stack` and the changed expect rows of
  `raid-min`, e15 and e20 in `worldgen/tests/data/marks/grids.txt`.
- C++: adapter `worldgen/tests/derive/p6_06a_api.hpp` and `p6_06a_api_impl.hpp`, helpers `p6_06a_checks.hpp`; tests
  `derive_ferries_p606a_test.cpp`, `_unit_test.cpp`, `_golden_test.cpp` (with the slow suite `ferries-slow`),
  `_property_test.cpp`, `tools/worldgen-cli/tests/cli_ferries_test.cpp`; CTest entries as spec 9 names them. The ports
  `p6_03_checks.hpp` and `p6_05_checks.hpp` now follow the 0.50.0 rules unconditionally (no ferry search is ported; the
  ferry grids' rows come from the golden).
- Goldens: new `p6-06a-ferries.txt` and `p6-06a-identity.txt`; re-recorded `p6-03-routes.txt` (v9 `[routes]` lines),
  `p6-05-marks.txt`, `p3-01-data.txt`, `p3-07-report.txt`, and the version lines of `p6-02-roads.txt` (see "Goldens").

## Integration guesses (adapt `p6_06a_api_impl.hpp` only)

The spec spells `RoutesTuning::ferry_permille`, `Crossing::ferry`, `FerryCrossing`, `RoadIndex::ferry(id)` and
`from_rows(rows, n, water)`; the impl uses them as spelled. GUESS: `RoadIndex::from_rows` taking a
`std::span<const std::int64_t>` water (the stage's layer type may differ); `wr::trace_network` and
`wr::network_inputs_for_tests` (the network on a hand grid; P6-03's adapter had no such seam, so the grid rows were only
reference-checked); `wr::ferry_search` with a `SharedCells` mask and a `TraceResult{tier, cells, cost}`;
`p603api::cost_grid` and `p603api::land_rule` (P6-03's adapter helpers, if their names differ). Switch:
`UNMAPPED_P606A_API` in `p6_06a_api.hpp` and in `cli_ferries_test.cpp`. Every case that needs 0.50.0 starts with
`P606A_REQUIRE_INTEGRATED()`.

## Readings (where the spec allowed two meanings)

- F-T1: the search's land steps (A to A, B to B) use `step_cost(u, v, shared = false, steep)` with steep off P and off
  the realm land; earlier roads give no shared discount inside the search (2.2 names only SHARED_FERRY).
- F-T2: A to W and W to B have no corner rule (2.2 gives the water corner rule to W to W only); diagonals weigh 7.
- F-T3: W7 on a trace-4 chain with no water cell reports its last cell.
- F-T4: a leg is a P6-03 road on one body with the leg's two ends as its end cells, tiers 1 to 4 and smoothing; leg B
  does not see leg A's cells as earlier-road ground (2.3 traces them "as roads", and 2.4 marks cells after the row).
- F-T5: pass 3a sits under the Roads option; p is the position in the whole stored chain.
- F-T6: `width_at` is the largest width of the rows of kinds 1 to 3 that hold the cell outside their own crossing.
- F-T7: `crossing(cell)` is bridge when a row of trace 1 to 3 holds the cell and the cell is lake, sea or a river of
  class 3 or more; else ferry on a crossing cell; else the P6-03 rule (ford on a river cell).
- F-T8: the loader writes `ferry_permille` 0 when the field is absent, and the content hash follows the parsed values.
- F-T9: a road whose two ends lie on one body never ferries (2.1 "two different nonzero bodies"), so `ferry-land`
  stays trace 1.
- F-T10: the ferry is tried only for kinds 1 and 2 (sea routes and trails are untouched).
- F-T11: the schema refusal is checked on a copy with `meta.schema_version` and `user_version` 26.
- F-T12: the stack's shown mark at a year is the youngest in force; the half strength of P6-05 applies by its own age.

## Hand values (checked by hand before the reference ran; the reference agrees)

Shipped weights: flat land 5000 orthogonal, 7000 diagonal; beach factor 2.5 (12500); a water step L x fp = 5 x 4000 =
20000 (7 x 4000 = 28000 diagonal); SHARED_FERRY W to W at 650 per mille (13000).

1. `ferry-lake` (N 12, lake x 6 to 11 rows 2 to 7, island 8..9 x 4..5, towns (2,4) and (9,4)): land (2,4) to (5,4) 3 x
   5000 = 15000, (5,4) to (6,4) A to W, (6,4) to (7,4) W to W, (7,4) to (8,4) W to B: 3 x 20000, (8,4) to (9,4) 5000;
   80000. Chain x 2..9 on row 4, ferry (5,4) (6,4) (7,4) (8,4), trace 4.
2. `ferry-sea` (ocean x >= 6, island 9..10 x 5..6): 5000 + 5000 + 12500 (onto the beach (5,5)) + 4 x 20000 + 12500
   (off the beach (9,5)) = 115000; ferry (5,5) (6,5) (8,5) (9,5).
3. `ferry-twice`, road 2 from (2,5) to (9,5) after road 1 on row 4: on row 4 with SHARED_FERRY on (6,4) and (7,4):
   (2,5) to (5,4) 7000 + 5000 + 5000 = 17000, 20000, 13000, 20000, (8,4) to (9,5) 7000: 77000; on row 5 without a share
   15000 + 60000 + 5000 = 80000; row 4 without the share 84000. Road 2 rides road 1's crossing.
4. `ferry-ties` (rock at (5,4) and (6,4), island 8..9 x 3..5): rows 3 and 5 both cost (3,4) to (3,3) 5000 + 5 x 20000 +
   (8,3) to (9,4) 7000 = 112000; the tie at b is broken by the smaller predecessor index, (8,3) = 44 against (8,5) = 68,
   so the row-3 path wins; ferry (3,3) (4,3) (7,3) (8,3).
5. `ferry-shore-town`: town 1 on the shore cell (5,4): La = a, leg A is that one cell, cost 3 x 20000 + 5000 = 65000.
6. `ferry-none` (N 8): the lakes left and right of a river column whose cell shifts from x 4 to x 3 at row 4; (3,3) and
   (4,4) are lake cells diagonal to each other, and the corners (4,3) and (3,4) are river (water 1), so the water corner
   rule forbids the step and no W path joins the bodies: trace 0.
7. `ferry-off`, `ferry-bridge`, `ferry-land`: no field, trace 0; `bridge_cells` 2 reaches, trace 1 with 2 bridge cells;
   one body, trace 1.

Marks (3.1, 3.3; rad = min(max, base + isqrt(v div unit))): raid 1, 4, 12: dead 1 gives 1, 15 gives 2, 484 gives 12
(exactly the cap), 1007 gives 12; the marks root's cap 5 gives 5 for 1007; an overrun keeps might 7000: 2 + isqrt(70) =
10. Refuge 6, 25, 20: a 42 in 500 whose town stands to E 3000 stands 2500 years, 6 + isqrt(100) = 16; one in 1000
ruined in 1400, 400 years, 10; one ruined in its own year, max(1, 0) = 1, 6. The stack: raids in 100, 700 and 2188 on
one town; the youngest in force is shown (700 from 700, 2188 from 2188), at half strength from 1500 years of age.

## Goldens

- Recorded from references: `p6-06a-ferries.txt`, `p6-06a-identity.txt` (from 0.49.0 worlds: shipped 0 and 1 at 1024,
  `roads-sea` 8 at 512), `p6-03-routes.txt`, `p6-05-marks.txt` (their 0.45.0 and 0.47.0 constant lines kept),
  `p3-01-data.txt`, `p3-07-report.txt`. `p4-01-timeline.txt` holds no version line and must not move; its reference,
  run with the stamped report inputs, gave 746 different lines, so the file was restored and the run is not trusted
  (to trace at integration with 0.50.0 inputs). `p4-05-browser.txt` (only its header comment names 0.49.0) could not be
  re-recorded: `p4_browser_reference.py golden` stops with an IndexError in `p5_08_pantheon_reference.pantheon_block`
  (`g[4]`), at 0.49.0 and on the committed HEAD alike, so the defect predates P6-06a.
- `p6-02-roads.txt`: only its `constant version` and `constant schema` lines move (L-M1); the reference writes its world
  cases only from `--inputs` replay worlds, so the case lines were kept from the committed file and the two constants
  taken from the reference's output.
- Left for integration: `p4-04-markers.txt` and every case's `markers.txt` (the reference is ready at 0.50.0 and needs
  0.50.0 inputs); C++ literals of older tests: report v8 headers (`inspect_report_test`, `p0_04_reference`, `p1_07`,
  `cli_geography`, `cli_marks_test`, the P6-06 checks), version 0.49.0 and schema 26 checks, and the older identity
  tests' `table land_mark` lines (spec 9).
- Left for validation: `p0-`, `p1-`, `p3-worlds.txt` and the pinned hashes.
- The P6-03 and P6-05 port-based tests now hold the 0.50.0 rules; against a 0.49.0 engine their stored-row comparisons
  fail on M6 and M9 rows until integration. More broadly, on this branch every test that generates a world from
  `game/data` fails on the 0.49.0 engine, whose loader refuses `ferry_permille` and the raid fields (expected; it
  passes once the engine reads them).

## Run on this branch (linux-gcc-release, 0.49.0 engine)

`-ferries`, `-ferries-unit`, `-ferries-golden`, `-ferries-property` (its world case waits for integration),
`worldgen-cli-tests-ferries` and both partition checks pass; `-routes-unit` and `-marks-unit` pass; `-routes-golden` and
`-marks-golden` pass but for their world cases (refused data, above). The golden test runs the ports against every
grid, reader, `[routes]`, draw, ferry, cell, radius and stack line of `p6-06a-ferries.txt`.

## check-world

`p6_06a_ferries_reference.py check-world` on 0.49.0 worlds (shipped seeds 0 and 3 at 512, with the 0.49.0 CLI): roads
and land marks 0 differences each, under the old rules picked from the world's version. Two fixes on the way: the
P6-05 check drops the raid fields from a 0.50.0 data root's tuning under the 0.47.0 rules, and the P6-03 check accepts
the report headers v4 to v8 before 0.50.0. FE2 is reproduced by the golden's world case: seed 57 at 1024 replayed with
the `ferry` root gives roads 7, 12, 20 and 23 at trace 4 (`roads_by_trace = 0/17/2/1/4`, crossings of 3, 3, 9 and 12
cells, 27 in all; roads 7 and 12 share one crossing).

## Spec gaps

- G1: `ferry-none` asks for "bodies split by a river corner pinch". River cells are land (water 1) and cannot split
  bodies; the grid is two lakes meeting at a diagonal whose corners are river cells.
- G2: `ROUTE_FERRY` (58, 34, 16) is the same triple as `ROUTE_ROAD_EDGE`; a crossing's dashes cannot be told from a
  road's case by colour, and a CLI pixel test must stay 2 cells clear of road land.
- G3: the spec does not say whether the legs see each other (F-T4) or earlier roads' discount inside the search (F-T1).
- G4: 2.7 gives `from_rows` an "optional water span" without its type.

## r2: drawing that can be seen (spec section 15)

Written from spec r2, sections 2.9, 4, 6 (invariant 5), 9 and 15, without reading the engineer's r2 work.

### Files

- References. `p6_05_land_marks_reference.py` holds the one implementation of 15.1 (`luma`, `blend`, `land_mark_pixel`,
  `shown_land_marks`, `draw_land_marks` under `use_050`, which also sets `MARK_COLOUR[8]` to (40, 10, 55); the P6-05
  rules keep 6/3 and (90, 20, 90)); `p4_markers_reference.py` calls it for 0.50.0 (its own fast form stays for older
  versions). `p6_03_routes_reference.py` holds 15.2 and 15.3 (`ferry_dash_positions`, `crossing_of_cells`,
  `ferry_dash_cells`, pass 3a and pass 1 of `draw_routes`); `ROUTE_FERRY` is gone. Both have a `parse_canvases`,
  `canvas_lines` and `canvas_selfcheck` for the hand cases. `p6_06a_ferries_reference.py`: the constants of 15.1, no
  `constant route_ferry`, the `dashes`, `pixel` and `canvas` lines, and `selfcheck` runs both canvas self-checks and
  the dash examples.
- Hand cases (15.6) as `canvas` blocks at the end of `worldgen/tests/data/marks/grids.txt` (a to h) and
  `worldgen/tests/data/routes/grids.txt` (`strait` with m = 1, 2, 3, 5, 9, 12, 14; `old-ferry`, `old-ferry-off`,
  `old-ferry-force`). Every ring set, shown mark, pixel and dash was worked out by hand (arithmetic in the files'
  comments) before the reference ran; the reference agreed on the first run. The grid parsers (Python and C++) stop at
  the first `canvas` line.
- C++: the ports `p6_05_checks.hpp` (`land_mark_pixel`, `shown_land_marks`, `draw_land_marks` by 15.1, `parse_canvases`,
  `canvas_lines`) and `p6_03_checks.hpp` (`ferry_dash_positions`, `crossing_of_cells`, `ferry_dash_cells`, pass 3a and
  1 by 15.2 and 15.3, `parse_canvases`, `canvas_lines`; `ROUTE_FERRY` removed); the switch header
  `worldgen/tests/p6_06a_r2_switch.hpp` (`UNMAPPED_P606A_R2_API`, `P606A_REQUIRE_R2()`); the adapter functions
  `engine_shown_land_marks` and `engine_land_mark_pixel` in `p6_06a_api.hpp` (the real API only behind the switch).
  New cases in `derive_ferries_p606a_unit_test.cpp` (canvases by hand, pixel rule by hand, dash table and shape) and
  `derive_ferries_p606a_golden_test.cpp` (constants, dash, pixel and canvas lines; the library against them behind the
  switch); the P6-05 hand-pixel case of `derive_marks_p605_unit_test.cpp` takes the r2 weights and a ring pixel.
- Behind `P606A_REQUIRE_R2()` (they compare the library's drawing with an r2 port or golden): the library halves of the
  new r2 cases, `derive_marks_p605_unit_test` (engine part), `derive_marks_p605_test` (draw on a world),
  `derive_ferries_p606a_test` (ferry world drawing, stack drawing), `cli_marks_test` (render), `cli_ferries_test`
  (render; rewritten for the cased dashes), and `markers_support.hpp`'s `check_overlays` (the P4-04 overlays).
  Integration: uncomment `#define UNMAPPED_P606A_R2_API 1` in the switch header.
- Not mine: `worldgen/tests/p6_06a_engineer_test.cpp` (the engineer's, uses `wi::ROUTE_FERRY` and p mod 4 < 2).

### Readings (r2)

- R2-1: "old" is `year - mark.year >= OLD_RUIN_YEARS` for fill and ring alike (as P6-05 14.1).
- R2-2: 15.6 (d) "no ring on the border column or row" is read through the definition of 15.1: a neighbour off the map
  counts as covered, so a border cell is never a ring by its off-map side, but it is a ring where the disc's own edge
  meets the border from inside (its neighbour along the border is uncovered): (0,3), (0,7), (3,0), (9,0) in canvas d.
- R2-3: `land_mark_pixel(…, ring = true)` applies the ring branch as written for any kind; `shown_land_marks` never sets
  a ring on kind 8 or radius 0 or 1, so that combination is not tested.
- R2-4: `c × 8 div 16` and `c + (255 − c) × 8 div 16` are evaluated left to right on integers.
- R2-5: a neighbour's cover is the point mark's disc only, so an ocean cell inside the disc counts as covered (no ring
  along a shore, as 15.1 says) and a cell where another mark is shown counts as covered when the disc holds it.
- R2-6: the crossing a drawing uses is read from the water layer: the trace-4 chain's lake and sea cells (water ≥ 2) in
  chain order. 2.3 makes the chain leg A, one water run, leg B, and a leg holds no lake or sea cell.
- R2-7: pass 3a: a neighbour with `water` ≠ 0 (rivers included) takes `ROUTE_BRIDGE_EDGE`.
- R2-8: pass 1 keeps P6-03's cased rule with `ROUTE_OLD_ROAD_EDGE` as case and bridge case; the old crossing's dash
  cells are wet, so their dry and wet neighbours both take it ("alike"); the no-case set is the listed cells and every
  crossing cell of the old ferries, so no old leg's case falls on a crossing gap either.
- R2-9: the dash list holds a cell once when two rows share a crossing (roads 7 and 12 of the ferry world).
- R2-10: the routes canvases are square, since the chain code reads an n × n map.

### Goldens (r2)

Input worlds (0.50.0, from the `linux-gcc-release` CLI built from this branch, kept for the next agent):
`~/.cache/the-unmapped/out/p6-06a/tests-r2/in/` (made by `~/.cache/the-unmapped/out/p6-06a/tests-r2/inputs.sh`: the
eight P4-04 world cases, `marks-small-0..4-512` on the sites-small root under `tests-r2/roots/`, `shipped-0-1024`,
`shipped-1-1024`, `shipped-57-1024`). From the repository root:

```
I=~/.cache/the-unmapped/out/p6-06a/tests-r2/in
python3 -B worldgen/tests/reference/p6_06a_ferries_reference.py golden --inputs $I
python3 -B worldgen/tests/reference/p6_05_land_marks_reference.py golden --inputs $I          # 0.50.0 rules (default)
python3 -B worldgen/tests/reference/p4_markers_reference.py --version 0.50.0 golden --inputs $I
python3 -B worldgen/tests/reference/p6_03_routes_reference.py golden --check                   # its own 0.44.0 inputs
python3 -B worldgen/tests/reference/p6_06a_ferries_reference.py selfcheck                     # hand canvases, dashes
```

- r1 proof first: `p6_06a_ferries_reference.py golden --check --inputs $I` run from a `git archive` of the r1 head
  (40ec8194; `~/.cache/the-unmapped/out/p6-06a/tests-r2/r1tree`) says `same`: the committed r1 file reproduces from
  0.50.0 inputs.
- Lines moved, old against new: `p6-06a-ferries.txt` the header, `constant route_ferry` removed, five `constant mark_*`
  lines added, the `draw` lines of the five ferry grids that hold a ferry (10), the two later `draw` lines of the ferry
  world, the 8 `stack canvas` lines, and new `dashes m` (40), `pixel` (256) and `canvas` lines (50: 8 mark canvases x 4,
  4 ferry canvases x 2 with 10 `crossing` lines); `p6-05-marks.txt` `code colour 8` and the 6 `landmarks canvas` lines
  (no `groups canvas` line moves); `p4-04-markers.txt` every `overlay` and `overlay-scale3` line of the eight world
  cases (29) and nothing else; `p6-03-routes.txt` does not move (`golden --check`: same).

### Run (linux-gcc-release, before the r2 library)

Full default suite (`-LE slow`, 3 jobs): 167 of 169 pass; `worldgen-tests-other` and `worldgen-cli-tests-other` fail
only on the pinned P0 and P1 world hashes that integration left for validation. The ports pass every new golden and
hand case; every library comparison with the r2 drawing returns with a MESSAGE until `UNMAPPED_P606A_R2_API` is
defined. After the merge: define it, run `-ferries*`, `-marks*`, `-markers`, `worldgen-cli-tests-ferries` and `-marks`,
and re-record the `markers.txt` hashes of `world-hashes.sh` (validation). Open: the viewer's checks of 15.5 (R6, L0 to
L4, M1, Z8) are the viewer engineer's; `p6_06a_engineer_test.cpp` still uses `wi::ROUTE_FERRY` and the r1 dash rule.
