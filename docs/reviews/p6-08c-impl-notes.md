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
