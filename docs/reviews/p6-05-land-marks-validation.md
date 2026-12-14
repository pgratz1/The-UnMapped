# P6-05 land marks: validation

Generator 0.47.0, schema 24, world report v6. Branch `p6/05-land-marks`, head before this review f5cbe464 (goldens commit f85f9bd8). Validation specialist (Sonnet), 2026-12-14. Work files: `~/.cache/the-unmapped/out/p6-05/val/` (scripts, logs, sweep worlds `sw/`, `sumA.txt`, `sumB.txt`, `sumX.txt`, `partb.txt`). All timings were taken on a machine under heavy load (load average 10 to 30 while the viewer build and my own builds ran); user and system seconds are reliable to about +-0.5 s, wall seconds are not.

# Part A. The gate

## Result

All gate items pass. One target (LM8) is missed as measured; it is reported, not tuned. No hard target fails.

| Item | What ran | Result |
| --- | --- | --- |
| Builds | five Linux presets | all rc 0 |
| Hash comparison | `world-hashes.sh local` over the five presets (14 min 49 s) | all 21 cases identical across 5 presets |
| Goldens recorded | `p0-worlds.txt`, `p1-worlds.txt`, `p3-worlds.txt`; pins in `db_determinism_test.cpp` (5 hashes) and `stages_pipeline_test.cpp` (lines 498, 511) | `world-hashes.sh expect` rc 0 on all five presets after recording |
| Why they moved | the new empty table `land_mark`, schema 24 and generator 0.47.0 in `meta` change every file hash, `empty-*` included. Identity item below shows nothing else differs | legitimate |
| ctest, full default | `linux-gcc-release` 152 of 152 (1,807 s); `linux-clang-asan` 152 of 152 (4,182 s) | pass |
| ctest, directed (`marks\|sites\|golden\|partition`) | `linux-clang-release`, `linux-gcc-debug`, `linux-clang-debug`: 26 of 26 each | pass |
| Identity vs 0.46.0 | seeds 0 to 9 at 1024, 0.46.0 binary with the 0.46.0 data root (`git archive e5227c68 game/data`); also seed 0 at 2048 | `hash --detail` differs only in `file`, `schema`, `table meta`, `table land_mark`; summary and full history reports differ only in the `generator_version` line (2 diff lines each) |
| Threads | seeds 0 to 2 at 1024, `--threads 1` against default | byte-identical |
| Sweep | 200 default worlds at 1024 (seeds 0 to 199), 2048 seeds 0 to 19: generate, `report`, both history reports | 0 failures |
| `check-world --cli` | `p6_05_land_marks_reference.py` on all 200 worlds at 1024 and all 20 at 2048 (spec asks 0 to 19) | 0 differences in every world |

## Targets (A = seeds 0 to 99, B = 100 to 199, 1024; X = 2048 seeds 0 to 9 and 10 to 19)

| # | Bound | A | B | X | Verdict |
| --- | --- | --- | --- | --- | --- |
| LM1 | invariants 1 to 4, 7 hard | `check-world` clean on all 100; every battle (9,824 of 9,824), plague village (6,513 of 6,513), blight (35 of 35) and refuge (135 of 135) marked | 9,306/9,306, 6,634/6,634, 19/19, 148/148 | 20 worlds clean; 4,726/4,726 and 4,354/4,354 battles marked, blights 7/7 and 8/8 | pass (invariant 7, the groups, is by ctest and the drawing check only) |
| LM2 | identity | seeds 0 to 9 | | seed 0 only (spec asks 0 to 2) | pass |
| LM3 | battlefield, plague, ruin, ravaged at least 95%; sacked, refuge, corrupted at least 50% | 100, 100, 100, 100; sacked 99; refuge 65; corrupted 73 | 100, 100, 100, 100; sacked 100; refuge 65; corrupted 66 | refuge 6/10 and 3/10, corrupted 8/10 and 10/10, others 100% | pass at 1024; refuge 9 of 20 at 2048 (45%), reported |
| LM4 | `covered_land_permille` median at most 150 | 76.5 (13 to 191; 2 worlds over 150) | 75 (14 to 177; 1 over) | 56.5 and 60 (41 to 101) | pass |
| LM5 | `at_max_permille` at most 300 pooled | 38.3 pooled (per-world median 38.5, max 121) | 41.5 (max 265) | 52.2 and 45.0 | pass |
| LM6 | `land_mark` at most 64 KB median at 1024, 256 KB at 2048 | 16 KB median, max 32 KB | 16 KB, max 28 KB | 52 KB and 54 KB median, max 92 KB | pass (dbstat page counts, an upper bound) |
| LM7 | seed 0 release: at most +0.2 s user at 1024, +0.8 s at 2048; `LandMarkIndex::load` under 50 ms | 1024: 0.46.0 28.01 and 27.40 s, 0.47.0 27.84 and 27.81 s (mean +0.13 s) | | 2048: 113.80 s against 113.96 s (+0.16 s) | pass on generate; `load` time not measured (no tool for it) |
| LM8 | no 13 x 13 box holds more than 6 free battlefield, barrow and grave glyphs | max 10; 64 of 100 worlds have a box over 6 (median of world maxima 7) | max 10; 60 of 100 | max 10; 18 of 20 worlds | **miss** as measured, see below |

LM8 method and reading. For each world I took the `derived_site` rows of kinds 11 (battlefield), 12 (barrow) and 14 (grave), grouped them with the reference's `site_groups` (greedy in id order, radius 6, at least 7 members), and took the free ones (not in a group). I then found the largest count of free sites in any 13 x 13 box of the map at the present year. This is a map-level count at the CLI's form, not an image count: it ignores the burial offset and any glyph that a settlement glyph hides. The cause is structural: a group needs 7 sites within Chebyshev 6 of one seed. A 13 x 13 box that is not centred on a site can hold 7 to 10 sites, none of which has 6 others within radius 6. So the grouping rule does not bound the box count as spec 19 words it. Free glyphs per world: median 122 (A), 114.5 (B), 563 and 510 (X); grouped sites median 15, 14, 191 and 117.5. The lead may want to read the bound differently (a box centred on a site) or restate it; I did not test that reading.

## Reported only (spec 19, A and B at 1024; X at 2048)

- Marks per world: median 388 (max 993) A, 405 (820) B, 1,674 and 1,809 (3,137) X.
- By kind, median (max), A: battlefield 85.5 (349), plague 149 (356), famine 60 (131), sacked 13 (59), ruin 24 (68), ravaged 68.5 (157), refuge 1 (6), corrupted 2 (7). B: 85 (292), 154.5 (392), 61.5 (118), 12 (57), 22.5 (71), 57 (160), 1 (5), 1 (6).
- By source, median/max, A: M1 85.5/349, M2 149/356, M3 60/131, M4 13/59, M5 24/68, M6 61/146, M7 4/11, M8 2/5, M9 1/4, M10 0/4, M11 to M13 0/2, M14 0/4, M15 0/3. Corrupted marks present by source in A (B): M11 31% (18%), M12 19% (17%), M13 9% (14%), M14 24% (25%), M15 45% (39%); M8 92% (83%).
- Region marks per world median 2 (max 5 in A, 6 in B, 7 at X); of kind 6 pooled 193 (A) and 179 (B), of kind 8 22 and 20.
- Refuge marks against kind-7 sites and 42 events: 135 of 135 (A), 148 of 148 (B).
- Blights by strength (1, 2, 3): A 16/14/5, B 7/8/4 (the other values in the `strength` column belong to the other corrupted sources). Worlds with a blight 31 (A), 18 (B).
- Most marks at one cell: median 12, max 33 (A); median 12, max 36 (B); 15 and 16.5 median, max 17 and 52 (X).
- `radius_p50` median 4; `radius_max` at most 80.
- File growth of seed 0: 6,893,568 to 6,905,856 bytes (+12,288, 0.18%) at 1024; 26,034,176 to 26,058,752 (+24,576) at 2048.

## The hash cases and the witnesses

All eight mark kinds are present in 13 of the 21 cases for kinds 1 to 6 (the eight `empty-*`/`pattern-*` cases have no history), refuge and corrupted in 6 each. Sources M1 to M6 are in all 13, M7 in 12, M8 in 10, M9 in 6, M10 in 3, M11 in 2 (`geo-seed-1-1024`, `p6-bridge-1024`), M14 in 1 (`p5-monsters-high-1024`), M15 in 5 (`fa-orders-exile-1024`, `geo-seed-42-512`, `p5-monsters-high-1024`, `p6-bridge-1024`, `p6-sea-1024`). **M12 and M13 are in none of the 21 cases.** M8 (needed by the spec), M11 and M15 are covered.

Spec 21 asks for one 1024 case holding all of M8, M11, M12, M13, M15 if any is missing. No generated 1024 world of seeds 0 to 199 holds all five. Seed 68 at 1024 holds M8 (3), M11 (1), M12 (1) and M13 (1) and no M15 (`by_source = 144/144/80/23/54/146/8/3/4/0/1/1/1/4/0`); it is the only seed of 200 with both M12 and M13. Seed 68 would complete the set together with the existing M15 cases. I added no case.

## Notes and what was not run

- LM2 at 2048 covers seed 0 only. `LandMarkIndex::load` under 50 ms (LM7) was not measured.
- Not run, as instructed: slow suites, full debug suites (directed sets only on `linux-clang-release`, `linux-gcc-debug`, `linux-clang-debug`), `gdext`, Windows, CI.
- LM8 is my own reading of the box count; it is not the viewer's or the CLI's image.
- LM6 uses `dbstat` page counts, which overstate the byte size.
- The asan suite ran with the `-O1` preset as configured.

# Part B. Can 2048 become the default size

Seeds 0 to 19 at 1024 and at 2048, same binary (`linux-gcc-release`), default settings. Values from each world's report `[stats]`, `[derived_sites]` and `[land_marks]`; "betrayals" is `alliances_betrayed` over lapsed + broken + betrayed + ended with the realm; "living monster at end" is `monsters_alive` above 0; summary lines are the lines of the summary history report. Median with (min to max). "Outside" counts the 2048 worlds below the 1024 minimum or above its maximum; since land area is four times larger, most counts are expected to be outside, so the ratio of medians is the useful column (4 means the same density per area).

| metric | 1024 median (min..max) | 2048 median (min..max) | ratio of medians | 2048 outside 1024 range |
|---|---|---|---|---|
| wars | 26.5 (8..47) | 104.5 (36..228) | 3.94 | 18 of 20 |
| battles | 32.5 (10..83) | 151.5 (35..407) | 4.66 | 18 of 20 |
| standing settlements | 88.5 (54..122) | 326.5 (189..413) | 3.69 | 20 of 20 |
| population | 209393 (111141..315465) | 883853.5 (589090..1321666) | 4.22 | 20 of 20 |
| civs alive | 9 (7..14) | 26 (19..41) | 2.89 | 20 of 20 |
| living monster at end (0/1) | 1 (1..1) | 1 (1..1) | 1.00 | 0 of 20 |
| largest bloc permille | 403 (243..540) | 222 (141..319) | 0.55 | 14 of 20 |
| alliances formed | 14.5 (9..28) | 56 (28..115) | 3.86 | 19 of 20 |
| betrayals % of ended alliances | 21.1 (0..100) | 10.3 (0..37.5) | 0.49 | 0 of 20 |
| vassal submissions | 1 (0..4) | 5.5 (0..13) | 5.50 | 12 of 20 |
| vassal bonds at end | 1 (0..3) | 3 (0..10) | 3.00 | 7 of 20 |
| cults founded | 4 (2..7) | 4 (2..5) | 1.00 | 0 of 20 |
| faiths changed | 0 (0..2) | 1 (0..7) | - | 4 of 20 |
| guild chapters opened | 86.5 (63..125) | 286 (167..490) | 3.31 | 20 of 20 |
| orders founded | 4.5 (1..8) | 12 (6..12) | 2.67 | 19 of 20 |
| artifacts made | 17 (8..35) | 40 (23..40) | 2.35 | 18 of 20 |
| figures | 111.5 (61..192) | 376 (178..748) | 3.37 | 18 of 20 |
| roads built | 12.5 (5..21) | 47.5 (17..86) | 3.80 | 18 of 20 |
| harbours built | 0 (0..11) | 0 (0..15) | - | 2 of 20 |
| sea routes | 0 (0..1) | 0 (0..4) | - | 2 of 20 |
| guild events | 96.5 (69..133) | 295 (173..499) | 3.06 | 20 of 20 |
| order events | 14 (1..37) | 54 (24..88) | 3.86 | 16 of 20 |
| holds lost events | 0 (0..4) | 0.5 (0..5) | - | 1 of 20 |
| summary lines | 727.5 (646..790) | 1148.5 (823..1680) | 1.58 | 20 of 20 |
| events total | 1402 (917..2242) | 5332.5 (2443..10120) | 3.80 | 20 of 20 |
| sites: battlefields | 87.5 (35..190) | 396 (103..1009) | 4.53 | 18 of 20 |
| sites: barrows | 43.5 (13..122) | 269.5 (70..572) | 6.20 | 18 of 20 |
| sites: ruins | 24 (10..58) | 86.5 (37..173) | 3.60 | 18 of 20 |
| sites: graves | 1 (0..5) | 5.5 (0..13) | 5.50 | 10 of 20 |
| sites: dungeons | 31 (21..58) | 106 (51..172) | 3.42 | 19 of 20 |
| sites: tombs | 57.5 (30..102) | 215.5 (96..474) | 3.75 | 18 of 20 |
| dungeons with content % | 33.5 (19..45.9) | 22.2 (12.4..34.8) | 0.66 | 6 of 20 |
| derived rows (sites+dungeons ev) | 222 (103..470) | 962.5 (321..2242) | 4.34 | 18 of 20 |
| marks: battlefield | 87.5 (35..190) | 396 (103..1009) | 4.53 | 18 of 20 |
| marks: plague | 152 (75..296) | 717 (254..1306) | 4.72 | 19 of 20 |
| marks: famine | 62.5 (30..107) | 252.5 (79..389) | 4.04 | 19 of 20 |
| marks: sacked | 14 (5..38) | 52.5 (14..124) | 3.75 | 16 of 20 |
| marks: ruin | 24 (10..58) | 86.5 (37..173) | 3.60 | 18 of 20 |
| marks: ravaged | 82.5 (21..121) | 183 (110..361) | 2.22 | 18 of 20 |
| marks: refuge | 1 (0..5) | 0 (0..3) | 0.00 | 0 of 20 |
| marks: corrupted | 1 (0..6) | 4 (0..9) | 4.00 | 3 of 20 |
| marks total | 388.5 (248..698) | 1744 (609..3137) | 4.49 | 19 of 20 |
| covered_land_permille | 85.5 (39..151) | 58 (41..101) | 0.68 | 0 of 20 |
| wall s | 47.8 (45.2..50.5) | 191.6 (123.8..228.9) | 4.01 | 20 of 20 |
| user s | 27.9 (27.4..28.5) | 116.2 (113.9..124.1) | 4.16 | 20 of 20 |
| sys s | 0.2 (0.2..0.2) | 1.4 (1.2..1.5) | 7.16 | 20 of 20 |
| peak MB | 153.3 (152.4..156.9) | 557.8 (550.3..572.8) | 3.64 | 20 of 20 |
| file MB | 6.5 (6.4..6.7) | 25.2 (24.6..25.9) | 3.85 | 20 of 20 |

Times, memory and size at the two sizes. The sweep's wall seconds (1024: 47.8 median; 2048: 191.6) were taken with load average 25 to 30 and mean nothing; the table above holds them only for completeness. The quieter seed 0 runs (load about 10): 1024 user 27.8 s, wall 15 to 25 s; 2048 user 113.9 s, wall 91 to 103 s (the generator is multi-threaded). Peak resident memory (`/usr/bin/time -v` `%M`): 153 MB at 1024, 558 MB at 2048 (max 573). File size: 6.5 MB at 1024, 25.2 MB at 2048. So 2048 costs 4.2 times the processor time, 3.6 times the memory and 3.9 times the file.

## Numbers at 2048 outside a stated bound

Bounds are from `CLAUDE.md`; they were set for 1024.

- Wars median 104.5; the 1024 bound is median 23 to 28 (ratio 3.94, so same density per area).
- Standing settlements median 326.5 (bound at least 81 at 1024) and population 884,000 (bound at least 205,000); both above, as area predicts.
- Figures: median 376, max 748; the bound restated to 320 for most figures in a world is exceeded in 13 of 20 worlds.
- Artifacts made: median 40, max 40. The stated cap is 40; every world at or near it (median at the cap), so the cap, not the world, decides the count.
- Orders founded: median 12, max 12; `world_orders_max` is at most 12, so the cap again decides.
- Guild events: max 499 against the bound of 400 (P6 recorded 389 in one 2048 world); 1 of 20 worlds is above 400 (median 295).
- Dungeons with content: median 22.2% at 2048 against 33.5% at 1024 (SD11's bound is at least 25% median at 1024); below it.
- Cults founded do not grow with area (median 4 against 4) and faith changes only slightly (1 against 0); vassal submissions grow 5.5 times; the other families grow about 4 times.
- Summary report: median 1,148.5 lines against 727.5 (about 1.6 times, since the summary has a size budget); the old `civs4` bound of 1,150 lines is touched by the median.
- Largest bloc median 222 per mille at 2048 (403 at 1024): well inside the soft bound 700 and the hard bound 800. Betrayals 10.3% of ended alliances (bound 20%): inside. Holds lost at most 5 in a world (bound 8), order events at most 88 (default cap 150): inside. A living monster at the end in 20 of 20 at both sizes.
- Harbours and sea routes: median 0 at both sizes (max 15 harbours and 4 sea routes at 2048 against 11 and 1), so the sea is as thin as the P6-02 review found.

## Plain reading

Population, settlements, wars, battles, alliances, guild chapters, roads, sites and marks all scale with the area, within 3.7 to 4.7 times. The history is not different in kind at 2048, and the P6 products (land marks, derived sites) behave: marks cover a smaller share of the land (58 against 85.5 per mille), every battle and blight is marked, and `check-world` is clean in all 20 worlds. Three things do not scale and should be looked at before the default changes: the caps on artifacts (40) and orders (12) are reached in most worlds, so a 2048 world has the same count of those as a 1024 one with four times the realms; cults barely grow; and dungeon content falls to 22%. Figures and guild events exceed their 1024 bounds. Cost is four times in time, memory and file, which a player pays at every new world (about two minutes of wall time at 2048 on this machine under load). I did not measure: 2048 on other seeds beyond 0 to 19, any 2048 variant set (turbulent, `--monster-pressure`), the viewer or the 3D track at 2048, load time of a 2048 world file by the viewer, the 4096 map, or a second compiler's time at 2048. The decision is Paul's.

## Follow-up: hash case and 2048 identity

**Hash case.** `p6-marks-1024` (seed 68, `--map-size 1024`, default settings) is the twenty-second case, added to `tools/ci/world-hashes.sh` (`HIST_CASES` and the case line, after `p6-bridge-1024`) and to the case count of `tools/worldgen-cli/tests/cli_history_test.cpp` (22). `world-hashes.sh local` over `linux-gcc-release`, `linux-clang-release`, `linux-gcc-debug`, `linux-clang-debug` and `linux-clang-asan`: all 22 cases identical (6 files each). Recorded in `worldgen/tests/golden/p3-worlds.txt`: `p6-marks-1024 6ce4e5d31957595b5907b69512ad152783cdb56df71fb12f850f0cfc39e75f86`; `expect` is ok on all five presets. After rebuilding `linux-gcc-release`, the CTest entries `worldgen-cli-tests-history-settings`, `worldgen-cli-tests-other` and both partition checks pass.

**Sources in the world file.** The report's `by_source = 144/144/80/23/54/146/8/3/4/0/1/1/1/4/0` gives M11, M12 and M13 one mark each. Checked in the database (`land_mark` joined to `event`): M12 is mark 413 (kind 8, event 1496, event kind 43 with `rule` value 8, strength 2500); M13 is mark 501 (kind 8, event 1805, which is the `origin_event` of site 85, a kind 7 site; strength 261, the span-based value). The other three kind-43 marks have rule 7 (kind 6). M8 and M11 are as the first section counted them (M8 3, M11 1). Seed 68 holds no M15, as noted; the existing M15 cases cover it.

**Identity at 2048, seeds 1 and 2** (0.46.0 binary with the base data root against 0.47.0 `linux-gcc-release`): `hash --detail` differs only in `file`, `schema`, `table meta` and the new `table land_mark`; every other line is identical. With seed 0 (earlier section) LM2 is complete for seeds 0 to 2.
