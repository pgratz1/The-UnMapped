# P6-09 site plans: test writer's notes

Spec `docs/specs/p6-09-site-plans.md` r2. Written from the spec alone; the engineer's branch was not read. Generator at the time of writing: 0.58.0 (no `structures` stage).

## 1. Files

| File | What it is |
| --- | --- |
| `worldgen/tests/reference/p6_09_structures_reference.py` | The independent reference. Commands `golden [--check]`, `identity [--check]`, `grids [--check]`, `vectors`, `check-world <db> [--tuning NAME] [--cli PATH]`, `dump <db> <site>`, `census <dir>`, `selfcheck`. It derives the six structure tables, the echo rows, the 50 meta keys and the `[structures]` block from a world's earlier tables and a fixture's data. |
| `worldgen/tests/golden/p6-09-structures.txt` | Stage golden (2,894 lines), from `golden` only. |
| `worldgen/tests/golden/p6-09-identity.txt` | Identity golden, recorded from 0.58.0 (seeds 0 and 1 at 1024). |
| `worldgen/tests/data/structures/grids.txt` | The nineteen hand grids of 27.4. |
| `worldgen/tests/data/structures/structures-{small,deep,dug,flat}/` | Fixtures: `derive/structures.toml` (39 fields), `structure_kits/<word>.toml` (13 kits of 30 fields), `digs.txt` (`shipped`, `all` or `none`). |
| `worldgen/tests/derive/p6_09_checks.hpp` | The C++ port (`p609_f`): constants, field tables, data checks, formulas, the blob codec, golden readers, row hashing, the invariant scan of section 25 and the floor of SS11. No engine header beyond the database reader. |
| `worldgen/tests/derive/p6_09_api.hpp`, `p6_09_api_impl.hpp` | The adapter (`p609api`). The first declares every seam and gives stubs; the second is the binding, compiled only with `UNMAPPED_P609_API`. |
| `worldgen/tests/derive/p6_09_property_common.hpp` | What the property files and the slow suite share. |
| `worldgen/tests/derive/derive_structures_p609_test.cpp` | Entry `worldgen-tests-structures`: data, fixtures, echo rows, schema, meta, `--until`, ST0 to ST14, index queries, words, report, render buffers. |
| `..._unit_test.cpp` | `-structures-unit`: hand cases, the golden's vectors, keyed draws, hand grids. |
| `..._golden_test.cpp` | `-structures-golden`, and the slow 1024 cases. |
| `..._property_test.cpp`, `..._property_b_test.cpp` | `-structures-property-a` (seeds 0 to 4) and `-b` (seeds 5 to 9 and the three other fixtures); the slow identity case and seed 3 at 2048. |
| `tools/worldgen-cli/tests/cli_structures_p609_test.cpp` | `worldgen-cli-tests-structures`. |

The test files are in `worldgen/tests/derive/` as spec 27.1 and the earlier stages have them, not directly in `worldgen/tests/` as the brief's path reads. CMake: five `SHARD` lines and one `SLOW` line (`slow-structures`, suite `structures-slow`) in `worldgen/tests/CMakeLists.txt`, one `SHARD` line in the CLI tests' file.

## 2. What runs today (0.58.0, `linux-gcc-release`)

- Reference: `selfcheck` passes; `golden --check`, `identity --check` and `grids --check` reproduce the committed files byte for byte; on twelve 0.58.0 worlds (seeds 0 and 1 at 1024, 0 to 9 at 512) the reference's own rows pass its invariant scan with 0 problems.
- C++: everything compiles. Running now: the field tables and constants against the golden, the fixture files, the data-check messages of the port (`kitcheck` and `order` lines), every `vector` line through the port, the keyed draws through the library's P3-02 `draw` on streams 181 to 184 by name, the hand facts of the golden's grid rows, the structure of the golden's world cases, the golden's floor lines, and in the slow suite the identity golden against 0.58.0 worlds. The two partition checks pass.
- Waiting for integration (each returns with a MESSAGE through `P609_REQUIRE_INTEGRATED()`): every case that needs the stage, the index, the report or the CLI.

## 3. Integration steps

1. Uncomment `#define UNMAPPED_P609_API 1` in `p6_09_api.hpp` and in `cli_structures_p609_test.cpp`.
2. Adapt `p6_09_api_impl.hpp` only. Names marked `GUESS` are the spec's words with a guessed signature. Two need real work: the field tables behind `to_map`/`from_map` (I assumed spans of `{name, lo, hi, member}`), and `engine_grid`, which must map a grid's lines of `grids.txt` to `StructureGrid` and print `table`, `row` and `meta` lines in the format described at the function.
3. `with_fixture` assumes kit definitions of kind `structure_kit` with the type word as id, tuning id `structures` of kind `derive`, and `digs` as an integer field of `creature`, `beast` and `monster` definitions.
4. The golden's world cases were computed by the reference from 0.58.0 worlds. They stand only if the stage leaves the earlier tables as they are (17.4), which the slow identity case checks.

## 4. Seams of the adapter

Data: `with_fixture`, `structures_tuning`, `kit_of`, `style_of`, `engine_default_tuning`, `engine_kit_problem`, `engine_order`, `data_messages`. Pure rules: `engine_card`, `engine_local_to_plan`, `engine_room_rect`, `engine_stream_name`, `engine_outline`, `engine_winding`, `engine_catacomb`, `engine_grid`. Readers: `index_problem`, `index_code`, `report_problem`, `verify_problem`. Index: `idx_has_structures`, `idx_site_role`, `idx_structure_of_site`, `idx_hold_of`, `idx_children`, `idx_at_cell`, `idx_room_count`, `idx_main_levels`, `idx_tree_link`, `idx_level_rough`, `idx_burrows`, `idx_entrance_metres`, `idx_occupant_room`, `idx_goal_room`, `idx_digs`. Text and drawing: `structure_text_of`, `word`, `engine_render`, `world_report`. Worlds: `shipped`, `structures_content`, `generated`, `generated_until`.

## 5. Coverage

| Spec item | Test |
| --- | --- |
| Invariant 1 (coverage, roles) | scan in `p609_f::invariants`, property a and b; ST2 cases |
| Invariant 2 (earlier bytes) | slow identity case |
| Invariants 3, 4 (levels, overlap, reachability, outlines) | scan; ST4 to ST7, ST10 cases |
| Invariant 5 (the way to every item stays passable) | scan, the separate property case on collapsed rooms, ST11 case |
| Invariant 6 (guards) | scan; ST9 by scan only, see 7 |
| Invariants 7 to 10 (items from earlier tables, built floors, burrows) | scan; ST8, ST12, ST13 cases; `structures-dug` |
| Invariant 11 (determinism, recomputation) | threads 1 and 4, two runs, `verify_problem` on every world |
| Floor SS11 | `check_floor` on every shipped world: the great dungeon of at least 12 rooms is a CHECK, the measured parts are WARN lines naming the world; the golden's nine floor lines are checked now |
| ST0 to ST14 | 38 corrupt copies from the golden's `reader_sql` lines, both readers |
| Data checks of 13 and 15 | 20 `kitcheck` and 9 `order` lines plus three hand cases; every message of 13 occurs |

Not covered, and why: the `render --site-plan` pixel hashes of 27.3 (the reference does not draw; sizes, opacity and repeatability are tested, and validation should record two hashes per world case); `structure_text` beyond the words it must contain (the spec gives no full grammar); targets SS3 to SS10 and SS12 to SS17 (sweeps, the validation specialist's; `census` prints them); `check-world --cli` has not run against a real engine.

## 6. Readings of the spec

1. Kit messages: the two converses are `core without storeys` and `storeys without core`; set messages read `shape outside {1, 2, 5}`, `yard outside {0, 4..32}`, `extent outside {0, 4..64}`; a pair reads `<p>_min above <p>_max`. Messages join with `; ` in the spec's order.
2. The tree link of a stair room is the stair that first reached it.
3. A crypt level whose galleries all drop keeps its spine alone.
4. A core rectangle given twice is closed once.
5. A ferry's crossing cells are the wet cells of its chain.
6. A ruler's tomb with settlement 0 is its own burial ground.
7. A burial unit's door is locked only when the unit has an occupant.
8. A hold gallery whose bounding box has no width is widened by 1 m, since ST5 demands u0 < u1. The spec should say so.
9. Rooms closed to burrows include the far room of a sealed link other than the entrance.
10. A burrow into a neighbour ends in a 2 m band at the middle of the nearer wall.
11. A warren's seal item is listed before the other items of its room.
12. A key belongs to the site whose unit it locks.
13. The k-th tomb of one death event takes the k-th ruler or caster with that death event; a barrow's figures are the fallen without a tomb whose death event links to the barrow in `event_site` (link 2).
14. A below plot of a hold that no hall tunnel reaches gets no room; otherwise ST7 fails on seeds 1 and 3 at 512. The spec's 10 does not say this: a defect to settle.
15. `structure_kit.type` and `structure_style.race` print as integer codes in row text.
16. The blob decoder is strict: an empty list is zero bytes, a count of 0 or a non-minimal varint is refused.
17. `structures.great` is the id of the great dungeon's structure, 0 when there is none.
18. A unit's rooms take two consecutive level indices.
19. An entrance link has two points, a hold's gate one point with `to_level` -1; a link is 2 m wide, a burrow 1.
20. An undercroft with no plot has entry 4 with its plan set and part 0.
21. An owner whose settlement has no non-empty plan is entered in the wild.
22. `structure_room.site` is the tomb's id for every chamber of a necropolis.
23. A hold's levels have ordinal 0; its decay age counts from `ruined_year`, else `founded_year`.
24. A loop tunnel may have a = b.
25. The two meta corruptions that break an integer are checked as error code `meta_value_invalid`, not by text.
26. The decay words of `structure_text` are not fixed by the spec; the test asks only for the type, state and shape words, ` level` and `a major catacomb`.
27. With `storeys_lost_4` 6 a tower of decay 4 loses every storey above the ground (the hand grid `tower_ruined`).
28. The CLI data-check case edits the field's line in the shipped TOML file, assuming flat `field = value` lines.

## 7. Open points

- No reader case for ST9: seed 0 at 512 has no locked unit with a guard to corrupt. ST9 is exercised only as invariant 6 of the scan. A hand-made case should follow once a world with a guarded vault is named.
- The reference holds no Python port of ST0 to ST13; the reader messages were chosen by hand from the table of section 19, with ids taken from the reference's rows.
- The reference's world cases depend on reading 14 above.
- `p3_data_reference.py` was not taught the kinds `structure_kit` and `structure_style`, so `p3-01-data.txt` must be re-recorded by its owner's usual route.

## 8. Older tests expected to break at 0.59.0

Not touched here. By kind: every test or adapter that names generator `0.58.0`, schema 34, report header `v17`, 180 streams, the stage list or count, the table list (64 tables at 0.58.0) or the page count of an empty world: the `engine_is_*`/`INTEGRATED` gates of `p6_08d_api.hpp` and `cli_sky_p608d_test.cpp` (their cases stop running, as P6-07's did at 0.54.0), `derive_sky_p608d_test.cpp` (schema 34 refusal), `db_writer_reader_test.cpp`, `inspect_report_test.cpp`, `cli_report_test.cpp`, `cli_conventions_test.cpp`, `history_engine_schema_test.cpp`, `history_chronology_schema_test.cpp`, `data_history_golden_test.cpp` with `p3-01-data.txt` (content hash of the data root with two new kinds), `data_fixed_id_test.cpp` and `data_history_kinds_test.cpp` (kind lists), the stream-count checks, and the goldens that carry the version or schema (`p0-worlds.txt`, `p1-worlds.txt`, `p3-worlds.txt`, whole-report hashes in `p3-07-report.txt`, `p4-04-markers.txt` and the like, by lead ruling L-M1). The older identity goldens (`p6-08d-identity.txt` and earlier) should hold, since their readers skip unknown tables only if each lists its own exclusions: any that compares every `table` line will see nine new ones.
