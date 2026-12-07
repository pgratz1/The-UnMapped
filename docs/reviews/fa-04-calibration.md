# FA-04 calibration (generator 0.39.0, data only)

Scope: `game/data/history/orders.toml` only (spec `docs/specs/fa-04-knightly-orders.md` 17.4). Head before: 4790c0ab. Sweeps: seeds 0-49 three times (s1 interim values, s2, s3), then A = seeds 0-99 and B = 100-199 once at the final values, plus A with `enabled = 0` (baseline of the held targets). Scripts and raw rows: `~/.cache/the-unmapped/out/fa-04-cal/` (`sweep.py`, `summ.py`, `tables.txt`, `*.jsonl`).

## Final values (changed from interim)

| Field | Interim | Final |
| --- | --- | --- |
| `great_war_battles` | 4 | 3 |
| `great_war_years` | 25 | 40 |
| `found_permille` | border 120, pass 60, holy 60, horror 600, relic 250 | border 450, pass 1000, holy 400, horror 1000, relic 600 |
| `fate` | watch 400, exile 400, end 200 | watch 600, exile 300, end 100 |
| `chapter_permille` | 10 | 5 |
| `founders.border` | ruler | hero, champion, ruler |
| `founders.relic` | ruler, champion | hero, champion, ruler |

`master_permille` stays 100 (OR9 59.5% against 30%). `open_permille`, `close_permille`, caps and spacing unchanged.

## Targets (A / B / pooled)

| Target | Bound | A | B | Pooled | Result |
| --- | --- | --- | --- | --- | --- |
| OR1 orders per world, median | 3 to 8 | 4 | 3.5 | 4 | pass; max 9 |
| OR2 only the record order | at most 10% | 8% | 8% | 8% | pass |
| OR3 hero or champion founders | at least 25% | 5.9% | 6.0% | 5.9% | MISS |
| OR4 ruler founders | at least 30% | 94.1 | 94.0 | 94.1 | pass |
| OR5 worlds with border / pass / holy / horror / relic | 10 / 10 / 10 / 2 / 10 | 94 / 5 / 39 / 5 / 21 | 91 / 10 / 37 / 5 / 24 | 92.5 / 7.5 / 38 / 5 / 22.5 | pass but pass (B exactly 10%, A 5%) |
| OR6 record after close | 0 | 0 | 0 | 0 | pass (founds after close) |
| OR7 order events median, max | 40, 150 | 20.5, 68 | 20, 113 | 20, 113 | pass |
| OR8 kind 137 median | at most 15 | 12.5 | 11.5 | 12 | pass |
| OR9 hero or champion master | at least 30% | 58 | 61 | 59.5 | pass |
| OR10 summary median | at most 770 | 708.5 | 704.5 | 708 | pass |
| OR11 seed 0 processor time | +10% and +3 s | 25.9 s (3 runs: 25.89, 25.85, 25.82), 9.4 s wall | | | pass against the 25.6 s recorded at 0.28.0 and 26 s noted at P5-11 (0.38.0 time not re-measured here; validation owns the exact baseline) |

Census bands (17.2, % of worlds; A / B / pooled):

| Item | Band | A | B | Pooled | Result |
| --- | --- | --- | --- | --- | --- |
| order_outlived_realm | 5 to 40 | 22 | 21 | 21.5 | pass |
| order_in_exile_at_end | 2 to 30 | 15 | 12 | 13.5 | pass |
| order_keeps_watch_at_end | 2 to 30 | 7 | 9 | 8 | pass |
| order_guards_horror | 2 to 30 | 5 | 5 | 5 | pass |
| order_god_across_realms | 5 to 40 | 26 | 25 | 25.5 | pass |
| order_seat_taken (any 138) | 5 to 40 | 74 | 76 | 75 | MISS |
| order_disbanded | 2 to 40 | 12 | 5 | 8.5 | pass |
| order_relic | 2 to 30 | 14 | 13 | 13.5 | pass |

Held targets (17.3), orders on; the right column is A with `enabled = 0` (same seeds, same data otherwise):

| Target | Bound | A | B | Pooled | A, orders off |
| --- | --- | --- | --- | --- | --- |
| Wars, median | 22 to 28 | 25 | 23 | 24.5 | 25 |
| T16 per thousand | at most 2 pooled | 1.45 | 1.69 | 1.57 | 1.40 |
| Standing settlements, median | at least 81 | 80.5 | 85 | 82 | 84 |
| Largest bloc, max (soft 620) / over 800 years | hard 0 | 622 / 0 | 672 / 0 | 672 / 0 | 640 / 0 |
| M4 living monster at end (of 100) | at least 85 | 96 | 95 | | 98 |
| M4b lair on a former settlement | average at least 65, neither below 60 | 79 | 75 | 77 | 85 |
| GU2 casters | at least 50% | 52 | 56 | 54 | 51 |
| RB1 (script's crowded-bin measure) | at most 25% | 27.8 | 33.3 | 20.6 | 35.3 |
| OC1, OC2 | at least 50% | 57.1, 55.3 | 55.8, 50.8 | 56.5, 53.1 | 57.5, 54.3 |
| DR1 / DR2 | 5 to 35 / 2 to 15 | 29 / 8 | 18 / 5 | 23.5 / 6.5 | 16 / |
| RT1 | at least 40% | 95.2 | 85.7 | 91.4 | 92.3 |
| SU1, SU2 | 0 | 0, 0 | 0, 0 | 0, 0 | |
| Summary median | at most 770 | 708.5 | 704.5 | 708 | 701 |
| Most figures in a world | at most 320 | 234 | 300 | 300 | 252 |

Notes on measures: GU1' is not reproduced by this script (its `GU1 gen%` reads 55 with orders on and 56.5 off, so unchanged by orders). RB1 is the FA-03a script's crowded-bin figure, which reads 35.3 with orders off, so it is the script's definition, not a regression; the pooled 20.6 is the only value near the bound. Standing settlements in A fell from 84 to 80.5 with orders on (B 85, pooled 82): an order changes no rule, so this is the shifted keyed draws (ruler recorded by the founding deed, ids from shared sequences); pooled it holds, A alone is half a settlement under 81.

## Misses

1. **OR3 (5.9% against 25%) needs a rule change, not data.** `hero_of(c)` is one living, uncorrupted hero per realm, and a hero is available at only about 6% of the founding occasions, whatever the permille and the founder order (hero first for border, pass, holy via champion, horror and relic gave 5.3 to 6.0% on all three sweeps; only 30 hero and 12 champion orders in 200 worlds). Putting `hero` ahead of `ruler` is already in the data. Dropping `ruler` from a charge's list would make that charge found only when a hero exists, but then the charge is lost (relic would fall under OR5's 10%; border would fall under OR1). Suggested rule: add the hero's own deeds as occasions (`monster_slain_by_hero`, kind 89 in spec 4.1's table as a sixth entry kind, charge horror or relic, founder the hero), so that a hero is by construction present; or let an entry with no hero candidate wait for the realm's next hero for a bounded number of years instead of falling to the ruler.
2. **OR5 pass (7.5% pooled; A 5%, B 10%) is out of reach by data.** Pass battles inside the founding window (Y_open to Y_close, years 0.2E to 0.8E; kind 23, or 71 and 85 with a pass value) are 0.21 per world in A, 0.35 in B, 0.28 pooled (median 0). Pass permille is already 1000. Reaching 10% needs more pass battles (a conflict rule) or a wider occasion (a pass held for years, not only a battle won).
3. **order_seat_taken (75% pooled against 5 to 40%) needs a rule change.** Every 138 counts, and seat loss has no probability: 6.2 fires whenever the seat's town is not standing (how 0: 121 worlds in 200) or its owner is not the served realm (how 1: 113 worlds; how 2: 6). Fewer orders would lower it only by cutting OR1 under 3. Reading "taken" as how 1 or 2 only gives 59.5%, still above 40%. Suggested: count only how 1 and 2 in the census and set the band to 30 to 65%, or give seat loss a draw (spec 6.2 says no draw), or keep seats out of the frontier (5.1 choose the capital region first).

No step was undone: every held target of 17.3 held on the pooled sample after each step, but note the sweeps of seeds 0-49 gave T16 3.99 per thousand even at the interim values (baseline noise of 50 worlds: 1.40 on A with orders off).

## Fixture copies

`worldgen/tests/data/geo/history/orders.toml` and `geo-small/history/orders.toml` are byte-identical to the old shipped file (4790c0ab) and so now differ from the shipped file; they mirror it by intent. The files `worldgen/tests/data/orders/orders-small.toml`, `orders-forced.toml` and `zero.toml` set their own values per spec 11.3 and need no change except what the test writer finds. Not touched. Goldens (p0, p3 worlds, `fa-04-*`) are stale until re-recorded.
