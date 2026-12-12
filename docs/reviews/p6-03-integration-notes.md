# P6-03 integration notes

Generator 0.45.0, schema 22, world report v4, 162 streams. Branch `p6/03-road-network`, with `p6/03-impl` and `p6/03-tests` merged in (d2f3966b). This round makes the tree build with the tests switched on and brings the default suites on `linux-gcc-release` and `linux-clang-release` to green, except for the entries that fail only on golden values. No golden file and no Python reference was edited. The gdext viewer was not built: it still uses the link API removed by spec 17.1, which is the viewer engineer's part D.

## Lead rulings

- **L-N1** Tier 1 does not read `walk_area`. A step is allowed onto a land cell when the region and corner rules hold and either:
  - the cell is a works or end cell, or
  - the raw grade is at most `grade_max_permille`.

  Trails are tier 1 too.
- **L-N2** `trails_untraced` is stored in `meta` as `routes.trails_untraced`, and the report reads it from there.
- **L-N3** The tuning kind `derive` is required.
- **L-N4** A long detour that comes from the recorded-regions constraint is accepted as history's route. This is the case when the straight line crosses a closed border.

The implementation already follows L-N1 to L-N3 (bf8011a7). L-N4 needs no code.

## Readings made in integration

- **N-1 The adapter.** `worldgen/tests/derive/p6_03_api_impl.hpp` is mapped to the real API:
  - `build_cost_grid` takes int64 layers and the port's wander key.
  - `LandRule` takes `idx` indexed by region id (-1 outside P), `boxed` with `x0`, `y0`, `x1`, `y1`, and the works and end cells ascending.
  - `SharedCells{&mask, 0xFF}`: every non-zero cell of the port's 0/1 vector counts.
  - `RouteInputs` takes the borders with `walk_pairs > 0` as ascending `(min, max)` pairs. Its `road_ends` hold only rows of kinds 1 and 2, min first, ascending and without repeats.
  - `data_messages` returns the loader's messages only. `routes_costs` is a named check of the kind's schema (`kinds_roads.cpp`), so the loader already reports it. There is no `check_routes_data`.
  - `index_*`, `engine_draw` and `engine_draw_rows` use `RoadIndex` and `draw_routes` as built.
  - `UNMAPPED_P603_API` is defined in `p6_03_api.hpp` and in `cli_routes_test.cpp`.
- **N-2 Library seam.** `RoadIndex::from_rows(std::vector<RoadRow>, std::int32_t n)` is the canvas seam that 24.2 item 11 needs.
  - It takes rows already checked, in id order, and holds no water or river layer, so `crossing()` gives `none`.
  - `RoadIndex::load` now builds its index through it. The rows, the per-cell index and the water and river copies are the same as before, so no output changed.
- **N-3 Data roots.** The kind `derive` was added in two shared places, which covers every root the tests build:
  - `DIRECTORIES` of `p3_01_history_fixture.hpp` (`add_to` and `copy_to`, from the `geo` fixture, which holds `derive/routes.toml`);
  - `geography_directories()` of `p3_01_history_support.hpp` (from `game/data/derive`).
- **N-4 L-N1 in the C++ port.** `p6_03_checks.hpp` now follows L-N1 in two places:
  - `trace_land` at tier 1: a step is allowed for a works or end cell or a grade of at most `grade_max_permille`, with no steep factor;
  - invariant 4: a tier-1 step is "steep" only by grade.

  Tiers 2 and 3 keep 6.2's soundness (walk area and grade) for the steep factor. With this change `-routes-property-a` and `-b` pass: the implementation equals the port's network row for row on `roads-small` and shipped seeds 0 to 9 at 512. Every hand grid, vector, reader and canvas line of the golden file still matches. The Python reference is unchanged; see the test writer's list below.
- **N-5 Test-port errors fixed:**
  - W2-blob: `points || x'00'` gives TEXT, which the STRICT table refuses. The test now uses `unhex(hex(points) || '00')`.
  - `--until history`: spec 3 says the schema-22 table exists in every world and stays empty. The test now accepts an empty table, not only an absent one.
- **N-6 Harnesses.** The `cli_markers_test.cpp` expected image draws `draw_routes` before `draw_markers`, as the CLI does (17.2).
- **N-7 Identity tests:**
  - `cli_p1_07_identity_test.cpp` leaves out the new `table road` line and compares only the prefix of the `schema` line, which moves with the new table. Every layer and every kept table still equals the 0.39.0 file.
  - `p6_01_followups_property_test.cpp` (I1) drops the schema line from its kept set: 35 lines, 36 before.
- **N-8 Older literals.** These were brought to 0.45.0:
  - version and schema: 0.45.0, schema 22, "this build reads 22", the above-version cases now 23, `GENERATOR_SPEC`, `SCHEMA_SPEC` and `STREAMS_SPEC` in the history adapters, and the guards of `fa_01_api.hpp` and `fa_03_api.hpp` that accept 0.45.0;
  - counts: stream count 162 (and every offset from the end +1), kinds 13 (`derive` at index 4), DDL 42, tables 42 or 43, schema rows 51, empty world 56 pages and 229,376 bytes;
  - lists and texts: `meta.stages` and the stage lists with `routes`, the `road` table in table lists and `[tables]` texts, the report header v4, and the line indices after `road`;
  - harnesses: `cli_history_test` compares the default run with `--until routes`, and `p0_04_reference.hpp` gains `DDL_ROAD` (spec text) and the empty `road` hash (16 columns).
- **N-9 History identity holds.** Shipped seeds 0 and 1 at 1024 (`linux-clang-release`) match `p6-03-identity.txt` line for line (59 lines each) once `file`, `schema`, `table meta` and `table road` are left out. `cli_p1_07_identity` passes.

## Defects fixed in the implementation

None. The only library change is the seam of N-2, which changes no output.

## Open reading for the lead

- **R-1 W6, the row a missing 142 or 147 is reported at.** Spec 15 gives `rows out of order at r<id>` but names no row.
  - The implementation (impl reading I-2) reports it at the first trail row once an opening is still uncovered.
  - The port and reference (T-7) report it at `r<rows + 1>`.

  Both readings leave the generated bytes the same. The implementation is kept, and `-routes` fails one case: W6-missing, `r10` against `r52`. If the lead takes I-2, the reference's `road_table_problem` and the port's (`p6_03_checks.hpp` line 920) need the extra check. If the lead takes T-7, `route_checks.cpp` lines 219 to 221 are removed. Spec 15 should then name the row either way.

## What still fails, per entry (both presets the same: 126 of 138 pass)

| Entry | Cause |
| --- | --- |
| `worldgen-tests-routes` | R-1 (W6-missing, two checks) |
| `worldgen-tests-routes-golden` | `p6-03-routes.txt` world cases `roads-small-0` to `-4`, `roads-sea-8`: rows hash, `[routes]` lines and draw hashes differ only by L-N1. The properties pass on the same worlds with the port at L-N1 |
| `worldgen-tests-history-report` | `p3-07-report.txt`: fixture tables (`road` added, 42 tables), report hashes (the history report prints `generator_version`), and the literals of `history_report_v3_test.cpp` lines 316 and 317 |
| `worldgen-tests-timeline` | `p4-01-timeline.txt`: table counts and hashes, `meta` |
| `worldgen-tests-markers` | `p4-04-markers.txt`: M(Y) dumps without the links, overlay hashes with routes, and the `markers_fixture` table hashes |
| `worldgen-tests-browser` | `p4-05-browser.txt`: tables and report hashes |
| `worldgen-tests-relations` | `p5-03-relations.txt` report hashes (H15 and the world cases; version in the report) |
| `worldgen-tests-alliances` | the content hash literal of `game/data` in `history_alliances_data_test.cpp` line 342 (new kind) |
| `worldgen-tests-roads` | `p6-02-roads.txt` constants: version 0.44.0, schema 21, streams 161, pages 55 (L-M1) |
| `worldgen-tests-other` | `p3-01-data.txt` (`game/data` hash), the empty-world hashes of `db_determinism_test.cpp`, and the literals of `stages_pipeline_test.cpp` lines 498 and 511 (validation's) |
| `worldgen-cli-tests-history-settings` | `p3-01-data.txt` (`game/data` hash), which also feeds the expected meta hash and report |
| `worldgen-cli-tests-other` | `p0-worlds.txt` (`cli_golden`, `cli_p1_generate`) and the history report hashes of `p3-07-report.txt` (`cli_history_report`) |

Not run: the slow suites, the debug and asan presets, and the extension (out of scope).

## For the test writer: references to amend and goldens to re-record

1. **`p6_03_routes_reference.py`: L-N1 at tier 1.** In the search's move rule (and in invariant 4 of `check-world`), tier 1 allows a step when v is a works or end cell or `g_raw(u, v) <= grade_max_permille`, without `walk_area`. The cost then has no steep factor. Tiers 2 and 3 are unchanged. The C++ port already does this (N-4: `trace_land`, and invariant 4 at `p6_03_checks.hpp` line 1184). Then:
   - re-record `p6-03-routes.txt` (world cases, shipped 0 and 1 at 1024 included);
   - run `check-world` on shipped seeds 10 to 29 at 1024 and 0 to 9 at 512.
2. **`trails_untraced` from `meta` (L-N2).** The reference's `[routes]` and `check-world --cli` should read `meta.routes.trails_untraced`, not recompute the count with the shipped tuning.
3. **R-1.** Once the lead rules, align `road_table_problem` in the reference and the port.
4. **`p3_data_reference.py`.** It needs the kind `derive` and stream 162. Then re-record:
   - `p3-01-data.txt` (the content hash of `game/data`, now `08161f1a…26d9`);
   - the literal in `history_alliances_data_test.cpp` line 342.
5. **Version-only re-records (L-M1),** with the version constants at 0.45.0 and schema 22, from their references:
   - `p3-07-report.txt` (and the literals of `history_report_v3_test.cpp` lines 316 and 317);
   - `p4-01-timeline.txt` (with the `road` table);
   - `p4-05-browser.txt`;
   - `p5-03-relations.txt` (report hashes);
   - `p6-02-roads.txt` (constants: version, schema 22, streams 162, pages 56).
6. **`p4-04-markers.txt`.** Re-record from `p4_markers_reference.py --version 0.45.0`, which drops the links and draws 17.4 (spec 24.3, 25).
7. **Validation's goldens:**
   - `p0-worlds.txt`;
   - `db_determinism_test.cpp`'s empty-world hashes;
   - `stages_pipeline_test.cpp` lines 498 and 511;
   - `p1-worlds.txt` and `p3-worlds.txt`, after the cross-preset compare.

## Verification

- `linux-gcc-release` and `linux-clang-release` default suites: 126 of 138 pass on each. The 12 that fail are listed above, identical on both, with no crash or timeout.
- Lint: 0 findings (235 C++ files).
- Six build-and-test rounds. Logs are in `~/.cache/the-unmapped/out/p6-03/integ/`.
