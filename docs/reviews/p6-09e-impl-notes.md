# P6-09e matter: sides and choice. Implementation notes

Generator engineer, 2026-12-27. Spec `docs/specs/p6-09e-matter-sides.md` r2, lead rulings L-E1 to L-E12. Generator 0.63.0, schema 38, world report v23. Written from the spec; the test writer's reference, fixtures and golden values were not read.

## 1. What was built

- **Versions**: `GENERATOR_VERSION` 0.63.0, `SCHEMA_VERSION` 38, `REPORT_HEADER_V23`.
- **Schema** (`db/schema.hpp`, `writer.*`, `rows.cpp`, `reader.hpp`, `writer_state.hpp`): `matter_actor` + 8 columns, `matter_key` + 3, new tables `matter_side`, `matter_ending`, `matter_link`, `matter_rumour` after `matter_hook` (88 tables), with row types, `write_*` (key order enforced) and `read_*`.
- **Stage context**: `StageContext::race_relations()` (the committed rows of history) for K6's `band` test; `MatterInput::race_relations`.
- **Kinds** (`derive/matter_kinds.cpp`): K14 `realm_besieged`, K15 `old_enmity` (after K8, excluded when a kept K8 has the pair); the wider event sets of 4.3; the score terms for deaths and recency; relaxed thresholds for the two kinds.
- **Choice** (`derive/matter.cpp`): 6.2 through one `pick` used by the regular choice and ladder steps 1 and 2; the step 2 order (two distinct years first); `side_pass`; stances reassigned after a widening.
- **Composition** (`derive/matter_compose.cpp`): actor steps 4 to 7 (leads, orders, hosts, holder), courts, bound items and key orders of 12.2 with a reason per key, hook tie 2 for roles 1 to 4 and 9 to 14, the floor test without voices.
- **Sides** (`derive/matter_sides.cpp`, new): sub-rules, the lines of 9.2, DARK (9.6), the fallback (9.3), stances (8), side and want of each actor (9.5, 10.1), endings (10.2), keepers, voices and openers (11.1), services (11.2), `two_sided`.
- **Links** (`derive/matter_links.cpp`, new) and **rumours** (`derive/matter_rumours.cpp`, new).
- **Titles** (`derive/matter_title.cpp`): the stacked-genitive rule.
- **Reader** (`derive/matter_checks.cpp`): GM0, GM3, GM4, GM7 over twelve tables, GM9, GM10; GM5 and GM6 now name the floor kinds 12 and 13 explicitly (they tested `kind >= 12`, which would have taken K14 and K15 for floor kinds).
- **Index and reports** (`inspect/matter_index.*`, `inspect/matter_report.cpp`): the API of spec 17, the v23 block, the dossier blocks; the exact line forms are in the header comment of `matter_report.cpp`.
- **Data**: `game/data/derive/matter.toml` (47 fields, `keys_bound_max` 4, the spec's starting values), `matters/realm_besieged.toml`, `matters/old_enmity.toml`, new forms in `last_refuge.toml` and `hidden_faith.toml`; load check `endings_max below sides_max`. 47 fields and 25 counts are written as `meta` keys (72 keys).
- **Test data roots**: `derive/matter.toml` copied byte for byte to all 50 roots that carry it. The four `matters/` files were also copied to the 49 roots whose copies equalled the 0.62.0 shipped files (a root without the two new kinds does not load). The fixture root `worldgen/tests/data/matter/` kept its own `matters/` files (they differed from the shipped ones before this change); its `derive/matter.toml` had the same values with other comments and is now the shipped file.

## 2. Readings taken

- **I-1** Sides are built before the actors (the leads are needed at step 4 and the courts at 12.1); the fallback side's approach town is computed directly as N(heart cell, the heart's settlement).
- **I-2** An alternative of an "else" chain that gives no usable lead (none, not live, ended, dead, already a lead) is passed over (reading T-6, L-E11). SUCCESSOR is read the same way over its three alternatives.
- **I-3** "The smallest order of K7's class (c)" is the smallest faction of kind 3, not ended, with `civ` c.
- **I-4** K5's "o = 1" is the candidate's state 3 (the lair holds a taken settlement). With o = 1 and no live heir the first line is skipped; VICTIM is not tried.
- **I-5** Stance 9 is given to actors of role 10 only. A voice that was already an actor in another role keeps its own stance, and `matter_side.voice` points at that row. A figure that is already the voice of an earlier side is not the voice of a later one (GM9: exactly one side).
- **I-6** The holder of 7.2 step 7 falls through to the region's controller when the heart's settlement gives no live realm.
- **I-7** In 9.5 "the side of q" is read as computed so far: the leads first, then the actors in order.
- **I-8** After a widening the stances, sides, wants and endings of all actors are computed again; keys, hooks, services and rumours are not.
- **I-9** The fallback side stores as `ending` the ending with its want and object (gainer none first, else any); when no such ending is held it is appended if `endings_max` allows, else the side points at ending 1 (L-E6). Not seen in 20 worlds.
- **I-10** An extra ending whose object does not exist (K7 with no conqueror, object (3, 0)) takes the heart entity as its object.
- **I-11** Bound items, "findables and copies whose location satisfies reason 6": artifacts with a prize site, lesser items and copies whose place is a place of the matter of role 1, 3, 6, 7 or 8. Reason 6 matches a form-1 place by site, else a form-2 place by settlement.
- **I-12** Reason 5 for an item without a holding reads the item's `holder_civ`.
- **I-13** Tie 2 of `matter_link` reads each place as stored: site ≠ 0 gives (9, site), else settlement ≠ 0 gives (4, settlement). Tie 5 is tried in both directions; the row names the lead that holds the stance.
- **I-14** Rumour source 1 uses the stored place the court folded into. Source 2 for a border town equal to the seat stores nothing and takes no next town (T-17).
- **I-15** Dossier: actor and key lines keep their 0.62.0 heads (`<role word>: <entity>`) and gain the tails; `; uncommitted` is written for realms and factions only; the service is printed in parentheses for a figure opener too; a link of tie 4 prints the hook's template title.
- **I-16** Words of my choice (the spec gives none): side rules `first party` … `dark party`; links `shares`, `meets at`, `turns on`, `shares the hook`, `is bound to`.
- **I-17** GM3 refuses a `matter_link` row whose `type` is 0 without tie 4 or the reverse; `a` < `b` and both stored is GM9's.
- **I-18** `matter.margin` is measured against the candidate that follows the matter taken in the total order of the step's list, as 0.62.0 did.
- **I-19** T-9 of the test notes was not read (outside what I may read); the holder is as I-6.

## 3. Facts confirmed (spec 28)

- **Item 4, M(o)**: by code. `OrdersSubsystem::master_of` and reader check O11 take the master from 136 `founder`, then each 140 `figure`; the stage reads the same events and keeps the figure when `died` is NULL and `status` is 1. Not run against the engine's state over 30 worlds; in 20 worlds no side with a live realm lead lacked a voice.
- **Item 6, giver types of `quest_hook`**: seeds 0 to 19 store types 3 (141), 4 (347), 6 (7), 7 (75) and no other.
- **Item 7, `land_mark.radius`**: in cells (`marks.hpp`: centre cell and radius; 0 is the whole region).
- **Item 8**: `ally_refused` (69) and `ally_withdrew` (70) carry roles `ally`, `partner`, `enemy` (`call()` in `event_catalogue.cpp`).
- **Item 11 and L-E10**: `monster.status` 2 is asleep (1 awake, 3 slain, 4 died). Of the 15 scourge matters stored in seeds 0 to 19 (great and lesser), 14 have a sleeping monster.
- **Item 13**: every form-1 `matter_place` row carries its site's settlement: 183 of 183 rows in seeds 0 to 19.
- **L-E4 and the camps**: `god.camp` and `race.camp` 2 is evil (0 good, 1 neutral).

## 4. Checks run

- `worldgen` and `worldgen-cli` build clean on `linux-gcc-release`.
- Seeds 0 to 19 at 1024: `generate`, `report` and `report --matter` succeed on all 20 (the reader checks GM0 to GM10 recompute every table).
- Seed 3 generated twice: byte-identical.
- `hash --detail` against the 0.62.0 binary on all 20: only `file`, `schema`, `table meta` and the `table matter*` lines differ.
- `determinism_lint.py`: 0 findings (one `std::vector<bool>` found and replaced).
- Seen in the 20 worlds, uncalibrated: great matter kinds old_enmity 16, long_war 2, realm_besieged 2; every great matter two-sided with two sides; `side_pass` 0 and `dark` 0 everywhere; 21 dark sides and 16 `unleash` endings, all on lesser matters; side rules 1 to 9 and 11 all occur, rule 10 does not; `sideless` 0; 2 to 4 endings per matter; all 48 lesser matters full; every world has a link to matter 1.

## 5. Not done, and for the next agents

- No tests, goldens, pins or Python reference touched; the 09b tests are red at 0.63.0 as expected. Only the two targets were built, on one preset.
- No calibration. K15 takes 16 of 20 great matters at the starting values (its base, the deaths and recency terms and four or more wars score high); the calibration should look at `old_enmity`'s base and bonus first, and at MS5.
- The fallback side, a figure opener on a great matter and stance 7 (`hunting`) did not occur in 20 worlds.
- Viewer (`gdext/`), CHANGELOG, README, CLAUDE.md, proposals and `questions-for-paul.md` are untouched. `MatterIndex` grew; `from_rows` has a third, defaulted parameter.
- For the auditor: `matter_sides.cpp` (every "most, then the smaller id" is a strict comparison over an ascending scan or an ordered map), `matter_links.cpp` (rows leave an ordered set), the `pick` template in `matter.cpp`, and the score's new products (bounded by the ranges of 14.2).

## Integration

Generator engineer, 2026-12-27, after lead rulings L-E13 to L-E18. Preset `linux-gcc-release` only. Logs and scripts in `~/.cache/the-unmapped/out/p6-09e/integ/`.

### Engine (commit fd04c0e0)

- **L-E13** (`matter_sides.cpp`, `compose_endings`): the loser of `recover X` and `possess X` is H(X) only when H(X) is not 0 and not the lead, else the opposing lead.
- **L-E14** (`matter_sides.cpp`, `stance_of`): any actor that is the stored voice of a side and not that side's lead takes stance 9 toward the lead, whatever its role; 9.5 then gives it that side, want and ending. Reading I-5 is withdrawn in that part. A figure that leads a side is its own voice and keeps the stance of its tests.
- **L-E15** (`matter_compose.cpp`, `lies_at`): reason 6 by the item's site against any place row of role 1, 3, 6, 7 or 8, else by its settlement against the settlement of any such row, whatever the form. Reading I-11 is withdrawn in that part.
- **L-E17**: `matter_want_word(0)` is `none` (`matter_index.cpp`); GM3 checks the want code of a side in range only (`matter_checks.cpp`), so a want 12 off the dark side is GM10's `matter_side: m<id> breaks the dark side`.
- **L-E16**: no change.

Result: `ctest -R 'matter|partition' -LE slow`: 13 of 13 green. `check-world --cli` on worlds regenerated with the rebuilt CLI: 0 differences in 50 of 50 (seeds 0 to 39 at 1024, 0 to 9 at 512). The lint: 0 findings. No reference, fixture or golden of the stage was edited.

### Older suites at 0.63.0, schema 38, report v23 (commit fb826b37)

- **Constants** in 100 test files: `GENERATOR_SPEC` and `VERSION` 0.63.0, version gates widened to accept 0.63.0, schema 38 and `reads 38` (the "above this build" probes are now 39), `# worldgen report v23`, 88 tables (lists, the 89, 91, 92, 93 and 112-line forms, the shifted indexes of `meta`, `pass` and the layers), 103 schema rows, the empty world at 112 pages (458752 bytes, observed with `generate --until none`; the four root pages of spec 15.1).
- **`p0_04_reference.hpp`**: the DDL of `matter_actor`, `matter_key` and the four new tables, copied from `p6_09b_matter_reference.py` (`DDL`), which equals the spec's 15.1 and the built schema; the empty-table hashes by column count (14, 10, 16, 11, 5, 8).
- **Goldens by L-M1**, the gate being that no line differs but version, schema, header, `table meta` and `table matter*`:
  - constant lines only, by substitution, with the reference's constants changed in step: `p6-02-roads` (also `EMPTY_WORLD_PAGES` 112), `p6-04a-prizes`, `p6-06a-ferries`, `p6-07-hooks`, `p6-07a-rock`, `p6-07b-floor`, `p6-08a-creatures`, `p6-08c-plans`, `p6-08d-sky`, `p6-09-structures`, `p6-09d-holds`. `golden --check` agrees for rock, creatures, ferries, structures, sky and plans; roads, floor, prizes and hooks cannot be checked (they failed the same way at 0.62.0 and before).
  - re-recorded from the reference stamped 0.63.0 (`p3_report_reference.py` gained `STAMP_063`, `use_version("0.63.0")` and the DDL of spec 15.1; inputs are the 0.62.0 report inputs stamped by `stamp-inputs`): `p3-07-report.txt` (header, 35 `table meta`, 70 changed and 140 new `table matter*` lines, 47 full and 48 summary hashes), `p4-04-markers.txt`, `p4-01-timeline.txt`, `p4-05-browser.txt` (the five `details` lines the reference moves with these inputs were put back as at 0.62.0, where the same five moved to the same values and the C++ output equals the old ones).
  - `history_report_v3_test.cpp`: the two h12-v3 hashes from the reference at `--version 0.63.0`; the 0.62.0 values reproduce first.
- The test writer's two identity filters (`p6_04_property_common.hpp`, `derive_sky_p608d_property_test.cpp`) were left as written.

### The full default suite

`ctest -LE slow -j 3`, 245 entries, two full runs of three allowed. Run 1 (after the changes above): 235 passed. Run 2, on commit fb826b37: **241 passed, 4 failed**, every failing check a pin that only validation records:

| Entry | Checks | Pin |
| --- | --- | --- |
| `worldgen-tests-alliances` | `history_alliances_data_test.cpp:342` | content hash of `game/data` |
| `worldgen-tests-other` | `db_determinism_test.cpp:385`, `stages_pipeline_test.cpp:498, 511`, `data_history_golden_test.cpp:46, 53` | world-file pins, the content hash of no data, `p3-01-data.txt` |
| `worldgen-cli-tests-history-settings` | `cli_history_settings_test.cpp:528, 542, 554` | rows that carry the pinned content hash |
| `worldgen-cli-tests-other` | `cli_golden_test.cpp:132, 135`, `cli_p1_generate_test.cpp:92 to 95, 116, 154, 171, 174, 175` | `p0-worlds.txt` (empty and test-pattern worlds) |

Also validation's and not touched: `p1-worlds.txt`, `p3-worlds.txt`, `p3_data_reference.py` (`CURRENT` 0.62.0), the cases of `tools/ci/world-hashes.sh`, and the placeholder `p6-09e-identity.txt` (its case compares nothing until recorded).

### Unresolved and not run

- Only `linux-gcc-release` was built and run; no other preset, no slow suite, no MSVC.
- Not seen in the 50 worlds: the fallback side (I-9), the object of a K7 extra without a conqueror (I-10), a figure that leads one side and would be the voice of another.
- For the as-built spec: 10.2 (the loser rule as L-E13), 8 (a voice of any role), 12.2 reason 6 (L-E15), 14.2's message (L-E16), 16 (GM3 and GM10 as L-E17).

## Round 2

Generator engineer, 2026-12-27. Spec r3, lead rulings L-E26 to L-E30. Generator 0.63.0 and schema 38 unchanged; no tuning field, `meta` key, column or code added. Preset `linux-gcc-release`, targets `worldgen` and `worldgen-cli` only. The reference, fixtures, goldens and tests were not read or touched. Scripts, logs and worlds: `~/.cache/the-unmapped/out/p6-09e/r2/` (`sweep.sh`, `summary.py`, `summary.txt`, `sweep.sum`, `hash.sum`, `worlds/`).

### What was built

- **Facts** (`matter.cpp`, `matter_internal.hpp`): R(p) `realm_of`, parted and the freed realm (`freed_of`), K(a) `cast_out`, `bond_since` (the newest alliance or vassal row in force of a pair), dead(x), W of a last refuge (`refuge_wars`). The audit's A7: `in_force_` is a set of one key type and the lookup builds that key (no heterogeneous comparison).
- **4.3.1** (`matter_compose.cpp`): `compose` replaces the composed candidate's X by X with W, so every rule but the score reads it; `compose_events` takes the last war, its end, takings and battles, then the earlier wars, then the salience walk.
- **9.2.1**: K3's recover line is not built for the caster-out; the third line names K(a).
- **9.2.2** (`merge_sides`): after the dark side, before the fallback; the guard uses the same two-sided test as 6.1. Co-leads are actors at step 4, targets after their lead, and take the stance of the co-lead rule.
- **9.5 and 9.5.1** (`side_by_route`, `bar_of`): routes in `seq` order, bars B1 to B4, V+ computed in `build_sides`; test 5's event clause is void for a parted pair.
- **10.1** rows 2, 3, 5 and 7; **10.3** advocates (`add_advocates`), rows appended at step 10 and left out of the floor test; `widen` drops them before it adds rows and `assign_stances` finds them again.
- **11.1.1** (`find_voices`): two passes, computed with the sides; the court of a voice borrowed by rows 2 to 4 is the seat place of that realm.
- **Reader**: GM9's new clause; GM7 recomputes everything else. `matter_tables_problem` has a fifth, defaulted parameter that returns the co-leads of the recomputation; `MatterResult::co_leads` (`MatterCoLead`), `MatterSide::co_leads` filled by `MatterIndex::load`.
- **18.1** (`matter_index.*`, `matter_report.cpp`): `matter_state_text`, `matter_want_text`, `matter_object_entity`, `matter_object_phrase`, `matter_seal_text`; W1 to W7 in the dossier.

### Readings R3-1 to R3-9

- **R3-1 confirmed for seed 70, short for seed 187.** Seed 70's 1,830 dead are event 1149, kind 85 `battle_led`, year 5090, the Court of Osmiell (c1) as `loser`, an event of X: the Court is in V+ and is now uncommitted. The Circle of Iathshia (c8) fought there as `loser_ally` and is not in V+; it stays on the cult's side. In seed 187 the relic's corruption caused a claim on the Warrens of Gnuzdrink and a `war_declared` on the Glialia Ring; neither kind is in V+, so both still stand with the cult that would unleash the sword. Built as the spec defines V+; adding the `defender` of a `war_declared` of X (and the `loser_ally` of the battles) would be a one-line change for the lead to rule on.
- **R3-2, R3-3, R3-4, R3-7, R3-8, R3-9**: built as read. Roles confirmed in the catalogue: 125 `rebel`, `overlord`; 126 `vassal`, `overlord`; 112 `taker`; 115 `civilization`; 119 `civilization`.
- **R3-5 confirmed**: no K4 subject in 200 worlds has a 119.
- **R3-6 confirmed**: role 2 `faction` of kind 130 is the faith taken up (with `god`), role 4 `former` the one left (with `former_god`).

### Readings taken (for the spec and the reference)

- **I-20** 4.3.1, "at most three" and "at most four": counted over the ordered lists, whether or not an event was already held (the first three takings of the list; battles fill the list to three; the first four of the sequence of earlier declarations and their ends). An event already held is passed over and not replaced.
- **I-21** The parted amendment is inside test 5 itself, so it also binds the co-lead rule, allied(a, b) and tie 5 of `matter_link`.
- **I-22** 10.3, a party that is no actor: by the letter it must have "want 0" when evaluated, but a realm that refused gets `reconcile` from 10.1 row 7 and a hunter `destroy` from row 6, so the letter would never add the parties the section says it adds. Built: it qualifies with want 0 **or with the want and object of that ending**.
- **I-23** 10.1 rows 2 and 3 are given only to a party that can act (a live realm, a faction not ended, an alive figure). By the letter a dead figure of the caster-out realm "wants to destroy" the relic (seen in seed 70 before the change).
- **I-24** W1 on an actor line is applied only to the realm itself; another actor of that side still prints `keep <realm>`. The ending line keeps its `; to <gainer>` after `<realm> keeps its vassals`.
- **I-25** After a widening the advocates of the first pass are dropped before the widening adds rows, so that the rows of step 10 follow every other row (invariant 26). No widened matter has an advocate in 200 worlds.
- **I-26** `matter_object_phrase` takes the party the phrase is said of and a naming function; `matter_tables_problem` gained a defaulted out-parameter (the spec says no other signature changes; `co_leads` cannot reach the index otherwise).
- A positional `MatterSide{...}` with fifteen values no longer compiles under `-Werror=missing-field-initializers`; none exists in the tests today.

### Measured, seeds 0 to 199 at 1024 (`summary.py`, an independent scan of the stored rows)

| # | Round 1 | Round 2 | Bound | |
| --- | --- | --- | --- | --- |
| MS17 | 9 great, 28 some | 0 actors on a side whose ending names them or their realm the loser; 0 at odds with the lead's realm; 0 parted; 0 caster-out on a holding side (every matter of every world) | 0 | met; V+ is proved by GM7 only |
| MS17, moved | | 66 actors of great matters went from a side to uncommitted, 10 to another side (renumbering by merges included), 28 actor rows are new | | reported |
| MS18 | 30 | 25 great matters with two endings of one outcome and object; 0 where the gainers are joined by an alliance or vassal row in force | 2, 20 | allied met; all duplicates 25 against 20 |
| MS19 | 60 of 65; 28; 88 | `reconcile` unfavoured 44 of 64 (69%); `destroy` unfavoured in 28 great matters; all outcomes 72 of 570 | 50%, 15, 45 | **missed, all three** |
| MS20 | 13 | 11: seeds 2, 105, 169 (`fallen_realm`), 29, 167, 183 (`hidden_faith`), 65, 149, 165, 189, 194 (`horror_sealed`) | 6 | **missed**; MS3 185 of 200 (92.5%) |
| MS21 | 3 to 6 events | 24 last refuges, 9 to 12 events, median 12, none below 6; seeds 60 and 87 store 12 with the declarations and the peace | 3, 8 | met |
| MS22 | | 1 world: seed 86, `old_enmity` to `last_refuge` (the last refuge scored 1272 against 1264 at round 1 and failed the floor; with W it passes) | 10 | met |

- **Why MS19 misses.** One row was added by step 10 in 200 worlds; 25 uncommitted actors favour an ending through 10.1. Of the 28 unfavoured `destroy` endings, 13 name a monster with no 51, 87 or 136, 4 a relic with no caster-out, and in the other 11 every hunter is a lead or sits on a side (seed 13: the realm of the hero leads "recover"; seed 19: both hunters lead sides). A `reconcile` advocate is missing where the realms that refused are at odds with a party or stand on a side.
- **Why MS20 misses.** The order's realm already speaks for another side (seed 65 and 149: the hold whose order guards the seal leads "reopen"; seed 2: the order serves the conqueror), or a hidden cult was taken in by no realm (183). Seed 42 has its voice (the ruler of the House of Finen).
- **Kind shares**: unchanged but `last_refuge` 24 (23) and `old_enmity` 47 (48). Two-sided 200 of 200, no one-sided world, `side_pass` 12, dark sides 25, MS4 129 worlds with an uncommitted realm or order (106), sides of great matters 478 (483), links to matter 1 4,696 (4,658).

### The critic's seeds

| Seed | Now |
| --- | --- |
| 15 | gone: the Warrens of Zatchgreeg are uncommitted and want to keep Warlord's Drop |
| 22 | gone: the Warrens of Nubab are uncommitted |
| 56 | gone: the Kingdom of Ashur is "victim of" the Mob on the rebels' side; the Mob "wants to keep its vassals" |
| 70 | gone for the Court of Osmiell (uncommitted) and the Horde (leads "destroy"); the Circle of Iathshia still favours the unleashing (R3-1) |
| 187 | **not gone**: Gnuzdrink and the Glialia Ring still favour the unleashing (R3-1) |
| 119 | gone for the Bat-Grub Mob (uncommitted); the Bugrork Mob stays with the cult as an enemy of the lead, by the rule |
| 183 | gone: Clan Dorndark with the Flaeiash Ring, one "expose" ending; the cult's side still has no voice |
| 21 | gone: the Hold of Dandgra with the Warrens of Sneezz, one "reopen" ending |
| 14 | partly: the Derd League favours `reconcile`; the Realm of Rathenn refused and stays without a want |
| 42 | gone: voice Fenlie, court Iennmie |
| 60 | gone: 12 events with the wars of 5724, 5813 and 5948 and the peace of 5984 |
| 87 | gone: 12 events with the war of 5470, Brasbrinham and the peace of 5761. W2 as specified now prints "The Dald League wants to restore The Dald League" |

### Checks

- Build clean (`worldgen`, `worldgen-cli`). 200 worlds generate; `report` and `report --matter` succeed on all 200 with empty stderr, so every reader check passes.
- Seed 3 twice: byte-identical.
- `hash --detail` against the round-1 world on 20 seeds (0, 3, 7, 14, 15, 21, 22, 38, 42, 56, 60, 70, 87, 119, 123, 133, 160, 183, 187, 199): only `file`, `table meta` (8 seeds) and `table matter*` lines differ.
- Lint: 0 findings.
- Not done: no test executable built or run, no comparison with the reference (`check-world`), one preset only, the viewer's use of the wording functions.

## Round 2 integration

Generator engineer, 2026-12-27. Lead rulings L-E31 to L-E39; the test writer's part 5 (cfd5b09c). Generator 0.63.0 and schema 38 unchanged. Preset `linux-gcc-release`, every target. Scripts, logs and worlds: `~/.cache/the-unmapped/out/p6-09e/r2b/` (`build.sh`, `sweep.sh`, `all.sh`, `summary.py`, `summary.txt`, `cw/<seed>.txt`, `ctest.log`, `worlds/`).

### Engine

- **L-E32** (`build_sides`, V+): (a) for every event of X, the `defender` of a `war_declared` (21) and the `holder` of a `claim` (20) that cites it in `event_cause`, whether or not the caused event is itself in X (the reference's T-37; first built as "a 21 or 20 of X", which the letter of the ruling and grid `vplus-war-outside` rule out; no world of 200 tells the two apart). `claim_settlements` (39) is not counted. (b) every `loser_ally` realm of a battle of X.
- **L-E33** (`allied_across`, read by `side_by_route`): a realm whose stance is "ally of" q, for which test 5 of section 8 holds toward a lead or co-lead of q's side and toward a lead or co-lead of a side opposed to it, has side 0. Its stance is stored; it is no bar. An order is not covered. Its want is 10.1's (row 8 gives `reconcile` in K8 and K15); 10.3 list 2 holds it already. The same as T-38.
- **L-E35** (`matter_object_phrase`): want `restore` whose printed object is the realm it is said of prints `be restored` ("wants to be restored"). An ending line and another actor of that side are unchanged ("restore The Dald League; to The Dald League").
- **Reading I-20 withdrawn (4.3.1).** The comparison found 7 worlds (6/m3, 59, 60, 84/m2, 117, 173, 188/m2; `matter_event` only): the engine counted the caps over list positions, the reference over events taken (T-32). The spec says "an event already held is passed over" and "when fewer than two takings were taken", so the engine departed; `compose_events` now counts events newly held. The worlds gain battles of the last war in place of old sacks picked by salience. If the lead prefers I-20, it is the lambda `take` and three loops.
- The three new test sources compiled unchanged against the API; nothing in the seam header or the engine's API had to move.

### Comparison

- `check-world --cli` on seeds 0 to 199 at 1024: **0 differences in 200 of 200** (first run, before the caps: 193 of 200, the 7 worlds above).
- **The bars: one rule, two counts.** The engine's first sweep counted 76 actors of great matters against the round 1 rows; the reference's census counts every matter of a world by bar (199 at part 4, 218 after L-E32). Row for row the worlds agree.
- I-21, I-24 to I-26 against T-30, T-31, T-34, T-35: no difference in 200 worlds or in the round 2 grids.
- `ctest -R 'matter|partition' -LE slow`: 11 green (the two r3 entries, the goldens and both partition checks among them), 4 red, all on the tests' side, not edited:
  - **D-1** `worldgen-tests-matter-unit` (`derive_matter_p609b_unit_test.cpp:58`, grids `k08-long-war`, `titles-skip`, `titles-wrap`, `titles-fallback`): the golden `p6-09b-matter.txt` now carries the diagnostic line `bar m1 actor 3 B2 route 2 side 0` and the round 1 loop does not leave the diagnostic prefixes out (the 09e loops do). Engine 32 lines, golden 33; every other line equal.
  - **D-2** `worldgen-tests-matter` (`derive_matter_p609b_test.cpp:513`, seed 1 at 512) and `worldgen-cli-tests-matter` (`cli_matter_p609b_test.cpp:113`): the C++ `dossier_skeleton` prints `at large` for lesser matter 4, a scourge asleep; the dossier prints `asleep` (18.1 W5).
  - **D-3** `worldgen-cli-tests-matter-sides` (`cli_matter_p609e_test.cpp:165`, seed 1): expects `; sealed` on every ending of `seal` 1; the ending is a `keep` of a region, which has no tail (18.1 W3).
- No P-n: nothing is left where engine and reference differ.

### Measured, seeds 0 to 199 at 1024 (`summary.py`, stored rows)

| # | Bound (L-E36) | Measured |
| --- | --- | --- |
| MS17 | 0 | 0 in every matter (loser, at odds, parted, cast out). Against the first sweep of round 2: 16 actors of great matters went from a side to uncommitted, 2 actor rows are new |
| MS18 | allied 2, all 30 | allied 0, all 25 |
| MS19 | 0 with a stored candidate and no advocate | `reconcile`: 38 of 64 unfavoured (44); with a candidate 4 by the reference (49, 106, 150, 166), 8 by a scan of the whole history in place of X (adds 47, 109, 157, 190, whose refusals are outside X); none 34 (30). `destroy`: 28 great matters; with a candidate 10 (13, 19, 31, 41, 53, 108, 138, 140, 158, 164: the hunter leads a side in every one), none 18. All outcomes 66 of 570 (72). 3 advocate rows added. **Not 0**: a candidate that leads, sits on a side or wants something else does not qualify (tests notes 31.1) |
| MS20 | 12 | 11 (2, 29, 65, 105, 149, 165, 167, 169, 183, 189, 194); MS3 185 |
| MS21 | 3, median 8 | 24 last refuges, 9 to 12 events, median 12, none below 6 |
| MS22 | 10 | 1 (seed 86) |

Kind shares unchanged (old_enmity 47, dominion 30, realm_besieged 25, last_refuge 24, scourge 20, long_war 17, horror_sealed 11, fallen_realm 7, dark_relic 6, horror_awake 6, hidden_faith 3, blighted_land 2, hoard_regalia 2). Two-sided 200 of 200. An uncommitted realm or order in 134 worlds (129). Poorest: seed 152, "The Blight on the Drowsing Reaches", sum 20; then 122 (22), 50, 160, 187 (25).

The critic's seeds: 15 Zatchgreeg uncommitted, keeps Warlord's Drop; 22 Nubab uncommitted; 56 Ashur "victim of" the Mob on the `throw off` side; 70 the Court of Osmiell and now the Circle of Iathshia uncommitted; 187 Gnuzdrink and the Glialia Ring uncommitted, want nothing (L-E32); 119 the Bat-Grub Mob uncommitted, the Bugrork Mob with the cult by the rule; 183 Clan Dorndark with the Flaeiash Ring, the cult's side still without a voice; 21 the Hold of Dandgra with the Warrens of Sneezz; 14 `reconcile` favoured by Clan Kurin (L-E33) and the Derd League; 42 voice Fenlie; 60 twelve events; 87 twelve events, "The Dald League wants to be restored".

Seen, not changed: seed 183 prints "wants to keep hidden The Starward Circle of Nasnut" of the Circle itself (a W1-like case for `keep hidden`).

### Checks

200 worlds generate; `report` and `report --matter` succeed with empty stderr; seed 3 twice byte-identical; lint 0 findings. Not run: the full suite, the slow entry `slow-matter-sides-r3`, other presets.

## L-E46: GM9's loser clause excuses co-leads (audit A8 to A10)

No world byte moved (seeds 21, 86 and 152 at 1024 hash as before). The clause stays where it was in GM9. When it meets an actor of a side that is neither its lead nor its voice and is the loser of that side's ending, it runs the recomputation of GM6 there and then (`check_sides` fills an optional `MatterResult` that GM6 reuses) and refuses the actor only if the recomputed co-lead list does not hold (matter, side, actor). A world without such an actor, which is every generated world so far, is checked in exactly the order and at the cost it was; no other check or message moved. The reference does the same in `reader_problem`. The check never runs without the recomputation's inputs: `matter_tables_problem` returns "the tables cannot be checked without the history" before GM4, so a load without history, sites and hooks succeeds only for a world that did not run the stage. A8's wording ("every side reads as having no co-lead, with no error") holds only for such a world, and the header comment beside `MatterSide::co_leads` says so. A9: the dead switch `bars` in `side_by_route` is gone.

Fixture: `worldgen/tests/derive/derive_matter_p609e_loser_test.cpp` (entry `worldgen-tests-matter-sides-loser`), shipped seed 46 at 512, whose great matter has a merged side. With the co-lead written as the loser of its side's ending GM9 passes and the first error is GM7's `matter_ending: rows disagree at m1` (the stage does not write that ending in this world, so a full load of a hand-edited row cannot succeed); with a plain member written so, the error is GM9's `matter_actor: m1 breaks the sides`. No co-lead was found in seeds 0 to 29 at 512; seeds 36, 46, 61, 67 and 117 have one.
