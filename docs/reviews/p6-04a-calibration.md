# P6-04a calibration (spec 18.3), 2026-12-14

Data only: `game/data/derive/prizes.toml`. Six sweeps on seeds 0 to 39 (1024, defaults, `linux-gcc-release`, the tuning
passed as a copied `--data` root; scripts in `~/.cache/the-unmapped/out/p6-04a/calib/`: `sweep.sh`, `summ.py`, `lair.py`).
Final values measured on A (seeds 0 to 99) and B (100 to 199).

## Values

| Field | Interim | Final | | Field | Interim | Final |
| --- | --- | --- | --- | --- | --- | --- |
| lure_cells | 48 | 96 | | leavings | 600 | 800 |
| lesser_max | 2 | 3 | | spoils | 700 | 1000 |
| cache_sacked | 300 | 500 | | ore | 500 | 0 |
| cache_overrun | 700 | 800 | | ore_lost | 900 | 0 |
| cache_plague | 800 | 800 | | mine_smith | 300 | 1000 |
| cache_famine | 400 | 550 | | offerings | 700 | 200 |
| cache_left | 150 | 350 | | sanctum_relic | 400 | 1000 |
| cache_fled | 600 | 650 | | grave_goods | 700 | 100 |
| order_arms | 600 | 900 | | regalia | 300 | 1000 |
| tower_staff | 500 | 1000 | | caster_staff | 600 | 1000 |
| temple_relic | 500 | 1000 | | barrow_arms | 600 | 800 |
| smithwork | 300 | 1000 | | | | |

Why: a dungeon's goal is its first lesser prize, and the caches of sources 1, 6, 8, 10 and 12 come before the items, so
a cache that yields is the goal. Content (PZ4) rises only where a dungeon was empty (fortresses of kind 15, mines,
lairs); in a tomb, sanctum or lair on a ruin the content is already there, so caches there only add to the cache share
(`grave_goods`, `offerings` cut). Mines are given items instead of ore (`ore`, `ore_lost` 0, `mine_smith` 1000), which moves
mine goals from cache to item.

## Sweeps (seeds 0 to 39)

| Sweep | Change | content median | cache % of goals | cache % of lesser | item worlds |
| --- | --- | --- | --- | --- | --- |
| base (0.48.0 interim) | | 545 | 49.0 | 83.9 | 69% (A) |
| 1 | caches cut, items up, lure 96 | 483.5 | 35.6 | 65.3 | 82.5% |
| 2 | caches 0.7x, items 1000, lesser_max 3 | 521 | 41.3 | 67.4 | 87.5% |
| 3 | mine items 1000, fortress caches up | 573 | 49.1 | 72.6 | 92.5% |
| 4 | graves/offerings cut, ore up | 609 | 53.2 | 75.5 | 92.5% |
| **5 (final)** | ore 0, ore_lost 0 | 604.5 | 49.2 | 73.8 | 92.5% |
| 6 | sacked/overrun/leavings cut, lesser_max 4 | 546 | 41.8 | 68.5 | 90% |

In this family of values content and the cache share trade against each other: every sweep that brought the cache share
under 45% left content under 600 (sweeps 1, 2 and 6), and every sweep with content above 600 left the cache share near
50% (4 and 5). Sweep 5 was chosen: PZ4 is a median target in both sets, PZ5 and the cache part of PZ7 are reported misses.

## Targets at the final values (spec 18.1)

| # | Target | A (0 to 99) | B (100 to 199) | |
| --- | --- | --- | --- | --- |
| PZ1 | artifact prize in at least 50% of worlds | 71.0% (ceiling 57.0%) | 66.0% (ceiling 54.0%) | met; was 45% on seeds 0 to 19 and 71% on A at the interim values (the figure counts laid and denned relics too) |
| PZ3 | inhabited relics | dens 79, tenants 6/7: 37/53 | 69, 30/47 | met (every den inhabited by T1 to T3; `check-world` agrees) |
| PZ4 | content median 600 to 900 | 614 | 600 | met (B at the bound) |
| PZ5 | no goal kind above 45% | cache 50.0% (item 10.2, book 20.5, hoard 9.0, artifact 7.1, seal 3.1) | cache 48.7% (item 12.2, book 20.6) | **missed** |
| PZ6 | all-book worlds at most 5% | 0 | 0 | met |
| PZ7 | item in 80% of worlds, cache in 90% | 93% / 100% | 87% / 100% | met |
| PZ7 | neither kind above 70% of lesser prizes | caches 76.1% (items 323, caches 1028) | 72.9% (335, 903) | **missed** |
| PZ7 | no item class above 40% | arms/armour/regalia/relic/staff 99/122/7/91/4, max 37.8% | 113/106/5/110/1, max 33.7% | met |
| PZ7 | no cache kind above 50% | coin 54.4% (coin/jewels/plate/ore/offerings 559/65/398/0/6) | coin 55.0% | **missed** (ore is 0 with the ore chances at 0) |
| PZ8 | depth 3 or more in 50% | 99% | 99% | met |

Baseline on A at the interim values: PZ4 547.5, cache goals 49.3%, caches 83.9% of lesser, items in 71%, coin 47.1%.

## The lair rule (carried off)

Loose qualifying relics (state 4 lost, or at a fallen temple), groups by anchor, seeds 0 to 99 at the interim values:
57 worlds with a loose relic, 98 groups. Distance (cells, octile) from the group to the nearest living monster's lair:

| `lure_cells` | groups, same region | worlds | groups, any region | worlds |
| --- | --- | --- | --- | --- |
| 48 (interim) | 5 | 5 | 9 | 8 |
| 64 | 7 | 7 | 10 | 9 |
| 96 | 10 | 10 | 32 at 128 / 23 at 96 | 18 at 96 |
| 128 to 1000 | 10 | 10 | 71 at 256, 98 at 1000 | 47 at 256, 57 at 1000 |

88 of 98 groups have no living lair in their own region at all, so `lure_cells` alone cannot go past 10 worlds of 100
(10%, reached at 96; it is flat above). It lifts carried relics from 5 to 10 worlds in A (final-values measure: 9 in A,
7 in B, 8% pooled; the difference is that the lairs of A change little but the prize rules do). 96 is set. To reach
about a third of worlds the rule would have to accept a lair in a neighbouring region: with any region and 192 cells,
37 worlds of 100 (65% of worlds with a loose relic); with 256, 47. That is a change of 4.3, not of tuning.

## Checks

- `p6_04a_prizes_reference.py check-world --tuning shipped --cli` on seeds 0 to 9 at the final values: 0 differences.
- `ctest -R 'prizes|sites|marks|golden'` on `linux-gcc-release`: 29 of 30; `worldgen-tests-prizes` fails on one check
  (below). Lint: 0 findings, self-test passes.
- `p3-01-data.txt` re-recorded with `p3_data_reference.py golden`: only its `game/data` line moved
  (0643b14b... to 3962e9d3...). No other golden moved (timeline, browser, markers, report, roads, sites, marks, prizes, identity entries pass).

## Left for the lead (test infrastructure, not changed here)

1. `worldgen/tests/derive/p6_04a_checks.hpp` `fields()` and `p6_04a_prizes_reference.py` `FIELDS` hold the old shipped column; `worldgen-tests-prizes` 
   case "PrizesTuning{} equal to the shipped file" fails until it takes the values above.
2. `worldgen/tests/history/history_alliances_data_test.cpp:342` holds the old `game/data` content hash; it must read
   `3962e9d34e114c31f93bf60902c58f7f2c3fcf7fce82bf299aa1bb6a6d2950e4` (`worldgen-tests-alliances` fails until then).
3. `PrizesTuning` defaults in `worldgen/include/worldgen/derive/sites.hpp` (spec 10: equal to the shipped file) still hold the interim values; no test compares them.
4. `-other` and `cli-other` still fail as before (validation-only: p0 hashes, pinned no-data hashes).
