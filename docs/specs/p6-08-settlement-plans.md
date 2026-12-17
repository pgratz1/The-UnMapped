# P6-08 Settlement plans

Status: **r2, approved by the lead, 2026-12-17**, with the recommendations of section 29 and the rulings L-P1 to L-P4 (revision notes); and Paul's answers of 2026-12-17 (section 30). Baseline: generator 0.53.0 (P6-07a), schema 29, world report v12, history report v23, 168 streams, 23 `world-hashes.sh` cases. This stage is generator **0.54.0**, schema **30** (three tables), world report **v13**, history report v23 unchanged, **170** streams. It changes no history byte and no row of any table or layer that exists at 0.53.0 except `meta` (overview 5.2).

Read: P6-00 (3.1 rows P6-08, P6-08a, P6-09; 4 items 35, 36; 5; 6); design 7 ("Style of built places", "Cities and villages"), line 485 (plan units), "Seats" (section 9); proposals "Both digests applied ..." (footprints), "References for town and dungeon layout"; P6-03 (road chains, `RoadIndex`), P6-06a (ferry landings), P6-04 (sites, burial grounds), P6-07a (`RockIndex`); the layout research notes of 2026-12-17 (methods only; no source code read; TownGeneratorOS GPL-3.0 and MapGenerator LGPL/GPL are not read as code).

## 0. Scope and split

This stage is **the frame**: footprint, walls, gates, main streets, ring and grid streets, bridges, districts by people and use, landmark plots, quays and landing stages, the clearing, building stone and decay classes, for every settlement that ever stood, with six race kits as **parameters of one grammar** (14). That grammar already gives six forms that cannot be mistaken for one another in plan (round walled spokes, a square palisaded grid, hedged ring lanes, a small unwalled tree ring, a sprawling earth-banked warren, a small gate court over a wide hold below).

**Proposed follow-up P6-08b, richer race kits** (before P6-09): house lots along street frontage, elven contour terraces, dwarven hall and tunnel layout below, goblin warren tunnels, faerie trunk positions, orc wall towers, as new part kinds and kit fields. It changes `plan_part` rows only. The frame stores everything that must agree between machines; P6-08b refines.

Not here: buildings, interiors, clutter (runtime, from the plan and `layout_seed`); plans of sites outside towns (P6-09); creatures (P6-08a).

# Part 1. Rules

## 1. Purpose

Every settlement that ever stood gets one row in **`site_plan`** and its parts in **`plan_part`**: outlines as polygons and polylines in integer plan units of one metre from the anchor cell. The plan follows the land (rays stop at water, at a neighbour's half and at steep ground; streets weave with the ground), its people (founder's old town, residents' quarters, owner's walls), its history (seat, temples, guild houses, order houses, library, burial ground, harbour; a ruin keeps the plan of its last standing year with a decay class). A kit echo table **`plan_kit`** stores the kit data the plans were made from.

## 2. Terms and inputs

- N the map size; cell (x, y), y southward, 16 m. **Map metres** (X, Y), 0 ≤ X, Y ≤ 16N − 1, as P6-07a 2. The **anchor** of settlement s is its cell (x_s, y_s); **O_s** = (16x_s + 8, 16y_s + 8). **Plan units**: (u, v) = (X − O_x, Y − O_y), metres.
- `div`, `mod`: floor division and non-negative remainder, also for negative numerators. **rnd(a, n)** = (2a + n) div (2n) for n > 0 (round half up). `isqrt` the integer square root (floor). |P|² = P_x² + P_y².
- **D16**: 16 directions, k = 0 north (−y), clockwise; unit vectors × 1024:

| k | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| dx | 0 | 392 | 724 | 946 | 1024 | 946 | 724 | 392 | 0 | −392 | −724 | −946 | −1024 | −946 | −724 | −392 |
| dy | −1024 | −946 | −724 | −392 | 0 | 392 | 724 | 946 | 1024 | 946 | 724 | 392 | 0 | −392 | −724 | −946 |

  **off(r, k)** = (rnd(r × dx_k, 1024), rnd(r × dy_k, 1024)). Indices k are taken mod 16. **bearing(V)** for a vector V ≠ 0 = the k maximising V_x dx_k + V_y dy_k, ties to the smaller k.
- **E** the history's end year (P6-05 L-K3). s **ever stood**: `founded_year` ≤ E and (`ruined_year` NULL or `founded_year` < `ruined_year`). The **plan year** Y_s = E when s stands at E, else `ruined_year` − 1.
- At Y_s: **kind** and **population** = the settlement row's for a standing s; for a ruin, the `settlement_census` row of s with the largest `year` < `ruined_year` (none: the settlement row's kind and population). **Owner** = `owner_civ` of that row (standing: the settlement row). **Founder race** F_s = `race` of `founder_civ`; **owner race** W_s = `race` of the owner, F_s when the owner is 0. **Shares**: for each race r, the `settlement_race` row of (s, r) with the largest `year` ≤ Y_s; races with share > 0, ordered by share descending then race id. None: {W_s: 1000}.
- A site (either table) is **in force** at Y when `origin_year` ≤ Y and (`ended_year` NULL or Y < `ended_year`); derived sites have no end.
- Layers read: `elevation`, `water` (0 land, 1 river, 2 lake, 3 ocean), `river` (class 1 to 15), `flow_dir`, `rock_district`. Readers: `HistoryView`/digest tables, `RoadIndex`, `SiteIndex`, `RockIndex`. Keys: `K_shape = stream_key(seed, "derive.plans.shape")` (stream **169**), `K_lay = stream_key(seed, "derive.plans.layout")` (**170**). Draws are `draw(K, a, b, c, d)` of P3-02 4.1; no `Rng`.

## 3. Place in the pipeline

- Stage **`plans`**, after `rock`, the last stage, in `meta.stages`. `generate --until rock` skips it. It runs only when `history`, `routes`, `sites` and `rock` ran in the same run. Without it the three tables are empty.
- Code: `worldgen/src/derive/plans.cpp` (stage, order), `plans_ground.cpp` (6), `plans_frame.cpp` (7 to 9), `plans_parts.cpp` (10 to 12), `plan_checks.cpp`, `plans_draw.cpp`; public `worldgen/derive/plans.hpp`, `worldgen/stages/plans.hpp`; reader `worldgen/inspect/plan_index.hpp` (`src/inspect/plan_index.cpp`); report `src/inspect/plans_report.cpp`. Tuning: kind `derive`, id **`plans`** (`game/data/derive/plans.toml`, 15); data kind **`plan_kit`** (`game/data/plan_kits/<race key>.toml`, 14). Both enter `content_hash`.
- Plans are independent given the pre-pass (5): an implementation may build them on the run's threads; rows are written in id order and no output depends on the thread count.

## 4. Storage (decision)

Plans could be rebuilt by every reader from the rules, but the 3D track, the viewer and P6-09 would each need the whole grammar, and a reader in another language would need it too. **Decision: store outlines.** Points are a blob per part: varint count n, then (u_0, v_0) zigzag LEB128, then n − 1 deltas zigzag LEB128 (zigzag(a) = 2a for a ≥ 0, −2a − 1 otherwise; minimal LEB128 as P6-03 13.2). A typical step is 8 m, one byte per coordinate. Estimate: about 25 parts and 1.2 KB per plan, **about 120 KB at 1024 (1.8% of a 6.8 MB world)**, bound 256 KB (PN11). The kit echo (6 rows) is under 1 KB.

## 5. Pre-pass (all settlements, ascending id)

1. S = the settlements that ever stood, ascending id. Plan id = rank in S (1, 2, ...).
2. Nominal radius: `R0 = clamp(isqrt(population × area_m2 × 1000 div 3142), r_min[kind], r_max[kind])`, **R_s** = R0 × `size`(kit F_s) div 1000 (kit fields 14, tuning 15). **Rcap_s** = R_s × `ray_cap` div 1000.
3. **Walled**: walled_s = `wall_kind`(W_s) > 0 and bit (kind − 1) of `walled`(W_s) is set. **Floor F1** (`floor_walled` = 1): if no s in S is walled, the s standing at E with `wall_kind`(W_s) > 0 and the largest (R_s, then smallest id) is walled; `plans.floor_walled` = 1, else 0. None qualifies: no change.
4. **Reserved cells** of s: the cell of every site of `site` or `derived_site` whose `settlement` ≠ s, except kind 11 battlefields; also the cell of the first tomb of s's burial ground (P6-04 6.5) when it exists.

## 6. Ground at sub-cell points

- **cellval(L, X, Y)** = layer L at the cell (clamp(X div 16, 0, N − 1), clamp(Y div 16, 0, N − 1)).
- **Height** h(X, Y), mm: x0 = (X − 8) div 16, fx = (X − 8) mod 16, likewise y0, fy; H_ij = `height_mm`(elevation at (clamp(x0 + i), clamp(y0 + j))) for i, j ∈ {0, 1};
  `h = (H00(16−fx)(16−fy) + H10 fx(16−fy) + H01(16−fx) fy + H11 fx fy) div 256`.
- **Open water**: cellval(water, X, Y) ∈ {2, 3}, or (X, Y) outside the map.
- **River** (L-P3): some cell c with water 1 among the 7 × 7 cells around (X div 16, Y div 16) has its **channel** within reach (a channel of a farther cell is at least 40 m away, more than the largest hw): A = centre of c, B = centre of its downstream neighbour by `flow_dir` (B = A when `flow_dir` is 8 or the neighbour is off the map), hw = `river_hw_<min(class, 11)>` mm, half the 3D view's stream width at the upper end of the class (`v3d-12-water.md` 3.3), so a stream drawn there is never wider than the river here. With P = (X, Y), L2 = |B − A|², t = (P − A)·(B − A): d2m = |P − A|² × L2 when t ≤ 0, |P − B|² × L2 when t ≥ L2, else ((P − A) × (B − A))² (cross product); P is river when d2m × 10⁶ ≤ hw² × L2 (L2 = 0: |P − A|² × 10⁶ ≤ hw²).
- **Wet** = open water or river. **Dry** = not wet.
- **Separation**: P is **allowed for s** when, for every other t in S with D_st = isqrt(|O_s − O_t|²) < 2 × (Rcap_s + 48) + `gap_m` (other t cannot bind: f ≥ D² − 2Dd), `f = |P − O_t|² − |P − O_s|² ≥ gap_m × D_st`. Two plans' allowed sets are disjoint with a strip of at least `gap_m` metres between them.

## 7. Centre, axis, footprint

### 7.1 Centre C

Candidates in order: (0, 0), then off(r, k) for r = 4, 8, ..., 48 and, for each r, k = 0..15. C = the first candidate P (plan units; map point O_s + P) that is dry, inside the map and allowed for s. None: the plan is **empty** (a row with no parts; `plans.empty` counts it; target 0).

### 7.2 Entries and axis

Entries at Y_s, each with a ray:
- **Roads**: rows of `RoadIndex::of_settlement(s)` of kinds 1 to 3 in force at Y_s (P6-03 10), oriented so that the chain starts at s. Exit point X_e = the centre of the first chain cell c_j (j ≥ 1) with |centre(c_j) − (O_s + C)|² ≥ (Rcap_s + 16)², else the last cell's centre. Ray = bearing(X_e − (O_s + C)); class = the row's `width` (1 trail, 2 road); ref = row id.
- **Harbours**: sites of kind 10 with `settlement` s in force at Y_s; Q = the quay cell's centre; ray = bearing(Q − (O_s + C)) (Q = centre: ray 0); class 2; ref = site id.

Entries with the same ray merge into one **gate**: class = the largest, ref = the smallest road id, else the smallest site id. Gates ascending by ray. **Axis** k0 = the ray of the entry with the largest class, then the smallest road id, then the smallest site id; 0 without entries.

### 7.3 Rays

For k = 0..15 (founder kit F = kit of F_s):
```
j_k   = (draw(K_shape, s, k, 0, 0) mod (2 × jitter + 1)) − jitter
f_k   = clamp(ray[(k − k0) mod 16] + j_k, 100, ray_cap)
Rk    = (R_s × f_k div 1000) div 2 × 2
```
Walk r = 2, 4, ..., Rk with P_r = C + off(r, k), P_0 = C. **r_k** = the largest r such that every P_r' (2 ≤ r' ≤ r) is inside the map, not open water, allowed for s, and |h(P_r') − h(P_{r'−2})| ≤ 2 × `max_grade`(F) (mm per 2 m); 0 when P_2 fails. Rivers do not stop a ray. **V_k** = C + off(r_k, k). A ray **cut** is one with r_k < Rk; meta `plans.rays_cut` counts them over all plans (PN10).

### 7.4 Footprint and inside test

Footprint polygon (V_0, ..., V_15). **inside(P)**: some k with a2 = cross(V_k − C, V_{k+1} − C) ≠ 0 such that the three values cross(V_k − C, P − C), cross(V_{k+1} − V_k, P − V_k), cross(C − V_{k+1}, P − V_{k+1}) are each 0 or of the sign of a2. The footprint is star-shaped about C: a segment from an inside point to C is inside. If every r_k = 0 the plan is empty.

**Surface** (founder kit `above` < 1000): S_k = C + off((r_k × above div 1000) div 2 × 2, k); the surface polygon is the built area above ground; the footprint is the claim and the extent below.

## 8. Walls and gates

- **Build ring** (L-P1, L-P2): b_k = r_k when `above`(F) = 1000, else the surface radius (r_k × above div 1000) div 2 × 2; when walled (5.3), b_k = max(0, b_k − `wall_inset`(W_s)). W_k = C + off(b_k, k). **built(P)** = the inside test of 7.4 with the points W_k in place of V_k. Gates, streets, ring, grid and square lie within the build ring, so nothing crosses the wall but a main street at its gate; a mostly underground people walls its gate court, not its whole claim.
- The wall stands on the build ring. No wall when every W_k = C.
- **Samples of a polyline** Q_0..Q_m: for each segment with n_i = max(|Δx|, |Δy|) ≥ 1, the points Q_i + (rnd(Δx × t, n_i), rnd(Δy × t, n_i)) for t = 0..n_i − 1; then Q_m. Zero-length segments are skipped.
- **Wall runs**: sample the closed ring W_0..W_15, W_0. No wet sample: one part with points W_0..W_15, W_0. Else, starting after the first wet sample in ring order, each maximal run of dry samples with at least 2 samples is a part: its first sample, the W_k whose sample index lies strictly inside the run, its last sample. Use = `wall_kind`(W_s), race W_s, width `wall_m`.
- **Gates**: for each gate (7.2) on ray k: G_k = W_k. Half = `width` div 2 + 1, `width` = the main street width (9.1). Part: points G_k − off(half, k + 4), G_k + off(half, k + 4); use = class, ref = the gate's ref, race W_s.

## 9. Streets

### 9.1 Main streets (one per gate, ascending ray)

Width: class 2 `street`(F) m, class 1 max(2, `street`(F) − 2). P_0 = G_k, target C, step = `step_m`, stop = max(step, sq div 2 + 2) (sq the square's side, 11.1). Repeat while |C − P_i|² > stop² and i < Rcap_s div 4 + 8:
- k* = bearing(C − P_i); candidates k*, then (with `weave`(F) = 1) k* − 1, k* + 1; Q = P_i + off(step, k').
- Q is **valid** when built(Q), not open water, and |C − Q|² ≤ |C − P_i|² − step² div 4.
- Among valid candidates take the smallest |h(Q) − h(P_i)| (ties in the candidate order). None valid: stop.

The street is P_0, ..., P_i, C (C appended unless equal to the last point). A street of one point is not stored. Use 1, race F_s, ref the gate's ref. A harbour gate's quay lead: when Q_h (7.2) is not inside, a street of use 4 with points Q_h, G_k, width class 2.

### 9.2 Ring and grid

- **Ring** (`ring`(F) > 0 and R_s ≥ `ring_min_m`): the closed polyline P_0..P_15, P_0 with P_k = C + off((b_k × ring div 1000) div 2 × 2, k); use 2. Equal consecutive points are kept once.
- **Grid** (`grid`(F) > 0): with g = `grid`(F), M = max b_k, J = M div g; for direction a ∈ {k0, k0 + 4} and offsets j = −J..J: base B = C + off(j × g, a + 4), samples B + off(t, a) for t = −M, −M + 2, ..., M (t even; M rounded down to even). Each maximal run of consecutive samples that are built and not open water, of at least `grid_min_run` samples, is a part with points (first, last); use 3. Order: a = k0 first, then j ascending, then runs in t order.
- Ring and grid width max(2, `street`(F) − 2), race F_s.

### 9.3 Open water and bridges

Every street (9.1, 9.2) is sampled (8); the samples on open water split it like a wall (8), and a run under 2 samples is dropped. Within each stored street, each maximal run of river samples gives a **bridge** part: points (the sample before the run, or its first sample at the street's start; the sample after, or its last at the end); width the street's, use the street's use, ref the street's seq.

## 10. Raster

Points p = C + (2i, 2j), |i|, |j| ≤ M2 = (max r_k + 8) div 2, in (j, i) order. p is **free** when inside(p), dry, its cell is not reserved (5.4) and it is not marked. Marking, in this order: (1) street samples and bridge samples: every p with 4|p − q|² ≤ w² for a sample q of width w; (2) wall samples with w = `wall_m`; (3) each plot as placed (11): every p in the closed plot (four edge crosses 0 or of the plot's orientation sign).

## 11. Landmarks

### 11.1 Square

Side sq = (square_kind[kind] × `square`(F) div 1000) div 2 × 2; none when sq < 6. Plot: centre C, axis k0; corners c_i = C + off(±h, k0) + off(±h, k0 + 4), h = sq div 2, in order (+,+), (+,−), (−,−), (−,+). Placed (and marked, 10) when its four corners are built and every raster point in it is built, dry, on no reserved cell and not in a plot; streets do not block it, since they meet in the square. Placement order: after the street and wall marking, before 11.2. Else retried at (3 sq div 4) div 2 × 2 and (sq div 2) div 2 × 2 (≥ 6). Use 10, race F_s.

### 11.2 Landmark list at Y_s, in this order

| Use | Landmark | When | Side (m) | ref | race |
|---|---|---|---|---|---|
| 16 | burial ground | the first tomb of s's burial ground, origin_year ≤ Y_s, its cell centre inside | the 16 m cell square, no search | site | F_s |
| 11 | seat | a civilization c with `capital` = s and (s is a ruin, or c has not ended and is the owner) | seat_kind[kind] | civ | W_s |
| 12 | temple | sites of kind 6, `settlement` s, in force, ascending id | `temple_m` | site | W_s |
| 13 | guild house | kind 8, likewise | `guild_m` | site | W_s |
| 14 | order house | kind 9, likewise | `order_m` | site | W_s |
| 15 | library | kind 4, likewise | `library_m` | site | W_s |

**Slots**: (k, ρ) for ρ ∈ (`slot_1`, `slot_2`, `slot_3`) permille and k = 0..15; centre S = C + off(r_k × ρ div 1000, k); plot as 11.1 with axis k. A slot fits at side a when its corners are inside (built when `above`(F) = 1000) and every raster point in it is free. A plot whose four corners are not all built is a **hall below** ground (only where `above` < 1000); it is derived, not stored (`PlanIndex::below`). **Preference** (first by these keys, ascending):

| Use | Keys |
|---|---|
| 11 seat | −h(S), ρ, k |
| 12 temple | \|S − C\|², k |
| 13 guild | min over gates of cyclic \|k − k_g\| (8 without gates), \|S − C\|², k |
| 14 order | min cyclic \|k − k_g\| (8 without gates), −ρ, k |
| 15 library | −ρ, k |

Each landmark tries side a, then (3a div 4) div 2 × 2, then (a div 2) div 2 × 2 (each ≥ 6): at the first size with a fitting slot it takes its preferred one and marks it. **Seat fallback**: no slot fits at any size and the square was placed: the square is removed (unmarked; its seq is not used) and the seat is tried at the square's slot (centre C, axis k0) at its three sizes, ignoring streets as 11.1. Still none: unplaced. Unplaced landmarks are counted in `plans.landmarks_unplaced`.

## 12. Districts

Core ρc = `core`(F); n = sectors_kind[kind] (0, 4 or 8). n = 0: one district, the polygon (V_0..V_15), use `home_use`(F), race F_s. Else:
- **Core**: polygon C + off(r_k × ρc div 1000, k), k = 0..15; use 5 (keep) when kind is 5, else 1 (old town); race F_s.
- **Sectors** j = 0..n − 1, w = 16 div n, a_j = k0 + j w: polygon V_{a_j}, ..., V_{a_j + w}, then C + off(r_k × ρc div 1000, k) for k = a_j + w down to a_j.
- **Race of sectors**: q_r = share_r × n; base_r = q_r div 1000; the n − Σ base remaining sectors go one each to the races with the largest q_r mod 1000 (ties: share order of 2). Races in share order take base + extra sectors contiguously from j = 0.
- **Use**: 3 (craft) when some gate ray k has a_j ≤ k < a_j + w (cyclic), else `home_use` of the sector's race kit.
A polygon whose points are all equal is not stored.

## 13. Row values

- **Decay**: 0 for a standing s; for a ruin, age = E − `ruined_year`, band = 1 + (number of `decay_years_i` ≤ age), so 1 to 4. **ruin** = `settlement.ending` (0 standing).
- **Clearing**: `clear_inner` = `clear`(W_s) × decay_inner[decay] div 1000 (permille of trees removed inside the surface polygon when present, else the footprint); `clear_outer` = `thin`(W_s) × decay_outer[decay] div 1000 (metres of a thinned ring outside it). decay_inner[0] = decay_outer[0] = 1000.
- **stone** = `RockIndex::at_cell(x_s, y_s).rock_type` (P6-07a 15: the own district's type).
- **layout_seed** = as_i64(draw(K_lay, 0, s, 0, 0)) (P6-04 4).
- **Parts order (seq 1, 2, ...)**: footprint (kind 1), surface (2), walls (3, run order), gates (4, ray order), streets (5: main by gate ray, quay leads after their main street, ring, grid), bridges (6, by street seq then sample order), square and landmarks (7, placement order), districts (8: core, sectors j), quays (9), landing stages (10).
- **Quay** (each harbour gate): points Q_h, Q_h + 8 × (dx, dy) of the first ocean 8-neighbour of the quay cell in D8 order E, SE, S, SW, W, NW, N, NE; none when there is none. use 0, ref site.
- **Landing stage**: for a road of s of trace 4 in force (P6-06a; `RoadIndex::ferry`), the landing on s's side L (`landing_a` when s is `from_settlement`, else `landing_b`) when |centre(L) − (O_s + C)|² ≤ (max r_k + `reach_m`)²: points centre(L), centre(L) + 8 × (first water cell − L). use 0, ref road. A farther landing is P6-09's.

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
| `ring` | 0–900 | 0 | 650 | 500 | 0 | 0 | 0 |
| `grid` (m) | 0, 12–64 | 0 | 0 | 0 | 0 | 0 | 24 |
| `street` (m) | 2–12 | 6 | 5 | 3 | 4 | 6 | 8 |
| `wall_kind` | 0–4 | 2 stone | 4 hedge | 0 | 3 earth bank | 2 stone | 1 palisade |
| `walled` (bit per kind 1..5) | 0–31 | 28 | 8 | 0 | 16 | 28 | 30 |
| `wall_inset` (m) | 0–16 | 4 | 6 | 0 | 2 | 4 | 2 |
| `core` | 100–900 | 500 | 350 | 500 | 300 | 350 | 300 |
| `home_use` | 2, 6, 7, 8 | 6 below | 2 homes | 7 grove | 8 warren | 2 homes | 2 homes |
| `clear` (per mille) | 0–1000 | 1000 | 600 | 0 | 1000 | 1000 | 1000 |
| `thin` (m) | 0–96 | 24 | 48 | 16 | 24 | 32 | 40 |
| `square` (per mille) | 0–2000 | 1000 | 800 | 600 | 0 | 1000 | 1200 |

35 fields. Read: dwarves a small gate court (30% of the claim) on steep ground over a wide hold below, stone-walled; elves organic, hedged cities, ring lanes, light clearing; faeries small unwalled tree rings with no clearing; goblins sprawling, earth-banked forts, warrens, no square; humans round, straight-to-weaving spokes, stone walls from town up; orcs a square palisaded camp on a grid with a wide muster ground.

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
| `decay_years_1`..`_3` | ascending | 100, 500, 1500 |
| `decay_inner_1`..`_4`, `decay_outer_1`..`_4` | 0–1000 | 1000, 500, 0, 0; 1000, 700, 300, 0 |
| `floor_walled` | 0–1 | 1 |

59 fields. Data check `plans_order`: `plans: r_min_<kind> is above r_max_<kind>`; `plans: slots are not ascending`; `plans: decay years are not ascending`; `plans: river half widths descend` (all failing messages joined by `; `). Loader messages as P6-05 8.

# Part 3. Schema, reader, checks

## 16. Schema 30

```sql
CREATE TABLE plan_kit (race INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, size INTEGER NOT NULL, rays BLOB NOT NULL, jitter INTEGER NOT NULL, max_grade INTEGER NOT NULL, above INTEGER NOT NULL, weave INTEGER NOT NULL, ring INTEGER NOT NULL, grid INTEGER NOT NULL, street INTEGER NOT NULL, wall_kind INTEGER NOT NULL, walled INTEGER NOT NULL, wall_inset INTEGER NOT NULL, core INTEGER NOT NULL, home_use INTEGER NOT NULL, clear INTEGER NOT NULL, thin INTEGER NOT NULL, square INTEGER NOT NULL) STRICT
CREATE TABLE site_plan (id INTEGER PRIMARY KEY, owner_type INTEGER NOT NULL, owner_id INTEGER NOT NULL, kit INTEGER NOT NULL, owner_kit INTEGER NOT NULL, year INTEGER NOT NULL, anchor_x INTEGER NOT NULL, anchor_y INTEGER NOT NULL, unit INTEGER NOT NULL, cx INTEGER NOT NULL, cy INTEGER NOT NULL, radius INTEGER NOT NULL, axis INTEGER NOT NULL, walled INTEGER NOT NULL, decay INTEGER NOT NULL, ruin INTEGER NOT NULL, stone INTEGER NOT NULL, clear_inner INTEGER NOT NULL, clear_outer INTEGER NOT NULL, layout_seed INTEGER NOT NULL) STRICT
CREATE TABLE plan_part (plan INTEGER NOT NULL, seq INTEGER NOT NULL, kind INTEGER NOT NULL, use INTEGER NOT NULL, race INTEGER NOT NULL, width INTEGER NOT NULL, ref INTEGER NOT NULL, points BLOB NOT NULL, PRIMARY KEY (plan, seq)) STRICT, WITHOUT ROWID
```

Created last, in this order. `plan_kit`: one row per `race` row whose key has a kit (all, with the shipped data), ascending race id; `rays` = the 16 `ray_*` values as u16 little-endian. `site_plan`: ascending id; `owner_type` 4 (settlement; P6-09 appends other types after the last settlement plan); `kit` F_s, `owner_kit` W_s (race ids); `year` Y_s; `unit` 1000 (mm per plan unit); (`cx`, `cy`) = C; `radius` R_s; `axis` k0; `walled` 0/1 (5.3); `decay` 0–4; `ruin` 0–6. `plan_part`: (plan, seq) ascending; codes below. `SCHEMA_VERSION`, `user_version`, `meta.schema_version` 30; readers refuse 29. `schema.md` gains the DDL, the codes and a changelog row.

| `kind` | Part | Points | `use` |
|---|---|---|---|
| 1 | footprint | polygon, 16 | 0 |
| 2 | surface | polygon, 16 | 0 |
| 3 | wall | polyline (closed when first = last) | wall kind 1 palisade, 2 stone, 3 earth bank, 4 hedge |
| 4 | gate | 2 | 1 trail, 2 road |
| 5 | street | polyline | 1 main, 2 ring, 3 grid, 4 quay lead |
| 6 | bridge | 2 | the street's use |
| 7 | plot | polygon, 4 (16 m square for 16) | 10 square, 11 seat, 12 temple, 13 guild house, 14 order house, 15 library, 16 burial ground |
| 8 | district | polygon | 1 old town, 2 homes, 3 craft, 5 keep, 6 below, 7 grove, 8 warren |
| 9 | quay | 2 | 0 |
| 10 | landing stage | 2 | 0 |

Polygons are stored open (first point not repeated). `width` metres for kinds 3 to 6, else 0. `ref`: kind 4 road or site id; 5 and 6 as 9.1 and 9.3; 7 site id (seat: civilization id; square: 0); 9 site id; 10 road id; else 0.

**Meta keys**: `plans.<field>` for the 59 fields of 15, and `plans.empty`, `plans.landmarks_unplaced`, `plans.floor_walled`, `plans.rays_cut`: 63 keys, canonical decimal. Missing or not canonical where `plans` ran: `meta_value_invalid`.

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
};
std::string_view plan_part_word(int kind); std::string_view plan_use_word(int kind, int use);
std::string_view wall_kind_word(int); std::string_view decay_word(int);   // "", "fresh", "weathered", "old", "ancient"
std::string plan_text(const PlanRow&, const PlanIndex&, names);  // "human town plan, across 184 m, stone walls, 3 gates, quarters: human 2, elf 2"
```
Every consumer (report, `render`, viewer, 3D track, P6-08a, P6-09) loads through `PlanIndex`.

## 18. Reader checks (`plan_tables_problem`, prefix `site_plan: `; first failure)

| # | Check | Message |
|---|---|---|
| PL0 | `plans` not in stages: no rows in the three tables; in it: a kit row for every race that founds or owns a plan | `rows in a world without plans`; `no kit for race <r>` |
| PL1 | ids 1.. gapless; owner_type 4; owner ids ascending and exactly the settlements that ever stood | `p<id> is out of place` |
| PL2 | values: unit 1000, axis 0–15, walled 0/1, decay and ruin consistent with the settlement (13), year = Y_s, stone = `RockIndex`, kits are races | `p<id> has a bad value` |
| PL3 | parts: seq 1.. gapless per plan, kind 1–10, use valid for kind, width as 16, blob canonical with no trailing byte, point counts as 16 (polygons ≥ 3, kinds 4, 6, 9, 10 exactly 2), every point with \|u\|, \|v\| ≤ 2 × r_max_city + 256 | `p<id> part <seq> is malformed` |
| PL4 | a non-empty plan has exactly one footprint, at seq 1 | `p<id> has no footprint` |
| PL5 | refs resolve (roads, sites, civilizations of the stated kinds) | `p<id> part <seq> names a bad ref` |
| PL6 | the kit rows and meta keys are canonical; `plans.*` counters match | `kit <race> differs` / `meta differs` |
| PL7 | every plan equals 5 to 13 recomputed under the meta tuning and the kit rows | `p<id> differs from the rules` (first differing plan) |

## 19. Determinism notes (for the auditor)

- Integers only. Largest products: river test |P − A|² × L2 × 10⁶ ≤ (56²·2)(16²·2)·10⁶ ≈ 3.2 × 10¹²; separation |P − O|² ≤ 2 × (16N)² ≈ 2.1 × 10⁹ at 2048; heights × 256 ≤ 1.2 × 10⁶ × 256. All int64.
- Floor division and rounding on negative numerators (rnd, off) must be written out; C++ `/` truncates.
- Draws: `draw` with stored ids (settlement id, ray index) only. No `Rng`, no sequential generator (lint rule `history-sequential-rng` covers `worldgen/src/derive/`).
- Every choice is a total order ending in an index or id (bearing ties to smaller k, candidate order, slot keys, share order then race id). No floating point, no unordered container, no dependence on thread count: plans read only the pre-pass and their own raster.

# Part 4. Report, drawing, viewer

## 20. World report v13

Header `# worldgen report v13`; every v12 line unchanged; section `[plans]` appended last when `meta.stages` holds `plans`:
```
[plans]
plans = <rows>
standing = <decay 0>
ruins = <decay ≥ 1>
by_kit = <counts by kit race, ascending race id, '/'-joined>
two_kit = <kit ≠ owner_kit>
mixed = <plans whose districts name ≥ 2 races>
walled = <plans with a wall part>
gates = <n>
streets = <n>
bridges = <n>
landmarks = <square>/<seat>/<temple>/<guild>/<order>/<library>/<burial>
landmarks_unplaced = <meta>
across_p50 = <lower median of across over standing plans of kind 3 and 4>
across_max = <max of across over all plans>
rays_cut_permille = <meta plans.rays_cut × 1000 div (16 × non-empty plans)>
quays = <n>
landings = <n>
empty = <meta>
floor_walled = <meta>
parts = <n>
point_bytes = <Σ blob lengths>
```
**across** of a plan = max over k = 0..7 of isqrt(|V_k − V_{k+8}|²), read from the footprint's points. Lower median and zero denominators as P6-07a 13.

## 21. Drawing and CLI

`render --plan <settlement id> [--scale S]` (S pixels per metre, 1 to 8, default 2) writes `<stem>.plan-<id>.png`: the box C ± (max r_k + 48) m. Background: each pixel takes the `map` composite colour of its cell; river pixels (6) (40, 90, 170); open water the map's. Then, in order: footprint fill blend 3/16 of (230, 220, 190); surface fill (200, 180, 140) at 6/16; districts filled at 5/16 with their race's colour by race key: dwarf (150, 110, 80), elf (90, 160, 90), faerie (190, 120, 200), goblin (120, 130, 60), human (190, 150, 110), orc (160, 70, 60), any other (128, 128, 128); districts with use 6 or 8 hatched every 4 px; streets (90, 70, 50) at their width; bridges (60, 60, 60); walls (40, 35, 30) at `wall_m`; gates as (230, 200, 60) bars; plots filled (110, 60, 40), square (210, 200, 170), burial ground (90, 90, 100); quays and landings (120, 90, 60). Lines are drawn by the samples of 8 as discs of radius width/2 in pixels (integer only); polygons by the inside test of their triangles from their first point. Decay ≥ 2 draws walls and plots at 10/16 strength. Legend rows per colour. `render --composite map --plans` overlays every footprint outline (1 px, (60, 50, 40)) at map scale.

## 22. The 2D viewer

- Markers group box `Plans` (on). From zoom 6 (pixels per cell) the viewer draws each plan in screen space like route strokes (P6-05a): fills and lines as 21, widths scaled by zoom; below zoom 6 only the outlines. Plans draw above land marks and roads, below markers.
- Hover inside a footprint: `; plan: <plan_text>`; on a plot: `; <use word>: <site or civilization name>`; on a ruin: `, <decay word>, <ending word>`.
- Headless checks: **U0** (`--expect-plans`): the viewer lists a plan for every settlement that ever stood and the part counts equal `PlanIndex`; **U1**: the main capital's hover names its seat; **U2**: a ruin's hover names its decay; **U3** (`--expect-mixed-plan`): a mixed plan's hover lists two races. Check world: seed 90 at 512 (U0 to U2); the scan script gains the witnesses `mixed_plan`, `two_kit_plan`, `walled`; validation names the world for U3.

## 23. For later stages and the runtime

- **3D track** (its own V3D stage): load `PlanIndex`. Trees: removed inside the surface polygon (else the footprint) by `clear_inner` per mille, thinned in a ring of `clear_outer` metres outside it; nothing placed on wet ground (use `plan_wet`, the same rule). The V3D-06 pad under every place becomes the footprint; level streets, plots and the square; bridges where kind 6 says; walls along kind 3 with `wall_kind`; buildings from districts, `race`, `use`, biome palette and `stone` (rock type), keyed by `layout_seed`; decay and `ruin` drive the ruin pass. Sub-cell heights through `plan_height_mm` so terrain and plan agree.
- **P6-08a** reads ruins' plans for creatures that live in them; **P6-09** appends plans of `owner_type` 9 (sites) with new part and use codes, and places far landings.
- The runtime replays nothing: every outline is stored.

# Part 5. Invariants, targets, tests

## 24. Invariants (every seed)

1. One plan per settlement that ever stood, in id order; no other plan (P6-09 aside).
2. Footprints of two plans are disjoint, separated by at least `gap_m` (6).
3. No wall sample and no raster point of a plot is wet; streets meet rivers only where a bridge part covers the run; no street sample is on open water.
4. Every point of kinds 1, 2, 5 (uses 1 to 3), 6, 7 (but 16) and 8 is inside its footprint (7.4) or on its boundary, and every point of kinds 5 (uses 1 to 3), 6 and the square is built (8) or on the build ring; gates, quay leads, quays, landings and the burial ground may leave it.
5. Plots do not overlap one another or a street, except the square and a seat placed at the square's slot (11); no plot raster point lies on a reserved cell.
6. Across: max_k (r_k + r_{k+8}) ≤ 2 × r_max[kind] × ray_cap div 1000 (hamlet 60, village 99, town 198, city 302, fortress 120 m).
7. Every plan equals the rules (PL7); identity of every older table and layer (overview 5.2); same bytes at any thread count and on every platform.

## 25. Targets (1024 defaults; A = seeds 0–99, B = 100–199; X = 2048 seeds 0–9, reported)

| # | Target | Bound |
|---|---|---|
| PN1 | invariants 1 to 7 | hard, every world of A, B, X |
| PN2 | identity | `hash --detail` differs from 0.53.0 only in `file`, `schema`, `table meta` and the three new tables |
| PN3 | empty plans | 0 in every world of A and B |
| PN4 | size | median across of standing towns 120 to 200 m, of cities 200 to 300 m (pooled A); at least 95% of standing towns and cities reach 60% of 2 × R_s across (L-P4: no slivers); reported: the smallest standing town and city, and plans within 300 m of another (9 pairs in 200 worlds) |
| PN5 | seats | a seat placed in at least 99% of capitals' plans pooled; all landmarks unplaced at most 2% pooled |
| PN6 | races distinct | in every world with ≥ 3 founding races, ≥ 3 distinct kits among plans |
| PN7 | mixed | ≥ 90% of plans with ≥ 2 races of share ≥ 250 at Y_s show ≥ 2 races in districts (pooled) |
| PN8 | founder and holder | every plan with F_s ≠ W_s has kit ≠ owner_kit (by construction); count reported |
| PN9 | poorest world (floor) | every world of A and B: ≥ 1 walled plan, ≥ 1 placed seat, ≥ 1 temple or guild house plot, ≥ 3 gates in its largest plan, and a ruin plan where a ruin exists; reported: the minimum over worlds of each |
| PN10 | terrain shows | `rays_cut_permille` median 80 to 500; ≥ 20% of plans have a cut ray; streets of weaving kits turn at least once in ≥ 50% of their main streets of ≥ 4 steps |
| PN11 | file | three tables ≤ 256 KB median at 1024 and ≤ 400 KB in any world; X reported |
| PN12 | time | `generate` seed 0 release: ≤ 0.53.0 + 1.5 s processor at 1024 (target 0.5 s); `PlanIndex::load` ≤ 200 ms at 1024 (PL7 recomputes) |

Calibration: at most one round (a Sonnet agent) on `area_m2`, the `r_*` fields and `max_grade` for PN4 and PN10; any other miss goes to the lead.

## 26. Worked example (shipped human kit; draws invented, arithmetic exact)

Village s = 7, anchor (200, 300), O = (3208, 4808); population 900, kind 2. R0 = clamp(isqrt(900 × 8 × 1000 div 3142), 25, 46) = clamp(isqrt(2291), 25, 46) = 47 → **46**; R_s = 46 × 1000 div 1000 = 46; Rcap = 49. C = (0, 0) (dry). One road leaves east: bearing gives **k0 = 4**.

Ray k = 1: say draw mod 161 = 120, j = 40, f = clamp(1000 + 40, 100, 1080) = 1040, R1 = (46 × 1040 div 1000) div 2 × 2 = 47 div 2 × 2 = **46**. At r = 30: off(30, 1) = (rnd(11760, 1024), rnd(−28380, 1024)) = ((23520 + 1024) div 2048, (−56760 + 1024) div 2048) = (11, −28) (11.48 → 11; −27.71 → −28). Say the grade first fails at r = 32 (h(P_32) − h(P_30) = 1,100 mm > 800): **r_1 = 30**, V_1 = (11, −28), a cut ray.

Street step from P = (40, 0): bearing(C − P) = bearing(−40, 0) = 12. Candidates: off(8, 12) = (−8, 0) → Q = (32, 0); off(8, 11) = (rnd(−7568, 1024), rnd(3136, 1024)) = ((−15136 + 1024) div 2048, (6272 + 1024) div 2048) = (−7, 3) → (33, 3); off(8, 13) → (33, −3). Progress: |C − P|² − 64 div 4 = 1584; Q: 1024, 1098, 1098, all valid. Say |Δh| = 400, 150, 150 mm: the tie goes to k* − 1 = 11 in candidate order: **P_1 = (33, 3)**.

Sectors (n = 4, w = 4, a_j = 4, 8, 12, 0): shares human 610, elf 390: q = 2440, 1560; base 2, 1; one left, remainders 440, 560 → elf. Human sectors j = 0, 1 (rays 4–8, 8–12), elf j = 2, 3. Sector 0 holds the gate on ray 4: use 3 craft; sector 1 homes (2); elf sectors homes.

Blob of a gate with points (−3, 5), (4, 5): `02 05 0A 0E 00` (n = 2; zigzag −3 = 5, 5 = 10; Δ = (7, 0) → 14, 0).

## 27. Tests

### 27.1 CTest entries (new only)

| Entry | Content |
|---|---|
| `worldgen-tests-plans` | `derive_plans_p608_test.cpp`: data, `plan_kits_races`, `plans_order`, schema 30 refusal of 29, meta keys, PL0 to PL7 on corrupt copies (exact messages, first error), report v13, `render --plan` |
| `worldgen-tests-plans-unit` | `derive_plans_p608_unit_test.cpp`: rnd and off at negative and half values; bearing ties; bilinear height at fx, fy ∈ {0, 8, 15}; river test at the segment ends, inside, L2 = 0, hw 32 m from a cell three away; the build ring (walled, unwalled, `above` 300); below on a plot across the court's edge; separation at D = 16; centre search; ray stops (water, grade, neighbour, map edge); inside test on a degenerate triangle; wall runs (no wet, one wet, all wet); street walk (weave tie, no valid candidate, step cap); ring; grid runs; bridges; slots and the seat fallback; sector largest remainder (ties); decay bands; floor F1 (none qualifies, a tie); the 26 example with injected draws; blob round trips and non-canonical varints |
| `worldgen-tests-plans-golden` | `derive_plans_p608_golden_test.cpp` |
| `worldgen-tests-plans-property-a`, `-b` | shipped seeds 0 to 9 at 512 and the fixtures of 27.4: invariants 1 to 7 with an independent overlap and wetness scan, thread counts 1 and 4 |
| `worldgen-tests-slow-plans` | suite `plans-slow`: seeds 0, 1 at 1024 with identity against 0.53.0; seed 3 at 2048 |
| `worldgen-cli-tests-plans` | `cli_plans_test.cpp`: `--until rock` and the full run, report v13 with and without `[plans]`, `render --plan`, `--plans` |

Adapter `worldgen/tests/derive/p6_08_api.hpp`.

### 27.2 Reference

`worldgen/tests/reference/p6_08_plans_reference.py` recomputes from a world file and this text alone: every plan, part and blob, the kit rows, the meta keys and the `[plans]` lines. Commands `golden [--check]`, `vectors` (D16, off, bearing, heights, river tests and the 26 example), `check-world <db> [--tuning shipped|DIR]`, `census` (PN3 to PN11), `dump <db> <settlement>`, `selfcheck`.

### 27.3 Golden files

`worldgen/tests/golden/p6-08-plans.txt`: vectors, the hand grids, reader lines, `[plans]` lines and table hashes of `plans-small` seeds 0 to 4 at 512 and shipped 0 and 1 at 1024. `p6-08-identity.txt`: every table and layer of 0.53.0 but `meta`, and both history reports, of shipped 0 and 1 at 1024; it must not move. Older goldens by L-M1 only.

### 27.4 Fixtures

`worldgen/tests/data/plans/`: `plans-small` (shipped); `plans-crowd` (`gap_m` 2, `r_min_*` raised so neighbours bind); `plans-nowall` (every `walled` 0, so floor F1 fires); `plans-ferry` on the ferry data root (a landing stage); hand grids for 6 to 12.

### 27.5 Hash cases

No case is added if validation finds, across the 23 cases, a standing capital with a seat, a ruin plan, a mixed plan, a two-kit plan, a walled plan, a bridge and a quay (overview 5.6); a missing witness adds one case.

# Part 6. Proposals, open points, questions

## 28. Proposals entry (for the lead to file, "P6-08 Settlement plans")

Settlement plans are three tables (schema 30): `plan_kit` (an echo of the new data kind `plan_kit`, one kit per race), `site_plan` (one row per settlement that ever stood, at its last standing year) and `plan_part` (outlines in integer metres from the anchor cell, as varint blobs), written by the derivation stage `plans` after `rock`. One grammar with six kits: a footprint of 16 rays stopped by open water, a neighbour's half and steep ground; walls by the owner's kit; gates on P6-03 roads and harbours; main streets that weave with the ground; ring and grid streets by kit; bridges over rivers; the founder's old town, residents' quarters by share and use; landmark plots for seat, temples, guild houses, order houses, library and burial ground; quays and ferry landings; clearing, stone from `RockIndex` and decay classes. Against the overview's sketch, `site_plan` gains `owner_kit`, `year`, `cx`, `cy`, `radius`, `axis`, `walled`, `ruin`, `stone` and `layout_seed`, and `plan_part` gains `race`, `width` and `ref`. Readings: P-1 the footprint is the claim and the surface polygon the built area of a mostly underground kit; P-2 rivers run through towns (bridges), lakes and the sea stop them; P-3 a seat stands at a realm's end capital, and at a ruined capital; P-4 stone is the anchor district's rock type. Proposed: P6-08b richer race kits before P6-09.

## 29. Open points for the lead (each with a recommendation)

1. **Split.** Frame here, P6-08b for house lots and per-race detail. Recommend: yes; P6-08b changes `plan_part` rows only.
2. **Kit echo as a table** in place of about 210 meta keys. Recommend the table (precedent `guild_kind`, `quest_template`).
3. **PL7 recomputes every plan** in `PlanIndex::load` (as RK5, RK6). Recommend yes; budget 200 ms; if slow, PL7 runs in `check-world` and tests only, a lead ruling.
4. **River half-widths.** Settled by L-P3: taken from the 3D view's table.
5. **Old capitals.** A standing town that was an ended realm's capital gets no seat (P-3). Recommend accepting; an "old seat" plot can come with P6-08b.
6. **Landmark sites' own cells.** Temples, guild houses and order seats keep their map cells; their plots are placed by slots. Recommend: P6-09's site plans key off the plot (ref), not the cell; say so in P6-09's spec.
7. **Viewer threshold** zoom 6. Recommend validating on the review images; adjust in the viewer only.

## 30. Questions for Paul

1. **Rivers through towns**: towns span a river with bridges (built here) rather than keep to one bank. Recommend: span.
2. **Six forms** (14, the closing paragraph): approve them as the frame's distinct layouts, with detail in P6-08b. Recommend: approve.
3. **Dwarves**: 30% of the claim above ground as a walled gate court, the rest stored as "below" districts; halls and tunnels in P6-08b or P6-09. Recommend: yes.
4. **Faeries keep their trees** (no clearing inside, thin ring 16 m), unlike every other people. Recommend: yes, it reads as "within living trees".
5. **Split** P6-08b richer race kits (house lots, terraces, warrens, trunk rings, wall towers) as its own stage before P6-09. Recommend: yes.

**Answered by Paul, 2026-12-17:** 1 "Definitely let is span organically if possible"; 2 "I think so yes"; 3 "sounds reasonable, could also just be all underground but the gate itself"; 4 "agreed". Item 5 is the lead's: accepted. No rule of this spec changes. For P6-08b: a dwarven hold in steep ground shows only its gate; and river towns are looked at in the review images for how natural the crossing reads (both banks built, streets that lead to the bridge). Also for P6-08b (Paul, 2026-12-17): the faerie veil, a distance per plan within which a living faerie town becomes visible (proposals "The faerie veil").

## Revision notes

- r1 (2026-12-17): first text.
- r2 (2026-12-17): lead rulings. L-P1: gates, streets, ring, grid and square lie within the build ring (8), since r1 let grid streets and plots cross the town's own wall. L-P2: a people with `above` < 1000 walls its surface court, not its claim; plots outside the court are halls below. L-P3: river half widths are the 3D view's (up to 32 m), with the search widened to 7 × 7 cells. L-P4: a floor on the size of towns and cities (PN4). Section 29 accepted as recommended; items 1 and 5 wait for Paul's answers of section 30 and can change later without touching the frame.
