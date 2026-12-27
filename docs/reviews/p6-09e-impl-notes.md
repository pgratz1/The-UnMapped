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
