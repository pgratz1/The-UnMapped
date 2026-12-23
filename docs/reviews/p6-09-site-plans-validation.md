# P6-09 site plans: validation

Generator 0.59.0, schema 35, branch `p6/09-site-plans` at da976389 (round 4), 2026-12-23. The per-stage merge gate, the
world-file hash records and the census of 200 default worlds. Logs and scripts:
`~/.cache/the-unmapped/out/p6-09/validation/` (`logs/`, `scripts/`, `worlds/s<seed>.db`, `census-*.txt`, `images/`).

**Result: the local gate passes on all five Linux presets. No engine defect found.** Two things to read before merging:
section 4.1 (a goblin warren gains levels but no rooms) and the items of section 5 that were not run.

## 1. Gate

| Preset | What ran | Result | Time |
| --- | --- | --- | --- |
| `linux-gcc-release` | full default suite (`-LE slow`, `-j 3`) | 221 of 221 pass | 3,323 s |
| `linux-clang-asan` | build; full default suite | 221 of 221 pass | build 2,396 s, tests 7,760 s |
| `linux-clang-release` | `structures\|p609\|golden\|partition` | 31 of 31 pass | 414 s |
| `linux-gcc-debug` | build; the same 31 entries | 31 of 31 pass | build 1,716 s, tests 530 s |
| `linux-clang-debug` | build; the same 31 entries | 31 of 31 pass | build 1,620 s, tests 432 s |

Before the records of section 2, the only failures on `linux-gcc-release` were the stale world-file hashes the brief
named (`db_determinism_test.cpp:385`, `stages_pipeline_test.cpp:498` and `:511`, and the CLI cases that read
`p0-worlds.txt`). No sanitizer report and no libstdc++ assertion in any run.

## 2. World-file hashes

- `world-hashes.sh generate` on `linux-gcc-release` and `linux-clang-release`, then `compare`: all 23 cases identical
  (detail lines, world report, both history reports, territory and marker hashes). Only then were the hashes recorded.
- Recorded from the GCC results: `worldgen/tests/golden/p0-worlds.txt` (8 cases), `p1-worlds.txt` (4), `p3-worlds.txt`
  (11): the SHA-256 of each world file.
- Recorded as observed from the built library (worlds with the content hash of no data, so not in the files above):
  the five `GOLDEN_CASES` of `worldgen/tests/db_determinism_test.cpp` and the two pins of
  `worldgen/tests/stages_pipeline_test.cpp` (empty world of seed 0, test pattern). The Clang sanitizer build reproduces
  them (its full suite passes). The CLI pins of `cli_golden_test.cpp` and `cli_p1_generate_test.cpp` read
  `p0-worlds.txt` and needed no edit.
- Why the bytes moved legitimately: schema 35 and generator 0.59.0 in `meta`, the nine structure tables and their DDL
  (an empty world grew from 352,256 to 401,408 bytes).
- `world-hashes.sh local` over the five Linux presets: all 23 cases identical across the five (1,248 s). `expect`:
  23 of 23 ok on each of the five presets.
- No stage golden vector was touched.

## 3. Census: 200 default worlds at 1024 (seeds 0 to 99 = A, 100 to 199 = B)

`linux-gcc-release` CLI, shipped data, two worlds at a time. All 200 generated; `report` (which runs `verify`) passed on
all 200 with nothing on standard error: **0 failures**. Measured with the calibration's `census.py` unchanged plus
`census2.py` (the round 4 fields: every great dungeon, worthy and fit, quarter levels by race).

### 3.1 The great dungeons (rulings R2-1, R3-1, R4-1, R4-2)

| Measure | A | B | 200 |
| --- | --- | --- | --- |
| worlds with 3 / 2 / 1 / 0 great dungeons | 100 / 0 / 0 / 0 | 94 / 4 / 2 / 0 | 194 / 4 / 2 / **0** |
| first great dungeon by a fallback: none worthy | 0 | 0 | 0 |
| first great dungeon by a fallback: worthy but none fit | 0 | 0 | 0 |
| a further great dungeon that is unworthy or unfit | 0 | 0 | 0 |

The floor holds: no world is without a great dungeon. Of the 592 great dungeons: undercrofts 222, lairs 178, mines
128, sanctums 54, temples 10. The first one of a world: a mine in 79 worlds, an undercroft in 65, a lair in 47, a
sanctum in 7, a temple in 2 (round 1: a mine in 155). Rooms that are not collapsed: smallest 12 (seed 12 structure 149
and others; exactly `great_min`), median 25 over all and 32 for the first, largest 87 (seed 19); none below 12. Levels
median 2.

### 3.2 Holds by levels of quarters (R4-3)

| People | holds with quarters on 1 / 2 / 3 levels | worlds with a 3-level hold | worlds with a 2-or-more-level hold |
| --- | --- | --- | --- |
| dwarves | 407 / 810 / 531 (23% / 46% / 30%) | 167 of 200 | 198 of 200 |
| goblins | 1,920 / 6,697 / 2,395 (17% / 61% / 22%; 3 with no quarter room) | 200 of 200 | 200 of 200 |

### 3.3 The calibration's targets, re-measured

| # | Target | A | B | Poorest or worst | |
| --- | --- | --- | --- | --- | --- |
| SS3 | structures median 80 to 220 | 160 | 175 | 38 (seed 25); most 447 (seed 73); 200-world median 169 | pass |
| SS4 | rooms per dungeon structure median 8 to 20 | 8 | 8 | world median 5 (seed 100) | pass, at the edge |
| | by family built / mine / cavern / crypt (crypts of more than one room, as restated) | 9 / 19 / 6 / 10 pooled | | | pass |
| | at most 120 site-owned, 200 in a hold | 70, 28 | | | pass |
| SS5 | rooms dropped at most 5% | 0.03% | 0.04% | 5 (seed 187) | pass |
| SS6 | frontier placements at most 3% | 1.0% | 1.0% | 8 (seed 190) | pass |
| SS7 | `entry_unplaced` 0 in 99% of worlds | 100% | 100% | | pass |
| | `ground_relaxed` at most 5% (restated in round 2) | 4.4% | 4.2% | 10 (seed 96) | pass |
| | `threshold_wet`, `burrow_unplaced` | 0, 0 | 0, 0 | | pass |
| SS8 | 30% of wild structures on a way | 35.8% | 35.2% | 7 structures (seed 25) | pass |
| SS9 | a hold in every world | 100% | 100% | 9 holds (seeds 25, 137) | pass |
| | quarters on two or more levels in 60% of worlds | 100% | 100% | | pass |
| | a child mine in 50% | 99% | 99% | | pass |
| | a sealed gate in 10% (hold or its child mine) | 29% | 20% | in the hold itself 2% and 4% | pass |
| SS10 | 8 types in 90% of worlds | 100% | 100% | 8 types (seed 160) | pass |
| | each type in 5% of worlds | temple 15 and seat 20 worlds of 200 the rarest | | | pass |
| | all four families in 95% | 198 of 200 | | | pass |
| SS11 | 10 structures with rooms, 5 types, 3 families | all | all | 38, 8, 3 | pass |
| | a great dungeon of at least 12 rooms | all | all | 12 | **pass (missed in round 1)** |
| | 3 or more levels; a prize or book in a vault | all | all | 3 levels (seed 143); 3 items (seed 158) | pass |
| SS12 | nine tables at most 256 KB median, 512 KB at most | 110 KB | 112 KB | 212 KB (seed 146); least 60 KB | pass |
| | outline blobs at most 15% | 2.5% | 2.5% | | pass |
| SS13 | `generate` at most +0.5 s | see 3.4 | | | pass |
| SS14 | a major catacomb in 40 to 85% of worlds | 77% | 82% | 41 worlds have none | pass |
| | at most 6 in one world | 5 (seed 23) | 4 | median 1; 252 in all | pass |
| | one of 3 or 4 levels in 10% of worlds | 14% | 21% | | pass |
| SS15 | a burrow in 30% of worlds | 97% | 97% | | pass |
| | a sealed tomb, barrow or necropolis entered in 15% | 86% | 88% | | pass |
| | no world with more than 40 burrows | 14 | 12 | | pass |
| | a burrow into a neighbour | 0 | 0 | | target dropped in round 3 (F11); still never seen |
| SS16 | ruins: collapsed 10 to 40%, damaged 15 to 50% | 12.0%, 29.3% | 12.6%, 29.2% | | pass |
| | a lost storey in 50% of worlds with a ruined tower or seat | 98 of 98 | 99 of 99 | | pass |
| SS17 | drift segments median 30 to 60 m; passage per mine level 150 to 500 m | 50 m; 374 m | 50 m; 358 m | 82 m to 1,096 m | pass |

No target is missed.

### 3.4 Size and time

- Structure tables (dbstat): median 112 KB, at most 212 KB (seed 146). World file: median 7.37 MB, at most 7.97 MB.
- Growth against 0.58.0, on the hash cases kept from P6-08d (`~/.cache/the-unmapped/out/p6-08d-r3/world-hashes/`, same
  seeds and settings): `hist-dense-1024` +116 KB, `p6-hooks-1024` +140 KB, `geo-seed-1-1024` +148 KB,
  `fa-guilds-renegade-1024` +164 KB; an empty world +48 KB (the DDL). So a default world grows by about its structure
  tables plus 48 KB of empty table pages, some 160 KB at the median.
- Processor time of seed 42 at 1024, default threads, three runs on a quiet machine: 27.49 s, 27.48 s, 27.46 s (user plus
  system; best 27.46 s), wall 10.9 s, peak memory 167 MB. In the sweep (two threads, two worlds at a time) the median
  was 26.9 s and the most 29.4 s. Calibration measured the stage itself at +0.02 s.

## 4. Oddities flagged (all tests pass)

1. **A goblin warren gains levels of quarters but no rooms.** Every goblin hold of seed 2 stores five rooms, whatever
   its size: a hall and four galleries. With R4-3 a warren of 4,959 people (settlement 12, Griz) has its four galleries
   on levels -1, -1, -2 and -3: one gallery alone on each lower level (`images/s2-warren-12-griz-4959-all.png`). The
   ruling asked for "bigger underground areas"; what moved is the level of existing rooms, not their number. This is
   the world critic's F2 as it now stands, by rule 10.3 and not a defect; for the lead and Paul. Dwarven holds store
   11 to 16 rooms, with two quarter rooms on each lower level.
2. Six worlds of B have fewer than three great dungeons (two have one): no fallback fills the count, as ruled.
3. 52 of the 592 great dungeons have exactly 12 rooms that are not collapsed, the value of `great_min`. Not traced
   (it may be the size `great_add` builds a small candidate up to); reported only.

## 5. Not run

- CI scope `stage` on this commit (MSVC and the three-preset hash comparison, `gdext-linux`): nothing was pushed.
- The viewer checks and anything with Godot; the slow suites; the full default suite on `linux-clang-release` and the
  two debug presets (the gate asks for the stage entries there).
- The reference's `check-world` (integration ran it on 22 worlds), the 2048 set, the load and `verify` times of SS13,
  the frontier share by the instrumented reference (the table's 1.0% is the census's approximation over special rooms).

## 6. Pictures (seed 2 at 1024, `render --site-plan` and `--hold-plan`)

In `~/.cache/the-unmapped/out/p6-09/validation/images/`:

- The three great dungeons: `s2-great-1-mine-site43.png` (the first), `s2-great-2-lair-site9.png`,
  `s2-great-3-sanctum-site59.png`.
- A mid-sized goblin warren, 1,506 people, quarters on two levels: `s2-warren-60-zanob-1506-all.png`,
  `s2-warren-60-zanob-level-2.png`.
- A large goblin warren, 4,959 people, three levels: `s2-warren-12-griz-4959-all.png`, `s2-warren-12-griz-level-3.png`.
- A dwarven mountain hold, 5,130 people, three levels: `s2-mountain-hold-41-bairknund-all.png`,
  `s2-mountain-hold-41-level-1.png`, `s2-mountain-hold-41-level-3.png`.
