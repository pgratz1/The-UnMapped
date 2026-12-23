# P6-09 site plans: calibration

Generator 0.59.0, schema 35, stage `structures`. Default worlds at 1024 with the shipped data, set A seeds 0 to 99 and set B seeds 100 to 199, `linux-gcc-release`. Measured by SQL on the world files (`census.py`) and, for the frontier share, with the Python reference instrumented per special. Worlds of the final data: `~/.cache/the-unmapped/out/p6-09/calibration/final/s<seed>.db` (200 worlds, kept for validation); scripts in `.../calibration/scripts/`; pictures in `.../calibration/images/` (`index.md`).

Three engine sweeps were run (start values on A and B, two tuning sweeps on A, the final data confirmed on B); the catacomb thresholds and the necropolis kit were first searched offline (thresholds from the census of every necropolis's tombs, population and age; the kit with the reference on seeds 0 to 19).

## 1. What was tuned

| File | Field | Before | After | Why |
| --- | --- | --- | --- | --- |
| `derive/structures.toml` | `catacomb_tombs` | 6 | 12 | SS14: 7 major catacombs in the median world and up to 14, in every world |
| | `catacomb_pop` | 5000 | 15000 | the median burial ground of two or more tombs belongs to a town of 4,264; 5,000 is ordinary |
| | `catacomb_years` | 2500 | 12000 | the median such ground is 2,699 years old and a tenth are as old as the world (6,000); the arm is in effect off at the default span |
| | `entry_search` | 32 | 64 | SS7: an entrance unplaced in 3 (A) and 9 (B) worlds |
| `structure_kits/necropolis.toml` | `span_min`, `span_max` | 6, 14 | 16, 28 | SS6: with 12 m to 28 m galleries a fifth of the specials, nearly all burial chambers, found no wall and went to the frontier placement |
| | `extent` | 24 | 40 | room for the longer galleries |
| | `main_max` | 5 | 4 | burial chambers of 6 to 8 m, so more fit along a gallery |

The same values are in the defaults of `WORLDGEN_STRUCTURES_FIELDS` (`structures.hpp`: `StructuresTuning{}` equals the shipped file; four constants, no rule), in the reference (`FIELDS`, `_KIT_TABLE`) and in the test table of `p6_09_checks.hpp`. The spec's tables of 13 and 15 still show the start values (the as-built revision).

## 2. Targets

"Poorest" is the worst world of the 200 for that measure. A and B are with the final data; "start" is the shipped data before calibration where it differs.

| # | Target | A | B | Poorest world | |
| --- | --- | --- | --- | --- | --- |
| SS3 | structures median 80 to 220 | 160 | 175 | 38 (seed 25); most 447 (seed 73) | met |
| SS4 | rooms per dungeon structure, median 8 to 20 | 8 | 8 | world median 5 (seed 100) | met, at the lower edge |
| | by family: built 6 to 30, mine 6 to 24, cavern 4 to 16, crypt 3 to 20 | 9 / 17 / 6 / 1 | 9 / 18 / 5 / 1 | | crypt missed, see 4.3 |
| | at most 120 site-owned, 200 in a hold | 71, 28 | 70, 27 | | met |
| SS5 | rooms dropped at most 5% | 0.03% | 0.03% | 5 in one world (seed 187) | met |
| SS6 | frontier placements at most 3% of specials | 2.7% | 2.3% | 10 in one world (seed 190) | met (before the kit change: 20.8% on seeds 0 to 19) |
| SS7 | `entry_unplaced` 0 in at least 99% of worlds | 100% | 100% | | met (start 97%, 91%) |
| | `ground_relaxed` at most 3% of ground structures | 4.4% | 4.2% | 10 in one world (seed 96) | missed, see 4.2 |
| | `threshold_wet` at most 1%, `burrow_unplaced` at most 2% | 0, 0 | 0, 0 | | met |
| SS8 | at least 30% of wild structures on a way | 35.8% | 35.2% | 7 structures (seed 25) | met |
| SS9 | a hold in every world | 100% | 100% | 9 holds (seeds 25, 137) | met |
| | quarters on two or more levels in at least 60% of worlds | 100% | 100% | one such hold | met |
| | a child mine in at least 50% | 99% | 99% | | met |
| | a sealed gate in at least 10% | 29% | 20% | | met (gate chambers lie in the holds' child mines and in lairs; in the hold itself 2% and 4%) |
| SS10 | at least 8 types in 90% of worlds | 100% | 100% | 8 types (seed 160) | met |
| | each type in at least 5% of worlds | temple 6%, seat 7% the rarest | 9%, 13% | | met |
| | all four families in at least 95% | 99% | 99% | | met |
| SS11 | at least 10 structures with rooms, 5 types, 3 families | all worlds | all worlds | 38 structures (seed 25), 8 types (seed 160), 3 families | met |
| | a great dungeon of at least 12 rooms | all worlds | 99 worlds | **4 rooms (seed 102)**; next 12 (seeds 32, 174) | **missed in one world, see 4.1** |
| | a structure of 3 or more levels; a prize or book in a vault | all worlds | all worlds | 3 levels (seed 143); 3 vault items (seed 158) | met |
| SS12 | nine tables at most 256 KB median, 512 KB at most | 108 KB, 200 KB | 112 KB, 204 KB | seed 146 | met |
| | outline blobs at most 15% of the tables | 2.4% | 2.4% | | met |
| SS13 | `generate` at most +0.5 s | +0.02 s | | | met (5 seeds, one thread: 26.07 s to `creatures`, 26.09 s to `structures`) |
| SS14 | a major catacomb in 40 to 85% of worlds | 77% | 82% | 23 and 18 worlds have none (no floor asked) | met (start 100%) |
| | at most 6 in one world | 5 | 4 | median 1 | met (start: median 7, at most 14) |
| | one of 3 or 4 levels in at least 10% of worlds | 14% | 21% | | met |
| SS15 | a burrow in at least 30% of worlds | 97% | 97% | | met |
| | a sealed tomb, barrow or necropolis entered by a burrow in at least 15% | 86% | 88% | | met |
| | a burrow into a neighbour in at least 2% (reported) | 0% | 0% | | never seen, see 4.4 |
| | no world with more than 40 burrows | 14 | 10 | | met |
| SS16 | ruins: collapsed 10 to 40%, damaged 15 to 50% of rooms | 12.0%, 29.2% | 12.5%, 29.2% | | met |
| | a lost storey in at least 50% of worlds with a ruined tower or seat | 98 of 98 | 99 of 99 | | met |
| SS17 | drift segments median 30 to 60 m; passage per mine level 150 to 500 m | 50 m; 419 m | 50 m; 418 m | levels from 82 m to 1,096 m | met |

Per world, means on A: towers 5.9, shrines 2.0, temples 0.1, sanctums 0.4, seats 0.1, outposts 13.8, lairs 10.8, mines 3.1, undercrofts 5.5, tombs 5.7, necropolises 13.6, barrows 57.5, holds 62.9; states in use 68, abandoned 15, fallen 14, sealed 66, taken 18. The great dungeon is a mine in 155 of 200 worlds, a lair in 28, an undercroft in 12, a temple in 4, a sanctum in 1; its median is 45 (A) and 50 (B) rooms on 3 levels.

Not measured here: SS1 beyond the reference's `check-world` on seeds 0 to 9 (0 differences), SS2 beyond the identity golden, the load and `verify` times of SS13 (`report`, which runs `verify`, takes 0.9 to 1.4 s in all on the largest worlds), the rich-side share of SS17 (not readable from the tables), and the 2048 set X.

## 3. Size and time

The nine tables take 108 KB (A) and 112 KB (B) at the median and 204 KB at most (seed 146), against 256 and 512 KB; the world file grows by that much (median file 7.37 MB). The longer necropolis galleries cost nothing: the start data gave 112 and 116 KB, since six catacombs fewer per world weigh more. Processor time of the stage: about 0.02 s per world.

## 4. Misses and what stands in the way

1. **The great dungeon of seed 102 has 4 rooms (SS11, the floor).** Rule 9.5 chooses by (levels, prizes, lowest id) and never looks at rooms. In seed 102 the winner is a fallen temple with a relic (site 49, three levels) standing on a cell a town plan reserves, so 7.5's grounding confines its footprint to the cell's own 16 m square: one room a floor, whatever `great_add` says (a built floor takes "the footprint of 7.5", which the ground has already cut). A mine of 23 rooms and a lair of 14 with the same three levels lose the tie on id. Seed 32, also a temple, sits at exactly 12 rooms for the same reason; seed 174 has 12 as well. No data field reaches this. A rule change would: rank the candidates by rooms that can be laid (or put a built structure confined to its cell behind the others), or lay the great dungeon's added rooms below ground. For the engineer and the lead.
2. **`ground_relaxed` 4.3% of ground structures against 3%** (185 of 4,347; 93 of 200 worlds have one, at most 10). A footprint is relaxed when not even 2 by 2 steps is dry and clear at its anchor; the kit sizes do not matter, since the rule already shrinks to the smallest footprint. It follows where P6-04 put the site (a wet cell, or the edge of another town's footprint). Only a rule that moves the footprint as 6.2 moves the entrance would lower it; or the bound is restated to 5%.
3. **Crypt median 1 room** against 3 to 20. By rule 7.7 a tomb or barrow with no dungeon row is one sealed chamber, and barrows are 57 of a world's 77 crypts. Among crypts with more than one room the median is 10. The bound should be read on those, or restated.
4. **No burrow into a neighbour in 200 worlds** (target 2%, "may be rare"). It needs two dug-kit structures on one settlement plan with rooms 2 to 16 m apart on one floor height; fixtures only.

## 5. Notes from the pictures

- A two-level major catacomb has every burial chamber on its first level and none on the second: by 9.3 a tomb with no dungeon row lies on ordinal 1 + (k mod (T_c - 1)), which is always 1 when T_c is 2. The lower level is galleries and a few cells (`s2-catacomb-64-level2.png`). With the new thresholds most catacombs are of this kind (87% in A have two levels). `catacomb_levels` 3 would spread the dead over two levels and leave the third as the deep one; not changed here, since it alters what Paul agreed to see first. For the lead.
- The rough galleries of a goblin catacomb taper to a point at both ends (the outline rule applied to a 2 m wide room).
- In the mountain hold (`s2-mountain-hold-41.png`) the plan boxes of level -1 overlap each other and the great hall; it reads as a heap, not as halls.
- Mines read well in shape but the workings are small against 100 m drifts; at the scale that shows a whole level (2 or 3) the items are not visible. The great dungeon picture is 2,552 pixels wide for four levels.
- Tower floors are 16 m across: at the largest scale (8) a floor is still a 176 pixel picture.
- Caverns, the tomb, the ruined tower and the dug barrow read clearly.

## 6. Re-records and checks

Data content hash of `game/data`: 94ccb22f... to 5b7c86f0... (`p3-01-data.txt` from `p3_data_reference.py golden`, with `geo` and `geo-small`; the pin in `history_alliances_data_test.cpp`; a generated world's `content_hash` equals it). The new `structures.toml` is copied to the 14 test data roots that held the shipped file and the necropolis kit to `geo`, `geo-small` and `ferry`; the four fixture roots under `worldgen/tests/data/structures/` are rewritten by the reference's `grids` (`grids.txt` itself did not change). `p6-09-structures.txt` is re-recorded from the reference's `golden` (901 lines moved: fixture hashes, the tuning vectors and the world cases); `p6-09-identity.txt` reproduces unchanged.

After the rebuild (`linux-gcc-release`): `ctest -R 'structures|p609|golden|partition|alliances$|history-settings'` 35 of 35 pass (788 s); reference `selfcheck` ok, `grids --check` 61 files reproduced, `golden --check` reproduced, `check-world --cli` 0 differences on seeds 0 to 9; the rebuilt engine gives the same world hash as the sweep's worlds on those seeds. `p3_data_reference.py check` reports 14 failures of its own older self-checks (it expects hashes of an earlier version; not from this change). The world-hash files `p0/p1/p3-worlds.txt` are not recorded (validation's).
