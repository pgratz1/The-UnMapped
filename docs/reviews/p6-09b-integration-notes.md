# P6-09b the great matter: integration notes

Integration of the engine (650e2d9c, 29037854), the test writer's branch `p6/09b-tests` (96b1404c) and the lead rulings L-B1 to L-B8, on branch `p6/09b-great-matter`. Generator 0.62.0, schema 37, world report v22. Built and run on `linux-gcc-release` only. Thresholds are the spec's starting values; nothing was tuned.

## 1. What was done

1. `git merge p6/09b-tests` (ac54f117), no conflict.
2. Rulings L-B2 and L-B3 applied to the engine and to the reference (sections 2 and 3).
3. Hand grids amended and added for the two rulings; `p6-09b-matter.txt` recorded again from the reference only (section 4).
4. `p6_09b_api_impl.hpp` adapted to the real API; `UNMAPPED_P609B_API` defined in `p6_09b_api.hpp` and `cli_matter_p609b_test.cpp`. The test writer's C++ compiled at the first build with the changes of section 5 only.
5. Reference `check-world --cli` on 33 worlds of the 0.62.0 binary (section 6).
6. Older suites: version constants and L-M1 goldens (section 7).
7. One full default suite (section 8).

## 2. Engine changes

| # | File | Change | Decided by |
| --- | --- | --- | --- |
| E1 | `matter_kinds.cpp` (`dominions`) | K9's bearer: the ruler of the overlord's open `ruled` row when a `bearer_corrupted` (118) names that figure in role `figure`, or an `artifact_corrupted` (117) names the overlord as `civilization` with an id above that row's `since_event` | L-B2 |
| E2 | `matter.cpp` (`run_matters`) | 7.1: the eligible set is walked in the total order, each candidate composed as rank 1, the first that passes the floor test taken (`floor` 0). When the set is not empty and none passes, its first candidate is taken and widened (`widened` 1, `floor` 0). The ladder is entered only when the set is empty | L-B3 |
| E3 | `matter.hpp`, `matter_compose.cpp`, `matter.cpp`, `matter_index.cpp` | `MatterInput::quest_template_params`: the type of a hook parameter is read from the committed `quest_template_param` rows by (template, seq), not from the compiled template catalogue by position. The stage passes `quest_template_param_rows()` (what `hooks` wrote), the reader the stored rows | spec 2: "Committed rows ... `quest_hook_param`, `quest_template_param`". Found on grid `hooks`, whose templates are the grid's own. No world byte moves (the two are equal by P6-07's reader check) |
| E4 | `matter_checks.cpp` (`check_refs`) | GM4's "every great one present" is not asked when meta `matter.enabled` is 0 | spec 13.2: "0: the stage writes `matter_kind` only". Before, a world generated with `enabled` 0 failed its own reader with `matter_dungeon: m0 names a missing structure` (test "13.2: enabled 0 ...") |
| E5 | `matter_compose.cpp` | `std::stable_sort` in the new `points_at` (lint) | lint |

`widen` itself is unchanged. On a candidate whose subject is not a realm, rule 1 excludes no realm ("each other `civilization` row") and rule 3 has no race to ask and takes the events not yet stored in ascending id. This is the engine's earlier behaviour for a non-realm subject, now reachable; see R1 in section 9.

## 3. Reference edits (`worldgen/tests/reference/p6_09b_matter_reference.py`)

By ruling:

1. `k9`: the bearer of L-B2 (replaces the literal reading T-10). 
2. `derive`: the walk of L-B3 over the eligible set, and the widening of its first candidate when none passes.
3. `widen`: `c` is the subject only when the subject is a realm; with another subject no realm is excluded and there is no race step (it raised `KeyError` before, the path being unreachable).
4. `invariants`: invariant 4 as ruled (the great matter is an eligible candidate; no eligible candidate that passes the floor test precedes it; when widened it is the first eligible candidate and none passes); invariant 9: `widened` 1 with `floor` 0 or 4, and a regular choice below the floor must be widened.

By the spec's text (each is a difference of section 5):

5. `block_lines`: an empty value is printed `<key> =` without a trailing space. P0-04 section 7: "A meta row with an empty value is printed as `<key> =` with no trailing space", and the report format has "no trailing spaces" (P0-04 144, P3-07 6). Replaces the second half of T-18.
6. `reader_problem` (GM4): a great structure without a row is not an error when `matter.enabled` is 0 (13.2, as E4).

Nothing else was changed in the reference. `WITNESS_SEEDS` was left as it is (see R3).

## 4. Grids and golden

`worldgen/tests/data/matter/grids.txt`: 49 grids and 219 expect lines became 54 and 242. Every new or amended line was worked by hand before the reference ran (the arithmetic is in the grid comments); the reference then passed all 242 at the first run.

| Grid | Change | Why |
| --- | --- | --- |
| `k09-bearer-118` (new) | a 118 names the overlord's ruler: bearer, B 240, S 645 | L-B2, first half |
| `k09-bearer-117` (new) | a 117 names the overlord with an id above the ruler's `since_event` | L-B2, second half |
| `k09-bearer-before` (new) | the 117's id equals the `since_event`: no bearer | L-B2, the clause failing by one |
| `choice-floor-next` (new) | three eligible leaders fail the floor test (2, 1 and 1 events); the fourth (K10, 560) passes and is the great matter, the first leader its lesser matter | L-B3, the walk |
| `choice-floor-widen` (new) | both eligible candidates hold 2 events; the first is taken and widened by rule 3 (`e1`): `widened` 1, `thin` 0 | L-B3, the widening |
| `lesser`, `lesser-off` | event 7 (a raid) gives the leader a third event so that it passes the floor test and the grid still shows the three exclusions; score 732 to 743, margin 122 to 133, `thin` 1 to 0 | L-B3 moved the great matter to K10 otherwise |
| `unredressed-off`, `great`, `hooks` | counts line: `thin` 1 to 0, `widened` 0 to 1; one `expect event m1 e1 role 2` added to the first two | L-B3: the thin regular choice is widened |

`worldgen/tests/golden/p6-09b-matter.txt`: recorded by `p6_09b_matter_reference.py golden` (1309 to 1430 lines). Against the committed file: the grid lines of the grids above, the block hashes of the world cases with no lesser matter (edit 5), and one witness line: `witness 81 kind blighted_land floor 0 thin 1 score 630` became `kind scourge floor 0 thin 0 score 610 title Gliecann the Red, Scourge of the Buskeex Mob` (L-B3 passes over the thin blight). No table hash of a shipped world case moved. `golden --check` is identical on a second run. The identity golden and the nine `dossier PENDING-VALIDATION` lines are untouched (L-B8).

## 5. Differences between engine, reference and tests

Seven found; six decided from the spec, one left for the lead (it is red nowhere).

| # | Difference | Decided | Side changed |
| --- | --- | --- | --- |
| D1 | Hook parameter types: engine from the compiled catalogue by position, reference from `quest_template_param` by seq | spec 2 lists the table as an input | engine (E3) |
| D2 | Empty report value: engine `lesser_kinds =`, reference and `p6_09b_checks.hpp` `lesser_kinds = ` | P0-04 7 | reference (edit 5), `p6_09b_checks.hpp` `block_lines` |
| D3 | A world generated with `enabled` 0 failed GM4 in the engine and would have in the reference; the test expects it to load | spec 13.2 | engine (E4), reference (edit 6) |
| D4 | `p609bapi::shipped()` was `p608dapi::shipped()`, which since P6-09a is the control root (game/data without the four new monster kinds); the golden's `shipped-*` lines are of game/data as it is. The first run showed other great matters in every world case | spec 23: "shipped seeds 0 to 4 at 512 ..."; the file's own comment "The real game/data" | `p6_09b_api.hpp`: `chrono_test::shipped_061()` |
| D5 | The shim dropped the grid record `great` ("the stage reads `structure.great`"); the engine takes K12's G from `MatterInput::great_first` (meta `structures.great`) | spec 5, K12: "G = `structures.great`" | `p6_09b_api_impl.hpp` |
| D6 | `p6_09b_checks.hpp` scan: "widened without floor 4" | L-B3 | `p6_09b_checks.hpp`: `widened` with `floor` 0 or 4; a regular choice below the floor must be widened |
| D7 | **For the lead.** GM4 on `matter_dungeon`: the engine's message is `matter_dungeon: m<matter> names a missing structure` (`m0` when a great structure has no row); the reference's (T-18) is `matter_dungeon: x<structure> names a missing structure`. No reader case covers it, so nothing is red | not decided | none |

D7, the two readings. (a) Engine: spec 15 gives GM4 one message form, `<table>: m<id> names a missing <column>`, and gives the `x<structure>` form for GM7 only; so GM4 names the row's matter. (b) Reference: a `matter_dungeon` row is keyed by its structure and a missing row has no matter to name (`m0` names nothing), and GM7 already names such rows by `x<structure>`. A ruling should come with a reader case.

API adaptation in `p6_09b_api_impl.hpp` beyond D5: `MatterInput` holds the hooks stage's rows in `world` (a `HooksInput`, E in `world.end_year`) and the further spans beside it; `quest_template_params` (E3). Every other `GUESS` compiled as written.

## 6. `check-world --cli` on worlds of the 0.62.0 binary

`~/.cache/the-unmapped/out/p6-09b/integ/worlds/`: seeds 0 to 4 at 512 and 28 seeds at 1024 (0 to 24, 42, 81, 123; with 13, 14, 81 and 123 as asked). After E3 and E4 and the reference edits: **0 differences on all 33 worlds** (the eight tables row by row, the 46 meta keys, the report block, the dossier skeleton, the reference's reader and invariants). The first sweep (before edit 5) had exactly one difference in six worlds, D2.

The 28 worlds at 1024, shipped starting thresholds:

| | |
| --- | --- |
| Kind of the great matter | scourge 12 (43%), fallen_realm 6, last_refuge 5, dark_relic 4, hoard_regalia 1 |
| Ladder | `floor` 0 in 27; `floor` 2 in 1 (seed 123, "The Fall of the Slobgnuz Mob") |
| `matter.thin` | 0 in all 28 |
| `matter.widened` | 1 in seed 13 ("Mossback Sluz, Scourge of the House of Vaglaenn": its only eligible candidates fail on regions; rule 1 added a realm and its seat: 5 places in 2 regions) |
| L-B3's other witness | seed 81: the thin blight (1 event) is passed over; the great matter is "Gliecann the Red, Scourge of the Buskeex Mob" (610; 6 places in 4 regions, 2 actors, 2 keys, 5 events) |
| Lesser matters | 0/1/2/3 in 4/8/15/1 worlds |
| Poorest by score | seed 14, "Krunk Stonehide, Scourge of the Derd League", 525: 4 places in 2 regions, 3 actors, 2 keys, 6 events (at the floor on regions and keys, not thin) |

The scourge share stays above GM3's 30% (L-B5, calibration's task).

## 7. Older suites

Version constants and counts of the older tests moved to 0.62.0, schema 37, report v22: generator and schema in test headers (`GENERATOR_SPEC`, `SCHEMA_SPEC`, `SCHEMA`, report headers), version gates widened to accept 0.62.0, `reads 37` refusals (the "above this build" probes are now 38), 84 tables (85 and 87-line forms), 20 stages (`matter` last), 20 data kinds (`matter` at index 10, directory `matters`), 108 empty-world pages (442368 bytes), the table-name lists and the p0 reference header (`p0_04_reference.hpp`: the eight DDL strings from `p6_09b_matter_reference.py`, which equal the spec's), the eight matter tables added to every "tables newer than this identity" exclusion list, and the render and report usage lines (`--matter`).

Goldens (L-M1; each gate: no line differs other than version, schema, header, `table meta` and new `table matter*` lines, plus the report hashes of `p3-07-report.txt` that embed the version):
- Constant lines only, by substitution, reference constants changed in step: p6-02-roads (also `EMPTY_WORLD_PAGES` 98 to 108), p6-04a-prizes, p6-06a-ferries, p6-07-hooks, p6-07a-rock, p6-07b-floor, p6-08a-creatures, p6-08c-plans, p6-08d-sky, p6-09-structures, p6-09d-holds. The references of ferries, creatures, sky, plans, structures and rock were run with `golden --check` and agree; roads, prizes, hooks and floor cannot be checked (the references already differed or failed on 0.61.0 data before this change, as at 0.61.0).
- Re-recorded from the Python reference stamped 0.62.0 (`p3_report_reference.py` gained `STAMP_062` and `use_version("0.62.0")`: version, schema, the eight DDL lines from the spec, inputs stamped by `stamp-inputs` from the 0.61.0 report inputs): `p3-07-report.txt` (35 `table meta` lines, 280 new `table matter*` lines, 47 full and 48 summary hashes, header), `p4-04-markers.txt` and `p4-01-timeline.txt` (meta and matter lines), `p4-05-browser.txt` (meta and matter lines; the five `details` lines the reference moved with the new inputs were put back, because the C++ output equals the old values).
- `history_report_v3_test.cpp` hashes of h12-v3 from the reference at 0.62.0 (the 0.61.0 values reproduce first).

Left red on purpose (rule 3): the world-file pins (`db_determinism_test.cpp:385`, `stages_pipeline_test.cpp:498, 511`, `cli_p1_generate_test.cpp`, `cli_golden_test.cpp:132`), the content-hash pins (`history_alliances_data_test.cpp:342`, `data_history_golden_test.cpp:46, 53`, `cli_history_settings_test.cpp:554`, and with it `:528` and `:542`, whose expected rows carry the pinned content hash).

## 8. The full default suite

linux-gcc-release, 239 entries: 213 passed, 26 failed (before the fixes listed last).
Pins left red (7 entries): alliances, history-settings, and the `other` entries of both executables (world-file and content-hash pins above).
Red because a full run now ends with `matter` and a test compares it with an `--until <earlier stage>` run, or lists stages or tables (test logic, not constants; not changed): `p6_05_property_common.hpp:112`, `p6_04a_property_common.hpp:40`, `p6_06_property_common.hpp:35`, `derive_ferries_p606a_golden_test.cpp:335`, `derive_spellbooks_p606_golden_test.cpp:39,42` (identity lines list without the matter tables), `cli_routes_test.cpp:107`, `cli_sites_test.cpp:119`, `cli_prizes_test.cpp:79`, `cli_marks_test.cpp:96`, `cli_spellbooks_test.cpp:87`, `cli_hooks_test.cpp:94`, `cli_rock_test.cpp:133,136`, `cli_creatures_p608a_test.cpp:115,118` (the `--until hooks` run is no longer the full run), `cli_monsters_p609a_test.cpp:166` (106 lines against the golden's 98: the matter lines).
Red and not understood as constants: `derive_floor_p607b_property_test.cpp:27` (matter_dungeon and matter_hook rows differ between the floor-off and floor-on runs, as they should: the matter tables are derived from structures and hooks; the comparison must leave them out), `derive_structures_p609_test.cpp:490` (a planted corruption of a structure now also trips `matter_dungeon: m0 names a missing structure`; the expected report text needs the matter reader's message).
Fixed after the run, not re-run: `history_roads_p602_test.cpp:211` (EMPTY_WORLD_PAGES in p6-02-roads.txt, 108), `derive_spellbooks_p606_test.cpp:130` (schema + 11), `derive_rock_p607a_test.cpp:209` (rock is eighth from the end).

## 9. For the lead

- **R1. L-B3 on a subject that is no realm.** The widening rules of 7.2 are written for K13, whose subject is a realm c. As built on both sides: rule 1's "other" realm and rule 3's race are those of the subject when it is a realm (K7, K9); for any other subject (a monster, an artifact, a race, a faction, an event) no realm is excluded in rule 1 and rule 3 goes straight to "any event not yet stored, in ascending id". Another reading would take the race of rule 3 from the matter's `people` actor (K6's subject, K7's people). The as-built spec should say which.
- **R2. Spec text that L-B3 changes:** 7.1 step 3; invariant 4 ("no candidate of 7.1 precedes the great matter ... while being eligible" now holds only for candidates that pass the floor test); invariant 9 ("`matter.widened` is 1 only with `matter.floor` 4"); GM6 ("floor test included (7.2)" now also on floor 0); 14.3's `matter.margin` (kept as T-5: S of rank 1 minus S of the candidate after it in the total order, also when earlier eligible candidates were passed over, so it no longer measures the lead over the runner-up in such a world).
- **R3. Witness worlds.** After L-B3 seed 81 is a scourge, so `blighted_land` has no witness among `WITNESS_SEEDS`; the slow case still asks for at least nine witnesses and has ten lines. A new witness is the census's choice (the test writer's or validation's), not made here.
- **R4. D7** above.
- **R5. The control root and this stage.** The P6-09b tests now read game/data as it is (D4). The older suites' `shipped()` stays the control root.

## Wording after the world critic: lead rulings L-B18 and L-B19 (2026-12-26)

**L-B18 (stored bytes move).** K8's label is `An open war` in `game/data/matters/long_war.toml` and its 53 copies under `worldgen/tests/data/`. `set_title` (`matter_title.cpp`) takes the tuning and skips form 0 of `long_war` when E minus the year of the subject (the `war_declared` event) is below the shipped `war_min_years` (not the relaxed threshold); the rest of 10.4 is unchanged (i0, wrap, fallback). The reference has the same rule in `compose_title`. The age is read from the event's year, which is the relation's `since`. The spec's table of 13.1 and section 10.4 still show the old label and no age condition: for the spec writer.

- Golden `p6-09b-matter.txt`, re-recorded from the reference, 11 lines moved: the `kind 8` line and the `data braces` line (the label), and the `matter_kind` table hash of the nine `world shipped-*` cases. No title line moved (witness seed 3's title is unchanged).
- Test expects: the label in `p6_09b_checks.hpp`. `grids.txt` needed no change (its K8 war is 200 years old); the reference's `grids` gives 55 grids, 249 expects, 0 failures.
- Ten worlds generated afresh at 1024 (seeds 3, 73, 74, 110, 123, 176, 192, 0, 42, 19): `check-world --cli` 0 differences each. Titles: 3 `The War for the Bare Sward`; 73 `The Long War of the Droz Horde and the Gank-Drat Horde`; 74 `The Long War of the Gneenk Mob and the Kix Mob`; 110 `The Long War of the Aakh'krol Horde and the Realm of Aennitha`; 123 `The War for Sprayholt` (floor 2; the only title that moved); 176 `The Long War of Clan Kruush and the Court of Rithal`; 192 `The War for the Forsaken Moor`. All seven read `An open war; at large`.

**L-B19 (print only).** In the dossier `Namer::entity` (`matter_report.cpp`) prints an unnamed derived ruin (kind 15) as `the ruin of <settlement> (siN)` and a grave (kind 14) as `the grave of <figure> (siN)`: the first figure by id resting there, else the figure of the grave's origin event. It applies wherever the dossier names a site (places, key places, great dungeons, hook ends); the scar tail `; of <settlement> (sN)` is kept. In the viewer `HistoryState::matter_site_name` does the same for the block's places, key places and great dungeons (`the ruin of <settlement>`, `the grave of <figure display name>`); the hovers carry no place name and did not change; checks GM-V1 use the same function. Tombs, barrows and dens are as before (outside the ruling).

- Seed 42's heart line: `heart: the ruin of Glalivedell (si345) at (715, 894)`.
- Over the 200 worlds (190 stored files, the ten fresh ones): hearts printed as a bare `ruin` or `grave`: 0 (20 read `the ruin of`, 2 `the grave of`; 7 hearts are a bare `den`). All place lines: bare `ruin` 0, `grave` 0; `den` 71, `tomb` 7, `barrow` 1.

**Checks.** `linux-gcc-release`: build, `ctest -R matter` 6 of 6, lint 0 findings. Extension tree: `ctest -R ^gdext-` 5 of 5, T143 unchanged. Pins (`*-worlds.txt`, the content hash pins, `p6-09b-identity.txt`) are not touched: the data file change moves the content hash, validation records them.
