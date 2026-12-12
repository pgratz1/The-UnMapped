# P6-02 roads, passes and the sea: test writer's notes

Spec `docs/specs/p6-02-roads-passes-sea.md` r2, part C (sections 16, 19, 20). Written from the spec alone. The
engineer's branch was not read.

## What was added

- `worldgen/tests/reference/p6_02_roads_reference.py`: the reference. Commands: `golden [--check]`, `vectors [NAME]`,
  `fixtures [--check]`, `check-world DB [--tuning NAME] [--data ROOT]` (reader checks R1 to R13 and the row
  invariants of 16), `selfcheck` (0 failures, including corrupt copies of a hand-made world). `check-world --replay`
  exits 2 ("not built", reading T-1).
- `worldgen/tests/reference/p6_02_serve.py`: serves the older references with the 0.44.0 catalogue (kinds 142 to 148,
  and `landing` and `gate` appended to 22, 71 and 85). `self-test` gives 0 failures. It does not serve the roads
  subsystem.
- `worldgen/tests/data/roads/roads-small.toml`, `roads-sea.toml`, `zero.toml`: edits over the shipped
  `history/roads.toml`.
- `worldgen/tests/golden/p6-02-roads.txt`: constants, streams, catalogue rows, appended values, salience, summary flags,
  template hashes, fields, race fields, stats keys, fixture hashes, 25 formula vectors, and the nine world cases marked
  `PENDING`.
- `worldgen/tests/history/p6_02_api.hpp` and `p6_02_api_impl.hpp`: the adapter. The switch `UNMAPPED_P602_API` is off.
  `P602_REQUIRE_INTEGRATED()` also needs generator 0.44.0.
- `worldgen/tests/history/p6_02_checks.hpp`: the C++ port of the reference (`p602_f`: the rules and the vectors;
  `p602_check`: R1 to R13 and the invariants). `p6_02_property_common.hpp`: the check every property world runs.
- Test files `history_roads_p602_test.cpp`, `_unit_`, `_golden_`, `_property_a_` to `_d_`. CTest entries
  `worldgen-tests-roads`, `-roads-unit`, `-roads-golden`, `-roads-property-a` to `-d`, and the slow entries
  `-slow-roads` (suite `roads-slow`: shipped seeds 0 to 19 at 1024) and `-slow-roads-b` (suite `roads-b-slow`: civs4,
  `--races elf,dwarf` and span 12000).

## What runs now and what waits for the engineer

These cases run now and pass on `linux-gcc-release`, with `worldgen-tests-partition` passing too:

- the golden's constants, catalogue, fields, race fields, stats keys and fixture hashes against the adapter;
- the template hashes (142 to 148 from the adapter; 7, 8, 9, 22, 71 and 85 from the 0.43.0 `report.toml` with the
  opener and clauses of 11.2; both transforms are idempotent, so these cases still hold after the engineer edits the
  file);
- the port's 25 vectors against the golden, which shows that the Python and C++ readings agree.

Every other case returns with a MESSAGE until the code is integrated:

- the data checks;
- the shipped race fields;
- the catalogue rows written to a world;
- corrupt copies refused by both readers;
- report v23;
- the engine's search, quay, lanes, merge and gate functions compared with the port;
- the timeline;
- resume;
- I0;
- all property worlds.

With the switch turned on, `p6_02_api_impl.hpp` names library symbols that are guesses (every one is marked GUESS):

- `worldgen/history/roads.hpp`, `RoadSearchInput`, `road_path`, `harbour_quay`, `lane_list`, `merge_open_graph`;
- `gate_*_permille`, `gate_value_of`;
- `Config::roads`;
- the timeline's `roads_at`, `border_built_at` and `landmasses_voyaged`;
- `inspect::event_kind_group`.

The integrator maps these to the real names.

## Readings

- T-1: the whole-world replay (`check-world --replay`) and the golden world cases are not built. They need a roads
  model inside the `p3_conflict_reference` chain, which is larger than this task. The golden holds `case <name> PENDING`.
  This needs a lead ruling or a follow-up task.
- T-2: the fixtures are edits over the shipped content, as in FA-04. The witness seed of roads-sea and a gate witness
  can only be chosen on the built engine. `-property-b` reports missing witnesses and does not fail on them.
- T-3: message forms. A field out of bounds gives `history.roads <field> <v> is outside <lo> to <hi>`. The named
  checks start with `roads ` (for example `roads pass_build %d is above road_max_cost %d`).
- T-4: templates are asserted as the spec prints them. If the wording changes, the adapter's table and the golden's
  template lines change together; the structure of the choices does not change.
- T-5: R8 says a landfall's `founding_event` is a cause "of the same year", which conflicts with the Q4 waiting list.
  The port accepts a founding year at or before the landfall's year.
- T-6: invariant 1 counts bridges with the shipped river share of 500.
- T-7: on the shipped tuning only `enabled` 1 and `gate_floor_permille` 200 are asserted, and every field is checked
  to lie within its bounds.
- T-8: event-value `seq` is 1-based (`landing` is 4 on kind 22), as the spec's 11.1 table gives it.
- T-9: in the serve script, `caused` = 1 for kinds 142 to 148 is a guess.

## Spec ambiguity

- A-1: are the zero values of `landing` and `gate` written as rows on every battle of kinds 22, 71 and 85, as FA-05
  does for `ordered`?
  - If yes, every older fixture world's `event_value` changes. That contradicts 10.2's "older fixture goldens keep
    their rows", and those goldens would need real re-recording, not an L-M1 stamp change.
  - If no, R11 and R13 must treat a missing row as 0. The port does that either way.

## Older goldens and tests at risk at integration

None were re-recorded. Changing them now would fail or skip them before integration. These need changes in the
integration step:

- the `0.43.0` literals in the adapters `fa_01*`, `fa_02`, `fa_03*`, `fa_04*`, `fa_05`, `p5_04a`, `p5_06`, `p5_08`,
  `p5_11*` and `p6_01` `_api.hpp`;
- the `0.43.0` literals in `p0_04_reference.hpp`, `p1_07_mountain_height_test.cpp`, `data_history_golden_test.cpp`,
  `db_writer_reader_test.cpp`, `history_alliances_data_test.cpp` and the CLI tests `cli_history_conflict`,
  `cli_history_settings`, `cli_p1_07_identity` and `cli_passes`;
- the references `p3_report`, `p4_browser`, `p4_markers` and `p6_01`;
- the `v22` header literals in `history_report_v2/v3/v4/blocks`, `history_report_checks.hpp`,
  `history_figures_views/h17`, `history_alliances_h16`, `history_renaming_readers`, `p3_07_engineer`,
  `history_relations_report` and `cli_history_report_test`;
- `SCHEMA_SPEC` 20, `STREAMS` 158 and `KINDS` 141 in the adapters `p5_04*`, `p5_06`, `p5_11b`, `fa_04*` and `fa_05`.

The H32 report fixture and the v23 report reference (`p3_report_reference`) are not written. They are owed with T-1.

## Round two

This round closes T-1 and A-1 above and brings the older tests and goldens to 0.44.0. Every golden is recorded from
the Python references (through `p6_02_serve.py` for the older chains), never from C++ output.

### What was added or changed

- The roads model (`p6_02_roads_model.py`) is part of the reference chain. It falls back to the shipped `history.roads`
  when a served fixture root predates the roads. It also gives the battles of a world without the roads subsystem
  `landing` 0 and `gate` 0. Both values are sparse (L-R8), so neither writes a row.
- `p6_02_roads_reference.py check-world --replay`: 0 differences on seeds 10 to 29 at 1024 and 0 to 9 at 512. Its
  golden world cases are recorded, and its roads-sea seed is W = 8.
- H32 (`p6_02_h32_fixture.py`, built from H31; `h32-v23.toml` and `.expected.txt`, 90 lines) is read at v23 by
  `p3_report_reference`. Both C++ readers and `p602_check::reader_problems` must pass it.
  - Not covered: reason 0 and 2, and harbour ending 5.
- `p3_data_reference` serves 0.44.0:
  - `history.roads` has 10.3's fields from the roads reference's `FIELDS`.
  - The three race fields are optional and appended after `delving_permille` (reading T-R12).
  - An older version reads a 0.44.0 root without them.
  - `p3-01-data.txt` is re-recorded. Its `game/data` hash equals the C++ world's `content_hash`.
- The renderer of `p3_engine_reference` always reads a missing value as 0 (L-R8).
- `p4_timeline_reference` and `timeline_support.hpp` add the road and built lines of 14.2 to D(Y).
- `p4_markers_reference` and `markers_support.hpp` add glyph 27 and the link lines and drawing of 14.4 (readings K-R1
  to K-R3).
- `p4_browser_reference` adds group 12, the harbour search and the `roads:` block line.
- The integration readings G-2, G-4, G-5, G-6, G-7 and G-11 are applied in the roads, conflict and relations
  references.
- The older goldens are re-recorded at 0.44.0:
  - p3-04 to p3-07, p4-01, p4-04, p4-05, p5-02 to p5-12, fa-01 to fa-05 and p6-01;
  - the H22 to H31 expected files, with their headers at v23.

### Test-side fixes

- PN2 (`history_pantheon_property_c_test.cpp`) is restated as a ratio pooled over seeds 7 and 8 with a 5% margin
  (`nn*20 <= m*21`, `d <= nn`, `d < m`). The sums are printed. One seed's exact count moved with the roads and was too
  brittle a witness.
- `history_vassalage_property_a_test.cpp`: when seeds 0 to 9 miss a kind, the test scans seeds 10 to 39 for a witness.
- `history_orders_fa04a_test.cpp`: the cited battle is chosen among battles that no `order_fought` cites, so O14 is
  met before O15.
- `fa_02_faiths_reference.py` invariant 1 (reading T-R13). In faiths-small-3-512 a town hidden under c6 is taken by
  c4 in 5324 and ruined in 5325, and c4 holds the faith openly.
  - The pantheon's T4 pass reads the owner as its step left it. The next step closes the row by rule 1 (the ruin),
    since "the first that applies" is strict.
  - The year between the two is exempt. Before this round, such a year arose only before a rule-2 close, which was
    already exempt.

- The fixture roots `worldgen/tests/data/geo` and `geo-small` take the calibrated `history/roads.toml` and
  `history/conflict.toml` (`border_friction` 440). The calibration commit changed only `game/data`, and P3-01 test 1
  wants identical copies. Their races keep no road fields, as 10.2 says. So since 0.44.0 the hash of `geo` differs
  from that of `game/data`, and P3-01 test 9 is restated to say so.
  - `p3_01_history_data.hpp` (its `ROADS_TOML`, `border_friction`), `p5_06_figures_data.hpp` and the content hash in
    `history_alliances_data_test.cpp` follow.
- The landmass stat in `p6_02_roads_reference.py golden`: a replay holds no geography rows, so
  `landmasses_peopled_at_end` was 0 in round one. It now reads the input world's `region` rows.
- H32's landfall town gets the ruling standing 3 in `settlement_race`.
- The FA-05 golden's `constant header` follows the served report version (v23).
- Battles may cite kinds 142, 143, 145 and 147 (9.4, 9.7). `p3_06_conflict_support.hpp` leaves them out of the one
  `war_declared` cause.
- The markers property test allows the harbour fill and the two link colours.
- FA-01 V3 (`history_vassalage_reader_test.cpp`): when the reopened bond's overlord submits later and comes first in
  key order, the first error names that row.
- FA-01 20.3: the rebellion witness is the first of seeds 0 to 3 of vassalage-forced that holds one.
- P6-01 I1 is restated as P1-07's identity was at FA-04a, because P6-02 changes every world's history.
  - What must still equal 0.42.0: the schema line, the layers, and the geography, chronology and catalogue tables (36
    lines).
  - Templates: those of 71 and 85 are checked by P6-01's clause and no longer by their whole hash. The kinds 7, 8, 9
    and 22 are not compared.
- `cli_history_settings_test.cpp`: the version literal is 0.44.0.

- The model gives the inputs built without a world file the road rows that the C++ harness's `inputs_of` gives
  `HistoryInputs`: one landmass, the regions' coast cells and seeds, the borders as given, and no pass rows.
  - This covers the synthetic and stress geographies of the conflict, renaming, monsters, relations and depths
    fixtures, where round one ran no roads.
  - A pass border with no pass row is improved as C++ does it: capped 0, region the smaller id.
- `fa_04_orders_reference.py golden_text_042` runs its world cases before `vectors_042`. The vectors leave module
  state behind that changed the replayed worlds (orders-small-0-512 founded 5 orders, against 4 in the C++ world and
  in a clean replay).
- `p4_timeline_reference.py` serves 0.44.0 when no `--rules` is given, so meta is stamped 0.44.0 and schema 21.
- The H fixtures' pass rows carry a one-cell path, cell 0, because the pass reader refuses an empty path.
- The `road_built` template in `p3_01_history_data.hpp` follows the shipped one (`{partner:with}` after `{to}`,
  commit 679130ba).

### Defects and differences to report

- D-2 (generator, or spec): the stat `roads_by_race` is "six counts by builder race, race id order" in 14.1 item 6.
  `digest.cpp` prints one count for each row of the race table, so a world with fewer races prints fewer counts.
  - Example: H1 has three races, so the reference prints `0/0/0/0/0/0` and C++ prints `0/0/0`.
  - The reference follows the spec. This alone fails the full-level report hashes of the P3-07 fixtures with fewer
    than six races (`-history-report`, `-relations` H14 and H15, and the other fixture report hashes).
  - Either the spec should read "one count per race present" (as every other per-race stat does) or the C++ should
    print six. This is the lead's ruling.

- D-1 (generator): `history_report.cpp` (about line 2811) heads a harbour's `[sites]` entry as `sanctum of the hidden
  cult fa0`. The spec wants `harbour of c<id> <name>` (reading T-R9). This blocks the full-level hashes of worlds with
  harbours and H32's harbour site lines.
- F-T9 (older): `faiths_adopted_overlord` differs on seed 23 at 1024.
- Port against reference: the C++ check R5 tolerates a missing pass row, and the reference requires one.
- The geo fixtures' `roads.toml` keep the values from before calibration (open reading).

### Waiting for validation

`p0-worlds.txt`, `p1-worlds.txt`, `p3-worlds.txt` and the no-data hashes are not recorded here. The suite results
below list the entries that fail only for want of them.

### Further fixes in the last rounds

- The browser's Python reference reads a missing `landing` or `gate` row as 0 and lists it, as `HistoryView::load`
  does (L-R8 as built); the C++ browser dump now covers the thirteenth group, `roads`.
- The migration check (P5-03 invariant 5, C++ and Python) measures hops on the open graph: the geographic open
  borders, the borders in B (every 142's path and every 143), roads, and sea routes between their harbours' regions.
- The FA-05 header constant follows the served version (the serve runs as `__main__`, and `use_042` resets the
  model's flag).
- p511b stress seed 14: e284 `general_appointed` answers the deed war e273 after a later corruption in the same
  pass, so invariant 3 reports "outside its pass". The golden records it as a `PROBLEM` line. This is for the lead
  to rule on: a reading of the spec, or a defect.

### Results (linux-gcc-release)

- Default suite, 132 entries: 6 fail.
  - D-2: `-history-report`, `-relations` and `-browser` (the full-level fixture report hashes).
  - D-1: `-roads` (H32's harbour `[sites]` lines).
  - Validation's hashes: `worldgen-tests-other` and `worldgen-cli-tests-other`.
- Slow suite, 39 entries: 3 fail.
  - D-1 and D-2: `-slow-history-report` and `-slow-browser` (the full-level hashes of `hist-races-elf-orc-1024`
    and `hist-dense-1024`).
  - `-slow-engine`: the witness of P3-06 r13 20.27 item 7, a colony founded in the step of a cession on turbulent
    1024 seed 19, no longer occurs at 0.44.0. A new witness seed needs a sweep, which is validation's work.
- `linux-clang-debug` was not run on this tree. The sixth round configured a tree from the wrong checkout; the tree
  was deleted, and the round cap was reached.

## Round three

After the engineer's c65ac0c1 (D-1, D-2 and R5 fixed). Tests and references only. Every value comes from the Python
references, never from C++ output.

- `history_report_v3_test.cpp` (claim note on H12): the 0.44.0 report hashes come from
  `p6_02_serve.py p3_report_reference --version 0.44.0`. The fixture is written at 0.44.0, then the test's statements
  are applied. Summary `aeeaccc6...`, full `f6a40a05...`.
- `history_report_worlds_test.cpp` (slow, r17 24.11 item 8; the case is `seed-0-1024`): the milestones are restated
  from the reference's full report of the round-two 0.44.0 input. c1 holds `2116 e64 guild_founded` and
  `2116 e65 order_founded`. c2 keeps two declarations, e109 and e177.
- P5-11b invariant 3 (lead ruling): a `general_appointed` that cites a `divine_champion` is a champion taking command of
  the open war (P5-08). It is not an answer to the declaration, so it is skipped. The change is in
  `p5_11b_dark_deed_reference.py` and its C++ port `p5_11b_checks.hpp`. The golden writer's stderr `PROBLEM` exemption
  for stress seed 14 is removed, and it asserts again. The re-recorded `p5-11b-dark-deed.txt` is byte-identical.
- F-T9 (lead ruling, FA-02 13.1 item 8 "at its year" stands): `faiths_adopted_overlord` reads the vassal and
  `faith_of` rows in force at the 107's year (since <= Y < until). The change is in `fa_02_faiths_reference.py` and
  its port `fa_02_checks.hpp`. One line of `fa-02-faiths.txt` changed, in case `faiths-small-9-512`:
  `stat faiths_adopted_overlord 2` became `1`. The 107 shares its year with the closing of a bond or a faith row.
- P3-06 r13 20.27 item 7 witness: this round swept turbulent 1024 seeds 0 to 59 with the CLI, scanning for a
  `colony_founded` in the ceded region, in the cession's year, with a smaller id.
  - Eight seeds have such a colony: 3, 9, 18, 24, 38, 45, 51 and 58.
  - In five of them the cession falls in a quiet phase: 3, 18, 38, 51 and 58.
  - The new witness is seed 3: region_ceded e749 of region 2 in 4407, a quiet phase, colony e746 (s88), c2 to c3.
  - Both cases move to it: `conflict_engineer_test.cpp` and `history_balance_golden_test.cpp`.

### Results (one round)

- `linux-gcc-release` default: 130 of 132 pass. The slow suite: 39 of 39 pass.
- `linux-clang-debug` default: 130 of 132 pass.
- On both presets the only failures are `worldgen-tests-other` and `worldgen-cli-tests-other`. They wait for
  validation's world hashes: the P0 empty and pattern worlds, the `db_determinism` golden worlds and the two
  `stages_pipeline` whole-file hashes.
- `linux-clang-debug` entries above 500 s:

  | Entry | Time |
  | --- | --- |
  | `-orders-fa04a-property-a` | 725 s |
  | `-close-property-a` | 664 s |
  | `-guilds-fa03a-property-a` | 569 s |
  | `-artifacts-property-b` | 526 s |
  | `-faiths-golden` | 521 s |
  | `-vassalage-fa01a-property-b` | 509 s |
  | `-vassalage-golden` | 504 s |

## Round four

After the engineer's fix round (7ae65bd1, with the lead's amendment of L-R16 in 61eb4f68 and 626fa537). Tests and
references only. Every value comes from the Python references, never from C++ output.

### References

- The roads reference and model mirror the rule text of the impl notes' last section:
  - L-R10 and L-R11: the 142 and 143 templates.
  - L-R12: the value `opener` (seq 8, 0 to 10, always written) and `road_opener`. A builder is hewn when its race's
    `gate_defense_permille` is above 0.
  - L-R13: `summary_pins` in two parts, with `SUMMARY_ROADS_PINNED` 8 and `SUMMARY_FIRST_ROADS_PINNED` 4.
  - L-R14: `harbour_min_years` (0 to 100000, start 100), the last test of the harbour-town filter.
  - L-R15: the alliances pass's `trade_breaks` with the pair's watermark (`trade_breaks_044`, installed by the model).
  - Audit A2: R11 reads a missing `landing` row as 0 when the catalogue has the value.
- `lr_violations` (reference and C++ port) checks the fix round's rules in row form: the opener against the builder's
  race, harbour age, and the shape of a road ending cited by a `trade_broken`.
- `p4_markers_reference.site_offset` puts a kind-10 site at (0, +7) (L-R16 as amended). The first re-record missed
  this, and `-slow-markers` caught it on the three 1024 report cases that have harbours.
- The H32 fixture writes the opener. Its builder's race is read from the shipped data.

### Readings taken from the engineer's diff (7ae65bd1)

- L-R15, the watermark's moment: C++ sets it to `last_event_id()` when the pair passes both tests, and also in a quiet
  step, because `read_log` runs in Q4 as well. Every 148 written before the alliances pass is therefore visible in both
  step kinds. The reference reads 148s directly from the event list above the watermark, which is equivalent.
- L-R15, an inert trade: the reference's `inert` is always false (P5-04 reading A8), as in C++, so every trade is
  tested each pass.

### Tests added

- Unit (`history_roads_p602_unit_test.cpp`):
  - L-R13 pins, hand-checked: order, the 8 and 4 caps, 12 in all, a builder's later road, input order.
  - L-R12 opener, hand-checked for every motive and the hewn variant, in range; the catalogue row; the engine's
    `road_opener` and digest caps against the port.
- Property, on every P6-02 world through `p602_prop::check_world`:
  - L-R10: no `,,`, `,.` or ` ,` in any report line at either level.
  - L-R11: each 143 names both regions as they were called at the event. A leading "The" is written "the"
    mid-sentence.
  - `lr_violations`.
  - New witness tags for the opener and for both L-R15 paths.
- L-R14 (`-roads-property-b`): roads-sea seed 8 at 512, found by a sweep of seeds 0 to 39.
  - With the shipped 100, the first harbour waits for year 100 on the town founded in year 0.
  - With 99 it opens in year 99, with every earlier event the same.
  - A negative value is refused by the field test of 10.3, which now lists `harbour_min_years`.
- Slow (`-slow-roads`): both L-R15 paths and the openers 0 and 3 are witnessed on shipped 1024 seeds 0 to 19.
  - Openers 5 to 10 are rare: 16 of 341 roads on 22 worlds.
- `p3_01_history_data.hpp` follows the shipped `roads.toml` and the 142 and 143 templates.
- The content hash of `game/data` in `history_alliances_data_test.cpp` is now 4ed09562... (from `p3-01-data.txt`).

### Goldens and replay

- Re-recorded through `p6_02_serve.py` and the 0.44.0 references:
  - p3-01, p3-04 to p3-07, p4-01, p4-04 and p4-05;
  - p5-02 to p5-04, p5-06 to p5-08, p5-11, p5-11a, p5-11b and p5-12;
  - fa-01 to fa-05, fa-04a and p6-02;
  - H32 and its expected lines.
- The P6-02 world cases were recorded from C++ inputs of this head. The replay gave 0 differences on each.
- `check-world --replay`: 0 differences on all 30 worlds (seeds 10 to 29 at 1024, 0 to 9 at 512).
- No witness seed of an older test moved this round.

### Results (two rounds)

- Full round one: the `linux-gcc-release` default suite failed 5 of 132 entries and the slow suite 2 of 39. The
  `linux-clang-debug` default suite failed 5 of 132. The test-side causes:
  - the L-R11 check did not allow the mid-sentence "the";
  - the stale content hash in `-alliances`;
  - the markers reference's harbour offset in `-slow-markers`.
- After the fixes, each failed entry was rerun on both presets. All pass except `worldgen-tests-other` and
  `worldgen-cli-tests-other`. Those two wait for validation's world hashes:
  - P0 empty and pattern worlds, and `cli_golden`;
  - the `db_determinism` golden worlds and the two `stages_pipeline` whole-file hashes.
- `linux-clang-debug` entries above 500 s:

  | Entry | Time |
  | --- | --- |
  | `-orders-fa04a-property-a` | 725 s |
  | `-close-property-a` | 664 s |
  | `-guilds-fa03a-property-a` | 567 s |
  | `-artifacts-property-b` | 525 s |
  | `-faiths-golden` | 520 s |
  | `-vassalage-fa01a-property-b` | 508 s |
  | `-vassalage-golden` | 503 s |

- No generator defect was found.
