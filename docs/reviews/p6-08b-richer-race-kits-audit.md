# P6-08b richer race kits (frame rules, part [B]): determinism audit

Auditor: determinism-auditor. Change: `38efc532..aaeb20d9` on `p6/08b-race-kits` (generator 0.55.0, schema 31), scope `worldgen/src`, `worldgen/include`, `tools/worldgen-cli`, `game/data`, `tools/lint`. Spec `docs/specs/p6-08b-richer-race-kits.md` sections 2 to 9, 12 to 18; integration readings R-1 to R-11 (`docs/reviews/p6-08b-integration-notes.md`).

## Verdict

**Pass.** No blocking finding. Five advisories. Of the last audit's advisories, A1 and A2 are closed, and A4 is closed in form only (advisory A1 below).

## What was checked

- **Floating point and platform maths.** None in the new code (`plans_access.cpp`, and the changes to `plans.cpp`, `plans_frame.cpp`, `plans_parts.cpp`, `plan_checks.cpp`, `plans_internal.hpp`, `kinds_plans.cpp`, `plan_index.cpp`, `plans_report.cpp`). The lint scan finds nothing.
- **Integer ranges.** `plan_fill`: area2 ≤ 16 × 400² at the extreme tuning (r_max 200, ray_cap 2000), × 10⁶ ≈ 2.6 × 10¹², which fits in int64. In the writer's `plan_within`, 4c² ≤ 4 × (7.2 × 10⁵)² and n²·l2 with n ≤ 28 also fit. In lot interpolation, `ab.x × l × lot_w` is at most a few 10⁵. Every division or modulo by `/` or `%` in the new code has a numerator that cannot be negative: sizes, `(sp - a)/2` under `max(0, ·)`, `m/2`, `(width+1)/2`, `r_k × rho / 1000`, the share counts, `16 / sectors` (sectors is 0, 4 or 8 by `plans_values`, and 0 returns first), `plan_mod(..)/w`, `len / lot_w`, and `run_len / lot_run_max` (range 1 to 32). Every negative midpoint and interpolation goes through `plan_rnd` or `plan_div` (access and tunnel midpoints, `f_at`, the lot row midpoint, `lot_quads`).
- **Choices and sort orders.** `sort_slots` breaks ties on a unique candidate index, the access pairs on (d², edge, piece, sample), which is unique, the tunnel pairs on (d², edge, target), also unique, and the sector remainders with a stable sort on a strict weak order. Recentring takes a strict `>` over candidates in index order, so C0 and then the smaller index win ties (spec 4.1 (3)). The gates' and harbours' sorts are unchanged and stable.
- **Row order of the new parts.** Streets, then access lanes (in placement order), bridges (rebuilt from the final streets), plots (`plot_seq` is checked and the stage fails if it is out of step), districts, quays and landings, tunnels (placement order) and lot rows (street, chord, side, l). Every one of these orders is fixed by the code, not by any container.
- **Threads.** `Builder` is per plan and holds only const references to `PlanInputs` and `PlanPrepass`. The only `static` objects are the two field tables, which are thread-safe magic statics. Recentring reads the pre-pass anchors (`neighbours_`) and its own rays, never another plan's result. The wider neighbour filter, 2 × (Rcap + max(48, `centre_max_m`)) + gap, covers every point that `allowed` can test. Since |c| ≤ max(48, `centre_max_m`), we have |m − O_t|² − |m − O_s|² ≥ d(d − 2R), so it is exact. Recentring saves and restores everything that `entries()` and `rays()` write (c, gates, k0, wk, r, v, rays_cut).
- **Caches.** Street samples are bucketed in 16 m cells about C. Queries use the quadrilateral's bounding box (margin 0 for street-clear; 8 + `front_m` for fronting, which is enough since street widths are at most 12, `plan_kit.street` ≤ 12). Out-of-grid samples and queries clamp to the same edge buckets. The buckets are rebuilt after the 5.5 cut (`index_streets`), and the grid streets and lanes are added as they are laid. So the cached answer equals the scan over all samples.
- **Uninitialised data.** Every new struct (`Slot`, `LotRow`, `StreetSample`, the `Pair` locals, `Plot::centre/axis/side`, `PlanKitRow` columns) has member initialisers. No struct bytes are hashed.
- **Reader checks.** PL7 recomputes the stage (`derive_plans(in, 1)`) and compares all nine counters, so the writer's `reach_counts` is checked by the same code. `kit_canonical` range-checks every kit field and runs `plan_kit_values_problem` before PL7, so a hand-edited `civic` value cannot index `civic_m` out of range. A1: `tuning_bad` gives `meta differs` before PL7, so no `std::clamp` sees `r_min` > `r_max`. A2: `split_runs` returns early for a closed line of under two samples (`plans_frame.cpp` 87).
- **Data.** The new fields are optional, and absent fields take their documented defaults. `centre_step_m` ≤ `centre_max_m` is a new order check, so the recentring loop always ends.

## Advisories

**A1. A4 is closed in form, not in source.** `plan_inputs_from` (`worldgen/src/derive/plans.cpp` 895 to 906) formats `context.history_params().span` as text and parses it through `plans_end_year`. It never reads the meta key `history_end_year`, while `PlanIndex::load` (`plan_index.cpp` 194 to 201) does. So the two sources are still param `history_span` and meta `history_end_year`. They agree only because the world reader refuses a file where they differ (R-9), which also makes PL0 unreachable from a file. This is safe today. Fix (optional): have the stage read the meta key the history stage wrote, if `StageContext` exposes it, or record in the spec that R-9's reader check is the guarantee.

**A2. Out-of-range meta tuning is used before PL6 rejects it.** `plans_tuning_from_meta` stores out-of-range values and only flags them. PL2 and PL3 then use `in.tuning.decay_years` and `2 * in.tuning.r_max[3] + 256` (`plan_checks.cpp` 120, 138). With a hand-edited `plans.r_max_city` near INT64_MAX, that expression is signed overflow, which is UB (UBSan on `linux-clang-asan`), before PL6 says `meta differs`. Only crafted files can reach this. Fix: return `meta differs` for `w.meta.tuning_bad` right after the PL0 end-year test, or have `plans_tuning_from_meta` reject out-of-range values as a bad key.

**A3. `in_plan` adds before it checks.** `plan_checks.cpp` 207 to 215 computes `first + ref - 1` before testing `ref`. A stored `ref` near INT64_MAX overflows (UB) on a crafted file. Fix: test `ref < 1 || ref > static_cast<std::int64_t>(parts.size())` first.

**A4. An access lane can lose its plot's seq.** `seq_of_owner` (`plans_parts.cpp` 752 to 759, in `Builder::build`) returns 0 when the owner is no longer in `plots_`. `landmarks_b` (`plans_access.cpp` 936 to 959) removes the square when a seat takes its place. If that square had been placed by floor step (iii) or (iv) with an access lane, the lane would be written with ref 0 and PL5 would refuse the world. Today this cannot happen. A floor square from steps (ii) to (iv) exists only when step (i) failed at C with side 6. `square_fits` is monotone in the side at a fixed centre and axis: the built region is star-shaped about C, and a larger square holds the smaller one's raster and 1 m points. Marks only accumulate between the two tests. So the seat at C fails too, and the square is put back. Fix (hardening): drop the access lane of a removed plot, or make `seq_of_owner` throw `FatalError` when the owner is missing.

**A5. Coverage gaps.** I did not build MSVC locally. Narrowing (C4244) and the Windows bytes rest on CI scope `stage` (`windows-msvc-release` and `compare-hashes`). I did not compare the debug and asan presets. That is validation's `world-hashes.sh local`.

## Lint

`python3 -B tools/lint/determinism_lint.py --self-test`: passed, 27 snippet files, 0 failures. Scan: 303 C++ files, 18 CMake files, 0 findings. I found no new pattern worth a rule. The one candidate (adding before a bound check on a stored ref) is reader hygiene, not an output-path construct. No lint change.

## Runs

Build trees `~/.cache/the-unmapped/build/p6-08b-audit/linux-gcc-release` and `linux-clang-release`, from the worktree at `aaeb20d9` with a clean `git status`. Logs and worlds are in `~/.cache/the-unmapped/out/p6-08b/audit/`.

| World | GCC `--threads 1` / `3` / `6` | Clang `--threads 4` |
| --- | --- | --- |
| seed 3, 512 | `hash --detail` identical; file `23e636da…7e85` all three | identical to GCC |
| seed 4, 1024 | `hash --detail` identical; file `fedd827a…d597` all three | identical to GCC |
