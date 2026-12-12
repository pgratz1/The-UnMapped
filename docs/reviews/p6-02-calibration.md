# P6-02 calibration (generator 0.44.0, data only)

Sonnet calibration agent, 2026-12-10. Spec `docs/specs/p6-02-roads-passes-sea.md` 17.3. Branch `p6/02-cal`. Default worlds at 1024, `linux-gcc-release`.
Tools (outside the repo): `~/.cache/the-unmapped/out/p6-02/cal/{sweep.sh,one.sh,metrics.py,agg.py}`; tuning copies `data-<label>/`.

## Method

Sweeps on seeds 0 to 49 (A0), then the final values on A (0 to 99) and B (100 to 199). `base` is the same build with `history.roads enabled = 0`: the stand-in for 0.42.0 (no 0.42.0 binary; it is 0.44.0 with no road, harbour or gate writes, so site and event ids differ from 0.42.0). The baseline was run on seeds 0 to 49 only, so DW2 and DW5 are compared on 0 to 49. T16 is approximated from the database (battles of 22 and 23 with equal participants and values), not the validation script.

## Sweep table (seeds 0 to 49 unless noted)

| Sweep | Change | Harbour worlds | Pass worlds | Wars med | Standing med | Betrayals % | Gate g, o (pm) | Notes |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| base | roads off | 0 | 0 | 25 | 82 | 19.6 | - | T16 1.16 |
| s1 | spec starting values | 15 | 14 | 28 | 80 | 18.1 | 240, 305 | T16 2.07 |
| s2 | harbour 40, voyage 60, sail 320, pass_road 25, gate 370 | 21 | 14 | 30 | 81 | 17.9 | 188, 321 | seed 13 aborts the report (defect 1) |
| s3 | harbour 120, harbour_trade 3000, landing 700, borders 4, pass_build 2, cut_build 12 | 22 | 17 | 27 | 80 | 20.8 | 264, 334 | |
| s4 | sail 700, pass_build 1, pass_road 50 | 22 | 17 | 31 | 79 | 14.8 | 205, 348 | no new harbour worlds; undone |
| s5 | s3 with trade_road 20, opening 6, gate 350 | 21 | 14 | 26 | 84 | 20.8 | 333, 270 | A (0 to 99): wars 29 |
| s6 | s5, border_friction 480 (0 to 99) | 33 of 99 | 37 | 29 | 82 | 18.8 | 295, 334 | wars unchanged |
| s7 | s5, border_friction 440 (0 to 99) | 34 | 33 | 28 | 83 | 16.6 | 292, 321 | final |

Seven sweeps plus the baseline, then B once.

## Final values changed

`game/data/history/roads.toml`: `pass_build` 4 to 2 and `cut_build` 8 to 12 (an improved pass beats a cut; cuts were in 92% of worlds, passes in 28%); `road_max_borders` 6 to 4 and `trade_road_permille` 30 to 20, `opening_permille` 10 to 6 (fewer cross-border roads, which lowered wars and kept standing settlements); `pass_road_permille` 10 to 25; `sail_cells` 160 to 320 and `harbour_permille` 8 to 120, `harbour_trade_permille` 2000 to 3000, `voyage_permille` 20 to 60 (more harbours and voyages); `landing_defense` 600 to 700 (fewer successful landings).
`game/data/history/conflict.toml`: `border_friction` 520 to 440 (wars median back to 28 on A; 480 left it at 29).
Not changed: `gate_floor_permille` 200, the dwarves' `road_permille` 1000 and `gate_defense_permille` 350 (370 gave g of 188 and 264 in two samples, noise at 40 to 65 gate battles), `sea_permille`, `rich_permille`.

## Targets, final values (A = 0 to 99 / B = 100 to 199)

| Target | A | B | Result |
| --- | --- | --- | --- |
| RD1 a road in every world | 100 of 100 | 100 of 100 | met |
| RD2 landfall, worlds with more than one peopled landmass at the end | 22 of 23 | 24 of 24 | met (96%) |
| RD3 trades with a route | not measured | not measured | needs a validation script |
| RD4 enriched median; worlds with a promotion citing a route | 9; 90% | 8; 93% | met |
| RD5 road events median; max | 28; 88 | 26; 69 | met |
| RD6 harbour worlds; voyage worlds | 34%; 34% | 31%; 31% | missed both (60%, 40%); see defect 2 |
| RD7 improved pass worlds; cut worlds | 33%; 68% | 32%; 63% | pass missed (40%); cut met |
| RD8 idle share of abandoned | 50 of 975 (5%) if the last reason is idle | 43 of 869 (5%) | met |
| DW1 dwarven realm builds or partners a cross-race road | 96 of 100 | 97 of 100 | met |
| DW2 dwarf share of trades (0 to 49): final 26.3% against 20.4% | +29% of the share | | met (at least +25%); alliances 29.9% against 20.0%, wars 13.5% against 9.3% |
| DW3 dwarven regions median | 2 | 2 | met |
| DW4 gate g (pm); other o; sieges fell | 292 (19 of 65); 321; 8 of 19 | 200 (11 of 55); 316; 2 of 11 | pooled g 250 (30 of 120), o 319: g in the band, gap 69 against 80, missed by 11 |
| DW5 dwarven realms conquered (0 to 49) | 8 against baseline 8 | 19 (no baseline) | met on 0 to 49 |
| Wars median | 28 | 27 | met |
| T16 per thousand | 1.05 | 1.12 | met (approximation) |
| Standing settlements | 83 | 87 | met |
| Largest bloc median; max; years over 800 | 389; 637; 0 | 412; 660; 0 | met |
| Betrayals | 16.6% | 15.1% | met |
| Summary lines median | 728.5 | 726.5 | met (at most 800) |
| Regions per race median (human, elf, goblin, orc, faerie, dwarf) | 3.5, 3, 13, 2, 2, 2 | 3, 3, 14, 3, 2, 2 | baseline (0 to 49): 3.5, 3, 13.5, 3, 3, 1 |
| Processor time median | 26.4 s | 26.3 s | baseline 26.7 s |
| Evil gods active in at least 80% of worlds | not measured | not measured | not touched by this stage's data |

All 200 worlds generated; the earlier seed 13 failure did not recur at the final values.

## Defects for the engineer

1. **Harbour closing event older than the harbour (blocking for some values).** Seed 13 at 1024 with `harbour_permille 40` (s2) and 120 (s3): `worldgen-cli report` fails with `corrupt table 'site': row 93: ended_year 5691 before origin_year`. Row 93: kind 10, origin year 5870 (event 2072), ended 5691 (event 1918, a `sacked`), ending 4. The town is held by the founder but its region has no owner (region control row ends 5691). Opening (7.1) does not require the region to be owned by c, and the closing of 7.5 reads `state.region(R_t).owner != c` and takes `R_t`'s `owner_event`, which predates the harbour (`roads_sea.cpp` about line 166). Fix: open only where the region is owned by c, or take the later of the evidence event and the harbour's origin. Reproduce: `worldgen-cli generate --seed 13 --map-size 1024 --data <data with harbour_permille = 40> --out x.db; worldgen-cli report --db x.db --history --level full --out /dev/null --force`. Generate itself succeeds, so the check only fails on reading.
2. **RD6 cannot be met by data.** In 50 worlds, 34 have more than one landmass and every harbour world is among them (22 of 34 at s3). In 11 multi-landmass worlds (seeds 1, 2, 4, 7, 17, 19, 22, 25, 46, 47, 8 at s3) no harbour appears even with `harbour_permille` 1000 and every race's `sea_permille` 1000 (seeds 1, 2, 4, 7 tested), and `sail_cells` 700 reaches islets 42 to 171 cells from the nearest settlement. Cause found in `RoadsSubsystem::harbours` (`roads_sea.cpp` 190 to 215): each realm tests only its single largest near-sea town with a quay, and that town's lane list (Lambda) must hold another landmass (motives 1 and 3) or a partner harbour (motive 2, which needs a first harbour). If the largest coastal town faces a sea without another landmass the realm never opens one. Suggested fix: choose the largest candidate whose Lambda yields a motive, not the largest candidate. The 60% bound also needs 60% of worlds to have a second landmass: 68% do at 1024 (34 of 50).
3. **RD7 passes.** Improved-pass worlds stay at 32 to 34% for `pass_build` 1 or 2 and `pass_road_permille` 25 to 50 (14 to 17 of 50); the limit is geography or the path search, not the probabilities. Not traced.
4. **DW4 gap.** The spec asks for g between 250 and 450 and at least 80 below o; o measures 275 to 350 (319 pooled), so both hold only if o is at least 330. Pooled g 250, gap 69. Lowering g to open the gap puts it under 250.
