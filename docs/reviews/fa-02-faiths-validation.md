# FA-02 faiths: validation (generator 0.36.0, schema 17, history report v17)

Branch `fa/02-faiths`, head d135a30 plus this validation's changes (the case in `tools/ci/world-hashes.sh`, `p0`, `p1` and `p3-worlds.txt`, `cli_history_test.cpp`, this file). Validator: the validation specialist (Sonnet). No library, stage, tuning or other test file changed. Scripts and per-seed results (not in the tree): `~/.cache/the-unmapped/out/fa-02-val/` (`gen.sh`, `analyze.py`, `summ.py`, `AB.jsonl`, `AB/` with the 200 world files and both reports, `V*/` the variant worlds, `hashes/`, `ct/`, `replay/`, `cw-*.txt`, `base35/` the 0.35.0 build). Load on the machine was 5 to 18 for most of the run (a sweep, builds and a second ctest ran side by side), so every `ctest` time below is inflated against a quiet machine.

**Verdict: pass, with findings.** All five Linux presets build and pass `ctest` (97 of 97 each, after the golden files of this commit), the slow suite is 26 of 26, all 17 hash cases are identical across the five presets, the hard invariants hold in all 200 default and 105 variant worlds, the independent reference's `check-world --replay` finds 0 problems in 30 default worlds, the runs are byte-deterministic (two runs, `--threads` 1, 4, 8), and the time over 0.35.0 is below measurement noise. Targets missed (all already known from the calibration, none a defect): `faith_to_overlord` census item 42.5% against 2 to 30%, betrayals of ended alliances 20.5% pooled against 20%, VS6 won-or-truce share 29.8% on B against 30%, and the evil-god share (83.5% of worlds, P5's 90%). No defect of stage logic found.

## 1. Presets and tests

| Preset | Build | `ctest` | Wall | Longest entries (s, machine loaded) |
| --- | --- | --- | --- | --- |
| `linux-gcc-release` | pass | 97/97 (first run 96/97, see F7) | 1169 s | `-vassalage-carried-b` 149, `-vassalage-property-b` 145, `-artifacts-p511a-property-c` 123 |
| `linux-clang-release` | pass | 97/97 | 1082 s | 135, 131, 115 (same three) |
| `linux-gcc-debug` | pass | 97/97 | 5206 s | **`-vassalage-carried-b` 663, `-vassalage-property-b` 619**, `-artifacts-p511a-property-c` 523, `-faiths` 505, `-artifacts-property-b` 491, `-faiths-golden` 486, `-vassalage-golden` 476 |
| `linux-clang-debug` | pass | 97/97 | 5472 s | **`-vassalage-property-b` 682, `-vassalage-carried-b` 679, `-artifacts-p511a-property-c` 610**, `-artifacts-property-b` 579, `-vassalage-fa01a-property-b` 522, `-faiths-golden` 512 |
| `linux-clang-asan` | pass | 97/97 | 2226 s | `-vassalage-carried-b` 265, `-vassalage-property-b` 255, `-artifacts-p511a-property-c` 228 |
| `linux-gcc-release-slow` | | 26/26 (run with `-j 2`, beside the clang-debug run) | 6336 s | `-slow-vassalage` 1361, `-slow-relations` 1013, `-slow-pantheon` 943, `-slow-faiths` 802, `-slow-artifacts` 780, `-slow-alliances` 776 |

Entries over 600 s on the debug presets: `worldgen-tests-vassalage-carried-b` (663 gcc, 679 clang) and `-vassalage-property-b` (619, 682), plus `-artifacts-p511a-property-c` on clang (610). CI's Windows debug is about three times slower than local gcc-debug, so these are about 2,000 s there against the 3,600 s timeout; `-vassalage-carried-b`, `-vassalage-property-b` and `-artifacts-p511a-property-c` should be split before a stage adds tests to them (the same three were the longest at FA-01a). The new `-faiths`, `-faiths-golden` and `-faiths-property-a` are at 400 to 500 s on gcc-debug, which leaves about a factor of three more to the Windows timeout than the vassalage entries need.

## 2. Hashes

`tools/ci/world-hashes.sh local` over `linux-gcc-release`, `-gcc-debug`, `-clang-release`, `-clang-debug`, `-clang-asan`: **all 17 cases identical** (detail lines, world report, both history reports, territory and markers hashes: 6 files per case, 5 of 5 presets). Windows is not available here. `expect` against the recorded files passes 17 of 17 on each of the five presets.

New case `fa-faith-corruption-1024`: `generate --seed 105 --map-size 1024` at default settings. Method: 200 default worlds (seeds 0 to 199) swept; a ruler corrupted through a faith is a kind 117 whose causes hold a kind 107 or 130. Seven worlds have one (80, 102, 105, 107, 113, 146, 198); every one cites a 107, **none a 130** (F4). Seed 105 was chosen because it also holds both a 129 and a 131 and the most faith corruptions: 5 faith corruptions (dark deeds 5, 3, 2, 2, 5: two suppressions, a betrayal, two claims), 12 `cult_hidden`, 2 `faith_changed`, 2 `cult_uncovered`, 10 `artifact_corrupted` in all. Hash: `2ba91ecb7f3db1db4fd3a76ed5be8b31e49909f1bed3e0645e64c285ea70946d`.

Which cases hold kinds 129, 130 and 131 (counts):

| Case | 129 | 130 | 131 |
| --- | --- | --- | --- |
| `fa-faith-corruption-1024` | 12 | 2 | 2 |
| `geo-phrase-512` | 4 | 0 | 2 |
| `hist-dense-1024` | 1 | 0 | 1 |
| `geo-seed-1-1024` | 1 | 0 | 0 |
| the other eleven (`geo-seed-0-512`, `geo-seed-42-512`, `hist-races-elf-orc-1024`, `hist-span-2000-512`, `p5-monsters-high-1024`, the empty and pattern cases) | 0 | 0 | 0 |

Only the new case holds a `faith_changed`, so the cross-compiler comparison now covers 129, 130 and 131 and a faith corruption, which P5-11b's audit asked for.

Recorded from the `linux-gcc-release` results after the comparison: `worldgen/tests/golden/p0-worlds.txt` (8 cases, all moved: the content hash of `game/data`), `p1-worlds.txt` (4, all moved), `p3-worlds.txt` (4 moved, 1 new). Why they moved: generator 0.36.0, schema 17 and the new pantheon data change the `meta` content hash and every history world; no stage logic outside FA-02 changed. Files are sorted in the C locale (`LC_ALL=C sort`), which `cli_golden_test` checks with `std::is_sorted`. Text that counted the cases: `cli_history_test.cpp` (`cases.size() == 16U` is now 17); nothing else counts them (`.github`, CMake and the other tests name cases, not their number).

## 3. Sweep at the shipped values (1024 defaults; A = seeds 0 to 99, B = 100 to 199)

All 200 worlds were generated afresh at this commit with `worldgen-cli generate` (not taken from the calibration's files, though they reproduce them exactly: every number the calibration measured is the same here, which also shows the data of 4317daf is the shipped data). `report --history` at both levels succeeded on all 200 (C++ reader). `fa_02_faiths_reference.py check-world --tuning shipped` (reference reader, invariants of 15 that rows can show, F1 to F8): **0 problems in all 200**.

| Target (14.1) | Bound | A | B | Pooled | Mark |
| --- | --- | --- | --- | --- | --- |
| Wars, median | 22 to 28 each | 25.0 | 25.5 | 25.0 | pass |
| Standing settlements, median | at least 81 | 84.0 | 85.5 | 85.0 | pass |
| T16 per thousand | at most 2 pooled | 2.27 | 1.43 | 1.88 | pass (A alone above 2) |
| M4 living monster at E | at least 85 each | 94 | 100 | | pass |
| M4b lair on a former settlement | average at least 65, neither below 60 | 80 | 84 | 82 | pass |
| Betrayals of ended alliances | at most 20% pooled | 21.6% | 19.5% | 20.5% | **miss by 0.5 point** (F2) |
| Largest bloc, max | at most 620 (soft) | 594 | 613 | | pass |
| `bloc_over_800_years`, max (hard) | 0 | 0 | 0 | | pass |
| CI1 corruptions cited | at least 60% pooled | 82.1% | 76.3% | 78.9% | pass |
| AR8 most figures in a world | at most 320 | 264 | 278 | | pass |
| VS1 worlds with a submission | 40 to 85 | 71 | 71 | | pass |
| VS4 worlds with a bond at E (median bonds) | 25 to 70 (reported) | 62 (1) | 54 (1) | | pass |
| VS6 worlds with a rebellion | 20 to 60 | 34 | 38 | | pass |
| VS6 won or truce, of ended rebellions | 30% to 60% | 39.7% | **29.8%** | 34.8% | B 0.2 point under (F3) |
| PN1 divine acts median (max) | 8 to 25 (at most 60) | 14 (28) | 14 (27) | | pass |
| PN3 a good / neutral / evil god acts, worlds | at least 80 each | 99 / 100 / 85 | 98 / 100 / 82 | | pass (evil B near the floor) |
| Evil gods intervene, share of worlds (P5 9 item 8) | reported against 90% | 85% | 82% | 83.5% | reported, below 90% (F5) |
| PN5 worlds with a champion; champions that fight | reported | 49; 71.8% | 57; 68.5% | 70.1% | reported (P5-08 bounds 30 and 50% hold) |
| PN6 sent monsters, share of the monsters alive at E | reported (P5: at most 20%) | 10.3% | 11.4% | 10.8% | pass |
| Summary lines, median (max) | at most 740 each | 689.5 (819) | 690.5 (810) | | pass |
| Timing | at most +3 s | see 6 | | | pass |
| CU1 followings founded, median; worlds with one | 3; at least 85 each | 3; 96 | 3; 98 | | pass |
| CU2 followings in two or more realms | at least 50% pooled | 95% | 97% | 96% | pass |
| CU3 worlds with a faith | at least 95 each | 96 | 96 | | pass |
| CU4 worlds with a `cult_suppressed` | 55 to 75 each | 56 | 68 | | pass |
| CU5 hidden at a sanctum at E | 10 to 50 each | 16 | 23 | | pass |
| CU6 prophets of founders | at most 70% pooled | 68.5% | 61.4% | 64.9% | pass |
| FU5 followings with 6 or more suppressions | at most 2 per sample | 1 | 1 | | pass |
| FU5 spreads per following, median; max | at most 6; at most 20 | 6; 18 | 6; 18 | | pass |
| FX0 hard invariants 15.1, 15.2 and all of 15 that rows show | no violation | 0 | 0 | | pass (all 200 worlds) |
| FX1 worlds with a 130 | 5% to 40% each | 19 | 22 | | pass |
| FX2 worlds with a 129; open `hidden_in` at E | 25% to 70% each; at least 20% pooled | 38; 31 | 54; 48 | 39.5% | pass |
| FX3 worlds with a 131 | 2% to 20% pooled | 14 | 24 | 19.0% | pass |
| FX4 worlds with a ruler corrupted through a faith | at least 4 of 200 | 1 | 6 | 7 | pass (all by a 107, F4) |
| FX5 worlds with `spreads_by_vassal_link`, `faiths_adopted_overlord`, `faiths_changed_overlord` | each above 0 in at least 1 of 200 | 39, 43, 0 | 43, 41, 3 | 82, 84, 3 | pass |

Census (14.2), worlds of 200, against the bands:

| Item | Band | A | B | Pooled | Mark |
| --- | --- | --- | --- | --- | --- |
| `faith_changed` | 5% to 40% | 19 | 22 | 20.5% | pass |
| `faith_to_overlord` | 2% to 30% | 43 | 42 | 42.5% | **above the band** (F1) |
| `hidden_in_homeland` | 2% to 30% | 15 | 18 | 16.5% | pass |
| `cult_uncovered` | 2% to 20% | 14 | 24 | 19.0% | pass |
| `faith_corruption` | at least 2% | 1 | 6 | 3.5% | pass |
| `hidden_at_end` | 20% to 60% | 31 | 48 | 39.5% | pass |
| `exile_refuge_at_end` | at most 20%, reported | 13 | 21 | 17.0% | pass |

Against 0.35.0, same seeds 0 to 59 (a 0.35.0 build of main 6ee1dc9): wars median 25 / 25, standing 86 / 85.5, a living monster 59 / 58, T16 3.07 / 1.78 per thousand, worlds with a suppression 20 / 34, with a faith 57 / 57, with a submission 41 / 40, evil god acts 52 / 50 (86.7% / 83.3%), largest bloc 567 / 594, betrayals 20.4% / 24.7%, summary median 688.5 / 694 (0.35.0 / 0.36.0). The suppression count moves as intended (CU4); nothing else moves beyond sample noise except the betrayal share (F2).

## 4. Variants (both readers on every world)

| Variant (seeds) | Worlds | Generated, both reports | `check-world` | `bloc_over_800_years` max | bloc max | wars med | summary med (max) | divine acts med (max) | worlds with a 129 / 130 / 131 | hidden at E | M4 | sent alive | most figures |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `--map-size 512` (0 to 19) | 20 | 20/20 | 20/20 pass | 0 | 635 | 15 | 562 (643) | 7 (20) | 5 / 0 / 4 | 4 | 20 | 5.4% | 127 |
| `--monster-pressure high` | 20 | 20/20 | 20/20 pass | 0 | 497 | 21 | 650.5 (786) | 12 (25) | 9 / 3 / 6 | 9 | 20 | 3.6% | 229 |
| `--divine-activity meddling` | 20 | 20/20 | 20/20 pass | 0 | 529 | 22 | 661.5 (789) | 23.5 (44) | 11 / 1 / 7 | 10 | 20 | **22.7%** | 218 |
| `--divine-activity distant` | 20 | 20/20 | 20/20 pass | 0 | 529 | 25.5 | 663.5 (857) | 5.5 (12) | 4 / 0 / 0 | 4 | 19 | 4.5% | 250 |
| `--civs-per-race 4` | 20 | 20/20 | 20/20 pass | 0 | 658 | 95.5 | 958 (1121) | 29 (41) | 19 / 17 / 15 | 16 | 18 | 6.1% | 449 |
| `--map-size 2048` (0 to 4) | 5 | 5/5 | 5/5 pass | 0 | 349 | 64 | 914 (1099) | 27 (38) | 4 / 4 / 2 | 4 | 5 | 5.0% | 353 |

Nothing is out of a hard bound. Reported: `meddling` sent monsters alive at 22.7% of the monsters alive (P5's bound 20%; it was 20.7% at P5-08, a known open item the faith rules do not touch); the summary median of `civs4` (958) and 2048 (914) is above 740, which is a bound of default worlds only. At 512, 3 of 20 worlds hold a following hidden at a sanctum at E and 4 of 20 a hidden presence in a town (P5-08's "no hidden cult at 512 in 20 worlds" is closed; no target). Under `distant` there is no uncovering in 20 worlds (no wrath to bring one).

## 5. Replay and determinism

- `fa_02_faiths_reference.py check-world DB --tuning shipped --replay` on seeds 0 to 14 and 100 to 114 (1024): **30 of 30 worlds, 0 problems** (the whole history replayed in Python and compared table by table, and invariants 3 to 6 replayed). Note: the command's default tuning is `faiths-small`, so a shipped world needs `--tuning shipped` (without it every table differs at row 0; this is how the reference is meant to work, not a defect, but the usage line does not say it).
- Two runs, same bytes: seed 105 and seed 7 at 1024, `--threads 1`, `4`, `8` and a second `8`: 4 identical files each; the seed 105 file equals the sweep's. `generate` has no resume option (resume is covered by `-engine-worlds-resume`, which passes).

## 6. Timing (`generate --seed 0 --map-size 1024`, `linux-gcc-release`, three runs each, machine quiet: load 1.8)

| Build | Wall (s) | User (s) |
| --- | --- | --- |
| 0.35.0 (main 6ee1dc9, built from `git archive`) | 9.59, 10.15, 9.49 | 25.84, 26.01, 25.76 |
| 0.36.0 | 10.82, 9.71, 9.44 | 26.32, 25.42, 25.77 |
| `--threads 1`: 0.35.0 / 0.36.0 | 25.96 / 25.89 | 25.79 / 25.75 |

Difference: noise (about 0.1 s of processor time on the mean); the bound is +3 s. Pass.

## 7. Findings

| # | Finding | Severity |
| --- | --- | --- |
| F1 | Census `faith_to_overlord` 42.5% against a band of 2% to 30% (A 43, B 42 worlds): above its band at the interim values too (calibration note 2). The overlord lean (`overlord_faith_permille` 4000, the cap) is what FX5's `faiths_changed_overlord` (3 of 200) needs; lowering it returns that count to 0. The lead may restate the band or accept FX5's floor of 1 of 200 as the reason. | target miss, not a defect |
| F2 | Betrayals of ended alliances 20.5% pooled against 20% (A 21.6%, B 19.5%); on seeds 0 to 59 the share is 20.4% at 0.35.0 and 24.7% at 0.36.0, so the rise follows from FA-02 (fewer uncoverings mean fewer wrathful acts and fewer ended alliances in the denominator, the calibration's reading; not checked further). | target miss (0.5 point); the lead may restate as FA-01a did |
| F3 | VS6 share of rebellions ending in a win or truce: 39.7% (A), 29.8% (B), 34.8% pooled, against 30% to 60% each; FA-01 measured 55.7% and 41.5%. On seeds 0 to 59 it is 44.4% at 0.35.0 and 43.3% at 0.36.0, so the fall is not FA-02's but older (FA-01a or the artifact stages); B is 0.2 point under the band. | target miss on B (reported) |
| F4 | No world of 200 has a ruler corrupted through a faith by a **130** (`faith_changed`): all seven (FX4: 1 and 6) are corrupted through a 107. The 130 path to corruption (spec 8) is covered by fixtures only. Per the spec's 18 the hash case holds the 107 path, 129, 130 (two events) and 131. | note |
| F5 | Evil gods intervene in 85 and 82 of 100 default worlds (83.5%) against P5's 90% (the lead's guard PN3 of at least 80 each holds, B only just). It was 86.7% (52 of 60) at 0.35.0 on the same seeds against 83.3% (50 of 60) now, so FA-02 is not the cause; the exit-check miss of P5 (89%) is carried. | carried miss |
| F6 | Variants: `meddling` sent monsters alive 22.7% (bound 20%, P5-08's carried item); at `distant` no uncovering in 20 worlds; at `civs4` and 2048 the summary is 958 and 914 lines. None is a bound of those settings. | reported |
| F7 | `worldgen-cli-tests-other` failed on the first `ctest` of `linux-gcc-release` after the hashes were recorded: the golden files had been sorted with the shell's locale order, and `cli_golden_test` checks `std::is_sorted` (C order, `empty-seed-0` before `empty-seed-0-512`). Fixed by `LC_ALL=C sort` before the commit. Test infrastructure only. | fixed |
| F8 | Slow debug entries (`-vassalage-carried-b`, `-vassalage-property-b`, `-artifacts-p511a-property-c` over 600 s locally, about 2,000 s on Windows debug; the new `-faiths` and `-faiths-golden` near 500 s): split before the next stage adds tests to them. | advisory |
| F9 | `fa_02_faiths_reference.py check-world` has the default tuning `faiths-small`; its usage line does not mention that a shipped world needs `--tuning shipped` for `--replay` (a false mismatch at row 0 otherwise). | documentation |

No defect report is filed: nothing failed that is a defect of stage logic.

## 8. Files changed by this validation

`tools/ci/world-hashes.sh` (case `fa-faith-corruption-1024`: seed 105, 1024, defaults), `tools/worldgen-cli/tests/cli_history_test.cpp` (16 cases to 17), `worldgen/tests/golden/p0-worlds.txt`, `p1-worlds.txt`, `p3-worlds.txt`, and this file.
