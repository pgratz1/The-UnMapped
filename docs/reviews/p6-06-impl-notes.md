# P6-06 Spellbooks: implementation notes

Generator engineer, 2026-12-15, branch `p6/06-impl` (from cb6d0c1b at 0.48.0), spec `docs/specs/p6-06-spellbooks.md` r1. Generator 0.49.0, schema 26 (49 DDL statements), world report v8, history report v23 unchanged, no stream. The viewer part of spec 12 and the tests of 16 are not here.

## Files

- Stage and rules: `worldgen/src/derive/spellbooks.cpp`, `spellbooks_internal.hpp` (`BookFacts`), `spellbook_checks.cpp` (SP2 to SP8); public `worldgen/include/worldgen/derive/spellbooks.hpp`, `worldgen/include/worldgen/stages/spellbooks.hpp`.
- Fate helpers: `worldgen/include/worldgen/derive/places.hpp`, `worldgen/src/derive/places.cpp` (`settlement_stands`, `site_open_at_end`, `site_settlement`, `plunder_target`, `place_fate`; codes `FATE_KEPT` 1 to `FATE_PLUNDERED` 3).
- Reader: `worldgen/include/worldgen/inspect/spellbook_index.hpp`, `src/inspect/spellbook_index.cpp`; report block `src/inspect/spellbooks_report.cpp`; `REPORT_HEADER_V8` and the hook in `report.hpp`/`report.cpp`.
- Schema and rows: `DDL_SPELLBOOK`, `SPELLBOOK_TABLE`, `SCHEMA_VERSION` 26 (`db/schema.hpp`); `SpellbookTableRow`, `StageWriter::write_spellbook` (`db/writer.hpp`, `writer.cpp`, `writer_state.hpp`); `read_spellbook_rows` (`reader.hpp`, `rows.cpp`).
- Pipeline: `STAGE_NAMES` and `implemented_stages()` gain `spellbooks` last; `StageContext::civilizations()`, `guild_kinds()`, `write_spellbook()`; `CommittedRows` gains `civilizations` and `guild_kinds`.
- Tuning: `DERIVE_SPELLBOOKS_ID`, `derive_spellbooks_schema` (`data/schema.hpp`, `kinds_roads.cpp`, `kinds.cpp`); `game/data/derive/spellbooks.toml` and copies in the test roots `geo`, `geo-small`, `routes`, `sites`, `marks`, `prizes` and `spellbooks` (all switches 1).
- `version.hpp` 0.49.0; `worldgen/CMakeLists.txt`; engineer test `worldgen/tests/p6_06_engineer_test.cpp` (runs in `-other`).

## Readings

1. **The tomb lookup** is P6-04's `derive::resting_places` in the stage and `SiteIndex::resting_place` (built from the same function) in the reader, filtered by `caster_tombs` to kind-13 rows of role-5 figures. Taken literally, a caster whose `rest(f)` is another figure's tomb by the L-S6 fallback would get a place-2 copy there; in 40 worlds no tomb holds two place-2 rows and no place-2 row differs from its tomb's book goal.
2. **Precondition**: the stage cannot see which stages ran; as `marks` and `sites` it fails "spellbooks: input precondition: no region rows". The prefix rule of `stages_until` guarantees the order.
3. **SP1 message**: `meta: <key> is missing or not valid` (`meta_value_invalid`), keys tested in byte order; SP0 is also the loader's first check (`corrupt_layer`).
4. **Both readers**: there is one reader (`SpellbookIndex::load`); the report section loads through it, so both give the same first error.
5. A place-4 candidate needs `X.seat != 0`; a following with no seat gives none.
6. Place 3: when `g.founder = f` the (a) event wins and (b) is not looked at (one candidate per g). The chapter row is the first in force in table order.
7. `spellbooks.lost` counts every candidate lost by F2, duplicates included.
8. Place 2's settlement is the tomb's `settlement` column; its event is `f.death_event`.
9. `most_at_one_site` counts rows with `site != 0` only (plundered rows have no site).
10. `SpellbookIndex::of_book`, `at_site`, `at_settlement` are binary searches over sorted (key, id, index) vectors.

## Identity and figures (1024, shipped tuning)

Seeds 0 to 9 against the 0.48.0 build (p6-04a): every `hash --detail` line identical but `file`, `schema`, `table meta` and the new `table spellbook`. `report` (all reader checks) passes on seeds 0 to 39.

Seeds 0 to 39: 362 books, every world has a book (BK1 40/40); copies by place 1 to 6: 362/151/83/92/25/0; by state kept/left/plundered/entombed: 269/282/11/151; copies per book median 2, max 7 (BK3 2 to 4: met); lost 0, remnants 0; worlds with a plundered copy 2 (5%), a lore-temple copy 18 (45%), a sanctum copy 3 (7.5%), a guild copy 34 (85%), a tomb copy 39, a kept copy 37 (92.5%), two or more place codes 39 (97.5%), a copy in a dungeon 39 (97.5%); most at one site 10 (BK9 25: met). Poorest world: seed 27, one book with one copy (place 1 only). All 11 plundered copies came from lore temples (place 4); events by place: 1 = 91, 2 = 80, 3 = 132 (80) or 133 (3), 4 = 107 (78+1) or 130 (2), sanctums 131 only (no 108 seen).

Against 14: BK2 to BK9 met on this sample (BK7 rare kinds each above 2%); the poorest world (one copy) is history's. Not measured: BK10 time.

## Tests run

- `linux-gcc-release` builds with no warning; engineer test 3 cases, 106 assertions, pass; determinism lint and self-test clean.
- Full default suite on `linux-gcc-release`: 126 of 158 pass. The 32 failures are pinned versions (0.48.0, schema 25, report v7), the stage list and count (11), the DDL and table counts (48, 50 tables in `hash --detail`), the empty-world size (253,952 bytes, now 258,048: 63 pages as the spec says), content hashes of the data roots (new `spellbooks.toml`), and golden world, report, timeline, browser and marker hashes: `worldgen-tests-elevation`, `-biomes`, `-biomes-inspect`, `-resources`, `-regions`, `-chronology`, `-chronology-property`, `-engine`, `-engine-worlds-resume`, `-history-report`, `-timeline`, `-markers`, `-browser`, `-relations`, `-alliances`, `-figures`, `-depths`, `-pantheon`, `-artifacts-reader`, `-guilds-golden` (the `engine_is_038` version gate of `fa_03a_api.hpp`), `-sites-golden`, `-prizes-golden`, `-other`; `worldgen-cli-tests-passes-climate`, `-biomes`, `-resources-generate`, `-regions`, `-history-settings`, `-chronology`, `-engine`, `-conflict`, `-other`. None is a rule failure; goldens were not re-recorded.
