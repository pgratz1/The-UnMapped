# P5-11b The dark deed: determinism audit

Auditor: determinism-auditor (Opus), 2026-11-30.

**Scope.** `git diff origin/main...HEAD -- worldgen/src worldgen/include tools/worldgen-cli tools/lint game/data` at ecd21b1 (branch `p5/11b-audit`, the integration head): 38 files, 1,509 lines added, 149 removed. Tests are not the subject.

- **Read in full in the diff:** `artifacts_deed.cpp` (new), `artifacts_corrupt.cpp`, `artifacts.cpp`, `artifacts_internal.hpp`, `artifacts.hpp`, `core/streams.hpp`, `alliances.cpp`/`.hpp`, `conflict.cpp`/`.hpp`, `figures.cpp`/`.hpp`, `figures_view.hpp`, `relations.cpp`/`.hpp`, `pantheon_cults.cpp`, `pantheon.hpp`, `event_catalogue.cpp`/`.hpp`, `artifact_checks.cpp`, `kinds_history.cpp`, `digest.cpp`, `digest_tables.cpp`, `digest.hpp`, `history_report.cpp` (the `[artifacts]` ranking), `stages/history.cpp`, `version.hpp`, `game/data/history/artifacts.toml`.
- **Surrounding code read:** the whole corruption pass (`corruption`, `lift_corruptions`, `corruption_draws`, `corrupt_periods`), `RelationsSubsystem::expulsions`, `FiguresSubsystem::prepare`, `line`, `die`, the engine's `stored`/`event_kind`, the container types of every member the deed targets read (`claims_`, `strain_`, `contact_`, `wronged_`, `alliances_`, `trades_`, `cult_in_`, `latest_`, `faith_of_`, figures' `wars_` and `hero_`, relations' `places_` and `last_expulsion_`), `PeoplesView::wanted_held` (documented ascending), the step lists of pantheon, relations, alliances and figures, and every append of `war_declared`.
- **Documents:** spec `docs/specs/p5-11b-dark-deed.md` r1 (sections 1 to 9, 11, 12); `docs/reviews/p5-11b-integration-notes.md` (E1, P11b-R2 to R4); the P5-11a audit.

Generator 0.33.0, schema 15, report v14, 132 streams, kind 120.

**Verdict: pass with advisories.** There is no blocking finding. Two advisories (A1, A2), neither of which can make one platform's world differ from another's. P5-11a's audit advisory A1 is closed in code and A2 by text (spec 9). No lint rule was added (see "Lint").

## Lint

- `python3 -B tools/lint/determinism_lint.py --self-test`: passed, 23 snippet files, 0 failures.
- `python3 -B tools/lint/determinism_lint.py`: 201 C++ and 14 CMake files, 0 findings.
- The diff adds no `determinism-lint: allow` suppression and changes no CMake file.
- **No extension.** The new held references are all scoped before any growth (list under 8). The one fragile construct found (A2, an overloaded setter) is not a pattern a lint rule can catch without false positives.

## What was checked

1. **Streams 131 and 132.** `hist.artifacts.deed` and `hist.artifacts.deed_act` are appended after `hist.artifacts.cast_out` in `all_stream_names` (now 132). They are also the tenth and eleventh entries of `ArtifactsSubsystem`'s `STREAM_NAMES` and of the enum `DEED`, `DEED_ACT` (`artifacts.cpp:39`, `artifacts_internal.hpp:18`). Streams 1 to 130 and the keys of 121 to 130 are unchanged.
2. **Keys.** Both draws are `draw(keys_[DEED|DEED_ACT], word(t), word(a), word(c), word(jkey))` (`artifacts_deed.cpp:127`, `:145`), the same words as the corruption draw of that period: (t, a, c, j) for a kept exposure and (t, a, c, `FAITH_KEY_OFFSET` + j) for a faith exposure. So each key is unique per evaluated period, and a period evaluated later in Q4 draws the same values. The two streams have distinct stream keys, so they never share a value with each other or with 128. Stream 131 is drawn only when `deeds_on(temper)`, and 132 only for deed 7. With all weights 0 neither is drawn (I5). No sequential generator is used.
3. **The deed choice** (3.3). Candidates are the codes 1 to 7 in ascending order, built in a fixed array. Weights are 0 to 1000 by schema and summed with `checked_add` (at most 7,000). `pick(…, total)` runs with total > 0, otherwise it is fatal, and the data check `artifacts_deed_fallback` keeps tyranny ≥ 1. The selection is "first running sum > u". No floating point.
4. **The target functions** (4.1). All are const and deterministic, with a total tie-break:
   - W: `deed_war_target` walks `claims_` (`std::map<Pair>`, ascending (a, b)), largest `strain`, strict `>` so the smallest b wins ties. It returns 0 outside T3.
   - C: `deed_claim_target` walks `alive_civs` (ascending) the same way. The goal comes from the shared `claim_goal` (`conflict.cpp:1525`), whose key is the 4-tuple ending in region id. `wanted_held` is ascending, as `binary_search` needs.
   - B: `deed_betray_target` walks `alliances_` (`std::map`), then a redundant `stable_sort`, smallest d with strict `<`.
   - X: `expel_target` walks settlement ids 1 to `places_.size()` and entries in race order, largest people with strict `>`.
   - S: `suppress_target` walks `cult_in_` (`std::map`, ascending (k, c)) and takes the first match.
   - E: `exile_target` walks `figures_` (a vector in id order).
   - None of these functions reads an unordered container, a pointer value or a mutable cache. Each commit seam calls its target function again and is fatal on a mismatch, so possible implies committed.
5. **Integer arithmetic.** `repeat_term` is `min(checked_mul(n, cast_repeat_permille), cast_repeat_max_permille)`, with n counting the appends of 117/118 per artifact in a `std::map`. It is added through `checked_add` and then clamped to [0, `cast_max_permille`] in both `ruler_sight` and `bearer_sight` (`artifacts_corrupt.cpp:249`, `:263`). The expulsion's people are `floor_div(checked_mul(pop, share), 1000)`, the strain raise is `checked_mul(claim_strain, 1000)`, and the tyranny act is `base + pick(…, 2)`. No division by a data value, no `<cmath>`, `<random>`, clock, locale, environment, thread or pointer order anywhere in the diff.
6. **The Q4 budget** (3.2). `deed_budget_ok` (`artifacts_deed.cpp:80`) runs after the stream-128 draw and before `periods = j` and the sight test, so a period that waits marks nothing (`cast_tested_` stays untouched). It recomputes the temper with the same `floor_div(p × corrupt_warlike_permille, 1000)` as `corrupt_periods` and `faith_periods`, and it reads only `quiet_events_left(c)` (engine integer state). The wait breaks c's ascending artifact loop, as P5-11's earlier budget check does. Every deed kind's first `civilization` role is c (claimant, betrayer, the `civilization` roles of 62, 82, 108, 120), and deed 1 is T3 only.
7. **Event order when a deed writes in other subsystems.** Every append goes through `ctx.append` in call order, inside the artifacts step, which is the last subsystem: the 117, `corrupt_reign`, and then the deed. For a deed war that means `declare` (perhaps a fresh claim first), then alliances' `answer` (betrayal, `trade_broken`, `calls`, in the order of the former `read_log` body, which this diff only moves), then figures' `on_war_declared`. `answered_` in both subsystems is a `std::set<int64>`, used only for `insert` and `erase`. `declarations_` stays ascending, since only `ConflictSubsystem::declare` appends `war_declared` (checked: `conflict.cpp:1678` is the one site), and alliances' and figures' next reads are in T4/T6. Pantheon does not run in T3 (`STEPS` t4, t6, q4), so in T3 every open cult was founded in an earlier step.
8. **P3-04 6.9 (no founding, no held reference across growth).**
   - Nothing is founded: `displaced` queues, and the sanctum is a site.
   - `corruption_draws` loops over artifact ids 1 to n, with n taken first. Its `const Holding& h` is read only before the call. No deed appends an artifact.
   - The deed seams that can grow vectors are `declare` (conflict `wars_`), `calls` (join), `appoint` (figures `figures_`) and `line()` (figures' per-civilization vectors in `answer_declaration`). None of them is reached while a caller holds a reference into that vector: the artifacts pass holds only copies (`ReignBrief`, `Brief`).
   - Inside the seams, the following are all read before the growth or mutation they precede: `deed_expel`'s `const Place& p` (read in argument evaluation, before `expel` erases the entry), `expel`'s `const Entry e` (a copy), `deed_exile`'s `const Figure f0` (a copy, then `Figure& fw` taken after the append), `deed_claim`'s `strain_` reference, `pantheon::suppress`'s `const State&`, and `die`'s `const Civilization& civ`.
   - The refactors of `expulsions`, `on_crisis`, `betrayal` and the claim loop give the same values as before. The only exceptions are the new value columns (`turned` 0, `driven` 0) and C7's added cause, which goes through `sorted_unique`.
9. **Reader checks** (8). `deed_problem` is called at the end of `corrupted_problem` inside `artifact_tables_problem`, which both readers share. The figure-status and `served` exceptions are in the shared `figure_tables_problem`, and motive 0–4 is in the shared `alliance_tables_problem`. Both readers therefore give the same first error. The order is check 1 over all events, then checks 2 to 6 in one pass in event order. `cited_by` is built from the cause rows, which are in primary-key order.
10. **P5-11a A1 closed.** `spoils_permille_drawn` returns 0 when the line is missing or `reign.number == 0` (`figures.cpp:375-380`). **P5-11a A2** is closed as text (spec 9, "the reign in place when the pass runs"), with no code change.
11. **Report and digest** (text only, part of the contract). The `[artifacts]` summary comparator is total: evil, S, turns descending, holdings descending, then id ascending. It is applied by `stable_sort`, and the two-line reservation replaces entries deterministically from the ends. `deed_stats` uses `lower_bound` on `turned` and `corrupt_all`, both ascending (`std::merge` of two id-ascending vectors). `deed_event_of` scans ids upward. `{figure:bare}` and the epithet-at-the-turn rule read arrays indexed by dense figure ids.
12. **Data.** Two new record fields (`int(0,1000)` ×7 each), three ints, and one data check. The keys are iterated in a fixed array order (`DEED_KEYS_DATA`, `DEED_KEYS`).

## Advisories

**A1. Spec 12's "the Q4 budget rule moves when a corruption is written, never what it is" overstates the guarantee.**

- u (stream 128), the temper, the deed draw u′ (131) and the act (132) are keyed at t and do not move.
- What a deferred period does depend on is read live at the later pass, so it can differ from an evaluation in the original step: the possible set of 4.1 (and hence the deed chosen from the same u′), and the reign in place for the sight test (its key word `rb.number` and q). A deed war also becomes possible if the later pass is a T3.
- The result is identical on every platform, since it is all integer state in a fixed order, so this is not a determinism defect.
- Fix (text, spec's as-built revision): "moves when a corruption is evaluated; the draws do not move, the possible set and the reign are those of the pass that evaluates it."

**A2. `ArtifactsSubsystem::set_alliances` is overloaded** (`artifacts.hpp:214` for `const AllianceView*`, `:217` for `AlliancesSubsystem*`, the latter in `artifacts_deed.cpp:44`).

- A caller that passes the view, or a `const AlliancesSubsystem*`, silently gets `allied_ == nullptr`. Deed 3 then is never possible, and a deed war is never answered: `commit` skips `answer_declaration` (`artifacts_deed.cpp:162-164`), and alliances' `read_log` does not answer outside T2 (`alliances.cpp:709`). So no betrayal, trade break or calls follow.
- The shipped chain is correct (`stages/history.cpp:129` passes a non-const `AlliancesSubsystem*`, an exact match on every compiler). However, integration found the test chain (`p3_06_conflict_support.hpp`) miswired in a similar way.
- Fix: one setter taking `AlliancesSubsystem*` (or a distinct name for the deed seam), or a fatal check in `commit` that `allied_` is set whenever `conflict_` is.

## Not exercised

- **No build or cross-compiler run** was made here (brief: validation runs `world-hashes.sh` in parallel). The integration sweep reports 59 worlds equal to the reference table for table on `linux-gcc-release` with every deed kind present, and the fast suite green on `linux-gcc-debug` and `linux-clang-debug`. MSVC is covered only by CI's `compare-hashes`.
- **A deed war betraying an ally, C7, and a deed claim of kind 39** occur in no generated world (fixtures only); they were checked by reading.
- **Deeds of a faith corruption** occur in three sweep worlds and in none of the sixteen hash cases, so no hash case puts the faith path's deed on MSVC. A hash case with a faith corruption remains a useful addition (P5-11 and P5-11a audits).
