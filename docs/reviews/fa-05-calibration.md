# FA-05 calibration (stage close)

Head before: 12f6fd39, generator 0.42.0, data only (spec `docs/specs/fa-05-stage-close.md` 17.2). Scripts, rows and logs: `~/.cache/the-unmapped/out/fa-05/cal/` (`sweep.py`, `tab.py`, `summ.py`, `gsumm.py` from FA-04a's, `t.sh`; `s1.jsonl`, `fA.jsonl`, `fB.jsonl`, `tabAB.txt`, `census/`). Build `linux-gcc-release`, every world at 1024 with `--data game/data`. Betrayals as spec 3.3: `alliance` rows with `until_event != 0` closed by an event of kind 67, over all closed alliance rows.

## Sweeps (1 of the 6 allowed)

| Sweep | `allied_strain_permille` | Seeds | B1 betrayals |
| --- | --- | --- | --- |
| s1 (shipped) | 160 | 0 to 49 | **19.6%** (38 of 194) |

B1 is not above 20% on seeds 0 to 49, so step 3 of 17.2 does not apply: no value was moved. A and B were measured once at the shipped value; B1 pooled is 19.3% (189 of 980), inside the 20% bound, so the fallback of 3.2 is not needed. Since no tuning value changed, no mirror was touched and no golden was re-recorded; no test was run.

## Final values

Unchanged: `history.conflict.allied_strain_permille` 160.

## Table 17.1 (1024 defaults; A = seeds 0 to 99, B = 100 to 199)

| Target | Bound | A | B | Pooled | Result |
| --- | --- | --- | --- | --- | --- |
| Wars, median | 23 to 28 each | 25 | 26 | 26 | pass |
| T16 repeated battles per thousand | at most 2 pooled | 1.35 | 1.44 | 1.39 | pass |
| Standing settlements, median | at least 81 | 81.5 | 89 | 86 | pass |
| M4 living monster at the end | at least 85 of 100 each | 95 | 97 | 192 | pass |
| M4b lair on a former settlement | average at least 65, neither below 60 | 80 | 81 | 80.5 | pass |
| Summary length, median | at most 800 each | 703.5 | 704 | 704 | pass |
| Processor time, `generate` seed 0 1024 | at most 27.1 s | 26.30 / 26.32 / 26.30 s (user+sys) | | | pass |
| B1 betrayals | at most 20% pooled | 20.0% (95/474) | 18.6% (94/506) | 19.3% | pass |
| Largest bloc | soft 700; `bloc_over_800_years` 0 | 605 | 588 | 605; 0 | pass |
| OB2 137 per world, median | at most 6 each | 4 | 5 | 5 | pass |
| OB3 worlds with a decisive 137 | at least 25% pooled | 34 | 39 | 36.5% | pass |
| OB5 order events | median at most 40; max at most 150 | 12, max 75 | 12.5, max 51 | 12, max 75 | pass |
| OR1 orders median / max | 3 to 8; at most 12 | 4.5 / 12 | 4 / 11 | 4 / 12 | pass |
| OR2 only the record order | at most 10% | 1 | 0 | 0.5 | pass |
| OR3 hero or champion founders | at least 20% pooled | 20.1 | 18.2 | **19.1** | **miss** (see below) |
| OR4 ruler founders | at least 30% | 79.9 | 81.8 | 80.9 | pass |
| OR5 worlds with border, pass, holy, horror, relic | as FA-04a | 91, 5, 55, 19, 38 | 91, 9, 44, 16, 31 | 91, 7, 49.5, 17.5, 34.5 (percent) | pass |
| OR6 record after the close | 0 | 0 | 0 | 0 | pass |
| OR9 hero or champion master | at least 30% | 86 | 81 | 83.5 | pass |
| GU1' / GU2 | 65 / 50 | 71.0 / 50.0 | 66.0 / 54.5 | 68.5 / 52.2 | pass |
| RB1 / RB2 | 25 pooled / 0 | 33.3 / 0 | 26.7 / 0 | 19.1 / 0 | pass pooled |
| OC1 / OC2 | unchanged | 59.5 / 55.2 | 54.4 / 51.8 | 56.9 / 53.5 | unchanged from FA-04a |
| DR1 / DR2 / RT1 | FA-04a | 15 / 3 / 100 | 18 / 5 / 84.6 | 16.5 / 4 / 91.3 | pass |
| SU1 / SU2 | 0 | 0 / 0 | 0 / 0 | 0 / 0 | pass |
| Guild events median / max | FA-03a | 92.5 / 181 | 96 / 199 | 94.5 / 199 | max under 400 |

The remaining rows of 17.1 (CI1, AR8, GU6, GU7 bounds, OC, RT, DP and GW rows, VS rows) are not computed by this script (they need the property suites and validation's scripts).

## Reported only

- Worlds in which a realm of the race founded an order (and, by the faction's host at the end, served one): humans 31 / 45 (76 of 200), orcs 30 / 32 (62 of 200). The two counts are equal because the script reads `faction.civ`; a later host is not separated.
- Battles naming an order (`ordered=1` participants over all battle kinds): 21.7% (22.1 / 21.2). The script's `OB1 cites%` of 53.6 divides by `battle` lines only and overstates (as FA-04a noted).
- Hunt orders among the orders named by battles: 4.8% of battles that name an order name a hunt order (3.4 / 6.3).
- `order_fought` lines per world: mean 6.37, median 5 (6.19 / 4; 6.54 / 5).
- Timing: seed 0 at 1024, three runs, user+sys 26.30, 26.32, 26.30 s.

## Rarity census (`tools/census/rarity_census.py`, 200 worlds, 0.42.0 only; no 0.41.0 comparison run)

Item bands: 38 met, 4 accepted by name (`freed_by_fall`, `last_refuge_held` 3 worlds, `race_no_living_realm`, `realm_ended_by_deep` 1 world; the first and third are 0), 57 reported, **0 band misses**. Targets of 8.4: fewest items in a world **4 against at least 5 (miss)**; worlds with fewer than 8 items 4.0% (at most 5, met); median items 23.5 (at least 20, met); mean Jaccard 0.263 (at most 0.30, met); ruler corrupted through a faith 6 worlds (at least 4, met); kind 40 in 25 worlds (met). Items at 0 worlds: `freed_by_fall` and `race_no_living_realm` only, both accepted. Order worlds by race: dwarf 82, elf 161, faerie 44, goblin 165, human 76, orc 62 (of 200); worlds with a dwarven order of charge 1 or 2: 21.

## Misses, stated plainly

1. **OR3, hero or champion founders 19.1% pooled** against FA-04a's at least 20% (A 20.1, B 18.2; 21.5 at 0.41.0). No order field may be moved by this calibration; reported.
2. **Census target "fewest items in a world" 4 against 5.** Nothing is tuned for the census (8.4).
3. B1 on A alone is exactly 20.0% (95 of 474); it is the pooled share that is judged (19.3%).
4. Largest bloc passes the restated soft bound 700 (605); the older 620 is met too.
5. OB1 as computed by the script (53.6%) is not the share of battles naming an order (21.7%); validation should read the stat against its definition.

## Mirrors and goldens

None changed. `git status` shows only this file added.
