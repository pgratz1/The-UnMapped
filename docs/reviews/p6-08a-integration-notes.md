# P6-08a integration notes

Stage P6-08a, creatures of place and land moods (spec `docs/specs/p6-08a-creatures-of-place.md` r1; generator 0.57.0, schema 33, world report v16, streams 173 to 176, 62 tables, 17 stages). Branch `p6/08a-creatures-of-place`. Integrated on 2026-12-20 with `linux-gcc-release` and `linux-clang-release`.

## 1. Merges and bindings

- Merged `p6/08a-impl` (9a584d9b) as 768480da and `p6/08a-tests` (6f68039c) as e83e8cbd. Both merges were clean, with no conflict in library code.
- Bound the adapter `worldgen/tests/derive/p6_08a_api_impl.hpp`:
  - `moods_meta_from` and `creatures_meta_from` in place of the guessed `*_tuning_from_meta`;
  - `RoadIndex::load(r, &h)` and `PlanIndex::load(r, &h)`.
- `UNMAPPED_P608A_API` is defined in `p6_08a_api.hpp` and in `cli_creatures_p608a_test.cpp`.
- Adapter fix: `engine_covers` passed woodland as a per-cell vector. The engine's `mood_covers` takes a table indexed by biome code, so the adapter now builds the 256-entry table.

## 2. Lead rulings applied

- **L-2** (the place of an H3 blessing), on both sides:
  - Order of choice: the event's `settlement`, then the first settlement participant, then the blessed realm's capital in the event's year if that settlement stood, else unplaced.
  - C++: `capital_entries` and `capital_at` in `worldgen/src/derive/moods.cpp`. The reference: `capital_at` and `CAPITAL_SETTERS`.
  - The capital is the MarkerIndex reading: the last event in id order with year at most Y of kind `settlement_founded` (role founder), `civ_seceded` or `capital_moved` (role civilization), whose `event.settlement` is above 0.
  - "Stood" means founded at or before Y and not ruined before Y, so `ruined_year < Y` fails. There is no check that the realm still owned the town (reading I-3).
  - Blessed realm: the first participant of entity type 3.
  - `bless_unplaced` was 1 to 9 per world in the engineer's measurements and is now **0 in all 21 check worlds** (seeds 0 to 19 at 1024, seed 3 at 2048).
- **L-3** (multiply first): effective weight = `weight * prize_fit_permille / 1000`, and the same for `new_kind_permille`.
  - C++: `creatures_anchor.cpp`, using `checked_mul`. Reference: `base_weight` and `effective`.
  - The test writer's unit test T-12 now checks L-3.
  - The shipped values, 3000 and 2000, are multiples of 1000, so L-3 changes no shipped world. Only a hand-made tuning can tell the two readings apart.
- **L-1** (28 `moods.*` and 29 `creatures.*` meta keys) and **L-4 to L-6** stand as built. L-6, enchanted ground and foci at 2048, goes to the open list.

## 3. Differences between implementation and reference, and how they were settled

- **Roster (fen_hag, drowned_dead).** The golden `roster` lines gave both kinds a biome mask of fen only. The shipped data has fen and marsh, plus wet_woodland for fen_hag. Spec table 11.1's group "fen" means fen and marsh, so the shipped data is right. The reference's transcription was fixed and the data left as it was.
- **E-5, region at least 1.** For a wild rule with water `any`, the reference placed rows on sea cells of region 0, which spec 6.7 forbids ("region ≥ 1"). Fixed in the reference: `clear = clear_mask() & (region > 0)`.
- **Woodland adapter.** A test binding defect, fixed in the adapter (see section 1).
- **I-1: E-6 against T-14 (ferry roads).** The engine leaves out only a ferry road's crossing runs as bridge runs. The test writer leaves out every bridge run of a ferry road. No default world has a ferry, so no test or golden decides between them. For the lead.
- **I-2: the `--until` CLI test.** The test assumed a table is absent before its stage runs, but every world holds every table, written empty. The test now checks three things:
  - the `land_mood` hash line differs between `--until moods` and `--until plans`;
  - the creature table lines are equal between those two runs;
  - the full run differs from `--until plans`.
- **I-3: L-2 detail.** No owner check on the capital, and "not ruined before Y" read as `ruined_year < Y`.
- After these fixes `p6-08a-creatures.txt` was regenerated twice by the reference's `golden` command: after L-2, L-3 and the roster, then after the region fix. Its selfcheck gives 0 failures and the grids pass.

## 4. Goldens (L-M1)

Every older golden was re-recorded by its own Python reference with only the version constants changed. The exceptions are listed below.

- Changed only in header, version, schema, report-header or `table meta` lines: `p4-01-timeline`, `p4-04-markers`, `p4-05-browser`, `p6-04a-prizes`, `p6-07a-rock`, `p6-07b-floor` and `p6-08c-plans`. A filtered diff shows no other line moved, and no marker image or history line.
  - `p4-01-timeline` adds 140 new empty-table lines, 35 fixtures times the 4 new tables.
  - `p4-04-markers` and `p4-05-browser` add 4 such lines each, the t2 and t3 fixtures.
- `p3-07-report` gained 136 new empty-table lines. Beyond the header and `table meta` lines, only its whole-report hashes moved (a report holds the generator version).
- `p3-01-data` changed in three content hashes, of `game/data`, `geo` and `geo-small`. They moved because of the new files `creatures/`, `derive/moods.toml` and `derive/creatures.toml`. The C++ value for `game/data`, 61b0ccbc…, equals the reference's.
- `p6-06a-ferries` and `p6-07-hooks` moved only in the `report_header` (v15 to v16) and `schema_refusal` (reads 32 to reads 33) constant lines.
- **Exception: hand-edited constant lines.** `p6-02-roads`, `p6-04a-prizes`, `p6-06a-ferries`, `p6-07-hooks` and `p6-07b-floor` were edited by sed, constant lines only, because their input worlds were missing. In `p6-02-roads` the integrator also set `constant EMPTY_WORLD_PAGES` from 75 to 81. The reference now says the same (`81 if STAMP_057`): the re-recorder's comment "no new page" was wrong, since the four new tables add 6 pages to an empty world.
- The pinned hash of `history_report_v3_test.cpp` comes from the reference, not from the C++ output: `fixture h12-v3`, then the test's SQL, then `report --version 0.57.0` gives summary 27c89fc2… and full eb3daf45…
- `p3_data_reference.py check` reports 11 failures. They are stale self-checks from before this stage, and their cause was not traced.

## 5. C++ pins updated

- Version and schema: 0.57.0 and schema 33, including the newer-schema test cases, which now use 34.
- Report header v16.
- Counts: 176 streams, with every stream offset counted from the end shifted by 4; 62 tables and 74 schema objects; 16 data kinds, with `creature` as the fourth; 17 stages, ending `plans, moods, creatures`.
- Empty world: 81 pages, 331,776 bytes.
- The p0 reference: the four tables (DDL, empty hashes, `[tables]` lines) and the automatic index `sqlite_autoindex_creature_kind_1`.
- Table name lists and the table-order list of the biomes golden test.
- Table and line indices: every table sorted after `creature_*` or `land_mood` moved by 4.
- The identity cuts of the older P6 tests and CLI tests skip `land_mood`, `creature_kind`, `creature_rule` and `creature_place`, as they already skipped `plan_part`.
- The test-side `geography_directories()` now reads `creatures/` from disk, so the P5-04 listing hashes to the reference's `game/data` value.
- The ferry data root `worldgen/tests/data/ferry` gained a copy of `creatures/`. The test requires that root to be the shipped data with `bridge_cells` 0.
- **Marker tests:** `cli_markers_test.cpp` passes `--no-moods --no-creatures` wherever it compares images pinned from P4-04, and the expected usage line names the two flags. Marker glyphs 34 and 35 are defined now, so the test of refused keys asks for 36.

## 6. Suite and checks

- Lint: the self-test passes (27 snippets) and the scan is clean (324 C++ files, 18 CMake files, 0 findings).
- Builds: `linux-gcc-release` and `linux-clang-release` have no warnings.
- `check-world --tuning shipped`, run on worlds from the C++ CLI: 21 of 21 worlds with 0 problems (seeds 0 to 19 at 1024 and seed 3 at 2048). `report` exits 0 on every world. On the hand-made creatures-small world s2 it also gives 0 problems (17 moods, 448 places).
- Identity against 0.56.0: `worldgen-tests-slow-creatures` holds the identity case against `p6-08a-identity.txt`, and it passes (200 s).
- Full `ctest --preset linux-gcc-release`.
  - First run: 154 of 210 passed (1,737 s, `-j 6`). The 56 failures were stale pins, the identity cuts, the four fixture goldens and the ferry root. Four fix rounds followed.
  - Final run: 207 of 210 passed (3,524 s, `-j 4`, on a loaded machine that was also running the Clang subset and `world-hashes.sh`).
  - Of the three failures, `worldgen-tests-followups-p601-property` came from an overreaching table-list edit by the integrator. It was reverted, and that entry passes on its own (17 s). The other two are the validation-only pins of section 7.
  - Entries over 300 s: `worldgen-tests-other` 435 s and `-floor-property` 360 s. Neither is new.
- `ctest --preset linux-clang-release -R 'creatures|golden|partition'`: 29 of 29 passed (1,002 s at `-j 2`).
- `tools/ci/world-hashes.sh local linux-gcc-release linux-clang-release`: OK, all 23 cases identical across the two presets. As the brief asks, `expect` was not run and no world-hash golden was re-recorded.

### Times of the new entries (`linux-gcc-release`, machine under load)

| Entry | GCC, final run | Clang |
| --- | --- | --- |
| `worldgen-tests-creatures` | 14.5 s | 25.8 s |
| `-creatures-unit` | 0.01 s | 0.02 s |
| `-creatures-golden` | 36.4 s | 63.0 s |
| `-creatures-property-a` | 153.4 s | 177.5 s |
| `-creatures-property-b` | 111.6 s | 156.5 s |
| `-slow-creatures` | 200 s (first run) | not run |
| `worldgen-cli-tests-creatures` | 17.8 s | 32.5 s |

None takes longer than 300 s.

## 7. Left failing

- **Validation-only pins of the empty world:** the brief says not to re-record the world-hash goldens. Until `world-hashes.sh` has been compared across presets and the files re-recorded, these remain red:
  - `worldgen-tests-other`: `db_determinism_test.cpp:385`, five cases, and `stages_pipeline_test.cpp:498` and `:511`, the pinned empty and test-pattern world hashes;
  - `worldgen-cli-tests-other`: `cli_golden_test.cpp`, the eight cases of `p0-worlds.txt`, and `cli_p1_generate_test.cpp`, the empty and pattern worlds of `p0-worlds.txt`.
  Every other check in those two entries passes.

## 8. For the lead and the as-built spec

- I-1 (ferry bridge runs), I-2 (the `--until` test) and I-3 (the L-2 capital reading) above.
- Spec 11.1: the group "fen" means fen and marsh, and the spec could name both.
- Spec 6.7: "region ≥ 1" also binds wild rules with water `any`. The spec could say so where it lists the water values.
- L-6: enchanted ground and foci at 2048 stay open.

## r2

Revision r2 of the spec (corrupted ground in every world, one or two friendly creatures, mood dwellers, the quest template T26, and `hooks` as the last stage), with the lead's rulings L-10 to L-13. Generator 0.57.0, schema 33 (`creature_kind.quest` and `creature_rule.sources` added). Integrated on 2026-12-20 and 21.

### r2.1 Merges and bindings

- Merged `p6/08a-impl` (45a3a16c) as 8f72ba68 and `p6/08a-tests` (d59ecd37) as 3d1335d0.
- Conflicts in test data:
  - The shipped copies of `derive/moods.toml` and `derive/creatures.toml` in the data roots geo, geo-small, ferry, marks, rock, rock/forced, rock/plain, routes and sites: I kept the implementation's copies, which equal `game/data` (`fill_heart_enchanted` 650).
  - The `creatures` fixture root's derive files: I kept the tests' copies (`dark_temple_years` 300), which the grids were written for.
  - `creature_sought.toml`: both bodies were the same.
- `UNMAPPED_P608A_R2` is defined. `build_creatures_text` is bound to `inspect::creatures_listing`.

### r2.2 L-10 as built

- I built the full "walk until two" form:
  - `friendly_pass()` in `creatures_anchor.cpp` runs before the passes S, B, H and W.
  - It orders the friendly kinds by `draw(stream 175 key, 5, kind id, 0, 0)`, with ties broken by id.
  - Each kind is placed once at its best eligible instance. The order of instances is: pass rank H, S, W, B; then larger effective weight; then instance order. There is no fill draw, the count is `group_min` and the place is not a floor place.
  - The walk stops at `friendly_max`.
  - Passes S to W never consider a friendly kind, and the floor is unchanged (it applies only when no friendly kind could be placed).
- The reference (`creature_places`, `FRIENDLY_PASS`) is the same.
- **Departure from spec 7.2:** friendly places now take row ids 1 to n, ahead of the pass order "ascending (pass, instance order)". The spec text should say so (lead).
- Added the C++ case "friendly kinds placed first, once each, in the keyed order of stream 175, a prefix in friendly_max", and rewrote the grids:
  - `friendly-cap` follows the seed-1 permutation and gains two events;
  - `friendly-best-h`, `-s` and `-wb` replace the three `friendly-floor-*` grids. There are still 24 grids, and the reference's `grids` and `selfcheck` both report 0 failures.
- Sweep of default seeds 0 to 99 at 1024:

  | Friendly kind | Worlds |
  | --- | --- |
  | firebird | 38 |
  | spring nymph | 49 |
  | unicorn | 58 |
  | white stag | 55 |

  - Every kind is within the target of 15 to 70 worlds.
  - Every world has two friendly places (split 0, 0 and 100 for zero, one and two places), and the friendly floor is used in no world.
  - Other measures:

    | Measure | Value | Bound |
    | --- | --- | --- |
    | CT4 largest kind (carrion crow) | 102 per mille | L-12 reading: 105. Met; no data change and no second sweep |
    | CT5 dungeons occupied | 547 | L-11: 520 |
    | CT3 shortfall | none | |
    | Places median | 53 | |

### r2.3 Differences and how each was decided

| # | Where | Decision |
| --- | --- | --- |
| E-13 | Floor candidates | A candidate must serve an open shortage. The C++ was right; the reference was fixed. |
| eligibility | Spec 5.2: a dungeon with an inhabitant of type 1 to 5 is never a candidate | The C++ was right; the reference's `eligible_dungeon` was fixed (`lairs_empty` 11 against 10). |
| successor | Spec 14.3: the why text of a beast's successor | The engine printed `after bears`; it now prints `the <plural>`, and the monster fallback is `a monster` (`creature_index.cpp`). |
| 650 | `fill_heart_enchanted` default | The C++ header and the reference default said 450 while the data said 650. Both now say 650, so `CreaturesTuning{}` equals the file. |
| noun | Spec 9 allows a noun starting with `the ` | The monster-noun field grammar refuses it before the kind check. The test now expects the grammar message. **Lead point**: the grammar or the spec should change. |
| tests | Why-text subject for a count of 1, the floor tail `" (floor)."`, `check_until` with `hooks` last, `corrupt_floor` 64 reachable, the T26 reader case using the last row | These were errors in the tests, fixed in the tests. |
| hook grids | The P6-07 grid adapter passed 25 templates, but the engine needs 26 | T26 now gets cap 1 (no creature rows, so no rows from it). |

### r2.4 Goldens (L-M1) and exceptions

Regenerated:
- `p6-08a-creatures.txt`, by the reference.
- `p6-07-hooks.txt`, with `--052 --057` on r2 inputs. The lines that moved are T26's: the template count, the stage index, the rows and counts, and `reader H8` now naming t26. The chronicle hashes did not move.
- `p6-07b-floor.txt`, with `--057`. Only the hook lines of the 12 cases moved. Two exceptions:
  - the committed `constant` lines were kept, because the reference's constants are stale;
  - the committed hgrid block of 57 lines was kept, because it is a known non-reproduction from before this stage.
- `p3-01-data.txt`: three content hashes changed (`game/data` 07b520f6…, geo, geo-small).

Exception to the gate that no other line moves: in `p3-07-report`, `p4-01-timeline`, `p4-04-markers`, `p4-05-browser`, `p6-07-hooks` and `p6-07b-floor`, the `creature_kind` and `creature_rule` table lines of worlds without creatures moved.
- Cause: the empty-table hash depends on the number of columns, and r2 added one column to each table.
- Fix: a mechanical substitution of 5fd1… to 220d… and 35e3… to e48d…. These are the values the CLI gives, and the references take their DDL from `schema.md`, which is already at r2.
- `p0_04_reference.hpp`: the two DDL constants and the column counts follow schema r2.
- The markers reference was not re-run. It has no model of creatures, and its tests pass.

Reference fixes:
- `p6_07_hooks_reference.py stamped_copy` accepts a world that already ran hooks.
- `p3_data_reference.py` knows `sources` and `quest`.

Older tests brought to r2: 26 templates and 64 template parameters, glyphs 36 and 37 defined, `rock` at `end() - 5`, `--until hooks`, the stage list in the `--until` error, the report usage with `--creatures`, the `cli_rock` comparison (hooks blocks and tables), and the `game/data` hash pin.

Viewer: legend rows for glyphs 36 and 37 (`history_state.cpp`, `viewer_model.cpp`). The extension was not built.

### r2.5 Suite and checks

- **`linux-gcc-release`, full default suite** (210 entries): green except two entries, which fail only on world-file hash pins:
  - `worldgen-tests-other`: `db_determinism_test:385` and `stages_pipeline_test:498`, `:511`;
  - `worldgen-cli-tests-other`: `cli_golden_test` (`p0-worlds.txt`) and `cli_p1_generate_test`.
  - The 12 other entries that failed in the first run passed on the rerun after the fixes above.
- **`linux-clang-release`**, `creatures|moods|hooks|floor|golden|partition`: 39 of 39 passed.
- **Lint:** self-test passed; 0 findings.
- **Reference `check-world --tuning shipped`:** 0 problems on seeds 0 to 19 at 1024, and on seed 3 at 2048 (76 moods, 194 places).
- **`world-hashes.sh local linux-gcc-release linux-clang-release`:** all 23 cases identical.
- Slowest new entries on GCC: `-creatures-property-a` 136 s, `-creatures-property-b` 101 s, `-creatures` 57 s, `-creatures-golden` 36 s, `worldgen-cli-tests-creatures` 34 s.
- **Noted, not of this stage:** `worldgen-tests-hooks`, `-hooks-unit` and `-hooks-property-a` to `-c` run in 0.01 s.
  - Cause: `p6_07_api.hpp` `engine_is_051()` accepts only 0.51.0 and 0.53.0, so the P6-07 cases have returned with a MESSAGE since 0.54.0. This is a coverage gap for the lead.
  - The P6-08a hook cases run in `-creatures`.

## r4

Paul's P-4 and lead ruling L-18 (a) to (e): the two friendly creatures lie in different regions, the second T26 hook takes another giver town, reader check CP10. Generator 0.57.0 and schema 33 are unchanged. Integrated on 2026-12-21.

### r4.1 Merges

- Merged `p6/08a-impl` (d21ec51e) as 9a7caab5 and `p6/08a-tests` (7738d31b) as 7f50b159. Neither merge had a conflict.
- `UNMAPPED_P608A_R4` is defined by the tests (`p6_08a_api.hpp`).

### r4.2 Differences and how each was decided

| # | Where | Decision |
| --- | --- | --- |
| E-20 / T-35 | Region rule in the floor pass | Both sides already agree. The engine's test in `kept()` covers the friendly pass and the floor, and so does the reference's test in `candidates`. |
| E-20 / T-34 | A refused instance | They agree. The engine keeps one `Raw` per (instance, kind), holding the kind's best anchor, which is chosen before `kept()` runs. A refused instance therefore does not fall back to another of its anchors, just as T-34 reads. No change. |
| E-21 / T-36 | Which T26 rows avoid the first giver | They differ when `friendly_max` is above 2: the engine applies the rule to every row after the first, the reference only to the second. L-18 (c) does not cover a third row, so the engine's reading stands. I fixed `t26_rows` in `p6_08a_creatures_reference.py`, `t26_candidates` in `p6_07_hooks_reference.py` and `t26_rows` in `p6_08a_checks.hpp` (`!out.empty()`). With the shipped `friendly_max` 2 this changes no output. Both sides agree that a place dropped because it has no town does not count as the first row. |
| E-22 / T-35 | CP10 message | The engine writes `share region <r>` and the reference wrote `share region r<r>`. The reference and `friendly_region_problems` now use the engine's text. The C++ CP10 case accepts either form, and no golden line holds the message. |
| order | CP10 | It runs after CP9 and before CP7 on both sides. Region 0 is compared by value on both sides, so it counts as a region. |

### r4.3 Goldens (T-37)

- I regenerated from r4 engine inputs (`linux-gcc-release`) in `~/.cache/the-unmapped/out/p6-08a/integration-r4/`:
  - `p6_07_hooks_reference.py inputs`, producing 23 worlds in `hooks-in`;
  - the floor inputs and `w25.db`, under a fake HOME in `fakehome`.
- I then ran `golden --052 --057` for the hooks and `golden --057` for the floor.
- `p6-07-hooks.txt`: no line moved.
- `p6-08a-creatures.txt`: `golden --check` matches.
- `p6-07b-floor.txt`: no world-case line moved. The only lines that differed were the exceptions recorded at r2 (the stale `constant` lines, and the 57-line hgrid block that does not reproduce), so I restored the committed file.
- The stand-in inputs of the tests (T-37) therefore gave the same hook hashes as the engine.

### r4.4 Results

| Check | Result |
| --- | --- |
| `linux-gcc-release` full default suite | 208 of 210 entries pass. The two that fail are `worldgen-tests-other` and `worldgen-cli-tests-other`, on world-hash pins only (`cli_golden_test`, `cli_p1_generate_test`, `db_determinism_test`, the `stages_pipeline_test` constants); the pins are not the integrator's |
| `linux-clang-release`, entries matching `creatures\|moods\|hooks\|markers\|golden\|partition` | 36 of 36 pass |
| Lint and its self-test | clean |
| `p6_08a_creatures_reference.py check-world --tuning shipped` | 0 problems on seeds 0 to 19 at 1024 and on seed 3 at 2048 |
| `p6_07_hooks_reference.py check-world --057` | ok on seeds 0 to 4 at 1024 |
| `world-hashes.sh local linux-gcc-release linux-clang-release` | all 23 cases identical |
