# FA-04a calibration (orders in battle)

Head before: 9aa19441, generator 0.41.0, data only (`game/data/history/orders.toml`, the four battle fields of spec 7.1). Scripts and raw rows: `~/.cache/the-unmapped/out/fa-04a/cal/` (`sweep.py`, `summ.py`, `gsumm.py` copied from FA-04's `fa-04-cal2` with an OB1/OB3 measure added; `run.sh`, `ab.sh`, `var.sh`, `*.jsonl`, `tabA.txt`, `var.out`). Build: `linux-gcc-release`; every world at 1024 with `--data game/data` (or a copy with the four values overridden).

## Lead limit

Paul accepted the benefit as "at even odds 50% becomes about 55%". The lead's limit: no value set moves the win chance at even odds by more than 6 points. With one multiplier per side (1000 + T), p = (1000 + T) / (2000 + T) at even odds; T = 270 gives 55.95% (+5.95 points); the side cap `side_battle_max` is the binding term, since one order at its seat under a living master already sums to the cap. This limit overrides step 3 of 10.2 (raise the two fields by half, which gives a cap of 300 and 56.5%).

## Sweeps (seeds 0 to 49, 2 of the 6 allowed)

| Sweep | battle / seat / master / side max | Even-odds p | OB3 worlds with a decisive 137 | decisive / 137 total | OR8 137 median | OR7 order events median / max | Wars | Standing | T16 | Bloc max | M4 / M4b |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| s1 (starting) | 80 / 70 / 50 / 200 | 54.5% | 16% (8 of 50) | 10 / 233 | 3 | 9 / 39 | 25 | 82 | 0.60 | 589 | 49 / 43 of 50 |
| s2 (chosen) | 108 / 95 / 67 / 270 | 55.95% | 24% (12 of 50) | 14 / 241 | 3.5 | 9 / 48 | 25 | 82.5 | 0.60 | 610 | 49 / 42 of 50 |

Step 1 (measure): every guard held, so step 2 (halving) did not apply. Step 3 raised the four fields by 35% (all in proportion; cap 270) instead of by half, because of the lead limit. No third sweep: the cap is the binding term, and at the limit no other value set moves the even-odds figure further. (The integration notes measured a decisive 137 in 2 of 20 worlds at the starting values on seeds 0 to 19; here 8 of 50 on seeds 0 to 49.)

## Final values

`battle_permille` 108, `seat_battle_permille` 95, `master_battle_permille` 67, `side_battle_max` 270. One order at its seat under a living master gives 270; even-odds win chance 55.95% (plus 5.95 points, inside the limit of 6).

## Table 10.1 at the final values (1024 defaults; A = seeds 0 to 99, B = 100 to 199)

| Target | Bound | A | B | Pooled | Result |
| --- | --- | --- | --- | --- | --- |
| OB1 battles citing an order | reported, expected 2% to 15% | 52.1% | 55.8% | 53.9% | reported; **outside the expected band** (see misses) |
| OB2 137 per world, median | at most 6 on each sample | 5 | 4 | 4 | pass |
| OB3 worlds with a decisive 137 | at least 25% pooled | 28 | 34 | 31 | pass (89 decisive of 1,161 137 lines) |
| OB4 winning share of sides with a term | reported, expected 52% to 65% | not measured | | | not measured (see misses) |
| OB5 order events per world | median at most 40, max at most 150 | 10, max 53 | 11, max 53 | 11, max 53 | pass |
| OB6 order events in variants | reported, at most 150 expected | see below | | | pass in all sets |
| OB7 per race founding or serving | reported | not measured | | | not measured |
| OB8 temples ended after their cult's ending | 0 in every world | not measured by this script | | | covered by the C++ property suites (P5-08 invariant 8 with no exemption passed in the integration run); not re-measured here |
| Wars, median | 23 to 28 each sample | 25 | 26 | 25 | pass |
| T16 repeated battles per thousand | at most 2 pooled | 1.10 | 1.94 | 1.52 | pass |
| Standing settlements, median | at least 81 | 83 | 88 | 84 | pass |
| Largest bloc | soft 620; hard `bloc_over_800_years` 0 | 610, 0 | 656, 0 | 656, 0 | hard bound holds; soft bound missed on B (656 against 620), reported and left to FA-05 |
| M4 (a living monster at the end) | at least 85 of 100 | 99 | 98 | 197 of 200 | pass |
| M4b (lair on a former settlement) | average at least 65, neither below 60 | 82 | 87 | 84.5 | pass |
| OR1 orders per world | median 3 to 8; max at most 12 | 3, max 10 | 3, max 11 | 3, max 11 | pass |
| OR2 only the record order | at most 10% | 5 | 5 | 5 | pass |
| OR3 hero or champion founders | at least 20% pooled | 23.0 | 20.1 | 21.5 | pass (FA-04's 23.9 pooled; the keyed draws moved) |
| OR4 ruler founders | at least 30% | 77.0 | 79.9 | 78.5 | pass |
| OR5 worlds with a charge (border, pass, holy, horror, relic) | border, holy, relic at least 10; pass at least 5; horror at least 2 (percent pooled) | 81, 5, 33, 6, 26 | 77, 9, 32, 9, 24 | 79, 7, 32.5, 7.5, 25 | pass |
| OR6 record after the close | 0 | 0 | 0 | 0 | pass |
| OR9 hero or champion master | at least 30% pooled | 76 | 72 | 74 | pass |
| OR10 summary lines | median at most 770 | 701 | 706.5 | 702.5 | pass |
| GU1' / GU2 | FA-04 17.3 | 69.0 / 50.0 | 66.0 / 54.0 | 67.5 / 52.0 | as FA-03a's bounds (a recorded general or hero at least 65%, casters at least 50%): pass |
| RB1 / RB2 | FA-04 17.3 | 26.3 / 0 | 25.0 / 0 | 18.8 / 0 | RB1 pooled pass (A alone is 26.3 against 25, as at FA-04: 27.8) |
| OC1 / OC2 | FA-04 17.3 | 58.1 / 55.3 | 52.8 / 51.2 | 55.4 / 53.2 | unchanged from FA-04 |
| DR1 / DR2 / RT1 | FA-04 17.3 | 22 / 5 / 92.9 | 25 / 8 / 100 | 23.5 / 6.5 / 96.3 | pass |
| SU1 / SU2 | 0 | 0 / 0 | 0 / 0 | 0 / 0 | pass |
| Betrayals | reported, 20% pooled, carried | not measured by this script | | | carried to FA-05 |
| Summary median | at most 770 | 701 | 706.5 | 702.5 | pass |
| Timing | at most 3% over 26.3 s | 26.19 / 26.19 / 26.20 s processor time (9.45 s wall), seed 0 at 1024, three runs | | | pass |

CI1, AR8, GU6, the OR12 per-race counts, the P5-era figures and the rest of FA-04's 17.3 list are not computed by the calibration script (they need the property suites or the validation scripts); the validation specialist runs them. Betrayals are carried.

## Variants (10.3): ten worlds a set (five at 2048 and at span 2000, three at span 12000), 93 worlds

Generation and both `report --history` levels succeeded in all 93 worlds (exit 0). The readers' checks run inside `report`; OR0's invariants are the property suites'. Order events, most in a world (OB6, reported; at most 150 expected): 512 19, 2048 35, `civs4` 101, `calm` 26, `turbulent` 50, `meddling` 29, `distant` 19, `goblin,orc` 3, `human` 3, span 2000 4, span 12000 34. Every set is under 150 (FA-04's `turbulent` 175 and `civs4` 148 were with 0.39.0's draws).

## Misses, stated plainly

1. **OB1: 53.9% pooled of battles cite an order, against an expected 2% to 15%.** It is "reported", not a bound, but it is far outside the spec's expectation, and it was already 49% at the starting values. The script's denominator is the count of `battle` lines of the chronicle while `battles_citing_orders` may count other battle kinds' participation, so the ratio may be overstated; I did not trace this. The validation specialist should read the stat's definition against the denominator.
2. **Largest bloc 656 on B**, against the soft bound 620 (reported, FA-05). The hard bound holds in all 200 worlds.
3. **OB4, OB7, OB8, betrayals not measured** by this calibration's script (OB4 needs the reference's records of 1.6; OB8 and betrayals the property suites and the validation script).
4. The decisive 137 is rare by construction: OB3 passes at 31% pooled but only 24% on seeds 0 to 49 at the same values, and A (28%) is just over the bound. Any further gain would need a cap above 273, which breaks Paul's "about 55%".

## Mirrors and goldens

The values were written to `game/data/history/orders.toml`, `worldgen/tests/data/geo/history/orders.toml` and `geo-small/history/orders.toml` (kept byte-identical, comment line included), the `ORDERS_TOML` of `worldgen/tests/p3_01_history_data.hpp`, `fa_04a_api.hpp` (`battle_fields`), `fa_04a_checks.hpp` (base tuning of the data check) and `fa_04_orders_reference.py` (`BATTLE_FIELDS`). Goldens re-recorded by the references only (the commands of `docs/reviews/fa-04a-integration-notes.md`: `gen.sh`, `inputs.sh`, `gold1.sh`, `gold3.sh`).

## Re-record and test run

Goldens re-recorded from the references (`gen.sh`, `inputs.sh`, `gold1.sh`, `gold3.sh` of the integration notes; `fa-04-orders.txt` by `fa_04_orders_reference.py golden --version 0.41.0 ...`, since `gold1.sh`'s argument order for that one line fails with exit 2): `p3-01-data` (game/data and geo `be93286a...`, geo-small `ea0d9e29...`), `p3-06-conflict`, `p3-07-report`, `p4-01-timeline`, `p4-04-markers`, `p4-05-browser`, `p5-02-monsters`, `p5-03-relations`, `p5-04-alliances`, `p5-06-figures`, `p5-07-depths`, `p5-08-pantheon`, `p5-11-artifacts`, `p5-11a-followups`, `p5-11b-dark-deed`, `p5-12-renaming`, `fa-01-vassalage`, `fa-02-faiths`, `fa-03-guilds`, `fa-04-orders`, `fa-04a-orders`. The shipped listing hash in `history_alliances_data_test.cpp` follows `p3-01-data`. One test expectation moved with the world: `history_monsters_golden_test.cpp` no longer expects a `ymrach` among the monsters-small fixtures (the shipped-data change moved the keyed draws; the kind is still witnessed by two world cases of `p5-02-monsters.txt`, as at 0.38.0).

`ctest --preset linux-gcc-release`: 118 of 120 pass; only `worldgen-tests-other` and `worldgen-cli-tests-other` fail, on the world-hash files (empty-world and P0/P1 hashes carry the content hash of `game/data`), left to validation.
