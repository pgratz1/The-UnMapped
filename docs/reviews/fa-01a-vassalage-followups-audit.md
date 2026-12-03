# FA-01a vassalage follow-ups: determinism audit

Determinism auditor, 2026-12-03. Branch `fa/01a-followups` at `dc953e1`. Change audited: `git diff main...fa/01a-followups -- worldgen/src worldgen/include tools/worldgen-cli game/data` (generator 0.35.0, schema 16, report v16). Spec `docs/specs/fa-01a-vassalage-followups.md` r1a (section 2.2), readings R-1 to R-6 (`fa-01a-impl-notes.md`), Part 2 and L-A6 of `fa-01a-integration-notes.md`. I read the code and reviewed it only. I did not build it or run any tests or worlds, because validation was using the worktree.

## Verdict

**Pass with advisories.** I found nothing that can make world bytes or report text differ between GCC, Clang and MSVC, or between runs. There are two advisories.

## What was checked

- **Arithmetic.** `f_defy = checked_add(1000, checked_mul(rebel_defiant_permille, min<int64>(3, refusals)))` is at `vassalage.cpp:763-764`. With the field bounded to 0..1000 (`kinds_history.cpp`), f_defy is at most 4000. The shipped `rebel_abandoned_permille` of 4000 is also inside the amended range [0, 5000]. The chain (`vassalage.cpp:766-768`) takes f_defy straight after f_aband, as 1.2 requires. Each step of `factor_chain` (`vassalage.cpp:145-156`) clamps p to 10^6 before it multiplies, so the largest product is 10^6 × 5000, far below 2^63. Every other new expression subtracts years or compares ids, all in int64. There is no floating type, no `<cmath>` and no `<random>`.
- **Draws.** There is no new stream, and no existing draw's key, year or position changed. Every new gate is tested before the draw it controls: R2b (`serving(o, v)`, `vassalage.cpp:745`), the abandonment factor (`abandoned()`, `:267-269`, which only feeds p) and the release reason (`:923-936`, with `continue` before the 138 draw). Refusal motive 5 (`:670`), the candidacy of motives 3 and 7 (`:784-794`), the hatred read and the cause choice all come after their draw and only read state (`hatred_event` is const). Because every draw is keyed, a draw that no longer happens leaves no trace.
- **Abandonment.** `war_open(abandoned_war)` goes through `war_index`, which fails on an unknown id. `abandoned_war` is only ever set to the `w` of a protection call, and `wars_` is never erased (the `wars_.erase` in `figures.cpp:1685` belongs to a different member), so the read cannot fail. The R-2 gate `bond.last_defended > w` (`:617`) compares two event ids.
- **Iteration and order.**
  - Bonds are still walked from a key copy of the `std::map`.
  - `open_war_events` (`conflict.cpp:2035`) walks `wars_` in declaration order, `stable_sort`s and dedups. Its membership test is the same as in `open_wars_of`.
  - The release reason takes `max_element` of `open_principal_wars(o)`.
  - The absorption count now adds `ctx.visible` (`:978`).
  - The new T2 and Q4 order (releases before tribute, `:486`, `:496`) is fixed code. Releases now spend the Q4 budget before tribute does, which is the same on every platform.
  - I found no unordered container and no pointer comparison.
- **Bond fields and resume (R-1).** `refusals`, `last_refusal`, `last_service` and `last_defended` are plain int64 fields in the map node. `open_bond` (`:312-320`) assigns a fresh `Bond`, so a re-opened bond inherits nothing. Resume (`src/history/inputs.cpp`) restarts the history from a world stopped at chronology and loads no subsystem state, so the run itself rebuilds the fields. R-1 holds.
- **References.** `bonds_.at()` is re-looked-up after `join_war` and `credit` (`:610`, `:658`). Neither of those can erase or rebuild bonds. `releases` copies its `Bond`. Nothing new holds a span from `vassals()`.
- **Conflict A1.** The freed rebel's need is asked only when `vassals_->overlord(a) == b` (`conflict_war.cpp:884-888`).
- **Digest ranking (4.1).** `vassal_pinned` (`digest.cpp:1662-1736`) builds stories from `t_.relations` in key order. Each story's events are `stable_sort`ed and made unique. The stories are `stable_sort`ed by (s desc, length desc, opening id asc), and the opening 121 is unique per row, so the order is total. P is sorted and made unique.
  - Units and the L-A6 ending (`:1847-1874`) walk `effects_`, which is filled in event-id order (`:788-792`). They add to a flag array, so the order of adding does not matter.
  - The unit for a peace or war_won (`:1424`) and the own-role tests use only integer ids.
- **Notes, report and stats.** `submission_note` takes the smallest claim id, `abandoned_note` takes the first cause in ascending order, and `crushed_note` takes the first war row in key order whose `since_event` is a `war_declared` (`digest.cpp:296-420`). Numbers print through `int_text`/`format_i64`, which is locale-free.
  - `lost_events` is pushed in event-id order, so the `binary_search` at `history_report.cpp:2901` is valid.
  - `vassals:` uses `tagged_ref` with the stored name (`:1382`).
  - The motive stats use fixed arrays and are indexed only after a range check (`digest.cpp:2094-2103`, `2176-2184`).
  - The templates in `report.toml` are ASCII.
- **Reader checks.** The ranges and V14 run in event-id order (`vassalage_checks.cpp:410-442`). V9 for `how` 5 accepts either order of the two causes. `free_vassal` sorts causes (`sorted_unique`), so a reason war declared before the 121 is still ascending.
- **MSVC.** Every `size_t`/int64 conversion is explicit. The `std::array<std::int64_t, 8>` converts implicitly to `span<const int64_t>`, which is well-formed.
- **Lint.** `--self-test` passed (24 snippet files). The scan covered 204 C++ files and 14 CMake files with 0 findings. I did not add a rule because the change introduces no new pattern.

## Defects

None.

## Advisories

- **A1 (V14 motive 3, `vassalage_checks.cpp:424-425`).** The check accepts any `disposition_turned` among the causes, without testing that it concerns the two races or that it turned to hatred. It does not affect output, but it would miss a wrong cause. Fix: also check the races and the turn's direction, or record the loose reading in the spec.
- **A2 (spec 3.1 against `game/data/history/vassalage.toml`).** The shipped values after calibration are `abandoned_years` 100, `rebel_abandoned_permille` 4000, `release_permille` 5 and `rebel_defiant_permille` 700. The spec still says 50, 3000, 3 and 300. Also, `last_defended` (reading R-2) is not among the fields in 1.7. Fix: correct both in the as-built revision.

## FA-01 advisories

| FA-01 | Status |
| --- | --- |
| A1 freed rebel's budget | closed (`conflict_war.cpp:884-888`) |
| A2 absorption counts invisible kin | closed (`vassalage.cpp:978`) |
| A3 "never what" overstated | closed by spec amendment (FA-01a 10, FA-01 19) |
| A4 factor range | closed by spec amendment (FA-01a 10: [0, 5000]) |
| A5 motive 1 without a war | closed (`open_war_events`, `vassalage.cpp:798`) |
| A6 test seam for conflict | open, deferred to FA-05 (FA-01a 9) |
| A7 `vassals()` span | open, deferred to FA-05; the lint rule still covers it |
