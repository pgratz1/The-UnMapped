# P6-03 road network: calibration (generator 0.45.0)

Spec: `docs/specs/p6-03-road-network.md` section 22. Release build, `linux-gcc-release`, whole worlds at 1024 (default settings) with a scratch data root.

## Value changed

`game/data/derive/routes.toml`: `grade_max_permille` 280 to 360. Nothing else moved. Reason: at 280 the tier 1 share (roads that walk only ground within the grade limit) was 78.1% on seeds 0 to 49 against RN2's 85%. Sweeps on seeds 0 to 49: 280 gives 78.1%, 340 gives 85.0%, 400 gives 91.6%. 360 was chosen for margin; it gives 86.2% (A) and 88.1% (B). Only the `road` table moves, so history bytes cannot change.

## Sweeps

| Name | Seeds | Size | grade_max_permille | Use |
| --- | --- | --- | --- | --- |
| base, s1, s2 | 0 to 49 | 1024 | 280, 340, 400 | choice of the value |
| A | 0 to 99 | 1024 | 360 | targets |
| B | 100 to 199 | 1024 | 360 | targets |
| C | 0 to 4 | 2048 | 360 | RN8, RN9 at 2048 |

## Targets (A / B)

| | A | B |
| --- | --- | --- |
| RN1 every 142/147 traced | missed: 4 tier-0 rows (seed 57) | missed: 1 tier-0 row (seed 103) |
| RN2 tier 1 >= 85%, tier 3 <= 2% | 86.2%, 0.88% met | 88.1%, 0.54% met |
| RN3 no road/trail on lake or ocean | met (`road_table_problem` runs in `RoadIndex::load`, and the report loads it, so all 200 reports passed) | met |
| RN4 world p50 median 1080 to 1500, pooled p90 <= 2500 | 1205, 2342 met | 1231, 2290 met |
| RN5 shared median 50 to 400 | 327 met | 324 met |
| RN6 beach median <= 50 | 0 met | 1 met |
| RN7 trails/settlement p50 median 1 to 3; unjoined median <= 15% | 3; 21 per mille met | 3; 24 per mille met |
| RN8 road table <= 2% of file | 2 per mille met (points_bytes median 6969) | 2 per mille met (6931) |
| RN9 time | see below | |
| RN10 bridge in >= 80% of worlds with a road | 100 of 100 met | 100 of 100 met |

2048 seeds 0 to 4: tier 1 89.9%, tier 3 2.75% (above 2%, five worlds only), RN8 1 per mille, RN4 p50 median 1150, p90 pooled 2010, RN10 5 of 5, 2 tier-0 rows (below).

RN9: `generate --seed 0 --map-size 1024`, three runs: 27.57, 27.64, 27.59 s user (0.16 to 0.18 s sys; wall 14.2 to 14.5 s) against 0.44.0's 26.35 s + 3 s = 29.35 s: met (+1.3 s). The 2048 time was not measured (no 0.44.0 figure to hand).

## RN1: tier-0 rows (defect list for the generator engineer, not tuned)

| Seed / size | Road id | Kind | Built (year, event) | Endpoints (settlement ids) |
| --- | --- | --- | --- | --- |
| 57 / 1024 | 7 | 1 | 4166, e710 | 59 Zeenk (865,411, region 17) to 82 Git (781,593, region 23) |
| 57 / 1024 | 12 | 1 | 5213, e1285 | 75 Skrikeegg (791,390, r17) to 82 |
| 57 / 1024 | 20 | 1 | 5817, e2160 | 78 Droz-Gazz Hole (809,361, r17) to 82 |
| 57 / 1024 | 23 | 1 | 5859, e2208 | 82 to 118 Glosel (806,636, r38) |
| 103 / 1024 | 15 | 1 | 4409, e941 | 2 Caemavie (797,783, r45) to 108 Twiathlie (818,625, r33) |
| 3 / 2048 | 54 | 1 | 5509, e4203 | 308 to 322 |
| 3 / 2048 | 63 | 1 | 5837, e6115 | 308 to 325 |

Seed 57: all four rows share settlement 82 (Git). In the regions composite it lies on the shore of a long lake with arms on two sides, which looks like a pocket with no land route; tier 3 (the fallback for a pocket) should then have applied, but the row is tier 0. This is inferred from the picture; no `--verbose` output names a trace failure (the stage prints nothing on generate). Not confirmed to root cause. Seed 103 and the seed 3 2048 rows not examined. L-N4 does not apply (it covers long detours, not untraced rows).
Reproduce: `worldgen-cli generate --seed 57 --map-size 1024 --out w.db` then `report --db w.db` shows `roads_by_trace = 4/16/3/1`; query `select * from road where trace = 0`.

## Longest detours (pooled A and B, end-to-end path over octile distance, permille)

| Ratio | Seed | Road id | Tier |
| --- | --- | --- | --- |
| 17701 | 148 | 7 | 2 |
| 10803 | 98 | 13 | 2 |
| 9256 | 148 | 1 | 2 |
| 9161 | 106 | 5 | 2 |
| 8544 | 123 | 1 | 1 |
| 8139 | 103 | 25 | 1 |
| 7402 | 61 | 1 | 1 |
| 7396 | 76 | 10 | 1 |
| 7277 | 144 | 8 | 2 |
| 6826 | 48 | 11 | 2 |

Most are short straight lines (33 to 66 cells octile) whose recorded path crosses a closed border, accepted as history's route under L-N4; not tuned. Tier 2 rows (follow the recorded regions only) dominate. The ratios come from my decode of the stored points, not the report.
