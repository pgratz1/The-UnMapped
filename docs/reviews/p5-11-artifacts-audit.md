# P5-11 Artifacts: determinism audit

Auditor: determinism-auditor (Opus), 2026-11-28.

**Scope.** `git diff origin/main...HEAD -- worldgen/src worldgen/include tools/worldgen-cli tools/lint` at 7df211f (branch `p5/11-audit`, the integrated stage): 67 files, 4,711 lines added.

- **Core, read in full:** `worldgen/src/history/artifacts.cpp`, `artifacts_moves.cpp`, `artifacts_corrupt.cpp`, `artifacts_internal.hpp` and `worldgen/include/worldgen/history/artifacts.hpp`.
- **Diff changes read:** `figures.cpp` and `figures.hpp`, `conflict.cpp`, `conflict_war.cpp`, `monsters.cpp`, `alliances.cpp`, `pantheon.cpp`, `pantheon_cults.cpp`, `pantheon.hpp`, `engine.cpp`, `names.cpp`, `stages/history.cpp` and the database layer (`writer.cpp`, `rows.cpp`).
- **Read for order and platform questions only:** `artifact_checks.cpp`, `digest.cpp`, `history_report.cpp`, `timeline.cpp`, `history_browser.cpp` and `markers.cpp`.
- **Documents:** spec `docs/specs/p5-11-artifacts.md` (sections 3, 6, 7, 9 and 14) and hand-over `docs/reviews/p5-11-impl-notes.md`.

Generator 0.31.0, schema 15, report v12.

**Verdict: pass with advisories.** There is no blocking finding and two advisories (A1, A2), neither of which changes a world byte. The lint rule `history-member-held-reference` is extended to cover the artifacts' member vectors.

## Cross-compiler and thread comparison

I built `linux-gcc-release` and `linux-clang-debug` from 7df211f (`-j 5`) and ran `tools/ci/world-hashes.sh generate` for each, then `compare`. **All sixteen cases are identical** across the two presets: detail lines, world report, both history reports and territory hashes. The `expect` step was not run, because the golden files are re-recorded by validation.

Over the history cases, the full reports count:

| Statistic | Count |
| --- | --- |
| `artifacts_made` | 94 |
| `artifacts_gods` | 13 |
| `artifacts_taken` | 15 |
| `artifacts_hoarded` | 4 |
| `artifacts_recovered` | 2 |
| `rulers_corrupted` | 4 |
| `bearers_corrupted` | 4 |
| `evil_taken_up_by_heroes` | 1 |

So the paths of 6.3, 6.7 (M1 to M3, M5, M7 to M11 and M15), 6.11 and 6.12 run on both compilers.

Extra worlds, compared by whole-file SHA-256:

| Case | gcc release | clang debug | gcc `--threads 1` | Paths |
| --- | --- | --- | --- | --- |
| seed 42, 1024 | `976bdefb…52af7b8d` | same | same | 14 made, 3 by gods, 6 changed hands, 1 ruler and 1 bearer corrupted |
| seed 3, 1024, `--history-detail sparse` | `e670ab38…221d4a4e` | same | (not run) | 10 made, 4 by gods, 2 bearers corrupted (quiet steps dominate) |

Full hashes: seed 42 `976bdefb1cbe5f9b438cf1d4ec84a6ae46198ecf9e2a8fb014409f6652af7b8d`; seed 3 sparse `e670ab38487e3e585038c16038e9a074f8d3ebce9182685fcd495308221d4a4e`.

## Lint

- `python3 -B tools/lint/determinism_lint.py --self-test`: passed, 23 snippet files (22 before the extension below), 0 failures.
- `python3 -B tools/lint/determinism_lint.py`: 200 C++ and 13 CMake files, 0 findings, both before and after the extension.
- The diff adds no `determinism-lint: allow` suppression and changes no CMake file.

**Extension.** `history-member-held-reference` now also covers two new kinds of reference:

- `Artifact&` and `artifact(`, which point into `ArtifactsSubsystem::artifacts_`. That vector grows in `try_make`.
- `Holding&` and `open_holding(`, which point into an artifact's `holdings`. That vector grows in `open` and `move`, so in every move of 6.7.

A `Holding&` held across a move would dangle on one standard library's growth pattern and not on another's. Today's code has three such references (`artifacts_moves.cpp:351` and `:374`, and `artifacts_corrupt.cpp:162`). None of them is used after the move that follows it, so the rule finds nothing.

New self-test: `tools/lint/selftest/bad_history_artifact_held.cpp`. The rule's row in `tools/lint/README.md` is updated.

## What was checked

1. **Streams and keys** (spec 3, 6.10 item 5). Eight keys are filled once in `prepare` (`artifacts.cpp:163`), and the names go through stream 127. Every key is made of event, civilization, artifact or figure ids, never a list position.
   - In `try_make` the order is: the pure eligibility tests (`:377-395`: alive and visible, rest years, `world_max`, the Q4 budget, then the `god_camp` filter); then `make` (e, c) (`:399`), `class` (e, c) (`:416`) and `kind` (artifact id) (`:432`).
   - The name is drawn before `artifact_made` is appended (`:469`). `next_figure_id` is taken before that and `raise_maker` is called after it (`:460`, `:508`).
   - `take` uses (e, a), `bury` (a, f) and `raid` (e). Each is drawn once per (event, artifact) at most.
   - All draws go through `ctx.draw`, which supplies the step year.
2. **Corruption draws** (6.11 to 6.13).
   - Streams 128 and 129 are called through `history::draw(key, word(t_j), …)` at the period's own year (`artifacts_corrupt.cpp:201`, `:248`, `:316`). This is the hash `draw_at` would give, so the result does not depend on which pass evaluates a period.
   - The periods are counted per holding (or per exposure) and only increase, so no (t_j, a, c, j) is drawn twice.
   - A holding of (a, c) reopened in the same year as the one before it cannot repeat a draw: a holding that closes in its opening year has evaluated no period, since T ≥ 1.
3. **The faith key offset.** The key is (a, c, 1,000,000 + j) (`:43`, `:248`), and a fatal stops j ≥ 1,000,000 (`:229`).
   - A kept exposure's j is at most span / `corrupt_years`. That is at most 12,000 (`MAX_HISTORY_SPAN`, `settings.hpp:33`).
   - The two key families are therefore disjoint. Stream 129 is a different stream name, so (a, f, j) never meets (a, c, j).
   - See A1 for the spec's bound.
4. **The Q4 reign skip** (`artifacts_corrupt.cpp:151`). In a quiet step a ruler whose reign `start` is after Y is skipped before any draw, and its periods are left unchanged, so the event 117 dated Y never names a later reign.
   - For bearers in Q4 no such skip is needed. A figure that died inside (Y, Z] has already moved its artifacts, because its `figure_died` is read earlier in the same pass. A hero rising inside (Y, Z] has `from_year` > Y, so it has no period yet.
5. **Containers and order.**
   - `kept_`, `borne_` and `hoarded_` are `std::map` from id to an id-sorted vector (`index_add` uses `lower_bound`).
   - `held_by` returns a copy (`artifacts.cpp:561`), so the loops of 6.7 (`artifacts_moves.cpp`) do not see their own moves.
   - `on_war_end`, `on_cult_suppressed` and every corruption loop run over ids 1 to n, with n taken first.
   - `exposures_` is a `std::map` keyed by (artifact, civ) and erased in key order. `bearer_corrupt_` is keyed by figure.
   - `forge` walks `partners` in ascending order with a strict `>`, so a tie goes to the smaller id. `forge_site` (`alliances.cpp:277`) breaks ties on depth, then the smaller site id.
   - There is no unordered container, no pointer key and no pointer order. The `std::stable_sort` calls in the report and digest sort on (count, id) or on a defaulted `<=>` over ids, which are total orders.
6. **Seat refresh** (`artifacts.cpp:237`). It runs once per step, after the log and before the corruption pass, for alive civilizations in ascending order. The "at the seat" tests of M7 to M12 therefore read the previous refresh, as 6.2 requires.
7. **Cause lists.** Every new cause list is sorted with `stable_sort` and then `unique` is applied:
   - `declare` (`conflict.cpp:1680`, `:1688`);
   - the battle causes (`conflict_war.cpp:212-229`);
   - events 117 and 118 (`artifacts_corrupt.cpp:273`, `:338`).

   The sack cause adds the butcher only when it differs from the siege event (`conflict_war.cpp:544`).
8. **Integer arithmetic.** There is no floating point and no `<cmath>` anywhere in the diff.
   - Every product of spec 14 goes through `checked_mul` or `checked_add`.
   - The sack term (`conflict_war.cpp:517-529`) is `min(1000, sack_base + h × sack_hostility div 1000 + corrupt_sack_permille)`, all checked. The draw and its key are unchanged, so with no butcher the chance is the r1 value.
   - Hunts use `(1000 + might + arms)` checked, and the motive is added to both terms of the `min` (`monsters.cpp:1619-1628`).
   - The casts are int64 ⇄ size_t on indexes only. No `size_t` reaches a row.
9. **`tau()`** (`figures.cpp:353`). It is the only place the override enters, and it is read by `strain_permille`, `allied_strain_permille`, `spoils_permille` and `temper`. `figure.temper` and the reign log keep the drawn temper (`:824`, `:930`). A new reign is a fresh `Reign`, so the override starts at −1.
10. **Outlaws** (`figures.cpp` `corrupt_bearer`). The hero gets status 2 with no host, `host_region` set to the event's region, and its realm's hero cleared. `die` then places an exile by `host_region`. A smith dies at its `artifact_made`'s region (`die`, the initial `region`), so no field is left uninitialised.
11. **`DivineView::temple_lasts`** (`pantheon_cults.cpp:193`). It is one predicate, `temple_loss_event`, shared with the closing pass (`:172`). The refactor is equivalent to the old code: an `ev` of 0 is below every `origin_event`. It is const and is read after the pantheon's step.
12. **Rows.** `artifact_kind`, `artifact` and `artifact_holding` are written in id order, or (artifact, seq) order, with `require_next_id` and `require_next_pair`. `to_year` is written through `bind_optional`. No timestamp is written.
13. **Visibility and threads.** No thread, clock, locale or environment variable is used in the diff. The subsystem runs last and alone. `--threads 1` gives the same file as the default (see above).
14. **P3-04 6.9.** Artifacts founds nothing. A figure is created only by `raise_maker`, after the append, or by `corrupt_reign`'s naming, inside loops over civilization ids up to a count taken first. The subsystem's copy constructor and assignment are deleted, so P5-08 A2's pointer hazard does not arise.

## Advisories

**A1. The spec's bound for the faith keys names the wrong span** (spec 6.13 and 14: "j ≤ 10,000 (a span of at most 10,000 years …)").

- The real maximum is `MAX_HISTORY_SPAN` = 12,000. The keys are still disjoint, since 12,000 is far below the 1,000,000 offset, so nothing is wrong today.
- The kept family (`corrupt_periods`, `artifacts_corrupt.cpp:183`) has no guard of its own, unlike the faith family's fatal at `:229`. If the span bound ever grows past 1,000,000 × `corrupt_years`, its keys would meet the faith keys without any error.
- Fix: correct the spec text to 12,000. Optionally add to `corrupt_periods` the same fatal for j ≥ `FAITH_KEY_OFFSET`. No world change.

**A2. The kind draw comes before a possible early return** (`artifacts.cpp:432`, then `:455`). When no figures seam is set, a smith's making returns false after stream 123 was drawn with the key (next artifact id).

- A later candidate in the same step would then draw the same key, and so get the same value.
- This affects the test seam only. `stages/history.cpp` always sets figures, so shipped worlds are not affected.
- Fix: test `figures_ == nullptr` before the class draw. No world change.

## Not exercised across compilers

- **Faith corruption.** No case has a ruler corrupted by faith (`rulers_corrupted_by_faith` 0 in all sixteen cases and in both extra worlds), so the 6.13 path was reviewed by reading only. The `artifacts-small` doctest fixture covers it on every preset.
- **Moves M4, M6, M12 to M14** are rare in the hash cases. They were checked by reading.
- **MSVC** was not built here. CI's `compare-hashes` covers it.
- **Adding a hash case:** a `world-hashes.sh` case with a faith corruption would let `compare-hashes` check that path on MSVC as well.
