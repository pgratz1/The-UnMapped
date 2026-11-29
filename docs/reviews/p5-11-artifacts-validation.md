# P5-11 artifacts: validation (generator 0.31.0)

Validated on 2026-11-28 and 29 on branch `p5/11-val` from `p5/11-int` at 7df211f (engine unchanged by validation). Generator 0.31.0, schema 15, history report v12. Spec: `docs/specs/p5-11-artifacts.md`; calibration: `docs/reviews/p5-11-calibration.md`; integration: `docs/reviews/p5-11-integration-notes.md` (part 4).

Verdict: **pass, with the misses of section 5.** All five Linux presets are green (67 of 67 each), the slow suite on `linux-gcc-release` is green (24 of 24), both lint commands are clean, the sixteen world-hash cases are identical across the five presets and are recorded, and all 446 sweep worlds generated and reported (`report --history --level full` included) with exit 0 and empty stderr. No stage-logic defect. Windows and MSVC were not available: cross-platform equality is proven across five Linux presets only. `gdext-headless-check` is not built (extension off).

Machine: 6 cores shared with other agents; builds and ctest `-j 3`, sweeps at most 3 in parallel. Every time below is under load, so the debug entry times are upper bounds.

## 1. Presets and suites

| Preset | Build | `ctest` (67 entries) |
| --- | --- | --- |
| linux-gcc-release | 1,473 s | **67 of 67** (2,055 s) |
| linux-clang-release | 1,604 s | **67 of 67** (1,193 s) |
| linux-gcc-debug | 1,447 s | **67 of 67** (4,019 s) |
| linux-clang-debug | 1,176 s | **67 of 67** (4,024 s) |
| linux-clang-asan | 1,809 s | **67 of 67** (1,717 s), no sanitizer report |
| linux-gcc-release `-L slow -j 3` | built | **24 of 24** (3,301 s; longest `-slow-relations` 993 s, `-slow-pantheon` 801 s, `-slow-alliances` 759 s, `-slow-figures` 703 s) |

Determinism lint: self-test 22 snippet files, 0 failures; scan 200 C++ files, 13 CMake files, 0 findings.

Test-side fixes made here (no file under `worldgen/src`, `worldgen/include`, `tools/worldgen-cli/src` or `game/data` changed): the hash constants that integration left for validation. `worldgen/tests/db_determinism_test.cpp` (`GOLDEN_CASES`, five hashes) and `worldgen/tests/stages_pipeline_test.cpp` (the two hashes of worlds with no data, and the comments "generator 0.31.0, schema 15") take the values the tests printed; the empty-seed-0 value (173d8b17...) is the same in both tests, an independent confirmation. The CLI tests (`cli_golden_test`, `cli_p1_generate_test`) read `p0-worlds.txt` and needed no edit. Why they changed: every world file carries the generator version, the schema version and the content hash of the shipped `game/data`, all of which moved with 0.31.0.

## 2. Hashes and goldens

`tools/ci/world-hashes.sh generate` for each preset, then `compare` over the five: **all 16 cases identical** (detail lines, world report, both history reports, territory and markers hashes; 6 files compared per case). `world-hashes.sh expect linux-gcc-release` matches the re-recorded files (16 ok). Recorded: `worldgen/tests/golden/p0-worlds.txt` (8), `p1-worlds.txt` (4), `p3-worlds.txt` (4). No other golden was touched.

| Case | SHA-256 |
| --- | --- |
| empty-phrase | `7b658a2d2089cae9556708fb84862f4971b4321340df01bdf67391f8fa53a9db` |
| empty-seed-0 | `082276024b6d42afef650e6b5c2aee5ca2f340bef48cb2208a3103ef37d3e00b` |
| empty-seed-0-512 | `bb5ab264b9f64ace4450451730d3bc2ad725e70897c437ffa685b7bc3a2b42c8` |
| empty-seed-1 | `2bb4d3863a90236e5f6acf896c3a9d108d82398b325666d36ccd5ee9331521de` |
| empty-seed-42 | `207d7aeaaa9364f5c628cf4aa2a33c8d15082e6eb7f98f481f763a983b559f4f` |
| empty-seed-max | `4a934b768c9e8f1403af58b2b5f34f30da1a425658e52ecc22fc53174f213d2f` |
| geo-phrase-512 | `b4b2f39b8644881b5d683f11740390d37ac9fe958d5fe07fe986923434650348` |
| geo-seed-0-512 | `f6942c8c9525281b1bb71843c62eadf9176d0f2447362102eca6e879a5849894` |
| geo-seed-1-1024 | `f6eff2927b1bbaef4094433339911e0587f8b6dabb879d1fc8cb866e37977155` |
| geo-seed-42-512 | `6f5dfe190e9a523c56fe95e96f463bc54d67b27e56a413732e3b7692ba305664` |
| hist-dense-1024 | `b21c041a251fb1fffc6597133954080424f317bd0d6e7ab1a1c4b36fce71b76d` |
| hist-races-elf-orc-1024 | `07f54730cda6e5735b5fafda7fa884a5abcd78522d4f72c95cb720bdb498535c` |
| hist-span-2000-512 | `f51fe00bbac4bbc9325885b7e50f519c0c9683fd9940d33c5de5f7c630878ac8` |
| p5-monsters-high-1024 | `413af67a5d3bef791342c27e8c1811909c6293345dca6c074569c57c093b311f` |
| pattern-seed-0 | `0bd305c7e4763001ecc395302289c0295890192bafdcaf29535510c218c80b99` |
| pattern-seed-42 | `6c602dfe04ad138d94f1a6fa7e8d2533fd55ac34cb665f508418db229c5564d4` |

Phrase world "The Unmapped" (1024, `--data game/data`): file hash `e9f66c274271df248d968718d4ef319854ca1930739597fa949a8df967cfb7b8` (0.30.0: `28027c74...`; the README hash needs updating by the lead); files in `/home/pgratz/.cache/the-unmapped/out/p5-11-validation/phrase/`.

## 3. Sweeps

Release build (gcc), `generate --map-size N --data game/data`, `report --history` at both levels, then the calibration's `m12.py` metrics and `agg10/11/12.py` tables (copied unchanged from `p511-calib2`): default seeds 0 to 99 (A) and 100 to 199 (B); 20 worlds each at 512, `--event-intensity turbulent`, `--monster-pressure high`, `--divine-activity meddling` and `distant`; 10 at 2048. **246 + 200 = 446 worlds, 0 generate or report failures, no stderr.** Tables: `/home/pgratz/.cache/the-unmapped/out/p5-11-validation/sweep/<tag>/table.txt`.

Timing (under load): mean wall per world 8.7 s at 512, about 25 s at 1024 (three in parallel), 32 s turbulent, 115 s at 2048.

## 4. Targets

A = seeds 0 to 99, B = 100 to 199; counts per 100 worlds. The A column reproduces the calibration review's last table exactly (same numbers on a fresh build), which is a further determinism check.

| Target | Bound | A | B | Result |
| --- | --- | --- | --- | --- |
| AR1 artifacts a world: median; max | 8-20; <=40 | 16; 40 | 19; 40 | pass |
| BR1 worlds with a corrupted general or hero; max in one | 25-55; <=12 | 41; 12 | 52; 8 | pass |
| Corrupted heroes per 100 worlds | >=10 | 13 | 17 | pass |
| CR2 corrupted rulers: max in one world (median) | <=12 | 9 (1) | 11 (1) | pass |
| AR3 artifacts that changed hands | >=26% | 30.4% | 26.8% | pass |
| God-made share of artifacts | <=25% | 16.3% | 17.8% | pass |
| AR8 figures, max in a world | <=320 | 274 | 227 | pass (the 250 of P5-06 is exceeded on A) |
| CU6 prophets among founders | <=70% pooled | 67.6% | 65.0% | pass (pooled 66.2%) |
| C1 wars median | 23-28 | 25.5 | 25.0 | pass |
| T16 repeated battles per thousand | <=2 | **3.03** (12 of 3,964) | 1.04 | **A misses** (calibration measured the same) |
| G2 standing median; population median | >=81; >=205,000 | 85; 215,983 | 86.5; 208,324 | pass |
| T18 summary median; max (lines) | reported | 672.5; 827 | 686.5; 813 | - |
| M4a living monster at the end | >=85 | 98 | 97 | pass |
| M4b lair on a former settlement | avg >=65, each >=60 | 73 | 77 | pass |
| Monsters slain by heroes (share of slain) | >=25% | 33.8% (177 of 524) | 33.6% (181 of 538) | pass |
| CR1 worlds with a corrupted ruler | 20-60 | 52 | 54 | pass |
| CR0 worlds with an evil artifact | >=50 | 83 | 84 | pass |
| BR2 worlds with a sack citing a corrupt general | >=5 | 13 | 8 | pass |

Guards carried from P5-07 and P5-08 (all as measured): PN1 acts median 13 and 13 (max 31); CU1 3 and 3.5; CU5 hidden cult at the end 19 and 24; FU2 renewals median 6.5; DP1 depth-3 mines 42 and 51; DP2 wakings 48 and 60 (average 54, inside 25-55); DP4 holds lost 18 and 30 worlds, **most in one world 4 and 5** (bound 4); DP5 realms ended by the deep 0 of 143 and 1 of 156; GW2 goblin share of wakings 10.3% and **7.6%**; goblin regions median 13 and 13.5 (guard 12); dwarves in an alliance or trade 89% and 91%; AL5 wars with an ally 29.8% and 32.6%.

### Option sets (20 seeds each, 10 at 2048)

| Set | Artifacts median (max) | Worlds with a corrupted ruler (max) | Worlds with a corrupted bearer (max) | Other |
| --- | --- | --- | --- | --- |
| 512 | 10.5 (22) | 8 (11) | 8 (6) | wars median 15, standing 34, summary median 578.5 |
| turbulent | 25 (40) | 13 (**17**) | 13 (**12**) | wars 36, standing 78.5, summary 728.5, T16 3.1 per thousand (5 of 1,619) |
| `--monster-pressure high` | 17 (34) | 5 (5) | 10 (5) | wars 21.5, standing 76 |
| `--divine-activity meddling` | 18 (40) | 14 (8) | 10 (6) | wars 22.5, standing 84.5 |
| `--divine-activity distant` | 15 (38) | 5 (6) | 4 (4) | evil artifact in 8 of 20 worlds |
| 2048 (10) | 40 (40) | 7 (11) | 8 (9) | wars 112.5, standing 325.5, summary 1,120 |

No refusal, crash or reader error in any set.

## 5. Findings

Misses against the default bounds, as measured:
1. **T16 on A**: 3.03 repeated battles per thousand (12 of 3,964), bound 2; B 1.04. The calibration measured 3.03 on A as well; reported, not tuned.
2. **AR8 on A**: most figures in one world 274 against P5-06's 250 (the lead's bound for this stage is 320; B 227).
3. **DP4 on B**: most holds lost in one world 5 (bound 4); P5-07's and P5-08's B samples had 4. **GW2 on B** 7.6% (bound 10%, 7.2% in P5-08; the lead accepted 6%). Goblin region median 13 and 13.5 against the 12 guard (P5-08: 12 and 14).
4. **Turbulent set**: 17 corrupted rulers and 12 corrupted bearers in one world (default-world bounds 12 and 12; the second is at the bound); the sets were never bounded.
5. **Narrow margins**: AR3 on B 26.8% against 26%; BR1 on A max exactly 12; CR2 max 11 on B.
6. **Debug time**: see section 7.

## 6. Defects

None in stage logic. **D1 (test infrastructure, fixed)**: the stale hash constants of section 1.

Incident, mine: a `pkill -x ctest`/`pkill -f` while restarting the debug test run may have killed another agent's `ctest` or test processes on this machine; nothing was lost on this side (the gcc-debug run was restarted from scratch).

## 7. Longest entries on `linux-gcc-debug` (under load; limit 3,600 s on MSVC Debug, which runs at about 4 to 5 times this speed)

| Seconds | Entry |
| --- | --- |
| **657** | `worldgen-tests-figures-property` |
| **539** | `worldgen-tests-figures-p504a` |
| 493 | `worldgen-tests-alliances-property` |
| 485 | `worldgen-tests-artifacts-property-b` |
| 476 | `worldgen-tests-relations-p504a` |
| 405 | `worldgen-tests-alliances-p504a-b` |
| 403 | `worldgen-tests-relations-golden` |
| 387 | `worldgen-tests-depths-property-a` |
| 384 | `worldgen-tests-pantheon-property-c` |
| 371 | `worldgen-tests-depths-property-b` |
| 362 | `worldgen-tests-pantheon-property-b` |
| 350 | `worldgen-tests-other` |
| 333 | `worldgen-tests-depths-property-d` |
| 327 | `worldgen-tests-depths-property-c` |

Two entries are above the 500 s flag (`-figures-property` 657 s, `-figures-p504a` 539 s); at 4 to 5 times that is 2,600 to 3,300 s for the first, close to the 3,600 s timeout (P5-07 flagged the same entries). Both were measured with three other jobs running, so the quiet figure is lower (P5-08: 469 and 391 s). `-artifacts-property-b` (485 s) is the longest of the P5-11 entries. `linux-clang-debug` longest: `-artifacts-property-b` 513 s, `-figures-property` 489 s. Recommendation: split `-figures-property` before the next stage adds tests to it.

## 8. Not measured

Windows and MSVC; `gdext-headless-check`; the reference `check-world` scripts on the sweep worlds (integration part 4 ran 53 of 53); no map images (no geography change); `--event-intensity calm`, `--monster-pressure low`.

## 9. Artifacts

`/home/pgratz/.cache/the-unmapped/out/p5-11-validation/`: `logs/` (builds, `ctest-*.log`, `ctest-slow.log`, `hashcompare5.log`, `ctest-times.txt`, `build-times.txt`), `sweep/<tag>/` (`table.txt`, `all.jsonl`, per-seed `summary.txt`; tags A, B, s512, turb, high, med, dist, s2048), `scripts/`, `phrase/` (world file, `world.report.txt`, `summary.txt`, `full.txt`, `hash.txt`), `critic/` (12 worlds, `sN/summary.txt` and `full.txt`, and `INDEX.txt`).
