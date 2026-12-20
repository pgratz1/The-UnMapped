# P6-08c kit character, faerie veil, sliver rule: validation

Validation specialist (Sonnet 5.5), 2026-12-20. Branch `p6/08c-kit-character`, head 74cc79c2, generator 0.56.0, schema 32. Measurements only (no builds, no suites): binary `linux-gcc-release` of the p6-08c build tree, data root the worktree's `game/data`. Work files: `~/.cache/the-unmapped/out/p6-08c/val2/` (worlds `w/w<seed>.db`, `censusA.txt`, `censusB.txt`, `extras/`, `run.sh`, `extras.py`).

## Lead's gate results (on 8ece23e7 unless noted)

- builds: five Linux presets, no warnings as errors; full default suite linux-gcc-release 209/209 (2,994 s, with the viewer and terrain checks); linux-clang-asan 203/204, the one failure `worldgen-tests-plans-p608c-golden` (std::clamp with r_max below r_min in hand grid c21, fixed in 74cc79c2); plans/golden/partition entries: linux-clang-release 38/38, linux-gcc-debug and linux-clang-debug 37/38 (same failure); slow plans entries 2/3 (the retired P6-08 2048 scan, fixed in 74cc79c2); `world-hashes.sh local` 23 cases identical over five presets; `expect` 23 ok; lint 0 findings.
- rerun at 74cc79c2 (lead): the plans, golden and partition entries pass on all five Linux presets (38/38 each), the three slow plans entries pass, `world-hashes.sh local` gives 23 cases identical over five presets, `expect` 23 ok, lint 0 findings. The full sanitizer suite was not rerun for the one-line change.

## Measurements

| # | Check | Result |
|---|---|---|
| 1 | 200 default worlds at 1024 (seeds 0 to 199) generated | all rc 0 |
| 1 | `check-world --tuning shipped --cli`, seeds 20 to 39 | 0 differences on 20 of 20 (each "0 failures, 0 notes") |
| 3 | Identity against 0.55.0 (seeds 0, 1, 2; 0.55.0 binary from the p6-08b tree, `--version` 0.55.0) | only `file`, `schema`, `table meta`, `table plan_kit`, `table site_plan`, `table plan_part` differ, on all three seeds |
| 6 | Seed 5 at 512, `--threads 1` and `--threads 6` | identical file hash (827ab595...fb5d5) |

### Census (reference `--056 census --tuning shipped`; A = seeds 0 to 99, B = 100 to 199)

| Target | A | B | Bound |
|---|---|---|---|
| PN1 invariants / PC-inv 16 to 27 | 0 / 0 | 0 / 0 | 0 |
| **PC12** towns and cities with no dwelling | 0 | 0 | 0 hard |
| **PC15** cities and fortresses without 11/27/30 | 0 | 0 | 0 hard |
| **PC22** towns without 11/27/31 | 0 of 4531 | 0 of 4719 | 0 hard |
| **PC27** plans with sliver 5 | 0 | 0 | 0 hard |
| **PC29** links missing (the PC19 (r5) line; no separate PC29 line printed, PC-inv holds invariant 29) | 0 | 0 | 0 hard |
| PC19 fill below 250 and sliver not 5 | 0 | 0 | 0 |
| PN5 seats placed / landmarks unplaced | 99.91% / 0.59% | 100% / 0.43% | 99% / 2% |
| PN11 three tables median / max | 176 / 291 KB | 184 / 283 KB | 256 / 400 KB |
| PC16 by the square (governing alone) | 88.5% (97.4%) | 88.3% (97.2%) | 90% (open) |
| PC23 fortresses with a guild hall | 99.8% | 100% | 99.5% |
| PC21 poorest largest plan | seed 48 settlement 73: square 1, civic uses 2, dwellings 8 | seed 139 settlement 80: 1, 3, 35 | 3, 20 |
| PC28 as worded (cx^2 + cy^2 > 80^2, all plans) | 4.14% | 3.89% | 1% (R-16) |
| **PC28 restated: sliver 1 to 4 and centre moved more than 81 m, share of all non-empty plans** | 59 of 11,180 = 0.53% | 48 of 11,246 = 0.43% | 1%; pooled 107 of 22,426 = 0.48% |
| **Dwarven mountain holds gate-only (form 2), kinds 3 to 5** | 524/732 = 71.6% | 543/780 = 69.6% | 65 to 85%; pooled 1067/1512 = 70.6% |
| standing dwarven fortresses without a square | 0 of 699 | 0 of 729 | |

### Plans by ladder step and founder kit

| Step | A | B | Pooled by race |
|---|---|---|---|
| 1 moved | 96 | 74 | dwarf 81, goblin 60, faerie 15, orc 11, elf 2, human 1 |
| 2 steep | 9 | 12 | goblin 9, orc 6, faerie 4, elf 1, human 1 |
| 3 old ruin, 4 floor shape, 5 failed | 0 | 0 | none |

Needle-capped 21 / 16; guild_hall_unplaced 3 / 0. The eight named plans of 10.16 keep their steps (32/123 steep 80 m, 40/67 moved 160 m, 53/27 moved 159 m, 58/132 moved 96 m, 85/21 steep 15 m, 108/96 moved 128 m, 126/99 steep 96 m, 146/116 moved 144 m).

### Cost

| | 0.56.0 | 0.55.0 |
|---|---|---|
| Seed 0 at 1024, user + sys CPU | 31.0 s (30.85 + 0.16), 13.9 s wall | 27.2 s (27.04 + 0.18), 12.7 s wall |
| World file | 7,225,344 bytes | 7,196,672 bytes (+28,672) |
| Peak memory | 160,868 KB | 159,140 KB |

The three plan tables' size at seed 0 is not in the report; the census gives median 176 / 184 KB over the samples. The two timings were taken one after the other on a machine that was otherwise busy, so the 3.8 s difference is not a measured cost of the stage (the lead's figure for seed 0 is 28.0 s).

### Seed 3 at 2048

Generate rc 0, `report --db` rc 0, 128.65 s user + 1.14 s sys (61.2 s wall). `[plans]` counters: sliver_moved 3, sliver_steep 0, sliver_ruin 0, sliver_forced 0, sliver_failed 0; gov_missed 0, great_missed 0, shop_missed 0, floor_missed 0.

## Findings

1. PC28 as worded (cx^2 + cy^2 > 80^2) stays at 4.14% (A) and 3.89% (B) against 1%. This is R-16 of the integration notes; the restated form the lead gave is 0.53% and 0.43%, inside the bound.
2. Ladder steps 3 (old ruin) and 4 (floor shape) and failed plans do not occur in 200 default worlds, and step 2 (steep) only 21 times; those steps are covered by the hand grids only. Seed 3 at 2048 also shows 3 moved and none of the rest.
3. PC16 (seats and governing houses by the square) is 88.5% and 88.3% against the open 90%; governing houses alone are 97.4% and 97.2%.
4. PC21's poorest largest plan in A is seed 48 settlement 73 (square 1, civic uses 2, dwellings 8), below the 3 and 20 of the bound on both counts; in B seed 139 settlement 80 has 3 civic uses and 35 dwellings.
5. PC15's "governed from a seat or old seat" is 19.6% and 19.9% of cities and fortresses (reported, no bound).
6. Seed 0 costs 3.8 s more processor time than at 0.55.0 in this run (see the note on timing); not a confirmed regression. Lead's follow-up: the difference is the build, not the generator. The 0.56.0 tree used here was configured with the Godot extension on, which builds `worldgen` position independent; a 0.56.0 build without the extension takes 27.03 s against 27.00 s for 0.55.0, back to back on a quiet machine (identical world file), so PN12 holds (+0.03 s against 1.0 s). The same position-independent build takes 30.6 s up to the `rock` stage, before `plans` runs.

## What was not run

Builds, ctest, the slow suites, `world-hashes.sh`, viewer and terrain checks (the lead's); seeds 0 to 19 of `check-world` (the engineer's); a 0.55.0 census; a PC29 line of its own (read from invariant 29 and the PC19 (r5) hard zero); any look at pictures.
