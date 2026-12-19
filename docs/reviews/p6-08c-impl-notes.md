# P6-08c implementation notes (generator-engineer)

Stage: P6-08c kit character and the faerie veil (spec `docs/specs/p6-08b-richer-race-kits.md` r3, parts marked [C]); generator 0.56.0, schema 32, world report v15, streams 171 `derive.plans.trunk` and 172 `derive.plans.lot`.

Each note: what the spec says, what was built, why.

## Readings

1. **Range gaps in the loader.** Spec 12 and 13 give ranges with a gap ("0, 1000 to 20000"). The loader's field table has one min and max per field, so each such field is registered with range 0..max and the gap is refused by `plan_kit_values` (`plan_kit: <field> is not 0 or <lo> to <hi>`) or `plans_values`. Same behaviour, one message per field.

2. **`plans_values` gains a check.** Spec 13 says "[C] adds no value check beyond the ranges", but `needle_permille` has the range "0, 1000 to 10000". Built as the message `plans: needle_permille is not 0 or 1000 to 10000` in `plans_values` (reading 1). A test writer should expect this message; the lead may prefer to word the spec so.

3. **`verify` returns `db::Status`.** Spec 16 writes `db::Result<void>`; the project has no `Result<void>` and spells it `db::Status` (`Result<Ok>`). Same meaning.

4. **`verify` reloads.** `PlanIndex::verify(world, history)` runs the whole load again with the recomputation on, and on success copies the stats into the index. Simpler than keeping the inputs alive inside the index; the cost falls on `report --db` only.

5. **Burial ground and towers.** 10.5 marks a stored tower on the raster as a plot. The burial ground (5.3, R-2) has no raster test of its own, so it could be placed on a tower. Built: the burial ground's place test also refuses a place whose raster points belong to a tower. A burial ground on its tomb's cell rarely meets a tower (towers stand on the wall line); the reading keeps invariant 10 (no two plots overlap) true.

6. **Towers and access lanes.** Invariant 10 forbids a street inside a tower; an access lane (5.4) tested plots only. Built: `find_access` also refuses a sample strictly inside a tower. `in_any_plot` (used by lanes and grid tests) also counts towers.

7. **The extended landmark list with frontage 0.** 10.0 says the [C] steps run "at the same places within P6-08's order" with `frontage` 0. Built: `landmarks()` places the list of 10.7.2 and the great building of 10.7.4 by P6-08 11.2's stages 1 and 2 (the ray slots, keys as 10.7.2's ray-slot keys); the 0.55.0 keys of uses 11 to 16 are kept exactly, with the band of 10.7.3 put first for the seat when `seat_near_permille` > 0.

8. **Old seat condition.** 10.7.2: "c ended at or before Y_s, or s is standing and c does not own it at Y_s". Built with "ended at or before Y_s" as `ended_year <= Y_s` and "owns it" as `settlement.owner == c` (the plan's owner at Y_s); at most one row, the smallest id that does not get the seat.

9. **Chapter houses and faction kinds.** 10.7.1 names factions of kind 2 (guild) or 3 (order). The `chapter` relation rows are read from `relation` with a = faction (type 7) and b = settlement (type 4). A faction whose `seat` site is missing is not skipped (no site, so no house plot stands for it).

10. **Dwelling floor and marking.** 10.12 (b) stores "all free positions" of the first ring with any; free positions are tested in order and each stored one is marked at once (as 10.4 says for kept ones), so a later position on the same ring sees the earlier trunk. With `trunk_m` smaller than the spacing of positions this changes nothing.

11. **`below()` of a walled plan with no wall part.** `PlanIndex::below` recovers the build ring from the stored surface part; it subtracts the wall inset only when the plan is walled **and** has a wall part (a gate-only hold is walled in `site_plan` but stores no wall). A walled plan whose wall runs were all wet (no wall part stored) is a corner case: the stage still subtracts the inset there (P6-08 8 subtracts it when `walled`), so `below()` may call a plot near the court's edge "not below" where the stage called it below. Not seen in the sample; flagged for the test writer.

12. **Arcs inserted before the grid.** Spec 14 orders arcs after main and ring pieces and before grid streets, but 10.0 lays them after the grid and lanes. Built: arcs are laid at step 9 (after lanes), then inserted into the street list at the grid's start; only lots and the final bridges read street indices later, so the order of 14 holds and the bridge refs follow the final list.

13. **Gallery ref in lot rows.** A below lot row's ref is the gallery's seq; the PL5 rule accepts a kind-11 part of use 3, and `plot_reach` (fronting through a lot row's ref) accepts a kind-11 ref too, so the counters of 3 read a below lot row's line as its gallery.

14. **Towers need a deeper wall inset (lead ruling wanted).** 10.5 stores a tower only when its four corners are inside the footprint V. The wall runs on the build ring W, which lies `wall_inset` inside V: 2 m for the orc kit, 4 m for the human. A 6 m tower centred on the wall reaches 3 to 4.2 m outward, so with inset 2 almost no orc wall tower is ever inside V, and with inset 4 about half the human ones are. Measured on seeds 0 to 9 at 1024: walled orc plans with at least 4 towers 4 of 91 (target PC10 95%), walled human plans with at least 2 towers 72 of 89, 81% (target 90%). With `wall_inset` 6 for both kits (a data change, tried on seed 8 only, not shipped) every walled orc plan had 5 to 9 towers and every human plan at least 2. The code follows the spec; the remedy is data (orc and human `wall_inset`, or `tower_m`), or a rule that lets a tower stand out from the wall (corners inside V or near it, as the tunnels' test). Not tuned here.

15. **"Strictly inside" in invariant 10.** The stage's no-crossing test is `plan_strictly_inside` (inside and more than 1.5 m from the boundary, P6-08b 2). Arc and lane samples within 1.5 m of a plot or lot row's edge are therefore allowed, as for every other street. A checker that uses the plain geometric interior finds such cases (11 in seed 3 at 512, all arcs or lanes touching an edge); with the spec's definition there are none.

## r4 delta

Spec r4 (delta table D1 to D20) and the lead's rulings L-C1 to L-C9 (`lead-rulings.md` of the run folder), applied on the r3 build. Generator 0.56.0, schema 32 amended in place, report v15 with lines appended, streams 171 and 172 only.

16. **Governing search with `frontage` 0.** 10.7.6 is written for `frontage` 1 (5.2 stages and an access lane in the last resort). With `frontage` 0 the great building and the governing house use P6-08 11.2's stages 1 and 2 (`place_slot` over `slot`, then `WIDE`), as the great building did at r3, and no last resort (there are no access lanes). Reading of 10.0's "the same [C] steps run at the same places within P6-08's order".

17. **Last resort of 10.7.6.** Built as 6.1 step (iv) with the seat's band first: raster points inside the footprint (`r_inside_`, as step (iv) filters them), side 6, axis k0, keys (band(p), |p − C|², raster index); a surface slot is taken only with an access lane found by `find_access(plot, main streets, square as target)`; a below slot (below kit) only with a tunnel. A slot that fronts directly but gets no lane is not taken (the spec asks for a lane; stages 1 and 2 already took any slot that fronts).

18. **Great building and governing house share one gate.** Both are placed only when the founder kit's `great` > 0 and no plot of use 11 or 27 stands; `great_<kind>` = 1 gives the great building and stops there, else `gov_<kind>` = 1 gives the governing house (10.7.5: a kind with both gets the great building only).

19. **L-C9: when the cap is undone.** The cap is undone only when the anchor held before the cap (the recentring test: `inside(0,0)` or within 1.5 of the footprint) and does not after it. A plan whose anchor was already outside before the cap keeps its cap (the cap did not put it outside). Counted in a new counter **`plans.needle_undone`** (meta key 157, counter 17) and the report line `needle_undone` after `shop_missed`; `needle_capped` is 0 for such a plan. The ruling asks for "a report line", which needs a stored count; the lead should confirm the new key (spec 13 says 156 keys, PL6 and the test writer's key count follow the spec).

20. **L-C1 towers.** The corner test is replaced by: every integer metre point of the closed tower inside the map; dry at every metre (unchanged); street-clear; reserved and plot tests on the tower's raster points that lie on the plan's raster (the existing clamp of `plot_points_all`), so raster points beyond it hold nothing; the gate test unchanged. Marking stays clamped to the raster.

21. **L-C4 `below()`.** `PlanIndex::below` now subtracts the owner kit's `wall_inset` when the stored `walled` is 1 and `form` is not 2, as the stage does (it subtracts when the pre-pass `walled` is set, whether or not a wall run survives the water); a gate-only plan stores its build ring as the surface, so it subtracts nothing. Two lines; the rule is "walled flag and surface polygon".

22. **Relief (D1).** Over h(C) and h(V_k) for all sixteen k after the needle cap and recentring; a zero ray gives V_k = C. `form` is 1 for every non-empty plan of a kit with `gate_only_mm` > 0 and `above` < 1000 that is not gate-only, 2 when gate-only; empty plans 0 (`row_values`).

23. **Shop rows.** C_q from the square's corners 0 and 2 (`square_now()`, surface or below). A below row is always class 0 (its ref is a gallery); (s1) is tested only for surface rows. `shop_missed` is 0 or 1 per plan. The floor row of 10.12 takes part in (s1), (s2) and the promotion like any other row.

24. **Guild halls.** n_g uses P of the pre-pass (`ps_.population`: the census row of the plan year for a ruin). The search is `civic()`'s with the market's keys; ref = i. PL5 checks a use-32 ref against `guild_halls_max_<kind>` of the plan's kind read as the pre-pass reads it (the settlement's kind standing, else the census row before the ruin year), and each ref once per plan.

25. **PL2 form check.** Runs after PL2's row checks: `form` outside 0..2, or > 0 for a founder kit with `gate_only_mm` 0 or `above` ≥ 1000, gives `p<id> form differs`; a form-2 plan with a wall (kind 3) or tower (kind 15) part gives `p<id> gate-only plan has a wall`, from a scan of the part rows' `plan` and `kind` columns (before PL3 checks their order). PL6 `gate_only` = form-2 plans gives `meta differs`, after the kit checks.

26. **Lot-row width stored** (defect found in the first r4 run): `add_part` kept `width` only for walls to bridges, tunnels and trunks, so every shop row was written with width 0 while `shop_missed` said they were placed (PL7 recomputes through the same path, so `verify` could not see it). `PART_LOT_ROW` now keeps its width. The measuring file reads shop rows from the stored parts.

27. **`gate_only_mm` by the quantile rule** (10.13 (2), on seeds 0 to 19 only, as the brief asked; the spec names seeds 0 to 37, which validation's census should repeat): N = 143 standing dwarf-founded plans of kind 3 to 5, i = 35, R_35 = 38,591 mm, shipped **38500**. Measured share 109 of 143 = **76.2%** (no step of (3) needed). Deciles of the relief (mm): 1,819, 23,150, 36,662, 40,040, 44,423, 47,681, 51,889, 60,437, 73,731, 89,911. The relief was read from C and the stored footprint points; the generator reads the same points.

28. **PC12 miss for the lead**: seed 15 at 1024, settlement 23 (goblin harbour town, kind 3, radius 54) has no dwelling. With `gov_town` 0 and `guild_halls_town` 0 it has one lot row of 2 lots; with the governing house only, 1 lot; with both, none, and the dwelling floor of 10.12 finds no Q (`plans.dwelling_missed` 1). The spec places the governing house (10.7.6) and guild halls (10.14, after 6.2) before the lots, so this is the spec as written, not a code fault. I added no yielding rule, since the test writer's reference follows the spec. A possible rule for the lead: when 10.12 misses, remove the plan's guild halls from the last i down and retry the floor (or place guild halls after the dwelling floor). Also seed 12 settlement 136 (goblin village) has none (villages ≥ 99%, soft).

29. **Holds without dwellings** are allowed by PC12 (towns and cities only) and counted in `dwelling_missed`: 17 goblin and orc holds in seeds 0 to 19 (r3 had them too). Each also counts `shop_missed` (a hold's floor `shops_fortress` 1 cannot be met without lot rows): 18 = 17 holds + settlement 23 above.

### r4 measurements (seeds 0 to 19 at 1024, generator 0.56.0, linux-gcc-release)

| Measure | Value |
|---|---|
| standing towns without a governing building (11, 27, 31) | 0 |
| standing cities and holds without a seat, old seat or great building | 0 |
| governing houses placed / `gov_missed` / `great_missed` | 938 / 0 / 0 |
| guild halls / `guild_hall_unplaced` / towns and cities below the hall floor | 1,891 / 2 / 2 |
| shop rows (lots) / `shop_missed` / towns and cities below the shop floor with enough lot rows | 4,773 (7,771) / 18 / 0 |
| plans with fewer lot rows than the shop floor | 17 holds and 1 town (note 28) |
| gate-only (form 2) share of standing dwarf towns, cities, holds | 109 / 143 = 76.2% |
| walled orc plans with ≥ 4 towers (L-C1) | 161 / 161 |
| walled human plans with ≥ 2 towers (L-C1) | 217 / 217 |
| needle caps / undone (L-C9) | 3 / 0 |
| invariant 15 failures | 0 |
| standing towns and cities with no dwelling | 1 (note 28) |
| holds with no dwelling | 17 (note 29) |
| fortresses without a square, unreached, crossings, wet | 0, 0, 0, 0 |
| identity with 0.55.0 (seeds 0, 3, 7 at 1024, 3 at 512) | holds |
| seed 3 at 512, 1 and 6 threads | byte-identical |
| seed 0: file / processor time / report | 7,221,248 bytes (+24,576 against 0.55.0's 7,196,672) / 27.0 s user / 0.58 s wall |
| `load` / `verify` (seed 0, engineer test) | 31 ms / 173 ms |
