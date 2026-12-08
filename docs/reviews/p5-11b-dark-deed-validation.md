# P5-11b the dark deed: validation (generator 0.33.0)

Validated on 2026-11-30 on branch `p5/11b-val` from `p5/11b-int` at ecd21b1. Generator 0.33.0, schema 15, history report v14, event kind 120 `tyranny`, the value `deed` on kind 117. Spec: `docs/specs/p5-11b-dark-deed.md` (targets 13.1); calibration: `docs/reviews/p5-11-calibration.md` ("P5-11b"); integration: `docs/reviews/p5-11b-integration-notes.md`. Model: `docs/reviews/p5-11a-artifact-followups-validation.md`.

Verdict: **pass, with the misses of section 5.** `linux-gcc-release` and `linux-clang-debug` build clean, the sixteen world-hash cases are identical across the two and are recorded, `ctest --preset linux-gcc-release` passes 76 of 76 after the test-side fix of section 1, and all 280 sweep worlds generated and reported with exit 0 and empty stderr. No defect in stage logic. No file under `worldgen/src`, `worldgen/include`, `tools/worldgen-cli/src` or `game/data` was changed. Not rerun (integration ran them at this commit): the debug and asan suites and the slow suite.

## 1. Presets, suites, hashes

| Item | Result |
| --- | --- |
| linux-gcc-release, linux-clang-debug | build clean |
| `world-hashes.sh local linux-gcc-release linux-clang-debug` | all 16 cases identical (detail lines, world report, both history reports, territory and markers hashes) |
| `world-hashes.sh expect` on both presets | 16 ok each |
| `ctest --preset linux-gcc-release` | **76 of 76** (first run 74; the two failures were the stale constants below) |
| `generate` seed 0, 1024, release | 25.5 s processor time, 9.3 s wall (0.27.0 figure in CLAUDE.md: 25.6 s); a 0.32.0 binary was not at hand for a direct comparison |

Test-side fixes (stale constants, as at P5-11a): `worldgen/tests/db_determinism_test.cpp` (five empty-world hashes) and `worldgen/tests/stages_pipeline_test.cpp` (the empty-world hash and the test-pattern hash, comment now 0.33.0). They are hashes of worlds made with no data, so only the generator version moved them. Goldens `p0-worlds.txt` (8), `p1-worlds.txt` (4) and `p3-worlds.txt` (4) re-recorded (LC_ALL=C order, which `cli_golden_test` checks); every hash changed (generator version and the data hash). No other golden was touched.

| Case | SHA-256 |
| --- | --- |
| all | `16` |
| empty-phrase | `25314535c123b12cc851515b8d4dd782dbf279a53a791d792f24be30e855ff9b` |
| empty-seed-0 | `d9d1bcfa6d2e298d697af8feb1fe0e5c7ec99e004ba449581f9f6f6818ed9af1` |
| empty-seed-0-512 | `f95f27fc47b3308602c5d2bc9f93c4eb7955efdb7fac6386e100f713b222370d` |
| empty-seed-1 | `e368aacbeb52820f46939982135f94c566bc23038e5a21d6395f182f14b2fefe` |
| empty-seed-42 | `da0fb5dfc923f3fafa42185a8a8f186c6ef6f98de4799ca74bf0eb3f6d29072e` |
| empty-seed-max | `3d8e8cdb6a34cfa73a8362863352530570078d6d278892e7a51a7034aee1eea1` |
| geo-phrase-512 | `39fcf706a3b2da884fef1d00b824244ba33793c9adee7b91320677a83af4c25a` |
| geo-seed-0-512 | `5acc6cbd4675a9a2bc3811bbad412c5ce5eb2c9bc12e8913c9a0294188edd366` |
| geo-seed-1-1024 | `7813fb3bece82331c8cf23a82d229fea26084e3b811f9e0ecda3d4086bb79d8f` |
| geo-seed-42-512 | `fb8b88ff2353c11e1628573b3968b52a50fa11c55a08b90b328a973565ab6dbf` |
| hist-dense-1024 | `6cb6d533d433474981cd15f7cae6f167998f6f22074e9f0c884326ba33f067b3` |
| hist-races-elf-orc-1024 | `c393c1006a6ba7ff603f58c5d040f6ee8f817145fe64b66e1a2bc90f01966b3e` |
| hist-span-2000-512 | `39b470c1cff8edf0c4cf731103914292102fea8d2109a525755d1a2598705214` |
| p5-monsters-high-1024 | `a6ca6f2908116b38c766f8764c604971be8f98fd5db98d113a7e56f96538e7cc` |
| pattern-seed-0 | `4fbfb1e8acc1b9e686635a53ad56b9d6b4fa0482f4193047a95dde9c8dcceff0` |
| pattern-seed-42 | `24c4f6879b9af150058b6eb67ae1598cbe68293472809223f0282eb8e9a497c9` |

## 2. Sweeps

Release gcc build, `generate --map-size N --data game/data`, `report --history` at both levels, then the calibration's `m8` to `m13` scripts plus `m14.py` (deed lists, betrayal and suppression events with and without deeds, holds lost, wakings) and `agg.py`. Default 1024: A = seeds 0 to 99, B = 100 to 199. Option sets 20 worlds each (seeds 0 to 19) at 1024 with `--event-intensity turbulent`, `--monster-pressure high`, `--divine-activity meddling`, and at 512; 10 worlds at 2048. 280 worlds, no failure, five at a time. Mean wall time per world under load: 7.8 s at 512, 28 s at 1024 (30.8 s turbulent), 123 s at 2048. Scripts, tables and per-world JSON: `~/.cache/the-unmapped/out/p5-11b-validation/` (`scripts/`, `sw/<tag>/all.jsonl`, `agg_default.txt`, `agg_sets.txt`).

## 3. Targets and guards (pooled = seeds 0 to 199)

| Target | Bound | A | B | Pooled | Result |
| --- | --- | --- | --- | --- | --- |
| CI1 corruptions followed by a later event (`corruptions_aftermath` over events 117 + 118) | 60% pooled, 50% each | 76.9% (110 of 143) | 67.4% (126 of 187) | **71.5%** (236 of 330) | pass |
| DD1 deeds that are not tyranny | 70% pooled | 91.2% | 85.0% | 87.7% (204 deeds) | pass |
| DD2 worlds with deed war / claim / betray / expel / suppress / exile | each at least 3 | 5/25/8/16/11/2 | 4/35/11/10/13/3 | 9/60/19/26/24/5 | pass (war 9 and exile 5 are rare; L-B10) |
| DD2 tyranny share of deeds | at most 30% each | 8.8% | 15.0% | 12.3% (25 deeds, 21 worlds) | pass |
| DD3 (no bound) beyond-deed / wars fought / claims pursued | reported | 78 / 3 / 19 | 102 / 2 / 22 | 180 / 5 / 41 | |
| DD4 deed wars of declarations | at most 12% | 0.2% (5 of 2,884) | 0.1% (4 of 2,753) | 0.2% (9 of 5,637) | pass |
| Deeds by kind war/claim/betray/expel/suppress/exile/tyranny | | 5/36/8/18/13/3/8 | 4/50/12/13/14/3/17 | 9/86/20/31/27/6/25 | |
| G-W wars median | 23 to 28 each | 25.5 | 25.0 | 25.0 | pass |
| T16 repeated battles per thousand | at most 2 pooled | 2.53 (10 of 3,960) | 0.51 (2 of 3,925) | **1.52** (12 of 7,885) | pass |
| G-S standing settlements median | at least 81 | 85.0 | 86.5 | 86.0 | pass |
| G-X expulsions median (max) | at most 3 | 1 (12) | 2 (17) | 1 | pass |
| AR8 figures max | at most 320 | 269 | 267 | 269 | pass |
| CO1 corruptions ending in a casting out | 20% to 40% | 29.9% | 26.7% | 28.1% | pass |
| CO2 chain lengths 1/2/3/4/5+ | 1 to 4 at least 3 each; 5+ at least 1 | 61/22/10/2/0 | 68/28/8/6/3 | 129/50/18/8/3 | pass |
| CR1 worlds with a corrupted ruler; max in a world | 20 to 60; at most 12 | 46; 6 | 48; 7 | 94; 7 | pass |
| CB1 worlds with a corrupted bearer; CB2 max | 25 to 55; at most 12 | 30; 7 | 43; 6 | 73; 7 | pass |
| Corrupted heroes per 100 worlds | at least 5 | 6.0 | 11.0 | 8.5 | pass |
| AR1 artifacts median (max) | 8 to 20 (at most 40) | 16 (40) | 18 (40) | 17.5 (40) | pass |
| AR3 changed hands | at least 26% | 31.8% | 28.4% | 30.1% | pass |
| M4a worlds with a living monster at the end | at least 85 | 96 | 97 | 193 | pass |
| M4b lair on a former settlement | average 65, each 60 | 76 | 77 | 76.5 | pass |
| Summary lines median (max) | reported (earlier bound 700) | 681 (817) | 681.5 (796) | 681.5 (817) | pass |
| DP4 holds lost, most in one world | at most 4 | 4 | **7** (2 worlds above 4) | 7 | **miss on B** |
| GW2 goblins' share of wakings | at most 10% | **11.1%** (7 of 63) | 8.8% (7 of 80) | 9.8% (14 of 143) | **miss on A**, pooled pass |
| G-B betrayals of ended alliances (P5-04a: `alliances_betrayed` over `alliances_formed` minus `alliances_standing`) | at most 18% pooled | 17.9% (103 of 576) | 16.3% (96 of 590) | **17.1%** (199 of 1,166) | pass |
| G-B with deed betrayals removed (20 events) | | 16.5% | 14.2% | 15.4% | deeds add 1.7 points |
| G-C worlds with a suppression (P5-08: `cults_suppressed` above 0) | 55 to 75 each | **34** | **46** | 80 | **miss** |
| G-C with deed suppressions removed (27 events in 24 worlds) | | 30 | 39 | 69 | deeds add 4 and 7 worlds |
| Cults median | 3 | 3 | 4 | 3 | pass |

Definitions (L-B12): G-B and G-C use the earlier stages' own definitions (P5-04a's `agg7.py`, P5-08's `agg10.py`, both on the report's `[stats]`), not the calibration script's. "Deeds removed" counts, per 117 with deed 3 or 5, the first event of that kind citing it (the deed event, `m14.py`) and subtracts it from the numerator only.

## 4. Option sets (20 worlds; 10 at 2048); no bounds, no failure

| Set | CI1 | Deeds (non-tyranny) | Wars med | Standing med | T16 | Figures max | Corrupted rulers (worlds, max) | Other |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 512 | 89.7% | 25 (72%) | 14 | 35 | 0 of 404 | 104 | 7, 8 | G-B 27.1% (13 of 48), suppression worlds 7 |
| turbulent | 64.6% | 28 (96%) | 37.5 | 78.5 | 3.02 (5 of 1,658) | 392 | 12, 9 | CO1 21.3%, summary median 727.5, goblins 2 of 11 wakings |
| high | 80.0% | 11 (82%) | 22 | 76 | 1.56 | 222 | 5, 5 | holds lost max 3, suppression worlds 7 |
| meddling | 83.6% | 37 (92%) | 24 | 83 | 0 | 195 | 14, 8 | acts per world higher; suppression worlds 12 |
| 2048 | 82.1% | 20 (80%) | 108 | 313.5 | 1.64 | 459 | 6, 6 | expulsions median 7.5, summary median 1,082, no corrupted hero |

## 5. Findings

1. **G-C misses on both samples (34 and 46 worlds against 55 to 75)** under P5-08's own count. The deeds are not the cause: with their 27 suppressions removed it is 30 and 39. The calibration found 13 of 50 worlds with deeds off, so the figure was already low before this stage (P5-08 validated 61 and 60 at 0.30.0; the drop is somewhere between 0.30.0 and 0.32.0, not traced). The lead decides whether to restate the guard or recalibrate.
2. **DP4 (B): 7 holds lost in one world** (bound 4; 5 at P5-11, 6 at P5-11a), two worlds above 4 on B and none on A. **GW2 (A): 11.1%** goblin share of wakings, 9.8% pooled. Both were flagged by the two earlier validations and are unchanged by deeds; not traced.
3. **G-B on A is 17.9%**, 0.1 below the bound; deeds contribute 1.4 points there. Pooled 17.1% passes.
4. **Rare deeds**: war deeds 9 and exile deeds 5 in 200 worlds (L-B10 accepts them). Only 5 of 9 war deeds led to a fought war (`deed_wars_fought`), as the calibration found.
5. Sets: the turbulent set has a worst case of 392 figures and T16 3.02 per thousand (5 of 1,658); the 512 set has 28% tyranny among 25 deeds and 13 of 48 ended alliances betrayed; 2048 has 459 figures in one world. None of these sets is bounded.
6. Narrow margins: AR3 on B 28.4% against 26%; G-B on A as above.

## 6. Defects

None in stage logic. **D1 (test infrastructure, fixed)**: the stale no-data hash constants of section 1.

## 7. Not measured

Windows and MSVC, `linux-gcc-debug`, `linux-clang-release`, asan and the slow suite (integration ran them at this commit); the reference `check-world` scripts on the sweep worlds; `gdext-headless-check` (extension off); a direct 0.32.0 timing.

## 8. Artifacts

`~/.cache/the-unmapped/out/p5-11b-validation/`: `sw/<tag>/` (per-world JSON, summary reports, gzipped full reports for A and B), `scripts/`, `agg_default.txt`, `agg_sets.txt`, `hashes.log`, `ctest.log`, `build.log`. For the world critic: `critic/s0` to `s7` and `critic/s100` to `s107` (`history.summary.txt`, `history.full.txt`) and `critic/deeds.txt` (every `artifact_corrupted` and `bearer_corrupted` event of the 16 worlds with its deed and the events that cite it). Seeds 0, 1, 2, 3, 5, 7, 101 and 107 have no corruption; the 12 ruler corruptions are in seeds 4, 6, 103 (4), 104 (2), 105 (3) and 106 (deeds: claim 4, betray 3, expel 3, suppress 1, tyranny 1); seeds 100 and 102 have only bearer corruptions, and seed 103 has nine events in all.
