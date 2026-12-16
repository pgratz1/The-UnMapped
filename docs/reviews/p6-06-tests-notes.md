# P6-06 spellbooks: test writer's notes

Spec `docs/specs/p6-06-spellbooks.md` r1. Written from the spec alone, on branch `p6/06-tests` at generator 0.48.0, without the implementation.

## Delivered

- Reference `worldgen/tests/reference/p6_06_spellbooks_reference.py`: recomputes every `spellbook` row, `spellbooks.lost` and `spellbooks.remnants` from a world's history and derived tables; the reader checks SP0 to SP8 (exact messages), the `[spellbooks]` block, invariants 2 to 6, the grids, the golden and identity texts, `check-world [--cli]`, `dump`, `census`, `selfcheck`, `inputs`.
- Fixtures: `worldgen/tests/data/spellbooks/grids.txt` (45 hand-worked grids, each with `expect` lines checked against the reference by `selfcheck`), `worldgen/tests/data/spellbooks/derive/spellbooks.toml` (spellbooks-small: prizes-small with all switches 1), `game/data/derive/spellbooks.toml` and its copies in the test roots geo, geo-small, routes, sites, marks and prizes.
- Goldens: `worldgen/tests/golden/p6-06-spellbooks.txt` (constants, codes, fields, meta keys, grid results, the reader corruptions on spellbooks-small 1 at 512, seven world cases recomputed from 0.48.0 inputs), `p6-06-identity.txt` (recorded from 0.48.0: shipped 0 and 1 at 1024, roads-sea 8 at 512; detail lines without `file`, `schema`, `table meta`, `table spellbook`, both history report hashes and the `[routes]`, `[derived_sites]`, `[land_marks]` block hashes).
- C++ (`worldgen/tests/derive/`): `p6_06_checks.hpp` (no new API), `p6_06_api.hpp` (switch `UNMAPPED_P606_API`, off), `p6_06_api_impl.hpp` (the only file calling new API; names the spec leaves open are marked GUESS), `p6_06_property_common.hpp`, and the files `derive_spellbooks_p606_test.cpp`, `_unit_test.cpp`, `_golden_test.cpp`, `_property_a_test.cpp`, `_property_b_test.cpp`; `tools/worldgen-cli/tests/cli_spellbooks_test.cpp`. CTest entries `worldgen-tests-spellbooks`, `-spellbooks-unit`, `-spellbooks-golden`, `-spellbooks-property-a`, `-b`, `-slow-spellbooks` (suite `spellbooks-slow`) and `worldgen-cli-tests-spellbooks`.

Checked here: the five library files and the CLI file compile with `g++ -fsyntax-only` and the `linux-gcc-release` flags with the switch off. `p6_06_api_impl.hpp` is not compiled (the API does not exist on this branch). Nothing was linked or run in C++.

## Readings

- SB-T1 Tomb: the author's tomb is the P6-04 rest of the author (rule 1, kind 13, two casters dying in one event paired as L-S6); where P6-04 7.1 falls back to a ruler's burial ground, the caster's book goes to that tomb.
- SB-T2 `lost` counts every F2 candidate before duplicates are removed.
- SB-T3 Lore temple: of several `faith_of` rows in force at y, the one with the smallest `a_id`, first in table order; a faith whose seat is 0 gives no candidate.
- SB-T4 Guild chapter: the first `chapter` row in force at y (ascending `since`); a house must be open at E.
- SB-T5 Duplicates are removed by (site, settlement) in candidate order, the first kept.
- SB-T6 `most_at_one_site` leaves out site 0 (plundered copies lie at no site).
- SB-T7 Reader checks run check by check over rows in id order; SP2 names the stored id of the first out-of-place row; SP1's message is matched as a prefix (`meta: <key>`).
- SB-T8 (ambiguity) With `tomb_copy` 0 a tomb whose dungeon goal is a book holds no place-2 row, which SP6 and invariant 3 refuse; the tests check the dungeon side of invariant 3 only when `tomb_copy` is 1 and do not run the reader on a `tomb_copy` 0 world. The spec should say which wins.
- SB-T9 `spellbooks_section` returns the block's lines, each ended by LF.
- The 0.48.0 loader refuses the new `derive/spellbooks.toml`, so on this branch the existing tests that load `game/data` or a test root fail until integration. The engineer writes the same files; the comment text must be made one at integration and `p3-01-data.txt` re-recorded if it moves.

## Coverage

Fates F1 to F4 (tower endings 4, 5, 7, a suppressed temple, overrun, abandoned, sacked with sacker ended, capital ruined, capital 0, own capital, plunder 0), duplicates (two-to-one), remnant and remnant 0, no-book world (grid; seed 8 at 512; seed 56 at 1024 in the slow suite), a tomb with an artifact goal (grid; seed 42 at 1024 in the slow suite), one corrupt copy per reader check SP0 to SP8 (SP0 on a `--until marks` world). Not covered: BK10 (size and time), and a generated world with a remnant or a lost copy (none in 200 default worlds; grids only).

## Target figures (reference, 0.48.0 sweep, default 1024, seeds 0 to 99 / 100 to 199 / pooled)

BK1 99 / 99 / 198 worlds with a book (without: 56, 124). BK2 0 failures. BK3 median 2 / 2 / 2, max 7 / 5 / 7. BK4 99.0 / 100 / 99.5%. BK5 99.0 / 100 / 99.5%. BK6 94.9 / 96.0 / 95.5%. BK7 plundered 8.1 / 9.1 / 8.6%, lore temple 42.4 / 40.4 / 41.4%, sanctum 7.1 / 11.1 / 9.1%; remnants 0, lost 0. BK8 77.0 / 73.0 / 75.0% of all worlds. BK9 max 12 / 12 (seeds 48, 103). No miss. Poorest world: seed 27 (one book, one copy, place 1 only) and seed 158 (one book, two copies, places 1 and 2).

## Goldens

Re-recorded from their references at 0.49.0, schema 26 (L-M1): `p3-01-data.txt` (`p3_data_reference.py golden`; only the three root hashes move, and `--version 0.48.0` still gives the committed file), `p3-07-report.txt`, `p4-01-timeline.txt`, `p4-05-browser.txt`, `p6-02-roads.txt`. Left for integration: `p4-04-markers.txt` (needs 0.49.0 marker input worlds and a 0.49.0 branch in `p4_markers_reference.py`), and the older C++ constants that name 0.48.0, schema 25 or 62 pages. Left for validation: `p0-worlds.txt`, `p1-worlds.txt`, `p3-worlds.txt` and the pinned hashes of `db_determinism_test.cpp` and `stages_pipeline_test.cpp`.
