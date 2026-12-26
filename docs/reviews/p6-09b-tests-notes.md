# P6-09b the great matter: tests notes

Test writer, 2026-12-26, from spec `docs/specs/p6-09b-great-matter.md` r2 alone, on branch `p6/09b-tests` (head of `main` at 0.61.0). The engineer's worktree and code were not read. **No C++ was configured, built or run**: the engineer held the machine's build slot. Everything that could be checked was checked in Python on 0.61.0 worlds; the C++ files are unbuilt.

## 1. Files

| File | What it is |
| --- | --- |
| `worldgen/tests/reference/p6_09b_matter_reference.py` | The independent reference (Python, sqlite). Derives the eight tables, the 46 meta keys, the `[great_matter]` block and the dossier's skeleton from a world file's earlier tables. Commands: `golden [--check]`, `check-world DB [--cli BIN] [--out DIR]`, `candidates DB [--relaxed]`, `census [--dir --pattern --seeds]`, `dump DB`, `grids [--print NAME]`, `selfcheck` |
| `worldgen/tests/data/matter/grids.txt` | 49 hand-made grids with 219 `expect` lines worked by hand before the reference ran (arithmetic in the comments) |
| `worldgen/tests/data/matter/derive/matter.toml`, `matters/*.toml` | The fixture overlay: the spec's 31 shipped tuning values and 13 kinds |
| `worldgen/tests/golden/p6-09b-matter.txt` | Golden, 1309 lines, from the reference only |
| `worldgen/tests/golden/p6-09b-identity.txt` | Placeholder with the line form; validation records it from 0.61.0 |
| `worldgen/tests/derive/p6_09b_checks.hpp` | `p609b_f`: spec constants, golden and grid readers, stored-row reader, block and dossier skeleton from stored rows, the scan of section 19 |
| `worldgen/tests/derive/p6_09b_api.hpp`, `p6_09b_api_impl.hpp` | The seam: switch `UNMAPPED_P609B_API` (off), stubs, and the only file that names the new API |
| `derive_matter_p609b_test.cpp` | Entry `worldgen-tests-matter` (12 cases) |
| `derive_matter_p609b_unit_test.cpp` | `-matter-unit` (14 cases) |
| `derive_matter_p609b_golden_test.cpp` | `-matter-golden` (3 cases) and one slow case in suite `matter-slow` |
| `derive_matter_p609b_property_test.cpp` | `-matter-property` (5 cases) and two slow cases |
| `tools/worldgen-cli/tests/cli_matter_p609b_test.cpp` | `worldgen-cli-tests-matter` (5 cases) |
| The two tests `CMakeLists.txt` | Sources, five `SHARD` lines and `SLOW slow-matter` (suite `matter-slow`) |

Six cases run before integration (fixture files, golden against the spec's constants, grids against the golden, the score of every candidate line recomputed from its terms). The rest start with `P609B_REQUIRE_INTEGRATED()`.

## 2. What was run, and the results

- `grids`: 49 grids, 219 hand-worked lines, 0 failures; every grid also passes the reference's invariants and its own reader. The first run found hand slips, each settled from the spec and not from the reference's output: four `thin` counts and one title index, a heart written as a placeholder in `ladder-2`, and the byte counts of the 96-byte title grid.
- Reader cases: 33 corruptions plus GM0, on stamped copies of all nine golden worlds: every case applies and gives its message on every world.
- `golden --check`: identical on a second run.
- `census` on the 53 worlds of `~/.cache/the-unmapped/out/p6-09a/calib3/final` (output in `~/.cache/the-unmapped/out/p6-09b/tests/census-r1.txt`): section 3.

## 3. The independent measurement (53 default worlds at 1024, shipped tuning, uncalibrated)

Invariants 2 to 8 and 10: 0 failures in 53 worlds. **Invariant 9 fails in 2 worlds** (`matter.thin` 1 with `matter.floor` 0).

| Target | Measured |
| --- | --- |
| A great matter | 53 of 53 |
| Ladder | floor 0 in 52; floor 2 in 1 (seed 123, "The Fall of the Slobgnuz Mob"); never widened |
| Kind of the great matter | scourge 19 (35%), last_refuge 12 (22%), fallen_realm 8, dark_relic 4, dominion 4, horror_awake 2, hoard_regalia 2, horror_sealed 1, blighted_land 1, long_war 0, hidden_faith 0 (9 times a lesser matter), floor kinds 0 |
| Score | median 924, p10 657, p90 1126, lowest 525 (seed 14) |
| Places, regions | median 8 (min 4), median 5 (min 1) |
| Actors | median 4 (min 2); two realms or more in 86% |
| Keys | median 4 (2 to 6); class-3 keys in 1 world; `keys_short` never |
| Great dungeons | at least one tied in 49 (92%); all tied in 9; ties 1 to 5: 9/18/51/5/4 of 159 rows; 62 free; 10 at a lesser heart; none tied in seeds 14, 121, 123, 156 |
| Hooks | linked in 53; median 4; median share of the world's hooks 16% |
| Lesser matters | median 1; at least one in 45 (84%); 0/1/2/3 in 8/20/19/6 worlds |
| State | unredressed 38 (71%), at large 11 (20%), contained 4 (7%) |
| Titles | fallback never; one title twice ("The Twilight of Humans", seeds 7 and 84) |

**Poorest world: seed 81, "The Withering of Tarhurst"** (blighted_land, at large, floor 0): 5 places in 3 regions, 2 actors, 4 keys, **1 event**. The other thin world is seed 13, "Mossback Sluz, Scourge of the House of Vaglaenn": 4 places in **1 region**.

## 4. Findings for the lead

- **F-1. K8 `long_war` cannot occur.** The 58 open wars of the 53 worlds are at most 36 years old; `war_min_years` is 150. Even relaxed (0) no war won a ladder.
- **F-2. Invariant 9 is not guaranteed on the regular path.** 7.1 does not run the floor test, so a worthy candidate with one event or one region becomes a thin great matter (seeds 13 and 81). Either 7.1 tests the floor too, or invariant 9 and GM12 are a calibration target. The property test checks `matter.thin` 0 on seeds 0 to 9 at 512, as the spec says; the witness case takes seed 81's `thin` 1 from the golden.
- **F-3. Role names of the catalogue differ from the spec's words.** `divine_monster`'s god is role `actor` (not `god`); `war_declared` has `attacker` and `defender` (no `civilization`); `artifact_corrupted` (117) has no figure role, so the K9 bearer never exists (0 such participants in 53 worlds).
- **F-4. K12 reads `event_site`,** which section 2 does not list among the inputs.
- **F-5. Shares against section 22:** scourge leads in 35% (GM3: at most 30%); 7 of the 11 regular kinds lead in at least 2% of worlds (GM3: 8), and `long_war` is never seen, great or lesser; contained 7% (GM11: 15%); lesser median 1 and 84% (GM10: median 3, 95%); richness median 25, poorest 12, but two thin worlds (GM12: none).

## 5. Readings

| # | Reading |
| --- | --- |
| T-1 | One file `grids.txt` holds every fixture of section 23; `ladder-3` is the grid `k12-great-delve`; `titles` and `ladder-floor` are families of grids |
| T-2 | `matter.skipped` counts the drops of 7.1 step 1 only |
| T-3 | A candidate whose defining event is 0 or missing is dropped |
| T-4 | K4's "not eligible for K3" is judged under the thresholds in use (shipped, or relaxed on step 2) |
| T-5 | `matter.margin` = S of rank 1 minus S of the candidate after it in the total order, for floor 0 and 1; else 0 |
| T-6 | K3 fallen: the corruptions whose figure is dead, then the three latest |
| T-7 | K5 patron: the god in role `actor` of the monster's `divine_monster` |
| T-8 | K8 party: the first type-3 participant of the war's `war_declared` (the attacker) first |
| T-9 | K8: one candidate per `since_event`, the first relation row |
| T-10 | K9 bearer read literally (a 117 naming the ruler); see F-3 |
| T-11 | `witness_max` and the patron cap count rows added; an entity already an actor is skipped and not counted |
| T-12 | `seats_max` and `scars_max` count rows laid, not folded duplicates |
| T-13 | K12 reads `event_site` (F-4) |
| T-14 | A place's `structure` is the covering structure when `site` is not 0, else the settlement's hold structure |
| T-15 | A chronicle with no location keeps `matter.chronicle` and adds no record place |
| T-16 | `matter.widened` is 1 whenever the widening ran, even when no rule added a row |
| T-17 | The widening changes actors, places and events only; keys and dungeon ties are those computed before it |
| T-18 | GM3 and GM4 on `matter_dungeon` read `matter_dungeon: m<matter> is out of place` and `matter_dungeon: x<structure> names a missing structure` (overruled by L-B9: `m<matter>`, `m0` for a great structure without a row; the reference follows, section 8); an empty report value is `key = ` with its trailing space |
| T-19 | `matter_catalogue` reports unknown kinds, then kinds without data in number order, then each kind's fields |
| T-20 | Golden table hash: SHA-256 of the rows as text, columns joined by `\|`, one LF per row. Reader cases are resolved on the reader base `shipped-0-512` |
| T-21 | The reference has no event renderer, so it derives the dossier's skeleton (headings, label line, row count of each block). The full dossier hash is `PENDING-VALIDATION` |
| T-22 | `of_entity` gives both (matter, 0) and (matter, role) when a subject is also an actor |
| T-23 | The dossier holds nothing but the matters: it opens with `great matter: `, block headers are at column 0, rows are indented |
| T-24 | The candidate seam is compared up to the score (16 promises no more); heart, defining event and core set are checked through the composed rows |
| T-25 | Identity golden lines are `shipped-<seed>-<size> <hash --detail line>` |

## 6. What waits for integration

1. Build. Adapt `p6_09b_api_impl.hpp` only: every `GUESS` there (members of `MatterInput`, `MatterTuning`, `MatterResult::counts`, the row types, the candidate struct, `matter_kind_data_from`, the constant names). Then define `UNMAPPED_P609B_API` in `p6_09b_api.hpp` and in `cli_matter_p609b_test.cpp`.
2. `check-world` on 0.62.0 worlds (gate of section 23: 0 differences on 30 worlds at 1024 and 10 at 512). On a 0.61.0 world it has nothing stored to compare and prints 0 differences.
3. Validation: the identity golden, the nine `dossier PENDING-VALIDATION` lines, the page count of the empty world, the hash case, the pins.
4. Costs of the `SHARD` lines are estimates (60, 20, 40, 80; CLI 20). The slow entry generates 13 worlds at 1024.
5. A change of a kind's base, a threshold or a form at calibration moves the golden's `kind`, `field` and `world` lines and the fixture overlay: re-run `golden` from the reference (the grids set what they need and keep their hand-worked lines unless they use a shipped base).

## 7. Not covered, and why

- Invariant 1 (identity): the test is written; its golden is validation's.
- Invariants 4, 8 and 10 in full (candidates recomputed): in C++ only through the reader (GM5 to GM7); the independent recomputation is the reference's `check-world`.
- `render --markers --matter`: only that the image moves with the option, by a bounded number of pixels; the colour `MARKER_MATTER` and the ring shapes are not pinned.
- `world-hashes.sh` file kind `matter.txt` and the viewer (section 18): not the test writer's.
- Tuning range messages: the spec gives no text, so the test asks only that a message names the field.

## 8. Older suites after integration (2026-12-26)

A full run now ends with the stage `matter`, so each older test that held a full run against an `--until <stage>` run, or against a past identity record, leaves out the eight matter tables (`table meta` was already left out, and with it the `matter.*` keys). Nothing else is loosened: every earlier table and layer is still compared.

| File | Change |
| --- | --- |
| `derive/p6_04a_property_common.hpp`, `p6_05_property_common.hpp`, `p6_06_property_common.hpp`, `p6_06_checks.hpp` (`identity_lines`, the spellbooks golden), `p6_07b_checks.hpp` (`moved_table_line`: the matter rows follow structures and hooks, which the floor moves), `derive_ferries_p606a_golden_test.cpp` | `table matter*` joins the later stages' tables in the filter |
| `cli_routes_test.cpp`, `cli_sites_test.cpp`, `cli_prizes_test.cpp`, `cli_marks_test.cpp`, `cli_spellbooks_test.cpp`, `cli_hooks_test.cpp`, `cli_rock_test.cpp` | the same in `detail_of` (in `cli_sites` the `keep` lambda); `cli_rock` also knows the report's `matter…` table and meta lines before `[rock]` |
| `cli_creatures_p608a_test.cpp` | `--until hooks` equals the default run in every detail line but `file`, `schema`, `table meta` and the matter tables; a new `--until matter` world has the default run's file hash; the `--until hooks` world's last stage is `hooks` again |
| `cli_monsters_p609a_test.cpp` | the matter lines are not counted against the 0.60.0 record |
| `derive_structures_p609_test.cpp` | `st14_great_extra` and `st14_great_unset`: `verify_problem` is still the golden's ST14 message; the world report now stops earlier, at the matter reader's GM4 (`matter_dungeon: m0 names a missing structure`; for the unset case `m<n>`, n the row's matter). The other ST14 cases are unchanged |
| `reference/p6_09b_matter_reference.py` | L-B9: GM4 on `matter_dungeon` returns `m<matter>` (0 without a row). `golden --check`: identical, so no line of `p6-09b-matter.txt` changed and it was not re-recorded |

For the lead: the two `great` cases show that a corrupt `structure.great` is reported by the matter reader in the world report, not by ST14. The specs allow it (P6-09b 15 and 17; P6-09 18 says only that the report runs verify), and the as-built spec could say so.

Run on linux-gcc-release: the 21 entries that were red for this reason or held the three unrun fixes (roads page count, spellbooks schema + 11, rock eighth from the end) and the six matter entries: 27 of 27 passed. The full default suite: 239 entries (slow excluded), 235 passed, 4 failed, all of them pins left for validation: `worldgen-tests-alliances` (`history_alliances_data_test.cpp:342`), `worldgen-tests-other` (`db_determinism_test.cpp:385`, `stages_pipeline_test.cpp:498, 511`, `data_history_golden_test.cpp:46, 53`), `worldgen-cli-tests-history-settings` (`cli_history_settings_test.cpp:528, 542, 554`), `worldgen-cli-tests-other` (`cli_p1_generate_test.cpp:92 to 175`, `cli_golden_test.cpp:132, 135`).

## 9. After calibration (2026-12-26; lead rulings L-B13 to L-B17)

**Witnesses.** `WITNESS_SEEDS` in the reference is the list of L-B14, and the golden's `witness` lines are recorded again from the reference. Each was checked with the reference on the calibration's stored world (`~/.cache/the-unmapped/out/p6-09b/calib/final/<seed>.db`): `check-world` 0 differences, `thin` 0, `widened` 0; on the eight of these seeds that the 0.61.0 sweep (`p6-09a/calib3/final`) also holds, the reference gives the same rows from the 0.61.0 world.

| Kind | Seed | Score | Title |
| --- | --- | --- | --- |
| `scourge` | 0 | 636 | The Terror of the Howes of Skrig-Snaz's Shadow |
| `last_refuge` | 6 | 1028 | The Last Days of Nelenn |
| `fallen_realm` | 2 | 704 | The Ashes of Gritch Pit |
| `dark_relic` | 4 | 932 | The Bane of Lichenshaw |
| `dominion` | 25 | 665 | The Yoke of the Mard League |
| `horror_awake` | 9 | 910 | The Loss of Gronnour's Furnace |
| `long_war` | 3 | 963 | The War for the Bare Sward |
| `hidden_faith` | 21 | 681 | The Hidden Fire of Sinrie |
| `horror_sealed` | 125 | 530 | The Sleeper of Drulithain's Delving |
| `hoard_regalia` | 19 | 1042 | The Hoard of Mork's Wallow |
| `blighted_land` | none as the great matter (L-B14) | | lesser matter 3 of seed 19: score 630, one stored event, The Withering of Glaefanland |
| ladder, step 2 | 123 (`LADDER_SEEDS`) | 750 | The War for Sprayholt (`long_war`; L-B17) |

- The reference's `SWEEP` is now the calibration's 200 worlds; the 0.61.0 sweep holds only 53 seeds and not 21, 25 or 125.
- New golden line `witness_lesser <seed> kind <key> rank <id> score <S> events <n> title <title>` (`LESSER_WITNESSES` in the reference). Seed 19 is used and not the calibration's seed 10, because 19 is already a witness world: the slow entry generates no world for it. The slow entry now generates 12 worlds at 1024 (seeds 0 and 7 and the eleven witness lines, seed 0 shared).
- The ladder world 123 is kept, in its own constant, so that the slow entry still holds one world with `matter.floor` above 0.

**Checks added.**

- `-matter-property` (`check_world`, every default world the entry already generates, and every witness world of the slow entry): `matter.widened` 0; an unwidened great matter that is not thin stores three events or more, and a stored matter with fewer than three events is a lesser matter. This is the floor test's consequence and names no kind: it is all that keeps a `blighted_land` from the first place. The witness case now runs the default-world checks on every witness (the exception for seed 81's `thin` 1 is gone).
- `-matter-golden`: `matter.widened` 0 in the nine golden worlds; the witness seeds are the list above; the great-matter witnesses cover every regular kind but `blighted_land`, none thin; the lesser witness is a `blighted_land` of rank 2 or more with fewer than three events.
- `-matter-unit`, new grid `choice-floor-blight` (from `choice-floor-next`, with the blight of `k11-blighted-land`): the blight is eligible at 643 and second in the total order, is passed over for its two stored events like the leader before it, and becomes lesser matter 3. Seven expect lines, worked by hand before the reference ran; the reference agreed with each (one further line of mine, `expect no event m3 e1`, was wrong as written, since a prefix also matches e10 and e13, and was removed). The golden gains the grid's 37 lines.

**The calibration's edits to test files (asked by the lead): sound.**

- `grids.txt`: grid `base` sets the five starting values, every grid inherits them, and the hand-worked expects stand. `grids`: 55 grids, 249 expect lines, 0 failures (54 and 242 before the new grid).
- `p6_09b_checks.hpp`: the five constants (bases 180, 550, 520; `worthy_score` 300; `war_min_years` 15) equal the reference's `KINDS` and `FIELDS`, and L-B13.
- The golden: `golden --check` was identical on head fa589ed1 before any edit of this section, so every line was the reference's and none was recorded from the engine. After the edits the lines that moved are the `witness` lines, the one `witness_lesser` line and the new grid's lines; no `kind`, `field`, `data`, `reader` or `world` line moved.
- One thing for the as-built spec, not a test fault: 14.3 still says `matter.widened` is "1 only with `matter.floor` 4"; under L-B3 it may be 1 with floor 0 (the scan in `stored_problems` already allows both).

Run on linux-gcc-release after these edits (`ctest -R matter`, log in `~/.cache/the-unmapped/out/p6-09b/tests3/`): 6 of 6 passed, the slow entry `worldgen-tests-slow-matter` among them (381 s), so the engine gives every witness line.
