# P6-08 settlement plans: test writer's notes

Spec: `docs/specs/p6-08-settlement-plans.md` r2. Written from the spec alone on branch `p6/08-tests` at generator 0.53.0;
the implementation branch and its output were not read.

## Files

- Reference `worldgen/tests/reference/p6_08_plans_reference.py` (numpy int64 for the ground, exact Python integers
  elsewhere; floor division written out): `golden [--check]`, `identity [--check] [--inputs DIR] [--cli]`, `vectors`,
  `fixtures`, `check-world DB [--tuning small|crowd|nowall|ferry|shipped]`, `dump DB <settlement>`,
  `draw DB <settlement> OUT [--scale S]`, `census DIR [--jobs N]`, `selfcheck` (0 failures). It recomputes from a
  world file every plan, part and blob, the kit rows, the 66 meta keys and the `[plans]` lines, and holds a model reader
  of PL0 to PL7. A 1024 world takes about 10 s, a 512 world 3 s.
- Hand grids `worldgen/tests/data/plans/grids.txt`: fifteen grids with hand-worked expects (hamlet on flat ground, a
  centre in a lake, a grade stop, two neighbours, the map edge, a road gate and its street, a wall across a river, floor
  F1 with a tie and decay bands, floor F1 with no candidate, the seat fallback, a ferry landing, a harbour quay, an elf
  ring, an orc grid, a dwarf court). `selfcheck` checks every expect; the fact lines are in the golden.
- Fixtures (27.4): `worldgen/tests/data/plans/{small,crowd,nowall,ferry}/derive/plans.toml` and
  `.../plan_kits/<race>.toml` (every field; written by `fixtures`). crowd: `gap_m` 2 and every `r_min_<kind>` raised to
  `r_max_<kind>`; nowall: every kit `walled` 0. plans-ferry is the P6-06a ferry content (shipped, `bridge_cells` 0).
- Goldens: `worldgen/tests/golden/p6-08-plans.txt` (constants, streams, D16, kit fields and shipped kits, the 63 tuning
  fields, fixture edits, 66 meta keys, vectors rnd/off/bearing/river/blob/unblob/sectors/decay/samples/draws/layout
  seeds, the 26 example, the grid facts, world cases plans-small 0 to 4 at 512, shipped 0 and 1 at 1024, plans-crowd 0,
  plans-nowall 0, plans-ferry 251 at 512: counts, three table hashes, four counters, `[plans]` lines, one hash per plan,
  every row; 18 reader lines on corrupt models of plans-small 0). `p6-08-identity.txt` from 0.53.0 (`hash --detail`
  without `file`, `schema`, `table meta`, and both history reports without `generator_version`, shipped 0 and 1 at
  1024). Input worlds: `worldgen-cli` 0.53.0 built from this worktree (`linux-gcc-release`), `generate --seed S
  --map-size Z --data game/data` (ferry: `--data worldgen/tests/data/ferry`). `golden --check` reproduces it.
- C++: `worldgen/tests/derive/p6_08_checks.hpp` (port of the primitives and the vector and example lines, a stored-world
  loader and the independent invariant scans; no new API), `p6_08_api.hpp` (switch `UNMAPPED_P608A_API`, commented
  out), `p6_08_api_impl.hpp` (GUESS bindings, compiled only with the switch), `p6_08_property_common.hpp`, tests
  `derive_plans_p608_test.cpp`, `_unit_test.cpp`, `_golden_test.cpp`, `_property_a_test.cpp`, `_property_b_test.cpp`,
  `tools/worldgen-cli/tests/cli_plans_test.cpp` (own switch). CTest entries `worldgen-tests-plans`, `-plans-unit`,
  `-plans-golden`, `-plans-property-a`, `-b`, `worldgen-tests-slow-plans` (suite `plans-slow`),
  `worldgen-cli-tests-plans` (its slow suite `plans-cli-slow` runs in `worldgen-cli-tests-slow-other`). Before
  integration the unit entry runs (port against the golden's vectors, the example, the fixture files, hand cases); every
  case that needs the stage returns with a MESSAGE.

## What the C++ side checks

The plan grammar (7 to 13) is ported only in Python. The engine meets it through the golden's per-case lines: three
table hashes, one hash per plan over its parts (so a difference names the plan), and every `site_plan` row; through the
reader lines (18 corrupt copies made by SQL on the stored world, exact first error); and through the independent scans
of the property entries (invariants 1 to 5 of 24 with their own wetness, overlap and reserved-cell rasters), threads 1
and 4, and the identity of every 0.53.0 table, layer and history report (slow). The hand grids reach the engine only if
a grid seam is bound (`engine_grid_lines` in the impl file); until then the reference's `selfcheck` is their check.

## What integration must switch on

1. `game/data/derive/plans.toml` and `game/data/plan_kits/<race>.toml`, and kits in every test data root with races;
   `p3-01-data.txt` by L-M1.
2. Bind `p6_08_api_impl.hpp`. GUESS names: `PlansTuning` members named as the fields, `plans_tuning_from(content)`,
   `plan_kits_from(content)` with `key`, `size`, `rays[16]` and the 15 other fields as members,
   `plans_tuning_from_meta(getter)` returning `{tuning, bad_key}`, `history::load_history` for `PlanIndex::load`'s
   second argument, `plan_off` returning a `PlanPoint`, `plan_bearing(u, v)`, `encode_plan_points` on a vector of
   `PlanPoint`, `decode_plan_points` returning an optional vector.
3. Define `UNMAPPED_P608A_API` in `p6_08_api.hpp` and `cli_plans_test.cpp`.
4. Golden lines that read the rock: `stone` (column 16 of `site_plan`) is `RockIndex`'s type at the plan's centre, so
   the lines `case ... table site_plan`, `case ... row` and the PL2/PL7 reader lines depend on the 0.53.0
   `rock_district`; the identity lines `table rock_district` and `layer rock_district` too. If the rock speckle rule
   changes before P6-08 merges, regenerate the input worlds with the merged rock stage and run
   `p6_08_plans_reference.py golden` and `identity` again (no other line moves; `golden --check` shows which did).
5. `check-world DB --tuning shipped` on a 0.54.0 world compares nothing stored yet (the reference recomputes and checks
   its own invariants); after integration extend it or rely on the golden test.

## Readings (R-n in the reference)

The point of every reading: two implementations must agree byte for byte, so each guess is stated.

- R-1 Counts: the tuning table of 15 lists 63 fields, the text says 59; the kit table of 14 lists 32 fields, the text
  says 35; 16 says 63 meta keys. `plans.floor_walled` is both a tuning field and a counter: one key, holding the counter
  (the applied flag), which PL6 and PL7 can still recompute. 66 meta keys, 63 tuning fields.
- R-2 A road row with an empty chain (trace 0) gives no entry.
- R-3 A zero exit vector (entry at the centre's cell) takes ray 0, as a harbour on its own cell.
- R-4 Axis key order: (-road class, roads before sites, id).
- R-5 A gate's width is its main street's width.
- R-6 A wall run lists every W_k whose index is strictly inside the run, duplicates kept, as the text reads.
- R-7 No square: sq 0 and the street stop is max(step, 2).
- R-8 One quay lead per harbour of a gate; its ref is the harbour's site id and its race F.
- R-9 Loader messages are not spelled; tests ask only that the data check messages of 14, 15 are exact.
- R-10 `decay_years_*` have no range in 15; read as 0 to 100,000.
- R-11 A river class below 1 on a water-1 cell reads as class 1.
- R-12 A settlement with founder_civ 0 takes its owner's race as F.
- R-13 The ruler's tomb is the derived kind-13 site whose origin event is a ruler's (figure role 1) death at that
  settlement.
- R-14 A ring is split like a wall (cyclic); a street piece whose two points are equal is dropped.
- R-15 The seat goes to the smallest-id civilization that qualifies.
- R-16 The burial plot is a 16 m square centred on its cell centre, axis 0, corners in plot order.
- R-17 Quays and landing stages take race W.
- R-18 The b side of a ferry landing faces `last_water`.
- R-19 With more sectors left than races, the remainder order repeats.
- R-20 Invariant 5 must exempt the burial ground, which lies on its reserved cell by rule (a contradiction in 24).
- R-21 off() rounding: points C + off(r', k) with r' < r_k (surface, core, districts, a gate W_k beside a short
  neighbour ray) can fall up to about 1 m outside the footprint, because the footprint's side between a long and a short
  ray cuts inside the rounded point. Invariant 4 as written fails on 34 of 200 default worlds (main street gate points)
  and on 425 parts as notes. The tests count a point within 1.5 m of the ring as a note. Recommend: state invariant 4
  with a 1 m tolerance, or clamp built points to the footprint.
- R-22 Splitting a street or wall at wet samples and resampling a piece's sub-segment can put a sample of the stored
  piece on open water or a wet cell (17 of 200 worlds). Counted as notes.
- R-23 PL6 cannot compare kit rows with the data (the reader has none): a kit row is canonical when its key is a race's,
  its rays blob is 32 bytes and every field is in the range of 14; a kit edited within range shows only through PL7
  (`meta differs` in the reader lines: the counters no longer match).
- Other choices: `rays_cut` counts over all plans including empty ones with a centre; an empty plan with no centre has
  cx = cy = 0 and axis 0; a square removed in the seat fallback stays removed when the seat still fails;
  `landmarks_unplaced` leaves out the square and the burial ground; `by_kit` runs over the kit rows in ascending race id;
  PN9's "largest plan" is the largest R, then the smallest id; PN4's "within 300 m" counts anchor pairs; a street
  between two built points may cross the build ring (invariant 4 speaks of points).

## Census (PN1, PN3 to PN11) on seeds 0 to 199 at 1024 (0.52.0 worlds, `p6-07b-val/sw`; stone left out)

Run by `p6_08_plans_reference.py census ~/.cache/the-unmapped/out/p6-07b-val/sw --jobs 3` (12 minutes); full output
kept in `~/.cache/the-unmapped/out/p6-08/tests/census2.txt`. A: seeds 0 to 99, B: 100 to 199. The plans of a 0.54.0
world differ from these only by `stone` (left out) and by any change of the inputs between 0.52.0 and 0.54.0 (none in
the tables the stage reads).

| Target | Bound | A | B | Pooled | |
|---|---|---|---|---|---|
| PN1 invariants (hard) | 0 worlds | 0 | 0 | 0 | 463 R-21 notes in 122 worlds, 17 R-22 in 17 |
| PN3 empty plans | 0 | 0 | 0 | 0 | |
| PN4 across, towns | median 120-200 m | 145 | 146 | 145 | |
| PN4 across, cities | median 200-300 m | 282 | 284 | 283 | |
| PN4 reach 60% of 2R | >= 95% | 94.3% | 94.6% | **94.4%** | miss |
| PN4 close anchors | reported (9 in 200) | 5 | 4 | 9 | smallest standing town 43 m (seed 129, settlement 100), city 96 m (seed 43, settlement 47) |
| PN5 seats placed | >= 99% | 95.5% | 96.5% | **96.0%** | miss |
| PN5 landmarks unplaced | <= 2% | 5.6% | 4.8% | **5.2%** | miss |
| PN6 >= 3 kits | every world with >= 3 races | 100/100 | 100/100 | 200/200 | |
| PN7 mixed shown | >= 90% | 96.5% | 96.6% | 96.5% | |
| PN8 F != W | reported | 1,230 | 1,242 | 2,472 | |
| PN9 walled, seat, temple or guild, ruin plan | every world | 0 fail | 0 fail | 0 fail | |
| PN9 >= 3 gates in the largest plan | every world | 83 fail | 82 fail | **165 fail** | minimum 0 (seed 10) |
| PN10 rays_cut_permille | median 80-500 | 120.5 | 123 | 121 | |
| PN10 plans with a cut ray | >= 20% | 29.1% | 29.2% | 29.1% | |
| PN10 weaving streets that turn | >= 50% | 96.6% | 96.9% | 96.8% | |
| PN11 three tables | <= 256 KB median, <= 400 KB max | 72 KB | 76 KB | 76 KB, max 108 KB | |

Poorest world of PN9: seed 10 (walled 1, seat 1, temple or guild 1, ruin plan 1, but 0 gates in its largest plan, a
walled human city of R 140 with no road in force and no harbour; seed 103 has 1). Causes of the misses:

- PN9 gates: gates come only from entries (recorded roads of kinds 1 to 3 in force at Y_s, and harbours). Most worlds'
  largest plan is a walled city with one or two roads; the rule has no gate toward the land or a trail. 165 of 200
  worlds fail. Needs a rule (gates on the trails of P6-03, or a minimum of three gates placed on the wall's longest dry
  runs) or a restated bound.
- PN5 seats: a capital's seat fails when the seat plot finds no dry, free, unreserved place within its slot band even
  after the fallback of 10 (small or cut plans; water through the centre). Landmarks unplaced 5.2%: the same, for temple,
  guild and order plots in crowded or cut cores.
- PN4 reach: 5.6% of standing towns and cities are cut below 60% of 2R by water, grade or neighbours (the smallest
  standing town is 43 m across, the smallest city 96 m). The bound is missed by 0.6 points.
- PN1 (as recorded): invariant 4 read literally fails in 34 of 200 worlds (R-21); with the 1.5 m tolerance none.
- PN12 (time) is the engine's; the reference takes 10 s a 1024 world and says nothing of it.

## Pictures

Drawn by `p6_08_plans_reference.py draw` (an approximation of 21: the background is shaded by height, not the `map`
composite), at 2 px a metre, into `~/.cache/the-unmapped/out/p6-08/tests/plan-<people>-w<seed>-s<settlement>.png`: the
largest plan of each people among seeds 0 to 20 (dwarf w0 s62 R 82, elf w1 s6 R 92, faerie w0 s66 R 55, goblin w7 s34
R 126 ruin, human w0 s68 R 140, orc w0 s79 R 92). What looks wrong as a town plan:

- The human city (280 m across) is an empty disc: three main streets from three gates, one square, faint districts, no
  ring and no grid (the human kit has `ring` 0 and `grid` 0), so nothing fills the space between the streets.
- Main streets zigzag in their last steps and all meet in one knot at the square; the weave makes sawteeth.
- The dwarf hold walls only its small core (the build ring at `above` 300); its gates face the hatched "below" district
  and no street reaches the footprint's edge, so the hold has no way in from outside.
- The elf town's burial ground sits on its wall line at the footprint's edge, and surface fill shows as slivers beyond
  the footprint between a long and a short ray (R-21).
- The orc grid runs straight across the river, with a bridge on every grid street that crosses it, and past the wall
  where the wall is split by the river: the town's corner pokes outside its wall.
- Rivers run through the middle of the human, faerie and orc plans with nothing that answers them (no quay, no bank,
  no district edge).
- The faerie town (kit unwalled) shows a wall and a gate because its owner's kit walls it (F != W), which reads oddly for
  a faerie plan.

## r3 (spec r3a, 2026-12-17)

The tests and the reference were brought from r2 to r3a from the spec alone (the implementation branch was not read).

### Files changed

- `worldgen/tests/reference/p6_08_plans_reference.py`: r3a. New: 74 tuning fields, 33 kit fields (`lanes` last; human
  `ring` 500), 78 meta keys (`plans.floor_applied` is the counter), `plan_kit` with 20 columns; spikes (7.3) with rays
  cut counted after them; field gates (8.1, use 3, ref 0); the order within a plan of 5.5 (the grid after the landmarks,
  L-P15); main streets with the turn and river costs and the straight finish (9.1); the grid stopped at rivers but for
  its centre streets, and at plots and reserved cells (9.2); lanes (9.4); the landmark search in three stages (11.2);
  entry gates only for districts and keys (12, 11.2); report v13 lines `field_gates`, `lanes`, `floor_applied`; the
  reader model's codes for gates 1 to 3 and streets 1 to 5 and the refs of PL5; invariants 1 to 9 with the tolerances
  of 2 and 24 (near 1.5 m, eight neighbours), and the new invariants 8 (lanes) and 9 (gates); census PN13 and PN4 at
  90%; `draw` adds roads (L-P12). The river test of the ground is now vectorised over river cells (a speed-up only:
  derive of a 512 world 8.7 s to 1.3 s; the selfcheck's vector-against-scalar check still passes).
- `worldgen/tests/data/plans/grids.txt`: grids 1 to 15 re-worked where r3a moved them (field gates, straight finish,
  the ring of the human kit, part numbers after the new parts), and nine new grids: 16 `field_gate_tie`, 17
  `lane_ring` (a lane joining the ring), 18 `lane_blind_river` (a ring kit's blind lane dropped), 19 `goblin_warren`
  (a warren lane kept blind at the core), 14 `orc_grid` now also a grid run cut by the square (L-P15), 20
  `orc_grid_river` (grid stopped at a river, centre street bridged), 21 `spike`, 22 `seat_wide` (stage 2 of 11.2),
  23 `seat_square_slot` (stage 3 with no square). 24 grids, every expect found.
- Fixtures: `worldgen/tests/data/plans/{small,crowd,nowall,ferry}` rewritten with the new fields, new `r2` (every r3
  field 0, every kit's `lanes` 0, the human `ring` 0).
- Goldens: `worldgen/tests/golden/p6-08-plans.txt` re-recorded from the reference (input worlds 0.53.0 built from this
  worktree, identical to the r2 inputs); new case `plans-r2-0-512`, new vector kinds `dist16`, `near`, `spike`,
  `fieldgates`, new example lines, new reader case `field_gate_ref`. `p6-08-identity.txt` re-run: unchanged.
- C++: `p6_08_checks.hpp` (kits, tuning, meta keys, `dist16`, `near_boundary`, `spikes`, `field_gate_rays`, the new
  vector and example lines, `scan_invariants` with the r3a tolerances and invariants 8 and 9; b_k and W_k recovered from
  the stored footprint and kits), `p6_08_api.hpp` (fixture `r2`), `p6_08_api_impl.hpp` (the 11 new fields and the kit
  member `lanes`, GUESS), `p6_08_property_common.hpp`, and the five test files and `cli_plans_test.cpp`. The switch
  `UNMAPPED_P608A_API` stays off.

### Readings (r3)

- R-24 `plans-r2` is not r2 for kits with a grid. With every r3 field 0 the plans of kits without a grid equal the r2
  reference's (from git 7fd5f528) byte for byte (all rows and parts, two worlds with the orc grid set to 0), but L-P15
  moves the grid after the landmarks and makes it stop at plots and reserved cells whatever the new fields say, so
  orc plans (`grid` 24) differ: 1 to 3 plans a world in six 512 worlds, all founded by orcs. There is no field that
  restores the r2 order; 27.4's "the plans are r2's" holds except for grid kits.
- R-25 Invariant 5 "a plot's raster points are not on a street": with the grid laid after the plots, the marking
  discs of a grid street 1.5 m from a plot's edge reach its raster points. Read for main, ring and quay streets as the
  marking test of 10 (1), and for grid streets and lanes as "no sample strictly inside a plot farther than 1.5 m from
  its edge" (near of 2). The square and a seat at the square's slot (stage 3) are exempt, since streets meet there.
- R-26 A lane meets "a street laid before it" (9.4): read as the street parts of 9.1 to 9.3 and earlier lanes, not
  bridges.
- R-27 The weaving census of PN10 counts a turn on the first step against d_0 (the direction from W_k toward C).
- R-28 A lane's straight finish (the rule of 9.1 applied to lanes) can never reach C inside a square: the segment is
  not plot-clear. Lanes end on a street or blind, never at C; noted, no effect.
- R-29 The new fields' ranges: `spike` 0 or 1000 to 2000 is refused between 1 and 999 with "spike out of range".
- R-30 An entry gate on a ray whose b_k is 0 (a hamlet cut to a sliver) lies at W_k = C, so two such gates coincide
  (seeds 9 and 119, a hamlet of R 16 with b_k 0 on ten rays). 8.1 asks b_k > 0 of field gates only. The scans of
  invariant 9 do not count gates at C as sharing a ray; the spec should say whether an entry gate needs b_k > 0.

Lane log words in the grid facts: `start` is a lane dropped at its start point (r0 <= 0, wet, marked, or inside the
core of a warren), `short` and `blind` are dropped lanes, `kept` and `kept_blind` are kept.

### Census (spec r3a) on seeds 0 to 199 at 1024 (0.52.0 worlds, `p6-07b-val/sw`; stone left out)

One run, `census ... --tuning shipped --jobs 3`; output in `~/.cache/the-unmapped/out/p6-08/tests-r3/census.txt`.

| Target | Bound | A | B | Pooled | |
|---|---|---|---|---|---|
| PN1 invariants 1 to 9 | 0 worlds | 2 | 1 | 3 | all "two gates share a ray" at C (R-30); 0 after the R-30 reading (seeds 9 and 119 re-run) |
| PN3 empty plans | 0 | 0 | **1** | **1** | the plan emptied by spikes (PN13) |
| PN4 across, towns / cities | 120-200 / 200-300 m | 142 / 280 | 144 / 280 | 143 / 280 | |
| PN4 reach 60% of 2R | >= 90% | 92.5% | 92.8% | 92.7% | 9 anchor pairs < 300 m |
| PN5 seats placed | >= 99% | 99.91% | 100% | 99.95% | |
| PN5 landmarks unplaced | <= 2% | 0.33% | 0.16% | 0.25% | |
| PN6 >= 3 kits | every world | 100/100 | 100/100 | 200/200 | |
| PN7 mixed shown | >= 90% | 96.5% | 96.6% | 96.5% | |
| PN8 F != W | reported | 1,230 | 1,242 | 2,472 | |
| PN9 floor items | every world | 0 fail | 0 fail | 0 fail | minimum 3 gates in the largest plan (seeds 8, 111); `floor_applied` in no world |
| PN10 rays_cut_permille | median 80-500 | 153.5 | 156.5 | 155 | |
| PN10 plans with a cut ray | >= 20% | 44.1% | 43.9% | 44.0% | |
| PN10 weaving streets that turn | >= 50% | 18.6% | 18.9% | **18.8%** | miss (r2: 96.8%) |
| PN11 three tables | <= 256 KB median, 400 max | 88 KB | 88 KB | 88 KB, max 128 KB | |
| PN13 field gates per plan | reported | | | hamlet 0, village 0.46, town 1.17, city 2.15, fortress 0.84 | |
| PN13 lanes per standing town or city | reported | | | elf 3.15, goblin 3.07, human 9.57, others 0 | dropped short: elf 2,084, goblin 61,354, human 1,885; blind: elf 23, human 840 |
| PN13 grid streets stopped at a river | reported | 1,571 | 1,660 | 3,231 | |
| PN13 plans emptied by spikes | expected 0 | 0 | **1** | **1** | |

Misses: PN10 weaving turns 18.8% against 50%: the turn cost (`turn_mm` 300 per sixteenth) and the straight finish
(24 m) make main streets run straight; this is what L-P6 and L-P8 asked for, so the bound wants restating (or
`turn_mm` lowered in calibration). PN3: one plan of seeds 100 to 199 emptied by spikes (every walked ray above 0 but
every neighbour sum small enough that the trim reaches 0); spec 7.3 expects none. Goblin lanes are mostly dropped short:
a warren's lane is kept only at 16 m, and most stop at the core within that.

### Pictures (spec r3a)

`p6_08_plans_reference.py draw` at 2 px a metre into `~/.cache/the-unmapped/out/p6-08/tests-r3/`, the six plans of the
r2 section and the largest orc plan of seeds 0 to 9 (it is the same plan, w0 s79). What looks wrong:

- Human city (w0 s68): the ring and nine lanes now fill it, gates at four roads and one field gate; good. The main
  streets still all cross the river with a bridge each, and lanes stop blind at the river bank.
- Orc town (w0 s79): the grid fills the square footprint and stops at the river; but the three main streets cut
  diagonally across the grid and through its blocks, and the southern corner's grid street runs past the wall's river
  gap to the footprint's edge.
- Goblin ruin city (w7 s34): four field gates on the axes and twelve short blind lanes give a spoked wheel; the wall
  still holds only the inner half (`above` 600), and the hatched outer districts dominate.
- Dwarf hold (w0 s62): unchanged from r2: walled core only, the square fills the whole walled core, and the two roads
  end at the footprint's edge far from the gates.
- Elf town (w1 s6): the footprint and surface fill reach into the lake east of the wall, and a field gate opens onto the
  lake shore (W_k dry, the land beyond is water).
- Faerie town (w0 s66): the river runs through the centre beside the square; the town is walled (owner's kit, F != W).

### What the C++ side does not yet exercise

`scan_invariants` (now with b_k and W_k recovered from the stored footprint and kits, and invariants 8 and 9) runs only
with `UNMAPPED_P608A_API` on; it is a port of the reference's checks and has not yet seen a stored 0.54.0 world.
