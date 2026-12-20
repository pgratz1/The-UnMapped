# P6-08b Richer race kits

Status: **r6, as built** (2026-12-20: the sections marked [C] brought to as built for stage P6-08c, with the lead's rulings L-C1 to L-C24 (29b), the integration readings R-1 to R-18, the audit's advisories, the measured values beside every target (23.1) and what stays open (31); [B] unchanged; the r6 note is at the end, "Revision notes"; r5 of 2026-12-19 added the sliver rule (10.16), r4 Paul's answers to Q-P6-08c-1 to 3). The sections marked **[B]** are as built and merged as stage P6-08b: generator **0.55.0**, schema **31**, world report **v14**, history report v23 unchanged, 170 streams, 23 `world-hashes.sh` cases. The sections marked **[C]** are as built as stage **P6-08c** (generator **0.56.0**, schema **32**, world report **v15**, history report v23 unchanged, **172** streams, 23 `world-hashes.sh` cases). The sections marked **[D]** specify the drawing stage **P6-08d** (no world byte changes), proposed as a split in section 0. Baseline of [C]: generator 0.55.0 as merged (`125cf395`). Baseline of [B]: generator 0.54.0 (P6-08 r4, as built), schema 30, world report v13. This text extends `docs/specs/p6-08-settlement-plans.md` (called **P6-08** below; "P6-08 9.4" means its section 9.4). Every rule of P6-08 holds unless a section here replaces it. It changes no history byte and no table or layer but `meta`, `plan_kit`, `site_plan` and `plan_part`.

Read: P6-08 (all; its 31 (a) is the list of work), `docs/reviews/p6-08-settlement-plans-world-critic.md` (F1 to F6), `docs/reviews/p6-08-settlement-plans-audit.md` (A1, A2, A4), proposals "The faerie veil" and "Schema 30: settlement plans (P6-08)", design section 7 ("Style of built places", "Cities and villages"). For [B] as built: `docs/reviews/p6-08b-integration-notes.md` (readings R-1 to R-11), `p6-08b-impl-notes.md`, `p6-08b-tests-notes.md`, `p6-08b-richer-race-kits-audit.md`, `-validation.md`, `-world-critic.md`, `p6-08b-viewer-notes.md`; the lead's rulings L-B1 to L-B16 are in section 29. For [C] as built: `docs/reviews/p6-08c-integration-notes.md` (readings R-1 to R-18), `p6-08c-impl-notes.md`, `p6-08c-tests-notes.md`, `p6-08c-kit-character-audit.md` (A1 to A5, D-A1 to D-A3), `-validation.md`, `-world-critic.md`, `p6-08c-viewer-notes.md`; the lead's rulings L-C1 to L-C24 are in 29b.

## 0. Scope and split

The work is two kinds of change. The **frame rules** (street access, a floor for plain towns, house lots, footprint quality, drawing, the audit advisories) touch every plan of every kit and needed one calibration round together. The **kit character** (terraces, gate-only holds, warren arcs and loops, trunk rings, wall towers, grid-true orc streets, old seats and more landmark kinds, the faerie veil) adds parts per kit and reads the lots and frontage of the first. Each half has its own review images and world critic.

The lead took the split (27, point 1). Stages, merged in order:

| Stage | Sections | Generator | Schema | World report | Streams |
|---|---|---|---|---|---|
| **P6-08b** frame rules (merged) | marked **[B]**, with tunnels to halls below (needed by rule 1) | 0.55.0 | 31 | v14 | 170 |
| **P6-08c** kit character, dwellings, great buildings, veil, no slivers (built) | marked **[C]** | 0.56.0 | 32 | v15 | 172 |
| **P6-08d** drawing polish (27b point 1; built with the viewer's [C] work, L-C6, `p6-08c-viewer-notes.md`) | marked **[D]** | 0.56.0 (no world change) | 32 | v15 | 172 |

Sections without a mark apply to all.

**P6-08c in one line**: every people gets dwellings (lots above, halls below along galleries, trunk rings), dwarven holds get a court sized by population (hill dwarves) or show only their gate (mountain dwarves, about three quarters), with squares below, every city and hold has a seat or a great building and every town a seat or a governing house, by the square, towns and cities get local guild halls and shop rows, goblin warrens get arcs and loops and lose their needles, orcs get grid-true main streets, humans and orcs wall towers, elves terraces and varied lots, faeries the veil; `PlanIndex::load` stops recomputing the plans and the audit's advisories are closed. Every rule in [C] changes only `meta`, `plan_kit`, `site_plan` and `plan_part`; no history byte moves.

**Why split off P6-08d.** The world-byte work of [C] is as large as P6-08b was (one calibration round, its own world critic). The drawing items (legend panel, ruins of decay 1 and 2, ruin marks, thin tunnels) change no world byte, need no calibration, sit in `worldgen/src/inspect/` and `gdext/`, and can be built and reviewed by the viewer engineer while P6-08c is in validation. Every code they draw is fixed by this text, so P6-08d can start from it. The new parts of P6-08c are drawn in P6-08c itself with the plain styles of 8.1, so its world critic sees them. If the lead keeps one stage, [D] simply joins [C] (27b, point 1). A smaller cut of [C] itself is possible (dwellings, holds and great buildings first; street character second) but would cost a second schema bump; not recommended.

Not here: buildings, interiors, clutter (runtime, from the plan and `layout_seed`); site plans (P6-09); creatures (P6-08a); the quay lead that tangles into the ring at the water (P6-10, 31); plots for lairs, outposts, wild towers, derived sites and hidden cults (10.7.1).

# Part 1. Rules

## 1. Purpose

Plans become places a crowd can use. Every landmark and civic plot fronts a street or the square (rule 1). Every town and city has a square and civic plots whatever history left it (rule 2). House lots line the streets (rule 3). Halls below ground join the gate by tunnels. Footprints no longer collapse to slivers where the anchor sits on a shore (rule 6). Nothing stands on wet ground (L-B6). The 2D drawing shows below-ground parts, tunnels and ruins by decay (rule 7). Then each people gets its own character [C]: dwellings for every people (house lots, dwarven halls below along galleries, faerie trunk rings), dwarven courts sized by population for hill dwarves and gate-only holds for mountain dwarves, with squares below, a governing building in every city, hold and town (the seat where history gives one, else a great building or a governing house) by the square, local guild halls and shop rows, elven terraces and varied lots, goblin warren arcs and loops without needles, orc grid-true main streets, human and orc wall towers, old seats and more landmark kinds from history, and the faerie veil as data for the runtime. The drawing gets a legend, ruins that read as ruins and thin tunnels [D].

## 2. Terms (additions to P6-08 2)

- **Plot** means a stored part of kind 7. Its four corners c_0..c_3 are in plot order (P6-08 11.1). **Closed plot test** and **raster** as P6-08 10. The **square** is the plot of use 10; it is open ground where streets meet.
- **Below plot**: a plot whose four corners are not all built (P6-08 11.2, `PlanIndex::below`). With `frontage` 1 only a founder kit with `above` < 1000 and `tunnel` > 0 (12) may place one; with `tunnel` 0 every plot needs built corners. With `frontage` 0 the P6-08 slot rules apply unchanged, below plots included, so that `frontage` 0 gives the 0.54.0 plan. A **surface plot** is any other plot. [C] (L-C4, impl note 21): a reader recovers "built" from the stored surface polygon (part kind 2) less the owner kit's `wall_inset` when the stored `walled` is 1 and `form` is not 2, as the stage subtracts it whenever the pre-pass `walled` is set, whether or not a wall run survives the water; a gate-only plan (`form` 2) stores its build ring as the surface and subtracts nothing. `PlanIndex::below` follows this rule.
- **Street pieces**: the stored parts of kind 5 at the moment named. **Street samples** as P6-08 8.
- **Edge midpoint** m_j of a quadrilateral (corners c_0..c_3) = (rnd(c_j.x + c_{j+1}.x, 2), rnd(c_j.y + c_{j+1}.y, 2)), j = 0..3, indices mod 4.
- **Within D** (D = a half-integer given as 2D = n, an integer): a point P is within D of a segment (A, B) when, with L2 = |B − A|² and t = (P − A)·(B − A): t ≤ 0 and 4|P − A|² ≤ n², or t ≥ L2 and 4|P − B|² ≤ n², or 0 < t < L2 and 4 cross(B − A, P − A)² ≤ n² L2. Within D of a polygon: of one of its sides. (P6-08's "near" is within 1.5, n = 3.)
- **Strictly inside** a plot or lot row: inside by the closed test of P6-08 10 (3) and not within 1.5 of its boundary.
- **Street-clear** (a quadrilateral Q): no sample of a laid street piece (kind 5, any use) lies strictly inside Q.
- **Dry at every metre** (a quadrilateral Q; R-3, L-B6): no integer metre point of closed Q is wet by `plan_wet` (open water or a river band of P6-08 6). This is the test the 3D track uses. The 2 m raster alone let 1 m points of plots and lots lie on water.
- **fill(C)** of a footprint about C: area2 = Σ_{k=0..15} cross(V_k − C, V_{k+1} − C) (never negative: the footprint is star-shaped and k runs clockwise); fill = area2 × 1,000,000 div (6284 × R_s²), or 1000 when R_s = 0. A full 16-gon at R_s has fill 974; the critic's "under half the nominal disc" is fill < 500 on this measure up to the polygon's 2.6% shortfall.

## 3. Fronting (rule 1) [B]

**Definition.** A quadrilateral Q (a plot or a lot row) **fronts** a street piece L of width w when some sample q of L is within (w + 2 × `front_m`)/2 of Q's boundary (2, n = w + 2 `front_m`) and Q is street-clear. Q **fronts the square** when Q is not the square and the two quadrilaterals are within `front_m` of each other: some corner of Q is within `front_m` (n = 2 `front_m`) of a side of the square, or some corner of the square is within `front_m` of a side of Q. (Two disjoint convex quadrilaterals reach their least distance at a vertex of one against a side of the other, so the test is exact.) The library's `plan_fronts_line` tests the distance only; the street-clear half is the caller's (slot fit, `plan_plot_reach`).

**Fronting by class.** With M = {11 seat, 12 temple, 13 guild house} ([C]: also 27 old seat; as built (R-6), 30 great building, 31 governing house and 32 guild hall are **not** in M and front as any other surface plot, like the 6 m plot of the last resort of 10.12):

| Plot | It fronts when |
|---|---|
| surface plot of a use in M | it fronts a main street (use 1) or the square, or it is the end of an **access lane** (5.3) whose far end is a main-street sample or lies within 1.5 of the square |
| surface plot of any other use but 10 and 16 | it fronts a street of use 1, 2, 3, 5 or 6 ([C] or 7, an arc), or the square |
| below plot (any use) | it is the end of a tunnel chain (5.4) that reaches C |
| lot row | it fronts the street named by its `ref` (7, R-7) |

The square (10) and the burial ground (16) are exempt from fronting: the square is where streets meet, and the burial ground stands at or beside its tomb's cell (5.6). The burial ground is **not** exempt from invariant 10: no street, lane or tunnel crosses it (L-B1). It gets an access lane when one is valid (5.3); that is reported, not bound.

A **direct** fronting is one by a street piece or the square that is not the plot's own access lane. A plot's own access lane (use 6 with `ref` its seq) is lane access, never direct, whatever the plot's use (L-B3); another plot's access lane may front a plot outside M directly. Both counters are computed on the stored parts with `plan_plot_reach` (the reader's function): `plans.landmarks_by_access` counts placed plots of uses 11 to 15 ([C] and 24 to 32) that front only by their own access lane; `plans.landmarks_unreached` counts placed plots of uses 11 to 15 and 17 to 23 ([C] and 24 to 32) that do not front at all (0 by construction; a hard target).

## 4. Footprint quality (rule 6) [B]

### 4.1 Recentring (runs after P6-08 7.1)

C0 = the centre of P6-08 7.1. Compute 7.2 and 7.3 at C0 and **f0** = fill(C0). When `sliver_permille` = 0, or f0 ≥ `sliver_permille`, or the plan is empty, C = C0 and nothing else changes. Otherwise:

1. Candidates, in order: C0 (index 0), then the points off(r, k) about the plan origin O = (0, 0) (the anchor cell's centre, the origin of C0) for r = `centre_step_m`, 2 × `centre_step_m`, ..., while r ≤ `centre_max_m`, and for each r, k = 0..15. A point equal to C0 is skipped.
2. A candidate P (≠ C0) is **eligible** when it is dry, inside the map and allowed for s (P6-08 6), and, with 7.2 and 7.3 computed at P (entries, axis, rays, spikes and guard all from P), the point (0, 0) is inside the footprint about P or near its boundary (P6-08 2). The anchor cell's centre always stays in its own town.
3. C = the eligible candidate with the largest fill, by a strict comparison in candidate order (so C0 and then the smaller index win every tie). C ≠ C0 adds 1 to `plans.recentred`. Everything that 7.2 and 7.3 write (C, gates, k0, the build ring, rays, spikes, the cut-ray count) is saved and restored between candidates.

The anchor rule of step 2 binds every plan that the ladder of 10.16 (r5) leaves at step 0; a plan the ladder moves may leave its anchor outside and is then joined to it by a link (10.16.4).

The jitter draws j_k are keyed by (s, k) (P6-08 7.3) and do not depend on C, so a candidate costs no draw. The separation filter of P6-08 6 tests other plans t with D_st < 2 × (Rcap_s + 48) + `gap_m`; it becomes 2 × (Rcap_s + max(48, `centre_max_m`)) + `gap_m` ([C] r5: 2 × (Rcap_s + max(48, `centre_max_m`, `sliver_move_max_m`)) + `gap_m`, 10.16.2). The wider filter only adds plans that cannot bind any point within Rcap_s + 48 of O_s, so it changes no result for a plan that is not recentred.

**What moves.** Only plans with f0 < `sliver_permille`: their C, axis, rays, and every part built from them. The anchor, R_s, walled, kit, owner kit, year, decay, stone, clearing and `layout_seed` never move. P6-08 invariant 6 (across) still holds, since it bounds r_k, not C.

### 4.2 Field gates off the shore

P6-08 8.1 (L-P19) tests the point C + off(b_k + 16, k). The 16 becomes the tuning field `gate_shore_m` (range 16 to 64, absent 16, shipped 32). The point test is made at C + off(b_k + `gate_shore_m`, k); when `gate_shore_m` > 16 the test also requires every sample of the segment (W_k, C + off(b_k + `gate_shore_m`, k)) to be not open water (R-8). A given 16 equals the absent field, which is the 0.54.0 point test. This applies to every kit: a field gate onto a shore is wrong for all peoples. It can remove or move field gates and their main streets in any plan with a shore near its ring.

## 5. Plots on streets (rule 1) [B]

### 5.1 Order within a plan (replaces P6-08 5.5)

7.1, **4.1**, 7.2, 7.3, 7.4, 8 (build ring; field gates 8.1 with **4.2**; walls; gates), 9.1 main streets, 9.2 ring, 9.3 splitting at open water for main and ring streets, raster marking 10 (1) and (2), 11.1 square, **6.1 square floor**, 11.2 landmarks as **5.2** (with access lanes 5.3 and tunnels 5.4 laid at each placement, the burial ground by **5.6**), **6.2 civic plots**, 9.2 grid with 9.3 splitting, 9.4 lanes, **7 lots**, then the stored **bridges**, 12 districts, 13 row values, quays and landings. [C] inserts its steps into this order as 10.0 states.

The raster marks of bridges are made as in 0.54.0, from the streets of 9.1 to 9.3 and the grid. The stored bridge parts are computed last from the final street pieces, because 5.2 stage 3 may cut a main street (5.5). With no cut, every bridge part equals 0.54.0's, in the same order.

### 5.2 Landmark search (replaces the stages of P6-08 11.2 when `frontage` = 1)

The landmark list and its order are P6-08 11.2's, extended by [C] 10.7. The burial ground is placed by 5.6. For each other landmark, with a its side, the **sizes** are a, (3a div 4) div 2 × 2, (a div 2) div 2 × 2, each kept only if ≥ 6. Stages, first success wins:

1. **Frontage slots** (5.2.1) at each size in turn: at one size, every fitting frontage slot is a candidate, and the one first by the use's keys (5.2.2) is placed. Surface plots only.
2. **Ray slots**: P6-08 11.2 stages 1 and 2 (slots ρ ∈ (`slot_1`, `slot_2`, `slot_3`), then the wide search when `landmark_search` = 1), size by size, keys as P6-08, with one more acceptance condition: the first fitting slot in key order is taken only if (a) as a surface plot it already fronts by 3, or (b) as a surface plot an access lane is found for it (5.3), or (c) as a below plot a tunnel is found (5.4). A slot failing (a) to (c) is skipped and the search goes on in key order. A slot with corners not all built is a below plot only for a kit with `above` < 1000 and `tunnel` > 0; otherwise its corners must be built.
3. **Seat only, at the square's slot**: P6-08 11.2 stage 3, then 5.5. It removes the square only when the square stands at C with axis k0; a floor square placed elsewhere by 6.1 stays.

Still none: unplaced (`plans.landmarks_unplaced`, as P6-08).

A slot **fits** at side a when its corners are built (surface) or inside the footprint (below), every raster point in it is free (P6-08 10), it is street-clear (2), and it is dry at every metre (2, R-3). The street-clear test closes the gap between a 2 m raster and a 2 m lane, so no stored street sample can lie strictly inside any plot. With `frontage` 0 the slot test, the stages and the keys are P6-08's, unchanged, and 5.5 does not apply; a tunnel kit's below plot still gets its tunnel at placement when one is found (5.4, R-10).

#### 5.2.1 Frontage slots

Generated in this order; the **candidate index** is the position in it.

- **Square front** (only when a square is placed): with a_q the placed square's axis (k0 for a square at C; the street's bearing for a square of 6.1 step (ii); R-1), for side j = 0..3, outward direction s_j = a_q + 4j, and offsets τ = 0, +`front_step_m`, −`front_step_m`, +2 `front_step_m`, −2 `front_step_m`, ... while |τ| ≤ max(0, (sq_p − a) div 2), sq_p the placed square's side: centre S = C_q + off(sq_p div 2 + 1 + a div 2, s_j) + off(τ, s_j + 4), axis a_q. C_q is the square's centre (C, or the centre found by 6.1).
- **Street front**: for each street piece L in seq order whose use is allowed (below), with samples q_0..q_m (m ≥ 4) and width w: for t = 0, `front_step_m`, 2 `front_step_m`, ... ≤ m: d = bearing(q_{min(t + 2, m)} − q_{max(t − 2, 0)}) (zero vector: skip t); for σ = +4 then −4: S = q_t + off(e, d + σ) with **e** = (w + 1) div 2 + 1 + a div 2; axis d.

A frontage slot is a candidate only if it fits and fronts by 3 (the street piece or the square it was made from; a square-front slot must front the square).

Allowed street pieces: for uses in M, main streets (use 1) only; for every other use, uses 1 (main) and 2 (ring). Quay leads are never allowed. (Grid streets and lanes are laid after plots, P6-08 L-P15, so they are not yet there.)

#### 5.2.2 Keys

For frontage slots, the keys of P6-08 11.2 with ρ replaced by |S − C|² (and −ρ by −|S − C|²) and k by β = bearing(S − C) (0 when S = C), then the candidate index:

| Use | Keys |
|---|---|
| 11 seat | −h(S), \|S − C\|², index |
| 12 temple | \|S − C\|², index |
| 13 guild | min over entry gates of dist16(β, k_g) (8 without), \|S − C\|², index |
| 14 order | min dist16(β, k_g) (8 without), −\|S − C\|², index |
| 15 library | −\|S − C\|², index |
| 17 to 32 | 6.2, 10.7 and (r4) 10.14 |

### 5.3 Access lanes

For a placed surface plot P that needs one (5.2 stage 2 (b), 6.1, 6.2, or the burial ground, whatever `frontage` is): **targets** are the samples of the allowed street pieces (5.2.1; for the burial ground and civic plots uses 1 and 2), in the order the pieces are listed, and, when a square is placed, the samples of the square's four sides (P6-08 8, closed ring c_0..c_3, c_0) with piece seq 0. Pairs (j, q) of an edge midpoint m_j of P and a target sample q with 0 < |m_j − q|² ≤ `access_max_m`² (a pair of length 0 is none, R-11), sorted by (|m_j − q|², j, piece seq, sample index). The first pair whose segment (m_j, q) is **valid** gives the lane: every sample of it is built, not wet, on no reserved cell, and strictly inside no plot. P itself is an obstacle too: the lane starts on P's edge and may not pass strictly inside P (R-4). The square is excluded only for its boundary samples, which the lane may end on (strict test, n = 3). No valid pair: no lane (and for 5.2 stage 2 the slot is skipped).

The lane is a street piece: kind 5, **use 6** (access), points (m_j, q), width max(2, `street`(F) − 2), race F_s, **ref = the seq of the plot it serves** (resolved when the parts are assembled). Its samples are marked on the raster at once (P6-08 10 (1)). An access lane is not a laid street for 9.4's meeting test (it is shorter than a lane's minimum) and has no bridge (it is dry). In invariant 5 it is tested like a grid street or a lane, since it ends on its plot's edge.

### 5.4 Tunnels

For a placed below plot P: **targets** are C (index 0) and the samples of the tunnel parts already laid in this plan (in part order, then sample order). Pairs (j, q) of an edge midpoint m_j and a target, sorted by (|m_j − q|², j, target index). The first pair whose segment (m_j, q) is **valid**: every sample is inside the footprint or near its boundary, not open water, and strictly inside no other below plot. The footprint is star-shaped about C and m_j lies in it, so the segment to C fails only by water or another hall.

The tunnel is kind **11**, use 1 (hall tunnel), points (m_j, q), width `tunnel`(F) m, race F_s, ref = the seq of the plot it serves. Tunnels are not marked on the raster: they lie below the surface and may pass under streets, lots and surface plots. A below plot's **tunnel chain** follows tunnels from its own to the target's tunnel and so on; it ends at C by construction (each tunnel ends at C or on an earlier tunnel). Tunnels are laid at placement with `frontage` 0 too (R-10); there they do not bind invariants 11 and 14.

### 5.5 A seat on the square's slot cuts the main streets

When 5.2 stage 3 places the seat on the square's slot (`frontage` 1): every stored main street (use 1) is cut at the seat; other street uses are not cut (L-B2). With samples q_0..q_m, let i be the first index with q_i inside the closed plot; if there is one, the street's points become its vertices whose sample index is < i − 1, then q_{i − 1} (equal consecutive points kept once; a piece of fewer than two distinct points is dropped, and a cut at i = 0 drops the piece). The raster marks of the removed samples stay (a cleared strip in front of the seat). The street sample buckets are rebuilt. Then, when `square_floor_<kind>` ≥ 6, the square is placed again by 6.1 steps (ii) to (iv) (not at C); a failure there counts in `plans.floor_missed`. If stage 3 fails, the square is restored at its old index with its old size and re-marked.

A cut main street ends next to the seat, so the seat fronts it (its last sample is within 1.5 of the plot). P6-08's exemption of a seat on the square's slot from invariant 5 is withdrawn. A ring street may in principle still cross a seat placed at C; no such case occurred in the 200 measured worlds, where invariant 10 held. A burial ground's access lane laid before the cut may end on a removed sample; the burial ground stays exempt from fronting and nothing counts it.

### 5.6 The burial ground (replaces its placement in P6-08 11.2 when `frontage` = 1)

The burial ground (use 16, side 16) is first tried on its tomb's reserved cell, as P6-08 11.2. It is placed there only when its corners are built, it is street-clear, it is dry at every metre (R-3), it holds no other plot's raster point, and no bridge part of the streets laid so far has a sample strictly inside it (bridges count as streets for it, since it has no raster test and a bridge chord may leave its street's samples; R-6). Otherwise it moves by off(r, k) for r = 2, 4, ..., 16 and k = 0..15 (r first) to the first place that passes the same tests (R-2; the 16 is a constant, not a tuning field). None: unplaced, counted in `plans.landmarks_unplaced`. Target: at most 5% of the burial grounds due, pooled (L-B1). With `frontage` 0 the P6-08 rule applies.

The reserved cell of a burial ground is its own tomb's cell (its plot's `ref`), not every tomb of the settlement: a caster's tomb may lie at its tower.

## 6. A floor for plain towns (rule 2) [B]

### 6.1 The square floor (after P6-08 11.1)

Applies when `square_floor_<kind>` ≥ 6 and no square is placed after 11.1 (or after 5.5 removed it). Sizes: a0 = max(sq, `square_floor_<kind>`) with sq the nominal side of 11.1 (0 when the kit has none), then (3 a0 div 4) div 2 × 2 and (a0 div 2) div 2 × 2 while ≥ `square_floor_<kind>` div 2 and ≥ 6, then 6 if not already listed. Steps, first success at any size wins (sizes in order within each step):

- (i) at C, axis k0, the square test of P6-08 11.1 (skipped after 5.5);
- (ii) frontage slots of main streets (5.2.1, street front only, use as M), slot fit of 5.2, keys (|S − C|², index);
- (iii) the wide-search slots of P6-08 11.2 (ρ ∈ 100..900 by 50, 16 rays), slot fit, keys (|S − C|², k), with an access lane to a main street (5.3);
- (iv) last resort, side 6 only: every raster point p in (j, i) order as a centre with axis k0, slot fit, keys (|p − C|², raster order), with an access lane to a main street.

A floor square is a surface plot of use 10, race F_s, ref 0, in [B] for every kit; a square below with a tunnel is [C] (10.2). None found: `plans.floor_missed` += 1. A floor square is placed for ruins too: the plan is the last standing year's (P6-08 2). The misses at the shipped values are dwarven fortresses (their court is too small for a surface square: L-B7, L-B11), sliver plans of radius 18 to 27 m where step (iv) finds no room, and goblin towns too narrow for it.

### 6.2 Civic plots (after the landmarks)

n_c = min(`civic_<kind>`, the number of non-zero entries of the founder kit's `civic_1`..`civic_6`); the uses are the first n_c non-zero entries in kit order. For each, the use u = `civic_i`(F_s), side a = the tuning size of u (13). With `frontage` 1 the search is 5.2 stages 1 and 2 (frontage slots on uses 1 and 2 and the square; then ray slots with an access lane or, for a kit with below plots, a tunnel). With `frontage` 0 only the ray slots of P6-08 stages 1 and 2 with P6-08's slot test are used, keyed by the ray keys below. Keys of frontage slots:

| Use | Word | Keys |
|---|---|---|
| 17 | market | (0 square front, else 1), \|S − C\|², index |
| 18 | hall | (0 square front, else 1), −h(S), index |
| 19 | inn | min dist16(β, k_g) over entry gates (8 without), −\|S − C\|², index |
| 20 | well | (0 square front, else 1), \|S − C\|², index |
| 21 | smithy | min dist16(β, k_g) (8 without), −\|S − C\|², index |
| 22 | granary | −\|S − C\|², index |
| 23 | wayshrine | min dist16(β, k_g) (8 without), −\|S − C\|², index |

Ray slots use the keys of the use's row with ρ for |S − C|², k for β and 1 for "square front", then k. Race F_s (the founder built the town), ref 0. Not placed: `plans.civic_unplaced` += 1.

**A ruin keeps** everything of its plan year: the square, civic plots, landmarks, lots, tunnels. The decay class and ending tell the runtime and the drawing (8.3) how much stands.

## 7. House lots (rule 3) [B]

**Grain.** A **lot row** is a run of up to `lot_run_max` equal lots along one straight chord of one street, on one side, stored as one part: kind **12**, a quadrilateral (front start, front end, back end, back start), `use` = the number of lots n (1..`lot_run_max`), width 0, `ref` = the seq of the street piece, race = the district race at the front midpoint (below). Lot i of n (i = 0..n − 1) is the quadrilateral whose front runs from rnd-interpolation at i/n to (i + 1)/n of the front edge (points 0 to 1), and whose back likewise of the back edge (points 3 to 2) (`lot_quads`). One row costs about 25 bytes; a lot each would cost about four times as much.

**Rule.** The founder kit's `lot_w` = 0: no lots. Else, after 9.4 (and [C] 10.3), for each street piece in seq order of use 1, 2, 3 or 5 ([C] or 7) (not quay leads, not access lanes; a closed ring street is taken as a polyline), width w, with `lot_w` and `lot_d` of the founder kit ([C] varied per chord side by 10.11):

1. **Chords**: with vertices P_0..P_n, skip zero-length segments; a chord is a maximal run of consecutive segments of equal bearing, from its first vertex A to its last B. d = bearing(B − A), L = isqrt(|B − A|²), n_s = L div `lot_w`; skip when n_s = 0.
2. For σ = +4 (right of A→B) then −4, and l = 0..n_s − 1: F_l = A + (rnd((B − A)_x × l × `lot_w`, L), rnd((B − A)_y × l × `lot_w`, L)); e = (w + 1) div 2 + 1; lot l = (F_l + off(e, d + σ), F_{l+1} + off(e, d + σ), F_{l+1} + off(e + `lot_d`, d + σ), F_l + off(e + `lot_d`, d + σ)).
3. Lot l **fits** when the quadrilateral Q_l from the first lot of the row it would join to lot l is acceptable (R-5): with the current run starting at l_0 and holding k lots, the row start is r_s = l_0 + (k div `lot_run_max`) × `lot_run_max` (r_s = l for a new run), and Q_l = (F_{r_s} + off(e, d + σ), F_{l+1} + off(e, d + σ), F_{l+1} + off(e + `lot_d`, d + σ), F_{r_s} + off(e + `lot_d`, d + σ)). Q_l is acceptable when its four corners are built, it is street-clear, every raster point in it (closed test, orientation from its first three corners) is inside, dry, on no reserved cell, unmarked, and owned by no plot or by the current run only, it is dry at every metre (R-3), and it fronts its street piece by 3 (R-7: a chord of equal D16 bearing may bend away from the street, as a ring street's kink of about 6 m did). The stored row is tested this way because it is not exactly the union of its lots (rnd).
4. Each maximal run of consecutive fitting lots l..l' gives rows of at most `lot_run_max` lots, from l upward. A row's points are F_{r_s} + off(e, d + σ), F_{l'' + 1} + off(e, d + σ), F_{l'' + 1} + off(e + `lot_d`, d + σ), F_{r_s} + off(e + `lot_d`, d + σ) for its first lot r_s and last lot l''. Q_l is marked with the run's owner id (one fresh id per maximal run) as each lot is accepted, so the next lot of the run may share its edge and nothing later may overlap it.

**District race** at point P: F_s when the plan has n = 0 sectors (P6-08 12) or P is inside the core polygon K; else the race of sector j = ((bearing(P − C) − k0) mod 16) div (16 div n) of the largest-remainder sector assignment of P6-08 12 (the same assignment as the districts). The front midpoint is (rnd(front start + front end, 2)).

Lots are placed for ruins too (they are foundations under decay). They never cross a wall (wall samples are marked), a plot, a gate's street, a lane or water.

**Shipped values** (12): elf 8 × 12, goblin 4 × 6, orc 6 × 10, human 6 × 12 (`lot_w` × `lot_d`, calibrated), dwarf 8 × 10, faerie none. The dwarf kit ships `lot_w` 8, but no dwarf plan had a lot row in any measured world (the critic's 121 plans on seeds 0 to 11; the validation census of 200 worlds).

**Why no dwarf plan has a lot row (traced for r3; no defect).** It is geometry, not code. `Builder::lots` (`plans_access.cpp`) tests every corner of a lot with `built()`, which is `inside_star(C, W, p)`, the build ring of P6-08 8. For the dwarf kit (`above` 300, `wall_inset` 4, walled) the build ring is b_k = (r_k × 300 div 1000) div 2 × 2 − 4: about 5 to 13 m for a fortress (R_s = 27 to 50 m) and up to about 21 m for a town. The dwarf kit has `ring` 0, `grid` 0 and `lanes` 0, so its only street pieces are the main streets from the gates on that ring to C, each about b_k long and running into the square. A lot's back corners lie e + `lot_d` = (6 + 1) div 2 + 1 + 10 = **14 m** from the street's centre line, so at any distance t from C along a radial street they lie at least 14 m from C, outside a court of radius 5 to 21 m except right at C, where the square, the civic plots and the street marks already hold the raster. So no lot passes. [C] keeps rule 7 for the surface unchanged (a court made larger by 10.2 (a) may now take a few) and gives dwarves their dwellings below ground along galleries (10.10).

## 8. Drawing (rule 7) [B]

`render --plan`, `render --composite map --plans` and the 2D viewer keep one table in `plan_index.hpp` (P6-08 17, 21). Additions and changes, in drawing order: footprint, surface, districts, lot rows, streets (with access lanes), bridges, walls, gates, plots, tunnels, quays, landings.

### 8.1 New parts

| Part | Drawing | Colour (constant) |
|---|---|---|
| lot row (12) | fill at 7/16 of its district race colour (`PLAN_LOT_FILL16`, times the decay's fill16/16); 1 px outline; dividers between its lots (`lot_quads`) as 1 px lines | race colour; outline (60, 50, 40) `PLAN_LOT_OUTLINE` |
| access lane (5, use 6) | as a street at its width | (90, 70, 50) `PLAN_ACCESS` |
| tunnel (11) | dashed: samples with (index div 3) mod 2 = 0, discs of radius width/2 | (70, 55, 95) `PLAN_TUNNEL` |
| below plot | no fill; outline 2 px in its use colour | use colour |
| district of use 6 (below) | no fill; outline dashed as tunnels | (70, 55, 95) `PLAN_BELOW` |
| district of use 8 (warren) | hatched only inside the surface polygon; outline elsewhere | (120, 130, 60) `PLAN_WARREN` |
| plots 17 to 23 | fill | market (200, 170, 90), hall (160, 90, 60), inn (170, 120, 80), well (70, 130, 190), smithy (80, 80, 90), granary (190, 160, 60), wayshrine (150, 150, 200) (`PLAN_PLOT_MARKET` to `PLAN_PLOT_WAYSHRINE`) |
| [C] arc (5, use 7) | as a street at its width | the street colour of 21 |
| [C] gallery (11, use 3) | as a tunnel (dashed, 8.1 row "tunnel"; [D] 8.5 thin) | (70, 55, 95) `PLAN_TUNNEL` |
| [C] below lot row (12 with a tunnel `ref`) | no fill; 1 px outline dashed as tunnels; dividers dashed | (70, 55, 95) `PLAN_BELOW` |
| [C] terrace (13) | 1 px line, dash 6 on 2 | (110, 130, 80) `PLAN_TERRACE` |
| [C] trunk ring (14) | each point a disc of diameter width | (60, 100, 40) `PLAN_TRUNK` |
| [C] tower (15) | fill | (40, 35, 30) `PLAN_TOWER` |
| [C] plots 24 to 30 | fill (below: outline as 8.1 "below plot") | shrine (160, 140, 200), sanctum (90, 60, 120), harbour house (90, 120, 150), old seat (110, 70, 70), mine head (120, 100, 70), chapter house (150, 110, 140), great building (130, 40, 40) (`PLAN_PLOT_SHRINE` to `PLAN_PLOT_GREAT`) |
| [C] r4 plots 31, 32 | fill (below: outline as 8.1 "below plot") | governing house (160, 70, 55) `PLAN_PLOT_GOV`, guild hall (175, 135, 70) `PLAN_PLOT_GUILD_HALL` |
| [C] r4 shop row (12 with `width` 1) | as a lot row (surface or below), but its outline 2 px | (200, 120, 40) `PLAN_SHOP` |

### 8.2 Legend

`plan_legend` gains, after `gate`, the rows `lot row`, `access lane`, `tunnel`, `hall below`, `below`. `plan_plot_legend` gains, after its P6-08 rows (seat, temple, guild house, order house, library, any other plot, square, burial ground), the rows `market`, `hall`, `inn`, `well`, `smithy`, `granary`, `wayshrine`. [C] adds to `plan_legend`, after `below`: `arc`, `gallery`, `lots below`, `terrace`, `trunk`, `tower`; and to `plan_plot_legend`, after `wayshrine`: `shrine`, `sanctum`, `harbour house`, `old seat`, `mine head`, `chapter house`, `great building`. [C] r4 adds to `plan_legend`, after `tower`: `shop row`; and to `plan_plot_legend`, after `great building`: `governing house`, `guild hall`. The [D] legend panel (8.5 (d)) shows `shop row` when a kind-12 part with `width` 1 exists.

### 8.3 Ruins by decay (replaces "decay ≥ 2 draws walls and plots at 10/16")

i is the sample index along the part (P6-08 8). `plan_decay_style(decay)` returns this table as `PlanDecayStyle` (16).

| decay | district and lot fills (fill16) | walls drawn where | streets | plots |
|---|---|---|---|---|
| 0 | as 21 (16) | every sample | as 21 | filled |
| 1 fresh | × 12/16 | (i div 6) mod 6 < 5 | as 21 | filled × 12/16 |
| 2 weathered | × 8/16 | (i div 6) mod 3 < 2 | × 12/16 | filled × 8/16, outline |
| 3 old | none; districts and lots 1 px outline | (i div 6) mod 2 < 1 | dotted: (i div 3) mod 2 = 0 | outline only, at full strength |
| 4 ancient | none; lots 1 px outline at 8/16 | (i div 6) mod 4 < 1 | none (bridges kept) | outline at 8/16 |

Strength s/16 blends the colour into the pixel below: c = (s × colour + (16 − s) × below) div 16. The viewer uses the same patterns in sample units, so they do not change with zoom.

### 8.4 Rivers inside a plan's box (L-B12)

The 16 m map cells that are river made lots seem to sit on water although no stored point is wet. Inside the plan box (P6-08 21), the background is the **bare composite map** of P6-05b (`render_composite_map_bare`): a river cell (water 1) is drawn as the land it lies on, with the hypsometric colour of its own elevation and its own hillshade. Every other cell, lakes and sea included, gets exactly the colour the map composite gives it. The only river in the picture is the plan's own band, `plan_river` outside open water, at its true half width (`derive.plans.river_hw_*`, the `plan_wet` test). The rule is integer only.

- `render --plan` passes the bare map to `render_plan` (its header states the rule; `plans_draw.cpp` is unchanged).
- The viewer, from `PLAN_ZOOM` with the Plans box on, cuts the map's river lines out of every visible plan box (clipped per segment) and draws each plan's channels of P6-08 6 that cross its box, clipped to the box, as `PLAN_RIVER` (40, 90, 170) bands of width 2 × hw with round ends, built at load from the elevation, water, river and flow-direction layers and the meta tuning. They are drawn with the map's rivers, below the routes and the plans. With `--raster-lines` the raster tiles keep their blue river cells (that option restores per-cell drawing by design).
- The reference's `draw_plan` already coloured its background by height and water and drew only the true band; no golden pins plan pixels or legend text.

### 8.5 Drawing polish [D]

All of 8.5 changes pictures only; no world byte, table or golden world hash moves. Colours stay in the one table of `plan_index.hpp`, read by `render --plan`, `render --composite map --plans` and the viewer.

**(a) Ruins of decay 1 and 2** (replaces those two rows of 8.3; rows 0, 3 and 4 unchanged; `PlanDecayStyle` needs no new field):

| decay | district and lot fills (fill16) | walls drawn where | streets | plots |
|---|---|---|---|---|
| 1 fresh | × 8/16 | (i div 6) mod 6 < 5 | street16 10 | filled × 10/16, outline |
| 2 weathered | × 4/16 | (i div 6) mod 3 < 2 | dotted ((i div 3) mod 2 = 0), street16 10 | filled × 6/16, outline |

**(b) Ruin mark.** A plan with decay ≥ 1 gets a cross centred at C, drawn last, at full strength, in pixels whatever the scale: the pixels (x, y) with |x − X_c| = |y − Y_c| ≤ 6 (X_c, Y_c the pixel of C), each widened to a disc of radius 1 px. Colour by `site_plan.ruin` (the ending): 1 sacked or 2 overrun `PLAN_RUIN_VIOLENT` (170, 40, 30); 3 plague or 4 famine `PLAN_RUIN_BLIGHT` (110, 130, 60); any other `PLAN_RUIN_LEFT` (110, 110, 110). The viewer draws the same cross with arms of 6 screen pixels and lines 2 screen pixels wide.

**(c) Thin tunnels.** Tunnels and galleries (kind 11) are drawn at samples i with (i div 3) mod 2 = 0 as discs of radius **1 px** whatever their `width` (was width/2 m). The viewer draws them as dashed lines 2 screen pixels wide with the same pattern in sample units. Below lot rows keep the 1 px dashed outline.

**(d) Legend panel in `render --plan`.** Rows: walk `plan_legend()` then `plan_plot_legend()` and keep each row whose thing occurs in the plan (a part of that kind and use; `hall below` when a below plot exists; `below` when a district of use 6 exists; `lot row` for a surface lot row, `lots below` for a below one); then one row `<race key> quarter` per distinct district race in the plan, in race id order, with that race's colour. Each row has a swatch: a filled 8 × 8 px box in the row's fill colour, or for a line row (streets, access lane, arc, tunnel, gallery, terrace, wall) a 2 px horizontal line across the box in its colour. Text: a 5 × 7 px font of lower-case ASCII letters, digits, space, apostrophe and hyphen, advance 6 px, held once in the library (`plan_font_5x7`, its bitmaps the engineer's; no golden pins them), colour (30, 30, 30). Layout, integer pixels: swatch of row i at (5, 5 + 10 i), its text at (16, 5 + 10 i); panel W = 20 + 6 × (longest word in characters), H = 6 + 10 × rows; panel drawn at (2, 2) with fill (250, 248, 240) blended at 13/16 over the picture and a 1 px outline `PLAN_LOT_OUTLINE`. When W > picture width div 2 or H > picture height − 4, the canvas is widened on the right by W + 4 px filled with (250, 248, 240), and the panel is drawn at (picture width + 2, 2). Option `--no-legend` omits it. The viewer keeps its key list (20), which already reads the same rows.

## 9. Audit advisories [B]

- **A1.** `plans_tuning_from_meta` runs `plans_order_problem` and `plans_values_problem` (and the new order check of 13) on the meta tuning, and a plans value out of range is flagged too; any failure makes PL6 return `meta differs`, before PL7 runs. No `std::clamp` sees `r_min` > `r_max`. (A generic meta error for an out-of-range plans value was a defect fixed in integration.)
- **A2.** `split_runs` returns the points unchanged when the line is closed and has fewer than two samples. It is reached by tests through the seam `plan_split_runs(points, closed, all_bad)` in `worldgen/derive/plans.hpp`; the stage does not call the seam.
- **A4.** E is read through one library function, `plans_end_year` (beside `plans_tuning_from_meta`). `PlanIndex::load` applies it to the meta key `history_end_year` (P6-05 L-K3); the stage applies it to the history span it holds (`history_params().span`, formatted as the same text). The end-year check is **PL0** (L-B4): it runs after PL0's kit check and before PL1, message `end year differs`. It cannot be reached from a world file, since the world reader refuses a file whose `history_end_year` differs from `param.history_span` before any plan check (R-9); that reader check is the guarantee, and PL0 stays as a guard.

None of the three changes a world byte.

# Part 2. Kit character [C]

## 10. Per-kit parts

Every [C] plot, lot row and tower is subject to the dry-at-every-metre test of 2 (R-3, L-B6), as the [B] ones are, and every [C] plot and lot row to fronting (3) and no-crossing (invariant 10). Every new kit and tuning field is optional; with all of them absent (fixture `p608c-055`, 25.6) each step below does nothing, with two exceptions that have no off switch (L-C7, audit A3): the extended landmarks of 10.7.2 (uses 24 to 28, placed at the default side 6 when the `*_m` fields are absent) and the below square of 10.2 (c). So with every field absent a plan equals 0.55.0's in every column but the new `site_plan` columns (which are 0) unless history gives it one of those landmarks or its floor square goes below (on the fixture's seed 0, two plans of 43: test reading C-9). This holds for the r4 fields too (10.2 (d), 10.7.5, 10.14, 10.15): with them absent there is no governing house, no guild hall, no shop row and `form` is 0. And for the r5 fields (10.16): with them absent every plan passes the sliver test, `sliver` is 0, no link is stored, and the plan equals the r4 plan as integrated.

### 10.0 Order within a plan [C] (replaces 5.1's list when `frontage` = 1; with `frontage` 0 the same [C] steps run at the same places within P6-08's order)

1. 7.1 centre, **4.1** recentring, 7.2 entries, 7.3 rays. (As built, integration notes 13: the plan radius of P6-08 5 is min(max(v, `r_min_<kind>`), `r_max_<kind>`), not `std::clamp`; identical wherever `r_min` ≤ `r_max`, and `r_max` otherwise, which only a hand-made tuning can give: the data check refuses it, hand grid `c21_gov_last_resort` uses it.)
2. **10.9** needle cap; then (r5) **10.16** sliver test and ladder (each candidate is evaluated through the frame of step 3 without storing parts or marking the raster; the chosen candidate's centre and rays feed step 3).
3. 7.4 footprint and core; 8 build ring with **10.2 (a)** court by population and **10.2 (b)** gate-only (r4: relief over the footprint) and **10.2 (d)** the plan's `form`; field gates 8.1 with 4.2; walls; gates.
4. 9.1 main streets with **10.6** L-streets, (r5) the **link** of 10.16.4 directly after the main street (and quay leads) of its gate; 9.2 ring; 9.3 (the link included).
5. Raster marking 10 (1) streets, (2) walls; then **10.5** towers, each tested (it needs the streets for street-clear) and, when stored, marked as a plot (10 (3)).
6. 11.1 square; 6.1 square floor with **10.2 (c)**.
7. 11.2 landmarks by 5.2 with the list of **10.7.2** and the seat bands of **10.7.3**; then **10.7.4** great building; then (r4) **10.7.5** governing house (with `frontage` 1 a governing building this step misses is left pending for step 13, not counted here: L-C16).
8. 6.2 civic plots; then (r4) **10.14** guild halls.
9. 9.2 grid with 9.3; 9.4 lanes; **10.3** arcs.
10. **10.10.1** galleries.
11. 7 surface lots with **10.11**; **10.10.2** below lots.
12. **10.4** trunk rings.
13. **10.12** dwelling floor, with the room rule of L-C16 for a pending governing building and a missing dwelling; then (r4) **10.15** shop rows (a mark on lot rows already stored; it moves no geometry and changes no parts order).
14. **10.8** loops; **10.1** terraces.
15. Stored bridges (5.1), 12 districts, 13 row values, quays and landings, **11** veil.

### 10.1 Elven terraces

Kit `terrace_mm` = T > 0. Levels L_j = h(C) + j × T for integers j. On each ray k with b_k > 0, walk r = 2, 4, ..., b_k with P_r = C + off(r, k), P_0 = C; ray k **crosses** level j at the smallest r where (h(P_{r−2}) − L_j) and (h(P_r) − L_j) differ in sign or h(P_r) = L_j; the crossing point is P_r. For each j, the rays that cross it form cyclic runs of consecutive rays; a run of at least 3 rays is a terrace part (kind 13) with its crossing points in ray order (all 16: a closed line, first point repeated). Parts in order of (|j|, j < 0 first, the run's first ray, where a full ring starts at ray 0); at most `terrace_max` parts. Use 1, width 0, ref = j, race F_s. j = 0 is skipped (C lies on level 0). Terraces cross streets, plots and lots freely: they are where the ground is cut and levelled. Applies to the founder kit's `terrace_mm`, standing or ruined. h is P6-08 6's height in true millimetres. A run is "consecutive" in ray order k = 0..15 cyclically; with a run's crossing points equal consecutive points are kept once, and a run left with fewer than 3 distinct points is dropped.

### 10.2 Dwarven holds: court by population, gate-only holds, squares below

A **below kit** is a founder kit with `above` < 1000 and `tunnel` > 0 (2). Shipped: dwarf and goblin.

**(a) Court by population.** Founder kit with `above` < 1000 and `court_m2k` > 0. With P the population of P6-08 7.1 step 2 (the one R0 is computed from):

```
Rc  = isqrt(P × court_m2k div 3142)                       // m; court_m2k = m² of court per 1000 people
a_s = clamp(Rc × 1000 div max(R_s, 1), above(F), court_max(F))   // per mille, < 1000 by the range of court_max
```

`above`(F) is replaced by a_s in P6-08 7.4 (the surface S_k) and 8 (the build ring b_k = (r_k × a_s div 1000) div 2 × 2, then − `wall_inset`(W_s) when walled). Whether the kit is a below kit still reads the kit's `above`. `court_m2k` = 0 (absent): a_s = `above`(F), the 0.55.0 rule. Example: a hold of 5,770 people with R_s = 50 and `court_m2k` 340: Rc = isqrt(5770 × 340 div 3142) = isqrt(624) = 24; a_s = clamp(24000 div 50, 300, 700) = 480, so b_k ≈ 0.48 r_k − 4 (0.55.0: 0.3 r_k − 4).

**(b) Gate-only holds** (mountain dwarves; r4 amended). Founder kit `gate_only_mm` > 0 and `above` < 1000, plan not empty: after (a), **relief** = max − min of h over C and the 16 footprint points V_k of 7.4 (after the needle cap of 10.9). r3 measured it over the build ring W_k, which (a) makes depend on population; r4 reads the whole claim, so the decision follows the ground the hold stands in and not the court size. When relief ≥ `gate_only_mm`, the plan is **gate-only**: b_k = min(b_k, `gate_only_m`) for every k (after the wall inset), W_k recomputed, the surface polygon is the build ring (points W_k), and no wall part is stored (`walled` keeps its pre-pass value: the gate is cut in rock, so the towers of 10.5 do not apply). Gates, main streets and the gate court lie within the small ring as P6-08 8 says; the square and every plot are then below plots joined by tunnels (c), and the dwellings are below lots (10.10). Counter `plans.gate_only` (plans made gate-only). Paul: a hold "could also just be all underground but the gate itself". A gate-only plan has, below and joined by tunnels, everything a hill plan has above: its square (c), civic plots (6.2), its seat, great building or governing house (10.7.4, 10.7.5), guild halls (10.14), shop rows along the galleries nearest the court (10.15) and dwellings in below lot rows (10.10); none of these needs a new rule, since each search already accepts a below slot with a tunnel for a below kit.

**Share and calibration** (Paul, 2026-12-19: most dwarves are mountain dwarves, about a quarter hill dwarves). The only field that decides it is `gate_only_mm`; `gate_only_m` sets the size of the gate court only. Target PC6: gate-only plans 65% to 85% of standing dwarven towns, cities and fortresses (founder kit dwarf, kinds 3 to 5), pooled. The value is set by the quantile rule of 10.13: shipped **38500** (L-C12; R_35 = 38,591 mm of 143 plans on seeds 0 to 19, kept when re-derived on seeds 0 to 37 in integration), which gives 71.6% and 69.6% on A and B, 70.6% pooled. There is **no quota per world** (Paul, 2026-12-19: no world is forced to have a hill hold): each plan is decided by its own relief, so a world with few dwarven places may hold only mountain plans or only hill plans; nothing forces a hill dwarf plan into a world that has none, nor a mountain plan. Steeper ground is gate-only. The world critic's 12 worlds held 62% (F1), within the spread of a small sample; the census closes it.

**(c) Squares and civic plots below** (L-B7, L-B11: 377 dwarven fortresses in 200 worlds, 346 standing, had no square, because the [B] floor square is a surface plot with an access lane and a dwarven court has no room for one). For a below kit with `frontage` 1, 6.1 runs its steps (i) to (iv) as [B] with one change in steps (iii) and (iv): a slot whose corners are not all built but are inside the footprint is accepted as a **below square** when it fits (5.2, below form) and a tunnel is found for it (5.4); a slot whose corners are all built still needs an access lane to a main street. Keys and order unchanged. A below square is a plot of use 10 whose corners are not all built; its tunnel is use 1 with ref the square's seq. It counts as a square for PB3, PC6 and invariant 13, and binds invariant 14 like any below plot. Civic plots need no change: 6.2 with `frontage` 1 already uses 5.2 stage 2 (c), a below ray slot with a tunnel. With `frontage` 0 nothing changes. Target PC6.

**(d) The plan's form: hill or mountain** (r4). `site_plan.form` (15.2) stores which kind of hold a plan is:

| `form` | Word | When |
|---|---|---|
| 0 | (none) | the founder kit's `gate_only_mm` is 0, or `above` ≥ 1000, or the plan is empty |
| 1 | `hill` | otherwise, and the plan is not gate-only: a court above ground sized by (a), walled by the P6-08 wall rule, halls below |
| 2 | `mountain` | otherwise, and the plan is gate-only by (b) |

It is set in 10.0 step 3 and changes no part. Shipped, only the dwarf kit has `gate_only_mm` > 0, so `form` > 0 exactly for dwarf-founded plans (any kind 2 to 5, standing or ruined; a ruin keeps the form of its plan year). The court by population (a) applies to every plan; on a form-2 plan the gate-only cap of (b) then overrides it, so in effect the court sizing shows on hill plans only. The report counts both (19), `plan_text` and the viewer's hover name them (16, 20), and `plans.gate_only` equals the number of form-2 plans (PL6).

### 10.3 Goblin warren arcs (fixes the spoked wheel)

Founder kit `arc` = α1 and `arc_2` = α2 (each 0 or 200..900; α2 > 0 needs α1 > 0 and α2 ≠ α1). For each non-zero α in the order (α1, α2), after 9.4 (and after the arcs of the earlier α):

1. **Spokes**: the rays k that carry a gate (8) or the first point P_0 of a kept lane (9.4), as a sorted set of distinct rays. Fewer than 2 spokes: no arcs for this α.
2. For each spoke k_a in ascending order, k_b = the next spoke in ascending order, wrapping to the first. When 1 ≤ (k_b − k_a) mod 16 ≤ 4: the arc's vertices are P_k = C + off((b_k × α div 1000) div 2 × 2, k) for k = k_a, k_a + 1, ..., k_b (mod 16), equal consecutive points kept once.
3. Sample the arc (P6-08 8). A sample is **valid** when it is built, dry and plot-clear (P6-08 9.4). Each maximal run of at least 4 consecutive valid samples is stored as one piece, built like a wall run (P6-08 8): its first sample, every vertex P_k whose sample index lies strictly inside the run, its last sample.
4. A piece is kind 5, **use 7 (arc)**, width max(2, `street`(F) − 2), ref 0, race F_s; the samples of the **stored** piece (P6-08 8 on its points, not the arc samples of step 3; R-2) are marked on the raster at once (P6-08 10 (1)), so the next arc and the lots see it.

Arcs are laid street pieces for lots (7) and fronting (3). They are not laid streets for 9.4 (lanes are laid before them) and have no bridge (they are dry). The kit stays a warren (`ring` 0) for 9.4. Laid at 10.0 step 9, they are inserted into the street list at the start of the grid streets, so the parts order of 14 holds (impl note 12). Shipped goblin: α1 600, α2 **350** (calibrated in integration, 10.13).

### 10.4 Faerie trunk rings

Founder kit `trunk_gap_m` = g > 0. Rings j = 1, 2, ... while j × g ≤ max b_k. Positions: for i = 0..15, A_i = C + off(j g, i); for j ≥ 3 also, between A_i and A_{i+1} (indices mod 16), the point (rnd(A_i.x + A_{i+1}.x, 2), rnd(A_i.y + A_{i+1}.y, 2)), giving 32 positions in angular order (A_0, mid_0, A_1, mid_1, ...); i' is the position's index, 0..15 or 0..31. A position p is **free for a trunk** when built(p), dry(p), its cell is not reserved, and every raster point q with 4|q − p|² ≤ `trunk_m`², and the raster point C + 2 × (rnd((p − C).x, 2), rnd((p − C).y, 2)), is unmarked and owned by no plot or lot row. It is **kept** when it is free and as_u64(draw(K_trunk, s, j, i', 0)) mod 1000 < `trunk_keep`, with K_trunk = stream_key(seed, "derive.plans.trunk") (stream **171**). Positions are tested in ring order, then position order; each kept position marks those raster points at once (P6-08 10 (1)), so a later position, ring or part avoids it. Each ring with a kept position is one part: kind 14, points the kept positions in order (a point list), use j, width `trunk_m`, ref 0, race F_s. Applies standing or ruined. Faeries have `lot_w` 0: they live in the trunks; each kept position is one **dwelling** (10.10). Shipped faerie `trunk_gap_m` **8** (L-C5, calibrated in integration; r4 had 10) and `trunk_keep` 700.

### 10.5 Wall towers

Owner kit (W_s: the owner built the walls) `tower_every` = n > 0, and the plan has wall parts:
- **Gate towers**: for each gate on ray k whose point G_k is within 1.5 of a stored wall sample: two towers centred at G_k ± off(half + `tower_m` div 2, k + 4), half as P6-08 8.2. Use 2, ref = the gate's seq.
- **Wall towers**: for k with (k − k0) mod n = 0, no gate on ray k, b_k > 0, and W_k a sample of a stored wall run: a tower centred at W_k. Use 1, ref = the wall part's seq.

A tower is a square of side `tower_m`, axis k, corners in plot order (P6-08 11.1 with h = `tower_m` div 2); kind 15, width 0, race W_s. A tower is **stored** (r4, L-C1: it is centred on its wall vertex and projects outward as real towers do; its corners need **not** lie inside the footprint) when every integer metre point of the closed tower is inside the map, it is dry at every metre (2), street-clear (2), no raster point in it that lies on the plan's raster is reserved or already owned by a plot or an earlier tower, and its centre is not within `tower_m` (n = 2 `tower_m`) of a stored gate part's segment other than its own gate. Wall marks do not block it: it stands on the wall. `wall_inset` is unchanged (the frame does not move). Where the wall stands 2 to 4 m inside the footprint (impl note 14), a tower of the shipped `tower_m` 6 reaches at most 1 m past it, far less than the separation `gap_m` of P6-08 6; no test against other plans is added. A raster point of the tower outside the plan's raster holds nothing of the plan and is tested only for dry and inside the map (the metre test above). When a stored tower is marked (10.0 step 5), only its raster points on the raster are marked. Towers are tested after the main and ring streets are laid and marked, and stored towers are marked on the raster as plots (10 (3)) with a fresh owner each (10.0 step 5), so the square, plots, grid, lanes, arcs and lots avoid them. Order: gates by ray, two towers each (+ then −), then wall towers by ray. A gate-only plan has no wall part and so no tower. A stored tower is an obstacle as a plot is (test reading C-1): the burial ground's search refuses a place on a tower (R-3, impl note 5), and an access lane (5.3) refuses a sample strictly inside a tower (impl note 6). Shipped: orc `tower_every` 2, human 4 (Paul, question 4 of 28); human walls are `wall_kind` 2 (stone), so every walled human plan qualifies.

### 10.6 Orc main streets that follow the grid

Founder kit `grid_main` = 1 and `grid` > 0: before the walk of P6-08 9.1, for each gate on ray k (point G_k), try an **L-street**. (DX[a], DY[a]) is direction a of P6-08's off table (off(r, a) = (rnd(r DX[a], 1024), rnd(r DY[a], 1024))), and dot_a = (C − G_k)·(DX[a], DY[a]). Of the list (k0, k0 + 4, k0 + 8, k0 + 12) (mod 16), a1 = the direction with the largest dot_a (ties to the earlier in the list); a2 = of (a1 + 4, a1 + 12), the one with the larger dot_a (ties to a1 + 4). L1 = plan_rnd(dot_{a1}, 1024), corner Q = G_k + off(L1, a1). The street's points are G_k, Q, C, with Q dropped when it equals G_k or C, and C dropped when it equals G_k (a street of one point is not stored, as 9.1). It is **taken** when every sample (8) is built and not open water (rivers are bridged by 9.3); else the walk of 9.1 runs as before. Width, use, ref and race as 9.1. Q − C is perpendicular to a1, so the second leg lies on the grid street through C in direction a2; the first leg runs parallel to the grid. a2 is recorded for the test PC1 only (no field stores it). Shipped orc `grid` changes from 24 to **30** (calibrated, 10.13): with 6 m grid streets and 10 m lots (e = 4), lots from both sides of a block fit only when g ≥ 2 × (4 + 10) + 2 = 30, so a 24 m block took one row (critic F4: "a single pair of lots in a corner").

### 10.7 Great buildings: what history gives, the seat by the square, and a floor

The world critic found 34 of 43 cities with no seat, temple or guild house (F2) and seats in far corners (F7). 10.7 adds every building history records at a settlement, moves the seat to the square, gives every city and hold without a seat one great building of its people, and (r4) every town without a seat one governing house.

#### 10.7.1 What history gives a plot

At 0.55.0 (P6-08 11.2) these rows give a plot: the realm whose capital is s (seat 11, when s is a ruin or the realm has not ended and owns s), sites of kind 6 (temple 12), 8 (guild house 13), 9 (order seat, order house 14) and 4 with `settlement` s (library 15), each in force at Y_s, and the first tomb of s's burial ground (16). The other sources, and what [C] does with them:

| Source (P6-08 11.2 names the tables) | [C] |
|---|---|
| site kind 3 mine, `settlement` s, in force at Y_s | **28 mine head** |
| site kind 5 shrine, `settlement` s, in force | **24 shrine** |
| site kind 7 sanctum (or refuge), `settlement` s, in force | **25 sanctum** |
| site kind 10 harbour of a gate of s (P6-08 7.2) | **26 harbour house** |
| a realm with `capital` = s that does not get the seat | **27 old seat** |
| relation `chapter` (a = faction of kind 2 guild or 3 order, b = s) in force at Y_s, whose faction's `seat` site is not at s | **29 chapter house** (at most `chapter_max` per plan) |
| site kinds 1 lair, 2 outpost | none: monster sites, not buildings of the town's people; they lie outside towns or in ruins after the plan year (P6-09) |
| site kind 4 with `settlement` 0 (wild tower), kinds 7 and 9 with `settlement` 0 (wild refuge, wild order seat) | none: not in a town |
| derived sites 11 to 16 but the burial ground (battlefield, barrow, grave, ruin, den) | none: outside towns or under them (P6-09) |
| relation `hidden_in` (a hidden cult in s) | none: hidden by nature; the runtime may put it in a lot |
| factions of kind 1 (cults) | none of their own: their shrines, temples and sanctums are sites above |

"In force at Y_s" for a site: `origin_year` ≤ Y_s and (`ended_year` is null or Y_s < `ended_year`); for a relation: `since` ≤ Y_s and (`until` is null or Y_s < `until`).

#### 10.7.2 The extended landmark list

The landmark list of P6-08 11.2 is extended, after the library, in this order (each row's instances in the order given):

| Use | Landmark | When | Side (m) | ref | race | Keys (frontage slots) |
|---|---|---|---|---|---|---|
| 24 | shrine | sites of kind 5, `settlement` s, in force at Y_s, ascending id | `shrine_m` | site | W_s | \|S − C\|², index |
| 25 | sanctum | sites of kind 7, `settlement` s, in force at Y_s, ascending id | `sanctum_m` | site | W_s | −\|S − C\|², index |
| 26 | harbour house | each harbour merged into an entry gate (P6-08 7.2), ascending site id | `harbour_m` | site | W_s | dist16(β, k_g of its gate), \|S − G_g\|², index |
| 27 | old seat | every civilization c, ascending id, with `capital` = s that does not get the seat (11.2): c ended at or before Y_s, or s is standing and c does not own it at Y_s; at most one (the smallest id) | (seat_kind[kind] × 3 div 4) div 2 × 2 | civ | race of c | band, −h(S), \|S − C\|², index |
| 28 | mine head | sites of kind 3, `settlement` s, in force at Y_s, ascending id | `mine_m` | site | W_s | dist16(β, k_m), −\|S − C\|², index |
| 29 | chapter house | chapter rows as 10.7.1, ascending faction id, at most `chapter_max` | `chapter_m` | faction | W_s | min over entry gates of dist16(β, k_g) (8 without), \|S − C\|², index |

k_m = bearing(centre of the mine's cell − (O_s + C)), 0 for a zero vector: the mine head faces its mine. A faction's `seat` (FA-03, FA-04) is its final house or seat site; a chapter row is skipped when that site's `settlement` is s (its house plot stands for it). Ray-slot keys (5.2 stage 2) are the row's keys with ρ for |S − C|², k for β, then k, as 6.2 says. Uses 24 to 26, 28 and 29 front any street or the square; 27 is in M (3); 30 is not (R-6). A below kit may place any of them below with a tunnel (5.2 stage 2 (c)). The mine head is how a mine is entered from its settlement: a mine belongs to its town or hold and stays attached to it (Paul, 2026-12-19). As built (impl note 8), "c ended at or before Y_s" reads `ended_year` ≤ Y_s and "owns it" reads the settlement's owner at Y_s; (impl note 9) a chapter row whose faction has no `seat` site is not skipped. With `frontage` 0 the list and the great building are placed by P6-08 11.2's stages 1 and 2, the 0.55.0 keys of uses 11 to 16 kept, with the band of 10.7.3 first for the seat when `seat_near_permille` > 0 (impl note 7).

#### 10.7.3 The seat by the square (critic F7)

Tuning `seat_near_permille` = n (0..1000, absent 0). For uses 11 (seat), 27 (old seat), 30 (great building) and (r4) 31 (governing house), every candidate gets a **band** placed first in its keys:

- band 0: a square-front slot (5.2.1);
- band 1: any other slot with |S − C|² × 10⁶ ≤ (n × R_s)²;
- band 2: otherwise.

So the seat takes a slot on the square when one fits, else a slot within n per mille of R_s from C, else the old keys. With n = 0 every slot has band 0 and the keys are 0.55.0's. Ray slots (5.2 stage 2) get band 1 or 2 by the same distance test. Stage 3 (the seat on the square's slot) is unchanged. Shipped n = 400.

#### 10.7.4 A great building in every city and hold (r4 amended)

Paul, 2026-12-19: "cities/holds would always have some kind of great building". The **governing building** of a plan is a placed plot of use 11 (seat) or 27 (old seat): where history gives a seat, the seat is the governing building and no second one is added. An old seat counts too: whoever holds the town now governs from the former capital's seat (open point 27c.1). Every other plan of a city or hold kind gets a great building, whatever other landmarks history gave it (r3 added one only when no plot of uses 11 to 15 or 24 to 29 was placed; that condition is withdrawn).

Tuning `great_<kind>` (0 or 1 per settlement kind, absent 0) and founder kit `great` = g (0..6, absent 0), `great_m` (6..48, absent 16). After the landmark list (11.2 and 10.7.2), a plan of a kind with `great_<kind>` = 1, with g > 0, on which **no plot of use 11 or 27 was placed**, gets one plot of **use 30, great building**: searched by the **governing search** of 10.7.6 at side `great_m`(F), ref = g, race F_s. Not placed: with `frontage` 1 it waits for the room rule of 10.12 (L-C16) and counts in `plans.great_missed` only if that fails too; with `frontage` 0 `plans.great_missed` += 1 at once. It applies to ruins too (a ruin keeps its last standing year's plan). A great building fronts as a plot not in M (R-6). The building is not tied to history: history adds landmarks to a town's ordinary fabric, it does not make the whole of it (Paul, 2026-12-19). The word comes from g (the words are Paul's of 2026-12-19, Q-P6-08c-2):

| g | word | shipped kit | `great_m` |
|---|---|---|---|
| 1 | keep | human | 20 |
| 2 | great hall | dwarf (mostly below) | 20 |
| 3 | high house | elf | 16 |
| 4 | moot tree | faerie | 12 |
| 5 | great burrow | goblin | 14 |
| 6 | chieftain's hall | orc | 20 |

Shipped `great_<kind>`: hamlet 0, village 0, town 0, city 1, fortress 1 (Q-P6-08c-1, answered: 28b). So no city and no hold is only houses. "Hold" in this text is a plan of kind 5 (fortress) of any founder kit.

#### 10.7.5 A governing house in every town (r4, new)

Paul, 2026-12-19: a town has "some larger building that is where the local ruler/council would meet. They don't have to be in the history for that to be true". Tuning `gov_<kind>` (0 or 1 per settlement kind, absent 0) and founder kit `gov_m` (6..48, absent 12; the data check refuses `gov_m` > `great_m`, so a governing house is never larger than its people's great building). After 10.7.4, a plan of a kind with `gov_<kind>` = 1 and `great_<kind>` = 0, with the founder kit's g = `great` > 0, on which **no plot of use 11 or 27 was placed**, gets one plot of **use 31, governing house**: searched by the governing search of 10.7.6 at side `gov_m`(F), ref = g, race F_s. Not placed: as the great building (with `frontage` 1 the room rule of 10.12 first, then `plans.gov_missed` += 1). It fronts as a plot not in M (R-6). Ruins keep theirs. A kind with both `great_<kind>` and `gov_<kind>` = 1 gets the great building only (impl note 18: one gate, `great` > 0 and no plot of use 11 or 27, for both). The word comes from g (the list the lead proposed when Paul asked for names for town governors' houses, Q-P6-08c-2):

| g | word (use 31) | shipped `gov_m` |
|---|---|---|
| 1 | reeve's hall | human 14 |
| 2 | thane's hall | dwarf 14 |
| 3 | warden's house | elf 12 |
| 4 | elder's bower | faerie 8 |
| 5 | boss's den | goblin 10 |
| 6 | war chief's lodge | orc 14 |

Shipped `gov_<kind>`: hamlet 0, village 0, **town 1**, city 0, fortress 0. **Villages get nothing new**: their [B] floor (a square and the first civic plot) stands, and the hall (18) is the first civic entry of four kits. The words of both tables (10.7.4, 10.7.5) are data words in the sense Paul gave them: they live in the library's word tables (`plan_great_word`, `plan_gov_word`, 16), keyed by the kit's `great` code, and change without touching a rule or a stored byte.

#### 10.7.6 The governing search (r4, new; used by 10.7.4 and 10.7.5)

At side a and the smaller sizes of 5.2 (a, (3a div 4) div 2 × 2, (a div 2) div 2 × 2, each kept only if ≥ 6), in this order, first success wins:

1. 5.2 stage 1 (frontage slots on main streets and the square, as a use in M) at each size, with the seat's keys and bands (10.7.3): band, −h(S), |S − C|², index.
2. 5.2 stage 2 (ray slots with the acceptance conditions (a) to (c)) at each size, same keys with ρ and k.
3. **Last resort**, side 6 only: every raster point p of the plan in (j, i) order as a centre with axis k0; the slot must fit (5.2: surface form, or for a below kit the below form); keys (band of p, |p − C|², raster order); the first slot in key order that fits **and** gets an access lane whose far end is a main-street sample or lies within 1.5 of the square (5.3, as for a use in M), or for a below slot a tunnel (5.4), is taken.

No stage 3 of 5.2 (the square's slot stays the square's). The great building and the governing house are placed before the civic plots (10.0 steps 7 and 8), so they get room first. The last resort is 6.1 step (iv) with the seat's bands; it costs a scan of the raster only for a plan that failed stages 1 and 2. As built: the last resort tests raster points inside the footprint, and takes a surface slot only with an access lane, even one that fronts a street directly (impl note 17, test reading C-27); it runs only with `frontage` 1 (C-26). With `frontage` 0 the great building and the governing house use P6-08 11.2's stages 1 and 2 and no last resort (impl note 16). A building this search misses with `frontage` 1 is pending and placed, if at all, by the room rule of 10.12 (L-C16).

### 10.8 Goblin warren loops

Founder kit `tunnel_loops` = 1 (and a below kit): after the dwelling floor (10.0 step 14), for each below plot P in placement order: the other below plots Q such that no loop joins P and Q yet and Q's hall tunnel (use 1) does not end on P's hall tunnel or P's on Q's; pairs (m_j of P, m_i of Q) with 0 < |m_j − m_i|² ≤ `access_max_m`² sorted by (|m_j − m_i|², Q's seq, j, i); the first valid one (5.4's validity, with P and Q excluded from the obstacle test) gives a tunnel of use 2 (loop), points (m_j, m_i), width `tunnel`(F), ref = P's seq, race F_s. At most one loop starts at each plot. A plan with fewer than three below plots gets no loop.

### 10.9 Needle cap (critic F5)

The 0.55.0 needles (goblin hold seed 4 settlement 34, about 12 m by 100 m) are plans whose spike trim was dropped by P6-08's guard (L-P16, a sliver between two waters keeps its length) and whose recentring found nothing better. Tuning `needle_permille` (0 or 1000..10000, absent 0) and `needle_floor_m` (4..64, absent 16). After 4.1 has fixed C and the rays, when `needle_permille` > 0, `sliver_permille` > 0 and fill(C) < `sliver_permille`:

```
m   = the 8th smallest of the 16 r_k (index 7 of the ascending list)
cap = (max(m × needle_permille div 1000, needle_floor_m)) div 2 × 2
r_k = min(r_k, cap) for every k;  V_k = C + off(r_k, k)
```

`plans.needle_capped` += 1 when some r_k changed. **L-C9**: when, after the cap, (0, 0) is neither inside the capped footprint nor near its boundary, the cap is undone for that plan (it keeps its uncapped rays) and `plans.needle_undone` += 1 instead (L-C10). As built (R-1), the undo applies whenever the capped footprint misses the anchor, whether or not the uncapped one held it (8 undos in 200 worlds). (r5) This is **step 0** of 10.16. Inside the ladder of 10.16 the cap is applied to a candidate on the same condition but never undone, and neither counter counts it. The cap runs before 7.4, so the core, the build ring and every later part follow the capped rays; entries, axis and gates of 7.2 are unchanged. A capped ray counts as cut (PN10) when r_k < Rk. Invariant 15 compares the fill before the cap with f0. Shipped 2500 and 16, so a needle becomes a compact plan at most 16 m or 2.5 lower medians in any direction.

### 10.10 Dwellings, galleries and lots below

**Dwellings** of a plan = the sum of the uses (lot counts) of its kind-12 parts + the number of points of its kind-14 parts. A **dwelling kit** is a founder kit with `lot_w` > 0 or `trunk_gap_m` > 0 (shipped: all six).

#### 10.10.1 Galleries

Founder kit `galleries` = n ∈ {0, 1, 2, 4, 8, 16} (absent 0), a below kit with `lot_w` > 0. w = 16 div n. For j = 0..n − 1:

1. Candidates o = 0..w − 1, ray k = k0 + j w + o (mod 16). Start A_k = W_k (the build ring point after 10.2), end E_k = C + off(e_k, k) with e_k = ((r_k − 2) div 2) × 2. Void when e_k ≤ b_k + `lot_w`(F).
2. Sample (A_k, E_k) (P6-08 8). The gallery runs from A_k to the last sample before the first sample that is outside the footprint and not near its boundary, or open water, or strictly inside a below plot; as built (R-4), that end steps back to the farthest good sample whose own segment from A_k (resampled) has only good samples. Its length L = isqrt(|end − A_k|²).
3. The candidate with the largest L wins (ties: the smaller o). It is stored when L ≥ `lot_w`(F): kind **11**, **use 3 (gallery)**, points (A_k, end), width `tunnel`(F), ref 0, race F_s.

A gallery opens from the court's edge (a door in the court's rock wall) and runs out under the claim. It is not marked on the raster: like a tunnel it lies below ground and may pass under the wall, streets and surface plots. Galleries on distinct rays from the build ring outward cannot cross.

#### 10.10.2 Lots below

After the surface lots (7), for each gallery in part order: rule 7 steps 1 to 4 on the gallery as one chord from A = its first point to B = its last, with e = (`tunnel`(F) + 1) div 2 + 1, the founder kit's `lot_w` and `lot_d` (varied by 10.11 with line key 4096 + the gallery's 0-based index), and this acceptance test in place of step 3's: Q_l is acceptable when its four corners are inside the footprint (Z = V); every raster point in Q_l (closed test) is inside, **not built** (outside the surface polygon), dry, on no reserved cell, unmarked, and owned by no plot or by the current run only; Q_l is dry at every metre (2) and street-clear (2); and it fronts the gallery by 3 (n = `tunnel` + 2 `front_m`). Rows are kind 12 with **ref = the gallery's seq**, use = lot count, race = the district race at the front midpoint (7). A **below lot row** is a kind-12 part whose ref is a kind-11 part. They are dwelling halls below ground (dwarves: halls in rows along the gallery). Shipped dwarf `galleries` 8 with lots 8 × 10, and (L-C17) goblin `galleries` **4** with lots 4 × 6 (r4 had 0: a full goblin court, 58/95, left no room for a dwelling; 8 gave the same coverage with larger tables, integration notes 11.2).

### 10.11 Lot sizes that vary (elves, humans)

Founder kit `lot_vary` = v (0..8, absent 0). For each line (a street piece, or a gallery), chord c (0-based, in chord order of rule 7 step 1) and side (index 0 for σ = +4, 1 for σ = −4), with the **line key** p = the 0-based position of the street piece among the kind-5 parts in the final parts order (14), or 4096 + the 0-based gallery index:

```
x   = as_u64(draw(K_lot, s, p, c, side))            K_lot = stream_key(seed, "derive.plans.lot")  (stream 172)
lw' = max(4, lot_w + (x mod (2v + 1)) − v)
ld' = max(4, lot_d + ((x div (2v + 1)) mod (2v + 1)) − v)
```

Rule 7 runs on that chord side with lw' and ld' (n_s = L div lw'). Rows of one run keep equal lots (`lot_quads` unchanged), so sizes vary between rows on different chords and sides, not within a row (no storage change; 27b point 8). With v = 0 no draw is made and lw' = `lot_w`, ld' = `lot_d`. The final parts order of kind 5 is fixed when step 7 runs (no street piece is added later). The line keys of streets and galleries are distinct only while a plan has fewer than 4096 street pieces (audit A2; the largest world seen, seed 3 at 2048, has 4,921 streets over 495 plans); beyond that the draws stay deterministic but correlated. Shipped elf 3 (lots 5 to 11 by 9 to 15 m), human 2 (4 to 8 by 10 to 14 m), others 0.

### 10.12 Dwelling floor (no town without dwellings)

Tuning `dwelling_floor` (0..1, absent 0, shipped 1). For a plan of kind 2 to 5 (any decay) of a dwelling kit whose dwellings are 0 after 10.4:

- (a) Founder `lot_w` > 0: sizes (lot_w, lot_d), then (max(4, (lot_w div 2) div 2 × 2), max(4, lot_d div 2)). For each size in turn, lines in order: street pieces of use 1, 2, 3, 5 or 7 in parts order, then galleries in part order. On a line with samples q_0..q_m (m ≥ 4) and width w, for t = 0, 2, 4, ... ≤ m: d = bearing(q_{min(t+2, m)} − q_{max(t−2, 0)}) (zero vector: skip t); for σ = +4 then −4: e = (w + 1) div 2 + 1, F_a = q_t + off(−(lw div 2), d), F_b = F_a + off(lw, d), Q = (F_a + off(e, d + σ), F_b + off(e, d + σ), F_b + off(e + ld, d + σ), F_a + off(e + ld, d + σ)). The first Q acceptable by rule 7 step 3 (street piece; Q itself as the row) or by 10.10.2 (gallery) is stored as a lot row of use 1 with ref the line. Stop at the first.
- (b) Else, founder `trunk_gap_m` > 0: rings j = 1, 2, ... while j g ≤ max b_k, positions as 10.4 tested for "free for a trunk" without the keep draw; the first ring with at least one free position is stored with all its free positions (kind 14, use j), marked as 10.4.
- Nothing found: the room rule below; then, if still nothing, `plans.dwelling_missed` += 1.

The floor lot row comes after every other lot row in the parts order; the floor trunk ring after every other trunk ring (14). Target PC12. A hold (kind 5) without a dwelling is allowed by PC12 (towns and cities) and counted in `dwelling_missed` (impl note 29). In (b), each free position stored is marked at once, so a later position of the same ring sees it (impl note 10).

**Room for the hard floors** (L-C13, L-C16; integration notes 11.2, readings R-6 to R-13). With `frontage` 1 only (R-10), for a plan that after the ordinary steps lacks (a) its governing building (a pending great building of 10.7.4 or governing house of 10.7.5) or (b) a dwelling: the plan gives room, one plot at a time, retrying the missing floor after each removal, the governing building before the dwelling when both miss. The ordinary dwelling attempt above runs first, so a dwelling that fits without removal is never displaced (R-11). The victim is the last placed (highest placement index) plot that may be removed, by class in this order:

1. local guild halls (use 32) (L-C13);
2. civic plots (17 to 23), down to one;
3. landmark plots other than seat (11), old seat (27), temple (12) and the square; removed landmarks count in `plans.unplaced` (R-9; no new meta key).

Never the square, the governing building, walls, gates or main streets. Classes 2 and 3 run only for kinds 3 to 5; a village (kind 2) gives up guild halls only (R-10). A plot may be removed only when no other plot's tunnel ends on its tunnel and no other plot fronts its access lane (R-7). A removal drops the plot, its access lanes and its tunnel and frees its raster cells; street marks of other parts stay, and the street sample index is rebuilt (R-8). Removals count in `civic_unplaced`, `guild_hall_unplaced` and `plans.unplaced`. If the governing building still misses, a **last resort** places it at side 6 m at the free dry point nearest the square's centre (the rounded midpoint of its corners 0 and 2, else C), in key order (squared distance, raster index) (R-12), that fronts any street, or by an access lane to a main or ring street, or (below) by a tunnel. A building that still misses counts in `great_missed` or `gov_missed`. Each loop ends, since each removal erases one plot and no plot the searches add between removals can be a victim (audit). In the reference the governing search of this rule reports stage 5 and its last resort stage 6 (R-13); the generator's grid lines keep their 0.56.0 meaning. Two checks the late steps need: a below plot placed after step 10 holds no gallery sample (invariant 19), and an access lane laid after step 11 crosses no lot row (invariant 10).

### 10.13 Calibration [C]

One round of at most three sweeps on seeds 0 to 37 at 1024, each sweep varying the fields below together; take the first value set that meets the targets named, in the listed order of preference; a miss after three sweeps goes to the lead with the numbers, not a fourth sweep.

| Field | Values tried (shipped first) | Targets |
|---|---|---|
| goblin `arc`, `arc_2` | (600, 850), (600, 350), (500, 0) | PC2, PC12 (goblin towns) |
| goblin `above` | 600, 700, 800 | PC12 (goblin), PC13 |
| faerie `trunk_gap_m`, tuning `trunk_keep` (r4, L-C5: the ring radii are j × `trunk_gap_m`) | (10, 700), (8, 700), (8, 850), (6, 850) | PC3 as restated by L-C5, PC12 (faerie) |
| elf `terrace_mm` | 2500, 2000 | PC8 |
| dwarf `court_m2k` | 340, 260, 420 | PC14 (hill plans) |
| dwarf `gate_only_mm` (r4) | by the quantile rule below | PC6 (gate-only 65% to 85%) |
| orc `grid` | 30, 32 | PC20, PC1 |

Every other field keeps the shipped value of 12 and 13. The four trunk value sets may take a fourth sweep of their own (L-C5); every other row keeps the limit of three.

**Quantile rule for `gate_only_mm`** (r4). Since 10.2 (b) reads the relief over C and V_k, it does not depend on `court_m2k`, and the two are set independently. (1) On seeds 0 to 37 at 1024, with every other field as shipped, the reference's census prints the relief of 10.2 (b) of every standing dwarf-founded plan of kind 3 to 5, sorted ascending, as R_0..R_{N−1}. (2) The shipped value is R_i with i = (N × 250) div 1000, rounded down to a multiple of 500 and clamped to 500..100000 (so about three quarters of those plans have relief ≥ it). (3) A sweep measures PC6 on seeds 0 to 37; when the share is below 65% the value rises by 500, above 85% it falls by 500, at most twice; a miss after that goes to the lead with the decile table, not a further step. (4) Validation then measures PC6 on A and B. The r3 values 12000, 8000 and 16000 are withdrawn; r3's shipped 12000 stays in the data until (2) replaces it.

**As run** (integration notes 5 and 11.2; L-C5, L-C12, L-C17). Four sweeps on seeds 0 to 37, the fields varied together:

| Sweep | Values | Outcome |
|---|---|---|
| s1 | as shipped at r4 | goblin towns with 12 dwellings 53.6%; a PC12 hard miss |
| s2 | goblin `arc_2` 350, `above` 700; faerie `trunk_gap_m` 8; orc `grid` 32 | goblin 92.2%, but hard misses of PC15 and PC22 |
| s3 | `arc_2` 850, `above` 700 | goblin 87.7%, the same hard misses |
| s4 | `arc_2` 350, `above` 600, `trunk_gap_m` 8, `grid` 30 | goblin 61.1%; PC15 and PC22 clean on seeds 0 to 37 |

Shipped: goblin `arc` 600 and `arc_2` **350**, goblin `above` **600** (700 met the goblin dwelling target but added hard misses in tiny plans: lead decision, L-C17), faerie `trunk_gap_m` **8** with `trunk_keep` 700, orc `grid` **30**, elf `terrace_mm` 2500, dwarf `court_m2k` 340, dwarf `gate_only_mm` **38500** (quantile rule (2) on seeds 0 to 19 gave R_35 = 38,591 mm of N = 143, share 76.2%, no step of (3); re-derived on seeds 0 to 37 in integration, L-C12, and kept). The goblin dwelling target was then met by a data change outside this table, goblin `galleries` 0 → **4** (L-C17: 99.8% of goblin towns at 12 or more dwellings on seeds 0 to 37 with 4, 99.9% with 8; 4 chosen because the plan tables grow less, median 178 KB against 197 KB).

### 10.14 Local guild halls (r4, new)

Paul, 2026-12-19: "Even small towns should have maybe a guild or two and some commerce/shops and things." A **guild hall** (use 32) is the hall of a local craft or trade guild. It is not a chapter of the six great guilds of history, which keep their own plots (13 guild house, 29 chapter house); no history row gives or reads it (Paul's decision of 2026-12-19 as the lead read it: local guilds are separate from the six great guilds). A guild hall fronts as a plot not in M; it gives way first when a hard floor needs room (10.12, L-C13). As built (impl note 24), n_g reads P of the pre-pass (for a ruin the census row of the plan year).

Founder kit `guild_halls` (0..1, absent 0). Tuning per settlement kind `guild_halls_<kind>` (0..4, absent 0) and `guild_halls_max_<kind>` (0..8, absent 0), `guild_hall_pop` (500..20000, absent 3000), `guild_hall_m` (6..48, absent 6). With P the population of P6-08 7.1 step 2 (no draw):

```
n_g = 0                                                                   when guild_halls(F) = 0
n_g = min(guild_halls_max_<kind>, guild_halls_<kind> + P div guild_hall_pop)   otherwise
```

After 6.2 (10.0 step 8), for i = 1..n_g in turn: one plot of use 32, side `guild_hall_m`, searched as a civic plot (6.2: with `frontage` 1, 5.2 stages 1 and 2, frontage slots on uses 1 and 2 and the square, then ray slots with an access lane or, for a below kit, a tunnel; with `frontage` 0, ray slots only), keys (0 square front, else 1), |S − C|², index (the market's keys; ray slots with ρ, k as 6.2 says), ref = i, race F_s. It fronts any street or the square (it is not in M). Not placed: `plans.guild_hall_unplaced` += 1 (one per hall). Ruins keep theirs.

Shipped: `guild_halls` 1 for dwarf, elf, goblin, human and orc, **0 for faeries** (they keep no craft guilds; their trade is the market glade of 10.15). `guild_halls_<kind>` hamlet 0, village 0, town 1, city 2, fortress 1; `guild_halls_max_<kind>` hamlet 0, village 0, town 2, city 4, fortress 2; `guild_hall_pop` 3000; `guild_hall_m` 10. So a town has 1 hall, 2 from 3,000 people; a city 2, 3 from 3,000 and 4 from 6,000; a hold 1 or 2. New order check (`plans_order`): `plans: guild_halls_<kind> is above guild_halls_max_<kind>`.

Dwarves: in a gate-only plan every guild hall is a below plot with a tunnel (the court has no room); in a hill plan a hall stands in the court when a frontage slot fits there, else below. Guild halls are placed after the civic plots and before the galleries (10.0 steps 8 and 10), so a gallery may be cut short by a hall below, as by a civic hall (10.10.1 step 2).

### 10.15 Shop rows (r4, new)

A **shop row** is a lot row (kind 12, surface or below) whose `width` is **1** (0 for an ordinary row; 14). Its lots are shops on the ground floor with the household above, so a shop row still counts its lots as dwellings (10.10). Storing the mark in `width`, which lot rows left at 0, adds no column, no part and no byte of geometry.

Founder kit `shops` (0..1, absent 0); tuning `shop_m` (0..200, absent 0) and `shops_<kind>` (0..8, absent 0). It applies to a plan when `shops`(F) = 1, `shop_m` > 0 and `shops_<kind>` ≥ 1; otherwise every lot row keeps `width` 0. C_q = the centre of the placed square, (rnd(c_0.x + c_2.x, 2), rnd(c_0.y + c_2.y, 2)) of its corners, when there is one (surface or below), else C. For a lot row, M = its front midpoint (7). After 10.12 (10.0 step 13):

1. **By place**: a lot row is a shop row when (s1) it is a surface row that fronts the square (3, `plan_fronts_square` at `front_m`), or (s2) its ref is a main street (use 1) or a gallery (kind 11, use 3) and |M − C_q|² ≤ `shop_m`².
2. **Floor**: with f = `shops_<kind>` and n_s the number of shop rows after step 1: when n_s < f, the plan's other lot rows are taken in the order (class: 0 when the ref is a main street or a gallery, 1 otherwise; |M − C_q|²; position among the plan's kind-12 parts in the parts order of 14), and marked one by one until n_s = f or none is left.
3. When n_s < f after step 2: `plans.shop_missed` += 1 (one per plan).

The order of 14 is final when step 2 runs (the floor row of 10.12 is already placed), so the position is defined. No draw. As built (impl note 23): C_q is the square's centre whether the square is surface or below; a below row is always class 0, and (s1) is tested for surface rows only; the floor row of 10.12 takes part in (s1), (s2) and the promotion like any other row; `shop_missed` is 0 or 1 per plan. A shop row is stored with `width` 1 (impl note 26 found it written as 0 in a first build, a fault `verify` could not see since it recomputes by the same path: audit A1). Shop rows are not tied to history (Paul, 2026-12-19: every town has some commerce). Dwarves: in a gate-only plan the shop rows are below lot rows along the galleries nearest the court, since only those lie within `shop_m` of a below square near C (s2); a hill plan may have surface shop rows too.

**Faeries: the market glade.** Faeries have no lots (`lot_w` 0) and ship `shops` 0. Their shop row equivalent is the market (17), which for faeries is a glade (21). The faerie civic order changes from well, hall, wayshrine, market to **well, market, hall, wayshrine** (`civic_1`..`civic_4` = 20, 17, 18, 23; data only, 12), so every faerie town (three civic plots) and city has a market, and a fortress (two) too. Faerie towns and cities get no guild hall (10.14).

Shipped: `shops` 1 for dwarf, elf, goblin, human and orc, 0 for faeries; `shop_m` 40; `shops_<kind>` hamlet 0, village 0, **town 1, city 3, fortress 1**. Villages get no shop rows (nothing new for villages, 10.7.5).

### 10.16 No sliver plans (r5, new)

Paul, 2026-12-19, on two sliver plans: "these need to be fixed". In 200 default worlds at 1024, eight plans are slivers (seed/settlement): 32/123, 40/67, 53/27, 85/21 (goblin towns), 58/132 (orc fortress), 108/96 (goblin fortress), 126/99 (goblin-built, orc-held fortress), 146/116 (dwarf hill hold). Each is needle-capped or two thin fans of 16 m, so walls, gates and main streets fill it; 53/27 is a line about 30 m long with fill 7 per mille, no square, no governing building and no dwelling (integration notes 11.1). The cause is the footprint of P6-08 7.3, which keeps whatever thin shape the rays leave; recentring (4.1, at most 80 m, anchor kept inside) and the needle cap (10.9) do not widen it. 10.16 tests every plan's footprint for room and, on a failure, finds room by a ladder of four steps. The lead's L-C19 (count slivers, at most 6 per 100 worlds) is withdrawn: PC12, PC15 and PC22 are hard for every plan.

#### 10.16.1 The sliver test

On a footprint V_0..V_15 about C (7.4) of a plan of kind `kind` and nominal radius R_s (P6-08 5):

```
fill   = fill(C)                                           // 2: per mille of the disc of R_s
across = min over k = 0..7 of isqrt(|V_k − V_{k+8}|²)      // the narrowest width through C, m
need   = min(sliver_across_<kind>, R_s)                    // m
passes = fill ≥ sliver_fill_permille  and  across ≥ need
```

The test reads the **footprint** (part kind 1, the claim) only, never the surface polygon or the build ring. A mountain hold (10.2 (b)) shows only its gate court, which is small by design; its square, halls and dwellings lie below, inside the footprint, which is what the test measures. So a gate-only hold with a full footprint passes, and the gate court cap of 10.2 (b), applied later, does not enter the test. The same holds for every below kit (`above` < 1000).

`need` is capped at R_s so that a full plan of any shipped kit passes: the smallest sum of opposite ray factors of a shipped kit is 1,460 per mille (orc, 750 + 750 − 2 × 20 jitter), above 1,000. An empty plan (P6-08 7.1) is not tested. With `sliver_fill_permille` 0 and every `sliver_across_<kind>` 0 every plan passes.

Both measures are functions of the stored footprint points, `radius` and the meta tuning, so a reader can test them without recomputing the plan (invariant 28). The library function `plan_sliver_test` (16) computes them.

#### 10.16.2 Candidates

The **candidate list** L of plan s (built once, only for a plan that fails at step 0):

- index 0: C_1, the centre after 4.1 (the one 10.9 used);
- then, for r = `centre_step_m`, 2 × `centre_step_m`, ..., while r ≤ `sliver_move_max_m`, and for each r, k = 0..15: P = off(r, k) about the plan origin O = (0, 0) (the anchor cell's centre). A point equal to an earlier entry of L is skipped.

|L| ≤ 1 + 16 × (`sliver_move_max_m` div `centre_step_m`): 241 with the shipped 240 and 16.

An **old ruin for s** is a settlement t in S (P6-08 5) with `ruined_year` not null and `ruined_year` ≤ `founded_year` of s: it fell before s was founded, so s may be built over its ruins. This reads only settlement rows (pre-pass facts).

A candidate P of index ≥ 1 is **placeable** in a mode μ (10.16.3) when all of:

1. P is dry (P6-08 6) and inside the map;
2. the cell of O_s + P has the same `region` layer value (P1-06) as the anchor cell (x_s, y_s);
3. P is allowed for s (P6-08 6), where in a ruin-relaxed mode (R, and F with `sliver_old_ruins` 1) the old ruins for s are left out of the test;
4. for every t in S, t ≠ s (old ruins for s left out in a ruin-relaxed mode): |O_s + P − O_t|² > R_t² (P is outside t's nominal disc).

Index 0 is always placeable. Tests 3 and 4 are conjunctions over t, so their order does not matter; an implementation may skip a t by any exact distance bound. The separation filter of 4.1 becomes 2 × (Rcap_s + max(48, `centre_max_m`, `sliver_move_max_m`)) + `gap_m` (floor(D_st) below it), and that formula is the **definition** of the plans a candidate is tested against (audit D-A2): the argument of 4.1 that the wider filter "only adds plans that cannot bind" is exact only to within 1.4 m, since off(r, k) can lie up to 0.71 m beyond r (R-15), so a plan t with D_st in [X, X + 1.4) could bind a walked point and is left out. Generator and reference follow the formula letter for letter. A plan the ladder does not touch is unchanged by the wider filter.

As built (R-15): off(r, k) may lie beyond r (off(240, 1) = (92, 222), 240.3 m), so the bound on a chosen centre read by invariant 15 (ii) and PL2 is cx² + cy² ≤ (max(`sliver_move_max_m`, `centre_max_m`, 48) + 1)².

#### 10.16.3 Evaluating a candidate

Modes (m a per mille multiplier; `max_grade` of the founder kit F, P6-08 7.3):

| Mode | Walk of a ray (P6-08 7.3) | Rays |
|---|---|---|
| **N** normal | as 7.3 | 7.3 (jitter, walk to Rk, spikes, guard); then 10.9 when its condition holds, **never undone** |
| **G(m)** steep relaxed | as 7.3, but the grade test reads \|h(P_r') − h(P_{r'−2})\| ≤ 2 × `max_grade` × m div 1000 | as N |
| **R** ruin-relaxed | as G(m*) with m* = `sliver_grade_max` when > 0, else 1000; the allowed test leaves out the old ruins for s | as N |
| **F** floor shape | r = 2, 4, ..., R_f; stops only outside the map, on open water, or where not allowed for s (old ruins for s left out when `sliver_old_ruins` = 1); **no grade test** | r_k = w_k (the walked value, at most R_f) with R_f = ((R_s × `sliver_floor_permille` div 1000) div 2) × 2; no jitter, spikes, guard or cap |

To **evaluate** P in mode μ: 7.2 at P (entries, axis k0: bearings from O_s + P), the rays of μ, V_k, 7.4, the build ring of 8 with 10.2 (a) and (b), field gates 8.1 with 4.2, and the gate points G_g of 8.2. Nothing is stored and the raster is not touched; everything is saved and restored between candidates, as in 4.1.

P is **accepted** in μ when it is placeable in μ, its footprint passes the sliver test, and its link is valid or not needed (10.16.4). The **key** of an accepted P is (−fill, |P|², index), compared in that order, smaller first: the roomiest plan, then the one nearest its anchor, then candidate order (which fixes r, then k).

The draws j_k are keyed by (s, k) and do not depend on C, and mode F draws nothing, so no candidate costs a draw. **No new stream** (172).

#### 10.16.4 The link and the anchor

Every traced road of s ends at the anchor cell's centre, plan point (0, 0) (P6-03). 7.2 is unchanged: every road in force at Y_s still gives an entry gate, on the ray from the plan's C towards its chain's exit point, and so every traced road still has its gate (P6-08 7.2, 8.2). A candidate **needs a link** when (0, 0) is neither inside its footprint nor near its boundary (P6-08 2).

**Valid link gate**: a gate g of the candidate (entry or field, its point G_g of 8.2) such that no sample (P6-08 8) of the segment (G_g, (0, 0)) is open water, and no sample q with 4|q − G_g|² > 36 is built (8): the segment leaves the town at its gate and does not cross it. The **link gate** is the valid one with the smallest |G_g|², then the smaller ray. No valid gate: the link is not valid and the candidate is not accepted.

**Stored link** (for the chosen candidate, when it needs one): a street, kind 5, **use 8 (word `link`)**, points (G_g, (0, 0)), width the main street width of g (9.1), ref the ref of g (as built, R-14: 0, a road whose `from` or `to` is the plan's settlement, or a harbour site of that settlement), race F_s. It is laid in 10.0 step 4 directly after the main street (and quay leads) of g, sampled by P6-08 8; 9.3 gives a bridge part (kind 6, use 8) for each run of river samples, since a bridge's use equals its street's use, the link included (L-C24, R-17; P6-08 9.3) (it has no open-water sample by the validity test). Its samples are marked on the raster as a street (10 (1)), so towers, plots and lots keep off it.

The link is a street piece for street-clear (2), the raster (10 (1)) and no-crossing (invariant 10). It is **not** a laid street for lanes (9.4), arcs (10.3), lot rows (7, 10.10.2, 10.12), shop rows (10.15), fronting (3) or the last resort of L-C16. It leaves the build ring and the footprint, as a quay lead does (P6-08 invariant 4). The allowed set of s is an intersection of half-planes (P6-08 6: f is linear in P), so a segment between two points allowed for s stays allowed: the link never enters another plan's footprint, but that of an old ruin in a ruin-relaxed plan.

So a traveller on any road reaches the anchor cell and takes the link to a gate, usually the road's own gate, since its chain leaves from the anchor. A plan at step 0 needs no link (4.1 and L-C9 keep the anchor inside or near its footprint), except where P6-08 7.1 already put C off a wet anchor, as at 0.55.0; those plans get none.

#### 10.16.5 The ladder

For a non-empty plan whose step-0 footprint (C_1 and the rays as 4.1 and 10.9 left them, L-C9 included) **fails** the test, in this order, each step only when its field is on:

| Step | Field | Candidates and mode |
|---|---|---|
| (a) move | `sliver_move_max_m` > 0 | indices ≥ 1, mode N |
| (b) steep | `sliver_grade_max` > 0 | for m = 2000, 3000, ..., while m ≤ `sliver_grade_max` (one sub-step each, in that order): every index, mode G(m) |
| (c) old ruins | `sliver_old_ruins` = 1 | every index, mode R |
| (d) floor shape | `sliver_floor_permille` > 0 | every index, mode F |

Within a step or sub-step, the accepted candidate of the smallest key is taken: C, the rays and everything 10.0 step 3 builds come from it. The first step or sub-step with an accepted candidate ends the ladder. When none accepts one, the plan keeps its step-0 centre and rays (the r4 plan) and is **failed**.

Then 10.0 steps 3 to 15 run unchanged on the chosen C and rays (10.2 (b) and (d) decide `form` from the new footprint). In a ruin-relaxed plan the old ruins are left out of the frame's walk and placement only; the later steps (plots, towers, the link's allowed test) use the full allowed test and so keep off an old ruin's ground (audit D-A3). `plans.recentred` (4.1), `plans.needle_capped` and `plans.needle_undone` (10.9) count step 0 only. `plans.rays_cut` counts the final rays: a ray of a mode-F plan is cut when r_k < R_f.

The [B] and [C] rules after step 3 hold for every plan whatever its step, so fronting, no crossing and nothing wet hold after the remedy (invariants 10, 11, 18). The floors of 6.1, 6.2, 10.7.4, 10.7.5, 10.12 and L-C16 then find the room the test asks for.

#### 10.16.6 What is stored

`site_plan.sliver` (15.2, new column, last):

| `sliver` | Meaning | Counter |
|---|---|---|
| 0 | passes at step 0, or the test is off, or the plan is empty | |
| 1 | moved by step (a) | `plans.sliver_moved` |
| 2 | step (b): ground steeper than the kit's grade, up to m div 1000 times it | `plans.sliver_steep` |
| 3 | step (c): built over an old ruin's ground (and steep as (b) when `sliver_grade_max` > 0) | `plans.sliver_ruin` |
| 4 | step (d): the floor shape | `plans.sliver_forced` |
| 5 | failed: no step accepted a candidate; the r4 plan is kept | `plans.sliver_failed` |

Each counter is the number of plans with that value. `cx`, `cy` and `axis` are those of the chosen candidate; |C|, the anchor's distance from the centre, is isqrt(cx² + cy²) and needs no column. A plan with `sliver` 2, 3 or 4 may have ground steeper than its kit's `max_grade` inside its footprint: the 3D track cuts terraces there (21). Why a column and not only counters: the 3D track and the viewer need to know per plan which plans stand on relaxed ground or were moved, and schema 32 is unmerged, so it is amended in place (15.2).

#### 10.16.7 Shipped values and calibration

| Field | Shipped | Reason |
|---|---|---|
| `sliver_fill_permille` | 250 | the PB6 line between a thin plan and a sliver |
| `sliver_across_<kind>` (m) | hamlet 0, village 24, town 40, city 64, fortress 40 | room for the plan's floors side by side across its narrowest width: village square 10 + a street and one lot row (14); town square 16 + governing house 14 + a street and a goblin lot row (10); city square 24 + great building 20 + a street and a human lot row (20); fortress square 12 + great building 20 + a street and the wall inset (8) |
| `sliver_move_max_m` | 240 | Paul accepts that a plan's centre moves while its map cell and history stay |
| `sliver_grade_max` | 4000 | three sub-steps (2, 3 and 4 times the kit's grade) |
| `sliver_old_ruins` | 1 | |
| `sliver_floor_permille` | 600 | a full 16-gon at 0.6 R_s has fill about 350 and across about 1.2 R_s, so it passes both measures (24.2) |

These values are derived, not measured. There is no sweep. Validation measures on A and B: the plans per step and per kit, the eight plans listed above each with its step, PC27 and PC28. If PC28 misses, the lead may change `sliver_across_<kind>` once, with the numbers; a miss after that is reported, not tuned further.

**As measured** (integration notes 12.4, validation; 200 worlds at 1024): no plan failed (PC27 0). Step (a) moved 170 plans (A 96, B 74; dwarf 81, goblin 60, faerie 15, orc 11, elf 2, human 1), step (b) 21 (A 9, B 12; goblin 9, orc 6, faerie 4, elf 1, human 1); steps (c) and (d) and `sliver` 5 occur in no generated world and are reached only by the hand grids `r5_c20_old_ruin`, `r5_c21_floor_lake` and `r5_c22_failed` (audit D-A3). Links in 97 worlds, at most 8 in one (seed 146); `moved_max` 240 m in A and B. The eight plans: 32/123 steep, 40/67 moved 160 m, 53/27 moved 159 m, 58/132 moved 96 m, 85/21 steep (anchor inside, no link), 108/96 moved 128 m, 126/99 steep, 146/116 moved 144 m. PC28 as first worded (every plan with cx² + cy² > 80²) counted recentring too, which already reaches off(80, k), up to 80.6 m: 783 of 22,426 plans (3.5%) before r5 with no sliver at all. **L-C23** restates it (R-16): only plans the ladder moved (`sliver` 1 to 4) with cx² + cy² > 81², at most 1%; measured 0.48% pooled. No value of the table was changed.

#### 10.16.8 Cost

A plan that passes at step 0 pays one test: 16 cross products, 8 squared distances and 8 isqrt. A failing plan evaluates at most (|L| − 1) + g × |L| + |L| + |L| candidates, g the number of sub-steps of (b): 240 + 3 × 241 + 241 + 241 = 1,445 with the shipped values, each a frame up to the gate points without raster work (about the work of a 4.1 candidate plus the build ring and gates). The widest field values (`centre_step_m` 4, `sliver_move_max_m` 400, `sliver_grade_max` 10000) give |L| = 1,601 and at most 1,600 + 9 × 1,601 + 2 × 1,601 = 19,211 evaluations for one plan; the data check does not forbid it, and PN12 is measured with the shipped values. Measured: seed 0 at 1024 took 28.01 s of processor time with the r5 fields against 28.02 s with them absent (integration notes 12.5).

## 11. The faerie veil (rule 5)

Two columns of `site_plan` (15.2), metres from the footprint boundary (a point inside the footprint is at distance 0):

- `veil` = `veil_m` of the **owner** kit W_s when the plan stands at E (decay 0) and that value is > 0; else 0.
- `veil_welcome` = max(`veil`, `veil_welcome_m` of the owner kit) when `veil` > 0; else 0.

An empty plan (P6-08 7.1) has both 0. The veil does not depend on `frontage` and changes no part. So a faerie-held living town is veiled whoever founded it; a town of faerie founders held by another people is not; a fallen faerie town has no veil (proposals "The faerie veil", Paul's confirmation of 2026-12-17). Shipped faerie `veil_m` 20, `veil_welcome_m` 150; every other kit 0. The runtime shows the town to a player within `veil` m, and to a welcome player within `veil_welcome` m; who is welcome is the runtime's. The 2D viewer shows everything, as now.

# Part 3. Data

## 12. Kit fields (`plan_kit`), additions

Every new field is **optional**; absent gives the 0.54.0 rule ([C]: the 0.55.0 rule) (the value in the "absent" column). The data check `plan_kit_values` adds: `lot_w` 0 or 4..24; each `civic_i` 0 or 17..23, the non-zero ones distinct; `tunnel` 0 or 2..8 (1 is refused); [C] `terrace_mm` 0 or 1000..20000, `gate_only_mm` 0 or 500..100000 (r4; r3 had 2000..100000, widened so that the quantile rule of 10.13 has room), `arc` and `arc_2` each 0 or 200..900, `arc_2` > 0 only with `arc` > 0 and `arc_2` ≠ `arc`, `trunk_gap_m` 0 or 4..32, `court_m2k` 0 or 10..2000, `court_m2k` > 0 only with `above` < 1000 and `court_max` ≥ `above`, `galleries` in {0, 1, 2, 4, 8, 16} and > 0 only for a below kit with `lot_w` > 0, `great` 0..6, `veil_welcome_m` ≥ `veil_m` when `veil_m` > 0, (r4) `gov_m` ≤ `great_m` (message `plan_kit: gov_m is above great_m`), `guild_halls` and `shops` each 0..1. Messages: `plan_kit: <field> is not ...` in the style of the [B] checks. The content hash includes the defaults of absent fields (as P6-04a). A test file that leaves a field out writes the field's absent value, as the data loader does.

| Field | Range | Absent | dwarf | elf | faerie | goblin | human | orc |
|---|---|---|---|---|---|---|---|---|
| [B] `lot_w` (m) | 0, 4–24 | 0 | 8 | **8** | 0 | **4** | **6** | **6** |
| [B] `lot_d` (m) | 4–32 | 12 | 10 | **12** | 8 | **6** | **12** | **10** |
| [B] `civic_1`..`civic_6` (use) | 0, 17–23 | 0 | 18 21 17 22 20 19 | 18 20 17 23 19 0 | 20 18 23 17 0 0 | 17 21 22 20 18 0 | 17 18 19 21 20 22 | 18 21 17 20 22 19 |
| [B] `tunnel` (m) | 0, 2–8 | 0 | 4 | 0 | 0 | 2 | 0 | 0 |
| [C] `terrace_mm` (10.1) | 0, 1000–20000 | 0 | 0 | 2500 | 0 | 0 | 0 | 0 |
| [C] `gate_only_mm` (10.2 b) | 0, 500–100000 (r4) | 0 | **38500** (10.13, L-C12) | 0 | 0 | 0 | 0 | 0 |
| [C] `gate_only_m` | 4–32 | 8 | 8 | 8 | 8 | 8 | 8 | 8 |
| [C] `court_m2k` (10.2 a; m² per 1000 people) | 0, 10–2000 | 0 | 340 | 0 | 0 | 0 | 0 | 0 |
| [C] `court_max` (per mille) | 100–950 | 950 | 700 | 950 | 950 | 950 | 950 | 950 |
| [C] `galleries` (10.10) | 0, 1, 2, 4, 8, 16 | 0 | 8 | 0 | 0 | **4** (L-C17) | 0 | 0 |
| [C] `arc` (per mille, 10.3) | 0, 200–900 | 0 | 0 | 0 | 0 | 600 | 0 | 0 |
| [C] `arc_2` (per mille) | 0, 200–900 | 0 | 0 | 0 | 0 | **350** (10.13) | 0 | 0 |
| [C] `tunnel_loops` (10.8) | 0–1 | 0 | 0 | 0 | 0 | 1 | 0 | 0 |
| [C] `trunk_gap_m` (10.4) | 0, 4–32 | 0 | 0 | 0 | **8** (L-C5) | 0 | 0 | 0 |
| [C] `trunk_m` | 1–8 | 2 | 2 | 2 | 3 | 2 | 2 | 2 |
| [C] `tower_every` (rays, 10.5) | 0–8 | 0 | 0 | 0 | 0 | 0 | 4 | 2 |
| [C] `tower_m` | 4–12 | 6 | 6 | 6 | 6 | 6 | 6 | 6 |
| [C] `grid_main` (10.6) | 0–1 | 0 | 0 | 0 | 0 | 0 | 0 | 1 |
| [C] `veil_m` (11) | 0–200 | 0 | 0 | 0 | 20 | 0 | 0 | 0 |
| [C] `veil_welcome_m` | 0–1000 | 0 | 0 | 0 | 150 | 0 | 0 | 0 |
| [C] `lot_vary` (m, 10.11) | 0–8 | 0 | 0 | 3 | 0 | 0 | 2 | 0 |
| [C] `great` (word code, 10.7.4) | 0–6 | 0 | 2 | 3 | 4 | 5 | 1 | 6 |
| [C] `great_m` | 6–48 | 16 | 20 | 16 | 12 | 14 | 20 | 20 |
| [C] r4 `gov_m` (10.7.5) | 6–48, ≤ `great_m` | 12 | 14 | 12 | 8 | 10 | 14 | 14 |
| [C] r4 `guild_halls` (10.14) | 0–1 | 0 | 1 | 1 | 0 | 1 | 1 | 1 |
| [C] r4 `shops` (10.15) | 0–1 | 0 | 1 | 1 | 0 | 1 | 1 | 1 |

**[C] changes to shipped values of existing fields** (data only; the fields and their ranges are P6-08's): orc `grid` 24 → **30** (10.6); goblin `above` stays **600** after the calibration of 10.13 (L-C17); (r4) faerie `civic_1`..`civic_4` 20 18 23 17 → **20 17 18 23** (well, market, hall, wayshrine: the market glade of 10.15). Every other existing value is unchanged.

The bold [B] values are those of the calibration round (integration notes 7, sweep k3): they give lots of 48 to 72 m² and keep the town lot counts of a sweep with shallower lots. The human `tower_every` 4 is Paul's answer to question 4 (28).

Kit field count: 33 + 9 [B] = **42**; + 19 [C] = **61**; + 3 [C] r4 = **64**. (r4: the faerie list now reads well, market, hall, wayshrine; the sentence below gives the [B] lists.) Civic lists read: humans market, hall, inn, smithy, well, granary; orcs a war hall first, smithy, market, well, granary, inn; elves hall, well (spring), market, wayshrine, inn; dwarves hall, smithy, market, granary, well, inn (halls mostly below); goblins market, smithy, granary, well, hall; faeries well, hall, wayshrine, market (question 1). A village takes the first entry, a town the first three, a city the first five, a fortress the first two. Faerie towns stay at `size` 600 (question 2). Goblins have `square` 0; the floor (6.1) still gives every goblin town and city a square at `square_floor_<kind>` (question 3).

## 13. Tuning `derive.plans`, additions

All optional; absent gives the 0.54.0 rule.

| Field | Range | Absent | Shipped |
|---|---|---|---|
| [B] `frontage` (5.2, 5.5) | 0–1 | 0 | 1 |
| [B] `front_m` (3) | 1–8 | 3 | 3 |
| [B] `front_step_m` (5.2.1) | 2–16 | 4 | 4 |
| [B] `access_max_m` (5.3; 0 no lanes) | 0–64 | 0 | 32 |
| [B] `square_floor_<kind>` (6.1; 0 none) | 0–60 | 0 | hamlet 0, village 10, town 16, city 24, fortress 12 |
| [B] `civic_<kind>` (6.2) | 0–6 | 0 | hamlet 0, village 1, town 3, city 5, fortress 2 |
| [B] `market_m`, `hall_m`, `inn_m`, `well_m`, `smithy_m`, `granary_m`, `wayshrine_m` | 6–48 | 6 | 14, 14, 10, 6, 10, 10, 6 |
| [B] `sliver_permille` (4.1; 0 off) | 0–1000 | 0 | 500 |
| [B] `centre_step_m` | 4–32 | 16 | 16 |
| [B] `centre_max_m` | 48–128 | 48 | 80 |
| [B] `gate_shore_m` (4.2) | 16–64 | 16 | 32 |
| [B] `lot_run_max` (7) | 1–32 | 8 | 8 |
| [C] `terrace_max` (10.1) | 0–16 | 0 | 8 |
| [C] `trunk_keep` (per mille, 10.4) | 0–1000 | 0 | 700 |
| [C] `shrine_m`, `sanctum_m`, `harbour_m`, `mine_m`, `chapter_m` (10.7.2) | 6–48 | 6 | 8, 12, 12, 10, 10 |
| [C] `chapter_max` (10.7.2) | 0–8 | 0 | 2 |
| [C] `great_<kind>` (10.7.4) | 0–1 | 0 | hamlet 0, village 0, town 0, city 1, fortress 1 |
| [C] `seat_near_permille` (10.7.3) | 0–1000 | 0 | 400 |
| [C] `needle_permille` (10.9; 0 off) | 0, 1000–10000 | 0 | 2500 |
| [C] `needle_floor_m` | 4–64 | 16 | 16 |
| [C] `dwelling_floor` (10.12) | 0–1 | 0 | 1 |
| [C] r4 `gov_<kind>` (10.7.5) | 0–1 | 0 | hamlet 0, village 0, town 1, city 0, fortress 0 |
| [C] r4 `guild_halls_<kind>` (10.14) | 0–4 | 0 | hamlet 0, village 0, town 1, city 2, fortress 1 |
| [C] r4 `guild_halls_max_<kind>` (10.14) | 0–8 | 0 | hamlet 0, village 0, town 2, city 4, fortress 2 |
| [C] r4 `guild_hall_pop` (people per extra hall) | 500–20000 | 3000 | 3000 |
| [C] r4 `guild_hall_m` | 6–48 | 6 | 10 |
| [C] r4 `shop_m` (10.15; 0 no shop rows) | 0–200 | 0 | 40 |
| [C] r4 `shops_<kind>` (10.15) | 0–8 | 0 | hamlet 0, village 0, town 1, city 3, fortress 1 |
| [C] r5 `sliver_fill_permille` (10.16.1; 0 off) | 0–1000 | 0 | 250 |
| [C] r5 `sliver_across_<kind>` (m; 0 off) | 0–200 | 0 | hamlet 0, village 24, town 40, city 64, fortress 40 |
| [C] r5 `sliver_move_max_m` (10.16.2; 0 no step (a)) | 0, 48–400 | 0 | 240 |
| [C] r5 `sliver_grade_max` (per mille, 10.16.3; 0 no step (b)) | 0, 2000–10000 | 0 | 4000 |
| [C] r5 `sliver_old_ruins` (0 no step (c)) | 0–1 | 0 | 1 |
| [C] r5 `sliver_floor_permille` (0 no step (d)) | 0, 300–1000 | 0 | 600 |

The calibration round left every [B] field of this table at its r1 value. The burial ground's search radius of 5.6 (16 m) is a constant, not a field. `trunk_keep` is calibrated in 10.13. The r4 fields are not calibrated: their counts are rules (Paul's "a guild or two", the lead's floors), and the resulting distributions are reported (PC23, PC24).

Field count: 74 + 26 [B] = **100**; + 17 [C] = **117**; + 23 [C] r4 = **140**. New order check (`plans_order`): `plans: centre_step_m is above centre_max_m`. Inside the ranges it cannot fire (4 to 32 against 48 to 128); it stays as a data check and needs no test of its own (L-B5). [C] adds (L-C2) the two-part range of `needle_permille` (0 or 1000..10000), checked by `plans_values` as built (message in the integration notes), and (r4) the order check `plans: guild_halls_<kind> is above guild_halls_max_<kind>` (one per kind, in kind order; it can fire inside the ranges and gets a test). r5 adds 10 fields (`sliver_across_<kind>` counts five): **150** fields; the two-part ranges of `sliver_move_max_m`, `sliver_grade_max` and `sliver_floor_permille` are checked by `plans_values` (message `plans: <field> is not 0 or <lo>..<hi>`), and the order check `plans: sliver_move_max_m is below centre_max_m` (only when `sliver_move_max_m` > 0; it can fire inside the ranges and gets a test).

**Meta keys**: `plans.<field>` for every field, and the counters: P6-08's four, plus [B] `plans.recentred`, `plans.landmarks_by_access`, `plans.landmarks_unreached`, `plans.civic_unplaced`, `plans.floor_missed`, and [C] `plans.gate_only`, `plans.needle_capped`, `plans.great_missed`, `plans.dwelling_missed`, (r4) `plans.gov_missed`, `plans.guild_hall_unplaced`, `plans.shop_missed`. P6-08b: 100 + 9 = **109** keys; P6-08c r3: 117 + 13 = 130; r4: 140 + 16 = 156; as integrated, with `plans.needle_undone` (L-C10): 157; **r5: 150 fields + 22 counters = 172**, the five new counters being `plans.sliver_moved`, `plans.sliver_steep`, `plans.sliver_ruin`, `plans.sliver_forced` and `plans.sliver_failed` (10.16.6). The 22 counters as built are P6-08's four, the five of [B], and `gate_only`, `needle_capped`, `great_missed`, `dwelling_missed`, `gov_missed`, `guild_hall_unplaced`, `shop_missed`, `needle_undone` (L-C10, L-C14) and the five sliver counters. The order of the fields within the kit and tuning records is the loader's as built; this text does not fix it (integration notes 10). As built (impl note 1), a field with a two-part range is registered with the range 0..max, and the gap is refused by `plan_kit_values` (`plan_kit: <field> is not 0 or <lo> to <hi>`) or `plans_values`.

# Part 4. Schema, reader, checks

## 14. Codes (additions to P6-08 16)

| `kind` | Part | Points | `use` | `width` | `ref` |
|---|---|---|---|---|---|
| 5 | street | polyline | **6 access** (word `access`) [B]; **7 arc** (word `arc`) [C]; **8 link** (word `link`) [C] r5 | as streets | the served plot's seq (6); 0 (7); the link gate's ref, a road id or 0 (8) |
| 6 | bridge | 2 | [C] r5 also **8** (a bridge on a link) | as streets | the street's seq |
| 7 | plot | polygon, 4 | **17 market, 18 hall, 19 inn, 20 well, 21 smithy, 22 granary, 23 wayshrine** [B]; **24 shrine, 25 sanctum, 26 harbour house, 27 old seat, 28 mine head, 29 chapter house, 30 great building** [C]; **31 governing house, 32 guild hall** [C] r4 | 0 | 0 (17–23); site id (24–26, 28); civilization id (27); faction id (29); the founder kit's `great` code 1..6 (30, 31); the hall's ordinal i, 1..n_g (32) |
| 11 | tunnel [B] | 2 | 1 hall tunnel (word `hall tunnel`), [C] 2 loop (`loop`), 3 gallery (`gallery`) | `tunnel` of the kit | the served plot's seq (use 1), the first plot's seq (use 2), 0 (use 3) |
| 12 | lot row [B] | polygon, 4 | the number of lots, 1..`lot_run_max` | 0; [C] r4 **1 for a shop row** (10.15) | the street's seq ([C] or the gallery's seq: a below lot row) |
| 13 | terrace [C] | polyline, ≥ 3 distinct points (closed when first = last) | 1 | 0 | level index j ≠ 0 (any other integer) |
| 14 | trunk ring [C] | point list, ≥ 1 | ring index j ≥ 1 | `trunk_m` | 0 |
| 15 | tower [C] | polygon, 4 | 1 wall tower, 2 gate tower | 0 | wall seq (1), gate seq (2) |

**Parts order** (replaces P6-08 13's): kinds 1 to 10 as P6-08 (streets: main by gate ray with their quay leads, [C] r5 the link directly after the main street and quay leads of its gate, ring pieces, [C] arcs (α1 then α2, each in spoke order, runs in sample order), grid, lanes, then access lanes in placement order; then bridges from the final streets; plots in placement order (towers are not plots), the square re-placed by 5.5 after the seat; districts, quays, landings), then 11 tunnels (hall tunnels in placement order, [C] then loops, then galleries in j order), 12 lot rows (7's order: street, chord, side, l; [C] then below lot rows: gallery, side, l; then a floor row of 10.12), [C] 13 terraces, 14 trunk rings (ring order, then a floor ring of 10.12), 15 towers (10.5's order). New kinds come after 10 so that a plan with none of them keeps 0.54.0's seq. The stage checks that each plot's seq is in step and fails otherwise.

## 15. Schema

### 15.1 Schema 31 [B]

```sql
CREATE TABLE plan_kit (race INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, size INTEGER NOT NULL, rays BLOB NOT NULL, jitter INTEGER NOT NULL, max_grade INTEGER NOT NULL, above INTEGER NOT NULL, weave INTEGER NOT NULL, ring INTEGER NOT NULL, grid INTEGER NOT NULL, street INTEGER NOT NULL, wall_kind INTEGER NOT NULL, walled INTEGER NOT NULL, wall_inset INTEGER NOT NULL, core INTEGER NOT NULL, home_use INTEGER NOT NULL, clear INTEGER NOT NULL, thin INTEGER NOT NULL, square INTEGER NOT NULL, lanes INTEGER NOT NULL, lot_w INTEGER NOT NULL, lot_d INTEGER NOT NULL, civic BLOB NOT NULL, tunnel INTEGER NOT NULL) STRICT
```

`civic` = the six `civic_i` values as u16 little-endian (12 bytes). `site_plan` and `plan_part` DDL unchanged; `plan_part` gains the codes of 14 [B]. `SCHEMA_VERSION`, `user_version`, `meta.schema_version` 31; readers refuse 30. **Why a bump**: the `plan_kit` DDL changes, and new `kind` and `use` codes are contract values that a schema-30 reader would refuse (PL3), so a 30 reader must not open a 31 world.

### 15.2 Schema 32 [C]

`plan_kit` gains, after `tunnel`, in this order: `terrace_mm, gate_only_mm, gate_only_m, court_m2k, court_max, galleries, arc, arc_2, tunnel_loops, trunk_gap_m, trunk_m, tower_every, tower_m, grid_main, veil_m, veil_welcome_m, lot_vary, great, great_m`, (r4) `gov_m, guild_halls, shops` (INTEGER NOT NULL each, 19 + 3 = **22** columns). `site_plan` gains, last: `veil INTEGER NOT NULL, veil_welcome INTEGER NOT NULL`, (r4) `form INTEGER NOT NULL` (10.2 (d): 0 none, 1 hill, 2 mountain), (r5) `sliver INTEGER NOT NULL` (10.16.6: 0 to 5). `plan_part` DDL unchanged; it gains the codes of 14 [C] (r4: plot uses 31 and 32, and `width` 1 on a lot row; r5: street use 8 link and bridge use 8). **r5, like r4, needs no further schema bump**: the one new column and the two new codes amend schema 32 in place, for the same reason. **r4 needs no further schema bump**: schema 32 has never been merged or written by a released generator, so its DDL is amended in place; `SCHEMA_VERSION` stays 32. `SCHEMA_VERSION`, `user_version`, `meta.schema_version` 32; readers refuse 31. **Why a bump**: two tables change their DDL and new `kind`, `use` and `ref` meanings are contract values a schema-31 reader would refuse or misread. Rows of `plan_kit` stay one per race in race order; rows of `site_plan` and `plan_part` keep their P6-08 order.

`schema.md` gains the DDL, the codes and a changelog row for each. At merge the lead adds the proposals entry "Schema 32: kit character and dwellings (P6-08c)" (hard rule 7).

## 16. Library (additions to P6-08 17)

`worldgen/derive/plans.hpp` [B]: `plan_fill(c, v, r_s)`, `plan_within(p, a, b, n)` and `plan_within_polygon(p, poly, n)` (2), `plan_fronts_line(quad, samples, width, front_m)` (distance only, 3), `plan_fronts_square(quad, square, front_m)`, `enum class PlanReach { none, direct, access, tunnel }` and `plan_plot_reach(parts, plot, c, ...)` (3: how a stored plot fronts; used by the stage's counters, the reader and `PlanIndex`), `plan_split_runs(points, closed, all_bad)` (a test seam for A2), `plans_end_year(meta)` (9), `plan_wet(ground, x, y)` (the dry test of 2).

`worldgen/inspect/plan_index.hpp`:
```cpp
// 7: the lots of a lot row, in order, each as four corners.
std::vector<std::array<PlanPoint, 4>> lot_quads(const PlanPart& lot_row);
class PlanIndex { // additions [B]
    std::int64_t lots(std::int64_t plan) const;                       // sum of uses of kind 12
    const PlanPart* tunnel_of(std::int64_t plan, int plot_seq) const;   // its use-1 tunnel; nullptr none
    bool fronts(std::int64_t plan, int plot_seq) const;                // 3, on the stored parts; lot rows by their ref;
                                                                       // the square and the burial ground always true
    derive::PlanReach reach(std::int64_t plan, int plot_seq) const;    // none, direct, access lane, tunnel chain
    std::int64_t front_m() const noexcept;                             // the world's front_m (3 from from_rows)
    std::int64_t veil(std::int64_t plan) const;                        // [C] site_plan.veil
    std::int64_t veil_welcome(std::int64_t plan) const;                // [C]
};
struct PlanDecayStyle {          // 8.3; walls drawn at sample i when (i div 6) mod wall_mod < wall_keep_lt
    int fill16 = 16, plot16 = 16;
    int wall_mod = 1, wall_keep_lt = 1;
    bool street_dotted = false, streets = true;
    bool plots_filled = true;
    int street16 = 16;
    bool plot_outline = false;
    int lot_outline16 = 16;
};
PlanDecayStyle plan_decay_style(int decay) noexcept;   // the table of 8.3
```
The colour constants of 8.1 are in the same header. `PlanRow` gains `veil` and `veil_welcome` [C] and (r4) `form`. `plan_use_word` gains `access` (5, 6), `market` .. `wayshrine`, `hall tunnel` (11, 1), [C] `arc` (5, 7), `loop` (11, 2), `gallery` (11, 3), `shrine`, `sanctum`, `harbour house`, `old seat`, `mine head`, `chapter house`, `great building` (7, 30); `plan_part_word` gains `tunnel`, `lot row`, [C] `terrace`, `trunk ring`, `tower`. `plan_text` appends, before the quarters: `, <n> lots` when n > 0 ([C]: n = `lots(plan)`, surface and below, followed by ` (<m> below)` when `lots_below(plan)` = m > 0), `, civic: <words in seq order, ','-joined>` when any; [C] `, <t> trunks` when t > 0, `, <word>` for a great building (the word of its ref, 10.7.4), `, veiled <veil> m` when `veil` > 0. [C] r4, in this order after the great word: `, <word>` for a governing house (`plan_gov_word` of its ref, 10.7.5), `, <g> guild halls` (`, 1 guild hall` when g = 1) when g = `guild_halls(plan)` > 0, `, <n> shops` when n = `shops(plan)` > 0, and `, <form word> <founder race key> <noun>` when `form` > 0, with noun `hold` for kind 5 and the settlement kind word of `settlement_kind_word` otherwise (for example `, hill dwarf hold`, `, mountain dwarf town`). `plan_use_word` gains `governing house` (7, 31) and `guild hall` (7, 32). Every consumer still loads through `PlanIndex`.

[C] additions to `PlanIndex`:
```cpp
std::int64_t lots_below(std::int64_t plan) const;     // sum of uses of below lot rows (10.10.2)
std::int64_t dwellings(std::int64_t plan) const;      // 10.10: lots(plan) + trunk points
bool below_lot(std::int64_t plan, int seq) const;     // a kind-12 part whose ref is a kind-11 part
// 17: PL7, the recomputation, moved out of load. On success stats() holds its diagnostics
// (empty after load alone). Same error texts as load's PL7 of 0.55.0.
db::Status verify(const db::WorldReader& world, const history::LoadedHistory* history);  // L-C3: db::Status as built
// r4:
std::int64_t form(std::int64_t plan) const;           // site_plan.form: 0, 1 hill, 2 mountain
std::int64_t shops(std::int64_t plan) const;          // sum of uses of shop rows (kind 12, width 1)
bool shop_row(std::int64_t plan, int seq) const;      // a kind-12 part with width 1
std::int64_t guild_halls(std::int64_t plan) const;    // plots of use 32
```
and the free functions `std::string_view plan_great_word(int code)` (10.7.4; empty for 0 or out of range), (r4) `std::string_view plan_gov_word(int code)` (10.7.5; same rule) and `std::string_view plan_form_word(int form)` (`hill`, `mountain`; empty for 0 or out of range).

[C] r5 additions:
```cpp
// worldgen/derive/plans.hpp (pure; used by the stage, the reader, PlanIndex and the scan)
struct PlanSliverMeasure { std::int64_t fill, across, need; bool passes; };
PlanSliverMeasure plan_sliver_test(std::span<const PlanPoint, 16> v, PlanPoint c, std::int64_t r_s,
                                   std::int64_t across_kind, std::int64_t fill_min);   // 10.16.1
// worldgen/inspect/plan_index.hpp
std::int64_t sliver(std::int64_t plan) const;         // site_plan.sliver, 0..5
const PlanPart* link_of(std::int64_t plan) const;     // its kind-5 use-8 part; nullptr none
std::int64_t moved_m(std::int64_t plan) const;        // isqrt(cx² + cy²)
```
`PlanRow` gains `sliver`. `plan_use_word(5, 8)` and `plan_use_word(6, 8)` are `link`. `plan_text` appends, after the form item, `, moved <d> m` when `sliver` is 1 to 4 (d = `moved_m`), and `, floor shape` when `sliver` is 4. `plan_sliver_word(int)` gives `moved`, `steep`, `old ruin`, `floor shape`, `failed` for 1 to 5 (empty otherwise), for the report and the viewer.

[C] test seam in `worldgen/derive/plans.hpp` (25.6): `derive::PlanGridResult derive_plan_on_grid(const PlanGrid& grid)` builds the one plan of a hand grid (the facts the reference's grid format holds: map size, elevation, water, river class and flow direction, reserved cells, the settlement's kind, population, founder and owner kits, year, decay, entries and landmark sources, the kit rows and the tuning) and returns its `site_plan` row, `plan_part` rows and counters. The stage does not call it.

## 17. Reader checks (changes to P6-08 18)

| # | Change |
|---|---|
| PL0 | [B] after PL0's kit check and before PL1: the end year read by `plans_end_year` equals the history tables' end year: `end year differs` (A4, L-B4; unreachable from a world file, R-9). [C] then (audit A2): when any `plans.*` tuning key of meta is out of range or fails `plans_order` or `plans_values`, `meta differs`, before PL1. As built (integration notes 4): reading the meta tuning does not stop at the first invalid key; it records the bad key and continues, so PL6 can still say `meta differs` for a bad counter and check `plans.empty` against the plans with no part |
| PL2 | [C] `veil` ≥ 0 and `veil_welcome` ≥ `veil`; both 0 when decay > 0; `veil_welcome` 0 when `veil` is 0. [C] r4: `form` in 0..2 (as built, a value outside gives `has a bad value`, integration notes 4); `form` 0 when the founder kit's `gate_only_mm` is 0 or its `above` ≥ 1000 (message `form differs`); a plan of `form` 2 has no wall part (kind 3) and no tower (kind 15) (message `gate-only plan has a wall`). [C] r5: `sliver` in 0..5, 0 on an empty plan; with `sliver` 1 to 4, cx² + cy² ≤ (max(`plans.sliver_move_max_m`, `plans.centre_max_m`, 48) + 1)² (R-15; tested after the per-axis range tests, so it cannot overflow; message `sliver differs`; the region test of 10.16.2 is left to PL7, so that `load` reads no layer); with `sliver` 1 to 5 the stored footprint fails or passes `plan_sliver_test` as the value says (5 fails, 1 to 4 pass), and with `sliver` 0 it passes (same message) |
| PL3 | kinds 1 to 12 [B] (1 to 15 [C]); uses as 14 (kind 5: 1 to 7, r5 1 to 8; kind 6: r5 1 to 4 and 8; kind 7: 10 to 30, r4 10 to 32; kind 11: 1 to 3; kind 12: 1..`plans.lot_run_max` from meta); widths as 14 (r4: a kind-12 part has width 0 or 1); point counts as 14 (r5: a link has exactly 2 points, the last (0, 0); at most one link per plan, and none on a plan with `sliver` 0 or 5) |
| PL5 | refs as 14, each tested against 1..(number of parts of the plan) **before** any index is formed (audit A3): access lane and tunnel of use 1 or 2 → a kind-7 part of the same plan; gallery → 0; lot row → a kind-5 part of use 1, 2, 3, 5 or [C] 7, or [C] a kind-11 part of use 3; [C] tower → kind 3 (use 1) or kind 4 (use 2); plots 24, 25, 26, 28 → sites of kind 5, 7, 10, 3 with `settlement` = the plan's settlement; 27 → a civilization; 29 → a faction with a `chapter` row whose b is the plan's settlement; 30 → the founder kit's `great` (≥ 1); r4: 31 → the founder kit's `great` (≥ 1); 32 → 1..`plans.guild_halls_max_<kind>` of the plan's kind, each value at most once per plan; r5: a link (5, 8) → 0 or a road of `RoadIndex::of_settlement` of the plan's settlement, as a main street's ref (as built, R-14: 0, a road whose `from` or `to` is the plan's settlement, or a harbour site of that settlement); a bridge's use equals the use of the street its ref names, the link's bridges included (L-C24, R-17) |
| PL6 | kit rows: the new columns in range (12), `plan_kit_values` and `civic` 12 bytes; meta: the 130 keys present (r4: **156**); the counters match the stored parts where they can be counted (`needle_capped`, `great_missed`, `dwelling_missed`, r4 `gov_missed`, `guild_hall_unplaced` and `shop_missed` are compared by PL7 only; r4: `gate_only` now equals the number of plans with `form` 2, compared here, message `meta differs`; r5: **172** keys, and each of the five sliver counters equals the number of plans with its `sliver` value, compared here, message `meta differs`) |
| PL7 | every plan equals 4 to 7 and P6-08 5 to 13 recomputed under the meta tuning and the kit rows ([C] 4 to 11; r4 with 10.7.5, 10.7.6, 10.14, 10.15 and `form`; r5 with the ladder of 10.16, which reads the `region` layer); all counters ([C] thirteen; r4 **sixteen**; as integrated seventeen; r5 **twenty-two**) are compared |

In [B], PL7 runs in `PlanIndex::load` (27, point 5). **[C] (L-B14):** `PlanIndex::load` runs PL0 (with the A2 guard), PL1 to PL6, in that order, first error wins; it no longer recomputes the plans, and `stats()` is empty after it. PL7 is `PlanIndex::verify` (16), run after a successful `load`, with the same message texts and first-error rule. Who runs it:

- `worldgen-cli report --db <world>` (the world report), for every world with plans, after loading; a PL7 failure gives the error code `load` gives for a bad plan row (`ErrorCode::corrupt_layer`, as built) with the same message prefix, and `report` exits as it does for a `load` failure. `world-hashes.sh` runs `report --db` for every case on every preset in CI, so a tampered plan is refused in CI.
- The reader tests (corrupt copies, exact messages) and the property tests (every world they generate).
- The reference's `check-world`.

`render`, `hash`, the viewer and the 3D track call `load` only. A corruption PL0 to PL6 do not see (a moved point, a changed use within range) is found by `verify` alone; the tests in 25.6 pin that split. A1 (the stage reads E from the history span, `PlanIndex` from meta `history_end_year`) stays as built: the world reader refuses a file where they differ (R-9), and that reader check is the guarantee; a [C] test pins it (25.6). A4: when 5.5 removes the square, its access lane and its tunnel, if it has them, are removed with it (their raster marks stay), and `seq_of_owner` throws `FatalError("plans: part of a removed plot")` when an owner is missing, so the case that cannot happen today fails loudly if it ever does. A5 (MSVC, debug and asan presets) is covered by the merge gate: validation's `world-hashes.sh local` over the five Linux presets and CI scope `stage` on the exact commit.

## 18. Determinism notes (for the auditor)

- Integers only. New products: fill's area2 ≤ 16 × 400² at the extreme tuning (`r_max` 200, ray cap 2000), × 10⁶ ≈ 2.6 × 10¹², inside int64. Within-tests with vectors of at most 850 m (|v|² ≤ 7.2 × 10⁵): 4 cross² ≤ 4 × (7.2 × 10⁵)² ≈ 2.1 × 10¹²; n² L2 ≤ 28² × 7.2 × 10⁵ ≈ 5.7 × 10⁸. Lot interpolation (B − A) × l × `lot_w` is at most a few 10⁵.
- `div` and `rnd` on negative numerators through `plan_div` and `plan_rnd` (access and tunnel midpoints, lot interpolation, the lot row midpoint, `lot_quads`). Every `/` or `%` in the new code has a numerator that cannot be negative.
- Every choice ends in an index or id: recentring (candidate index, strict comparison), frontage slots (candidate index), access lanes (d², edge, piece, sample), tunnels (d², edge, target), lots (street seq, chord, side, l), the burial search (r, k), [C] arcs (ray), trunks (ring, position), towers (gate ray, then ray), L-streets (list order of grid directions), terraces (|j|, sign, ray).
- [C] two new streams: 171 `derive.plans.trunk`, keyed (settlement id, ring, position, 0), and 172 `derive.plans.lot`, keyed (settlement id, line key, chord, side) (10.11); both read as unsigned 64-bit, so `mod` and `div` see no negative value. P6-08b adds none. 172 streams after P6-08c. **r4 adds no stream**: the governing house, guild halls, shop rows and `form` use no draw (counts by population, choices by keys, the form by relief).
- [C] r4 products and choices: n_g's P div `guild_hall_pop` (P ≤ 10⁶, divisor ≥ 500); |M − C_q|² and `shop_m`² ≤ 4 × 10⁴, the square centre by `plan_rnd`; the governing search's last resort ends in (band, |p − C|², raster order); guild halls in i order; shop promotion in (class, |M − C_q|², part position); the relief over 17 heights, a max − min in millimetres. All inside int64.
- [C] new products: Rc's P × `court_m2k` ≤ 10⁶ × 2000 = 2 × 10⁹; the seat band |S − C|² × 10⁶ ≤ 7.2 × 10⁵ × 10⁶ = 7.2 × 10¹¹ and (n R_s)² ≤ (1000 × 400)² = 1.6 × 10¹¹; the L-street dot product ≤ 850 × 1024 × 2; all inside int64. `m × needle_permille` ≤ 2000 × 10⁴. Negative offsets (off(−(lw div 2), d), the L-street rnd) go through `plan_rnd` and `plan_div`.
- [C] every new choice ends in an index: galleries (j, then L, then o), below lots (gallery, side, l), arcs (α order, spoke, sample run), towers (gate ray, sign, ray), chapter houses (faction id), mine heads and the other landmarks (site id, then the candidate index), the great building (as the seat), the dwelling floor (size, line, t, σ; ring, position), loops (P's seq, d², Q's seq, j, i).
- Caches: street samples are bucketed in 16 m cells about C. Queries use the quadrilateral's bounding box with margin 0 for street-clear and 8 + `front_m` for fronting (street widths are at most 12). Out-of-grid samples and queries clamp to the same edge buckets. The buckets are rebuilt after the 5.5 cut, and grid streets and lanes are added as they are laid, so the cached answer equals the scan over all samples.
- [C] r5 (10.16): no draw and no new stream; mode F draws nothing and the other modes reuse the (s, k) jitter. Products: |O_s + P − O_t|² and R_t² ≤ 2 × (16N)² ≈ 2.1 × 10⁹ at 2048; the relaxed grade 2 × `max_grade` × m ≤ 2 × 10⁴ × 10⁴; fill and across as above (across from isqrt of a squared distance ≤ 7.2 × 10⁵); R_s × `sliver_floor_permille` ≤ 400 × 1000. Every choice ends in an index: the ladder's steps in fixed order, sub-steps in m order, candidates by (−fill, |P|², index), the link gate by (|G_g|², ray). The ladder reads only pre-pass facts (O_t, R_t, `ruined_year`, `founded_year`) and the `region` layer, so plans stay independent and the thread count changes nothing.
- [C] as built (audit; integration notes 13): no `std::clamp` whose bounds may cross. The plan radius is min(max(v, `r_min`), `r_max`) (10.0 step 1); the court's clamp of 10.2 (a) runs only when `court_m2k` > 0 and `above` < 1000, where `plan_kit_values` refuses `court_max` < `above` at load and in the reader. The stream-172 line key is unique while a plan has fewer than 4096 street pieces (audit A2, 10.11). Thread count: seeds 3 at 512 and 4 at 1024 identical at 1, 3 and 6 threads, seeds 53 and 146 at 1024 at 1 and 6 (audit).
- Plans stay independent given the pre-pass; recentring reads only the pre-pass anchors and its own rays, and the wider neighbour filter (4.1, 10.16.2) is a fixed formula that defines the neighbour set (exact as an argument only to within 1.4 m, audit D-A2). Thread count changes nothing (audit: `hash --detail` identical at 1, 3 and 6 threads and between GCC and Clang).

# Part 5. Report, viewer, 3D

## 19. World report v14 [B] (v15 [C])

Header `# worldgen report v14`; every v13 line unchanged; appended at the end of `[plans]`:
```
recentred = <meta>
squares = <plots of use 10>
civic = <market>/<hall>/<inn>/<well>/<smithy>/<granary>/<wayshrine>
civic_unplaced = <meta>
floor_missed = <meta>
access_lanes = <street parts of use 6>
landmarks_by_access = <meta>
landmarks_unreached = <meta>
tunnels = <kind 11 parts>
lot_rows = <kind 12 parts>
lots = <sum of uses of kind 12>
lots_p50_town = <lower median of lots over standing plans of kind 3, a town with no lot counting 0; 0 with none>
```
[C] v15: header `# worldgen report v15`; every v14 line unchanged; appended at the end of `[plans]`, in this order:
```
terraces = <kind 13 parts>
trunks = <sum of points of kind 14>
towers = <kind 15 parts>
arcs = <street parts of use 7>
galleries = <kind 11 parts of use 3>
lots_below = <sum of uses of below lot rows>
dwellings_p50_town = <lower median of dwellings over standing plans of kind 3, a town with none counting 0; 0 with none>
gate_only = <meta>
needle_capped = <meta>
great_missed = <meta>
dwelling_missed = <meta>
veiled = <plans with veil > 0>
landmarks_more = <24>/<25>/<26>/<27>/<28>/<29>/<30>   (plots of each use)
```
r4 appends, still within v15 (v15 has never been released), after `landmarks_more`, in this order:
```
hill = <plans with form 1>
mountain = <plans with form 2>
mountain_p_standing = <form-2 plans among standing plans of kind 3 to 5 with form > 0, per mille, rounded down; 0 with none>
governing = <plots of use 31>
gov_missed = <meta>
guild_halls = <plots of use 32>
guild_hall_unplaced = <meta>
shop_rows = <kind 12 parts with width 1>
shops = <sum of uses of kind 12 parts with width 1>
shop_missed = <meta>
needle_undone = <meta>              (L-C10, after shop_missed)
```
r5 appends, still within v15, at the end of `[plans]` (after every line integration added), in this order:
```
sliver_moved = <meta>
sliver_steep = <meta>
sliver_ruin = <meta>
sliver_forced = <meta>
sliver_failed = <meta>
links = <street parts of use 8>
moved_far = <plans with cx² + cy² > 80²>
moved_max = <largest isqrt(cx² + cy²) over plans with sliver 1 to 4; 0 with none>
```
`moved_far` keeps the 80² form as built (it counts recentred plans too); the restated PC28 (L-C23) is a census measure, not a report line.

## 20. The 2D viewer

[B] as built (`gdext/src/viewer/plan_shapes.*`): `build_plan_shapes` follows the drawing order of 8 with colours only from the table of `plan_index.hpp` and ruins only through `plan_decay_style`; the 8.3 patterns are in sample units (one per metre), so they do not change with zoom. Warrens are hatched where the district lies inside the surface polygon (the district's fan triangles clipped by those of the surface) and outlined elsewhere. Every shape carries its plan, seq and part kind; the test seams `plan_part_shapes(index, row, part, decay)` and `plan_shape_cover_m2` serve U7. Rivers inside a plan box follow 8.4.

**Key list**: while the Plans box is on, the rows `lot row`, `access lane`, `tunnel`, `hall below`, `below` (from `plan_legend()`) come first, then the 15 rows of `plan_plot_legend()`.

**Hover** (`ViewerModel::describe_plans`): on a lot row `; lots: <n> (<race key>)`; on a civic plot `; <use word>`; on a below plot ` (below)` after its use word (and after its name when it has one, so `; seat: <name>` is unchanged); `plan_text` supplies `, <n> lots` and `, civic: ...`. [C] on a below lot row `; lots below: <n> (<race key>)`; on a trunk ring `; trunks: <points>`; on a tower `; tower`; on a gallery `; gallery`; on an arc `; arc`; on plots 24 to 26 and 28 `; <use word>: <site name>`; on 27 `; old seat: <civilization name>`; on 29 `; chapter house: <faction name>`; on 30 `; <great word>` (10.7.4); `plan_text` supplies the [C] items of 16 (`(<m> below)`, `, <t> trunks`, the great word, `, veiled <veil> m`). [C] r4: on 31 `; <governing word>` (`plan_gov_word`, for example `; reeve's hall`); on 32 `; guild hall`; on a shop row `; shops: <n> (<race key>)` in place of `; lots: <n> (<race key>)` (and `; shops below: <n> (<race key>)` for a below shop row); `plan_text` supplies `, <word>` of the governing house, `, <g> guild halls`, `, <n> shops` and `, hill dwarf hold` or `, mountain dwarf hold` (16). The key list gains, after the [C] rows, `shop row`, `governing house` and `guild hall` (8.2).

**Headless checks**, on the existing check worlds (seed 90, 272, 161, 39 at 512, with the ferry and ruin-books worlds):
- **U4** (`--expect-lots`, seed 90): a standing town's hover holds `, <n> lots` with n = `PlanIndex::lots`, the viewer's index agrees, and a lot row's hover names `; lots: <n> (<race>)`.
- **U5**: a standing town's hover names a civic plot (`; hall`); it fails with `--expect-lots` and otherwise prints a note.
- **U6**: every below plot has no fill shape and exactly one outline.
- **U7**: a ruin of decay 3 or 4 covers less wall area than the same plan drawn at decay 0 (through the seam). Witnesses on seed 161 (decay 4), seed 39 and the ferry world (decay 3); the other worlds have no walled ruin of decay 3 or 4 and print a note.
- **L-B12**: at zoom 12, centred on a plan whose box holds a river band, no map river segment lies inside the box (0 on every world; 41 with the cut switched off, so the check detects the defect).
- **Z4** hides the plans while it measures river widths at zoom 512, since a plan box there takes the line out.
- [C] **U8** (`--expect-veil`): a veiled faerie plan's hover names its veil, and `PlanIndex::veil` agrees.
- [C] **U9** (`--expect-below-lots`): a dwarf plan's hover holds `, <n> lots (<m> below)` with n = `PlanIndex::lots`, m = `lots_below` > 0, and a below lot row's hover names `; lots below:`; the row has no fill shape and one dashed outline.
- [C] **U10** (`--expect-great`; r4 amended): a standing city's hover names its seat, old seat or great building (uses 11, 27 or 30); when it is a great building, the word matches `plan_great_word` of its ref.
- [C] **U11**: a faerie plan's hover names `, <t> trunks` with t > 0 (a note when no check world has one).
- [C] r4 **U15** (`--expect-governed`): a standing town without a seat or old seat names its governing house (the word matches `plan_gov_word` of the plot's ref); a standing human, orc, elf, goblin or dwarf town's hover holds `, <g> guild hall` or `guild halls` with g = `PlanIndex::guild_halls` ≥ 1 and `, <n> shops` with n = `PlanIndex::shops` ≥ 1; a shop row's hover names `; shops:`.
- [C] r4 **U16** (`--expect-dwarf-forms`): a dwarf plan of `form` 1 names `, hill dwarf <noun>` and one of `form` 2 names `, mountain dwarf <noun>`, each agreeing with `PlanIndex::form`; a note for a form no check world holds.
- [D] **U12**: a ruin of decay 1 is drawn with street strength 10/16 (through the seam `plan_part_shapes`); **U13**: every ruin has one ruin-mark shape at C in the colour of its ending; **U14**: a tunnel shape is 2 screen pixels wide at zoom 12 and at zoom 48.

The scan script gains the witnesses `access_lane`, `tunnel`, `recentred` (from the v14 `[plans]` lines); [C] `veiled`, `gate_only`, `trunk_ring`, `below_lots`, `great_building`, `chapter_house`, `mine_head`, `tower`, `terrace`, `old_seat`, `arc` (from the v15 lines and the parts); r4 `governing_house`, `guild_hall`, `shop_row`, `hill_hold`, `mountain_hold`.

[C] r5, as built (`p6-08c-viewer-notes.md`): the link (5, 8) is drawn like a traced road outside a plan (critic F2: a main-street-style bar read as a glitch), 4 m (`PLAN_LINK_WIDTH_M`) in `PLAN_ROAD` brown with small dark dashes along its middle (`PLAN_LINK_DASH`, 1 m, 2 on 6 off), dotted with no dashes in a ruin; a link bridge keeps a dark casing 2 m wider; legend and key row `link`; hover on a link `; link`; `plan_text` supplies `, moved <d> m` and `, floor shape` (16). A moved plan's marker stays at the anchor; `plan_box` holds the anchor; `PlanIndex::at_cell` finds plans by their centre C (a library fix: it searched about the anchor, so a moved plan's footprint was never hovered). A steep plan (`sliver` 2) draws three thin dashed contour rings in `PLAN_STEEP`; a hill or mountain hold's footprint is edged in `PLAN_HOLD_HILL` or `PLAN_HOLD_MOUNTAIN`. Check **U17** (`--expect-link`, seed 90, which holds two moved plans with a link): a moved plan's marker cell names `, moved <d> m` with d = `PlanIndex::moved_m` and `; link`, the link is drawn at road width with its dashes (or, in a ruin, dotted core runs), and `plan_box` frames the anchor; a steep plan, when there is one, draws its rings. Scan witnesses `link` and `steep_plan`.

By L-C6, the viewer's [C] work (drawing parts 13 to 15, arcs, galleries, lots below, the r4 plots and shop rows, the [C] hover texts and checks U8 to U11, U15 and U16) was the viewer engineer's after integration, built with P6-08d (`p6-08c-viewer-notes.md`, which lists the drawing as built: governing plots drawn last with a 2 px edge, guild halls hatched, shop rows with a front stripe, arcs cased, below plots as a light tint under a dashed outline, `PLAN_TERRACE` darkened to (60, 85, 40), the ruin mark growing with the scale, the legend panel with `--no-legend` and `--no-veil`, the viewer's `Veil` box). U8 to U17 run on seed 90 at 512 (`--expect-veil --expect-below-lots --expect-great --expect-governed --expect-dwarf-forms --expect-link`); U6 accepts a below plot's tint of at most 8/16 under a dashed outline. The check worlds stay seed 90, 272, 161 and 39 at 512 with the ferry (251) and ruin-books (87) worlds; no check world was added.

## 21. For the 3D track (updates P6-08 23)

[B] as built:
- **Buildings** come from lot rows (kind 12): each lot (`lot_quads`) holds one building of the row's race kit, facing its street (the row's front edge, points 0 to 1), on its district's use, with `stone` and the biome palette; the per-lot seed is a hash of (`layout_seed`, part seq, lot index). Civic plots and landmarks (kind 7) hold their one building by use. No building stands outside a plot or lot.
- **Dry ground**: every plot and lot row is dry at every metre by `plan_wet` (invariant 18), the test the track already uses, so no building stands in a river band or open water. The river through a town is the plan's band at its true half width (8.4), not the 16 m river cells.
- **Halls below** (below plots) and **tunnels** (kind 11) are interiors and passages, not surface geometry; the surface shows only the gate court (the surface polygon).
- **Ground**: level streets, access lanes, plots, lots and the square.
- Recentred plans (4.1) moved their centre, rays and every part; the anchor did not move. `gdext-terrain-check` passed at 0.55.0.

[C]:
- For a gate-only hold the surface shows only the gate and its small court. Terraces (kind 13) are cut lines between levels: the ground on the side of C is levelled to the line's level L_j = h(C) + j × T (ref = j; h(C) from `plan_height_mm`).
- **Dwellings below**: a below lot row (kind 12 whose ref is a gallery) holds one dwelling hall per lot (`lot_quads`), an interior reached from its gallery; galleries (kind 11, use 3) are passages from the court's edge. Nothing of them shows on the surface.
- **Trunk rings** (kind 14) are the living trees faeries live in, each point one dwelling tree of diameter `width`; clearing stays 0 for faeries. **Towers** (kind 15) stand on the wall.
- **Great building** (use 30): one building of the founder's kind named by its ref (keep, great hall, high house, moot tree, great burrow, chieftain's hall). Mine head, chapter house, shrine, sanctum, harbour house and old seat: one building each by use.
- (r4) **Governing house** (use 31): one building smaller than its people's great building, named by its ref through `plan_gov_word` (reeve's hall, thane's hall, warden's house, elder's bower, boss's den, war chief's lodge); a town with a seat or old seat is governed from that seat and has none. **Guild hall** (use 32): one hall of a local craft or trade guild; which craft is the runtime's, from `layout_seed`, the part seq and the ref. **Shop rows** (kind 12, `width` 1): each lot holds one building with a shop front on its street side (the row's front edge) and the household above; below shop rows (dwarves) are shop halls opening on their gallery. Faerie markets (use 17) are glades: open ground with stalls under the trees, no building.
- (r4) **Hill and mountain holds** (`site_plan.form`): a mountain hold (2) shows its gate cut into the rock and the small gate court only, with no wall and no tower; a hill hold (1) shows its walled court above ground; both have their halls below.
- (r4, L-C1) Towers stand centred on the wall and project outward past the footprint by up to half their side; their ground is dry at every metre and inside the map.
- **Veil**: the runtime fades a plan in when the player is within `veil` m of the footprint (`veil_welcome` for a welcome player); `veil` 0 means always visible. The trees of the plan's ground stay visible outside the veil.
- (r5) **Moved plans and the levelled pad**: the pad that V3D-06 levels under every place that ever stood must follow the plan's footprint about its centre (`cx`, `cy`), not the anchor cell: a plan with `sliver` 1 to 4 may stand up to `sliver_move_max_m` (240 m) from its cell, with the anchor outside its footprint. The link (kind 5, use 8) runs from a gate to the anchor cell's centre, where the traced roads end; level it as a road. Inside a moved plan's footprint the plan's own streets stand for any traced road chain that crosses it.
- (r5) **Terraces on relaxed ground**: a plan with `sliver` 2, 3 or 4 may have ground steeper than its kit's `max_grade` (10.16.6); the track cuts terraces under its plots, lots and streets as it levels them. A plan with `sliver` 3 or 4 may overlap the plan of an old ruin (10.16.2): the newer plan wins, and the ruin's parts inside its footprint are old foundations at most.
- `gdext-terrain-check` must stay green at 0.56.0; a terrain check hash that moves only because plan parts moved is re-recorded by the 3D track's rule, with the reason in the validation notes.

# Part 6. Invariants, targets, tests

## 22. Invariants (every seed; additions to P6-08 24)

P6-08 invariants 1 to 9 hold, with invariant 5's exemption for a seat on the square's slot withdrawn (5.5), access lanes tested in invariant 5 like grid streets and lanes (5.3), and invariant 9 using `gate_shore_m` (4.2). Invariants 10, 11 and 14 bind only with `frontage` 1. [C] r5 amends two P6-08 invariants: **2** (footprints disjoint) holds except that a plan with `sliver` 3, or 4 with `sliver_old_ruins` 1, may overlap the footprint of an old ruin for it (10.16.2); **4** exempts the link street (kind 5, use 8) and its bridges (kind 6, use 8) from inside and built, as it does quay leads; P6-08 invariant 3 binds the link as a street (no open-water sample, river runs under a bridge part). As built, invariant 5 holds arcs (use 7) and access lanes (use 6) as lanes (test reading C-11), and invariant 4 reads the build ring of the court by population and of a below square (10.2 (a) to (c)); P6-08's own invariant scan, which knows neither, is retired at 0.56.0 (L-C15, integration notes 9 and 13) and the P6-08c scan checks P6-08's invariants with these rules. "Strictly inside" in invariant 10 is the term of 2 (more than 1.5 m from the boundary): arc and lane samples within 1.5 m of a plot's edge are allowed (impl note 15).

10. **No crossing**: no sample of a street piece (uses 1 to 6, [C] and 7, r5 and 8) or bridge lies strictly inside a plot other than the square (the burial ground included, L-B1), or inside a lot row, or [C] inside a tower. Tunnels (all uses) and [C] terraces are exempt.
11. **Fronting**: every placed plot of uses 11 to 15 and 17 to 23 ([C] and 24 to 30, r4 to 32) fronts by its class (3; as built, R-6: 27 as a use in M, 30, 31 and 32 as plots not in M); `plans.landmarks_unreached` = 0.
12. **Lots**: lot rows do not overlap one another, any plot or [C] any tower (no raster point strictly inside two of them); no raster point of a lot row is wet or on a reserved cell (a burial ground's reserved cell is its own tomb's, 5.6); every lot row fronts its `ref` line (3; [C] a below lot row its gallery, at n = `tunnel` + 2 `front_m`); a surface lot row's four corners are built; [C] a below lot row's corners are inside the footprint and none of its raster points is built.
13. **Floor**: every plan of a kind with `square_floor_<kind>` ≥ 6 has a square ([C] a below square counts), or is counted in `plans.floor_missed`; every plan has min(`civic_<kind>`, list length) civic plots, or the shortfall is counted in `plans.civic_unplaced`.
14. **Tunnels**: every tunnel lies inside its footprint or near it; every below plot has a tunnel chain ending at C.
15. **Anchor** ([C] r5 restated). (i) A plan with `sliver` 0 or 5: a recentred plan's footprint holds (0, 0) or is near it there; its fill is larger than f0 ([C] the fill before the needle cap of 10.9); a needle-capped plan holds (0, 0) or is near it (L-C9, no exemption). A stored world does not show which plans were recentred, so the C++ scan reports (does not fail) such a plan whose footprint misses its anchor; this half is bound by the golden's per-plan hashes and by the reference's `check-world`. (ii) A plan with `sliver` 1 to 4 (the scan reads it from the column and fails on a breach): C is inside its footprint; cx² + cy² ≤ (max(`sliver_move_max_m`, `centre_max_m`, 48) + 1)² (R-15); the cell of O_s + C has the anchor cell's `region` value; and (0, 0) is inside its footprint or near its boundary, or the plan has its link (invariant 29). The anchor cell never moves.
16. [C] **Veil**: veil > 0 exactly for standing plans whose owner kit has `veil_m` > 0, and then veil = that `veil_m` and veil_welcome = max(veil, the owner kit's `veil_welcome_m`).
17. [C] **Gate-only** (r4 amended): a gate-only plan has no wall part and every r on its build ring ≤ `gate_only_m`. r4 stores `form` (10.2 (d)), so the C++ scan now tests: `form` 2 ⇒ no wall part and no tower; `form` > 0 only for a non-empty plan whose founder kit has `gate_only_mm` > 0 and `above` < 1000, and then always (form 0 is not allowed for such a plan); `plans.gate_only` = the number of form-2 plans. The ring bound and the relief test stay with `check-world`, the golden's per-plan hashes and PL7 (`verify`).
18. **Dry** (L-B6, R-3): with `frontage` 1, every plot (every use, below plots and the burial ground included) and, always, every lot row is dry at every metre (2). [C] towers and below lot rows likewise.
19. [C] **Galleries**: every gallery's first point is a build-ring point W_k of its plan, its second lies on the same ray, every sample is inside the footprint or near it and not open water, and none lies strictly inside a below plot.
20. [C] **Towers** (r4, L-C1): every metre point of every tower is inside the map and dry, it is street-clear, and no two towers overlap (no raster point strictly inside both); a plan with no wall part has no tower.
21. [C] **Dwellings**: with `dwelling_floor` 1, every plan of kind 2 to 5 of a dwelling kit has at least one dwelling or is counted in `plans.dwelling_missed`.
22. [C] **Great building** (r4 amended): with `great_<kind>` = 1 and the founder kit's `great` > 0, a plan has a plot of use 11, 27 or 30, or is counted in `plans.great_missed`; a use-30 plot exists only on a plan of such a kind with no plot of use 11 or 27, at most one per plan, and its ref is the founder kit's `great`.
23. [C] **Arcs**: every arc piece has at least 2 distinct points and every sample built and dry (no crossing is invariant 10).
24. [C] r4 **Governing house**: with `gov_<kind>` = 1, `great_<kind>` = 0 and the founder kit's `great` > 0, a plan has a plot of use 11, 27 or 31, or is counted in `plans.gov_missed`; a use-31 plot exists only on a plan of such a kind with no plot of use 11 or 27, at most one per plan, and its ref is the founder kit's `great`. No plan has both a use-30 and a use-31 plot.
25. [C] r4 **Guild halls**: a plan's plots of use 32 have distinct refs in 1..n_g (10.14), none when the founder kit's `guild_halls` is 0; the plots placed plus the plan's shortfall equal n_g (the sum of shortfalls over the world is `plans.guild_hall_unplaced`, checked by PL7 and `check-world`; the scan checks refs and the bound n_g).
26. [C] r4 **Shop rows**: `width` 1 only on kind-12 parts of a plan where 10.15 applies; there every lot row that meets (s1) or (s2) is a shop row, and every shop row meets (s1) or (s2), or is a floor promotion, and then every lot row the floor order places before it is a shop row too; with f = `shops_<kind>`, the plan has min(f, its number of lot rows) or more shop rows (fewer only when it has fewer than f lot rows, and then every lot row is a shop row and the plan counts in `plans.shop_missed`). As checked (L-C11, test reading C-31): the stored set of shop rows equals exactly the set 10.15 gives.
27. [C] r4 **Every new plot** of uses 31 and 32 obeys invariants 10, 11, 14 (when below) and 18, as the [B] plots do.
28. [C] r5 **No sliver**: every non-empty plan's stored footprint passes `plan_sliver_test` (10.16.1, with `radius`, the plan's kind and the meta tuning), or the plan has `sliver` 5; `sliver` is 0 on an empty plan; each of `plans.sliver_moved` .. `plans.sliver_failed` equals the number of plans with its value. With the shipped tuning `plans.sliver_failed` is 0 (PC27).
29. [C] r5 **Link**: a plan has at most one street of use 8, and has one exactly when `sliver` is 1 to 4 and (0, 0) is neither inside its footprint nor near its boundary. Its two points are the midpoint of one of its gate parts (G_g of 8.2) and (0, 0); no sample is open water; every run of river samples lies under a bridge part of use 8, and every bridge of use 8 lies under a street of use 8 (L-C24, R-17); no sample q with 4|q − G_g|² > 36 is built; its ref is that gate's ref (R-14).

## 23. Targets (1024 defaults; A = seeds 0–99, B = 100–199, each measured; X = 2048 seeds 0–9, reported)

### 23.1 Bounds

**Measured at 0.56.0** (the last column of each table below; A / B): from validation (`p6-08c-kit-character-validation.md`, reference census with the shipped tuning, 200 worlds at 1024) where it gives the value, else from the integration census after the sliver rule (integration notes 12.4), after the fix round (11.4), or of the r4 build (7), in that order. A value marked **†** is of the r4 build (integration notes 7, before the room rule of L-C16 and the sliver rule; 11.4 found the lines it did not list unchanged within 0.3 points) and was not re-measured after r5. "Not measured" means no review gives the number. A bound marked **restated** was changed by the ruling named.

Restated from P6-08 25 (only those that change):

| # | Target | Bound | 0.56.0 A / B |
|---|---|---|---|
| PN1 | invariants 1 to 15 and 18 ([C] 1 to 23; r4 1 to 27; r5 1 to 29) | hard, every world of A, B, X | 0 / 0 failures; `check-world` 0 differences on seeds 0 to 39 at 1024, 0 to 9 at 512 and the eight sliver worlds; X: seed 3 at 2048 passes (`verify` and the slow scan), seeds 0 to 2 and 4 to 9 at 2048 not measured |
| PN2 | identity | `hash --detail` differs from 0.54.0 only in `file`, `schema`, `table meta`, `table plan_kit`, `table site_plan`, `table plan_part` ([C]: the same lines, and only those, against 0.55.0; both history reports identical) | holds on seeds 0, 1 and 2 at 1024; the identity golden `p6-08c-identity.txt` holds |
| PN4 | size | as P6-08; the reach share (60% of 2 R_s) at least 92% pooled (0.54.0: 92.5%, 92.9%; recentring may only raise it) | 99.9% / 100% † |
| PN5 | seats | seat placed in ≥ 99% of capitals' plans pooled; unplaced landmarks ≤ 2% pooled (unchanged) | 99.91% / 100%; unplaced 0.59% / 0.43% |
| PN10 | rays cut | median `rays_cut_permille` **50 to 500** (L-B13; was 80 to 500): recentring moves a centre away from water, neighbours and slopes, so fewer rays are cut; plans with a cut ray ≥ 20% and weaving streets that turn as P6-08 | median 73.5 / 71.0 †; turning streets 57.4% / 55.9% †; plans with a cut ray not measured |
| PN11 | file | three tables ≤ **384 KB** median at 1024 and ≤ **640 KB** in any world (was 256 and 400). [C]: ≤ **256 KB** median and ≤ **400 KB** in any world of A and B (0.55.0: 132 KB and 204 KB). r4 keeps both bounds: its additions are one governing house per town without a seat, a great building per city and hold without a seat, one to four guild halls per town, city and hold (each a plot of about 25 bytes, with an access lane or tunnel of about 15), a shop mark in a column lot rows already store, and one column of `site_plan`; an estimate (not a measurement) is a few KB per 1024 world; validation measures it | median 176 / 184 KB, max 291 / 283 KB; seed 0 file 7,225,344 bytes (+28,672 on 0.55.0) |
| PN12 | time | `generate` seed 0 release: ≤ 0.54.0 + 1.5 s processor at 1024; `PlanIndex::load` ≤ **300 ms** at 1024 for P6-08b (L-B14; was 200 ms). [C]: `generate` ≤ 0.55.0 + 1.0 s processor at seed 0, 1024, release, measured back to back on one machine; `PlanIndex::load` (no PL7) ≤ **150 ms** on each of seeds 0 to 9 at 1024; `report --db` with `verify` ≤ 0.55.0's `report --db` + 1.5 s wall at seed 0, 1024 | `generate` seed 0: +0.04 s at r4 back to back (26.76 s against 26.72 s); the r5 fields cost nothing measurable (28.01 s against 28.02 s with them absent); back to back against 0.55.0 after r5: 27.03 s against 27.00 s (validation's 31.0 s against 27.2 s compared a position-independent build, configured with the Godot extension, with a plain one). `PlanIndex::load` 30 ms on seed 0 (29 and 31 ms on seeds 58 and 146), seeds 1 to 9 not measured; `verify` 187 ms on seed 0; `report --db` with `verify` 0.57 s against 0.55 s at r4 |

New (B for P6-08b, C for P6-08c):

| # | Target | Bound | 0.56.0 A / B |
|---|---|---|---|
| PB1 | landmark and civic plots that front (3) | **100%, hard** (`landmarks_unreached` 0 in every world) | 100% / 100% (invariant 11 in PN1) |
| PB2 | plots and lot rows crossed by a street (invariant 10) | **0, hard** | 0 / 0 |
| PB3 | standing towns and cities with a square | **≥ 99.9% pooled, and no world with more than one town or city without a square** (L-B9; was 100% hard); villages **≥ 99.5%** pooled; dwarven fortresses reported (to P6-08c, 10.2) | 7,553 of 7,555 / 7,847 of 7,848 †; worlds with more than one and villages not measured; dwarven fortresses: PC6 |
| PB4 | standing towns with ≥ 3 civic plots, cities with ≥ min(5, list length), villages with ≥ 1 | as PB3 (L-B9; was 100% hard) | towns 4,526 of 4,531 / 4,719 of 4,719 †; cities and villages not measured |
| PB5 | uses 11 to 13 fronting a main street or the square **directly** | ≥ 85% pooled; the rest by an access lane | not measured |
| PB6 | plans with fill < 500 / < 250 (2) | ≤ 10% / ≤ 0.5% pooled; **restated** by r5 (L-C21): fill below `sliver_fill_permille` 0 but for `sliver` 5 | < 500: 0.45% / 0.36% †; below 250 with `sliver` ≠ 5: 0 / 0 |
| PB7 | lots per standing plan by kit and kind | reported (median, minimum) | not measured |
| PB8 | **poorest plan** | towns of the human, orc, elf and goblin kits with ≥ 12 lots: **≥ 80% pooled** (L-B10; was ≥ 98% of every town, city and village of a lot kit at 12, 30 and 4 lots); city and village floors and the minimum reported | replaced by PC12 for [C] |
| PB9 | **poorest world** | P6-08 PN9's floors, plus: its largest standing plan has a square, ≥ 3 civic uses and ≥ 20 lots; ≥ 4 distinct civic uses in the world; reported: the minimum of each | square, civic uses, lots, distinct civic uses: 1, 3, 37, 6 / 1, 3, 28, 6 (lots after the fix round, the rest †) |
| PB10 | field gates with open water within `gate_shore_m` beyond the ring | 0, hard (invariant 9) | 0 / 0 (PN1) |
| PB11 | recentred plans | reported; plans whose fill fell by recentring 0 (invariant 15) | not measured |
| PB12 | unplaced burial grounds (5.6) | ≤ 5% of those due, pooled (L-B1) | 3.41% / 2.38% † |
| PB13 | plots and lot rows with a wet metre point (invariant 18) | 0, hard (L-B6) | 0 / 0 |

[C] targets. "Pooled" is A and B together; each is measured on A and B separately and reported for both. "Across" of a plan is max over k = 0..7 of (b_k + b_{k+8}) of its build ring, recomputed by the reference (the surface polygon's points W_k for a below kit, the build ring otherwise).

| # | Target | Bound | 0.56.0 A / B |
|---|---|---|---|
| PC1 | main streets of grid kits along grid directions (every segment's bearing in {k0, k0+4, k0+8, k0+12}, or the last segment within dist16 1) | ≥ 90% pooled | 90.5% / 90.0% † |
| PC2 | standing goblin towns and cities with ≥ 1 arc (use 7) | ≥ 90% pooled | 93.0% / 91.9% † |
| PC3 | standing faerie plans of kind 2 to 4 with ≥ 6 trunks; r4 (L-C5): standing faerie villages and towns (kinds 2 and 3) with ≥ 6 trunks | ≥ 95% pooled (**restated**, L-C5: of villages and towns; cities reported) | 98.5% / 98.9% †; cities not measured |
| PC4 | faerie towns smaller | median across of standing faerie towns ≤ 70% of human towns' (pooled) | 100 m against 168 m (60%) / 96 m against 164 m (59%) † |
| PC5 | veil | hard by invariant 16; veiled plans per world reported; every sample with a standing faerie-held plan has a veiled plan | 0 / 0 failures (PN1); veiled plans per world not measured in A and B (2 to 11 per world in the critic's seeds 200 to 211) |
| PC6 | dwarven holds | standing dwarven fortresses (founder kit dwarf, kind 5) with a square (surface or below) **≥ 99.9% pooled, and no world with more than one without** (0.55.0: 178 and 168 without); gate-only plans (r4: `form` 2, mountain) **65% to 85%** of standing dwarf-founded towns, cities and fortresses pooled (r3: 10% to 60%; Paul, 2026-12-19; calibrated by the quantile rule of 10.13), each sample reported, and the share per world reported (no bound per world: 10.2 (b)); every below plot with a tunnel chain (hard, invariant 14); r4: every form-2 plan of kind 3 to 5 has a square, a governing building (11, 27, 30 or 31), its civic plots and ≥ 1 dwelling, counted as PB3, PB4, PC15, PC22 and PC12 count them | fortresses without a square 0 of 699 / 0 of 729; gate-only 524 of 732 = 71.6% / 543 of 780 = 69.6%, pooled 1,067 of 1,512 = 70.6% (in band); share per world not measured in A and B (30% to 100% in the critic's 12 worlds); form-2 floors as PB3, PB4, PC15, PC22, PC12 |
| PC7 | human and orc cities: distinct landmark and civic uses (11 to 15, 17 to 30; r4 to 32) per standing city | median ≥ 6 (0.54.0: none above 3 in the critic's ten worlds) | median 8 / 8 † |
| PC8 | elf plans with relief ≥ 2 `terrace_mm` (max − min of h over C and the W_k) that have a terrace | ≥ 80% pooled | 86.2% / 84.0% † |
| PC9 | standing plans with a realm that qualifies for an old seat (10.7.2) that have one placed | ≥ 95% pooled | 100% / 100% † |
| PC10 | towers | walled orc plans with ≥ 4 towers ≥ 95% pooled; walled human plans with ≥ 2 towers ≥ 90% pooled (unchanged by L-C1, which lets towers project past the footprint so that they can be met; impl note 14 measured 4 of 91 and 81% under r3's rule) | orc 99.8% / 99.2%, human 99.9% / 100% † |
| PC11 | **races distinct** (proxy): per plan 9 flags (wall part; ring street use 2; grid street use 3; below plot or tunnel; narrow lots: the first surface lot row's front length div its count ≤ 5 m; trunk ring; terrace; arc use 7; below lot row); for every pair of kits both founding standing plans of kind 2 to 4 in a world, their modal flag vectors differ in ≥ 2 flags | 100% of pairs in A and B | not measured (the reference does not compute it: test reading C-19) |
| PC12 | **dwellings** (10.10) | standing towns and cities with no dwelling: **0 in A and 0 in B**, hard for every plan (L-C21); standing villages with ≥ 1 dwelling ≥ 99% pooled; standing towns with ≥ 12 dwellings, by founder kit: human, orc, elf ≥ 80%, goblin ≥ 90% (0.55.0: 84.0% and 82.8% with ≥ 12 lots), dwarf ≥ 90%, faerie ≥ 80%, each pooled | without a dwelling 0 / 0; ≥ 12 dwellings: goblin 99.8% / 100.0%, elf 91.0% / 89.3%, orc 90.8% / 91.9%, human 97.6% / 97.4% †, dwarf 96.9% / 98.0% †, faerie not measured; villages not measured |
| PC13 | goblin cities wider | standing goblin cities with across ≥ 60 m: ≥ 95% pooled | 100% / 100% † |
| PC14 | dwarven courts by population | median across of standing dwarven plans of population ≥ 4,000 that are not gate-only (r4: `form` 1, hill): ≥ 36 m (the critic's hold of 5,770 had a court about 30 m across); r4: the count of such plans is reported, since hill plans are now about a quarter | 40 m (25 plans) / 36 m (26 plans) † |
| PC15 | **great buildings** (r4 restated) | standing cities and fortresses with a plot of use 11, 27 or 30: **0 without, in A and in B**, hard for every plan (L-C21; r3: ≥ 99% with uses 11 to 15 or 24 to 30); `great_missed` reported; cities with a history landmark (11 to 15, 24 to 29) reported; the share of cities and fortresses whose governing building is a seat or old seat reported | 0 / 0 without; governed from a seat or old seat 19.6% / 19.9%; `great_missed` and cities with a history landmark not measured after r5 |
| PC16 | the seat by the square | **restated** (L-C20): governing houses (31) that front the square or have their centre within `seat_near_permille` × R_s of C ≥ 90% pooled; seats, old seats and great buildings ≥ 60% pooled (r4 had ≥ 90% for all four uses together) | all four together 88.5% / 88.3% (reported); governing houses 97.4% / 97.2%; seats 73.5% and great buildings 62% (integration notes 11.4, not split by sample) |
| PC17 | mine heads | standing plans with a mine site (kind 3, `settlement` s) in force at Y_s that have a mine head: ≥ 90% pooled; chapter houses per world reported | 100% / 100% †; chapter houses per world not measured |
| PC18 | lots that vary | lot rows of the elf and human kits whose lot width (front length div count) or depth differs from the kit's `lot_w` or `lot_d`: ≥ 60% pooled | 96.5% / 96.5% † |
| PC19 | needles | **restated** by r5 (L-C21): plans with fill below `sliver_fill_permille` (250) 0 but those with `sliver` 5 (was ≤ 0.5% pooled, PB6 carried); the critic's needle (seed 4 at 1024, settlement 34) has max r_k ≤ max(2.5 × its lower median r, 16); `needle_capped` reported | 0 / 0; `needle_capped` 21 / 16, `needle_undone` 8 pooled; the critic's needle not measured |
| PC20 | orc lots per block | median lots of standing orc towns ≥ 1.5 × the 0.55.0 median on the same seeds (validation measures both) | 46 / 47 †; the 0.55.0 median not measured, so the bound is not checked |
| PC21 | **poorest plan and world** (Paul's principle; PB9 restated; r4 amended) | the poorest world's largest standing plan has a square, ≥ 3 civic uses, ≥ 20 dwellings, a governing building (11, 27, 30 or 31), ≥ 1 guild hall and ≥ 1 shop row (≥ 1 market for a faerie plan); ≥ 4 distinct civic uses in the world; for every kit founding a standing town in a sample, its town minimum of dwellings ≥ 1 (PC12); **poorest plan** per kind: every standing town has a governing building (PC22), every standing city and hold one (PC15); reported: the minimum of each, and the poorest plan per kit and kind with its settlement id; stays reported (L-C20) | poorest largest plan: seed 48 settlement 73: square 1, civic uses 2, dwellings 8 (below 3 and 20) / seed 139 settlement 80: 1, 3, 35; their governing building, guild hall and shop row not measured; town minimum ≥ 1 (PC12); per kind: PC15, PC22 hold |
| PC22 | r4 **every town governed** | standing towns (kind 3) with a plot of use 11, 27 or 31: **0 without, in A and in B**, hard for every plan (L-C21); `gov_missed` reported per sample | 0 of 4,531 / 0 of 4,719; `gov_missed` not measured after r5 |
| PC23 | r4 **guild halls** | for the five kits with `guild_halls` 1: standing towns with ≥ 1 guild hall, cities with ≥ 2, fortresses with ≥ 1: **≥ 99% pooled each** (**restated**, L-C20; r4 had 99.5%), and no world with more than one town or city short (the L-B9 form: a plan with no free slot after its governing building and civic plots cannot take one); every shortfall counted in `guild_hall_unplaced` (hard, invariant 25); the distribution of n_g and of halls placed per kind reported | fortresses 99.8% / 100%; towns 99.8% / 100% †, cities 100% / 100% †; `guild_hall_unplaced` 3 / 0; worlds with more than one short and the distributions not measured |
| PC24 | r4 **shop rows** | for the five kits with `shops` 1: standing towns and fortresses with ≥ 1 shop row and cities with ≥ 3: **hard where the plan has that many lot rows** (10.15 step 2 makes it so; invariant 26), and plans with fewer lot rows than the floor counted in `shop_missed` and reported with ids (towns: none expected, since PC12 gives every such town a lot row); shop lots as a share of lots per kind reported; standing dwarf towns and fortresses of `form` 2 with ≥ 1 below shop row ≥ 95% pooled | 100% / 100% †; shop lot shares and the form-2 below shop rows not measured |
| PC25 | r4 **faerie markets** | standing faerie towns and cities with a market (17): as PB4 (≥ 99.9% pooled, no world with more than one short) | 100% / 100% † |
| PC26 | r4 **forms** | `form` > 0 exactly on non-empty dwarf-founded plans, and `gate_only` = the number of form-2 plans, in every world (hard, invariant 17 and PL6); the report's `hill`, `mountain` and `mountain_p_standing` lines agree with the census | holds (invariant 17 in PN1; PL6 in every `report`); the report lines against the census not measured separately |
| PC27 | r5 **no sliver** | plans with `sliver` 5 (`plans.sliver_failed`): **0 in every world of A and B, hard** (a miss goes to the lead with the plan ids, as PC12); each of the eight plans of 10.16 (32/123, 40/67, 53/27, 85/21, 58/132, 108/96, 126/99, 146/116) has `sliver` 1 to 4 and passes, reported with its step; X reported | 0 / 0; the eight plans with their steps in 10.16.7; X: seed 3 at 2048 `sliver_moved` 3, no other step, none failed |
| PC28 | r5 **moved plans** | **restated** (L-C23, R-16): plans the ladder moved (`sliver` 1 to 4) with cx² + cy² > 81²: **at most 1% of non-empty plans pooled** (a reported bound: a miss goes to the lead with the numbers, 10.16.7, and is not tuned in a loop); recentring (4.1) is not counted; plans per ladder step and per founder kit, `moved_max`, and `sliver_forced` reported per sample | 59 of 11,180 = 0.53% / 48 of 11,246 = 0.43%, pooled 107 of 22,426 = 0.48%; as first worded (`moved_far`, every plan beyond 80 m) 4.14% / 3.89%; steps and kits in 10.16.7; `moved_max` 240 / 240 m; `sliver_forced` not given by sample (steps (c), (d) and failed 0 pooled) |
| PC29 | r5 **links** | every plan that needs a link has one (hard, invariant 29); links per world reported | 0 / 0 missing; links in 97 worlds of 200, at most 8 (seed 146) |

**PC12, PC15 and PC22 are hard for every plan** (r5, L-C21): L-C19, which exempted plans with fill below 250 per mille or a capped needle, is withdrawn. PC19's first bound and PB6's second become: plans with fill below `sliver_fill_permille` (250 shipped) 0 but those with `sliver` 5, which PC27 bounds at 0.

PB1 to PB13 hold for [C] as stated for [B], with PB8 replaced by PC12, and PN3 to PN13 as restated. **Slivers and plans below the floor** (30 (a); r5 replaces the r3 text, which accepted them under PB3 and PB4 with no further rule): 10.16 gives every plan room for its floors, and PB3 and PB4 keep their L-B9 form (≥ 99.9% of standing towns and cities and ≥ 99.5% of villages with a square and the civic floor, no world with more than one town or city below it) for what the floors still miss in a plan of enough room. [C] validation also measures, as reported values, X (2048 seeds 0 to 9: PN1, PN11, PC12) and PB7 (lots and dwellings per standing plan by kit and kind: median and minimum), which 0.55.0 left unmeasured. Calibration ([B], done): one round of three sweeps on the kit lot sizes, seeds 0 to 37 (integration notes 7). The tuning fields kept their r1 values. [C]: 10.13. Any other miss goes to the lead. As built, X was measured on seed 3 at 2048 only (128.65 s of processor time, 61.2 s wall; `report` passes; 495 plans; no floor, governing, great or shop miss) and PB7 was not measured (31).

### 23.2 As measured at 0.55.0

From the validation census (reference `census`, 100 freshly generated worlds per sample).

| # | A (0 to 99) | B (100 to 199) | Bound |
|---|---|---|---|
| PN1, PB2 invariants 1 to 15 | 0 failures | 0 | hard |
| PN3 empty plans | 0 | 0 | 0 |
| PN4 reach | 100.0% | 100.0% | ≥ 92% |
| PN5 seats placed / landmarks unplaced | 99.91% / 0.39% | 100% / 0.23% | ≥ 99% / ≤ 2% |
| PN10 rays cut median (per mille) | 73.5 | 71.0 | 50 to 500 (0.54.0: 153.5, 156.0) |
| PN10 plans with a cut ray | 39.0% | 38.4% | ≥ 20% |
| PN10 weaving streets that turn | 57.4% | 55.9% | ≥ 50% |
| PN11 three tables median / max | 132 / 204 KB | 132 / 188 KB | ≤ 384 / 640 KB |
| PN13 plans emptied by spikes | 0 | 0 | 0 |
| PB1 landmarks unreached | 0 | 0 | 0 |
| PB3 towns and cities with a square | 4,832 of 4,834 (99.96%) | 5,029 of 5,030 (99.98%) | ≥ 99.9% |
| PB3 worlds with more than one town or city without a square | 0 (2 worlds with one) | 0 (1 world with one) | 0 |
| PB3 villages with a square | 2,720 of 2,728 (99.7%) | 2,824 of 2,833 (99.7%) | ≥ 99.5% |
| PB4 civic floor: villages / towns / cities | 2,720 of 2,728 / 4,529 of 4,531 / 303 of 303 | 2,824 of 2,833 / 4,719 of 4,719 / 311 of 311 | as PB3 |
| PB5 direct fronting | 99.9% | 99.9% | ≥ 85% |
| PB6 fill < 500 / < 250 | 0.45% / 0.28% | 0.36% / 0.23% | ≤ 10% / ≤ 0.5% |
| PB8 towns of the human, orc, elf, goblin kits with ≥ 12 lots | 3,926 of 4,476 (87.7%) | 4,022 of 4,653 (86.4%) | ≥ 80% |
| PB8 elf / goblin towns with ≥ 12 lots | 365 of 398 / 2,588 of 3,079 | 350 of 392 / 2,675 of 3,231 | reported |
| PB9 poorest world: square, civic uses, lots, distinct civic uses | 1, 3, 31, 6 | 1, 3, 30, 6 | 1, 3, 20, 4 |
| PB10 shore gates | 0 | 0 | 0 |
| PB11 recentred / fill fell | 1,807 / 0 | 1,785 / 0 | reported / 0 |
| PB12 burial grounds unplaced | 6 of 176 (3.41%) | 4 of 168 (2.38%) | ≤ 5% |
| PB13 wet metre points (burial, civic, lot, plot, square) | 0 | 0 | 0 |
| standing dwarven fortresses without a square (L-B11) | 178 | 168 | to P6-08c |

Cost at seed 0, 1024, release: `generate` 27.00 s processor and 10.2 s wall (0.54.0 on the same machine: 26.94 s and 10.4 s). World file 7,196,672 bytes (+41 KB). `PlanIndex::load` 130 to 174 ms on seeds 0 to 9 but seed 4, 238 ms (0.54.0: 103 ms on seed 4).

**Poorest world** (PN9, PB9): seed 8 in A and seed 111 in B, each with one square, three gates, walls, a seat, a temple or guild house and a ruin plan; its largest standing plan has a square, 3 civic uses and 31 (30) lots, with 6 distinct civic uses in the world.

**Poorest plan**: both samples hold a standing town with no lot (A: the elf, goblin and human minimum is 0; B: 1, 0 and 1). The smallest lot counts of standing cities are, for elf, goblin, human and orc, 85, 80, 74 and 121 (A) and 70, 78, 87 and 106 (B). Dwarf and faerie plans have no lots (7). The world critic's poorest plans on seeds 0 to 11: village, faerie w5 p91 (two slivers, no square, nothing else); town, dwarf w0 p62 (4,579 people: ring, square, three small plots, no lots, no halls below); city, goblin w7 p20 (7,130 people, about 60 m across, 80 lots); hold, goblin w4 p34 (a needle about 12 m wide). None is empty.

Not measured: X (2048), PB7's medians by kit and kind (the critic's quartiles on seeds 0 to 11: human towns and cities 6 to 291 lots, orc 0 to 48, goblin 0 to 79, elf 2 to 73).

## 24. Worked example (heights and the plan invented, arithmetic exact)

The example uses r1's human lot size, `lot_w` 8 and `lot_d` 14, which the hand grids `b_temple_front_lots` and `b_lot_run_max` pin; the shipped human kit is 6 × 12 (12).

A main street of width w = 6 runs straight west from A = (60, 0) to B = (20, 0). Samples (P6-08 8): n = max(40, 0) = 40, q_t = A + (rnd(−40 t, 40), 0) = (60 − t, 0), t = 0..39, then B.

**Frontage slot of a temple** (a = 16) at t = 20: q_20 = (40, 0). d = bearing(q_22 − q_18) = bearing((38, 0) − (42, 0)) = bearing(−4, 0) = **12**. Right side σ = +4: direction 16 mod 16 = 0 (north). e = (6 + 1) div 2 + 1 + 16 div 2 = 3 + 1 + 8 = **12**. off(12, 0) = (rnd(0, 1024), rnd(−12288, 1024)) = (0, (−24576 + 1024) div 2048) = (0, −23552 div 2048) = (0, **−12**) (−11.5 rounds to −12 by floor). S = (40, −12), axis 12. With h = 8: off(8, 12) = ((−16384 + 1024) div 2048, 0) = (−15360 div 2048, 0) = (−8, 0); off(−8, 12) = ((16384 + 1024) div 2048, 0) = (17408 div 2048, 0) = (8, 0); off(8, 0) = (0, −8); off(−8, 0) = (0, 8). Corners in plot order (+,+), (+,−), (−,−), (−,+):
c_0 = S + (−8, 0) + (0, −8) = **(32, −20)**, c_1 = S + (−8, 0) + (0, 8) = **(32, −4)**, c_2 = S + (8, 0) + (0, 8) = **(48, −4)**, c_3 = S + (8, 0) + (0, −8) = **(48, −20)**.

**Fronting test** (3, `front_m` 3, n = w + 2 × 3 = 12): sample q_20 = (40, 0) against side (c_1, c_2): B − A = (16, 0), L2 = 256; P − A = (8, 4); t = 8 × 16 + 4 × 0 = 128, and 0 < 128 < 256; cross(B − A, P − A) = 16 × 4 − 0 × 8 = 64; 4 × 64² = 16,384 ≤ 12² × 256 = 36,864: **fronts** (the plot edge is 4 m from the centre line; the street's edge is 1 m away). Street-clear: every street sample has y = 0 and the plot spans y −20 to −4. Raster: the street marks p with 4|p − q|² ≤ 36, so the plot's nearest raster row (y = −4) has 4 × 16 = 64 > 36 and is free.

**One lot run** on the left side (σ = −4: direction 8, south) of the same chord, `lot_w` 8, `lot_d` 14. L = isqrt(1600) = 40, n_s = 40 div 8 = 5; F_l = (60 + rnd(−40 × 8 l, 40), 0) = (60 − 8l, 0). e = 7 div 2 + 1 = **4**; off(4, 8) = (0, (8192 + 1024) div 2048) = (0, 9216 div 2048) = (0, **4**) (4.5 → 4); off(18, 8) = (0, (36864 + 1024) div 2048) = (0, 37888 div 2048) = (0, **18**) (18.5 → 18). Lot 0 = ((60, 4), (52, 4), (52, 18), (60, 18)). Say lots 0 and 1 fit and lot 2 (x 44 to 36) holds a raster point marked by a lane: rows [0, 1] and [3, 4]:
- row 1: points **(60, 4), (44, 4), (44, 18), (60, 18)**, use **2**, ref the street's seq; its front edge is 4 m from the centre line, so it fronts (4 × (cross)² for q = (52, 0) against ((60, 4), (44, 4)): B − A = (−16, 0), P − A = (−8, −4), t = 128, cross = (−16)(−4) − 0 = 64, 16,384 ≤ 36,864).
- row 2: points (36, 4), (20, 4), (20, 18), (36, 18), use 2.
Blob of row 1: n = 4 → `04`; (60, 4) → zigzag 120, 8 → `78 08`; Δ (−16, 0) → 31, 0 → `1F 00`; Δ (0, 14) → 0, 28 → `00 1C`; Δ (16, 0) → 32, 0 → `20 00`: **`04 78 08 1F 00 00 1C 20 00`** (9 bytes). `lot_quads` splits row 1 (n = 2) at i/n of each edge: front x = 60 + rnd(−16 × 1, 2) = 60 − 8 = 52, back likewise, so lot 0 = (60, 4), (52, 4), (52, 18), (60, 18) and lot 1 = (52, 4), (44, 4), (44, 18), (52, 18), the lots of step 2.

### 24.1 [C] example: court, lot variation, L-street (arithmetic exact)

Court (10.2 (a)): above, with P = 5,770, R_s = 50, `court_m2k` 340: Rc = 24, a_s = 480. On a ray with r_k = 52 and the wall inset 4: b_k = (52 × 480 div 1000) div 2 × 2 − 4 = (24960 div 1000 = 24) div 2 × 2 − 4 = 24 − 4 = **20** (0.55.0: (15 div 2) × 2 − 4 = 14 − 4 = 10).

Lot variation (10.11), elf v = 3: with a draw x = 1,000,003 (any value; the test writer takes the true draw from the reference): x mod 7 = 1,000,003 − 7 × 142,857 = 1,000,003 − 999,999 = 4, so lw' = max(4, 8 + 4 − 3) = **9**; x div 7 = 142,857, 142,857 mod 7 = 142,857 − 7 × 20,408 = 1, so ld' = max(4, 12 + 1 − 3) = **10**.

L-street (10.6) with k0 = 0: DX/DY of directions 0, 4, 8, 12 are (0, −1024), (1024, 0), (0, 1024), (−1024, 0). G_k = (30, −40), C = (0, 0): C − G_k = (−30, 40); dot = −40960, −30720, 40960, 30720, so a1 = 8 (south, +y); of a1 + 4 = 12 (dot 30720) and a1 + 12 = 4 (dot −30720), a2 = 12. L1 = plan_rnd(40960, 1024) = 40; Q = G_k + off(40, 8) = (30, −40) + (0, 40) = **(30, 0)**. The street is (30, −40), (30, 0), (0, 0): south along x = 30, then west along the grid street y = 0 through C.

### 24.2 [C] r5 example: the sliver test and the floor shape (arithmetic exact)

A town with R_s = 50, shipped tuning: need = min(40, 50) = 40, `sliver_fill_permille` 250. Offsets about C = (0, 0) by off of P6-08 2, with rnd(a, 1024) = (2a + 1024) div 2048.

**A footprint of 16 equal rays r = 16** (a plan squeezed on all sides). 392 × 16 = 6,272: (12,544 + 1,024) div 2,048 = 13,568 div 2,048 = 6; −6,272: (−12,544 + 1,024) div 2,048 = −11,520 div 2,048 = −6 (floor of −5.625). Likewise 724 × 16 = 11,584 → ±11, 946 × 16 = 15,136 → ±15, 1,024 × 16 = 16,384 → 16 and −16 (33,792 div 2,048 = 16; −31,744 div 2,048 = −16). Points V_0..V_4 = (0, −16), (6, −15), (11, −11), (15, −6), (16, 0), and the rest by symmetry. cross(V_0, V_1) = 0 × (−15) − (−16) × 6 = 96; cross(V_1, V_2) = 6 × (−11) − (−15) × 11 = 99; cross(V_2, V_3) = 11 × (−6) − (−11) × 15 = 99; cross(V_3, V_4) = 15 × 0 − (−6) × 16 = 96; a quadrant gives 390, so area2 = 1,560. fill = 1,560 × 1,000,000 div (6,284 × 2,500) = 1,560,000,000 div 15,710,000 = **99**. across: k = 0: |(0, −16) − (0, 16)| = 32; k = 2: |(11, −11) − (−11, 11)|² = 22² + 22² = 968, isqrt = **31**; the minimum over k = 0..7 is 31. 99 < 250 and 31 < 40: it **fails**.

**The floor shape** (10.16.3, mode F) at the same centre, nothing in the way: R_f = ((50 × 600 div 1000) div 2) × 2 = 30. 392 × 30 = 11,760 → (23,520 + 1,024) div 2,048 = 11 and (−23,520 + 1,024) div 2,048 = −22,496 div 2,048 = −11; 724 × 30 = 21,720 → 44,464 div 2,048 = 21 and −42,416 div 2,048 = −21; 946 × 30 = 28,380 → 57,784 div 2,048 = 28 and −55,736 div 2,048 = −28; 1,024 × 30 = 30,720 → 62,464 div 2,048 = 30 and −60,416 div 2,048 = −30. V_0..V_4 = (0, −30), (11, −28), (21, −21), (28, −11), (30, 0). cross: 0 × (−28) − (−30) × 11 = 330; 11 × (−21) − (−28) × 21 = 357; 21 × (−11) − (−21) × 28 = 357; 28 × 0 − (−11) × 30 = 330; a quadrant 1,374, area2 = 5,496. fill = 5,496,000,000 div 15,710,000 = **349**. across: k = 0 and 4: 60; k = 1 and 3: |(22, −56)|² = 3,620, isqrt 60; k = 2: |(42, −42)|² = 3,528, isqrt **59**. 349 ≥ 250 and 59 ≥ 40: it **passes**.

## 25. Tests

### 25.1 CTest entries (as registered)

P6-08b (P6-08c adds the same set with `-p608c`):

| Entry | Content |
|---|---|
| `worldgen-tests-plans-p608b` | `derive_plans_p608b_test.cpp`: data (new kit fields and ranges, distinct civic entries, absent defaults, content hash with defaults), schema 31 refusal of 30, the 109 meta keys, PL3, PL5, PL6 (A1: `r_min` > `r_max` in meta gives `meta differs` with no abort on the debug presets; an out-of-range value gives `meta differs`), PL7 on corrupt copies (exact messages, first error), report v14, `render --plan` decay styles, legend rows. The end-year corruption is dropped (R-9); the order check has no test of its own (L-B5) |
| `worldgen-tests-plans-p608b-unit` | `derive_plans_p608b_unit_test.cpp`: within-test at each of its three cases; fronts_line and fronts_square at the bound and one past it; fill of a full 16-gon and of a half disc; recentring; gate_shore at 16 and 32; frontage slot generation; keys per use; access lanes; tunnels; the 5.5 cut; floor steps; civic order and n_c with a short list; lots; `split_runs` closed with one sample (A2, through `plan_split_runs`); the 24 example |
| `worldgen-tests-plans-p608b-golden` | `derive_plans_p608b_golden_test.cpp`: the golden file (every case has its lines, plans-054 equals 0.54.0, the hand grids; plans-small seeds 0 to 4 at 512; the fixtures; the engine's fact lines of the hand grids) |
| `worldgen-tests-plans-p608b-property-a` | shipped seeds 0 to 4 at 512: invariants 1 to 15 with an independent scan; seed 0 equal at 1 and 4 threads |
| `worldgen-tests-plans-p608b-property-b` | shipped seeds 5 to 9 at 512 and the fixtures of 25.4; seed 5 at 1 and 4 threads |
| `worldgen-tests-slow-plans-p608b` | label `slow`, suite `plans-p608b-slow` in the golden test file: shipped seeds 0 and 1 at 1024 (the golden's), seed 3 at 2048 (invariants 1 to 15). It took 132 s alone on `linux-gcc-release` (bound 30 minutes) |
| `worldgen-cli-tests-plans-p608b` | `cli_plans_p608b_test.cpp`: report v14 lines against the stored tables and meta, `render --plan` on a ruin of decay 3 or 4 and a dwarf hold with halls below. Its slow suite `plans-p608b-cli-slow` (identity of every non-plan table, every layer and both history reports against 0.54.0 on shipped seeds 0 and 1 at 1024) runs in `worldgen-cli-tests-slow-other` |

Registered as `SHARD` lines (`plans-p608b`, `-unit`, `-golden`, `-property-a`, `-property-b`; CLI `plans-p608b`) and `SLOW slow-plans-p608b`. Adapter `worldgen/tests/derive/p6_08b_api.hpp` with `p6_08b_api_impl.hpp` (switch `UNMAPPED_P608B_API`), checks `p6_08b_checks.hpp` (`p6_08_checks.hpp`'s `scan_invariants` gains `ScanRules`), helpers `p6_08b_property_common.hpp`.

**P6-08 cases retired at 0.55.0** (`P608_RETIRED_AT_055`): the shipped-data cases 14 and 15, the schema-30 and 78-meta-key case 16, the reader texts 18, report v13 (20), the four golden world and grid cases, and the CLI report v13 case. P6-08's unit and property cases still run on the 0.55.0 stage; `plans-054` holds 0.54.0's plans byte for byte, and `p6-08-plans.txt` is unchanged.

### 25.2 Reference

`worldgen/tests/reference/p6_08_plans_reference.py` with `--055` (`use_055()`; P6-08c adds `use_056()`), as `fa_04_orders_reference.py` did with `use_041()`: one grammar, one reference. Commands `golden`, `vectors`, `fixtures`, `selfcheck`, `check-world` (invariants 1 to 15 and 18), `census` (PB1 to PB13, PN10, PN11, fronting, crossings, floor, fill, lots by kit), `draw`, `identity`. Without `--055` it is the P6-08 reference and still reproduces `p6-08-plans.txt`. Where reference and implementation differed, the spec decided; where the spec was silent the simpler rule was taken in both (R-1 to R-11). `check-world --tuning shipped` gave 0 failures on seeds 10 to 29 at 1024 and 5 to 9 at 512.

### 25.3 Golden files

- `worldgen/tests/golden/p6-08b-plans.txt` (from the reference only): vectors (within, fronting, fill, midpoints, strictly inside, chords, lots, `lot_quads`, kit civic blobs, A2), the 24 example, the hand grids, 35 reader lines, constants, the 100 fields, 42 kit fields, 109 meta keys, absent values, and 12 world cases: plans-small seeds 0 to 4 at 512, shipped seeds 0 and 1 at 1024, plans-054, plans-frontage-off and plans-floor seed 0, plans-sliver seed 1 and the ferry root seed 251 at 512.
- `worldgen/tests/golden/p6-08b-identity.txt`, recorded with the 0.54.0 CLI: every `hash --detail` line but `file`, `schema`, `table meta` and the three plan tables, and both history reports, of shipped seeds 0 and 1 at 1024. It must not move.
- `p6-08-plans.txt` unchanged. Older goldens by L-M1 only (version, schema, report header, `table meta`): p3-01-data, p3-07-report, p4-01-timeline, p4-04-markers, p4-05-browser and p6-07a-rock re-recorded from their references; p6-02, p6-04a, p6-06a, p6-07 and p6-07b constant lines only. No non-version line moved.

### 25.4 Fixtures

`worldgen/tests/data/plans/`: `p608b-small` (the shipped content, the world cases' plans-small), **`p608b-054`** (shipped data with every field of 12 and 13 absent: `site_plan` and `plan_part` equal 0.54.0's byte for byte; `plan_kit` differs only in the new columns' defaults; held to P6-08's invariants 1 to 9 only), `p608b-frontage-off` (`frontage` 0 with lots and civic on), `p608b-floor` (narrow towns so that 6.1 steps (iii) and (iv) fire), `p608b-sliver` (a tuning and seed where recentring fires, with a tie). Hand grids B1 to B6 in `grids-p608b.txt` (not `grids.txt`), among them `b_temple_front_lots` and `b_lot_run_max`, which pin `lot_w` 8 and `lot_d` 14. Not built: an access lane to the square, a tunnel blocked by a hall, a 5.5 cut over a bridge (30 (a)). The ferry data root's plans and kits are copied from `game/data`. The [C] fixtures are in 25.6.

### 25.5 Hash cases

No case was added: the 23 cases are identical across the five Linux presets and match the golden world files. [C]: no case is added if validation finds across the 23 cases each of: a gate-only hold, a below lot row, a below square, a trunk ring, a tower, a terrace, an arc, a veiled plan, an old seat, a mine head, a chapter house, a great building, a capped needle and a dwelling-floor row, and (r4) a governing house, a guild hall (surface and below), a shop row (surface and below), a shop row by floor promotion, a hill plan and a mountain plan; the missing witnesses are gathered into at most one new case (seed found by a scan at 1024), recorded by validation. **As built: no case was added**; the 23 cases are identical over the five Linux presets and `p0`, `p1` and `p3-worlds.txt` were re-recorded from them (the empty worlds move with the data root's content hash). No case holds a moved plan with a link (31).

### 25.6 Tests for P6-08c [C]

**Entries** (registered as `SHARD` lines `plans-p608c`, `-unit`, `-golden`, `-property-a`, `-property-b`, CLI `plans-p608c`, and `SLOW slow-plans-p608c`):

| Entry | Content |
|---|---|
| `worldgen-tests-plans-p608c` | `derive_plans_p608c_test.cpp`: data (the 19 kit fields and 17 tuning fields, ranges, absent defaults, the [C] `plan_kit_values` checks each with its message, content hash with defaults), schema 32 refusal of 31, the 130 meta keys, PL2, PL3, PL5 (each new ref rule; A3: a ref of 2⁶² gives the PL5 message with no abort on the debug and asan presets), PL6, the A2 guard (an out-of-range `plans.r_max_city` near INT64_MAX gives `meta differs` from `load` with no abort under UBSan), `load` without PL7 and `verify` (a corruption that only PL7 sees: `load` passes, `verify` fails with the exact message; a PL0 to PL6 corruption fails in `load`), A1 (a world file whose `history_end_year` differs from `param.history_span` is refused by the world reader), A4 (through a seam or the reference's construction: a removed square's lane and tunnel are gone), report v15 lines |
| `worldgen-tests-plans-p608c-unit` | `derive_plans_p608c_unit_test.cpp`: court a_s at the clamp bounds and the 24.1 example; gate-only relief at the bound and one below; below square in steps (iii) and (iv); arcs: spokes, the gap bound 4, runs of ≥ 4 samples, α2; trunk positions 16 and 32, the keep test, marking; towers: gate pair, wall towers by `tower_every`, the five refusal tests; L-street: the 24.1 example, a tie in dot, the fallback walk; landmark list 24 to 29 with their sources and the in-force test at both ends; seat bands 0, 1, 2 and n = 0; the great building (placed, not placed when any landmark exists, missed); needle cap at fill just below and at `sliver_permille`; galleries (candidate choice, cut by a hall, void); below lots acceptance; lot variation (24.1); dwelling floor (a) and (b) and the miss; loops; terraces (a full ring, a run of 3, j = 0 skipped) |
| `worldgen-tests-plans-p608c-golden` | `derive_plans_p608c_golden_test.cpp`: the golden file `p6-08c-plans.txt` (every case has its lines; `plans-055` equals 0.55.0's plan rows in every column but the new ones; the hand grids through `engine_grid_lines`; the fixtures; the world cases) |
| `worldgen-tests-plans-p608c-property-a` | shipped seeds 0 to 4 at 512: invariants 1 to 23 with an independent scan; `verify` passes; seed 0 equal at 1 and 4 threads |
| `worldgen-tests-plans-p608c-property-b` | shipped seeds 5 to 9 at 512 and every [C] fixture; seed 5 at 1 and 4 threads |
| `worldgen-tests-slow-plans-p608c` | label `slow`, suite `plans-p608c-slow` in the golden test file: shipped seeds 0 and 1 at 1024 and seed 3 at 2048 (invariants 1 to 23, `verify`). **Bound 30 minutes alone on `linux-gcc-release`** (the [B] entry took 132 s); if it passes 20 minutes the 2048 case moves to its own entry `-slow-plans-p608c-b`. As built it took 82 s, and 107.8 s with the r5 seeds; no split. Its first failure (seed 3 at 2048, plan 475, plot 24) was a test helper's (L-C18): `ring_c` recovered the surface radius by the first radius whose point matched, where 10.2 (a) and P6-08 8 give an even radius `(r_k × a_s div 1000) div 2 × 2`; the helper now seeks the even radius first |
| `worldgen-cli-tests-plans-p608c` | `cli_plans_p608c_test.cpp`: report v15 lines against the stored tables and meta; `report --db` on a copy with one plan point moved fails as 17 says; `render --plan` on a gate-only hold, a plan with below lot rows and a veiled plan. Its slow suite `plans-p608c-cli-slow` (identity of every non-plan table, every layer and both history reports against 0.55.0 on shipped seeds 0 and 1 at 1024) runs in `worldgen-cli-tests-slow-other` |

Adapter `worldgen/tests/derive/p6_08c_api.hpp` with `p6_08c_api_impl.hpp` (switch `UNMAPPED_P608C_API`), checks `p6_08c_checks.hpp` (extends `scan_invariants` with invariants 16 to 23), helpers `p6_08c_property_common.hpp`. No new case goes into the long debug entries named in CLAUDE.md (`-figures-property`, `-orders-fa04a-property-a`, `-close-property-a`, `-guilds-fa03a-property-a`).

**Retired at 0.56.0** (integration notes 6 and 13): the P6-08b golden cases on the plans-small, plans-054, frontage, floor, sliver and ferry worlds, its hand grids, its slow 1024 and 2048 cases, property-a seeds 0 to 4 and property-b seeds 5 to 9 and fixtures, the schema-31 and 109-key cases, the reader, report v14 and `PlanIndex::fronts` against the 0.55.0 port, the CLI report v14 and slow identity (macros `P608B_RETIRED_AT_056`, `P608B_CLI_RETIRED_AT_056`); and the P6-08 invariant scan in `worldgen-tests-slow-plans` (seed 3 at 2048), which knows neither the arcs nor the access lanes nor the [C] build ring (L-C15; the P6-08c slow scan runs on the same world). `p6_08_property_common.hpp` already skipped that scan at 0.56.0. Older goldens moved by L-M1 only, plus the `table site_plan` line of the empty 24-column table in `p3-07-report.txt`, `p4-01-timeline.txt`, `p4-04-markers.txt` and `p4-05-browser.txt`, and the data content hashes of `p3-01-data.txt`; the year, static and territory lines of `p4-01-timeline.txt` were restored from 0.55.0 (L-C15).

**The grid seam.** The adapters bind `p608bapi::engine_grid_lines(name)` and `p608capi::engine_grid_lines(name)` to the library seam `derive_plan_on_grid` (16): they parse the named grid from `grids-p608b.txt` or `grids-p608c.txt` (the reference's grid format), call the seam and format the plan's rows as the reference's `grid` command prints them. Then the [B] hand grids B1 to B6 and the [C] grids are compared in C++, not by the reference alone.

**Fixtures** (`worldgen/tests/data/plans/`):
- `p608c-small`: the shipped content (the world cases' plans-small).
- `p608c-055`: shipped data with every [C] field of 12 and 13 absent and the existing values as 0.55.0 (orc `grid` 24, goblin `above` 600, r4 faerie `civic_1`..`civic_4` 20 18 23 17): `plan_part` equals 0.55.0's byte for byte, `site_plan` equals it in every column but `veil`, `veil_welcome` and (r4) `form` (0), `plan_kit` differs only in the new columns' defaults; held to invariants 1 to 15 and 18. As built (L-C7, test reading C-9): it cannot equal 0.55.0 byte for byte, since the landmarks 24 to 28 and the below square have no off switch (10); the golden records the plans that move as `differs_055`, and the test compares the other plans with the P6-08b golden.
- `p608c-gate-only`: a dwarf hold on relief ≥ `gate_only_mm` (gate-only, below square, galleries, below lots) beside one on flat ground (court by population).
- `p608c-veil`: a standing faerie town held by elves (veil 0), a standing faerie-held town founded by humans (veiled), a faerie ruin (veil 0).
- `p608c-great`: a city with no history landmark (great building), a former capital of an ended realm (old seat), a town with a guild chapter and none of its house (chapter house), a hold with a mine (mine head), a shrine and a harbour.
- `p608c-needle`: the critic's needle reproduced (a plan squeezed between two waters with the guard dropping its trim).
- `p608c-floor`: a town whose streets leave no room for a full lot (dwelling floor (a) at half size) and a faerie village whose keep draws keep nothing (floor (b)).

**Hand grids** in `grids-p608c.txt`, one fact each: C1 an access lane to the square (carried from [B]); C2 a tunnel blocked by a hall, which takes the next pair (carried); C3 a 5.5 cut over a bridge (carried); C4 an L-street over a river (bridged); C5 an arc blocked by a plot (two runs); C6 a terrace ring (full ring, closed); C7 a gallery cut by a hall, with below lots on both sides; C8 the dwelling floor's single lot; C9 a wall tower refused on a wet metre and a gate pair stored; C10 the seat bands: a square-front slot chosen over a higher far corner; C11 the needle cap; C12 a below square at step (iii).

**Hand grids as built** (L-C11: the grids file's names are the numbering; test reading C-34). `grids-p608c.txt` holds `c01_access_square`, `c02_tunnel_next_pair`, `c03_cut_bridge`, `c04_lstreet_river`, `c05_arc_plot`, `c06_terrace` and `c06b_terrace_flat`, `c07_gallery`, `c08_floor_lot`, `c09_tower_wet` (also spec C16: a tower projecting past the footprint, L-C1, beside one refused on a wet metre), `c10_seat_band`, `c11_needle`, `c11b_needle_off`, `c11c_needle_kept`, `c12_below_square`, `c13_court`, `c14_gate_only`, `c15_veil`, `c15b_veil_owner`, `c15c_veil_ruin`, `c16_great`, `c16b_great_seat`, `c17_trunk_floor`, `c17b_trunk_none`, `c18_lot_fixed`, `c19_towers_orc`, `c20_gov_square_front` (spec C13), `c21_gov_last_resort` (spec C14; it sets `r_max_town` 30 below the shipped `r_min_town` 50, integration notes 13), `c21b_gov_missed`, `c22_shop_floor` (spec C15), `c22b_shop_off`, `c22c_village`, `c24a` to `c24f` (the governing building rule: city seat, city old seat, city temple, town temple, capital town, both kinds), `c25a` to `c25d` (n_g at 6,000, 2,999 and 3,000 people and a faerie town), `c26_mountain` (it pins `gate_only_mm` 12000), `c26b_hill`, `c26c_mountain_at_bound`, `c26d_hill_above_bound`, and the r5 grids of 25.6b. A grid's `kit` line edits one kit (R-18). The engine and the reference give the same facts on every grid (integration notes 1 and 12.3: the adapter compares engine facts, `engine_grid_fact`).

**Reference.** `p6_08_plans_reference.py --056` (`use_056()`), commands as 25.2 plus the [C] census lines (PC1 to PC21, PN11, PN12's file part) and `check-world` with invariants 1 to 23. The golden `worldgen/tests/golden/p6-08c-plans.txt` comes from the reference only: vectors (court, bands, L-street, lot variation with true draws of stream 172, trunk keep draws of stream 171, needle cap), the 24.1 example, the hand grids C1 to C12, the reader lines of 17, the 117 fields, 61 kit fields, 130 meta keys, absent values, and world cases: plans-small seeds 0 to 4 at 512, shipped seeds 0 and 1 at 1024, plans-055, and the fixtures of this section. `worldgen/tests/golden/p6-08c-identity.txt`, recorded with the 0.55.0 CLI: every `hash --detail` line but `file`, `schema`, `table meta` and the three plan tables, and both history reports, of shipped seeds 0 and 1 at 1024. Older goldens move by L-M1 only (version, schema, report header, `table meta`, and the data content hash in `p3-01-data.txt` and its dependants); no other line may move.

#### 25.6a r4 additions (same entries; no new entry)

- `worldgen-tests-plans-p608c` adds: the 3 kit fields (`gov_m`, `guild_halls`, `shops`) and the 23 tuning fields, their ranges and absent values; `gate_only_mm` 500 accepted and 499 refused; `plan_kit: gov_m is above great_m`; the order check `plans: guild_halls_<kind> is above guild_halls_max_<kind>` for one kind; the 156 meta keys; schema 32 DDL with 22 new `plan_kit` columns and `site_plan.form`; PL2 (`form` 3 refused; `form` 1 on a plan whose kit has `gate_only_mm` 0: `form differs`; a form-2 plan with a wall part: `gate-only plan has a wall`); PL3 (use 31 and 32 accepted, 33 refused; a lot row with width 2 refused); PL5 (31 with a kit whose `great` is 0; 32 with ref 0, ref above `guild_halls_max_<kind>` and a repeated ref); PL6 (`gate_only` differing from the form-2 count: `meta differs`); a `verify`-only corruption (a shop row's `width` set from 1 to 0 passes `load` and fails `verify`); the r4 report lines.
- `worldgen-tests-plans-p608c-unit` adds: relief over C and V_k (a plan whose build ring is flat and whose footprint edge is steep is gate-only; r3's rule would not make it so), at the bound and one below; `form` 0, 1, 2 and form 0 for an empty plan; the governing building rule (a city with a seat gets no great building; a city with an old seat and no seat gets none; a city with only a temple gets one; a town with a temple gets a governing house; a capital town gets none; a kind with both `great_<kind>` and `gov_<kind>` gets the great building only); the governing search stages 1, 2 and 3 (a plan where only the last resort finds a slot; one where it fails and counts); n_g at P = 2,999, 3,000, 5,999, 6,000 for a city and at the cap for a town, and 0 for a faerie kit; guild hall placement order and keys, a below guild hall with its tunnel in a gate-only plan; shop rows: (s1), (s2) at |M − C_q|² = `shop_m`² and one past, a gallery row, the floor promotion order (class, distance, position) with a tie on distance, `shop_missed` for a plan with fewer lot rows than the floor, no shop rows in a village and with `shop_m` 0; towers under L-C1 (a tower whose corners leave the footprint is stored; one with a metre point outside the map or wet is refused).
- Property entries: invariants 1 to 27 with the scan (`p6_08c_checks.hpp` gains 24 to 27 and the stored-form half of 17).
- Fixtures: `p608c-great` gains a city that is a capital (seat, no great building), a city with only a temple (great building beside it), a town with a temple (governing house), a capital town (no governing house); `p608c-gate-only` gains a hill hold and a mountain hold side by side with their `form`, a mountain hold's below guild hall and below shop row; new **`p608c-trade`**: a human town at 2,999 and a human city at 6,000 people (n_g 1 and 4), a town whose rule (s1) and (s2) give no shop row so that the floor promotes one, a faerie town with its market, and a goblin town with a below guild hall.
- Hand grids added to `grids-p608c.txt`: C13 a governing house on a square-front slot (band 0) over a nearer ray slot; C14 the governing search's last resort with its access lane; C15 the shop floor promotion order with a distance tie; C16 a tower projecting past the footprint (L-C1) and its neighbour refused on a wet metre.
- Reference: `use_056()` follows r4; the golden gains the vectors of n_g, the shop rule and the relief over V_k, the hand grids C13 to C16, the r4 reader lines, 140 fields, 64 kit fields, 156 meta keys, and the census lines PC22 to PC26.
- CLI: `report` v15's r4 lines against the tables and meta; `render --plan` on a mountain hold and on a town with a shop row.

#### 25.6b r5 additions (same entries; no new entry)

- `worldgen-tests-plans-p608c` adds: the 10 tuning fields, their ranges (each two-part range at its edges: 0 accepted, the value below `lo` refused, `lo` accepted) and absent values; the order check `plans: sliver_move_max_m is below centre_max_m` (fires at 64 against 80; silent at 0); the 172 meta keys; schema 32 DDL with `site_plan.sliver`; PL2 (`sliver` 6 refused; `sliver` 1 on an empty plan; `sliver` 1 with cx² + cy² past the bound; `sliver` 0 on a stored footprint that fails the test: `sliver differs`); PL3 (street use 8 and bridge use 8 accepted, use 9 refused; a link with 3 points, a link whose last point is not (0, 0), two links, a link on a plan with `sliver` 0); PL5 (a link ref naming a road not of the settlement); PL6 (`sliver_moved` differing from the count of `sliver` 1: `meta differs`); a `verify`-only corruption (a link point moved within the range: `load` passes, `verify` fails); the r5 report lines.
- `worldgen-tests-plans-p608c-unit` adds: `plan_sliver_test` on the two footprints of 24.2 (fill 99, across 31, fails; fill 349, across 59, passes); fill at `sliver_fill_permille` and one below; across at `need` and one below; `need` capped at R_s; all fields 0 passes; the candidate list (order, count 241 at the shipped values, a duplicate skipped, |L| = 1 when `sliver_move_max_m` is 0); each placeable condition alone (wet, outside the map, another region, not allowed, inside a neighbour's R_t disc) and the old-ruin relaxation in modes R and F only (an old ruin is one with `ruined_year` ≤ s's `founded_year`; one year later it is not); the key (a fill tie broken by |P|², a distance tie by index); the link (a sample on open water refused, a built sample past 3 m refused, at exactly 3 m accepted, the nearest valid gate chosen, a tie by ray, a field gate's ref 0, a bridge of use 8 over a river run); mode N never undoes the cap (L-C9 at step 0 only); mode G's sub-steps in order 2000, 3000, 4000 and the first accepting one taken; mode F's 16-gon at R_f clipped by open water, with no grade test; a failed plan keeps its step-0 plan with `sliver` 5; the counters, and `recentred`, `needle_capped` and `needle_undone` counting step 0 only.
- Property entries: invariants 1 to 29 with the scan (`p6_08c_checks.hpp` gains 28, 29, the half (ii) of 15, and the amended P6-08 invariants 2 and 4).
- `worldgen-tests-slow-plans-p608c` adds shipped seeds **53** and **146** at 1024: invariants 1 to 29, `verify`, and settlements 27 and 116 have `sliver` 1 to 4 and pass the test. If the entry passes 20 minutes the 2048 case moves to `-slow-plans-p608c-b` (25.6).
- Fixture **`p608c-sliver-off`**: the shipped data with the ten r5 fields absent: every plan equals the r4 plan as integrated (`sliver` 0 everywhere, no link), held to invariants 1 to 27.
- Hand grids added to `grids-p608c.txt`, one fact each: **C17** step (a): a goblin town on a spit between two waters moved beyond 80 m, its anchor outside, with a link that crosses a river by a bridge; **C18** step (a) with the anchor still inside (no link); **C19** step (b): a plan on a steep valley side accepted at m = 3000 after 2000 fails (`sliver` 2); **C20** step (c): a plan accepted only by leaving out an old ruin's half (`sliver` 3), beside a ruin one year too young that still binds; **C21** step (d): the floor shape clipped by a lake (`sliver` 4); **C22** a plan whose every candidate fails: `sliver` 5 and the r4 plan kept; **C23** a mountain hold whose gate court is capped at `gate_only_m` and whose footprint passes: `sliver` 0 (the test reads the footprint, 10.16.1). As built (L-C11) they are `r5_c17_spit_moved`, `r5_c18_moved_anchor_in`, `r5_c19_steep_3000`, `r5_c20_old_ruin` (its three towns orc so that one `kit` line covers them, R-18), `r5_c21_floor_lake`, `r5_c22_failed`, `r5_c22b_off` (C22's twin with the r5 fields off) and `r5_c23_gate_court`. Steps (c), (d) and `sliver` 5 occur in no generated world, so these grids are their only coverage (audit D-A3). The `reader5` corruptions run on plans-small seed 1 at 512, which holds a moved plan with a link.
- Reference: `use_056()` follows r5; the golden gains the vectors of `plan_sliver_test` (24.2 and the bounds), the candidate list, the link, the hand grids C17 to C23, the r5 reader lines, 150 fields, 172 meta keys, the census lines PC27 to PC29, and the world cases re-recorded. Validation runs `check-world --tuning shipped` on the eight worlds of 10.16 (seeds 32, 40, 53, 58, 85, 108, 126, 146 at 1024) besides its usual seeds.
- CLI: `report` v15's r5 lines against the tables and meta; `render --plan` on a moved plan with its link (seed 53, settlement 27, in the CLI slow suite).
- Hash cases (25.5): the witnesses gain a plan with `sliver` 1 and a link; if no case holds one it joins the at most one new case. As built no case was added and none of the 23 holds one (31).
- Integration's guard against a self-consistent generator fault (audit A1, L-C14): the reference's `check-world --tuning shipped --cli` after the last change, 0 differences on seeds 0 to 19 at 1024, 0 to 9 at 512 and the eight sliver worlds (integration), and on seeds 20 to 39 at 1024 (validation).

### 25.7 Tests for P6-08d [D]

`worldgen-tests-plans-p608d` (`derive_plans_p608d_test.cpp`): `plan_decay_style` rows 1 and 2 of 8.5 (a); the ruin mark's pixels and colour per ending on a picture rendered from a fixture plan; tunnels 2 px wide at scale 2 and 8; the legend panel: its rows for a plan with known parts (row count and order), its box inside the picture or the widened canvas by the rule of 8.5 (d), `--no-legend`; (r4) the rows `shop row`, `governing house` and `guild hall` for a plan that has them. `worldgen-cli-tests-plans-p608d`: `render --plan` output size with and without the widening. Viewer checks U12 to U14 (20). No world byte moves: `world-hashes.sh expect` against the 0.56.0 goldens passes unchanged.

# Part 7. Proposals, open points, questions

## 26. Proposals entry ("P6-08b Richer race kits", as built)

Settlement plans now serve the people in them. Every landmark and civic plot fronts a street or the square; the seat, temples and guild houses front a main street or the square, directly or by a short access lane from one; halls below ground (dwarves, goblins) are joined to the gate court by tunnels (Paul, 2026-12-18: "roads can't go through buildings and important buildings shouldn't be back away from the roads"). No street, lane or lot crosses a plot, the burial ground included; the burial ground stands on its tomb's cell or up to 16 m beside it. Nothing stands on wet ground at any metre. Every village, town and city has a square and civic plots from its founder's kit (market, hall, inn, well, smithy, granary, wayshrine; one, three or five by size, two for a fortress), whatever history left it, with a few sliver and goblin plans and the dwarven fortresses short (P6-08c); a ruin keeps them. House lots line the streets, stored as rows of equal lots along one straight stretch of street: elves 8 × 12 m, goblins 4 × 6, orcs 6 × 10, humans 6 × 12. A town whose anchor sits on a shore is recentred up to 80 m when its footprint would cover under half its disc; the anchor stays in the town. Field gates keep 32 m from water. The 2D drawing shows halls below and tunnels as outlines, ruins by decay, and the river in a town at its true width. Schema 31: `plan_kit` gains `lot_w`, `lot_d`, `civic`, `tunnel`; new part kinds tunnel (11) and lot row (12); plot uses 17 to 23; street use 6 access. No history byte changes; only `meta` and the three plan tables move; no new stream. Next, P6-08c: elven terraces on the contours, dwarven holds in steep ground that show only their gate with squares and civic halls below, goblin warren arcs and tunnel loops, faerie trunk rings, orc and human wall towers and orc main streets that follow the grid, an old seat at a former capital and plots for shrines, sanctums and harbour houses, and the faerie veil as two distances per plan (`site_plan.veil`, `veil_welcome`), zero for a ruin or a town held by another people; schema 32, one new stream 171 `derive.plans.trunk`.

## 26b. Proposals entry for P6-08c (text for the lead at merge, r4)

"Schema 32: kit character and dwellings (P6-08c)". Every people now has its dwellings: house lots along the streets for humans, orcs, elves and goblins, halls in rows along galleries below ground for dwarves, and the trees faeries live in, set in rings. Every town is governed whatever history says (Paul, 2026-12-19): a city or hold has its seat where history gives one and otherwise a great building of its people (a keep, great hall, high house, moot tree, great burrow or chieftain's hall); a town has its seat or a governing house (a reeve's hall, thane's hall, warden's house, elder's bower, boss's den or war chief's lodge), both by the square. Towns have one or two halls of local craft guilds and cities two to four, by population and without a draw; these are not chapters of the six great guilds of history. Lot rows on the square, and on main streets or dwarven galleries within 40 m of it, are shop rows (at least one in a town or hold, three in a city), and faerie towns have a market glade. Most dwarves are mountain dwarves whose holds show only a gate cut in the rock, with square, halls, guild halls, shops and dwellings below; about a quarter are hill dwarves with a walled court above ground sized by population; which a hold is follows the steepness of its ground, with no quota per world. Elves cut terraces on the contours and vary their lots; goblin warrens have arcs and loops and no needles; orc main streets follow the grid; human and orc walls have towers that project outward; history's shrines, sanctums, harbours, mines, guild chapters and former capitals each get a building. The faerie veil is two distances per plan. (r5) No plan is a sliver: a plan whose ground leaves too little room for its square, governing building and dwellings moves up to 240 m within its region (joined by a link street to its map cell, where its roads end), else takes steeper ground (terraced), else builds over a ruin older than itself, else takes a compact floor shape; the map cell and the history never move (Paul, 2026-12-19). Schema 32: `plan_kit` gains 22 columns, `site_plan` gains `veil`, `veil_welcome`, `form` (0 none, 1 hill, 2 mountain) and `sliver` (0 to 5, the ladder step); new part kinds terrace (13), trunk ring (14) and tower (15), street use 7 arc and use 8 link, tunnel uses loop and gallery, plot uses 24 to 32, and `width` 1 marks a shop row. No history byte changes; only `meta` and the three plan tables move; two new streams (171 `derive.plans.trunk`, 172 `derive.plans.lot`). For the design doc: section 7 may say that every town has a governing house, local guilds and shops; section 4 may name hill dwarves as the quarter of dwarves who build above ground.

## 27. Open points for the lead

**Lead, 2026-12-18:** every point below was accepted as recommended, and the stage was split. Outcomes as built are noted.

1. **Split** into P6-08b (frame rules) and P6-08c (kit character, veil). Taken.
2. **Two schema bumps** (31, 32). Taken; 31 is built.
3. **Lot rows store the lot count in `use`**, as `width` and `ref` already carry kind-specific meanings. Taken, with the meaning in `schema.md`.
4. **PN11 raised** to 384 KB median and 640 KB max. Taken; measured 132 KB median and 204 KB max.
5. **PL7 cost.** Keep PL7 in `load`; move it to `check-world` and the tests if it passes 200 ms. Measured up to 238 ms; L-B14 restates the bound to 300 ms for P6-08b and moves PL7 out of `load` in P6-08c.
6. **Recentring** moves C up to 80 m with the anchor kept inside the footprint; the anchor never moves. Taken.
7. **`gate_shore_m` 32 for every kit.** Taken.
8. **An access lane from a main street counts as fronting a main street** for the seat, temples and guild houses (3); the direct share is a soft target (PB5 85%). Taken; measured 99.9% direct.
9. **The burial ground** exempt from fronting; it gets an access lane when one fits. Taken, and L-B1 binds it by invariant 10 (5.6).
10. **Floor squares and civic plots on ruins**: a ruin keeps its last standing year's plan, floor included. Taken.
11. **Court size by population** for dwarves (critic F3) is not done here. Revisit at P6-08c (critic's F3 again at 0.55.0) or P6-10. Taken into [C] as 10.2 (a).
12. **Goblin spoke count by population** is not done; arcs give the ring. Revisit after the P6-08c images.

### 27b. Open points for the lead on P6-08c [C] and P6-08d [D] (r3), each with a recommendation

**Lead, 2026-12-19:** every point below is accepted as recommended. P6-08d (drawing polish, sections marked [D]) is split off and built while P6-08c is in validation. The questions of 28b are built as recommended while Paul decides; each is a kit value or a data word.

1. **Split off P6-08d** (drawing polish, no world change), section 0. Recommend: take it; the viewer engineer builds [D] while [C] is in validation.
2. **Two new streams** (171 `derive.plans.trunk`, 172 `derive.plans.lot`) instead of one shared stream. Recommend: two, one per purpose, as every earlier stage did.
3. **Shipped values of existing fields change**: orc `grid` 24 → 30 (10.6, so lots fit both sides of a block) and goblin `above` calibrated over 600 to 800 (10.13). Recommend: accept; they are data, and only plan tables move.
4. **Arcs get their own street use 7** (r2 had use 2, the ring's). Recommend: use 7, so the report, PC2 and PC11 can tell an arc from a ring and readers need no geometry to do so.
5. **PL7 lives in `report`** (17), so CI refuses a tampered plan through `world-hashes.sh`; `load` stays cheap for the viewer and the 3D track. Recommend: accept; `render` and the viewer do not verify.
6. **Needle cap only for plans with fill below `sliver_permille`** (10.9); it overrides P6-08's guard (L-P16) for those plans only. Recommend: accept; a long arm on a plan of good fill is terrain character and stays.
7. **Chapter house skip rule** reads the faction's final `seat` (10.7.2): a guild whose house moved away from s before Y_s may show both an old house (13) and a chapter house (29) in s. Recommend: accept as rare; a site-to-faction column would be a history change.
8. **Lot sizes vary between rows, not within a row** (10.11): within a row would need per-lot widths in storage. Recommend: accept for P6-08c.
9. **Below lots count as lots** (`PlanIndex::lots`, `plan_text`, U4) and the term "dwellings" adds trunks; PB8 becomes PC12 by kit. Recommend: accept.
10. **The dwelling floor and the great building apply to ruins** as the square floor does (a ruin keeps its last standing year's plan). Recommend: accept.
11. **Audit A1 stays as built** (17): the stage reads E from the span, the reader from meta; the world reader's refusal (R-9) is the guarantee, pinned by a test. Recommend: accept.
12. **History rows that give no plot** (10.7.1: lairs, outposts, wild towers, derived sites, hidden cults). Recommend: P6-09 for sites, the runtime for hidden cults.
13. **Slivers below the floor** are accepted under PB3 and PB4 (L-B9) with no new last-resort rule (23.1). Recommend: accept. (Superseded by r5: 10.16 and 27d.)
14. **PC12's "0 standing towns and cities without a dwelling" is hard for this stage**; a miss stops the merge and goes back to the engineer with the plan ids. Recommend: hard, as Paul's "no boring worlds" asks.

### 27c. Open points for the lead on r4 [C], each with a recommendation

**Lead, 2026-12-19:** every point below is accepted as recommended. Paul confirmed the lead's reading of his three answers the same day ("Good I agree with that reading"). Further rulings L-C7 to L-C9 (the old-version fixture, towers, and the needle cap that may never put the anchor outside its footprint: no exemption to invariant 15, the cap is undone for such a plan and counted) are binding and go into the as-built revision.

1. **An old seat counts as the governing building** (10.7.4, 10.7.5): a city, hold or town with a placed old seat (27) gets no great building or governing house, on the reading that whoever holds it now governs from the former capital's seat. Recommend: accept; the alternative (seat 11 only) adds a second large building beside an old palace.
2. **Governing house as its own use 31**, not use 30 with a size class: the word table differs (10.7.5), the report and the hover can tell them apart without the kind, and PL5 stays simple. Both share the `great` code as ref, so the kit gains only `gov_m`. Recommend: accept.
3. **PC15 and PC22 hard** (0 without in A and B), as PC12. The towns that missed the square floor at 0.55.0 (2 in A, 1 in B) had no free 6 m slot; such a town will also miss its governing house unless the governing search finds a slot the square did not need. Recommend: hard for now; on a miss the lead chooses between a further last resort (the governing house before the square floor, or in place of the last civic plot) and an L-B9 bound.
4. **Guild halls by population, no draw** (10.14): town 1 or 2, city 2 to 4, hold 1 or 2, one more per 3,000 people. Bound PC23 in the L-B9 form (99.5%, at most one town or city short per world), not hard, because guild halls come after the civic plots in plans with little room. Recommend: accept; `guild_hall_pop` can move in data after the critic's read.
5. **Shop rows as `width` 1 on a lot row** (10.15): no new column, kind or byte of geometry; a shop row is still a row of dwellings. Recommend: accept.
6. **Faerie market glade by reordering the faerie civic list** (well, market, hall, wayshrine): faerie towns lose their wayshrine to gain the market; cities keep all four. Recommend: accept; the alternative is a special rule for one kit.
7. **Gate-only relief over the footprint, not the build ring** (10.2 (b)): it makes the decision independent of the court size and lets the quantile rule set `gate_only_mm` in one pass. This changes plans the engineer has already built under r3. Recommend: accept.
8. **`gate_only_mm` range widened to 500..100000**: heights are at 40% since P1-07 and the 25th percentile of relief may fall below 2 m. Recommend: accept.
9. **No schema bump for r4**: schema 32 has never been merged; its DDL is amended in place (15.2). Recommend: accept; validation and the integration notes record that 32 means r4's DDL.

### 27d. Open points for the lead on r5 [C], each with a recommendation

**Lead, 2026-12-19:** every point below is accepted as recommended. Paul saw two sliver plans and decided that slivers are fixed in this stage ("these need to be fixed"); he agreed to the ladder.

1. **A column, not only counters** (`site_plan.sliver`, 10.16.6). The 3D track must know per plan which plans stand on relaxed ground (terraces) or away from their cell; counters cannot say which. Schema 32 is amended in place again (no bump). Recommend: accept.
2. **The key is roomiest first** (−fill, then distance, then index, as the brief asked). The alternative, nearest ring first and then fill, keeps moved plans nearer their cells but may take a plan that barely passes. Recommend: roomiest first, with `moved_far` and `moved_max` reported (PC28); switch only if the critic finds moved towns too far from their markers.
3. **The 2D marker stays at the anchor cell** (the history's place), so a moved plan's marker may lie outside its town, joined to it by the link. Recommend: keep for P6-08c; P6-10 decides whether markers follow `cx`, `cy`.
4. **Traced roads still end at the anchor** (P6-03 is not touched, no history or route byte moves); the link joins anchor and gate. A road chain may cross a moved plan's footprint. Recommend: accept; the 3D track lets the plan's streets stand for the chain inside the footprint (21).
5. **Step (c) lets a plan overlap an old ruin's plan** (one that fell before the newer town was founded), amending P6-08 invariant 2. Recommend: accept, as towns are built on old ruins; else set `sliver_old_ruins` 0 and step (c) is skipped.
6. **The shipped thresholds are derived, not measured** (10.16.7). Recommend: accept with one validation census; the lead may change `sliver_across_<kind>` once if PC28 misses.
7. **A failed plan keeps its r4 plan** (`sliver` 5) rather than the floor shape, with PC27 at 0 hard. Recommend: accept; a miss stops the merge and goes to the engineer with the ids, as PC12.
8. **No link for plans that are not moved** but stand off a wet anchor (P6-08 7.1), as at 0.55.0. Recommend: accept; such a plan's anchor lies in water, where no road ends usefully, and adding links there would move plans the ladder does not touch.

## 28. Questions for Paul

**Answered by Paul, 2026-12-18:** "The recommendations are all good." All four stand as recommended (question 4, human wall towers, is a [C] value: `tower_every` 4 in the human kit, 12).

1. **Civic buildings per people** (12): as listed there. A village takes the first, a town three, a city five.
2. **Faerie town size**: faerie plans stay at 600 per mille of a human plan's radius, and the target is a faerie town's median across at most 70% of a human town's (PC4).
3. **Goblin squares**: goblins have no square by kit, but the floor gives every goblin town and city one (a muster ring in a warren).
4. **Wall towers**: orcs get a tower every other ray and at each gate; human stone walls get one every fourth ray and at each gate.

### 28b. Questions for Paul on P6-08c (r3; rows to add to `docs/questions-for-paul.md`)

**Answered by Paul, 2026-12-19** (proposals "Kit character (P6-08c), Paul's answers of 2026-12-19"); r4 writes the answers into the rules:

- **Q-P6-08c-1**, answered: not as recommended. "I think cities/holds would always have some kind of great building. Even towns should have some larger building that is where the local ruler/council would meet. They don't have to be in the history for that to be true, generally no town is going to be without some kind of governer or some such. History would only note it if something notable happened there. Similarly even small towns should have maybe a guild or two and some commerce/shops and things." Built as 10.7.4 (every city and hold: its seat or a great building), 10.7.5 (every town: its seat or a governing house), 10.14 (local guild halls) and 10.15 (shop rows, faerie market glade).
- **Q-P6-08c-2**, answered: "These names are fine for the bigger city places, maybe also make a list of names for the town governer homes or things like that." The great building words stand (10.7.4); the governing house words are the lead's list (10.7.5): reeve's hall, thane's hall, warden's house, elder's bower, boss's den, war chief's lodge.
- **Q-P6-08c-3**, answered: "I'd say most dwarves (except maybe hill dwarves, who might be just 25% of dwarves) would be underground with their holds carved out of the mountains. We can use the distinction of above ground dwarven holds as being for hill dwarves." Built as 10.2 (b) restated, 10.2 (d) (`form`: hill or mountain) and PC6 (gate-only 65% to 85%).

The r3 questions as they were put:

1. **Q-P6-08c-1 Great buildings, which places.** A city or a hold (keep or fortress) that history left with no seat, temple, guild house, order house, library, shrine, sanctum, harbour house, old seat, mine head or chapter house gets one great building of its people (10.7.4). Should towns get one too? *Recommendation:* cities and holds only, so that in a town a landmark still means history happened there.
2. **Q-P6-08c-2 Names of the great buildings.** Humans a keep, dwarves a great hall (mostly below), elves a high house, faeries a moot tree, goblins a great burrow, orcs a chieftain's hall. *Recommendation:* as listed; any word can change in the data without touching the rules.
3. **Q-P6-08c-3 Where dwarves live.** Dwarves live below ground in rows of halls along galleries that open from the court's edge, eight galleries a hold; the surface shows the court, larger for a larger hold (about 40 m across for a hold of 5,770 people instead of 30 m), and in steep ground only the gate (between a tenth and a half of dwarven holds and towns). *Recommendation:* as described.

## 29. Lead rulings (binding)

Before integration (2026-12-18):
- **L-B1** The burial ground is bound by invariant 10 (no street, lane or tunnel crosses it); it stays exempt from fronting only. It is placed only street-clear; where no clear spot is found it is unplaced and counted. Target: unplaced burial grounds at most 5% of those due, pooled (5.6, 22, PB12).
- **L-B2** The 5.5 cut covers main streets only (5.5).
- **L-B3** A plot's own access lane is lane access, not direct fronting (3).
- **L-B4** The end-year check is PL0, after the kit check (9, 17).
- **L-B5** The order check that cannot fire inside the ranges stays as a data check; no test needed (13).
- **L-B6** Lots, plots and civic plots never lie on wet ground (`plan_wet`); added as invariant 18 and measured (2, 22, PB13).
- **L-B7** Dwarven fortresses that miss the floor: their squares and civic plots go below ground with tunnels if [B] allowed it; it does not, so the count is reported and left to P6-08c (6.1, 10.2).

General: where reference and implementation differ, the spec decides; where the spec is silent the simpler rule wins, and the reading is recorded in the integration notes. Golden values come from the reference only.

After integration (2026-12-19):
- **L-B8** Readings R-1 to R-11 of the integration notes are accepted (written into 4.2, 5.2 to 5.6, 7, 9 and 22).
- **L-B9** PB3 and PB4 restated: at least 99.9% of standing towns and cities and 99.5% of villages, and no world with more than one town below the floor. The remaining cases go to P6-08c (warren layout, slivers).
- **L-B10** PB8 restated to 80% of towns of the human, orc, elf and goblin kits with at least 12 lots; goblin towns are limited by room, which P6-08c's warren layout addresses.
- **L-B11** L-B7 stands as reported: 377 dwarven fortresses without a square go to P6-08c (gate-only holds and halls below).
- **L-B12** Inside the plan box of `render --plan` and the viewer's plan view, river cells are drawn in their land colour and the river only as the plan's own band at its true half width (`plan_wet`); lakes and sea stay as the map draws them (8.4).

After validation and the world critic (2026-12-19):
- **L-B13** PN10 `rays_cut_permille` median bound restated to 50 to 500: recentring moves a plan's centre away from water, neighbours and slopes, so fewer rays are cut. The share of plans with a cut ray still shows the ground shaping towns.
- **L-B14** PN12 `PlanIndex::load` bound restated to 300 ms for this stage; open point 5 (PL7 out of `load`) is carried out in P6-08c.
- **L-B15** The hooks and prizes references' own `golden` commands write older constants and pre-P6-07b field lists, so they no longer reproduce goldens whose version constants were re-recorded under L-M1. Not a generator difference. To P6-10: one served chain so that every reference reproduces its golden at the current version.
- **L-B16** The world critic's findings are all P6-08c or accepted; the audit's five advisories go to P6-08c (30 (a)).

### 29b. Lead rulings on P6-08c (binding)

Before integration (2026-12-19):
- **L-C1** Wall towers (impl note 14: orc plans with at least 4 towers 4 of 91, human with at least 2 81%, because a tower's corners had to lie inside the footprint and the wall sits only 2 to 4 m inside it). A tower is centred on its wall vertex and projects outward as real towers do; its corners need not lie inside the footprint. It must still be dry at every metre (`plan_wet`), must not overlap a gate, a street, a plot or another tower, and must lie on land the map knows (inside the map). `wall_inset` is not changed. Generator and reference follow; targets stay (PC10). Written into 10.5, invariant 20 and 21.
- **L-C2** The range check on `needle_permille` (0 or 1000 to 10000) is accepted as a data check (`plans_values`); 13's sentence that [C] adds no value check is corrected.
- **L-C3** `PlanIndex::verify` returns `db::Status` as built; the reference and tests adapt (16).
- **L-C4** `below()` can misjudge a walled plan whose wall runs are all wet (impl note 11). Fix it in integration if the fix is a few lines and both sides can state the rule simply (use the stored `walled` flag and the surface polygon); otherwise count the plans affected in 200 worlds and report. The rule as fixed is recorded as a numbered reading in `docs/reviews/p6-08c-integration-notes.md` and written into 2 at the as-built revision.
- **L-C5** Faerie trunks (8 of 58 plans with fewer than 6): calibration on `trunk_gap_m` and the ring radii; target at least 95% of standing faerie villages and towns with 6 trunks (PC3, 10.13).
- **L-C6** The viewer does not yet draw parts 13 to 15, arcs, galleries and lots below, and lacks the [C] hover texts and check U8: the viewer engineer's work after integration, together with P6-08d (20). r4's plots 31 and 32, shop rows, forms and checks U15 and U16 join that work.

After the test writer's report (2026-12-19):
- **L-C7** Test reading C-9 accepted: the fixture `p608c-055` cannot equal 0.55.0 byte for byte, since the below squares of 10.2 (c) and the landmarks 24 to 29 have no off switch; the test compares the plans that do not move (10, 25.6).
- **L-C8** Test reading C-23 is settled by L-C1 (towers project outward; their corners need not lie inside the footprint).
- **L-C9** Test reading C-24: invariant 15 (the anchor lies inside its footprint) has no exemption. The needle cap may never cut a ray so far that the anchor falls outside: after the cap, if the anchor is not inside, the cap is undone for that plan, which keeps its uncapped footprint and is counted. The reference's skip of the anchor test for capped plans is withdrawn. Generator and reference follow (10.9). r5 keeps it for step 0; the ladder of 10.16 restates invariant 15 for moved plans.

After the r4 deltas (2026-12-19):
- **L-C10** Test reading C-25: the plans whose needle cap was undone get a counter of their own in meta and the report (`plans.needle_undone`), in generator and reference; the meta key count rises by one (13, 19).
- **L-C11** Test readings C-31 (invariant 26 checked as an exact set) and C-34 (the test writer's grid numbering) are accepted; the as-built text takes the numbering of the grids file (22, 25.6).
- **L-C12** `gate_only_mm` is calibrated in integration on seeds 0 to 37 (then checked on 0 to 199) so that gate-only plans are 65 to 85% of standing dwarven towns, cities and holds pooled; PC16, PC15 and PC23 go to the same calibration pass; a miss is reported, not looped (10.13: 38500, 70.6% pooled).
- **L-C13** PC12 (no standing town or city without a dwelling) stays hard. When the dwelling floor of 10.12 finds no space, the plan's local guild halls (use 32) are removed, last placed first, and the floor is tried again after each removal; the governing house, seat, great building, square and civic plots are never removed for this. A hall removed this way is counted with the unplaced guild halls. Generator and reference follow (10.12; widened by L-C16).
- **L-C14** Impl note 19 agrees with L-C10 (`plans.needle_undone`, 157 meta keys before r5). Impl note 26 (shop rows stored with width 0, not caught by `verify` because it recomputes by the same path) is noted: the independent reference's `check-world` is the guard for such faults, so integration runs it on at least 30 worlds after the last change (25.6b). Impl note 27: `gate_only_mm` is re-derived in integration on seeds 0 to 37 (L-C12).

After integration (2026-12-19):
- **L-C15** Integration readings R-1 to R-5 are accepted. The retirement of the P6-08 invariant scan (invariants 4 and 5) at 0.56.0 and the restored timeline golden lines are accepted (22, 25.6).
- **L-C16** The hard floors stay hard and get a priority order for a plan short of room. When, after the ordinary steps, a standing town, city or hold lacks (a) its governing building (seat, old seat, great building or governing house: PC15, PC22) or (b) a dwelling (PC12), the plan gives room in this order, retrying the missing floor after each removal: 1. local guild halls, last placed first (L-C13); 2. civic plots, last placed first, down to one; 3. landmark plots that are neither seat nor old seat nor temple, last placed first (counted); never the square, the governing building, the walls, gates or main streets. The governing building comes before the dwelling when both miss. If the floor still misses, the governing building is placed by a last resort with the minimum side 6 m at the free dry slot nearest the square or the centre that fronts any street, creating an access lane if needed. A plan that still misses is counted and listed; the lead then decides on a restated bound. Generator and reference follow (10.12, with readings R-6 to R-13).
- **L-C17** Goblin `above` stays 600. The goblin dwelling target (at least 12 dwellings in 90% of goblin towns; 63% measured) was examined for what limits it and one data change proposed, not traded against hard misses: goblin `galleries` 4 (10.10.2, 10.13).
- **L-C18** The slow entry's failure (seed 3 at 2048, plan 475, plot 24) is decided by the spec: the reference's `check-world` and the engine's `verify` pass, and P6-08 8 and 10.2 (a) give the surface radius as an even number, so the C++ test helper is corrected (25.6).

After the fix round (2026-12-19):
- **L-C19** (readings R-6 to R-13 accepted; goblin `galleries` 4 accepted; the eight remaining misses of PC12, PC15 and PC22 in 200 worlds, all sliver plans, counted and listed with a bound of at most 6 plans per 100 worlds; PC12, PC15 and PC22 hard only for plans with fill ≥ 250 that are not needle-capped). Its readings and the galleries value stand; its bound is **withdrawn** by L-C21.
- **L-C20** PC16 restated: governing houses at or next to the square at least 90%; seats and great buildings at least 60%. PC23 restated to 99%. PC21 (poorest largest plan: 2 civic uses, 8 dwellings in A) stays reported; validation names the world (23.1).
- **L-C21** L-C19 is withdrawn on Paul's decision: slivers are fixed in this stage (r5, 10.16). PC12, PC15 and PC22 are hard for every plan; PC27 (no plan fails the sliver test after the ladder) is hard. The open points of 27d are accepted as recommended.

After the sliver build (2026-12-19):
- **L-C22** Readings R-14 to R-18 of integration notes 12 are accepted as read (10.16.2, 10.16.4, 17, 22, 25.6b).
- **L-C23** (R-16) PC28 restated: it counts only plans the ladder moved (`sliver` 1 to 4) more than 81 m from the anchor: at most 1% of plans (0.48% measured). Recentring of P6-08b is not counted (10.16.7, 23.1).
- **L-C24** (R-17) A bridge's use equals its street's use, link streets (use 8) included; the reference's PL5 checks it (10.16.4, 17, invariant 29).

General: where reference and implementation differ, the spec decides; where the spec is silent the simpler rule wins and is recorded as a numbered reading in `docs/reviews/p6-08c-integration-notes.md`. Golden values come from the reference only. Section 29 (L-B1 to L-B16) stays binding.

**Integration readings** (R-n of `docs/reviews/p6-08c-integration-notes.md`, accepted by L-C15, L-C19 and L-C22), and where each is written: R-1 the needle undo whenever the capped footprint misses the anchor (10.9); R-2 arc marks at the stored piece's samples (10.3); R-3 the burial ground off towers (10.5); R-4 the gallery end (10.10.1); R-5 grid bridge samples marked, a reference defect (no rule change: P6-08 10 (1) already marks them); R-6 uses 30 and 31 front as plots not in M (3, 10.7.2, invariant 11); R-7 to R-13 the room rule (10.12); R-14 a link's ref (10.16.4, PL5); R-15 the move bound + 1 (10.16.2, PL2, invariant 15); R-16 PC28 (L-C23); R-17 a bridge's use (L-C24); R-18 a grid's `kit` line edits one kit (25.6).

## 30. Open after this stage

This section was written after P6-08b. P6-08c took (a) and the court size of (b); what stays open after P6-08c is in 31.

### (a) For P6-08c

r3 takes every item below into [C] or [D]: the critic's wish list (1) as 10.10, 10.4, 10.2 (a) and (b), 10.12; (2) as 10.7; (3) as 8.5 (d); (4) as 10.6, 10.5 and orc `grid` 30; (5) as 10.1 and 10.11; (6) as 10.3, 10.9 and goblin `above`; (7) as 8.5 (a) and (b); (8) as 8.5 (c). L-B7 and L-B11 as 10.2 (c). The missing dwarf lots: traced in 7, answered by 10.10. Slivers and the plans below the floor: 10.9 and the accepted bound of 23.1 (r5: 10.16, with PC27 at 0). Goblin room: 10.3 and PC12. PL7 and the audit's A1 to A5: 17. The three uncovered hand grids and `engine_grid_lines`: 25.6. The ring street that could cross a seat at C and the burial radius as a field: kept as they are (not seen in 200 worlds; the constant stays). X and PB7: measured as reported values (23.1). The list as written at r2:

- The [C] sections of this text: 10.1 to 10.8, 11, the [C] rows of 12 to 17, 19 to 22, PC1 to PC11, and the [C] fixtures of 25.4.
- The world critic's ranked wish list: (1) lots for faeries and dwarves: dwellings on trunk rings, dwarf halls and blocks below with a gate-only court, and a court size that fits the population (a hold of 5,770 people has a court about 30 m across); (2) the seat, temples and guild houses where history knows them (34 of 43 cities in the critic's sample show none) and the seat near the square, not in a far corner (F7); (3) a legend inside the plan picture (square, civic uses, tunnels, below, district wedges); (4) orc grid-true main streets and more houses per block, gate towers; (5) elf terraces and lot sizes that vary; (6) a goblin warren layout so that goblin holds are not needles and goblin cities are bigger than 60 m; (7) ruins of decay 1 and 2 drawn with lower contrast (they read as standing towns), and a mark for ruins of known ending; (8) thinner tunnels, drawn at a fixed few-pixel width.
- L-B7 and L-B11: 377 dwarven fortresses without a square (346 standing); squares and civic plots below with tunnels (10.2).
- The dwarf kit ships `lot_w` 8 and `lot_d` 10, but no dwarf plan has a lot row in 200 worlds; trace why and decide with (1) above.
- The remaining slivers (goblin hold seed 4 plan 34; faerie village seed 5 plan 91 with no square or plot; goblin holds of radius 27 in seed 6), and the towns and villages below the floor (2 and 8 in A, 1 and 9 in B).
- Goblin towns short of room for lots (84% with 12 lots; both lot-size sweeps gave the same count), for the warren layout.
- PL7's recomputation out of `PlanIndex::load` (L-B14, 17).
- The audit's five advisories: A1 (the stage reads E from the history span, not the meta key; record or change), A2 (out-of-range meta tuning is used by PL2 and PL3 before PL6 rejects it; signed overflow on a crafted file), A3 (`in_plan` adds before it checks a stored `ref`), A4 (an access lane of a removed floor square would keep ref 0; harden by dropping the lane or failing), A5 (MSVC and the debug and asan presets rest on CI and validation).
- The test writer's three uncovered hand grids: an access lane to the square, a tunnel blocked by a hall, a 5.5 cut over a bridge. The grid seam `engine_grid_lines` for comparing hand grids in C++.
- A ring street that could cross a seat at C (5.5), not seen; and the burial ground's search radius as a tuning field if the lead prefers one (R-2).
- Target X (2048) and PB7's medians by kit and kind, not measured at 0.55.0.

### (b) For P6-10

- L-B15: one served chain so that every reference (hooks, prizes, floor) reproduces its golden at the current version; `p6_07b_floor_reference.py` still does not reproduce the 35 `hgrid` lines.
- Court size by population (27, point 11): taken by P6-08c (10.2 (a)).
- Plots for lairs, outposts, wild towers and derived sites in or by a town (10.7.1): P6-09.
- The quay lead that tangles into the ring at the water (P6-08 31).

### (c) For the 3D track

Section 21 as built: buildings from lot rows (`lot_quads`, facing the front edge, per-lot seed from `layout_seed`, part seq and lot index), one building per civic plot and landmark, halls below and tunnels as interiors, ground levelled under streets, access lanes, plots, lots and the square, every plot and lot dry at every metre by `plan_wet`, and the plan's river band at its true half width.

## 31. Open after P6-08c

### (a) The world critic's findings (`p6-08c-kit-character-world-critic.md`)

| # | Finding | Where it goes |
|---|---|---|
| F1 | mountain dwarves 62% of dwarf towns and holds in the critic's 12 worlds, under 65 to 85% | **closed by the census**: 70.6% pooled over 200 worlds (71.6% / 69.6%), in band; no world is forced to hold a hill hold (Paul, 2026-12-19) |
| F2 | the link bar on a moved plan read as a glitch | closed in this stage by the drawing (20: a road track at road width with dashes); the far-moved plan's mostly empty plan box stays a viewer weak point (d) |
| F3 | below-ground plots faint and hard to read (the great hall like a smithy but for its outline; the hill court "a coin on a plate") | P6-09, with Paul's direction for underground realms (e), or P6-10 |
| F4 | goblin arcs and loops short hooks of about 20 m; lots below look like stamped slabs; a goblin town of 8,000 reads smaller than a human village of 1,500 | P6-09 or P6-10 |
| F5 | elven terraces nearly invisible (1 px lines) | P6-10 (drawing) |
| F6 | the poorest hamlet (human hamlet w201 p136, 100 people, radius 16: one street, no square, half the footprint on the river) | P6-10; within the floor (hamlets have no square floor) |
| F7, F8 | overlapping river and street bands in ruined mixed plans; large faerie seats | P6-10 (notes) |

### (b) Targets reported, not tuned

- **PC16** all four uses together 88.5% / 88.3% against r4's 90%; the bounds restated by L-C20 hold (governing houses 97.4% / 97.2%, seats 73.5% and great buildings 62%). The misses lie at 0.57 to 0.75 R with sides 19 to 24 m, mostly dwarf holds and elf and human seats at their slot fractions; moving them is not a small rule change. To P6-10.
- **PC21** the poorest largest plan, seed 48 settlement 73 in A: square 1, civic uses 2, dwellings 8 (bound 3 and 20); a plain small plan, not a sliver. B: seed 139 settlement 80 (1, 3, 35). Stays reported (L-C20). To P6-10.
- Not measured at 0.56.0 (23.1): PC11, PB5, PB7, PB11, the faerie town and village dwelling shares of PC12, PC20's 0.55.0 median, the per-world shares of PC5 and PC6, PC24's form-2 below shop rows, X beyond seed 3 at 2048, PN12's `load` on seeds 1 to 9.

### (c) Audit advisories (`p6-08c-kit-character-audit.md`), to P6-10

- **A1** PL7 (`verify`) reruns the generator's own path, so it cannot catch a self-consistent fault in the rules (impl note 26); the only independent guard is the reference's `check-world`, run by hand. Consider a slow CTest entry running `check-world` on one or two shipped worlds.
- **A2** the stream-172 line key has no bound: galleries use 4096 + g, so a plan with 4096 or more street pieces would share draws (deterministic, correlated; 10.11).
- **A3** absent fields give the 0.55.0 rule except for the extended landmarks 24 to 28 and the below square (written into 10 by this revision; L-C7).
- **A4** the map-edge branch of the tower test runs in no generated world (the nearest towered plan is 382 m inside the edge); a hand grid with a walled town at the map edge would pin it.
- **A5** MSVC rests on CI scope `stage`; the `SCHEMA_VERSION` comment in `schema.hpp` names 19 kit columns where the table has 22 plus `form` (fix at the next schema touch).
- **D-A1** PL2 runs `plan_fill` on `cx`, `cy` and `radius` that no earlier check bounds for a plan with `sliver` 0 or 5; a hand-edited file with values near 2³¹ overflows `int64` in `plan_cross` and `6284 × r_s²` (also `moved_m` and the report's `x² + y²`). Generated worlds are not affected. Bound `|cx|`, `|cy|` and `radius` before PL2.
- **D-A2** the separation filter of 4.1 and 10.16.2 is a definition, not an exact "adds nothing" argument, to within 1.4 m (written into 10.16.2); or widen it to 2 × (Rcap_s + reach + 1) + `gap_m` at the next change that alters plan bytes.
- **D-A3** ladder steps (c) old ruins, (d) floor shape and `sliver` 5 occur in no generated world and are reached only by the hand grids `r5_c20_old_ruin`, `r5_c21_floor_lake` and `r5_c22_failed`; MSVC rests on CI.

### (d) The viewer's weak points (`p6-08c-viewer-notes.md`), to P6-10 or a drawing stage

Terraces read only at scale 3 and up, and faintly; ruins of decay 3 and 4 still draw their gates in full yellow; civic plots and the plain hall share ochres and browns; the legend panel's 5x7 font is small at scale 1 and 2; the composite map shows only footprint outlines; the square box of a far-moved plan is mostly empty map (40/67: 1,272 px for a 79 m plan); the legend panel may cover a link's outer end (32/123); the steep rings are concentric about C and do not show which way the ground falls; no check world holds a link bridge.

### (e) Coverage and hash cases

- No `world-hashes.sh` case holds a moved plan with a link (25.5); the at most one new case of 25.5 was not added. To P6-10.
- Ladder steps (c), (d) and `sliver` 5: hand grids only (D-A3).

### (f) For P6-09: underground realms in three dimensions

Paul, 2026-12-19 (proposals "Mines at their holds, and underground realms in three dimensions"): dwarven and goblin places are to be designed in three dimensions in P6-09. The square of a people below ground is a great carved hall (a tall chamber, the place of gathering and market) with the governing hall and civic halls opening off it; quarters lie on levels one below another, joined by stairs and shafts; the mine's interior (P5-07's depths 1 to 3 and the sealed gate) continues downward off the mine head, since a mine stays attached to its hold. As built at 0.56.0 everything below ground is one flat level: galleries with rows of halls, and a square below drawn as a plot.

### (g) For the 3D track

`PlanIndex` additions of [C] to read (16): `form` (hill or mountain hold: a mountain hold shows only its gate and small court, no wall and no tower), `shops` and `shop_row` (shop rows, `width` 1 on a lot row), `guild_halls` (local guild halls, use 32), the governing houses (use 31, `plan_gov_word`) and great buildings (use 30, `plan_great_word`), `veil` and `veil_welcome` (the faerie veil distances), `sliver` (with the steep mark: `sliver` 2 to 4 may stand on ground steeper than the kit's grade, to be terraced), `link_of` (the link street from a gate to the anchor cell, to be levelled as a road) and `moved_m`. A plan's centre may now lie up to 240 m from its anchor cell (`sliver` 1 to 4), with the anchor outside its footprint, so **the levelled pads must follow the plan centre (`cx`, `cy`) and footprint**, not the anchor cell (21). `gdext-terrain-check` passed at 0.56.0.

## Revision notes

- r1 (2026-12-18): first text, from P6-08 r4 section 31 (a), the world critic's F1 to F6, the audit's A1, A2 and A4, and the lead's brief of 2026-12-18.
- r2 (2026-12-19): as built for [B], merged with generator 0.55.0; [C] stays the plan of P6-08c. Changes:
  - Status, section 0 and Part 7 brought to as built; the one-stage alternative removed.
  - Corrections where the code won: square-front slots use the placed square's axis a_q, not k0 (5.2.1, R-1); recentring candidates are about the plan origin (0, 0) and skip C0 (4.1); `gate_shore_m` absent reads 16 and the segment test runs only above 16 (4.2, R-8); lots use the founder kit's sizes and the district race uses the largest-remainder sectors (7); the stored bridge parts are recomputed last while bridge raster marks stay as 0.54.0 (5.1); with `frontage` 0 below plots follow P6-08 and civic plots use ray slots only (2, 6.2); stage 3 removes only a square at C with axis k0 (5.2); the square is re-placed after a cut only when `square_floor` ≥ 6 (5.5); PL0 holds the end-year check after the kit check, and the stage reads E from the history span (9, 17); PL6 gives `meta differs` for out-of-range values (9); `PlanIndex::fronts` covers lot rows, and `reach`, `front_m`, `plan_within_polygon`, `plan_plot_reach`, `PlanReach`, `plan_split_runs` and `plan_wet` are listed (16); `PlanDecayStyle` as built with `street16`, `plot_outline` and `lot_outline16`, and the wall patterns written as `< wall_keep_lt` (8.3, 16); the legend order (8.2); the parts order (14).
  - Readings written into the rules: R-2, R-6 and L-B1 as the new 5.6 (burial ground); R-3 and L-B6 as the term "dry at every metre" and invariant 18; R-4 and R-11 (5.3); R-5 and R-7 (7); R-9 (9); R-10 (5.2, 5.4); impl notes 3, 4, 6 to 9, 13, 16 and 17 and test readings B-5 to B-8, B-10, B-11, B-14, B-17 to B-19, B-21, B-22, B-26 and B-27.
  - Invariant 10 has no exemption for the burial ground; invariant 18 (dry) added; invariants 10, 11 and 14 bind only with `frontage` 1.
  - Shipped values: elf 8 × 12, goblin 4 × 6, orc 6 × 10, human 6 × 12 (12, 7); human `tower_every` 4 (12, Paul's question 4); tuning fields unchanged.
  - Section 23: PN10, PN12, PB3, PB4 and PB8 restated by L-B13, L-B14, L-B9 and L-B10; PB12 (burial grounds) and PB13 (wet) added; the as-measured table of 23.2 with the poorest world and plan.
  - Section 8.4 (rivers inside a plan box, L-B12) and section 20 (the viewer as built: hover, key list, checks U4 to U7, the L-B12 check, Z4).
  - Section 21 split into as built and [C].
  - Section 25: entries as registered, the slow entry's 132 s, the retired P6-08 cases, the fixture directories, the uncovered hand grids, the golden contents, no hash case added.
  - [C] amended: 10.2 squares and civic plots below for every tunnel kit (L-B7, L-B11); PL7 out of `load` (17, L-B14); dry test for [C] plots and towers (10); PC6 a square in every dwarven fortress.
  - New sections 29 (lead rulings L-B1 to L-B16) and 30 (open after this stage).
- r3 (2026-12-19): [C] made complete for P6-08c, from section 30 (a), the world critic's findings and wish list, the audit's five advisories and validation finding 3; [B] rules unchanged. Changes:
  - Status and section 0: P6-08c's scope in one line; the proposed split of the drawing into P6-08d [D] with the reason; 172 streams.
  - Section 7: the cause of the missing dwarf lots traced (the dwarf court is 5 to 21 m in radius, its only streets are main streets into the square, and a lot's back corners lie 14 m from a street; geometry, not a defect).
  - Part 2 rewritten: 10.0 the order of the [C] steps; 10.2 courts by population (`court_m2k`, `court_max`), gate-only holds after the court, below squares in 6.1 steps (iii) and (iv); 10.3 arcs as street use 7 in runs, with a second ring `arc_2`; 10.4 the trunk test made exact; 10.5 the tower tests; 10.6 the L-street with the off table and orc `grid` 30; 10.7 what history gives a plot (mine head 28, chapter house 29 added; old seat widened to a realm that lost its capital), the seat bands (`seat_near_permille`) and the great building (use 30, kit `great`, `great_m`, tuning `great_<kind>`); 10.9 the needle cap; 10.10 dwellings, galleries (tunnel use 3) and below lot rows; 10.11 lot variation (stream 172); 10.12 the dwelling floor; 10.13 calibration; 11 the veil completed.
  - 8.1 and 8.2: the new parts' styles and legend rows; 8.5 [D] decay 1 and 2, ruin marks, thin tunnels, the legend panel.
  - 12 to 17: 19 kit fields (61 in all), 17 tuning fields (117), 4 counters, 130 meta keys; codes and parts order; schema 32 column order; `PlanIndex::lots_below`, `dwellings`, `below_lot`, `verify`; PL7 moved to `verify`, run by `report`; the A2 guard in PL0, the A3 order in PL5, the A4 removal and `FatalError`, A1 recorded with a test, A5 by the gate.
  - 18 to 22: streams and products; report v15 lines; viewer hover and checks U8 to U14; 3D notes; invariants 16 to 23.
  - 23: PN1, PN2, PN11 (256 and 400 KB), PN12 (`load` 150 ms, `generate` + 1.0 s, `report` + 1.5 s) restated; PC1 to PC21 with bounds; the slivers' accepted bound; X and PB7 to be measured.
  - 24.1 a worked example of the court, the lot variation and the L-street; 25.6 and 25.7 the tests, fixtures, hand grids C1 to C12 and the grid seam; 27b open points and 28b questions for Paul; 30 (a) mapped to the sections that take each item.
- r4 (2026-12-19): [C] amended for Paul's answers to Q-P6-08c-1 to 3 (28b) and the lead's rulings L-C1 to L-C6 (29b), before integration. [B] unchanged; [D] gains three legend rows. No section or rule is renumbered; new rules are new sub-sections. Generator 0.56.0, schema 32 (amended in place, no bump), world report v15 (lines appended), 172 streams (no new stream).

  **r4 delta for the engineer and the test writer** (everything else of r3 stands):

  | # | Where | Change |
  |---|---|---|
  | D1 | 10.2 (b) | Relief is measured over C and the 16 footprint points V_k (after the needle cap), not over the build ring W_k. Gate-only decision otherwise unchanged. |
  | D2 | 10.2 (d), 15.2 | New column `site_plan.form` (last): 0 none, 1 hill, 2 mountain; set in step 3; `form` > 0 exactly for non-empty plans of a founder kit with `gate_only_mm` > 0 and `above` < 1000. |
  | D3 | 10.13, 12 | `gate_only_mm` range 0 or **500**..100000 (was 2000); shipped value set by the quantile rule (relief at 250 per mille of standing dwarf plans of kind 3 to 5 on seeds 0 to 37, rounded down to 500), then at most two steps of 500; r3's sweep list withdrawn. Faerie trunk row gains (6, 850) and may take a fourth sweep (L-C5). |
  | D4 | 10.7.4 | A great building (use 30) is added when **no plot of use 11 or 27** was placed (was: none of 11 to 15 or 24 to 29). Searched by the governing search 10.7.6 (adds a last resort). |
  | D5 | 10.7.5 | New: governing house, **plot use 31**, ref = founder kit `great`, side kit `gov_m`, for kinds with tuning `gov_<kind>` = 1 and `great_<kind>` = 0, when no plot of use 11 or 27 was placed; counter `plans.gov_missed`; word table `plan_gov_word`. Placed in step 7, after 10.7.4, before civic plots. |
  | D6 | 10.7.6 | New governing search: 5.2 stage 1, stage 2 (seat keys and bands), then a last resort at side 6 over every raster point (band, \|p − C\|², raster order) with a lane to a main street or the square, or a tunnel. No stage 3. |
  | D7 | 3, 10.7.3 | Use 31 is in M and takes the seat bands. Counters `landmarks_by_access` and `landmarks_unreached` cover uses 24 to 32. |
  | D8 | 10.14 | New: guild hall, **plot use 32**, ref = ordinal i; n_g = min(`guild_halls_max_<kind>`, `guild_halls_<kind>` + P div `guild_hall_pop`), 0 when kit `guild_halls` = 0; searched as a civic plot with the market's keys, side `guild_hall_m`; step 8 after civic plots; counter `plans.guild_hall_unplaced`; order check `guild_halls_<kind>` ≤ `guild_halls_max_<kind>`. |
  | D9 | 10.15, 14 | New: shop rows, `width` **1** on a kind-12 part; rule (s1) fronts the square, (s2) ref is a main street or gallery and \|M − C_q\|² ≤ `shop_m`²; floor `shops_<kind>` by promotion in (class, \|M − C_q\|², part position); counter `plans.shop_missed`; only for kit `shops` = 1, `shop_m` > 0 and `shops_<kind>` ≥ 1. Step 13 after 10.12. |
  | D10 | 12 | Kit fields `gov_m` (6–48, absent 12, ≤ `great_m`), `guild_halls` (0–1), `shops` (0–1); shipped per 12. Faerie `civic_1`..`civic_4` become 20 17 18 23. 64 kit fields; `plan_kit` 22 new columns in 15.2's order. |
  | D11 | 13 | 23 tuning fields: `gov_<kind>`, `guild_halls_<kind>`, `guild_halls_max_<kind>`, `guild_hall_pop`, `guild_hall_m`, `shop_m`, `shops_<kind>`; 140 fields, 16 counters, **156** meta keys. L-C2: the `needle_permille` value check is recorded. |
  | D12 | 10.5, inv. 20 | L-C1: tower corners need not lie inside the footprint; every metre point inside the map and dry; raster tests only on raster points of the plan's raster. |
  | D13 | 16 | `verify` returns `db::Status` (L-C3); `PlanIndex::form`, `shops`, `shop_row`, `guild_halls`; `plan_gov_word`, `plan_form_word`; `plan_text` and `plan_use_word` additions; `PlanRow::form`. |
  | D14 | 17 | PL2 `form` checks (`form differs`, `gate-only plan has a wall`); PL3 uses to 32, kind-12 width 0 or 1; PL5 refs of 31 and 32; PL6 156 keys and `gate_only` = form-2 count; PL7 sixteen counters. |
  | D15 | 19 | v15 gains ten lines after `landmarks_more`: `hill`, `mountain`, `mountain_p_standing`, `governing`, `gov_missed`, `guild_halls`, `guild_hall_unplaced`, `shop_rows`, `shops`, `shop_missed`. |
  | D16 | 22 | Invariants 11 (uses to 32), 17 (form, now scanned), 20 (L-C1), 22 (uses 11, 27, 30) amended; 24 governing house, 25 guild halls, 26 shop rows, 27 new plots obey 10, 11, 14, 18. |
  | D17 | 23 | PC3 (L-C5), PC6 (gate-only **65% to 85%**), PC7, PC10 note, PC14 (hill plans), PC15 (**hard**, uses 11, 27, 30), PC16 (adds 31), PC21 amended; new PC22 every town governed (**hard**), PC23 guild halls (99.5%, L-B9 form), PC24 shop rows (hard where lot rows allow), PC25 faerie markets, PC26 forms (hard). PN11 bounds kept. |
  | D18 | 8.1, 8.2, 20, 21 | Colours `PLAN_PLOT_GOV`, `PLAN_PLOT_GUILD_HALL`, `PLAN_SHOP`; legend rows `shop row`, `governing house`, `guild hall`; hover texts; viewer checks U10 amended, U15, U16 (viewer engineer, L-C6); 3D notes. |
  | D19 | 25.5, 25.6a | Hash-case witnesses; test additions to the existing entries, fixture `p608c-trade`, amended `p608c-great`, `p608c-gate-only` and `p608c-055`, hand grids C13 to C16, reference and golden contents. |
  | D20 | 26b, 27c, 28b, 29b | Proposals text for P6-08c, nine r4 open points, Paul's answers, rulings L-C1 to L-C6. |
- r5 (2026-12-19): one rule added to [C] after Paul looked at two sliver plans ("these need to be fixed"): **no settlement plan may be a sliver** (10.16). L-C19 is withdrawn; L-C20 stands. [B] and [D] unchanged; no other [C] rule changes. Generator 0.56.0, schema 32 (amended in place again, no bump), world report v15 (lines appended), 172 streams (no new stream), no history byte changes.

  **r5 delta for the engineer and the test writer** (everything else of r4 and of the integrated stage stands):

  | # | Where | Change |
  |---|---|---|
  | E1 | 10.16.1, 16 | **Sliver test** on the stored footprint: fill ≥ `sliver_fill_permille` and across = min over k = 0..7 of isqrt(\|V_k − V_{k+8}\|²) ≥ need = min(`sliver_across_<kind>`, R_s). Reads the footprint only (a mountain hold's small gate court is not tested). Library `plan_sliver_test`. |
  | E2 | 10.16.2 | Candidate list: index 0 = C_1 (after 4.1), then off(r, k) for r = `centre_step_m` .. `sliver_move_max_m`, k = 0..15 (241 shipped). Placeable: dry, inside the map, same `region` as the anchor cell, allowed for s, outside every other nominal disc R_t; old ruins for s (`ruined_year` ≤ s's `founded_year`) left out in ruin-relaxed modes. Separation filter widened to `sliver_move_max_m`. |
  | E3 | 10.16.3 | Modes N, G(m), R, F; evaluation through the frame up to the gate points without parts or raster; accepted = placeable, passes, link valid or not needed; key (−fill, \|P\|², index). Mode N applies the needle cap without the L-C9 undo. |
  | E4 | 10.16.4, 14 | **Link**: street kind 5, use 8, points (G_g, (0, 0)), when the anchor is neither inside the footprint nor near it; gate = valid gate (no open water, no built sample past 3 m) of smallest \|G_g\|², then ray; width of g's main street, ref g's ref; laid after g's main street; bridges use 8; marked on the raster; not a laid street for lanes, arcs, lots, shops, fronting or the L-C16 last resort. |
  | E5 | 10.16.5, 10.0 | **Ladder** after 10.9 (step 2): (a) move, (b) steep m = 2000.. `sliver_grade_max` by 1000, (c) old ruins, (d) floor shape R_f; first accepting step wins; none: r4 plan kept, `sliver` 5. 4.1 and 10.9 counters count step 0; `rays_cut` on final rays (mode F: cut when r_k < R_f). |
  | E6 | 10.16.6, 15.2 | New column **`site_plan.sliver`** (last, 0 to 5); `cx`, `cy`, `axis` move for `sliver` 1 to 4; five counters `plans.sliver_moved`, `_steep`, `_ruin`, `_forced`, `_failed`. |
  | E7 | 4.1, 10.9 | 4.1's anchor rule binds plans left at step 0; 10.9 records L-C9 (undo and `needle_undone`) as step 0, never undone inside the ladder. |
  | E8 | 13 | Ten tuning fields (`sliver_fill_permille`, `sliver_across_<kind>` ×5, `sliver_move_max_m`, `sliver_grade_max`, `sliver_old_ruins`, `sliver_floor_permille`), absent = off; **150** fields; two-part range checks; order check `plans: sliver_move_max_m is below centre_max_m`; **172** meta keys. |
  | E9 | 14 | Street use 8 `link`, bridge use 8; parts order puts the link after its gate's main street and quay leads. |
  | E10 | 16 | `PlanIndex::sliver`, `link_of`, `moved_m`; `PlanRow::sliver`; `plan_use_word(5 or 6, 8)` = `link`; `plan_sliver_word`; `plan_text` `, moved <d> m`, `, floor shape`. |
  | E11 | 17 | PL2 `sliver` checks (`sliver differs`; region left to PL7); PL3 uses 8 and link shape; PL5 link ref; PL6 172 keys and the five counters against the column; PL7 with the ladder (reads `region`), twenty-two counters. |
  | E12 | 18 | Products, no draw, choices ending in an index, independence of plans. |
  | E13 | 19 | v15 gains eight lines: `sliver_moved` .. `sliver_failed`, `links`, `moved_far`, `moved_max`. |
  | E14 | 20, 21 | Viewer: link drawn as a main street, hover `; link`, check U17 and witness `moved_plan` (viewer engineer, L-C6). 3D: pads follow the plan centre and footprint, links levelled as roads, terraces on `sliver` 2 to 4, overlap with an old ruin. |
  | E15 | 22 | P6-08 invariants 2 (old-ruin overlap) and 4 (link exempt) amended; 10 covers use 8; **15 restated** (half (ii) for moved plans, scanned from the column); new **28** no sliver and **29** link. |
  | E16 | 23 | PN1 invariants 1 to 29; new **PC27** (`sliver_failed` 0, hard; the eight plans pass), **PC28** (moved > 80 m at most 1% pooled, reported bound), **PC29** (links, hard); PC12, PC15, PC22 hard for every plan; PC19 and PB6 fill bounds become 0 outside `sliver` 5; the slivers paragraph of 23.1 replaced. |
  | E17 | 24.2 | Worked example: the test on a 16-ray footprint of r 16 (fill 99, across 31, fails) and the floor shape R_f 30 (fill 349, across 59, passes). |
  | E18 | 25.6b | Tests: data and reader cases, unit cases, invariants 28 and 29 in the scan, slow seeds 53 and 146 at 1024, fixture `p608c-sliver-off`, hand grids C17 to C23, golden and census additions, `check-world` on the eight worlds, CLI and hash-case witnesses. |
  | E19 | 27b, 27d, 29b, 30 (a) | 27b point 13 superseded; eight r5 open points; L-C7 to L-C20 recorded, L-C19 withdrawn, L-C20 stands. |
- r6 (2026-12-20): as built for [C], merged as stage P6-08c with generator 0.56.0, schema 32, world report v15, 172 streams. [B] and its targets unchanged; no rule's meaning changes beyond what a ruling, reading or review records. Changes:
  - Status, the reading list and section 0 brought to as built.
  - Rules written as built: L-C4 in 2 (`below`); R-6 in 3, 10.7.2, invariant 11 (30, 31 and 32 front as plots not in M); L-C7 and audit A3 in 10 (the landmarks 24 to 28 and the below square have no off switch); the radius without `std::clamp` in 10.0 and 18 (integration notes 13: `r_max` when a hand-made tuning puts it below `r_min`); the pending governing building and the room rule of L-C13 and L-C16 with R-7 to R-13 in 10.0, 10.7.4 to 10.7.6 and 10.12; R-2 and impl note 12 in 10.3; R-3 and impl notes 5 and 6 in 10.5; impl notes 7 to 9 in 10.7.2; impl notes 16 to 18 in 10.7.5 and 10.7.6; R-1 in 10.9; R-4 in 10.10.1; audit A2 in 10.11; impl notes 10, 23, 24, 26 and 29 in 10.12, 10.14 and 10.15; R-14, R-15, R-17 and L-C24 in 10.16.2, 10.16.4, 17 and invariants 15 and 29; D-A2 (the separation filter as a definition) in 10.16.2 and 18; D-A3 (ruin relaxation in the frame only) in 10.16.5; PL0 continuing past a bad key and PL2's `has a bad value` in 17; `needle_undone` in 19; the viewer as built (the link drawn as a road track, U17 `--expect-link`) in 20; arcs and access lanes held as lanes in invariant 5, the retired P6-08 scan and invariant 26 as an exact set in 22.
  - Shipped values: dwarf `gate_only_mm` 38500 (L-C12), goblin `galleries` 4 (L-C17), goblin `arc_2` 350, faerie `trunk_gap_m` 8 (L-C5); goblin `above` stays 600 (10.13 with the sweeps as run, 12).
  - Section 23.1: the measured values of 0.56.0 beside every target, with their sources; restated bounds marked: PB6 and PC19 (r5, L-C21), PC3 (L-C5), PC12, PC15 and PC22 hard for every plan (L-C21), PC16 and PC23 (L-C20), PC28 (L-C23, counting only ladder moves beyond 81 m; 0.48% pooled).
  - Section 25: the slow entry's times and L-C18, the retired cases, the `p608c-055` reading (L-C7), the hand grids by their file names (L-C11), no hash case added, `check-world` after the last change (L-C14).
  - Section 29b: every lead ruling L-C1 to L-C24 in full, and where each integration reading is written. Paul's decisions of 2026-12-19 named where they apply (10.2 (b), 10.7.2, 10.7.4, 10.7.5, 10.14, 10.15, 10.16).
  - New section 31: open after P6-08c (critic F1 closed by the census, F3 to F8; PC16 and PC21 reported; the audit's A1 to A5 and D-A1 to D-A3; the viewer's weak points; coverage; Paul's direction for underground realms in three dimensions in P6-09; the 3D track's `PlanIndex` additions and pads that follow the plan centre).
