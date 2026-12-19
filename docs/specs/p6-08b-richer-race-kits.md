# P6-08b Richer race kits

Status: **r1**, for the lead's approval. Baseline: generator **0.54.0** (P6-08 r4, as built), schema 30, world report v13, history report v23, 170 streams, 23 `world-hashes.sh` cases. This text extends `docs/specs/p6-08-settlement-plans.md` (called **P6-08** below; "P6-08 9.4" means its section 9.4). Every rule of P6-08 holds unless a section here replaces it. It changes no history byte and no table or layer but `meta`, `plan_kit`, `site_plan` and `plan_part`.

Read: P6-08 (all; its 31 (a) is the list of work), `docs/reviews/p6-08-settlement-plans-world-critic.md` (F1 to F6), `docs/reviews/p6-08-settlement-plans-audit.md` (A1, A2, A4), proposals "The faerie veil" and "Schema 30: settlement plans (P6-08)", design section 7 ("Style of built places", "Cities and villages").

## 0. Scope and split (recommended)

The work is two kinds of change. The **frame rules** (street access, a floor for plain towns, house lots, footprint quality, drawing, the audit advisories) touch every plan of every kit and need one calibration round together. The **kit character** (terraces, gate-only holds, warren arcs and loops, trunk rings, wall towers, grid-true orc streets, old seats and more landmark kinds, the faerie veil) adds parts per kit and reads the lots and frontage of the first. Each half needs its own review images and world critic.

**Recommendation: two stages, merged in order.**

| Stage | Sections | Generator | Schema | World report | Streams |
|---|---|---|---|---|---|
| **P6-08b** frame rules | 1 to 9 marked **[B]**, with tunnels to halls below (needed by rule 1) | 0.55.0 | 31 | v14 | 170 |
| **P6-08c** kit character and veil | sections marked **[C]** | 0.56.0 | 32 | v15 | 171 |

If the lead takes one stage, it is generator 0.55.0, schema 31 holding both DDL changes (15.1 and 15.2), world report v14 with both line sets, 171 streams; nothing else in the text changes. Sections without a mark apply to both.

Not here: buildings, interiors, clutter (runtime, from the plan and `layout_seed`); site plans (P6-09); creatures (P6-08a); the quay lead that tangles into the ring at the water (P6-10, 31).

# Part 1. Rules

## 1. Purpose

Plans become places a crowd can use. Every landmark and civic plot fronts a street or the square (rule 1). Every town and city has a square and civic plots whatever history left it (rule 2). House lots line the streets (rule 3). Halls below ground join the gate by tunnels. Footprints no longer collapse to slivers where the anchor sits on a shore (rule 6). The 2D drawing shows below-ground parts, tunnels and ruins by decay (rule 7). Then each people gets its own character: elven terraces, dwarven gate-only holds, goblin warren arcs and loops, faerie trunk rings, orc wall towers and grid-true main streets, old seats and more landmark kinds, and the faerie veil as data for the runtime.

## 2. Terms (additions to P6-08 2)

- **Plot** means a stored part of kind 7. Its four corners c_0..c_3 are in plot order (P6-08 11.1). **Closed plot test** and **raster** as P6-08 10. The **square** is the plot of use 10; it is open ground where streets meet.
- **Below plot**: a plot whose four corners are not all built (P6-08 11.2, `PlanIndex::below`). Only a founder kit with `above` < 1000 and `tunnel` > 0 (12) may place one in this stage; with `tunnel` 0 every plot needs built corners. A **surface plot** is any other plot.
- **Street pieces**: the stored parts of kind 5 at the moment named. **Street samples** as P6-08 8.
- **Edge midpoint** m_j of a quadrilateral (corners c_0..c_3) = (rnd(c_j.x + c_{j+1}.x, 2), rnd(c_j.y + c_{j+1}.y, 2)), j = 0..3, indices mod 4.
- **Within D** (D = a half-integer given as 2D = n, an integer): a point P is within D of a segment (A, B) when, with L2 = |B − A|² and t = (P − A)·(B − A): t ≤ 0 and 4|P − A|² ≤ n², or t ≥ L2 and 4|P − B|² ≤ n², or 0 < t < L2 and 4 cross(B − A, P − A)² ≤ n² L2. Within D of a polygon: of one of its sides. (P6-08's "near" is within 1.5, n = 3.)
- **Strictly inside** a plot or lot row: inside by the closed test of P6-08 10 (3) and not within 1.5 of its boundary.
- **Street-clear** (a quadrilateral Q): no sample of a laid street piece (kind 5, any use) lies strictly inside Q.
- **fill(C)** of a footprint about C: area2 = Σ_{k=0..15} cross(V_k − C, V_{k+1} − C) (never negative: the footprint is star-shaped and k runs clockwise); fill = area2 × 1,000,000 div (6284 × R_s²), or 1000 when R_s = 0. A full 16-gon at R_s has fill 974; the critic's "under half the nominal disc" is fill < 500 on this measure up to the polygon's 2.6% shortfall.

## 3. Fronting (rule 1) [B]

**Definition.** A quadrilateral Q (a plot or a lot row) **fronts** a street piece L of width w when some sample q of L is within (w + 2 × `front_m`)/2 of Q's boundary (2, n = w + 2 `front_m`) and Q is street-clear. Q **fronts the square** when Q is not the square and the two quadrilaterals are within `front_m` of each other: some corner of Q is within `front_m` (n = 2 `front_m`) of a side of the square, or some corner of the square is within `front_m` of a side of Q. (Two disjoint convex quadrilaterals reach their least distance at a vertex of one against a side of the other, so the test is exact.)

**Fronting by class.** With M = {11 seat, 12 temple, 13 guild house}:

| Plot | It fronts when |
|---|---|
| surface plot of a use in M | it fronts a main street (use 1) or the square, or it is the end of an **access lane** (5.3) whose far end is a main-street sample or lies within 1.5 of the square |
| surface plot of any other use but 10 and 16 | it fronts a street of use 1, 2, 3, 5 or 6, or the square |
| below plot (any use) | it is the end of a tunnel chain (5.4) that reaches C |
| lot row | it fronts the street named by its `ref` (by construction, 7) |

The square (10) and the burial ground (16) are exempt: the square is where streets meet, and the burial ground stands on its tomb's reserved cell without search (P6-08 11.2). The burial ground gets an access lane when one is valid (5.3); it is reported, not bound.

A **direct** fronting is one without an access lane or tunnel. Counter `plans.landmarks_by_access` counts placed plots of uses 11 to 15 and 24 to 27 that front only by an access lane; `plans.landmarks_unreached` counts placed plots of those uses and of 17 to 23 that do not front at all (0 by construction; a hard target).

## 4. Footprint quality (rule 6) [B]

### 4.1 Recentring (replaces nothing; runs after P6-08 7.1)

C0 = the centre of P6-08 7.1. Compute 7.2 and 7.3 at C0 and **f0** = fill(C0). When `sliver_permille` = 0, or f0 ≥ `sliver_permille`, or the plan is empty, C = C0 and nothing else changes. Otherwise:

1. Candidates, in order: C0 (index 0), then off(r, k) for r = `centre_step_m`, 2 × `centre_step_m`, ..., while r ≤ `centre_max_m`, and for each r, k = 0..15.
2. A candidate P (≠ C0) is **eligible** when it is dry, inside the map and allowed for s (P6-08 6), and, with 7.2 and 7.3 computed at P (entries, axis, rays, spikes and guard all from P), the point (0, 0) is inside the footprint about P or near its boundary (P6-08 2). The anchor cell's centre always stays in its own town.
3. C = the eligible candidate with the largest fill, ties to the smaller index (so C0 wins every tie). C ≠ C0 adds 1 to `plans.recentred`.

The jitter draws j_k are keyed by (s, k) (P6-08 7.3) and do not depend on C, so a candidate costs no draw. The separation filter of P6-08 6 tests other plans t with D_st < 2 × (Rcap_s + 48) + `gap_m`; it becomes 2 × (Rcap_s + max(48, `centre_max_m`)) + `gap_m`. The wider filter only adds plans that cannot bind any point within Rcap_s + 48 of O_s, so it changes no result for a plan that is not recentred.

**What moves.** Only plans with f0 < `sliver_permille`: their C, axis, rays, and every part built from them. The anchor, R_s, walled, kit, owner kit, year, decay, stone, clearing and `layout_seed` never move. P6-08 invariant 6 (across) still holds, since it bounds r_k, not C.

### 4.2 Field gates off the shore

P6-08 8.1 (L-P19) tests the point C + off(b_k + 16, k). The 16 becomes the tuning field `gate_shore_m` (shipped 32, the critic's suggestion), and when the field is given the test also requires every sample of the segment (W_k, C + off(b_k + `gate_shore_m`, k)) to be not open water. Absent, the 0.54.0 point test at 16 m alone applies. This applies to every kit: a field gate onto a shore is wrong for all peoples. It can remove or move field gates and their main streets in any plan with a shore near its ring.

## 5. Plots on streets (rule 1) [B]

### 5.1 Order within a plan (replaces P6-08 5.5)

7.1, **4.1**, 7.2, 7.3, 7.4, 8 (build ring; field gates 8.1 with **4.2**; walls; gates), 9.1 main streets (with **10.6** for grid kits [C]), 9.2 ring, 9.3 splitting at open water for main and ring streets, raster marking 10 (1) and (2) (**towers 10.5 marked here** [C]), 11.1 square, **6.1 square floor**, 11.2 landmarks as **5.2** (with access lanes 5.3 and tunnels 5.4 laid at each placement), **6.2 civic plots**, 9.2 grid with 9.3 splitting, 9.4 lanes, **10.3 arcs** [C], **7 lots**, **10.4 trunk rings** [C], **5.4 loops** [C], **10.1 terraces** [C], then **bridges** (9.3's bridge parts, now taken from the final street pieces), 12 districts, 13 row values, quays and landings.

Bridges are computed last because 5.2 stage 3 may cut a main street (5.5). Bridge samples are street samples, so the raster marking (10 (1)) is the same whenever bridges are taken. With no cut, every bridge part equals 0.54.0's.

### 5.2 Landmark search (replaces the stages of P6-08 11.2 when `frontage` = 1)

The landmark list and its order are P6-08 11.2's, extended by [C] 10.7. For each landmark (but the burial ground), with a its side, the **sizes** are a, (3a div 4) div 2 × 2, (a div 2) div 2 × 2, each kept only if ≥ 6. Stages, first success wins:

1. **Frontage slots** (5.2.1) at each size in turn: at one size, every fitting frontage slot is a candidate, and the one first by the use's keys (5.2.2) is placed. Surface plots only.
2. **Ray slots**: P6-08 11.2 stages 1 and 2 (slots ρ ∈ (`slot_1`, `slot_2`, `slot_3`), then the wide search when `landmark_search` = 1), sizes and keys as P6-08, with one more acceptance condition: a fitting slot is taken only if (a) as a surface plot it already fronts by 3, or (b) as a surface plot an access lane is found for it (5.3), or (c) as a below plot a tunnel is found (5.4). A slot failing (a) to (c) is skipped and the search goes on in key order. A slot with corners not all built is a below plot only for a kit with `above` < 1000 and `tunnel` > 0; otherwise its corners must be built.
3. **Seat only, at the square's slot**: P6-08 11.2 stage 3, then 5.5.

Still none: unplaced (`plans.landmarks_unplaced`, as P6-08).

A slot **fits** at side a when its corners are built (surface) or inside the footprint (below), every raster point in it is free (P6-08 10), and it is street-clear (2). The street-clear test is new; it closes the gap between a 2 m raster and a 2 m lane, so no stored street sample can lie strictly inside any plot. With `frontage` 0 the slot test, the stages and the keys are P6-08's, unchanged, and 5.5 does not apply.

#### 5.2.1 Frontage slots

Generated in this order; the **candidate index** is the position in it.

- **Square front** (only when a square is placed): for side j = 0..3, outward direction s_j = k0 + 4j, and offsets τ = 0, +`front_step_m`, −`front_step_m`, +2 `front_step_m`, −2 `front_step_m`, ... while |τ| ≤ max(0, (sq_p − a) div 2), sq_p the placed square's side: centre S = C_q + off(sq_p div 2 + 1 + a div 2, s_j) + off(τ, s_j + 4), axis k0. C_q is the square's centre (C, or the centre found by 6.1).
- **Street front**: for each street piece L in seq order whose use is allowed (5.2.2), with samples q_0..q_m (m ≥ 4) and width w: for t = 0, `front_step_m`, 2 `front_step_m`, ... ≤ m: d = bearing(q_{min(t + 2, m)} − q_{max(t − 2, 0)}) (zero vector: skip t); for σ = +4 then −4: S = q_t + off(e, d + σ) with **e** = (w + 1) div 2 + 1 + a div 2; axis d.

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

For a placed surface plot P that needs one (5.2 stage 2 (b), 6.1, 6.2, or the burial ground): **targets** are the samples of the allowed street pieces (5.2.2; for the burial ground and civic plots uses 1 and 2) and, when a square is placed, the samples of the square's four sides (P6-08 8, closed ring c_0..c_3, c_0) with piece seq 0. Pairs (j, q) of an edge midpoint m_j of P and a target sample q with |m_j − q|² ≤ `access_max_m`², sorted by (|m_j − q|², j, piece seq, sample index). The first pair whose segment (m_j, q) is **valid** gives the lane: every sample of it is built, not wet, on no reserved cell, and strictly inside no plot (the square and P excluded; the square excluded only for its boundary samples, which the lane ends on). No valid pair: no lane (and for 5.2 stage 2 the slot is skipped).

The lane is a street piece: kind 5, **use 6** (access), points (m_j, q), width max(2, `street`(F) − 2), race F_s, **ref = the seq of the plot it serves**. Its samples are marked on the raster at once (P6-08 10 (1)). An access lane is not a laid street for 9.4's meeting test (it is shorter than a lane's minimum) and has no bridge (it is dry).

### 5.4 Tunnels

For a placed below plot P: **targets** are C (index 0) and the samples of the tunnel parts already laid in this plan (in part order, then sample order). Pairs (j, q) of an edge midpoint m_j and a target, sorted by (|m_j − q|², j, target index). The first pair whose segment (m_j, q) is **valid**: every sample is inside the footprint or near its boundary, not open water, and strictly inside no other below plot. The footprint is star-shaped about C and m_j lies in it, so the segment to C fails only by water or another hall.

The tunnel is kind **11**, use 1 (hall tunnel), points (m_j, q), width `tunnel`(F) m, race F_s, ref = the seq of the plot it serves. Tunnels are not marked on the raster: they lie below the surface and may pass under streets, lots and surface plots. A below plot's **tunnel chain** follows tunnels from its own to the target's tunnel and so on; it ends at C by construction (each tunnel ends at C or on an earlier tunnel).

### 5.5 A seat on the square's slot cuts the main streets

When 5.2 stage 3 places the seat on the square's slot (frontage = 1): every stored main street (use 1) is cut at the seat: with samples q_0..q_m, let i be the first index with q_i inside the closed plot; if there is one, the street's points become its vertices whose sample index is < i − 1, then q_{i − 1} (equal consecutive points kept once; a piece of fewer than two distinct points is dropped). The raster marks of the removed samples stay (a cleared strip in front of the seat). Then the square is placed again by 6.1 steps (ii) to (iv) (not at C). If stage 3 fails, the square is restored at C with its old size and re-marked.

A cut main street ends next to the seat, so the seat fronts it (its last sample is within 1.5 of the plot). P6-08's exemption of a seat on the square's slot from invariant 5 is withdrawn.

## 6. A floor for plain towns (rule 2) [B]

### 6.1 The square floor (after P6-08 11.1)

Applies when `square_floor_<kind>` ≥ 6 and no square is placed after 11.1 (or after 5.5 removed it). Sizes: a0 = max(sq, `square_floor_<kind>`) with sq the nominal side of 11.1 (0 when the kit has none), then (3 a0 div 4) div 2 × 2 and (a0 div 2) div 2 × 2 while ≥ `square_floor_<kind>` div 2 and ≥ 6, then 6 if not already listed. Steps, first success at any size wins (sizes in order within each step):

- (i) at C, axis k0, the square test of P6-08 11.1 (skipped after 5.5);
- (ii) frontage slots of main streets (5.2.1, street front only, use as M), slot fit of 5.2, keys (|S − C|², index);
- (iii) the wide-search slots of P6-08 11.2 (ρ ∈ 100..900 by 50, 16 rays), slot fit, keys (|S − C|², k), with an access lane to a main street (5.3);
- (iv) last resort, side 6 only: every raster point p in (j, i) order as a centre with axis k0, slot fit, keys (|p − C|², raster order), with an access lane to a main street.

A floor square is a surface plot of use 10, race F_s, ref 0. None found: `plans.floor_missed` += 1. A floor square is placed for ruins too: the plan is the last standing year's (P6-08 2).

### 6.2 Civic plots (after the landmarks)

n_c = min(`civic_<kind>`, the number of non-zero entries of the founder kit's `civic_1`..`civic_6`). For i = 1..n_c in kit order, the use u = `civic_i`(F_s), side a = the tuning size of u (15). Search as 5.2 stages 1 and 2 (frontage slots on uses 1 and 2 and the square; then ray slots with an access lane or, for a kit with below plots, a tunnel). Keys of frontage slots:

| Use | Word | Keys |
|---|---|---|
| 17 | market | (0 square front, else 1), \|S − C\|², index |
| 18 | hall | (0 square front, else 1), −h(S), index |
| 19 | inn | min dist16(β, k_g) over entry gates (8 without), −\|S − C\|², index |
| 20 | well | (0 square front, else 1), \|S − C\|², index |
| 21 | smithy | min dist16(β, k_g) (8 without), −\|S − C\|², index |
| 22 | granary | −\|S − C\|², index |
| 23 | wayshrine | min dist16(β, k_g) (8 without), −\|S − C\|², index |

Ray slots use the keys of the use's row with ρ for |S − C|² and k for β (as P6-08 11.2), then k. Race F_s (the founder built the town), ref 0. Not placed: `plans.civic_unplaced` += 1.

**A ruin keeps** everything of its plan year: the square, civic plots, landmarks, lots, tunnels. The decay class and ending tell the runtime and the drawing (8.3) how much stands.

## 7. House lots (rule 3) [B]

**Grain.** A **lot row** is a run of up to `lot_run_max` equal lots along one straight chord of one street, on one side, stored as one part: kind **12**, a quadrilateral (front start, front end, back end, back start), `use` = the number of lots n (1..`lot_run_max`), width 0, `ref` = the seq of the street piece, race = the district race at the front midpoint (below). Lot i of n (i = 0..n − 1) is the quadrilateral whose front runs from rnd-interpolation at i/n to (i + 1)/n of the front edge, and whose back likewise of the back edge (`PlanIndex::lot_quads`). One row costs about 25 bytes (4 points of one to two bytes per coordinate, plus the row); a lot each would cost about four times as much.

**Rule.** Kit `lot_w` = 0: no lots. Else, after 9.4 (and [C] 10.3), for each street piece in seq order of use 1, 2, 3 or 5 (not quay leads, not access lanes), width w:

1. **Chords**: with vertices P_0..P_n, skip zero-length segments; a chord is a maximal run of consecutive segments of equal bearing, from its first vertex A to its last B. d = bearing(B − A), L = isqrt(|B − A|²), n_s = L div `lot_w`; skip when n_s = 0.
2. For σ = +4 (right of A→B) then −4, and l = 0..n_s − 1: F_l = A + (rnd((B − A)_x × l × `lot_w`, L), rnd((B − A)_y × l × `lot_w`, L)); e = (w + 1) div 2 + 1; lot l = (F_l + off(e, d + σ), F_{l+1} + off(e, d + σ), F_{l+1} + off(e + `lot_d`, d + σ), F_l + off(e + `lot_d`, d + σ)).
3. Lot l **fits** when its four corners are built, it is street-clear, and every raster point in it (closed test, orientation from its first three corners) is inside, dry, on no reserved cell, and unmarked or marked by the current run.
4. Each maximal run of consecutive fitting lots l..l' gives rows of at most `lot_run_max` lots, from l upward. A row's points are F_l + off(e, d + σ), F_{l'' + 1} + off(e, d + σ), F_{l'' + 1} + off(e + `lot_d`, d + σ), F_l + off(e + `lot_d`, d + σ) for its last lot l''. Its raster points are marked with a fresh owner id as each lot is accepted (so the next lot of the run may share its edge, and nothing later may overlap it).

**District race** at point P: F_s when the plan has n = 0 sectors (P6-08 12) or P is inside the core polygon K; else the race of sector j with a_j ≤ bearing(P − C) < a_j + w (cyclic). The front midpoint is (rnd(front start + front end, 2)).

Lots are placed for ruins too (they are foundations under decay). They never cross a wall (wall samples are marked), a plot, a gate's street, a lane or water.

## 8. Drawing (rule 7) [B]

`render --plan`, `render --composite map --plans` and the 2D viewer keep one table in `plan_index.hpp` (P6-08 17, 21). Additions and changes, in drawing order after P6-08 21's districts:

### 8.1 New parts

| Part | Drawing | Colour |
|---|---|---|
| lot row (12) | fill at 7/16 of its district race colour; 1 px outline (60, 50, 40); dividers between its lots as 1 px lines | race colour |
| access lane (5, use 6) | as a street at its width | (90, 70, 50) |
| tunnel (11) | dashed: samples with (index div 3) mod 2 = 0, discs of radius width/2 | (70, 55, 95) |
| below plot | no fill; outline 2 px in its use colour | use colour |
| district of use 6 (below) | no fill; outline dashed as tunnels | (70, 55, 95) |
| district of use 8 (warren) | hatched only inside the surface polygon; outline elsewhere | (120, 130, 60) |
| plots 17 to 23 | fill | market (200, 170, 90), hall (160, 90, 60), inn (170, 120, 80), well (70, 130, 190), smithy (80, 80, 90), granary (190, 160, 60), wayshrine (150, 150, 200) |
| [C] terrace (13) | 1 px line, dash 6 on 2 | (110, 130, 80) |
| [C] trunk ring (14) | each point a disc of diameter width | (60, 100, 40) |
| [C] tower (15) | fill | (40, 35, 30) |
| [C] plots 24 to 27 | fill | shrine (160, 140, 200), sanctum (90, 60, 120), harbour house (90, 120, 150), old seat (110, 70, 70) |

### 8.2 Legend

`plan_legend` and `plan_plot_legend` gain one row per new part and plot use, with the words of 16. Labels: `lot row`, `access lane`, `tunnel`, `hall below`, `below`, `market`, `hall`, `inn`, `well`, `smithy`, `granary`, `wayshrine`; [C] `terrace`, `trunk`, `tower`, `shrine`, `sanctum`, `harbour house`, `old seat`.

### 8.3 Ruins by decay (replaces "decay ≥ 2 draws walls and plots at 10/16")

i is the sample index along the part (P6-08 8).

| decay | district and lot fills | walls drawn where | streets | plots |
|---|---|---|---|---|
| 0 | as 21 | every sample | as 21 | filled |
| 1 fresh | × 12/16 | (i div 6) mod 6 ≠ 5 | as 21 | filled × 12/16 |
| 2 weathered | × 8/16 | (i div 6) mod 3 ≠ 2 | × 12/16 | filled × 8/16, outline |
| 3 old | none; districts and lots 1 px outline | (i div 6) mod 2 = 0 | dotted: (i div 3) mod 2 = 0 | outline only |
| 4 ancient | none; lots 1 px outline at 8/16 | (i div 6) mod 4 = 0 | none (bridges kept) | outline at 8/16 |

Strength s/16 blends the colour into the pixel below: c = (s × colour + (16 − s) × below) div 16. The viewer uses the same patterns in sample units, so they do not change with zoom.

## 9. Audit advisories [B]

- **A1.** `plans_tuning_from_meta` runs `plans_order_problem` and `plans_values_problem` (and the new order and value checks of 15) on the meta tuning; any failure makes PL6 return `meta differs`, before PL7 runs. No `std::clamp` sees `r_min` > `r_max`.
- **A2.** `split_runs` returns the points unchanged when the line is closed and has fewer than two samples.
- **A4.** E is read in one place: one library function (`plans_end_year`, beside `plans_tuning_from_meta`) reads the history's end year from the same meta key that P6-05 L-K3 names, and both `derive_plans` and `PlanIndex::load` call it. PL2 compares it with the history tables' end year; a difference is `end year differs` (first, before PL1).

None of the three changes a world byte.

# Part 2. Kit character [C]

## 10. Per-kit parts

### 10.1 Elven terraces

Kit `terrace_mm` = T > 0. Levels L_j = h(C) + j × T for integers j. On each ray k with b_k > 0, walk r = 2, 4, ..., b_k with P_r = C + off(r, k), P_0 = C; ray k **crosses** level j at the smallest r where (h(P_{r−2}) − L_j) and (h(P_r) − L_j) differ in sign or h(P_r) = L_j; the crossing point is P_r. For each j, the rays that cross it form cyclic runs of consecutive rays; a run of at least 3 rays is a terrace part (kind 13) with its crossing points in ray order (all 16: a closed line, first point repeated). Parts in order of (|j|, j < 0 first, the run's first ray, where a full ring starts at ray 0); at most `terrace_max` parts. Use 1, width 0, ref = j, race F_s. Terraces cross streets, plots and lots freely: they are where the ground is cut and levelled.

### 10.2 Dwarven gate-only holds

Founder kit `gate_only_mm` > 0 and `above` < 1000: **relief** = max − min of h over C and the build-ring points W_k with b_k > 0. When relief ≥ `gate_only_mm`, the plan is **gate-only**: after the build ring of P6-08 8 is computed, b_k = min(b_k, `gate_only_m`) for every k, no wall part is stored (`walled` keeps its pre-pass value: the gate is cut in rock), and the surface polygon is the build ring (points W_k). The square and every plot are then below plots joined by tunnels (6.1 steps (ii) to (iv) accept below slots with a tunnel in place of an access lane). Counter `plans.gate_only`.

### 10.3 Goblin warren arcs (fixes the spoked wheel)

Kit `arc` = α > 0. After 9.4, a **spoke** is a ray that carries a gate or the start of a kept lane. For each pair of cyclically consecutive spokes k_a, k_b (k_b after k_a clockwise) with 1 ≤ (k_b − k_a) mod 16 ≤ 4: the arc is P_k = C + off((b_k × α div 1000) div 2 × 2, k) for k = k_a..k_b. It is stored when every sample is built, dry and plot-clear (P6-08 9.4) and it has two distinct points: kind 5, use 2, width max(2, `street` − 2), ref 0, race F_s, after the lanes; its samples are marked. Arcs are laid street pieces for lots (7). The kit stays a warren (`ring` 0) for 9.4.

### 10.4 Faerie trunk rings

Kit `trunk_gap_m` = g > 0. Rings j = 1, 2, ... while j × g ≤ max b_k. Positions: for i = 0..15, C + off(j g, i); for j ≥ 3 also, between i and i + 1, the point (rnd(A_x + B_x, 2), rnd(A_y + B_y, 2)) of the two neighbours, giving 32 positions in angular order. A position is kept when it is built, dry, on no reserved cell, unmarked, and draw(K_trunk, s, j, i', 0) mod 1000 < `trunk_keep` (i' the position's index 0..15 or 0..31), with K_trunk = stream_key(seed, "derive.plans.trunk") (stream **171**). Each ring with a kept position is one part: kind 14, points the kept positions in order (a point list), use j, width `trunk_m`, ref 0, race F_s. Kept positions are marked with radius `trunk_m`/2, so later parts avoid them. Faeries have `lot_w` 0: they live in the trunks.

### 10.5 Wall towers

Owner kit (W_s: the owner built the walls) `tower_every` = n > 0, and the plan has wall parts:
- **Gate towers**: for each gate on ray k whose point G_k is within 1.5 of a stored wall sample: two towers centred at G_k ± off(half + `tower_m` div 2, k + 4), half as P6-08 8.2. Use 2, ref = the gate's seq.
- **Wall towers**: for k with (k − k0) mod n = 0, no gate on ray k, b_k > 0, and W_k a sample of a stored wall run: a tower centred at W_k. Use 1, ref = the wall part's seq.

A tower is a square of side `tower_m`, axis k, corners in plot order; kind 15, width 0, race W_s. Towers are laid after the walls and marked on the raster (5.1), so plots and lots avoid them; a tower whose raster points would be wet is not stored. Order: gates by ray, two towers each (+ then −), then wall towers by ray.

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

Every new field is **optional**; absent gives the 0.54.0 rule (the value in the "absent" column). The data check `plan_kit_values` adds: `lot_w` 0 or 4..24; each `civic_i` 0 or 17..23, the non-zero ones distinct; [C] `terrace_mm` 0 or 1000..20000, `gate_only_mm` 0 or 2000..100000, `arc` 0 or 200..900, `trunk_gap_m` 0 or 4..32. The content hash includes the defaults of absent fields (as P6-04a).

| Field | Range | Absent | dwarf | elf | faerie | goblin | human | orc |
|---|---|---|---|---|---|---|---|---|
| [B] `lot_w` (m) | 0, 4–24 | 0 | 8 | 12 | 0 | 6 | 8 | 10 |
| [B] `lot_d` (m) | 4–32 | 12 | 10 | 14 | 8 | 8 | 14 | 12 |
| [B] `civic_1`..`civic_6` (use) | 0, 17–23 | 0 | 18 21 17 22 20 19 | 18 20 17 23 19 0 | 20 18 23 17 0 0 | 17 21 22 20 18 0 | 17 18 19 21 20 22 | 18 21 17 20 22 19 |
| [B] `tunnel` (m) | 0, 2–8 | 0 | 4 | 0 | 0 | 2 | 0 | 0 |
| [C] `terrace_mm` | 0, 1000–20000 | 0 | 0 | 2500 | 0 | 0 | 0 | 0 |
| [C] `gate_only_mm` | 0, 2000–100000 | 0 | 12000 | 0 | 0 | 0 | 0 | 0 |
| [C] `gate_only_m` | 4–32 | 8 | 8 | 8 | 8 | 8 | 8 | 8 |
| [C] `arc` (per mille) | 0, 200–900 | 0 | 0 | 0 | 0 | 600 | 0 | 0 |
| [C] `tunnel_loops` | 0–1 | 0 | 0 | 0 | 0 | 1 | 0 | 0 |
| [C] `trunk_gap_m` | 0, 4–32 | 0 | 0 | 0 | 10 | 0 | 0 | 0 |
| [C] `trunk_m` | 1–8 | 2 | 2 | 2 | 3 | 2 | 2 | 2 |
| [C] `tower_every` (rays) | 0–8 | 0 | 0 | 0 | 0 | 0 | 0 | 2 |
| [C] `tower_m` | 4–12 | 6 | 6 | 6 | 6 | 6 | 6 | 6 |
| [C] `grid_main` | 0–1 | 0 | 0 | 0 | 0 | 0 | 0 | 1 |
| [C] `veil_m` | 0–200 | 0 | 0 | 0 | 20 | 0 | 0 | 0 |
| [C] `veil_welcome_m` | 0–1000 | 0 | 0 | 0 | 150 | 0 | 0 | 0 |

Kit field count: 33 + 9 [B] = **42**; + 12 [C] = **54**. Civic lists read: humans market, hall, inn, smithy, well, granary; orcs a war hall first, smithy, market; elves hall, well (spring), market, wayshrine, inn; dwarves hall, smithy, market, granary (halls mostly below); goblins market, smithy, granary; faeries well, hall, wayshrine, market (question 1). A village takes the first entry, a town the first three, a city the first five. Faerie towns stay at `size` 600 (question 2). Goblins have `square` 0; the floor (6.1) still gives every goblin town and city a square at `square_floor_<kind>` (question 3).

## 13. Tuning `derive.plans`, additions

All optional; absent gives the 0.54.0 rule.

| Field | Range | Absent | Shipped |
|---|---|---|---|
| [B] `frontage` (5.2, 5.5) | 0–1 | 0 | 1 |
| [B] `front_m` (3) | 1–8 | 3 | 3 |
| [B] `front_step_m` (5.2.1) | 2–16 | 4 | 4 |
| [B] `access_max_m` (5.3; 0 no lanes) | 0–64 | 0 | 32 |
| [B] `square_floor_<kind>` (6.1; 0 none) | 0–60 | 0 | 0, 10, 16, 24, 12 |
| [B] `civic_<kind>` (6.2) | 0–6 | 0 | 0, 1, 3, 5, 2 |
| [B] `market_m`, `hall_m`, `inn_m`, `well_m`, `smithy_m`, `granary_m`, `wayshrine_m` | 6–48 | 6 | 14, 14, 10, 6, 10, 10, 6 |
| [B] `sliver_permille` (4.1; 0 off) | 0–1000 | 0 | 500 |
| [B] `centre_step_m` | 4–32 | 16 | 16 |
| [B] `centre_max_m` | 48–128 | 48 | 80 |
| [B] `gate_shore_m` (4.2) | 16–64 | 16 | 32 |
| [B] `lot_run_max` (7) | 1–32 | 8 | 8 |
| [C] `terrace_max` | 0–16 | 0 | 8 |
| [C] `trunk_keep` (per mille) | 0–1000 | 0 | 700 |
| [C] `shrine_m`, `sanctum_m`, `harbour_m` | 6–48 | 6 | 8, 12, 12 |

Field count: 74 + 26 [B] = **100**; + 5 [C] = **105**. New order check (`plans_order`): `plans: centre_step_m is above centre_max_m`. No new value check beyond the ranges.

**Meta keys**: `plans.<field>` for every field, and the counters: P6-08's four, plus [B] `plans.recentred`, `plans.landmarks_by_access`, `plans.landmarks_unreached`, `plans.civic_unplaced`, `plans.floor_missed`, and [C] `plans.gate_only`. P6-08b: 100 + 9 = **109** keys; P6-08c: 105 + 10 = **115**.

# Part 4. Schema, reader, checks

## 14. Codes (additions to P6-08 16)

| `kind` | Part | Points | `use` | `width` | `ref` |
|---|---|---|---|---|---|
| 5 | street | polyline | **6 access** (new) | as streets | the served plot's seq |
| 7 | plot | polygon, 4 | **17 market, 18 hall, 19 inn, 20 well, 21 smithy, 22 granary, 23 wayshrine** [B]; **24 shrine, 25 sanctum, 26 harbour house, 27 old seat** [C] | 0 | 0 (17–23); site id (24–26); civilization id (27) |
| 11 | tunnel [B] | 2 | 1 hall tunnel, 2 loop [C] | `tunnel` of the kit | the served plot's seq (use 1), the first plot's seq (use 2) |
| 12 | lot row [B] | polygon, 4 | the number of lots, 1..`lot_run_max` | 0 | the street's seq |
| 13 | terrace [C] | polyline, ≥ 3 (closed when first = last) | 1 | 0 | level index j (any integer) |
| 14 | trunk ring [C] | point list, ≥ 1 | ring index j ≥ 1 | `trunk_m` | 0 |
| 15 | tower [C] | polygon, 4 | 1 wall tower, 2 gate tower | 0 | wall seq (1), gate seq (2) |

**Parts order** (replaces P6-08 13's): kinds 1 to 10 as P6-08 (streets: main by gate ray with their quay leads, ring pieces, [C] arcs, grid, lanes, then access lanes in placement order; plots in placement order, the square re-placed by 5.5 after the seat), then 11 tunnels (placement order, loops after hall tunnels), 12 lot rows (7's order), 13 terraces, 14 trunk rings, 15 towers. New kinds come after 10 so that a plan with none of them keeps 0.54.0's seq.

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

`worldgen/derive/plans.hpp`: `plan_fill(c, v, r_s)`, `plan_within(p, a, b, n)` (2), `plan_fronts_line(quad, samples, width, front_m)`, `plan_fronts_square(quad, square, front_m)`, `plans_end_year(meta)` (9).

`worldgen/inspect/plan_index.hpp`:
```cpp
// 7: the lots of a lot row, in order, each as four corners.
std::vector<std::array<PlanPoint, 4>> lot_quads(const PlanPart& lot_row);
class PlanIndex { // additions
    std::int64_t lots(std::int64_t plan) const;                       // sum of uses of kind 12
    const PlanPart* tunnel_of(std::int64_t plan, int plot_seq) const;   // its use-1 tunnel; nullptr none
    bool fronts(std::int64_t plan, int plot_seq) const;                // 3, on the stored parts
    std::int64_t veil(std::int64_t plan) const;                        // [C] site_plan.veil
    std::int64_t veil_welcome(std::int64_t plan) const;                // [C]
};
struct PlanDecayStyle { int fill16, plot16; int wall_mod, wall_keep_lt; bool street_dotted, streets; bool plots_filled; };
PlanDecayStyle plan_decay_style(int decay);   // the table of 8.3
```
`PlanRow` gains `veil` and `veil_welcome` [C]. `plan_use_word` gains `access` (5, 6), `market` .. `wayshrine`, [C] `shrine`, `sanctum`, `harbour house`, `old seat`; `plan_part_word` gains `tunnel`, `lot row`, [C] `terrace`, `trunk ring`, `tower`. `plan_text` appends, before the quarters: `, <n> lots` when n > 0, `, civic: <words in seq order, ','-joined>` when any; [C] `, veiled <veil> m` when `veil` > 0. Every consumer still loads through `PlanIndex`.

## 17. Reader checks (changes to P6-08 18)

| # | Change |
|---|---|
| PL0 | (A4) the end year read by `plans_end_year` equals the history tables' end year: `end year differs` |
| PL2 | [C] `veil` ≥ 0 and `veil_welcome` ≥ `veil`; both 0 when decay > 0; `veil_welcome` 0 when `veil` is 0 |
| PL3 | kinds 1 to 15 [C] (1 to 12 [B]); uses as 14 (kind 12: 1..`plans.lot_run_max` from meta); widths as 14; point counts as 14 |
| PL5 | refs as 14: access lane and tunnel → a kind-7 part of the same plan; lot row → a kind-5 part of use 1, 2, 3 or 5 (or [C] an arc, use 2); tower → kind 3 (use 1) or kind 4 (use 2); plots 24 to 26 → sites of kind 5, 7, 10; 27 → a civilization |
| PL6 | kit rows: the new columns in range (12) and `civic` 12 bytes; meta: range, then `plans_order` and `plans_values` (A1), failure `meta differs`; the new counters match |
| PL7 | every plan equals 4 to 11 and P6-08 5 to 13 recomputed under the meta tuning and the kit rows |

## 18. Determinism notes (for the auditor)

- Integers only. New products: fill's area2 ≤ 16 × (1.08 × 140)² ≈ 3.7 × 10⁵, × 10⁶ ≈ 3.7 × 10¹¹. Within-tests with vectors of at most 850 m (|v|² ≤ 7.2 × 10⁵): 4 cross² ≤ 4 × (7.2 × 10⁵)² ≈ 2.1 × 10¹²; n² L2 ≤ 28² × 7.2 × 10⁵ ≈ 5.7 × 10⁸. Lot interpolation (B − A) × l × `lot_w` ≤ 600 × 600. All inside int64.
- `div` and `rnd` on negative numerators through `plan_div` and `plan_rnd` (fill is non-negative; interpolation, offsets and midpoints are not).
- Every choice ends in an index or id: recentring (candidate index), frontage slots (candidate index), access lanes and tunnels (pair order ending in sample index), lots (street seq, chord, side, l), arcs (ray), trunks (ring, position), towers (gate ray, then ray), L-streets (list order of grid directions), terraces (|j|, sign, ray).
- One new stream, [C] 171 `derive.plans.trunk`, keyed (settlement id, ring, position, 0). P6-08b adds none.
- Caches: the street-clear test and the access-lane and frontage target scans may bucket samples as P6-08's lane buckets (16 m about C); the auditor checks that the bucket radius covers the largest test radius, (12 + 2 × 8)/2 = 14 m < 16 m.
- Plans stay independent given the pre-pass; recentring reads only the pre-pass and its own rays. Thread count changes nothing.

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
lots_p50_town = <lower median of lots over standing plans of kind 3>
```
[C] v15 appends: `terraces`, `trunks` (sum of points of kind 14), `towers`, `gate_only` (meta), `veiled` (plans with veil > 0), `landmarks_more = <shrine>/<sanctum>/<harbour house>/<old seat>`.

## 20. The 2D viewer

Draws 8 from the shared table. Hover: on a lot row `; lots: <n> (<race key>)`; on a civic plot `; <use word>`; on a below plot `; <use word> (below)`; [C] on a veiled plan `, veiled <veil> m`. The key list adds the rows of 8.2 while the Plans box is on. Headless checks, on the existing check worlds (seed 90, 272, 161, 39 at 512): **U4** (`--expect-lots`) the lot count of a standing town equals `PlanIndex::lots`; **U5** a standing town's hover names a civic plot; **U6** a below plot draws no fill pixel inside its outline; **U7** a ruin of decay 3 or 4 draws fewer wall pixels than the same plan drawn at decay 0 (a test seam); [C] **U8** (`--expect-veil`) a veiled faerie plan's hover names its veil. The scan script gains the witnesses `access_lane`, `tunnel`, `recentred`, [C] `veiled`, `gate_only`, `trunk_ring`.

## 21. For the 3D track (updates P6-08 23)

- **Buildings** come from lot rows (kind 12): each lot (`lot_quads`) holds one building of the row's race kit, facing its street (the row's front edge, points 0 to 1), on its district's use, with `stone` and the biome palette; the per-lot seed is a hash of (`layout_seed`, part seq, lot index). Civic plots and landmarks (kind 7) hold their one building by use. No building stands outside a plot or lot.
- **Halls below** (below plots) and **tunnels** (kind 11) are interiors and passages, not surface geometry; the surface shows only the gate court (the surface polygon) and, for a gate-only hold [C], the gate.
- **Ground**: level streets, access lanes, plots, lots and the square. [C] Terraces (kind 13) are cut lines between levels: the ground on the side of C is levelled to the line's level L_j = h(C) + j × T (ref = j; h(C) from `plan_height_mm`).
- [C] **Trunk rings** (kind 14) are the living trees faeries live in, of diameter `width`; clearing stays 0 for faeries. [C] **Towers** (kind 15) stand on the wall.
- [C] **Veil**: the runtime fades a plan in when the player is within `veil` m of the footprint (`veil_welcome` for a welcome player); `veil` 0 means always visible. The trees of the plan's ground stay visible outside the veil.
- The V3D-06 pad under a place follows the footprint; recentred plans moved, so the terrain check's pad hashes (T143) move with this stage.

# Part 6. Invariants, targets, tests

## 22. Invariants (every seed; additions to P6-08 24)

P6-08 invariants 1 to 9 hold, with invariant 5's exemption for a seat on the square's slot withdrawn (5.5) and invariant 9 using `gate_shore_m` (4.2).

10. **No crossing**: no sample of a street piece (uses 1 to 6) or bridge lies strictly inside a plot other than the square, or inside a lot row. Tunnels and [C] terraces are exempt.
11. **Fronting**: every placed plot of uses 11 to 15 and 17 to 27 fronts by its class (3); `plans.landmarks_unreached` = 0.
12. **Lots**: lot rows do not overlap one another or any plot (no raster point strictly inside two of them); no raster point of a lot row is wet or on a reserved cell; every lot row fronts its `ref` street (3); its four corners are built.
13. **Floor**: every plan of a kind with `square_floor_<kind>` ≥ 6 has a square, or is counted in `plans.floor_missed`; every plan has min(`civic_<kind>`, list length) civic plots, or the shortfall is counted in `plans.civic_unplaced`.
14. **Tunnels**: every tunnel lies inside its footprint or near it; every below plot has a tunnel chain ending at C.
15. **Anchor**: a recentred plan's footprint holds (0, 0) or is near it there; its fill is larger than f0.
16. [C] **Veil**: veil > 0 exactly for standing plans whose owner kit has `veil_m` > 0.
17. [C] **Gate-only**: a gate-only plan has no wall part and every r on its build ring ≤ `gate_only_m`.

## 23. Targets (1024 defaults; A = seeds 0–99, B = 100–199, each measured; X = 2048 seeds 0–9, reported)

Restated from P6-08 25 (only those that change):

| # | Target | Bound |
|---|---|---|
| PN1 | invariants 1 to 15 (17 [C]) | hard, every world of A, B, X |
| PN2 | identity | `hash --detail` differs from 0.54.0 only in `file`, `schema`, `table meta`, `table plan_kit`, `table site_plan`, `table plan_part` (the same for 0.56.0 against 0.55.0) |
| PN4 | size | as P6-08; the reach share (60% of 2 R_s) at least 92% pooled (0.54.0: 92.5%, 92.9%; recentring may only raise it) |
| PN5 | seats | seat placed in ≥ 99% of capitals' plans pooled; unplaced landmarks ≤ 2% pooled (unchanged) |
| PN11 | file | three tables ≤ **384 KB** median at 1024 and ≤ **640 KB** in any world (was 256 and 400; estimate: about 70 lot rows of 25 bytes per town, about 60 towns a world, so about 105 KB more than the 0.54.0 median of 90 KB; X reported) |
| PN12 | time | `generate` seed 0 release: ≤ 0.54.0 + 1.5 s processor at 1024; `PlanIndex::load` ≤ 200 ms at 1024 |

New (B for P6-08b, C for P6-08c):

| # | Target | Bound |
|---|---|---|
| PB1 | landmark and civic plots that front (3) | **100%, hard** (`landmarks_unreached` 0 in every world) |
| PB2 | plots and lot rows crossed by a street (invariant 10) | **0, hard** |
| PB3 | standing towns and cities with a square | **100%, hard** (`floor_missed` 0 among them in every world of A and B); villages ≥ 98% pooled, reported per kit |
| PB4 | standing towns with ≥ 3 civic plots, cities with ≥ min(5, list length), villages with ≥ 1 | **100%, hard** |
| PB5 | uses 11 to 13 fronting a main street or the square **directly** | ≥ 85% pooled; the rest by an access lane (reported per kit) |
| PB6 | plans with fill < 500 / < 250 (2) | ≤ 10% / ≤ 0.5% pooled; 0.54.0's values on the same measure reported by validation (the critic counted 237 and 13 of 1,358 on seeds 0 to 11 with its own measure) |
| PB7 | lots per standing plan by kit and kind | reported (median, minimum) |
| PB8 | **poorest plan** | every standing town of a kit with `lot_w` > 0 has ≥ 12 lots, every city ≥ 30, every village ≥ 4: ≥ 98% pooled, the minimum reported |
| PB9 | **poorest world** | P6-08 PN9's floors, plus: its largest standing plan has a square, ≥ 3 civic uses and ≥ 20 lots; ≥ 4 distinct civic uses in the world; reported: the minimum of each |
| PB10 | field gates with open water within `gate_shore_m` beyond the ring | 0, hard (invariant 9) |
| PB11 | recentred plans | reported; plans whose fill fell by recentring 0 (invariant 15) |
| PC1 | main streets of grid kits along grid directions (every segment's bearing in {k0, k0+4, k0+8, k0+12}, or the last segment within dist16 1) | ≥ 90% pooled |
| PC2 | standing goblin towns and cities with ≥ 1 arc | ≥ 90% pooled |
| PC3 | standing faerie plans with ≥ 6 trunks | ≥ 95% pooled |
| PC4 | faerie towns smaller | median across of standing faerie towns ≤ 70% of human towns' (pooled) |
| PC5 | veil | hard by invariant 16; veiled plans per world reported |
| PC6 | dwarven holds: gate-only share reported; every below plot with a tunnel chain (hard, invariant 14) |
| PC7 | human and orc cities: distinct landmark and civic uses per standing city | median ≥ 6 (0.54.0: none above 3 in the critic's ten worlds) |
| PC8 | elf plans with relief ≥ 2 `terrace_mm` that have a terrace | ≥ 80% pooled |
| PC9 | standing former capitals (10.7) with an old seat placed | ≥ 95% pooled |
| PC10 | walled orc plans with ≥ 4 towers | ≥ 95% pooled |
| PC11 | **races distinct** (proxy): per plan the 8 flags (wall part, ring street, grid street, below plot or tunnel, lot width ≤ 8 m (front length div count), trunk ring, terrace, blind lane); for every pair of kits both founding standing plans of kind 2 to 4 in a world, their modal flag vectors differ in ≥ 2 flags | 100% of pairs in A and B; 08b reports it on 5 flags |

Calibration: one round (a Sonnet agent) on `front_m`, `access_max_m`, the civic sizes and `square_floor_*` for PB1 to PB5; `lot_w`, `lot_d`, `lot_run_max` for PN11 and PB8; `sliver_permille` and `centre_max_m` for PB6; [C] `arc`, `trunk_gap_m`, `trunk_keep`, `terrace_mm` for PC2, PC3, PC8. Any other miss goes to the lead.

## 24. Worked example (shipped human kit; heights and the plan invented, arithmetic exact)

A main street of width w = 6 runs straight west from A = (60, 0) to B = (20, 0). Samples (P6-08 8): n = max(40, 0) = 40, q_t = A + (rnd(−40 t, 40), 0) = (60 − t, 0), t = 0..39, then B.

**Frontage slot of a temple** (a = 16) at t = 20: q_20 = (40, 0). d = bearing(q_22 − q_18) = bearing((38, 0) − (42, 0)) = bearing(−4, 0) = **12**. Right side σ = +4: direction 16 mod 16 = 0 (north). e = (6 + 1) div 2 + 1 + 16 div 2 = 3 + 1 + 8 = **12**. off(12, 0) = (rnd(0, 1024), rnd(−12288, 1024)) = (0, (−24576 + 1024) div 2048) = (0, −23552 div 2048) = (0, **−12**) (−11.5 rounds to −12 by floor). S = (40, −12), axis 12. With h = 8: off(8, 12) = ((−16384 + 1024) div 2048, 0) = (−15360 div 2048, 0) = (−8, 0); off(−8, 12) = ((16384 + 1024) div 2048, 0) = (17408 div 2048, 0) = (8, 0); off(8, 0) = (0, −8); off(−8, 0) = (0, 8). Corners in plot order (+,+), (+,−), (−,−), (−,+):
c_0 = S + (−8, 0) + (0, −8) = **(32, −20)**, c_1 = S + (−8, 0) + (0, 8) = **(32, −4)**, c_2 = S + (8, 0) + (0, 8) = **(48, −4)**, c_3 = S + (8, 0) + (0, −8) = **(48, −20)**.

**Fronting test** (3, `front_m` 3, n = w + 2 × 3 = 12): sample q_20 = (40, 0) against side (c_1, c_2): B − A = (16, 0), L2 = 256; P − A = (8, 4); t = 8 × 16 + 4 × 0 = 128, and 0 < 128 < 256; cross(B − A, P − A) = 16 × 4 − 0 × 8 = 64; 4 × 64² = 16,384 ≤ 12² × 256 = 36,864: **fronts** (the plot edge is 4 m from the centre line; the street's edge is 1 m away). Street-clear: every street sample has y = 0 and the plot spans y −20 to −4. Raster: the street marks p with 4|p − q|² ≤ 36, so the plot's nearest raster row (y = −4) has 4 × 16 = 64 > 36 and is free.

**One lot run** on the left side (σ = −4: direction 8, south) of the same chord, `lot_w` 8, `lot_d` 14. L = isqrt(1600) = 40, n_s = 40 div 8 = 5; F_l = (60 + rnd(−40 × 8 l, 40), 0) = (60 − 8l, 0). e = 7 div 2 + 1 = **4**; off(4, 8) = (0, (8192 + 1024) div 2048) = (0, 9216 div 2048) = (0, **4**) (4.5 → 4); off(18, 8) = (0, (36864 + 1024) div 2048) = (0, 37888 div 2048) = (0, **18**) (18.5 → 18). Lot 0 = ((60, 4), (52, 4), (52, 18), (60, 18)). Say lots 0 and 1 fit and lot 2 (x 44 to 36) holds a raster point marked by a lane: rows [0, 1] and [3, 4]:
- row 1: points **(60, 4), (44, 4), (44, 18), (60, 18)**, use **2**, ref the street's seq; its front edge is 4 m from the centre line, so it fronts (4 × (cross)² for q = (52, 0) against ((60, 4), (44, 4)): B − A = (−16, 0), P − A = (−8, −4), t = 128, cross = (−16)(−4) − 0 = 64, 16,384 ≤ 36,864).
- row 2: points (36, 4), (20, 4), (20, 18), (36, 18), use 2.
Blob of row 1: n = 4 → `04`; (60, 4) → zigzag 120, 8 → `78 08`; Δ (−16, 0) → 31, 0 → `1F 00`; Δ (0, 14) → 0, 28 → `00 1C`; Δ (16, 0) → 32, 0 → `20 00`: **`04 78 08 1F 00 00 1C 20 00`** (9 bytes). `lot_quads` splits row 1 (n = 2) at i/n of each edge: front x = 60 + rnd(−16 × 1, 2) = 60 − 8 = 52, back likewise, so lot 0 = (60, 4), (52, 4), (52, 18), (60, 18) and lot 1 = (52, 4), (44, 4), (44, 18), (52, 18), the lots of step 2.

## 25. Tests

### 25.1 CTest entries (new only)

P6-08b (P6-08c adds the same set with `-p608c`):

| Entry | Content |
|---|---|
| `worldgen-tests-plans-p608b` | `derive_plans_p608b_test.cpp`: data (new kit fields and ranges, distinct civic entries, absent defaults, content hash with defaults), `plans_order` (`centre_step_m`), schema 31 refusal of 30, the 109 meta keys, PL0 (end year), PL3, PL5, PL6 (A1: `r_min` > `r_max` in meta gives `meta differs` with no abort on the debug presets), PL7 on corrupt copies (exact messages, first error), report v14, `render --plan` decay styles, legend rows |
| `worldgen-tests-plans-p608b-unit` | `derive_plans_p608b_unit_test.cpp`: within-test at each of its three cases; fronts_line and fronts_square at the bound and one past it; fill of a full 16-gon and of a half disc; recentring (no move at f0 ≥ 500, a move, a tie kept at C0, the anchor-inside rule rejecting the best candidate); gate_shore at 16 and 32; frontage slot generation (both sides, t at the ends, a zero vector skipped); keys per use; access lane (pair order, a lane blocked by a plot, by water, too long, the square as target); tunnel (to C, to an earlier tunnel, blocked by a hall); the 5.5 cut (cut, piece dropped, bridges recomputed, square re-placed, restored on failure); floor steps (i) to (iv); civic order and n_c with a short list; lots (chords merged by bearing, both sides, a blocked lot splitting a run, `lot_run_max` splitting, shared edges, district race); `split_runs` closed with one sample (A2); the 24 example |
| `worldgen-tests-plans-p608b-golden` | `derive_plans_p608b_golden_test.cpp`: the golden file |
| `worldgen-tests-plans-p608b-property-a` | shipped seeds 0 to 4 at 512: invariants 1 to 15 with an independent scan; seed 0 equal at 1 and 4 threads |
| `worldgen-tests-plans-p608b-property-b` | shipped seeds 5 to 9 at 512 and the fixtures of 25.4; seed 5 at 1 and 4 threads |
| `worldgen-tests-slow-plans-p608b` | label `slow`: shipped seeds 0 and 1 at 1024 (the golden's), seed 3 at 2048 (invariants); must stay under 30 minutes on `linux-gcc-release` (P6-08's took about 106 s) |
| `worldgen-cli-tests-plans-p608b` | `cli_plans_p608b_test.cpp`: report v14 lines, `render --plan` on a ruin and a dwarf hold, identity of every non-plan table against 0.54.0 |

Registered as `SHARD` lines (`plans-p608b`, `-unit`, `-golden`, `-property-a`, `-property-b`) and `SLOW slow-plans-p608b`. Adapter `worldgen/tests/derive/p6_08b_api.hpp`; checks `p6_08b_checks.hpp` (extends `p6_08_checks.hpp`).

### 25.2 Reference

Extend `worldgen/tests/reference/p6_08_plans_reference.py` with `use_055()` (and `use_056()` for P6-08c), as `fa_04_orders_reference.py` did with `use_041()`: one grammar, one reference, so the frame is not written twice. New commands or options: `vectors` gains fill, within, fronting, the 24 example; `check-world` checks invariants 10 to 15 (17); `census` measures PB1 to PB11 (PC1 to PC11) and PN11, PN12. The reference must run from a world file and this text alone.

### 25.3 Golden files

- `worldgen/tests/golden/p6-08b-plans.txt`: vectors, hand grids, reader lines, `[plans]` lines and the three plan table hashes of `plans-small` seeds 0 to 4 at 512 and shipped seeds 0 and 1 at 1024.
- `worldgen/tests/golden/p6-08b-identity.txt`, recorded from 0.54.0: every table and layer but `meta`, `plan_kit`, `site_plan` and `plan_part`, and both history reports, of shipped seeds 0 and 1 at 1024. It must not move.
- `p6-08-plans.txt`: its fixture lines (`plans-r2` and any fixture without the new fields) must still hold for `site_plan` and `plan_part` (25.4 `plans-054`); its shipped-world lines move and are re-recorded by the reference, not by the C++ code. Older goldens by L-M1 only (version, schema, report header, `table meta` and the plan tables).

### 25.4 Fixtures

`worldgen/tests/data/plans/`: **`plans-054`** (shipped data with every field of 12 and 13 absent: `site_plan` and `plan_part` equal 0.54.0's byte for byte; `plan_kit` differs only in the new columns' defaults; it is held to P6-08's invariants 1 to 9 only, since 10 to 15 are the new rules); `plans-frontage-off` (`frontage` 0 with lots and civic on); `plans-floor` (narrow towns so that 6.1 steps (iii) and (iv) fire); `plans-sliver` (a tuning and seed where recentring fires, with a tie); hand grids added to `grids.txt`: a frontage slot, an access lane to the square, a tunnel blocked by a hall, a 5.5 cut over a bridge, a lot run split by a lane, a field gate rejected at 32 m. [C] `plans-gate-only` (dwarf relief), `plans-veil` (a faerie town held by elves, a faerie ruin), grids for an L-street over a river, an arc blocked by a plot, a terrace ring.

### 25.5 Hash cases

No case is added if validation finds across the 23 cases a recentred plan, an access lane, a tunnel, a lot row, every civic use, a floor square from step (ii) or later, and a 5.5 cut; [C] also a gate-only hold, a trunk ring, a tower, a terrace, a veiled plan and an old seat. A missing witness adds one case.

# Part 7. Proposals, open points, questions

## 26. Proposals entry (for the lead to file, "P6-08b Richer race kits")

Settlement plans now serve the people in them. Every landmark and civic plot fronts a street or the square; the seat, temples and guild houses front a main street or the square, directly or by a short access lane from one; halls below ground (dwarves, goblins) are joined to the gate court by tunnels (Paul, 2026-12-18: "roads can't go through buildings and important buildings shouldn't be back away from the roads"). Every village, town and city has a square, and civic plots from its founder's kit (market, hall, inn, well, smithy, granary, wayshrine; one, three or five by size), whatever history left it; a ruin keeps them. House lots line the streets, stored as rows of equal lots along one straight stretch of street. A town whose anchor sits on a shore is recentred up to 80 m inland when its footprint would cover under half its disc; the anchor stays in the town. Field gates keep 32 m from water. The 2D drawing shows halls below and tunnels as outlines and ruins by decay. Then each people's character (P6-08c): elven terraces on the contours, dwarven holds in steep ground that show only their gate, goblin warren arcs and tunnel loops, faerie trunk rings, orc wall towers and main streets that follow the grid, an old seat at a former capital and plots for shrines, sanctums and harbour houses, and the faerie veil as two distances per plan (`site_plan.veil`, `veil_welcome`), zero for a ruin or a town held by another people. Schema 31 (P6-08b: `plan_kit` gains `lot_w`, `lot_d`, `civic`, `tunnel`; new part kinds tunnel and lot row; plot uses 17 to 23; street use access) and 32 (P6-08c: twelve kit columns, the two veil columns, part kinds terrace, trunk ring and tower, plot uses 24 to 27). No history byte changes; only `meta` and the three plan tables move. One new stream, 171 `derive.plans.trunk`.

## 27. Open points for the lead (each with a recommendation)

**Lead, 2026-12-18:** every point below is accepted as recommended. The stage is split: P6-08b takes the sections marked [B], P6-08c the sections marked [C]. The questions of 28 are built as recommended while Paul decides; each is a kit value and changes no rule.

1. **Split** into P6-08b (frame rules) and P6-08c (kit character, veil). Recommend: yes, for the reasons of 0; one stage is possible and changes only the version numbers.
2. **Two schema bumps** (31, 32). Recommend: yes; a single bump only if one stage.
3. **Lot rows store the lot count in `use`**, as `width` and `ref` already carry kind-specific meanings; a new column would cost a byte in every row. Recommend: accept, with the meaning in `schema.md`.
4. **PN11 raised** to 384 KB median and 640 KB max (an estimate). Recommend: accept; the world file is about 6.8 MB.
5. **PL7 cost.** Frontage search and lots add to the recomputation in `PlanIndex::load` (0.54.0: 67 to 92 ms). Recommend: keep PL7 in `load`; if it passes 200 ms, move it to `check-world` and the tests (as P6-08 29 item 3 allowed), a lead ruling at integration.
6. **Recentring** moves C up to 80 m with the anchor kept inside the footprint; the anchor itself never moves. Recommend: accept; moving the anchor would change history's cells.
7. **`gate_shore_m` 32 for every kit**, not only elves. Recommend: accept.
8. **An access lane from a main street counts as fronting a main street** for the seat, temples and guild houses (3); the direct share is a soft target (PB5 85%). Recommend: accept; the hard bound on direct fronting alone could fail in crowded courts.
9. **The burial ground** stays exempt from fronting (it stands on its tomb's cell by rule); it gets an access lane when one fits, reported. Recommend: accept.
10. **Floor squares and civic plots on ruins**: a ruin keeps its last standing year's plan, floor included. Recommend: accept.
11. **Court size by population** for dwarves (critic F3) is not done here; the gate-only rule and halls below answer the picture. Recommend: revisit at P6-10 with the review images.
12. **Goblin spoke count by population** (critic) is not done; arcs give the ring. Recommend: revisit after the P6-08c images.

## 28. Questions for Paul (each with a recommendation)

**Answered by Paul, 2026-12-18:** "The recommendations are all good." All four stand as recommended (question 4, human wall towers, is a [C] value).

1. **Civic buildings per people** (12): humans market, hall, inn, smithy, well, granary; orcs war hall, smithy, market, well, granary, inn; elves hall, well, market, wayshrine, inn; dwarves hall, smithy, market, granary, well, inn (mostly below ground); goblins market, smithy, granary, well, hall; faeries well, hall, wayshrine, market. A village takes the first, a town three, a city five. Recommend: as listed.
2. **Faerie town size**: faerie plans stay at 600 per mille of a human plan's radius (about a third of the area), and the target is a faerie town's median across at most 70% of a human town's. Recommend: keep 600.
3. **Goblin squares**: goblins have no square by kit, but the floor gives every goblin town and city one (a muster ring in a warren). Recommend: yes, as the floor requires.
4. **Wall towers**: orcs get a tower every other ray and at each gate. Should human stone walls have towers too (`tower_every` 4: a tower every fourth ray and at each gate, on every walled human plan, which is towns and cities)? Recommend: yes; it is a value in the human kit and changes no rule.

## Revision notes

- r1 (2026-12-18): first text, from P6-08 r4 section 31 (a), the world critic's F1 to F6, the audit's A1, A2 and A4, and the lead's brief of 2026-12-18.
