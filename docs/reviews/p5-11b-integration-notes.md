# P5-11b integration, part 1: reference against engine, C++ tests on the real API

Integration agent (Opus), 2026-11-30, branch `p5/11b-int` (engine 0.33.0 with the calibrated data and the test writer's
work). Spec `docs/specs/p5-11b-dark-deed.md` r1 with the lead's rulings L-B1 to L-B12 (`docs/design/proposals.md`).
Part 2 (a separate agent) re-records the goldens and updates the stale constants; its list is at the end.

## Result

- **The test writer's branch was not in `p5/11b-int`.** Commit 80bd908 ("Merge p5/11b-tests ...") has one parent and
  carries only the rulings in `proposals.md`. `p5/11b-tests` (a5f4980) is now merged (12c5328, no conflicts).
- **One engine change, error text only** (E1 below). No world byte changed: nothing under `worldgen/src` that writes a
  world, `tools/worldgen-cli` or `game/data` was touched.
- **Sweep** (`linux-gcc-release`, `game/data`, 59 worlds in `~/.cache/the-unmapped/out/p511b-int/worlds`): default 1024
  seeds 0 to 39 (`d*`), at 512 seeds 0 to 3 of `--event-intensity turbulent` (`t*`), `--monster-pressure high` (`h*`) and
  `--divine-activity meddling` (`m*`), and default 1024 seeds 75, 120, 135, 177, 188, 195, 199 (`x*`, chosen from the
  calibration's per-world stats for war, exile and betrayal deeds). Per world one process (`chk.py`): the reference
  replays the history and compares every chronology and history table; then the P3 to P5-08 invariants
  (`check_invariants`, `hard_bounds`), `p5_11b_dark_deed_reference.run_problems` on the replay (P5-11's, P5-11a's and
  P5-11b's rows, the replay of the deed choice and act, streams 131 and 132, and the rising sight's q) and P5-11's,
  P5-11a's and P5-11b's `violations` on the stored rows; then `worldgen-cli report --history` at both levels against
  `p3_report_reference.py --version 0.33.0 compare`.
  - Round 1: 52 of 59 equal table for table (7 differ in `event_cause`: deed claims); reports equal on all 59; the
    reference's invariants raised `KeyError: 120` in one world and failed in 10.
  - Rounds 2 and 3 (all 59; round 3 after the alignment P11b-R4): **59 of 59 equal table for table, pass every
    invariant, and equal at both report levels.** 82 deeds: war 9, claim 19, betray 10, expel 17, suppress 10,
    exile 6, tyranny 11.
- **Deed-heavy worlds.** The reference's `golden` command was run into a scratch file
  (`~/.cache/the-unmapped/out/p511b-int/p5-11b-dark-deed.scratch2.txt`, never copied into the repository except for the
  length of a test run). C++ `-tc="*p5-11b-dark-deed.txt*"` (artifacts-small, every deed weight 1000, seeds 0 to 9 at
  512): 14,312 assertions, **0 failed**, so engine and reference agree on those ten deed-heavy worlds too. The file was
  identical before and after P11b-R4.
- `p5_11b_dark_deed_reference.py units` 109 checks and `fixtures` 57 checks, 0 failures; no `FALLBACK_033_USED` note
  (`game/data` holds the P5-11b data).
- Fixtures: H23 re-written with `p5_11b_h23_fixture.py` (same candidate, stress 5; the `claim_settlements` template now
  comes from `game/data`; the earlier-epithet lines follow P11b-R2). H21 and H22 broke reader check 8.6 (a
  `figure_died` citing an event 119; row 537 of H21, row 214 of H22) and were re-written by their scripts under the
  0.33.0 rules (wrappers `~/.cache/the-unmapped/out/p511b-int/h21gen.py`, `h22gen.py`, as P5-11a's part 2 did for
  H21: `VERSION` 0.33.0 and, for H21, the v14 `artifacts_block` and `figure_deeds`). H21: same candidate
  (artifacts-h21 seed 17), now 3,832 events; H22: candidate stress 0 (artifacts-small-a now has every deed weight 1000,
  see switch-on step 4), 925 events, no feature missing. The engine's report of H21, H22 and H23 equals
  `p3_report_reference.py --version 0.33.0` byte for byte at both levels. The files keep their names.
- C++ on `linux-gcc-release`: the five P5-11b entries (`-artifacts-p511b`, `-reader`, `-property-a`, `-b`, `-c`)
  **pass**, and so does the slow suite `artifacts-p511b-slow` ("Slow" below). Determinism lint: 0 findings.
- Rounds used: 3 of 8.

## Switch-on steps (tests notes, P5-11b "What integration must do")

1. `UNMAPPED_P511B_API` defined (`worldgen/tests/history/p5_11b_api.hpp`).
2. Reference `units` and `fixtures` run with the shipped data (above); H23 re-written.
3. `"h23-v14"` added to `hrtest::fixture_names()` (`worldgen/tests/history_report_fixture.hpp`).
4. artifacts-small gains every deed weight 1000 in both places: `p511api::artifacts_small()` (`p5_11_api.hpp`, helper
   `all_deed_weights`) and `p5_11_artifacts_reference.ARTIFACTS_SMALL`. artifacts-small-a (P5-11a) derives from it, so
   it has them too.
5. Recording goldens is part 2's (not done).

## Engine change

**E1** (spec 8 check 1, plainly against the spec's one message). `artifact_checks.cpp` returned
`artifact_corrupted deed <d> outside 0 to 7` for a deed above 7; 8.1 gives the check one message,
`artifact_corrupted deed <d> has no deed event`. The extra branch is removed: a deed above 7 has no deed kind, so it
falls to the existing "has no deed event" path (`is_deed_event` returns false for it). Readers only; no world byte.

```cpp
        // A deed outside 1 to 7 has no deed kind and so no deed event (8.1's
        // one message for the check).
        const std::int64_t d = std::max<std::int64_t>(0, log.value(e.id, "deed"));
        if (d == 0) {
```

## Disagreements and their resolution

| # | Where | Who was wrong | Resolution |
| --- | --- | --- | --- |
| 1 | C++ reader test D1 (deed 8) | engine | E1 |
| 2 | C++ H23 report test, `[figures]` line of f214 `(the Wise before e1649)` | reference (T11b-8) | **P11b-R2**: f214 was corrupted at e1649 and cast out four relics after it. The note reads "the Wise before e<id>", so it is printed only when the figure's first 119 comes before its epithet event (a 117 or 118): the engine's R11b-12. `earlier_epithets` changed; H23 re-written (22 such lines remain) |
| 3 | 7 worlds, `event_cause` of a deed claim (d14 e447: engine {364 colony_founded, 446}, reference {446}) | reference | **P11b-R3**: 4.2's table gives deed 2 the causes {e}, but 4.4 says each seam reuses the body its subsystem's own rule runs, and the engine's `deed_claim` writes the claim loop's event (`claim_event`) with e added, so the claim also cites the loop's own cause (the holder's owner event of the goal, or the founding of b's largest seen settlement there). Both readings are defensible and the lead has not ruled: the engine is kept, the reference's commit cites both, and `p3_conflict_reference` invariant 11 ("claim cause") ignores the cited 117 |
| 4 | 1 world, `KeyError: 120` in `check_invariants` | reference | `p3_peoples_reference`'s four kind maps read `KINDS_033` |
| 5 | x75, x177, d22: P3-06 inv 8/14.2 `alliance_betrayed not in a quiet step` | reference | a deed's betrayal, claim or expulsion may come in Q4 (3.3); `p3_conflict_reference` accepts these kinds in a quiet step when they cite an event 117 |
| 6 | no world (found by reading R11b-6, R11b-8 against T11b-4) | reference | **P11b-R4**: the expel target needs only that c has not ended (4.1 X lists no visibility or lying-low test), and the settlement must be c's both in relations' record and in the state (`owner_civ`); an ally whose realm has ended is no betrayal candidate. The reference follows the engine; the 59 worlds, the fixtures and the artifacts-small goldens are unchanged by it |

Of the test writer's readings T11b-1 to T11b-15 against the engineer's R11b-1 to R11b-16:

- T11b-1, -2, -3 agree with R11b-3, -1, -2 (L-B11). T11b-14 agrees with R11b-4.
- **T11b-15** (an exiled general is never appointed again; L-B11 left it to integration): the engine's appointment pool
  (`figures.cpp`, the reuse of an earlier general) takes only status 1, so it agrees. Settled as built.
- T11b-4 is replaced by P11b-R4; T11b-8 by P11b-R2.
- T11b-5 (exile region: the host's capital region, else the 117's) agrees with R11b-10. T11b-6 (serving an open war;
  status 1) agrees with R11b-9 on every world (a hero corrupted by a relic is an outlaw of status 2 in both, so the
  engine's extra `bearer_corrupted` test never decides). T11b-7, -12, -13 agree.
- R11b-7 (a cult founded "in an earlier step": in Q4 `k <= settled_cults_`, in T3 every cult of status 1) and the
  reference's "not founded in this step's serial" agree on every world and fixture; no edit.

## Older stages' checkers taught the deeds (task 3)

C++ row checks that did not know a deed event (each found failing in the full `ctest` run, each passing after):

- `p5_03a_checks.hpp` 10.4: kind 62 has a fourth value, `turned` (0 or 1).
- `p5_03_relations_checks.hpp` 6 and 6.5: an expulsion with `turned` 1 needs no hatred and may come in a quiet step.
- `p5_04_alliances_checks.hpp` 7: a betrayal of motive 4 answers no declaration (deed 3).
- `p5_04a_checks.hpp` 5: motive range 0 to 4; 8: an expulsion with `turned` 1 is exempt from the long-settled rule.
- `history_relations_partb_test.cpp`: the hand-made scene's two `people_expelled` events gain the value `turned` 0
  (the reader refused the scene: "event 918 lacks a value of its kind").

The Python references of those stages had already been extended by the test writer and pass on every world.

## Witnesses (generated worlds; rows)

| Path | Worlds |
| --- | --- |
| deed war | d19 d27 d30 d32 d8 m1 x120 x135 x188 |
| deed war with a general appointed / call joined / trade broken | d19 / m1 / d19 |
| deed claim (all kind 20) | 14 worlds, d14 first |
| deed betray | 10 worlds, d21 first |
| deed expel | 11 worlds, d12 first |
| deed suppress | d23 d29 d34 d9 t1 x120 x135 |
| deed exile of a general / of a hero | d12 d16 x195 / x177 x199 |
| deed tyranny | 10 worlds, d14 first |
| deed of a faith corruption | t1 x135 x177 |
| ruler named by its casting out dies (5.5) | 13 worlds |
| `(the Wise before e<id>)` | d34 x188 |
| none in the 59 worlds | a deed war betraying an ally, C7, a deed claim of kind 39 (all three in the stress fixtures: `fixtures` prints where) |

## Slow

`worldgen-tests -ts="artifacts-p511b-slow" --no-skip` (shipped 1024 seeds 0 to 19, turbulent 0 to 4, and the shipped
seed 42 case of the golden, with the scratch golden placed for the run): see the result line below.

3 cases, 1,835 assertions, **0 failed** (the shipped seed 42 golden case equal to the reference's line). Deeds in the
twenty shipped worlds: 17 (seeds 4, 6, 8, 9, 12, 14, 16, 17, 19).

## For part 2 (not done here)

1. Goldens, from the references only (0.33.0):
   - `p5_11b_dark_deed_reference.py golden --inputs DIR` writes `worldgen/tests/golden/p5-11b-dark-deed.txt`. DIR holds
     `artifacts-b-<seed>-512.db` for seeds 0 to 9 and `geo-seed-42-1024.db` (only their geography is read;
     `~/.cache/the-unmapped/out/p511b-int/golden-in` has them). The scratch run gave the same file twice.
   - `p5-11-artifacts.txt` and `p5-11a-followups.txt` change: artifacts-small and artifacts-small-a now have every deed
     weight 1000 (switch-on step 4).
   - `p3-07-report.txt` with H21, H22 (re-written here) and H23 added; `p4_browser_reference.py --version 0.33.0`;
     `p3-01-data.txt` (content hashes of `artifacts.toml` and `report.toml`); every other history golden through its
     reference at 0.33.0 (first add 0.33.0 to the `VERSION` constants of `p5_02` to `p5_08` where they refuse it).
2. Stale constants in older tests (the 31 failing entries of the fast suite on `linux-gcc-release`, every failure
   there being of these kinds): generator 0.32.0 to 0.33.0; kinds 119 to 120 (`p3_04_engine_support.hpp`'s catalogue
   size and the files that pin it) and streams 130 to 132; the report header v13 to v14; the templates changed by 5.1,
   5.2 and 6.2 (kinds 20, 21, 25, 39, 62, 67, 82, 85, 108, 119; for example `history_monsters_p503a_test.cpp:225` on
   kind 62); `history.artifacts` now 37 fields; the copies of `game/data` embedded in the tests
   (`worldgen/tests/p3_01_history_data.hpp`: "missing required field 'history.artifacts.cast_repeat_max_permille'");
   the `[stats]` tail with the twelve P5-11b keys; every golden-hash and golden-stat comparison.
3. The other presets, the full slow suites and the world-hash files (validation).
4. Spec as-built text: 4.2 deed 2 cites the claim loop's own cause as well as e (P11b-R3); 10.3 prints the earlier
   epithet only when the 119 precedes the corruption (P11b-R2); 4.1 X and B as P11b-R4; the engineer's R11b-1 to
   R11b-16 as ruled by L-B11.

## Part 2: the mechanical pass at generator 0.33.0 (Sonnet agent, 2026-11-30, `p5/11b-int`)

No file under `worldgen/src`, `worldgen/include` or `game/data` changed; no world byte changed. One non-test edit: the help text of
`worldgen-cli report` in `tools/worldgen-cli/cli.cpp` still said `history v13` (now v14; the CLI help test expects it). Output under
`~/.cache/the-unmapped/out/p511b-int/p2/`.

### Results

| Suite | Result |
| --- | --- |
| `linux-gcc-release` fast | 74 of 76 (4 rounds after the first run) |
| `linux-gcc-debug` fast | 74 of 76 |
| `linux-clang-debug` fast | 74 of 76 |
| `linux-gcc-release` slow (`-L slow -j 4`) | 24 of 24 |
| lint | `--self-test` passed; scan 201 C++ files, 0 findings |

The two failing entries are the same on every preset and fail only on world-hash goldens (validation's): `worldgen-tests-other`
(`db_determinism_test.cpp:384` empty-world hashes, `stages_pipeline_test.cpp:496` and `:509` the no-data and test-pattern world hashes,
the latter "content hash of no data, generator 0.32.0") and `worldgen-cli-tests-other` (`cli_golden_test.cpp:132,135`,
`cli_p1_generate_test.cpp` lines 92 to 175: the empty-world and test-pattern hashes against `p0-worlds.txt`). `p0-worlds.txt`,
`p1-worlds.txt`, `p3-worlds.txt` and the sixteen `world-hashes.sh expect` cases were not touched.

### Goldens re-recorded (reference commands only; inputs `p2/report-src` = the 13 engine worlds of `world-hashes.sh`, `p2/report-inputs` from `build-inputs`, `p2/golden-in` = the P5-11a links plus `artifacts-b-<seed>-512.db`)

`p3_report_reference.py --version 0.33.0 build-inputs report-src report-inputs` (four processes); then `--inputs ~/.cache/the-unmapped/out/p5-02-tests/inputs`
with `--version 0.33.0`: `p3_data_reference.py golden` (`game/data` and `geo` now `4b12826c...`, `geo-small` `e3da5c10...`), `p3_chronology_reference.py golden`
(unchanged), `p3_engine_reference.py golden`, `p3_peoples_reference.py golden`, `p3_conflict_reference.py golden`, `p5_12_renaming_reference.py golden`,
`p5_02_monsters_reference.py golden`, `p5_03_relations_reference.py golden`; `--inputs report-inputs`: `p3_report_reference.py --version 0.33.0 golden` (H21 to H23 included),
`p4_timeline_reference.py golden`, `p5_04_alliances_reference.py golden`, `p5_06_figures_reference.py golden`, `p4_markers_reference.py --version 0.33.0 golden`,
`p4_browser_reference.py --version 0.33.0 golden`; `--inputs golden-in`: `p5_11a_followups_reference.py golden` and `golden-p511`, `p5_08_pantheon_reference.py golden`,
`p5_07_depths_reference.py golden`, `p5_11b_dark_deed_reference.py golden` (new file `p5-11b-dark-deed.txt`).

Reference edits (mechanical): `VERSION` 0.33.0 in `p5_07`, `p5_08`, `p5_11a`; `use_version("0.33.0")` as the default of `p3_report_reference.py` (the timeline,
alliances and figures goldens take it, without a `--version` option); 120 in the kind lists of `p3_peoples_reference.py` (line 325) and the group count of
`p4_browser_reference.py` (`use_groups("0.33.0")` asserted 119).

### Stale constants in tests

Version 0.33.0 (`GENERATOR_SPEC` of the five API headers, meta in `db_writer_reader_test`, `p0_04_reference.hpp`, `inspect_report_test`, CLI tests); header `# worldgen history v14`
(every test that pins it; `history_report_v4_test.cpp` stats tail 12 longer, last key `deed_claims_pursued`; `history_report_v3_test.cpp` same offset); event kinds 120
(`kinds.size()`, the browser group table gains `tyranny`) and the engine tests' test kind 121 (`history_engine_state_test`, `history_engine_catalogue_test`, `cli_history_test`);
streams 132 (`names.size()` in six files, the tail offsets of `stages_regions_names_test` and `history_conflict_data_test` by two); the embedded copies of `game/data`
in `p3_01_history_data.hpp` (`REPORT_TOML`, `ARTIFACTS_TOML`, by script); the shipped data root hash `4b12826c...` (`history_alliances_data_test`); the five new
`history.artifacts` fields in `history_artifacts_data_test`'s own file and 37 fields in `history_artifacts_p511a_unit_test`; the templates of kinds 20, 21, 25, 39, 62,
67, 82, 85, 108, 119 (`with_p506_templates` in `p5_04_alliances_data.hpp` gains the P5-11b rules, the P5-11a cast-out test reads the new text); kind 62's value `turned`
(`history_monsters_p503a_test`, `history_relations_partb_test`, whose expulsion now reads `the Snat Horde under Vimefe drove`); `history_report_v9_test` (motive 4 is valid, the
out-of-range case is now motive 5); the v3 claim-note report hashes `456852633996...` (summary) and `d49acb380cd0...` (full), from `p3_report_reference.py --version 0.33.0`
on `fixture h12-v3` plus the test's SQL; `browser_report_test` accepts a figure link's plain name (`figure_plain_name`, P5-11b 5.4: `{figure:bare}`).
The test chain `ConflictConfig` (`p3_06_conflict_support.hpp`) did not wire `artifacts->set_divine`, `set_conflict`, `set_relations` and `set_pantheon` as `src/stages/history.cpp` does,
so its stress-5 run differed from the reference; wired now.

### Decisions the lead should look at

1. **`p5_11_artifacts_reference.py` check 11** (reference edit, not engine): a deed war cites the corruption it follows (same year), which now stands in for an older corruption
   of the same realm still in force. Seed 5 of artifacts-small: c7 corrupted at e942 (5682) and again at e955 (5692), the deed war e956 cites e955 and not e942. The reference's
   replay and the engine agree on the rows (the golden case matches in C++); only the reference's own self-check was too strict. If the spec means a war must cite both, this is
   an engine question.
2. **`pantheon-report.toml`**: its promised path `ended suppressed` no longer occurs in seed 16 at 0.33.0 (calibration moved it); the case is now seed 19 (all ten paths; seeds 19 and 30
   of 16 to 35 qualify). H20 (`h20-v11.toml`) is a static file and was not regenerated.
3. The timeline golden was first recorded with `p3_report_reference`'s default version still 0.32.0 (its `meta` hashes differed); fixed by the default and re-recorded, so the
   timeline, alliances and figures goldens are 0.33.0.

### Timings (seconds, `-j 4`; none above 600 s on a debug preset, so no split)

| Entry | gcc-release | gcc-debug | clang-debug |
| --- | --- | --- | --- |
| `worldgen-tests-artifacts-p511a-property-c` | 117.8 | 527.4 | 554.4 |
| `-artifacts-property-b` | 109.1 | 496.3 | 516.3 |
| `-figures-property` | 103.3 | 464.1 | 492.7 |
| `-artifacts-p511b-property-c` | 99.3 | 452.3 | 468.5 |
| `-artifacts-p511a-property-b` | 96.2 | 436.3 | 451.7 |
| `-relations-p504a` | 93.0 | 420.7 | 442.5 |
| `-alliances-p504a-b` | 91.4 | 410.1 | 427.4 |
| `-pantheon-property-c` | 87.1 | 392.4 | 411.6 |
| `-figures-p504a` | 87.1 | 389.7 | 410.1 |
| `-depths-property-b` | 83.9 | 379.4 | 396.7 |

`worldgen-tests-other` took 369 s (gcc-debug) and 384 s (clang-debug). The slow suite on `linux-gcc-release`: `-slow-relations` 999 s, `-slow-pantheon` 805,
`-slow-alliances` 766, `-slow-figures` 709, `-slow-depths` 699, `-slow-artifacts` 679, `-slow-markers` 464, `-slow-engine-resume` 452, `-slow-timeline` 449, `-slow-elevation` 440.
