# P5-11a Artifact follow-ups: determinism audit

Auditor: determinism-auditor (Opus), 2026-11-29.

**Scope.** `git diff origin/main...HEAD -- worldgen/src worldgen/include tools/worldgen-cli game/data` at 3a916fe (branch `p5/11a-audit`, the integration head): 29 files, 954 lines added, 75 removed. Tests are not the subject.

- **Read in full in the diff:** `artifacts_corrupt.cpp`, `artifacts.cpp`, `artifacts_internal.hpp`, `artifacts.hpp`, `streams.hpp`, `figures.cpp`, `figures.hpp`, `figures_view.hpp`, `conflict_war.cpp`, `alliances.cpp`, `event_catalogue.cpp` and `.hpp`, `digest.cpp`, `history_report.cpp` and `.hpp`, `history_browser.cpp`, `kinds_history.cpp`, `cli.cpp`, `game/data/history/{artifacts,figures,report}.toml`.
- **Surrounding code read:** the whole corruption pass (`corruption`, `lift_corruptions`, `corruption_draws`, `corrupt_periods`, `faith_periods`, `bearer_draws`, `bearer_periods`, `corrupt`, `corrupt_bearer`), `try_make` around the class and kind draws, `field_place`, `MonstersSubsystem::height_cell`, `FiguresSubsystem::corrupt_reign`, `line`/`line_if`, `spoils_permille`, `tau`, `ConflictSubsystem::battle` (toll spread and casualty split) and `fall`, `AlliancesSubsystem::betrayal` (motive), `figure_tables_problem` (dense figure ids).
- **Read for order and platform questions only:** `artifact_checks.cpp`.
- **Documents:** spec `docs/specs/p5-11a-artifact-followups.md` r1 (sections 2, 4, 5, 6, 7, 8, 12, 14); `docs/reviews/p5-11-impl-notes.md`, sections "P5-11a" and "P5-11a L-11"; `docs/reviews/p5-11a-integration-notes.md`; `docs/design/proposals.md` L-11 to L-15; the earlier audit `docs/reviews/p5-11-artifacts-audit.md`.

Generator 0.32.0, schema 15, report v13, 130 streams, kind 119.

**Verdict: pass with advisories.** There is no blocking finding. Two advisories (A1, A2), neither of which changes a world byte today. P5-11's audit advisories A1 and A2 are confirmed closed. No lint rule was added (see "Lint").

## Cross-compiler comparison

I built `worldgen-cli` with `linux-gcc-release` and `linux-clang-release` from 3a916fe (build trees under `~/.cache/the-unmapped/build/p511a-audit/`) and generated three default 1024 worlds with each, chosen from the integration sweep's witnesses so that the new paths run. For each, the world file's SHA-256 and both history reports (v13, summary and full) are **identical** across the two compilers.

| Seed (1024, default) | World SHA-256 (both compilers) | Paths run (full report stats) |
| --- | --- | --- |
| 34 | `6e880d19f3b263a366b9b82112d8a3b07b1555dd5327deefe9927b1fee19d1cf` | 5 events 119 (3 rulers, 2 generals), 2 battles by butchers, 1 corruption cited |
| 19 | `49100156aa1dda01061e4c221627d38b9fed2e022de09ab67fcd864c36322676` | 2 sacks citing a ruler's corruption (C3) |
| 13 | `55d7a72d931d542154337874526708341577457d90619fc164b6ef3e4d394269` | 5 battles by butchers (L-11), 2 corruptions cited |

So stream 130, both outcomes of the sight test for rulers and generals, `wild_place`, the unnamed-reign naming path or the named one, the C3 term, the L-11 term and the v13 report code run on both compilers. `world-hashes.sh` was not run (validation does it in parallel).

## Lint

- `python3 -B tools/lint/determinism_lint.py --self-test`: passed, 23 snippet files, 0 failures.
- `python3 -B tools/lint/determinism_lint.py`: 200 C++ and 14 CMake files, 0 findings.
- The diff adds no `determinism-lint: allow` suppression and changes no CMake file.
- **No extension.** The one held pointer the diff adds in engine code, `const Line* l = line_if(c)` in `FiguresSubsystem::cast_out` (`figures.cpp:392`), is held across `name_reign` (which may grow `figures_` and calls `line(`), and is not used after it; the reigning figure is copied first (`:396`). The existing rule `history-member-held-reference` already matches a `Line*` by its type whatever the initializer, so a later use would be caught. The other new references (`const Artifact& art` in `cast_out_of`, `const Figure& x` in `cast_out`) are scoped before any append or growth. No new pattern is worth a rule.

## What was checked

1. **Stream 130** (spec 2, 5.2). `hist.artifacts.cast_out` is appended last to `all_stream_names` (130) and as the ninth key of `ArtifactsSubsystem` (`STREAM_NAMES`, enum `CAST_OUT`), so streams 1 to 129 and the keys of 121 to 129 are unchanged.
   - Ruler: `draw(keys_[CAST_OUT], word(t), word(a), word(c), word(rb.number))` (`artifacts_corrupt.cpp:221`); bearer: `draw(keys_[CAST_OUT], word(t), word(a), word(f), 0)` (`:434`). Both through the direct keyed `draw` at the period year t, as streams 128 and 129, so a period deferred by the Q4 budget gives the same value later.
   - The families are disjoint: `corruption_draws` skips a civilization whose `reign_brief(c).number` is 0 (`:150`), so a ruler's third word is at least 1, and a bearer's is 0.
   - No draw is consumed conditionally in a way that shifts another: every draw is keyed, so a skipped or added draw changes no other value. Stream 130 is drawn only inside `u < p` (rulers) or `u < corrupt_bearer_permille` (bearers), after stream 128 or 129 was drawn and `periods` was set to j, so the keys and the order of streams 128 and 129 are those of 0.31.0.
   - With `cast_max_permille` 0 nothing is inserted into `cast_tested_` and stream 130 is never drawn (I3; the guard is the first operand of each `&&`).
2. **`cast_tested_`** (`artifacts.hpp:383`): `std::set<std::tuple<int64, int64, int64, int64>>` of (family 0 ruler or 1 bearer, artifact, civ or figure, reign number or 0), all ids. It is only inserted into and tested (`insert(...).second`); it is never iterated, so its order cannot reach output. It is inserted into only after a successful draw that the Q4 budget check has let through, so a deferred quiet period does not mark a pair as tested. History has no mid-run resume (P3-04 3.2: a resume reruns `history_stage` from the chronology tables), so the set is rebuilt by the run itself.
3. **The sight chance** (5.2). `ruler_sight` and `bearer_sight` (`:235`, `:248`) are int64 sums through `checked_add`, clamped with `std::clamp` to [0, `cast_max_permille`]; the temper index is guarded to 0..4. `reign_permille` (`figures.cpp:366`) is `max(0, year − start) × 1000` through `checked_mul`, floor-divided by `max(1, generation)`. `Brief::skill` and `slew_might` are plain copies of figure fields. No floating point.
4. **The casting-out** (5.3 to 5.5). `cast_out_of` (`artifacts_corrupt.cpp:292`):
   - Region: the seat's region when c is alive and has a seat, else the home region, as for event 118.
   - Cell: `MonstersSubsystem::height_cell(ctx, region)`, const and without draws (the P5-02 function, already used by pantheon and figures, ties as there). The fallback is `field_place` (the region's seed cell), then the first standing settlement on the cell in ascending id (`ctx.state().settlements()`, a span in id order) and the first open site by ascending id up to `next_site_id() − 1`. Every component is definite.
   - Causes: the open holding's event, `made_event` and `last_corruption`, then `stable_sort` and `unique`. `last_corruption` is set right after each append of a 117 or 118 (`:385`, `:461`), so it is the largest such id by construction.
   - The figure id for an unnamed reign is `next_figure_id()` taken before the append; `FiguresSubsystem::cast_out` refuses unless `name_reign` returns that id. Its preconditions hold at the call: the in-force check of `corrupt_periods` (`:200`) runs before the draw, so no corruption is in force.
   - After a ruler's casting-out `corrupt_periods` returns `true`: the artifact has left c, and `corruption_draws` goes on to the next artifact id. The holding reference taken in `corruption_draws` (`const Holding& h`, `:168`) is read only in the condition before the call that may move the artifact.
   - The Q4 budget: the check before stream 128 or 129 (`:202`, `:420`) covers the one event the period writes, 119 or 117/118, charged to c or `b.civ`.
5. **Faith exposures.** `faith_periods` (`:324`) is unchanged by the diff and has no sight test: **a ruler exposed by faith is never tested for casting out** (fact, as spec 5.1 requires). Its draws are one per period of `corrupt_years` per (relic, realm), and none while a corruption is in force on the reign (`:346`), so at most one corruption per reign and period while the exposure lasts; a new one needs the corruption lifted first (the relic leaving, `lift_corruptions`).
6. **The Butcher term in battles** (L-11, `conflict_war.cpp:175-189`). It runs after the keyed toll spread (`:167-174`) and before the casualty split over allies, so the split takes the raised total. `extra = floor_div(checked_mul(dead_loser, pm), 1000)`; `dead_loser = min(checked_add(dead_loser, extra), max(dead_loser, f_loser))`: capped at the defeated force and never below the dead without the rule. `pm` is 0..1000 by the data schema; 0 skips the block, so the code path and every value are those of 0.31.0. No draw. Only the winning principal's general counts; `corrupted_event` is a `std::map::find`. The cause is pushed and then sorted and made distinct by the existing block (`:245-248`).
7. **The sack term C3** (`conflict_war.cpp:547-557`). `sack_sum` gains `corrupt_ruler_sack_permille` through `checked_add` when x's reign has a warlike corruption in force; `min(1000, …)` as before; the draw key is unchanged. The sack's causes are now always `stable_sort`ed and made unique (the earlier code sorted only when a butcher was added; for one element both are the same).
8. **Spoils C4, C5 and betrayal C6** (`alliances.cpp:1380-1387`, `:744-749`). Integer difference of two per-mille terms; the extra cause goes through `sorted_unique`. In `betrayal`, motive 0 already implies `figures_ != nullptr` (`:732`).
9. **A2 of P5-11 closed.** `try_make` now returns before the kind draw on stream 123 when `cls != STAFF && god == 0 && figures_ == nullptr` (`artifacts.cpp:433`), which is exactly the condition of the former `else` branch's early return. The shipped build always sets figures, so no world byte changes.
10. **A1 of P5-11 closed.** `corrupt_periods` is fatal at j ≥ `FAITH_KEY_OFFSET` (`artifacts_corrupt.cpp:190`), with the spec's message; the comment names 12,000. The spec text (P5-11 6.13, 14) is the spec writer's to correct and is listed in 7 of P5-11a.
11. **The `gift` value** (6.3, `artifacts.cpp:516`): derived from `maker_kind` and `god_camp`, both already fixed at the making; no draw.
12. **Epithets** (6.2). `HistoryView::epithet_events` (`event_catalogue.cpp:1577`) walks the participant rows, which the generic reader returns in primary-key (event, seq) order, so the first match is the smallest id. Arrays are indexed by figure id − 1, which `figure_tables_problem` guarantees dense (it runs before). The data check `figures_epithet_deed_first` keeps the epithet order a data contract.
13. **Report** (8). Text only, integer, no unordered container:
    - the `[artifacts]` summary sort is `stable_sort` on (rank, then for rank 0 the count of events 117 to 119 descending, then holdings descending, then id ascending), a total order;
    - the realm line's chains are built in event order by `find_if` over a vector, so the order is that of each artifact's first event;
    - the full `corrupted:` line merges two id-ascending lists by event id;
    - grouped lines join consecutive events of one year in id order; the artifact span is found from the renderer's link offsets, and `std::string::compare` is called with an offset at most the text's size;
    - the digest's new stats use `std::merge` of two id-ascending vectors, then `lower_bound` and `binary_search` on them.
14. **P3-04 6.9.** Artifacts founds nothing. The corruption loops run over ids 1 to n with n taken first; members are re-read by index after every append and move (`artifact(a).holdings[hi]`). A figure is created only by `name_reign` from `corrupt_reign` or `cast_out`; `wild_place` only reads the settlement span.
15. **No thread, clock, locale, environment variable, pointer order or floating point** in the diff. No `<cmath>`, no `<random>`.

## Advisories

**A1. `spoils_permille_drawn` returns the steady term, not 0, for a realm whose line has no reign** (`figures.cpp:375`; spec 12.1 says "0 with no reign").

- `Reign::temper` defaults to 0 (steady), so with `reign.number == 0` the function returns `temper_spoils_permille[0]`.
- Today it is harmless: its only caller (`alliances.cpp:1383`) subtracts it from `spoils_permille`, which reads the same temper through `tau()` (no corruption in force without a reign), so the sway is 0 and nothing is cited. It would matter to a future caller that reads it alone.
- Fix: return 0 when `l == nullptr || l->reign.number == 0`, as `reign_permille` does. No world change.

**A2. The sight test reads the reign at the pass, not the reign at the period year t.**

- The key (a, c, n) and `q_ruler` use `reign_brief(c)` at the pass, while the draw's year word is the period year t. A period t inside a T3 step can precede the start of a reign that began later in the same step; it is then the new ruler that is tested (and `reign_permille(c, t)` clamps to 0). This is P5-11's own reading for the corruption itself (which also turns the reign at the pass), and it is the same on every platform, since the pass, the reign and t are all integer state.
- No change is needed for determinism. If the spec's as-built revision means "the reign at t", it should say so; otherwise state that the tempted ruler is the one reigning at the pass.

## Not exercised

- **Spoils and betrayal citations (C4 to C6)** occur in no generated world of the integration sweep (fixtures only); they were checked by reading.
- **The seed-cell fallback of 5.3** occurred in no world (integration notes); checked by reading.
- **Faith corruption** occurs in one world of the 52 of the integration sweep (turbulent 512 seed 1) and in none of the sixteen hash cases; no case of `world-hashes.sh` tests it on MSVC. A case with a faith corruption remains a useful addition (P5-11 audit, "Not exercised").
- **MSVC** was not built here; CI's `compare-hashes` covers it.
