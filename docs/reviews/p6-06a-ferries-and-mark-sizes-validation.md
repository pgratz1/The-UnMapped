# P6-06a ferry crossings and mark sizes: validation

Generator 0.50.0, schema 27, world report v9. Branch `p6/06a-validation`, base 68e577d2 (spec r2 with the drawing of section 15). Validation specialist (Sonnet), 2026-12-16. Work files: `~/.cache/the-unmapped/out/p6-06a-val/` (`build.sh`, `chain.sh`, `sweep.sh`, `fin.sh`, `an.py` the target script, `id.txt`, `time.txt`, `cw/` the check-world outputs, `ct-*.log`, `world-hashes/` the case texts; worlds deleted). The machine was shared and loaded, so test times are inflated; the generate timings of MS5 were taken with nothing else of mine running.

# Part A. The gate

| Item | What ran | Result |
| --- | --- | --- |
| Builds | five Linux presets, clang first | all five rc 0; no clang-only error this time |
| Hash comparison | `world-hashes.sh local`, five presets | all 22 cases identical across 5 presets, 6 files each |
| Goldens recorded | `p0-worlds.txt` (8 lines), `p1-worlds.txt` (4), `p3-worlds.txt` (10), pinned hashes in `db_determinism_test.cpp` (5) and `stages_pipeline_test.cpp` (2) | legitimate: version, schema 27 and the new meta keys move every file hash, empty worlds included. Only these five files changed in commit c5c7c60c; no other golden touched |
| `expect` | five presets | rc 0 on all, 22 of 22 ok |
| ctest full default | `linux-gcc-release` 169 of 169; `linux-clang-asan` 169 of 169 (the `-other` entries pass after the recording) | pass |
| ctest directed (`ferries\|golden\|partition`) | clang-release, gcc-debug, clang-debug: 21 of 21 each | pass |
| Slow, gcc-release | `-slow-ferries`, `-slow-routes`, `-slow-marks`, `-slow-markers`, `-slow-sites` (5 of 5) | pass |
| Identity | seeds 0 to 99 at 1024 against the 0.49.0 CLI (reports 0.49.0, schema 26; p6-06 build and data), `hash --detail` | only `file`, `table meta` and `table land_mark` differ (corrected by the lead: the `schema` line hashes the DDL, which did not change; checked on the sample world); `table road` identical in 100 of 100; `table land_mark` differs in 100 of 100 |
| Reference | `p6_06a_ferries_reference.py check-world` (`--tuning shipped`, cli = this build) on shipped seeds 0 to 19 at 1024; ferry root seed 57 at 1024, seeds 251 and 321 at 512 | 0 differences, rc 0, all 23 worlds (seed 57: 232 road rows, 651 marks) |
| Not run | CI, gdext and viewer checks, Windows, `-ferries-golden` was in the full suite; `golden --check` of the reference (0.49.0 inputs gone) |  |

# Part B. Targets (A = seeds 0 to 99, B = 100 to 199, 1024; X = 2048 seeds 0 to 9)

| # | Bound | Measured | Verdict |
| --- | --- | --- | --- |
| FE1 | no ferry, no tier 0; road table identical to 0.49.0 | A and B: no trace-0 or trace-4 row, `ferries = 0` in all 200; X: none in 10; `table road` identical to 0.49.0 on seeds 0 to 99 | pass |
| FE2 | seed 57 roads 7, 12, 20, 23 trace 4; check-world clean | roads 7, 12, 20, 23 are trace 4 (434, 374, 359, 57 cells); `roads_by_trace = 0/17/2/1/4`, `ferries = 4`, `ferry_cells = 27`; check-world 0 differences. Seed 251: roads 9, 13, 15 trace 4; seed 321: road 8 | pass |
| MS1 | pooled, no raid radius above 35% of M6 marks | A 28.0% (radius 4), B 29.3%, pooled 28.6% of 11,823; 0.49.0 on A: 47.8% at radius 3 (histogram 0.49.0: 3:2960, 4:784, 5:2241, 7:51, 8:13, 9:140, 10:9; 0.50.0 A: 1:41, 2:601, 3:1265, 4:1735, 5:1221, 6:544, 7:361, 8:304, 9:73, 10:22, 11:8, 12:23) | pass |
| MS2 | every world with at least 10 M6 marks shows at least 3 distinct radii | A 100 of 100 worlds qualify, B 99 of 100, no world below 3; poorest: seed 25 (A) 4 distinct in 25 marks and seed 144 (B) 4 distinct in 27 marks. Seed 142 has only 3 M6 marks (below the floor's 10). At 0.49.0, 15 of 100 worlds on A had fewer than 3 (seeds 25 and 69 had one radius) | pass |
| MS3 | pooled, no refuge radius above 50% | M9 marks A 94, B 91; largest share 27.7% and 28.6%, pooled about 28% (radius 11); 0.49.0 A: 84.0% at radius 9 | pass |
| MS4 | LM4 median covered at most 150; LM5 `at_max_permille` at most 300 pooled | covered median A 77.0 (max 191), B 75.5 (max 178), against 0.49.0 A 76.5: change +0.5; X median 57.5. `at_max` median A 38.5, B 39.0, mean 43.4 and 49.7 (max 121 and 265 in single worlds), 0.49.0 A mean 42.8 | pass |
| MS5 | seed 0 at 1024 within 0.49.0 + 0.1 s | user s, three runs each, old 25.62, 25.60, 25.60; new 25.56, 25.60, 25.58 | pass (no cost) |

Worlds with no refuge mark (kind 7 of any source): A 35 (seeds 0, 1, 6, 7, 14, 15, 16, 17, 21, 24, 25, 26, 27, 28, 31, 37, 38, 41, 43, 47, 53, 55, 56, 59, 64, 65, 70, 71, 74, 77, 79, 87, 88, 95, 99), B 35 (100, 107, 108, 109, 110, 113, 117, 121, 122, 124, 125, 128, 133, 136, 138, 140, 142, 144, 149, 150, 151, 155, 158, 162, 165, 168, 171, 180, 185, 186, 189, 192, 193, 195, 197), X 4 of 10. The same 35 worlds on A as at 0.49.0 (the sources did not move). Worlds without an M9 mark (hidden refuge): A 41, B 51. A cut-off on refuges is not a target of this stage.

# Part C. Timings of the longest entries (4 jobs, under load)

`linux-gcc-release`: `-spellbooks-property-b` 199 s, `-spellbooks-property-a` 176 s, `-prizes-property-a` 174 s, `-orders-fa04a-property-a` 173 s. `linux-clang-asan`: `-spellbooks-property-b` 393 s, `-spellbooks-property-a` 352 s, `-routes-property-a` 349 s, `-prizes-property-a` 339 s. Slow entries, 2 jobs: `-slow-routes` 1052 s, `-slow-markers` 465 s, `-slow-sites` 208 s, `-slow-marks` 193 s (`-slow-ferries` also passed). Default 1024 world: 25.6 s of processor time, unchanged.

# Part D. Hash cases

Every case with history now holds a changed `table land_mark` line (radii and strengths move, e.g. `p6-marks-1024` 435a3077..., `fa-orders-exile-1024` 7b4bd799...), and `expect` against the markers and territory goldens passes on all five presets. No case holds a ferry: `p6-sea-1024` has `ferries = 0` with `roads_by_trace = 0/20/4/0/0` and `p6-bridge-1024` has `0/21/2/1/0`, since ferries need non-shipped tuning. Per the task, no case was added. A ferry is covered only by the unit tests, the ferry-root references and the `-ferries*` entries.

# Part E. Findings

- F1: none blocking. No hash mismatch, no clang-only build error, no defect.
- F2 (note): no shipped world makes a ferry (0 of 210), so the ferry rule is dormant in production data and covered only on the ferry root; the cross-compiler hash cases have no trace-4 road.
- F3 (note): 35 of 100 worlds on each set have no refuge mark, as at 0.49.0.
- F4 (note): B seed 142 has 3 M6 marks, so MS2's floor does not apply to it.
- F5 (note): B seed worlds reach `at_max_permille` 265 in one world (bound 300 is pooled; pooled mean about 46).
