# P6-08b implementation notes (generator engineer)

Spec `docs/specs/p6-08b-richer-race-kits.md` r1, parts marked [B] only;
generator 0.55.0, schema 31, world report v14. Each note says what the spec
says, what was built, and why. Notes marked **ruling** want a lead ruling.

## Readings

1. **4.1 recentring candidates.** The spec lists candidates at `off(r, k)`
   "from the centre". Built: relative to the anchor's plan origin (0,0), the
   same origin as C0 of 7.1, for r = `centre_step_m` to `centre_max_m` and
   k = 0 to 15, skipping C0 itself, points off the map, wet or not allowed.
   The neighbour separation filter of the constructor widens to
   2 (Rcap + max(48, `centre_max_m`)) + gap so that a moved centre cannot
   reach a neighbour's plan.
2. **4.2 `gate_shore_m` absent.** Built as an optional field with the
   sentinel 0 when absent (`PlanFieldSpec::off`), which gives the 0.54.0
   point test at 16 m; the meta reader accepts 0 for it although the
   stated range is 16 to 64.
3. **5.2 below plots with `frontage` 0.** With `frontage` 0 the P6-08 slot
   rules apply unchanged, including below plots whose corners lie inside the
   footprint; the rule "a below plot only with `tunnel` > 0" applies only
   with `frontage` 1. Otherwise `frontage` 0 would not give the 0.54.0 plan.
4. **5.1 bridges.** The raster marks of bridges stay as in 0.54.0 (made
   from the streets of 9.1 to 9.3 and the grid). The stored bridges are
   recomputed at the end from the final street pieces (`bridges_from(0)`),
   which gives the same rows in the same order when no street was cut.
5. **5.2.1 square-front slots** use the placed square's own centre and
   axis (the square may have moved under 6.1 steps (ii) to (iv)), not k0.
6. **3 `plan_fronts_line`** tests the distance only; the street-clear half
   of "fronts" is the caller's (slot fit, `plan_plot_reach`).
7. **6.2 with `frontage` 0** civic plots use the ray slots only (P6-08 stages
   1 and 2 with the P6-08 slot test), keyed by the 6.2 ray keys.
8. **5.5 re-placement of the square** happens only when a square was
   removed to seat the seat. If that fails and `square_floor` >= 6,
   `floor_missed` counts it. If the seat at the square's slot fails, the
   square is put back at its old index and raster.
9. **5.3 access lane validity:** no sample strictly inside any plot (other
   than the one served, which it starts on the edge of); samples on the
   square's boundary are allowed (strict test, n = 3).
10. **9 PL0** (A4): the end-year check runs after the inputs null check and
    before PL1, message `end year differs`.
11. The stage reads E through `plans_end_year` over the meta value that the
    writer holds for `history_end_year` (the history's span), the same
    function `PlanIndex::load` uses on the file.
12. **5.5 cut** applies to main streets only; a ring street may still cross
    a seat placed at C. Edge case, not seen in the sample; **ruling** if the
    spec means every street.
13. The burial ground's access lane (with frontage) is laid before the 5.5
    cut and may end on a main-street sample the cut removes; then the
    burial ground stays exempt (3) and nothing counts it.
14. **7 lot runs.** Each run of adjacent lots on one side of a chord takes a
    fresh raster owner, so a lot of the same run may share boundary points
    with its neighbour while every other plot or run is refused; a run is
    stored as rows of at most `lot_run_max` lots.
15. **12 district races** use the largest-remainder sector assignment of
    P6-08 12 (`sector_races`), shared with the lot rows' race (the race of
    the sector holding the front edge's midpoint; the core is the founder's).
16. **Seq order (14).** Parts: kinds 1 to 4 as P6-08, streets then access
    lanes (kind 5 use 6), bridges, plots, districts, quays, landings, then
    tunnels (kind 11) and lot rows (kind 12). The refs of access lanes and
    tunnels are the seq of their plot (resolved at assembly).
17. **3 counters.** `landmarks_by_access` and `landmarks_unreached` are
    computed from the stored parts with `plan_plot_reach` (the reader's
    function), over plot uses 11 to 15 for `by_access` and uses 11 to 15 and
    17 to 23 for `unreached`. A plot's own access lane (use 6 with `ref` its
    seq) is not a direct fronting for it, even for uses outside M, so an
    order house or library reached only by its lane counts in `by_access`
    (the table of 3 would otherwise make every lane a direct fronting for
    uses 14 and 15). Another plot's access lane still fronts directly.

18. **Burial ground and invariant 10** (**ruling**). The burial ground is
    placed on its tomb's cell without search (P6-08 11.2), and P6-08's
    invariant 5 exempts it, but P6-08b invariant 10 does not: no street
    sample strictly inside any plot but the square. On seeds 0 to 9 a main
    street crossed a burial ground in 2 plans. Built: with `frontage` 1 the
    burial ground is placed only when street-clear, otherwise it is counted
    in `plans.landmarks_unplaced`; with `frontage` 0 the P6-08 rule. The
    alternative is to exempt it in invariant 10.

## For the viewer engineer

- Colours: draw from the table in `worldgen/include/worldgen/inspect/plan_index.hpp`
  (`PLAN_PLOT_MARKET` to `PLAN_PLOT_WAYSHRINE`, `PLAN_LOT_OUTLINE`,
  `PLAN_ACCESS`, `PLAN_TUNNEL`, `PLAN_BELOW`, `PLAN_WARREN`, `PLAN_LOT_FILL16`).
- Ruins: `plan_decay_style(decay)` gives the 8.3 rules (fills, wall gaps,
  dotted or absent streets, plot outlines).
- Parts below ground (`PlanIndex::below`) are outlines; tunnels dashed;
  lot rows split by `lot_quads`; legend rows from `plan_legend()` and
  `plan_plot_legend()` (new rows).
- Hover: `plan_text` now has `, <n> lots` and `, civic: ...`;
  `PlanIndex::tunnel_of`, `fronts` and `reach` for plot hover.
- Checks U4 to U7 of spec 20.
