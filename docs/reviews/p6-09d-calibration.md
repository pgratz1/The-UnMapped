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

## r3 calibration (2026-12-24)

Generator 0.60.0, schema 35, branch `p6/09d-richer-holds` at 46ae7b5f, `linux-gcc-release`, the shipped r3 values (H7 to H10 on, `hold_wear` 2). The same 200 default worlds at 1024 (A seeds 0 to 99, B seeds 100 to 199). Per world: `generate`, `report` (passed the reader on all 200), the reference's `check-world --tuning shipped --cli` (0 differences on all 200), the P6-09 census script and a per-hold record (the reference's `invariants` and `r3_hold_measures`, and the stored tables for joins, items and wear). **No shipped value was changed.** Three targets are missed (section "Misses" below); one of them has a knob, tried on copies of the data root only.

### Targets

| # | Target and bound | A | B | |
| --- | --- | --- | --- | --- |
| RH1 | invariants 1 to 16, every world | 0 differences, 0 invariant problems | the same | met; seed 3 at 2048 not run here |
| RH2 | rooms per hold, under 1,000 people: median at least 8 | 13 | 13 | met |
| | 1,000 to 2,999: median at least 15, none below 9 | 25, fewest 19 | 25, fewest 19 | met |
| | 3,000 and more: median at least 28 | 43, fewest 29 | 43, fewest 32 | met |
| | at most 200 in one hold | 73 (seed 74) | 73 (seed 145) | met |
| RH3 | used levels with 5 or more rooms at least 90% | 99.9% of 13,432 | 99.9% of 14,045 | met |
| | with 3 or more rooms at least 98% (r2: 97.6%) | 13,430 of 13,432 | 14,045 of 14,045 | **met** (99.99% pooled; the two are the hall levels of holds of 96 and 111 people) |
| | `hold_bare` 0 in at least 99% of worlds | 100% | 100% | met |
| RH4 | seed 2 settlement 12: three levels, at least 6 rooms each, 30 in all | 13, 16 and 15 rooms, 44 in all | | met |
| RH5 | no overlap (ST6) | none | none | met |
| | `hold_unroomed` 0 in at least 90% of worlds (r2: 85%) | 100% (0 parts unroomed) | 100% (0) | **met** |
| RH6 | added rooms dropped at most 10% of those tried | 3.3% (3,031 of 90,685) | 3.5% (3,434 of 96,885) | met (dropped = the world's counter less 0.59.0's for the same seed) |
| | SS5: at most 5% over all structures | 1.2% | 1.4% | met |
| RH7 | every world: a hold with 2 levels of 6 or more rooms and 20 in all | 100 of 100 | 100 of 100 | met; `hold_floored` 0 everywhere |
| RH8 | damaged plan rooms 15 to 50% (fallen holds) | 26.1% | 27.9% | met (the 80% bound is RH16's now) |
| RH9 | nine tables at most 256 KB at the median, 512 KB at most | 188 KB, 396 KB (seed 73) | 204 KB, 388 KB (seed 196) | met |
| | world file at most 160 KB larger than 0.59.0 at the median | +82 KB (most +196 KB) | +88 KB (most +184 KB) | met |
| | outline blobs at most 15% | 7.3% | 7.4% | met |
| RH10 | `generate` at most +0.3 s of processor time | seed 42: 27.34 s against 27.36 s at 0.59.0 (four runs each, interleaved, same machine) | | met (no cost) |
| | `StructureIndex::load`, `verify` | not measured (no command prints them); the whole `report` of seed 42 takes 1.04 s | | not measured |
| RH11 | older targets | SS3 160; 175. SS4 dungeon median 8; 8. SS9 quarters on two or more levels in 100% of worlds (83.2%; 85.3% of holds). SS14 77%; 82%. SS15 97%; 97%. SS16 with holds: collapsed 17.1%; 17.3%, damaged 31.6%; 31.9% (bounds 10 to 40 and 15 to 50). SS17 drift 50 m, passage per mine level 374; 358 m | | as at r2, inside their bounds |
| RH12 | population levels reaching 700 per mille of the hall level's span: at least 90% | 96.9% of 6,438 | 96.8% of 6,921 | met |
| | rough holds alone at least 90% | 96.7% | 96.5% | met |
| | above 1,500 per mille at most 2% | 0.3% | 0.2% | met |
| | floor: every world 75% and a hold with every level | 100 of 100 | 100 of 100 | met; poorest world seed 149 (21 of 24 levels, 87.5%) |
| RH13 | rough holds: median area of added quarter rooms at least 60% of the rows' | 112 m² against 187 m², 59.9% | 112 against 187, 59.9% | **missed** by 0.1 point |
| | each population level's `lots` at least 50% of the hall level's, in at least 75% of the holds | 92.1% of 4,448 | 91.3% of 4,644 | met |
| | hewn holds (reported) | 96 m² against 169 m², 56.8%; 89.1% | the same; 88.3% | reported |
| | floor: the hold of RH7 has quarter rooms at 40% of its rows on each level | some hold that meets RH7 does in 100 worlds; the hold with most rooms does in 67 | 100; 59 | met as "a hold of RH7"; see below |
| RH14 | alike levels in at most 2% of holds with two population levels | 0 of 1,359 | 0 of 1,567 | met |
| | a turn on at least 90% of rough population levels, at most 60% of hewn | 100%; 20.3% | 100%; 21.8% | met |
| | no one recipe (galleries, quarter rooms) on more than 25% of rough population levels | 34.3% (6 legs, 5 rooms: 1,909 of 5,568) | 35.3% (2,089 of 5,919) | **missed** |
| | floor: at most one hold with alike levels in a world | 100 of 100 | 100 of 100 | met |
| RH15 | `hold_joined` equals the sunk heads | 4,441 = 4,441 | 4,801 = 4,801 | met in every world |
| | a used level below −1 with fewer than 3 rooms in at most 0.5% | 0 of 7,141 | 0 of 7,573 | met |
| | cellar levels (expected about 700 in 200 worlds), 99% with 3 or more rooms | 703, all with 3 or more (median 8 rooms) | 652, all | met; 1,355 in 197 worlds, twice the estimate |
| | joins that cross another plan room at most 10% | 25.6% (1,138 of 4,441) | 25.7% (1,236 of 4,801) | **missed** |
| | floor: no hold's deepest used level is a single room | 100 of 100 | 100 of 100 | met |
| RH16 | fallen holds (decay 2 or more) with a room of state 1 or 2: all | 1,209 of 1,209 | 1,109 of 1,109 | met |
| | a collapsed room or blocked way: all but invariant 13's exceptions; at least 95% of one-level holds | 1,208 of 1,209; 362 of 363 | all; 328 of 328 | met (the one is seed 21 settlement 25: room 1 and one hall) |
| | `hold_wear_floor` in at most 40% | 6.1% | 5.0% | met |
| | collapsed plan rooms 5 to 35% | 27.2% | 26.2% | met |
| | witness seed 42 settlement 55 | four damaged and two collapsed rooms, three blocked links; the great hall itself is intact | | see below |
| RH17 | holds with an item, standing; fallen (reported) | 10.5%; 54.0% | 10.5%; 53.2% | reported (seeds 2, 25, 42: 11 of 79, 2 of 9, 16 of 79) |
| | annals at a capital hold held as items: all | 480 of 480 | 489 of 489 | met |
| | holds with a member prize and a hub below −1 that have a strongroom at least 90% | 96.0% of 499 | 95.9% of 466 | met; 926 strongrooms, at most 24 in a world |
| | floor: a hold with an item of kind 3, 4 or 5 in every world | 100 of 100 | 100 of 100 | met; poorest seed 25 (2 holds of 9) |
| RH18 | cost of r3 | RH6, RH9 and RH10 above; rooms per hold median 13 / 25 / 43 against r2's 12 / 21 / 37 | | met |

### Misses

- **RH13, 59.9% against 60%.** Quarter-room areas are multiples of 4 m²; the median is 112 m² and 116 would pass. `hold_row_long_max` does not bind: 18 in place of 16 gives byte-for-byte the same counts on seeds 0 to 19. `hold_row_deep_max` 7 in place of 6 does: on all 200 worlds (generated from a copy of the data root, stored rooms equal to the reference's rows with the world's own values, `report` passing) the median is 120 m², **64.2%** in A and in B, with RH6 3.4%; 3.6%, RH9 unchanged (188; 204 KB), RH12 97.0%; 97.1%, dwellings per added warren level 44, and no other target moved. Not applied: it moves world bytes and the data hash, and the two misses below need the lead in any case. If the lead wants RH13 met by tuning, the one change is `hold_row_deep_max = 7` in `game/data/derive/structures.toml`.
- **RH13's floor** reads "the hold of RH7". Every world has a hold that meets RH7 and has quarter rooms at 40% of its rows on every level. The hold with most rooms does not in 74 worlds (typically a warren of 7,000 to 8,000 people at 29 to 38%; lowest seed 0 settlement 62, a dwarven hold of 4,579, at 16%): large holds have the largest rows and the caps hold their added rooms down. Counted as met; the reading is the lead's.
- **RH14, one recipe on 34 to 35% of rough population levels (bound 25%).** The recipe is fixed by population: every warren of 1,000 to 1,999 people gets five quarter rooms and two arms of three legs, and that band holds the most warrens. The second recipe (6 legs, 6 rooms) has 24%. The counts come from `hold_room_people`, `hold_rooms_min` and `hold_rooms_max`, which are r2 fields; no r3 field moves it. A rule (a drawn count) or a restated bound is needed.
- **RH15, joins crossing another plan room: 25.7% (bound 10%).** Measured as the join's cover (8.1) against the true cover of every other plan room of its level. Dwarven holds: 2,362 of 8,919 joins (26.5%); goblin: 12 of 323 (3.7%). By the centre line alone 21.9%; by a room that is not one of the joined gallery's own rows 24.1%. The crossed rooms are plan galleries (2,062), rows (442), halls (26). No join crosses an added room. Dwarven sunk galleries lie side by side, so a straight join from the hub passes the nearer ones. There is no knob (spec 21 point 11: routing would need a path search).
- **RH16's witness.** Seed 42 settlement 55 shows damage and collapse by chance, so the floor does not act and the great hall stays intact. The target's wording ("a damaged great hall") expects the floor; great halls are damaged in 42% of fallen holds.

### Other figures

- Dwellings (`lots`) on an added population level, median: warrens 42; 43 (hall level 39), dwarven holds 30; 33 (hall level 6; 5). Quarter rooms per level, median 6 and 5.
- `hold_sunk` 4,441; 4,801 (median 38.5; 42 a world, most 143), all joined. Levels per hold: one 1,671, two 7,512, three 3,546, four 26, five 8; 1,024 holds have a level below their population levels.
- Processor time of a sweep world (two threads, three at once): median 27.2 s.

### The poorest world

By RH7 the poorest is **seed 2**: its best hold is settlement 12 (4,959 people), levels of 13, 16 and 15 rooms, 44 in all (r2: seed 169 with 38; seed 169 now has 45 in settlement 25). By RH12 seed 149 (87.5% of levels reach 700 per mille), by RH17 seed 25 (two of nine holds hold an item).

### Files

Under `~/.cache/the-unmapped/out/p6-09d/r3-calib/`: `scripts/` (`main.sh`, `sweep.sh`, `r3one.py`, `agg.py`, `census.py`, `variant.sh`, `variants.sh`, `sweep-variant.sh`), `final/` (all 200 worlds `s<seed>.db` with their records), `agg.txt` and `ss.txt` (the figures above), `timing/t.txt`, `variants.log` (seeds 0 to 19 with `hold_row_long_max` 18 and with `hold_row_deep_max` 7), `deep7-all/` and `agg-deep7.txt` (the 200-world run with `hold_row_deep_max` 7; records only), `data-v-deep7/` (the altered copy of the data root).

## r4 calibration (2026-12-24)

Generator 0.60.0, schema 35, branch `p6/09d-richer-holds` at 4552ff65, `linux-gcc-release`, the shipped r4 values (`hold_join_chain` 1, `hold_den_deep_min` 2, `hold_row_deep_max` 7). The same 200 default worlds at 1024 (A seeds 0 to 99, B seeds 100 to 199), one sweep, no knob changed. Per world: `generate`, `report` (passed the reader on all 200), the reference's `check-world --tuning shipped --cli` (**0 differences on all 200**), the P6-09 census script and a per-hold record (the reference's `invariants`, `hold_invariants_r3` with `chain_scan`, `hold_invariants_built_r4` and `r3_hold_measures` under `use_060_r4()`, the reference's own join rounds for the forced joins, and the engineer's `measure.py` on the stored rows as a second count of the joins). The stored rooms equal the reference's rows in all 200 worlds. **No target is missed.**

### Targets

| # | Target and bound | A | B | |
| --- | --- | --- | --- | --- |
| RH1 | invariants 1 to 19, every world | 0 differences, 0 invariant problems | the same | met; seed 3 at 2048 not run here |
| RH2 | rooms per hold, under 1,000 people: median at least 8 | 13 | 13 | met |
| | 1,000 to 2,999: median at least 15, none below 9 | 25, fewest 19 | 25, fewest 19 | met |
| | 3,000 and more: median at least 28 | 43, fewest 29 | 43, fewest 32 | met |
| | at most 200 in one hold | 73 (seed 74) | 73 (seed 145) | met |
| RH3 | used levels with 5 or more rooms at least 90% | 99.9% of 13,432 | 99.9% of 14,045 | met |
| | with 3 or more rooms at least 98% | 13,430 of 13,432 | 14,045 of 14,045 | met (the two are the hall levels of seed 21 settlement 25 and seed 63 settlement 30, holds of 96 and 111 people, as at r3) |
| | `hold_bare` 0 in at least 99% of worlds | 100% (0 in all) | 100% (0) | met |
| RH4 | seed 2 settlement 12: three levels, at least 6 rooms each, 30 in all | 13, 16 and 15 rooms, 44 in all | | met |
| RH5 | no overlap (ST6) | none | none | met |
| | `hold_unroomed` 0 in at least 90% of worlds | 100% (0 parts unroomed) | 100% (0) | met |
| RH6 | added rooms dropped at most 10% of those tried | 3.2% (2,904 of 90,687) | 3.4% (3,274 of 96,884) | met |
| | SS5: at most 5% over all structures | 1.2% | 1.3% | met |
| RH7 | every world: a hold with 2 levels of 6 or more rooms and 20 in all | 100 of 100 | 100 of 100 | met; `hold_floored` 0 everywhere |
| RH8 | damaged plan rooms 15 to 50% (fallen holds) | 26.1% | 28.1% | met |
| RH9 | nine tables at most 256 KB at the median, 512 KB at most | 186 KB, 396 KB (seed 73) | 204 KB, 388 KB (seed 196) | met (pooled median 196 KB) |
| | world file at most 160 KB larger than 0.59.0 at the median | +82 KB (most +196 KB) | +88 KB (most +184 KB) | met |
| | outline blobs at most 15% | 7.3% | 7.5% | met |
| RH10 | `generate` at most +0.3 s of processor time | seed 42: 27.36 s (four runs, 27.35 to 27.38, quiet machine) against 27.34 s at r3 | | met (no cost) |
| | `StructureIndex::load`, `verify` | not measured (no command prints them); the whole `report` of seed 42 takes 1.05 s | | not measured |
| RH11 | older targets | SS3 160; 175. SS4 dungeon median 8; 8. SS9 quarters on two or more levels in 100% of worlds (83.2%; 85.3% of holds). SS14 77%; 82%. SS15 97%; 97%. SS16 with holds: collapsed 17.0%; 17.3%, damaged 31.6%; 31.9%. SS17 drift 50 m, passage per mine level 374; 358 m | | as at r3, inside their bounds |
| RH12 | population levels reaching 700 per mille of the hall level's span: at least 90% | 97.1% of 6,438 | 97.1% of 6,921 | met |
| | rough holds alone at least 90% | 96.9% | 96.9% | met |
| | above 1,500 per mille at most 2% | 0.3% | 0.2% | met |
| | floor: every world 75% and a hold with every level | 100 of 100 | 100 of 100 | met; poorest world seed 7 (45 of 51 levels, 88.2%) |
| RH13 | rough holds: median area of added quarter rooms at least 60% of the rows' | 120 m² against 187 m², **64.2%** | 120 against 187, **64.2%** | **met** (r3: 59.9%) |
| | hard floor (invariant 19): no added quarter room of a rough hold under 2 steps on a side | 0 of 35,977 | 0 of 38,357 | met |
| | each population level's `lots` at least 50% of the hall level's, in at least 75% of the holds | 94.8% of 4,448 | 93.9% of 4,644 | met |
| | hewn holds (reported) | 96 m² against 169 m², 56.8%; 90.8% | 100 against 169, 59.2%; 90.1% | reported |
| | floor: some hold that meets RH7 has quarter rooms at 40% of its rows on each level | 100 of 100 (the hold with most rooms does in 79) | 100 of 100 (80) | met |
| RH14 | alike levels in at most 2% of holds with two population levels | 0 of 1,359 | 0 of 1,567 | met |
| | a turn on at least 90% of rough population levels, at most 60% of hewn | 100%; 20.2% | 100%; 22.0% | met |
| | no one recipe (galleries, quarter rooms) on more than 40% of rough population levels | 34.3% (6 legs, 5 rooms: 1,909 of 5,568) | 35.3% (2,088 of 5,919) | **met** against the restated bound |
| | floor: at most one hold with alike levels in a world | 100 of 100 | 100 of 100 | met; largest one-recipe share in a world 91% (seed 0, 23 levels) |
| RH15 | `hold_joined` equals the sunk heads | 4,441 = 4,441 | 4,801 = 4,801 | met in every world |
| | a used level below −1 with fewer than 3 rooms in at most 0.5% | 0 of 7,141 | 0 of 7,573 | met |
| | cellar levels, 99% with 3 or more rooms | 703, all (median 8 rooms) | 652, all | met |
| | passing joins at most 10% pooled and at most 10% of hewn holds' | 0 of 4,441; hewn 0 of 4,253 | 0 of 4,801; hewn 0 of 4,666 | **met** (r3: 25.7% crossing) |
| | diagonal join legs 0 (invariant 17) | 0 | 0 | met |
| | floor: no hold's deepest used level is a single room | 100 of 100 | 100 of 100 | met |
| RH16 | fallen holds (decay 2 or more) with a room of state 1 or 2: all | 1,209 of 1,209 | 1,109 of 1,109 | met |
| | a collapsed room or blocked way: all but invariant 13's exceptions; at least 95% of one-level holds | 1,208 of 1,209; 362 of 363 | all; 328 of 328 | met (the one is seed 21 settlement 25, as at r3) |
| | `hold_wear_floor` in at most 40% | 6.0% | 5.0% | met |
| | collapsed plan rooms 5 to 35% | 27.0% | 25.9% | met |
| | witness seed 42 settlement 55: damaged and collapsed rooms | five damaged and two collapsed rooms of 31 | | met as restated (L-45) |
| RH17 | holds with an item, standing; fallen (reported) | 10.5%; 54.0% | 10.5%; 53.2% | reported (seeds 2, 25, 42: 11 of 79, 2 of 9, 16 of 79) |
| | annals at a capital hold held as items: all | 480 of 480 | 489 of 489 | met |
| | holds with a member prize and a hub below −1 that have a strongroom at least 90% | 96.4% of 499 | 95.7% of 466 | met; 927 strongrooms, at most 24 in a world |
| | floor: a hold with an item of kind 3, 4 or 5 in every world | 100 of 100 | 100 of 100 | met; poorest seed 25 (2 holds of 9) |
| RH18 | cost | RH6, RH9 and RH10 above; rooms per hold median 13 / 25 / 43, as at r3 | | met |

### Joins (8.2)

Counted twice, from the stored rows (`measure.py`) and by the reference's `chain_scan`; the two agree on every figure.

| | A | B | pooled |
| --- | --- | --- | --- |
| joins (= `hold_joined`) | 4,441 | 4,801 | 9,242 |
| whose `a` is the hub | 1,902 (42.8%) | 2,034 (42.4%) | 3,936 (42.6%) |
| forced joins (the reference's own rounds) | 0 | 0 | **0 in 200 worlds** |
| passing a room | 0 | 0 | 0 |
| diagonal legs | 0 | 0 | 0 |
| three-point joins (two legs) | 3,228 | 3,532 | 6,760 (73.1%) |
| `a` is a plan row | 28 | 21 | 49 |
| most joins with one hub as `a` | 7 (seed 96 settlement 43, level −2) | 6 (seed 182 settlement 121, level −2) | 7 |
| most joins in one hold | 9 (seed 66 settlement 93) | 10 (seed 111 settlement 80) | 10 |
| longest join | 84 m (seed 18 settlement 30) | 76 m (seed 119 settlement 54) | 84 m |

By race: goblin holds 323 joins, 289 from the hub (89.5%), at most 2 on one hub, none passing; dwarven holds 8,919 joins, 3,647 from the hub (40.9%), at most 7 on one hub, none passing. No join has an `a` that does not precede its `b`. **No world holds a forced join**, so the forced rule still rests on grid `r4_forced` and the scene vectors only; there is no forced-join world to keep or to add as a witness. The critic's "at most two joins on one side of a hub" is not measured by side; a hub with 7 joins exists.

### Dens (7.4)

Added quarter rooms of population levels, by their lesser side, from the stored rows (the reference's `dens` counts agree):

| | A | B |
| --- | --- | --- |
| rough holds: rooms | 35,977 | 38,357 |
| lesser side under the minimum (4 m) | 0 | 0 |
| lesser side exactly 4 m | 10,279 (28.6%) | 11,208 (29.2%) |
| hewn holds: rooms; under 4 m; exactly 4 m | 4,591; 0; 309 (6.7%) | 5,312; 0; 345 (6.5%) |

The share at the minimum (28.9% pooled) is the "about a quarter" the spec expects (r3: 28% at 4 m or less, of which 4.4% were 2 m); the integration notes' 34% was a sample of eight worlds.

### Other figures

- `hold_unroomed` 0 and `hold_bare` 0 in all 200 worlds. Used levels with fewer than 3 rooms: 2 of 27,477, both hall levels (RH3 above); none below level −1.
- Dwellings (`lots`) on an added population level, median: warrens 45; 45 (hall level 39), dwarven holds 33; 35 (hall level 6; 5).
- `hold_sunk` 4,441; 4,801 (median 38.5; 42 a world, most 143), all joined. Levels per hold: one 1,671, two 7,512, three 3,546, four 26, five 8, as at r3.
- Great halls damaged in 40.8%; 43.7% of fallen holds.
- Processor time of a sweep world (two threads, three at once): median 27.2; 27.0 s.

### The poorest world

By RH7 **seed 2** (best hold settlement 12, 4,959 people: 13, 16 and 15 rooms, 44 in all), as at r3; in B seed 169 (settlement 25, 45 rooms). By RH12 seed 7 (88.2% of population levels reach 700 per mille), by RH17 seed 25 (two of nine holds hold an item). By RH13's floor read on the hold with most rooms, seed 0 settlement 62 (a dwarven hold of 4,579 at 20%); every world has a hold of RH7 that meets it.

### Not measured

RH1 on seed 3 at 2048 and the 2048 set; `StructureIndex::load` and `verify` times; joins per side of a hub; pictures.

### Files

Under `~/.cache/the-unmapped/out/p6-09d/r4-calib/`: `scripts/` (`main.sh`, `sweep.sh`, `r4one.py`, `measure.py`, `agg.py`, `census.py`), `final/` (the per-seed records `s<seed>.hold.json`, `.census.json`, `.cw.txt`, `.structures.txt`, `.time`, and the worlds of seeds 18, 25 and 42; the other 197 world files are deleted), `agg-final.txt` and `ss-final.txt` (the figures above), `timing/t.txt`, `main.log`.
