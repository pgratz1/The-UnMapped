# P5 exit check at generator 0.33.0

Measurement only. Nothing in the generator, data or golden files was changed or tuned. Spec reference: `docs/specs/p5-00-history-depth-overview.md` 8.1 and 8.3, and `docs/specs/p3-00-history-overview.md` 12.3.

## Method

Build `linux-gcc-release`, worktree branch `p5/exit-check`, `--data game/data`, map size 1024, span 6,000. Four sets: D seeds 0 to 199 at default settings; M seeds 0 to 49 with `--divine-activity meddling`; T seeds 0 to 49 with `--divine-activity distant`; L seeds 0 to 49 with `--monster-pressure low`. All 350 worlds generated without failure. Scripts and results are kept in `~/.cache/the-unmapped/out/p5-exit/` (`gen.py`, `measure.py`, `agg.py`, `results.json`, `summary.json`, `timing.json`); the world files were deleted after measuring.

How a measure was read. A race "takes part" in an event when its id is a participant (entity type 1), when one of its civilizations is (type 3), when one of its figures is (type 6) or when a settlement founded by one of its civilizations is (type 4). Subsystems are grouped by event kind: renaming 43, monsters 44 to 56, relations 57 to 62, alliances, trade and mines 63 to 78, figures 79 to 92, depths 93 to 99, pantheon and cults 100 to 110, artifacts 111 to 120. A god camp intervenes when a god of that camp is the actor of a kind 100 to 104 event (camp 0 good, 1 neutral, 2 evil, as in tables `race` and `god`). A monster kind appears when a row of table `monster` has that kind and is in an event when one of its monsters is a participant (type 8).

## Timing (8.1)

Ten worlds, seeds 0 to 9 of set D, generated alone one at a time with the default thread count (6 cores): wall 9.4 to 10.3 s (median 9.7 s), processor time 25.4 to 26.5 s. Budget 60 s for the default world and 2 minutes in the design: pass with a factor of six to twelve. With `--threads 1` (the other 340 worlds, five at a time) the whole `generate` took 26 to 30 s wall (median 26.5 s, max 30.1 s) and 25.9 s processor time; the single-thread time is also under 60 s. The spec's note that a stage adds at most 5 s is not separable here and was not measured per stage.

## The 8.3 table

### Every present race (set D, 200 worlds)

Hard: every race founds a civilization (P3) and takes part in at least one event of a P5 subsystem in every world: pass, 200 of 200 for each of the six races. No world in any of the four sets broke a P3 hard bound.

Over the sweep, share of worlds in which each race takes part in each subsystem, with the 90% bar of the table. Cells under 90% are marked MISS where the subsystem plausibly concerns the race (all but depths, which concerns dwarves and goblins only, and renaming, which the spec gives no bar for).

| Race | renaming | monsters | relations | alliances/trade/mines | figures | depths | pantheon | artifacts |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| elf | 57.0 | 95.5 | 98.0 | 100 | 100 | 5.5 (n/a) | 98.5 | 94.0 |
| goblin | 86.0 | 99.5 | 100 | 99.0 | 100 | 60.5 MISS | 94.0 | 95.5 |
| dwarf | 33.0 | 77.5 MISS | 100 | 99.5 | 100 | 98.0 | 86.5 MISS | 93.0 |
| faerie | 15.0 | 87.5 MISS | 100 | 100 | 100 | 2.0 (n/a) | 91.0 | 85.5 MISS |
| human | 52.5 | 86.5 MISS | 98.0 | 94.0 | 100 | 4.0 (n/a) | 87.0 MISS | 76.0 MISS |
| orc | 19.5 | 74.0 MISS | 100 | 97.5 | 100 | none | 73.5 MISS | 59.5 MISS |

Dwarves in mines (kind 77, a dwarven civilization is a participant): 99.0% of D worlds (198 of 200), pass. Sets M, T and L give 98%, 98% and 98%.

The same table on the 50-world sets stays near these values (orc in pantheon 88% at M, 36% at T; orcs in artifacts 56 to 60%). Misses are reported, not tuned.

### Every god camp

| Camp | D (bar 90%) | M (bar every world) | T (bar once in sweep) |
| --- | --- | --- | --- |
| good | 197 of 200 = 98.5%, pass | 50 of 50, pass | 36 of 50, pass |
| neutral | 200 of 200, pass | 50 of 50, pass | 48 of 50, pass |
| evil | 178 of 200 = 89.0%, MISS | 47 of 50, MISS | 25 of 50, pass |

Evil intervenes in 89.0% of default worlds, one point under the bar (22 worlds without: seeds 15, 25, 35, 38, 52, 53, 58, 74, 81, 91, 94, 107, 110, 121, 122, 124, 132, 136, 169, 173, 189, 197), and is absent from three meddling worlds (seeds 11, 31, 35). Good is also missing from 3 D worlds, so the bar of 100% at meddling fails for good in none but for evil in three.

### Every monster kind

Nine kinds in the data. Share of D worlds with a living or past monster of the kind, and the same share with the kind in an event (identical in every case, since each monster has an appearance event):

| Kind | dragon | giant | ogre | troll | undead | wyvern | ymrach | ysgarth | zhakul |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| D worlds (bar 10%) | 66.0 | 45.0 | 87.0 | 95.5 | 80.5 | 77.0 | 25.0 | 27.5 | 13.5 |

All nine pass at 10% in D, and all nine appear in at least one world of L (counts of 50: dragon 18, giant 20, ogre 35, troll 42, undead 35, wyvern 37, ymrach 7, ysgarth 5, zhakul 4): pass. The rarest, zhakul, is at 13.5% in D, which is close to the bar.

### Not empty and not runaway

P3 hard bounds checked on all 350 worlds: phases tile [0, E) (the last phase ends at E minus one), simulated phases (kinds 1, 3, 4) are 19.4% to 32.7% of E (bound 10% to 50%), at least one civilization alive at E (none missing), at least 3 settlements not ruined (minimum 44 over all sets, 51 in D), every cause id smaller than its event id, years non-decreasing with id, no overlapping `region_control` intervals, and every present race founded a civilization. Zero violations in 350 worlds: pass. Not checked here: purity across `--threads`, the table size under 5 MB (the spec's interim bound is 8 MB) and population above twice capacity.

Events per simulated year: worst world 1.64 (median world about 0.2), bound 200: pass. Median world has 1,214 events in D.

Bloc. A bloc is a civilization plus its direct allies (relation kind `alliance`, both ends civilizations); its share is the regions it and its allies control at that year over the non-islet regions (land cells without lakes at least 1,172, the shipped `islet_max_dry_cells`). Years were sampled every 50 years from 0 to E, not exactly; a run above 800 per mille would show as at least 21 consecutive samples. Largest bloc per world in D: min 169, quartiles 320 and 440, median 368, max 571 per mille (maximum over all 350 worlds 571). No world, and no single civilization alone, ever exceeded 800 per mille at any sampled year: pass. Median share at the end year is 333 per mille. Alliance intervals use `since <= y < until` and control intervals `from <= y <= to`, which can be one year off at a boundary; with margins this large it does not matter.

Monster destruction. For each monster, distinct settlements named by its overrun (49) or hold-lost (96) events over all settlements ever founded: worst single monster 5.5% (D), 5.6% (M), 2.5% (T), 1.6% (L). All monsters together: worst world 12.0% (D), 9.7% (M), 8.3% (T), 5.0% (L). Bound one quarter: pass.

## Extras

### (a) Recorded rulers per realm, set D

Figures with the ruler role (1), counted per civilization (2,274 realms over 200 worlds, including ended ones): min 1, first quartile 2, median 3.5, third quartile 6, max 43. Median over worlds of the per-world median is 3.25, and of the per-world mean 5.3. Of the realms, 1,235 (54.3%) hold 3 to 8 rulers, 646 (28.4%) hold 1 or 2 and 393 (17.3%) hold more than 8. The design's "typically three to eight" is met by the median and the middle half only barely at its lower end: a quarter of all realms have two rulers or fewer, which is a short list for a realm that lasted, so it is worth the critic's look whether these are young or ended realms.

### (b) Event kinds 4, 12 and 19

- Kind 4 `quiet_era`: defined in `worldgen/src/history/event_catalogue.cpp` line 98 only, no emitting code anywhere in `worldgen/src/history/`; the engine's kind 38 `quiet_stretch` took its place. Retired in effect, still in the catalogue.
- Kind 12 `plague`: defined in `event_catalogue.cpp` line 117 only, no emitting code; kind 37 `plague_outbreak` (peoples subsystem) took its place. Retired in effect, still in the catalogue.
- Kind 19 `ruin_faded`: defined in the catalogue, no emitting code since 0.27.0; spec P5-06 25.1 says so explicitly (every ruin stays), and readers keep it valid for hand-made fixtures.

None of the three occurred in any of the 350 worlds.

## Misses

1. Evil gods intervene in 89.0% of default worlds against the bar of 90%, and are missing from 3 of 50 meddling worlds against the bar of every world.
2. Per-race participation under 90% in D: goblins in depths 60.5%; dwarves in monsters 77.5% and pantheon 86.5%; faeries in monsters 87.5% and artifacts 85.5%; humans in monsters 86.5%, pantheon 87.0% and artifacts 76.0%; orcs in monsters 74.0%, pantheon 73.5% and artifacts 59.5%. Orcs are the weakest, and their participation in the pantheon drops to 36% at `distant`. The reading of which subsystems "concern" a race is mine; the lead may rule some of these as not required (orcs and artifacts, goblins and depths).
3. Rulers: 28% of realms record only one or two rulers against "typically three to eight" (the median is 3.5, so the typical case is met).

Everything else passes: timing, the P3 hard bounds, every monster kind in D and L, every race founds a civilization and takes part in a P5 event in every world, dwarves in mines (99%), no bloc above 571 per mille, no monster above 5.6% of settlements, events per simulated year at most 1.64.

## Not measured

Purity across thread counts and `--until` resume, table size, per-stage timing, `report --history` timing, and the 512 and 2048 sizes. The world critic's review of the history report is a separate item of the exit check.
