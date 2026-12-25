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

## 9. Round 2 (lead rulings R2-1 to R2-3, `p6-09-round2-rulings.md`)

Written from the rulings and spec r2 alone; the engineer's round-2 branch was not read and nothing was built. Python ran; **no C++ edit of this round has been compiled.**

### 9.1 What changed

- **Reference** (`p6_09_structures_reference.py`): the field `great_min` (40 fields, 51 meta keys); `choose_great` and `great_trial` (R2-1) with `derive` building the holds first, then choosing, then the site-owned structures; `tomb_ordinals` with `1 + (k mod T_c)` (R2-2); `outline` with `S = max(1, min(Lf, Lr) div 3)` for both cuts (R2-3); the invariant scan gains the R2-2 check (a major catacomb with at least T_c tombs without a row has a burial chamber on every main level); new vectors (`tomb_ordinals`, eight lines; `outline` for the rectangles 20 x 1, 1 x 20 and 9 x 4 steps, twelve lines); a `greatrule <grid|case> <name> chosen C stored N candidates ... tried id:rooms ...` line per hand grid and world case; `selfcheck` asserts the three rulings by hand and that the chosen structure stores what its trial stored.
- **The false SS11 line** on `structures-deep` was a reference defect: `floor_problems` asked for a great dungeon of 12 rooms although the fixture sets `floor_great` 0. It now takes the meta values and skips that part when `structures.floor_great` is 0 (`check-world` and `census`).
- **Data**: the line `great_min = 12` appended as the last line (after `great_add = 4`) of `game/data/derive/structures.toml` and of the fourteen `structures.toml` under `worldgen/tests/data/` that were byte-identical to it (`rock`, `rock/forced`, `rock/plain`, `sites`, `routes`, `marks`, `creatures`, `geo`, `geo-small`, `ferry`, `sky/sky-overlap`, `sky-small`, `sky-field`, `sky-tight`); still byte-identical. The four fixture files under `structures/` are rewritten by `grids` and end with the same line.
- **Hand grids** (23, four new): `great_second_fit` (a fallen temple with a relic on a town's reserved cell, three levels and a prize, first in the order of 9.5, stores 4 rooms as the great dungeon; a lair of three levels is second and stores 31, so it is chosen); `great_none_fit` (the same with `tuning great_min 64`: no candidate is fit, the lair is chosen as the largest); `catacomb_plain_two_levels` (twelve tombs with no row: six burial chambers on each of the two levels); `gallery_long_rough` (a goblin ruler's tomb, necropolis kit with `span_min` = `span_max` = 60: rough galleries 2 m wide and up to 96 m long, each outline six points).

### 9.2 Re-records

| File | Command | Moved |
| --- | --- | --- |
| `worldgen/tests/data/structures/grids.txt` and the 60 fixture files | `p6_09_structures_reference.py grids` | grids.txt gains four blocks; the four `derive/structures.toml` gain the last line; the kit files and `digs.txt` are unchanged |
| `worldgen/tests/golden/p6-09-structures.txt` | `p6_09_structures_reference.py golden` (inputs: the 0.58.0 worlds of `~/.cache/the-unmapped/out/p6-09/tests/worlds/`) | 2,875 to 3,299 lines: 158 old lines changed or gone, 582 new or changed. By kind: `field great_min`, `meta_keys`, four fixture hashes, `grids_sha256`; 2 `outline` vectors changed (8 x 3 steps) and 20 added; the grids `catacomb_12` (57 rows), `lair_horror_awake` (30), `goblin_tomb` (9), `goblin_warren_sealed` (9); the four new grids (368 lines); 32 `greatrule` lines; in the world cases one new meta line each, 17 table hashes and 22 report lines. No world case changes its great dungeon (each first candidate is fit) |
| `worldgen/tests/golden/p6-09-identity.txt` | `identity --check --cli <0.58.0 worldgen-cli of the p6-08d tree>` | reproduced, not moved |
| `worldgen/tests/golden/p3-01-data.txt` | `python3 -B worldgen/tests/reference/p3_data_reference.py golden` | all three lines: game/data 5b7c86f0... to 8c06112d..., geo e87d9149... to a7053ec2..., geo-small 3b9afe4c... to 927d8788... |
| pin in `worldgen/tests/history/history_alliances_data_test.cpp` | by hand | the game/data value |

After them: `selfcheck` ok, `grids --check` 61 files reproduced, `golden --check` reproduced. On the calibration world of seed 102 (1024) the reference now tries the temple (4 rooms) and chooses the mine x198 (32 rooms); seeds 32 and 174 keep their first candidate at exactly 12.

### 9.3 Readings of the rulings (continuing section 6)

29. `great_min` is the last field of the file, after `great_add` (15 says "in this order"; a new field goes last, as P6-08c's did). Range **0 to 64**: the pattern of the count fields of 15 (`catacomb_tombs` 2 to 64, `entry_search` 0 to 64), with 0 allowed because the ruling makes it the off switch. It has no `structures_order` message; out of range is the loader's range message. (`T-31` in the code.)
30. "Rooms that are not collapsed" are all the structure's `structure_room` rows with `state` other than 2: junctions of a mine (role 15) count, damaged rooms and rooms open to the sky count. SS11's `great_rooms` in the `floor` lines still leaves junctions out, as before. (`T-32`.)
31. A trial is the whole of what decides those rows: the structure built with `great` = 1, its items laid and its wear applied (12.3 keeps the rooms on the way to an item, so wear needs the items). Burrows are not laid in a trial (they change no room). A trial's counters are thrown away. (`T-33`.)
32. Trials run in the order of 9.5 and stop at the first fit candidate; later candidates are never built with `great` = 1. With `great_min` 0 no trial is made and the first candidate is chosen, which is r2's rule.
33. Holds are built before the choice, since the trial of a child mine hangs on its hold's rooms. Ids, row order and keys do not change.
34. A fatal condition met in a trial (7.4's frontier placement not fitting, a room beyond 4,096 m) is fatal, also for a candidate that would not have been chosen. Not reachable with the shipped data.
35. With `floor_great` 0 there is no great dungeon and `great_min` is not used.
36. R2-2 changes major catacombs only; a tomb with a row keeps `T_c - (T - l)` and does not use up a k.
37. R2-3 applies to every rough room with `part` 0, with S taken from the room's rectangle in local metres; a square room keeps r2's cuts.

For the lead to reconcile with the engineer: the placement and range of `great_min` (29), what counts as a room (30), and whether a trial includes wear (31).

### 9.4 C++ tests (uncompiled)

- `p6_09_checks.hpp`: `great_min` in `fields()`; `outline` by R2-3; `tomb_ordinals`; the new vectors in `vectors()`; the R2-2 check in `invariants`; `great_uncollapsed`, `GreatRule`, `great_rules()`.
- `p6_09_api_impl.hpp`: `engine_outline` draws its injected cuts with the new S. No new seam: the engine's `structure_catacomb` gives T_c only, so the ordinals are tested through the grids and world cases.
- `p6_09_property_common.hpp`: `check_floor` no longer demands 12 rooms outright (a great dungeon below `great_min` is a WARN naming the world, since "no candidate has" cannot be read from stored rows); `check_great_rule` compares a golden world with its `greatrule` line; `check_world` calls it.
- `derive_structures_p609_test.cpp`: 40 fields, 51 keys; the case "great_min is the last field, shipped 12, in range 0 to 64".
- `..._unit_test.cpp`: 23 grids; R2-3 by hand; the case on `tomb_ordinals`; the case on the four new grids' golden rows; the engine outline seam on the three new rectangles.
- `..._golden_test.cpp`: 51 meta lines; the great dungeon against the `greatrule` line.
- `..._property_test.cpp`: three cases: the golden's `greatrule` lines obey R2-1 (runs without the engine); every main level of a major catacomb with at least T_c plain tombs has a burial chamber (seeds 0 to 4 and `structures-deep`); the great dungeon has at least `great_min` uncollapsed rooms or no candidate has (the reference's line, and `verify_problem` when below).
- `cli_structures_p609_test.cpp`: `great_min = 65` stops `generate` with a message naming the field.

No pixel test was added (R2-4 is drawing only). No CMake change: every new case is in a file that already has its entry, so the partition checks need nothing.

### 9.5 Open

- Nothing here is compiled or run against the round-2 engine; `check-world --cli` waits for it.
- The property "or no candidate has" rests on the reader's recomputation and, for the nine golden cases, on the reference; a shipped world outside the golden whose great dungeon is below `great_min` only warns.
- No default world of the golden has an unfit first candidate; the rule's second branch is covered by the two hand grids and, by the reference alone, by seed 102 at 1024. A slow case on seed 102 would cover it in a world.
- Other tests that count the structures meta keys or fields outside the P6-09 files were not searched beyond a grep for `great_add` (none found).

## 10. Round 3 (lead rulings R3-1 and R3-2, `p6-09-round3-rulings.md`)

Written from the ruling text alone; the engine's round-3 change was not read and nothing was built. Python ran; **no C++ edit of this round has been compiled.**

### 10.1 What changed

- **Reference** (`p6_09_structures_reference.py`): the field `great_rank` (41 fields, 52 meta keys); `worthy` and the two passes in `choose_great` (R3-1); the candidates' key by `great_rank` in the pre-pass (R3-2); the `greatrule` line gains ` worthy <ids|->` at its end (the worthy candidates in the candidates' order); `selfcheck` asserts that a chosen structure is worthy whenever one is, that only the candidates of one pass are tried, and the `great_min` 0 choice.
- **Data**: the line `great_rank = 0` appended after `great_min = 12` in `game/data/derive/structures.toml` and in the same fourteen byte-identical copies as in round 2 (9.1); the four fixture files under `structures/` are rewritten by `grids` and end with the same line.
- **Hand grids** (31, eight new; a working mine with an empty dungeon row is the unworthy candidate): `great_worthy_beats_large` (mine of four levels, 77 rooms, unworthy and first; a lair of two levels with a monster, 21 rooms, is chosen); `great_none_worthy` (two working mines: R2-1 over all, the first is fit); `great_none_worthy_none_fit` (mines of two levels and one, `great_min` 40: both tried, the larger chosen); `great_worthy_none_fit` (`great_min` 30: an unworthy mine of 79 rooms, a fallen temple of 4 and a lair of 21: the lair); `great_rank_0` and `great_rank_1` (a lair of three levels and no prize against one of two levels and a prize: the order and the choice swap); `great_worthy_disused` (a mine abandoned in year 5000 with an empty row beats the working mine); `great_worthy_min_0` (the same with `great_min` 0: no trial, the first worthy candidate).

### 10.2 Re-records

| File | Command | Moved |
| --- | --- | --- |
| `grids.txt` and the fixture files | `p6_09_structures_reference.py grids` | eight new blocks; the four `derive/structures.toml` gain the last line |
| `p6-09-structures.txt` | `golden` (the 0.58.0 worlds of round 2) | 3,299 to 4,528 lines: `field great_rank`, `meta_keys 52`, four fixture hashes, `grids_sha256`, the eight grids, every `greatrule` line (new last part), one meta line per world case. **Four of the nine world cases change their great dungeon**: `structures-small-0-512` and `structures-dug-0-512` (x23, 83 rooms, to x24, 22 rooms), `structures-small-4-512` (x50, 82, to x64, 35) and `shipped-0-1024` (x53, 84, to x94, 20, the fifth candidate; 14 of its 26 candidates are worthy). In each the former choice was the first candidate and is unworthy. Every new choice is fit |
| `p6-09-identity.txt` | `identity --check` | reproduced, not moved |
| `p3-01-data.txt` | `p3_data_reference.py golden` | game/data 8c06112d... to a3271639..., geo a7053ec2... to 9558946b..., geo-small 927d8788... to 9349e660... |
| pin in `history_alliances_data_test.cpp` | by hand | the game/data value |

After them: `selfcheck` ok, `grids --check` 61 files reproduced, `golden --check` and `identity --check` reproduced.

### 10.3 Readings of the rulings (continuing 9.3; 37 is taken)

38. "Its owner's `dungeon` row" is the row of the structure's owner site only; a covered site's row (a member tomb of a necropolis) does not make it worthy.
    Every candidate has an owner row by 9.5, so the test is always defined. (`T-38`.)
39. The `state` of R3-1 is the structure's state of 12.1 as the pre-pass sets it, before any trial; a trial does not change it.
    So worthiness needs no build and is the same in `great_min` 0 and in the trials. (`T-39`.)
40. When a candidate is worthy, no unworthy candidate is tried with `great` = 1, also when no worthy one is fit.
    The `greatrule` line's `tried` part therefore lists candidates of one pass only. (`T-40`.)
41. `great_rank` has no `structures_order` message; out of range (2, -1) is the loader's range message, and a file without the line is the loader's missing-field refusal.
    The CLI test asks only that either message names `great_rank`.
42. With `great_rank` 1 the third key stays `-owner id` and T and prizes keep their 9.5 definitions (prizes summed over the covered sites).
    Only the first two keys swap; ids, row order and draw keys do not depend on the field.
43. With `floor_great` 0 there are no candidates, so neither `great_rank` nor worthiness is used.
    `structures-deep` keeps `chosen 0` and its `worthy` part is `-`.
44. A lair with a living inhabitant has state 1 (in use) and is worthy through its inhabitant; a lair with nobody has state 2 and is worthy through its state.
    So only structures of a living realm (in the grids: a working mine) can be unworthy.

For the lead to reconcile with the engineer: 38 and 40.

### 10.4 C++ tests (uncompiled)

- `p6_09_checks.hpp`: `great_rank` in `fields()`; `GreatRule::worthy` and `pass()`; the parser reads the `worthy` part and requires it.
- `p6_09_property_common.hpp`: `check_great_rule` wants the choice among the worthy when there is one, and "all tried" means all of the pass.
- `derive_structures_p609_test.cpp`: 41 fields, 52 keys; `great_min` is the last field but one; the new case on `great_rank` (last, shipped 0, range 0 to 1, meta key, the golden's echo lines).
- `..._unit_test.cpp`: 31 grids; the new case on the eight round-3 grids by hand.
- `..._golden_test.cpp`: 52 meta lines; the great dungeon is a worthy candidate of the `greatrule` line.
- `..._property_test.cpp`: the `greatrule` case rewritten for the two passes, `great_min` 0 and the two rank grids.
- `cli_structures_p609_test.cpp`: `great_rank = 2` and a file without `great_rank` stop `generate` with a message naming the field.

No CMake change: every new case is in a file that already has its entry.

### 10.5 Open

- Nothing here is compiled or run against the round-3 engine; `check-world --cli` waits for it.
- No world case of the golden has a pass with no worthy candidate or an unfit first worthy candidate; those branches rest on the hand grids.
- The C++ tests cannot tell "worthy" from stored rows of a generated world outside the golden without porting the dungeon read; the nine golden cases are checked against the reference's line and the rest by `verify_problem`.

## 11. Round 4 (lead rulings R4-1 to R4-4, `p6-09-round4-rulings.md`)

Written from the ruling text alone; the engine's round-4 change was not read and nothing was built. Python ran; **no C++ edit of this round has been compiled.**

### 11.1 What changed

- **Reference** (`p6_09_structures_reference.py`): the field `great_count` (1 to 8, shipped 3, last; 42 fields, 53 meta keys); `great_rank` ships as 1, `quarter_pop_2` as 1000 and `quarter_pop_3` as 3000; `choose_great` returns every great dungeon, the first one first; the `greatrule` line gains ` also <ids|->` at its end (the further great dungeons in the order chosen) and its `tried` part now runs on past the first fit candidate; the report line `great = ` (reading 47); four reader cases (`st3_great_count`, `st3_great_first`, `st14_great_extra`, `st14_great_unset`); `selfcheck` asserts the set (at most `great_count`, further ones worthy and fit, none passed over, the stored flags).
- **Data**: `game/data/derive/structures.toml` and its fourteen byte-identical copies: `quarter_pop_2 = 1000`, `quarter_pop_3 = 3000`, `great_rank = 1`, and `great_count = 3` appended. The four fixture files are rewritten by `grids`: `structures-small`, `-dug` and `-flat` follow the shipped values; `structures-deep` keeps `quarter_pop_2` 0 and `quarter_pop_3` 0 and takes `great_rank` 1 and `great_count` 3 (it has `floor_great` 0, so neither has an effect there and the fixture tests what it did).
- **Hand grids** (43, twelve new; four lairs with a monster and 2, 0, 3 and 1 prizes are the worthy, fit candidates, in the order 3, 1, 4, 2 by the shipped `great_rank` 1): `great_three_fit` (a: three, all chosen, 3 then 1 then 2); `great_four_cap` (four: 3, 1, 4; the fourth is not tried); `great_count_1` (d: the first alone, one trial); `great_count_8` (all four); `great_count_min_0` (`great_min` 0: no trial, the same rows as `great_four_cap`); `great_second_unfit` (b: lair, fallen temple of 4 rooms, lair: the temple is skipped); `great_unworthy_never` (c: a working mine, second and fit, between two lairs); `great_none_worthy_three` (e: three working mines, one great dungeon); `hold_pop_999`, `_1000`, `_2999`, `_3000` (f: quarters on 1, 2, 2 and 3 levels). `great_rank_0` and `great_rank_1` now both set `great_rank` and `great_count 1`, so they still test the order alone.

### 11.2 Re-records

| File | Command | Moved |
| --- | --- | --- |
| `grids.txt` and the fixture files | `p6_09_structures_reference.py grids` | twelve new blocks, two tuning lines on each rank grid; the four `derive/structures.toml` |
| `p6-09-structures.txt` | `golden` (the 0.58.0 worlds) | 4,528 to 6,481 lines: `field great_count`, `meta_keys 53`, the changed shipped values, the quarter vectors, the fixture hashes, the twelve grids, every `greatrule` line, the four reader cases, and every world case but `structures-deep-0-512`'s great part. **World cases by great dungeons: none 1 (`structures-deep`), one 1 (`structures-small-3-512`), two 3 (`structures-small-0`, `-1`, `structures-dug-0`), three 4 (`structures-small-2`, `-4`, `shipped-0-1024`, `shipped-1-1024`)**. `holds` with quarters on two or more levels rise (shipped-0-1024: 6 to 37 of 39) |
| `p6-09-identity.txt` | `identity --check` | reproduced, not moved |
| `p3-01-data.txt` | `p3_data_reference.py golden` | game/data a3271639... to cfc10ede81c7c75ac33ddd5364dd5ee0f477c930efa3457d5a0621475498a4af, geo to ee08a53f..., geo-small to 98c9ca37... |
| pin in `history_alliances_data_test.cpp` | by hand | the game/data value |

After them: `selfcheck` ok, `grids --check` 61 files reproduced, `golden --check` and `identity --check` reproduced.

### 11.3 Readings of the rulings (continuing 10.3)

45. "The remaining worthy candidates" are those after the first great dungeon in the order: the worthy ones before it were tried and are unfit.
    So the whole rule is one walk over the worthy candidates, choosing each fit one until `great_count` are chosen.
46. A first great dungeon chosen by a fallback (no worthy candidate is fit, or none is worthy) has no further ones.
    In the first case every worthy candidate is unfit; in the second none is worthy, also when the others are fit.
47. The report line is `great = <first>` followed by `/<id>` for each further one in ascending id, and `great = 0` with none.
    The stored rows do not record the order of choice, so only the first can be told apart; **the engine's format may differ**.
48. ST3 is static: more than `great_count` rows with `great` 1 names the row that passes the count in id order, and a missing flag on the row `structures.great` names names that row, both `x<id> has a bad value`.
    A flag within the count that the rules do not give, and a further one unset, are ST14 (`x<id> differs from the rules`).
49. A candidate's fitness is judged alone, by the round-2 trial on a copy with counters of its own; it does not depend on which others are great.
    Ids and row order come from the pre-pass before any trial, so no stored row depends on the trials.
50. With `great_min` 0 the great dungeons are the first `great_count` worthy candidates, untried; with no worthy candidate, the first candidate alone.
    This follows 46: the pass over all candidates never gives a further one.
51. `great_count` counts the first great dungeon ("in all"): the shipped 3 is one and up to two further.
    `structures.great` and the floor SS11 (`great_rooms`) mean the first.
52. The trials stop at the fit candidate that fills the count; otherwise they run to the end of the worthy candidates.
    So `tried` may hold unfit candidates after the first chosen one (the `greatrule` line of `great_second_unfit`).
53. `great_count` has no `structures_order` message; 0 and 9 are the loader's range message, a file without the line its missing-field refusal.
    The CLI test asks only that the message names `great_count`.
54. R4-4: the sky identity test drops the nine `structure*` tables by name, as the P6-09 identity test does; hooks and every other line stay compared.
    Its golden is not re-recorded.

For the lead to reconcile with the engineer: 47 (the report line) and 48 (which check and which id a wrong `great` flag gives), then 46 and 50.

### 11.4 C++ tests (uncompiled)

- `p6_09_checks.hpp`: `great_count`, the new shipped values; `great_ids`, `uncollapsed_of`; `great_uncollapsed` and the floor's `great_rooms` read the row `structures.great` names; `GreatRule::also`, `all()`, `tried_rooms()`; the parser requires the `also` part.
- `p6_09_property_common.hpp`: at most `great_count` flags, the first among them, further ones fit; the stored set equals the reference's on golden cases.
- `derive_structures_p609_test.cpp`: 42 fields, 53 keys (four pins); `great_rank` shipped 1 and last but one; the new case on `great_count`, the quarter values and the four reader cases; the meta case.
- `..._unit_test.cpp`: 43 grids; the new case on the twelve round-4 grids by hand; the rank grids' tuning lines.
- `..._golden_test.cpp`: 53 meta lines (two pins); the set of great dungeons.
- `..._property_test.cpp`: the `greatrule` case rewritten for further great dungeons; the world cases by number (1, 1, 3, 4).
- `cli_structures_p609_test.cpp`: `great_count` 0, 9 and missing.
- `derive_sky_p608d_property_test.cpp`: R4-4.

No CMake change.

### 11.5 Open

- Nothing here is compiled or run against the round-4 engine; `check-world --cli` waits for it.
- The base world of the reader cases (`structures-small` seed 0) has two great dungeons, so `st3_great_count` flags two more rows; no reader case starts from three.
- No world case has a first great dungeon chosen by a fallback; that branch rests on the hand grids.
- The viewer's `--expect-great` check and the scan witness `great_dungeon` were not looked at.

## 12. P6-09d richer holds (spec `p6-09d-richer-holds.md` r1; generator 0.60.0, schema 35, report v19)

Written from the spec alone, on branch `p6/09d-tests`. No C++ was compiled or run: this machine's one build was the engineer's.
Everything in Python was run; everything in C++ is unverified until integration builds it.

### 12.1 Files

Reference, `worldgen/tests/reference/p6_09_structures_reference.py`:

- `use_060()` is the default; `--059` gives the 0.59.0 rules (42 fields, 11 counters, report v18).
- Before any change the 0.59.0 golden, the 61 grid and fixture files and `selfcheck` reproduced.
  After the rules were added, `golden --059` still reproduced HEAD's golden byte for byte (run before the grids file was rewritten; afterwards only its `grids_sha256` line differs, since the mode reads the file on disk).
- New: the covers of spec 2, H1 to H6, the floor hold, the four counters, the five report lines, `hold_invariants` (spec 17, invariants 2 to 7).
- New commands: `holds-golden`, `holds-grids`, `holds-identity`, `holds-vectors`, `holds-census` (each with `--check` where it writes).

Recorded by the reference, never from the engine:

- `worldgen/tests/golden/p6-09d-holds.txt` (new): constants, the eight fields, meta keys, order messages, fixtures, 165 vectors (covers, small rules, keyed draws), 24 hand grids with rows, counters and report lines, 13 world cases (six tables, 13 meta lines, 10 report lines, one line a hold), 17 reader cases.
- `worldgen/tests/golden/p6-09d-identity.txt` (new): the `hash --detail` lines and history report hashes that must not move, from the 0.59.0 CLI on seeds 0 and 1 at 1024.
- `worldgen/tests/golden/p6-09-structures.txt` (re-recorded at 0.60.0, ruling L-M1 as far as it applies): of 6,481 lines 125 moved, all `report` lines and four `table` lines of the `structures-small` and `shipped` world cases.
  All 4,944 lines of grids, vectors, kits and the `structures-deep`, `-dug`, `-flat` tables are unchanged.
- `worldgen/tests/data/holds/grids.txt` and the fixtures `holds-off`, `holds-nowear`, `holds-tight` beside it.
- `worldgen/tests/data/structures/grids.txt`: 16 tuning lines added to the eight hold grids (T-1).
  `structures-small/derive/structures.toml` has the eight lines; `structures-deep`, `-dug`, `-flat` keep 42 lines and so run with the absent values.

C++ (all uncompiled):

| File | Covers |
| --- | --- |
| `derive/p6_09d_checks.hpp` | port of the covers and small rules, readers of the golden and the grids, `hold_invariants`, `hold_report_lines`, `hold_facts` |
| `derive/p6_09d_api.hpp` | the world cases, `check_hold_world` (both scans, both readers, report lines) |
| `derive_structures_p609d_test.cpp` | fields, ranges, order message, fixtures, 65 keys; the 17 reader cases in both readers; ST5 under `hold_wear` 0; report v19 |
| `derive_structures_p609d_unit_test.cpp` | covers by hand, small rules by hand, vectors, keyed draws, each hand grid by hand, `engine_grid` against the golden |
| `derive_structures_p609d_golden_test.cpp` | 10 world cases at 512; slow: three at 1024, the RH4 witness, the identity golden |
| `derive_structures_p609d_property_test.cpp` | invariants on shipped seeds 0 to 9 and the three fixtures at 512; `hold_wear` changes states alone; two runs and four threads; RH7 as a WARN |
| `tools/worldgen-cli/tests/cli_structures_p609d_test.cpp` | report v19 and meta from the CLI; a tuning file without the eight lines; the order and range refusals |

CMake: `SHARD` lines `structures-p609d`, `-unit`, `-golden`, `-property`; `SLOW slow-structures-p609d` (suite `structures-p609d-slow`); CLI shard `structures-p609d`.

### 12.2 Old cases changed, and why

- `p6_09_checks.hpp`, `p6_09_api.hpp`: version 0.60.0, report v19, 50 fields, 15 counters, `absent_060()`, `fixture_tuning` fills absent values, the new last order message, `holds-*` fixtures under `data/holds/`.
- `p6_09_api_impl.hpp`: `with_fixture` gives absent values to fields a fixture file lacks; `fill_grid` sets every field by name after `StructuresTuning{}` (T-21).
- `derive_structures_p609_test.cpp`: 42 to 50 fields, 11 to 15 counters, 53 to 65 keys; the three old fixtures pinned at 42 lines; the default-tuning case accepts the shipped or the absent value for the eight fields (T-21); the report block is 37 lines.
- `..._golden_test.cpp`: 65 meta lines, 37 report lines. `..._unit_test.cpp`: 15 counters a grid.
- `..._property_test.cpp`: a plan room of a hold may be damaged at decay 2 or more and is never collapsed (was: always intact).
- `cli_structures_p609_test.cpp`: the version.

### 12.3 Readings (an asterisk: the lead should rule)

- T-1*. The eight P6-09 hold grids are run with `hold_rich` 0 and `hold_wear` 0, so they stay tests of P6-09 10 and their rows do not move.
  The new rules have grids of their own.
- T-2. The lot rows of a gallery are the kind-12 parts whose `ref` is the gallery's `seq`.
- T-3. Only below plots that a tunnel serves are groups; an unserved one stays as built.
- T-4. A hub is laid when the room count is 0 (`hold_rooms_min` and `_max` both 0): the level has the hub alone and nothing is dropped.
- T-5. A bare level adds 1 to `hold_bare` and nothing to `rooms_dropped`.
- T-6*. Link widths: a sunk hall's descent link is 2 x sc(1) wide; a row's link has the row part's width.
- T-7*. With `hold_wear` 1 room 1 of a worn hold may be damaged like a plan room. Section 9 names plan rooms; section 13's ST5 does not mention room 1.
- T-8. "The as-built choice" among halls of equal area is the hall P6-09 10 would have named.
- T-9. Report counts: an added room has `part` 0, is not room 1 and lies on a level of kind 7 or 8; junctions (role 15) are left out of room counts.
- T-10. The floor hold is chosen among all holds, standing ones before ruined ones, then by people, then settlement id.
- T-11*. ST5's "exactly one room of role 3": the spec gives no message for a hold with two or none, so no reader case covers it.
- T-12. `hold_unroomed` adds 1 for a hall and 1 plus its rows for a gallery.
- T-13. A gallery part has two points; its cover's width is the part's `width`.
- T-14. A hub has role 5; the hub's candidate (0, 0) is centred on room 1's centre.
- T-15. A sunk hall keeps its plan tunnel as its tree link (a stair or shaft with `part` > 0), and a loop tunnel between two sunk halls stays a tunnel on their level.
- T-16. The `holds` line keeps its third count as built.
- T-17. Test data lies in `worldgen/tests/data/holds/` (the spec's name); the CTest names are the brief's.
- T-18. The new ST0 reader cases give the old messages: `structure: meta differs`, and `code meta_value_invalid` for a missing key.
- T-19. A wrong counter is seen by ST14 alone and reads `structure: meta differs`; a wrong `lots` or state reads `structure: x<id> differs from the rules`.
- T-20. A hand grid with one hold would always hold the floor hold, so every grid but the three floor grids sets `hold_floor` 0.
- T-21*. The spec does not say whether `StructuresTuning{}` holds the shipped or the absent values of the eight fields. The tests accept either and never rely on it.
- T-22. The identity golden keeps the `schema` line (schema stays 35) and drops `file`, `table meta` and five tables; `structure_site` is compared.

### 12.4 Measured by the reference (its own rows; not the engine)

- 512, seeds 0 to 9: rooms a hold by people band, medians 12, 21, 39. Used levels 551; 91% with five rooms, 94% with three (RH3 asks 98%). `hold_bare` 0.
  Unroomed parts 5 of 5,248, in 4 of 10 worlds (RH5 asks 0 in 90% of worlds). 103 of 104 worn holds show wear; damaged plan rooms 46%.
- 1024, seeds 0 to 2: medians 12, 21, 37; 423 and 430 of 438 levels; unroomed 0; the census's poorest floor hold has 43 rooms.
- RH4's witness (seed 2 settlement 12): three levels of 13, 12 and 12 rooms, 37 in all.
- `holds-off` on seeds 0 and 1 at 512 gives the six `table` lines the 0.59.0 golden held for `structures-small` (invariant 8).
- `holds-nowear` against shipped on seed 0: `structure_room` alone differs, 21 rows, the state only.

RH3 and RH5 are 1024 targets for validation; the 512 figures above are a warning, not a finding.

### 12.5 Not done

- No hold picture and no pixel hashes in the reference (spec 19 names the hold picture); drawing is untested.
- `p3_data_reference.py` is not extended; the data hash pins and `*-worlds.txt` are not mine.
- `check-world` and `census` of the old commands do not yet print RH2 to RH9; `holds-census` does.
- Tests and goldens of older stages that carry `0.59.0` or `report v18` are untouched.
- `game/data/derive/structures.toml` is the engineer's; the CLI test sets the eight lines itself.
- No reader case for ST7's "descent link from room 1 may carry a part" as a positive case beyond the base world passing.

### 12.6 What integration must check first

1. Build the two new headers and five new files; expect small compile faults.
2. `p6_09_api_impl.hpp`: `fill_grid` and `with_fixture` name the eight new struct members as the field names; the counter order must be that of `structures_counter_keys`.
3. `worldgen-tests-structures-p609d-unit` first (grids), then `-golden`. A grid difference is a reading: T-6, T-7, T-14 and T-15 are the likely ones.
4. `worldgen-tests-partition`: the new slow suite name.
5. The rulings on T-1, T-6, T-7, T-11 and T-21.

## 13. P6-09d r3 (spec `p6-09d-richer-holds.md` r3: H7 to H10, RH12 to RH18; lead rulings L-38 to L-41)

Written from the spec alone, beside the engineer and without reading `structures_hold_rich.cpp` for the r3 rules. **No C++ was compiled or run** (the machine rule of this task): every C++ file below is uncompiled, and every assertion that "runs now" was checked against the golden by a Python mirror instead.

### 13.1 Files

- Reference `worldgen/tests/reference/p6_09_structures_reference.py`: `use_060_r3()` beside `use_060()` (the thirteen fields absent = r2), H7 to H10, the four counters, the nine report lines, invariants 10 to 16 in `check-world` (with `--r2-world` for a world made with the r3 fields absent), `holds-census` with RH12 to RH17 and the poorest hold, `holds-facts` (a debug dump of the hand grids), `selfcheck` (r3), `selfcheck --r2`.
- Golden `worldgen/tests/golden/p6-09d-holds.txt` (8,386 lines) and `p6-09-structures.txt`, both from the reference only. New line kinds: `order3`, `vector3` (212 lines and 252 draws), `case <name> hold3`, `reader_count`. 21 world cases: the thirteen names of r2 and `holds-r2-<seed>-512|1024` (eight), which keep r2's rows. The gate `holds-golden --r2-golden`: 0 r2 lines moved in the `holds-r2`, `holds-off`, `holds-nowear` and `holds-tight` cases; the `shipped-*` cases are re-recorded (no r2 line survives with the switches on).
- Hand grids `worldgen/tests/data/holds/grids.txt`: the 24 of r2, each now with the lines that switch r3 off, then 29 grids `r3_<name>`, each followed by its twin `r3_<name>_r2` (hash lines only in the golden). Fixture `worldgen/tests/data/holds/holds-r2/` (a 50-line tuning file with `hold_wear` 1). `structures-small/derive/structures.toml` has 63 lines.
- C++: new `p6_09d_r3_checks.hpp` (the port of the small rules, `vectors3`, the r3 scan `hold_invariants_r3`, `hold_report_lines_r3`, `hold3_facts`, `levels_alike`), `derive_structures_p609d_r3_unit_test.cpp` (15 cases, in the entry `-structures-p609d-unit`), `derive_structures_p609d_r3_property_test.cpp` (8 cases, the entry `-structures-p609d-property-b`); amended `p6_09_checks.hpp` (63 fields, 19 counters, two order messages), `p6_09_api_impl.hpp` (`fill_grid` binds `kept_book` and `kept_chronicle`), `p6_09d_checks.hpp`, `p6_09d_api.hpp`, the four P6-09d test files, the counts in four P6-09 test files and the CLI test. CMake: two sources, `SHARD structures-p609d-property-a` and `-property-b`; the slow entry is unchanged (its new cases are in the golden test file's slow suite).

### 13.2 Readings (the integrator compares each with the engine's; an asterisk: the lead should rule)

- **T-1*** The den's half sizes of a rough hold are drawn at key (4096λ + 4089, k = 0 and 1); 4090 is the form, 4091 the hub shift, 4092 the side as at r2.
- **T-2*** The reach box T: the four corners of each stored rectangle of level −1 are carried into the entrance's frame; the least local metre is halved downwards and the greatest upwards.
- **T-3** B, the base of the hub shift, is the placed centre of the hub above (room 1's centre for level −2), not the wanted one.
- **T-4** A quarter room's long side `a` is not cut to its parent when the parent is the hub.
- **T-5*** A leg that finds no place is dropped with every leg that would hang from it; each counts 1 in `rooms_dropped` and takes no further draw.
- **T-6** In a burrow, arms j ≥ 2 have two legs; three only when the hold has two arms.
- **T-7*** A cellar level's two legs use the arm indices 1 and 4 with no drawn length (e = 0, the base), and its chambers the keys 16 + n, also when `hold_forms` is 0.
- **T-8*** The strongroom is laid after the quarter rooms, off the latest leg of the deepest hubbed level, also when `hold_cellars` is 0.
- **T-9** Whether a hold gets a strongroom is decided before laying: it has a member-site prize that is not bound for a sealed horror's chamber, and a hub below level −1.
- **T-10** "Largest tree depth, ties the larger seq" picks the leg laid last among the deepest.
- **T-11** The hub is not tested against join covers (it is laid before them); every room after it is.
- **T-12*** The wear floor's "no room of the hold is collapsed" covers the whole hold, delving levels included.
- **T-13** A room collapsed by the floor overrides its drawn damage state; the floor counts in `hold_wear_floor` only when it changes a row (`r3_fallen_all_kept`: 0). The floor takes the last room in seq order that may collapse and has no room behind it, else the last gallery tunnel that may cave in; a great hall is damaged when no room of the hold is.
- **T-14** "A site of u" in 9.2 is a site whose settlement is u with role 4.
- **T-15** `hold_joined` counts a sunk hall with two plan tunnels once (two join links, one head).
- **T-16*** The item rows of 9.2 are appended after all P6-09 items of the structure, skipping a (kind, ref) already there.
- **T-17** Report header: `# worldgen report v19` (L-38), though spec 15 says v20.
- **T-18** The grid "an item behind every gallery" is four sunk plot halls around a cellar hub (`r3_fallen_all_kept`).
- **T-19** Grid lines `kept_book <id> <settlement>` and `kept_chronicle <id> <settlement> <site>` are bound in `fill_grid` through `SpellbookTableRow.settlement` and `ChronicleRow.settlement`, `.site`; the engine's input structs may name them otherwise.
- **T-20** The C++ census takes a population level to be a hubbed level down to `quarter_levels_max` with a quarter room; the spec's "−2 … −Q_P" is the same wherever no level lost all its rooms.

### 13.3 Measured by the reference (its own rows, not the engine's)

Seeds 0 to 9 at 512 (and seeds 0 to 2 at 1024): RH12 levels reaching 700 per mille 96.3% (97.1%), rough 96.6% (96.4%), above 1,500 per mille 0.5%; RH13 quarter rooms median 104 m² against rows 187 m² (96 against 168), holds with half the hall level's dwellings on each level 93.1% (90.8%); RH14 alike 0 of 40 (0 of 35), turns rough 100%, hewn 13.9% (20.5%); RH15 thin levels 0 of 277 (0 of 226); RH16 every fallen hold marked and broken, by the floor 3.8% (10.3%), collapsed plan rooms 29.0% (28.2%); RH17 holds with an item 29.4% (15.6%), 33 (11) strongrooms, every world with a kept item. Every floor holds in all thirteen worlds. `rooms_dropped` about doubles against r2 (seed 0 at 512: 28 against 13), which RH18 bounds through RH6: validation's to measure. A fault found on the way: the census's rough and hewn split read the descent column for the shape; fixed before these figures.

`check-world --tuning holds-r2 --r2-world` on three r2 worlds made by the 0.60.0 r2 engine: 0 differences each.

### 13.4 Not covered

- Invariant 11, invariant 16's free-level test and the per-hold `alike` word of the `hold3` lines are in the reference's scan only, not in the C++ port.
- The witnesses seed 42 settlement 55 and seed 25 settlement 7 at 1024 have no golden line (no world of those seeds was at hand); their slow cases assert the spec's words on the rows.
- `hold_wear` 2 against 1 on one world with the other r3 rules on (no fixture for it); RH13 and RH18 as C++ cases (the tried-room count is not in the tables).
- No `--hold-plan` picture case for a join or a collapsed plan row; the reference draws no picture.
- `p3_data_reference.py` is not extended; `game/data/derive/structures.toml` still has 50 lines in this worktree (the engineer's file), so `p3-01-data.txt` and the world hash pins are the integrator's.

### 13.5 What integration must check first

1. Compile the three new files and the amended headers; expect small faults.
2. `-structures-p609d-unit`: `vector3` lines first (a difference is one small rule), then the grids: T-1, T-2, T-5, T-7, T-8, T-12 and T-16 are the likely readings.
3. `fill_grid` (T-19) and the counter order of `structures_counter_keys` (19 names).
4. `check-world --tuning shipped --cli` on r3 worlds before any pin is recorded.

## 14. P6-09d r4 (spec `p6-09d-richer-holds.md` r4: 8.2 chained orthogonal joins, 7.4 a den's least depth; lead rulings L-46, L-47)

Written from the spec alone, on branch `p6/09d-r4-tests`, without reading the engine's r4 code and **without a compiler** (another agent held the build slot): the C++ files of this section have never been built. The reference ran; every golden line below is its output.

### 14.1 Files

- **Reference** `worldgen/tests/reference/p6_09_structures_reference.py`: `use_060_r4()` is now the default mode (`--r3`, `--r2` and `--059` select the earlier ones; `selfcheck --r3` still passes). New: the block "P6-09d r4" (`chain_block`, `chain_route`, `chain_anchor`, `chain_points`, `chain_candidates`, `chain_level`, `chain_scan`, `polyline_walk`, `r4_grid_defs`, `r4_vectors`, `r4_selfcheck`, `r4_gate`, `r4_reader_cases`, `holds_census_r4`), the den bound in `quarter_size` and `_lay_quarters`, the 8.2 room order in `build_hold_r3`, the third count of `hold_joins`, invariants 17 to 19 in `hold_invariants_r3` and `check_world` (flag `--r3-world` for a world of the r3 engine). `holds-golden` needs `--r3-golden FILE` (the golden as r3 recorded it: `git show 0caf051f:worldgen/tests/golden/p6-09d-holds.txt`) or `--no-gate`.
- **Data** `worldgen/tests/data/holds/grids.txt` (124 grids: the 82 of r3, 14 grids `r4_<name>` each with its twin `r4_<name>_r3`, and 14 twins `r3_<name>_r3`, see T-31); the new fixture `worldgen/tests/data/holds/holds-r3/` (r3's shipped tuning: a 63-line file, with kits and `digs.txt`); `worldgen/tests/data/structures/structures-small/derive/structures.toml` (the shipped copy: `hold_row_deep_max = 7` in place of 6, and the appended lines `hold_join_chain = 1` and `hold_den_deep_min = 2`, 65 lines). `game/data/derive/structures.toml` and the copies in the other test data roots were **not** touched (the engineer's).
- **Goldens** `p6-09d-holds.txt` (12,444 lines) and `p6-09-structures.txt` re-recorded. The gate (`r4_gate`) found **0 moved lines** among: every `table` and `row` line of the 24 r2 grids and the 29 `_r2` twins; the table lines of every r3 world case (`holds-r2-*`, `holds-off-*`, `holds-nowear-*`, `holds-tight-*` unchanged; r3's `shipped-*` lines are now the lines of `holds-r3-*`); the four hold fixture hashes; and the 174 table lines of the 29 r3 grids derived again with `hold_join_chain` 0, `hold_den_deep_min` 1, `hold_row_deep_max` 6. In `p6-09-structures.txt` all 4,944 grid, vector, kit, style and `structures-deep/-dug/-flat` table lines are unchanged; the shipped cases moved, as 19.2 says. New line kinds: `vector4` (137), `grid <name> join` (25), `case <name> joins4` (29), `reader d_st7_join_diagonal`.
- **C++** new: `derive/p6_09d_r4_checks.hpp` (the port of 8.2, `vectors4`, the scan `hold_invariants_r4` with `JoinStats`, `den_stats`), `derive_structures_p609d_r4_unit_test.cpp` (in `-structures-p609d-unit`), `derive_structures_p609d_r4_property_test.cpp` (in `-structures-p609d-property-b`, as 19.2 says; it is one file so that it can move to a `-property-c` by one SHARD line). Amended: `p6_09_checks.hpp` (65 fields, absent values), `p6_09d_r3_checks.hpp` (`chain_block`, `polyline_walk`, `chain_straight`; with the chain on the r3 scan leaves the joins to the r4 scan; the join cover of invariant 12; the den bound; invariant 19; three counts), `p6_09d_api.hpp` (`cases_r3_512`, `cases_r3_1024`, 29 world cases, the r4 scan in `check_hold_world`), the counts in `derive_structures_p609d_test.cpp`, `_unit_test.cpp`, `_golden_test.cpp` (with the `holds-r3` cases, the `joins4` comparison and the two slow cases: seed 42 settlement 55 reworded, seed 18 settlement 23 new), `derive_structures_p609_test.cpp`, `_golden_test.cpp`, `cli_structures_p609d_test.cpp` (65 fields, 84 meta keys, 23 reader cases, 32 kept meta lines), and `derive_structures_p609d_r3_unit_test.cpp` (T-31).

### 14.2 Readings (the integrator compares each with the engine's; an asterisk: the lead should rule)

- **T-21\*** The third count of `hold_joins` is "joined heads whose join's `a` is not a hub" (spec 15). Ruling L-46 calls it "the forced joins". The tests follow the spec; forced joins cannot be read from the rows.
- **T-22** o(h): the sunk plot halls of the level by part seq, then its galleries by part seq (r3's order of heads).
- **T-23** Invariant 17, "the first point touches `a`": when no block cell of the first point lies in `a`'s cover, the point must be an end point of `a` (a hall's centroid, a gallery's first or last point). That is 8.2's "no such i" case: a hall whose centroid lies outside its cover, and a gallery whose cover does not reach its end point (a gallery of width 1 has an empty cover).
- **T-24** A join "passes" a room when a lattice point strictly between the two end points of its stored polyline has a block cell in the cover of the hub or of a plan room of the level that is neither its `a` nor of its `b`'s group. Added rooms are not counted (invariant 12 keeps them off join covers).
- **T-25** Not a reading, for the integrator's eye: 8.2 says a block that holds a connected and an unconnected room at the same step is blocked, that `a` is the room connected first, and that a forced join is the first candidate in key order read against connected rooms only. The reference does exactly that.
- **T-26** The rooms a forced join **passes** are counted only at walk points strictly between its ends (0 < j < i), each room once.
- **T-27** Invariant 19 is tested on the lesser side of a den against min(2, `hold_den_deep_min`): a den is at least two steps long whatever the bound. The den bound is not capped by `hold_row_deep_max`, and invariant 12's depth bound is the larger of the two.
- **T-28** A candidate with c = 1 exists only for a route with a corner; p is the position in P (the hub 0, then the joined heads in join order).
- **T-29** A sunk hall with several hall tunnels has one join link per tunnel (r3's T-15), all with the same `a` and points; the first is the tree link; `hold_joined` counts the head once.
- **T-30** The rows of a gallery are its dwelling rows (part kind 12 with the gallery as `ref`) that are rooms, in part seq order.
- **T-31** The spec lets the r3 grids move. Fourteen do (`R3_MOVED` in the reference; the gate proves the set). Their r3 rows are kept as twins `r3_<name>_r3` (the grid's lines and the three r3 values), and `derive_structures_p609d_r3_unit_test.cpp` reads those through `g3()`, so the r3 hand facts still stand as "absent = r3" cases. Not asked for by the spec.
- **T-32** `hold_joins` prints three counts whatever the switches, so the line reads `x/y/0` in the r2 and r3 cases and every case's report lines move.
- **T-33** The reader case `d_st7_join_diagonal` moves the middle point of a three-point join off both axes and expects ST7's message `structure: x<id> link <seq> is malformed`.
- **T-34** The golden's 512 cases of r3's rows are made with a new fixture, `holds-r3`, since the hold fixtures of r3 are 50-line files.

### 14.3 Measured by the reference (its own rows, not the engine's)

The eight shipped golden worlds (seeds 0 to 4 at 512, 0 to 2 at 1024): 330 joins, 152 (46%) from a hub, none passing a room, **no forced join**, the longest 52 m, at most 5 joins on one hub. Dens 1,588, none under two steps (83 at r3's values), 542 (34%) two steps deep or less, above the "about a quarter" 18.2 expects: validation should measure it on the 200 worlds.

### 14.4 Not covered

- Nothing was compiled or run in C++. Expect small faults in the three new files.
- No generated world of the reference holds a forced join: the forced rule rests on the grid `r4_forced` and the scene vectors.
- `check-world --cli` and the census on the 200 calibration worlds (19.2 asks for 0 differences before any golden is recorded) were not run: there was no r4 engine. The goldens were recorded without that gate.
- Invariant 18 on engine rows is proven only by the reader (ST14) and by the passing count against the golden's.
- The r3 unit file was not re-run; a hand fact there that takes a bound from `shipped_tuning()` now reads `hold_row_deep_max` 7 against r3 rows.
- The slow witnesses (seed 42 and seed 18 at 1024) were written from the spec's words; the reference had no such world.
- Not done: the data-hash pins, `p3_data_reference.py` (it names no hold field), the `--hold-plan` picture of the CLI test, hash cases, the 2048 set.

### 14.5 What integration must check first

1. Compile; then `-structures-p609d-unit`: the `vector4` lines (a difference is one small rule of 8.2), then the grids by their `join` lines: T-22, T-23 and T-30 are the likely readings.
2. `-structures-p609d`: 65 fields, the two shipped lines in `game/data/derive/structures.toml` in the order `hold_join_chain`, `hold_den_deep_min`, and the message of `d_st7_join_diagonal` (T-33).
3. The `holds-r3-*` cases: the engine with the two fields absent and `hold_row_deep_max` 6 must give r3's table hashes.
4. `check-world --tuning shipped --cli` on r4 worlds before any pin is recorded; a world with a forced join is worth finding for the hash cases.
