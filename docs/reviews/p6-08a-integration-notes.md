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
