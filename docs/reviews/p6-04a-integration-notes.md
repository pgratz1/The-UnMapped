# P6-04a Dungeon prizes: integration notes

Integrator, 2026-12-14. Branch `p6/04a-dungeon-prizes`: `p6/04a-impl` (c3e36ab5) and `p6/04a-tests` (207f820a) merged
with `--no-ff` (134955d4, 55a563df), both clean. Generator 0.48.0, schema 25, world report v7 (lead ruling L-P1).

## Differences between the implementation and the reference

Each was decided from the spec and fixed on the side that was wrong.

| # | Where seen | Difference | Side | Fix |
| --- | --- | --- | --- | --- |
| 1 | `check-world`, 7 of 28 worlds (1024 seeds 6, 8, 9, 18, 19; 512 seed 4; 2048 seed 0), 4 lines each | The engine wrote no kind-1 laid prize row for an artifact that P6-04 8.3 item 1 places in a dungeon but that does not qualify (state 3 hoarded by the dungeon's monster, state 5 at its resting place, state 6 at an open temple); the reference did | implementation (L-P7, tests' R-6, engineer's reading 2 not carried through) | `plan_prizes` collects `PrizePlan::laid_other` (smallest site, L-P8); `finish_prizes` writes them as laid rows; P2 holds a qualifying artifact to exactly one row and any other to at most one (its row is checked by P4) |
| 2 | `worldgen-tests-prizes-golden`, report line | `lost_artifacts` counted every kind-1 row, so the rows of (1) made it larger than the reference's count of qualifying artifacts (spec 15: lost relics) | implementation | `sites_report.cpp` counts kind-1 rows whose artifact qualifies (4.1, reading `prizes.ended_temple_relics` from meta, L-P9) |
| 3 | `worldgen-tests-prizes`, corrupt copy P2 | The test took the first kind-1 row as a qualifying artifact; after (1) it may be a laid row of another state, which the reader rightly takes to P4 | test | takes a carried or denned row (subkinds 2 and 3 always qualify) |
| 4 | `worldgen-tests-prizes` S1 and P6-04's S1-kind | Kind 16 put on the first derived row: the test expected that row named; engine and reference both name the next row (the kind 11 to 15 row after a den) | test (engine and reference agree; the spec's "every kind-16 id above every kind 11 to 15 id" names no row) | want `s<first + 1>`; listed below as a reading |

No reference defect was found: after (1) and (2) every remaining difference was in a test or an older adapter.

## Test adapter

`UNMAPPED_P604A_API` is defined in `p6_04a_api.hpp` and `cli_prizes_test.cpp`. `engine_grid_lines` is bound: it parses
`worldgen/tests/data/prizes/grids.txt`, builds a `SitesInput` and runs `derive_sites` with `prizes_fields()` tuning.
The engine gives no tenant, source or report lines for a grid, so the unit test compares only the golden lines whose
head is in `grid_engine_heads()` (`L`, `den`, `den_fallbacks`, `lost`, `dungeon`, `prize`, `link`); a test change.

## Older tests at 0.48.0

- Version, schema and page constants: 0.47.0 to 0.48.0, 24 to 25, DDL 47 to 48 (header 48 to 49), 61 to 62 pages
  (253,952 bytes), table lists and `[tables]` texts gain `dungeon_prize` after `dungeon` (index shifts in
  `inspect_hashes_test.cpp`), report v6 to v7, `p0_04_reference.hpp` gains `DDL_DUNGEON_PRIZE`, the `game/data`
  content hash in `history_alliances_data_test.cpp`, `--version` text.
- `p6_03_api.hpp`, `p6_04_api.hpp`, `p6_05_api.hpp`, `cli_routes_test.cpp`, `cli_sites_test.cpp`,
  `cli_marks_test.cpp`, the fa_01 and fa_03 adapters accept 0.48.0.
- P6-04's tests on 0.48.0 worlds (L-P6): `p604_rows()` in `p6_04_checks.hpp` keeps the rows of invariant 2 (no den,
  no den layout row, links 1 to 3 at non-den sites); the stored rows, the grid engine rows, `SiteIndex` link queries and
  the golden world cases compare those. P6-04's dungeon rows are not compared at 0.48.0 (they carry P6-04a's goals and
  levels; P6-04a's golden and `check-world` cover them), the port's first error on corrupt copies is skipped (it does
  not know kind 16, link 4 or lesser goals; the engine reader is still held to `want`), and the report test compares
  P6-04's lines up to `resting_artifacts`. `engine_has_prizes()` gates all of it. P6-04's reference port was not
  taught kind 16 and link 4: the C++ tests no longer need it, and P6-04a's reference derives the full tables.
- Identity filters (`cli_p1_07_identity_test`, `cli_sites_test` `detail_of`, P6-04 identity) leave out
  `table dungeon_prize` with the other derived tables. `p6-04-identity.txt` therefore did not move. `p6-05-identity.txt`
  is read by no C++ test (only by its reference) and was left as recorded.

## Goldens re-recorded (L-M1), each from its reference

| Golden | Command | Lines moved |
| --- | --- | --- |
| `p3-01-data.txt` | `p3_data_reference.py golden` (new `kinds_048()`: derive gains `prizes`) | 3 content hashes (`game/data`, geo, geo-small); `--version 0.47.0` reproduces the old file |
| `p3-07-report.txt` | `p3_report_reference.py --version 0.48.0 golden` (`STAMP_048`, DDL gains `dungeon_prize`) | header, `table meta` 34, new `table dungeon_prize` 34, whole-report hashes 46 full and 47 summary; stats unchanged |
| `p6-02-roads.txt` | `p6_02_roads_reference.py` with `STAMP_048` (VERSION, SCHEMA 25, 62 pages, 165 streams) | the 4 constant lines |
| `p4-01-timeline.txt` | `p4_timeline_reference.py golden` (default `use_version("0.48.0")`) | header, `table meta` 36, new `table dungeon_prize` 36 |
| `p4-05-browser.txt` | `p4_browser_reference.py --version 0.48.0 golden` | header, `table meta`, new `table dungeon_prize` |
| `p4-04-markers.txt` | `p4_markers_reference.py --version 0.48.0 golden` (new `v048()`, `den_site_rows`, `draw_dens`: glyph 33 from the P6-04a reference) | header, T2 `table meta` and new `table dungeon_prize`, the overlay hashes of `geo-seed-42-512` and `sample-42-1024` (the two input worlds that hold a den) |

## Readings applied

- R-I1 (S1 with a den out of order): the first error names the first kind 11 to 15 row that follows a den, not the den
  (engine and reference agree; the spec names no row).
- R-I2 (`lost_artifacts`): counts qualifying artifacts only (4.1), whatever the subkind; laid rows of other states
  (L-P7) are prizes but not lost relics.
- Engine reading kept and matched by the reference: a tomb's level adds 1 for a lesser goal (literal reading of 9).

Stream 165 (L-P1) is appended last: the stream counts (164 to 165) and the offsets from the end in
`stages_regions_names_test.cpp` and `history_conflict_data_test.cpp` grow by one; `STREAMS_SPEC` of the adapters that
follow the current generator (`p6_02_api.hpp`, `fa_04_api.hpp`, `fa_04a_api.hpp`, `fa_05_api.hpp`) is 165, while
`p6_04_api.hpp` and `p6_05_api.hpp` keep their specs' 164. The table created last is `dungeon_prize` (after
`land_mark`), so `stages_biomes_golden_test.cpp`'s creation-order list ends with it and `cli_passes_test.cpp`'s
`hash --detail` indices move by one; `markers_glyph_test.cpp`'s first undefined glyph is 34. The `h12-v3` hashes of
`history_report_v3_test.cpp` come from `p3_report_reference.py --version 0.48.0` (fixture, the test's SQL, report);
the summary hash equals the C++ one.

## Results

- `check-world` (`p6_04a_prizes_reference.py check-world --tuning shipped --cli`): 0 differences on 28 worlds (1024
  seeds 0 to 19, 512 seeds 0 to 4, 2048 seeds 0 and 1, 1024 seed 0 `--monster-pressure high`), 13 of them with dens.
- Identity against 0.47.0 (1024 seeds 0 to 4): only `file`, `schema`, `table meta`, `table dungeon` and
  `table dungeon_prize` move, and on seed 3 (one den) also `derived_site`, `site_layout` and `event_site`; the rows of
  invariant 2 and `land_mark` are identical, both history reports identical but for `generator_version`.
- `linux-gcc-release` full default suite (second run): 155 of 158, then `-orders-golden` fixed and rerun; the two
  `-other` entries below remain. Partition checks pass. `-slow-prizes`, `-slow-sites`, `-slow-marks` pass.
  Lint: 0 findings, self-test passes.

## Still failing, not the integrator's

Validation records after the cross-preset compare: `p0-worlds.txt` (`cli_golden_test`, `cli_p1_generate_test`, the
empty and test-pattern hashes), the pinned no-data hashes of `db_determinism_test.cpp` and `stages_pipeline_test.cpp`.
These fail `worldgen-tests-other` and `worldgen-cli-tests-other`.

## For the as-built spec

- P2: a laid row covers every holding state P6-04 8.3 item 1 places in a dungeon (L-P7); P2 holds qualifying
  artifacts to exactly one row and others to at most one.
- 15: `lost_artifacts` counts qualifying artifacts (R-I2).
- 14, S1: say which row is named (R-I1).
- 12.4: every `derive.prizes` field is a `prizes.*` meta key (L-P9).
- Invariant 2 as L-P6; L-P2 (link 4 at a history lair); P6-04 25 item 10 superseded (L-P3).
