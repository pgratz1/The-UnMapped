# P5-11a integration, part 1: reference against engine, C++ tests on the real API

Integration agent (Opus), 2026-11-29, branch `p5/11a-int` (engine 0.32.0 with the calibrated data, lead ruling L-11
and the test writer's work). Spec `docs/specs/p5-11a-artifact-followups.md` r1 with the lead's rulings L-1 to L-15
(`docs/design/proposals.md`). Part 2 (a separate agent) re-records the goldens; its list is at the end.

## Result

- **No engine change.** No file under `worldgen/src`, `worldgen/include`, `tools/worldgen-cli` or `game/data` changed,
  so no world byte changed.
- **Sweep** (`linux-gcc-release`, `game/data`, 52 worlds in `~/.cache/the-unmapped/out/p511a-int/worlds`): default
  1024 seeds 0 to 39 (`d*`, which hold every witness seed of the impl notes), and at 512 seeds 0 to 3 of
  `--event-intensity turbulent` (`t*`), `--monster-pressure high` (`h*`) and `--divine-activity meddling` (`m*`).
  Per world one process (`chk.py` in that directory): the reference replays the history and compares every chronology
  and history table, then the P3 to P5-08 invariants (`check_invariants`, `hard_bounds`),
  `p5_11a_followups_reference.run_problems` on the replay (P5-11's and P5-11a's 13 items 1 to 8, the place of 5.3)
  and `violations` (P5-11's and P5-11a's) on the stored rows; then `worldgen-cli report --history` at both levels
  against `p3_report_reference.py --version 0.32.0 compare`.
  - Round 1: **52 of 52 equal table for table**; the reference's own invariants failed in 2 worlds and raised on kind
    119 in 15; one report line differed (d34 full).
  - Round 2 (all 52) and round 3 (the 15 worlds with an event 119): **52 of 52 equal table for table, pass every
    invariant, and equal at both report levels.**
- `p5_11a_followups_reference.py units` 68 checks and `fixtures` 65 checks, 0 failures (no `FALLBACK_032_USED`).
- H22 re-written with `p5_11a_h22_fixture.py` (the calibrated data and L-11 change the replay): every feature but
  those the fixture notes as absent; the engine's v13 report of it equals the expected lines at both levels.
- C++: `UNMAPPED_P511A_API` is on, `h22-v13` is in `hrtest::fixture_names()`. Everything builds with no warning;
  `worldgen-tests -sf="*history_artifacts_p511a_*"`: 26 cases, 74,385 assertions, **0 failed** (the golden case of
  `p5-11a-followups.txt` skips while the file is absent).
- Both lint commands clean. Rounds used: 3 of 6.

## What was mirrored (L-11, "the Butcher gives no quarter")

Written from the ruling's text: `butcher_toll` in `p5_11a_followups_reference.py`, called from
`p3_conflict_reference.py`'s `battle` after `battle_tolls`. When `corrupt_battle_permille` > 0 and the winning side's
general has a `bearer_corrupted` (`Artifacts.corrupted_event`, new in `p5_11_artifacts_reference.py`), the loser's
dead rise by `dead × pm div 1000`, never above the defeated force, and the battle cites that event. Data: the field in
`p3_data_reference.ARTIFACTS_FIELDS_032` (last, 0 to 1000) and in the listing `data/artifacts/spec-p511a/additions.toml`
(250, code default 0). Stats: `corruptions_cited` also counts citations by the four battle kinds, and
`battles_by_butchers` (battles citing a 118) is appended last, in the reference and in `p5_11a_checks.hpp` /
`p5_11a_api.hpp` (`stats_keys` now 11). The C++ data case expects 32 `history.artifacts` fields, the last
`corrupt_battle_permille`, and refuses 1001 and absence.

**P11a-R1** (readings of the engineer accepted; the ruling's text allows each): the dead "computed without it" are the
loser's dead after the toll spread; a general counts by his `bearer_corrupted` whether or not he still bears the
artifact ("carries a `bearer_corrupted` event"); only the winning principal's general counts (allies field none); the
rise never lowers the dead (`min(extra, max(0, force − dead))`). The engine and the reference agree on every world;
battles by butchers in d13 (5), d28 (5), d34 (2).

## Disagreements and their resolution

| # | Where | Who was wrong | Resolution |
| --- | --- | --- | --- |
| 1 | units, 6.3 caster line (`In answer to a tower raised`) | reference (B-R1) | **P11a-R2**: the engineer's R11a-1 taken. The shipped map had no words for `tower_founded` or `book_written`, and 6.3 says its wording is no change to them, so a staff line has no prefix. B-R1 withdrawn, the unit expectation and the listing's template changed. The spec text should drop the two entries |
| 2 | 15 worlds, `KeyError: 119` in `check_invariants` | reference | `KEY_OF` of `p3_conflict_reference` and the P5-05 `keys` map of `p3_peoples_reference` read `KINDS_032` |
| 3 | d19, P3-06 invariant 3 on two C3 sacks | reference | `K` lacked `artifact_corrupted`, so the C3 cause was not excused. 117 and 119 are added to `KIND_ID` |
| 4 | d13, invariant 11 "battle caused by its declaration" | reference | a `battle_led` may also cite its winner's `bearer_corrupted` (L-11) |
| 5 | d34 full, `[figures]` deed order | reference (B-R5) | **P11a-R3**: 8.6 gives no order. The engine's order is kept: the `corrupted by` deeds in event order, then the `cast out` deeds in event order |
| 6 | C++ property-a, artifacts-small-a seeds 0, 1, 3, 5: `5: sacked e<s> does not cite e<c>` | tests (both row checks) | **P11a-R4**: each was a falling refuge's sack (P3-06 20.1, cited by a `refugees_settled`), which has no sack chance for C3's term to sway. Engine and replay agree that it cites nothing. The Python and C++ row checks skip those sacks |
| 7 | C++ H22 report test, 12 lines | stale fixture | H22 was re-written (the deed order of P11a-R3, the calibrated data) |
| 8 | C++ report test, `stoll` thrown | test | `report_problems` read a chronicle line whose word after the year is not an event id; such a line is now skipped |

Of the test writer's 13 ambiguities against R11a-1 to R11a-14:

- B-R1 is withdrawn (P11a-R2) and B-R5 is settled as P11a-R3.
- B-R2 and B-R3 (the place of a cast-out artifact) agree with R11a-2. As built, `height_cell` takes every settlement's cell and every open site's cell; the fallback names the smallest-id standing settlement or open site. No world used the seed-cell fallback.
- B-R7 (the summary rank 0 sub-order by the count of events 117 to 119) and B-R8 (grouped lines) agree with R11a-10 and R11a-11. The summary order, the grouped lines and the epithet-at-or-after rule are equal at both levels on all 52 worlds and on H22.
- B-R9 holds, with R4 added. B-R10 is unchanged.
- B-R11 is kept: the stats golden is its own file, `p5-11a-followups.txt`.
- B-R12 agrees with R11a-3.

## Witnesses (1024 default unless named)

| Feature | Witness |
| --- | --- |
| cast out by a ruler, general or hero | d29 (2 rulers), d2 (general), d16 (ruler and hero); 24 events 119 in 15 worlds |
| cast out after a corruption | 12 of the 24 |
| a sack citing a ruler's corruption (C3) | 4 sacks (d19 e1548, e1561) |
| a battle by a butcher (L-11) | d13, d28, d34 |
| a corruption by faith | **t1** (turbulent 512 seed 1): ar10 corrupts c5 at e1173 (4778) and e1427 (5580) |
| spoils or betrayal citing a corruption (C4 to C6) | none in the 52 worlds (shown in the fixtures) |

## Faith exposure (task 5; no rule change)

A ruler exposed through the faith is never tested for casting out (5.1). Two things limit this, both in
`artifacts_corrupt.cpp` `faith_periods`:

- There is one draw per period of `corrupt_years` (55) per (relic, realm), from the later of the enshrining and the faith's adoption, at p = `corrupt_permille` × camp ÷ 1000 (80, or 48 for an evil people).
- No draw is made while a corruption is in force on the reign. The corruption lasts until the reign ends or the relic leaves.

So one realm gets at most one corruption per period and per reign. In a 6000-year world that is at most ⌊6000/55⌋ =
109 per realm (218 at `MAX_HISTORY_SPAN` 12,000). Every realm that holds the faith while the relic lies in its temple
adds its own count. In practice, with reigns shorter than the period, the expected count is about 109 × p ≈ 5 to 9
per realm. The forced fixture's 88 comes from its raised chances. Only **t1** of the 52 worlds shows a faith
corruption (2). CO2's "length ≥ 5" can be met by faith chains alone, so the critic may want them counted apart.

## For part 2 (not done here)

1. Goldens, from the references only (0.32.0):
   - `p5_11a_followups_reference.py golden --inputs DIR` writes `worldgen/tests/golden/p5-11a-followups.txt`. DIR holds `artifacts-a-<seed>-512.db` for seeds 0 to 9 with artifacts-small-a, and `geo-seed-42-1024.db`. Each case now has 11 stat lines, with `battles_by_butchers`.
   - `p5_11a_followups_reference.py golden-p511 --inputs DIR` writes `p5-11-artifacts.txt`, with `artifacts-<seed>-512.db` worlds made with artifacts-small.
   - `p3_report_reference.py --version 0.32.0 build-inputs` then `golden` writes `p3-07-report.txt`, with H22 added.
   - `p4_browser_reference.py --version 0.32.0` golden.
   - `p3-01-data.txt`: the content hashes changed with `artifacts.toml`, `figures.toml` and `report.toml`.
   - Every other history golden through its reference at 0.32.0. First add 0.32.0 to the `VERSION` constants of `p4_markers_reference.py`, `p5_02` to `p5_08` and the version list of `p3_chronology_reference`.
2. Stale constants in older tests (tests notes item 5):
   - the report header v12 to v13;
   - H21's v12 expectations;
   - the `artifact_made` template text in `history_artifacts_data_test.cpp`;
   - kinds 118 to 119 and streams 129 to 130;
   - the `[stats]` tail, which now has 11 P5-11a keys;
   - the 32 `history.artifacts` fields and the `figures` epithets with six new texts in the older data tests;
   - the copies of `game/data` embedded in `worldgen/tests/p3_01_history_data.hpp`, to be replaced by script.
3. The full fast and slow suites; the world-hash files (validation).
4. Spec as-built text: 6.3 should drop the `tower_founded` and `book_written` words (P11a-R2), 8.6 should state the deed order (P11a-R3), 13 item 5 should exempt a refuge's sack (P11a-R4), and L-11 should be written in (P11a-R1).


## Part 2: the mechanical pass at generator 0.32.0 (test writer, Sonnet, 2026-11-29, `p5/11a-int`)

No file under `worldgen/src`, `worldgen/include`, `tools/worldgen-cli/src` or `game/data` changed; no engine change. Nothing stopped on:
every golden was re-recorded by its reference and every C++ test that read one passes. Output under `~/.cache/the-unmapped/out/p511a-int2/`.

### Inputs

`report-src`: the 13 engine worlds (the `world-hashes.sh` command lines; `civs4-seed-{0,3,7,12}` = `--seed S --civs-per-race 4`,
`sample-42-1024`, `seed-0-1024`) generated with the 0.32.0 build; `report-inputs` from `p3_report_reference.py --version 0.32.0
build-inputs` (four processes). `golden-in`: the `p511-int2` geography links, plus `artifacts-a-<seed>-512.db` (links to
`artifacts-<seed>-512.db`; the history of both is replayed by the reference, only the geography is read). `--inputs` of the older
goldens: `p5-02-tests/inputs` as before.

### Goldens re-recorded (reference commands only)

`p3_data_reference.py golden`, `p3_engine_reference.py golden`, `p3_peoples_reference.py golden`, `p3_conflict_reference.py golden`,
`p5_12_renaming_reference.py golden`, `p5_02_monsters_reference.py golden`, `p5_03_relations_reference.py golden` (each `--version
0.32.0 --inputs <p5-02-tests inputs>`); `p3_report_reference.py --version 0.32.0 golden`, `p4_timeline_reference.py golden`,
`p5_04_alliances_reference.py golden`, `p5_06_figures_reference.py golden` (`--inputs report-inputs`); `p4_markers_reference.py` and
`p4_browser_reference.py` (`--version 0.32.0 golden --inputs report-inputs`); `p5_11a_followups_reference.py golden` (new file
`p5-11a-followups.txt`) and `golden-p511` (re-records `p5-11-artifacts.txt`), `p5_08_pantheon_reference.py golden`,
`p5_07_depths_reference.py golden` (`--inputs golden-in`). `p3-03-chronology.txt` came out unchanged. `p0`, `p1`, `p3-worlds.txt` and the
P1 stage goldens are untouched. `p3-01-data.txt` was recorded twice: the first time `worldgen/tests/data/geo` and `geo-small` still held
the old `history/artifacts.toml` (the calibration did not mirror it), so the golden said geo differed from `game/data`; after copying
`game/data/history/artifacts.toml` into both test roots the golden holds `game/data` = `geo` = `f2d96b53...`, `geo-small` `adad8d69...`.

Reference edits (version strings and one stale call, all mechanical; no rule changed): `VERSION` 0.32.0 in `p5_07_depths_reference.py` and
`p5_08_pantheon_reference.py`; `0.32.0` in the version lists of `p4_markers_reference.py` (treated like 0.31.0: no marker change) and
`p3_chronology_reference.py`; default `use_version("0.32.0")` in `p3_report_reference.py`; kind 119 in the `COMPILED` assertion of
`p3_peoples_reference.py`; `p4_browser_reference.py`: the realm `artifacts:` line calls `p511a().realm_line` at V13 as
`p3_report_reference.py` already does (it still called P5-11's, so the `cast out` part was missing), and `ARTIFACT_RE` ends an
artifact name before a collapsed repeat ` x<n> e<first> to e<last>` (8.5; before the fix the name swallowed `x2 e288 to` and the `e288` link
was lost). With both, the reference's browser dumps of H21 equal the C++ ones at both block levels.

### H21

`h21-v12.toml` and `.expected.txt` were regenerated with `p5_11_h21_fixture.py` under the 0.32.0 rules (a wrapper in
`p511a-int2/h21gen.py`: `p511.VERSION = "0.32.0"` as `golden-p511` does, and the expected lines for the artifacts block, the realm line
and the deeds taken from `p5_11a_followups_reference`'s v13 forms): same candidate (artifacts-h21 seed 17, 2,758 events); the old file
failed to load (`artifact_made gift -1`). One `sentence` line was dropped from the expected file because the kind-114 same-day group line of
v13 (8.3) no longer holds that single event's sentence (`... recovered Aemoll, a spear, from the hoard of ...`); the file keeps its name
`h21-v12`. The v13 text of H21 from `worldgen-cli report` equals `p3_report_reference.py --version 0.32.0 report` byte for byte at both levels.

### Stale constants (C++ tests)

Version strings 0.31.0 to 0.32.0 and `# worldgen history v12` to `v13` in 26 files (including `p0_04_reference.hpp`, `db_writer_reader_test`,
`inspect_report_test`, `p5_06_figures_api.hpp`, `p5_08_api.hpp`); 130 streams (`names.size()` in five files; the tail offsets of
`stages_regions_names_test` by one; `history_conflict_data_test` 33 to 34 and 32 to 33); event kinds 119 (`119U` in 14 places, `KINDS_SPEC` of
`p5_04a_api.hpp`; the browser group table gains `artifact_cast_out`); the engine tests' test kind is 120 (`history_engine_state_test`
three places, `history_engine_catalogue_test` "missing kind", `cli_history_test` "not an event kind"); the `[stats]` tail 11 more keys
(`history_report_v3_test` and `v4_test` offsets; the last key is `battles_by_butchers`); the embedded data copies of
`p3_01_history_data.hpp` (`ARTIFACTS_TOML`, `FIGURES_TOML`, `REPORT_TOML`, replaced by script from `game/data`); the shipped data root hash
`f2d96b53...` (`history_alliances_data_test`); the v3 claim-note report hashes `b6c70648...` (summary) and `e4acb5e3...` (full), from the
reference's report of `h12-v3` plus the test's SQL; the ten new `cast_*`/`corrupt_*` fields in `history_artifacts_data_test`'s own
`history.artifacts` file and its `artifact_made` template check (the `{gift?...}` form); `history_monsters_golden_test` (the 0.32.0 monsters
golden has no `zhakul` in `kinds_seen`; the test followed the golden); `p4_05_engineer_test` and `browser_report_test` accept a figure's
name without its epithet before its `epithet_event` (`figure_name_at_event`).

### Left for validation (untouched; the only failures)

`worldgen-tests-other` (`db_determinism_test` 5 checks: `golden: empty-world hashes ...`; `stages_pipeline_test` lines 496 and 509) and
`worldgen-cli-tests-other` (`cli_golden_test` 16, `cli_p1_generate_test` 17: the empty-world and test-pattern hashes against `p0-worlds.txt`
and constants). The sixteen `world-hashes.sh expect` cases are for validation as well.

### Results

| Suite | Result |
| --- | --- |
| `linux-gcc-release` fast | 68 of 70 (the two `-other` entries above); then after the split 3 more entries rerun, pass |
| `linux-clang-release` fast | 68 of 70 (same two); built before the split of `-p511a-property-b`; the split files were built on gcc-release and gcc-debug only |
| `linux-gcc-debug` fast | 68 of 70 (same two) |
| `linux-gcc-release` slow (`-L slow -j 4`) | 24 of 24 pass; longest `-slow-relations` 999 s, `-slow-pantheon` 825 s, `-slow-alliances` 766 s, `-slow-depths` 722 s, `-slow-figures` 710 s, `-slow-artifacts` 698 s |
| lint | `--self-test` and the scan clean (200 C++ files, 0 findings) |

Rounds: fast gcc-release 4 (the first run included the slow entries by mistake and was stopped), clang-release 1, gcc-debug 1, slow 1.

### Entries above 300 s on `linux-gcc-debug` (`-j 4`, seconds)

| Entry | s |
| --- | --- |
| `worldgen-tests-artifacts-property-b` | 491.36 |
| `worldgen-tests-figures-property` | 463.03 |
| `worldgen-tests-relations-p504a` | 414.84 |
| `worldgen-tests-alliances-p504a-b` | 410.08 |
| `worldgen-tests-figures-p504a` | 392.79 |
| `worldgen-tests-pantheon-property-c` | 387.55 |
| `worldgen-tests-other` | 378.17 |
| `worldgen-tests-depths-property-b` | 371.65 |
| `worldgen-tests-pantheon-property-b` | 366.89 |
| `worldgen-tests-depths-property-a` | 362.55 |
| `worldgen-tests-alliances-property` | 350.50 |
| `worldgen-tests-relations-golden` | 335.61 |
| `worldgen-tests-depths-property-d` | 333.91 |
| `worldgen-tests-depths-property-c` | 329.72 |
| `worldgen-tests-pantheon` | 315.99 |
| `worldgen-tests-artifacts-p511a-property-a` | 315.19 |
| `worldgen-tests-artifacts-golden` | 314.99 |
| `worldgen-tests-artifacts-property-a` | 307.68 |
| `worldgen-tests-depths-golden` | 304.78 |
| `worldgen-tests-pantheon-property-a` | 303.68 |
| `worldgen-tests-artifacts-p511a-property-b` (after the split, rerun alone) | 426.19 |
| `worldgen-tests-artifacts-p511a-property-c` (new, rerun alone) | 521.17 |

`-figures-property` (463 s) and `-figures-p504a` (393 s) are below 600 s: not split. `-artifacts-p511a-property-b` took 897 s (its six cases:
shipped 0 to 9 346 s, determinism 85, I3 132, I4 97, resume 62, golden 260 s in a profiling run), so it was split: the helpers moved to
`worldgen/tests/history/p5_11a_property_common.hpp`; `history_artifacts_p511a_property_b_test.cpp` keeps the shipped-seeds, determinism and
resume cases and the slow suite; the new `history_artifacts_p511a_property_c_test.cpp` has I3, I4 and the golden case; new
`SHARD artifacts-p511a-property-c` in `worldgen/tests/CMakeLists.txt`. Both partition entries pass. At 4 to 5 times these times the Windows
debug job stays under 3,600 s (b 426 s, c 521 s) for those two; `-artifacts-property-b` (491 s) and `-figures-property` (463 s) are the next
largest. `CLAUDE.md`'s list of CTest entries does not yet name `-artifacts-p511a-property-c` (the lead's file).

### Open

The spec's as-built text (Part 1's list item 4); the browser reference's regex fix above is a test-side fix of a stale segmentation, to be
confirmed with the P5-11a tests notes; the clang-release run predates the split.
