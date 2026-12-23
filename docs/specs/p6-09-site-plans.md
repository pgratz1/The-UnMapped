# P6-09 Site plans

Status: **r1, 2026-12-22, for approval.** Written on the recommended reading of Q-P6-09-1 to 8 (30), so that work can start.

Baseline: generator 0.58.0 (P6-08d), schema 34, world report v17, history report v23, 180 streams, 18 stages ending `plans, moods, creatures, sky, hooks`, 67 tables, 17 data kinds, 23 `world-hashes.sh` cases, an empty world 86 pages. This stage is generator **0.59.0**, schema **35** (eight new tables, no change to any existing table), world report **v18**, history report v23 unchanged, streams **181 to 183** (183 streams), 19 stages, 75 tables, 19 data kinds. It changes no history byte and no row of any existing table except `meta`. Numbers are assigned at merge; if another stage merges first they move by its count.

Read: P6-00 (3.1 row P6-09, 3.2, 5, 6, 7.1; Q-P6-00-3); design 7 ("Style of built places", "Cities and villages", "Dungeons"), design 5 "The deep"; proposals "Mines at their holds, and underground realms in three dimensions", "References for town and dungeon layout"; P6-04 (5, 6.5, 7.1, 8, 12, 13), P6-04a (4 to 9, 12), P6-06 (`spellbook`), P6-07 (`chronicle`), P6-07a (rock type), P6-08 (2, 6, 13, 16, 17, 23, 29 item 6), P6-08b/c (5.4, 10.2, 10.7, 10.10, 14 to 17, 21, 31 (f)), P6-08a (5, 8, 14.2), P6-08d (form); P5-07 (depths, warrens). Layout generators named in the proposals (room-and-corridor, BSP, cellular caves, ward generators) are method references only; no source was read or linked, and every rule below is our own integer rule.

## 0. Scope and words

A **site plan** is the stored plan of a built place that is not a settlement. The table name `site_plan` is P6-08's and holds settlement plans; it keeps its name and its rows. This stage's tables are named `structure*`, and the text says **structure** for one stored site plan.

In scope: which sites get a structure and which are already covered by a plot of a settlement plan (4); levels, rooms, links and what sits where (5 to 11); dwarven and goblin holds in three dimensions, with mines attached to them (10); entrances on real ground (6); states of ruin (12); kits and styles as data (13, 14).

Not here: meshes, tiles, furnishing, clutter, traps, room names (runtime, from the structure and `layout_seed`); interiors of buildings on town plots (runtime, from the plot, 4.2); townspeople; any history change; P6-09a's monsters; P6-09b's great matter; the 3D drawing of sites (24); far ferry landings (31).

# Part 1. Rules

## 1. Purpose

The runtime builds every dungeon, tower, tomb and hold from stored records and replays nothing. This stage, the pipeline stage **`structures`**, stores for each planned place: its entrance on the ground, its levels, its rooms as integer rectangles in metres, the links between rooms (doors, passages, stairs, shafts, sealed gates), and the room in which each inhabitant, prize, book, chronicle, seal and burial of the earlier tables sits. A join table says, for every built site, whether it has a structure, is a member of one, or is a plot of a settlement plan.

## 2. Terms and inputs

- `div`, `mod`, `rnd(a, n)`, `isqrt`, map metres, anchor, plan units, `O_s`, E (the history's end year): P6-08 2. `plan_wet`, `plan_height_mm` (h): P6-08 6, 17. `draw`, `pick`, `chance`, `stream_key`: P3-02 4.1 as P6-04a uses them. `as_i64`: P6-04 4.
- **Step**: 2 m (`STRUCTURE_STEP_M`, a constant). Room sizes and positions are whole steps in a **local frame** (f forward, r right), f and r integers. A room is a half-open rectangle [f0, f1) × [r0, r1); wf = f1 − f0, wr = r1 − r0.
- **Cardinals** V_0 = (0, −1) north, V_1 = (1, 0) east, V_2 = (0, 1) south, V_3 = (−1, 0) west. **card(V)**: |V_x| > |V_y| gives 1 when V_x > 0 else 3; otherwise 2 when V_y > 0, else 0 (also for the zero vector).
- **Frame** of a structure: entrance point **En** = (`eu`, `ev`) in plan units from its anchor; `facing` d (the cardinal the entrance looks out to); forward φ = (d + 2) mod 4; F = V_φ, R = V_{(φ + 1) mod 4}. Local metres (a, b) map to plan units **En + a F + b R**. A room's stored rectangle is the image of its corners (2 f0, 2 r0) and (2 f1, 2 r1), as (min u, min v, max u, max v). The map is exact (quarter turns only).
- A site's **dungeon row**, inhabitant, goal, prizes: P6-04 8, P6-04a 7. Its **occupant**: `CreatureIndex::occupant_of(site)` (P6-08a 14.2: a tenant or successor creature place, else the dungeon's inhabitant); for a site with no dungeon row, type 8 with the place id when `CreatureIndex::of_site(site)` exists (a haunt), else none. A **sealed horror** is an occupant of type 3.
- **Burial ground**, first tomb: P6-04 6.5. rest(f): P6-04 7.1. Mine **depth** and seal: P6-04 2. **Warren depth** of settlement s: the largest value `depth` of its events of kind 98 `warren_delved`, 0 when none; s is **warren-sealed** when an event of kind 99 names it.
- **Plot of a site** x in plan p: the kind-7 part of p whose `ref` is x and whose `use` is the one of 4.2's table for x's kind; the smallest seq when several. **Below plot**: `PlanIndex::below`. **Centroid** of a plot: (rnd(Σu, 4), rnd(Σv, 4)) of its four points. Plan centre C = (`cx`, `cy`).
- **Below settlement**: a settlement whose plan is not empty, whose founder kit (`site_plan.kit`) has `above` < 1000 and `tunnel` > 0 (P6-08c 10.2), and whose plan has at least one part of kind 11 or one below plot. Shipped: dwarven and goblin places.
- Population P of a settlement at its plan year: P6-08 2.
- Readers used: `HistoryView` and the digest tables, `SiteIndex`, `PlanIndex`, `RoadIndex`, `RockIndex`, `CreatureIndex`, `SpellbookIndex`, `HookIndex` (chronicles). Layers: `elevation`, `water`, `river`, `flow_dir`, `rock_district`.

## 3. Place in the pipeline

- Stage **`structures`**, **after `creatures` and before `sky`**: `… plans, moods, creatures, structures, sky, hooks`. It needs the occupants of `creatures`; `hooks` stays last so that a later hooks change may name a room without moving a stage. `hooks` and `sky` do not read it, so none of their bytes move. `--until creatures` writes no structure; `--until structures` writes everything but sky and hooks.
- It runs only when `history`, `routes`, `sites`, `marks`, `spellbooks`, `rock`, `plans`, `moods` and `creatures` ran in the same run; a missing one is a fatal precondition (as P6-08d R-5).
- Code: `worldgen/src/derive/structures.cpp` (field tables, kits, pre-pass, stage), `structures_ground.cpp` (6), `structures_grow.cpp` (7 to 9), `structures_hold.cpp` (10), `structures_items.cpp` (11, 12), `structures_internal.hpp`, `structure_checks.cpp`, `src/inspect/structures_draw.cpp`, `src/inspect/structures_report.cpp`; data kinds in `worldgen/src/data/kinds_structures.cpp`; public `worldgen/derive/structures.hpp`, `worldgen/stages/structures.hpp`; reader `worldgen/inspect/structure_index.hpp`. The lint's `DERIVE_DIRS` gains the stage header.
- Structures are independent given the pre-pass (4.4), except that a child mine reads its hold's rooms; holds are built first. An implementation may build in blocks on the run's threads as `plans` does; rows are written in id order and no byte depends on the thread count.

## 4. Which sites get a structure

### 4.1 Storage (decision)

**New tables, not rows in `site_plan` and `plan_part`.** The overview (3.1, 6) and P6-08 16 expected codes in the P6-08 tables. As built that does not fit: a structure has levels and a room graph, which `plan_part` (a flat list of outlines with no level and no link) cannot say; `PlanIndex` checks PL1 and PL7 define `site_plan` as exactly the settlements; and new rows there would move the `site_plan` and `plan_part` hash lines, which the identity golden should hold still. So the P6-08 tables are untouched and the new tables refer to them by plan id and part seq (reading R-1). Schema 35 either way.

### 4.2 The classes

Every site of `site` or `derived_site` of kinds 1 to 10, 12, 13, 15 and 16 gets exactly one row of **`structure_site`**. Battlefields (11) and graves (14) get none: nothing is built there (Q-P6-09-5). s is the site's `settlement`; "row" means a `dungeon` row; "plot" the plot of the site in s's plan (2).

| Site kind | Condition, first that holds | Result (`structure_site.role`) | Structure type | Plot use |
| --- | --- | --- | --- | --- |
| 1 lair | s > 0 and s is a below settlement | 2 member of s's hold | (13) | |
| 1 lair | s > 0 | 1 owner | 9 undercroft | |
| 1 lair, 16 den | s = 0 | 1 owner | 7 lair | |
| 2 outpost | always | 1 owner | 6 outpost | |
| 3 mine | always (it has a row) | 1 owner; child of s's hold when s is a below settlement | 8 mine | 28 |
| 4 tower | plot | 3 plot | | 15 |
| 4 tower | s = 0 | 1 owner | 1 tower | |
| 5 shrine | plot / s = 0 | 3 plot / 1 owner | 2 shrine | 24 |
| 6 temple | row (a fallen temple with a relic) | 1 owner | 3 temple | 12 |
| 6 temple | plot / s = 0 | 3 plot / 1 owner | 3 temple | 12 |
| 7 sanctum, refuge | always (it has a row) | 1 owner | 4 sanctum | 25 |
| 8 guild house | plot | 3 plot | | 13 |
| 9 order seat | plot / s = 0 | 3 plot / 1 owner | 5 seat | 14 |
| 10 harbour | plot | 3 plot | | 26 |
| 12 barrow | always | 1 owner | 12 barrow | |
| 13 tomb of a ruler | first tomb of its burial ground / a later tomb | 1 owner / 2 member | 11 necropolis | 16 |
| 13 tomb of a caster | always | 1 owner | 10 tomb | |
| 15 ruin | row, s a below settlement | 2 member of s's hold | (13) | |
| 15 ruin | row | 1 owner | 9 undercroft | |
| 15 ruin | no row | 4 plan (the settlement's plan is its plan) | | |
| 4, 5, 6, 8, 9, 10 | none of the above (in a town, no plot: ended before the plan year, or unplaced) | 5 none; counted in `structures.unplanned` | | |

Besides these, every below settlement gets one structure of type **13 hold**, owned by the settlement (`owner_type` 4), whether it stands or is a ruin (Q-P6-09-7).

**Why plots are not planned twice.** A guild house, temple, order house, library, shrine or harbour house in a town is a plot of P6-08 with its use, size, frontage and street. Its interior is a building of the town and is the runtime's, like every other building on a plot (design 7, tier 2). Storing rooms for it would fix one building's interior while its neighbours stay unfixed. What is stored under a town is what history made a dungeon: a mine, a sanctum, a fallen temple with its relic, a lair in a ruin, the ruin's undercroft, the tombs. Those structures take their entrance from the plot (6.1), so the plan and the structure agree (P6-08 29 item 6).

### 4.3 Structure types

| `type` | Word | What it is |
| --- | --- | --- |
| 1 | tower | a caster's tower in the wild: a core with storeys, a cellar |
| 2 | shrine | a marked place: a court and an altar |
| 3 | temple | nave and sanctuary; a crypt when it is a dungeon |
| 4 | sanctum | a hidden cult's cave or cellar, or a refuge in the wilds |
| 5 | seat | an order's fortress in the wild: gatehouse, halls, keep |
| 6 | outpost | a monster's camp |
| 7 | lair | a cave lair or den |
| 8 | mine | adit and one working level per depth |
| 9 | undercroft | the cellars of a fallen town of a people that builds above ground |
| 10 | tomb | a caster's tomb |
| 11 | necropolis | a settlement's burial ground: one chamber per ruler |
| 12 | barrow | a mound over the dead of a battle |
| 13 | hold | the halls below of a dwarven or goblin place (10) |

### 4.4 Pre-pass and ids

1. Holds: the below settlements, ascending settlement id. Then site-owned structures: the role-1 sites of 4.2, ascending site id. Structure ids 1, 2, … in that order, gapless.
2. **Key** κ and **way** w of a structure, used in every draw: hold: κ = settlement id, w = 101; site-owned: κ = the owner site id, w = 1 (two id spaces, so two ways).
3. **Builder race**: hold and undercroft: the plan's `kit`; tomb and necropolis: the race of the (first) tomb's `founder_civ`; lair and outpost: 0; others: the race of the site's `founder_civ`. A civilization id that names no row reads as 0. Race 0 uses the style row of race 0 (14).
4. **Resolved kit** of a structure: the kit of its type (13) with the style of its builder race (14): every size field x of the kit becomes `sc(x) = max(1, rnd(x × scale, 1000))` when used; `shape` = the style's `built` when the kit's `shape` is 1, else the kit's; `descent` = the style's when the kit's is 0, else the kit's; `storey_dm` and `hall_m` the style's.
5. Order within a structure: 6 (entrance), 5 (levels), 7 to 9 or 10 (rooms and links), 11 (items), 12 (state, decay, wear). The great-dungeon floor (9.5) is decided in the pre-pass, from earlier tables only.

## 5. Levels

Level **index**: 0 at the entrance ground, positive above, negative below. Each level has an **ordinal**: 1, 2, … for the main levels counted inward from the entrance, 0 for the others.

For a site-owned structure with owner x: **T** = x's `dungeon.levels` when x has a row, else 1. For a necropolis: T = max(1, the largest `levels` over its tombs' rows). **Base** b and **top** t: a child mine (10.6): b = the level of its parent room, t = −1; a structure whose entrance is at a plot (6.1): b = 0, t = −1 (it lies under the plot's building); otherwise b = 0 and t = the kit's `top` (0 or −1).

| Levels | Index | Ordinal | Kind |
| --- | --- | --- | --- |
| main, o = 1 … T | b + t − (o − 1) | o | by the table below |
| upper storeys, k = 1 … n_up (kit `core` > 0, t = 0) | k | 0 | 2 storey |
| cellar (kit `cellar` 1, x has no row, t = 0) | −1 | 0 | 3 cellar |

n_up = 0 when the kit's `up_max` is 0; else min(6, max(1, `up_min` + pick(draw(K_S, w, κ, 0, 0), `up_max` − `up_min` + 1) + the style's `storeys_add`)).

Main level kind: type 8: o = 1 gives 5 adit, o ≥ 2 gives 6 working; else resolved shape 2 gives 4 cave; shape 5 gives 10 mound; index 0 with kit `yard` > 0 gives 1 ground; else 3 cellar. Hold levels: 10.

`floor_dm` = index × `storey_dm`. `event`: for a working level of ordinal o, the smallest event id of kind 93 with `site` the mine and value `depth` ≥ o − 1; for a delving level k of a hold (10.5), the smallest event id of kind 98 naming the settlement with `depth` ≥ k; else 0. So a mine's depth and a warren's depth show as levels, each with the event that dug it.

So `dungeon.levels` is the number of main levels of an owner's structure (invariant 3). Level caps: P6-04's `LEVELS_MAX` 4 for main levels; at most 6 storeys; a hold has at most 3 quarter levels and 3 delving levels; a child mine hangs up to 4 levels below its parent room (Q-P6-09-2).

## 6. Entrances on real ground

### 6.1 At a plot

When the owner site has a plot in its settlement's plan (4.2's use; the necropolis: the burial-ground plot whose `ref` is the first tomb; the undercroft: the first existing plot of its settlement's plan with use 11, 27, 30, 31 or 10, in that order, smallest seq): anchor = the plan's anchor cell; `plan` = the plan id, `part` = the plot's seq; En = the plot's centroid (the undercroft with no such plot: En = C, `part` 0). Forward φ: a mine: card(M − (O + En)), M the centre of the mine's own cell (the workings run towards the mine's ground); others: card(En − C). `facing` = (φ + 2) mod 4. `road` 0. `entry` 4 (a stair in a surface plot) or 5 (a door in a below plot). The plot is dry at every metre and fronts a street by P6-08b, so the entrance is on real ground and reached by a way.

### 6.2 In the wild

Otherwise the anchor is the site's own cell, `plan` and `part` 0, and:

1. **Ground.** Candidates P = O + (2i, 2j), ordered by (max(|i|, |j|), j, i), for max(|i|, |j|) ≤ `entry_search` steps. The first P that is inside the map, not wet (`plan_wet`), and inside no settlement footprint (`PlanIndex::inside`) other than that of the site's own `settlement`, gives En = P − O. None: En = (0, 0) and `structures.entry_unplaced` += 1.
2. **Approach.** Among the `road` rows that are not sea routes (roads, pass roads and trails; a ferry road's water crossing cells excepted) with `built_year` ≤ E (old roads count: a broken road still leads there) that have a chain cell c with Chebyshev distance ≤ `road_reach_cells` from En's cell: the one of smallest (|centre(c) − (O + En)|², road id, chain index). `road` = its id; d = card(centre(c) − (O + En)), and when that vector is zero, card of the vector to the chain's previous cell (the next, when c is the first). No such road: `road` 0 and d = the cardinal k minimising h(O + En + 16 V_k), ties to the smaller k (the entrance opens downhill).
3. **Threshold.** The outside point O + En + `threshold_m` × V_d must be inside the map and not wet; else d becomes the first of d + 1, d + 2, d + 3 (mod 4) that passes; none: d stays and `structures.threshold_wet` += 1.
4. `entry`: kit `yard` > 0: 1 door; t = 0: 2 mouth (cave, adit, mound); else 3 stair down. `hidden` = the kit's.

A child mine: `entry` 6 (from its parent room, 10.6). A hold: `entry` 7 (its gate, 10.1).

## 7. Growing a level

One procedure lays the rooms of every grown level (all levels but a hold's plan levels and the upper storeys). A level has an entry room, n fillers and a list of **specials** (9). Rooms of a level are indexed i = 0, 1, … in the order tried (a dropped filler keeps its index). λ = index + 64; b_i = 4096 λ + i.

### 7.1 Sizes

Fillers: wf = sc(`room_min` + pick(draw(K_S, w, κ, b_i, 0), `room_max` − `room_min` + 1)), wr likewise with k = 1. Main rooms (entry rooms of main levels, inhabitant rooms, burial chambers, gate chambers, altar, keep): the same with `main_min`, `main_max`. Vaults: v = sc(`vault`), square. n = `rooms_min` + pick(draw(K_S, w, κ, 4096 λ + 4095, 0), `rooms_max` − `rooms_min` + 1); for the great dungeon (9.5), n = `rooms_max` + `great_add` with no draw.

### 7.2 Entry rooms

- The level that holds the entrance: f ∈ [0, wf), r ∈ [−(wr div 2), −(wr div 2) + wr). The entrance link (kind 1) has the points local (−`threshold_m`, 1) and (0, 1).
- A level reached from above or below at the local point (a, b) in metres (the middle of the room it is reached from, 8): **f0 = (a − wf + 1) div 2** and **r0 = (b − wr + 1) div 2** (floor division, also for negative values). The room spans the metres [2 f0, 2 f0 + 2 wf), so its middle 2 f0 + wf is a or a + 1, and the point lies inside the room since wf, wr ≥ 1. Example: a = −7, wf = 3: f0 = (−9) div 2 = −5, metres [−10, −4), middle −7.

### 7.3 Attaching a room

Room c of size (wf, wr) against a placed room p on **side** σ (0 forward +f, 1 right +r, 2 back −f, 3 left −r) with **gap** γ ≥ 0 steps and **slide** s:

| σ | c | slide range | corridor (γ > 0) |
| --- | --- | --- | --- |
| 0 | f0 = p.f1 + γ, r0 = p.r0 + s | 1 − wr … p.wr − 1 | f ∈ [p.f1, c.f0), r ∈ [m, m + 1) |
| 2 | f0 = p.f0 − γ − wf, r0 = p.r0 + s | the same | f ∈ [c.f1, p.f0), r ∈ [m, m + 1) |
| 1 | r0 = p.r1 + γ, f0 = p.f0 + s | 1 − wf … p.wf − 1 | r ∈ [p.r1, c.r0), f ∈ [m, m + 1) |
| 3 | r0 = p.r0 − γ − wr, f0 = p.f0 + s | the same | r ∈ [c.r1, p.r0), f ∈ [m, m + 1) |

m = (max(p.lo, c.lo) + min(p.hi, c.hi) − 1) div 2 over the shared interval of the lateral axis (r for σ 0 and 2, f for 1 and 3); the slide range makes it at least one step long.

c **fits** when: (a) c overlaps no placed room and no corridor of the level; (b) its corridor overlaps no room and no corridor; (c) c lies within `extent` steps of the entry room: c.f0 ≥ e.f0 − sc(`extent`), c.f1 ≤ e.f1 + sc(`extent`), and likewise in r; (d) on the level that holds the entrance, c.f0 ≥ 0 and the corridor's f ≥ 0 (nothing is dug out in front of the door); (e) on a ground level (kind 1), c is **grounded** (7.5). Rectangles are half-open; touching is not overlapping.

The link: γ = 0: a **door** (kind 2), one point on the shared wall at the middle of step m; local metres (2 p.f1, 2m + 1) for σ 0, (2 p.f0, 2m + 1) for σ 2, (2m + 1, 2 p.r1) for σ 1, (2m + 1, 2 p.r0) for σ 3. γ > 0: a **passage** (kind 3), two points: that point and the matching point on c's wall. `a` = p, `b` = c, width sc(1) × 2 m.

### 7.4 Placing

- **A filler** i: for attempts t = 0 … `attempts` − 1: parent: when chance(draw(K_G, w, κ, b_i, 8t), `branch`), the last placed room that is not special; else the placed non-special rooms in placement order, picked by pick(draw(K_G, w, κ, b_i, 8t + 1), their count). σ = pick(draw(…, 8t + 2), 4); γ = pick(draw(…, 8t + 3), `gap_max` + 1); s = lo + pick(draw(…, 8t + 4), hi − lo + 1). The first attempt that fits places it. None: the filler is dropped, `structures.rooms_dropped` += 1.
- **A special** (or a unit, 9.1): the same attempts with its parent rule in place of the parent draws (rule **deep**: the placed non-special room of largest tree depth, ties to the larger f1, then the smaller index; rule **any**: the second draw above). None fits: the **frontier placement**: p = the placed room of largest f1 (ties: the smaller index), σ = 0, γ = pick(draw(K_G, w, κ, b_i, 64), `gap_max` + 1), s by draw (…, 65). It always satisfies (a), (b) and (d): no room and no corridor reaches beyond the largest f1. It is exempt from (c) and (e); `structures.frontier` += 1, and on a ground level `structures.ground_relaxed` += 1.
- **Tree depth**: 0 for the entry room, the parent's + 1 otherwise.

### 7.5 Ground levels

A room of a ground level is **grounded** when its four corners and its middle, as map metres, are inside the map and not wet, and: when the anchor cell's centre is inside some settlement footprint (the site stands on a cell that plan reserves, P6-08 5.4), inside the anchor cell's own 16 m square; otherwise inside no settlement footprint, and inside the yard: 0 ≤ f0, f1 ≤ sc(`yard`), −(sc(`yard`) div 2) ≤ r0, r1 ≤ sc(`yard`) − sc(`yard`) div 2. An entry room that is not grounded is cut to one step by one step; if it still is not, it stays and `structures.ground_relaxed` += 1.

Upper storeys are not grown: each is one room with the rectangle of the **core** (kit `core` 1: the level-0 entry room; 2: the keep or sanctuary, 9.2), joined to the level below by one link of the structure's descent kind at the core's middle. A cellar's entry room lies under the core's middle.

### 7.6 Loops

After the level's rooms: for each pair a < b (level indices) of placed non-special rooms with no link between them whose rectangles share a wall run of at least one step, in (a, b) order, while fewer than `loops_max` loops are laid on the level: when chance(draw(K_W, w, κ, 4096 λ + a, b), `loop_permille`), a door at the middle step of the shared run (the lower middle). Specials never take a loop, so a vault is reached only through its guard room.

## 8. Between levels

Main levels are joined in ordinal order. The **descent room** of main level o < T: the inhabitant room when it lies on o (9.1); else the placed room of largest f1 that is not a vault (ties: the smaller index). The link (kind by the resolved `descent`: 1 stair gives 4, 2 shaft gives 5, 3 ramp gives 6) has one point, the middle of the descent room, local metres (f0 + f1, r0 + r1); `level` = the upper level, `to_level` the lower; `a` the descent room, `b` the lower level's entry room, which 7.2 lays under the point. A link between levels that are not adjacent is always kind 5 shaft.

## 9. What each level holds

### 9.1 The inhabitant, the vault, the gate

For a site-owned structure with a dungeon row (owner x, occupant q):

- **I**, the inhabitant's ordinal: T when the kit's `inhabitant_last` is 1, or T ≤ 2, or q is a sealed horror; else T − 1.
- **Vault needed**: x has a `dungeon_prize` row, or its `goal_type` is 3 (book).
- q ≠ none and not a sealed horror: an **inhabitant room** (role 7, main size) on ordinal I, parent rule deep. When I = T and a vault is needed, the room and its vault are one **unit**: the vault (role 8) lies against the inhabitant room on the side away from its parent (the σ of its placement), γ = 0, slide (lateral size − v) div 2 with v cut to the lateral size, and the fit test covers both rectangles; the door between them is **locked** (state 1) and its key lies in the inhabitant room. When I < T the inhabitant room is ordinal I's descent room (the way down passes it), and the vault is a special of ordinal T (rule deep).
- q a sealed horror: on ordinal T, one unit of a **gate chamber** (role 10) and behind it the horror's chamber (role 7, main size, placed as the vault above with its own size); the door between them is **sealed** (state 2). A needed vault's prizes lie in the horror's chamber; no vault room is made.
- q = none and a vault is needed: the vault is a special of ordinal T, rule deep, its door plain.

Because the unit's vault lies beyond its guard and loops avoid specials, **every way from the entrance to a vault or a sealed chamber passes its guard room or its gate** (invariant 5).

### 9.2 Per type

| Type | Specials besides 9.1 |
| --- | --- |
| 1 tower | none on level 0 (the entry room is the core); the top storey is the **book room** (role 12) when an item of kind 4 or 5 lies there (11), else a chamber |
| 2 shrine | an **altar** (role 11, main size) on level 0, rule deep |
| 3 temple | the **sanctuary** (role 11, main size; the core) on ordinal 1, rule deep; a needed vault lies in the crypt (ordinal T) |
| 5 seat | the **keep** (role 14, main size; the core) on level 0, rule deep |
| 8 mine | fillers have role 13 working |
| 10 tomb | the **burial chamber** (role 9, main size) on ordinal T stands for the inhabitant room of 9.1, whether or not it has an occupant |
| 12 barrow | as 10: one burial chamber for all who rest there |
| 11 necropolis | 9.3 |
| 13 hold | 10 |

### 9.3 The necropolis

Tombs in ascending id. Tomb x lies on ordinal o_x = its `dungeon.levels` when it has a row, else 1. Each main level gains `(tombs on it) div necropolis_spine` fillers beyond n. Then, per level, tombs in id order: a burial chamber (role 9, main size, `site` = x), parent rule any; when x needs a vault (9.1), chamber and vault are one unit, locked when x has an occupant. So a capital with a long line has an avenue of chambers, and a ruler who walks, or lies with a relic, lies deeper.

### 9.4 The heart

The **heart room** of a structure, where anything with no room of its own sits: its inhabitant room or (first) burial chamber when it has one; else the top storey's room; else its keep, sanctuary or altar; else the placed room of largest f1 on its last main level (ties: smaller index).

### 9.5 The great dungeon (floor F1, "no boring worlds")

When `floor_great` is 1: among the site-owned structures whose owner has a dungeon row and is of type 7, 8, 9, 3, 4 or 11, the one of largest (T, number of `dungeon_prize` rows of its covered sites, −owner id) is the world's **great dungeon**: `great` = 1, every main level takes `rooms_max` + `great_add` fillers, and `structures.great` = its id. None qualifies: 0. No draw is used to choose it, and the draws of its rooms keep their keys.

## 10. Holds: three dimensions

A hold structure records the third dimension of what P6-08c laid flat. It moves no plan part: it gives each below part a level and a room, adds the hall under the gate, and adds what lies deeper. Anchor, `plan`: the plan's. En = C; φ = (d + 2) mod 4 with d the downhill cardinal of 6.2 step 2 at O + C; `road` 0; `entry` 7.

### 10.1 The gate hall and the great hall

Room 1, on level −1: the square [cx − a, cx + a) × [cy − a, cy + a) with a = max(2, (min(`hall_m`, isqrt(m2) × 707 div 1000) div 2) × 2), m2 the smallest |W − C|² over the points W of the plan's surface part (kind 2; the footprint when there is none). It lies under the gate court. Its role is **3 great hall** when the plan has no below square (plot of use 10 that is below), else **1 entry** (the gate hall; the below square is then the great hall). Link 1: the entrance (kind 1, `to_level` −1), one point C, from the court down to room 1.

### 10.2 Halls of the plan

For each below plot of the plan, in seq order: a room on level −1 with `part` = the plot's seq, its rectangle the bounding box of the plot's points, role: use 10 gives 3 great hall; uses 11, 27, 30, 31 give 4 seat hall; others 5 civic hall. For each hall tunnel and loop of the plan (kind 11, uses 1 and 2), in seq order: a link of kind 7 (plan tunnel), `part` = its seq, `a` = room 1, `b` = the room of the plot it serves (`a` = `b` for a loop), width the part's, no points (the geometry is the part's). So the governing and civic halls open off the hall under the gate; in a mountain hold the great hall is one of them.

### 10.3 Quarters on levels

Galleries (kind 11, use 3) in seq order, g = 0, 1, …, G − 1. q = min(`quarter_levels_max`, 1 + [P ≥ `quarter_pop_2`] + [P ≥ `quarter_pop_3`], G) (0 when G = 0). Gallery g is a room of role **6 quarter** on level −1 − (g mod q), `part` = its seq, rectangle the bounding box of its two points, `lots` = the sum of the uses of the lot rows whose `ref` is the gallery (its dwellings). Its link from room 1: on level −1 a plan tunnel (kind 7, `part` the gallery's seq); on a lower level a link of the structure's descent kind (shaft when not adjacent), one point, the gallery's first point, `to_level` its level. So a large hold's quarters lie on up to three levels one below another (Q-P6-09-3).

### 10.4 Level rows

−1: kind 7 hall. −2 … −q: kind 8 quarter. Delving levels: kind 9.

### 10.5 The deep warren

D = the settlement's warren depth (2). For k = 1 … D: a delving level at index −max(q, 1) − k, grown by 7 with the hold kit; the first is reached from room 1 by a link at C (7.2, 8), each next from the descent room of the one above. When the settlement is warren-sealed, the deepest delving level holds a gate unit (9.1) whether or not the horror has a dungeon row.

### 10.6 Mines

A mine whose settlement is a below settlement is a **child** of that hold: `parent` = the hold's id; `parent_room` = the room of the mine's plot (use 28) when that plot is below, else room 1; its entrance (6.1 with the hold's anchor: En = the plot's centroid, or C) is a link of kind 1 from the parent room, `entry` 6; its ordinal o lies at index (the parent room's level) − o. So a mine at depth 3 under a hold is four levels of workings below the hall its head opens on, and a seal is a sealed gate on its deepest level. A mine of a town above ground is entered from its mine-head plot; a mine with no town from its own cell.

### 10.7 Member dungeons

For each member site x (4.2: a lair or a ruin with a row), ascending id: its occupant sits in the horror's chamber of 10.5's gate unit when there is one and the occupant is of type 2 or 3; else in the great hall. Its prizes sit in that chamber when used; else in the first seat hall (smallest seq); else in the great hall. A hold's levels follow its own rules; a member's `dungeon.levels` is not mapped (reading R-3).

## 11. Items: what sits where

One row of `structure_item` per thing, in this order per structure (seq 1, 2, …): by covered site ascending id, within a site by kind then ref.

| `kind` | Thing (`ref`) | Which | Room |
| --- | --- | --- | --- |
| 1 | the dungeon's inhabitant (the site id) | each covered site whose occupant is of type 1 to 7 | its inhabitant room, burial chamber or horror's chamber; a hold: 10.7 |
| 2 | a creature place (its id) | each covered site whose occupant is of type 8 | as kind 1; with no such room, the heart |
| 3 | a prize (`dungeon_prize.id`) | every prize row of a covered site | its vault; the horror's chamber of a gate unit; a hold: 10.7 |
| 4 | a book copy (`spellbook.id`) | every copy whose `site` is covered and has role 1 or 2 | the tomb's vault when the copy's `place` is 2; else the book room; else the heart |
| 5 | a chronicle (`chronicle.id`) | every chronicle whose `site` is covered with role 1 or 2 | the book room; else the heart |
| 6 | a seal (the event id) | each covered site with `goal_type` 4; a warren-sealed hold: its event of kind 99 of largest id | the gate chamber |
| 7 | a burial (the figure id) | a tomb's figure; for a barrow every figure f with rest(f) = it | its burial chamber |
| 8 | a key (the link seq) | every locked link | the guard room |

The **goal room** of a site with a dungeon row is the room of the item that is its goal: `goal_type` 1 the kind-3 item of the prize row of kind 1 with `ref` = goal; 2 the kind-3 item of the hoard row; 3 the kind-4 item of the copy of `place` 2; 4 the kind-6 item; 5 and 6 the kind-3 item with `ref` = goal. `StructureIndex::goal_room` returns it. A plot-only site has no item rows; what is kept there is in its building, which the runtime makes.

## 12. State, decay and wear

**`state`**, the first that holds (o = some covered site has an occupant that is not a sealed horror; "ended": the owner site's `ended_year` is not NULL, or the hold's or undercroft's settlement is a ruin; "violent": that settlement's `ending` is 1 or 2, or bit `site.ending` of `fallen_site_endings` is set):

| Types | Rule |
| --- | --- |
| 10, 11, 12 | o: 5 taken; no covered site has a dungeon row: 4 sealed; else 2 abandoned |
| 7 | o: 1 in use; else 2 abandoned |
| 4 | the occupant is of type 4 (its cult): 1; o: 5; ended: 3 or 2; else 1 |
| others | o: 5 taken; not ended: 1 in use; violent: 3 fallen; else 2 abandoned |

A sealed structure's entrance link has state 2. A hidden kit's entrance has state 4 while the structure is in use.

**`decay`** 0 to 4: 0 when `state` is 1 or the type is 7; else the band of P6-08 13 (`plans.decay_years_*` from meta) of age = E − (the owner's `ended_year`, else its settlement's `ruined_year`, else the owner's `origin_year`).

**Wear** (decay d ≥ 2): each loop link, and each door or passage whose far room is a filler with no child and no item, is **collapsed** (state 3) when chance(draw(K_W, w + 1, κ, link seq, 0), `collapse_<d>`). The room beyond stays stored. No link on the way to an item ever collapses.

**Other row values.** `shape`, `descent`, `storey_dm`, `scale`: resolved (4.4). `stone` = `RockIndex::at_cell` of En's cell, its `rock_type`. `veil`, `veil_welcome`: the builder race's `plan_kit.veil_m` and `veil_welcome_m` when `veil` (tuning) is 1, `state` is 1 and the type is 1, 2, 3 or 5; else 0 (a faerie tower in the wild is hidden as a faerie town is). `layout_seed`: the owner site's (`site_layout`); a hold: as_i64(draw(K_S, w, κ, 0, 1)).

**Order of rows.** Rooms: levels in the order main (ordinal 1 …), storeys (ascending), cellar; a hold: room 1, plot rooms, quarters, delving levels downward; within a grown level in placement order; seq 1, 2, … over the rooms placed. Links: the entrance; then per level in the same order its tree links in room order, its loops in (a, b) order, its link to the next level; a hold: the entrance, the plan tunnels, the gallery links, the delving levels.

# Part 2. Data

## 13. Data kind `structure_kit` (`game/data/structure_kits/<word>.toml`)

Required kind, one file per type, file id the word of 4.3; all thirteen must be present (data check `structure_kits_types`: `structure_kit: no kit for type '<word>'`). Flat integer fields, all required, sizes in steps:

| Field | Range | tower | shrine | temple | sanctum | seat | outpost | lair | mine | undercroft | tomb | necropolis | barrow | hold |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `top` | −1, 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | −1 | −1 | −1 | 0 | −1 |
| `up_min` | 0–6 | 2 | 0 | 0 | 0 | 1 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `up_max` | 0–6 | 4 | 0 | 1 | 0 | 2 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `core` | 0–2 | 1 | 0 | 2 | 0 | 2 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `cellar` | 0–1 | 1 | 0 | 1 | 0 | 1 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `rooms_min` | 0–12 | 0 | 0 | 1 | 2 | 3 | 1 | 2 | 3 | 3 | 0 | 1 | 0 | 3 |
| `rooms_max` | 0–12 | 1 | 1 | 3 | 4 | 6 | 3 | 5 | 6 | 7 | 1 | 3 | 1 | 6 |
| `room_min` | 1–8 | 2 | 2 | 2 | 2 | 2 | 2 | 2 | 2 | 2 | 2 | 2 | 2 | 2 |
| `room_max` | 1–12 | 3 | 3 | 4 | 4 | 5 | 3 | 5 | 6 | 5 | 3 | 4 | 3 | 5 |
| `main_min` | 1–12 | 3 | 2 | 5 | 4 | 5 | 4 | 4 | 3 | 4 | 3 | 3 | 3 | 5 |
| `main_max` | 1–16 | 5 | 3 | 8 | 6 | 8 | 6 | 8 | 5 | 7 | 4 | 5 | 5 | 9 |
| `vault` | 1–4 | 2 | 1 | 2 | 2 | 2 | 1 | 2 | 2 | 2 | 2 | 2 | 2 | 2 |
| `gap_max` | 0–8 | 0 | 0 | 1 | 2 | 1 | 1 | 4 | 6 | 2 | 1 | 2 | 1 | 4 |
| `branch` (per mille) | 0–1000 | 500 | 1000 | 700 | 400 | 300 | 300 | 500 | 750 | 350 | 1000 | 800 | 1000 | 500 |
| `loops_max` | 0–4 | 0 | 0 | 1 | 1 | 2 | 0 | 1 | 2 | 2 | 0 | 1 | 0 | 1 |
| `loop_permille` | 0–1000 | 0 | 0 | 500 | 300 | 600 | 0 | 300 | 400 | 500 | 0 | 300 | 0 | 300 |
| `extent` | 4–64 | 8 | 6 | 16 | 20 | 20 | 12 | 28 | 40 | 28 | 10 | 24 | 10 | 32 |
| `yard` (0: not built at ground) | 0, 4–32 | 8 | 6 | 16 | 0 | 20 | 12 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `shape` | 1, 2, 5 | 1 | 1 | 1 | 2 | 1 | 1 | 2 | 1 | 1 | 1 | 1 | 5 | 1 |
| `descent` (0: the people's) | 0–3 | 0 | 0 | 0 | 1 | 0 | 0 | 3 | 2 | 1 | 1 | 1 | 3 | 0 |
| `inhabitant_last` | 0–1 | 1 | 1 | 1 | 1 | 1 | 1 | 0 | 1 | 0 | 1 | 1 | 1 | 1 |
| `hidden` | 0–1 | 0 | 0 | 0 | 1 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |

**22 fields.** Data check `structure_kit_values` (messages joined by `; ` after `structure_kit <word>: `): `<a> above <b>` for the pairs `up_min`/`up_max`, `rooms_min`/`rooms_max`, `room_min`/`room_max`, `main_min`/`main_max` in that order; `core without storeys` (`core` > 0 needs `up_max` > 0 or `cellar` 1); `storeys without core`; `yard below the top` (`yard` > 0 needs `top` 0); `shape` outside {1, 2, 5}; `yard` outside {0, 4..32}. Read: a typical dungeon level has an entry room, two to seven rooms and its special rooms, so 4 to 10 rooms a level and 5 to 30 a dungeon; rooms are 4 to 12 m a side and main rooms up to 18 m (Q-P6-09-1).

## 14. Data kind `structure_style` (`game/data/structure_styles/<race key>.toml`)

Required kind; every race definition must have a style (data check `structure_styles_races`: `structure_style: no style for race '<key>'`). Flat integer fields, all required:

| Field | Range | dwarf | elf | faerie | goblin | human | orc | (race 0, a constant) |
|---|---|---|---|---|---|---|---|---|
| `scale` (per mille) | 400–1500 | 1000 | 1000 | 600 | 800 | 1000 | 1100 | 1000 |
| `built` (shape of built work) | 1, 3, 4, 6 | 3 hewn | 1 masonry | 6 living wood | 4 burrow | 1 | 1 | 1 |
| `descent` | 1–3 | 1 stair | 1 | 3 ramp | 2 shaft | 1 | 3 | 1 |
| `storeys_add` | −2–2 | −1 | 1 | 0 | −1 | 0 | 0 | 0 |
| `storey_dm` | 20–60 | 40 | 35 | 25 | 25 | 35 | 35 | 35 |
| `hall_m` (half side of the hall under the gate) | 2–32 | 14 | 10 | 6 | 10 | 10 | 12 | 10 |

Shape codes: 1 masonry, 2 cave, 3 hewn rock, 4 burrow, 5 mound, 6 living wood. So a faerie tower is a small living tree of rooms 60% the size, a dwarven tower squat and hewn, an elven one tall; a goblin sanctum is a burrow with shafts. The six peoples share one grammar and differ by scale, shape, way down and height (Q-P6-09-8). Faerie places keep their small scale.

## 15. Tuning `derive.structures` (`game/data/derive/structures.toml`)

Flat integer fields in this order, all required; `StructuresTuning{}` equals the shipped file. Every full data root with the kind `derive` gains the file, the thirteen kits and the styles; overlay roots are left alone.

| Field | Range | Shipped | Use |
|---|---|---|---|
| `entry_search` (steps) | 0–64 | 32 | 6.2 |
| `road_reach_cells` | 0–8 | 3 | 6.2 |
| `threshold_m` | 2–16 | 4 | 6.2, 7.2 |
| `attempts` | 1–8 | 8 | 7.4 |
| `quarter_pop_2`, `quarter_pop_3` | 0–1000000 | 3000, 8000 | 10.3 |
| `quarter_levels_max` | 1–3 | 3 | 10.3 |
| `necropolis_spine` | 1–16 | 4 | 9.3 |
| `collapse_2`, `collapse_3`, `collapse_4` (per mille) | 0–1000 | 150, 350, 600 | 12 |
| `fallen_site_endings` (bit per `site.ending` code) | 0–65535 | 816 (codes 4, 5, 8, 9) | 12 |
| `veil` | 0–1 | 1 | 12 |
| `floor_great` | 0–1 | 1 | 9.5 |
| `great_add` | 0–8 | 4 | 9.5 |

**15 fields.** Data check `structures_order`: `structures: quarter_pop_2 is above quarter_pop_3`; `structures: collapse chances descend`. Loader messages as P6-05 8. Not tuning (constants in `structures.hpp`): the step of 2 m, the level caps of section 5, the offset 64 of λ, the 6-storey cap.

# Part 3. Schema, readers and checks

## 16. Streams

| # | Name | Keys (w0, a, b, k); w = 1 site-owned, 101 hold; κ the structure's key | Section |
| --- | --- | --- | --- |
| 181 | `derive.structures.shape` (K_S) | (w, κ, 0, 0) storeys; (w, κ, 0, 1) a hold's layout seed; (w, κ, 4096 λ + 4095, 0) fillers; (w, κ, b_i, 0..1) sizes | 5, 7.1, 12 |
| 182 | `derive.structures.grow` (K_G) | (w, κ, b_i, 8t + 0..4) attempts t = 0..7; (w, κ, b_i, 64..65) frontier | 7.4 |
| 183 | `derive.structures.wear` (K_W) | (w, κ, 4096 λ + a, b) loops; (w + 1, κ, link seq, 0) collapse | 7.6, 12 |

Appended to the registry (183 streams). Keyed only; no earlier draw moves. A level index lies in −32 … 31 and a level has fewer than 4095 rooms (fatal otherwise), so keys never collide.

## 17. Schema 35

### 17.1 DDL (hard rule 7)

Every table of schema 34 unchanged. Eight tables, created last, in this order:

```sql
CREATE TABLE structure_kit (type INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, top INTEGER NOT NULL, up_min INTEGER NOT NULL, up_max INTEGER NOT NULL, core INTEGER NOT NULL, cellar INTEGER NOT NULL, rooms_min INTEGER NOT NULL, rooms_max INTEGER NOT NULL, room_min INTEGER NOT NULL, room_max INTEGER NOT NULL, main_min INTEGER NOT NULL, main_max INTEGER NOT NULL, vault INTEGER NOT NULL, gap_max INTEGER NOT NULL, branch INTEGER NOT NULL, loops_max INTEGER NOT NULL, loop_permille INTEGER NOT NULL, extent INTEGER NOT NULL, yard INTEGER NOT NULL, shape INTEGER NOT NULL, descent INTEGER NOT NULL, inhabitant_last INTEGER NOT NULL, hidden INTEGER NOT NULL) STRICT
CREATE TABLE structure_style (race INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, scale INTEGER NOT NULL, built INTEGER NOT NULL, descent INTEGER NOT NULL, storeys_add INTEGER NOT NULL, storey_dm INTEGER NOT NULL, hall_m INTEGER NOT NULL) STRICT
CREATE TABLE structure (id INTEGER PRIMARY KEY, type INTEGER NOT NULL, owner_type INTEGER NOT NULL, owner_id INTEGER NOT NULL, parent INTEGER NOT NULL, parent_room INTEGER NOT NULL, plan INTEGER NOT NULL, part INTEGER NOT NULL, race INTEGER NOT NULL, anchor_x INTEGER NOT NULL, anchor_y INTEGER NOT NULL, unit INTEGER NOT NULL, eu INTEGER NOT NULL, ev INTEGER NOT NULL, facing INTEGER NOT NULL, entry INTEGER NOT NULL, hidden INTEGER NOT NULL, road INTEGER NOT NULL, state INTEGER NOT NULL, decay INTEGER NOT NULL, shape INTEGER NOT NULL, descent INTEGER NOT NULL, storey_dm INTEGER NOT NULL, scale INTEGER NOT NULL, stone INTEGER NOT NULL, veil INTEGER NOT NULL, veil_welcome INTEGER NOT NULL, great INTEGER NOT NULL, layout_seed INTEGER NOT NULL) STRICT
CREATE TABLE structure_site (site INTEGER PRIMARY KEY, structure INTEGER NOT NULL, role INTEGER NOT NULL, plan INTEGER NOT NULL, part INTEGER NOT NULL) STRICT
CREATE TABLE structure_level (structure INTEGER NOT NULL, level INTEGER NOT NULL, kind INTEGER NOT NULL, ordinal INTEGER NOT NULL, floor_dm INTEGER NOT NULL, event INTEGER NOT NULL, PRIMARY KEY (structure, level)) STRICT, WITHOUT ROWID
CREATE TABLE structure_room (structure INTEGER NOT NULL, seq INTEGER NOT NULL, level INTEGER NOT NULL, role INTEGER NOT NULL, u0 INTEGER NOT NULL, v0 INTEGER NOT NULL, u1 INTEGER NOT NULL, v1 INTEGER NOT NULL, site INTEGER NOT NULL, part INTEGER NOT NULL, lots INTEGER NOT NULL, PRIMARY KEY (structure, seq)) STRICT, WITHOUT ROWID
CREATE TABLE structure_link (structure INTEGER NOT NULL, seq INTEGER NOT NULL, kind INTEGER NOT NULL, state INTEGER NOT NULL, level INTEGER NOT NULL, to_level INTEGER NOT NULL, a INTEGER NOT NULL, b INTEGER NOT NULL, width INTEGER NOT NULL, part INTEGER NOT NULL, points BLOB NOT NULL, PRIMARY KEY (structure, seq)) STRICT, WITHOUT ROWID
CREATE TABLE structure_item (structure INTEGER NOT NULL, seq INTEGER NOT NULL, room INTEGER NOT NULL, kind INTEGER NOT NULL, ref INTEGER NOT NULL, PRIMARY KEY (structure, seq)) STRICT, WITHOUT ROWID
```

Rows: `structure_kit` types 1 to 13; `structure_style` race 0 (key empty, the constants of 14), then one row per `race` row, ascending id; `structure` ascending id (4.4); `structure_site` ascending site; the four child tables ascending by their keys. `structure_level` is written in ascending `level`. `points` in P6-08 4's codec (plan units; empty for a plan tunnel). `structure_room.site`: the member tomb of a burial chamber, else 0. `structure_site.structure` 0 for roles 3 to 5; its `plan` and `part` name the plot for role 3 and for an owner whose entrance is at a plot, the plan alone for role 4. `unit` 1000. Empty in a world without the stage. The empty world is expected at **96 pages** (to be measured at integration), 75 tables. `SCHEMA_VERSION`, `PRAGMA user_version`, `meta.schema_version` 35; readers refuse 34. `schema.md` gains the DDL, the codes and a changelog row; the lead files the proposals entry "Schema 35: site plans (P6-09)" (28.1).

### 17.2 Codes

- `structure.type` 1 to 13 (4.3); `owner_type` 4 settlement (a hold), 9 site; `facing` 0 to 3 (north, east, south, west); `entry` 1 door, 2 mouth, 3 stair down, 4 plot, 5 below plot, 6 from the parent structure, 7 hold gate; `state` 1 in use, 2 abandoned, 3 fallen, 4 sealed, 5 taken; `decay` 0 to 4; `shape` 1 to 6 (14); `descent` 1 stair, 2 shaft, 3 ramp; `stone` the rock type 0 to 3.
- `structure_site.role` 1 owner, 2 member, 3 plot, 4 plan, 5 none.
- `structure_level.kind` 1 ground, 2 storey, 3 cellar, 4 cave, 5 adit, 6 working, 7 hall, 8 quarter, 9 delving, 10 mound.
- `structure_room.role` 1 entry, 2 chamber, 3 great hall, 4 seat hall, 5 civic hall, 6 quarter, 7 inhabitant room, 8 vault, 9 burial chamber, 10 gate chamber, 11 altar or sanctuary, 12 book room, 13 working, 14 keep.
- `structure_link.kind` 1 entrance, 2 door, 3 passage, 4 stair, 5 shaft, 6 ramp, 7 plan tunnel; `state` 0 open, 1 locked, 2 sealed, 3 collapsed, 4 hidden. `a` 0 is the outside (or the parent room, `entry` 6).
- `structure_item.kind` 1 to 8 (11).

### 17.3 Meta keys

`structures.<field>` for the 15 fields of 15, and the counters `structures.count`, `structures.unplanned`, `structures.entry_unplaced`, `structures.threshold_wet`, `structures.ground_relaxed`, `structures.rooms_dropped`, `structures.frontier`, `structures.great`: **23 keys**, canonical decimal, in key order, in every world that ran `structures`. Missing or not canonical is `meta_value_invalid`. The kits and styles are echoed as tables, so the reader recomputes without the data root.

### 17.4 `hash --detail` lines that move

Against 0.58.0 on the same seed: `file`, `schema`, `table meta` and the eight new `table` lines. No other line moves; both history reports differ only in `generator_version`.

## 18. Library and reader

`worldgen/derive/structures.hpp` (pure): the constants and codes of 17.2; `StructureKit`, `StructureStyle`, `StructuresTuning` with their field tables and `*_from`, `*_from_meta`, `*_from_rows`; `structure_card`, `structure_local_to_plan`, `structure_room_rect`; `structure_class_of(site, …)` (4.2); `structure_entrance(…)` (6); `structure_grow_level(…)` (7, the test seam, taking injected draws); `structure_for(const StructureInputs&, id)` (one structure from the pre-pass); `derive_structure_on_grid(const StructureGrid&)` (a hand grid: map, ground, plan parts, the site and its dungeon facts, kit, style, tuning); `structure_tables_problem`.

`worldgen/inspect/structure_index.hpp` (namespace `worldgen::inspect`):

```cpp
struct StructureRow { std::int64_t id; int type, owner_type; std::int64_t owner_id, parent; int parent_room; std::int64_t plan; int part;
                      std::int64_t race; std::int32_t anchor_x, anchor_y, unit, eu, ev; int facing, entry, hidden; std::int64_t road;
                      int state, decay, shape, descent, storey_dm, scale, stone, veil, veil_welcome, great; std::int64_t layout_seed; };
struct StructureSiteRow { std::int64_t site, structure; int role; std::int64_t plan; int part; };
struct StructureLevel { std::int64_t structure; int level, kind, ordinal, floor_dm; std::int64_t event; };
struct StructureRoom { std::int64_t structure; int seq, level, role; std::int32_t u0, v0, u1, v1; std::int64_t site; int part, lots; };
struct StructureLink { std::int64_t structure; int seq, kind, state, level, to_level, a, b, width, part; std::vector<PlanPoint> points; };
struct StructureItem { std::int64_t structure; int seq, room, kind; std::int64_t ref; };
class StructureIndex {
public:
    static db::Result<StructureIndex> load(const db::WorldReader&, const history::LoadedHistory*, const SiteIndex*, const PlanIndex*);
                                                       // runs ST0 to ST9, first error
    db::Status verify(const db::WorldReader&, const history::LoadedHistory*);   // ST10: the recomputation
    bool has_structures() const;
    const std::vector<StructureRow>& rows() const;               // ascending id
    const StructureRow* row(std::int64_t id) const;
    const StructureSiteRow* of_site(std::int64_t site) const;    // nullptr: a battlefield, a grave, or no such site
    const StructureRow* structure_of_site(std::int64_t site) const;   // owner or member; nullptr otherwise
    const StructureRow* hold_of(std::int64_t settlement) const;
    std::vector<std::int64_t> children(std::int64_t id) const;   // child mines, ascending
    std::vector<std::int64_t> at_cell(std::int32_t x, std::int32_t y) const;   // structures whose entrance lies in the cell
    std::span<const StructureLevel> levels(std::int64_t id) const;   // ascending level
    std::span<const StructureRoom> rooms(std::int64_t id) const;     // seq order
    std::span<const StructureLink> links(std::int64_t id) const;
    std::span<const StructureItem> items(std::int64_t id) const;
    const StructureRoom* room_of_item(std::int64_t id, int kind, std::int64_t ref) const;
    const StructureRoom* goal_room(std::int64_t site) const;         // 11; nullptr none
    const StructureRoom* occupant_room(std::int64_t site) const;
    PlanPoint entrance_metres(std::int64_t id) const;                // map metres of En
    int room_count(std::int64_t id) const; int main_levels(std::int64_t id) const;
    const std::vector<derive::StructureKit>& kits() const; const std::vector<derive::StructureStyle>& styles() const;
};
std::string_view structure_type_word(int); std::string_view structure_state_word(int); std::string_view structure_shape_word(int);
std::string_view structure_entry_word(int); std::string_view structure_level_word(int); std::string_view structure_room_word(int);
std::string_view structure_link_word(int kind); std::string_view structure_link_state_word(int); std::string_view structure_item_word(int);
std::string structure_text(const StructureRow&, const StructureIndex&);
    // "dwarf mine, hewn rock, 4 levels, 23 rooms, sealed gate, abandoned, old"
db::Result<std::string> structures_section(const db::WorldReader&);
struct StructurePicture { int width, height; std::vector<std::uint8_t> rgba; };
StructurePicture render_structure(const StructureIndex&, std::int64_t id, int level_or_all, int scale);
```

Every consumer (report, `render`, the viewer, the 3D track, later hooks) reads through `StructureIndex`. `load` reads no layer; `verify` reads the layers and every earlier index, as `PlanIndex::verify` does, and is run by `report`, the reader tests, the property tests and the reference.

## 19. Reader checks (`structure_tables_problem`, prefix `structure: `; ST0 to ST9 in `load`, first failure; both readers give the same)

| # | Check | Message |
| --- | --- | --- |
| ST0 | rows only when `structures` is in `meta.stages`; then 13 kit rows and a style row for race 0 and for every race, each field in the range of 13 and 14 and passing `structure_kit_values`; the 23 meta keys present and in range | `rows in a world without structures`; `kit <type> differs`; `style <race> differs`; `meta differs` |
| ST1 | `structure` ids 1 … gapless; holds first by ascending settlement, then sites by ascending owner; `owner_type` 4 or 9 and the owner exists; type fits the owner (4.2) | `x<id> is out of place` |
| ST2 | `structure_site`: exactly one row for every site of kinds 1 to 10, 12, 13, 15, 16 and no other; role, structure, plan and part as 4.2 and 6.1 (a role-3 part is a kind-7 part of the settlement's plan with `ref` the site and the use of 4.2) | `s<site> has a bad plan link` |
| ST3 | `structure` values in the ranges of 17.2; `unit` 1000; `parent` 0 or a hold with a smaller id, `parent_room` one of its rooms; `plan`, `part` and `road` resolve; `great` 1 on at most one row and equal to `structures.great`; `veil_welcome` ≥ `veil` | `x<id> has a bad value` |
| ST4 | levels: at least one per structure; `ordinal`s of a site-owned structure are 1 … T with T = the owner's `dungeon.levels` (a necropolis: the largest of its tombs'; 1 with no row); `floor_dm` = level × `storey_dm`; `event` 0 or an event of kind 93 or 98 | `x<id> has bad levels` |
| ST5 | rooms: seq 1 … gapless; `level` a level of the structure; role in range; u0 < u1, v0 < v1, each within ±4096; `part` 0 or a part of the structure's plan of kind 7 or 11; `site` 0 or a member tomb; `lots` 0 unless role 6 | `x<id> room <seq> is malformed` |
| ST6 | no two rooms with `part` 0 on one level overlap | `x<id> rooms <a> and <b> overlap` |
| ST7 | links: seq 1 … gapless; kind and state in range; `a`, `b` rooms of the structure (`a` 0 only for kind 1); for kinds 2 and 3 both on `level` = `to_level`; for kinds 4 to 6 `a` on `level`, `b` on `to_level` ≠ `level`; blob canonical; point counts 2 (kind 1; 1 for a hold's), 1 (2, 4, 5, 6), 2 (3), 0 (7); exactly one link of kind 1, with seq 1; every room is reached from link 1 through links (collapsed ones included) | `x<id> link <seq> is malformed`; `x<id> room <seq> cannot be reached` |
| ST8 | items: seq 1 … gapless; `room` a room; `ref` resolves to the kind's table (11); exactly the items of 11's table exist for the covered sites, by count per kind | `x<id> item <seq> names a bad ref`; `x<id> lacks an item of kind <k>` |
| ST9 | guards: removing the guard room (the `a` of a locked or sealed link) disconnects the link's `b` from link 1, over all links | `x<id> room <seq> is not guarded` |
| ST10 | (`verify`) every row of the eight tables equals 4 to 12 recomputed under the meta tuning and the kit and style rows; the counters match | `x<id> differs from the rules` (the first differing structure); `site rows differ at s<site>`; `meta differs` |

A world without the stage needs all eight tables empty and runs no other check.

## 20. Determinism notes (for the auditor)

- Integers only. Largest products: squared map distances ≤ 2 × (16 × 2048)² ≈ 2.1 × 10⁹; `plan_wet`'s products as P6-08 19; room coordinates within ±4096 m; draw key b_i < 2¹⁹. All int64; narrowing to `int32` columns only after the ±4096 range test (MSVC C4244 is an error).
- `div`, `mod` and `rnd` on negative numerators are written out (`plan_div`, `plan_rnd`): local frames have negative r and f, and 7.2's centring divides negative values. C++ `/` and `%` appear only on values proved non-negative.
- No `std::clamp` whose bounds may cross: every min/max pair is refused by the data checks at load and again on the echo rows in ST0; clamps are written min(max(v, lo), hi).
- Draws: streams 181 to 183, keyed by stored ids (site or settlement id), level, room index and attempt; no `Rng` (lint `history-sequential-rng` covers `worldgen/src/derive/`). A dropped filler keeps its index, so no later draw moves.
- Every choice is a total order ending in an index or id: the ground scan (ring, j, i), the approach (distance, road id, chain index), cardinals (ties to the smaller), parents (tree depth, f1, index), frontier (f1, index), loops (a, b), the great dungeon (T, prizes, owner id), plots (seq), tombs and members (site id). Sorts are `std::stable_sort` on full keys; containers are ordered vectors; no unordered container, pointer value, clock or thread count.
- Holds are built before site-owned structures; a child mine reads only its hold's finished rooms. With threads, each structure writes into its own buffer and rows are written in id order.
- The frontier argument (7.4) is exact for half-open integer rectangles: every room and corridor of the level has f < the largest f1.

# Part 4. Report, drawing, viewer

## 21. World report v18

Header `# worldgen report v18`; every v17 line unchanged. Inserted after the creatures block and before `[sky]` when `meta.stages` holds `structures`:

```
[structures]
structures = <rows>
by_type = <counts for types 1..13, '/'-joined>
by_state = <in use>/<abandoned>/<fallen>/<sealed>/<taken>
sites = <owner>/<member>/<plot>/<plan>/<none>
holds = <type 13>/<with a great hall of role 3 in room 1>/<with quarters on 2 or more levels>/<with delving levels>
child_mines = <structures with parent > 0>
levels = <level rows>/<main levels>/<the largest number of levels in one structure>
rooms = <room rows>/<rooms with part > 0>
rooms_p50 = <lower median of room_count over site-owned structures with a dungeon row>
rooms_max = <the largest room_count>
links = <entrance>/<door>/<passage>/<stair>/<shaft>/<ramp>/<plan tunnel>
link_states = <open>/<locked>/<sealed>/<collapsed>/<hidden>
items = <counts for kinds 1..8, '/'-joined>
at_plots = <structures with part > 0>
on_roads = <structures with road > 0>
great = <structures.great>
rooms_dropped = <meta>
frontier = <meta>
ground = <entry_unplaced>/<threshold_wet>/<ground_relaxed>
unplanned = <meta>
point_bytes = <Σ blob lengths>
```

Lower median and zero counts as P6-07a 13.

## 22. Drawing: `render --site-plan <site id> [--level N] [--scale S]`

`worldgen-cli render --db <world> --site-plan <site id> [--level N] [--scale S] [--out PATH]`, S pixels per metre 1 to 8, default 4; `--hold-plan <settlement id>` draws a hold by its settlement. Default file `<stem>.site-plan-<site id>.png` (`.hold-plan-<id>.png`), with `-L<N>` before `.png` when `--level` is given. Exit 3 with `structure: site s<id> has no site plan` when the site has no `structure_site` row or role 5; with `structure: site s<id> is plot <seq> of plan p<id>` for role 3 and `… is plan p<id>` for role 4 (use `render --plan`); with `structure: no level <N>` for a level the structure lacks. A member draws its structure.

Picture (`render_structure`; RGBA, alpha 255; the CLI test and the golden hash the buffer): the box B = the bounding box of every room rectangle and link point of the structure, grown by 6 m. Without `--level`, one panel per level from the highest to the lowest, left to right, each B at scale S, 8 px apart; with it, one panel. Per panel, in order: background (24, 22, 20); rooms of other levels as outlines 1 px in (60, 56, 52); this level's rooms filled by role: entry (150, 140, 120), chamber and working (120, 112, 100), great hall (200, 170, 90), seat hall (140, 40, 40), civic hall (110, 60, 40), quarter (150, 110, 80), inhabitant room (170, 60, 50), vault (230, 200, 60), burial chamber (90, 90, 100), gate chamber (60, 110, 160), altar (120, 70, 160), book room (200, 90, 140), keep (30, 110, 110); a 1 px outline (20, 18, 16) on each; passages as filled runs of their width in (150, 140, 120); doors as squares of side max(2, S) px in (240, 230, 200); links by state: locked (230, 200, 60), sealed (200, 40, 40), collapsed (90, 90, 90), hidden (120, 70, 160); stairs, shafts and ramps as squares of side 2S px in (255, 255, 255), (120, 200, 255), (200, 255, 200) on both of their levels; the entrance as a triangle of height 3S px pointing in, in (255, 255, 255); items as discs of radius max(1, S) px at their room's middle, offset 2S px per item in seq order, in (255, 255, 255) with a 1 px dark rim; the level index in `plan_font_5x7` digits (and `-`) at the panel's top left in (200, 200, 200). Plan-tunnel links are drawn as straight runs between their rooms' middles in (110, 100, 90). All by integer rules; polygons are rectangles.

`render --plan <settlement id>` is unchanged. `render --markers` is unchanged (structures add no glyph: their sites already have glyphs).

## 23. The 2D viewer (brief; the viewer engineer writes its notes)

Hover on a site's marker gains `; plan: <structure_text>`, or `; plot of <town>` for role 3. Selecting a site with a structure shows its picture (`render_structure`, all levels) in the browser pane, with the items listed as links to their entities. A hold shows from its settlement's entry. Headless checks proposed: **X0** (`--expect-structures`: the count equals `StructureIndex`; every dungeon site resolves to a structure), **X1** (`--expect-hold`: a hold with quarters on two levels), **X2** (`--expect-sealed-gate`: a mine whose item of kind 6 lies in a gate chamber), **X3** (`--expect-necropolis`: a burial ground of three or more chambers). The scan script gains the witnesses `hold_levels`, `sealed_gate`, `necropolis`, `wild_tower`, `great_dungeon`. The 23 `gdext` checks stay green; `gdext-terrain-check` is near its limit (P6-08d 26) and gains nothing here.

## 24. For the runtime and the 3D track (told, not specified)

- Load `StructureIndex`. `of_site` answers for any site: a structure (build it), a plot (build the plot's building; nothing stored inside), the plan (a ruin), or nothing.
- A structure's frame: anchor cell, `eu`, `ev`, `facing`. Rooms are rectangles in metres at `floor_dm`; the height of a storey is `storey_dm`. `shape` says how to dress them (masonry, cave, hewn, burrow, mound, living wood: a cave's rectangle is its extent, and the runtime roughens it from `layout_seed`); `stone`, `state` and `decay` drive material and ruin; collapsed links are rubble.
- The entrance: `entry` and the point; `road` is the way that leads there; level a short approach as a path. A `hidden` entrance is not signposted. A structure at a plot stands under that plot's building.
- Holds: room 1 lies under the gate court; rooms with `part` > 0 are the plan's parts (true outline from `PlanIndex`), now with a level; quarters hold `lots` dwellings; child mines hang below their parent room. Nothing of a hold shows on the surface but the court.
- Items say in which room the inhabitant, each prize, each book, the seal and the dead are; the locked door's key is where its item says. Clutter, traps and everything else: `layout_seed`.
- `veil` as a settlement's (P6-08c 21).
- Nothing is replayed: every room, link and item is stored.

# Part 5. Invariants, targets, tests

## 25. Invariants (every seed)

1. Coverage: every site of kinds 1 to 10, 12, 13, 15, 16 has one `structure_site` row; every site with a `dungeon` row has role 1 or 2 and a structure; every below settlement has one hold.
2. Identity: every layer and table of 0.58.0 other than `meta` is byte-identical; both history reports differ only in `generator_version`.
3. Levels: a site-owned structure's main levels number its owner's `dungeon.levels` (a necropolis: the largest of its tombs'); a mine has an adit and one working level per depth, each with its deepening event; a hold has one delving level per warren depth.
4. Rooms with `part` 0 on one level do not overlap; every room is reached from the entrance; on the level of the entrance no grown room has f < 0.
5. Guards: every way from the entrance to the far room of a locked or sealed link passes that link's near room. No collapsed link lies on the way to an item.
6. Items: every inhabitant, creature tenant or haunt, prize, book copy, chronicle, seal and burial of a covered site has exactly one item row, in a room of its structure; a sealed horror's seal lies in a gate chamber and the horror beyond a sealed link.
7. Ground: when `structures.entry_unplaced` is 0, every entrance of `entry` 1 to 3 is inside the map and not wet; every entrance of `entry` 4 or 5 lies inside its plot. Every grounded room is dry at its corners and middle.
8. A plot-only site (role 3) has no structure, no room and no item: nothing is planned twice.
9. Every table equals the recomputation (ST10); the same bytes at any thread count and on every platform.

## 26. Targets (1024 defaults; A seeds 0 to 99, B 100 to 199; X 2048 seeds 0 to 9, reported)

Bounds are first estimates from the counts of earlier stages; validation measures them on A and B, and a miss goes to the lead.

| # | Target | Bound |
| --- | --- | --- |
| SS1 | invariants 1 to 9 | hard, every world of A, B, seed 3 at 2048, and the variant sets of FA-05 |
| SS2 | identity | hard; `hash --detail` against 0.58.0 differs only in the lines of 17.4 |
| SS3 | structures per world | median 80 to 220; reported by type |
| SS4 | rooms per dungeon structure | median 8 to 20; at most 80 in one site-owned structure, at most 160 in a hold |
| SS5 | fillers dropped | at most 5% of fillers tried, pooled |
| SS6 | frontier placements | at most 3% of specials, pooled |
| SS7 | ground | `entry_unplaced` 0 in at least 99% of worlds; `ground_relaxed` at most 3% of ground structures; `threshold_wet` at most 1% of wild entrances |
| SS8 | on a way | at least 30% of wild structures have `road` > 0 (reported; trails reach settlements, not sites) |
| SS9 | holds | at least one hold in every default world; holds with quarters on two or more levels in at least 60% of worlds; a child mine in at least 50% of worlds (P5-04: mines in 98%); a sealed gate in at least 10% of worlds (P5-07: sealed wakings) |
| SS10 | variety | at least 8 of the 13 types in at least 90% of worlds; each type in at least 5% of worlds |
| SS11 | **floor (the poorest world)** | every world: at least 10 structures with rooms, of at least 5 types; a great dungeon (9.5) of at least 12 rooms; at least one structure of 3 or more levels; at least one item of kinds 3 or 4 in a vault. Validation names the poorest world and prints its structure list |
| SS12 | size | the eight tables at most 192 KB at the median and 384 KB at most; the world file at most 256 KB larger at the median (3.6% of 7.2 MB) |
| SS13 | time | `generate` at most +0.5 s of processor time at 1024 (28 s) and +2 s at 2048; `StructureIndex::load` at most 100 ms, `verify` at most 500 ms |

The great dungeon is the guaranteed part of the floor; the rest follows from P6-04's dungeons and P6-07b's findables, and is measured.

## 27. Tests

### 27.1 CTest entries (new)

| Entry | Content |
| --- | --- |
| `worldgen-tests-structures` | `derive_structures_p609_test.cpp`: the two data kinds and their checks (exact messages), `structures_order`, schema 35 refusal of 34, the 23 meta keys, `--until`, ST0 to ST9 on corrupt copies (first error, both readers), ST10 through `verify` (a moved room, a changed role in range), `StructureIndex` queries, `structure_text`, report v18, `render_structure` buffers |
| `worldgen-tests-structures-unit` | `derive_structures_p609_unit_test.cpp`: `card` (ties, zero); the local map for the four facings; 7.2's centring at negative and odd values; attach on each side with gap 0 and gap > 0 (door and passage points); fit (a) to (e) each failing alone; the frontier placement on a crowded level; a guard unit and its locked door; a gate unit; the necropolis with 1, 4 and 9 tombs; the class table of 4.2 row by row; the entrance (plot, wild, a wet cell, a road through the cell, downhill ties, a wet threshold on three sides); levels for each type; a child mine under a below plot and under room 1; quarters for q = 1, 2, 3 and G < q; delving and the warren seal; items of every kind and the heart; state for every row of 12; decay bands; wear never on a way to an item; the great dungeon's choice and ties; scale at 600 and 1100 |
| `worldgen-tests-structures-golden` | `derive_structures_p609_golden_test.cpp` |
| `worldgen-tests-structures-property-a`, `-b` | shipped seeds 0 to 4 and 5 to 9 at 512 and the fixtures: invariants 1 to 9 by an independent scan (overlap, reachability, cut vertices, item coverage from the earlier tables), threads 1 and 4 |
| `worldgen-tests-slow-structures` | suite `structures-slow`: identity against 0.58.0's golden at 1024 (seeds 0 and 1); shipped 0 and 1 at 1024 are the golden's; seed 3 at 2048 meets the invariants |
| `worldgen-cli-tests-structures` | `cli_structures_p609_test.cpp`: `--until creatures`, `--until structures`, the full run; report v18 with and without the block; `render --site-plan` for an owner, a member, a plot-only site (exit 3), `--level`, `--hold-plan`, a bad level |

Adapter `worldgen/tests/derive/p6_09_api.hpp` with `p6_09_api_impl.hpp`; checks `p6_09_checks.hpp`. New entries only; nothing is added to the long entries (the debug presets' longest run 600 to 1,150 s). Identity goldens of older slow entries that do not yet exclude tables added since 0.57.0 (P6-08d 26) are the phase close's.

### 27.2 Reference

`worldgen/tests/reference/p6_09_structures_reference.py` recomputes from a world file, the shipped data and this text alone: classes, entrances, levels, rooms, links, items, states, the echo rows, the meta keys, the `[structures]` lines and the `render --site-plan` pixel hash. Commands `golden [--check]`, `identity [--check]`, `vectors`, `grids`, `check-world <db> [--tuning shipped|NAME|DIR] [--cli PATH]`, `dump <db> <site>`, `census <dir>` (SS3 to SS13), `selfcheck`. It reads plans, sites, creatures, spellbooks and chronicles from the world file and needs P3-02's `draw`, `pick`, `chance`, P0-01's `stream_key` and P6-08's `plan_wet` and height port. `p3_data_reference.py` learns the two kinds and the derive id.

### 27.3 Golden files

- **New** `worldgen/tests/golden/p6-09-structures.txt`: constants, fields, meta keys, the vectors of 27.1's unit list, the hand grids, data-check messages, reader corruptions, and world cases `structures-small` seeds 0 to 4 at 512, `structures-deep` seed 0 at 512 and shipped 0 and 1 at 1024 (the eight table hashes, the `[structures]` lines, the meta lines, two `render --site-plan` pixel hashes each).
- **New** identity golden `worldgen/tests/golden/p6-09-identity.txt`, recorded from 0.58.0 (shipped 0 and 1 at 1024): every `hash --detail` line but `file`, `schema`, `table meta` and the eight new tables, and both history reports without `generator_version`. It must not move.
- **Older goldens** by L-M1 only (version constants, header v18, world-file and whole-report hashes, table lists, `EMPTY_WORLD_PAGES`, `constant streams 183`, `p3-01-data.txt` for the new data files).

### 27.4 Fixtures

`worldgen/tests/data/structures/`: `structures-small` (shipped); `structures-deep` (every kit `rooms_min` = `rooms_max` = 6, `gap_max` 0 and `extent` 4, so fillers drop and the frontier placement runs; `quarter_pop_2` 0 and `quarter_pop_3` 0; `collapse_*` 1000; `floor_great` 0); `structures-flat` (`quarter_levels_max` 1, `attempts` 1, `veil` 0). Hand grids `grids.txt` for `derive_structure_on_grid`: a wild tower on a slope; a tower whose cell is wet; a site on a reserved cell inside a town; a mine at a mine-head plot above ground; a child mine at depth 3 with a seal; a mountain hold with a below square; a hill hold without one; a goblin hold with warren depth 2, sealed; a necropolis of five tombs, two with rows; a barrow with three fallen figures; a lair with a horror awake (T = 4); a fallen temple with a relic; an undercroft with no plot. Every full test data root that carries `derive/` gains the shipped tuning, kits and styles.

### 27.5 Hash cases

No case is added when the 23 cases together hold: a hold with quarters on two levels, a child mine with a sealed gate, a delving level, a necropolis of three or more chambers, a wild tower with a book room, a lair with a locked vault, an undercroft and a collapsed link. Validation reports the witnesses; a missing one adds the single case `p6-structures-1024` on a seed validation chooses (Q for the lead, 29).

# Part 6. Readings, proposals, questions

## 28. Readings

- **R-1 New tables, not codes in the P6-08 tables.** The overview (3.1 row P6-09, 6) and P6-08 16 and 23 ("P6-09 appends plans of `owner_type` 9") expected rows in `site_plan` and `plan_part`. As built, `PlanIndex` defines those tables as the settlements (PL1, PL7), and they have no level and no link. The as-built reader wins; structures are tables of their own (4.1).
- **R-2 Stored, not generated at runtime.** Design 7 "Dungeons" has the runtime generate a dungeon's layout from its site record and `layout_seed`, graph first. Paul's decision for this stage binds: rooms, links, levels and the places of inhabitant, prize, book and goal are stored; the runtime fits pieces and fills rooms. The stored graph has the design's lock, key and goal.
- **R-3 `dungeon.levels` and holds.** For a structure of its own, `dungeon.levels` is its number of main levels. A lair or ruin inside a dwarven or goblin hold is a member of the hold, whose levels follow the hold (10.7); its `dungeon.levels` stays as P6-04 wrote it and is not mapped. `dungeon` is not changed.
- **R-4 The plot, not the cell.** P6-08 29 item 6: a site in a town is keyed off its plot. A structure under a town has its entrance at the plot's centroid in the plan's frame, not at the site's map cell.
- **R-5 Mines.** Design 7 and Paul (2026-12-19): a mine is entered from its settlement. A mine's structure starts at its mine-head plot (or its hold's hall); the mine's own cell only gives the direction the workings run.
- **R-6 Ended sites in towns.** A temple, guild house or order house that ended before its town's plan year, or whose plot went unplaced, has no plot and gets none here (role 5): the town was built over it.
- **R-7 The necropolis.** Proposals (P6-04, L-S9): the tombs of one settlement share one burial ground, "which P6-09 may plan as one necropolis". Taken: one structure, one chamber per tomb.
- **R-8 Axis.** Structures are aligned to the map's four cardinals, not to the sixteen directions of settlement plans, so that rooms are exact rectangles and overlap is an exact test. Plan parts referenced by a hold keep their own outlines; their room rectangle is a bounding box.
- **R-9 `site.ending` codes.** "Fallen" for a site reads the mask `fallen_site_endings`, shipped for codes 4 (lost), 5 (fallen), 8 (suppressed), 9 (taken); the lead checks the mask against `schema.md`'s list of `site.ending` at approval (29 item 4).
- **R-10 Far ferry landings.** P6-08 13 left a landing farther than `reach_m` from its town "to P6-09". No default world has a ferry (P6-06a); not taken here (31).

### 28.1 Proposals material (for the lead to file; the design doc is not edited)

"Schema 35: site plans (P6-09)": eight tables (`structure_kit`, `structure_style`, `structure`, `structure_site`, `structure_level`, `structure_room`, `structure_link`, `structure_item`), written by the derivation stage `structures` after `creatures`; data kinds `structure_kit` (13 types) and `structure_style` (one per race), tuning `derive.structures`, streams 181 to 183. For the design conversation: (1) design 6 lists `site_plan` and `plan_part` as the plans of settlements; site plans are the `structure*` tables (R-1); (2) design 7 "Dungeons" should say that the room graph, levels and the places of inhabitant, prize and goal are stored at world creation, and the runtime fits pieces (R-2); (3) design 7's "may come later" for underground realms in three dimensions is built here as levels over the P6-08c parts (10); (4) battlefields and graves have no plan; (5) a building on a town plot has no stored interior.

## 29. Points for the lead (each with a recommendation)

1. **Stage and table names** `structures`, `structure*`, since `site_plan` is taken. Recommend as written.
2. **`verify` out of `load`** from the start (as `PlanIndex` since P6-08c). Recommend yes.
3. **Hash case** only if a witness is missing (27.5). Recommend as written.
4. **`fallen_site_endings`**: confirm the codes against `schema.md` (R-9); a wrong code changes only `state` 2 against 3.
5. **Hooks.** A later hooks change may name the goal room; none here, so `hooks` bytes do not move.
6. **Report position**: `[structures]` before `[sky]` moves no v17 line but shifts where `[sky]` starts; the L-M1 re-record covers it. Alternative: append last. Recommend before `[sky]` (stage order).

## 30. Questions for Paul

Each has a recommendation, which this spec is written on. Rows Q-P6-09-1 to 8 go into `docs/questions-for-paul.md`.

1. **Q-P6-09-1 How big is a dungeon?** As specified a level has 4 to 10 rooms and a dungeon 5 to 30, rooms 4 to 12 m a side, with one great dungeon a world of 12 or more rooms a level. Larger dungeons cost file size and play time per site. **Recommend:** these sizes; they are data and can grow after you walk one.
2. **Q-P6-09-2 How many levels at most?** P6-04's cap of 4 for a dungeon; a hold up to 3 quarter levels and 3 delving levels, with a mine up to 4 levels below that; towers up to 6 storeys. **Recommend:** keep these caps.
3. **Q-P6-09-3 Quarters below each other.** The spec stacks the galleries P6-08c already laid on up to three levels by population, so they lie at different depths but not directly over one another, and no dwelling is added. The alternative repeats galleries directly beneath, which adds dwellings beyond the plan's count. **Recommend:** stack what exists.
4. **Q-P6-09-4 Buildings on town plots.** A guild house, temple, order house, library, shrine or harbour house in a town has no stored interior; its plot is its plan and the runtime builds it like its neighbours. Only what is a dungeon under a town is stored (mine, sanctum, fallen temple, lair, undercroft, tombs). **Recommend:** yes.
5. **Q-P6-09-5 Graves, battlefields, plain tombs.** Graves and battlefields get no plan. A tomb or barrow with nothing inside is stored as sealed: an entrance and one chamber with its dead. **Recommend:** yes.
6. **Q-P6-09-6 The great dungeon.** Every world's richest dungeon is made larger than the rest, so no world lacks one big place to explore. **Recommend:** yes.
7. **Q-P6-09-7 Living holds too.** Every dwarven and goblin place, standing or fallen, gets its record in three dimensions, not only the ruins. **Recommend:** yes; a living hold is where the player first sees the form.
8. **Q-P6-09-8 How different are the peoples' places?** One grammar; the peoples differ by scale (faerie 60%, orc 110%), shape (masonry, hewn, burrow, living wood), way down (stair, shaft, ramp) and height (elven towers a storey taller, dwarven a storey lower). Distinct grammars per people would be a later stage. **Recommend:** this much now.

## 31. Open items

- Far ferry landings (R-10): no default world has a ferry; to P6-10 or the next change to ferries.
- Surface rooms are tested at five points, not at every metre as plots are; a river band may cross a large yard between them (counted nowhere). Tighten if the review images show it.
- A wild structure's footprint test reads settlement footprints only; two wild structures on neighbouring cells may overlap at ground level (P6-04 keeps searched sites apart by the taken mask, history's sites not). Reported by the census if it occurs.
- Trails end at settlements, so most wild structures have no `road` (SS8); a derived path to each site would be a change to `routes`.
- A hold's plan rooms are bounding boxes of rotated parts and may overlap one another on level −1 (ST6 exempts them).
- Members of a hold do not use their `dungeon.levels` (R-3).
- `verify` reruns the generator's path, so only the reference's `check-world` is independent (as P6-08c audit A1); a slow entry running `check-world` on one world is suggested for the phase close.
- The targets of 26 are estimates until validation's census; SS11's floor beyond the great dungeon is measured, not guaranteed.
- The viewer part (23) and the 3D track's stage (24) are theirs.
- MSVC is proven only by CI.

## Revision notes

- r1 (2026-12-22): first text.
