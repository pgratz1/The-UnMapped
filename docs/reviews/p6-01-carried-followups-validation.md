# P6-01 carried follow-ups: validation

Generator 0.43.0, schema 20, history report v22, branch `p6/01-followups` (validated at 90817262; head then 6a4d9820 plus the goldens recorded here). Logs, sweep worlds and scripts: `~/.cache/the-unmapped/out/p6-01/` (`t1.sh`, `t2.sh`, `sweep.sh`, `sweep/`).

**Verdict: pass.** The only failures were the expected world-hash literals; recorded below, then 100% on every preset. No defect filed.

## 1. Presets and tests

| Preset | First `ctest` | After recording | Time (first run) | Longest entries |
| --- | --- | --- | --- | --- |
| linux-gcc-release | 123 of 125 | 125 of 125 | 37:00 | `-orders-fa04a-property-a` 282 s, `-close-property-a` 258 s |
| linux-clang-release | 123 of 125 | 125 of 125 | 18:41 | 142 s, 130 s |
| linux-gcc-debug | 123 of 125 | 125 of 125 | 1:26:52 | 674 s, 617 s |
| linux-clang-debug | 123 of 125 | 125 of 125 | 1:31:54 | 716 s, 653 s |
| linux-clang-asan | 123 of 125 | 125 of 125 | 38:15 | 273 s, 252 s |
| gcc-release-slow | 37 of 37 | | 55:25 | `-slow-relations` 849 s |

Failing entries before recording: `worldgen-tests-other` (`db_determinism_test.cpp:384`, `stages_pipeline_test.cpp:496`, `:509`) and `worldgen-cli-tests-other` (reads `p0-worlds.txt`), on every preset. After recording, only those two entries were rerun on all five presets (the others had passed and no source they use changed); 100%.
Timing caveat: runs shared the machine with another agent, so times are inflated.

## 2. Hashes

`world-hashes.sh local` over the five presets: all 19 cases identical (6 files each). Recorded from the `file` line of the gcc-release result: `p0-worlds.txt` (8), `p1-worlds.txt` (4), `p3-worlds.txt` (7), and six literals in `db_determinism_test.cpp` (five) and `stages_pipeline_test.cpp` (two lines). The values moved because `meta` carries the version and the shipped content hash (the 71 and 85 templates changed). `world-hashes.sh expect linux-gcc-release`: all ok. No other golden touched.

## 3. Invariant I1

Against the 0.42.0 CLI (`fa-05` build, `game/data` of that checkout, version confirmed 0.42.0): seeds 0 to 19 at 1024 and seeds 100 to 104 at 512, `hash --detail` lines other than `file`, `table meta` and `table event_kind` identical in 25 of 25 worlds.

## 4. Measurements

(a) "came to nothing": 1 in 100 default worlds (seed 46, kind 35 `search_abandoned`, `e1201`). Rebellion wars in the sweep: 44, ended by kind 27 peace 23, 28 truce 10, 34 war_won 9, 35 search_abandoned 1, open 1. Note count (1) equals the 35 endings (1); no truce gave the note. Accept as rare.
(b) Evil god acts (`divine_evil` stat > 0): 83 of 100 worlds. Per-world count distribution 0:17, 1:26, 2:23, 3:14, 4:5, 5:9, 6:4, 7:2. Not traced (the trace is spec 3's, separate).
(c) `world.db` size at 1024, seeds 0 to 9: min 6,680,576, median 6,795,264 (mean of the middle pair, 6,750,208 and 6,840,320), max 6,840,320 bytes. Seed 0 at 0.42.0: 6,840,320, identical to 0.43.0.
(d) Processor time (user+sys) of default 1024 `generate`, seeds 0 to 4, gcc-release: 26.02, 25.74, 26.38, 25.73, 25.27 s; median 25.74 s (bound 27.1). Wall about 9.2 s.
(e) Debug entries above 600 s: `-orders-fa04a-property-a` 674 s (gcc), 716 s (clang); `-close-property-a` 617 s, 653 s. Same as FA-05 (690 to 733 s and 638 to 681 s); under 3600 s.
