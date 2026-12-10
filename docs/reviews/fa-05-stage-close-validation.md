# FA-05 stage close: validation

Generator 0.42.0, schema 20, history report v22, branch `fa/05-stage-close` (head a210cfec plus the edits recorded in section 7). Scripts, rows and logs: `~/.cache/the-unmapped/out/fa-05/val/` (`build.sh`, `hashes.sh`, `tests.sh`, `replay.sh`, `meas3.py` with `sets.sh` and `setsD.sh`, `one.py` for the hash-case scan, `tab2.py`, `setsum.py`, `timing.sh`, all logs; set rows in `sets/*.jsonl`). Builds: `~/.cache/the-unmapped/build/fa-05/<preset>`. Windows is left to CI. The machine was loaded by other agents for the first four hours (load 25 to 32), so wall times in the sets are inflated; processor times are not.

**Verdict: pass, with these reported misses** (no defect against the stage logic; none changes a merge condition): evil gods intervene in 80.0% of default worlds against 90% (Q-FA-05-1); GW2 goblin share of wakings 8.9% pooled against 10% to 30%; DP1 depth-3 worlds 33 on sample A against 40 to 90; OR3 hero or champion founders 19.1% against 20% (calibration); the rarity census's fewest items 4 against 5 (calibration); soft bloc bound 700 exceeded at 512 (726 in one world; the hard bound holds everywhere). Hash case `fa-orders-exile-1024` was re-picked (seed 255 to 138). No test failed on any preset; no world of any sweep aborted.

## 1. Presets and tests

| Preset | `ctest --preset` | Time | Longest entries | `world-hashes.sh expect` |
| --- | --- | --- | --- | --- |
| linux-gcc-release | 123 of 123 | 1,015 s | `-orders-fa04a-property-a` 156 s, `-close-property-a` 143 s, `-guilds-fa03a-property-a` 124 s | 19 of 19 ok |
| linux-clang-release | 123 of 123 | 1,012 s | same three: 157 s, 143 s, 124 s | ok |
| linux-gcc-debug | 123 of 123 | 4,539 s | `-orders-fa04a-property-a` 690 s, `-close-property-a` 638 s, `-guilds-fa03a-property-a` 548 s | ok |
| linux-clang-debug | 123 of 123 | 4,789 s | 733 s, 681 s, 583 s | ok |
| linux-clang-asan | 123 of 123 | 2,007 s | 285 s, 262 s, 228 s | ok |
| `ctest --preset linux-gcc-release-slow` | 36 of 36 | 3,014 s (16,998 s of processor time) | `-slow-relations` 877 s, `-slow-close` 877 s, `-slow-orders-fa04a` 853 s | |
| determinism lint | self-test 26 snippet files, 0 failures; scan 217 C++ and 16 CMake files, 0 findings | | | |

Every entry is far below its 3,600 s timeout (the debug maximum, 733 s, is a fifth of it). No `Assertion`, `abort`, `FAILED` or `Segmentation` in any ctest, slow or expect log. No entry needed a re-run. The five presets were rebuilt after the edits of section 7 and every `expect` and `ctest` run is after them.

## 2. Hash case and cross-preset comparison

`world-hashes.sh generate` on the five presets, then `compare`: **OK, all 19 cases identical across 5 presets** (detail lines, world report, both history reports, territory and marker hashes; 6 files each).

**`fa-orders-exile-1024` (spec 16.4).** Seed 255 at 0.42.0 holds no order in exile at the end (0 orders with status 4; it has 51 battles naming an order and 2 decisive 137, 9 orders, no wild seat), so it no longer meets the rule. Scan: default seeds 0 to 199 (the calibration's rows `fA.jsonl` and `fB.jsonl` give 10 candidates; those ten were regenerated and read again here) and 200 to 299 (generated here), release CLI, 1024, shipped data (`one.py`, `scan.out`). An order in exile at the end (status 4), a battle naming an order and a decisive 137 hold together in **17 of 300 worlds**: 2, 16, 29, 54, 82, 131, 138, 161, 172, 194, 201, 204, 209, 248, 251, 285 and 298. With both a human and an orc order: 16 and 138. With a wild seat (a kind 9 site with no settlement): 172 only (six worlds of the 110 read hold one: 172, 226, 261, 290, 295, 296). The lead's preference (a human or orc order) and the spec's (a wild seat) pick different seeds; the brief's was followed. **Seed 138 chosen** (`--seed 138 --map-size 1024`): six orders (border x4, holy, hunt; hosts goblin, elf, goblin, human, human, orc), one in exile at the end (a human border order), one keeping watch (goblin), 16 `order_fought` of which 2 decisive, 39 battles naming an order, 6 seat losses, 2 bereft, 4 masters, 1 chapter, summary 718 lines. SHA-256 of the world file `b8ea2254...`. A record founding cannot meet an exile (FA-04 4.4). `tools/ci/world-hashes.sh` changed (seed and comment). Seed 172 (exile, two wild seats, 45 named battles, no human or orc order) is the alternative if the lead prefers a wild seat.

Recorded from the identical result into `worldgen/tests/golden/p0-worlds.txt`, `p1-worlds.txt`, `p3-worlds.txt`:

| Case | SHA-256 |
| --- | --- |
| empty-phrase | `bb2caa249179999020e9c5e37876375168814d05714c04690d74b7eaea4fc643` |
| empty-seed-0 | `ba1619eecdc57597db374260de25927549b94a4afe7f59266daed82ba17c5d80` |
| empty-seed-0-512 | `1e63001fc643f1d116b9b17e2869f2ecd650a11967e8e436fd697fc371674938` |
| empty-seed-1 | `f7b0d9b2f3e1b25209f50619e9f82daf091fc53b2f4d5f92d78b8a6b8b7b1c58` |
| empty-seed-42 | `5bd75226f2500b3eaea5eec5505dd0b8f6e5c55d58822da9d83b86637c54dfbe` |
| empty-seed-max | `6871fa296e732622f8e6a2b2b9cc929e750c692fadcd78846d9df5abac520e25` |
| pattern-seed-0 | `94654f2b729e2a32855480abf5b6494e4b4c70d4277d85d715740721beaeb4d0` |
| pattern-seed-42 | `0f7b63bf6bdd170d9b04e9218d62dd39f3845d9fb67fbaf120d00b970344cd96` |
| geo-phrase-512 | `a7e3b812952a56d4d7bd8e147e3983ed311ccd77a51ff41d1f8cb2e3df1eed81` |
| geo-seed-0-512 | `daff8bd109049d50ef6ccbc3ab0dbc420a1e6f8d68917ea77b7a64155f6ecbe4` |
| geo-seed-1-1024 | `e1c6af19474a34e9a64fce342527968f7577bf5da6a20f2e5b7526ac88adcd4d` |
| geo-seed-42-512 | `fbfd7caa230b1c90afaccc0700923309acc96a601139fff42fa9187b88e4544e` |
| fa-faith-corruption-1024 | `6ea8ec5aba498f960799aa6666ec100ccfe32cf6dce4191181acb98f20313d85` |
| fa-guilds-renegade-1024 | `751b783b1d02be8cc8a327c453cc556c1c22e1f7884ee306f0c2a808361f9558` |
| fa-orders-exile-1024 (seed 138) | `b8ea2254154dadf72987ca2733d188526a87e29ecfd56a22ef8f1edc7b4865a0` |
| hist-dense-1024 | `5e8e903077c1edd82d1ad2816ddede863eec2a1c3841c5ed61e37e8c91257f4d` |
| hist-races-elf-orc-1024 | `733e748b5424d423c468b1c7a98a7a60a7a284ded49d85bb91c3278a67328f91` |
| hist-span-2000-512 | `c637ff57e31cab14aa7a83b3caf0c5520d59a922219084508a6fb7345c7a3bed` |
| p5-monsters-high-1024 | `3cbecea41e65f6b8bd2dc06844d659f4b68989cef36e8c7e6f9b76abccb2fe8b` |

No-data hashes (`db_determinism_test.cpp` five empty worlds and `stages_pipeline_test.cpp` seed 0 and test pattern; taken from the failing checks of `worldgen-tests` on `linux-gcc-release`, identical on all five presets since `worldgen-tests-other` passes on each): empty-phrase `50bef2e5...`, seed 0 `8a6dc209...`, seed 1 `1b758974...`, seed 42 `f8df403b...`, seed max `c136385c...`, test pattern `6d6dc49b...` (full values in the files). They changed because `meta` carries the generator version (0.42.0). Windows hashes are for CI.

## 3. Sweeps and the exit-check table (spec 9)

Default 1024, seeds 0 to 99 (A) and 100 to 199 (B): the calibration's rows (`docs/reviews/fa-05-calibration.md`, same code and data) cover every row of 17.1 except those below, computed here from the same rows (`tab2.py`); a second generation of the 200 worlds (`dA`, `dB`) gave the exit-check rows. **Zero errors in 478 generated worlds** (200 default, 278 in the variant sets): every `generate`, `report --history --level full` and `--level summary` exited 0 (the audit's A6: no world aborts).

### 3.1 Rows the calibration left blank

| Target | Bound | A | B | Pooled | Result |
| --- | --- | --- | --- | --- | --- |
| CI1 corruptions cited by a later event | at least 60% pooled | 79.6 (113 of 142) | 74.2 (98 of 132) | 77.0 | pass |
| AR8 most figures in a world | at most 320 | 294 | 261 | 294 | pass |
| GU6 chapters by the top-up | at most 10% | 3.2 | 2.4 | 2.8 | pass |
| DP1 worlds with a depth-3 site (`mines_deepest` above 0, mines and warrens) | 40 to 90 each | **33** | 48 | 81 | **miss on A** (F2) |
| DP2 worlds with a `deep_woken`; most in one | 25 to 55 (mines only; 53 and 51 here); at most 4 | 56 (53 mines only); 3 | 53 (51); 4 | 109; 4 | pass on mines |
| DP3 sealed share of wakings | 30% to 65% | 47.8 | 51.5 | 49.6 | pass |
| DP4 worlds with a `hold_lost`; most in one | 15 to 40; at most 8 (restated) | 28; 6 | 25; 5 | 53; 6 | pass |
| DP5 realms ended by the deep | at most 8% of dwarven realms; at least one in A and B | 0 of 145 | 1 of 155 | 1 of 300 | pass |
| DP6 horrors alive at E | at least 70% of those woken | 87.0 | 87.9 | 87.4 | pass |
| DP9 dwarven regions at E, median (mean) | at least 2 each (reported: A 1.5) | 1.5 (2.05) | 2 (2.13) | 2 (2.09) | reported: A median below 2 (F2) |
| GW1 worlds with a depth-3 warren | 10 to 50 each | 27 | 25 | 52 | pass |
| GW2 goblin wakings, share of all wakings | 10% to 30% pooled, at least one per sample | 10.1 (7 of 69) | 7.6 (5 of 66) | **8.9** (12 of 135) | **miss** pooled (F2) |
| GW4 goblin regions, median (mean) | reported (guard 12) | 13.5 (12.78) | 14 (13.38) | 14 (13.08) | reported |
| VS1 worlds with a submission | 40% to 85% each | 62 | 68 | 65 | pass |
| VS2 wars ended in submission, mean per mille per world | 50 to 200 pooled | 54.3 | 58.5 | 56.4 | pass |
| VS3 submissions under threat | 15% to 50% pooled | 23.7 | 30.6 | 27.3 | pass |
| VS4 worlds with a bond at E | 25% to 70% | 55 | 57 | 56 | pass |
| VS5 calls joined, of joined plus refused | at least 45% pooled | 49.2 | 56.3 | 52.8 | pass |
| VS6 worlds with a rebellion; won or truce | 20% to 60%; 30% to 60% of rebellions | 27; 38.6 | 37; 50.0 | 32; 45.1 | pass |

Definitions are the report's `[stats]` keys (`deep_woken` counts mines and warrens; `warrens_woken` is the goblin waking count; `mines_deepest` counts sites with a depth-3 event, so it includes warrens). VS7 and the bond lengths need the world files and were not recomputed (FA-01a measured 645 and 877 years).

### 3.2 Exit-check rows (spec 9)

Sets: D default 1024 seeds 0 to 199 (generated again here); 512 seeds 0 to 19; 2048 seeds 0 to 9; `calm`, `turbulent`, `--civs-per-race 4`, `--monster-pressure low` and `high`, `--divine-activity distant` seeds 0 to 19; `meddling` seeds 0 to 49; `--races goblin,orc`, `--races human`, `--races elf,dwarf` and `--history-span 2000` seeds 0 to 4; `--history-span 12000` seeds 0 to 2 (fewer worlds than the spec's sets, as the lead's brief capped them).

| Row | Hard | Over the sweep (bound) | Measured | Result |
| --- | --- | --- | --- | --- |
| Six guilds (GU0) | six guilds founded before E, in every world | | 0 worlds without all six guilds (kinds 1 to 6) in 200 default and 278 variant worlds | pass |
| Chapters at capitals (GU0) | every standing capital holds its side's guilds | | 2,018 of 2,031 capital-guild pairs held on D; the 13 others are the exempt cases of FA-03 15 item 2 (the report's stat; the property suites check the exemptions) | pass |
| Orders (OR0) | an order in every world | OR1 median 3 to 8, max 12 | an order in every one of 478 worlds; D median 4 and max 12; every variant at most 12 | pass |
| Faiths | reader checks F1 to F10 pass | a suppression in at least 55% of worlds; median cults at least 3; a faith in at least 95% | the reader runs inside `report --history` (0 errors); suppression in 65 and 65 worlds (65%); cults median 3; a faith in 97 and 95 worlds (96%) | pass |
| Vassalage | no `vassal` row open after either side ended (VS8) | VS1 | 0 rows in 478 worlds (checked from the world file); VS1 in 3.1 | pass |
| Not runaway | `bloc_over_800_years` 0; at most 200 events per simulated year | largest bloc soft 700 | 0 in every world; most events in one year 48 (2048), 32 on D; largest bloc 605 on D (A 605, B 588); 726 at 512, 688 civs4, 586 turbulent, others below 540 | pass; soft bound exceeded at 512 (F3) |
| P5 participation: god camps in D worlds | at least 90% each | | good 97.5% (195), neutral 100% (200), **evil 80.0% (160)**; `meddling` 50 of 50, 50 of 50, 47 of 50 (94%); `distant` 13, 18 and 6 of 20 | **evil misses** (F1) |
| P5 participation: monster kinds | each kind in at least 10% of D worlds | | troll 98%, ogre 85.5%, undead 82%, wyvern 80.5%, dragon 65.5%, giant 42.5%, ysgarth 25%, ymrach 25.5%, zhakul 13.5% | pass |
| Every race in the factions | each present race in a guild chapter or an order in at least 90% of worlds | | all six races (faeries included) in 200 of 200 worlds | pass |
| Budget | at most 27.1 s processor time (three runs); at most 4 min at 2048; `report --history` at most 2 s (8 s at 2048) | | `generate` seed 0 1024: 26.35, 26.41 and 26.36 s (user plus sys; wall 11.1 s); 2048 seed 0: 105.4 s (wall 44 s); `report --history` 0.02 s at 1024 and 0.05 s at 2048 (full) | pass |
| Standing targets | 17.1 | | calibration's table: all pass except OR3 (19.1% against 20%, reported there) | see calibration |

Variant sets (medians and maxima; `meas3.py` rows, T16 not computed for them):

| Set | n | wars med | standing med | summary med / max | orders med / max | order events max | guild events max | most events in a year | largest bloc | figures max | living monster at E |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 512 | 20 | 18 | 33 | 614 / 682 | 4 / 10 | 38 | 78 | 17 | 726 | 133 | 20 |
| 2048 | 10 | 93.5 | 289 | 1,146 / 1,261 | 11 / 12 | 65 | 344 | 48 | 318 | 408 | 10 |
| turbulent | 20 | 37.5 | 80.5 | 753.5 / 942 | 7 / 12 | 62 | 193 | 30 | 586 | 292 | 20 |
| calm | 20 | 13.5 | 82.5 | 645 / 779 | 4 / 8 | 36 | 135 | 19 | 487 | 162 | 19 |
| civs-per-race 4 | 20 | 112 | 135 | 1,034 / 1,147 | 12 / 12 | 103 | 313 | 31 | 688 | 462 | 18 |
| monster low | 20 | 23.5 | 89 | 713.5 / 853 | 4 / 9 | 48 | 155 | 31 | 539 | 237 | 18 |
| monster high | 20 | 21 | 74 | 697.5 / 771 | 5 / 12 | 64 | 158 | 18 | 509 | 204 | 20 |
| meddling | 50 | 25 | 84.5 | 711.5 / 821 | 5 / 12 | 77 | 144 | 27 | 576 | 234 | 50 |
| distant | 20 | 22.5 | 84 | 669.5 / 748 | 3 / 9 | 49 | 145 | 17 | 518 | 197 | 20 |
| goblin,orc | 5 | 0 | 35 | 244 / 357 | 1 / 2 | 2 | 68 | 12 | 331 | 26 | 5 |
| human | 5 | 0 | 15 | 185 / 400 | 1 / 1 | 2 | 47 | 8 | 489 | 29 | 4 |
| elf,dwarf | 5 | 0 | 31 | 269 / 348 | 1 / 3 | 3 | 53 | 12 | 176 | 29 | 4 |
| span 2000 | 5 | 7 | 43 | 571 / 592 | 2 / 3 | 5 | 60 | 29 | 312 | 58 | 5 |
| span 12000 | 3 | 38 | 76 | 769 / 794 | 9 / 10 | 44 | 160 | 19 | 468 | 260 | 3 |

Guild events reach 344 at 2048 (the default-world cap of 400 holds) and order events 103 with four civilizations per race (the cap of 150 is a default-world cap and holds in every set); four-civilization worlds reach exactly 12 orders, the bound.

### 3.3 Replay

`check-world --tuning shipped --replay` of `fa_04_orders_reference.py` on shipped seeds 20 to 39 at 1024 (not replayed before; integration replayed 0 to 19 at 1024 and 0 to 9 at 512): **20 worlds, 0 differences, 0 problems**; each replay 109 to 260 s.

## 4. Findings

- **F1 (miss; Q-FA-05-1).** Evil gods intervene in 80.0% of default worlds (160 of 200; A 83, B 77) against 90%; good 97.5% and neutral 100% pass. It was 89% at 0.33.0 and 83.5% at 0.36.0 (FA-02's validation), so this is a continuing drift, not a FA-05 effect (FA-05 moved no god rule). Under `meddling` evil acts in 47 of 50 worlds (94%); the three that miss are the earlier "absent from 3 of 50". Paul's Q-FA-05-1 decides whether the bound is restated.
- **F2 (misses; depths).** GW2 goblin wakings 8.9% pooled (7 of 69 on A is 10.1%, 5 of 66 on B is 7.6%) against 10% to 30% pooled; the earlier validations read the bound as "at most 10%" (P5-11b: 9.8% pooled), and the spec's 4.2 restatement to "10% to 30% pooled" makes the same data a miss. DP1: 33 worlds with a depth-3 site on A against 40 to 90 (B 48); 0.29.0 had 53 and 50 for mines alone, and the factions validations since FA-00 did not measure it, so I cannot say which stage moved it. DP9 on A: the dwarven regions median is 1.5 against at least 2 (mean 2.05). No depth value was touched in FA-05; these are for the lead to carry or restate.
- **F3 (reported).** The soft bloc bound of 700 is exceeded at 512 (726 in one of 20 worlds); the hard bound `bloc_over_800_years` 0 holds in all 478 worlds. The bound was written for 1024 defaults, where the maximum is 605.
- **F4 (hash case).** Seed 255 lost its exile; replaced by seed 138 (section 2); seed 172 is the one candidate with a wild seat.
- **F5 (reported from calibration, not repeated).** OR3 19.1% (A 20.1, B 18.2) against 20%; the census's fewest items 4 against 5; both are in the calibration's list of misses.
- **F6 (note on measuring).** `meas3.py`'s per-race and per-kind rows read any chapter or order the race ever had (not only those at E); the "every race in the factions" row is satisfied by every world on either reading, as even the strictest per-race count found a founder in each race.
- No test failed on any preset, so no root cause statement is owed. Audit A6 (the two new fatal texts of spec 7 items 3 and 10): no world of 478 aborted.

## 5. Not measured

The per-race shares by subsystem of the P5 participation row (reported by FA-04a's script on orders only); `VS7` bond lengths; the C1 and C2 sections of the spec (built and shipped on under lead ruling L-C1, measured by calibration and the world critic, not measured again here; Paul confirmed both on 2026-12-09); the census (the calibration ran it: 38 items met, 4 accepted, 0 band misses, 0.42.0 only); `gdext-*` entries (the viewer engineer's, not registered in these builds).

## 6. Windows

Left to CI: `windows-msvc-debug` and `-release` hashes must equal the table of section 2 (the `compare-hashes` job), and the longest debug entries (`-orders-fa04a-property-a` 733 s here on clang-debug) are expected to take roughly three times as long on `windows-msvc-debug`, inside the 3,600 s limit.

## 7. Changes committed with this review

`tools/ci/world-hashes.sh` (seed 138 and its comment), `worldgen/tests/golden/p0-worlds.txt`, `p1-worlds.txt`, `p3-worlds.txt`, `worldgen/tests/db_determinism_test.cpp` and `worldgen/tests/stages_pipeline_test.cpp` (no-data hashes and the version in a comment). No generator code, tuning, reference script or other golden file changed. Generated worlds, databases and the replay worlds were deleted after measuring.
