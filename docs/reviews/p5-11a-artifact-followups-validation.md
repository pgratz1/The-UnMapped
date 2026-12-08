# P5-11a artifact follow-ups: validation (generator 0.32.0)

Validated on 2026-11-29 on branch `p5/11a-val` from `p5/11a-int` at 3a916fe. Generator 0.32.0, schema 15, history report v13, 130 streams, event kinds to 119. Calibration: `docs/reviews/p5-11-calibration.md` ("P5-11a"); rulings L-11 to L-15 in `docs/design/proposals.md`; integration: `docs/reviews/p5-11a-integration-notes.md`. Model: `docs/reviews/p5-11-artifacts-validation.md`.

Verdict: **pass, with the misses of section 5.** All five Linux presets pass 71 of 71, the slow suite on `linux-gcc-release` passes 24 of 24, lint is clean, the sixteen world-hash cases are identical across the five presets and are recorded, and all 340 sweep worlds generated and reported with exit 0 and empty stderr. No defect in stage logic. No file under `worldgen/src`, `worldgen/include`, `tools/worldgen-cli/src` or `game/data` was changed.

Machine: 6 cores shared with other agents. The sweeps (two jobs) ran at the same time as the ctest runs (`-j 4`), so every time is an upper bound.

## 1. Presets and suites

| Preset | Build | `ctest` (71 entries) |
| --- | --- | --- |
| linux-gcc-release | 786 s | **71 of 71** (1,149 s) |
| linux-clang-release | 568 s | **71 of 71** (1,463 s) |
| linux-gcc-debug | 401 s | **71 of 71** (3,974 s) |
| linux-clang-debug | 351 s | **71 of 71** (3,527 s) |
| linux-clang-asan | 862 s | **71 of 71** (1,442 s), no sanitizer report |
| linux-gcc-release `-L slow -j 4` | built | **24 of 24** (2,543 s) |

Builds used cached objects from the shared ccache where present. Lint: self-test 23 snippet files, 0 failures; scan 200 C++ files, 14 CMake files, 0 findings.

Test-side fixes (stale constants, as integration left them): `worldgen/tests/db_determinism_test.cpp` (five empty-world hashes) and `worldgen/tests/stages_pipeline_test.cpp` (the empty-world hash and the test-pattern hash, comment now 0.32.0). They are hashes of worlds generated with no data, so only the generator version moved them. `cli_golden_test` and `cli_p1_generate_test` read `p0-worlds.txt` and `p1-worlds.txt` and pass with the re-recorded files without a constant change.

## 2. Hashes and goldens

`world-hashes.sh generate` for each preset, then `compare` over the five: **all 16 cases identical** (detail lines, world report, both history reports, territory and markers hashes). `expect linux-gcc-release`: 16 ok. Recorded: `p0-worlds.txt` (8), `p1-worlds.txt` (4), `p3-worlds.txt` (4); every hash changed (content hash of `game/data` and the generator version). No other golden was touched by this validation.

| Case | SHA-256 |
| --- | --- |
| empty-phrase | `0a4f8a4d2e4e082d123b87d0e453ce22a6fd5c9f271c32f3a138980aaad4ee3b` |
| empty-seed-0 | `fb2233b6b7c621889d2794f9b76b635e75e55d8cbd93a2e2b6bb5a0215a27bd7` |
| empty-seed-0-512 | `640a5df8a17b25a8f23609cef2558f392a720d5698b5222c0f8ce6aeaafeaa9b` |
| empty-seed-1 | `36567be449d170a81b6640313bcb9d971afc7f6df5a1f9811c364e5f7ff9f2f7` |
| empty-seed-42 | `2a3a485954a869554a1d5b12c35a247e7c176afbeb7a67aeac805a84f54d8441` |
| empty-seed-max | `ee75884675b0b27759ea83a123782a12491cbf30dd9d444bce6019777b25765d` |
| pattern-seed-0 | `6eec2a3f314e57cbb1baf18a6628dffd72debc8fc76f9d9a7b21be5c1fabfa13` |
| pattern-seed-42 | `996a8be9477c2ea0eb5d227dae8dea24e029277553f164f81f9f6cc0157696e1` |
| geo-phrase-512 | `899149ed3aa6f96a58b2becc3d4069a58875edae0063d2761186dc652b308a5d` |
| geo-seed-0-512 | `a4a093dea3302e5705ebf12eb8d2f62f9367b6c4dbe37d1a47934adb41b9ce45` |
| geo-seed-1-1024 | `224344dafaf403f1f4a4e5a7f34172f019eef2b03071d9e446938f52c280b6f7` |
| geo-seed-42-512 | `eee8fb7ccab268b34893bded63c7aa3be318d0dce4f85cc15037dd80ecba4d24` |
| hist-dense-1024 | `ea489517d5240fffbfe2cb0ed683c92591c3b2f52e518f55544a44969afd9b7a` |
| hist-races-elf-orc-1024 | `acfa9a6bcdb07eb3217a5141e2aabebd4f8dd65f8573e947e23e16de5a10387b` |
| hist-span-2000-512 | `36c2710227005b50346607620f608975ed5b5330934b177ffc0f6446ceff1b41` |
| p5-monsters-high-1024 | `4ff9054be3e0b9a8788542303f4f5e4cb988a5cf094f8a2ee201685fc873d11f` |

Phrase world "The Unmapped" (1024, `--data game/data`, default settings): file hash `6c9bb3efda7e946a65d4777a9286e9ab8627d2e0f2d16e63f56cc4e87fd498db` (0.31.0: `e9f66c27...`; the README hash needs updating by the lead). Files in `~/.cache/the-unmapped/out/p5-11a-validation/phrase/`.

## 3. Sweeps

Release gcc build, `generate --map-size N --data game/data`, `report --history` at both levels, then the calibration's `m13.py` and `agg10` to `agg13` tables (plus the stat `battles_by_butchers`). Default 1024: A = seeds 0 to 99, B = 100 to 199. Option sets 20 worlds each (seeds 0 to 19) at 512, `--event-intensity turbulent`, `--monster-pressure high` and `low`, `--divine-activity meddling` and `distant`; 10 worlds for `--civs-per-race 4` (1024) and 10 at 2048. 340 worlds, no failure. Mean wall time per world under load: 7 s at 512, about 25 s at 1024, 27.5 s turbulent, 93 s at 2048. Tables: `sweep/<tag>/table.txt`, per-world JSON `sweep/<tag>/s<N>.json`, summary reports `s<N>.summary.txt`.

## 4. Targets

Bounds as restated by L-12 to L-15. Pooled = seeds 0 to 199.

| Target | Bound | A | B | Result |
| --- | --- | --- | --- | --- |
| CO1 share cast out | 20-40% | 24.5% | 21.5% | pass |
| CO2 chain lengths 1/2/3/4/5+ | 1 to 4 at least 3 each, 5+ at least 1 | 58/20/12/3/1 | 68/29/12/4/3 | pass (pooled 126/49/24/7/4) |
| CO3 cast out after corruption; none earlier | at least 5 each; at least 1 | 23; 26 | 21; 32 | pass |
| CO4 ruler/general/hero | all three | 25/20/4 | 32/12/9 | pass |
| CO5 worlds with a cast-out | at least 15 | 30 | 36 | pass |
| CI1 corruptions cited (L-15: pooled at least 15%) | 15% pooled | 22.5% (34 of 151) | 10.9% (21 of 193) | **pass pooled 16.0% (55 of 344)**; B alone is below |
| CI2 sacks citing a corruption | at most 8% | 1.5% | 0.7% | pass; worlds with a ruler sack 4 and 0 (floor dropped by L-12) |
| Battles citing a Butcher (L-11) | reported | 50 in 15 worlds | 27 in 11 worlds | as in integration (77 cite one) |
| CB1 worlds with a corrupted bearer | 25-55 | 26 | 38 | pass |
| Corrupted heroes per 100 worlds (L-13) | at least 5 | 5 | 6 | pass (at the floor on A) |
| CB2 most bearers corrupted in one world | at most 12 | 5 | 7 | pass |
| CR1 worlds with a corrupted ruler; max in a world | 20-60; at most 12 | 46; 7 | 48; 9 | pass |
| AR1 artifacts median; max | 8-20; at most 40 | 16; 40 | 19; 40 | pass |
| AR3 changed hands | at least 26% | 30.0% | 28.1% | pass |
| AR8 most figures in a world | at most 320 | 294 | 263 | pass |
| C1 wars median | 22-28 | 26 | 25 | pass |
| G2 standing median; population median | 81; 205,000 | 84.5; 218,961 | 86; 208,324 | pass |
| M4a living monster at the end | at least 85 | 97 | 97 | pass |
| M4b lair on a former settlement | average 65, each 60 | 75 | 77 | pass |
| CU6 prophets among founders | at most 70% pooled | 67.8% | 66.9% | pass |
| T16 repeated battles per thousand (L-14, pooled) | at most 2 | 2.60 (10 of 3,848) | 1.23 (5 of 4,062) | **pass pooled 1.90 (15 of 7,910)**; A alone is above |
| T18 summary lines median; max | reported | 674.5; 845 | 687.5; 787 | - |

Guards (as measured): PN1 acts median 13 and 14.5; dwarves in alliance or trade 89% and 91%; DP1 depth-3 mines 42 and 50; DP2 wakings 47 and 60; DP5 realms ended by the deep 0 and 1; GW2 goblin share of wakings 10.5% and 8.8%; AL5 wars with an ally 29.7% and 31.7%; FU1 wakings before E-500 54% and 58%.

### Option sets

| Set | Artifacts median (max) | Corrupted ruler worlds (max) | Corrupted bearer worlds (max) | Cast-out share; longest chain | Corruptions cited | Other |
| --- | --- | --- | --- | --- | --- | --- |
| 512 (20) | 11 (22) | 7 (11) | 6 (6) | 10.0%; 7 | 5 of 54 | wars 15, standing 34, T16 1 of 400 |
| turbulent (20) | 25 (40) | 12 (8) | 10 (6) | 23.6%; 5 | 4 of 55 | wars 36, standing 80.5, T16 5 of 1,771 (2.8), figures max 430 |
| high (20) | 17 (37) | 5 (4) | 5 (2) | 30.4%; 4 | 6 of 16 | wars 22, standing 76 |
| low (20) | 12.5 (30) | 10 (5) | 11 (3) | 8.7%; 6 | 8 of 42 | wars 22, standing 89.5, wakings 6 worlds |
| meddling (20) | 18 (40) | 14 (5) | 10 (3) | 19.4%; 5 | 11 of 50 | acts median 25, wars 22.5 |
| distant (20) | 15 (38) | 4 (4) | 4 (3) | 23.8%; 5 | 5 of 16 | acts median 4.5, one world with no act |
| civs4 (10) | 40 (40) | 9 (11) | 6 (5) | 29.6%; 5 | 8 of 50 | wars 94, summary median 975 lines, figures max 393 |
| 2048 (10) | 40 (40) | 6 (7) | 5 (2) | 26.3%; 3 | 4 of 28 | wars 110, standing 315, summary median 1,090 |

No refusal, crash or reader error in any set.

## 5. Findings

Misses against the bounds as restated:
1. **CI1 on B** is 10.9% and **T16 on A** 2.60 per thousand; both pass only as the pooled bounds of L-15 and L-14. Corrupted heroes sit exactly at the floor of 5 on A.
2. **DP4 on B**: most holds lost in one world is 6 (bound 4; 5 in the P5-11 validation). **GW2** (goblin share of wakings) is 8.8% on B (bound 10%, the lead accepted 6%). Neither stage change touches deep holds; the P5-11 validation flagged both, and the figure rose by one on the same seeds, which is within what the changed artifact draws allow, though it was not traced.
3. **512 set**: a corruption chain of 7 on one artifact and 11 corrupted rulers in one world (the default-world bounds are 5 for chains and 8 to 12 for rulers; the sets are not bounded). **Turbulent**: 430 figures in one world. Reported, not tuned.
4. Statistical oddities: the 512 set has a living monster at the end in 18 of 20 worlds and a standing median of 34 (as before); `distant` has a world with no divine act (min 0); `--monster-pressure low` has wakings in only 6 of 20 worlds (known from P5-08's validation finding).
5. Narrow margins: CO1 on B 21.5% against 20%; AR3 on B 28.1% against 26%; corrupted heroes 5 against 5 on A.
6. **Debug time** (`linux-gcc-debug`, under load from the sweeps, so about 1.5 times the quiet figure; limit 3,600 s on MSVC Debug at 4 to 5 times the Linux debug speed): `-figures-property` **935 s** and `-figures-p504a` **798 s**, then `-relations-p504a` 711 s, `-alliances-property` 694 s and `-relations-golden` 671 s. At the stated factor the first two would run past the 3,600 s limit under the same load; on a quiet machine the integration notes measured 463 s and 393 s (about 1,900 s at 4 times). They should be split before a stage adds tests to them (also flagged at P5-11). Others above 300 s: `-depths-property-a` 629, `-depths-property-b` 594, `-artifacts-p511a-property-c` 518, `-depths-property-c` 496, `-artifacts-property-b` 491, `-pantheon-property-c` 441, `-pantheon-property-b` 427, `-artifacts-p511a-property-b` 426, `-alliances-p504a-b` 408, `-depths-property-d` 405, `-other` 394, `-pantheon-property-a` 363, `-artifacts-property-a` 312, `-artifacts-p511a-property-a` 310, `-pantheon` 308, `-artifacts-golden` 305, `-depths-golden` 304.

## 6. Defects

None in stage logic. **D1 (test infrastructure, fixed)**: the stale no-data hash constants of section 1. No determinism difference between presets.

## 7. Not measured

Windows and MSVC; `gdext-headless-check` (extension off); the reference `check-world` scripts on the sweep worlds; map images (no geography change); `--event-intensity calm`.

## 8. Artifacts

All under `~/.cache/the-unmapped/out/p5-11a-validation/`: `sweep/<tag>/` (tables, JSON, summary reports), `logs/` (builds, ctest, hashes), `scripts/`, `phrase/` (phrase world, both reports) and `critic/` for the world critic: `INDEX.txt` says which world shows what; folders `s0, s19, s28, s34, s42, s63, s73, s75, s82, s89, s103, s127, s156, s159, s198` and `phrase/` hold `history.summary.txt` and `history.full.txt` (the world's SHA-256 in `world.sha256`).
