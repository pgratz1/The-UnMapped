# FA-03a guild follow-ups: determinism audit

Stage: FA-03a (spec `docs/specs/fa-03a-guild-followups.md` r1), generator 0.38.0, schema 18 unchanged, report v19.
Branch `fa/03a-guild-followups` at `aa480ed4`, diff `main...HEAD` over `worldgen/include`, `worldgen/src`,
`tools/worldgen-cli`, `tools/lint` and `game/data` (tests not reviewed).

**Verdict: PASS.** No blocking findings; five advisories.

## What was checked

| Area | Where | Result |
| --- | --- | --- |
| Stream 151 `hist.guilds.record_year` | `guilds.cpp` `record_years` (called once from `prepare`, guarded by `prepared_`) | Key (s, 0, 0) at year Y_open(s) via `history::draw(key, word(y_open), word(s), 0, 0)`, the same hash composition as `StepContext::draw` (year as w0). One draw per kind per world; s distinct, so keys are unique. A pure function of seed, s, E and data, so a resumed run (which replays history from the start) gets the same values. |
| Record-year arithmetic | `record_years` | All int64: `checked_mul(E, permille) div 1000`, `checked_mul(width, span_permille) div 1000` (multiply before divide, as in spec 1.2; at most 12,000 x 1,000). `width` is clamped at 0 and `y_from <= y_to`, so the modulus `n >= 1`; `u % n` is on uint64. No division by zero and no negative modulus. |
| Stream 152 `hist.guilds.return` | `returns()` | Key (g, c, 0) at the step year. It runs only in T4 and Q4 (`run` returns before `returns` in T6), and once per `pending_` entry per step. A newly appended entry cannot draw in the year of its 134 (`event_year(driven) >= y` and the bar). Its key does not collide with stream 150 (a different stream key). The budget is checked before the draw. |
| Sequential generator | whole diff | None; every draw is keyed. |
| Unordered containers | whole diff | None. `pending_`, `occasions` (`foundings`), `first_move` (digest), `other_houses`, `seen` (data check) and `returned` (G10) are `std::map`/`std::set`. `returns()` iterates a vector copy of `pending_` in ascending (g, c) and erases from the map, so no iterator is invalidated. |
| Occasion search | `GuildsSubsystem::occasion` | The binary search is on `event_year`; the engine enforces non-decreasing years (W2/W3 in `append_event`). The scan runs downward from the last id and returns the first match, which is the largest qualifying id. `event_participants` order is irrelevant (membership test). No draw. C_occ keeps C's ascending order before the weighted draw on stream 144. |
| Integer math | `chance_ppm`, drive, Q4 | `drive_ppm (<=1e6) x factor (<=4000)` uses `checked_mul`, then divides by 1000 and is capped at 1e6. Q4 `min(1e6, checked_mul(p, L))`: at most 1.2e10. In `chance_ppm`, `checked_mul(p, 2^32)` is at most about 4.3e15 and is capped at ONE. The return chance uses `over_step` (`checked_mul`, capped at 1000). No floating point. |
| References across appends (P3-04 6.9) | `found`, `returns`, `driving_out`, `house_moves` | Only `defs_` entries (immutable after load) and the `State&` object are held. Settlements are re-fetched by id. `guilds_` is a map that is never erased. The lint `history-held-reference` is clean. |
| Kind 134 participants | `driving_out` | Settlement participants are appended in ascending id order (`towns` from the `chapters_` lower-bound walk), after roles 1 and 2. |
| Causes of 132 | `found` | Ids are sorted, deduplicated and have zeros removed (`stable_sort` on int64). |
| House town (1.5) | `house_moves` `choose` | Input sets are in ascending settlement id. A strict `>` means ties go to the lowest id. No draw. |
| Names (1.6) | `guilds_names.cpp` `holds_of` | ASCII range tests and the project's `lower`; no locale. |
| Reader checks G10, G11, G13 | `guild_checks.cpp` | There is one function, `guild_tables_problem`, used by both readers, so the first error is the same. G13 runs after the G9 to G12 loop, in event id order. G11 compares the sorted town list with the participants. The value ranges for `occasion`, `band` and `how` 5 are added. |
| Report v19 | `history_report.cpp`, `digest.cpp` | The 4.3 end-chapter grouping walks `listed` in index order within one year, with a `taken` mask, so it is order-stable. `guild_pinned` uses fixed walks in ascending id and a `std::map` for the first 135 per guild. The title lower-casing is ASCII. The stats come from rows only. |
| Data | `kinds_guilds.cpp`, `guilds.toml`, `report.toml` | Optional integer fields; the checks are ordered. |
| Lint | `tools/lint/determinism_lint.py` | `--self-test` passed (25 snippets). The scan of 211 C++ and 14 CMake files gave 0 findings. No new lint rule was needed. |
| Cross-compiler spot check | own worktree at `aa480ed4` | `linux-gcc-release` and `linux-clang-debug` ran seeds 1, 2 and 3 at 512. `hash` was identical (316a37e1..., a677d39f..., ad0f5fc5...), and the full history reports were identical byte for byte. These seeds have occasions (classes 1, 2, 4 and 7) and record founders, but no driving-out or return, so streams 150 and 152 were not exercised here. |

## Blocking findings

None.

## Advisories

- **A1.** `guilds.cpp:56` defines a local `chance_ppm`. It is a copy of `chance_scaled(u, p, 1000000)` in `peoples.cpp:82` and `monsters_deep.cpp:47`, and the formula is identical today. Spec 1.4 says it *is* the project's function. A later edit to one copy could silently diverge. Suggestion: move `chance_scaled`, `chance_pm` and `chance_ppm` into one shared history header.
- **A2.** The cross-compiler hash cases (`world-hashes.sh`) and my seeds 1 to 3 hold no `guild_driven_out` and no return, so streams 150 and 152 at per-million scale are not exercised across compilers. Suggestion: find a seed at 512 or 1024 with a 134 and a 133 `how` 5. Record it in a hash case at the next case-list change, or confirm that one of the seventeen existing cases already contains one.
- **A3.** `occasion()` (`guilds.cpp:411`) is called for every realm in C at a fit-8 founding. Each scan walks up to `occasion_years` worth of events and allocates a participant vector per candidate event. The output is deterministic, but the cost grows with the event density. Suggestion: an early `continue` on the kind id before `event_participants`, which is already done for non-class kinds. If profiling shows a cost, cache per step.
- **A4.** `guild_returns_by_other` in `digest.cpp` indexes `events_[i]` with `i = d.row.id`, which assumes dense ids 1..n with `events_[id-1]`. The readers guarantee this today (other digest code uses the same assumption), but it is unchecked at this site. The scan is O(n) for each 134.
- **A5.** In G13 (`guild_checks.cpp:523`), `side` stays -1 when no `guild_kind` row matches. `guild_band` then gives 1 for fit 0, and the error message would name the band rather than the missing row. Earlier G checks already require the row, so this cannot happen in a valid file. It only affects which error text a corrupt file gets, and that text is still the same in both readers.

## Process

My builds and the generated worlds were made in a detached worktree under `~/.cache/the-unmapped/wt/fa-03a-audit`, which has since been removed together with its build tree. Logs are in `~/.cache/the-unmapped/out/fa-03a-audit/`. Nothing in the stage worktree was changed except this file.
