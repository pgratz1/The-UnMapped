# P6-06a Ferry crossings and mark sizes: integration notes

Integrator, 2026-12-16. Branch `p6/06a-ferries` at 7a1afac3 (library 1e5194b7, independent tests 486171c5, the
P6-06 clang fix). Spec `docs/specs/p6-06a-ferries-and-mark-sizes.md` r1. Generator 0.50.0, schema 27, world report v9,
history report v23 unchanged. Built and run on `linux-gcc-release` only.

## Engine and reference

The test adapter `worldgen/tests/derive/p6_06a_api_impl.hpp` is bound (`UNMAPPED_P606A_API` defined in
`p6_06a_api.hpp` and `cli_ferries_test.cpp`). Its two guessed seams were replaced by real API: the hand-grid network
goes through the public `stages::derive_routes` on a `RoutesWorld` built from the port's grid inputs (region bounds,
borders, passes, settlements, sites, relations, region control, and the 142 and 147 events with participants and the
motive value by the compiled catalogue), and the search alone through `derive::trace_ferry`. No case skips or waits.

Compared cell by cell:

- Ferry world, seed 57 at 1024 with `worldgen/tests/data/ferry`: roads 7, 12, 20 and 23 are trace 4 (FE2),
  `roads_by_trace = 0/17/2/1/4`, `ferries = 4`, `ferry_cells = 27` (crossings of 3, 3, 9 and 12 cells; roads 7 and 12
  share one), and `p6_06a_ferries_reference.py check-world` gives 0 differences in `road` (232 rows) and in
  `land_mark` (651 marks).
- `check-world --cli` on shipped seeds 0 to 9 at 1024 and 0 to 9 at 512: 0 differences in both tables on all 20
  worlds; no trace-0 and no trace-4 row (FE1 on this sample).
- The nine ferry grids: the library's rows equal the golden's (the reference's) rows on every grid, the search gives
  the hand costs and the tie of `ferry-ties`, and `RoadIndex::from_rows` with the water span gives the golden's
  `ferry`, `crossing` and `width_at` lines.
- The readings the spec leaves open agree on both sides: leg B does not see leg A (2.3 says so); the search's land
  steps take no shared discount and pay `steep_factor` off P and the realm land only, earlier road cells not exempt
  (impl reading 7, test reading F-T1); A to W and W to B have no corner rule (impl table, F-T2). `selfcheck` of the
  reference: 0 failures.

### Differences found, and how each was settled

| # | Where | Difference | Side fixed | Why |
| --- | --- | --- | --- | --- |
| 1 | `-ferries-unit`, every ferry grid | the engine stopped with "a road path crosses regions 1 and 2, which share no border" on a path pair with no `region_border` row; the reference gives no works cells (P6-03 test reading T-5) | engine (`routes.cpp`, `add_works`) | P6-03 6.2: "the `region_border` row of (P_k, P_k+1) (either order; none when no row)". Proposed ruling L-F1 |
| 2 | `-ferries-unit`, grid `ferry-land` | the engine refused a 142 with one region ("fewer than two regions"); the reference traces it with P = (P_0) | engine (`routes.cpp`, `derive_routes`): only a 142 with no region is refused | P6-03 6.2 defines P = (P_0, ..., P_m) with no lower bound on m; history never writes m = 0 (P6-02 refuses a path of no border), so no world byte moves. Proposed ruling L-F2 |
| 3 | `-ferries` | the test asked the loader to accept `worldgen/tests/data/routes` as a whole data root; it holds only `derive/` | test: the case now checks that the root's `routes.toml` leaves `ferry_permille` absent | test error |
| 4 | `worldgen-cli-tests-ferries` | the test expected `bridges = 0` in the ferry world's report; `bridges` also counts river bridges (P6-03 16) | test: no road row of trace 1 to 3 holds a lake or sea cell (every wet road cell lies on a ferry crossing) | test error; the port's whole `[routes]` block already matched the report |
| 5 | `-routes` (P6-03) | corruption `W1-trace` set trace 4, which is a legal ferry code since 0.50.0 (W1 passes, W7 reports first) | test: trace 5 | spec 2.7 W1 |

Neither engine change moves a byte of any world that generated before: both paths ended in a fatal error.

## Proposed rulings

- **L-F1** A road path pair with no `region_border` row gives no works cells (P6-03 6.2 as written); the engine no
  longer treats it as a contract violation.
- **L-F2** A road event with one region is traced with P = (P_0); only a 142 with no region is a contract violation.

## Older tests (stale literals and pins)

Generator 0.50.0 and schema 27 where a test tracks the current build (`GENERATOR_SPEC` of the history adapters that
carry "no history change", the P6-06 adapter's gate, version and schema checks, `user_version`, the CLI version line,
"this build reads 27", the newer-version refusals now 28); report header v9 where a test reads the current report
(the P6-06 port's `REPORT_HEADER` stays its spec's v8, as P6-04a's stays v7); `SCHEMA_SPEC` 27 in the history
adapters; the `game/data` content hash (`e30a11fd...`, as `p3-01-data.txt`); the P6-05 adapter's tuning map with the
raid group (35 fields); P6-04a and P6-06 schema checks at their spec's value plus the later bumps; the identity
comparisons of P6-04a and P6-06 drop `table land_mark` and the report blocks `routes` (report v9) and `land_marks` (new
radii) on both sides (spec 9 for the table; the blocks change by this stage's own rules; their golden files do not move);
`cli_routes_test` knows the meta key `routes.ferry_permille` (7 extra lines before `[routes]`); the h12-v3 hashes of
`history_report_v3_test.cpp` from `p3_report_reference.py --version 0.50.0` (its 0.49.0 run reproduces the old
values).

## Goldens

| File | How | What moved |
| --- | --- | --- |
| `p4-04-markers.txt` | `p4_markers_reference.py --version 0.50.0 golden --inputs <eight worlds of this build>` | header, the overlay and overlay-scale3 hashes of the eight world cases (raid radii, youngest mark shown), `t2-markers table meta` |
| `p4-01-timeline.txt` | `p4_timeline_reference.py golden --inputs <report inputs stamped 0.50.0>` | the 35 fixtures' `table meta` lines only (L-M1; diffed) |
| `p4-05-browser.txt` | `p4_browser_reference.py --version 0.50.0 golden --inputs <same>` | header and `t3-browser table meta` only (L-M1; diffed) |
| `p3-07-report.txt` | `p3_report_reference.py --version 0.50.0 golden --inputs <same>` | none: identical to the test writer's file |
| `p6-02-roads.txt` | `p6_02_roads_reference.py golden --inputs ~/.cache/the-unmapped/out/p6-02/tests-r4/golden-in` | none: a real run gives the test writer's hand-edited file byte for byte (only `constant version` and `constant schema` differ from 0.49.0) |

The report inputs are `p3_report_reference.py --version 0.50.0 stamp-inputs` of the P6-06 report inputs (0.49.0
worlds; no history byte moves).

### Cause of the two unexplained goldens

- **p4-01-timeline (746 lines).** The test writer ran `p4_timeline_reference.py golden` without `--inputs`, so it read
  its default inputs, the 0.27.0 worlds of `p5-06-int`, while the committed file holds later worlds. With the stamped
  0.50.0 inputs only the fixtures' `table meta` lines move. No history byte moved.
- **p4-05-browser (crash in `pantheon_block`).** Also the invocation: without `--version` the reference serves
  0.42.0 with its default inputs, the 0.27.0 worlds, whose `god` rows have no title column (added at 0.30.0), so
  `g[4]` fails. With `--version 0.49.0 --inputs <the P6-06 report inputs>` it reproduces the committed 0.49.0 file
  exactly; no repair was needed.

## Identity

Shipped seeds 0 to 4 at 1024 against the 0.49.0 CLI (p6-06 build tree, its `game/data`): `hash --detail` differs only
in `file`, `table land_mark` and `table meta` (`schema` hashes the DDL, which is unchanged); both history reports
differ only in `generator_version`.

## Results (linux-gcc-release)

- Full default suite (`-LE slow`, 3 jobs; third run, the first two found and fixed the stale pins above): 167 of
  169 entries pass. `worldgen-tests-other` and `worldgen-cli-tests-other` fail only on the pinned P0 and P1 world
  hashes listed below, which validation records.
- `worldgen-tests-slow-ferries`: passes (84 s).
- `worldgen-tests-partition` and `worldgen-cli-tests-partition`: pass.
- Determinism lint: self-test 27 snippets, 0 failures; scan 269 C++ files, 0 findings.

## Left for validation

`p0-worlds.txt` (`cli_golden_test`), the empty and pattern hashes of `cli_p1_generate_test`, `db_determinism_test.cpp`
line 384 (five cases) and `stages_pipeline_test.cpp` lines 498 and 511; `p1-worlds.txt`, `p3-worlds.txt` and every
case's `markers.txt` and territory hashes through `world-hashes.sh expect`. The other slow suites, the other presets
and the target measurements of spec 7 (MS1 to MS5, FE1 on 200 worlds and at 2048) were not run here.
`p6_06a_ferries_reference.py golden --check` was not run (its 0.49.0 input worlds are gone); `-ferries-golden`
compares the engine against every line of the golden instead.
