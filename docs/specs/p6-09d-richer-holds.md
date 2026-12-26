# P6-09d Richer holds

Change spec, **r5** (2026-12-24), **as built**: r4 with lead rulings L-46 to L-50 (section 24), the as-built readings of the engine and the tests written into the rules they touch (each marked **(r5)**), and the values measured at r4 on the 200 default worlds beside the targets (18.3). r5 changes no rule against r4 as built and moves no world byte. r4 (2026-12-24) was: r3 with lead rulings L-38 to L-45 (section 24) and two rule changes from the world critic's read of r3 (the lead's decisions of 2026-12-24): **chained joins** (8.2; critic R1) and a **minimum depth for rough dens** (7.4 step 6; critic R3), with `hold_row_deep_max` shipped at 7 and two restated targets (18.2). r3 (2026-12-24) was: r2 as built, with lead rulings L-30 to L-37 (section 24), plus the hold follow-ups that Paul asked to be fixed inside this stage before it merges (Q-P6-09d-4, 2026-12-24: "just fix it now in this track"). Amends `docs/specs/p6-09-site-plans.md` (r4, as built; below "P6-09"). Generator **0.60.0** (unchanged: the stage has not merged), schema **35 unchanged** (no DDL, no new table, column or code value; section 12; L-39), world report format **v19** (L-38: v19 never reached `main`, so it keeps its number with the new lines; **wherever the r3 text below says v20, read v19**), history report format v23 unchanged. No history byte changes.

Section numbers of P6-09 are written "P6-09 10.3"; plain numbers are this spec's. Every rule that r3 adds or changes is marked **(r3)**, every rule that r4 adds or changes **(r4)**; text without a mark is r2 as built. A correction or reading written in at r5, as built, is marked **(r5)**. The r3 rules are H7 (forms and reach, 7.4), H8 (cellar levels and joins, 7.5 and 8.1), H9 (wear that reads, 9.1) and H10 (items, 9.2), each behind a tuning switch whose absent value gives r2 as built (10). The two r4 rules are each behind an optional field whose absent value gives r3 as built (10).

## 0. Scope and words

In scope: the hold structure (type 13, family 5) of every below settlement. Out of scope: the town plan (`site_plan`, `plan_part`: untouched, byte for byte), every site-owned structure, the delving rule itself (P6-09 7.6, 10.5), critic notes F5 to F10 (P6-10), the 3D track.

- **Plan room**: a room with `part` > 0 (its geometry is a part of the town plan). **Added room**: a room with `part` 0 on a hall or quarter level of a hold, laid by this spec.
- **Hall level**: level −1. **Quarter levels**: −2 … −Q. **Delving levels**: below them (P6-09 10.5).
- **Hub**: the added hall of a quarter level, under the gate hall; the way down arrives in it. (r3: under or near the gate hall, offset from the hub above, 7.4; cellar levels have one too, 7.5.)
- **Lot row**: a below `plan_part` of kind 12 whose `ref` is a gallery (P6-08c 10.10).
- **(r3) Population levels**: −2 … −Q_P (7.1). **Cellar level**: a level below −Q_P that exists because a plan group sank to it (7.5).
- **(r3) Sunk head**: the hall room or gallery room of a group that H2 put below level −1.
- **(r3) Leg**: an added gallery room, 1 step wide. **Arm**: a chain of one to three legs (7.4).
- **(r3) Rough hold**: a hold whose resolved shape is 2 or 4 (a goblin warren; `structure.shape`). **Hewn hold**: any other (a dwarven hold).
- **(r3) Strongroom**: the added vault (role 8) of 9.2.

## 1. Purpose

Paul, 2026-12-23: underground holds must be richer; "bigger underground areas adds more to how interesting the world is"; "ultimately we want multi-level, interesting dwarven holds"; a dwarven or goblin realm's open square is a great hall carved underground, with quarters on levels below each other. As built, P6-09 stores a goblin warren as one hall and four galleries whatever its people (validation 4.1: settlement 12 of seed 2, 4,959 people, one gallery alone on each lower level), dwarven halls and galleries overlap on one level (critic F3), the great hall can be the smallest hall, and a fallen hold shows no wear (F4). This stage:

1. stores the dwellings the plan already laid along each gallery as rooms (H1);
2. gives every plan room a level on which it overlaps nothing (H2), and checks it;
3. names the largest hall the great hall (H3);
4. **adds rooms the plan does not hold**: on each quarter level a hub, galleries and quarter rooms, their number growing with the population (H4), with ways down from hub to hub (H5);
5. lets a fallen hold wear (H6).

**(r3)** The world critic's review of r2 (`docs/reviews/p6-09d-richer-holds-world-critic.md`, F1 to F5 and F7) and the two missed targets are fixed here, not in a follow-up stage:

6. an added level reaches about as far as the hall level, with dwelling rooms the size of the plan's own rows (H7; critic F2);
7. each added level has a form, never the form of the level above, and its hub is offset from the one above; a warren's levels wind and turn, a dwarven hold's are straight and axial (H7; F1, F3);
8. every level that holds a room has a hub, sunk halls and galleries hang from the hub of their own level, and a level that only sunk parts use is a furnished cellar level (H8; F4, RH3); a plan group may sink below the three population levels (H8; RH5);
9. a fallen hold's dwelling rows and dead-end galleries may collapse, its tunnels may be blocked, and no fallen hold is left without a break and a damaged great hall (H9; F5);
10. what history already keeps in a hold is stored as items: the annals, books and rolls of its settlement and of its plots, and the prizes of its member sites in a strongroom on the deepest hubbed level (H10; F7).

**This reverses the answer to Q-P6-09-3** ("spread the halls the plan already laid over up to three depths, adding no dwellings"): H4 adds stored rooms, and dwellings, beyond the plan's parts (Q-P6-09d-1). The plan tables stay untouched; only the structure tables and `meta` move.

## 2. Terms

Everything of P6-09 2. Besides:

- Metre **cell** (x, y), plan units of the hold's plan: the square [x, x + 1) × [y, y + 1). Its **centre** in doubled coordinates is c = (2x + 1, 2y + 1). Doubled points: A′ = 2A.
- **Cover** of a room: a set of cells.
  - Part 0 (room 1 and every added room): the cells of its stored rectangle [u0, u1) × [v0, v1).
  - A plot (kind 7) or lot row (kind 12): the cells whose centre is **strictly inside** the part's polygon: inside by the even-odd rule over its edges in doubled coordinates (the crossing rule of P6-09 22 step 2), and on no edge (for an edge A′B′: cross(B′ − A′, c − A′) = 0 and c inside the edge's box means "on").
  - A gallery (kind 11, use 3; points A, B; width wd metres): the cells with dist(c, A′B′) < wd in doubled units, by integers: d = B′ − A′, e = c − A′, s = e · d. s ≤ 0: |e|² < wd². s ≥ |d|²: |c − B′|² < wd². Otherwise cross(d, e)² < wd² × |d|². (A = B takes the first branch.)
  A cover may be empty (a sliver); it then overlaps nothing.
- Two rooms **overlap** when their covers share a cell. For two part-0 rooms this is P6-09's rectangle test.
- **Group**: a plot hall alone, or a gallery with its lot rows. Members of one group are never tested against each other.
- P: the settlement's population at its plan year. a: the half side of room 1 in metres (P6-09 10.1). hs: sc, scale, pick, draw, chance, b_i, λ, K_S, K_G, K_W, K_O: P6-09 4.4, 7.1, 16.

## 3. Place in the code

No new stage, stream or table. The rules are in `structures_hold.cpp` (new file `structures_hold_rich.cpp` for H2 and H4 is suggested), `structures_wear.cpp` (H6), `structure_checks.cpp`, `structures_report.cpp`, `structures_draw.cpp`. The pre-pass (P6-09 4.4), ids, keys, the build order, the great dungeons (9.5; a hold is never a candidate, and the trial of a child mine builds its hold by the rules below) are unchanged.

**The switch.** Tuning field `hold_rich` (10): 0 gives P6-09 10.1 to 10.5 exactly as built, and H1 to H5 are not applied; 1 (shipped) applies them. `hold_wear` switches H6 alone. With both 0 every structure row equals 0.59.0. At `hold_rich` 0 a hold's plot halls and galleries (part kinds 7 and 11) are rooms, as they were at 0.59.0; only lot rows (kind 12) never are (L-32).

**(r3) The r3 switches.** `hold_forms` (H7), `hold_cellars` and `hold_sink_levels` (H8), `hold_wear` 2 (H9) and `hold_items` (H10) act only with `hold_rich` 1 (`hold_wear` 2 also needs it; with `hold_rich` 0 a `hold_wear` of 2 acts as 1). With the thirteen r3 fields absent and `hold_wear` 1, every structure row equals r2 as built (branch commit 60074437); the fixture roots that keep 50-line tuning files prove it (19). Suggested files: `structures_hold_forms.cpp` (H7), `structures_hold_rich.cpp` (H8), `structures_wear.cpp` (H9), `structures_items.cpp` (H10).

## 4. H1: the plan's rooms

P6-09 10.1 (room 1) and 10.2 (plot halls) stand, with the roles of H3 and the levels of H2. P6-09 10.3 is replaced by:

1. Each gallery (kind 11, use 3), in seq order, is a room of role **16 gallery**, `part` its seq, rectangle the bounding box of its two points (L-6 widening), `lots` 0.
2. Each lot row whose `ref` is that gallery, in seq order, is a room of role **6 quarter**, `part` the row's seq, rectangle the bounding box of its points (L-6 widening), `lots` the row's `use` (its dwellings).
3. The sum of `lots` over a gallery's rows is what 0.59.0 stored on the gallery. No dwelling is added or lost here.

A gallery with no lot row is still stored (a passage). A hold with no gallery has room 1 and its plot halls on the hall level.

## 5. H2: a level for every plan room

`quarter_levels_max` (L, shipped 3) bounds the population levels (7.1). Room 1 lies on level −1.

**(r3) Sink bound.** A plan group may take the levels −1 … −S, with S = `hold_sink_levels` when that is above 0, else L (r2: S = L). Shipped S = 5. In steps 2 and 3 below read S for L. This is the fix for RH5: an unroomed group is one whose parts overlap something on each of the L levels, and the three knobs of r2 do not enter; two more levels give it a place. P6-09 5's cap "a hold has at most 3 quarter levels" reads: at most `quarter_levels_max` population levels and at most S hall and quarter levels in all (S ≤ 6); with 3 delving levels the deepest index is −9, inside −32 … 31.

1. **Order of groups**: plot halls by (class, seq), class 0 for use 10, 1 for uses 11, 27, 30, 31, 2 otherwise; then galleries by seq, each with its rows.
2. For each group in that order, for k = 1 … L: the group takes level −k when no room of it overlaps a room already placed on level −k (room 1 and the groups before it). The first such k wins.
3. No level is free: the group is **unroomed**: none of its parts gets a room or a link (as an unserved plot, L-3 and L-4), and `structures.hold_unroomed` += its number of parts. A group that took a level below −1 adds 1 to `structures.hold_sunk`.

So a gallery whose band crosses a hall, or a hall that lies over another, drops a level; nothing is moved sideways and no plan part changes. The spread of P6-09 10.3 (gallery g on level −1 − (g mod q)) is gone: galleries stay with the plan on the hall level unless they must sink; the lower levels are filled by H4.

## 6. H3: the great hall

After H2, the **halls** of a hold are room 1 and its plot-hall rooms. The **great hall** is the hall first in the order (rectangle area (u1 − u0) × (v1 − v0), larger first; the hall that P6-09 10.1 and 10.2 would name, first; smaller seq). It has role 3. The other halls: room 1 role 1 (gate hall); a plot of use 11, 27, 30 or 31 role 4; any other plot, a below square included, role 5. Exactly one room of a hold has role 3, and no hall is larger than it. Hubs (7) are never larger than room 1 and are not halls in this sense.

P6-09 10.7 reads: "the first seat hall" is the stored plot room of smallest seq whose plot has use 11, 27, 30 or 31, whatever its role (it may be the great hall). P6-09 10.6 reads: a mine-head plot with no room (unserved or unroomed) gives `parent_room` 1.

## 7. H4: added quarter levels

### 7.1 How many levels

Q_P = min(L, 1 + [P ≥ `quarter_pop_2`] + [P ≥ `quarter_pop_3`]); it is no longer cut by the number of galleries. **Floor**: with `hold_floor` 1, the hold first in the order (its settlement stands at E, first; larger P; smaller settlement id) has Q_P at least min(2, L); `structures.hold_floored` is 1 when that raised it, else 0. Levels −2 … −Q_P are the **added levels**. Q = max(Q_P, the deepest level H2 gave a group). Level rows −1 … −Q are written (kinds as P6-09 10.4), also for a level that ends with no room.

**(r3)** Q_P ≤ L as before; Q ≤ S (5). With `hold_cellars` 1 the levels −(Q_P + 1) … −Q are **cellar levels** and are furnished by 7.5. Every one of them holds a sunk group: H2 is first-fit, so a group reaches level −k only when plan rooms block it on every level above, and each of those levels then holds a plan room.

### 7.2 How many rooms

Per added level, the same for each level of a hold:

- quarter rooms **n_r** = min(`hold_rooms_max`, `hold_rooms_min` + P div `hold_room_people`);
- galleries **n_g** = min(4, max(2, (n_r + 2) div 3)); 0 when n_r = 0.

| P (shipped 4, 1000, 10) | levels (hall + added) | n_g | n_r | added rooms tried, with hubs |
| --- | --- | --- | --- | --- |
| under 1,000 | 1 + 0 | | | 0 |
| 1,000 to 1,999 | 1 + 1 | 2 | 5 | 8 |
| 2,000 to 2,999 | 1 + 1 | 2 | 6 | 9 |
| 3,000 to 3,999 | 1 + 2 | 3 | 7 | 22 |
| 4,959 (seed 2, settlement 12) | 1 + 2 | 3 | 8 | 24 |
| 6,000 and more | 1 + 2 | 4 | 10 | 30 |

So a hold stores at most L − 1 added levels of 1 + 4 + `hold_rooms_max` rooms: 30 added rooms as shipped, 42 at the field maxima.

**(r3)** With `hold_forms` 1, n_g counts the **arms and side galleries** of a level, not its gallery rooms: an arm may have up to three legs (7.4), so a population level tries at most 1 hub + 12 legs + `hold_rooms_max` quarter rooms + 1 strongroom (24 as shipped), and a cellar level 1 + 2 + `hold_cellar_rooms` + 1. n_r is unchanged; the rooms themselves are larger (7.4 step 5).

### 7.3 Laying an added level −k (k = 2 … Q_P, downward)

Local frame of the hold (En = C, φ of P6-09 10). λ = 64 − k. A room c of the level **fits** when P6-09 7.3 (a) and (b) hold among the added rooms of the level and no cell of c's rectangle is in the cover of a plan room of the level. (c) and (d) do not apply. **L-30:** a plan room has no stored local rectangle (it is "boxed"), so (a) and (b) are tested against the level's added rooms only, never against a plan room; a plan room is kept clear by the cover rule alone. This one fit test serves the hub, the galleries and the quarter rooms, and the loops of step 4 skip plan rooms before any draw. (The first build ran the general fit test over every room of the level, read a plan room as a rectangle at the origin, and so pushed the hub off centre and dropped quarter rooms on every level with a sunk plan room; fixed.) Room indices: the hub 0, galleries 1 … n_g, quarter rooms n_g + 1 … n_g + n_r; a dropped room keeps its index.

1. **Hub** (role **5**): hs = max(1, (a × `hold_hub_permille`) div 2000) steps. Candidates f ∈ [i − hs, i + hs), r ∈ [j − hs, j + hs) for (i, j) in the order (max(|i|, |j|), j, i), max(|i|, |j|) ≤ `hold_hub_search`; the first that fits. None: the level gets no added room and `structures.hold_bare` += 1.
2. **Galleries** j = 0 … n_g − 1 (role **16**): ρ = pick(draw(K_S, w, κ, 4096 λ + 4092, 0), 4); side σ_j = (j + ρ) mod 4 of the hub, γ = 0, centred slide. Length ℓ_0 = sc(`span_min` + pick(draw(K_S, w, κ, b_i, 0), `span_max` − `span_min` + 1)); the gallery is 1 step wide and ℓ steps long away from the hub's wall ((ℓ, 1) for σ 0 and 2, (1, ℓ) for 1 and 3). Tried with ℓ = ℓ_0, ℓ_0 div 2, ℓ_0 div 4, skipping a value below 2; the first that fits. None: dropped, `structures.rooms_dropped` += 1. Its link is the door of P6-09 7.3.
3. **Quarter rooms** (role **6**, ordinary size, P6-09 7.1), each by attempts t = 0 … `attempts` − 1: the parent g = the placed galleries of the level in placement order, picked by pick(draw(K_G, w, κ, b_i, 8t + 1), their count); the side σ = base + 2 × pick(draw(K_G, w, κ, b_i, 8t + 2), 2), base 1 when g lies on hub side 0 or 2, else 0 (its two long sides); γ = 0; slide s = lo + pick(draw(K_G, w, κ, b_i, 8t + 4), hi − lo + 1) over the range of P6-09 7.3. With no gallery placed the parent is the hub and σ = pick(draw(K_G, w, κ, b_i, 8t + 2), 4). The first attempt that fits places it, with a door; none: dropped (counted). `lots` = max(1, (wf × wr) div 4): one dwelling per 16 m² (`HOLD_LOT_STEPS` 4, a constant).
4. **Loops**: P6-09 7.9 over the added rooms of the level (the hold kit's `loops_max` 1, `loop_permille` 300).
5. **Rough**: when the hold's resolved shape is 2 or 4 (a goblin warren) the added rooms get outlines by P6-09 7.8. Plan rooms never have outlines (L-12 stands for them). No passage is laid, so nothing winds.

Each added level thus has a hub the way down arrives in, two to four galleries leaving it on different sides, and quarter rooms opening off the galleries.

### 7.4 (r3) H7: form, reach and rooms of an added level

With `hold_forms` 1, steps 1 to 4 of 7.3 are replaced by steps 1 to 7 below on every population level −k (k = 2 … Q_P, downward). The fit test of 7.3 (with L-30), λ, step 5 of 7.3 (rough outlines) and the counting of dropped rooms stand; the fit test also keeps every added room clear of the join covers of 8.1. With `hold_forms` 0: 7.3 as built.

**Why.** As built, an added level is a 12 m hub with two to four galleries of kit length (12 to 38 m in a warren) and rooms of 16 to 64 m², under a hall level 150 m across whose dwelling rows are 130 to 336 m². Nothing in the kit knows how wide the plan is. So the lengths are taken from the hold's own hall level and the room sizes from the hold's own rows. No kit or style field is added (they are columns of `structure_kit` and `structure_style`); the two peoples differ by the hold's resolved shape, which is already stored.

**Indices.** The hub 0; leg m (1 to 3) of arm j (0 to 3): 3j + m (1 … 12); quarter room n (from 0): 16 + n; the strongroom (9.2): 60. b_i = 4096 λ + index. A room that is not laid keeps its index.

**Directions** δ are the sides of P6-09 7.3: 0 +f, 1 +r, 2 −f, 3 −r. A **leg** running in direction δ with length ℓ steps is a room of role **16** of size (wf, wr) = (ℓ, 1) for δ 0 and 2, (1, ℓ) for δ 1 and 3. Every leg's link is the door of P6-09 7.3 (γ = 0). A leg is attached in one of three ways:

- **from the hub**, on side δ: attach(hub, wf, wr, δ, 0, s) with the centred slide, or with a **drawn slide** s = pick(draw(K_S, w, κ, b_i, 3), n), n the hub's size in steps on the lateral axis (wr for δ 0 and 2, wf for 1 and 3);
- **from the far end** of a leg p that runs in direction δ_p, turning to δ (δ ≠ δ_p and δ ≠ (δ_p + 2) mod 4): attach(p, wf, wr, δ, 0, s) with s = (p's length) − 1 when δ_p is 0 or 1, and s = 0 when δ_p is 2 or 3;
- **from a drawn place** of a leg p, turning to δ: the same with s = pick(draw(K_S, w, κ, b_i, 3), p's length).

**Reach box T** (once per hold): each room of level −1 (room 1 and the plan rooms H2 left there) has a stored rectangle in plan units; carried into the local frame (the inverse of the frame of P6-09 10, a quarter-turn about C, so a box stays a box) it is [F0, F1) × [R0, R1) in local metres. Tf0 = (min F0) div 2, Tf1 = (max F1 + 1) div 2, Tr0 and Tr1 likewise (floor division; steps). **reach**(p, δ) for a rectangle p in steps: δ 0: max(0, Tf1 − p.f1); 2: max(0, p.f0 − Tf0); 1: max(0, Tr1 − p.r1); 3: max(0, p.r0 − Tr0). It is how far the hall level runs on beyond p's wall.

**len**(e, lo, hi, base) = min(`hold_leg_max`, max(base, (((e × `hold_reach_permille`) div 1000) × pm) div 1000)) with pm = lo + pick(draw(K_S, w, κ, b_i, 1), hi − lo + 1). base is **kit** = sc(`span_min` + pick(draw(K_S, w, κ, b_i, 0), `span_max` − `span_min` + 1)) (the draw of 7.3 step 2) or **short** = sc(`span_min`) (no draw). A leg is tried with ℓ, ℓ div 2, ℓ div 4, skipping a value below 2; the first that fits is laid. None: the leg is dropped (`structures.rooms_dropped` += 1), and so is every later leg of its arm and every side gallery that names it as parent, each counted.

1. **Hub place.** The wanted centre W_k = B + s × D_g, in steps: B = the centre (i, j) at which the hub of the nearest hubbed level above was placed, and (0, 0) when no level above has a hub (always for k = 2); g = pick(draw(K_S, w, κ, 4096 λ + 4091, 0), 8) names D_g in the list (1, 0), (1, 1), (0, 1), (−1, 1), (−1, 0), (−1, −1), (0, −1), (1, −1); s = `hold_hub_shift_min` + pick(draw(K_S, w, κ, 4096 λ + 4091, 1), `hold_hub_shift_max` − `hold_hub_shift_min` + 1). So each hub lies 10 to 20 m (shipped) from the one above, on one or both axes, and the way down is a walk, not one stacked stair.
2. **Hub size.** hs as 7.3 step 1; cap = max(1, a div 2) (room 1's half side in steps). Hewn hold: hf = hr = min(cap, hs + [P ≥ `quarter_pop_3`]). Rough hold: hf = min(cap, max(1, hs − 1 + pick(draw(K_S, w, κ, 4096 λ + 4089, 0), 3))) and hr the same with k = 1 (a den, not a square). Candidates f ∈ [i − hf, i + hf), r ∈ [j − hr, j + hr) for (i, j) = W_k + (di, dj), (di, dj) in the order (max(|di|, |dj|), dj, di), max(|di|, |dj|) ≤ `hold_hub_search`; the first that fits. None: the level is bare as in 7.3. Role 5.
3. **Form.** The forms of a hewn hold are (1 cross, 2 spine); of a rough hold (3 burrow, 4 run). The first population level that gets a hub takes the form at position pick(draw(K_S, w, κ, 4096 λ + 4090, 0), 2) of its list; every later one takes the other form than the nearest hubbed population level above (no draw). So two added levels of one hold never share a form. (With `quarter_levels_max` 3 a hold has at most two.)
4. **Arms.** ρ = pick(draw(K_S, w, κ, 4096 λ + 4092, 0), 4) (the key of 7.3 step 2); side_j = (ρ + c_j) mod 4 with c = (0, 2, 1, 3), so the first two arms leave the hub on opposite sides. In arm order j = 0 … n_g − 1, legs in order:

| Form | Arms 0 and 1 | Galleries j ≥ 2 |
| --- | --- | --- |
| 1 **cross** | one leg from the hub on side_j, centred; len(reach(hub, side_j), 700, 1000, kit) | the same |
| 2 **spine** | one leg from the hub on side_j, centred; len(reach(hub, side_j), 800, 1000, kit) | a **cross gallery**, one leg: from the far end of leg 1 of arm j mod 2, direction (side_{j mod 2} + 1 + 2 × pick(draw(K_S, w, κ, b_i, 2), 2)) mod 4; len(reach(parent, direction), 500, 1000, kit) |
| 3 **burrow** | two legs, three when n_g = 2. Leg 1 from the hub on side_j, drawn slide, len(reach(hub, side_j), 400, 700, short). Leg 2 from leg 1's far end in direction turn_j, len(reach(leg 1, turn_j), 500, 1000, short). Leg 3 from leg 2's far end in direction side_j, len(reach(leg 2, side_j), 500, 1000, short) | as arms 0 and 1 |
| 4 **run** | three legs as form 3, with the per-mille ranges 300–600, 400–800 and 600–1000 | a **spur**, one leg: its parent is leg 2 of arm j mod 2, else (that leg not laid) leg 1 of that arm; from a drawn place; direction (side_{j mod 2} + 2 × pick(draw(K_S, w, κ, b_i, 2), 2)) mod 4 off a leg 2, (side_{j mod 2} + 1 + 2 × pick(…)) mod 4 off a leg 1; len(reach(parent, direction), 300, 700, short) |

   **turn_j**: for arm 1 when leg 2 of arm 0 was laid: (turn_0 + 2) mod 4, so the two arms end on opposite sides and the level is a Z, not a U. Otherwise, with e₊ = reach(leg 1, (side_j + 1) mod 4) and e₋ = reach(leg 1, (side_j + 3) mod 4): (side_j + 1) mod 4 when e₊ > e₋, (side_j + 3) mod 4 when e₊ < e₋, and (side_j + 1 + 2 × pick(draw(K_S, w, κ, b_i of leg 2, 2), 2)) mod 4 when equal. The b_i of a draw is that of the leg being laid.

5. **Room size from the hold's own rows.** Over the hold's roomed lot rows (the role-6 plan rooms of H1, any level), with long_i and short_i the longer and shorter side of each stored rectangle in metres and "median" the lower median (the element at position (n − 1) div 2 of the ascending list, from 0): **ref_long** = min(`hold_row_long_max`, max(2, (median long + 1) div 2)) steps, **ref_deep** = min(`hold_row_deep_max`, max(1, (median short + 1) div 2)) steps. A hold with no roomed row: ref_long = min(`hold_row_long_max`, sc(`room_max`)), ref_deep = min(`hold_row_deep_max`, sc(`room_min`)).
6. **Quarter rooms** n = 0 … n_r − 1 (role **6**): along its parent's wall a = max(2, (ref_long × (500 + pick(draw(K_S, w, κ, b_i, 0), 701))) div 1000), away from it d = max(1, (ref_deep × (600 + pick(draw(K_S, w, κ, b_i, 1), 601))) div 1000). Two rounds of attempts t = 0 … `attempts` − 1, the first with (a, d), the second with (max(2, a div 2), d), both with the same draws: the parent g = the placed legs of the level in placement order, picked by pick(draw(K_G, w, κ, b_i, 8t + 1), their count); a is cut to g's length; σ = base + 2 × pick(draw(K_G, w, κ, b_i, 8t + 2), 2), base 1 when g runs in direction 0 or 2, else 0; (wf, wr) = (a, d) for σ 1 and 3, (d, a) for σ 0 and 2; γ = 0; the slide by draw (K_G, w, κ, b_i, 8t + 4) over the range of P6-09 7.3. With no leg placed the parent is the hub and σ = pick(draw(K_G, w, κ, b_i, 8t + 2), 4). The first attempt that fits places it, with a door; none in either round: dropped (counted). `lots` = max(1, (wf × wr) div `HOLD_LOT_STEPS`).
7. **Strongroom** (9.2), then **loops**: P6-09 7.9 over the added rooms of the level, with the kit's `loops_max` and `loop_permille` in a hewn hold and with `hold_rough_loops` and `hold_rough_loop_permille` in a rough hold (a den that touches two legs often gets a second door, so a warren's passages loop). Then step 5 of 7.3.

**(r4) A den's least depth** (critic R3). In step 6, in a **rough** hold, the depth reads d = max(`hold_den_deep_min`, (ref_deep × (600 + pick(draw(K_S, w, κ, b_i, 1), 601))) div 1000). The draw and its key are unchanged; only the lower bound moves from 1 to `hold_den_deep_min` (shipped 2: no den is a 2 m strip beside its gallery; absent 1: the r3 rule). The same d serves both rounds. A hewn hold keeps max(1, …): it has no 2 m room at r3. The bound is not capped by `hold_row_deep_max`; when ref_deep × 1.2 is below it, the bound wins (invariant 12 as amended). Chambers (7.5) and the strongroom are not quarter rooms and are untouched. **(r5, L-49)** As built: the bound acts on the quarter rooms of population levels only, and "rough" is decided by the same test that gives the hold's quarter levels their rough outlines (7.3 step 5). A den's side along its parent is at least 2 steps by step 6 in both rounds, whatever `hold_den_deep_min` says, so the lesser side of a den is at least min(2, `hold_den_deep_min`) steps: a bound of 3 or 4 guarantees the depth only, and with the shipped 2 no den is under two steps on either side (invariant 19). `hold_row_deep_max` ships **7** (r3: 6), which the r3 calibration tried on all 200 worlds (RH13 64.2%); its absent value stays 6.

What this gives. A dwarven added level is a cross of straight galleries from a square hub, or one long axis with cross galleries at its ends. A warren's is two to four arms that leave a lopsided den off centre and turn once or twice, or one long zigzag run with short spurs. Legs run out to between 30% and 100% of the hall level's reach on their side, so a level spans about what the hall level spans; `hold_reach_permille` is the knob. A warren with rows of 20 by 10 m gets dens of 10 to 24 m by 6 to 12 m (r4: with `hold_row_deep_max` 7, up to 16 m deep where its rows are 14 m or more, and never less than 4 m).

### 7.5 (r3) H8: cellar levels

With `hold_cellars` 1, every cellar level −k (k = Q_P + 1 … Q, downward, after the population levels) is furnished: a hub by 7.4 steps 1 and 2 (with `hold_forms` 0: by 7.3 step 1), two arms of one leg each on sides ρ and (ρ + 2) mod 4, centred, of length kit (len with e = 0; no reach), and `hold_cellar_rooms` **chambers** (role **2**, `lots` 0, ordinary size, P6-09 7.1) placed as the quarter rooms of 7.3 step 3 with the indices of 7.4; then the strongroom (9.2), the loops and the outlines as on a population level. A cellar level has no form and does not enter the form rule of 7.4 step 3. `structures.hold_cellar_levels` += 1 for each one that gets a hub; one with no place for a hub adds to `structures.hold_bare`.

**Why this rule and not another** (RH3). 669 of the 671 used levels with one or two rooms were levels that only a sunk group uses. The sunk parts cannot be fitted on a population level: they sank because they overlap what lies there, and no plan part may be moved or trimmed. Leaving them out would drop dwellings the plan draws. So the level they need is made a floor of its own: a hub the way down arrives in, two short galleries and a few store rooms (not dwellings: a hamlet of 240 people gains cellars, not homes), with the sunk hall or gallery hung from the hub (8.1). With H10 it is also where a strongroom lies. A furnished cellar level tries 1 + 2 + 3 rooms beside its plan rooms, so RH3's "3 or more rooms" holds on every level that is not bare.

With `hold_cellars` 0 a level below −Q_P holds its sunk rooms only, as built.

## 8. H5: links, ways down, order of rows

- **Halls** (P6-09 10.2): a hall on level −1 keeps its plan tunnels (kind 7). A hall that sank: each of its hall tunnels (use 1) becomes a link of the hold's descent kind (shaft when its level is not −2), `a` room 1, `b` the hall, `level` −1, `to_level` its level, `part` the tunnel's seq, one point: the plot's centroid. A loop tunnel (use 2) stays kind 7 with `a` = `b`, on the hall's level.
- **Galleries**: on level −1 a plan tunnel (kind 7, `part` the gallery's seq) from room 1, as built; on a lower level a link of the descent kind (shaft when not adjacent), one point, the gallery's first point, as P6-09 10.3.
- **Lot rows**: a link of kind 7 from the gallery room (`a`) to the row room (`b`), `part` the row's seq, on their level, no points (the geometry is the part's; each dwelling opens on its gallery, `lot_quads`).
- **Hubs**: the hub of level −k is entered by a link of the descent kind with one point, the hub's middle (f0 + f1, r0 + r1), mapped to plan units; `a` the hub of the nearest added level above that has one, else room 1; `b` the hub; a shaft (kind 5) when the two levels are not adjacent.
- **Delving** (P6-09 10.5): the first delving level lies at index −max(Q, 1) − 1 and is reached by the link at C as built, with `a` the deepest placed hub when there is one, else room 1. Nothing else of 10.5 changes.
- **Room order** (P6-09 12.5, a hold): room 1; plot halls in seq order; each gallery in seq order followed by its rows in seq order; per added level downward: the hub, the galleries, the quarter rooms, in placement order; the delving levels. **Link order**: the entrance; the links of halls in tunnel seq order; per gallery its own link, then its rows' links; per added level: the hub's link, the tree links in room order, the loops; the delving levels. A tree parent always has the smaller seq.
- **Widths** (L-34): a lot row's link has the row part's width; a sunk hall's descent link has the default width of a descent link, not its tunnel's.

### 8.1 (r3) H8: joins, one way down, order of rows

With `hold_cellars` 1 the bullets above are amended as follows; with 0 they stand as built. **(r4)** With `hold_join_chain` 1 (shipped) the bullets "Joins", "Join covers" and "Room order" below are replaced by 8.2; as written here they are the rule of `hold_join_chain` 0.

- **Hubs first.** The hubs of all levels −2 … −Q are placed before any other added room, downward (each needs only the plan covers of its level and the place of the hub above). A level with no place for a hub is bare; the next hub hangs from the nearest hub above, else from room 1, as built.
- **Joins.** A sunk head h (a hall or a gallery) on a level −k that has a hub H is not reached from room 1. With Z the point the as-built link carries (a hall: the plot's centroid; a gallery: its first point) and N the point of H's stored rectangle [u0, u1) × [v0, v1) nearest to Z, N = (min(max(Z.x, u0), u1), min(max(Z.y, v0), v1)):
  - a gallery: one link of kind **3 passage**, `level` = `to_level` = −k, `a` = H, `b` = h, `part` 0, state 0, two points N, Z; it is h's tree link;
  - a hall: one such link for each of its hall tunnels (use 1) in tunnel seq order, `part` the tunnel's seq; the first is its tree link. A loop tunnel is unchanged.
  The width is the default of a passage (sc(1) × 2 m). The two points are stored also when they are equal, and the passage never winds, also on a rough level. `structures.hold_joined` += 1 per sunk head joined.
- **Join covers.** Before any leg of level −k is laid, each join of the level reserves the cover of a gallery from N to Z of width wd = 2 (section 2: the cells within 1 m of the line). No added room laid after the hub may overlap a join cover. A join may cross another plan room of its level (two sunk groups in line with the hub); that is allowed and the census reports how often (RH15).
- **A level with no hub**: its sunk heads keep the as-built links from room 1.
- So room 1 has at most one way down (to the first hub) on top of the ways to sunk heads of bare levels, and every room of a hubbed level is reached on that level from its hub.
- **Room order**: room 1; the placed hubs, downward; plot halls in seq order; each gallery in seq order followed by its rows; per level −2 … −Q downward: the legs in the order laid, the quarter rooms or chambers in the order laid, the strongroom; the delving levels. **Link order**: the entrance; the hubs' links, downward; the links of halls in tunnel seq order (plan tunnels, joins, as-built descents); per gallery its own link (plan tunnel, join or as-built descent), then its rows' links; per level downward: the tree links of its legs, rooms and strongroom in room order, its loops; the delving levels. A tree parent always has the smaller seq: a hub precedes the sunk heads it carries.
- With `hold_cellars` 0 and `hold_forms` 1 the order of rows is the as-built one, with "the galleries" read as the legs in the order laid.

### 8.2 (r4) H8: chained joins

**Why** (critic R1). At r3 every sunk head is joined to its hub by one straight line from the hub's nearest point. A dwarven hold has a median of five joins, so nearly every dwarven hub level shows a fan of diagonals from one corner of the hub, and 25.7% of the joins run through another plan room with no link to it (RH15, bound 10%): the room graph and the plan disagree. r4 joins each sunk head to the nearest part of its level that is already connected, by a passage along the plan's axes, and ends a passage at the first room it meets. No path search.

With `hold_join_chain` 1 (and `hold_cellars` 1), the bullets **Joins**, **Join covers** and the **room order** of 8.1 are replaced by the rules below; every other bullet of 8.1 stands. With `hold_join_chain` 0: 8.1 as built at r3. Everything here is in plan units (metres), on one hubbed level −k at a time, levels downward, after all hubs are placed and before any leg is laid. The plan's axes are the hold's (the local frame is a quarter-turn of them).

**Terms.**

- **Heads** of the level: its sunk heads, each with its **r3 index** o(h): its position in the order in which r3 stores the heads (8.1: plot halls, then galleries by seq). **(r5)** Exactly: the level's sunk plot halls by part seq, then its sunk galleries by part seq (not the class order of H2).
- **Group** of a head: the head, and for a gallery its row rooms.
- **Ends** of a head h. A hall: one end, z₀ = the plot's centroid (the Z of 8.1). A gallery: z₀ = the part's first point and z₁ = its last point (the Z of 8.1 is z₀); when they are equal, one end. **(r5)** A gallery part with no point has one end, the plan centre C (r3's fallback for Z), as a head and as a target. The **rows** of a gallery are its lot rows that are rooms, in part seq order.
- **Connected heads** P: a list that starts with the hub alone and gains each head as it is joined. **Connected rooms**: the hub, then for each joined head in join order the head and its rows in seq order; this is also their order (and their room seq order, below).
- **Anchor** n(p, z) of a connected head p for an end z. The hub: the clamp N of 8.1, n = (min(max(z.x, u0), u1), min(max(z.y, v0), v1)). A gallery: of its two end points the one with the smaller |z.x − n.x| + |z.y − n.y|, the first point on a tie. A hall: its centroid.
- **Route** (n, z, c). dx = z.x − n.x, dy = z.y − n.y, **D** = |dx| + |dy|. When dx = 0 or dy = 0 there is no corner and only c = 0. Otherwise the corner is K₀ = (z.x, n.y) when |dx| ≥ |dy|, else (n.x, z.y); K₁ is the other of the two; the route runs n → K_c → z in two axis-parallel legs (so with c = 0 it leaves n along the longer span). Its **walk** is the D + 1 lattice points q₀ = z, q₁, …, q_D = n in unit steps from z to the corner and from the corner to n.
- **block**(q): the four cells that touch q: (q.x − 1, q.y − 1), (q.x, q.y − 1), (q.x − 1, q.y), (q.x, q.y).
- **met**(q), for a head h: the set of rooms, among the hub and every plan room of the level (heads and rows, joined or not) outside h's group, whose cover (section 2) holds a cell of block(q).

**A candidate** is (h, e, p, c): an unjoined head h, one of its ends z_e, a connected head p, a corner choice c, with n = n(p, z_e). Its **key** is (D, o(h), e, the position of p in P, c), ascending. Its **trial** walks i = 0, 1, …, D and stops at the first i at which met(q_i) is not empty:

- every room of met(q_i) is connected: the candidate is **clear**; the passage **ends at i**, and its near room **a** is the room of met(q_i) that comes first in the order of connected rooms;
- some room of met(q_i) is not connected: the candidate is **blocked**;
- no such i (possible only when p's cover is empty or does not reach its anchor): clear, ends at D, a = p. **(r5)** This holds for any p: a hall whose centroid lies outside its cover, and a gallery whose cover does not reach its end point (a gallery of width 1 has an empty cover). The join then **starts at `a`'s end point** (the hall's centroid, the gallery's first or last point), not at a cell of `a`'s cover.

**The rounds.** While the level has an unjoined head: take the candidates in key order and join by the first that is clear. When none is clear (**forced**): take the first candidate in key order and walk it again, reading met(q_i) as its connected rooms only; it ends at the first i at which that set is not empty, with a as above, else at D with a = p. A forced join may thus pass rooms of groups joined later with no link to them; this is the only residue (RH15), and such rooms are **passed**. The joined head enters P at its end and its group's rooms become connected. A level always has a candidate (the hub is in P), so every sunk head of a hubbed level is joined, as at r3. **(r5, L-49)** As built: the candidates are rebuilt from P and the unjoined heads and sorted in every round, one head is joined per round, and a candidate blocked in one round is tried again in the next, since the group that blocked it may have been joined meanwhile. A candidate with c = 1 exists only for a route with a corner; the position of p in P is 0 for the hub, then the joined heads in join order. The rooms a forced join passes are counted only at walk points strictly between its ends (0 < j < i), each room once. The tree parent of a joined head is its `a` room.

**The stored join** of head h, ended at i with near room a:

- points, from a's end to h's: q_i; then the corner K_c when it is q_j for some 0 < j < i; then z_e. So two points (one leg, equal points when i = 0) or three (two legs). Every leg is parallel to a plan axis; there is no diagonal.
- a gallery: one link of kind **3 passage**, `level` = `to_level` = −k, `a` = a, `b` = h, `part` 0, state 0; it is h's tree link;
- a hall: one such link for each of its hall tunnels (use 1) in tunnel seq order, all with the same `a` and points, `part` the tunnel's seq; the first is its tree link (as r3). A loop tunnel is unchanged;
- width the default of a passage (sc(1) × 2 m); it never winds, also on a rough level;
- `structures.hold_joined` += 1 per head joined (unchanged in meaning: it equals the sunk heads on hubbed levels).

`a` may be the hub, another head (a hall or a gallery) or a dwelling row of a joined gallery: whatever room the passage reaches first. When i = 0 the two rooms touch and the join is a doorway with two equal points.

**Join cover**: the union of block(q_j) for j = 0 … i. It equals the union of the section-2 gallery covers of width 2 of the stored legs (for an axis-parallel leg between lattice points, the cells within 1 m of the line are exactly the cells that touch a lattice point of it; a zero-length join covers the four cells of block(z)). Each head reserves one cover (a hall's links share it); no added room laid after the hub may overlap it (7.3, 7.4), as at r3.

**Room order.** Room 1; the placed hubs, downward; the plot halls on level −1 or on a level with no hub, in the r3 order; each gallery on level −1 or on a level with no hub in seq order, followed by its rows; then **per hubbed level −2 … −Q downward, its sunk groups in join order** (a hall; a gallery followed by its rows in seq order); then per level −2 … −Q downward the legs, the quarter rooms or chambers and the strongroom as at r3; the delving levels. So a join's `a` always has a smaller seq than its `b`, and "a tree parent always has the smaller seq" holds. **Link order** is r3's, unchanged in rule: the joins keep the places of the as-built links of their heads (halls' links in tunnel seq order, then per gallery in seq order its own link and its rows' links), whatever the join order.

**Choices that r3 made by room seq and that now keep the r3 order** (so that the new room order moves no decision): the great hall's last tie (H3: "smaller seq") and "the first seat hall" (H3, 9.2 item 2) are taken in the r3 order of the hall rooms (room 1, then the plot halls in the order r3 stores them), not by the new seq. Wear draws are keyed by room and link seq and so move in every hold with a join on a hubbed level.

**Wear.** A join is a passage, so 9.1 step 2 takes it as at r3. A head joined to another head's group is that room's tree child: the row or gallery it hangs from cannot collapse while it stands (9.1 step 1: "every tree child collapsed or none"), and a caved-in join cuts off the chain beyond it only when no kept room lies there. Nothing in section 9 changes.

**What this gives.** The head nearest the hub reaches it by a short passage of one or two straight legs; the others hang from a neighbouring gallery end, a hall, or the row they would have run through. Dwarven sunk galleries lie side by side with their inner ends near the centre, so most joins are short stubs between neighbours, and the level reads as galleries tied in a ring about the hub. No join is diagonal, and no join made in an ordinary round runs through a room.

**Readings chosen (r4).**

1. "Nearest already-connected part" is the hub or a joined head; **added legs are not targets**. Joins are laid before the legs, which keep clear of the join covers; a join to a leg would turn that order round and give a head a tree parent of larger seq.
2. Distance is the length of the passage, |dx| + |dy| between an end of the head and the part's anchor, not the gap between covers. A gallery offers both its end points, as an unjoined head and as a target; a hall its centroid.
3. Two legs along the plan's axes, not a straight line: the stored link takes any number of points, and an axis-parallel leg makes the cover test a walk over lattice points with no cross product.
4. A candidate whose first-met rooms are partly unconnected is blocked, not cut at the connected one.
5. A blocked head waits; only when every candidate of the level is blocked is one forced. The forced join is the shortest candidate.
6. The joins of a hall with several hall tunnels stay one link per tunnel with one geometry, as built at r3.

## 9. H6: a fallen hold wears

With `hold_wear` 1 and decay d ≥ 2, P6-09 12.3 applies to a hold as follows:

- Added rooms are ordinary rooms: steps 1 (collapse), 3, 4 and 6 apply to them. Room 1 is kept, as the structure's first room: it never collapses, and it may be damaged by step 6 (L-34).
- Plan rooms never collapse. Step 6 (damage) applies to them: state 1 when chance(draw(K_W, w + 1, κ, room seq, 2), `damage_<d>`).
- Kept rooms and tree paths as built, so the way to every item stays passable.

With `hold_wear` 0: plan rooms and room 1 are never touched (as built); added rooms still follow 12.3, being rooms with `part` 0.

### 9.1 (r3) H9: wear that reads

**Why.** As built, plan rooms never collapse and only a passage (kind 3) can cave in, so a fallen hold of one level shows hatching and no blocked way (8 of 13 fallen holds of seed 2); and wear is all by chance, so a small hold of decay 2 can come out untouched (seed 42 settlement 55: 13 rooms, none damaged; the chance of that is about 5%).

With `hold_wear` **2** (and `hold_rich` 1) and decay d ≥ 2, P6-09 12.3 applies to a hold as in section 9, with these changes:

1. **Step 1 (collapse)** also takes the plan rooms of role **6** (dwelling rows) and role **16** (plan galleries), by the step's own rule and draw: not kept, every tree child collapsed or none, chance(draw(K_W, w + 1, κ, room seq, 1), `collapse_<d>`). So a dwelling row collapses on its own, and a plan gallery only when all its rows have and no item lies beyond it. Room 1 and the plan halls (roles 3, 4, 5 with `part` > 0) never collapse. A plan room that does not collapse may be damaged as in section 9.
2. **Step 2 (cave-ins)** also takes, in the same pass in link seq order and with the same draw (K_W, w + 1, κ, link seq, 3) and chance `cavein_<d>`: every tree link of kind **7** whose `b` is a gallery room (the plan tunnel from room 1 to a gallery cluster). The joins of 8.1 are passages and are taken by the step as built. The condition is the step's: the far room is not collapsed and has no kept room in its subtree. The rooms beyond stay stored, cut off.
3. **The floor**, after step 6, with no draw:
   - **A break.** When no room of the hold is collapsed and no tree link has state 3 (**(r5, L-43)** the whole hold, delving levels included, here and for the break itself): the room of largest seq that step 1 may collapse (not kept, not room 1, not a plan hall, with no tree child) is collapsed, and its links get state 3 (step 4). When there is no such room: the tree link of largest seq that step 2 may cave in gets state 3. When there is neither (a hold of room 1 and halls only, or every room kept): nothing.
   - **A damaged great hall.** When, after that, no room of the hold has state 1: the great hall gets state 1.
   - `structures.hold_wear_floor` += 1 for a hold in which either acted.

The kept rooms and their tree paths are untouched by all three: the floor's room is not kept and has no child, and its link has no kept room beyond it. So **the way to the great hall, to the strongroom and to every item stays passable** (P6-09 invariant 5, ST11); a kept room may be damaged, never collapsed. Every fallen hold (decay ≥ 2) now shows a damaged room, and a collapsed room or a blocked way wherever it has a room or a way that may break.

With `hold_wear` 1: section 9 as built.

### 9.2 (r3) H10: what lies in a hold

**Why holds hold little.** P6-09 11 makes items only from a structure's covered sites, and a hold covers only its member sites: a lair, or a ruin with a `dungeon` row, in a below settlement (P6-09 4.2). A hold with no member holds nothing but a warren's seal. Yet history keeps things in holds that never pass through a covered site: annals of a realm lie at its capital with `site` 0 (kept) or at the capital's ruin site, which is covered only when it has a dungeon row; plundered books and carried rolls lie at a capital with `site` 0; and books and rolls kept at a guild house, library, lore temple or order house lie at a plot site, whose building in a town above ground is the runtime's (P6-09 4.2) but in a hold is a stored hall.

With `hold_items` 1 a hold with settlement u and plan p gets, after the items of P6-09 11 (which keep their order), these rows of `structure_item`. No row of any other table is made or changed, and a row that P6-09 11 already made is not made twice.

1. **Things at a plot of the hold.** For each site x with `structure_site.role` 3 (plot) and `plan` = p whose plot has a room R in the hold (a below plot that H2 gave a level), ascending x: each `spellbook` row with `site` = x (kind **4**, ascending id), then each `chronicle` row with `site` = x (kind **5**, ascending id), in room R.
2. **Things of the settlement.** Each `spellbook` row with `settlement` = u and `site` = 0 (a plundered copy), ascending id (kind 4); then each `chronicle` row with `settlement` = u whose `site` is 0 or a site of u with `structure_site.role` 4 (the plain ruin), ascending id (kind 5): the annals a standing capital keeps or a fallen one left, a plundered or carried roll. Room: the first seat hall (H3), else the great hall.
3. **The strongroom.** When some prize (kind 3) of a member site would lie in a seat hall or the great hall by P6-09 10.7 (not in a horror's chamber; **(r5, L-42)** this is read before the delving levels are laid: a prize is bound for the horror's chamber when the hold has a deep warren with a seal and its site's occupant is of type 2 or 3, and if the gate unit is then dropped the prize lies by 10.7) and some level below −1 has a hub: on the deepest hubbed level, after its quarter rooms or chambers, one room of role **8** (vault), v × v steps with v = sc(`vault`), index 60, by attempts t = 0 … `attempts` − 1: the parent is the placed leg of the level of largest tree depth (ties: the larger seq), the hub when the level has no leg; σ = pick(draw(K_G, w, κ, b_i, 8t + 2), 4); γ = 0; the slide by draw (K_G, w, κ, b_i, 8t + 4); the first attempt that fits places it, with a plain door (state 0, no key). All those prizes then lie in it, and it is their site's goal room. It is a special (no loop, P6-09 7.9). None fits: no strongroom, the prizes stay by 10.7, and no room is counted as dropped. `structures.hold_strongrooms` += 1 when it is placed. The occupant stays where 10.7 puts it. The hub places of all levels depend only on the plan covers and on each other, so they are decided before any other added room in every mode, and the deepest hubbed level is known when it is laid.

So the prize of a taken or fallen hold lies at the bottom of its deepest furnished level, and the way to it is kept open by 9.1; a capital hold holds its realm's annals in its seat hall; a hold's library or guild hall holds its books.

**What cannot be placed here.** A hold with no member site, no book and no chronicle still holds nothing, and that is most fallen holds. An artifact a realm keeps at its capital (`artifact_holding` state 1) cannot be an item: `structure_item.kind` 3 names a `dungeon_prize` row and there is no item kind for an artifact, and a forge or treasury has no room role. Both need a new code value, and a "hoard" for an empty fallen hold needs a new prize source in the `sites` stage (new `dungeon_prize` rows, which move hooks and the findable floor). Neither is done in this stage; see Q-P6-09d-6 and section 25.

## 10. Tuning `derive.structures`

Eight **optional** fields, appended after `great_count` in this order. The shipped file gains all eight; `StructuresTuning{}` still equals the shipped file. A file without a line takes the "absent" value, which gives the 0.59.0 rule. As P6-07b, the content hash covers the values of absent fields.

**L-35, as built:** a default-constructed `StructuresTuning{}` holds the **shipped** values of the eight fields (`hold_rich` 1, `hold_floor` 1, `hold_wear` 1), not the absent ones (0, 0, 0). The lead's earlier ruling (e) asked for the absent values; the engine differs and this is accepted as built. The absent values are applied by the data kind (`kinds_structures.cpp`) when a file lacks a line. No world byte depends on the member initialisers: the loader sets all 50 fields from the record and the reader sets all 50 from meta. A caller that default-constructs the tuning for a data root without the eight lines would get `hold_rich` 1 where the loader gives 0 (audit A5, section 25).

| Field | Range | Shipped | Absent | Use |
| --- | --- | --- | --- | --- |
| `hold_rich` | 0–1 | 1 | 0 | 3; H1 to H5 |
| `hold_floor` | 0–1 | 1 | 0 | 7.1 |
| `hold_room_people` | 1–1000000 | 1000 | 1000 | 7.2 |
| `hold_rooms_min` | 0–16 | 4 | 4 | 7.2 |
| `hold_rooms_max` | 0–16 | 10 | 10 | 7.2 |
| `hold_hub_permille` | 250–1000 | 600 | 600 | 7.3 |
| `hold_hub_search` (steps) | 0–32 | 16 | 16 | 7.3 |
| `hold_wear` | 0–1 | 1 | 0 | 9 |

**(r3) Thirteen more optional fields**, appended after `hold_wear` in this order, and a wider range for `hold_wear`. The shipped file gains all thirteen and `hold_wear = 2`. A file without a line takes the absent value, and the absent values together (with `hold_wear` 1) give r2 as built. L-35 holds for them too: `StructuresTuning{}` holds the shipped values, the data kind applies the absent ones.

| Field | Range | Shipped | Absent | Use |
| --- | --- | --- | --- | --- |
| `hold_wear` (changed) | 0–2 | 2 | 0 | 9 (1), 9.1 (2) |
| `hold_forms` | 0–1 | 1 | 0 | 7.4; H7 |
| `hold_reach_permille` | 500–1500 | 1000 | 1000 | 7.4 len |
| `hold_leg_max` (steps) | 8–64 | 40 | 40 | 7.4 len |
| `hold_hub_shift_min` (steps) | 0–16 | 5 | 5 | 7.4 step 1 |
| `hold_hub_shift_max` (steps) | 0–16 | 10 | 10 | 7.4 step 1 |
| `hold_rough_loops` | 0–4 | 3 | 3 | 7.4 step 7 |
| `hold_rough_loop_permille` | 0–1000 | 600 | 600 | 7.4 step 7 |
| `hold_row_long_max` (steps) | 2–32 | 16 | 16 | 7.4 step 5 |
| `hold_row_deep_max` (steps) | 1–16 | 6 | 6 | 7.4 step 5 |
| `hold_cellars` | 0–1 | 1 | 0 | 7.5, 8.1; H8 |
| `hold_cellar_rooms` | 0–16 | 3 | 3 | 7.5 |
| `hold_sink_levels` (0: `quarter_levels_max`) | 0–6 | 5 | 0 | 5 |
| `hold_items` | 0–1 | 1 | 0 | 9.2; H10 |

**(r4) Two more optional fields**, appended after `hold_items` in this order, and a new shipped value. The shipped file gains both lines and `hold_row_deep_max = 7`. A file without a line takes the absent value; the two absent values with `hold_row_deep_max = 6` give r3 as built (branch commit 46ae7b5f), row for row. L-35 holds: `StructuresTuning{}` holds the shipped values.

| Field | Range | Shipped | Absent | Use |
| --- | --- | --- | --- | --- |
| `hold_row_deep_max` (shipped value changed) | 1–16 | 7 | 6 | 7.4 step 5 |
| `hold_join_chain` | 0–1 | 1 | 0 | 8.2; acts only with `hold_cellars` 1 (and so `hold_rich` 1) |
| `hold_den_deep_min` (steps) | 1–4 | 2 | 1 | 7.4 step 6, rough holds; acts only with `hold_forms` 1 |

**65 fields** (r4). No new order message: `hold_den_deep_min` may exceed `hold_row_deep_max` (the bound wins, 7.4). Both fields are read and echoed whatever the switches say. The corner rule, the two ends of a gallery and the join width of 8.2 are constants.

**63 fields** (r3). `structures_order` gains, after the message below: `hold_hub_shift_min is above hold_hub_shift_max`; `hold_sink_levels is below quarter_levels_max` (only when `hold_sink_levels` is above 0). The seven value fields are read and echoed whatever the switches say. The per-mille ranges of the form table (7.4 step 4), the size ranges of 7.4 step 6, the eight shift directions and the join width 2 are constants. Knobs: `hold_reach_permille` for RH12, `hold_row_long_max` and `hold_row_deep_max` for RH13 and RH6, `hold_sink_levels` for RH5, `hold_cellar_rooms` for RH3; at most three calibration sweeps, then report the miss.

**50 fields at r2.** `structures_order` gains, last: `hold_rooms_min is above hold_rooms_max`. With `hold_rich` 0 the five middle fields and `hold_floor` are read and echoed but change nothing. `HOLD_LOT_STEPS` 4 is a constant. No kit or style field changes; the hold kit's `span_*`, `room_*`, `loops_max` and `loop_permille` now also serve 7.3.

## 11. Streams and keys

No new stream (184). New keys, all on quarter levels of a hold (w = 101), where 0.59.0 drew nothing: K_S (w, κ, 4096 λ + 4092, 0) the side turn; K_S (w, κ, b_i, 0..1) sizes; K_G (w, κ, b_i, 8t + 1, 2, 4); K_W loops and wear by the existing keys; K_O (w, κ, b_i, 0..7) outlines. A level has at most 21 room indices, so key 4092 is free. A delving level's λ follows its index, so where Q differs from 0.59.0's q a delving level is laid with other draws.

**(r3) No new stream** (184). The r3 draws use free keys of streams 181 and 182 on the quarter levels of a hold (w = 101):

| Stream | Key | Draw |
| --- | --- | --- |
| K_S | (w, κ, 4096 λ + 4092, 0) | ρ, as r2 |
| K_S | (w, κ, 4096 λ + 4091, 0), (…, 1) | hub shift: direction, distance |
| K_S | (w, κ, 4096 λ + 4090, 0) | the form |
| K_S | (w, κ, 4096 λ + 4089, 0), (…, 1) | a den's half sizes |
| K_S | (w, κ, b_i, 0) | a leg's kit length; a quarter room's long side; a chamber's wf |
| K_S | (w, κ, b_i, 1) | a leg's per mille of reach; a quarter room's deep side; a chamber's wr |
| K_S | (w, κ, b_i, 2) | a cross gallery's or spur's side; the turn of a leg 2 on equal reach |
| K_S | (w, κ, b_i, 3) | a drawn slide (a leg off a den; a spur's place) |
| K_G | (w, κ, b_i, 8t + 1), (…, 8t + 2), (…, 8t + 4) | attempts of quarter rooms, chambers and the strongroom |
| K_W, K_O | the existing keys | loops, wear, outlines |

Room indices on such a level are 0 to 12, 16 to 31 and 60 (7.4), so b_i never meets the level keys 4089 to 4095, and no draw uses a plan room's index 4000 + n (audit A3 stands as it was: safe as built). The floor of 9.1, the join points, the reach box and the room-size medians use no draw. Keys 4089 to 4091 were unused at 0.59.0 on every level (P6-09 16 uses 4093 to 4095).

## 12. Schema, codes, meta, hash lines

- **Schema 35, no DDL change, no new code value.** Three codes are used more widely, and `schema.md` says so with a changelog row for 0.60.0: `structure_room.role` 16 also in family 5; `structure_room.part` and `structure_link.part` may name a part of kind 12; `structure_room.state` 1 on a plan room. Whether this needs schema 36 is a point for the lead (21 item 1).
- **Meta**: the eight fields and four counters `structures.hold_sunk`, `structures.hold_unroomed`, `structures.hold_bare`, `structures.hold_floored`: **65 keys** (53 + 12), in every world that ran `structures`; with `hold_rich` 0 the counters are 0.
- **`hash --detail` against 0.59.0 on the same seed**: `file`, `table meta`, `table structure_room`, `table structure_link` always; `table structure_level` and `table structure_item` where a hold's levels or room numbers move (expected in nearly every world); `table structure` only where a child mine's `parent_room` moves. Not moving: `schema`, every layer, `structure_kit`, `structure_style`, `structure_digger`, `structure_site`, `site_plan`, `plan_part` and every other table; both history reports differ only in `generator_version`.
- **(r3) Still schema 35, no DDL, no new code value.** The r3 rules use existing codes in more places, and `schema.md`'s note for 0.60.0 lists them with the three above: `structure_room.role` 2 (chamber) and 8 (vault) on a quarter level of a hold; `structure_room.state` 2 on a plan room of role 6 or 16; `structure_link.kind` 3 (passage) between a hub and a plan room, with `part` 0 or a hall tunnel's seq; `structure_link.state` 3 on a kind-7 link; `structure_item` kinds 4 and 5 naming a copy or chronicle whose `site` is 0 or is not a covered site of the structure; hall and quarter levels −4 and −5 of a hold. No table, column, index or code value is added.
- **(r3) Meta**: the thirteen fields and four more counters, `structures.hold_joined`, `structures.hold_cellar_levels`, `structures.hold_wear_floor`, `structures.hold_strongrooms`: **82 keys** (65 + 17). With the switches off the four counters are 0.
- **(r3) Hash lines**: as above; `table structure_item` and `table structure_level` now move in nearly every world.
- **(r4) Still schema 35.** One more existing code in a new place, for `schema.md`'s 0.60.0 note: a `structure_link` of kind 3 in a hold may have a plan room as `a` (a hall, a gallery or a dwelling row of its level), and two or three points. **Meta**: the two fields, no new counter: **84 keys** (82 + 2). `structures.hold_joined` keeps its meaning. **Hash lines against r3 on the same seed**: `file`, `table meta`, `table structure_room`, `table structure_link` in every world with a join or a rough population level (nearly all); `table structure_item` where a room number moves; `table structure_level` where a level's room count moves (a den that now fits or drops); `table structure` only where a child mine's `parent_room` moves.
- The shipped data root's content hash moves (the tuning file), so `p3-01-data.txt`, the pin in `history_alliances_data_test.cpp` and the three `*-worlds.txt` files move with it.

## 13. Reader checks (amendments to P6-09 19)

| # | Change |
| --- | --- |
| ST0 | the 65 meta keys; the new order message |
| ST5 | role 16 in families 4 and 5; `part` a part of kind 7, 11 or 12 (12 only with role 6, 11 only with role 16 when `hold_rich` is 1); a plan room has state 0, or 1 when `structures.hold_wear` is 1 and `decay` ≥ 2; with `hold_rich` 1 a hold has exactly one room of role 3 |
| ST6 | as built for site-owned structures and for holds with `hold_rich` 0. With `hold_rich` 1, for a hold: **no two rooms of one level overlap by their covers** (2), plan rooms included; a gallery and its own lot rows (the rows joined to it by kind-7 links), and two rows of one gallery, are not tested. Message as built: `x<id> rooms <a> and <b> overlap`, the pair of smallest (a, b) |
| ST7 | a kind-7 link's `part` is a kind-11 part, or a kind-12 part with `a` a gallery room and `b` the row's room; a descent link from room 1 may carry `part` > 0 (a sunk hall's tunnel) |
| ST14 | recomputes H1 to H6 under the meta tuning; the four counters match |

**ST5 messages for the great hall (L-33).** A hold with a second room of role 3 gives `structure: x<id> room <seq> is malformed`, naming the second role-3 room; a hold with none gives `structure: x<id> room 1 is malformed`. Both readers give both messages. They are the reader cases `d_st5_two_great` and `d_st5_no_great` of the reference and of the golden file (19 reader cases).

**(r3) Further amendments.** Messages are the checks' own; no new message.

| # | Change (r3) |
| --- | --- |
| ST0 | the 82 meta keys; the two new order messages; `hold_wear` 0 to 2 |
| ST4 | a hold's hall and quarter levels are −1 … −Q gapless with Q ≤ S (5) |
| ST5 | a plan room of role 6 or 16 may have state 2 when `structures.hold_wear` is 2 and `decay` ≥ 2; a plan hall and room 1 never have state 2; roles 2 and 8 may stand on a quarter level of a hold (at most one role-8 room with `part` 0 per hold, only when `structures.hold_items` is 1); `lots` ≥ 1 on an added room of role 6, 0 on roles 2 and 8 |
| ST6 | unchanged in rule; it now also covers legs, chambers and the strongroom |
| ST7 | a kind-3 link of a hold whose `b` is a plan room: `a` is a role-5 room with `part` 0 on the same level (a hub), exactly two points (equal points allowed), `part` 0 for a gallery or a kind-11 part of use 1 whose `ref` is the hall's plot; only when `structures.hold_cellars` is 1. With `hold_cellars` 1, at most one descent link leaves room 1 for a level that has a hub. A kind-7 link may have state 3 only when `hold_wear` is 2, `decay` ≥ 2 and its `b` is a gallery or a collapsed row |
| ST8 | for a hold with `structures.hold_items` 1 the expected items are those of P6-09 11 and those of 9.2 items 1 and 2, by count per kind; a kind-4 or kind-5 item of a hold names a row whose `site` is covered, or a roomed plot site of the hold's plan, or (with `settlement` the hold's) 0 or a role-4 site. `x<id> lacks an item of kind <k>` names the smallest kind that is short |
| ST11 | unchanged; it now also proves the floor of 9.1 cut no item off |
| ST14 | recomputes H1 to H10 under the meta tuning; the eight counters match. The form of a level, the reach box and the room-size medians are not stored and are proved only here |

Three reader cases join the 19 (22 in all): `d_st5_hall_collapsed` (a plan hall given state 2: `x<id> room <seq> is malformed`), `d_st7_join_from_room` (a join whose `a` is a quarter room: `x<id> link <seq> is malformed`), `d_st8_annals_missing` (the annals item of a capital hold deleted: `x<id> lacks an item of kind 5`). Both readers give the same first error.

**(r4) Further amendments.** No new message.

| # | Change (r4) |
| --- | --- |
| ST0 | the 84 meta keys; `hold_join_chain` 0 to 1, `hold_den_deep_min` 1 to 4 |
| ST7 | with `structures.hold_join_chain` 1, a kind-3 link of a hold whose `b` is a plan room (a join): `level` = `to_level`; `a` is on that level, has a smaller seq than `b`, and is the level's hub (role 5, `part` 0) or a plan room (`part` > 0) that is not a row of `b`; **two or three points, and consecutive points differ in at most one coordinate** (no diagonal leg; equal points allowed); `part` as at r3; two joins with the same `b` (a hall's tunnels) have the same `a` and points (**(r5)** as built: each join is compared with every earlier kind-3 link of the structure with that `b`, by `a` and by the stored point blob). With `hold_join_chain` 0: the r3 text (`a` a hub, exactly two points). The "at most one descent link from room 1 to a hubbed level" and the state rule stand |
| ST14 | recomputes 8.2 (the rounds, the near room, the points, the room order) and the den bound under the meta tuning. That a join's `a` is the room first met, that a join is the nearest clear one, and that no ordinary join passes a room are proved only here |

The reader case `d_st7_join_from_room` stands when its `a` is an **added** quarter room (`part` 0, role 6), which no join may name under either rule; the test writer checks which room the case uses. One reader case joins the 22 (**23** in all): `d_st7_join_diagonal` (the middle point of a three-point join moved off both axes: `x<id> link <seq> is malformed`). Both readers give the same first error. **(r5)** As built: all 23 cases pass in both readers; `d_st7_join_from_room` stands unchanged.

ST6 needs the plan parts, which the reader already resolves for ST5. Invariant 3 of section 17 (the great hall is the largest) is proved by ST14 and by the property scan, not by a check of its own.

## 14. Determinism notes

- Integers only. Cover tests in doubled coordinates: |coordinates| ≤ 2 × 4096 + 1; cross products ≤ 2 × 16385² ≈ 5.4 × 10⁸, squared ≈ 2.9 × 10¹⁷; wd² × |d|² ≤ 64² × 5.4 × 10⁸. All int64, no narrowing before the range test.
- Strictness: a centre on a polygon edge, or at distance exactly wd, is not covered, so parts that share an edge never overlap.
- Every order ends in an id or index: groups (class, seq), levels (k), halls (area, the as-built choice, seq), the floor hold (standing, P, settlement id), hub candidates (ring, j, i), gallery lengths (three values in order), attempts (t).
- `div` on negative local coordinates through `plan_div`; `hold_rooms_min` ≤ `hold_rooms_max` is a data check and an ST0 check, and n_r is written min(max, min + x), never `std::clamp`.
- A hold reads only its own plan and settlement, except the floor of 7.1, which is decided in the pre-pass from the settlement table (one sequential scan), so threads change no byte.
- A level bitmap over the hold's box is an implementation choice; the result is the set test of section 2.
- **(r3)** The reach box, reach, len and the room sizes are integers: |local steps| ≤ 2048 + 1, e ≤ 4097, e × `hold_reach_permille` ≤ 6.2 × 10⁶, × pm ≤ 6.2 × 10⁹; ref × per mille ≤ 32 × 1200. All int64; every `div` has a non-negative left side except the floor divisions of the reach box, which go through `plan_div`. Ceiling is written (x + 1) div 2, never a float.
- **(r3)** The lower median is taken from a list sorted ascending by value; equal values are interchangeable, so no tie rule is needed. The list is built in room seq order.
- **(r3)** min and max are written out (min(cap, max(1, x))), never `std::clamp`: `hold_hub_shift_min` ≤ `hold_hub_shift_max` is a data check and an ST0 check, and cap ≥ 1.
- **(r3)** Orders that end in an id or index: the hubs (level downward), hub candidates (ring, dj, di) about W_k, arms (j), legs (m), tried lengths (three values), rounds and attempts (round, t), joins (the room order of their heads; a hall's tunnels by seq), the floor of 9.1 (largest room seq, then largest link seq), the items of 9.2 (site id, kind, row id). The form of a later level is fixed by the form above with no draw.
- **(r3)** The join point N is a clamp of integers; a join cover is the gallery cover of section 2 with wd 2, in the same doubled coordinates.
- **(r4)** 8.2 is integers only: plan coordinates are within ±4096, so D ≤ 16384 and a walk has at most 16385 points; no product is taken (the test is cell membership), so nothing can overflow. Absolute values are written out, never through a float.
- **(r4)** Every order of 8.2 is total: candidates by (D, o(h), e, position of p in P, c), where o(h) and the position in P are distinct per head, e is 0 or 1 and c is 0 or 1; the near room by the order of connected rooms; a gallery's anchor by distance, then the first point. The candidates of a round are rebuilt from P and the unjoined heads in index order, never from a hash container; met(q) is a set test, so the order in which rooms are examined cannot change it. A gallery and its own rows may share cells (ST6's exemption); both then belong to met(q), and the near room is the earlier in the order of connected rooms (the gallery).
- **(r4)** A level bitmap of room ids is an implementation choice for met(q); where two rooms of one group share a cell it must hold both or be consulted per room. The result is the set test of 8.2.
- **(r4)** The den bound is max of two integers, written out (no `std::clamp`): `hold_den_deep_min` may be above ref_deep × 1.2.
- **(r3)** A hold still reads only its own plan, settlement and member sites, and for 9.2 the `spellbook`, `chronicle` and `structure_site` facts of its own settlement, all committed by earlier stages or decided in the pre-pass (P6-09 4.4 step 5); threads change no byte. The spans must be scanned in id order, not through a hash container.

## 15. World report v19

Header `# worldgen report v19`; every v18 line unchanged in form. In `[structures]`, after `child_mines`:

```
hold_rooms = <plan rooms of holds>/<of them lot rows>/<hubs>/<added galleries>/<added quarter rooms>
hold_levels = <hall and quarter levels of holds>/<of them with 5 or more rooms>/<structures.hold_bare>
hold_fit = <structures.hold_sunk>/<structures.hold_unroomed>/<structures.hold_floored>
hold_rooms_p50 = <lower median of room_count over holds>/<smallest>/<largest>
hold_wear = <damaged plan rooms>/<collapsed added rooms>
```

The `holds` line keeps its four counts (its second is still "room 1 has role 3"). Its third count is **holds with quarters on 2 or more levels**: holds whose role-6 rooms lie on at least two distinct levels (L-31; the first build counted holds with a role-6 room below level −1, which is a different number now that lot rows are role-6 rooms on the hall level). With `hold_rich` 0 the five lines are printed with the values the tables give.

**(r3) World report v20.** Header `# worldgen report v20`; every v18 line unchanged in form; the five lines above as r2 but for `hold_wear`, which gains two counts; four new lines after it:

```
hold_wear = <damaged plan rooms>/<collapsed added rooms>/<collapsed plan rooms>/<blocked ways>
hold_shape = <quarter levels of holds with a hub>/<of them with a gallery hung from a gallery>/<structures.hold_cellar_levels>
hold_joins = <structures.hold_joined>/<plan rooms of holds below level -1 whose tree link leaves room 1>
hold_breaks = <holds of decay 2 or more>/<of them with a collapsed room or a blocked way>/<structures.hold_wear_floor>
hold_items = <holds with an item>/<items of kinds 4 and 5 in holds>/<structures.hold_strongrooms>
```

A **blocked way** is a tree link of a hold (the link of smallest seq whose `b` is the room) with state 3 whose two rooms are both not collapsed; a collapsed loop is not one. "A gallery hung from a gallery": a role-16 room with `part` 0 whose tree link's `a` is a role-16 room with `part` 0 (a turn; only forms 2 to 4 have one). In `hold_rooms`, the fourth count is all added gallery rooms (legs) and the fifth all added rooms of roles 6, 2 and 8. All counts come from the tables and the meta counters, with any switch setting.

**(r4)** The header is `# worldgen report v19` (L-38); the lines are those listed above under "v20". `hold_joins` gains a third count, from the tables:

```
hold_joins = <structures.hold_joined>/<plan rooms of holds below level -1 whose tree link leaves room 1>/<joined heads whose join's a is not a hub>
```

A **joined head** is a plan room of a hold whose tree link is of kind 3; a hub is a role-5 room with `part` 0 on a quarter level (impl reading 16). With `hold_join_chain` 0 the third count is 0.

**(r5, L-48, L-50)** The third count is as written here, not "the forced joins" of L-46's summary: a forced join cannot be told from the tables, so the report cannot count it. The line prints three counts in every world, whatever the switches (`x/y/0` with the chain off), so the two-count form shown under "v20" above is never printed.

## 16. Drawing, viewer, 3D (brief)

`render --hold-plan` is unchanged in rule: one panel per level. What it now shows: on the hall level the gate hall, the halls and each gallery with its rows of dwellings, drawn by their plan polygons (P6-09 22 step 2, which gains the kind-12 polygon; role 6 fill); a sunk hall or gallery on the panel of its own level; on each added level the hub (civic-hall fill), its galleries (gallery fill) and quarter rooms, with outlines in a warren; stairs or shafts from hub to hub; hatching on damaged and collapsed rooms of a fallen hold. The pixel hashes of hold pictures move. The viewer needs no code change (check X1 still finds a hold with quarters on two levels). For the 3D track: P6-09 24's "do not build hold interiors yet" is lifted once this stage is merged; a plan room's true shape is still the plan part's.

**(r3)** The picture also shows: a join as a passage line from the hub to the sunk hall or gallery (its two points), dashed when blocked; a collapsed plan row or gallery in the collapsed fill inside its plan polygon; a blocked plan tunnel dashed; chambers in the chamber fill and the strongroom in the vault fill; an item mark in the room that holds one (as site plans draw them). No new colour. For the 3D track and the runtime: a join is a tunnel by record with two end points, cut by the runtime on its level (it may pass another plan room of the level); hubs of neighbouring levels no longer lie one under another, so the way between them is a stair or shaft that arrives at the lower hub's middle; a level's form is not stored, its rooms are.

**(r4)** A join is drawn as the polyline of its two or three points, at its stored width (2 m; the r3 picture widened it into a wedge towards the gallery, critic R1), dashed when blocked. The pixel hashes of every hold picture with a join move. For the 3D track and the runtime: a join is a tunnel of one or two straight legs along the plan's axes, cut on its level between the two rooms its link names; its first point lies at the wall of its `a` room (within 1 m of a cell of it) and its last at the end point or centroid of its `b` room; with the shipped switch it runs through no other room, except a forced join (8.2), which the census counts.

## 17. Invariants (every seed; with `hold_rich` 1)

1. Identity: every layer and table of 0.59.0 other than those of section 12 is byte-identical.
2. **No two rooms of one level of a hold overlap** by their covers (the exemption of ST6 apart); P6-09 invariant 4 stands for part-0 rooms everywhere.
3. A hold has exactly one great hall and no hall larger than it.
4. The sum of `lots` over the plan rooms of a hold equals the dwellings of its roomed galleries' lot rows; every added quarter room has `lots` ≥ 1.
5. Every room of a hold is reached from the entrance; every added level with a hub has at most 4 added galleries and at most `hold_rooms_max` added quarter rooms, each opening off a gallery or the hub.
6. A plan room is never collapsed; with `hold_wear` 0 it is intact. The way to every item is passable (P6-09 invariant 5).
7. `site_plan` and `plan_part` are untouched; a plan part gives at most one room.
8. With `hold_rich` 0 and `hold_wear` 0 the nine tables equal those of 0.59.0.
9. Every table equals the recomputation (ST14), at any thread count, on every platform.

**(r3)** Amended: in 5, "at most 4 added galleries" reads "at most 12 added galleries (legs) and at most one strongroom", and a chamber counts as a quarter room of a cellar level. In 6, with `hold_wear` 2 a plan room of role 6 or 16 may be collapsed; room 1 and the plan halls never are. In 8, "the r3 fields absent and `hold_wear` 1" gives the rows of r2 as built. New, with the shipped switches:

10. Every hall or quarter level of a hold that holds a room has a hub, unless the level is bare (counted in `structures.hold_bare`); every sunk head on a hubbed level hangs from that level's hub by a passage; room 1 has at most one descent link to a hubbed level.
11. Two population levels of one hold never have the same form (proved by ST14), and each hub was sought about a centre at least `hold_hub_shift_min` steps from the hub above on some axis.
12. No added room overlaps a join cover of its level; every leg is 1 step wide and at most `hold_leg_max` steps long; every added quarter room is at most `hold_row_long_max` × 1.2 by `hold_row_deep_max` × 1.2 steps.
13. Every hold of decay ≥ 2 has a room of state 1 or 2; it has a collapsed room or a blocked tree link unless every room other than room 1 and the plan halls is kept and every gallery tunnel and join leads to a kept room.
14. No kept room is collapsed and no tree link of a kept room has state 3 (P6-09 invariant 5), the strongroom and the great hall included.
15. Every `spellbook` and `chronicle` row named by 9.2 items 1 and 2 is exactly one `structure_item` row of its hold; no item of 9.2 names a row that does not exist; a hold has at most one strongroom, on its deepest hubbed level, and then every prize of 9.2 item 3 lies in it.
16. No plan group is unroomed while a level −1 … −S is free for it; level indices of a hold stay within −9 … −1.

**(r4)** Amended, with `hold_join_chain` 1: in 10, "hangs from that level's hub by a passage" reads "is reached from that level's hub by following the `a` rooms of joins and the tree links of rows, on its own level"; in 12, the depth bound reads "at most max(`hold_den_deep_min`, `hold_row_deep_max` × 1.2) steps". In 8, "the two r4 fields absent and `hold_row_deep_max` 6" gives the rows of r3 as built. New, with the shipped switches:

17. Every join has two or three points and no diagonal leg; its `a` is the hub of its level or a plan room of that level outside `b`'s group, with a smaller seq than `b`; a cell of block(first point) lies in `a`'s cover, or **(r5)** the first point is an end point of `a` (a hall's centroid, a gallery's first or last point): the "no such i" case of 8.2, for a hall whose centroid lies outside its cover and for a gallery whose cover does not reach its end point (r4 named the hall only).
18. No join made in an ordinary round has, at a walk point strictly between its two ends, a block cell in the cover of a room outside `b`'s group (proved by ST14 and by the reference's scan; a forced join may, and the census counts them). **(r5)** The rooms meant are the hub and the plan rooms of the level other than `a`; added rooms are not counted, since invariant 12 keeps them off join covers.
19. **(r5, L-49)** In a rough hold the lesser side of every added quarter room of a population level is at least min(2, `hold_den_deep_min`) steps (its side along the parent is at least 2 steps by 7.4 step 6 whatever the field, its depth at least `hold_den_deep_min`). r4 wrote "at least `hold_den_deep_min` steps on both sides when `hold_den_deep_min` is at most 2", which is the same for 1 and 2 and said nothing for 3 and 4.

## 18. Targets (1024 defaults; A seeds 0 to 99, B 100 to 199; 2048 seeds 0 to 9 reported)

Measured with the shipped values, with no tuning change (one sweep), on the 200 default worlds; "A; B" in the last column (`docs/reviews/p6-09d-calibration.md`).

| # | Target | Bound | Measured (A; B) |
| --- | --- | --- | --- |
| RH1 | invariants 1 to 9 | hard, every world of A and B and seed 3 at 2048 | met in A and B: 0 differences and 0 invariant problems in 200 worlds. Seed 3 at 2048 **not measured** in the calibration (the slow entry holds it) |
| RH2 | rooms per hold by population, pooled, by people (0.59.0: goblin 5 in every band, dwarven 11 to 16) | under 1,000: median at least 8; 1,000 to 2,999: median at least 15, none below 9 where the level is not bare; 3,000 and more: median at least 28; at most 200 in one hold (SS4 stands) | met. Under 1,000: median 12; 12. 1,000 to 2,999: median 21, fewest 15; 21, fewest 16. 3,000 and more: median 37, fewest 32; 37, fewest 30. Most in one hold 67; 68. By people, pooled (race 2 and race 3 of the `structure` rows): 12 and 17, 21 and 28, 37 and 43 |
| RH3 | used levels (hall and quarter levels of holds) | at least 90% hold 5 or more rooms, at least 98% hold 3 or more; `hold_bare` 0 in at least 99% of worlds | 5 or more: 96.1%; 96.8%, met. 3 or more: 97.3%; 97.8% (97.6% pooled), **missed, not restated** (below). `hold_bare` 0 in every world, met |
| RH4 | witness | seed 2 settlement 12 (4,959 people): three levels, at least 6 rooms on each, at least 30 in all | met: levels of 13, 12 and 12 rooms, 37 in all |
| RH5 | overlap | none in any world (hard, ST6); `hold_unroomed` at most 1% of below parts pooled and 0 in at least 90% of worlds; `hold_sunk` reported by people | no overlap, met. `hold_unroomed` 26 of 129,228; 26 of 134,794 below parts (0.02%), met. 0 in 85%; 85% of worlds, **missed, not restated** (below). `hold_sunk` 4,417; 4,780 (median 38.5; 42 a world, most 143); a level deeper than the people give in 659 of 2,330 holds under 1,000 people, 365 of 7,507 from 1,000 to 2,999, none of 2,926 above |
| RH6 | added rooms dropped | at most 10% of those tried; SS5 (5% over all structures) stands | met: 2.9%; 3.1%. SS5 0.9%; 0.9% |
| RH7 | **floor (the poorest world)** | every world: a hold with at least 2 levels of 6 or more rooms each and at least 20 rooms in all. `hold_floored` is reported (expected 0: every world of A and B already has a hold of two levels). Validation names the poorest world and its largest hold | met in 200 of 200 worlds; `hold_floored` 0 in every world. Poorest world: seed 169, best hold settlement 25 (4,015 people): levels of 14, 12 and 12 rooms, 38 in all. Poorest of A: seed 17, settlement 22 (6,815 people): 12, 15 and 15 rooms, 42 in all |
| RH8 | wear | among holds of decay ≥ 2: at least 80% show a damaged or collapsed room (0.59.0: 1 of 85); damaged plan rooms 15 to 50% | met: 98.6% of 1,209; 98.9% of 1,109. Damaged plan rooms 39.3%; 40.8% |
| RH9 | size | the nine tables at most **256 KB** at the median and **512 KB** at most (SS12's bounds stand; 0.59.0: 110 and 212; estimate here about 200 and 400); the world file at most 160 KB larger than 0.59.0 at the median; outline blobs at most 15% | met: median 174; 184 KB, most 348; 352 KB. World file +66; +68 KB at the median (most +148 KB). Outline blobs 6.4%; 6.5% |
| RH10 | time | `generate` at most +0.3 s of processor time at 1024; `StructureIndex::load` at most 200 ms (restated from 120 ms: ST6 reads covers), `verify` at most 800 ms | `generate` met: seed 42, 27.46 s against 27.46 s at 0.59.0. `load` and `verify` **not measured** (no command prints them; the whole `report` of seed 42, which runs `verify`, takes 1.04 s of processor time) |
| RH11 | older targets | SS3, SS5 to SS17 re-measured and reported; SS9's "quarters on two or more levels in 60% of worlds" stands; SS16 is re-measured with holds in it | as at 0.59.0 and inside their bounds, but for the mine passage below. SS3 160; 175. SS9 quarters on two or more levels in 100% of worlds (83.2%; 85.3% of holds). SS16 with holds: collapsed 12.2%; 12.9%, damaged 34.0%; 34.1% |

`hold_room_people`, `hold_rooms_min` and `hold_rooms_max` are the knobs for RH2 and RH9, in that order; at most three calibration sweeps, then report the miss.

**The two misses (r2, as measured).** Neither bound is restated. At r2 both were carried to a follow-up stage; **(r3)** both are fixed in this stage (18.1). The three knobs act only on the added levels and move neither.

- **RH3, 3 or more rooms on 97.6% of used levels against 98%.** Of 27,435 used levels 671 hold one or two rooms. 669 of them are **sunk-only levels**: levels below −Q_P that exist only because a sunk group took them (H2); they hold that group's rooms and nothing else, since H4 adds a hub, galleries and quarter rooms only on levels −2 … −Q_P. The other two are the hall levels of holds of 96 and 111 people. Of the levels H4 furnishes and the hall levels of larger holds, two of 26,122 hold fewer than 3 rooms. The world critic reads the thin sunk-only levels as a real flaw (a whole floor and its own shaft for one empty corridor), so the bound stays.
- **RH5, `hold_unroomed` 0 in 85% of worlds against 90%.** 30 of 200 worlds have an unroomed group: 52 parts in all, at most 6 in one world (seed 92). An unroomed group is a plan group with no free level within `quarter_levels_max`.

### 18.1 (r3) Targets of the follow-ups

The "Measured" column above is r2's, with the r3 switches off; every target RH1 to RH11 is re-measured with the shipped r3 values on the same 200 worlds and **stands as written**. RH1 covers invariants 1 to 16. **RH3 and RH5 are not restated**: with H8, 98% of used levels must hold 3 or more rooms, and `hold_unroomed` must be 0 in at least 90% of worlds. RH8's first bound becomes hard (below). Measures are taken from the tables: a level's **span** is the sum of the two sides, in metres, of the bounding box of the stored rectangles of all its rooms; a room's **area** is that of its stored rectangle; a **turn** is a gallery hung from a gallery (15).

| # | Target (r3) | Bound | Floor for the poorest world |
| --- | --- | --- | --- |
| RH12 | span of a population level −2 … −Q_P against the span of its hold's level −1 (r2: warrens a median of 0.38 to 0.41, dwarven holds 0.92 to 1.05) | at least 700 per mille on at least 90% of such levels pooled, and on at least 90% of those of rough holds taken alone; no level above 1,500 per mille in more than 2% | in every world at least 75% of the population levels reach 700, and some hold with two or more levels reaches it on every one |
| RH13 | rooms in keeping, rough holds with a roomed lot row and a population level | pooled, the median area of added quarter rooms is at least 60% of the median area of the plan's rows (r2: 24 to 32 m² against 130 to 336 m²); in at least 75% of those holds each population level's `lots` sum to at least 50% of the hall level's (r2: about a sixth each); hewn holds reported | in every world the hold of RH7 has, on each population level, quarter rooms with a median area of at least 40% of its rows' |
| RH14 | likeness. Two population levels of one hold are **alike** when their hub middles lie within 8 m of each other on both plan axes, they have the same number of galleries, and the galleries, paired in descending order of length, have the same long axis and lengths within 25% of the longer of each pair | at most 2% of the holds with two population levels have alike levels (r2: nearly all); at least 90% of the population levels of rough holds have a turn and at most 60% of those of hewn holds; no one recipe (galleries, quarter rooms) on more than 25% of the population levels of rough holds in a world set (r2: 26 of 58 and 48 of 70) | in every world at most one hold has alike levels |
| RH15 | no thin deep level | `hold_joined` equals the sunk heads on hubbed levels (hard, invariant 10); a used level below −1 with fewer than 3 rooms in at most 0.5% of them; cellar levels reported (expected about 700 in 200 worlds), each with at least 3 rooms in 99%; joins that cross another plan room of their level at most 10%, reported | in every world, no hold's deepest used level is a single room |
| RH16 | wear that reads (holds of decay ≥ 2) | a room of state 1 or 2: every hold (hard; RH8's 80% becomes this); a collapsed room or a blocked way: every hold but those invariant 13 excepts, and at least 95% of the one-level holds (r2: 8 of 13 and 8 of 19 had none); `hold_wear_floor` in at most 40% of them (the rule should mostly act by chance, not by the floor); collapsed plan rooms 5 to 35%; SS16 with holds stays in its bounds | the witness: seed 42 settlement 55 shows a damaged great hall and a collapsed room or blocked way; in every world with a fallen hold, each shows both |
| RH17 | items in holds | invariant 15 (hard). Reported, with r2's value beside it: holds with an item (r2: 4 of 79, 0 of 9 and 9 of 79 in seeds 2, 25 and 42), by standing and fallen; capital holds whose realm has annals and that hold them: all; holds with a member-site prize and a hub below level −1 that have a strongroom: at least 90% | in every default world at least one hold holds an item of kind 3, 4 or 5 (expected from the annals of a dwarven or goblin capital; if a world has no such capital the miss is reported, not restated) |
| RH18 | cost of r3 | RH6 (added rooms dropped at most 10% of those tried), RH9 (256 KB at the median, 512 KB at most, outline blobs at most 15%) and RH10 (`generate` at most +0.3 s) hold as written; rooms per hold reported against RH2 (expected about 4 more per population level) | none |

Sweeps: at most three, with the knobs of section 10, then report the miss instead of looping. Validation names the poorest world for RH12, RH13 and RH17 and its hold.

### 18.2 (r4) Targets as measured at r3 and as restated

Measured at r3 with the shipped r3 values on the 200 worlds (`docs/reviews/p6-09d-calibration.md`, "r3 calibration"): RH1 to RH12, RH17 and RH18 met as written (RH3 99.99% of used levels with 3 or more rooms; RH5 no unroomed part in any world; RH12 96.9%; 96.8%). The four rows below are the ones r4 changes; every other row of 18 and 18.1 stands and is **re-measured with the shipped r4 values** on the same 200 worlds, since room numbers, joins and dens move.

| # | r3 measured (A; B) | r4 |
| --- | --- | --- |
| RH13 | median area of added quarter rooms of rough holds 59.9%; 59.9% of the rows' (bound 60%, missed by 0.1 point); with `hold_row_deep_max` 7 on all 200 worlds 64.2%; 64.2% | **bound unchanged (60%)**, to be met by `hold_row_deep_max` 7 and the den bound of 2 steps (which can only raise the median). New, with a floor: **no added quarter room of a rough hold is under 2 steps on either side** (hard, invariant 19; r3: 4.4% were 2 m deep). Reported: the share 4 m deep or less (r3: 28%), expected to stay about a quarter, of which none is now 2 m. The floor's reading stands as calibrated: in every world **some** hold that meets RH7 has, on each population level, quarter rooms with a median area of at least 40% of its rows' |
| RH14 | alike levels 0 of 2,926 holds; a turn on 100% of rough and 20.3%; 21.8% of hewn population levels; the commonest recipe (6 legs, 5 rooms) on 34.3%; 35.3% of rough population levels (bound 25%, missed) | the recipe bound is **restated from 25% to 40%** (the lead, on critic R4: the hubs lie in different places, the arms turn different ways and the legs differ threefold, so one count does not read as sameness). The other bounds and the floor stand. Reported for the floor only: the world with the largest share (r3: 91% in one world) |
| RH15 | `hold_joined` equals the sunk heads (4,441; 4,801); no thin deep level; 1,355 cellar levels, all with 3 or more rooms; joins that cross another plan room 25.6%; 25.7% (bound 10%, missed; dwarven holds 26.5%) | measured anew, from the stored rows: a join **passes** a room when, at a walk point strictly between its two end points, a cell of the block lies in the cover of a room that is neither its `a` nor of its `b`'s group. **By construction 0 for every join made in an ordinary round** (invariant 18); the residue is the forced joins of 8.2. Bound: passing joins **at most 10% pooled and at most 10% of the joins of hewn holds taken alone** (the critic's line), expected far below; diagonal join legs **0** (hard, invariant 17). Reported: forced joins as a share of joins; the share of joins whose `a` is a hub; the most joins with one hub as `a` (the critic asks for at most two on one side of a hub; not a rule here); the longest join. The other bounds and the floor stand |
| RH16 | every fallen hold shows a room of state 1 or 2; a break in all but one (seed 21 settlement 25: room 1 and one hall); the floor acted in 6.1%; 5.0%; collapsed plan rooms 27.2%; 26.2%. The witness, seed 42 settlement 55: four damaged and two collapsed rooms, three blocked links, the great hall intact (the floor did not act) | the witness is **restated** (L-45, critic R5): seed 42 settlement 55 shows **damaged and collapsed rooms**; no great-hall requirement. The floor of the row reads: in every world with a fallen hold, each shows a room of state 1 or 2, and a collapsed room or blocked way unless invariant 13 excepts it. The counts of the witness will differ at r4 (wear draws are keyed by room and link seq, which move); the wording must still hold, and if it does not, validation names another fallen hold of that world and reports it |

One sweep is expected for r4, with no knob change. If RH13 is still missed, the knob is `hold_row_deep_max` (8); if the forced joins pass 10% in hewn holds, report it: there is no knob.

**The two misses of r2.** With the r3 switches off these stand as measured; r3 fixes both by rule (7.5, 8.1 and the sink bound of 5) and section 25 no longer carries them.

**Not measured.** RH1 on seed 3 at 2048 and the 2048 set (seeds 0 to 9); RH10's `StructureIndex::load` and `verify` times; SS17's rich-side share; SS6 with the instrumented reference (1.0% by the census approximation).

**Not traced.** SS17's passage per mine level fell to 374 m (A) and 358 m (B) from 419 m and 418 m at 0.59.0, and the mine family's median rooms rose from 17 and 18 to 19, although this stage should not touch site-owned mines. Both stay inside their bounds. The census script is the same, so the cause is either which structures it now counts as mine levels (child mines of holds) or a merge on the branch.

Other figures: the smallest hold has 2 rooms (seed 21 settlement 25, 96 people, one level); 207 of the 2,330 holds under 1,000 people have fewer than 9 rooms, which RH2 allows.

### 18.3 (r5) Measured at r4

The shipped r4 values (`hold_join_chain` 1, `hold_den_deep_min` 2, `hold_row_deep_max` 7) on the same 200 default worlds at 1024, one sweep, no knob changed (`docs/reviews/p6-09d-calibration.md`, "r4 calibration"). Every world passed the reader, and the reference's `check-world --tuning shipped --cli` gave 0 differences on all 200. **No target is missed.** The bounds are those of 18 and 18.1 as restated in 18.2.

| # | Bound | A (seeds 0 to 99) | B (seeds 100 to 199) |
| --- | --- | --- | --- |
| RH1 | invariants 1 to 19, every world | 0 differences, 0 invariant problems | the same. Seed 3 at 2048 not run |
| RH2 | under 1,000 people: median at least 8 | 13 | 13 |
| | 1,000 to 2,999: median at least 15, none below 9 | 25, fewest 19 | 25, fewest 19 |
| | 3,000 and more: median at least 28 | 43, fewest 29 | 43, fewest 32 |
| | at most 200 rooms in one hold | 73 (seed 74) | 73 (seed 145) |
| RH3 | used levels with 5 or more rooms at least 90% | 99.9% of 13,432 | 99.9% of 14,045 |
| | with 3 or more rooms at least 98% | 13,430 of 13,432 (the hall levels of seed 21 settlement 25 and seed 63 settlement 30, holds of 96 and 111 people) | 14,045 of 14,045 |
| | `hold_bare` 0 in at least 99% of worlds | 0 in every world | 0 in every world |
| RH4 | seed 2 settlement 12: three levels, at least 6 rooms each, 30 in all | 13, 16 and 15 rooms, 44 in all | |
| RH5 | no overlap; `hold_unroomed` 0 in at least 90% of worlds | none; no part unroomed in any world | the same |
| RH6 | added rooms dropped at most 10% of those tried; SS5 at most 5% | 3.2% (2,904 of 90,687); 1.2% | 3.4% (3,274 of 96,884); 1.3% |
| RH7 | every world: a hold with 2 levels of 6 or more rooms and 20 in all | 100 of 100; `hold_floored` 0. Poorest world seed 2 (settlement 12, 44 rooms) | 100 of 100; `hold_floored` 0. Poorest seed 169 (settlement 25, 45 rooms) |
| RH8 | damaged plan rooms 15 to 50% (fallen holds) | 26.1% | 28.1% |
| RH9 | nine tables at most 256 KB at the median, 512 KB at most | 186 KB; 396 KB (seed 73) | 204 KB; 388 KB (seed 196) |
| | world file at most 160 KB larger than 0.59.0 at the median | +82 KB (most +196 KB) | +88 KB (most +184 KB) |
| | outline blobs at most 15% | 7.3% | 7.5% |
| RH10 | `generate` at most +0.3 s of processor time | seed 42: 27.36 s against 27.34 s at r3 | |
| | `StructureIndex::load` 200 ms, `verify` 800 ms | not measured (no command prints them; the whole `report` of seed 42 takes 1.05 s) | |
| RH11 | older targets | SS3 160; SS4 dungeon median 8; SS9 100% of worlds (83.2% of holds); SS14 77%; SS15 97%; SS16 with holds collapsed 17.0%, damaged 31.6%; SS17 passage per mine level 374 m | SS3 175; SS4 8; SS9 100% (85.3%); SS14 82%; SS15 97%; SS16 17.3%, 31.9%; SS17 358 m. As at r3, inside their bounds |
| RH12 | population levels reaching 700 per mille of the hall level's span at least 90% | 97.1% of 6,438 | 97.1% of 6,921 |
| | rough holds alone at least 90%; above 1,500 per mille at most 2% | 96.9%; 0.3% | 96.9%; 0.2% |
| | floor: every world 75%, and a hold with every level | 100 of 100; poorest world seed 7 (45 of 51 levels, 88.2%) | 100 of 100 |
| RH13 | rough holds: median area of added quarter rooms at least 60% of the rows' | 120 m² against 187 m², 64.2% (r3: 59.9%) | 120 against 187, 64.2% |
| | hard floor (invariant 19): no rough den under 2 steps on a side | 0 of 35,977; exactly 4 m on the lesser side 28.6% | 0 of 38,357; 29.2% |
| | each population level's `lots` at least 50% of the hall level's in at least 75% of the holds | 94.8% of 4,448 | 93.9% of 4,644 |
| | hewn holds (reported) | 96 m² against 169 m², 56.8%; 90.8% | 100 against 169, 59.2%; 90.1% |
| | floor: some hold that meets RH7 has quarter rooms at 40% of its rows on each level | 100 of 100 (the hold with most rooms does in 79) | 100 of 100 (80) |
| RH14 | alike levels in at most 2% of holds with two population levels | 0 of 1,359 | 0 of 1,567 |
| | a turn on at least 90% of rough population levels, at most 60% of hewn | 100%; 20.2% | 100%; 22.0% |
| | no one recipe on more than 40% of rough population levels | 34.3% (6 legs, 5 rooms: 1,909 of 5,568) | 35.3% (2,088 of 5,919) |
| | floor: at most one hold with alike levels in a world | 100 of 100; largest one-recipe share in a world 91% (seed 0, 23 levels) | 100 of 100 |
| RH15 | `hold_joined` equals the sunk heads on hubbed levels | 4,441 = 4,441 | 4,801 = 4,801 |
| | a used level below −1 with fewer than 3 rooms in at most 0.5% | 0 of 7,141 | 0 of 7,573 |
| | cellar levels, 99% with 3 or more rooms | 703, all (median 8 rooms) | 652, all |
| | passing joins at most 10% pooled and at most 10% of hewn holds' | 0 of 4,441; hewn 0 of 4,253 (r3: 25.7% crossing) | 0 of 4,801; hewn 0 of 4,666 |
| | diagonal join legs 0 (invariant 17) | 0 | 0 |
| | floor: no hold's deepest used level is a single room | 100 of 100 | 100 of 100 |
| RH16 | fallen holds with a room of state 1 or 2: all | 1,209 of 1,209 | 1,109 of 1,109 |
| | a collapsed room or blocked way: all but invariant 13's exceptions; at least 95% of one-level holds | 1,208 of 1,209 (seed 21 settlement 25); 362 of 363 | all; 328 of 328 |
| | `hold_wear_floor` in at most 40%; collapsed plan rooms 5 to 35% | 6.0%; 27.0% | 5.0%; 25.9% |
| | witness seed 42 settlement 55: damaged and collapsed rooms | five damaged and two collapsed rooms of 31 | |
| RH17 | holds with an item, standing; fallen (reported) | 10.5%; 54.0% (seeds 2, 25, 42: 11 of 79, 2 of 9, 16 of 79) | 10.5%; 53.2% |
| | annals of a capital hold held as items: all | 480 of 480 | 489 of 489 |
| | holds with a member prize and a hub below −1 that have a strongroom at least 90% | 96.4% of 499 | 95.7% of 466 (927 strongrooms pooled, at most 24 in a world) |
| | floor: a hold with an item of kind 3, 4 or 5 in every world | 100 of 100; poorest seed 25 (2 holds of 9) | 100 of 100 |
| RH18 | cost: RH6, RH9, RH10 as written; rooms per hold reported | medians 13, 25 and 43 by the bands of RH2, as at r3 | the same |

**Joins (8.2)**, counted from the stored rows and by the reference's own rounds, which agree: 9,242 joins (4,441; 4,801), equal to `hold_joined`; `a` is the hub for 42.8%; 42.4% (goblin holds 89.5% of 323, dwarven 40.9% of 8,919); three points (two legs) 73.1%; `a` is a dwelling row for 28; 21; the most joins with one hub as `a` 7 (seed 96 settlement 43, level −2); 6; the most in one hold 9; 10; the longest 84 m (seed 18 settlement 30); 76 m. **No forced join occurred in any of the 200 worlds**, and none is known in the eight golden worlds: the forced rule of 8.2 rests on the hand grid `r4_forced` and the vectors only, RH15's residue is 0, and there is no forced-join world to keep as a witness. The critic's "at most two joins on one side of a hub" was not measured by side.

**Other figures.** Dwellings on an added population level, median: warrens 45; 45 (hall level 39), dwarven holds 33; 35 (hall level 6; 5). Levels per hold, pooled: one 1,671, two 7,512, three 3,546, four 26, five 8. Great halls damaged in 40.8%; 43.7% of fallen holds. A sweep world costs 27.2; 27.0 s of processor time at the median.

**Not measured at r4.** RH1 on seed 3 at 2048 and the 2048 set (seeds 0 to 9); `StructureIndex::load` and `verify` times; joins per side of a hub; SS17's rich-side share and SS6 with the instrumented reference.

## 19. Tests

**Entries (new; names as built).** `worldgen-tests-structures-p609d` (file `derive_structures_p609d_test.cpp`; data: the eight fields, absent values, the order message, 65 meta keys; reader: ST5, ST6 and ST7 corruptions, first error from both readers; report v19), `-structures-p609d-unit` (vectors and hand grids), `-structures-p609d-golden`, `-structures-p609d-property` (shipped seeds 0 to 9 at 512 and the fixtures: invariants 1 to 9 by an independent scan, threads 1 and 4; at `hold_rich` 0 it allows rooms of part 0 and of part kinds 7 and 11, L-32), `worldgen-tests-slow-structures-p609d` (identity against 0.59.0 at 1024, seeds 0 and 1; seed 2 at 1024 for RH4; seed 3 at 2048), `worldgen-cli-tests-structures-p609d` (file `cli_structures_p609d_test.cpp`; report v19, `render --hold-plan` with and without `--level`). Nothing is added to an existing entry. 226 default entries, 55 slow.

**Unit vectors.** Covers: a rectangle; a square plot; a rotated plot with a centre on an edge; a gallery along an axis and at 45 degrees, width 2 and 3, a centre at distance exactly wd; a zero-length gallery; an empty cover. n_r and n_g for P = 0, 999, 1000, 2999, 3000, 6000, 10⁶ and for `hold_rooms_min` = `hold_rooms_max` = 0. hs for a = 2, 10, 14, 32 at 250, 600 and 1000. The great-hall order with equal areas.

**Hand grids** (`grids.txt` of a new fixture directory `worldgen/tests/data/holds/`; each a `StructureInputs` by hand): a warren of 400 people (rows as rooms, one level); a warren of 1,000 (hub, 2 galleries, 5 rooms); a warren of 4,959; a dwarven hold whose gallery band crosses a hall (the gallery and its rows sink); two halls one over another (the later class sinks); a below square under room 1 (it sinks; the hub of level −2 moves off centre); a group with no free level at `quarter_levels_max` 1 (unroomed, its mine head gives `parent_room` 1); a seat hall larger than the below square (roles 3, 5); a hub with no place (`hold_hub_search` 0: bare level, the next hub hangs from room 1 by a shaft); a gallery that fits only at a quarter of its length; a level where every quarter room drops; a warren with delving depth 2 (the delving link leaves the deepest hub); a fallen hold of decay 4 (damaged plan rooms, collapsed added rooms, items reachable); the same with `hold_wear` 0; the floor hold (largest of three under 1,000); `hold_rich` 0 (equal to the P6-09 grid of the same plan).

**Reference.** `p6_09_structures_reference.py` gains `use_060()` (the 0.59.0 rules stay runnable), the covers, H1 to H6, the five report lines and the hold picture; `check-world` and `census` learn RH2 to RH9. `p3_data_reference.py` learns the eight optional fields. As built: the reference draws no hold picture, so the pixel hashes of rich holds have no independent source; `check-world` prints each `[structures]` report line that differs instead of only counting them (L-37); its reader cases hold `d_st5_two_great` and `d_st5_no_great` (L-33); `check-world --tuning shipped --cli` gave 0 differences on the 200 calibration worlds.

**Goldens.** New `worldgen/tests/golden/p6-09d-holds.txt` (fields, meta keys, the vectors, the grids, reader corruptions, world cases shipped seeds 0 to 4 at 512 and 0 to 2 at 1024: table hashes, `[structures]` lines, two `--hold-plan` pixel hashes each, one a warren). New identity golden `p6-09d-identity.txt`, recorded from 0.59.0: every `hash --detail` line but those of section 12.

**P6-09 tests and goldens that move.** `p6-09-structures.txt`: the world cases under shipped tuning (`structures-small`, shipped 0 and 1 at 1024: the five table hashes, the meta lines, the `[structures]` lines, hold pictures) are re-recorded from the reference with `use_060()`; the cases of `structures-deep`, `-dug` and `-flat`, whose tuning files keep 42 lines, keep their nine table hashes and move only in meta and report lines (invariant 8 makes this a test). In `derive_structures_p609_test.cpp`: 53 meta keys become 65, 42 fields 50, report v18 v19. The quarter cases q = 1, 2, 3 of the P6-09 unit file stay valid at `hold_rich` 0 and are run so; the eight P6-09 hold grids run at `hold_rich` 0 and `hold_wear` 0 and keep their rows (L-34). `p6-09-identity.txt` stays (it excludes the nine tables). Older goldens by L-M1 only (version constants, header v19, world-file and whole-report hashes, `p3-01-data.txt`).

**Hash cases.** None added when the 23 cases hold a hold with two added levels, a sunk group and a fallen hold with wear; validation reports the witnesses, a missing one adds `p6-holds-1024`. As built: no case was added (23 cases), and the validation review does not report the three witnesses (section 25).

### 19.1 (r3) Tests of the follow-ups

The stage has not merged, so its entries are amended, not doubled; but the two property-heavy ones are split first so that none grows past the others (CLAUDE.md, "split before a stage adds tests").

**Entries.** `worldgen-tests-structures-p609d` gains the data cases (the thirteen fields, their absent values, `hold_wear` 0 to 2, the two order messages, 82 meta keys, 63 fields), the three new reader cases and report v20. `-structures-p609d-unit` gains the vectors and grids below. `-structures-p609d-golden` reads the re-recorded golden. `-structures-p609d-property` becomes `-property-a` (invariants 1 to 9 as now) and a new `-property-b` (file `derive_structures_p609d_r3_property_test.cpp`: invariants 10 to 16 by an independent scan on shipped seeds 0 to 9 at 512 and the fixtures, threads 1 and 4; and the same worlds with the thirteen fields absent and `hold_wear` 1 against the r2 table hashes kept in the golden). `-slow-structures-p609d` gains seed 42 at 1024 (the RH16 witness, settlement 55) and seed 25 at 1024 (settlement 7: two population levels of different form, RH14). `worldgen-cli-tests-structures-p609d`: report v20, a `--hold-plan` picture with a join and one with a collapsed plan row. 227 default entries, 55 slow.

**Unit vectors.** The reach box of a hold facing each of the four ways, with a negative coordinate that is odd (floor and ceiling division); reach for a rectangle inside, on the edge of and outside T on each side; len for e = 0, 1, 20, 4097, at `hold_reach_permille` 500, 1000 and 1500, with base above and below the reach term and the cap `hold_leg_max`; the far-end slide for the four directions; hub shift for each of the eight directions at the least and greatest distance, with `hold_hub_shift_min` = `hold_hub_shift_max`; a den's half sizes at hs 1 (never 0) and at the cap; the form of a second level for each first form; turn_j for e₊ above, below and equal to e₋, and for arm 1 with and without arm 0's leg 2; the lower median of 1, 2 and 5 values; ref_long and ref_deep at the caps and with no row; a and d at the ends of their ranges, with a cut to a short leg; the join point N for Z on each side of, inside and at a corner of the hub; the join cover of a zero-length join.

**Hand grids** (added to `worldgen/tests/data/holds/grids.txt`; each names the switches it sets): one grid per form (cross and spine in a hewn hold of 3,000 people, n_g 3; burrow and run in a warren of 3,000; burrow with n_g 2 and three legs); a warren of 4,959 with two population levels (forms differ, hubs 10 to 20 m apart, RH4's counts restated for r3); a leg that fits only at a quarter of its length, and one that drops with the rest of its arm and its spur; a quarter room placed only in the second round; a hold with no lot row (kit sizes); a sunk gallery on a population level (joined to the hub; no added room on the join); a sunk hall with two hall tunnels (two joins, the first the tree link); a cellar level under a hold of 400 people (hub, two legs, three chambers, the join); a group that needs level −4 (roomed at `hold_sink_levels` 5, unroomed at 0); a cellar level with no place for a hub (bare: as-built links from room 1); two sunk groups in line with the hub (a join that crosses a plan room); a fallen one-level warren of decay 2 where no draw collapses anything (the floor collapses the last row and damages the great hall); one of decay 4 where a plan gallery collapses after all its rows; one where a gallery tunnel caves in and its rows stay stored; a fallen hold of room 1 and one seat hall (no break, the great hall damaged); a hold with an item behind every gallery (nothing may break; invariant 13's exception); a capital hold with annals (kept, `site` 0) and a plundered book in the seat hall; a fallen capital whose plain ruin site holds the annals; a library plot and a guild hall plot with their copies in their own halls; a surface plot of a hill hold with a copy (no item); a member lair with two prizes and a hub on level −3 (strongroom there, both prizes in it, its site's goal room); the same with no hub (prizes by 10.7); the same with a sealed horror (prizes in the horror's chamber, no strongroom); every r3 grid again with the thirteen fields absent and `hold_wear` 1 (equal to the r2 grid of the same plan).

**Reference.** `p6_09_structures_reference.py` gains `use_060_r3()` (the r2 rules stay runnable as `use_060()`, and serve the "absent = r2" cases), H7 to H10 written from this spec alone, the four counters, the report lines of v20, and in `check-world` the invariants 10 to 16; `census` learns RH12 to RH18 and prints, per world, the poorest hold for RH12, RH13 and RH17. `check-world --tuning shipped --cli` must give 0 differences on the 200 calibration worlds before any golden is recorded. `p3_data_reference.py` learns the thirteen optional fields. The reference still draws no hold picture.

**Goldens.** `p6-09d-holds.txt` is re-recorded from the reference with `use_060_r3()`: fields, 82 meta keys, vectors, grids, 22 reader cases, the world cases (shipped seeds 0 to 4 at 512, 0 to 2 at 1024) and, new, the same world cases with the r3 switches off (the r2 table hashes, recorded from the r2 golden and not regenerated: the gate is that those lines do not move). `p6-09d-identity.txt` is unchanged (recorded from 0.59.0). `p6-09-structures.txt`: the shipped world cases are re-recorded (the same lines as at r2); the `structures-deep`, `-dug` and `-flat` cases keep their nine table hashes. Older goldens by L-M1 only (header v20, world-file and whole-report hashes, `p3-01-data.txt`, the pin in `history_alliances_data_test.cpp`, the three `*-worlds.txt` files). The three hold fixtures' 50-line tuning files stay as they are on purpose; the shipped copy in `structures-small` gains the thirteen lines.

**Hash cases.** Validation reports, for the 23 cases, which hold: two population levels, a cellar level with a join, a fallen hold with a collapsed plan row, an item of 9.2 and a strongroom; a missing witness adds `p6-holds-1024`.

**The viewer.** No code change is expected; check X1 must stay green, and `gdext-terrain-check` must pass (it reads no structure table, but the world bytes of its check world move with `meta`).

### 19.2 (r4) Tests of the two rule changes

No new entry (227 default entries, 55 slow). The stage has not merged, so its files are amended.

**Entries.** `worldgen-tests-structures-p609d`: the two fields with their ranges and absent values, `hold_row_deep_max` shipped 7, **65 fields, 84 meta keys**, the reader case `d_st7_join_diagonal` (23 cases), the report header v19 with the three-count `hold_joins` line. `-structures-p609d-unit`: the vectors and grids below. `-structures-p609d-property-b`: invariants 17 to 19 by an independent scan on shipped seeds 0 to 9 at 512 and the fixtures; and the same worlds with `hold_join_chain` 0, `hold_den_deep_min` 1 and `hold_row_deep_max` 6 against the **r3** table hashes (below). Should `-property-b` pass the others in time, the r4 cases move to a `-property-c`. `-slow-structures-p609d`: the seed 42 witness in the wording of 18.2 (a damaged room and a collapsed room in settlement 55; no great hall), and seed 18 at 1024, settlement 23 (the critic's fan of seven joins): no diagonal leg, at most two of its joins with the hub as `a` on level −2 is **reported, not asserted**; asserted: every join's `a` precedes its `b` and invariant 18. `worldgen-cli-tests-structures-p609d`: the `--hold-plan` picture with a join is re-recorded.

**Unit vectors (new).** The anchor of a hub for an end on each side, inside and at a corner (the r3 N vectors, kept); the anchor of a gallery with a tie between its two ends (the first point); the corner K₀ for |dx| above, equal to and below |dy| and for each sign of dx and dy; the walk of a one-leg, a two-leg and a zero-length route (its points in order); block(q) at a negative coordinate; the join cover of a two-leg join against the union of the two section-2 gallery covers of width 2 (equal, cell for cell); the candidate order on a tie in D (o(h), then e, then p, then c); the stored points when the passage ends before the corner (two points), at the corner (two points: the corner is not strictly inside) and after it (three); the den depth at `hold_den_deep_min` 1, 2 and 4 with ref_deep 1, 2 and 7, at both ends of the draw.

**Hand grids (new;** `worldgen/tests/data/holds/grids.txt`**).** Three sunk galleries side by side whose inner ends lie near the hub (the nearest joins the hub, the others chain: two joins with a gallery as `a`; the room order follows the join order, not the gallery seq); a head whose two ends give different parents (the far end is nearer a joined hall); a join that ends at a dwelling row of a joined gallery (`a` a role-6 plan room; three points cut to two); a doorway (i = 0: two heads that touch, two equal points); both corners tried (K₀ blocked by an unjoined group, K₁ clear); a head that waits (blocked in round 1 by a group joined in round 1, clear in round 2); a forced join (two groups each across the other's every route: the shorter is forced and passes the other, which then joins it); a sunk hall with two hall tunnels chained to a gallery (two links, one geometry, the first the tree link); a hall whose centroid lies outside its cover as the target (ends at D, `a` = the hall); a great-hall tie between two sunk halls of equal area whose join order differs from the r3 order (the r3 order decides); a fallen hold where a row that carries a chained head stays while its neighbours collapse; a rough level where the r3 draw gives a den 1 step deep (2 steps at r4, and the grid where the deeper den no longer fits and is placed in the second round or dropped). Each new grid again with `hold_join_chain` 0 and `hold_den_deep_min` 1 (the r3 rule).

**Hand grids that move.** Every r3 grid in which a sunk head lies on a hubbed level with the shipped switches: "a sunk gallery on a population level", "a sunk hall with two hall tunnels", "a cellar level under a hold of 400 people", "a group that needs level −4" (its roomed half), "two sunk groups in line with the hub" (now a chain or a join that ends at the nearer group; it is no longer the crossing witness), the member-lair strongroom grids when their hold has a sunk head, and the r2 grids with a sunk group that r3 re-ran with the switches on. In each the join's `a` and points move, and the seq of every sunk plan room of a hubbed level and of every room after it may move. Every r3 grid of a rough hold with a population level whose tuning takes the shipped values moves where a den's depth draw gave 1 step or ref_deep reaches 7. The 29 r3 twins (thirteen fields absent, `hold_wear` 1) and the 24 r2 grids do not move: a file without the two r4 lines takes their absent values, and `hold_row_deep_max` absent is 6.

**Reference.** `p6_09_structures_reference.py` gains `use_060_r4()`: 8.2 and the den bound written from this spec alone; `use_060_r3()` stays runnable and serves the "absent = r3" cases; `check-world` learns invariants 17 to 19 and the three-count `hold_joins` line; `census` learns RH15's passing joins (by the walk of the stored points), forced joins, the share of joins from a hub, and RH13's hard floor. `check-world --tuning shipped --cli` must give 0 differences on the 200 calibration worlds before any golden is recorded. `p3_data_reference.py` learns the two optional fields.

**Goldens that move.** `p6-09d-holds.txt`: the field and meta-key lines (65, 84), the new vectors, the new grids, the moved grids above, the 23 reader cases, and **every world case recorded with the shipped switches** (seeds 0 to 4 at 512, 0 to 2 at 1024: `structure_room`, `structure_link`, `structure_level`, `structure_item` and meta hashes, the `[structures]` lines, the hold pictures); every r3 golden line of a world or grid that holds a join moves. Kept and not regenerated: the r2 lines (switches off), and, new, **the r3 lines of the same world cases** copied from the r3 golden and compared with worlds made at `hold_join_chain` 0, `hold_den_deep_min` 1, `hold_row_deep_max` 6 (the gate is that these do not move). `p6-09-structures.txt`: the shipped world cases are re-recorded; the `structures-deep`, `-dug` and `-flat` cases keep their nine table hashes and move in meta and report lines only. `p6-09d-identity.txt` is unchanged. With the tuning file: `p3-01-data.txt`, the pin in `history_alliances_data_test.cpp`, the three `*-worlds.txt` files, the fourteen test-root copies of `structures.toml` and the shipped copy in `structures-small` (three changed or new lines); the 42-line and 50-line fixture files stay as they are. No L-M1 stamp moves (generator, schema and report header are unchanged).

**Hash cases.** As 19.1; the witness "a cellar level with a join" reads "a level with a join whose `a` is not the hub".

**(r5) As built** (tests notes 14, integration notes "P6-09d r4 integration"). `grids.txt` holds **124 grids**: the 82 of r3, 14 new grids `r4_<name>` each with its twin `r4_<name>_r3`, and 14 twins `r3_<name>_r3` that keep the r3 rows of the fourteen r3 grids that moved (the r3 unit file reads those, so the r3 hand facts stand as "absent = r3" cases; not asked for above). `p6-09d-holds.txt` holds **29 world cases**; the r3 lines of the shipped world cases are the cases `holds-r3-*`, made with a new fixture root `worldgen/tests/data/holds/holds-r3/` (r3's shipped tuning, a 63-line file), since the three hold fixtures keep 50-line files. New golden line kinds: `vector4`, `grid <name> join`, `case <name> joins4`, `reader d_st7_join_diagonal`. The r4 scan is `derive/p6_09d_r4_checks.hpp`; the r4 cases stayed in `-property-b` (one file, so that it can move to a `-property-c` by one SHARD line). The goldens were recorded from the reference before an r4 engine existed, so without the 200-world gate asked for above; the calibration then gave 0 differences on all 200 worlds and no golden moved. `hold_joins` prints three counts in every case (L-50), so the report lines of the r2 and r3 cases moved too. The slow witnesses (seed 42 settlement 55, seed 18 settlement 23) pass as worded and have no golden line. The reference's default mode is `use_060_r4()` (`--r3`, `--r2` and `--059` select the earlier ones); `p3_data_reference.py --version 0.59.0` refuses the shipped root (unknown key `hold_join_chain`), a form no test uses. No hold picture of the CLI test and no hash case was added; no world is known to hold a forced join.

## 20. Readings and proposals material

- R-1: "a gallery that would cross a hall drops a level" (round 4, "not changed") is read as H2: by true shapes, for halls as for galleries, in a fixed order, with a counted last resort.
- R-2: the lot rows of a gallery are dwellings of the hold and may be stored without adding any; the added rooms of H4 are new dwellings, sized by constant.
- R-3: the great hall is a role, not a part; relabelling moves no room.
- **(r3)** R-4: "fix it now in this track" (Paul, 2026-12-24) is read as: the critic's F1 to F5 and F7 and the two missed targets are in scope; F6 (a room at the end of a bare plan gallery), F8 (drawing) and the recipe of a warren's hall level (a P6-08c plan matter) are not.
- **(r3)** R-5: "kit-driven" difference between the peoples is read as driven by the hold's resolved shape, since a new kit or style field would be a new column.
- **(r3)** R-6: "items history already supplies" is read as rows that already exist and lie in the hold's settlement: nothing is created, and a prize only changes room.
- **(r3)** For the lead to file in `proposals.md`: "Hold follow-ups in P6-09d (r3): cellar levels below the three population levels; plan dwelling rows may collapse; a hold's annals, books and rolls as items; design section 7 should say a hold's lower levels differ by people and are sized from its hall level".
- For the lead to file in `proposals.md`: "Richer holds (P6-09d): added rooms beyond the plan's parts, reversing Q-P6-09-3; design section 7 should say that a hold's lower levels are derived, not planned" and, if item 1 of section 21 is ruled so, "Schema 35 codes widened at 0.60.0".

## 21. Points for the lead

1. **Schema number.** No DDL and no new code value, but three codes are used in new places (12). Written as schema 35 with a `schema.md` note, on the precedent of R-g7 (FA-03a). Schema 36 with no DDL would be the stricter reading of hard rule 7; it would also move the `schema` hash line and every reader's refusal.
2. **The spread of R4-3 is replaced**, not extended: plan galleries stay on the hall level unless they must sink. Lower levels come from H4.
3. **ST6 in `load`** costs cover tests per hold; should RH10's 200 ms be missed, the cover part moves to `verify`.
4. **F4 is taken** (H6), as damage on plan rooms and ordinary wear on added rooms; collapse of a plan gallery is left out (it would cut dwellings the plan still draws).
5. Fixture roots keep 42-line tuning files on purpose (19); the shipped copy in `structures-small` gains the eight lines.

**(r3)**

6. **Report number.** The brief says a changed report needs v20, so the header is v20. v19 never left the branch; by the reasoning that keeps the generator at 0.60.0 it could stay v19 with the new lines. One word from the lead settles it; nothing else depends on it.
7. **Point 4 is reversed**: with `hold_wear` 2 a plan dwelling row, and a plan gallery whose rows have all gone, may collapse. The town plan still draws them; the structure says they are rubble, as it does for every other ruin.
8. **Schema stays 35** on the same reading as item 1, with more codes used in new places (12). If item 1 is ruled the other way, r3 changes nothing in that ruling.
9. **The room order changes** with `hold_cellars` 1 (hubs right after room 1), so wear draws, which are keyed by room seq, differ from r2 in every hold with a hub. No golden of r2 survives with the switches on; the r2 hashes are kept with the switches off.
10. **Bigger dens mean more dwellings.** An added warren level now holds some 50 to 110 dwellings (r2: 8 to 17). This is inside Paul's answer to Q-P6-09d-1; the lead may want to tell him the new figure.
11. **A join is a line by record**, not a carved corridor: it may pass another plan room of its level (RH15 reports how often). Routing it around would need a path search over covers; left out for cost and exactness.
12. **Not taken**: critic F6 (bare plan gallery), the forms "ring" and "two hubs", a use for each hub (no role code), a forge or treasury room (no role code), artifacts as items (no item kind). Listed in section 25 for P6-10.
13. **Entry split**: `-structures-p609d-property` becomes `-a` and `-b` (227 default entries).

Items 6 to 13 are ruled (L-38 to L-41, section 24). **(r4)**

14. **Legs are not join targets** (8.2 reading 1). The lead's decision names "a gallery or leg of the level"; this spec takes the hub and the joined plan parts only, because joins are laid before the legs (which keep clear of them) and a head must have a tree parent of smaller seq. Joining to legs would mean laying the legs first and letting joins cut through or end at added rooms; say so if that is wanted.
15. **The room order changes again** (8.2): sunk groups of a hubbed level are stored in join order after the plan rooms of level −1. Without it a chained head could have a parent of larger seq, which the tree-link rule of P6-09 forbids. The great hall's tie and the first seat hall keep the r3 order so that no decision moves with the numbering.
16. **A residue remains**: when every candidate of a level is blocked, the shortest is forced and may pass a room of a group joined later (8.2). Expected to be rare; not measured. A rule with no residue would need a route search or a tree that enters a group through a row. **(r5)** Measured: no forced join in the 200 default worlds (18.3).
17. **A join may end at a dwelling row** of a joined gallery (the row is the room the passage meets). That is the lead's "ends at that room or gallery and links to it"; a chained hall or gallery then hangs from a dwelling.
18. **The report line `hold_joins` gains a count** (15); the header stays v19.
19. **RH13's floor** is written as the calibration read it ("some hold that meets RH7"), which r3 left to the lead.
20. **Not taken, for P6-10** (the lead, 2026-12-24): critic R2 (warren corridors without dens, and a den count that stops at ten), R6 (the strongroom's place on a cellar level, its size, item marks), R7 (added parts to one side of plan parts), R8 (reading the pictures), and the audit's advisories R3-A1 to R3-A5.

**(r5)** Items 14 to 20 are ruled (L-46 to L-50, section 24): approved as written, with item 18's third count as section 15 words it (L-48).

## 22. Questions for Paul

1. **Q-P6-09d-1 Added quarters hold dwellings.** The new rooms on lower levels are homes the town plan never counted (one per 16 m², so a large warren gains some 40 to 90 dwellings while its recorded population stays the same). *Recommendation:* yes; the plan's people are a figure of history, and the runtime decides how many of the homes are lived in.
2. **Q-P6-09d-2 The great hall is the largest hall.** In a dwarven hold the king's seat hall is often the largest room; it would then be the great hall, and the below square a lesser hall. *Recommendation:* yes.
3. **Q-P6-09d-3 Three levels for now.** A hold keeps at most a hall level and two quarter levels (plus delving levels and child mines). Deeper cities are a later stage. *Recommendation:* keep three here and measure first.

Decided by Paul on 2026-12-23, all three as recommended: added quarter levels hold dwellings (going deeper has no reason to add none); the largest hall is the great hall; three levels for now, to be judged on the flat screen and in the headset.

**(r3) New questions.** Q-P6-09d-4 (when to fix the hold follow-ups) is decided: in this stage (2026-12-24). Two design choices are left; the spec is written on the recommendations.

5. **Q-P6-09d-5 Cellars below the third level.** To give every dwelling the plan drew a room, a hold whose plan parts pile up at one spot may now have a fourth or fifth level of cellars under its three population levels (expected in about 30 worlds of 200, a few holds each). This goes one step past "three levels for now" (Q-P6-09d-3). The other way is to keep three levels and restate RH5 as a share of parts (0.02% are unroomed). *Recommendation:* allow the cellars; they are small, furnished, and where a strongroom lies.
6. **Q-P6-09d-6 What lies in an empty fallen hold.** This stage stores what history already keeps in a hold (annals, books, rolls, the prizes of a lair or ruin in it). Most fallen holds have none of these, so their lower levels have wear and no reward. Giving them one needs something new: either a "hold hoard" prize made by the `sites` stage for a fallen hold with lower levels (new prize rows; hooks and the findable floor move), or an item kind for artifacts a realm kept there (a new code, schema 36). *Recommendation:* take it in P6-10 as a hoard prize for fallen holds with at least one population level, capped per world, and add the artifact item kind in the same schema bump.

**(r4) Decided by Paul on 2026-12-24** (recorded in `docs/design/proposals.md`, last entry):

- **Q-P6-09d-5: allow the cellars.** A hold whose sunk parts pile up at one spot may have a fourth or fifth level of small furnished cellars under its three levels of quarters, as built (`hold_sink_levels` 5). "Three levels" reads as three levels of quarters.
- **Q-P6-09d-6: in P6-10**, not in this stage: an empty fallen hold is given tenants of the middle rank with a modest prize (creatures, bandits or the undead that took the hold over), so that it is worth exploring; a later quest may change the tenants of some. This stage adds no prize row and no code value.

No new question at r4.

## 23. Open items

- **(r4)** With `hold_join_chain` 1 a join runs through no room but for the forced joins of 8.2; a join may end at a dwelling row; added legs are never join targets, so an added level's own galleries reach its sunk parts only through the hub.
- **(r3; r4: the rule of `hold_join_chain` 0 only)** A join may cross another plan room of its level; the hubs of two levels do not line up, so a stair between them is the runtime's to place from the lower hub's middle; a level's form is not stored; legs are straight rooms that turn at right angles, so a warren winds by corners, not by curves (the rough outlines soften them).

- The plan itself still lays overlapping below parts; this stage sorts them onto levels and does not fix P6-08c.
- A sunk hall is reached by a shaft or stair from the gate hall at its centroid; its plan tunnel is no longer walked.
- (r2; with r3 the hubs are offset, 7.4) Hubs stack near the plan centre; an added level has no hall but its hub, and no civic rooms (critic F2's "below-ground civic plots" for the goblin kit is a plan change).
- Small holds under `quarter_pop_2` gain only their lot rows as rooms.
- Not measured before calibration: lot rows per hold, the share of sunk groups, the size estimate of RH9.

## 24. Lead rulings

From `docs/reviews/p6-09-integration-notes.md`, section "P6-09d". Each is written into the section named.

| # | Ruling | Section |
| --- | --- | --- |
| L-30 | The fit test of an added room tests (a) and (b) against the level's added rooms only; a plan room has no local rectangle and is kept clear by its cover. An engine defect, fixed; it moved `structure_room`, `structure_link` and the hold counters in `meta` | 7.3 |
| L-31 | The third count of the report's `holds` line is "holds with quarters on 2 or more levels": role-6 rooms on two distinct levels. No world byte | 15 |
| L-32 | At `hold_rich` 0 a hold's halls and galleries (part kinds 7 and 11) are rooms, as at 0.59.0; the property test allows them | 3, 19 |
| L-33 | ST5's one-great-hall failure has the reader cases `d_st5_two_great` and `d_st5_no_great`, with their messages | 13, 19 |
| L-34 | Three earlier rulings hold as built: the eight P6-09 hold grids run at `hold_rich` 0 and `hold_wear` 0; a lot row's link has the row part's width and a sunk hall's descent link the default width; room 1 of a worn hold may be damaged and is never collapsed | 8, 9, 19 |
| L-35 | `StructuresTuning{}` holds the shipped values of the eight hold fields. This differs from the earlier lead ruling (the absent values) and is accepted as built; no world byte depends on it | 10 |
| L-36 | Compile fixes in the new tests (an ambiguous `vectors()`, references bound to temporaries, a string built from a byte vector). No rule changes | none |
| L-37 | The reference's `check-world` prints the differing report lines | 19 |

**(r4)** Rulings on r3, from the same notes ("P6-09d r3: lead rulings" and "lead confirmation"), and the lead's decisions for r4:

| # | Ruling | Section |
| --- | --- | --- |
| L-38 | The world report stays format v19 with the lines of r3; where the r3 text says v20, read v19 | header, 15 |
| L-39 | Schema stays 35: no DDL and no new code value | 12 |
| L-40 | Accepted as written at r3: plan rows and emptied plan galleries may collapse; the room order of 8.1; the things not taken go to P6-10; the property entry splits. Its acceptance of "a join is a line by record" is **superseded by 8.2** | 9.1, 8.1, 8.2, 19.1 |
| L-41 | Q-P6-09d-5 and 6 were put to Paul with the stage built on the recommendations; both are now decided (22) | 22 |
| L-42 | The strongroom's predicate is read before the delving levels are laid: a prize is bound for the horror's chamber when the hold has a deep warren with a seal and its site's occupant is of type 2 or 3. If the gate unit is then dropped, the prize lies by P6-09 10.7 | 9.2 item 3 |
| L-43 | The wear floor's "no room of the hold is collapsed" and its break cover the whole hold, delving levels included | 9.1 step 3 |
| L-44 | The readings both sides share stand as built: the den's half sizes at key 4089; the reach box's halving; dropped legs counted one each; cellar legs at indices 1 and 4 with no drawn length, also with `hold_forms` 0; the strongroom on a population level when `hold_cellars` is 0; the 9.2 rows after the P6-09 items; join covers kept clear with `hold_forms` 0 too; rough loops only with `hold_forms` 1; `hold_wear` 2 with `hold_rich` 0 acting as 1 | 7.4, 7.5, 9.1, 9.2 |
| L-45 | The seed 42 witness reads "a damaged room and a collapsed room or a blocked way"; r4 words it "damaged and collapsed rooms", with no great-hall requirement | 18.2, 19.2 |
| r4-1 | Joins are chained to the nearest connected part, not fanned from the hub (critic R1), behind `hold_join_chain`, shipped 1 | 8.2 |
| r4-2 | A rough den is at least 2 steps deep (`hold_den_deep_min`), and `hold_row_deep_max` ships 7 (critic R3) | 7.4, 10 |
| r4-3 | RH14's recipe bound is 40%; RH16's witness as L-45 | 18.2 |
| r4-4 | Not taken, for P6-10: critic R2, R6, R7, R8; audit advisories R3-A1 to R3-A5 | 25 |

**(r5)** Rulings on r4, from the same notes ("P6-09d r4: lead rulings on the spec" and "P6-09d r4 integration"); L-46 and L-47 give the decisions r4-1 to r4-4 above their numbers:

| # | Ruling | Section |
| --- | --- | --- |
| L-46 | The r4 spec is approved as written. Accepted readings: added legs are not join targets (joins precede legs; a head joins the hub or an already joined head, or ends at the first connected room it meets); sunk groups are stored in join order, so room seqs and wear draws move against r3 and no r3 golden with a join survives with `hold_join_chain` 1; a join may end at a dwelling row; `hold_joins` prints a third count (its meaning as L-48); RH13's floor reads "some hold that meets RH7"; RH15 keeps its bound of 10% and calibration measures the forced share; RH14's recipe share is 40%. Generator 0.60.0, schema 35 and report v19 stand | 8.2, 15, 18.2, 21 |
| L-47 | Left for P6-10 from the r3 read and audit: critic R2, R6, R7, R8; audit R3-A1 to R3-A5 | 25 |
| L-48 | The third count of `hold_joins` is "joined heads whose join's `a` is not a hub" (section 15), which supersedes L-46's wording "the forced joins": a forced join cannot be read from the tables | 15 |
| L-49 | The readings the engine and the tests share stand as built: the order of heads (sunk plot halls by part seq, then galleries by part seq); a join whose first point touches no cell of `a` starts at an end point of `a`, and a gallery with no point has the plan centre as its one end; the join cover as the section-2 gallery covers of the stored legs; the tree parent of a joined head is its `a`; candidates rebuilt and sorted every round, a blocked candidate tried again each round; one join link per hall tunnel with one `a` and one point list, tested against every earlier join of that `b`; a gallery's rows are its lot rows that are rooms, by part seq; a den is at least two steps on its lesser side whatever `hold_den_deep_min` (shipped 2 or above; exactly min(2, `hold_den_deep_min`)), and the bound acts on rough quarter rooms of population levels only and is not capped by `hold_row_deep_max` | 7.4, 8.2, 13, 17 |
| L-50 | `hold_joins` prints three counts in every world, `x/y/0` with the chain off | 15 |

## 25. Open after this stage

**(r3) Taken into this stage** (Paul, Q-P6-09d-4, 2026-12-24: the hold findings are fixed inside P6-09d, with no follow-up stage of their own):

| Carried at r2 | Fixed by |
| --- | --- |
| RH3, 97.6% of used levels with 3 or more rooms against 98% | H8: a level that only sunk parts use is a furnished cellar level (7.5). Bound as written |
| RH5, no unroomed lot in 85% of worlds against 90% | the sink bound S = `hold_sink_levels` 5 (5). Bound as written; Q-P6-09d-5 |
| Critic F1, added levels are one cross and near copies | H7: a form per level, never the form above; hubs offset 10 to 20 m; drawn lengths (7.4); RH14 |
| Critic F2, a warren's added levels are cramped | H7: legs run out to the hall level's reach; dens sized from the hold's own rows (7.4); RH12, RH13 |
| Critic F3, goblin and dwarven added levels are alike | H7: burrow and run for a rough hold (dens off centre, arms that turn, more loops), cross and spine for a hewn one (7.4); RH14 |
| Critic F4, thin sunk-only levels and a ring of shafts | H8: a hub on every level, sunk heads joined to it, one way down (7.5, 8.1); RH15 |
| Critic F5, wear missing where it should show | H9: plan rows and dead-end galleries collapse, gallery tunnels cave in, a floor of one break and a damaged great hall (9.1); RH16 |
| Critic F7, almost nothing lies in a hold | H10, as far as existing rows go: annals, books, rolls, and a strongroom for member prizes (9.2); RH17. The rest is Q-P6-09d-6 |

**(r4) Taken into this stage from the critic's read of r3:**

| r3 finding | Fixed by |
| --- | --- |
| Critic R1, dwarven joins are a fan of diagonals through the level; RH15's crossings 25.7% against 10% | 8.2: joins chained to the nearest connected part, axis-parallel, ending at the first room met; RH15 as restated in 18.2 |
| Critic R3, sliver dens 2 m deep; RH13 59.9% against 60% | `hold_den_deep_min` 2 and `hold_row_deep_max` 7 (7.4, 10); RH13 with its hard floor (18.2) |
| Critic R4, RH14's recipe share 34 to 35% against 25% | bound restated to 40% (18.2); no rule |
| Critic R5, RH16's witness expects a damaged great hall | witness restated (L-45, 18.2); no rule |

**For P6-10, the phase close:**

- (r4) Critic R2: warren levels are more corridor than dens (30 m of gallery per den; 23% of rough legs with no room; `hold_rooms_max` 10 gives a warren of 19,649 the dens of one of 6,000). Proposed there: a den at the far end of a leg laid with no room, and a count by metre of leg.
- (r4) Critic R6: on a cellar level the strongroom sits against the hub; the vault is 4 by 4 m in every hold; two items in one room are drawn as overlapping discs.
- (r4) Critic R7: in dwarven holds the added parts sit to one side of the sunk plan parts (8.2 ties them by joins; aligning the frame to the plan's longest gallery is not done). Critic R8: a scale bar, items as small marks, a label for the way down.
- (r4; r5: each named) The audit's advisories on the r3 change (L-47), none of which can move a world byte between platforms:
  - R3-A1: with `hold_items` 1 the annals of every capital hold rest on the reader's chronicle fallback, so a world generated `--until structures` from a data root with another `hooks.toml` would fail ST8 or ST14 in the reader; write the hooks fields `derive_chronicles` reads as `structures.*` meta keys, or skip the chronicle part for a world without `hooks`.
  - R3-A2: ST7 accepts a blocked plan tunnel (kind 7, state 3) in a hold with `hold_rich` 0 and `hold_wear` 2, a state the generator never writes; only ST14 refuses it.
  - R3-A3 (restates A3 below): the level keys now start at 4089, so a level of 89 plan rooms would reach them; safe as built.
  - R3-A4: `turn_0` is a sentinel −1 read through `(turn_0 + 2) % 4`, guarded fifteen lines away.
  - R3-A5: the tree of a hold is stated three ways (the room's parent, the link's tree flag, the report's rebuilding from rows) and nothing checks that they agree; the fourth count of `hold_wear` and the second and third of `hold_joins` are report text that rests on it.
- (r5) The audit's advisories on the r4 change:
  - R4-A1: the cost of the join rounds (candidates rebuilt, sorted and walked every round, of the order of H³ walks for H heads) is not bounded or measured; it could lengthen the debug, sanitizer and Windows debug runs.
  - R4-A2: `met` maps a cover to its room by position (the head, then the rows in order), built by two loops over one list; assert the sizes agree or keep the room beside each cover.
  - R4-A3: `hold_den_deep_min` is not tied to `hold_row_deep_max` in the data check; 7.4 and section 10 say that the least depth wins, so only an order message would be new.
  - R4-A4: ST7's agreement test rescans the earlier links for every join (quadratic on `load`) and compares the points as stored blobs.
- (r4; r5: measured) The residue of 8.2: **no generated world holds a forced join** (0 in the 200 calibration worlds, none known in the golden worlds), so the forced rule rests on the hand grid `r4_forced` and the vectors only, and no hash case or slow case can hold one until a world is found. Also: joins to added legs (21 item 14); the critic's "at most two joins on one side of a hub", not measured by side (a hub with 7 joins exists) and not a rule.
- (r4) From the lead's confirmation of L-42 to L-45: a hand grid for L-42's dropped-gate edge, golden lines for the seed 42 and seed 25 witnesses (r5: and for seed 18 settlement 23), and a stored form so that invariants 11 and 16 can be tested outside the reference scan.
- (r4; r5) Empty fallen holds, decided by Paul (Q-P6-09d-6): P6-10 gives an empty fallen hold a tenant of the middle rank and a modest prize, capped per world. The note below says what that needs.
- (r3) Empty fallen holds: a hold with no member site, book or chronicle still holds no item. A hoard prize needs a new source in the `sites` stage, an artifact a realm keeps needs a new `structure_item.kind`, and a forge or treasury needs a room role: all new codes or new rows of other tables (Q-P6-09d-6).
- (r3) World critic F6: a plan gallery with no dwelling row leads nowhere (small holds). Not taken: an added room at the end of a plan gallery of any angle needs a cover search of its own.
- (r3) World critic F3, second half: the warren's hall level is one recipe (one hall, four galleries, eight rows) with far clusters on thin tunnels. That is the town plan of P6-08c, which this stage does not touch.
- (r3) Not built: the forms "ring" and "two hubs"; a use for each hub; a routed join (r4: a join is one or two straight legs to the nearest connected part, 8.2; still no route search).
- (r3; r5) Whatever of RH12 to RH18 is missed after three sweeps, reported and not restated: at r4 none is missed (18.3).

- Audit A1: the burrow joins (`structures_dug.cpp`) and the general `Maker::fits` still read a plan room as a rectangle at the origin, the pattern of L-30. Unreachable with the shipped data (the hold kit has `burrows` 0). Fix the test or let the data check refuse `burrows` 1 for family 5.
- Audit A2: the reader's cover test trusts a gallery's width (section 14 assumes at most 64); a hand-edited world with a huge `plan_part.width` overflows in ST6 instead of being refused. Bound the width in ST5 or the plan check.
- Audit A3: plan rooms take the room index 4000 + n; a level of 93 plan rooms would reach key 4092 of section 11. Safe as built, since no draw uses a plan room's index.
- Audit A4: ST7 does not check the `part` of a descent link (section 13 says only that a descent link from room 1 may carry one); only ST14 ties it to the rules.
- Audit A5: `StructuresTuning{}` and an absent line give different values (L-35); the struct's comment should name both sets.
- Not measured (r5: still so at r4): 2048 worlds (RH1 on seed 3 at 2048 and the 2048 set, seeds 0 to 9); RH10's `StructureIndex::load` and `verify` times (point 3 of section 21 stands until they are); SS17's rich-side share and SS6 with the instrumented reference.
- Not traced: the drop of mine passage per level (374 and 358 m against 419 and 418 m at 0.59.0) and the rise of the mine family's median rooms.
- The hash-case witnesses of section 19 (a hold with two added levels, a sunk group, a fallen hold with wear) are not reported for the 23 cases.
- The reference draws no hold picture.
- World critic F8: a whole-hold picture of a deep hold is unreadable at the default scale (six panels; `--level` works). Drawing only.
- MSVC is proven only by CI.

## Revision notes

- r1 (2026-12-23): first version, from Paul's decision of 2026-12-23, the world critic's F2 to F4 and validation's oddity 1.
- r2 (2026-12-24): as built. Lead rulings L-30 to L-37 written into sections 3, 7.3, 8, 9, 10, 13, 15 and 19 and listed in section 24; the measured values of the 200 default worlds beside targets RH1 to RH11, with the two misses (RH3's three-room share, RH5's worlds with no unroomed lot) stated and carried, not restated; the test entry names as built; section 25, what is open after the stage.
- r3 (2026-12-24): the hold follow-ups taken into this stage (Paul, Q-P6-09d-4: "just fix it now in this track"), from the world critic's review of r2 and the two missed targets. New rules H7 (7.4: a form per added level, hub offset, legs sized from the hall level's reach, dens sized from the hold's own rows), H8 (5, 7.5, 8.1: the sink bound, furnished cellar levels, joins from the hub, one way down, the new order of rows), H9 (9.1: collapse of plan rows and galleries, caved-in gallery tunnels, the wear floor) and H10 (9.2: annals, books and rolls as items, the strongroom). Thirteen optional tuning fields and `hold_wear` 2 (10), free keys of streams 181 and 182 and no new stream (11), 82 meta keys and four counters (12), amended checks ST0, ST4, ST5, ST7, ST8, ST14 and three reader cases (13), world report v20 (15), invariants 10 to 16 (17), targets RH12 to RH18 each with a floor, RH3 and RH5 kept as written (18.1), tests (19.1), points 6 to 13 for the lead (21), questions Q-P6-09d-5 and 6 (22), section 25 rewritten. Generator stays 0.60.0 and schema 35: no table, column or code value is added. Sections not marked (r3) are r2 as built.
- r4 (2026-12-24): the lead's decisions on the world critic's read of r3 and on the r3 calibration. Against r3, exactly: (1) **joins** (new 8.2, behind the new optional field `hold_join_chain`, shipped 1, absent 0 = r3's 8.1): each sunk head of a hubbed level is joined, nearest first by passage length with total tie-breaks, to the hub or an already joined head, by a passage of one or two axis-parallel legs that ends at the first connected room it meets, which becomes the link's `a`; a join link has two or three points and may name a plan room as `a`; the sunk groups of a hubbed level are stored in join order after the plan rooms of level −1; the great hall's tie and the first seat hall keep the r3 order; a forced join is the stated residue. (2) **dens** (7.4): a rough hold's added quarter room is at least `hold_den_deep_min` steps deep (new optional field, shipped 2, absent 1 = r3), and `hold_row_deep_max` ships 7 (absent still 6). (3) **Counts**: 65 tuning fields, 84 meta keys, no new counter, stream, table, column or code value; 23 reader cases (`d_st7_join_diagonal`); ST0, ST7 and ST14 amended; invariants 10 and 12 amended, 17 to 19 new; the report line `hold_joins` gains a third count and the header is v19 (L-38). (4) **Targets** (18.2): RH13 gains a hard floor (no rough den under 2 steps on a side), RH14's recipe bound is 40% (was 25%), RH15's crossings are measured as passing joins with the residue stated, RH16's witness asks for damaged and collapsed rooms and no damaged great hall. (5) **Tests** (19.2): new vectors and grids, the grids and golden lines that move (every r3 golden with a join), the r3 world hashes kept behind the absent values. (6) Rulings L-38 to L-45 written into section 24; Paul's decisions on Q-P6-09d-5 and 6 in section 22; sections 21, 23 and 25 updated. Not taken, for P6-10: critic R2, R6, R7 and R8 and audit advisories R3-A1 to R3-A5. Generator 0.60.0, schema 35 and report v19 stand.
- r5 (2026-12-24): as built; no rule changes against r4 as built and no world byte moves. Lead rulings L-46 to L-50 listed in section 24 (L-48: the third count of `hold_joins` is "joined heads whose join's `a` is not a hub", not L-46's "forced joins"; L-50: three counts in every world). As-built readings written into the rules they touch, each marked (r5): the den bound's scope and the least side min(2, `hold_den_deep_min`) (7.4, invariant 19); the order of heads, a gallery with no point, a join that starts at `a`'s end point, the rounds rebuilt each round, the tree parent (8.2, invariant 17); the rooms a join may pass (invariant 18); L-43 in 9.1 and L-42 in 9.2; ST7's agreement test and the 23 reader cases (13); the three-count line (15); the tests as built (19.2: 124 grids, 29 world cases, the `holds-r3` fixture). The values measured at r4 on the 200 default worlds beside RH1 to RH18 (new 18.3): no target missed, and no forced join in 200 worlds, so that rule rests on the hand grid `r4_forced` and the vectors. Section 25 brought up to date for P6-10 (critic R2, R6, R7, R8; audit R3-A1 to R3-A5 and R4-A1 to R4-A4 named; no world with a forced join; Q-P6-09d-6; 2048 worlds and index times not measured; MSVC proven only by CI), and the mentions of a separate hold follow-up stage removed (Paul: the hold findings are fixed inside P6-09d).
