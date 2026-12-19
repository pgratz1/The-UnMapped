# P6-08 Settlement plans

Status: **r4, as built**, merged with generator **0.54.0**. It holds the lead's rulings L-P1 to L-P20, the readings R-1 to R-30 of the tests notes, the integration readings and the calibrated values (revision notes). Where r3c and the code disagreed, the code won and the text was corrected. Baseline: generator 0.53.0 (P6-07a), schema 29, world report v12, history report v23, 168 streams, 23 `world-hashes.sh` cases. This stage is generator **0.54.0**, schema **30** (three tables), world report **v13**, history report v23 unchanged, **170** streams. It changes no history byte and no row of any table or layer that exists at 0.53.0 except `meta` (overview 5.2).

Read: P6-00 (3.1 rows P6-08, P6-08a, P6-09; 4 items 35, 36; 5; 6); design 7 ("Style of built places", "Cities and villages"), line 485 (plan units), "Seats" (section 9); proposals "Both digests applied ..." (footprints), "References for town and dungeon layout"; P6-03 (road chains, `RoadIndex`), P6-06a (ferry landings), P6-04 (sites, burial grounds), P6-07a (`RockIndex`); the layout research notes of 2026-12-17 (methods only; no source code read; TownGeneratorOS GPL-3.0 and MapGenerator LGPL/GPL are not read as code); the test writer's notes `docs/reviews/p6-08-tests-notes.md` (readings R-1 to R-23, all written into this text).

## 0. Scope and split

This stage is **the frame**: footprint, walls, gates (on roads, harbours and fields), main streets, ring, grid streets and lanes, bridges, districts by people and use, landmark plots, quays and landing stages, the clearing, building stone and decay classes, for every settlement that ever stood, with six race kits as **parameters of one grammar** (14). That grammar already gives six forms that cannot be mistaken for one another in plan (round walled radial-concentric old towns, a square palisaded grid, hedged ring lanes, a small unwalled tree ring, a sprawling earth-banked warren of dead-end lanes, a small gate court over a wide hold below).

**Proposed follow-up P6-08b, richer race kits** (before P6-09): house lots along street frontage, elven contour terraces, dwarven hall and tunnel layout below, goblin warren tunnels, faerie trunk positions, orc wall towers, as new part kinds and kit fields. It changes `plan_part` rows only. The frame stores everything that must agree between machines; P6-08b refines. Its list, led by three rules decided on 2026-12-18, is in section 31 (a).

Not here: buildings, interiors, clutter (runtime, from the plan and `layout_seed`); plans of sites outside towns (P6-09); creatures (P6-08a).

# Part 1. Rules

## 1. Purpose

Every settlement that ever stood gets one row in **`site_plan`** and its parts in **`plan_part`**: outlines as polygons and polylines in integer plan units of one metre from the anchor cell. The plan follows the land (rays stop at water, at a neighbour's half and at steep ground; streets weave with the ground and keep off rivers), its people (founder's old town, residents' quarters, owner's walls), its history (seat, temples, guild houses, order houses, library, burial ground, harbour; a ruin keeps the plan of its last standing year with a decay class). A kit echo table **`plan_kit`** stores the kit data the plans were made from.

## 2. Terms and inputs

- N the map size; cell (x, y), y southward, 16 m. **Map metres** (X, Y), 0 ≤ X, Y ≤ 16N − 1, as P6-07a 2. The **anchor** of settlement s is its cell (x_s, y_s); **O_s** = (16x_s + 8, 16y_s + 8). **Plan units**: (u, v) = (X − O_x, Y − O_y), metres.
- `div`, `mod`: floor division and non-negative remainder, also for negative numerators. **rnd(a, n)** = (2a + n) div (2n) for n > 0 (round half up). `isqrt` the integer square root (floor). |P|² = P_x² + P_y². cross(A, B) = A_x B_y − A_y B_x.
- **D16**: 16 directions, k = 0 north (−y), clockwise; unit vectors × 1024:

| k | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| dx | 0 | 392 | 724 | 946 | 1024 | 946 | 724 | 392 | 0 | −392 | −724 | −946 | −1024 | −946 | −724 | −392 |
| dy | −1024 | −946 | −724 | −392 | 0 | 392 | 724 | 946 | 1024 | 946 | 724 | 392 | 0 | −392 | −724 | −946 |

  **off(r, k)** = (rnd(r × dx_k, 1024), rnd(r × dy_k, 1024)). Indices k are taken mod 16. **bearing(V)** for a vector V ≠ 0 = the k maximising V_x dx_k + V_y dy_k, ties to the smaller k. **dist16(a, b)** = min((a − b) mod 16, (b − a) mod 16), 0 to 8 (cyclic distance of two directions; also the turn between two step directions, in sixteenths).
- **Near** (tolerance 1.5 m): P is near the boundary of a polygon or polyline when for some side (A, B), with L2 = |B − A|² and t = (P − A)·(B − A): t ≤ 0 and 4|P − A|² ≤ 9, or t ≥ L2 and 4|P − B|² ≤ 9, or 0 < t < L2 and 4 cross(B − A, P − A)² ≤ 9 L2.
- **E** the history's end year (P6-05 L-K3). s **ever stood**: `founded_year` ≤ E and (`ruined_year` NULL or `founded_year` < `ruined_year`). The **plan year** Y_s = E when s stands at E, else `ruined_year` − 1.
- At Y_s: **kind** and **population** = the settlement row's for a standing s; for a ruin, the `settlement_census` row of s with the largest `year` < `ruined_year` (none: the settlement row's kind and population). **Owner** = `owner_civ` of that row (standing: the settlement row). **Owner race** W_s = `race` of the owner. **Founder race** F_s = `race` of `founder_civ`; `founder_civ` 0: F_s = W_s (R-12). A founder or owner id that names no civilization row is read as 0. An owner of 0: W_s = F_s. Both 0: the first race of the shares below; no share row: the smallest race id that has a kit. **Shares**: for each race r, the `settlement_race` row of (s, r) with the largest `year` ≤ Y_s; races with share > 0, ordered by share descending then race id. None: {W_s: 1000}.
- A site (either table) is **in force** at Y when `origin_year` ≤ Y and (`ended_year` NULL or Y < `ended_year`); derived sites have no end.
- Layers read: `elevation`, `water` (0 land, 1 river, 2 lake, 3 ocean), `river` (class 1 to 15), `flow_dir`, `rock_district`. Readers: `HistoryView`/digest tables, `RoadIndex`, `SiteIndex`, `RockIndex`. Keys: `K_shape = stream_key(seed, "derive.plans.shape")` (stream **169**), `K_lay = stream_key(seed, "derive.plans.layout")` (**170**). Draws are `draw(K, a, b, c, d)` of P3-02 4.1; no `Rng`.

## 3. Place in the pipeline

- Stage **`plans`**, after `rock`, the last stage, in `meta.stages`. `generate --until rock` skips it. It runs only when `history`, `routes`, `sites` and `rock` ran in the same run. Without it the three tables are empty.
- Code: `worldgen/src/derive/plans.cpp` (field tables, meta keys, kits, point codec, pre-pass, stage), `plans_ground.cpp` (6), `plans_frame.cpp` (7 to 9), `plans_parts.cpp` (10 to 13 and the assembly), `plans_internal.hpp`, `plan_checks.cpp`, `src/inspect/plans_draw.cpp`; data kinds in `worldgen/src/data/kinds_plans.cpp`; public `worldgen/derive/plans.hpp`, `worldgen/stages/plans.hpp`; reader `worldgen/inspect/plan_index.hpp` (`src/inspect/plan_index.cpp`); report `src/inspect/plans_report.cpp`. Tuning: kind `derive`, id **`plans`** (`game/data/derive/plans.toml`, 15); data kind **`plan_kit`** (`game/data/plan_kits/<race key>.toml`, 14). Both enter `content_hash`.
- Plans are independent given the pre-pass (5): an implementation may build them on the run's threads; rows are written in id order and no output depends on the thread count. As built, plans run in blocks of 16 in ascending order; a fatal error is rethrown from the lowest failing block, so its message does not depend on the thread count.

## 4. Storage (decision)

Plans could be rebuilt by every reader from the rules, but the 3D track, the viewer and P6-09 would each need the whole grammar, and a reader in another language would need it too. **Decision: store outlines.** Points are a blob per part: varint count n, then (u_0, v_0) zigzag LEB128, then n − 1 deltas zigzag LEB128 (zigzag(a) = 2a for a ≥ 0, −2a − 1 otherwise; minimal LEB128 as P6-03 13.2). A typical step is 8 m, one byte per coordinate. Estimate: about 40 parts and 1.6 KB per plan with lanes, about 160 KB at 1024, bound 256 KB (PN11). Measured: the three tables take a median of 90,112 bytes at 1024, at most 135,168 (25). The kit echo (6 rows) is under 1 KB. A blob with n = 0 decodes to an empty list; the reader checks refuse an empty part (PL3).

## 5. Pre-pass (all settlements, ascending id)

1. S = the settlements that ever stood, ascending id. Plan id = rank in S (1, 2, ...).
2. Nominal radius: `R0 = clamp(isqrt(population × area_m2 × 1000 div 3142), r_min[kind], r_max[kind])`, **R_s** = R0 × `size`(kit F_s) div 1000 (kit fields 14, tuning 15). **Rcap_s** = R_s × `ray_cap` div 1000.
3. **Walled**: walled_s = `wall_kind`(W_s) > 0 and bit (kind − 1) of `walled`(W_s) is set. **Floor F1** (tuning `floor_walled` = 1): if no s in S is walled, the s standing at E with `wall_kind`(W_s) > 0 and the largest (R_s, then smallest id) is walled, and the counter `plans.floor_applied` = 1; else 0. None qualifies: no change, counter 0. (The tuning field keeps the meta key `plans.floor_walled`; the counter is a separate key, R-1.)
4. **Burial ground** of s: the derived kind-13 sites whose origin event is the death of a ruler (figure role 1) at s (R-13); its **first tomb** is the one with the smallest id. **Reserved cells** of s: the cell of every site of `site` or `derived_site` whose `settlement` ≠ s, except kind 11 battlefields; also the cell of the first tomb of s's burial ground when it exists.
5. **Order within a plan**: 7.1, 7.2, 7.3 (walk, then spikes), 7.4, 8 (build ring, field gates 8.1, walls, gates), 9.1, 9.2 ring, 9.3 for the main streets and the ring, 10 marking (1) and (2), 11.1, 11.2, 9.2 grid with 9.3 for its streets (L-P15: the grid sees the plots), 9.4 (lanes, which see the plots and the grid), 12, 13. Part seq follows 13, not this order.

## 6. Ground at sub-cell points

- **cellval(L, X, Y)** = layer L at the cell (clamp(X div 16, 0, N − 1), clamp(Y div 16, 0, N − 1)).
- **Height** h(X, Y), mm: x0 = (X − 8) div 16, fx = (X − 8) mod 16, likewise y0, fy; H_ij = `height_mm`(elevation at (clamp(x0 + i), clamp(y0 + j))) for i, j ∈ {0, 1};
  `h = (H00(16−fx)(16−fy) + H10 fx(16−fy) + H01(16−fx) fy + H11 fx fy) div 256`.
- **Open water**: cellval(water, X, Y) ∈ {2, 3}, or (X, Y) outside the map.
- **River** (L-P3): some cell c with water 1 among the 7 × 7 cells around (X div 16, Y div 16) has its **channel** within reach (a channel of a farther cell is at least 40 m away, more than the largest hw): A = centre of c, B = centre of its downstream neighbour by `flow_dir` (B = A when `flow_dir` is 8 or the neighbour is off the map), hw = `river_hw_<clamp(class, 1, 11)>` mm (R-11), half the 3D view's stream width at the upper end of the class (`v3d-12-water.md` 3.3), so a stream drawn there is never wider than the river here. With P = (X, Y), L2 = |B − A|², t = (P − A)·(B − A): d2m = |P − A|² × L2 when t ≤ 0, |P − B|² × L2 when t ≥ L2, else cross(B − A, P − A)²; P is river when d2m × 10⁶ ≤ hw² × L2 (L2 = 0: |P − A|² × 10⁶ ≤ hw²).
- **Wet** = open water or river. **Dry** = not wet.
- **Separation**: P is **allowed for s** when, for every other t in S with D_st = isqrt(|O_s − O_t|²) < 2 × (Rcap_s + 48) + `gap_m` (other t cannot bind: f ≥ D² − 2Dd), `f = |P − O_t|² − |P − O_s|² ≥ gap_m × D_st`. Two plans' allowed sets are disjoint with a strip of at least `gap_m` metres between them.

## 7. Centre, axis, footprint

### 7.1 Centre C

Candidates in order: (0, 0), then off(r, k) for r = 4, 8, ..., 48 and, for each r, k = 0..15. C = the first candidate P (plan units; map point O_s + P) that is dry, inside the map and allowed for s. None: the plan is **empty**: a row with no parts, cx = cy = 0, axis 0; `plans.empty` counts it (target 0).

### 7.2 Entries and axis

Entries at Y_s, each with a ray:
- **Roads**: rows of `RoadIndex::of_settlement(s)` of kinds 1 to 3 in force at Y_s (P6-03 10), oriented so that the chain starts at s; a row with an empty chain gives no entry (R-2). Exit point X_e = the centre of the first chain cell c_j (j ≥ 1) with |centre(c_j) − (O_s + C)|² ≥ (Rcap_s + 16)², else the last cell's centre. Ray = bearing(X_e − (O_s + C)), ray 0 when that vector is zero (R-3); class = the row's `width` (1 trail, 2 road); ref = row id.
- **Harbours**: sites of kind 10 with `settlement` s in force at Y_s; Q = the quay cell's centre; ray = bearing(Q − (O_s + C)) (zero vector: ray 0); class 2; ref = site id.

Entries with the same ray merge into one **entry gate**: class = the largest, ref = the smallest road id, else the smallest site id. **Axis** k0 = the ray of the entry first by (class descending, roads before sites, id ascending) (R-4); 0 without entries.

### 7.3 Rays

For k = 0..15 (founder kit F = kit of F_s):
```
j_k   = (draw(K_shape, s, k, 0, 0) mod (2 × jitter + 1)) − jitter
f_k   = clamp(ray[(k − k0) mod 16] + j_k, 100, ray_cap)
Rk    = (R_s × f_k div 1000) div 2 × 2
```
Walk r = 2, 4, ..., Rk with P_r = C + off(r, k), P_0 = C. **w_k** (walked) = the largest r such that every P_r' (2 ≤ r' ≤ r) is inside the map, not open water, allowed for s, and |h(P_r') − h(P_{r'−2})| ≤ 2 × `max_grade`(F) (mm per 2 m); 0 when P_2 fails. Rivers do not stop a ray.

**Spikes** (L-P9; `spike` > 0): one pass over the walked values, all rays at once: r_k = min(w_k, ((w_{k−1} + w_{k+1}) × `spike` div 2000) div 2 × 2). `spike` = 0: r_k = w_k. **Guard** (L-P16): with across(x) = max over k = 0..7 of (x_k + x_{k+8}), when 5 × across(trimmed) < 3 × across(w) the trim is dropped for the whole plan (r_k = w_k for every k), so a sliver between two waters keeps its length and no plan is emptied by the trim. Spikes only shorten, so every P_r with r ≤ r_k still passes the walk. **V_k** = C + off(r_k, k). A ray **cut** is one with r_k < Rk (after spikes); meta `plans.rays_cut` counts them over all plans that have a centre (empty ones included; PN10).

### 7.4 Footprint and inside test

Footprint polygon (V_0, ..., V_15). **inside(P)** for a polygon of 16 points Z_k about C: some k with a2 = cross(Z_k − C, Z_{k+1} − C) ≠ 0 such that the three values cross(Z_k − C, P − C), cross(Z_{k+1} − Z_k, P − Z_k), cross(C − Z_{k+1}, P − Z_{k+1}) are each 0 or of the sign of a2. The footprint (Z = V) is star-shaped about C: a segment from an inside point to C is inside. If every r_k = 0 the plan is empty (also when spikes made it so; cx, cy, axis as found).

**Surface** (founder kit `above` < 1000): S_k = C + off((r_k × above div 1000) div 2 × 2, k); the surface polygon is the built area above ground; the footprint is the claim and the extent below.

**Core polygon** K_k = C + off(r_k × `core`(F) div 1000, k) (12; also used by 9.4).

## 8. Walls and gates

- **Build ring** (L-P1, L-P2): b_k = r_k when `above`(F) = 1000, else the surface radius (r_k × above div 1000) div 2 × 2; when walled (5.3), b_k = max(0, b_k − `wall_inset`(W_s)). W_k = C + off(b_k, k). **built(P)** = inside(P) with Z = W. Gates, streets, ring, grid, lanes and the square lie within the build ring, so nothing crosses the wall but a main street at its gate; a mostly underground people walls its gate court, not its whole claim. A street between two built points may cross the build ring between them (invariant 4 speaks of points).
- The wall stands on the build ring. No wall when every W_k = C.
- **Samples of a polyline** Q_0..Q_m: for each segment with n_i = max(|Δx|, |Δy|) ≥ 1, the points Q_i + (rnd(Δx × t, n_i), rnd(Δy × t, n_i)) for t = 0..n_i − 1; then Q_m. Zero-length segments are skipped. The **index** of a vertex Q_i is the index of the first sample of its segment, or for a skipped segment the index of the next sample.
- **Wall runs**: sample the closed ring W_0..W_15, W_0. No wet sample: one part with points W_0..W_15, W_0. Else, starting after the first wet sample in ring order, each maximal run of dry samples with at least 2 samples is a part: its first sample, every W_k whose index lies strictly inside the run, in ring order and with equal consecutive points kept (R-6), its last sample. Use = `wall_kind`(W_s), race W_s, width `wall_m`. A gap where a river passes reads as a water gate; no part is stored for it (L-P13).
- **Positions on the closed ring** (integration fix): with L the number of ring samples before the closing W_0, sample positions and vertex indices are taken mod L. The closing sample is position 0, not a position of its own, and a vertex whose index is L (zero-length segments at the ring's end, so that W_k equals W_0) counts at position 0. So each of the 16 vertices W_0..W_15 counts once and duplicates at the ring's end are kept like any others (R-6). Open lines are unchanged: a vertex on the last sample merges into the run's end point.

### 8.1 Field gates (L-P5)

After the entry gates: while the plan has fewer gates than `gates_min_<kind>` and some ray is **free** (no gate on it, b_k > 0, W_k dry, and (L-P19) the point C + off(b_k + 16, k) inside the map and not open water, so a field gate never opens onto a shore), add a **field gate** on the free ray first by: no gate yet, the smallest dist16(k, k0); else the largest min over gates g of dist16(k, k_g); then the larger r_k; then the smaller k. A plan whose free rays run out keeps what it has. The count against `gates_min_<kind>` includes every gate already placed (entry gates merged by ray, then field gates). A field gate has class 1 and ref 0. Gates (entry and field) are then taken ascending by ray. **Entry gates** below means the gates of 7.2 only.

### 8.2 Gate parts

For each gate on ray k: G_k = W_k. An entry gate on a ray with b_k = 0 lies at W_k = C (R-30); entry gates need no b_k > 0, field gates do (8.1). Half = `width` div 2 + 1, `width` = the gate's main street width (9.1; R-5). Part: points G_k − off(half, k + 4), G_k + off(half, k + 4); use = the class of an entry gate (1 trail, 2 road), 3 for a field gate; width the main street's; ref the gate's ref; race W_s.

## 9. Streets

### 9.1 Main streets (one per gate, ascending ray)

Width: class 2 `street`(F) m, class 1 max(2, `street`(F) − 2). P_0 = G_k, d_0 = k + 8 (the inward direction), target C, step = `step_m`, stop = max(step, sq div 2 + 2) (sq the nominal side of 11.1, 0 when there is no square, R-7). For i = 0, 1, ...:
1. End when |C − P_i|² ≤ stop², or i ≥ Rcap_s div 4 + 8.
2. **Straight** (L-P8; `straight_m` > 0): end when |C − P_i|² ≤ `straight_m`² and no sample of the segment (P_i, C) is open water.
3. k* = bearing(C − P_i); candidates k*, then (with `weave`(F) = 1) k* − 1, k* + 1; Q = P_i + off(step, k'). Q is **valid** when built(Q), not open water, and |C − Q|² ≤ |C − P_i|² − step² div 4.
4. Among valid candidates take the smallest **key** = |h(Q) − h(P_i)| + `turn_mm` × dist16(k', d_i) + (`river_step_mm` when Q is river, else 0); ties in candidate order. None valid: end. Else P_{i+1} = Q, d_{i+1} = k'.

The street is P_0, ..., P_i, C (C appended unless equal to the last point). A street of one point is not stored. Use 1, race F_s, ref the gate's ref (0 for a field gate). **Quay lead**: for each harbour merged into a gate (R-8), when its quay centre Q_h (7.2) is not inside the footprint, a street of use 4 with points Q_h, G_k, width class 2, ref the harbour's site id, race F_s, stored after its main street (harbours ascending id).

### 9.2 Ring and grid

- **Ring** (`ring`(F) > 0 and R_s ≥ `ring_min_m`): the closed polyline P_0..P_15, P_0 with P_k = C + off((b_k × ring div 1000) div 2 × 2, k); equal consecutive points are kept once; use 2.
- **Grid** (`grid`(F) > 0): with g = `grid`(F), M = max b_k, J = M div g; for direction a ∈ {k0, k0 + 4} and offsets j = −J..J: base B = C + off(j × g, a + 4), samples B + off(t, a) for t = −M, −M + 2, ..., M (t even; M rounded down to even). A sample is **usable** when built and not open water, and, when `grid_river_stop` = 1 and j ≠ 0, not river (L-P7: only the two grid streets through the centre cross a river by bridge; the others stop at the bank), and (L-P15) not within any plot placed by 11 (closed plot test of 10 (3); the square included) and its cell not reserved (5.4). The grid is laid after 11.2, so plots take their place first and the grid streets stop at their edges; grid samples are then marked (10 (1)) before the lanes. Each maximal run of consecutive usable samples of at least `grid_min_run` samples is a part with points (first, last); use 3. Order: a = k0 first, then j ascending, then runs in t order.
- Ring and grid width max(2, `street`(F) − 2), race F_s, ref 0.

### 9.3 Open water and bridges

Every street of 9.1 and 9.2 is sampled (8); the samples on open water split it like a wall (8; a ring is split cyclically, R-14), and a run under 2 samples is dropped, as is a piece whose points are all equal (R-14). Within each stored street, each maximal run of river samples gives a **bridge** part: points (the sample before the run, or its first sample at the street's start; the sample after, or its last at the end); width the street's, use the street's use, ref the street's seq, race the street's. Lanes (9.4) skip this section: they are dry by construction.

### 9.4 Lanes (L-P6; computed after 11.2)

Kit `lanes`(F) = n > 0. Width w = max(2, `street`(F) − 2), use 5, race F_s, ref 0. **Laid streets**: the stored street pieces (kind 5) of 9.1 to 9.3 and the lanes kept before this one; bridges are not laid streets (R-26). A sample q **meets** a laid street when 4|q − p|² ≤ (w_p + 3)² for a sample p of a laid piece of width w_p (the margin of 3 is more than the gap two crossing sample chains can leave, so a lane cannot slip through a street). A sample q is **plot-clear** when no raster point p (10) placed in a plot (10 (3)) has 4|p − q|² ≤ w². A **warren** kit is one with `ring`(F) = 0: its lanes may end blind.

For i = 0..15 with ray k = k0 + i: a lane is tried when i mod n = 0, ray k has no gate and b_k > 0. In ascending i:
```
r0  = ((b_k − wall_m − w) div 2) × 2;   P_0 = C + off(r0, k);   d_0 = k + 8
no lane unless r0 > 0, built(P_0), dry(P_0), P_0 plot-clear, P_0 meets no laid street,
               and not (warren and inside(P_0) with Z = K)
loop (i' = 0, 1, ...):
  if i' ≥ Rcap_s div 4 + 8: stop
  if straight_m > 0 and |C − P_i'|² ≤ straight_m² and every sample of (P_i', C) is built, dry and plot-clear:
       segment = (P_i', C), k' = d_i'
  else candidates as 9.1 step 3; Q valid when every sample of (P_i', Q) is built, dry and plot-clear,
       and the progress test of 9.1 holds; key = |h(Q) − h(P_i')| + turn_mm × dist16(k', d_i');
       none valid: stop; segment = (P_i', Q)
  scan the samples q of the segment after P_i', in order, one pass; at each q:
       if q meets a laid street: end the lane at q (joined)
       else if warren and inside(q) with Z = K: end the lane at q (blind)
  no end: P_i'+1 = segment end, d_i'+1 = k'; if that end is C: stop
stop: the lane is P_0..P_i' (blind)
```
The scan is a single pass in sample order (integration reading R-28, taken over impl note 20, which scanned the whole segment for a meeting first and only then for the core): a warren lane that reaches the core before it reaches a street ends blind there. The lane's points are P_0, ..., P_i' and its end q when it has one. A lane that reaches C without meeting a street keeps C as its last point; for a ring kit it is then blind and dropped. A lane's straight finish can never reach C inside a placed square, since that segment is not plot-clear (R-28 of the tests notes); lanes end on a street or blind. It is **kept** when |last − P_0|² ≥ (2 × `step_m`)² and it is joined or the kit is a warren; a kept lane is marked on the raster (10 (1)). So every lane of a kit with a ring meets a ring or street at its inner end (invariant 8); goblin lanes may end blind at the core, as a warren should. A lane never steps onto a river: it ends at the bank (L-P7) and has no bridge.

## 10. Raster

Points p = C + (2i, 2j), |i|, |j| ≤ M2 = (max r_k + 8) div 2, in (j, i) order. p is **free** when inside(p), dry, its cell is not reserved (5.4) and it is not marked. Marking, in this order: (1) street samples and bridge samples of 9.1 to 9.3 (grid streets only once they are laid, after 11.2, L-P15; lanes when they are kept, 9.4): every p with 4|p − q|² ≤ w² for a sample q of width w; (2) wall samples with w = `wall_m`; (3) each plot as placed (11): every p in the closed plot (four edge crosses 0 or of the plot's orientation sign).

## 11. Landmarks

### 11.1 Square

Side sq = (square_kind[kind] × `square`(F) div 1000) div 2 × 2; none when sq < 6. Plot: centre C, axis k0; corners c_i = C + off(±h, k0) + off(±h, k0 + 4), h = sq div 2, in order (+,+), (+,−), (−,−), (−,+). The **square test** at side a: the four corners are built and every raster point in the plot is built, dry, on no reserved cell and not in a plot; streets do not block it, since they meet in the square. Placed (and marked, 10) when it passes at sq; else retried at (3 sq div 4) div 2 × 2 and (sq div 2) div 2 × 2 (each ≥ 6). Placement order: after the street and wall marking, before 11.2. Use 10, race F_s, ref 0.

### 11.2 Landmark list at Y_s, in this order

| Use | Landmark | When | Side (m) | ref | race |
|---|---|---|---|---|---|
| 16 | burial ground | the first tomb of s's burial ground (5.4), origin_year ≤ Y_s, its cell centre inside | the 16 m cell square centred on the cell centre, axis 0, corners in plot order (R-16); no search | site | F_s |
| 11 | seat | the smallest-id civilization c (R-15) with `capital` = s and (s is a ruin, or c has not ended and is the owner) | seat_kind[kind] | civ | W_s |
| 12 | temple | sites of kind 6, `settlement` s, in force, ascending id | `temple_m` | site | W_s |
| 13 | guild house | kind 8, likewise | `guild_m` | site | W_s |
| 14 | order house | kind 9, likewise | `order_m` | site | W_s |
| 15 | library | kind 4, likewise | `library_m` | site | W_s |

**Slots**: (k, ρ) for ρ in a list of permille values and k = 0..15; centre S = C + off(r_k × ρ div 1000, k); plot as 11.1 with axis k. A slot fits at side a when its corners are inside (built when `above`(F) = 1000) and every raster point in it is free. A plot whose four corners are not all built is a **hall below** ground (only where `above` < 1000); it is derived, not stored (`PlanIndex::below`). **Preference** (first by these keys, ascending; k_g over entry gates):

| Use | Keys |
|---|---|
| 11 seat | −h(S), ρ, k |
| 12 temple | \|S − C\|², k |
| 13 guild | min over entry gates of dist16(k, k_g) (8 without entry gates), \|S − C\|², k |
| 14 order | min dist16(k, k_g) over entry gates (8 without), −ρ, k |
| 15 library | −ρ, k |

Each landmark (but the burial ground) searches in stages; the first stage that finds a fitting slot places the landmark at its preferred slot there and marks it:
1. **Slots** ρ ∈ (`slot_1`, `slot_2`, `slot_3`) at side a, then (3a div 4) div 2 × 2, then (a div 2) div 2 × 2 (each ≥ 6; a size < 6 is skipped).
2. **Wide search** (L-P10; `landmark_search` = 1): ρ ∈ (100, 150, ..., 900) (17 values) and all 16 rays, at the same three sizes in the same order.
3. **Seat only, at the square's slot** (centre C, axis k0, the square test of 11.1 at the seat's three sizes, ignoring streets): when the square was placed, it is first removed (unmarked; its seq is not used; it stays removed if the seat still fails); when no square was placed (none, or it failed), this stage runs only when `landmark_search` = 1.

Still none: unplaced; `plans.landmarks_unplaced` counts unplaced landmarks of uses 11 to 15 (not the square, not the burial ground).

## 12. Districts

Core ρc = `core`(F); n = sectors_kind[kind] (0, 4 or 8). n = 0: one district, the polygon (V_0..V_15), use `home_use`(F), race F_s. Else:
- **Core**: polygon K_0..K_15 (7.4); use 5 (keep) when kind is 5, else 1 (old town); race F_s.
- **Sectors** j = 0..n − 1, w = 16 div n, a_j = k0 + j w: polygon V_{a_j}, ..., V_{a_j + w}, then K_k for k = a_j + w down to a_j.
- **Race of sectors**: q_r = share_r × n; base_r = q_r div 1000; the n − Σ base remaining sectors go one each to the races with the largest q_r mod 1000 (ties: share order of 2), the order repeating when sectors remain after every race has had one (R-19). Races in share order take base + extra sectors contiguously from j = 0.
- **Use**: 3 (craft) when some entry gate's ray k has a_j ≤ k < a_j + w (cyclic), else `home_use` of the sector's race kit. Field gates make no craft quarter.
A polygon whose points are all equal is not stored.

## 13. Row values

- **Decay**: 0 for a standing s; for a ruin, age = E − `ruined_year`, band = 1 + (number of `decay_years_i` ≤ age), so 1 to 4. **ruin** = `settlement.ending` (0 standing).
- **Clearing**: `clear_inner` = `clear`(W_s) × decay_inner[decay] div 1000 (permille of trees removed inside the surface polygon when present, else the footprint); `clear_outer` = `thin`(W_s) × decay_outer[decay] div 1000 (metres of a thinned ring outside it). decay_inner[0] = decay_outer[0] = 1000.
- **stone** = `RockIndex::at_cell(x_s, y_s).rock_type` (P6-07a 15: the own district's type).
- **layout_seed** = as_i64(draw(K_lay, 0, s, 0, 0)) (P6-04 4).
- **Parts order (seq 1, 2, ...)**: footprint (kind 1), surface (2), walls (3, run order), gates (4, ray order), streets (5: main by gate ray, each followed by its quay leads, then ring pieces, grid, lanes in ascending i), bridges (6, by street seq then sample order), square and landmarks (7, placement order), districts (8: core, sectors j), quays (9), landing stages (10).
- **Quay** (each harbour of a gate, ascending site id): points Q_h, Q_h + 8 × (dx, dy) of the first ocean 8-neighbour of the quay cell in D8 order E, SE, S, SW, W, NW, N, NE; none when there is none. use 0, ref site, race W_s (R-17).
- **Landing stage**: for a road of s of trace 4 in force (P6-06a; `RoadIndex::ferry`), the landing on s's side L (`landing_a` when s is `from_settlement`, else `landing_b`) when |centre(L) − (O_s + C)|² ≤ (max r_k + `reach_m`)²: points centre(L), centre(L) + 8 × (W − L), W the crossing's first water cell for the a side and its last water cell for the b side (R-18). use 0, ref road, race W_s. A farther landing is P6-09's.

# Part 2. Data

## 14. Data kind `plan_kit` (`game/data/plan_kits/<race key>.toml`)

File id = the race key; every race definition must have a kit (data check `plan_kits_races`: `plan_kit: no kit for race '<key>'`). Flat integer fields, all required:

| Field | Range | dwarf | elf | faerie | goblin | human | orc |
|---|---|---|---|---|---|---|---|
| `size` | 100–1500 | 900 | 1000 | 600 | 900 | 1000 | 1000 |
| `ray_0`..`ray_15` (from the axis) | 100–2000 | all 1000 | all 1000 | all 1000 | all 1000 | all 1000 | 750 812 1061 812 (×4) |
| `jitter` | 0–500 | 60 | 200 | 100 | 300 | 80 | 20 |
| `max_grade` (per mille) | 50–3000 | 1500 | 600 | 600 | 800 | 400 | 350 |
| `above` | 50–1000 | 300 | 1000 | 1000 | 600 | 1000 | 1000 |
| `weave` | 0–1 | 0 | 1 | 1 | 1 | 1 | 0 |
| `ring` | 0–900 | 0 | **525** | 500 | 0 | 500 | 0 |
| `grid` (m) | 0, 12–64 | 0 | 0 | 0 | 0 | 0 | 24 |
| `street` (m) | 2–12 | 6 | 5 | 3 | 4 | 6 | 8 |
| `wall_kind` | 0–4 | 2 stone | 4 hedge | 0 | 3 earth bank | 2 stone | 1 palisade |
| `walled` (bit per kind 1..5) | 0–31 | 28 | 8 | 0 | 16 | 28 | 30 |
| `wall_inset` (m) | 0–16 | 4 | 6 | 0 | 2 | 4 | 2 |
| `core` | 100–900 | 500 | 350 | 500 | 300 | 350 | 300 |
| `home_use` | 2, 6, 7, 8 | 6 below | 2 homes | 7 grove | 8 warren | 2 homes | 2 homes |
| `clear` (per mille) | 0–1000 | 1000 | 600 | 0 | 1000 | 1000 | 1000 |
| `thin` (m) | 0–96 | 24 | 48 | 16 | 24 | 32 | 40 |
| `square` (per mille) | 0–2000 | **500** | 800 | 600 | 0 | 1000 | 1200 |
| `lanes` (0 none, else every n-th ray, 9.4) | 0–8 | 0 | 2 | 0 | 1 | 1 | 0 |

**33 fields** (16 rays and 17 others; R-1). Read: dwarves a small gate court (30% of the claim) on steep ground over a wide hold below, stone-walled; elves organic, hedged cities, ring lanes on every other ray, light clearing; faeries small unwalled tree rings with no clearing; goblins sprawling, earth-banked forts, warrens of blind lanes, no square; humans round radial-concentric old towns (spokes, a ring, lanes between), stone walls from town up; orcs a square palisaded camp on a grid with a wide muster ground. A kit with `ring` 0 is a warren for 9.4 (of the shipped kits with lanes, only the goblins'). Calibrated in integration (25): elf `ring` 525 (650 left no room for lanes), dwarf `square` 500 (1000 filled the gate court). Besides the ranges, the data check `plan_kit_values` refuses `grid` outside {0, 12..64} and `home_use` outside {2, 6, 7, 8}. The cross-kind check `plan_kits_races` runs with the history data checks (`check_history_data`) and again, fatal, in the stage.

## 15. Tuning `derive.plans` (`game/data/derive/plans.toml`)

| Field | Range | Shipped |
|---|---|---|
| `r_min_<kind>`, `r_max_<kind>` for hamlet, village, town, city, fortress | 4–200 | 16/28, 25/46, 50/92, 90/140, 30/56 |
| `area_m2` (m² per person, ×1000 div 3142 is the disc) | 1–100 | 8 |
| `ray_cap` | 1000–1500 | 1080 |
| `gap_m` | 2–32 | 4 |
| `step_m` | 4–16 | 8 |
| `sectors_<kind>` | 0, 4, 8 | 0, 4, 4, 8, 4 |
| `square_<kind>`, `seat_<kind>` (m) | 0–60 | 0/12, 12/16, 20/24, 30/32, 16/24 |
| `temple_m`, `guild_m`, `order_m`, `library_m` | 6–48 | 16, 12, 16, 12 |
| `slot_1`, `slot_2`, `slot_3` | 100–900, ascending | 250, 450, 650 |
| `wall_m` | 1–8 | 3 |
| `ring_min_m` | 0–200 | 30 |
| `grid_min_run` | 2–40 | 4 |
| `reach_m` | 0–200 | 64 |
| `river_hw_1`..`river_hw_11` (mm) | 0–32000, not descending | 1400, 2000, 2850, 4000, 5650, 8000, 11300, 16000, 22650, 32000, 32000 |
| `decay_years_1`..`_3` | 0–100000, ascending (R-10) | 100, 500, 1500 |
| `decay_inner_1`..`_4`, `decay_outer_1`..`_4` | 0–1000 | 1000, 500, 0, 0; 1000, 700, 300, 0 |
| `floor_walled` | 0–1 | 1 |
| `gates_min_<kind>` (8.1) | 0–8 | 0, 2, 3, 4, 2 |
| `river_step_mm` (9.1) | 0–100000 | 5000 |
| `turn_mm` (per sixteenth, 9.1) | 0–10000 | **85** |
| `straight_m` (9.1) | 0–64 | 24 |
| `spike` (7.3) | 0, 1000–2000 | 1350 |
| `grid_river_stop` (9.2) | 0–1 | 1 |
| `landmark_search` (11.2) | 0–1 | 1 |

**74 fields** (63 of r2, R-1, and 11 new). Every new field and kit `lanes` at 0 (and human `ring` 0) gives the r2 rule (fixture `plans-r2`, 27.4). Data check `plans_order`: `plans: r_min_<kind> is above r_max_<kind>`; `plans: slots are not ascending`; `plans: decay years are not ascending`; `plans: river half widths descend` (all failing messages joined by `; `). Data check `plans_values`: `sectors_<kind>` one of 0, 4, 8. `spike` between 1 and 999 is refused as out of range (R-29). Loader messages as P6-05 8; tests do not spell them (R-9). `turn_mm` 85 is the calibrated value (25); r3 had 300.

# Part 3. Schema, reader, checks

## 16. Schema 30

```sql
CREATE TABLE plan_kit (race INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, size INTEGER NOT NULL, rays BLOB NOT NULL, jitter INTEGER NOT NULL, max_grade INTEGER NOT NULL, above INTEGER NOT NULL, weave INTEGER NOT NULL, ring INTEGER NOT NULL, grid INTEGER NOT NULL, street INTEGER NOT NULL, wall_kind INTEGER NOT NULL, walled INTEGER NOT NULL, wall_inset INTEGER NOT NULL, core INTEGER NOT NULL, home_use INTEGER NOT NULL, clear INTEGER NOT NULL, thin INTEGER NOT NULL, square INTEGER NOT NULL, lanes INTEGER NOT NULL) STRICT
CREATE TABLE site_plan (id INTEGER PRIMARY KEY, owner_type INTEGER NOT NULL, owner_id INTEGER NOT NULL, kit INTEGER NOT NULL, owner_kit INTEGER NOT NULL, year INTEGER NOT NULL, anchor_x INTEGER NOT NULL, anchor_y INTEGER NOT NULL, unit INTEGER NOT NULL, cx INTEGER NOT NULL, cy INTEGER NOT NULL, radius INTEGER NOT NULL, axis INTEGER NOT NULL, walled INTEGER NOT NULL, decay INTEGER NOT NULL, ruin INTEGER NOT NULL, stone INTEGER NOT NULL, clear_inner INTEGER NOT NULL, clear_outer INTEGER NOT NULL, layout_seed INTEGER NOT NULL) STRICT
CREATE TABLE plan_part (plan INTEGER NOT NULL, seq INTEGER NOT NULL, kind INTEGER NOT NULL, use INTEGER NOT NULL, race INTEGER NOT NULL, width INTEGER NOT NULL, ref INTEGER NOT NULL, points BLOB NOT NULL, PRIMARY KEY (plan, seq)) STRICT, WITHOUT ROWID
```

Created last, in this order. `plan_kit`: one row per `race` row whose key has a kit (all, with the shipped data), ascending race id; `rays` = the 16 `ray_*` values as u16 little-endian; `lanes` is the r3 column, last. `site_plan`: ascending id; `owner_type` 4 (settlement; P6-09 appends other types after the last settlement plan); `kit` F_s, `owner_kit` W_s (race ids); `year` Y_s; `unit` 1000 (mm per plan unit); (`cx`, `cy`) = C; `radius` R_s; `axis` k0; `walled` 0/1 (5.3); `decay` 0–4; `ruin` 0–6. `plan_part`: (plan, seq) ascending; codes below. `SCHEMA_VERSION`, `user_version`, `meta.schema_version` 30; readers refuse 29. `schema.md` gains the DDL, the codes and a changelog row. Schema 30 is released with generator 0.54.0, `lanes` column included.

| `kind` | Part | Points | `use` |
|---|---|---|---|
| 1 | footprint | polygon, 16 | 0 |
| 2 | surface | polygon, 16 | 0 |
| 3 | wall | polyline (closed when first = last) | wall kind 1 palisade, 2 stone, 3 earth bank, 4 hedge |
| 4 | gate | 2 | 1 trail, 2 road, 3 field gate |
| 5 | street | polyline | 1 main, 2 ring, 3 grid, 4 quay lead, 5 lane |
| 6 | bridge | 2 | the street's use (1 to 4) |
| 7 | plot | polygon, 4 | 10 square, 11 seat, 12 temple, 13 guild house, 14 order house, 15 library, 16 burial ground |
| 8 | district | polygon | 1 old town, 2 homes, 3 craft, 5 keep, 6 below, 7 grove, 8 warren |
| 9 | quay | 2 | 0 |
| 10 | landing stage | 2 | 0 |

Polygons are stored open (first point not repeated). `width` metres for kinds 3 to 6, else 0. `ref`: kind 4 road or site id, 0 for a field gate; kind 5 use 1 the gate's ref (0 from a field gate), use 4 the harbour's site id, uses 2, 3 and 5 0; kind 6 the street's seq; 7 site id (seat: civilization id; square: 0); 9 site id; 10 road id; else 0.

**Meta keys** (78): `plans.<field>` for the 74 fields of 15 (among them `plans.floor_walled`, the tuning switch), and the four counters `plans.empty`, `plans.landmarks_unplaced`, `plans.floor_applied`, `plans.rays_cut`; canonical decimal. Missing or not canonical where `plans` ran: `meta_value_invalid`.

## 17. Library

`worldgen/derive/plans.hpp` (pure): `D16`, `plan_off`, `plan_bearing`, `plan_height_mm(view, X, Y)`, `plan_wet(view, X, Y)` (open water, river), `encode_plan_points`, `decode_plan_points`, `plan_for(const PlanInputs&, settlement)` (one plan from the pre-pass), `plans_tuning_from`, `plans_tuning_from_meta`, `plan_kits_from_rows`, `plan_tables_problem`.

`worldgen/inspect/plan_index.hpp`:
```cpp
struct PlanPoint { std::int32_t u, v; };
struct PlanPart { std::int64_t plan; int seq, kind, use; std::int64_t race; int width; std::int64_t ref;
                  std::vector<PlanPoint> points; };
struct PlanRow { std::int64_t id; int owner_type; std::int64_t owner_id, kit, owner_kit, year;
                 std::int32_t anchor_x, anchor_y, unit, cx, cy, radius, axis;
                 int walled, decay, ruin, stone, clear_inner, clear_outer; std::int64_t layout_seed; };
class PlanIndex {
public:
    static db::Result<PlanIndex> load(const db::WorldReader&, const history::LoadedHistory*); // runs plan_tables_problem
    static PlanIndex from_rows(std::vector<PlanRow>, std::vector<PlanPart>, std::int32_t n);        // test seam
    const std::vector<PlanRow>& rows() const;              // ascending id
    const PlanRow* row(std::int64_t id) const;
    const PlanRow* of_settlement(std::int64_t s) const;    // nullptr none
    std::span<const PlanPart> parts(std::int64_t plan) const;  // seq order
    std::vector<std::int64_t> at_cell(std::int32_t x, std::int32_t y) const; // plans whose footprint holds the cell centre
    bool inside(std::int64_t plan, std::int32_t X, std::int32_t Y) const;      // 7.4, map metres
    bool below(const PlanPart& plot) const;                  // 11.2: a hall below ground
    // as built, also: has_plans(), map_size(), kind(plan), across(plan), race_key(race), kits(),
    // counters() (the four meta counters), stats() (PlansStats of PL7's recomputation)
};
std::string_view plan_part_word(int kind); std::string_view plan_use_word(int kind, int use);
std::string_view wall_kind_word(int); std::string_view decay_word(int);   // "", "fresh", "weathered", "old", "ancient"
std::string_view plan_ruin_word(int ruin); bool plan_plot_holds(const PlanPart& plot, std::int64_t u, std::int64_t v);
std::string plan_text(const PlanRow&, const PlanIndex&);  // "human town plan, across 184 m, stone walls, 3 gates, quarters: human 2, elf 2"
db::Result<std::string> plans_section(const db::WorldReader&);  // the report's [plans] block
PlanBox plan_box(const PlanRow&, const PlanIndex&);
std::vector<std::uint8_t> render_plan(index, plan, map_rgb, ground, scale[, std::span<const RoadRow> roads]);
void draw_plan_outlines(rgb, width, height, scale, const PlanIndex&);
Rgb plan_plot_colour(int use); Rgb plan_race_colour(std::string_view race_key);
std::vector<PlanLegendRow> plan_plot_legend(); std::vector<PlanLegendRow> plan_legend();
```
`plan_use_word(4, 3)` is `field gate`, `plan_use_word(5, 5)` is `lane`; `plan_use_word(6, use)` gives the street words (main, ring, grid, quay lead), since a bridge carries its street's use. `plan_text` takes no name table (r3 showed a third argument). `render_plan` without roads draws none; the CLI loads `RoadIndex` and passes them. `PlansStats` (lanes kept, short and blind per kit, grid runs ended by a river, plans emptied by spikes, plans with a cut ray) is a diagnostic of the stage and of PL7 (`plan_tables_problem` takes an optional `PlansStats*`); nothing of it is stored. The colour tables of 21 live in `plan_index.hpp` only; the viewer keeps no copy. Every consumer (report, `render`, viewer, 3D track, P6-08a, P6-09) loads through `PlanIndex`.

## 18. Reader checks (`plan_tables_problem`, prefix `site_plan: `; first failure)

| # | Check | Message |
|---|---|---|
| PL0 | `plans` not in stages: no rows in the three tables; in it: a kit row for every race that founds or owns a plan | `rows in a world without plans`; `no kit for race <r>` |
| PL1 | ids 1.. gapless; owner_type 4; owner ids ascending and exactly the settlements that ever stood | `p<id> is out of place` |
| PL2 | values: unit 1000, axis 0–15, walled 0/1, decay and ruin consistent with the settlement (13), year = Y_s, stone = `RockIndex`, kits are races | `p<id> has a bad value` |
| PL3 | parts: seq 1.. gapless per plan, kind 1–10, use valid for kind (16), width as 16, blob canonical with no trailing byte, point counts as 16 (polygons ≥ 3, kinds 4, 6, 9, 10 exactly 2), every point with \|u\|, \|v\| ≤ 2 × r_max_city + 256 | `p<id> part <seq> is malformed` |
| PL4 | a non-empty plan has exactly one footprint, at seq 1 | `p<id> has no footprint` |
| PL5 | refs resolve (roads, sites, civilizations of the stated kinds; 0 exactly where 16 says 0). A main street (use 1) may have ref 0, since the table alone does not say whether its gate is a field gate; a gate of use 3 must have ref 0 | `p<id> part <seq> names a bad ref` |
| PL6 | the kit rows and meta keys are canonical; `plans.*` counters match. A kit row is canonical when its key is a race's key, `rays` is 32 bytes and every field is in the range of 14 (the reader has no data; a kit edited within range shows only through PL7, R-23). A kit row that cannot be read also gives `kit <race> differs`. The meta tuning is range-checked only, not by `plans_order` or `plans_values` (audit A1, 31) | `kit <race> differs` / `meta differs` |
| PL7 | every plan equals 5 to 13 recomputed under the meta tuning and the kit rows | `p<id> differs from the rules` (first differing plan) |

## 19. Determinism notes (for the auditor)

- Integers only. Largest products: river test |P − A|² × L2 × 10⁶ ≤ (56²·2)(16²·2)·10⁶ ≈ 3.2 × 10¹²; near test 4 cross² with sides ≤ 600 m ≈ 5.2 × 10¹¹; separation |P − O|² ≤ 2 × (16N)² ≈ 2.1 × 10⁹ at 2048; heights × 256 ≤ 1.2 × 10⁶ × 256; street key ≤ 1.2 × 10⁶ + 8 × 10⁴ + 10⁵; spike (w + w) × 2000 ≤ 2.4 × 10⁶. All int64.
- Floor division and rounding on negative numerators (rnd, off) must be written out; C++ `/` truncates.
- Draws: `draw` with stored ids (settlement id, ray index) only. No `Rng`, no sequential generator (lint rule `history-sequential-rng` covers `worldgen/src/derive/`). The r3 rules (field gates, lanes, spikes, wide search) draw nothing.
- Every choice is a total order ending in an index or id (bearing ties to smaller k, candidate order, field gate keys ending in k, lanes in ascending i, slot keys ending in k, stage order of 11.2, share order then race id). Spikes read only the walked values, never a partly updated array. No floating point, no unordered container, no dependence on thread count: plans read only the pre-pass and their own raster.
- Caches that are result-equal to the full rule (audit A3): laid lane samples in 16 m buckets about C, leaving out samples farther than max r_k + 32 m (the meet radius is at most 7.5 m while `street` ≤ 12); the raster's river and inside tests over the 7 × 7 channels of the point's own cell.
- E is read by the stage from the history parameters and by `PlanIndex::load` from the history tables; they agree by construction (audit A4, 31).

# Part 4. Report, drawing, viewer

## 20. World report v13

Header `# worldgen report v13`; every v12 line unchanged; section `[plans]` appended last when `meta.stages` holds `plans`:
```
[plans]
plans = <rows>
standing = <decay 0>
ruins = <decay ≥ 1>
by_kit = <counts by kit race over the kit rows, ascending race id, '/'-joined>
two_kit = <kit ≠ owner_kit>
mixed = <plans whose districts name ≥ 2 races>
walled = <plans with a wall part>
gates = <gate parts>
field_gates = <gate parts of use 3>
streets = <street parts>
lanes = <street parts of use 5>
bridges = <n>
landmarks = <square>/<seat>/<temple>/<guild>/<order>/<library>/<burial>
landmarks_unplaced = <meta>
across_p50 = <lower median of across over standing plans of kind 3 and 4>
across_max = <max of across over all plans>
rays_cut_permille = <meta plans.rays_cut × 1000 div (16 × non-empty plans)>
quays = <n>
landings = <n>
empty = <meta>
floor_applied = <meta plans.floor_applied>
parts = <n>
point_bytes = <Σ blob lengths>
```
**across** of a plan = max over k = 0..7 of isqrt(|V_k − V_{k+8}|²), read from the footprint's points. Lower median and zero denominators as P6-07a 13.

## 21. Drawing and CLI

`render --plan <settlement id> [--scale S]` (S pixels per metre, 1 to 8, default 2) writes `<stem>.plan-<id>.png`: the box C ± (max r_k + 48) m. Background: each pixel takes the `map` composite colour of its cell; river pixels (6) (40, 90, 170); open water the map's. **Roads** (L-P12, L-P18): every `RoadIndex` row of kinds 1 to 3 in force at Y_s (built by Y_s, not ended by Y_s) with a chain cell centre in the box, ascending id: each segment between consecutive chain cells' centres where neither cell is open water, sampled (8) and drawn as discs of width 4 m (`width` 2) or 2 m (`width` 1) in (130, 100, 70) (radius max(1, width × S div 2) pixels), across the whole box, inside the footprint too, under every fill of the plan; so a road is seen to reach its gate (r3 still said "only outside the footprint"; the code follows L-P18). Then, in order: footprint fill blend 3/16 of (230, 220, 190); surface fill (200, 180, 140) at 6/16; districts filled at 5/16 with their race's colour by race key: dwarf (150, 110, 80), elf (90, 160, 90), faerie (190, 120, 200), goblin (120, 130, 60), human (190, 150, 110), orc (160, 70, 60), any other (128, 128, 128); districts with use 6 or 8 hatched every 4 px; streets (lanes included) (90, 70, 50) at their width; bridges (60, 60, 60); walls (40, 35, 30) at `wall_m`; gates as (230, 200, 60) bars; plots filled by use (**L-P20**, Paul 2026-12-17: each landmark its own colour): seat (11) (140, 40, 40), temple (12) (120, 70, 160), guild house (13) (210, 120, 40), order house (14) (30, 110, 110), library (15) (200, 90, 140), any other plot (110, 60, 40); square (210, 200, 170), burial ground (90, 90, 100); quays and landings (120, 90, 60). Lines are drawn by the samples of 8 as discs of radius width/2 in pixels (integer only); polygons by the inside test of their triangles from their first point. Decay ≥ 2 draws walls and plots at 10/16 strength. Legend rows per colour (and `road`); the plot rows are `seat plot`, `temple plot`, `guild house plot`, `order house plot`, `library plot`, `other plot`, `square`, `burial ground` (`plan_plot_legend`), and `plan_legend` holds them in place of a single plot row. `render --composite map --plans` overlays every footprint outline (1 px, (60, 50, 40)) at map scale. The viewer already draws roads (22).

## 22. The 2D viewer

- Markers group box `Plans` (on). From zoom 6 (pixels per cell) the viewer draws each plan in screen space like route strokes (P6-05a): fills and lines as 21, widths scaled by zoom; below zoom 6 only the outlines. Plans draw above land marks and roads, below markers.
- Hover inside a footprint: `; plan: <plan_text>`; on a plot: `; <use word>: <site or civilization name>`; on a ruin: `, <decay word>, <ending word>`. The hover has cell resolution: a plot is named when it covers any point of the hovered cell on a 2 m lattice (offsets −7 to 7 m from the cell centre), not only the centre, since a 20 m seat need not hold any cell centre.
- The key list shows the eight plot rows of 21 as swatches after the land-mark rows while the Plans box is on and the world has plans.
- Headless checks: **U0** (`--expect-plans`): the viewer lists a plan for every settlement that ever stood and the part counts equal `PlanIndex`; **U1**: the main capital's hover names its seat; **U2**: a ruin's hover names its decay; **U3** (`--expect-mixed-plan`): a mixed plan's hover lists two races. Check world: seed 90 at 512 for U0 to U3 (it holds a mixed plan); the scan script gains the witnesses `mixed_plan`, `two_kit_plan`, `walled`.

## 23. For later stages and the runtime

- **3D track** (its own V3D stage): load `PlanIndex`. Trees: removed inside the surface polygon (else the footprint) by `clear_inner` per mille, thinned in a ring of `clear_outer` metres outside it; nothing placed on wet ground (use `plan_wet`, the same rule). The V3D-06 pad under every place becomes the footprint; level streets, lanes, plots and the square; bridges where kind 6 says; walls along kind 3 with `wall_kind` (a gap over a river is a water gate); gates of use 3 open to fields; buildings from districts, `race`, `use`, biome palette and `stone` (rock type), keyed by `layout_seed`; decay and `ruin` drive the ruin pass. Sub-cell heights through `plan_height_mm` so terrain and plan agree.
- **P6-08a** reads ruins' plans for creatures that live in them; **P6-09** appends plans of `owner_type` 9 (sites) with new part and use codes, and places far landings.
- The runtime replays nothing: every outline is stored.

# Part 5. Invariants, targets, tests

## 24. Invariants (every seed)

1. One plan per settlement that ever stood, in id order; no other plan (P6-09 aside).
2. Footprints of two plans are disjoint, separated by at least `gap_m` (6).
3. No wall sample and no raster point of a plot but the burial ground is wet; streets meet rivers only where a bridge part covers the run; no street sample is on open water; no lane sample is wet and no bridge has use 5. Tolerance (R-22): a sample of a stored wall or street piece that fails this passes when one of its eight integer neighbours is dry (walls, lanes) or not open water (other streets).
4. Every point of kinds 1, 2, 5 (uses 1 to 3 and 5), 6, 7 (but 16) and 8 is inside its footprint (7.4) or near its boundary (2, 1.5 m; R-21, L-P9), and every point of kinds 5 (uses 1 to 3 and 5), 6 and the square is built (8) or near the build ring; gates, quay leads, quays, landings and the burial ground may leave it.
5. Plots do not overlap one another or a street (raster points of 10), except the square and a seat placed at the square's slot (11.2 stage 3); no plot raster point lies on a reserved cell. The burial ground is exempt, since it lies on its reserved cell by rule and is placed without search (R-20, L-P13). "Not on a street" (R-25): for main, ring and quay streets, the marking test of 10 (1); for grid streets and lanes, laid after the plots, no sample strictly inside a plot farther than 1.5 m from its edge (near of 2), since a grid street's marking disc 1.5 m from a plot's edge reaches its raster points.
6. Across: max_k (r_k + r_{k+8}) ≤ 2 × r_max[kind] × ray_cap div 1000 (hamlet 60, village 99, town 198, city 302, fortress 120 m).
7. Every plan equals the rules (PL7); identity of every older table and layer (overview 5.2); same bytes at any thread count and on every platform.
8. Lanes join (L-P6): the last point q of every lane of a kit with `ring` > 0 has 4|q − p|² ≤ (w_p + 3)² for a sample p of a street part of smaller seq; every lane is at least 2 × `step_m` from first to last point.
9. Gates (L-P5): a plan with fewer gates than `gates_min_<kind>` has no free ray (8.1, with the shore test of L-P19); no two gates share a ray. Entry gates at C (rays with b_k = 0, R-30) do not count as sharing a ray.

## 25. Targets (1024 defaults; A = seeds 0–99, B = 100–199; X = 2048 seeds 0–9, reported)

| # | Target | Bound |
|---|---|---|
| PN1 | invariants 1 to 9 | hard, every world of A, B, X |
| PN2 | identity | `hash --detail` differs from 0.53.0 only in `file`, `schema`, `table meta` and the three new tables |
| PN3 | empty plans | 0 in every world of A and B |
| PN4 | size | median across of standing towns 120 to 200 m, of cities 200 to 300 m (pooled A); at least **90%** of standing towns and cities reach 60% of 2 × R_s across (L-P4, L-P11); reported: the smallest standing town and city, and anchor pairs within 300 m (9 pairs in 200 worlds at r2) |
| PN5 | seats | a seat placed in at least 99% of capitals' plans pooled; all landmarks unplaced at most 2% pooled (bounds stand, L-P11) |
| PN6 | races distinct | in every world with ≥ 3 founding races, ≥ 3 distinct kits among plans |
| PN7 | mixed | ≥ 90% of plans with ≥ 2 races of share ≥ 250 at Y_s show ≥ 2 races in districts (pooled) |
| PN8 | founder and holder | every plan with F_s ≠ W_s has kit ≠ owner_kit (by construction); count reported |
| PN9 | poorest world (floor) | every world of A and B: ≥ 1 walled plan, ≥ 1 placed seat, ≥ 1 temple or guild house plot, ≥ 3 gates in its largest plan (largest R_s, then smallest id; L-P5), and a ruin plan where a ruin exists; reported: the minimum over worlds of each |
| PN10 | terrain shows | `rays_cut_permille` median 80 to 500; ≥ 20% of plans have a cut ray; streets of weaving kits turn at least once in ≥ 50% of their main streets of ≥ 4 steps (L-P17: the bound stands; a turn on the first step counts against d_0, R-27) |
| PN11 | file | three tables ≤ 256 KB median at 1024 and ≤ 400 KB in any world; X reported |
| PN12 | time | `generate` seed 0 release: ≤ 0.53.0 + 1.5 s processor at 1024 (target 0.5 s); `PlanIndex::load` ≤ 200 ms at 1024 (PL7 recomputes) |
| PN13 | reported | field gates per plan by kind; lanes per standing town and city by kit; lanes dropped (short, blind) per kit; grid streets stopped at a river; plans emptied by spikes (expected 0) |

Calibration: at most one round (a Sonnet agent) on `area_m2`, the `r_*` fields and `max_grade` for PN4 and PN10, and on `turn_mm`, human `ring` and `spike` for PN4, PN5 and PN10; any other miss goes to the lead. As run (L-P17, at integration, the reference census on seeds 0 to 37, four sweeps; the machine was too loaded for 100 worlds a sweep): `turn_mm` 300 gave 18.8% turning streets and 0 gave 96.8%; with elf `ring` 525 and dwarf `square` 500 fixed, `turn_mm` 150, 60, 100 and 85 gave 36.6%, 68.3%, 50.9% and 56.5%. Shipped: `turn_mm` **85**, the largest tested value that reaches 55%, a margin over the bound of 50%; elf `ring` **525** (4.73 kept lanes per standing elf town and city on the sweep, bound 4); dwarf `square` **500**. Human `ring` stays 500 and `spike` 1350.

### 25.1 As measured (generator 0.54.0, reference `census` on 100 worlds a sample)

| # | A (0–99) | B (100–199) | Pooled | Verdict |
|---|---|---|---|---|
| PN1 | 0 failures | 0 | 0 | met; `check-world --tuning shipped` 0 failures on seeds 10 to 29 at 1024 and 5 to 9 at 512; X: seed 3 at 2048 meets the invariants (slow suite); the rest of X not run |
| PN2 | identity golden unchanged | | | met |
| PN3 | 0 | 0 | 0 | met |
| PN4 across, towns / cities | 142 / 280 m | 144 / 280 m | | met |
| PN4 reach 60% of 2R | 92.5% | 92.9% | | met (90%) |
| PN5 seats placed / unplaced | 99.81% / 0.36% | 99.91% / 0.20% | | met (99%, 2%) |
| PN6 | 100 of 100 worlds | 100 of 100 | | met |
| PN7 | 96.5% | 96.6% | | met (90%) |
| PN9 | 0 worlds failing | 0 | 0 | met |
| PN10 `rays_cut_permille` median | 153.5 | 156.0 | | met (80 to 500) |
| PN10 plans with a cut ray | 44.1% | 43.9% | | met (20%) |
| PN10 weaving main streets that turn | 56.0% | 54.7% | 55.4% (7,959 of 14,377) | met against the bound of 50%; B is just under the calibration aim of 55%, accepted by the lead |
| PN11 three tables, median / max | 90,112 / 135,168 bytes | 90,112 / 131,072 bytes | | met (256 KB, 400 KB); X not measured |
| PN12 | `generate` seed 0 at 1024: 26.76 s processor (0.53.0: 26.85 s), 9.98 s wall | | | met; `PlanIndex::load` 67 to 92 ms on seeds 0 to 9 at 1024 on a quiet machine (bound 200 ms) |
| PN13 plans emptied by spikes | 0 | 0 | 0 | as expected |
| PN13 elf lanes kept per standing town and city | 4.86 | 4.47 | | reported |

**Poorest world (PN9 floors)**: every world of A and B has a walled plan, a placed seat, a temple or guild house plot, at least 3 gates in its largest plan and a ruin plan where a ruin exists. The minimum of gates in the largest plan is 3 (seed 8 in A, seed 111 in B). Floor F1 (`floor_applied`) fired in no world. The per-plan floor (a town with no landmark, section 31 (a) 2) is not met and goes to P6-08b.

## 26. Worked example (shipped human kit and tuning, `turn_mm` 85; draws and heights invented, arithmetic exact)

Village s = 7, anchor (200, 300), O = (3208, 4808); population 900, kind 2 (not walled: bit 1 of 28 is 0). R0 = clamp(isqrt(900 × 8 × 1000 div 3142), 25, 46) = clamp(isqrt(2291), 25, 46) = 47 → **46**; R_s = 46 × 1000 div 1000 = 46; Rcap = 49. C = (0, 0) (dry). One road leaves east: bearing gives **k0 = 4**.

Ray k = 1: say draw mod 161 = 120, j = 40, f = clamp(1000 + 40, 100, 1080) = 1040, R1 = (46 × 1040 div 1000) div 2 × 2 = 47 div 2 × 2 = **46**. At r = 30: off(30, 1) = (rnd(11760, 1024), rnd(−28380, 1024)) = ((23520 + 1024) div 2048, (−56760 + 1024) div 2048) = (11, −28) (11.48 → 11; −27.71 → −28). Say the grade first fails at r = 32 (h(P_32) − h(P_30) = 1,100 mm > 800): **w_1 = 30**. With w_0 = 44, w_2 = 46: (44 + 46) × 1350 div 2000 = 121500 div 2000 = 60, so r_1 = min(30, 60) = **30**, V_1 = (11, −28), a cut ray. **Spike**: say w_8 = 20, w_9 = 46, w_10 = 22: (42 × 1350) div 2000 = 56700 div 2000 = 28 → 28 div 2 × 2 = 28, so **r_9 = 28** (a cut ray: 28 < R9).

**Field gate**: `gates_min_village` 2, one entry gate on ray 4. Free rays by min dist16 to ray 4: ray 12 (8) first; say W_12 is river, so rays 11 and 13 (7) remain; with r_11 = 40, r_13 = 44 the larger wins: field gate on **ray 13** (use 3, class 1, width max(2, 6 − 2) = 4, ref 0).

Main street from the road gate on ray 4, P_0 = (40, 0) (b_4 = r_4 = 40), d_0 = 12; stop = max(8, 12 div 2 + 2) = 8. Step 1: |C − P_0|² = 1600 > 24² = 576, no straight. bearing(−40, 0) = 12. Candidates: off(8, 12) = (−8, 0) → Q = (32, 0); off(8, 11) = (rnd(−7568, 1024), rnd(3136, 1024)) = ((−15136 + 1024) div 2048, (6272 + 1024) div 2048) = (−7, 3) → (33, 3); off(8, 13) → (33, −3). Progress: 1600 − 64 div 4 = 1584; Q: 1024, 1098, 1098, all valid. Say |Δh| = 400, 150, 150 mm, no river: keys 400 + 85 × 0, 150 + 85 × 1, 150 + 85 × 1 = **400, 235, 235**; the tie goes to the first in candidate order (k* − 1 = 11): **P_1 = (33, 3)**, d_1 = 11. (At r3's `turn_mm` 300 the keys were 400, 450, 450 and P_1 was (32, 0). The unit test and the golden's example line carry `400 235 235 P1 33,3`.)
Step 2: |C − P_1|² = 1089 + 9 = 1098 > 576, no straight. bearing(−33, −3) = 12 (k 12: 33,792; k 13: 31,218 + 1,176 = 32,394; k 11: 31,218 − 1,176 = 30,042). Candidates (25, 3), (26, 6), (26, 0); progress 1098 − 16 = 1082; |C − Q|² = 634, 712, 676, all valid. Turns against d_1 = 11: 1, 0, 2. Say |Δh| = 100, 200, 300 mm: keys 185, 200, 470: **P_2 = (25, 3)**, d_2 = 12.
Step 3: |C − P_2|² = 634 > 576. bearing(−25, −3) = 12 (25,600 against 24,826 for k 13 and 22,474 for k 11). Candidates (17, 3), (18, 6), (18, 0); progress 618; 298, 360, 324, all valid. Say |Δh| = 100 mm each: keys 100, 185, 185: **P_3 = (17, 3)**. Then |C − P_3|² = 298 ≤ 576 and the line to C has no open water: **straight**, and the street is (40, 0), (33, 3), (25, 3), (17, 3), (0, 0). (Steps 2 and 3 use invented heights; only step 1 is pinned by the tests.)

**Lane** (n = 1, R_s 46 ≥ `ring_min_m` 30, so a ring at (b_k × 500 div 1000) div 2 × 2): ray 6 (i = 2, no gate), b_6 = 44: r0 = ((44 − 3 − 4) div 2) × 2 = 36; the ring vertex on ray 6 is at 22, so the lane meets the ring about 13 to 16 m in, less than 2 × 8 = 16 m: **dropped**. In a town (b_k ≈ 88) the same lane starts at 80 and meets the ring near 44: kept.

Sectors (n = 4, w = 4, a_j = 4, 8, 12, 0): shares human 610, elf 390: q = 2440, 1560; base 2, 1; one left, remainders 440, 560 → elf. Human sectors j = 0, 1 (rays 4–8, 8–12), elf j = 2, 3. Sector 0 holds the entry gate on ray 4: use 3 craft; sector 1 homes (2); elf sectors homes (the field gate on ray 13 makes no craft quarter).

Blob of a gate with points (−3, 5), (4, 5): `02 05 0A 0E 00` (n = 2; zigzag −3 = 5, 5 = 10; Δ = (7, 0) → 14, 0).

## 27. Tests

### 27.1 CTest entries (new only)

| Entry | Content |
|---|---|
| `worldgen-tests-plans` | `derive_plans_p608_test.cpp`: data, `plan_kits_races`, `plans_order`, schema 30 refusal of 29, the 78 meta keys, PL0 to PL7 on corrupt copies (exact messages, first error), report v13, `render --plan` with roads |
| `worldgen-tests-plans-unit` | `derive_plans_p608_unit_test.cpp`: rnd and off at negative and half values; bearing ties; dist16; the near test (each of its three cases at 1.5 m); bilinear height at fx, fy ∈ {0, 8, 15}; river test at the segment ends, inside, L2 = 0, hw 32 m from a cell three away, class 0 read as 1; the build ring (walled, unwalled, `above` 300); below on a plot across the court's edge; separation at D = 16; centre search; ray stops (water, grade, neighbour, map edge); spikes (one pass from walked values, rounding to even, `spike` 0 off, a plan emptied); inside test on a degenerate triangle; wall runs (no wet, one wet, all wet, a skipped zero segment); field gates (no gate yet, the max-min key, ties by r_k then k, rays run out, a wet W_k); street walk (turn cost, river cost, the straight rule with and without open water on the line, weave tie, no valid candidate, step cap, no square); ring; grid runs (j = 0 bridged, j ≠ 0 stopped at a river, `grid_river_stop` 0); bridges; lanes (every n-th from the axis, gate rays skipped, start rejected, meeting the ring, meeting a main street, warren blind at the core, a ring kit's blind lane dropped, the length rule, a bank stop, a plot in the way); slots, the wide search, the seat fallback with and without a placed square; sector largest remainder (ties, repeat); decay bands; floor F1 (none qualifies, a tie); the 26 example with injected draws; blob round trips and non-canonical varints |
| `worldgen-tests-plans-golden` | `derive_plans_p608_golden_test.cpp` |
| `worldgen-tests-plans-property-a` | `derive_plans_p608_property_a_test.cpp`: shipped seeds 0 to 4 at 512 meet invariants 1 to 9 with an independent overlap and wetness scan (tolerances as 24); seed 0 is the same at 1 and 4 threads |
| `worldgen-tests-plans-property-b` | `derive_plans_p608_property_b_test.cpp`: shipped seeds 5 to 9 at 512 and the fixtures of 27.4 likewise; seed 5 at 1 and 4 threads |
| `worldgen-tests-slow-plans` | suite `plans-slow` of the golden file (label `slow`): shipped seeds 0 and 1 at 1024 are the golden's; seed 3 at 2048 meets the invariants of 24. About 106 s since the test helper's integer square root was made a binary search (commit b7ef7d6f); before, the 2048 case alone took 65 minutes and the entry passed its timeout |
| `worldgen-cli-tests-plans` | `cli_plans_test.cpp`: `--until rock` and the full run, report v13 with and without `[plans]`, `render --plan`, `--plans` |

Registered as `SHARD plans`, `plans-unit`, `plans-golden`, `plans-property-a`, `plans-property-b` and `SLOW slow-plans` in `worldgen/tests/CMakeLists.txt`, and `SHARD plans` in `tools/worldgen-cli/tests/CMakeLists.txt`.

Adapter `worldgen/tests/derive/p6_08_api.hpp` (switch `UNMAPPED_P608A_API` on) with `p6_08_api_impl.hpp`; checks `p6_08_checks.hpp` (a port of the reference's invariant scan: r_k recovered from even points only, since r_k is always even; open water beyond `X > 16 n` as the reference's map test); helpers `p6_08_property_common.hpp`. The adapter's data messages run both the loader and `check_history_data` and strip the check wrapper before comparing with the text of 14.

### 27.2 Reference

`worldgen/tests/reference/p6_08_plans_reference.py` recomputes from a world file and this text alone: every plan, part and blob, the kit rows, the meta keys and the `[plans]` lines. Commands `golden [--check]`, `identity`, `vectors` (D16, off, bearing, dist16, near, heights, river tests, spikes, field gates and the 26 example), `fixtures`, `check-world <db> [--tuning small|crowd|nowall|ferry|r2|shipped|DIR]`, `census` (PN3 to PN13), `dump <db> <settlement>`, `draw`, `selfcheck`.

### 27.3 Golden files

`worldgen/tests/golden/p6-08-plans.txt`: vectors, the hand grids, reader lines, `[plans]` lines and table hashes of `plans-small` seeds 0 to 4 at 512, `plans-r2` seed 0 at 512 and shipped 0 and 1 at 1024. `p6-08-identity.txt`: every table and layer of 0.53.0 but `meta`, and both history reports, of shipped 0 and 1 at 1024; it must not move. Older goldens by L-M1 only (version, schema, report header, `table meta` and the three new tables; the references gained `STAMP_054`): `p3-01-data.txt`, `p3-07-report.txt`, `p4-01-timeline.txt`, `p4-04-markers.txt`, `p4-05-browser.txt`, `p6-02-roads.txt`, `p6-04a-prizes.txt`, `p6-06a-ferries.txt`, `p6-07-hooks.txt`, `p6-07a-rock.txt`, `p6-07b-floor.txt`.

### 27.4 Fixtures

`worldgen/tests/data/plans/`: `plans-small` (shipped); `plans-crowd` (`gap_m` 2, `r_min_*` raised so neighbours bind); `plans-nowall` (every `walled` 0, so floor F1 fires); `plans-ferry` on the ferry data root (a landing stage); **`plans-r2`** (every field new in r3 at 0: `gates_min_*`, `river_step_mm`, `turn_mm`, `straight_m`, `spike`, `grid_river_stop`, `landmark_search`, every kit `lanes`, and human `ring` 0), whose plans equal the r2 rules with the readings R-1 to R-23, so r2 golden lines carry over to it, except for kits with a grid: L-P15 lays the grid after the landmarks whatever the new fields say, so orc plans differ (R-24); hand grids (`worldgen/tests/data/plans/grids.txt`, among them grid 13 `elf_ring` worked for ring 525 and grid 25 `field_gate_shore` for L-P19) for 6 to 12, among them a field gate, a lane meeting a ring, a warren lane, a grid street at a river, a spike and a wide-search seat.

### 27.5 Hash cases

No case is added if validation finds, across the 23 cases, a standing capital with a seat, a ruin plan, a mixed plan, a two-kit plan, a walled plan, a bridge, a quay, a field gate and a lane (overview 5.6); a missing witness adds one case. As built no case was added; the 23 cases are identical across the five Linux presets (6 files each) and `expect` passes on each.

# Part 6. Proposals, open points, questions

## 28. Proposals entry (for the lead to file, "P6-08 Settlement plans")

Settlement plans are three tables (schema 30): `plan_kit` (an echo of the new data kind `plan_kit`, one kit per race), `site_plan` (one row per settlement that ever stood, at its last standing year) and `plan_part` (outlines in integer metres from the anchor cell, as varint blobs), written by the derivation stage `plans` after `rock`. One grammar with six kits: a footprint of 16 rays stopped by open water, a neighbour's half and steep ground, with spikes trimmed; walls by the owner's kit; gates on P6-03 roads and harbours, and field gates up to a minimum per kind; main streets that weave with the ground, keep off rivers and run straight into the centre; ring, grid streets and lanes by kit (grid streets stop at rivers but the two through the centre); bridges over rivers; the founder's old town, residents' quarters by share and use; landmark plots for seat, temples, guild houses, order houses, library and burial ground; quays and ferry landings; clearing, stone from `RockIndex` and decay classes. Against the overview's sketch, `site_plan` gains `owner_kit`, `year`, `cx`, `cy`, `radius`, `axis`, `walled`, `ruin`, `stone` and `layout_seed`, and `plan_part` gains `race`, `width` and `ref`. Readings: P-1 the footprint is the claim and the surface polygon the built area of a mostly underground kit; P-2 rivers run through towns (bridges), lakes and the sea stop them; P-3 a seat stands at a realm's end capital, and at a ruined capital; P-4 stone is the anchor district's rock type. Accepted as they are (L-P13): an owner's walls round a town of unwalled founders, an elven burial ground on the wall line, a gap in the wall where a river passes (a water gate).

As built (generator 0.54.0, schema 30, world report v13, 170 streams; no history byte and no older table or layer changes but `meta`): the lead's rulings L-P1 to L-P20 hold. Field gates fill each kind's minimum of gates, never onto a shore (L-P5, L-P19); lanes fill the space between the main streets and join a street, or end blind in a goblin warren (L-P6); grid streets stop at rivers but the two through the centre, and the grid is laid after the landmarks (L-P7, L-P15); main streets pay for turns and river steps and run straight within 24 m of the centre (L-P8); spikes are trimmed with a guard against slivers (L-P9, L-P16); landmarks search widely before they give up (L-P10); `render --plan` draws the recorded roads under the plan (L-P12, L-P18) and each landmark in its own colour (L-P20). Calibrated: `turn_mm` 85, elf `ring` 525, dwarf `square` 500. Measured on 200 default worlds: no empty plan, no invariant failure, seats in 99.8% and 99.9% of capitals' plans, turning main streets 55.4% pooled (B 54.7%, accepted against the bound of 50%), the three tables 90,112 bytes median, no measurable processor time. Paul's answers of 2026-12-17 (section 30) and the follow-up P6-08b richer race kits before P6-09 are accepted. P6-08b leads with three rules decided by Paul and the lead on 2026-12-18: every landmark plot fronts a street or the square, with seat, temples and guild houses on a main street or the square; a floor for plain towns (every town and city has a square and a few civic plots); dwarf halls below drawn as outlines linked to the gate by tunnels, and ruins drawn as ruins (31 (a)).

## 29. Open points for the lead (each with a recommendation; all accepted, outcomes in brackets)

As built: 1 split accepted (P6-08b, 31 (a)); 2 the kit table built; 3 PL7 runs in `PlanIndex::load` (67 to 92 ms at 1024); 5 old capitals get no seat, the "old seat" plot goes to P6-08b; 8 the calibration moved elf `ring` and dwarf `square`, not human `ring` or `slot_2`, and PN5 is met.

1. **Split.** Frame here, P6-08b for house lots and per-race detail. Recommend: yes; P6-08b changes `plan_part` rows only.
2. **Kit echo as a table** in place of about 210 meta keys. Recommend the table (precedent `guild_kind`, `quest_template`).
3. **PL7 recomputes every plan** in `PlanIndex::load` (as RK5, RK6). Recommend yes; budget 200 ms; if slow, PL7 runs in `check-world` and tests only, a lead ruling.
4. **River half-widths.** Settled by L-P3: taken from the 3D view's table.
5. **Old capitals.** A standing town that was an ended realm's capital gets no seat (P-3). Recommend accepting; an "old seat" plot can come with P6-08b.
6. **Landmark sites' own cells.** Temples, guild houses and order seats keep their map cells; their plots are placed by slots. Recommend: P6-09's site plans key off the plot (ref), not the cell; say so in P6-09's spec.
7. **Viewer threshold** zoom 6. Recommend validating on the review images; adjust in the viewer only.
8. **(r3) Human ring and lanes against PN5.** Lanes now avoid plots (9.4), but the human ring at 500 runs near the slot at 450 permille; if PN5 misses, the calibration round may move human `ring` (or the lead may move `slot_2`). Recommend: calibrate, not a new rule.

## 30. Questions for Paul

1. **Rivers through towns**: towns span a river with bridges (built here) rather than keep to one bank. Recommend: span.
2. **Six forms** (14, the closing paragraph): approve them as the frame's distinct layouts, with detail in P6-08b. Recommend: approve.
3. **Dwarves**: 30% of the claim above ground as a walled gate court, the rest stored as "below" districts; halls and tunnels in P6-08b or P6-09. Recommend: yes.
4. **Faeries keep their trees** (no clearing inside, thin ring 16 m), unlike every other people. Recommend: yes, it reads as "within living trees".
5. **Split** P6-08b richer race kits (house lots, terraces, warrens, trunk rings, wall towers) as its own stage before P6-09. Recommend: yes.

**Answered by Paul, 2026-12-17:** 1 "Definitely let is span organically if possible"; 2 "I think so yes"; 3 "sounds reasonable, could also just be all underground but the gate itself"; 4 "agreed". Item 5 is the lead's: accepted. No rule of this spec changes. For P6-08b: a dwarven hold in steep ground shows only its gate; and river towns are looked at in the review images for how natural the crossing reads (both banks built, streets that lead to the bridge). Also for P6-08b (Paul, 2026-12-17): the faerie veil, a distance per plan within which a living faerie town becomes visible (proposals "The faerie veil"; a fallen faerie town loses its veil, and welcome visitors see it from farther). On the first pictures Paul wrote "this seems like a good start".

## 31. Open after this stage

### (a) For P6-08b richer race kits

Led by three rules decided by Paul and the lead on 2026-12-18 (Paul: "roads can't go through buildings and important buildings shouldn't be back away from the roads"):

1. **Landmarks on streets.** Every landmark plot fronts a street or the square; the seat, temples and guild houses stand on a main street or the square. Measured by the world critic on seeds 0 to 11 at 1024 (331 plots of uses 11 to 15): 0 plots crossed by a street, 145 of 331 (44%) touching no street or square, dwarf 34 of 39 (87%), goblin 76 of 141 (54%), orc 0 of 17. The critic suggests a meta counter of unreached landmarks.
2. **A floor for plain towns.** Every town and city has a square and a few civic plots even with no seat, temple or guild. Measured (same sample): 410 of 495 standing towns (83%) and 28 of 35 standing cities (80%) have no landmark; 759 of 1,358 plans have no square.
3. **Dwarf halls and ruins drawn.** Dwarf halls below drawn as outlines and linked to the gate by tunnels (the hatched "below" claim reads as nothing today, critic F3); ruins drawn as ruins (a ruin of decay 1 or 4 draws like a standing town, critic F5).

Then the kit items already listed: house lots along street frontage; elven contour terraces; dwarven halls, and gate-only holds in steep ground (Paul, 30); goblin warren tunnels; faerie trunk rings; orc wall towers; an "old seat" plot for an ended realm's capital (29 item 5); faerie veil data per plan for living faerie-held towns; orc main streets that cut diagonally against the grid; the goblin spoked wheel with no ring; centres that give a sliver footprint (237 of 1,358 plans under half the nominal disc, 13 under a quarter); the elf field gate onto a shore (L-P19 tests 16 m; the critic suggests 32 m); more landmark kinds in human and orc cities. Also from the critic: elf and faerie villages, and goblin and elf villages, read alike; a quay lead that tangles into the ring at the water; an orc owner of a human-founded plan does not show.

Audit advisories: **A1** run `plans_order` and `plans_values` on the meta tuning in `plans_tuning_from_meta` (or at the start of PL6), so a hand-edited world with `r_min` above `r_max` gives `meta differs` instead of undefined behaviour in `std::clamp`; **A2** `split_runs` returns the points unchanged for a closed ring of fewer than two samples (no caller reaches it today); **A4** read E from one place in the stage and in `PlanIndex::load`.

### (b) For P6-10

- Audit **A3** (tie the lane bucket size to the `street` maximum with a `static_assert` or comment), **A5** (a future open line with repeated end points must be checked against the reference), **A6** (recorded only).
- The markers reference `p4_markers_reference.py` defaults to `--version 0.28.0`; only `--version 0.54.0` reproduces the golden.
- `gdext/README.md` does not list the checks U0 to U3.
- The calibration used 38 worlds a sweep, not 100.
- At 2048 only seed 3 was checked (invariants, slow suite); PN1 and PN11 for X are not measured.

### (c) For the 3D track

Section 23 stands.

## Revision notes

- r1 (2026-12-17): first text.
- r2 (2026-12-17): lead rulings. L-P1: gates, streets, ring, grid and square lie within the build ring (8), since r1 let grid streets and plots cross the town's own wall. L-P2: a people with `above` < 1000 walls its surface court, not its claim; plots outside the court are halls below. L-P3: river half widths are the 3D view's (up to 32 m), with the search widened to 7 × 7 cells. L-P4: a floor on the size of towns and cities (PN4). Section 29 accepted as recommended; items 1 and 5 wait for Paul's answers of section 30 and can change later without touching the frame.
- r4 (2026-12-18): **as built**, merged with generator 0.54.0. No rule of the generator changes; where the text and the code disagreed the code won. Changes:
  - Status line (as built, merged with 0.54.0); 0 points to section 31.
  - **Calibrated values**: `turn_mm` 85 (15; was 300), elf `ring` 525 (14; was 650), dwarf `square` 500 (14; was 1000); the calibration as run in 25.
  - **Corrections where the code won**: (1) 21, roads in `render --plan` are drawn across the whole box, inside the footprint too, under the plan's fills (L-P18; r3 still said "only outside the footprint"), and only segments with neither cell open water; (2) 9.4, the lane scan is one pass in sample order, a meeting or (for a warren) the core ending the lane at the first sample that shows either (integration reading R-28 over impl note 20); (3) 8, wall runs on the closed ring take positions mod the ring's sample count, so a vertex on the closing sample counts at position 0 and each of the 16 vertices counts once (the integration fix for seed 4 at 1024, plan 47); (4) 17, `plan_text` takes no name table, and the API as built (`has_plans`, `map_size`, `kind`, `across`, `race_key`, `kits`, `counters`, `stats`, `plan_ruin_word`, `plan_plot_holds`, `plans_section`, `plan_box`, `render_plan` with and without roads, `draw_plan_outlines`, the colour and legend functions, `PlansStats`); (5) 26, the worked example recomputed at `turn_mm` 85 (keys 400, 235, 235, P_1 = (33, 3), as the unit test and the golden carry; steps 2 and 3 rewritten).
  - **Readings written in**: unknown civilization ids read as 0 (2); thread blocks (3); n = 0 blob (4); gates counted against the minimum include entry gates (8.1); R-30 entry gates at C (8.2, invariant 9); R-26 laid streets are street parts, not bridges, R-28 no straight finish into a square, a lane reaching C (9.4); `plan_kit_values`, `plans_values`, `plan_kits_races` placement, R-29 (14, 15); PL5 refs of 0 on main streets and field gates; PL6 unreadable kit row and the meta range-only check (18); audit A3 and A4 (19); plot legend rows (21); U1 hover resolution, key list, check world seed 90 for U0 to U3 (22); R-25 (invariant 5); R-27 and L-P17 (PN10); R-24 and the hand grids (27.4).
  - 25.1 new: the targets as measured on 0.54.0 (A, B, pooled where given; PN10 pooled 55.4%, B 54.7%, accepted by the lead against the bound of 50%; PN12; the poorest-world floors).
  - 27: CTest entries as registered (`-plans-property-a` and `-b` split by seeds); `worldgen-tests-slow-plans` about 106 s after the helper's integer square root became a binary search (commit b7ef7d6f); adapter files; the older goldens moved by L-M1; no hash case added.
  - 28 brought to as built; 29 outcomes; 30 the faerie veil details; **31 new**, "Open after this stage": (a) P6-08b, led by the three rules of 2026-12-18 (landmarks on streets, a floor for plain towns, dwarf halls and ruins drawn), the kit items and audit A1, A2, A4; (b) P6-10: audit A3, A5, A6, the markers reference's default version and other leftovers; (c) the 3D track: 23 stands.
- r3c (2026-12-18): **L-P20** plot colours by use in `render --plan`, the viewer and both legends (21; drawing only, no world byte).
- r3b (2026-12-17): lead rulings from the r3 pictures and census. **L-P16** spike guard (7.3). **L-P18** `render --plan` draws the recorded roads and trails in force across the whole box, under the plan's fills and above the background (21), so a road is seen to reach its gate. **L-P19** a field gate's ray must have dry land 16 m beyond the build ring (8.1). **L-P17** PN10's turning bound stands; calibration round at integration: `turn_mm` (300 gave 19 to 25% turning streets), elf `ring` (650 leaves no room for lanes), dwarf `square` (fills the gate court). PN12's load bound is measured on a quiet machine. Readings R-24 to R-30 of the tests notes are accepted (R-30: an entry gate on a ray with b_k = 0 lies at C). Engineer's API addition `PlansStats` accepted (17). Noted for P6-08b: orc main streets cut diagonally through the grid, the goblin wheel, centres that give a sliver.
- r3a (2026-12-17): lead ruling **L-P15**, from the engineer's pictures (an orc grid left no free slot for a seat): the grid is laid after the landmarks and its streets stop at plots (5.5, 9.2, 10). With `grid` 0 nothing changes. Unit test: a grid run cut by a plot.
- r3 (2026-12-17): the lead's rulings L-P5 to L-P14, from the test writer's census and the pictures. For the engineer and the test writer, who built r2: **sections changed** 0, 2 (cross, dist16, near, R-12 founders), 4 (estimate), 5.3 (counter `plans.floor_applied`), 5.4 (R-13), 5.5 (new: order within a plan), 6 (R-11), 7.1 (empty row values), 7.2 (R-2 to R-4), 7.3 (spikes, rays cut after spikes), 7.4 (core polygon named), 8 (index of a vertex, R-6, water gate), **8.1 field gates (new)**, 8.2 (gate parts, use 3), 9.1 (turn and river cost, straight rule, quay leads per harbour), 9.2 (grid at rivers), 9.3 (R-14, lanes skip it), **9.4 lanes (new)**, 10 (lanes marked), 11.1 (square test named), 11.2 (R-15, R-16, entry gates in keys, the three search stages), 12 (entry gates only, R-19), 13 (parts order with lanes, R-17, R-18), 14 (`lanes`, human `ring` 500, 33 fields), 15 (11 new fields, 74 fields, R-10), 16 (`plan_kit.lanes`, codes, refs, 78 keys), 17 (use words), 18 (PL5, PL6 with R-23), 19, 20 (`field_gates`, `lanes`, `floor_applied`), 21 (roads, L-P12), 23, 24 (tolerances R-21, R-22; R-20; invariants 8 and 9), 25 (PN4 at 90%, PN9 largest plan, PN13), 26, 27, 28, 29 item 8. With every new field 0 (fixture `plans-r2`) the plans are r2's.
  Choices where a ruling left a detail open: field gates with no gate yet go to the ray nearest the axis (8.1); lanes are counted by ray offset from the axis (i mod n = 0), not by rank among gateless rays, so a gate does not shift the others; a lane starts at b_k − `wall_m` − w; "two steps" is a straight distance of 2 × `step_m`; the first step's turn is measured against the inward ray (d_0 = k + 8); a river cost applies only where Q itself is river; "no knot at the square" is met by the straight rule, with no further rule; the wide search and the seat on the square's slot share the switch `landmark_search`; grid river stops have the switch `grid_river_stop`; field gates make no craft quarter and do not count in the guild and order keys (entry gates only); roads in `render --plan` use the entry kinds 1 to 3.
  Rulings changed or flagged: **L-P6** (1) lanes are laid after the landmarks and avoid plots, since every slot sits on a ray and lanes on 14 of 16 human rays would block nearly every slot (PN5); (2) a lane ends where it meets any laid street, ring or not, within a catch margin of 3 m, so it cannot slip through a street; (3) "except for goblins" is a kit property: a kit with `ring` 0 is a warren whose lanes may end blind at the core, while a ring kit's lane that meets no street is dropped, so invariant 8 holds by construction; (4) lanes never touch a river (every sample dry), so they have no bridges and skip 9.3. **L-P9** spikes can, in principle, empty a plan whose only long ray stands between two zero rays (PN13 reports it; PN3 stays 0). **L-P8** may lower PN10's share of turning streets; `turn_mm` is in the calibration round. R-12 is extended to a settlement with no founder and no owner (first share race, else the smallest race id with a kit; not seen in any world).
