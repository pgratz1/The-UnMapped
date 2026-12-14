# P6-04 sites and dungeon records: validation

Generator 0.46.0, schema 23. Branch `p6/04-sites-dungeons`, head before this review 6ca38371 (goldens commit 3376f5bb). Validation specialist (Sonnet), 2026-12-14. Work files: `~/.cache/the-unmapped/out/p6-04/val/` (logs, sweep worlds `sw/`, summaries `sumA.txt`, `sumB.txt`, `sumX.txt`).

## Result

Pass for the per-stage gate items run here. Three soft targets are missed (SD2, SD4 sanctum on A, SD6); each is reported, not tuned (spec 21.3). No hard target fails.

| Item | What ran | Result |
| --- | --- | --- |
| Builds | five Linux presets | all rc 0 |
| Hash comparison | `world-hashes.sh local` over the five presets (14 min 45 s) | all 21 cases identical across 5 presets, 6 files each |
| Goldens recorded | `p0-worlds.txt`, `p1-worlds.txt`, `p3-worlds.txt`; the pins in `db_determinism_test.cpp` (5 hashes) and `stages_pipeline_test.cpp` (lines 498, 511) | `expect` ok on all five presets after recording |
| Why they moved | the file hash changed on every case, including `empty-*`: new empty tables `derived_site`, `site_layout`, `dungeon`, `event_site`, schema 23, generator 0.46.0 in `meta`. Checked on `empty-seed-0` against 0.45.0: only `file`, `schema`, `table meta` and the four new tables differ | legitimate |
| ctest, full default | `linux-gcc-release` 146 of 146; `linux-clang-asan` 146 of 146 | pass |
| ctest, directed (`sites\|markers\|golden\|partition\|other`) | `linux-gcc-debug` 23 of 23, `linux-clang-debug` 23 of 23, `linux-clang-release` 23 of 23 | pass |
| Identity vs 0.45.0 | seeds 0 to 9 at 1024; 0.45.0 binary with the 0.45.0 data root from the merge-base (the old data directory is gone) | `hash --detail` differs only in `file`, `schema`, `table meta`, `table derived_site`, `table dungeon`, `table event_site`, `table site_layout`; history reports (summary and full) differ in the one `generator_version` line |
| Threads | seeds 0 to 2 at 1024, `--threads 1` against default | byte-identical |
| Sweep | 200 default worlds at 1024 and 2048 seeds 0 to 4: generate and `report` | 0 failures |
| `check-world --cli` | `p6_04_sites_reference.py`, seeds 0 to 19 of A | rc 0 on all 20 |
| Timing | seed 0 at 1024, `linux-gcc-release`, two runs each, 5 parallel jobs not running | 0.45.0 26.75 and 26.79 s user; 0.46.0 26.83 and 26.80 s user: +0.05 s (SD9 bound +1 s) |
| Size | seed 0 at 1024 | 6,877,184 to 6,893,568 bytes: +16,384 bytes (one 16 KB step; 0.24%) |

## Targets (A = seeds 0 to 99, B = 100 to 199, 1024; X = 2048 seeds 0 to 4)

| # | Bound | A | B | X | Verdict |
| --- | --- | --- | --- | --- | --- |
| SD1 | invariants 1 to 3, 10 to 13 | `check-world` clean on seeds 0 to 19 and every world loaded; the invariants were not replayed on the other 180 | | | pass on the 20; the rest rely on the ctest property entries |
| SD2 | level 1 or more at most 3% of searched rows, per-world median | 4.30% median (4.31% pooled, worst world 12.1%) | 4.43% median (5.07% pooled, worst 22.0%) | 4.39% pooled | **miss** |
| SD3 | barrows 20% to 60% of battles | 58.5% | 58.5% | 70.5% | pass at 1024; X over 60% (bound is for 1024) |
| SD4 | fortress and lair at least 90% | 100%, 100% | 100%, 100% | 100% | pass |
| SD4 | tomb at least 75% | 99% | 99% | 100% | pass |
| SD4 | sanctum and mine at least 30% | sanctum 28%, mine 99% | sanctum 38%, mine 99% | 40%, 100% | **miss** (sanctum, A only) |
| SD5 | living-monster dungeon in at least 90% | 99% | 95% | 100% | pass; type 3 29% / 19%, type 4 28% / 38%, type 5 48% / 49% |
| SD6 | artifact goal in at least 50% | 31% | 25% | 40% | **miss**; goals pooled none/artifact/hoard/book/seal 2650/38/168/378/58 (A), 2540/29/160/347/40 (B); worlds with hoard 82% / 87%, book 98% / 99%, seal 29% / 19% |
| SD7 | tomb beside a road in at least 50% of worlds | 73% | 70% | 80% | pass (read as: a world with at least one tomb beside a road; tombs beside a road pooled 5.2% / 4.5%); battlefields beside a road median 60.5 / 53.5 per mille |
| SD8 | four tables at most 100 KB, median | 32 KB (page count, an upper bound) | 32 KB | 72 KB | pass |
| SD9 | time at 1024 | +0.05 s | | not run at 2048 | pass at 1024 |
| SD10 | identity | seeds 0 to 9 | | | pass |
| SD11 | content at least 25%, median | 30.2% | 30.3% | 22.3% | pass at 1024 |
| SD12 | tomb share at most 50%, median | 15.0% (max 50.0%) | 15.6% (max 45.0%) | 11.7% | pass |
| SD13 | restless dead in at least 30% | 48% (139 rows) | 49% (146) | 40% | pass |
| SD14 | one tomb glyph per settlement (hard); burial grounds | median 13, max 27; largest ground median 17, max 34 | 13, 28; 18, 34 | 36, 49 | grounds reported; invariant 13 checked only by ctest and `check-world` on seeds 0 to 19 |

Reported only (21.2): derived rows per world median 218.5 and max 785 (A), 214.5 and 673 (B); dungeons median 30 and 29, max 82 and 68; dungeons by origin pooled (tomb/mine/fortress/sanctum/lair) 520/307/1398/41/1026 (A) and 494/347/1259/57/959 (B); mean levels by origin 2.04/2.44/1.19/2.00/1.08 (A); battlefields at a pass 50 of 9,824 (A), 77 of 9,306 (B); tombs all/rulers/casters 6582/6014/568 (A); inhabitants pooled none/monster/horror awake/sealed/cult/restless 2744/283/27/58/41/139 (A).

## Witnesses in the twenty-one hash cases

All six are present, at 1024 as well as 512, so no case needs adding: a battlefield and a barrow in 13 cases; a burial ground of two or more tombs in 13 cases; a restless-dead dungeon (type 5) in six (`fa-orders-exile-1024`, `p5-monsters-high-1024`, `p6-bridge-1024`, `geo-seed-1-1024` and two 512 cases); a hoard goal in seven (including `fa-orders-exile-1024`, `p5-monsters-high-1024`, `p6-bridge-1024`); a grave in seven (including `fa-faith-corruption-1024`, `fa-orders-exile-1024`, `p6-sea-1024`). Seeds 9, 16, 18, 19, 21 and 22 at 1024 each hold all six, if the lead wants one for a later case.

## Notes and what was not run

- The SD2 figure is mine: searched rows are derived rows less ruler tombs that share an earlier tomb's cell; `sites.fallbacks` is the numerator. It counts every fallback as level 1 or more, and level-3 rows are not separable from the database, so the list of level-3 seeds and ids that 21.1 asks for is not given. If the lead reads SD2 as level 1 only, the true figure is lower.
- Not run, as instructed: slow suites, full debug suites, gdext checks. Directed sets on the debug and `linux-clang-release` presets, not the full suites.
- Not run: `check-world` on seeds 20 to 199, the invariants on 2048 worlds, the SD9 timing at 2048, the 2048 variant sets, a quiet-machine timing (the machine was otherwise idle for the timing runs), the barrow calibration round (SD3 passes), any Windows preset (none available here).
- SD8 uses `dbstat` page counts, so it overstates the true byte size.
- Not measured: battlefields by anchor other than pass, tombs per realm, graves by the holder's status, hoard goals dropped by L-S10.
- Whole-database cross-compiler comparison is the 21 cases only; the 200-world sweep ran on `linux-gcc-release`.
