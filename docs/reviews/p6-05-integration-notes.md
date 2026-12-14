# P6-05 integration notes

Integration of the implementation (`p6/05-impl`) and the independent tests (`p6/05-tests`) on `p6/05-land-marks`, generator 0.47.0, schema 24, world report v6 (history report v23 and 164 streams unchanged). Read with `p6-05-impl-notes.md` and `p6-05-tests-notes.md`.

## Lead rulings applied

- L-K1: 32 `marks.*` meta keys (spec 9.3's "29" is a slip). The tests already expected 32; nothing to change.
- L-K2: untinted water is `region` layer 0; lakes inside a region are tinted and count as land for `covered_land_permille`. This replaces the tests' reading R-6 (water layer 0); see "Defects fixed in the reference".
- L-K3: E is the history's end year as meta gives it. Already so on both sides.
- L-K4: blight strength outside 1 to 3, a ruin with no ruin event, a kind-7 site with no god and a battle with no battlefield are fatal. Already so on both sides (the reference's `check-world` and the reader checks agree on every world below).
- L-K5: `SiteIndex::settlement_cell` is public API; the tests use it through the adapter.
- L-K6: no test of audit advisory A5.

## Adapter binding (step 1)

`worldgen/tests/derive/p6_05_api_impl.hpp`: `engine_isqrt` is `worldgen::marks::isqrt_i64`; `engine_meta_tuning` is `marks_tuning_from_meta` over `WorldReader::meta` and gives no tuning when `bad_key` is set; `BURIAL_CLEAR` is `inspect::burial_clear()` (10, the tests' R-18); `burial_glyph_offset` is the engine's function of the same name. `UNMAPPED_P605_API` is defined in `p6_05_api.hpp` and `cli_marks_test.cpp`.

## check-world (step 3)

`p6_05_land_marks_reference.py check-world` on worlds from the 0.47.0 binary (script `~/.cache/the-unmapped/out/p6-05/integ/gen_check.sh`): 1024 seeds 0 to 19, 512 seeds 0 to 4, 2048 seeds 0 and 1, 1024 seed 0 with `--monster-pressure high` and with `--divine-activity meddling`, 29 worlds. First run: every `land_mark` row identical in all 29 worlds; 21 worlds differed in the one meta key `marks.covered_land_permille` (the land rule, below). After the fix: 0 differences in 29 worlds.

## Defects fixed in the reference

- The land of `covered_land_permille` (reference `p6_05_land_marks_reference.py` and its C++ port `worldgen/tests/derive/p6_05_checks.hpp`): land is now `region` layer > 0, as L-K2 rules, in place of water layer 0 (R-6). The golden `p6-05-marks.txt` moved in four lines only (that key, cases marks-small-2, marks-small-4, shipped-0-1024 and shipped-1-1024).

## Defects fixed in the tests

- `derive_marks_p605_test.cpp`, the A6 case: it fed `SiteIndex::from_rows` rows in reverse order and compared `tombs_at`; `from_rows` has the precondition "rows in id order" (as `load` gives them). The reversed comparison is dropped; the case keeps the `burial_settlement` comparison and checks `tombs_at` in id order.
- `cli_marks_test.cpp`: the plain map was rendered with `--year`, which `render` refuses without `--markers` or `--composite territory` (P4-04); the plain map is now rendered without a year (the map composite does not depend on it).
- P6-04 tests that draw sites: the P6-04 port draws the individual form, so the adapter's `engine_draw` and `engine_draw_rows` set `MarkerOptions::site_groups = false`, and the world drawing test of `derive_sites_p604_test.cpp` moves ruler tombs by the headstone offset of spec 15.2 before the port draws.
- Tests that compare an earlier `--until` run (or the 0.46.0 identity) with a full run now leave out `table land_mark` (and `file`, `schema`, `meta` where the version shows): `cli_p1_07_identity_test`, `cli_regions_test`, `cli_routes_test`, `cli_sites_test`, `p6_03_property_common.hpp`, `p6_04_property_common.hpp`, `derive_sites_p604_golden_test.cpp` (identity case).
- The markers harness (`markers_support.hpp`, `cli_markers_test.cpp`) draws land marks first, as `render --markers` does (spec 14.1).

No implementation defect was found.

## Readings made in integration

- I-1: `SiteIndex::from_rows` needs rows in id order (a test that wants another order must sort first). The spec writer may state it.
- I-2: the identity golden `p6-05-identity.txt` has no C++ reader; it was checked by hand: the 0.47.0 worlds give the same 198 lines as 0.46.0 once `table land_mark` is dropped (scratch check, 1024 seeds 0 and 1 and roads-sea-8-512).
- I-3: `docs/schema.md` has no `land_mark` DDL; `p3_report_reference.py` takes it from spec P6-05 when stamping 0.47.0.

## Older tests brought to 0.47.0 (step 4)

Version 0.46.0 to 0.47.0 and schema 23 to 24 in every adapter and literal (the `*_api.hpp` adapters' `GENERATOR_SPEC` and `SCHEMA_SPEC`, the `engine_is_045`/`engine_is_046` checks of `p6_03_api.hpp` and `p6_04_api.hpp`, `integrated()` of `cli_routes_test` and `cli_sites_test`, FA-01 and FA-03 version checks); `REPORT_HEADER_NOW` v6 in `p6_03_api.hpp` and `p6_04_api.hpp`, report header v6 elsewhere; an empty world 61 pages (249,856 bytes); 47 tables (`land_mark` between `guild_kind` and `layer` in every table list, `land_mark = 0` in every `[tables]` text, detail-line and report-line indices shifted by one after it); stage lists end `routes,sites,marks`, 11 implemented stages, `--until` messages name `marks`; render usage `[--markers [--faded] [--no-land-marks]]`; undefined marker glyph 33; the data-root content hash `bb202da8…` (`history_alliances_data_test`); the h12 fixture hashes of `history_report_v3_test` (computed from `p3_report_reference.py --version 0.47.0 fixture h12-v3`; `--version 0.46.0` reproduces the old values).

## Goldens recorded or re-recorded (all from their references; gate L-M1)

| File | Command | Lines moved |
| --- | --- | --- |
| `p6-05-identity.txt` (new) | `p6_05_land_marks_reference.py identity --cli <0.46.0 worldgen-cli>` | new, 208 lines |
| `p6-05-marks.txt` | `p6_05_land_marks_reference.py golden` | 4 `covered_land_permille` lines (L-K2) |
| `p3-01-data.txt` | `p3_data_reference.py golden` (reference taught 0.47.0: derive kind gains `marks`) | 3 content hashes (`game/data`, geo, geo-small); `--version 0.46.0 golden -` reproduces the old file |
| `p3-07-report.txt` | `p3_report_reference.py --version 0.47.0 golden` (inputs stamped to 0.47.0 in `~/.cache/the-unmapped/out/p6-05/integ/report-inputs`) | header, 34 `table meta`, 34 new `table land_mark`, 93 summary/full report hashes (the version line); `[stats]` lines unchanged |
| `p4-01-timeline.txt` | `p4_timeline_reference.py golden --inputs <same>` | fixtures' `meta` lines and new `land_mark` lines only |
| `p4-05-browser.txt` | `p4_browser_reference.py --version 0.47.0 golden --inputs <same>` | header, t3 `meta`, t3 `land_mark` |
| `p6-02-roads.txt` | `p6_02_roads_reference.py golden --inputs ~/.cache/the-unmapped/out/p6-02/tests-r4/golden-in` | version 0.47.0, schema 24, empty-world pages 61 |
| `p4-04-markers.txt` | `p4_markers_reference.py --version 0.47.0 golden --inputs ~/.cache/the-unmapped/out/p6-05/integ/marker-inputs` (eight worlds from the 0.47.0 binary, `gen_markers.sh`) | header, the overlay and overlay-scale3 hashes (land marks first, grouped site glyph, headstone offset), T2 `meta` and `land_mark` |

`p4_markers_reference.py` gained the two drawing changes of spec 15 written from the spec text (land marks first, its own `draw_land_marks` from spec 14.1 checked against the P6-05 reference's on a canvas at `golden`; sites through the P6-05 reference's grouped form with the headstone offset). `p6-04-sites.txt` is unchanged: its canvas rows hold no group and no ruler tomb.

## Left for validation (step 5)

Untouched and failing as expected: `p0-worlds.txt` (`cli_golden_test`), the empty and pattern hashes of `cli_p1_generate_test`, `db_determinism_test.cpp` line 384 (five cases) and `stages_pipeline_test.cpp` lines 498 and 511; `p1-worlds.txt` and `p3-worlds.txt` through `world-hashes.sh expect`. Validation records them, and the `world-hashes.sh` goldens, from the merged commit.

## Measured: marks per world, 1024 seeds 0 to 19

By kind: battlefield, plague, famine, sacked, ruin, ravaged, refuge, corrupted.

| Seed | Total | Bf | Pl | Fa | Sa | Ru | Ra | Re | Co |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 0 | 248 | 35 | 76 | 30 | 6 | 18 | 83 | 0 | 0 |
| 1 | 613 | 190 | 194 | 86 | 24 | 43 | 74 | 0 | 2 |
| 2 | 433 | 100 | 155 | 64 | 15 | 29 | 66 | 2 | 2 |
| 3 | 405 | 53 | 173 | 91 | 15 | 24 | 47 | 1 | 1 |
| 4 | 442 | 86 | 172 | 69 | 16 | 28 | 69 | 1 | 1 |
| 5 | 633 | 185 | 191 | 61 | 38 | 58 | 96 | 2 | 2 |
| 6 | 356 | 99 | 97 | 50 | 17 | 31 | 56 | 0 | 6 |
| 7 | 333 | 89 | 75 | 34 | 15 | 35 | 85 | 0 | 0 |
| 8 | 381 | 77 | 124 | 50 | 13 | 24 | 88 | 2 | 3 |
| 9 | 331 | 37 | 103 | 58 | 11 | 24 | 96 | 2 | 0 |
| 10 | 515 | 90 | 193 | 67 | 17 | 30 | 112 | 1 | 5 |
| 11 | 381 | 70 | 149 | 57 | 12 | 23 | 66 | 1 | 3 |
| 12 | 698 | 163 | 296 | 107 | 16 | 25 | 86 | 5 | 0 |
| 13 | 477 | 117 | 200 | 72 | 15 | 18 | 52 | 2 | 1 |
| 14 | 318 | 73 | 141 | 68 | 5 | 10 | 21 | 0 | 0 |
| 15 | 396 | 76 | 142 | 66 | 7 | 19 | 85 | 0 | 1 |
| 16 | 381 | 75 | 181 | 61 | 10 | 18 | 35 | 0 | 1 |
| 17 | 338 | 92 | 87 | 45 | 8 | 24 | 82 | 0 | 0 |
| 18 | 340 | 67 | 84 | 30 | 8 | 26 | 121 | 2 | 2 |
| 19 | 516 | 135 | 157 | 94 | 11 | 22 | 92 | 2 | 3 |

Median 388.5 marks (248 to 698); medians by kind 87.5, 152, 62.5, 14, 24, 82.5, 1, 1; a refuge mark in 12 of 20 worlds, a corrupted wood in 14 of 20. Other worlds: 512 seeds 0 to 4 give 118, 289, 88, 249, 345; 2048 seeds 0 and 1 give 609 and 1,839; `--monster-pressure high` seed 0 325, `--divine-activity meddling` seed 0 235. `covered_land_permille` 50, 85, 107, 122 on seeds 0, 5, 10, 19.

## For the spec writer (as built)

- 9.3: 32 `marks.*` meta keys (L-K1).
- The land of `covered_land_permille` is `region` layer > 0, lakes inside a region included (L-K2).
- The headstone clearance is 10 cells (`burial_clear()`, the tests' R-18).
- `SiteIndex::settlement_cell` (L-K5) and the id-order precondition of `SiteIndex::from_rows` (I-1).
- `docs/schema.md` needs the `land_mark` DDL (I-3).

## Verification

`linux-gcc-release`, 2026-12-14: full default suite 150 of 152 entries pass in 1,255 s; the two failing entries, `worldgen-tests-other` and `worldgen-cli-tests-other`, fail only on the files of step 5 (`db_determinism_test.cpp` 384, `stages_pipeline_test.cpp` 498 and 511, `cli_golden_test.cpp`, `cli_p1_generate_test.cpp`). `worldgen-tests-partition` and `worldgen-cli-tests-partition` pass. `worldgen-tests-slow-marks` and `-slow-sites` pass (207 s). Determinism lint: 0 findings. `check-world`: 0 differences on the 29 worlds above. Three full-suite rounds (one full, one rerun of the failures, one full).
