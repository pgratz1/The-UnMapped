# P6-09d richer holds: calibration

Generator 0.60.0, schema 35, branch `p6/09d-richer-holds` at 0ea9aeb4, `linux-gcc-release`. Default worlds at 1024 with the shipped data, set A seeds 0 to 99 and set B seeds 100 to 199 (200 worlds, generated once; `report` passed on every one). **No tuning changed**: one sweep (the shipped values) was run. The two misses below cannot be moved by `hold_room_people`, `hold_rooms_min` or `hold_rooms_max`, so no tuning sweep was made.

Method: per world `generate`, `report`, the reference's `check-world --tuning shipped --cli` (stored rows against the recomputation and its invariant scan), the P6-09 census script (SQL on the nine tables, `dbstat` for sizes) and a per-hold dump of the reference's rows (population, levels, rooms, rooms tried). File sizes are compared seed by seed with the 200 worlds of the P6-09 calibration at 0.59.0. Worlds were deleted after measuring, except seeds 2, 25 and 42.

## 1. Targets

| # | Target and bound | A | B | |
| --- | --- | --- | --- | --- |
| RH1 | invariants 1 to 9, every world | 0 differences and 0 invariant problems in 100 worlds | the same in 100 | met for A and B; seed 3 at 2048 not run here (the slow entry holds it) |
| RH2 | rooms per hold, under 1,000 people: median at least 8 | 12 (1,212 holds) | 12 (1,118) | met |
| | 1,000 to 2,999: median at least 15, none below 9 | 21, fewest 15 (3,720 holds) | 21, fewest 16 (3,787) | met |
| | 3,000 and more: median at least 28 | 37, fewest 32 (1,359 holds) | 37, fewest 30 (1,567) | met |
| | at most 200 in one hold | 67 (seed 38) | 68 (seed 101) | met |
| RH3 | used levels with 5 or more rooms at least 90% | 96.1% of 13,410 | 96.8% of 14,025 | met |
| | with 3 or more rooms at least 98% | 97.3% | 97.8% | **missed** (97.6% pooled), see 2.1 |
| | `hold_bare` 0 in at least 99% of worlds | 100% | 100% | met |
| RH4 | seed 2 settlement 12: three levels, at least 6 rooms each, at least 30 in all | levels of 13, 12 and 12 rooms, 37 in all | | met |
| RH5 | no overlap (ST6) | none (`report` and `check-world` pass) | none | met |
| | `hold_unroomed` at most 1% of below parts, pooled | 26 of 129,228 | 26 of 134,794 | met (0.02%) |
| | `hold_unroomed` 0 in at least 90% of worlds | 85% | 85% | **missed**, see 2.2 |
| RH6 | added rooms dropped at most 10% of those tried | 2.9% (1,863 of 64,600) | 3.1% (2,133 of 69,882) | met |
| | SS5: at most 5% over all structures | 0.9% | 0.9% | met |
| RH7 | every world: a hold with 2 levels of 6 or more rooms and 20 rooms in all | 100 of 100 | 100 of 100 | met; `hold_floored` 0 in every world |
| RH8 | holds of decay 2 or more with a damaged or collapsed room at least 80% | 98.6% of 1,209 | 98.9% of 1,109 | met |
| | damaged plan rooms 15 to 50% | 39.3% | 40.8% | met |
| RH9 | nine tables at most 256 KB at the median, 512 KB at most | 174 KB, 348 KB (seed 73) | 184 KB, 352 KB (seed 196) | met |
| | world file at most 160 KB larger than 0.59.0 at the median | +66 KB (most +148 KB) | +68 KB (most +148 KB) | met |
| | outline blobs at most 15% | 6.4% | 6.5% | met |
| RH10 | `generate` at most +0.3 s of processor time | seed 42: 27.46 s against 27.46 s at 0.59.0 (four runs each, interleaved, same machine; the figure given was 27.46 s) | | met (+0.00 s) |
| | `StructureIndex::load` at most 200 ms, `verify` at most 800 ms | not measured: no command prints them. The whole `report` of seed 42, which runs `verify`, takes 1.04 s of processor time | | not measured |
| RH11 | older targets | see section 3 | | as at 0.59.0 |

By people (pooled, lower median of rooms; race 2 and race 3 of the `structure` rows): under 1,000 people 12 and 17; 1,000 to 2,999 people 21 and 28; 3,000 and more 37 and 43. The smallest hold of all has 2 rooms (seed 21 settlement 25, 96 people, one level); 207 of the 2,330 holds under 1,000 people have fewer than 9 rooms, which the target allows.

**RH7, the poorest world:** seed 169, whose best hold is settlement 25 (4,015 people): three levels of 14, 12 and 12 rooms, 38 rooms in all. In A the poorest is seed 17 (settlement 22, 6,815 people: 12, 15 and 15 rooms, 42 in all).

**Counter totals** (A, B, both):

| Counter | A | B | 200 worlds |
| --- | --- | --- | --- |
| `hold_sunk` | 4,417 (median 38.5 a world) | 4,780 (median 42, most 143) | 9,197 |
| `hold_unroomed` | 26 in 15 worlds | 26 in 15 worlds | 52 in 30 worlds (most 6, seed 92) |
| `hold_bare` | 0 | 0 | 0 |
| `hold_floored` | 0 | 0 | 0 |
| `rooms_dropped` (all structures) | 1,902 | 2,180 | 4,082 |

Holds with a level deeper than their population gives (a sunk group took it): 659 of 2,330 under 1,000 people, 365 of 7,507 from 1,000 to 2,999, none of 2,926 above.

## 2. Misses

### 2.1 RH3: 97.6% of used levels hold 3 or more rooms (bound 98%)

Of the 27,435 used levels, 671 hold one or two rooms. 669 of them are levels below the hold's population levels (below level −Q_P), which exist only because a sunk group of the plan took them (spec H2); they hold that group's rooms and nothing else, since hubs, galleries and quarter rooms are added only on levels −2 to −Q_P. The other two are the hall levels of holds of 96 and 111 people. Every hall level of a larger hold and every added level has 3 or more rooms (26,122 levels, two below 3; 25 below 5).

The three knobs act only on the added levels, so they cannot move this. Closing it needs a rule (a hub and rooms on a level that only a sunk group uses, or such a group counted apart) or a restated bound; of the levels the rule furnishes, 99.99% hold 3 or more rooms. Left for the lead.

### 2.2 RH5: `hold_unroomed` is 0 in 85% of worlds (bound 90%)

30 of 200 worlds have an unroomed group: 52 parts in all, 0.02% of the below parts, at most 6 in one world (seed 92). The pooled bound of 1% is met fifty times over; only the count of worlds misses. An unroomed group is a plan group that finds no free level within `quarter_levels_max`; the three knobs do not enter. Left for the lead (restate as a share of parts, or accept).

## 3. Older targets (RH11)

| # | A | B | At 0.59.0 (A, B) |
| --- | --- | --- | --- |
| SS3 structures, median | 160 (38 to 447) | 175 (62 to 423) | 160, 175 |
| SS4 rooms per dungeon structure, median | 8 | 8 | 8, 8 |
| SS4 by family (built, mine, cavern, crypt, hold) | 9 / 19 / 6 / 1 / 21 | 9 / 19 / 6 / 1 / 21 | 9 / 17 / 6 / 1, 9 / 18 / 5 / 1 (holds 11 to 16) |
| SS4 most rooms: site-owned, hold | 70, 67 | 70, 68 | 71 and 28, 70 and 27 |
| SS5 rooms dropped | 0.9% | 0.9% | 0.03% |
| SS6 frontier placements | 1.0% (census approximation) | 1.0% | 2.7%, 2.3% (instrumented) |
| SS7 `entry_unplaced` 0; `ground_relaxed`; `threshold_wet`; `burrow_unplaced` | 100%; 4.4%; 0; 0 | 100%; 4.2%; 0; 0 | the same |
| SS8 wild structures on a way | 35.8% | 35.2% | 35.8%, 35.2% |
| SS9 a hold; quarters on two or more levels; a child mine; a sealed gate | 100%; 100% of worlds (83.2% of holds); 99%; 29% | 100%; 100% (85.3%); 99%; 20% | 100%; -; 99%; 29% and 20% |
| SS10 eight types; every type; four families | 100%; rarest temple 6%, seat 7%; 99% | 100%; temple 9%, seat 13%; 99% | the same |
| SS11 floor | met in 100 worlds | met in 100 worlds | the same |
| SS12 size | see RH9 | | 108 and 112 KB, 204 KB at most |
| SS13 time | see RH10 | | |
| SS14 major catacombs | 77%; at most 5; three levels 14% | 82%; at most 4; 21% | the same |
| SS15 burrows | 97%; sealed tomb entered 86%; at most 14 | 97%; 88%; at most 12 | the same |
| SS16 ruin, with holds: collapsed 10 to 40%, damaged 15 to 50% | 12.2%, 34.0%; lost storey 98 of 98 | 12.9%, 34.1%; 99 of 99 | 12.0% and 12.5%, 29.2% |
| SS17 drift segments; passage per mine level | 50 m; 374 m | 50 m; 358 m | 50 m; 419 m, 418 m |

Read with care: the mine family's median rose from 17 or 18 to 19 and the passage per mine level fell from about 418 m to 374 and 358 m against 0.59.0's calibration figures. The stage should not touch site-owned mines; the census script is the same, so the difference lies either in which structures it counts as mine levels now (child mines of holds) or in the branch's merges. All of them stay inside their bounds. Not traced.

## 4. Not measured

- RH1 on seed 3 at 2048 and the 2048 set (seeds 0 to 9, "reported").
- RH10's `StructureIndex::load` and `verify` times.
- SS17's rich-side share (not readable from the tables), SS6 with the instrumented reference.

## 5. Files

Under `~/.cache/the-unmapped/out/p6-09d/calib/`: `scripts/` (`main.sh`, `sweep.sh`, `census.py`, `holdone.py`, `rh.py`), `final/` (per seed: time, generate log, `[structures]` block, `check-world` result, census and hold records; `census.jsonl`, `holds.jsonl`; the worlds `s2.db`, `s25.db`, `s42.db`), `timing/t.txt`, and `pictures/` (`render --hold-plan`): `s2-hold-12.png` (the RH4 witness), `s2-hold-41.png` (5,130 people: 9, 19 and 15 rooms), `s169-hold-25.png` (the poorest world's best hold), `s2-hold-15.png` (a fallen hold of decay 4, 1,391 people: five damaged plan rooms, four damaged and two collapsed added rooms).
