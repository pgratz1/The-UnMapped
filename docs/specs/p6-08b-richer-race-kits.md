# P6-08b Richer race kits

Status: **r2**. The sections marked **[B]** are as built and merged as stage P6-08b: generator **0.55.0**, schema **31**, world report **v14**, history report v23 unchanged, 170 streams, 23 `world-hashes.sh` cases. The sections marked **[C]** are the plan of the next stage, **P6-08c** (0.56.0, schema 32, world report v15, 171 streams), not built, amended only by what P6-08b taught. Baseline of [B]: generator 0.54.0 (P6-08 r4, as built), schema 30, world report v13. This text extends `docs/specs/p6-08-settlement-plans.md` (called **P6-08** below; "P6-08 9.4" means its section 9.4). Every rule of P6-08 holds unless a section here replaces it. It changes no history byte and no table or layer but `meta`, `plan_kit`, `site_plan` and `plan_part`.

Read: P6-08 (all; its 31 (a) is the list of work), `docs/reviews/p6-08-settlement-plans-world-critic.md` (F1 to F6), `docs/reviews/p6-08-settlement-plans-audit.md` (A1, A2, A4), proposals "The faerie veil" and "Schema 30: settlement plans (P6-08)", design section 7 ("Style of built places", "Cities and villages"). For [B] as built: `docs/reviews/p6-08b-integration-notes.md` (readings R-1 to R-11), `p6-08b-impl-notes.md`, `p6-08b-tests-notes.md`, `p6-08b-richer-race-kits-audit.md`, `-validation.md`, `-world-critic.md`, `p6-08b-viewer-notes.md`; the lead's rulings L-B1 to L-B16 are in section 29.

## 0. Scope and split

The work is two kinds of change. The **frame rules** (street access, a floor for plain towns, house lots, footprint quality, drawing, the audit advisories) touch every plan of every kit and needed one calibration round together. The **kit character** (terraces, gate-only holds, warren arcs and loops, trunk rings, wall towers, grid-true orc streets, old seats and more landmark kinds, the faerie veil) adds parts per kit and reads the lots and frontage of the first. Each half has its own review images and world critic.

The lead took the split (27, point 1). Two stages, merged in order:

| Stage | Sections | Generator | Schema | World report | Streams |
|---|---|---|---|---|---|
| **P6-08b** frame rules (merged) | marked **[B]**, with tunnels to halls below (needed by rule 1) | 0.55.0 | 31 | v14 | 170 |
| **P6-08c** kit character and veil (planned) | marked **[C]** | 0.56.0 | 32 | v15 | 171 |

Sections without a mark apply to both.

Not here: buildings, interiors, clutter (runtime, from the plan and `layout_seed`); site plans (P6-09); creatures (P6-08a); the quay lead that tangles into the ring at the water (P6-10, 31).

# Part 1. Rules

## 1. Purpose

Plans become places a crowd can use. Every landmark and civic plot fronts a street or the square (rule 1). Every town and city has a square and civic plots whatever history left it (rule 2). House lots line the streets (rule 3). Halls below ground join the gate by tunnels. Footprints no longer collapse to slivers where the anchor sits on a shore (rule 6). Nothing stands on wet ground (L-B6). The 2D drawing shows below-ground parts, tunnels and ruins by decay (rule 7). Then each people gets its own character [C]: elven terraces, dwarven gate-only holds, goblin warren arcs and loops, faerie trunk rings, orc wall towers and grid-true main streets, old seats and more landmark kinds, and the faerie veil as data for the runtime.

## 2. Terms (additions to P6-08 2)

- **Plot** means a stored part of kind 7. Its four corners c_0..c_3 are in plot order (P6-08 11.1). **Closed plot test** and **raster** as P6-08 10. The **square** is the plot of use 10; it is open ground where streets meet.
- **Below plot**: a plot whose four corners are not all built (P6-08 11.2, `PlanIndex::below`). With `frontage` 1 only a founder kit with `above` < 1000 and `tunnel` > 0 (12) may place one; with `tunnel` 0 every plot needs built corners. With `frontage` 0 the P6-08 slot rules apply unchanged, below plots included, so that `frontage` 0 gives the 0.54.0 plan. A **surface plot** is any other plot.
- **Street pieces**: the stored parts of kind 5 at the moment named. **Street samples** as P6-08 8.
- **Edge midpoint** m_j of a quadrilateral (corners c_0..c_3) = (rnd(c_j.x + c_{j+1}.x, 2), rnd(c_j.y + c_{j+1}.y, 2)), j = 0..3, indices mod 4.
- **Within D** (D = a half-integer given as 2D = n, an integer): a point P is within D of a segment (A, B) when, with L2 = |B − A|² and t = (P − A)·(B − A): t ≤ 0 and 4|P − A|² ≤ n², or t ≥ L2 and 4|P − B|² ≤ n², or 0 < t < L2 and 4 cross(B − A, P − A)² ≤ n² L2. Within D of a polygon: of one of its sides. (P6-08's "near" is within 1.5, n = 3.)
- **Strictly inside** a plot or lot row: inside by the closed test of P6-08 10 (3) and not within 1.5 of its boundary.
- **Street-clear** (a quadrilateral Q): no sample of a laid street piece (kind 5, any use) lies strictly inside Q.
- **Dry at every metre** (a quadrilateral Q; R-3, L-B6): no integer metre point of closed Q is wet by `plan_wet` (open water or a river band of P6-08 6). This is the test the 3D track uses. The 2 m raster alone let 1 m points of plots and lots lie on water.
- **fill(C)** of a footprint about C: area2 = Σ_{k=0..15} cross(V_k − C, V_{k+1} − C) (never negative: the footprint is star-shaped and k runs clockwise); fill = area2 × 1,000,000 div (6284 × R_s²), or 1000 when R_s = 0. A full 16-gon at R_s has fill 974; the critic's "under half the nominal disc" is fill < 500 on this measure up to the polygon's 2.6% shortfall.

## 3. Fronting (rule 1) [B]

**Definition.** A quadrilateral Q (a plot or a lot row) **fronts** a street piece L of width w when some sample q of L is within (w + 2 × `front_m`)/2 of Q's boundary (2, n = w + 2 `front_m`) and Q is street-clear. Q **fronts the square** when Q is not the square and the two quadrilaterals are within `front_m` of each other: some corner of Q is within `front_m` (n = 2 `front_m`) of a side of the square, or some corner of the square is within `front_m` of a side of Q. (Two disjoint convex quadrilaterals reach their least distance at a vertex of one against a side of the other, so the test is exact.) The library's `plan_fronts_line` tests the distance only; the street-clear half is the caller's (slot fit, `plan_plot_reach`).

**Fronting by class.** With M = {11 seat, 12 temple, 13 guild house}:

| Plot | It fronts when |
|---|---|
| surface plot of a use in M | it fronts a main street (use 1) or the square, or it is the end of an **access lane** (5.3) whose far end is a main-street sample or lies within 1.5 of the square |
| surface plot of any other use but 10 and 16 | it fronts a street of use 1, 2, 3, 5 or 6, or the square |
| below plot (any use) | it is the end of a tunnel chain (5.4) that reaches C |
| lot row | it fronts the street named by its `ref` (7, R-7) |

The square (10) and the burial ground (16) are exempt from fronting: the square is where streets meet, and the burial ground stands at or beside its tomb's cell (5.6). The burial ground is **not** exempt from invariant 10: no street, lane or tunnel crosses it (L-B1). It gets an access lane when one is valid (5.3); that is reported, not bound.

A **direct** fronting is one by a street piece or the square that is not the plot's own access lane. A plot's own access lane (use 6 with `ref` its seq) is lane access, never direct, whatever the plot's use (L-B3); another plot's access lane may front a plot outside M directly. Both counters are computed on the stored parts with `plan_plot_reach` (the reader's function): `plans.landmarks_by_access` counts placed plots of uses 11 to 15 ([C] and 24 to 27) that front only by their own access lane; `plans.landmarks_unreached` counts placed plots of uses 11 to 15 and 17 to 23 ([C] and 24 to 27) that do not front at all (0 by construction; a hard target).

## 4. Footprint quality (rule 6) [B]

### 4.1 Recentring (runs after P6-08 7.1)

C0 = the centre of P6-08 7.1. Compute 7.2 and 7.3 at C0 and **f0** = fill(C0). When `sliver_permille` = 0, or f0 ≥ `sliver_permille`, or the plan is empty, C = C0 and nothing else changes. Otherwise:

1. Candidates, in order: C0 (index 0), then the points off(r, k) about the plan origin O = (0, 0) (the anchor cell's centre, the origin of C0) for r = `centre_step_m`, 2 × `centre_step_m`, ..., while r ≤ `centre_max_m`, and for each r, k = 0..15. A point equal to C0 is skipped.
2. A candidate P (≠ C0) is **eligible** when it is dry, inside the map and allowed for s (P6-08 6), and, with 7.2 and 7.3 computed at P (entries, axis, rays, spikes and guard all from P), the point (0, 0) is inside the footprint about P or near its boundary (P6-08 2). The anchor cell's centre always stays in its own town.
3. C = the eligible candidate with the largest fill, by a strict comparison in candidate order (so C0 and then the smaller index win every tie). C ≠ C0 adds 1 to `plans.recentred`. Everything that 7.2 and 7.3 write (C, gates, k0, the build ring, rays, spikes, the cut-ray count) is saved and restored between candidates.

The jitter draws j_k are keyed by (s, k) (P6-08 7.3) and do not depend on C, so a candidate costs no draw. The separation filter of P6-08 6 tests other plans t with D_st < 2 × (Rcap_s + 48) + `gap_m`; it becomes 2 × (Rcap_s + max(48, `centre_max_m`)) + `gap_m`. The wider filter only adds plans that cannot bind any point within Rcap_s + 48 of O_s, so it changes no result for a plan that is not recentred.

**What moves.** Only plans with f0 < `sliver_permille`: their C, axis, rays, and every part built from them. The anchor, R_s, walled, kit, owner kit, year, decay, stone, clearing and `layout_seed` never move. P6-08 invariant 6 (across) still holds, since it bounds r_k, not C.

### 4.2 Field gates off the shore

P6-08 8.1 (L-P19) tests the point C + off(b_k + 16, k). The 16 becomes the tuning field `gate_shore_m` (range 16 to 64, absent 16, shipped 32). The point test is made at C + off(b_k + `gate_shore_m`, k); when `gate_shore_m` > 16 the test also requires every sample of the segment (W_k, C + off(b_k + `gate_shore_m`, k)) to be not open water (R-8). A given 16 equals the absent field, which is the 0.54.0 point test. This applies to every kit: a field gate onto a shore is wrong for all peoples. It can remove or move field gates and their main streets in any plan with a shore near its ring.

## 5. Plots on streets (rule 1) [B]

### 5.1 Order within a plan (replaces P6-08 5.5)

7.1, **4.1**, 7.2, 7.3, 7.4, 8 (build ring; field gates 8.1 with **4.2**; walls; gates), 9.1 main streets (with **10.6** for grid kits [C]), 9.2 ring, 9.3 splitting at open water for main and ring streets, raster marking 10 (1) and (2) (**towers 10.5 marked here** [C]), 11.1 square, **6.1 square floor**, 11.2 landmarks as **5.2** (with access lanes 5.3 and tunnels 5.4 laid at each placement, the burial ground by **5.6**), **6.2 civic plots**, 9.2 grid with 9.3 splitting, 9.4 lanes, **10.3 arcs** [C], **7 lots**, **10.4 trunk rings** [C], **10.8 loops** [C], **10.1 terraces** [C], then the stored **bridges**, 12 districts, 13 row values, quays and landings.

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
| 17 to 27 | 6.2 and 10.7 |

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

**Rule.** The founder kit's `lot_w` = 0: no lots. Else, after 9.4 (and [C] 10.3), for each street piece in seq order of use 1, 2, 3 or 5 (not quay leads, not access lanes; a closed ring street is taken as a polyline), width w, with `lot_w` and `lot_d` of the founder kit:

1. **Chords**: with vertices P_0..P_n, skip zero-length segments; a chord is a maximal run of consecutive segments of equal bearing, from its first vertex A to its last B. d = bearing(B − A), L = isqrt(|B − A|²), n_s = L div `lot_w`; skip when n_s = 0.
2. For σ = +4 (right of A→B) then −4, and l = 0..n_s − 1: F_l = A + (rnd((B − A)_x × l × `lot_w`, L), rnd((B − A)_y × l × `lot_w`, L)); e = (w + 1) div 2 + 1; lot l = (F_l + off(e, d + σ), F_{l+1} + off(e, d + σ), F_{l+1} + off(e + `lot_d`, d + σ), F_l + off(e + `lot_d`, d + σ)).
3. Lot l **fits** when the quadrilateral Q_l from the first lot of the row it would join to lot l is acceptable (R-5): with the current run starting at l_0 and holding k lots, the row start is r_s = l_0 + (k div `lot_run_max`) × `lot_run_max` (r_s = l for a new run), and Q_l = (F_{r_s} + off(e, d + σ), F_{l+1} + off(e, d + σ), F_{l+1} + off(e + `lot_d`, d + σ), F_{r_s} + off(e + `lot_d`, d + σ)). Q_l is acceptable when its four corners are built, it is street-clear, every raster point in it (closed test, orientation from its first three corners) is inside, dry, on no reserved cell, unmarked, and owned by no plot or by the current run only, it is dry at every metre (R-3), and it fronts its street piece by 3 (R-7: a chord of equal D16 bearing may bend away from the street, as a ring street's kink of about 6 m did). The stored row is tested this way because it is not exactly the union of its lots (rnd).
4. Each maximal run of consecutive fitting lots l..l' gives rows of at most `lot_run_max` lots, from l upward. A row's points are F_{r_s} + off(e, d + σ), F_{l'' + 1} + off(e, d + σ), F_{l'' + 1} + off(e + `lot_d`, d + σ), F_{r_s} + off(e + `lot_d`, d + σ) for its first lot r_s and last lot l''. Q_l is marked with the run's owner id (one fresh id per maximal run) as each lot is accepted, so the next lot of the run may share its edge and nothing later may overlap it.

**District race** at point P: F_s when the plan has n = 0 sectors (P6-08 12) or P is inside the core polygon K; else the race of sector j = ((bearing(P − C) − k0) mod 16) div (16 div n) of the largest-remainder sector assignment of P6-08 12 (the same assignment as the districts). The front midpoint is (rnd(front start + front end, 2)).

Lots are placed for ruins too (they are foundations under decay). They never cross a wall (wall samples are marked), a plot, a gate's street, a lane or water.

**Shipped values** (12): elf 8 × 12, goblin 4 × 6, orc 6 × 10, human 6 × 12 (`lot_w` × `lot_d`, calibrated), dwarf 8 × 10, faerie none. The dwarf kit ships `lot_w` 8, but no dwarf plan had a lot row in any measured world (the critic's 121 plans on seeds 0 to 11; the validation census of 200 worlds). The cause is not traced; see 30 (a).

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
| [C] terrace (13) | 1 px line, dash 6 on 2 | (110, 130, 80) |
| [C] trunk ring (14) | each point a disc of diameter width | (60, 100, 40) |
| [C] tower (15) | fill | (40, 35, 30) |
| [C] plots 24 to 27 | fill | shrine (160, 140, 200), sanctum (90, 60, 120), harbour house (90, 120, 150), old seat (110, 70, 70) |

### 8.2 Legend

`plan_legend` gains, after `gate`, the rows `lot row`, `access lane`, `tunnel`, `hall below`, `below`. `plan_plot_legend` gains, after its P6-08 rows (seat, temple, guild house, order house, library, any other plot, square, burial ground), the rows `market`, `hall`, `inn`, `well`, `smithy`, `granary`, `wayshrine`. [C] adds `terrace`, `trunk`, `tower`, `shrine`, `sanctum`, `harbour house`, `old seat`.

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

## 9. Audit advisories [B]

- **A1.** `plans_tuning_from_meta` runs `plans_order_problem` and `plans_values_problem` (and the new order check of 13) on the meta tuning, and a plans value out of range is flagged too; any failure makes PL6 return `meta differs`, before PL7 runs. No `std::clamp` sees `r_min` > `r_max`. (A generic meta error for an out-of-range plans value was a defect fixed in integration.)
- **A2.** `split_runs` returns the points unchanged when the line is closed and has fewer than two samples. It is reached by tests through the seam `plan_split_runs(points, closed, all_bad)` in `worldgen/derive/plans.hpp`; the stage does not call the seam.
- **A4.** E is read through one library function, `plans_end_year` (beside `plans_tuning_from_meta`). `PlanIndex::load` applies it to the meta key `history_end_year` (P6-05 L-K3); the stage applies it to the history span it holds (`history_params().span`, formatted as the same text). The end-year check is **PL0** (L-B4): it runs after PL0's kit check and before PL1, message `end year differs`. It cannot be reached from a world file, since the world reader refuses a file whose `history_end_year` differs from `param.history_span` before any plan check (R-9); that reader check is the guarantee, and PL0 stays as a guard.

None of the three changes a world byte.

# Part 2. Kit character [C]

## 10. Per-kit parts

Every [C] plot, lot and tower is subject to the dry-at-every-metre test of 2 (R-3, L-B6), as the [B] ones are.

### 10.1 Elven terraces

Kit `terrace_mm` = T > 0. Levels L_j = h(C) + j × T for integers j. On each ray k with b_k > 0, walk r = 2, 4, ..., b_k with P_r = C + off(r, k), P_0 = C; ray k **crosses** level j at the smallest r where (h(P_{r−2}) − L_j) and (h(P_r) − L_j) differ in sign or h(P_r) = L_j; the crossing point is P_r. For each j, the rays that cross it form cyclic runs of consecutive rays; a run of at least 3 rays is a terrace part (kind 13) with its crossing points in ray order (all 16: a closed line, first point repeated). Parts in order of (|j|, j < 0 first, the run's first ray, where a full ring starts at ray 0); at most `terrace_max` parts. Use 1, width 0, ref = j, race F_s. Terraces cross streets, plots and lots freely: they are where the ground is cut and levelled.

### 10.2 Dwarven gate-only holds, and squares and civic plots below

Founder kit `gate_only_mm` > 0 and `above` < 1000: **relief** = max − min of h over C and the build-ring points W_k with b_k > 0. When relief ≥ `gate_only_mm`, the plan is **gate-only**: after the build ring of P6-08 8 is computed, b_k = min(b_k, `gate_only_m`) for every k, no wall part is stored (`walled` keeps its pre-pass value: the gate is cut in rock), and the surface polygon is the build ring (points W_k). The square and every plot are then below plots joined by tunnels. Counter `plans.gate_only`.

Amended by P6-08b (L-B7, L-B11): 377 dwarven fortresses in 200 worlds (346 of them standing) had no square, because the [B] floor square is a surface plot with an access lane and a dwarven court has no room for one. So for **every** founder kit with `above` < 1000 and `tunnel` > 0, gate-only or not, 6.1 steps (ii) to (iv) accept a below slot with a tunnel (5.4) in place of an access lane, and civic plots that find no surface slot take a below slot with a tunnel (6.2 already allows this for ray slots). Target: every standing dwarven fortress has a square (PC6).

### 10.3 Goblin warren arcs (fixes the spoked wheel)

Kit `arc` = α > 0. After 9.4, a **spoke** is a ray that carries a gate or the start of a kept lane. For each pair of cyclically consecutive spokes k_a, k_b (k_b after k_a clockwise) with 1 ≤ (k_b − k_a) mod 16 ≤ 4: the arc is P_k = C + off((b_k × α div 1000) div 2 × 2, k) for k = k_a..k_b. It is stored when every sample is built, dry and plot-clear (P6-08 9.4) and it has two distinct points: kind 5, use 2, width max(2, `street` − 2), ref 0, race F_s, after the lanes; its samples are marked. Arcs are laid street pieces for lots (7). The kit stays a warren (`ring` 0) for 9.4.

### 10.4 Faerie trunk rings

Kit `trunk_gap_m` = g > 0. Rings j = 1, 2, ... while j × g ≤ max b_k. Positions: for i = 0..15, C + off(j g, i); for j ≥ 3 also, between i and i + 1, the point (rnd(A_x + B_x, 2), rnd(A_y + B_y, 2)) of the two neighbours, giving 32 positions in angular order. A position is kept when it is built, dry, on no reserved cell, unmarked, and draw(K_trunk, s, j, i', 0) mod 1000 < `trunk_keep` (i' the position's index 0..15 or 0..31), with K_trunk = stream_key(seed, "derive.plans.trunk") (stream **171**). Each ring with a kept position is one part: kind 14, points the kept positions in order (a point list), use j, width `trunk_m`, ref 0, race F_s. Kept positions are marked with radius `trunk_m`/2, so later parts avoid them. Faeries have `lot_w` 0: they live in the trunks.

### 10.5 Wall towers

Owner kit (W_s: the owner built the walls) `tower_every` = n > 0, and the plan has wall parts:
- **Gate towers**: for each gate on ray k whose point G_k is within 1.5 of a stored wall sample: two towers centred at G_k ± off(half + `tower_m` div 2, k + 4), half as P6-08 8.2. Use 2, ref = the gate's seq.
- **Wall towers**: for k with (k − k0) mod n = 0, no gate on ray k, b_k > 0, and W_k a sample of a stored wall run: a tower centred at W_k. Use 1, ref = the wall part's seq.

A tower is a square of side `tower_m`, axis k, corners in plot order; kind 15, width 0, race W_s. Towers are laid after the walls and marked on the raster (5.1), so plots and lots avoid them; a tower that is not dry at every metre is not stored. Order: gates by ray, two towers each (+ then −), then wall towers by ray.

### 10.6 Orc main streets that follow the grid

Founder kit `grid_main` = 1 and `grid` > 0: before the walk of P6-08 9.1, try an **L-street**: of the four grid directions {k0, k0 + 4, k0 + 8, k0 + 12}, a1 = the one maximising (C − G_k)·(dx, dy) (ties to the smaller index in that list), a2 = the one of the two perpendicular to a1 maximising the same; L1 = rnd((C − G_k)·(dx_{a1}, dy_{a1}), 1024); corner Q = G_k + off(L1, a1). The street is G_k, Q, C (Q dropped if equal to either). It is taken when every sample is built and not open water (rivers are bridged); else the walk of 9.1 runs as before. So every orc main street is one or two legs along the grid, and the two legs to C lie on the grid streets through the centre.

### 10.7 Old seats and more landmark kinds

The landmark list of P6-08 11.2 is extended, after the library:

| Use | Landmark | When | Side (m) | ref | race | Keys (frontage slots) |
|---|---|---|---|---|---|---|
| 24 | shrine | sites of kind 5, `settlement` s, in force, ascending id | `shrine_m` | site | W_s | \|S − C\|², index |
| 25 | sanctum | sites of kind 7, `settlement` s, in force, ascending id | `sanctum_m` | site | W_s | −\|S − C\|², index |
| 26 | harbour house | each harbour merged into a gate (P6-08 7.2), ascending site id | `harbour_m` | site | W_s | dist16(β, k_g of its gate), \|S − G_g\|², index |
| 27 | old seat | the smallest-id civilization c with `capital` = s that is not the seat's civilization (11.2) and ended at or before Y_s | (seat_kind[kind] × 3 div 4) div 2 × 2 | civ | race of c | −h(S), \|S − C\|², index |

Uses 24 to 27 are not in M: they front any street or the square.

### 10.8 Goblin warren loops

Founder kit `tunnel_loops` = 1: after the lots, for each below plot P in placement order: the other below plots Q with no tunnel yet between P and Q; pairs (m_j of P, m_i of Q) sorted by (|m_j − m_i|², Q's seq, j, i); the first valid one (5.4's validity, with P and Q excluded from the obstacle test) gives a tunnel of use 2 (loop), ref = P's seq. At most one loop per plot.

## 11. The faerie veil (rule 5)

Two columns of `site_plan` (15.2), metres from the footprint boundary (a point inside the footprint is at distance 0):

- `veil` = `veil_m` of the **owner** kit W_s when the plan stands at E (decay 0) and that value is > 0; else 0.
- `veil_welcome` = max(`veil`, `veil_welcome_m` of the owner kit) when `veil` > 0; else 0.

So a faerie-held living town is veiled whoever founded it; a town of faerie founders held by another people is not; a fallen faerie town has no veil (proposals, Paul's confirmation of 2026-12-17). The runtime shows the town to a player within `veil` m, and to a welcome player within `veil_welcome` m; who is welcome is the runtime's. The 2D viewer shows everything, as now.

# Part 3. Data

## 12. Kit fields (`plan_kit`), additions

Every new field is **optional**; absent gives the 0.54.0 rule (the value in the "absent" column). The data check `plan_kit_values` adds: `lot_w` 0 or 4..24; each `civic_i` 0 or 17..23, the non-zero ones distinct; `tunnel` 0 or 2..8 (1 is refused); [C] `terrace_mm` 0 or 1000..20000, `gate_only_mm` 0 or 2000..100000, `arc` 0 or 200..900, `trunk_gap_m` 0 or 4..32. The content hash includes the defaults of absent fields (as P6-04a). A test file that leaves a field out writes the field's absent value, as the data loader does.

| Field | Range | Absent | dwarf | elf | faerie | goblin | human | orc |
|---|---|---|---|---|---|---|---|---|
| [B] `lot_w` (m) | 0, 4–24 | 0 | 8 | **8** | 0 | **4** | **6** | **6** |
| [B] `lot_d` (m) | 4–32 | 12 | 10 | **12** | 8 | **6** | **12** | **10** |
| [B] `civic_1`..`civic_6` (use) | 0, 17–23 | 0 | 18 21 17 22 20 19 | 18 20 17 23 19 0 | 20 18 23 17 0 0 | 17 21 22 20 18 0 | 17 18 19 21 20 22 | 18 21 17 20 22 19 |
| [B] `tunnel` (m) | 0, 2–8 | 0 | 4 | 0 | 0 | 2 | 0 | 0 |
| [C] `terrace_mm` | 0, 1000–20000 | 0 | 0 | 2500 | 0 | 0 | 0 | 0 |
| [C] `gate_only_mm` | 0, 2000–100000 | 0 | 12000 | 0 | 0 | 0 | 0 | 0 |
| [C] `gate_only_m` | 4–32 | 8 | 8 | 8 | 8 | 8 | 8 | 8 |
| [C] `arc` (per mille) | 0, 200–900 | 0 | 0 | 0 | 0 | 600 | 0 | 0 |
| [C] `tunnel_loops` | 0–1 | 0 | 0 | 0 | 0 | 1 | 0 | 0 |
| [C] `trunk_gap_m` | 0, 4–32 | 0 | 0 | 0 | 10 | 0 | 0 | 0 |
| [C] `trunk_m` | 1–8 | 2 | 2 | 2 | 3 | 2 | 2 | 2 |
| [C] `tower_every` (rays) | 0–8 | 0 | 0 | 0 | 0 | 0 | 4 | 2 |
| [C] `tower_m` | 4–12 | 6 | 6 | 6 | 6 | 6 | 6 | 6 |
| [C] `grid_main` | 0–1 | 0 | 0 | 0 | 0 | 0 | 0 | 1 |
| [C] `veil_m` | 0–200 | 0 | 0 | 0 | 20 | 0 | 0 | 0 |
| [C] `veil_welcome_m` | 0–1000 | 0 | 0 | 0 | 150 | 0 | 0 | 0 |

The bold [B] values are those of the calibration round (integration notes 7, sweep k3): they give lots of 48 to 72 m² and keep the town lot counts of a sweep with shallower lots. The human `tower_every` 4 is Paul's answer to question 4 (28).

Kit field count: 33 + 9 [B] = **42**; + 12 [C] = **54**. Civic lists read: humans market, hall, inn, smithy, well, granary; orcs a war hall first, smithy, market, well, granary, inn; elves hall, well (spring), market, wayshrine, inn; dwarves hall, smithy, market, granary, well, inn (halls mostly below); goblins market, smithy, granary, well, hall; faeries well, hall, wayshrine, market (question 1). A village takes the first entry, a town the first three, a city the first five, a fortress the first two. Faerie towns stay at `size` 600 (question 2). Goblins have `square` 0; the floor (6.1) still gives every goblin town and city a square at `square_floor_<kind>` (question 3).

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
| [C] `terrace_max` | 0–16 | 0 | 8 |
| [C] `trunk_keep` (per mille) | 0–1000 | 0 | 700 |
| [C] `shrine_m`, `sanctum_m`, `harbour_m` | 6–48 | 6 | 8, 12, 12 |

The calibration round left every [B] field of this table at its r1 value. The burial ground's search radius of 5.6 (16 m) is a constant, not a field.

Field count: 74 + 26 [B] = **100**; + 5 [C] = **105**. New order check (`plans_order`): `plans: centre_step_m is above centre_max_m`. Inside the ranges it cannot fire (4 to 32 against 48 to 128); it stays as a data check and needs no test of its own (L-B5). No new value check beyond the ranges.

**Meta keys**: `plans.<field>` for every field, and the counters: P6-08's four, plus [B] `plans.recentred`, `plans.landmarks_by_access`, `plans.landmarks_unreached`, `plans.civic_unplaced`, `plans.floor_missed`, and [C] `plans.gate_only`. P6-08b: 100 + 9 = **109** keys; P6-08c: 105 + 10 = **115**.

# Part 4. Schema, reader, checks

## 14. Codes (additions to P6-08 16)

| `kind` | Part | Points | `use` | `width` | `ref` |
|---|---|---|---|---|---|
| 5 | street | polyline | **6 access** (word `access`) | as streets | the served plot's seq |
| 7 | plot | polygon, 4 | **17 market, 18 hall, 19 inn, 20 well, 21 smithy, 22 granary, 23 wayshrine** [B]; **24 shrine, 25 sanctum, 26 harbour house, 27 old seat** [C] | 0 | 0 (17–23); site id (24–26); civilization id (27) |
| 11 | tunnel [B] | 2 | 1 hall tunnel (word `hall tunnel`), 2 loop [C] | `tunnel` of the kit | the served plot's seq (use 1), the first plot's seq (use 2) |
| 12 | lot row [B] | polygon, 4 | the number of lots, 1..`lot_run_max` | 0 | the street's seq |
| 13 | terrace [C] | polyline, ≥ 3 (closed when first = last) | 1 | 0 | level index j (any integer) |
| 14 | trunk ring [C] | point list, ≥ 1 | ring index j ≥ 1 | `trunk_m` | 0 |
| 15 | tower [C] | polygon, 4 | 1 wall tower, 2 gate tower | 0 | wall seq (1), gate seq (2) |

**Parts order** (replaces P6-08 13's): kinds 1 to 10 as P6-08 (streets: main by gate ray with their quay leads, ring pieces, [C] arcs, grid, lanes, then access lanes in placement order; then bridges from the final streets; plots in placement order, the square re-placed by 5.5 after the seat; districts, quays, landings), then 11 tunnels (placement order, [C] loops after hall tunnels), 12 lot rows (7's order: street, chord, side, l), [C] 13 terraces, 14 trunk rings, 15 towers. New kinds come after 10 so that a plan with none of them keeps 0.54.0's seq. The stage checks that each plot's seq is in step and fails otherwise.

## 15. Schema

### 15.1 Schema 31 [B]

```sql
CREATE TABLE plan_kit (race INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, size INTEGER NOT NULL, rays BLOB NOT NULL, jitter INTEGER NOT NULL, max_grade INTEGER NOT NULL, above INTEGER NOT NULL, weave INTEGER NOT NULL, ring INTEGER NOT NULL, grid INTEGER NOT NULL, street INTEGER NOT NULL, wall_kind INTEGER NOT NULL, walled INTEGER NOT NULL, wall_inset INTEGER NOT NULL, core INTEGER NOT NULL, home_use INTEGER NOT NULL, clear INTEGER NOT NULL, thin INTEGER NOT NULL, square INTEGER NOT NULL, lanes INTEGER NOT NULL, lot_w INTEGER NOT NULL, lot_d INTEGER NOT NULL, civic BLOB NOT NULL, tunnel INTEGER NOT NULL) STRICT
```

`civic` = the six `civic_i` values as u16 little-endian (12 bytes). `site_plan` and `plan_part` DDL unchanged; `plan_part` gains the codes of 14 [B]. `SCHEMA_VERSION`, `user_version`, `meta.schema_version` 31; readers refuse 30. **Why a bump**: the `plan_kit` DDL changes, and new `kind` and `use` codes are contract values that a schema-30 reader would refuse (PL3), so a 30 reader must not open a 31 world.

### 15.2 Schema 32 [C]

`plan_kit` gains, after `tunnel`: `terrace_mm, gate_only_mm, gate_only_m, arc, tunnel_loops, trunk_gap_m, trunk_m, tower_every, tower_m, grid_main, veil_m, veil_welcome_m` (INTEGER NOT NULL each). `site_plan` gains, last: `veil INTEGER NOT NULL, veil_welcome INTEGER NOT NULL`. `plan_part` gains the codes of 14 [C]. Schema 32; readers refuse 31.

`schema.md` gains the DDL, the codes and a changelog row for each.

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
The colour constants of 8.1 are in the same header. `PlanRow` gains `veil` and `veil_welcome` [C]. `plan_use_word` gains `access` (5, 6), `market` .. `wayshrine`, `hall tunnel` (11, 1), [C] `shrine`, `sanctum`, `harbour house`, `old seat`; `plan_part_word` gains `tunnel`, `lot row`, [C] `terrace`, `trunk ring`, `tower`. `plan_text` appends, before the quarters: `, <n> lots` when n > 0, `, civic: <words in seq order, ','-joined>` when any; [C] `, veiled <veil> m` when `veil` > 0. Every consumer still loads through `PlanIndex`.

## 17. Reader checks (changes to P6-08 18)

| # | Change |
|---|---|
| PL0 | [B] after PL0's kit check and before PL1: the end year read by `plans_end_year` equals the history tables' end year: `end year differs` (A4, L-B4; unreachable from a world file, R-9) |
| PL2 | [C] `veil` ≥ 0 and `veil_welcome` ≥ `veil`; both 0 when decay > 0; `veil_welcome` 0 when `veil` is 0 |
| PL3 | kinds 1 to 12 [B] (1 to 15 [C]); uses as 14 (kind 12: 1..`plans.lot_run_max` from meta); widths as 14; point counts as 14 |
| PL5 | refs as 14: access lane and tunnel → a kind-7 part of the same plan; lot row → a kind-5 part of use 1, 2, 3 or 5 (or [C] an arc, use 2); [C] tower → kind 3 (use 1) or kind 4 (use 2); plots 24 to 26 → sites of kind 5, 7, 10; 27 → a civilization |
| PL6 | kit rows: the new columns in range (12), `plan_kit_values` and `civic` 12 bytes; meta: range, then `plans_order` and `plans_values` (A1), any failure `meta differs`; the new counters match |
| PL7 | every plan equals 4 to 7 and P6-08 5 to 13 recomputed under the meta tuning and the kit rows ([C] 4 to 11); all nine counters are compared |

In [B], PL7 runs in `PlanIndex::load` (27, point 5). In [C] it moves out of `load` to `check-world` and the tests (L-B14): `PlanIndex::load` runs PL0 to PL6, and the full check with PL7 stays available to the reader tests and the reference.

## 18. Determinism notes (for the auditor)

- Integers only. New products: fill's area2 ≤ 16 × 400² at the extreme tuning (`r_max` 200, ray cap 2000), × 10⁶ ≈ 2.6 × 10¹², inside int64. Within-tests with vectors of at most 850 m (|v|² ≤ 7.2 × 10⁵): 4 cross² ≤ 4 × (7.2 × 10⁵)² ≈ 2.1 × 10¹²; n² L2 ≤ 28² × 7.2 × 10⁵ ≈ 5.7 × 10⁸. Lot interpolation (B − A) × l × `lot_w` is at most a few 10⁵.
- `div` and `rnd` on negative numerators through `plan_div` and `plan_rnd` (access and tunnel midpoints, lot interpolation, the lot row midpoint, `lot_quads`). Every `/` or `%` in the new code has a numerator that cannot be negative.
- Every choice ends in an index or id: recentring (candidate index, strict comparison), frontage slots (candidate index), access lanes (d², edge, piece, sample), tunnels (d², edge, target), lots (street seq, chord, side, l), the burial search (r, k), [C] arcs (ray), trunks (ring, position), towers (gate ray, then ray), L-streets (list order of grid directions), terraces (|j|, sign, ray).
- One new stream, [C] 171 `derive.plans.trunk`, keyed (settlement id, ring, position, 0). P6-08b adds none.
- Caches: street samples are bucketed in 16 m cells about C. Queries use the quadrilateral's bounding box with margin 0 for street-clear and 8 + `front_m` for fronting (street widths are at most 12). Out-of-grid samples and queries clamp to the same edge buckets. The buckets are rebuilt after the 5.5 cut, and grid streets and lanes are added as they are laid, so the cached answer equals the scan over all samples.
- Plans stay independent given the pre-pass; recentring reads only the pre-pass anchors and its own rays, and the wider neighbour filter (4.1) is exact. Thread count changes nothing (audit: `hash --detail` identical at 1, 3 and 6 threads and between GCC and Clang).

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
[C] v15 appends: `terraces`, `trunks` (sum of points of kind 14), `towers`, `gate_only` (meta), `veiled` (plans with veil > 0), `landmarks_more = <shrine>/<sanctum>/<harbour house>/<old seat>`.

## 20. The 2D viewer

[B] as built (`gdext/src/viewer/plan_shapes.*`): `build_plan_shapes` follows the drawing order of 8 with colours only from the table of `plan_index.hpp` and ruins only through `plan_decay_style`; the 8.3 patterns are in sample units (one per metre), so they do not change with zoom. Warrens are hatched where the district lies inside the surface polygon (the district's fan triangles clipped by those of the surface) and outlined elsewhere. Every shape carries its plan, seq and part kind; the test seams `plan_part_shapes(index, row, part, decay)` and `plan_shape_cover_m2` serve U7. Rivers inside a plan box follow 8.4.

**Key list**: while the Plans box is on, the rows `lot row`, `access lane`, `tunnel`, `hall below`, `below` (from `plan_legend()`) come first, then the 15 rows of `plan_plot_legend()`.

**Hover** (`ViewerModel::describe_plans`): on a lot row `; lots: <n> (<race key>)`; on a civic plot `; <use word>`; on a below plot ` (below)` after its use word (and after its name when it has one, so `; seat: <name>` is unchanged); `plan_text` supplies `, <n> lots` and `, civic: ...`. [C] on a veiled plan `, veiled <veil> m`.

**Headless checks**, on the existing check worlds (seed 90, 272, 161, 39 at 512, with the ferry and ruin-books worlds):
- **U4** (`--expect-lots`, seed 90): a standing town's hover holds `, <n> lots` with n = `PlanIndex::lots`, the viewer's index agrees, and a lot row's hover names `; lots: <n> (<race>)`.
- **U5**: a standing town's hover names a civic plot (`; hall`); it fails with `--expect-lots` and otherwise prints a note.
- **U6**: every below plot has no fill shape and exactly one outline.
- **U7**: a ruin of decay 3 or 4 covers less wall area than the same plan drawn at decay 0 (through the seam). Witnesses on seed 161 (decay 4), seed 39 and the ferry world (decay 3); the other worlds have no walled ruin of decay 3 or 4 and print a note.
- **L-B12**: at zoom 12, centred on a plan whose box holds a river band, no map river segment lies inside the box (0 on every world; 41 with the cut switched off, so the check detects the defect).
- **Z4** hides the plans while it measures river widths at zoom 512, since a plan box there takes the line out.
- [C] **U8** (`--expect-veil`): a veiled faerie plan's hover names its veil.

The scan script gains the witnesses `access_lane`, `tunnel`, `recentred` (from the v14 `[plans]` lines); [C] `veiled`, `gate_only`, `trunk_ring`.

## 21. For the 3D track (updates P6-08 23)

[B] as built:
- **Buildings** come from lot rows (kind 12): each lot (`lot_quads`) holds one building of the row's race kit, facing its street (the row's front edge, points 0 to 1), on its district's use, with `stone` and the biome palette; the per-lot seed is a hash of (`layout_seed`, part seq, lot index). Civic plots and landmarks (kind 7) hold their one building by use. No building stands outside a plot or lot.
- **Dry ground**: every plot and lot row is dry at every metre by `plan_wet` (invariant 18), the test the track already uses, so no building stands in a river band or open water. The river through a town is the plan's band at its true half width (8.4), not the 16 m river cells.
- **Halls below** (below plots) and **tunnels** (kind 11) are interiors and passages, not surface geometry; the surface shows only the gate court (the surface polygon).
- **Ground**: level streets, access lanes, plots, lots and the square.
- Recentred plans (4.1) moved their centre, rays and every part; the anchor did not move. `gdext-terrain-check` passed at 0.55.0.

[C] planned:
- For a gate-only hold the surface shows only the gate. Terraces (kind 13) are cut lines between levels: the ground on the side of C is levelled to the line's level L_j = h(C) + j × T (ref = j; h(C) from `plan_height_mm`).
- **Trunk rings** (kind 14) are the living trees faeries live in, of diameter `width`; clearing stays 0 for faeries. **Towers** (kind 15) stand on the wall.
- **Veil**: the runtime fades a plan in when the player is within `veil` m of the footprint (`veil_welcome` for a welcome player); `veil` 0 means always visible. The trees of the plan's ground stay visible outside the veil.

# Part 6. Invariants, targets, tests

## 22. Invariants (every seed; additions to P6-08 24)

P6-08 invariants 1 to 9 hold, with invariant 5's exemption for a seat on the square's slot withdrawn (5.5), access lanes tested in invariant 5 like grid streets and lanes (5.3), and invariant 9 using `gate_shore_m` (4.2). Invariants 10, 11 and 14 bind only with `frontage` 1.

10. **No crossing**: no sample of a street piece (uses 1 to 6) or bridge lies strictly inside a plot other than the square (the burial ground included, L-B1), or inside a lot row. Tunnels and [C] terraces are exempt.
11. **Fronting**: every placed plot of uses 11 to 15 and 17 to 23 ([C] and 24 to 27) fronts by its class (3); `plans.landmarks_unreached` = 0.
12. **Lots**: lot rows do not overlap one another or any plot (no raster point strictly inside two of them); no raster point of a lot row is wet or on a reserved cell (a burial ground's reserved cell is its own tomb's, 5.6); every lot row fronts its `ref` street (3); its four corners are built.
13. **Floor**: every plan of a kind with `square_floor_<kind>` ≥ 6 has a square, or is counted in `plans.floor_missed`; every plan has min(`civic_<kind>`, list length) civic plots, or the shortfall is counted in `plans.civic_unplaced`.
14. **Tunnels**: every tunnel lies inside its footprint or near it; every below plot has a tunnel chain ending at C.
15. **Anchor**: a recentred plan's footprint holds (0, 0) or is near it there; its fill is larger than f0. A stored world does not show which plans were recentred, so the C++ scan reports (does not fail) a plan whose footprint misses its anchor; the invariant is bound by the golden's per-plan hashes and by the reference's `check-world`.
16. [C] **Veil**: veil > 0 exactly for standing plans whose owner kit has `veil_m` > 0.
17. [C] **Gate-only**: a gate-only plan has no wall part and every r on its build ring ≤ `gate_only_m`.
18. **Dry** (L-B6, R-3): with `frontage` 1, every plot (every use, below plots and the burial ground included) and, always, every lot row is dry at every metre (2). [C] towers likewise.

## 23. Targets (1024 defaults; A = seeds 0–99, B = 100–199, each measured; X = 2048 seeds 0–9, reported)

### 23.1 Bounds

Restated from P6-08 25 (only those that change):

| # | Target | Bound |
|---|---|---|
| PN1 | invariants 1 to 15 and 18 (17 [C]) | hard, every world of A, B, X |
| PN2 | identity | `hash --detail` differs from 0.54.0 only in `file`, `schema`, `table meta`, `table plan_kit`, `table site_plan`, `table plan_part` (the same for 0.56.0 against 0.55.0) |
| PN4 | size | as P6-08; the reach share (60% of 2 R_s) at least 92% pooled (0.54.0: 92.5%, 92.9%; recentring may only raise it) |
| PN5 | seats | seat placed in ≥ 99% of capitals' plans pooled; unplaced landmarks ≤ 2% pooled (unchanged) |
| PN10 | rays cut | median `rays_cut_permille` **50 to 500** (L-B13; was 80 to 500): recentring moves a centre away from water, neighbours and slopes, so fewer rays are cut; plans with a cut ray ≥ 20% and weaving streets that turn as P6-08 |
| PN11 | file | three tables ≤ **384 KB** median at 1024 and ≤ **640 KB** in any world (was 256 and 400) |
| PN12 | time | `generate` seed 0 release: ≤ 0.54.0 + 1.5 s processor at 1024; `PlanIndex::load` ≤ **300 ms** at 1024 for P6-08b (L-B14; was 200 ms); P6-08c moves PL7 out of `load` (17) and states its own bound |

New (B for P6-08b, C for P6-08c):

| # | Target | Bound |
|---|---|---|
| PB1 | landmark and civic plots that front (3) | **100%, hard** (`landmarks_unreached` 0 in every world) |
| PB2 | plots and lot rows crossed by a street (invariant 10) | **0, hard** |
| PB3 | standing towns and cities with a square | **≥ 99.9% pooled, and no world with more than one town or city without a square** (L-B9; was 100% hard); villages **≥ 99.5%** pooled; dwarven fortresses reported (to P6-08c, 10.2) |
| PB4 | standing towns with ≥ 3 civic plots, cities with ≥ min(5, list length), villages with ≥ 1 | as PB3 (L-B9; was 100% hard) |
| PB5 | uses 11 to 13 fronting a main street or the square **directly** | ≥ 85% pooled; the rest by an access lane |
| PB6 | plans with fill < 500 / < 250 (2) | ≤ 10% / ≤ 0.5% pooled |
| PB7 | lots per standing plan by kit and kind | reported (median, minimum) |
| PB8 | **poorest plan** | towns of the human, orc, elf and goblin kits with ≥ 12 lots: **≥ 80% pooled** (L-B10; was ≥ 98% of every town, city and village of a lot kit at 12, 30 and 4 lots); city and village floors and the minimum reported |
| PB9 | **poorest world** | P6-08 PN9's floors, plus: its largest standing plan has a square, ≥ 3 civic uses and ≥ 20 lots; ≥ 4 distinct civic uses in the world; reported: the minimum of each |
| PB10 | field gates with open water within `gate_shore_m` beyond the ring | 0, hard (invariant 9) |
| PB11 | recentred plans | reported; plans whose fill fell by recentring 0 (invariant 15) |
| PB12 | unplaced burial grounds (5.6) | ≤ 5% of those due, pooled (L-B1) |
| PB13 | plots and lot rows with a wet metre point (invariant 18) | 0, hard (L-B6) |
| PC1 | main streets of grid kits along grid directions (every segment's bearing in {k0, k0+4, k0+8, k0+12}, or the last segment within dist16 1) | ≥ 90% pooled |
| PC2 | standing goblin towns and cities with ≥ 1 arc | ≥ 90% pooled |
| PC3 | standing faerie plans with ≥ 6 trunks | ≥ 95% pooled |
| PC4 | faerie towns smaller | median across of standing faerie towns ≤ 70% of human towns' (pooled) |
| PC5 | veil | hard by invariant 16; veiled plans per world reported |
| PC6 | dwarven holds: gate-only share reported; every below plot with a tunnel chain (hard, invariant 14); every standing dwarven fortress with a square (10.2) | |
| PC7 | human and orc cities: distinct landmark and civic uses per standing city | median ≥ 6 (0.54.0: none above 3 in the critic's ten worlds) |
| PC8 | elf plans with relief ≥ 2 `terrace_mm` that have a terrace | ≥ 80% pooled |
| PC9 | standing former capitals (10.7) with an old seat placed | ≥ 95% pooled |
| PC10 | walled orc plans with ≥ 4 towers | ≥ 95% pooled |
| PC11 | **races distinct** (proxy): per plan the 8 flags (wall part, ring street, grid street, below plot or tunnel, lot width ≤ 8 m (front length div count), trunk ring, terrace, blind lane); for every pair of kits both founding standing plans of kind 2 to 4 in a world, their modal flag vectors differ in ≥ 2 flags | 100% of pairs in A and B |

Calibration ([B], done): one round of three sweeps on the kit lot sizes, seeds 0 to 37 (integration notes 7). The tuning fields kept their r1 values. [C]: `arc`, `trunk_gap_m`, `trunk_keep`, `terrace_mm` for PC2, PC3, PC8. Any other miss goes to the lead.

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

`worldgen/tests/data/plans/`: `p608b-small` (the shipped content, the world cases' plans-small), **`p608b-054`** (shipped data with every field of 12 and 13 absent: `site_plan` and `plan_part` equal 0.54.0's byte for byte; `plan_kit` differs only in the new columns' defaults; held to P6-08's invariants 1 to 9 only), `p608b-frontage-off` (`frontage` 0 with lots and civic on), `p608b-floor` (narrow towns so that 6.1 steps (iii) and (iv) fire), `p608b-sliver` (a tuning and seed where recentring fires, with a tie). Hand grids B1 to B6 in `grids-p608b.txt` (not `grids.txt`), among them `b_temple_front_lots` and `b_lot_run_max`, which pin `lot_w` 8 and `lot_d` 14. Not built: an access lane to the square, a tunnel blocked by a hall, a 5.5 cut over a bridge (30 (a)). The ferry data root's plans and kits are copied from `game/data`. [C] `plans-gate-only` (dwarf relief), `plans-veil` (a faerie town held by elves, a faerie ruin), grids for an L-street over a river, an arc blocked by a plot, a terrace ring.

### 25.5 Hash cases

No case was added: the 23 cases are identical across the five Linux presets and match the golden world files. [C]: no case is added if validation finds across the cases a gate-only hold, a trunk ring, a tower, a terrace, a veiled plan and an old seat; a missing witness adds one case.

# Part 7. Proposals, open points, questions

## 26. Proposals entry ("P6-08b Richer race kits", as built)

Settlement plans now serve the people in them. Every landmark and civic plot fronts a street or the square; the seat, temples and guild houses front a main street or the square, directly or by a short access lane from one; halls below ground (dwarves, goblins) are joined to the gate court by tunnels (Paul, 2026-12-18: "roads can't go through buildings and important buildings shouldn't be back away from the roads"). No street, lane or lot crosses a plot, the burial ground included; the burial ground stands on its tomb's cell or up to 16 m beside it. Nothing stands on wet ground at any metre. Every village, town and city has a square and civic plots from its founder's kit (market, hall, inn, well, smithy, granary, wayshrine; one, three or five by size, two for a fortress), whatever history left it, with a few sliver and goblin plans and the dwarven fortresses short (P6-08c); a ruin keeps them. House lots line the streets, stored as rows of equal lots along one straight stretch of street: elves 8 × 12 m, goblins 4 × 6, orcs 6 × 10, humans 6 × 12. A town whose anchor sits on a shore is recentred up to 80 m when its footprint would cover under half its disc; the anchor stays in the town. Field gates keep 32 m from water. The 2D drawing shows halls below and tunnels as outlines, ruins by decay, and the river in a town at its true width. Schema 31: `plan_kit` gains `lot_w`, `lot_d`, `civic`, `tunnel`; new part kinds tunnel (11) and lot row (12); plot uses 17 to 23; street use 6 access. No history byte changes; only `meta` and the three plan tables move; no new stream. Next, P6-08c: elven terraces on the contours, dwarven holds in steep ground that show only their gate with squares and civic halls below, goblin warren arcs and tunnel loops, faerie trunk rings, orc and human wall towers and orc main streets that follow the grid, an old seat at a former capital and plots for shrines, sanctums and harbour houses, and the faerie veil as two distances per plan (`site_plan.veil`, `veil_welcome`), zero for a ruin or a town held by another people; schema 32, one new stream 171 `derive.plans.trunk`.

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
11. **Court size by population** for dwarves (critic F3) is not done here. Revisit at P6-08c (critic's F3 again at 0.55.0) or P6-10.
12. **Goblin spoke count by population** is not done; arcs give the ring. Revisit after the P6-08c images.

## 28. Questions for Paul

**Answered by Paul, 2026-12-18:** "The recommendations are all good." All four stand as recommended (question 4, human wall towers, is a [C] value: `tower_every` 4 in the human kit, 12).

1. **Civic buildings per people** (12): as listed there. A village takes the first, a town three, a city five.
2. **Faerie town size**: faerie plans stay at 600 per mille of a human plan's radius, and the target is a faerie town's median across at most 70% of a human town's (PC4).
3. **Goblin squares**: goblins have no square by kit, but the floor gives every goblin town and city one (a muster ring in a warren).
4. **Wall towers**: orcs get a tower every other ray and at each gate; human stone walls get one every fourth ray and at each gate.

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

## 30. Open after this stage

### (a) For P6-08c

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
- Court size by population (27, point 11) if P6-08c does not take it.
- The quay lead that tangles into the ring at the water (P6-08 31).

### (c) For the 3D track

Section 21 as built: buildings from lot rows (`lot_quads`, facing the front edge, per-lot seed from `layout_seed`, part seq and lot index), one building per civic plot and landmark, halls below and tunnels as interiors, ground levelled under streets, access lanes, plots, lots and the square, every plot and lot dry at every metre by `plan_wet`, and the plan's river band at its true half width.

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
