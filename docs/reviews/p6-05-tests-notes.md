# P6-05 land marks: test writer's notes

Spec: `docs/specs/p6-05-land-marks.md` r1. Written from the spec alone, on branch `p6/05-tests` at generator 0.46.0,
without the engineer's code.

## What exists

| File | What it holds |
| --- | --- |
| `worldgen/tests/reference/p6_05_land_marks_reference.py` | The independent Python model: tuning and `marks_radii` (8), `isqrt` and `mark_radius` (2, 4.2), sources M1 to M15 (4.2), intents and ids (5), meta keys (9.3), reader checks L0 to L5 (11), the `[land_marks]` block (13), cover (10), `draw_land_marks` (14.1), `site_groups`, the grouped drawing and `burial_glyph_offset` (15.1, 15.2), invariants 1 to 7 (17). Commands `golden [--check]`, `vectors`, `inputs`, `identity`, `fixture-tuning`, `check-world`, `dump`, `selfcheck`. |
| `worldgen/tests/golden/p6-05-marks.txt` | Vectors (data messages, isqrt, radius, blight, order, constants, glyph 32, groups, burial offsets, the two drawing canvases, grid rows and report keys, reader texts) and the world cases marks-small 0 to 4 at 512 and shipped 0 and 1 at 1024 (row count, table hash, every report key). |
| `worldgen/tests/data/marks/grids.txt` | Hand grids: `sources` (27 hand-worked rows, every source and every edge of 20.2 item 3), `raid-min`, and the fatal grids `no-god`, `no-place`. |
| `worldgen/tests/data/marks/derive/marks.toml` | The marks-small values (R-14). |
| `worldgen/tests/derive/p6_05_checks.hpp` | The C++ port of the reference (namespace `p605_f`), no new API. |
| `worldgen/tests/derive/p6_05_api.hpp`, `p6_05_api_impl.hpp` | The adapter: constants, worlds (`marks_small`, `with_marks`, `generated`, `generated_until`) and the integration seams. The impl is the only file naming the engineer's headers. |
| `worldgen/tests/derive/p6_05_property_common.hpp` | Per-world steps of the property tests. |
| `derive_marks_p605_test.cpp` (`-marks`) | Data bounds, `marks_radii` each and all, `MarksTuning{}`, the id required; schema 23 refused; meta keys and non-canonical values; L0 to L5 on corrupt copies with exact first errors (a disallowed kind, radius 0, a wrong radius under the meta tuning, a missing row, two rows swapped); `LandMarkIndex` rows, sources, `in_year`, `at_cell`, `of_event`, `of_region`, words; `--until sites`; report v6; `draw_land_marks` on a world at scale 1 and 2 and off; `site_groups` and the grouped drawing against the port; the burial offset; the constants; A6. |
| `derive_marks_p605_unit_test.cpp` (`-marks-unit`) | isqrt and `mark_radius` at edges; each source on the grids; fatal messages; order and keys; reader checks on grid rows; cover; the drawing canvas pixel by pixel (tint, priority, hatching, old marks, sea, later year); groups and glyph; burial offset at d = 0, 1, C - 1, C. Runs now, engine parts after integration. |
| `derive_marks_p605_golden_test.cpp` (`-marks-golden`, slow part in `-slow-marks`) | The port's vectors line for line against the golden; marks-small 0 to 4 at 512; slow: shipped 0 and 1 at 1024. |
| `derive_marks_p605_property_a_test.cpp`, `_b_` | Invariants 1 to 7 on marks-small 0 to 9 and shipped 0 to 9 at 512; after integration the stored rows equal the port's, the reader accepts them, meta echoes the tuning, invariant 5 against `--until sites`, invariant 6 with four threads. Slow (`marks-slow`): shipped 0 and 1 at 1024, seed 3 at 2048. |
| `tools/worldgen-cli/tests/cli_marks_test.cpp` (`worldgen-cli-tests-marks`) | `--until sites` and `--until marks`, report v6 absent and present (the block is the port's), invariant 5 by `hash --detail`, `render --markers` with and without `--no-land-marks`, the table through the port's reader. |

## Readings of the spec

1. R-1: until `game/data/derive/marks.toml` exists, the shipped tuning is the table of 8.
2. R-2: E is meta `history_end_year`, which the history tables' reader uses (one past the last phase's `end_year`; 6000 against 5999), not the settings and not `MAX(phase.end_year)`.
3. R-3: "its settlement" is the event's `settlement` column.
4. R-4: a missing `event_value` row reads as 0.
5. R-5: `draw_land_marks` gets only the region layer, so "water cells are not tinted" is read as region value 0 (the sea); a lake inside a region is tinted.
6. R-6: the report's land cells are the cells with water layer 0.
7. R-7: `at_max_permille` counts every mark in the denominator; M8, M11, M12 and M15 have no radius group and never count as at the cap.
8. R-8: L4 decides point or region mark by the event's kind (43 is a region mark, every other a point mark).
9. R-9: the key of a stored row is found from its event and its cell (the settlement, site or holding at that cell).
10. R-10: L5 walks subjects in ascending (event, kind, key) and reports the first count mismatch; then, row by row, order before values.
11. R-11: a blight strength outside 1 to 3 is fatal: `marks: e<id> has a bad strength`.
12. R-12: `plague_villages_marked` counts settlements with an M2 event, not events.
13. R-13: 9.3 says 29 meta keys, 8 lists 32 fields; the tests want 32.
14. R-14: the marks-small values (`battle_max` 4, `plague_max` 3, `famine_max` 3, `sack_max` 4, `ruin_max` 5, `raid_min_dead` 50, `ravage_max` 4, `refuge_max` 8, blight radii 10/20/30, `dark_max` 9, `horror_max` 6, `relic_radius` 2) are the test writer's choice; 20.4 names only small maxima and `raid_min_dead` 50.
15. R-15: the identity golden compares the history reports without their `generator_version` line.
16. R-16: `SiteIndex` holds no settlement cells, so the engine's grouped drawing is compared on rows without a burial settlement; `burial_glyph_offset` is tested directly.
17. R-17: a world holds exactly the 32 `marks.` meta keys and no other.
18. R-18: `BURIAL_CLEAR` is 10, since a settlement glyph has radius 6 (P4-04 5); the spec's 8 is an example with radius 4.
19. R-19: M15 takes the one open holding of state 4 per artifact.
20. R-20: the CLI's overlay order is checked only where no later overlay drew (the `--no-land-marks` image equals the plain map).

## What the integrator must bind

1. Copy `game/data/derive/marks.toml` into the fixture roots as the other derive files are.
2. Bind every function of `worldgen/tests/derive/p6_05_api_impl.hpp` (names marked GUESS are taken from the spec; adapt that file only): `MarksTuning` members, `marks_tuning_from`, `marks_tuning_from_meta`, `isqrt_u64`, `mark_radius`, the constants, `LandMarkIndex::load(reader, history, sites)`, `from_rows`, `rows`, `has_marks`, `in_year`, `at_cell`, `of_event`, `of_region`, `LandMarkRow` (with `source`), `mark_covers`, `draw_land_marks`, `site_groups` (seed, centre, members), `draw_site_markers` with `MarkerOptions::site_groups`, `burial_glyph_offset`, `land_mark_word`, `land_mark_source_word`, and the `SiteIndex::tombs_at` of the A6 case.
3. Define `UNMAPPED_P605_API` in `p6_05_api.hpp` and in `tools/worldgen-cli/tests/cli_marks_test.cpp`.
4. A5 (the stage's two lookups on reversed input) needs a seam into the stage; none is in the spec's public API, so it is not tested here.

## Golden values

- Re-record the vectors only from the reference: `python3 -B worldgen/tests/reference/p6_05_land_marks_reference.py inputs --jobs 4` (0.46.0 worlds under `~/.cache/the-unmapped/out/p6-05/tests/in/`; at 0.47.0 pass `--cli` to a 0.47.0 `worldgen-cli`: the stage changes no earlier row), then `... golden`, and `... golden --check`. Never from C++ output.
- The identity golden `worldgen/tests/golden/p6-05-identity.txt` is for integration to record from 0.46.0: `python3 -B worldgen/tests/reference/p6_05_land_marks_reference.py identity --cli <0.46.0 worldgen-cli>` after `inputs` with the same binary.
- `check-world <db> [--tuning shipped|small|DIR]` on a 0.47.0 world compares the stored table row for row, the meta keys and the invariants; on a 0.46.0 world it checks the reference on its own rows.

## Reference results (0.46.0 inputs, shipped tuning)

Marks per world at 1024, seeds 0 to 9 (by kind battlefield/plague/famine/sacked/ruin/ravaged/refuge/corrupted): 248 (35/76/30/6/18/83/0/0), 613 (190/194/86/24/43/74/0/2), 433 (100/155/64/15/29/66/2/2), 405 (53/173/91/15/24/47/1/1), 442 (86/172/69/16/28/69/1/1), 633 (185/191/61/38/58/96/2/2), 356 (99/97/50/17/31/56/0/6), 333 (89/75/34/15/35/85/0/0), 381 (77/124/50/13/24/88/2/3), 331 (37/103/58/11/24/96/2/0). At 2048: seed 0 609, seed 1 1839. `selfcheck` passes on all 33 inputs.

## Not covered

- A5 (no seam, above).
- Viewer behaviour (`SITE_GROUP_ZOOM`, hover): the viewer engineer's.
- Section 19's reported counts are printed by the property tests' MESSAGE lines and by `dump`, not asserted.
