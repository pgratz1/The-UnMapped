# P6-09a new named monsters: calibration

Spec `docs/specs/p6-09a-named-monsters.md` section 19, lead rulings L-A11 and L-A22. Branch `p6/09a-named-monsters`
at 10b22d8c (generator 0.61.0, schema 36), preset `linux-gcc-release`, 2026-12-24 and 25. Default 1024 worlds,
A seeds 0 to 99, B seeds 100 to 199. Base is the 0.60.0 measurement of `docs/reviews/p6-09a-validation.md` on the same
seeds. One census for base and stage: `tools/census/p6_09a_guards.py`, extended here with the NM rows (definitions in
its header; the `nm` command reads one world; `table --lists` prints the floor worlds and the worlds below four kinds).

Only data values moved, and only the knobs of section 19. No code, test, reference, golden or pin was touched.

## Values

| File | Field | Spec (first measurement) | Final |
| --- | --- | --- | --- |
| `game/data/monsters/griffin.toml` | `wake_rate` | 35 | **90** |
| | `raid_permille` | 140 | **170** |
| | `rewake_ppm` | 3000 | **4000** |
| | `max_alive` | 2 | **3** |
| `game/data/monsters/hag.toml` | `wake_rate` | 12 | **42** |
| | `raid_permille` | 90 | **160** |
| | `rewake_ppm` | 4000 | **8000** |
| | `max_alive`, `curse_permille`, `curse_years` | 2, 60, 40 | unchanged |
| `game/data/monsters/hydra.toml` | `wake_rate` | 80 | **125** |
| | `raid_permille` | 70 | **80** |
| | `rewake_ppm` | 1500 | **2500** |
| | `habitat_min` | 400 | unchanged |
| `game/data/monsters/lake_serpent.toml` | `wake_rate` | 250 | **1000** |
| | `habitat_min` | 150 | **120** |
| | `raid_permille` | 50 | **150** |
| | `rewake_ppm` | 500 | **2500** |
| `game/data/history/monsters.toml` | `floor_after_permille` | 600 | **800** |

## Course

| Run | Worlds | What changed | Result in short |
| --- | --- | --- | --- |
| first measurement (`m0`) | 200 | the spec's values | griffin 39.2%, hag 22.6%, hydra 73.9% (76 of its 147 worlds by the floor), serpent 6.5%; floor in 38.2%; new rows median 1; a move in 9.0% |
| probe (`p1`) | seeds 0 to 39 | griffin 90/140/3000/3, hag 55/140/8000, hydra 110/80/2500, serpent 1000/120/120/1500, floor 800 | hag 82% and new rows median 4 (too many), floor 2.6% |
| sweep 1 (`s1`) | 200 | **the final values** | the table below |
| sweep 2 (`s2`) | 200 | griffin raid 195, rewake 4500; hag raid 150; serpent rewake 3000 | a move in 24.6% (bound 25), but raids median 80 (bound 77), ysgarth 37 and zhakul 20 worlds (bounds 38 and 22) |
| sweep 3 (`s3`) | 200 | griffin 88/235/3000; hag raid 150; hydra raid 100, rewake 1700; serpent rewake 3000 | worse: maimed 13.1%, hydra slain by a hero 12.6%, a move in 22.2%, raids 79, 356 figures in seed 196 (bound 320), T16 1.99 |

Three sweeps used (L-A11). Sweep 1 has the fewest misses and holds every guard but one row of G-8, so its values
ship. The 200 worlds were then made again from the worktree's `game/data` with the world files kept (`final`): all
198 per-world lines equal sweep 1's.

What the sweeps showed: the rows NM5 (maimed, hero slayings), NM6 (moves), NM7 (wastings), NM8 (raiding serpents)
all rise with the raids of their kind, and G-9 bounds the raids at 140% of base (77), which the final values sit on
exactly. Between sweeps 1 to 3 the edge rows moved by 2 to 3 points with small value changes, which is the noise of
200 chaotic histories; several "met" rows below are inside that noise (marked "edge").

## Targets on the final values

| # | Target | Bound | Final (A; B; pooled) | Verdict |
| --- | --- | --- | --- | --- |
| NM1 | worlds with a griffin | 45 to 80% | 77.0%; 73.5%; 75.3% | met |
| NM1 | worlds with a hag | 50 to 85% | 67.0%; 68.4%; 67.7% | met |
| NM1 | worlds with a hydra | 30 to 65% | 59.0%; 45.9%; 52.5% | met |
| NM1 | worlds with a lake serpent | 20 to 50% | 33.0%; 30.6%; 31.8% | met |
| NM1 | floor: a new kind in every world | hard | 0 worlds without, of 198 read | met at 1024 defaults (see finding F3 for 512) |
| NM2 | new-kind rows per world | median 2 to 4; at most 10 | median 4; 3; 3; most 8 (seed 7) | met; poorest: 24 worlds with one row, the poorest by its events seed 60 (one hag, 4 events) |
| NM3 | the floor acts | at most 10% | 4; 4; 8 worlds (4.0%) | met; all eight got a hydra: seeds 36, 59, 84, 90, 131, 156, 187, 199 |
| NM4 | kinds per world | median at least 6 | 7; 7; 7 | met |
| NM4 | floor: at least 4 kinds in every world | every world | 3 worlds with 3 kinds | **missed**: seed 69 (hydra, troll, wyvern), seed 129 (griffin, ogre, troll), seed 195 (hag, troll, undead). Base: 15 worlds below 4, the poorest with 1 |
| NM5 | hydra slain by a levy | 0 (hard) | 0 | met |
| NM5 | worlds with a `maimed` 51 | at least 15% | 21.0%; 11.2%; 16.2% | met (edge) |
| NM5 | hydra worlds with one alive at E | at least 50% | 79.7%; 93.3%; 85.6% | met |
| NM5 | hydra worlds with one slain by a hero or champion | at least 15% | 20.3%; 8.9%; 15.4% | met (edge; B alone 8.9%) |
| NM6 | worlds with a `monster_moved` | 25 to 60% | 28.0%; 17.3%; 22.7% | **missed** (45 worlds; 50 needed) |
| NM6 | moves by one monster | at most 6 | 3 (seed 70) | met; only griffins move |
| NM6 | griffins with a hoard | at least 60% | 89.6% (251 of 280) | met |
| NM7 | worlds with a wasting | at least 45% | 46.0%; 48.0%; 47.0% | met (edge) |
| NM7 | regions under a wasting in one year | at most 4 | 4 (seeds 28, 109) | met (at the bound; 5 in one 2048 world) |
| NM7 | ended hags ended by a hunt | at least 40% | 47.2%; 45.0%; 46.1% | met |
| NM8 | serpent raids off a shore | 0 (hard) | 0 | met |
| NM8 | serpent worlds whose serpent raided | at least 70% | 69.7%; 73.3%; 71.4% (45 of 63) | met (edge); 18 serpents with no deed, seeds in `final/table.md` |
| NM9 | new-kind lairs off their ground | at most 2% | 0 of 733 | met |
| G-1 | wars, median | 23 to 28, base ±2 (26) | 27; 25; 26 | met |
| G-2 | standing settlements, median | at least 81 and 96% of base (82.1) | 80.5; 84; 82.5 | met (edge) |
| G-3 | population, median | at least 96% of base (208,856) | 217,446 | met |
| G-4 | a living monster at E | at least 190 of 200 | 195 of 198 | met |
| G-5 | slain by heroes | at least 25% | 35.6% | met |
| G-6 | holds lost in one world | at most 8 | 4 | met |
| G-7 | lair on a former settlement | mean at least 65, neither below 60 | 79; 78 | met |
| G-8 | old kinds, worlds against 85% of base | dragon 113, giant 77, ogre 144, troll 164, undead 150, wyvern 131, ymrach 40, ysgarth 38, zhakul 22 | 131, 81, 164, 191, 163, 152, 48, **32**, 23 | **missed for ysgarth** (base 45; 31 at the spec's values, 37 and 35 in sweeps 2 and 3); the others met, giant and zhakul at the edge |
| G-9 | monster rows in one world | at most 30 | 25 (seed 7); median 14 (base 11) | met |
| G-9 | raids, median | at most 140% of base (77) | 82.5; 70.5; 77 | met (at the bound) |
| G-10 | T16 | at most 2 per thousand | 2.48; 0.63; 1.62 | met |
| G-11 | largest bloc | soft 700, hard 800 | 640 (seed 144) | met |
| G-12 | figures in one world | at most 320 | 314 (seed 196) | met (edge; base 278) |
| G-13 | orders | median 3 to 5, at most 12 | 5; 12; a hunt order in 132 worlds (base 105) | met |
| G-14 | overruns, median | base ±1 (4) | 4; ghost places 3 (3), fled 4 (3), free regions 20 (19) | met |
| G-15 | summary lines, median | at most base + 30 (756.5) | 727.5 | met |
| G-16 | no abort | hard | no `generate` abort in the 310 worlds made on the final values (the 200, five samples of 20, ten at 2048); **the world report refused 3** (seeds 104 and 111, and seed 4 at 2048; F1, F2) | generate met; report **missed** |

## The poorest worlds (final values)

- NM1/NM2: no world without a new kind. 24 worlds hold exactly one new-kind monster; the poorest by events is seed 60
  (one hag, 4 events). Seed 18 holds one hag (10 events), seed 114 one hydra (9 events).
- NM4: seeds 69, 129 and 195, three kinds each (above).
- Griffin (149 worlds): poorest seed 39 (A) and seed 110 (B): one griffin, 2 events (it appeared and slept or died without a raid).
- Hag (134 worlds): seed 5 (A) and seed 102 (B): one hag, 2 events.
- Hydra (104 worlds): seed 28 (A) and seed 102 (B): one hydra, 4 events.
- Lake serpent (63 worlds): seed 56 (A) and seed 140 (B): one serpent, 2 events, no raid.
- Floor worlds and their kind: 36, 59, 84, 90, 131, 156, 187, 199, each a hydra. The floor's order puts the hydra
  first, so no floor world got another kind.

## G-16's other samples (final values)

| Sample | Worlds | generate aborts | report refused | Notes |
| --- | --- | --- | --- | --- |
| 512, seeds 0 to 19 | 20 | 0 | 0 | the floor acted in 9 (6 hydra, 2 serpent, 1 griffin); **2 worlds with no new kind** (seeds 9, 12; F3); fewest kinds 2 (seed 1); griffin 20%, hag 25%, hydra 30%, serpent 20% |
| `--civs-per-race 4`, seeds 0 to 19 | 20 | 0 | 0 | fewest kinds 4; raids median 102; 502 figures in seed 12 |
| `--event-intensity turbulent` | 20 | 0 | 0 | fewest kinds 5; raids median 110; 441 figures in seed 12 |
| `--monster-pressure low` | 20 | 0 | 0 | floor in 3 (hydra); seed 4 has 3 kinds; a move in 1 world |
| `--monster-pressure high` | 20 | 0 | 0 | rows at most 30 (seed 17); raids median 197; a move in 8 worlds |
| 2048, seeds 0 to 9 (reported) | 10 | 0 | 1 (seed 4, F1) | every kind but the serpent in all 9 read (serpent 7); rows at most 47; 637 figures (seed 8); 5 regions under a wasting in one year (seed 5) |

## 19.3 Derived floors (final values, 198 worlds read)

Findables at least 4 in every world (fewest 4). Hooks at least 14 of at least 6 templates. Creature places at least 24
of at least 13 kinds, two friendly places in every world, never sharing a region. Corrupted mood rows at least 3.
Great dungeons: three in 197 worlds, two in 1 (99.5%; whether a first one came by the fallback is not in the tables,
and every world has at least two). No road untraced. Governing building missed 0; great building missed 1 (base 0,
reported); dwelling missed 8 (base 9). `hold_floored` 0.

RH rows, by P6-09d's per-hold record and aggregate (`r4one.py`, `agg.py`, with this worktree's reference) on all 200
worlds: no invariant problem in any world; the stored rooms equal the reference's rows. RH7 met in 200 of 200 (poorest
seed 175, settlement 59, 4,375 people: levels of 13, 16 and 15 rooms). RH12 97.1% of population levels at 700 or more
(rough 96.9%), 0.2% above 1,500. RH13 rough 64.2%, lots 94.0%. RH14 no alike levels in 2,783 holds; commonest recipe
35.2% of rough levels (bound 40%). RH15 no thin deep level, 1,401 cellar levels all with 3 or more rooms, joined equals
sunk in 200 worlds. RH16 every fallen hold marked; a break in 2,294 of 2,295 (seed 101 settlement 19 has none; base had
one such hold too); the wear floor in 5.3%. RH17 strongroom 96.2%; 936 holds with annals. Full lines: `rh/agg.txt`.

Reported besides: dungeons median 34 (base 31), with content 64.5% (64.0%); dens 106 (109), by tenant type 0/6/7:
1/44/61 (1/34/74); `kin_removed` median 0 and at most 10 a world (the spec expected a median of 1 to 3); creature
places of the kin kinds, sum (worlds): hydra 94 (77) against base 60 (51), griffin 520 (189) against 462 (191), fen hag
195 (133) against 201 (137), lake serpent 156 (113) against 164 (117).

## 19.4 Cost

Seed 42 at 1024, quiet machine, three runs: `generate` 27.40, 27.40, 27.34 s of processor time (0.60.0: 27.32, 27.38,
27.35), wall 10.9 s; `report --history` full 0.06 s, summary 0.05 s (0.05, 0.04). World file: median of the 198
7,450,624 bytes (base 7,454,720; bound +16 KB); seed 42 is 7,774,208 bytes (base 7,593,984, a different history).

## Checks on the final data

- Control (`~/.cache/the-unmapped/out/p6-09a/impl/ctl.sh`, with `SHIPPED=1`): I-1, I-2 and I-3 pass. (Run as
  `ctl.sh shipped` the script skips I-1, because its loops overwrite `$1`.)
- `report` and both history report levels: pass on 198 of the 200 worlds; the world report refuses seeds 104 and 111
  (F1, F2). Both history report levels pass on all 200.
- Replay: `p6_09a_serve.py replay <db> --root game/data`, seeds 0 to 9 of the final worlds: 0 differences on 10 of 10.
- References' copies of shipped values that the data change makes stale (not edited here): `SHIPPED_TUNING`
  (`floor_after_permille=600`) and the shipped kind tables (wake rates and the other † values, from line 229) in
  `worldgen/tests/reference/p6_09a_serve.py`; the `shipped` column 600 in `p3_data_reference.py` (line 4884) and in
  `worldgen/tests/history/p6_09a_api.hpp` (line 169). `p6_09a_serve.py self-test`, `p6_09a_h33_fixture.py --check` and
  `p6_09a_golden_inventory.py --self-test` still report 0 failures. `p6_09a_named_monsters_reference.py check` stops
  with `unknown key 'culture.dwarven.naming.order_forms'`, an error in the culture data path that no value changed
  here touches (not traced). The content hash of `game/data` moves, and with it the pins named in `CLAUDE.md`.

## Findings for the lead

- **F1. The world report refuses about one world in a hundred with `site_plan: p<N> part <M> is malformed`.** Seen at
  every data setting tried: seed 71 at the spec's values, seed 19 in the probe, seed 111 in sweeps 1 and 2 (final),
  seeds 62 and 67 in sweep 3, and seed 4 at 2048 on the final values. `generate` succeeds; the plans reader
  (`plan_checks.cpp`, the points test of a part) refuses a part of kind 6 that the plans stage wrote. The base sweep at
  0.60.0 had no such world in 200, so either the new histories expose an older plans defect or 0.61.0 brought it.
  Not a knob. Kept worlds: `keep/*-report-fails.db` (all but sweep 3's two).
- **F2. Seed 104 (final): `land_mark: artifact a6 has 1 marks of kind 8`.** An evil spear hoarded by a troll (monster
  7) whose lair moved after an overrun (lair ending 3) and which died of age in 5900; the artifact is lost at its last
  lair, and the marks stage and its reader disagree on the corrupted mark. An old kind, not a knob. Kept:
  `keep/s1-104-report-fails.db`.
- **F3. At 512 the floor does not hold: seeds 9 and 12 have no monster of a new kind**, and the floor acts in 9 of 20
  worlds (45%). NM1's hard floor is stated for 1024 defaults, where it holds; small maps have regions too small for
  `habitat_min` or full caps. Reported, not tuned (512 is no target sample).
- **F4. NM6 missed (22.7% against 25%).** Moves come only from a driving off, and those come with raids; the raid
  guard G-9 is already at its bound. Sweep 2 reached 24.6% at 80 raids. The two rows cannot both be met with these
  knobs by more than noise; a rule knob would (`drive_permille`, or `roams`, neither a knob of this stage).
- **F5. NM4's floor missed in 3 worlds** (15 at base). Each has one new kind and two old ones; more new kinds per world
  would close it only by breaking NM2 or G-9.
- **F6. G-8: the ysgarth is in 32 worlds against 45 at base (bound 38)**, and was at 31 with the spec's values, when
  new monsters were few, so it is not crowding by the caps (a deep horror is woken by a mine, not by habitat). The
  three deep kinds together fell from 130 rows to 109. Either chance over 200 new histories or a real effect of the
  raids on the holds that delve; not traced.
- **F7. Edge rows** that a different sample could tip: NM5 maimed 16.2% and hero slayings 15.4% (B alone 11.2% and
  8.9%), NM7 wastings 47.0%, NM8 71.4%, G-2 82.5 against 82.1, G-9 raids 77 against 77, G-12 314 against 320, giant 81
  against 77, zhakul 23 against 22.
- `kin_removed` has a median of 0, not the 1 to 3 the spec expected.

## Commands

```
O=~/.cache/the-unmapped/out/p6-09a/calib
$O/mkroot.sh <root> "kind.field=value ..."            # a copy of game/data with knob values
$O/sweep.sh <name> <data root> "0 199" 1024           # three worlds at a time; per-world lines and table.md
$O/sweep.sh gturb game/data "0 19" 1024 -- --event-intensity turbulent
python3 -B tools/census/p6_09a_guards.py table --dir $O/final --lists
$O/final.sh                                           # kept worlds, RH record, replay, G-16 samples, control, cost
```

## Kept output

Under `~/.cache/the-unmapped/out/p6-09a/calib/`: `m0/`, `p1/`, `s1/`, `s2/`, `s3/`, `final/` and the six `g*/`
directories (per world `<seed>.json`, `.report.txt`, `.stats.txt`; `table.md`); `final/<seed>.db` for seeds 0 to 15
and the three poorest, 69, 129 and 195, for the world critic, with `final/<seed>.replay.txt` for seeds 0 to 9;
`keep/` (six worlds whose report is refused; the two of sweep 3 were deleted); `rh/` (per-hold records and `agg.txt`); `three-way.md`; the data
roots `root0` (spec values), `rp1`, `rs1` (final), `rs2`, `rs3`; `cost.txt`; the scripts `sweep.sh`, `mkroot.sh`,
`final.sh`, `an.py`, `rh-scripts/`. Every other world file is deleted.

## Every row: base, first measurement, final

| Quantity | base 0.60.0 | first (spec values) | final A | final B | final pooled |
| --- | --- | --- | --- | --- | --- |
| worlds read (failed: 2) | - | - | 100 | 98 | 198 |
| generator, schema | 0.60.0 s35 | 0.61.0 s36 | 0.61.0 s36 | 0.61.0 s36 | 0.61.0 s36 |
| G-1 wars, median | 26 | 27 | 27 | 25 | 26 |
| G-2 standing settlements at E, median | 85.5 | 85 | 80.5 | 84 | 82.5 |
| G-2 standing settlements, fewest | 44 (seed 52) | 39 (seed 72) | 39 (seed 72) | 52 (seed 149) | 39 (seed 72) |
| G-3 population at E, median | 217558 | 211189 | 215525.5 | 217446 | 217446 |
| G-4 worlds with a living monster at E | 194 | 197 | 99 | 96 | 195 |
| G-5 monsters slain; by heroes; share | 1088; 355; 32.6% | 1153; 398; 34.5% | 676; 256; 37.9% | 598; 197; 32.9% | 1274; 453; 35.6% |
| G-6 holds lost in one world, most | 4 (seed 6) | 6 (seed 154) | 4 (seed 13) | 4 (seed 112) | 4 (seed 13) |
| G-7 worlds with an open lair on a former settlement at E | 158 | 159 | 79 | 78 | 157 |
| G-8 worlds with a dragon (rows) | 133 (136) | 135 (140) | 68 (69) | 63 (63) | 131 (132) |
| G-8 worlds with a giant (rows) | 91 (114) | 85 (107) | 48 (60) | 33 (41) | 81 (101) |
| G-8 worlds with a griffin (rows) | - | 78 (101) | 77 (157) | 72 (123) | 149 (280) |
| G-8 worlds with a hag (rows) | - | 45 (51) | 67 (110) | 67 (111) | 134 (221) |
| G-8 worlds with a hydra (rows) | - | 147 (149) | 59 (59) | 45 (46) | 104 (105) |
| G-8 worlds with a lake_serpent (rows) | - | 13 (13) | 33 (34) | 30 (32) | 63 (66) |
| G-8 worlds with a ogre (rows) | 170 (375) | 163 (371) | 84 (194) | 80 (178) | 164 (372) |
| G-8 worlds with a troll (rows) | 193 (600) | 193 (607) | 97 (292) | 94 (297) | 191 (589) |
| G-8 worlds with a undead (rows) | 177 (498) | 178 (497) | 83 (257) | 80 (243) | 163 (500) |
| G-8 worlds with a wyvern (rows) | 154 (311) | 156 (303) | 75 (151) | 77 (152) | 152 (303) |
| G-8 worlds with a ymrach (rows) | 47 (54) | 52 (62) | 23 (23) | 25 (29) | 48 (52) |
| G-8 worlds with a ysgarth (rows) | 45 (50) | 31 (36) | 14 (14) | 18 (20) | 32 (34) |
| G-8 worlds with a zhakul (rows) | 26 (26) | 15 (15) | 11 (11) | 12 (12) | 23 (23) |
| NM4 kinds of named monster in a world, median | 5 | 6 | 7 | 7 | 7 |
| NM4 kinds in a world, fewest | 1 (seed 69) | 3 (seed 4) | 3 (seed 69) | 3 (seed 129) | 3 (seed 69) |
| NM4 worlds with 0 kinds | 0 | 0 | 0 | 0 | 0 |
| NM4 worlds with 1 kinds | 1 | 0 | 0 | 0 | 0 |
| NM4 worlds with 2 kinds | 4 | 0 | 0 | 0 | 0 |
| NM4 worlds with 3 kinds | 10 | 4 | 1 | 2 | 3 |
| NM4 worlds with 4 or more kinds | 185 | 195 | 99 | 96 | 195 |
| NM1 worlds with a griffin; share | - | 78; 39.2% | 77; 77.0% | 72; 73.5% | 149; 75.3% |
| NM1 griffin: poorest world that has one, by (rows, its events) | - | 1 rows, 2 events (seed 26) | 1 rows, 2 events (seed 39) | 1 rows, 2 events (seed 110) | 1 rows, 2 events (seed 39) |
| NM1 worlds with a hag; share | - | 45; 22.6% | 67; 67.0% | 67; 68.4% | 134; 67.7% |
| NM1 hag: poorest world that has one, by (rows, its events) | - | 1 rows, 2 events (seed 22) | 1 rows, 2 events (seed 5) | 1 rows, 2 events (seed 102) | 1 rows, 2 events (seed 5) |
| NM1 worlds with a hydra; share | - | 147; 73.9% | 59; 59.0% | 45; 45.9% | 104; 52.5% |
| NM1 hydra: poorest world that has one, by (rows, its events) | - | 1 rows, 2 events (seed 18) | 1 rows, 4 events (seed 28) | 1 rows, 4 events (seed 102) | 1 rows, 4 events (seed 28) |
| NM1 worlds with a lake_serpent; share | - | 13; 6.5% | 33; 33.0% | 30; 30.6% | 63; 31.8% |
| NM1 lake_serpent: poorest world that has one, by (rows, its events) | - | 1 rows, 2 events (seed 12) | 1 rows, 2 events (seed 56) | 1 rows, 2 events (seed 140) | 1 rows, 2 events (seed 56) |
| NM1 worlds with no monster of a new kind | - | 0 | 0 | 0 | 0 |
| NM2 new-kind monster rows per world, median | - | 1 | 4 | 3 | 3 |
| NM2 new-kind rows, fewest | - | 1 (seed 0) | 1 (seed 18) | 1 (seed 114) | 1 (seed 18) |
| NM2 new-kind rows, most | - | 5 (seed 12) | 8 (seed 7) | 6 (seed 118) | 8 (seed 7) |
| NM3 worlds where the floor acted; share | - | 76; 38.2% | 4; 4.0% | 4; 4.1% | 8; 4.0% |
| NM3 floor worlds that got a griffin | - | 0 | 0 | 0 | 0 |
| NM3 floor worlds that got a hag | - | 0 | 0 | 0 | 0 |
| NM3 floor worlds that got a hydra | - | 76 | 4 | 4 | 8 |
| NM3 floor worlds that got a lake_serpent | - | 0 | 0 | 0 | 0 |
| NM5 hydras slain by a levy (must be 0) | - | 0 | 0 | 0 | 0 |
| NM5 worlds with a maimed driving off; share | - | 38; 19.1% | 21; 21.0% | 11; 11.2% | 32; 16.2% |
| NM5 of the worlds with a hydra: one alive at E | - | 123 of 147; 83.7% | 47 of 59; 79.7% | 42 of 45; 93.3% | 89 of 104; 85.6% |
| NM5 of the worlds with a hydra: one slain by a hero or champion | - | 26 of 147; 17.7% | 12 of 59; 20.3% | 4 of 45; 8.9% | 16 of 104; 15.4% |
| NM6 worlds with a monster_moved; share | - | 18; 9.0% | 28; 28.0% | 17; 17.3% | 45; 22.7% |
| NM6 moves by one monster, most | - | 2 (seed 10) | 3 (seed 70) | 2 (seed 185) | 3 (seed 70) |
| NM6 griffins; with a hoard above 0; share | - | 101; 89; 88.1% | 157; 141; 89.8% | 123; 110; 89.4% | 280; 251; 89.6% |
| NM7 worlds with a wasting laid; share | - | 28; 14.1% | 46; 46.0% | 47; 48.0% | 93; 47.0% |
| NM7 regions under a wasting in one year, most | - | 2 (seed 4) | 4 (seed 28) | 4 (seed 109) | 4 (seed 28) |
| NM7 hags ended; by a hunt; share | - | 49; 19; 38.8% | 108; 51; 47.2% | 109; 49; 45.0% | 217; 100; 46.1% |
| NM8 serpent raids off a lake shore (must be 0) | - | 0 | 0 | 0 | 0 |
| NM8 worlds with a serpent; with a serpent that raided; share | - | 13; 4; 30.8% | 33; 23; 69.7% | 30; 22; 73.3% | 63; 45; 71.4% |
| NM9 new-kind lairs by appearance or move; off their ground; share | - | 334; 0; 0.0% | 398; 0; 0.0% | 335; 0; 0.0% | 733; 0; 0.0% |
| G-9 monster rows per world, median | 11 | 12 | 14 | 14 | 14 |
| G-9 monster rows, most | 19 (seed 18) | 21 (seed 55) | 25 (seed 7) | 21 (seed 177) | 25 (seed 7) |
| G-9 raids per world, median | 55 | 65 | 82.5 | 70.5 | 77 |
| G-9 raids, most | 146 (seed 68) | 155 (seed 179) | 160 (seed 54) | 186 (seed 152) | 186 (seed 152) |
| G-10 battles; repeated; T16 per thousand | 7009; 11; 1.57 | 7448; 16; 2.15 | 3627; 9; 2.48 | 3162; 2; 0.63 | 6789; 11; 1.62 |
| G-11 largest bloc per mille, median | 404.5 | 400 | 399 | 407.5 | 402.5 |
| G-11 largest bloc, most | 660 (seed 105) | 628 (seed 98) | 590 (seed 4) | 640 (seed 144) | 640 (seed 144) |
| G-11 worlds with a bloc above 700 | 0 | 0 | 0 | 0 | 0 |
| G-11 years above 800, most | 0 | 0 | 0 | 0 | 0 |
| G-12 figures, median | 113 | 117 | 115.5 | 111 | 112.5 |
| G-12 figures, most | 278 (seed 196) | 276 (seed 196) | 261 (seed 12) | 314 (seed 196) | 314 (seed 196) |
| G-13 orders, median | 5 | 5 | 5 | 5 | 5 |
| G-13 orders, most | 12 (seed 23) | 12 (seed 67) | 12 (seed 12) | 12 (seed 190) | 12 (seed 12) |
| G-13 worlds with a hunt order | 105 | 113 | 69 | 63 | 132 |
| G-14 ghost places (endings 3, 4, 5), median | 3 | 3 | 3 | 3 | 3 |
| G-14 settlements fled (ending 6), median | 3 | 3 | 4 | 4 | 4 |
| G-14 free regions at E, median | 19 | 19 | 20 | 20 | 20 |
| G-14 overruns, median | 4 | 4 | 4 | 4 | 4 |
| G-14 overruns, most | 11 (seed 50) | 12 (seed 67) | 10 (seed 7) | 11 (seed 177) | 11 (seed 177) |
| G-15 summary lines, median | 726.5 | 731 | 725.5 | 729 | 727.5 |
| G-15 summary lines, most | 935 (seed 73) | 871 (seed 182) | 869 (seed 73) | 911 (seed 174) | 911 (seed 174) |
| 19.3 findables, fewest | 4 (seed 0) | 4 (seed 1) | 4 (seed 0) | 4 (seed 102) | 4 (seed 0) |
| 19.3 hooks, median | 25.5 | 26 | 27 | 26 | 26 |
| 19.3 hooks, fewest | 12 (seed 25) | 14 (seed 124) | 16 (seed 81) | 14 (seed 124) | 14 (seed 124) |
| 19.3 hook templates, fewest | 6 (seed 28) | 5 (seed 56) | 6 (seed 3) | 6 (seed 124) | 6 (seed 3) |
| 19.3 creature places, median | 50.5 | 52 | 53 | 50 | 51 |
| 19.3 creature places, fewest | 25 (seed 121) | 31 (seed 136) | 33 (seed 69) | 24 (seed 130) | 24 (seed 130) |
| 19.3 creature kinds placed, fewest | 14 (seed 56) | 15 (seed 46) | 16 (seed 11) | 13 (seed 160) | 13 (seed 160) |
| 19.3 worlds with 1 / 2 friendly places | 0 / 200 | 0 / 199 | 0 / 100 | 0 / 98 | 0 / 198 |
| 19.3 worlds whose friendly places share a region | 0 | 0 | 0 | 0 | 0 |
| 19.3 corrupted mood rows, median | 12 | 11 | 11.5 | 9 | 10 |
| 19.3 corrupted mood rows, fewest | 3 (seed 52) | 3 (seed 4) | 3 (seed 11) | 3 (seed 115) | 3 (seed 11) |
| 19.3 worlds with 3 / 2 / 1 / 0 great dungeons | 194 / 4 / 2 / 0 | 196 / 2 / 1 / 0 | 100 / 0 / 0 / 0 | 97 / 1 / 0 / 0 | 197 / 1 / 0 / 0 |
| 19.3 roads untraced (sum), trails untraced (sum) | 0, 1542 | 0, 1615 | 0, 744 | 0, 732 | 0, 1476 |
| 19.3 governing building missed, great building missed, dwelling missed (sums) | 0, 0, 9 | 0, 0, 7 | 0, 0, 3 | 0, 1, 5 | 0, 1, 8 |
| 19.3 structures per world, median | 169 | 168 | 172.5 | 159 | 168.5 |
| 19.3 hold_floored (sum) | 0 | 0 | 0 | 0 | 0 |
| 19.3 dungeons, median | 31 | 32 | 34.5 | 33 | 34 |
| 19.3 dungeons with content, pooled share | 64.0% | 63.7% | 64.9% | 64.1% | 64.5% |
| 19.3 dens (sum) | 109 | 124 | 64 | 42 | 106 |
| 19.3 dens with inhabitant type 0 (sum) | 1 | 2 | 0 | 1 | 1 |
| 19.3 dens with inhabitant type 6 (sum) | 34 | 39 | 27 | 17 | 44 |
| 19.3 dens with inhabitant type 7 (sum) | 74 | 83 | 37 | 24 | 61 |
| 19.3 creature places of hydra: sum (worlds) | 60 (51) | 81 (73) | 51 (44) | 43 (33) | 94 (77) |
| 19.3 creature places of griffin: sum (worlds) | 462 (191) | 480 (188) | 285 (96) | 235 (93) | 520 (189) |
| 19.3 creature places of fen_hag: sum (worlds) | 201 (137) | 191 (137) | 99 (66) | 96 (67) | 195 (133) |
| 19.3 creature places of lake_serpent: sum (worlds) | 164 (117) | 160 (117) | 82 (62) | 74 (51) | 156 (113) |
| 19.3 kin_removed | absent | 0/1/11/2/3/4/5/6/7/9 | 0/1/10/2/3/4/5/6/7 | 0/1/10/2/3/4/5/7/8 | 0/1/10/2/3/4/5/6/7/8 |
| 19.4 world file bytes, median | 7454720 | 7458816 | 7475200 | 7442432 | 7450624 |
| 19.4 world file bytes, most | 8159232 (seed 103) | 8093696 (seed 105) | 8077312 (seed 98) | 8200192 (seed 196) | 8200192 (seed 196) |

## Critic round re-calibration (L-A58; 2026-12-25)

After the rules of L-A53 to L-A55 (`docs/reviews/p6-09a-impl-notes.md` section 10). Two sweeps of the 200 default
worlds at 1024, three jobs, with `tools/census/p6_09a_guards.py` (copy of `sweep.sh` writing to
`~/.cache/the-unmapped/out/p6-09a/calib2/`), then `calib/an.py` and the round's own `calib2/meas.py` (hag distance,
serpent water, F6 counts), `calib2/serp.py` and `calib2/f6.py`. Generator 0.61.0, schema 36; no world file is pinned.

### Values

| File | Field | Before the round | Sweep 1 | Sweep 2 | Final |
| --- | --- | --- | --- | --- | --- |
| `hag.toml` | `near_people` | absent | true | true | **true** |
| | `wake_rate` | 42 | 55 | 72 | **55** |
| | `raid_permille` | 160 | 160 | 130 | 160 |
| | `raid_phrases[0]` | laid a wasting on | came hungry to the doors of | same | same |
| `lake_serpent.toml` | `own_water` | absent | true | true | **true** |
| | `near_people` | absent | absent | true | absent |
| | `rewake_ppm` | 2500 | 2500 | 4000 | 2500 |

**The final values are sweep 1's.** Sweep 2 tried to lift the hag's share of worlds and the serpent's share of raiders
and was worse on balance: `near_people` on the serpent cut its worlds from 32.0% to 20.5% (the edge of NM1) without
lifting its raiders (46.3%), a fifth region lay under a wasting in one year (NM7's bound is 4), T16 rose to 2.35 and
the maimed share fell to 13.0%. No third sweep (the cap). The kept worlds in `calib2/final/` are sweep 1's own files;
seeds 4 and 199 were generated again from the committed data and are byte-identical to them.

### The round's targets

| Target | Before | Sweep 1 = final | Sweep 2 |
| --- | --- | --- | --- |
| L-A53: hag worlds in which a hag raids, at least 85% | 93 of 134 (69.4%) | **99 of 104 (95.2%)** | 108 of 114 (94.7%) |
| hags that raid | 13 of 24 in the nineteen kept worlds | 149 of 159 (93.7%) | 175 of 191 (91.6%) |
| L-A53: hags appearing with no living settlement within `range_hops` | 13 of 24 in the nineteen | **0 of 159** | 0 of 191 |
| L-A54: serpent raids across dry land, 0 | 6 of 36 in the nineteen | **0 of 189** | 0 of 136 |
| serpents that raid (reported) | 45 of 63 (71.4%) | **29 of 64 (45.3%)** | 19 of 41 (46.3%) |

Hag worlds without a hag raid (final): seeds 44, 58, 112, 120, 170. The "living settlement" of the distance measure
is read from `settlement.founded_year` and `ruined_year` at the appearance year.

The serpent (final, `serp.py`): of 64 serpents, 25 never have a settlement on their own lake within one border while
they live, 2 only before they appeared, and 37 have one; 29 of the 37 raid. So the rule sets a ceiling near 58% that
no value of the serpent reaches past: 71.4% was reached only with the raids across land. Larger lakes help little
(lake bodies of 1,600 cells or more: 25 of 35 with prey; smaller: 12 of 29). **NM8's 70% cannot be met under L-A54
with the allowed values**; the lead rules on the bound or on a rule that puts the lair on a peopled lake.

### Spec section 19 on the final values (`calib2/final/table.md`), rows that changed state

| # | Target | Bound | Section above | Now | State |
| --- | --- | --- | --- | --- | --- |
| NM8 | serpent worlds whose serpent raided | at least 70% | 71.4% | 45.3% (29 of 64) | met to **missed** (by L-A54, above) |
| G-6 | holds lost in one world | at most 8 | 4 | 11 (seed 154) | met to **missed** (a deep kind; no value of this round reaches it; sweep 2 has the same world at 11) |
| G-8 | worlds with a zhakul | at least 22 | 23 | 20 | met to **missed** (at the edge before; 19 in sweep 2) |
| G-16 | no report refused | hard | 3 refused | 0 of 200, world report and both history levels | missed to met (the fixes of impl-notes section 9) |

Still missed, as before: NM4's floor (one world below 4 kinds, seed 129: griffin, ogre, troll; three worlds before),
NM6 (worlds with a `monster_moved` 20.0%, 40 worlds; bound 25%), G-8 ysgarth (31 worlds; bound 38).

Every other row keeps its state. The values: griffin 76.5% of worlds, hag 52.0% (bound 50 to 85, at the edge), hydra
58.0%, lake serpent 32.0%; floor acted in 13 worlds (6.5%), all hydras: seeds 1, 36, 45, 59, 84, 90, 98, 121, 123,
131, 156, 187, 199; new-kind rows median 3, most 9 (seed 72), fewest 1; kinds per world median 7; maimed 17.0%; hydra
alive at E 83.6%, slain by a hero 18.1%; griffins with a hoard 87.9%; worlds with a wasting 49.5%, at most 4 regions
in a year (seeds 26, 151); ended hags ended by a hunt 76.6% (118 of 154); lairs off their ground 0 of 684; wars 26;
standing 83 (fewest 41, seed 72); population 217,664; living monster at E in 197; slain by heroes 36.7%; old kinds
133, 85, 167, 193, 162, 151, 55, 31, 20; monster rows at most 25 (seed 7), median 14; raids median 77 (at the bound),
most 186 (seed 152); T16 1.85; largest bloc 640; figures at most 314; orders 5 and 12; overruns median 4; summary
lines 729.5. 19.3: findables fewest 4; hooks fewest 13 of 5 templates (bounds 10 and 4); creature places fewest 24 of
12 kinds; corrupted mood rows fewest 3; three great dungeons in 199 worlds, two in 1; no road untraced. The RH rows,
the replay, G-16's other samples and the cost were not run again in this round.

### The poorest worlds (final)

Griffin: seed 39 and seed 110 (one griffin, 2 events). Hag: seed 44 and seed 112 (one hag, 2 events, no raid).
Hydra: seed 11 and seed 102 (one hydra, 4 events). Lake serpent: seed 56 and seed 140 (one serpent, 2 events, no
raid). Kinds: seed 129. Kept in `calib2/final/` with seeds 0 to 15, 69, 104, 111, 164, 195, the thirteen floor
worlds, and 48, 72, 81, 130, 152, 154.

### F6 on the final values

Mines opened 634, deep wakings 114 in 88 worlds, holds lost 69 in 34 worlds (base 646, 129 in 105, 88 in 48; before
the round 597, 109 in 88, 62 in 35). The trace is in impl-notes section 10.8.

## The serpent's reach (L-A66; 2026-12-25)

One data value, `prey_shore_cells` in `game/data/history/monsters.toml` (the tuning file, not `lake_serpent.toml`;
its load range is 1 to 32, so no code changed). Two sweeps of the 200 default worlds at 1024, three jobs, with
`~/.cache/the-unmapped/out/p6-09a/calib3/run.sh` (build, `sweep.sh`, `calib/an.py`, the round's `meas.py`, `serp.py`
and `f6.py` reading the value from `PREY`, `extra.py`, then the control). `tools/census/p6_09a_guards.py` read the
shore distance as the constant 4; it now takes `P6_09A_SHORE_CELLS` and defaults to 16. In both sweeps the world
report and both history levels passed on all 200 worlds and the control gave `CONTROL PASS` (I-1, I-2, I-3).

| | 4 (before) | 16 (sweep 1) = final | 12 (sweep 2) |
| --- | --- | --- | --- |
| serpents that raid | 29 of 64 (45.3%) | **38 of 64 (59.4%)** | 35 of 64 (54.7%) |
| serpent raids; across dry land | 189; 0 | 273; 0 | 238; 0 |
| serpents with a settlement in reach on their own lake while they live | 37 | 46 | 43 |
| G-9 raids per world, median (bound 77) | 77 | **77.5** | **77.5** |
| G-10 T16 per thousand (bound 2) | 13 of 7014, 1.85 | 14 of 7008, 1.998 | 14 of 6988, **2.003** |
| G-8 worlds with a zhakul (bound 22) | 20 | 18 | 19 |

**G-9 is newly missed at 16, by half a raid** (the 100th and 101st worlds hold 77 and 78 raids; they held 77 and 77),
so the second sweep ran at 12 as L-A66 says. **12 does not bring it back**: its median is 77.5 as well, T16 passes
its bound by a hair, and three fewer serpents raid. The guard states at 16 are a subset of those at 12, so **the
committed value is 16**, a deviation from the letter of L-A66 ("the value falls back to 12") that the lead must
confirm; switching is the one line, and the worlds at 12 are kept beside those at 16. No third sweep. L-A60's bound
(at least 40% of serpents raid) holds at both values.

### Spec section 19 at 16 (`calib3/final/table.md`), rows that changed state against the appendix above

| # | Target | Bound | At 4 | At 16 | State |
| --- | --- | --- | --- | --- | --- |
| G-9 | raids per world, median | at most 77 (140% of base 55) | 77 | 77.5 | met to **missed** |

No other row changes state. Still missed as before: NM8 (59.4% against 70%), NM4's floor (seed 129: griffin, ogre,
troll), NM6 (a `monster_moved` in 40 worlds, 20.0%, 53 moves, at most 2 by one monster; bound 25%), G-6 (11 holds,
seed 154; reported-only by L-A68), G-8 ysgarth (31 worlds; bound 38) and zhakul (18; bound 22).

The values at 16: griffin in 76.5% of worlds, hag 52.0%, hydra 58.0%, lake serpent 32.0% (all unchanged); rows 290,
158, 117, 64; the floor acted in the same 13 worlds, all hydras (seeds 1, 36, 45, 59, 84, 90, 98, 121, 123, 131, 156,
187, 199); new-kind rows median 3, most 9 (seed 72), fewest 1; kinds median 7; maimed 17.0%; hydra alive at E 83.6%,
slain by a hero 17.2% (20 of 116); griffins with a hoard 87.9%; worlds with a wasting 49.5%, at most 4 regions in a
year; ended hags ended by a hunt 76.5%; lairs off their ground 0 of 682; wars 26; standing settlements 83 (fewest 41,
seed 72; then 44, seed 52); population 218,915; a living monster at E in 197 worlds; slain by heroes 36.8%; old kinds
133, 84, 167, 193, 165, 150, 55, 31, 18; monster rows median 14, most 25 (seed 7); raids most 186 (seed 152); largest
bloc 640; figures at most 314; orders 5 and 12; overruns median 4; summary lines 730. Mines opened 638, deep wakings
113 in 87 worlds, holds lost 70 in 35 worlds, the most 11 (seed 154), no other world above 4. 19.3: findables fewest
4; hooks fewest 13 of 5 templates; creature places fewest 24 of 12 kinds; corrupted mood rows fewest 3; three great
dungeons in 199 worlds, two in 1; no road untraced. The RH rows, the replay, G-16's other samples and the cost were
not run again.

The serpent at 16 (`serp.txt`): 17 of 64 never have a settlement in reach on their own lake while they live, 1 only
before it appeared, 46 have one and 38 of them raid; by lake size, 25 of 35 raid on bodies of 1,600 cells or more,
13 of 29 on smaller ones. Serpents without a raid: seeds 4, 7, 10, 12, 14, 23, 50, 51, 56, 72, 75, 79, 85, 92, 102,
109, 132, 137, 139, 151, 153, 160, 178, 192, 194, 198.

### The poorest worlds, and candidates

Griffin: seeds 39 and 110 (one griffin, 2 events). Hag: 44 and 112 (one hag, 2 events, no raid). Hydra: 11 and 102
(one hydra, 4 events). Lake serpent: 56 and 151 (one serpent, 2 events, no raid; 151 replaces 140). Kinds: 129.

For the hash case `p6-named-1024`: **no default world holds all four new kinds with a move, a maiming and a
wasting** (15 worlds hold all four kinds). Nearest, each lacking only a move and with a serpent that raids: seed 163
(griffins 3, hags 2, a hydra, a serpent with 13 raids; a maiming, 3 wastings), seed 164 (2 maimings, 3 wastings,
9 kinds), seed 6 (5 wastings); also 19 and 162. Seeds 7 and 12 have the move and lack the maiming, with an idle
serpent.

The shape of the old seed-104 marks fault (several artifacts lost in one event on one cell, exactly one evil)
**occurs in none of the 200 worlds** at either value: every open lost holding (203 at 16, 201 at 12) is alone on
its event and cell.

Kept: `calib3/final/` (16) and `calib3/final12/` (12), each with seeds 0 to 15, 19, 26, 48, 52, 69, 72, 81, 104, 111,
129, 130, 140, 152, 154, 162, 163, 164, 195, the thirteen floor worlds and the poorest worlds (53 world files, with
the per-world line, world report and stats block), and the tables and measurements of the whole sweep. Seeds 4 and
163 generated again from the committed data are byte-identical to sweep 1's.

Not done here, for the roles that own them: `worldgen/tests/data/named-monsters/history/monsters.toml` still says 4,
the content hash and every pin move with the shipped file, and spec 4.3's shipped column says 4.
