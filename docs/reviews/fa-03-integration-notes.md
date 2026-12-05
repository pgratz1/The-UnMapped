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
