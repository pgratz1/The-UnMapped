# FA-04 knightly orders: validation

Generator 0.39.0, schema 19, report v20, 141 event kinds, 158 streams. Branch `fa/04-knightly-orders`. **Validation ran on the merged head**: `fa/04-viewer` (commit `0bf75008`, the fix for `stats_.by_charge[x.charge]` writing past a six-entry array for charge 6, which aborted with assertions on, seeds 270 and 43 at 512) was merged at `ae2d2584` after the first release sweeps and the replay had started; the lead's ruling is that world bytes do not change. Checked after the rebuild: seeds 0 and 60 at 1024 give the same event, order-event, figure and war counts and `orders_by_charge` as the pre-merge sweep rows. Every debug, asan and slow run below, and the 19-case hash comparison, are on the merged head. Scripts, raw rows and logs: `~/.cache/the-unmapped/out/fa-04-val/` (`vsweep.py`, `summ.py`, `gsumm.py`, `score.py`, `A.jsonl`, `B.jsonl`, `v*.jsonl`, `replay.log`, `wh/`, `*.ctest3.log`).

**Verdict: pass, with three reported misses** (betrayals 23.7% against 20%, the hash case lacks four of the wanted items, turbulent worlds exceed 150 order events). No defect against the stage logic.

## 1. Presets and tests

The first `ctest` (gcc-release, before the hash files were recorded) failed only where expected: `worldgen-tests-other` (the five `empty-*` no-data hashes and `stages_pipeline_test.cpp` lines 496 and 509), `worldgen-cli-tests-other` (`p0-worlds.txt`) and, after my edit of the case count, `worldgen-cli-tests-engine` (`cli_history_test.cpp` still built with 18). No other failure. The other presets were then run once, after recording (the pre-record run adds nothing).

| Preset | ctest after recording | Time (loaded) | `world-hashes.sh expect` | Assertion abort |
| --- | --- | --- | --- | --- |
| linux-gcc-release | 117 of 117 | 1,223 s | 19 of 19 ok | n/a |
| linux-clang-release | 117 of 117 | 1,301 s | ok | n/a |
| linux-gcc-debug | 117 of 117 | 5,746 s | ok | none in any log |
| linux-clang-debug | 117 of 117 | 6,195 s | ok | none |
| linux-clang-asan | 117 of 117 | 2,552 s | ok | none |
| `ctest -L slow` (gcc-release) | 34 of 34 | 3,630 s; slowest `-slow-relations` 850 s, `-slow-pantheon` 799 s, `-slow-faiths` 786 s | | none |
| determinism lint | self-test 25 snippets, 0 failures; scan 217 C++ and 14 CMake files, 0 findings | | | |

No test aborted with an assertion in orders code on the debug and asan presets (grep of every log for `Assertion` and `abort`: none). The one gcc-release run with `-j 4` while a second agent built a viewer: times are loaded times.

## 2. Cross-compiler hash case `fa-orders-exile-1024` (the nineteenth)

Scan of default 1024 seeds 0 to 299 (the 0.39.0 sweep rows for 0 to 199, then fresh worlds for 200 to 299 and the top candidates of 0 to 199, regenerated for the wild-seat and subkind columns). Items scored: record 0, fit 0, fit 1 or 2, 139 outcome 1, 139 outcome 0, 138 outcome 0, 140, 141, 137, a hunt order (subkind 6), subkind 4 or 5, a wild seat.

**Seed 60** (score 10 of 12; seed 249 also scores 10, missing 139 outcome 0 and a wild seat; seed 59 scores 10, missing 139 outcome 0 and a 141). `world-hashes.sh` takes `--seed 60 --map-size 1024`. The world holds: seven 136 (record 0 all; fit 0 and fit 1; charges border 3, holy 1, relic 1, hunt 2), 28 137, four 138 (outcome 0; `how` 0 rebuilt and `how` 1 taken by another realm), one 139 (outcome 0), three 140 (fit 1), two 141 of a holy order, orders at the end: keeps watch 1 (relic), serving 6.

**Missing, and why** (finding F1): no seed holds both record 0 and record 1, because the record founding exists only in a world that founded no other order (spec 4.4; 5% of worlds are record-only: seeds 27, 43, 53, 74, 95, 122, 124, 133, 135, 173 in 0 to 199). No seed of 300 holds a 139 of both outcomes with the other items; none of the best holds a wild seat (7 and 11 worlds of 100 have one) or an order in exile at the end together with the rest. The name `exile` is therefore not earned by this case; the comment in `world-hashes.sh` states the gaps. The exile and record paths stay covered by the fixtures and the replay only. If the lead wants them in the cross-compiler comparison, a twentieth case (a record-only seed such as 27) is the cheap fix.

Compare: `world-hashes.sh generate` on the five presets, then `compare`: **OK, all 19 cases identical across 5 presets** (detail lines, world report, both history reports, territory and markers hashes; 6 files each). Recorded afterwards from that output: `p0-worlds.txt` (8), `p1-worlds.txt` (4), `p3-worlds.txt` (7, with the new case), and the no-data hashes of `db_determinism_test.cpp` (5 `empty-*`) and `stages_pipeline_test.cpp` (lines 496 and 509; values the C++ gives, as the integration notes list them; they are not in the compared output, and then passed on all five presets). Counts changed: `tools/worldgen-cli/tests/cli_history_test.cpp` (18 to 19 in the header, the test name and the assertion); no other test counts the cases.

| Case | SHA-256 of the world file |
| --- | --- |
| empty-phrase | `e1622ea67012281bacb377fe30b59442f6cf4772eac7a98895edc4e9bfc1cbc5` |
| empty-seed-0 | `4d35e77189091837ede3a87f3a265c85e85cb89aafd45f12c21f46bb57b7912f` |
| empty-seed-0-512 | `a459ac3d819dae5d4ed9dfd653f9d743805e19ac720a895b4d137b8808de2b35` |
| empty-seed-1 | `32472ab0877778061a0ab7432c98853c08c866285cd7768d7350377d6abb08ae` |
| empty-seed-42 | `48c1721fface763ac083f81cdeccff528193507894b515b1ceb35dd5644c0212` |
| empty-seed-max | `cdd96ac42911485cb8c78f82d45fce30375764279500893451a701c29ccbe6ea` |
| pattern-seed-0 | `51a09e0984d77af7a16d1a35c06d1fb68b488ad952c6aee09a97cac21469a81e` |
| pattern-seed-42 | `f97e7c9b91f621d47d96cb0cd47b903dfdddb3871c39e6b940882ecdbab70cb5` |
| fa-faith-corruption-1024 | `435f077b4b8c3d9094a03cf9a36e4b8c0e44ae5312af53f1b00b235253ecfdb1` |
| fa-guilds-renegade-1024 | `1daa11ceca2e922161dd2ab969a2fa48785b3a9133be1464266e7ab7c65966b8` |
| fa-orders-exile-1024 | `fc83caebec3111f1200a31137c8c75ae2a7115afde25753c7ac336b2b0880897` |
| hist-dense-1024 | `2e3dba0acf28289656dd78aa9a6acf7563dc3801598d043de103db0cf8419bee` |
| hist-races-elf-orc-1024 | `158e48dd1ae12738ff35b71b59b39186f931010714d858bfa5b16f5138b655d1` |
| hist-span-2000-512 | `df0bbf737ad03be5578b656169a980b449f860aa7d855b78cfd6dbcada5b6587` |
| p5-monsters-high-1024 | `7740d8a1085d7025cc00ea7ee57ec7f784143ee45c64fa91a9ff87559cc69a63` |

(The four geography cases are in `p1-worlds.txt`.) Windows hashes are for CI.

## 3. Sweep: default 1024, seeds 0 to 99 (A) and 100 to 199 (B)

Release CLI on the shipped data. Zero errors in 200 worlds (generate, both report levels). Every figure shared with the calibration's round 2 table is identical to it (same worlds), so data and generator are the calibrated ones.

| Target | Bound | A | B | Pooled | Result |
| --- | --- | --- | --- | --- | --- |
| OR1 orders per world, median / max | median 3 to 8, max at most 12 | 3 / 11 | 3 / 8 | 3 | pass (lower edge) |
| OR2 only the record order | at most 10% | 5 | 5 | 5 | pass |
| OR3 hero or champion founders | at least 25% (restated to 20% by the lead) | 24.3 | 23.4 | 23.9 | pass against 20%; **miss against the spec's 25%** |
| OR4 ruler founders | at least 30% | 75.7 | 76.6 | 76.1 | pass |
| OR5 worlds with border / pass / holy / horror / relic / hunt | 10 / 5 / 10 / 2 / 10 / 20 (pooled %) | 84 / 7 / 37 / 5 / 27 / 54 | 78 / 11 / 33 / 7 / 29 / 51 | 81 / 9 / 35 / 6 / 28 / 52.5 | pass |
| OR5 orders by charge | report | 178 / 9 / 50 / 5 / 33 (+hunt) | 177 / 12 / 41 / 7 / 32 | 355 / 21 / 91 / 12 / 65 | |
| OR6 record after close | 0 | 0 | 0 | 0 | pass (replay invariant 3: 30 worlds 0 problems) |
| OR7 order events, median / max | 40 / 150 | 17 / 138 | 18.5 / 68 | 18 / 138 | pass |
| OR8 kind 137, median | at most 15 | 9.5 | 11 | 10 | pass |
| OR9 hero or champion master | at least 30% | 79 | 72 | 75.5 | pass |
| OR10 summary lines, median | at most 770 | 704.5 | 709.5 | 708 | pass |
| OR11 seed 0 processor time (user+sys, 3 runs) | at most +10% and +3 s over 0.38.0 | 26.0, 26.1, 26.0 s (9.4 s wall) | | | pass against 26 s recorded at P5-11 and 26.5 s median at FA-03a (a 0.38.0 binary was not built here) |
| Fates 139 watch / exile / end (total) | report | 9 / 13 / 4 | 4 / 18 / 4 | 13 / 31 / 8 | |
| Orders at the end serving / exile / watch / disbanded | report | 304 / 11 / 9 / 17 | 302 / 17 / 4 / 14 | 606 / 28 / 13 / 31 | |
| Census: outlived realm / exile at end / keeps watch / guards horror / god across realms / disbanded / relic | bands of 17.2 | 19 / 9 / 8 / 5 / 24 / 14 / 18 | 19 / 15 / 4 / 7 / 24 / 11 / 17 | 19 / 12 / 6 / 6 / 24 / 12.5 / 17.5 | all in band; seat taken 74 (reported) |
| Wars, median | 22 to 28 | 24 | 25 | 24 | pass |
| T16 per thousand | at most 2 pooled | 1.52 | 2.08 | 1.82 | pass |
| Standing settlements, median | at least 81 | 82 | 88 | 84 | pass |
| Largest bloc (soft 620, hard 800 years 0) | | 623 / 0 | 600 / 0 | 623 / 0 | soft miss on A by 3, hard holds |
| Most figures in a world | at most 320 | 281 | 265 | 281 | pass |
| GU1' company and war band by a recorded general or hero | at least 65% pooled | 71.0 | 66.5 | 68.8 | pass |
| GU2 colleges and covens by a caster | at least 50% pooled | 49.0 | 54.5 | 51.8 | pass |
| GU6 chapters by the top-up | at most 10% | 2.8 | 2.5 | 2.7 | pass |
| GU7 guild events median / max | 120 / 400 | 93 / 165 | 97 / 192 | 94 / 192 | pass |
| RB1 / RB2 | at most 25% pooled / 0 | 27.8 / 0 | 26.7 / 0 | 17.0 / 0 | pass |
| OC1 / OC2 | at least 50% pooled | 58.1 / 54.3 | 51.1 / 49.7 | 54.7 / 52.0 | pass |
| DR1 / DR2 / RT1 / SU1, SU2 | 5 to 35 each / 2 to 15 / 40 / 0 | 21 / 6 / 87.5 / 0, 0 | 33 / 8 / 94.1 / 0, 0 | 27 / 7 / 90.9 / 0, 0 | pass |
| CI1 corruptions cited by a later event (`corruptions_aftermath` over kinds 117 and 118) | at least 60% pooled | 79.6 | 76.0 | 77.6 | pass |
| M4 living monster at the end (of 100) | at least 85 | 98 | 98 | 196 | pass |
| M4b lair on a former settlement | average at least 65, neither below 60 | 80 | 85 | 82.5 | pass |
| Betrayals of ended alliances | at most 20% pooled (reported, carried) | 25.2 | 22.3 | **23.7** (214 of 904) | **miss**; 20.9% with orders off (cal. `oA`, `oB`: 191 of 912) |
| Processor time per world, median / max | at most +3 s | 26.6 / 28.2 | 26.0 / 27.7 | 26.4 / 28.2 | pass |

## 4. Variants of spec 17.5 (seeds 0 to 9; 5 at 2048 and 2000; 3 at 12000)

Generate and both history report levels succeeded in every world (0 errors in 83), at least one order in every world, order count at most 12. Order events against the 150 of invariant 13 (which the spec words for default worlds):

| Set | Worlds | Errors | Orders per world | Order events max | Largest bloc | Processor time max |
| --- | --- | --- | --- | --- | --- | --- |
| `--map-size 512` | 10 | 0 | 1 to 7 | 60 | 635 | 7.0 s |
| `--map-size 2048` | 5 | 0 | 4 to 12 | 136 | 281 | 112 s |
| `--civs-per-race 4` | 10 | 0 | 7 to 12 | 148 | 549 | 30.0 s |
| `--event-intensity calm` | 10 | 0 | 1 to 6 | 24 | 487 | 27.7 s |
| `--event-intensity turbulent` | 10 | 0 | 2 to 12 | **175** | 489 | 28.2 s |
| `--divine-activity meddling` | 10 | 0 | 1 to 6 | 55 | 427 | 27.9 s |
| `--divine-activity distant` | 10 | 0 | 1 to 5 | 43 | 506 | 27.6 s |
| `--races goblin,orc` | 10 | 0 | 1 | 3 | 331 | 27.4 s |
| `--races human` | 10 | 0 | 1 | 3 | 489 | 27.4 s |
| `--history-span 2000` | 5 | 0 | 1 to 2 | 4 | 273 | 27.0 s |
| `--history-span 12000` | 3 | 0 | 2 to 8 | 51 | 401 | 28.3 s |

The two races-only sets found one order each (the record or the single drawn one); both are the record-order path (F3).

## 5. Replay

`fa_04_orders_reference.py check-world --tuning shipped --replay` on worlds from the merged `worldgen-cli`: default seeds 0 to 19 at 1024 and 0 to 9 at 512, **30 worlds, 0 differences, 0 problems** (11 s to 32 s a world, replay only).

## 6. Findings

- **F1 (hash case, audit A6).** `fa-orders-exile-1024` (seed 60) holds drawn foundings of fit 0 and 1, four charges, 137, 138 (two `how` values), 139 outcome 0, 140, 141 and a watching order, but no record founding (exclusive with drawn ones by rule), no 139 outcome 1, no wild seat and no order in exile at the end; the name overstates it. A second case on a record-only seed (27, 43, 53 ...) would put the record path in the comparison; not added (nineteenth case only, as ordered).
- **F2 (betrayals).** 23.7% of ended alliances pooled (A 25.2, B 22.3) against the carried 20%; FA-03a measured 20.9 and the orders-off rerun of this calibration 20.9. Orders change no alliance rule (spec 2.4), so this is shifted draws, not a rule effect, but 2.8 points is more than the sampling spread of earlier rounds. Reported, not tuned; the bound was already missed (22.1% at FA-03, 20.9% at FA-03a) and is carried to FA-05.
- **F3 (variants).** Turbulent worlds reach 175 order events and `civs4` 148 (bound 150 is worded for default worlds, so no breach, but turbulent is 17% over); the sets `--races human` and `goblin,orc` found exactly one order in every world (the record or the one drawn), so the two paths of single-race worlds are thinly exercised.
- **F4 (OR3).** Hero or champion founders 23.9% pooled against the spec's 25%; passes the 20% the lead restated. The spec text and the calibration still say 25%.
- **F5 (bloc).** Largest bloc 623 on seeds 0 to 99 (soft 620; the orders-off run is 640): carried to FA-05; the hard bound holds in 200 worlds.
- **F6 (process).** The abort fixed by `0bf75008` was found by the lead on debug worlds (seeds 270 and 43 at 512); release sweeps could not see it. After the merge, the debug and asan suites (117 entries each) and the slow suite pass with no assertion in orders code.
