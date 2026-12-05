# FA-03 the six guilds: integration notes, part 1

Spec `docs/specs/fa-03-guilds.md` r1; the engineer's readings F-I1 to F-I16 (`fa-03-impl-notes.md`) and the test
writer's F-T1 to F-T27 (`fa-03-tests-notes.md`). Branch `fa/03-guilds`, generator 0.37.0, schema 18, report v18.
Part 1 makes the two sides agree. Calibration, the older golden files and references (part 2) and the viewer come
later.

## Result

- The adapter is on (`#define UNMAPPED_FA03_API 1` in `fa_03_api.hpp`). In `fa_03_api_impl.hpp`, `guild_block`
  calls `BrowserIndex::cult_block`, which serves a guild faction (F-I15; the test writer guessed a `guild_block`).
  `world_without_guilds` goes through FA-01's stage wiring with the new `Config::guilds` set to false: the subsystem
  is built, so its `guild_kind` rows are written, but it is not installed, so it never runs. I0 (15 item 12) now
  compares the two worlds table for table, and they are equal. New seams `browser_groups`, `group_word`, `search` and
  `factions`, with a new case in `history_guilds_report_test.cpp`: browser group 11 holds exactly kinds 132 to 135,
  and `search` finds each of H27's six guilds by name (type 7). The timeline dump D(Y) of `timeline_support.hpp`
  gains `chapter <g> <u> <since>` (13.2).
- Test data: `guilds/` is in `history_fixture::DIRECTORIES`. The in-memory root of `p3_01_history_data.hpp` gains
  `add_guild_files` (the six definitions and `history.guilds`, copies of `game/data`), `REPORT_TOML` as `game/data`'s
  file (with the templates of 132 to 135), `guild_forms` in `naming_fields()` and the directory-to-kind entry. The
  two hand-built file sets of `data_history_kinds_test.cpp` and `data_history_settings_test.cpp` call
  `add_guild_files`, and the geo-copy check also covers `guilds/`. `h27-v18` is in `hrtest::fixture_names()`, and the
  fixture loader reads `faction.subkind` and the `guild_kind` table.
- Stage wiring used by tests: `fa_01_api_impl.hpp`'s `stage()` and `ConflictConfig` in `p3_06_conflict_support.hpp`
  now install `GuildsSubsystem` as `stages/history.cpp` does. `ConflictConfig` also gains FA-02's missing
  `pantheon->set_vassals`. `p503api::figures_zero_of`, the zero of every older I0 configuration, also sets
  `history.guilds.enabled = 0`.
- `linux-gcc-release`: `worldgen-tests-guilds` 28.7 s, `-guilds-unit` 26.4 s, `-guilds-golden` 0.03 s,
  `-guilds-property-a` 33.3 s, `-guilds-property-b` 33.7 s, `-guilds-property-c` 42.5 s, `-guilds-property-d`
  79.0 s, `-partition` 1.5 s: all pass. `-slow-guilds` passes in 905.9 s on a loaded machine (load about 8 on 6
  cores), which is above its `SLOW` budget of 900 s (the CTest timeout is 3600 s), so consider splitting it.
- `fa_03_guilds_reference.py check-world --tuning shipped --replay` on shipped seeds 0 to 19 at 1024 (generated with
  `worldgen-cli`): **0 problems in all 20 worlds**. Guild events per world range from 68 to 154 (bound 400).
  Also 0 problems on guilds-small seeds 0 to 9 and shipped seeds 0 to 6 at 512 after the fixes below.
- `self-test` 118 checks, 0 failed. `golden -` gives the committed `fa-03-guilds.txt` byte for byte, so the reference
  changes below alter no vector.
- Determinism: seeds 0 and 7 at 512 give the same file bytes on `linux-gcc-release` and `linux-clang-debug`, with
  `--threads 1` and `--threads 4` (one hash per seed over four files). `linux-clang-debug` builds without warnings.
  The lint is clean (211 files, 0 findings).
- **Two C++ library changes** (L-G8, L-G9); every other disagreement was on the test side, or a reading where the
  implementation was kept.

## Disagreements

| # | Spec | What each side did | What I did | Ruling |
| --- | --- | --- | --- | --- |
| L-G1 | 12.1 | The empty world is 55 pages in the code; the spec estimates 49. The spec's base, 48 pages, is the P5-08 figure; P5-11 already measured 52 or 53, and FA-01 and FA-02 added no table. Schema 18 adds two root pages, the `guild_kind` table and its key autoindex: 41 tables, 9 indexes | code is right; the spec text should say 55 | none (fact) |
| L-G2 | 12.2 G6, 15 item 5 | Reference and C++ port: a closing event must name the settlement among its participants. Shipped worlds fail on a `sacked` (it names the settlement only in `event.settlement`), a `region_ceded` and a `civ_conquered` (they name a region or a realm). The C++ reader (F-I10) accepts the event's settlement, the ruin event, or an owner change booked in that year | spec's parenthesis "(a ruin, capture, cession or conquest)" read over its literal "names b": reference and port gain `closes(e, u)`, which accepts a participant, `event.settlement`, the ruin event or an owner change in e's year; used by G6 and invariant 5 | spec text (G6 wording) |
| L-G3 | 12.2 G3, P5-08 9 as amended | `p5_08_checks.hpp` (P5-08's invariants and stats, run by FA-03's property tests) treated every faction as a cult (`5: faction N founding event`, `cults_founded`, the `founded` path) | test aligned to the amended rule: the four faction loops, the `founded` path and `cults_founded` take kind 1 only; `history_pantheon_property_c_test.cpp` (zero pantheon) now asserts that no kind 1 faction exists, not that there are no factions | none (spec clear) |
| L-G4 | 12.2 order (test) | The G7 case moved a house's `settlement` to another town; P5-02's shared site check (a site stands at its settlement's cell), which runs before `guild_tables_problem`, was the first error | test moves the cell and region with it, so only G7 sees the change | none |
| L-G5 | 10.3 | Spec: 1 to 9 forms per key. C++ (F-I9): 0 to 9, an empty list meaning the definition's forms. The loader requires an optional field's default to satisfy its type, so "absent" cannot be told from `[]` without a schema feature | implementation kept; data test expects `thieves = []` to load | **needs lead ruling** (accept 0 to 9 in the spec, or add an "absent" notion to the loader) |
| L-G6 | 15 item 10 | Both checkers applied the 400-event budget to every world; guilds-small seed 4 at 512 has 457 (a fixture tuning with high rates) | budget checked only when the tuning equals the shipped one ("any default world"), in the reference and the port | none |
| L-G7 | 7 motive 2 | Both checkers required the founding realm to be live at the 134's year; guilds-small seed 8: e782 at 5565, founding realm c2 ended in 5565 by e787, after the guilds' step | checkers read "live" at the event: founded by an earlier event, not ended by an earlier one (`live_at_event`) | none (the code follows the spec) |
| L-G8 | 13.4, 9 item 1 | `draw_markers`' glyph cache (`slot_of`, 30 slots) had no slot for glyph 25: any marker render of a world with a guild house was fatal (`draw_markers: no glyph for base 25`), so the CLI's `--markers` and the viewer would fail on every 0.37.0 world | **C++ fixed**: slot 30 for `GLYPH_GUILD_HOUSE`, cache of 31. No world byte changes | none |
| L-G9 | 6 | The house move's fallback (`opened` 1: the most populous town of a live realm) can choose a town that already holds an open chapter of the guild: one that U refused (not visible, owner not live or not of the side) and 5.1 has not closed (a closing that waits). `open_relation` is then fatal (`relation 'chapter' is already open`); found by `conflict_engineer_test.cpp` on synthetic worlds `norefuge-5` and the cession witness | **C++ fixed**: when the chosen town already holds a chapter of g, the house moves into it with `opened` 0 and no row is opened (G12 holds). Changes bytes only of worlds that were fatal before | **needs lead ruling** (spec 6 text; the alternative is to skip such towns in the fallback) |
| L-G10 | 11.2, 5.3 (F-T13) | The sample `opened a further house in Ashby and Wenham` groups two growth lines of one realm in one year, which 5.3's "at most one growth per guild and realm per step" forbids | 5.3 is the rule; the sample is wrong. Grouping is still tested by H27's hand-made pair; no checker counts growths per step | spec text (sample) |
| L-G11 | 3.2, 18.2 item 11 | `seam_problems` stays "not testable": no test entry for `raise_founder`, `add_faction_seam`, or `open_site` and `end_site_seam` with kind 8. G2, G7, G8 and G12 on every generated world check the rows these seams write | unchanged | none |

Observation for calibration (not a disagreement): founders of record (fit 8) found 4 to 6 of the six guilds in every
one of the 20 shipped worlds at 1024. Generals, heroes and casters found 0 to 2, and exiles, forsworn heroes, butchers
and exiles of a dark deed found none.

## Failures left for part 2 (full `ctest`, `linux-gcc-release`, after the fixes)

Every one is the expected staleness of a stage that changes world bytes, schema, the catalogue and the report
version. None names a guild defect. Counts are of failing assertions in the run before the last fixes. Entries the
last fixes touched are rechecked in the final run below.

- **Schema 17 to 18, table lists, DDL count, pages and bytes of the empty world** (`schema version N, this build reads
  17`, `[tables]` lists, `DDL_STATEMENTS.size() == 40`, page count 52, file size): `-biomes`, `-resources`,
  `-regions`, `-chronology-property`, `-biomes-inspect`, `-artifacts-reader`; CLI `-passes-climate`, `-biomes`,
  `-regions`, `-chronology`, `-resources-generate`, `-history-settings` (`--version` line), `-engine`
  (`schema_version`).
- **Counts**: catalogue 131 to 135 kinds (`p3_04_engine_support.hpp:769`, which throws inside `-engine`'s property
  cases, and `history_engine_r19_test.cpp`, `history_conflict_data_test.cpp`, `history_balance_data_test.cpp`,
  `history_alliances_catalogue_test.cpp`); streams 142 to 150 (`-climate`, `-conflict`, `-balance`); data kinds 11 to
  12 (`-engineer-a`, `-other` `data_fixed_id_test.cpp`); history ids 13 to 14 and the "expected one of" list
  (`-engineer-a`, `-other`, `-engine`); `ALL_GROUPS` 0x7FF to 0xFFF (`-artifacts`); kind 132 now valid in
  `cli_history_test.cpp:106` (CLI `-engine`); `faction` has 14 columns (`-pantheon` `p3_04_engine_support.hpp:314`).
- **Version strings**: `0.36.0` and `# worldgen history v17` (`-artifacts`, `-engineer-b` with the `[guilds]` heading,
  `-history-report`, `-relations`, `-figures` H17, `-other`); CLI `-conflict`, `-history-settings`.
- **Older golden files and references at 0.36.0** (table hashes, stats, sentences, report hashes): `-engine-worlds`,
  `-peoples`, `-conflict`, `-conflict-worlds`, `-balance`, `-renaming`, `-monsters`, `-relations-golden`,
  `-alliances`, `-figures`, `-depths`, `-depths-golden`, `-pantheon`, `-artifacts-golden`, `-history-report`,
  `-timeline` (also the new `chapter` dump lines: `p4_timeline_reference.py` must print them), `-markers`, `-browser`
  (H27 is not in `p4_browser_reference.py`'s cases, `groups_dump` changes with group 11), `-other`
  (`data_history_golden_test.cpp` content hashes of the three data roots, `db_determinism_test.cpp` world hashes);
  CLI `-other` (`cli_golden_test.cpp`, the p0/p1/p3 world hashes) and `-conflict`.
- **World-dependent witnesses that moved**: `-alliances-property` (the coverage case no longer sees every kind of 63
  to 78 on its seeds), `-depths` (`depths-forced`'s seal witnesses), `-figures-p504a-b` (`19: tower si118 ending 4 by
  e3604 (colony_founded), not 21.4's event` on seed 0; P5-04a 21.4's text is already listed as still to be corrected,
  and the reference check should accept an owner event of the tower's settlement).
- `world-hashes.sh`: every history case changes; FA-03 18.3 asks for a new case.

The following entries passed in the last full run and are not stale: `-engineer-c` (after L-G9), the I0 comparisons
of `-alliances-property` and `-relations-golden` (after `figures_zero_of`), and the data-loading cases of `-relations`,
`-alliances`, `-monsters`, `-peoples`, `-renaming`, `-engineer-a` and `-other` (after the in-memory guild and report
data). Their remaining failures are the golden, count and version items above.

## Not done

- 18.3's fourteen golden world cases stay `PENDING` (F-T1: draw-level replay only, no whole-chain replay).
- 13.2's static dump has no guild lines (the spec names D(Y) only).
- The viewer (K0, M22, B20), calibration, older goldens and references, the spec revision.

## Part 2: older tests and goldens at 0.37.0 (2026-12-05)

Generator 0.37.0, schema 18, report v18, 150 streams, 135 kinds, calibrated data of ad64ebb. Scripts and logs:
`~/.cache/the-unmapped/out/fa-03-int2/` (`gen.sh`, `inputs.sh`, `cmp.sh`, `gold1.sh`, `gold3.sh`, `guildworlds.sh`,
`round.sh`, `final.sh`, `logs/`).

### The decision this part rests on (needs lead ruling, P2-R1)

The references of the stages before FA-03 replay whole worlds, and none of them can replay a guild (F-T1: no
whole-chain replay of the guilds; the brief rules one out). With guilds on, every shipped or fixture world moves (event,
faction, figure and site ids shift), so no older golden could be re-recorded from its reference. I therefore ran **the
older stages' tests and goldens on content with `history.guilds.enabled = 0`**, as part 1 already did for the I0
configurations:

- C++: `worldgen/tests/guilds_off.hpp` (`fa03_off::guilds_off`, the record's `enabled` set to 0 in memory); used by
  `chrono_test::shipped()` (so by `conflict_test`, FA-01, FA-02 and every older support header),
  `timeline_support.hpp`, `history_report_worlds_test.cpp` and `inspect_layer_catalogue_worlds_test.cpp`.
  `chrono_test::shipped_guilds()` is the data as it is; `fa03api::shipped()` uses it, so FA-03's own tests (property,
  golden, report, reader, slow) run on real guild worlds.
- CLI tests (`cli_history_test`, `-conflict`, `-report`, `cli_markers_test`, `cli_territory_test`) generate with
  `guilds_off_data(sb)`, a sandbox copy of game/data with `enabled = 0` (`cli_test_support.hpp`).
- Python: `fa_03_serve.guilds_off_root` (the content hash of such a world), the report inputs generated on such a copy.

Consequences: the older tests no longer see guilds in their worlds (coverage of the interplay rests on FA-03's tests and
on the cross-compiler world hashes, which use the real data); the witnesses that moved in part 1 (`-alliances-property`,
`-depths`, `-figures-p504a-b`) are back on 0.36.0-equal worlds and pass unchanged, so no new witness seed was needed.
The alternative is a Python guild chain piece (F-T1's estimate: the size of FA-02's reference), after which the older
tests could return to the real data.

### What each reference learned

- `p3_data_reference.py`: data version 0.37.0 (default): kind `guild` (10.2's fields), `naming.guild_forms` (a record of
  the six keys, absent = `[]`, L-G5 read as 0 to 9), `history.guilds`; `content_hash_037`; an earlier version reads a
  0.37.0 root through `strip_037` (no guilds directory, `history/guilds.toml`, `guild_forms` or report rows 132 to 135),
  which reproduces every 0.36.0 content hash.
- New `fa_03_serve.py MODULE ARGS...` (as `fa_02_serve.py` one version on): the 0.36.0 chain plus the catalogue with
  132 to 135 (11.1, templates of 11.2 checked equal to game/data by `self-test`), `faction.subkind` 0 and the
  `guild_kind` rows on every `history_stage` result (conflict, peoples, engine), `pe.FACTION_COLUMNS` 14.
- `p3_report_reference.py` v18 (default 0.37.0): header, `[guilds]` after `[faiths]` (`fa_03_guilds_reference`'s
  block), the realm `guilds:` line, the house head in `[sites]`, role 9 `founder` with a summary pick, the 12 stats,
  133 never a candidate and grouped as P5-04a 12.4's kinds, 132 and 134 own milestones, `guild_kind` written by
  `build-inputs` and the fixture writer, H27 among the fixtures. Reading **R-1** (spec silent): the `[figures]` count
  line gains `, founders N` after the smiths, as every role before (the C++ does the same).
- `p5_08_pantheon_reference.py`, `fa_02_faiths_reference.py`: factions of kind 1 only in the cult model, blocks and
  stats (3.2); the faction reader check skips kind 2 rows (G1 to G12 check them).
- `p4_timeline_reference.py` (`chapter` lines, schema 18), `p4_markers_reference.py` (0.37.0: site kind 8, glyph 25 read
  from the engine as K8 was, reading K10; reading **K11**: mines and sanctums keep their place, shrines and temples move
  above the settlements, then houses, artifacts, towers on top, the engine's reading of 9 item 1), `p4_browser_reference.py`
  (group 11 `factions`, `ALL_GROUPS` 0xFFF, the `guilds:` line as tagged segments).
- `fa_03_guilds_reference.py`: `check-world --tuning shipped` reads game/data's calibrated values and windows (`--tuning
  spec` is 10.4's transcription, the golden's `shipped`); invariant 2 exempts a capital created in the last step (the
  lead's ruling), also in the C++ port `fa_03_checks.hpp`.
- `fa_02_faiths_reference.py` (spec 9 item 4): the replay reads `param.divine_activity` from the world's meta; the usage
  line says a shipped world needs `--tuning shipped`.

### Re-recorded and what did not move

Moved (from their references): `p3-01-data`, `p3-04-engine`, `p3-05-peoples`, `p3-06-conflict`, `p3-07-report`,
`p4-01-timeline`, `p4-04-markers`, `p4-05-browser`, `p5-08-pantheon`. Re-run and unchanged: `p3-03-chronology`,
`p5-12-renaming`, `p5-02-monsters`, `p5-03-relations`, `p5-04-alliances`, `p5-06-figures`, `p5-07-depths`, `p5-11*`,
`fa-01*`, `fa-02-faiths` (their lines hash no catalogue or faction table), and `fa-03-guilds` (formula vectors).
The 13 report inputs replayed at 0.37.0 equal the C++ worlds (generated on the guild-off copy) table for table, and the
C++ report equals the reference's at both levels on all 13 and on H27. From C++ after the cross-compiler compare:
`p0-worlds.txt`, `p1-worlds.txt`, `p3-worlds.txt`; from C++ (precedent of FA-02 part 2): the no-data world hashes of
`db_determinism_test.cpp` and `stages_pipeline_test.cpp`. `h12-v3`'s claim-note hashes in `history_report_v3_test.cpp`
come from the reference.

### Other changes

- Test data: `worldgen/tests/data/geo` and `geo-small` take the calibrated guild files of game/data (they mirror it);
  the in-memory listings of `p3_01_history_data.hpp` likewise, and the dwarven and elven cultures gain `guild_forms`.
- Mechanical: schema 18 (DDL lists, `guild_kind` and its index, 55 pages, 225,280 bytes), 135 kinds (the test kind is
  136), 150 streams, 12 data kinds, 14 history ids, `ALL_GROUPS` 0xFFF, `0.37.0`, `v18`, `[guilds]` in the heading
  lists, the twelve stats closing `[stats]`, site kind 9 and figure role 10 as the invalid codes of older reader
  tests, the calibrated coven window in `history_guilds_data_test.cpp`; CLI help text `v18` (`tools/worldgen-cli/cli.cpp`,
  text only).
- `-slow-guilds` split: the civs4 and race-set case moved to suite `guilds-b-slow`, entries `-slow-guilds` and
  `-slow-guilds-b`.
- `fa_03_guilds_reference.py check-world --tuning shipped --replay` on game/data seeds 0 to 19 at 1024: 0 problems in
  all 20 (with the interim values it reported windows and found draws as failures; the calibrated values clear them).

### Left

- 18.3's fourteen golden world cases stay pending (no whole-chain replay).
- 18.3's `p5_06_figures_reference.py` items (role 9, kind 134 in the deed list) and the browser's guild `block` and
  `search` are not in any reference: no guild-off world exercises them (H27 is not in the browser's cases).
- Glyph 25's pixels are referenced only by reading K10 (the spec gives no cells or colour).
- `world-hashes.sh` has no `fa-guilds-renegade-1024` case yet (19: validation chooses the seed).

### Results

| Check | Result |
| --- | --- |
| `ctest --preset linux-gcc-release` | 106 of 106 (four rounds) |
| `ctest -L slow` (`linux-gcc-release`) | 28 of 28; `-slow-guilds` 520 s, `-slow-guilds-b` 395 s under load |
| `ctest --preset linux-clang-debug` | 106 of 106; slowest `-artifacts-property-b` 523 s, none above 600 s, so no split |
| `world-hashes.sh local linux-gcc-release linux-clang-debug` | all 17 cases identical; `expect` passes after recording |
| lint | 211 C++ files, 14 CMake files, 0 findings; self-test passes |

## Part 3: the whole-world replay, older tests back on guild worlds (2026-12-05)

Branch `fa/03-replay`, generator 0.37.0 with the recalibrated guild data of 286056e3. Scripts and logs:
`~/.cache/the-unmapped/out/fa-03-replay/` (`rep.sh`, `gen.sh`, `inputs.sh`, `cmp.sh`, `gold1.sh`, `gold3.sh`,
`mkdata.py`, `round.sh`, `logs/`). This part replaces P2-R1 (older stages on guild-off data), as the project owner
asked.

### What the replay covers

`fa_03_guilds_reference.Guilds` is the guild subsystem in the Python chain (3 to 8 of the spec r2: closings, driving
out, house moves, the capital rule, growth, spread and word, founding with the founder candidates and places, the
founder of record, names, the end sweep in E - 1), installed by `p3_conflict_reference.World` after the pantheon on
every 0.37.0 history run (`fa_03_serve.attach_guilds` reads the run's data root; a fixture tuning through
`GUILD_OVERRIDE`). It takes faction ids from the pantheon's list, site ids from the monsters' and figure ids from the
figures' (`raise_founder`, role 9, in `p5_06_figures_reference.py`, with kind 134 in P5-06 6.4 rule 3), so every later
id moves as the engine's. It was written from the spec and these notes; the C++ was not read. Readings F-T28 to
F-T39 are in `fa-03-tests-notes.md` (four of them are not exercised by any world below).

`check-world --replay` now replays the whole world and compares every history table with the file (the draw-level
checks of F-T1 still run). **0 differences** on: shipped seeds 0 to 9 at 512, shipped seeds 0 to 19 at 1024,
guilds-small seeds 0 to 9 at 512, guilds-forced 0, zero 0 and renegade 0 at 512. The 13 report inputs
(`build-inputs` at 0.37.0 on CLI worlds of game/data, four civs4 worlds among them) equal the C++ worlds table for
table, and the C++ report equals the reference's at both levels on all 13. Time of one replay: 6 to 40 s at 512, 25 s
(quiet machine) to 200 s (loaded) at 1024.

No disagreement between the replay and the engine needing a ruling was found.

### Re-recorded (from the references, on guild worlds)

`p3-01-data` (game/data's content hash after the recalibration), `p3-06-conflict`, `p3-07-report`, `p4-01-timeline`,
`p4-04-markers`, `p4-05-browser`, `p5-02-monsters`, `p5-03-relations`, `p5-04-alliances`, `p5-06-figures`,
`p5-07-depths`, `p5-08-pantheon`, `p5-11-artifacts`, `p5-11a-followups`, `p5-11b-dark-deed`, `p5-12-renaming`,
`fa-01-vassalage`, `fa-02-faiths`, and `fa-03-guilds` with **the fourteen world cases of 18.3** (tables of the guild
rows, `table history` over every history table, the stats; the C++ property parts a, b, d and the slow suite compare
the stats with their worlds through `fa03_prop::golden_case`) and the fixture files of 10.4 over the calibrated
values. Unchanged on re-run: `p3-03-chronology`, `p3-04-engine`, `p3-05-peoples` (no pantheon, so no guilds),
`fa-01a-vassalage` (formula vectors). From C++ after `world-hashes.sh local linux-gcc-release linux-clang-debug`
compared all 17 cases equal: `p0-worlds.txt`, `p1-worlds.txt`, `p3-worlds.txt` (`expect` passes).

### Removed

`worldgen/tests/guilds_off.hpp`, `guilds_off_data` of the CLI tests, `fa_03_serve.guilds_off_root` and
`content_hash_off`: every older test and golden runs on game/data or its fixture roots as they are. The one guild-off
left is `p503api::figures_zero_of` (the I0 configurations "without" a subsystem install no guilds, and a guild
founding without the figures is fatal).

### Reference and test fixes

- References: `realm_guilds_line` of an ended realm reads r2's rule (rows in force in its last year, owner by census;
  the reference had r1's reading, which differed on two report inputs); `fa_02_faiths_reference.following_word_at`
  and its port return 0 for a guild (13.2); `p5_03_relations_reference.zero_data` gives the two P5-04a expulsion gates
  their shipped values, as the C++ `zero` (edits over shipped) has them (reached once the ids moved; no golden line
  depends on them); the browser reference searches guilds after the artifacts (13.3, F-I15); `defs_for` reads the
  founder lists and windows from the root (calibration added founders), also in the port (`fa03api::founders_of`).
- Witnesses that moved: P3-07 24.11 item 8 (seed-0-1024's milestones: c1's sack e813 and peace e120); P3-06 20.27
  items 7 and 8 and the engineer's same-step colony cession (1024 turbulent seed 6 to seed 19, e146); P5-02's
  `beasts_bold` count on geo-seed-0-512 (2, from p3-06-conflict.txt); the conflict order test's Q4 aim checks search
  the worn and bled contents too; P5-08's pantheon-report fixture no longer promises `flare` (covered by
  pantheon-flare); the pantheon and vassalage reader bases pick a cult and a realm that is never a vassal; P5-11's
  I2 accepts a hero exiled by a dark deed. **Dropped**: `standing_changed` from P5-03's relations-small coverage set
  (no golden seed holds one; covered by monsters-small-fear-6 and -7 and the world cases). P5-04's AL4 (seeds 0 to 9
  at 512) now requires the origin alliance in at least one world and reports at most one refusal (seed 3 since the
  guilds; 6.4 may refuse one, as the test's comment said). `spoils_withheld` and `alliance_spurned` are required
  again in alliances-small (they happen once more).
- Other: the in-memory guild listings of `p3_01_history_data.hpp`, `data/geo` and `data/geo-small` take the
  recalibrated files; the listing hash of `history_alliances_data_test.cpp` is p3-01's new game/data value; the guild
  window data test uses the calibrated coven window; the markers property test allows the guild house's fill.
- Splits: `-slow-relations` (1,005 s under load) gains `-slow-relations-b` (suite `relations-b-slow`: the I0 case);
  `-slow-vassalage` (1,313 s) gains `-slow-vassalage-b` (suite `vassalage-b-slow`: turbulent and civs4) and
  `-slow-vassalage-c` (FA-01a's suite `vassalage-fa01a-slow`). The golden case shipped-42-1024 joins `guilds-slow`.

### Left

- The browser's guild `block` has no reference dump (the browser golden dumps civilization blocks only; a guild dump
  needs a new dump name on both sides). Glyph 25's pixels stay referenced only by K10.
- Readings F-T30, F-T32, F-T35 and F-T36 are not exercised by any world of this part.
- The eighteenth `world-hashes.sh` case (`fa-guilds-renegade-1024`) is the sibling branch's.

### Results

| Check | Result |
| --- | --- |
| `ctest --preset linux-gcc-release` | 106 of 106 (three rounds) |
| `ctest -L slow` (`linux-gcc-release`, four jobs) | 30 of 30; slowest `-slow-relations` 852 s, `-slow-pantheon` 798 s; after the last split `-slow-vassalage` 516 s, `-c` 519 s, `-b` 267 s |
| `ctest --preset linux-clang-debug` | 106 of 106, no build warning; slowest `-artifacts-property-b` 527 s |
| `world-hashes.sh local linux-gcc-release linux-clang-debug` | all 17 cases identical; `expect` passes after recording |
| lint | 211 C++ files, 14 CMake files, 0 findings; self-test passes |
| `fa_03_guilds_reference.py self-test` | 118 checks, 0 failed |
