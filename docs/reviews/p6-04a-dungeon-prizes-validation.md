# P6-04a dungeon prizes: validation

Generator 0.48.0, schema 25. Branch `p6/04a-dungeon-prizes`, head before this review 2615b562 (validation goldens commit 2307a385). Validation specialist (Sonnet), 2026-12-15. Work files: `~/.cache/the-unmapped/out/p6-04a/val/` (`chain1.sh`, `chain2.sh`, `chain-summary.txt`, `wh-local.log`, `an.py`, `anA.txt`, `anB.txt`, `id.sh`, `pz10.sh`, `pz/`, sweep worlds `sw/`). Times are on a loaded machine; user seconds are reliable to about +-0.5 s.

# Part A. The gate

All gate items pass. No hard target fails. Three bounds (PZ5, PZ7 cache share, PZ4 lower sets) are read at the lead's restated values, see the table.

| Item | What ran | Result |
| --- | --- | --- |
| Builds | five Linux presets | all rc 0 |
| Hash comparison | `world-hashes.sh local`, five presets | all 22 cases identical across 5 presets (6 files each for history cases). A first run failed only from stale output files of an earlier killed run (`already exists`, one disk I/O error); rerun on a cleared directory is clean |
| Goldens recorded | `p0-worlds.txt`, `p1-worlds.txt`, `p3-worlds.txt` (22 lines); pins in `db_determinism_test.cpp` (5) and `stages_pipeline_test.cpp` (2); the CLI tests (`cli_golden_test`, `cli_p1_generate_test`) read the golden files and needed no edit | legitimate: schema 25, generator 0.48.0 and the new empty `dungeon_prize` table move every file hash, `empty-*` included. No other golden file touched; no other golden failure |
| ctest full default | `linux-gcc-release` 158 of 158; `linux-clang-asan` 158 of 158 | pass |
| ctest directed (`prizes\|sites\|marks\|golden\|partition`) | `linux-clang-release`, `linux-gcc-debug`, `linux-clang-debug`: 32 of 32 each | pass |
| `world-hashes.sh expect` | five presets | rc 0 on all |
| Slow | `worldgen-tests-slow-prizes` on `linux-gcc-release` | pass, 281 s |
| Lint | `determinism_lint.py --self-test` and the scan | rc 0, rc 0 |
| Identity (PZ9) | seeds 0 to 9 at 1024 against 0.47.0 (its own data root); `hash --detail` | every line equal except `file`, `schema`, `table meta`, `table dungeon`, `table dungeon_prize`; on seeds 3, 5 and 8 also `derived_site`, `site_layout`, `event_site`, and there the new rows are checked to be only: derived_site kind 16 rows, their site_layout rows, and event_site rows of a den or `link` 4 (no old row changed or removed). The other seven seeds have no den or carried relic |
| Threads | seeds 0 to 2, `--threads 1` against default | byte-identical (`cmp`) |
| Sweep | 200 worlds at 1024 (`--until sites`) | 0 failures |

# Part B. Targets (A = seeds 0 to 99, B = 100 to 199, 1024)

| # | Bound | A | B | Verdict |
| --- | --- | --- | --- | --- |
| PZ1 | artifact prize in at least 50% pooled | 71% | 66% (pooled 68.5%); ceiling (worlds with a qualifying artifact) 57% and 54% | pass |
| PZ4 | content per-world median 60% to 90% | 61.95% (619.5 per mille), min 45.1% | 60.55% (605.5), min 38.0% | pass, close to the floor in B |
| PZ5 | spec: no goal above 45%; restated: cache at most 55% | cache 54.0% of 1,870 goal rows (book 20.2, hoard 8.6, artifact 7.0, item 7.2, seal 3.1) | cache 53.2% of 1,720 (book 20.2, item 8.8, hoard 9.0, artifact 6.5, seal 2.3) | fails the spec's 45%, passes the restated 55%; margin 1 to 2 points |
| PZ6 | all-book worlds at most 5% | 0 of 100 | 0 of 100 | pass |
| PZ7 | item worlds at least 80%, cache worlds at least 90% | 98%, 100% | 96%, 100% | pass |
| PZ7 | spec: neither kind above 70% of lesser prizes; restated: caches at most 80% | 77.2% (1,113 caches, 328 items) | 74.4% (999, 344) | fails 70%, passes the restated 80% |
| PZ7 | no item class above 40% of items; no cache kind above 50% | class max 37.5%; cache kind max 49.6% (coin) | 34.6%; 49.7% (coin) | pass; coin is 0.3 to 0.4 points under the bound |
| PZ8 | worlds with a depth-3 dungeon at least 50% | 99% | 99% | pass |
| PZ10 | prize plus den rows at most 20 KB; at most +0.3 s (1024), +1 s (2048) | see Part C | | pass |

Dungeons per world median 31 (A) and 29 (B); dungeons with content median 20 and 18.

# Part C. Reported

Carried relics, dens, tenants: carried relics in 29 worlds (A; 9 at the artifact's own lair, 23 at a neighbouring lair; a world may have both) and 17 (B; 6 and 13); worlds with a den 39 (A, 52 dens) and 43 (B, 57 dens); tenants by rule 67 and 63 of the dens' dungeons in A, 67 and 65 in B (script column `tenants67`, read as the count of dens or dungeons tenanted by the rule; the script prints two figures, 67 and 63 in A, 67 and 65 in B).

Floor (L-P10a). `prizes.floor_applied` = 1 in 5 worlds of A (seeds 0, 25, 36, 52, 80) and 9 of B (121, 123, 124, 126, 142, 144, 165, 193, 197). Every floor world has exactly one item row (kind 3), in a fallen-fortress dungeon (origin 3), quality 1, figure 0: the signature of source 16, so step 2 is 14 worlds and step 1 none. The database holds no source code, so this is a signature, not a read of the source; step 1 would show as an item in another origin or with a figure. No floor world lacks both an artifact and an item.

Poorest worlds (all of them are floor worlds): set A, seed 25: 5 dungeons with content, 5 prize rows (set median 20 and 16); set B, content minimum 7 (seed 124), prize rows minimum 2 (seed 142), medians 18 and 15. The floor worlds have no den and no carried relic.

PZ10 (release, `generate`, default settings, user seconds, 0.47.0 against 0.48.0): 1024 seeds 0 to 4: 26.56/26.58, 26.83/26.88, 27.00/27.07, 26.35/26.38, 26.07/26.12 (mean +0.04 s). 2048 seeds 0 and 1: 105.27/105.25 and 108.16/108.21 (+0.0 s). File size: +4,096 bytes on every one of the 7 worlds (one new page; 0 to 2 dens). `dungeon_prize` payload 173 to 274 bytes at 1024 (one 4 KB page) and 712 to 822 at 2048; den rows add 20 to 60 bytes of payload in `derived_site`, `event_site` and `site_layout` together. Far under 20 KB.

Hash cases. Of the twenty-two cases (all compared identical), dens are held by `fa-orders-exile-1024` (2) and `geo-seed-42-512` (1); a carried relic (`event_site` link 4) by `p5-monsters-high-1024` (2), `p6-bridge-1024` (1), `p6-marks-1024` (1) and `p6-sea-1024` (2); a floor item by `geo-seed-0-512`, `hist-races-elf-orc-1024` and `hist-span-2000-512` (`floor_applied` 1). All three are covered across the set, but no one case holds all three, and no sweep world does either (floor worlds are the poorest, with no den or carried relic). A den together with a carried relic: sweep seed 5 at 1024 (also 10, 22, 33, 58). No case was added.

# Findings

1. PZ5 and the PZ7 cache share miss the spec's own bounds (45% and 70%) and pass only the restated 55% and 80%; the cache is 53 to 54% of goals, so the restated bound has about one point of margin. Coin is 49.6 to 49.7% of cache kinds against 50%.
2. The 0.48.0 sources of the floor cannot be read from the database; the step split is by row signature. If the lead wants it exact, a meta key for the step would be needed.
3. The first `world-hashes.sh local` run left stale `.db` files that fail the next run; `rm -rf` of the output directory is needed between runs.
