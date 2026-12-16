# P6-05 Land marks: implementation notes

Generator engineer, 2026-12-14, branch `p6/05-impl`, from spec `docs/specs/p6-05-land-marks.md` r1.

## What was built

- Pipeline stage `marks` after `sites` (`worldgen/src/derive/marks.cpp`, `worldgen/include/worldgen/stages/marks.hpp`, `worldgen/include/worldgen/derive/marks.hpp`, `worldgen/src/derive/marks_internal.hpp`). Sources M1 to M15 in event order, intents sorted by (event, kind, key) with `stable_sort`, ids 1..N, the radius rule `min(MARK_RADIUS_MAX, base + isqrt(s div unit))`, region marks at the region's seed cell with radius 0. No draws.
- Tuning id `derive.marks` (`game/data/derive/marks.toml`, the spec's first values), schema in `worldgen/src/data/kinds_roads.cpp` (`derive_marks_schema`, 32 required integer fields with the spec's ranges, data check `marks_radii`), registered in `kinds.cpp`. The test data roots `geo`, `geo-small`, `routes` and `sites` under `worldgen/tests/data/` got a copy, since the `derive` kind requires every registered id.
- Schema 24: table `land_mark` (the spec's DDL, after `event_site`), writer `write_land_mark`, reader `read_land_mark_rows`; 32 meta keys `marks.<field>`. Generator 0.47.0.
- `CommittedRows` carries `settlement_census` and the derived sites so the stage reads them in-run (no table re-read).
- Reader checks L0 to L5 (`worldgen/src/derive/mark_checks.cpp`, `land_mark_tables_problem`), run by `LandMarkIndex::load`.
- `LandMarkIndex` (`worldgen/include/worldgen/inspect/land_mark_index.hpp`, `src/inspect/land_mark_index.cpp`): `load`, `rows`, `row`, `in_year`, `at_cell`, `of_event`, `of_region`, the cover rule, words.
- World report v6 with `[land_marks]` after `[derived_sites]` (`src/inspect/marks_report.cpp`).
- Drawing: `draw_land_marks` (`src/inspect/marks_draw.cpp`); `render --markers` draws it first (order of the spec), `--no-land-marks` turns it off.
- Section 15 follow-ups in the library: glyph 32 (site group) with `site_groups`, `SITE_GROUP_RADIUS` 6 and `SITE_GROUP_MIN` 7, groups drawn in `draw_site_markers` (`MarkerOptions::site_groups`, default true); a burial headstone with a settlement is drawn at `burial_glyph_offset` (`SiteIndex::settlement_cell` added for it).
- P6-04 audit A5 (`sites.cpp`: `last_corruption_` keeps the max, `first_fallen_` the min) and A6 (`SiteIndex::from_rows` sorts `burial_` with `stable_sort`). Neither moves a byte on the sweep seeds (identity below).
- Engineer test `worldgen/tests/p6_05_engineer_test.cpp` (runs in `worldgen-tests-other`): tuning, radius examples, `isqrt`, glyph 32, burial offsets, invariants 1 to 7 on seed 0 at 512.

## Readings of the spec

1. E in the stage is `history_params().span`; the reader uses `history.tables.end_year`. The reader check of P3-04 makes them equal.
2. 9.3 says 29 meta keys; the tuning table has 32 fields, and every field is written (32 keys). The spec's count looks stale.
3. "Water cells are not tinted" is read as `region` layer 0 (open sea, P1-06). Lake cells belong to a region and are tinted; region marks cover lakes in their region.
4. `covered_land_permille` counts land as `region` > 0, so lakes count as land there too.
5. `at_max_permille`: the fixed-radius sources (M11, M15) never count in the numerator but count in the denominator.
6. A battle's place is its derived battlefield site (kind 11, by `origin_event`) in the stage, `SiteIndex::battlefield_of` in the reader. A battle with no battlefield is fatal ("e<id> has no place").
7. The settlement of an event is the event's `settlement` column, else its first `settlement` role.
8. Fatal where the spec is silent on bad input: a blight strength outside 1..3; an M5 ruin with ruin event 0; a sanctum (kind 7 site) with no god.
9. L5 identifies a stored row by (event, kind, key), the key taken from the source's subject (battle, settlement, site, artifact or event); a count mismatch is reported as `<subject> has <n> marks of kind <k>` before order and values.
10. `burial_glyph_offset` takes cells and returns the glyph's centre cell; the clearance from the settlement glyph is its radius plus 4.
11. Region-mark hatch: cells with (x + y) mod 4 = 0 not under a point mark; point marks pick one mark per cell by the rank order 8, 6, 1, 4, 2, 3, 5, 7, then id; blend `(c*(16-a) + t*a + 8) / 16` with alpha 6 (3 for old marks).
12. Group glyph fill: battlefield colour when the group holds a battlefield, else the barrow colour.

## Measurements (linux-gcc-release)

Marks per world by kind 1..8 (battle, plague, famine, sack, ruin, ravage, refuge, corrupted), 1024:

| seed | marks by kind | covered land ‰ |
| --- | --- | --- |
| 0 | 35/76/30/6/18/83/0/0 | 50 |
| 1 | 190/194/86/24/43/74/0/2 | 151 |
| 2 | 100/155/64/15/29/66/2/2 | 130 |
| 3 | 53/173/91/15/24/47/1/1 | 39 |
| 4 | 86/172/69/16/28/69/1/1 | 54 |
| 5 | 185/191/61/38/58/96/2/2 | 85 |
| 6 | 99/97/50/17/31/56/0/6 | 122 |
| 7 | 89/75/34/15/35/85/0/0 | 99 |
| 8 | 77/124/50/13/24/88/2/3 | 69 |
| 9 | 37/103/58/11/24/96/2/0 | 58 |

`at_max_permille` 21 to 66 at 1024; `radius_max` 8 to 50. 2048: seed 0 103/254/79/21/37/110/0/5 (covered 43, at max 87, radius max 80), seed 1 488/721/265/46/73/239/3/4 (52, 56). Refuge marks appear in 4 of 10 worlds, corrupted ones in 6 of 10.

Identity against 0.46.0 (`hash --detail`, seeds 0 to 4 at 1024): only `file`, `schema`, `table meta` and `table land_mark` differ; the history summary differs only in its `generator_version` line.

Processor time (base / new, runs in parallel, noisy): 27.21/26.90, 27.41/27.17, 27.69/27.40, 26.96/26.67, 26.69/26.41 s; 2048: 108.2 and 111.0 s. No measurable cost.

File growth at 1024: 12 to 25 KB (seed 0: 6,893,568 to 6,905,856 bytes).

## Default suite on linux-gcc-release

146 entries, 31 failed. Every failure is a test that pins something this stage changes by contract (spec 3, 9, 12, 15): the generator version (0.46.0), the schema version (23, user_version, "this build reads 23", the DDL list and page counts of the empty world, table counts 46/47 and `[tables]` lists), the stage list (`...,routes,sites` without `marks`, `implemented.size() == 10`, `--until sites` equal to the full run), the world report header (`v5`), the content hash of `game/data` and the test data roots (new `marks.toml`), golden world hashes (p0-worlds and the fixtures' table and report hashes that carry meta), the P6-04 identity golden (one more table line), the P4-04 marker images and the CLI's `--markers` pixels (land marks drawn by default, grouped sites, burial offset), `marker_glyph` refusing key 32 (now defined), and the version lists of test adapters (`fa03aapi::engine_is_038()` does not know 0.47.0, so FA-03 10.4 looks for `drive_permille`).

Entries: `worldgen-tests-biomes`, `-biomes-inspect`, `-resources`, `-regions`, `-chronology`, `-chronology-property`, `-engine-worlds-resume`, `-engine`, `-history-report`, `-timeline`, `-markers`, `-browser`, `-relations`, `-alliances`, `-figures`, `-depths`, `-pantheon`, `-artifacts-reader`, `-guilds-golden`, `-sites-golden`, `-other`; `worldgen-cli-tests-passes-climate`, `-biomes`, `-resources-generate`, `-regions`, `-history-settings`, `-chronology`, `-engine`, `-conflict`, `-territory`, `-other`. No golden file was re-recorded. The engineer test passes (its first run compared `land_mark` against a `--until sites` world; fixed).
