# FA-03a guild follow-ups: validation

Stage FA-03a (spec `docs/specs/fa-03a-guild-followups.md`), generator 0.38.0, schema 18 unchanged, history report v19. Branch `fa/03a-guild-followups`, built at `a95edf74`. Option B ships (heroes may found the company of arms and the war band, `founder_slain_min` 1; Paul, 2026-12-06). Scripts and raw rows: `~/.cache/the-unmapped/out/fa-03a-val2/` (`vsweep.py`, `vsumm.py`, `*.jsonl`, `step1.sh`, `step3.sh`, `replay.sh`, ctest logs). The machine was shared with another build, so timings are long.

**Verdict: pass.** No defect against the stage. Findings outside a bound: OC1 (known, accepted soft miss), betrayals 20.9% against 20% pooled, largest bloc 640 against the soft 620 (hard 800 holds). One finding for the lead: the cross-compiler case now holds a driving-out and a return (audit A2 closed).

## 1. Presets and tests

| Check | Result |
| --- | --- |
| `linux-gcc-release`, `linux-clang-release` ctest | 108 of 109 each; the one failure is `worldgen-cli-tests-other` (reads the old `p0-worlds.txt`), as expected before the record |
| `linux-gcc-debug`, `linux-clang-debug`, `linux-clang-asan` ctest | 109 of 109 each (run after the world-hash files were recorded) |
| `worldgen-cli-tests-other` after recording | passes on `linux-gcc-release` and `linux-clang-debug` (and in the full runs of the other presets) |
| `ctest --test-dir ... -L slow` (`linux-gcc-release`, 32 entries) | 32 of 32; slowest `-slow-relations` 850 s, `-slow-pantheon` 800 s, `-slow-faiths` 792 s (under load) |
| Determinism lint | self-test 25 snippets, 0 failures; scan 211 C++ and 14 CMake files, 0 findings |
| Warnings | all five builds clean (`-Werror` on) |

## 2. Audit A2: a hash case with a driving-out and a return

Scan of default 1024 seeds 0 to 199 (the sweep of 4): seeds holding an exile founder (kind 132 fit 4), a `guild_driven_out` (134), a later `chapter_opened` with `how` 5 and a house move (135): 12, 75, 76, 83, 87, 96, 108, 146, 155, 172, 177, 182. No seed has a hero founder as well, so the lowest is taken: **seed 12**. Seed 6, the old case, holds neither a fit 4 founder (its thief founder is fit 3, a claimant) nor a return at 0.38.0.

Seed 12 at 1024 (default settings): six guilds; the exile Sliz founds the Brethren of the Quiet Mercy (fit 4, e752); that guild is driven out of the Cickwan League (e1669, motive 2, one town) and returns to another town of that realm (e1934, `how` 5, "long after it was driven out"); the Rusted Blade Band moves its house (e1738, 135). `tools/ci/world-hashes.sh` takes `--seed 12` and its comment is rewritten. Nothing in `tools/` or `worldgen/tests/` named seed 6 for this case but the golden line. `docs/specs/fa-03-guilds.md` still says seed 6 (the lead's to correct, with CLAUDE.md).

## 3. Cross-compiler world hashes

`world-hashes.sh local` over the five Linux presets: **OK, all 18 cases identical across 5 presets** (detail lines, world report, both history reports and the territory hashes; 6 files each). Recorded afterwards: `worldgen/tests/golden/p0-worlds.txt` (8 cases), `p1-worlds.txt` (4), `p3-worlds.txt` (6). Every line changed, which is expected: the generator version and the shipped data moved (`game/data` content hash, 0.38.0). No other golden was touched. `world-hashes.sh expect linux-gcc-release`: all 18 ok. Windows (MSVC) is not available here; CI compares it.

| Case | SHA-256 |
| --- | --- |
| empty-phrase | `0f536fb99d6569ec04e68ba4b5b827be4d27d4291acad57c7c1035aa869149e8` |
| empty-seed-0 | `515675896f265ebd94ca46e6a82cc52b1625800b523c5427f7eae892dbd378e3` |
| empty-seed-0-512 | `b968f141ffa002ab27b08b95bbb9e8fbe180a47d038af2a9560fc9652a877615` |
| empty-seed-1 | `299cdc2456a4cbc8e72b1aa523df956e9549aecb902b5ccdde4dcd9963e5f936` |
| empty-seed-42 | `02105c0ae34713d0ca72e978fc2ce7d808b1864e1c552e645255954b52e7a285` |
| empty-seed-max | `560b6777ef499d1ab8cb949b928fe9dc9380bf2b164b054cc8b5bddd033585a7` |
| pattern-seed-0 | `f615dc5ee71cfe84f81e93361a01f1cb2779a8b7ddab172a41b162f1a8d18be4` |
| pattern-seed-42 | `1fec8826c8dbf827e626c3f106a4b0e499d457a58fc22eaa082260003b9f8016` |
| geo-phrase-512 | `07120ae75b2dbab096594bd7997534de2e560fa118e2793e5ad1f50569c66fcc` |
| geo-seed-0-512 | `969271b5f7522f6a6795e4225f0d644c7df885704ec4808023e70178a41330bf` |
| geo-seed-1-1024 | `51551bf6f5fd88291cde1d6e68740ea3ff51c57a8b7a14a7953f0449cc3b70a0` |
| geo-seed-42-512 | `d1aa88f961a74d738a384ecf8929df45470d095e83d25f945c75e97f887e573d` |
| fa-faith-corruption-1024 | `4c2e925ebb3eb59ed1fbe7a2f43ac5994516d83a38f232a1edcf38209a93d028` |
| fa-guilds-renegade-1024 | `72fcade359fe58eba44c6772c69d030afbc5244ef0774f36a9c01be8b869d13a` |
| hist-dense-1024 | `c438030e3a6210016add3c513af5bb7d17edd292b56d2d7634502483e88b8721` |
| hist-races-elf-orc-1024 | `f9557a8f4a6fbf03e749de5cdd256c8c97c2018f733cfaefec774e9d1e5f7dce` |
| hist-span-2000-512 | `426470b0eefcb89b25f692f9b1c52d8f44baed36dc19ebeeb2d9dfe0f3204f56` |
| p5-monsters-high-1024 | `8d898bc6cc3cc748c51b6883ed7418ca8f92445435a62463900f473990ea4042` |

## 4. Sweep: default 1024, seeds 0 to 99 (A) and 100 to 199 (B)

The rows are new (`vsweep.py` on the shipped data at the built binary), not the calibration's; they agree with the calibration's final table in every figure they share (GU1', GU2, OC, DR, RT, T16, standing, wars, M4), so the data and the generator are the ones calibrated. Zero errors in 200 worlds (generate, both report levels).

| Target | Bound | A | B | Pooled | Result |
| --- | --- | --- | --- | --- | --- |
| GU1' company and war band founded by a recorded general or hero | at least 65% pooled | 73.0 | 68.5 | 70.8 | pass |
| (split) general only / hero / founder of record | report | 56.5 / 16.5 / 27.0 | 53.5 / 15.0 / 31.5 | 55.0 / 15.8 / 29.2 | |
| GU2 colleges and covens founded by a caster | at least 50% pooled | 51.0 | 54.5 | 52.8 | pass |
| FN1 fit 1 of companies and war bands; fit 8 lower than under A | fit 1 at least 1%; fit 8 below A's 32.5 to 38 | 16.5 | 15.0 | 15.8; fit 8 29.2 | pass |
| GU6 chapters by the last-year top-up | at most 10% | 2.7 | 2.6 | 2.7 | pass |
| GU7 guild events median / max | at most 120 / 400 | 98 / 186 | 91 / 172 | 96 / 186 | pass |
| GU11 summary lines, median | at most 770 | 699 | 699 | 699 | pass |
| RB1 crowded 50-year bin (worst kind, fit 8) | at most 25% pooled | 35.3 | 26.7 | 21.4 | pass pooled (A alone is noise, 7 to 20 foundings per kind) |
| RB2 founding after its window closed | 0 | 0 | 0 | 0 | pass |
| OC1 fit 8 citing an occasion | at least 70% pooled | 57.5 | 54.3 | 55.9 | **miss, known and accepted (soft)** |
| OC2 all 132 citing an occasion | at least 50% pooled | 54.3 | 50.3 | 52.3 | pass |
| OC3 most common (fit, band, occasion) | at most 25% | 9.2 | 9.0 | 9.1 | pass |
| DR1 worlds with a 134 | 5% to 35% each | 16 | 29 | 22.5 | pass |
| DR2 worlds with motive 0 | 2% to 15% pooled | 5 | 4 | 4.5 | pass |
| DR3 134 without a settlement | 0 | 0 | 0 | 0 | pass |
| RT1 returned (bar ended 100 years before E) | at least 40% pooled | 92.3 (12/13) | 75.0 (12/16) | 82.8 (24/29) | pass; returns with no earlier driving-out: 0 |
| SU1 worlds whose summary lacks a 132 / SU2 134 missing from a summary | 0 | 0 / 0 | 0 / 0 | 0 / 0 | pass |
| Hero founders dead, of an ended realm at the founding | 0 | 0 | 0 | 0 of 63 | pass; heroes found in 30 and 28 worlds |
| HM1 135 sharing a destination with another guild's 135 in one year | report | 5 of 204 (2.5%) | 14 of 213 (6.6%) | 19 of 417 (4.6%) | reported; no 0.37.0 baseline was run here (a 0.37.0 build was not made), so "well below 0.37.0" is not confirmed by this report |
| NM1 most repeated guild name across the 200 worlds | report | Pale Comet 7 | Split Tongue Band 6 | The College of the Pale Comet 9, The Quiet Lamp Conclave 8, The Company of the Swift Arrow 8 (of 200 worlds) | reported; the critic's "Bloody Axe 6 in 16 worlds" is gone |

Guard metrics (bounds as in `fa-03-guilds-validation.md`):

| Metric | Bound | A | B | Pooled | Result |
| --- | --- | --- | --- | --- | --- |
| Six guilds in every world | 200 of 200 | 100 | 100 | 200 | pass |
| Chapters opened, median | report (FA-03: 78 / 75.5) | 90 | 83.5 | 88.5 | up, from the option B founders and the capital rule |
| Guild capitals held | report | 1019 / 1025 | 1004 / 1016 | 2023 / 2041 | as at 0.37.0 (calibration noted the same) |
| Wars, median | 22 to 28 | 25 | 24.5 | 25 | pass |
| T16 repeated battles per thousand | at most 2 pooled | 1.40 (5 of 3575) | 1.98 (7 of 3543) | 1.69 | pass |
| Standing settlements, median | at least 81 | 84 | 86 | 85 | pass |
| Betrayals of ended alliances | at most 20% pooled | 20.6 | 21.3 | **20.9** (191 of 912) | over by 0.9 point; FA-03 had 22.1 and the lead left it to FA-05 |
| Largest bloc, max per mille | soft 620, hard 800 | 640 | 580 | 640 | soft miss (A); `bloc_over_800_years` 0 in 200 |
| Worlds with a living monster at the end | floor in FA-03 16.1 | 98 | 97 | 195 | as at 0.37.0 |
| Worlds with a lair on a former settlement | floor 65 | 85 | 76 | 161 (80.5%) | pass |
| Processor time of a default world (user + sys), median / max | at most 25.8 + 3 s | 26.6 / 28.1 | 26.4 / 28.1 | 26.5 / 28.1 | pass (FA-03 26.1) |

## 5. Variant sets (20 worlds each, 10 at 2048; seeds 0 to 19)

`generate`, `report --history --level full` and `--level summary` succeeded in every world. In all sets: six guilds in every world, no founding after its window closed, no record year after close, no return before the year after its driving-out (0 returns without an earlier 134 for the same guild and realm), no hero founder dead or of an ended realm at the founding, no summary without a 132, `bloc_over_800_years` 0.

| Set | Worlds | Errors | 134 / returns / 135 | Guild events max | Largest bloc | Processor time max | Hero-founder worlds |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `--map-size 512` | 20 | 0 | 1 / 1 / 45 | 88 | 726 | 6.9 s | 2 |
| `--map-size 2048` | 10 | 0 | 1 / 1 / 19 | 389 | 259 | 110.5 s | 3 |
| `--event-intensity turbulent` | 20 | 0 | 7 / 4 / 72 | 257 | 508 | 27.4 s | 8 |
| `--monster-pressure high` | 20 | 0 | 6 / 4 / 40 | 155 | 517 | 27.1 s | 12 |
| `--history-span 12000` | 20 | 0 | 24 / 20 / 77 | 225 | 625 | 29.4 s | 11 |

The 2048 world's guild events (389) are within the 400 bound of GU7 but close to it (one set of ten worlds); noted for a later stage.

## 6. Replay

`fa_03_guilds_reference.py check-world --tuning shipped --replay`: seeds 10 to 29 at 1024 and seeds 10 to 19 at 512, **30 worlds, 0 differences and 0 problems** (57 s to 137 s a 1024 world under load). The reference follows the shipped data, so it checks option B and the new rules (record year, occasions, returns, house moves) draw by draw.

## 7. Defects and open items

No defect filed. For the lead and the next change that moves world bytes: OC1 stays 55.9% against 70% (accepted); betrayals 20.9% pooled against 20% and a largest bloc of 640 are carried from FA-03 and FA-02 (FA-05); HM1 is reported without a 0.37.0 baseline; the spec text of FA-03 18.3 and CLAUDE.md still name seed 6 for `fa-guilds-renegade-1024`; Windows hashes are for CI.
