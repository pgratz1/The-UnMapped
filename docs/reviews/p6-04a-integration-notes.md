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

## Round 2 (2026-12-15)

Lead rulings L-P11, L-P10, L-P10a, audit A1 and A2 (`~/.cache/the-unmapped/out/p6-04a/r2-rulings.md`). Merged
`p6/04a-r2-impl` (0ea84a13) and `p6/04a-r2-tests` (f9531e72) with `--no-ff`; generator 0.48.0, schema 25 unchanged.

### Merge and binding

- `game/data/derive/prizes.toml`: the one conflict was the two comment lines; the test writer's file is taken whole
  (same values on both sides: `lure_cells` 192, `lure_neighbours` 1, `ore` 500, `ore_lost` 900, `floor_item` 1).
- `p6_04a_api.hpp`: `UNMAPPED_P604A_R2` defined. The GUESS-R2 names (`PrizesTuning::lure_neighbours`,
  `::floor_item`, `SitesInput::region_borders`) match the engine; no adapter change.

### L-P10a in the engine (from the ruling text)

`sites_prizes.cpp`: `SOURCE_FALLEN_ARMS` = 16 (`sites.hpp`; `PRIZE_SOURCE_COUNT` stays 15, the sources 8.1 tries).
`lesser_for` appends 16 to a fallen fortress's sources only when it is the forced source, so it is never tried by 8.1
and has no yield draw; its row is item a/a by `weighted(draw(K_Z, 2, site, 16, 0), [1, 1])`, quality 1, `civ` the
town's `owner_civ`, `figure` 0, `source_event` the town's `ruin_event`. `w_town` is factored out of source 1 (capped
by `worth_max`, R2a-4). In `finish_prizes`, when the floor is on, no artifact or item row exists and step 1 found no
pair, the dungeon with origin fallen fortress (site kind 1 or ruin, a town, not held), goal none after 7.1 items 1
and 2 (R2a-1) and fewer than `lesser_max` lesser rows, of largest W-town (ties: smallest site), is rerun with source 16
forced: its row follows the dungeon's other lesser rows (R2a-2), goal and levels by the normal last pass;
`floor_applied` is set. Compared with the reference afterwards: no difference (below).

### Defects found, by side

- Engine: none in round 2's code.
- Older tests (integration's, left over from round 1, not validation-only): `cli_hash_test.cpp` (53 and 52 detail
  lines, indices +1 after `dungeon_prize`), `cli_report_test.cpp` (72 lines, `[layers]` at 68) and
  `db_writer_reader_test.cpp` (the "version above this build's" cases at 26, not 25: three places). Fixed.
- The `map::at` at `derive_prizes_p604a_unit_test.cpp:94` the engineer saw does not occur with the switch defined
  (the round-2 grids then fill `region_borders`); `-prizes-unit` passes.
- Content hash: the engine hashes the defaults of absent optional fields, as the test writer assumed (R2-6);
  `p3-01-data.txt` as the test writer recorded it holds (`-alliances` and `-prizes-golden` pass).

### Goldens

- `p4-04-markers.txt`: `p4_markers_reference.py --version 0.48.0 golden --inputs <dir>` with the eight world cases
  generated by this build as `world-hashes.sh` does (`r2-integ/marker-inputs`; the round-1 report inputs are stamped
  copies and cannot serve, since the marks reference needs real worlds). Two lines moved, both from the shipped values:
  `sample-42-1024 overlay 6000` and `overlay-scale3 6000` (its den changes under L-P11). No other line moved.
- `p6-04a-prizes.txt` (`golden --check`: same) and `p3-01-data.txt` as recorded by the test writer.
- Not recorded (validation-only): `p0-worlds.txt` and the CLI empty and test-pattern hashes, the pinned no-data
  hashes of `db_determinism_test.cpp` and `stages_pipeline_test.cpp`.

### Results

- `linux-gcc-release` full default suite: 156 of 158; `worldgen-tests-other` and `worldgen-cli-tests-other` fail only
  on the validation-only files above (`cli_golden_test`, `cli_p1_generate_test`, `db_determinism_test`,
  `stages_pipeline_test`). `-slow-prizes`, `-slow-sites` and `-slow-markers` pass (sample-42-1024: its relic is now carried to a neighbouring lair, no den).
- Lint 0 findings, self-test passes.
- `check-world --tuning shipped --cli`: 0 differences on 48 worlds (1024 seeds 0 to 39, 512 seeds 0 to 4, 2048 seeds
  0 and 1, 1024 seed 0 `--monster-pressure high`).
- Identity against 0.47.0 (1024 seeds 0 to 4): only `file`, `schema`, `table meta`, `dungeon`, `dungeon_prize` move
  (seed 3 also `derived_site`, `site_layout`, `event_site` for its den); invariant 2's rows and `land_mark` identical,
  both history reports identical but for `generator_version`.

1024 seeds 0 to 39, shipped tuning:

| Measure | Value |
| --- | --- |
| worlds with a carried relic | 9 (own region 2 worlds, neighbouring region 7 worlds) |
| dens | 23, in 17 worlds |
| floor step 1 (L-P10) | 0 worlds |
| floor step 2 (L-P10a) | 3 worlds (seed 0 at s111, seed 25 at s19, seed 36 at s46) |
| worlds with no artifact and no lesser item | 0 |

### For the as-built spec

- 8.2: source 16 "arms of the fallen" (L-P10a) and the floor's two steps (L-P10, L-P10a) with readings R2a-1 to R2a-4.
- 4.3: neighbouring lairs (L-P11), `lure_neighbours`; 10: the two optional fields and their absent-is-0 rule; 12.4:
  36 `prizes.*` keys and `prizes.floor_applied`; 15: the report line `floor_item`.
- The reader checks only that `floor_applied` is 1 when `floor_item` is 1; it does not recompute the floor
  (engineer's reading 6), so a world whose rows hold a floor item and whose meta says 0 passes. For the auditor.
