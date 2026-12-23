# P6-09 Site plans

Status: **r3, 2026-12-23, as built.** Generator 0.59.0, schema 35, world report v18. r3 records the stage as built, integrated and calibrated, with the lead's rulings L-1 to L-29, R2-1 to R2-4, R3-1 to R3-3 and R4-1 to R4-4 (table in 28) and Paul's answers of 2026-12-22 and 2026-12-23 (30); revision notes at the end.

Baseline: generator 0.58.0 (P6-08d), schema 34, world report v17, history report v23, 180 streams, 18 stages ending `plans, moods, creatures, sky, hooks`, 67 tables, 17 data kinds, 23 `world-hashes.sh` cases, an empty world 86 pages. This stage is generator **0.59.0**, schema **35** (nine new tables, no change to any existing table), world report **v18**, history report v23 unchanged, streams **181 to 184** (184 streams), 19 stages, 76 tables, 19 data kinds, an empty world 98 pages. It changes no history byte and no row of any existing table except `meta`.

Read: P6-00 (3.1 row P6-09, 3.2, 5, 6, 7.1; Q-P6-00-3); design 7 ("Style of built places", "Cities and villages", "Dungeons"), design 5 "The deep"; proposals "Mines at their holds, and underground realms in three dimensions", "References for town and dungeon layout"; P6-04 (5, 6.5, 7.1, 8, 12, 13), P6-04a (4 to 9, 12), P6-06 (`spellbook`), P6-07 (`chronicle`), P6-07a (rock type), P6-08 (2, 4, 6, 13, 16, 17, 23, 29 item 6), P6-08b/c (5.4, 10.2, 10.7, 10.10, 14 to 17, 21, 31 (f)), P6-08a (5, 8, 14.2), P6-08d (form); P5-07 (depths, warrens); P1-05 (layer `ore`). Layout generators named in the proposals (room-and-corridor, BSP, cellular caves, ward generators) are method references only; no source was read or linked, and every rule below is our own integer rule.

## 0. Scope and words

A **site plan** is the stored plan of a built place that is not a settlement. The table name `site_plan` is P6-08's and holds settlement plans; it keeps its name and its rows. This stage's tables are named `structure*`, and the text says **structure** for one stored site plan.

In scope: which sites get a structure and which are already covered by a plot of a settlement plan (4); levels, rooms, links and what sits where (5 to 11), laid out by the **family** of the place (7: a building, a mine, a cavern, a crypt, a hold); dwarven and goblin holds in three dimensions, with mines attached to them (10); major catacombs (9.3); ways dug by an occupant (9.6); entrances on real ground (6); states of ruin of the place and of each room (12); kits and styles as data (13, 14).

Not here: meshes, tiles, furnishing, clutter, traps, room names (runtime, from the structure and `layout_seed`); interiors of buildings on town plots (runtime, from the plot, 4.2); townspeople; any history change; P6-09a's monsters; P6-09b's great matter; the 3D drawing of sites (24); far ferry landings (31).

# Part 1. Rules

## 1. Purpose

The runtime builds every dungeon, tower, tomb and hold from stored records and replays nothing. This stage, the pipeline stage **`structures`**, stores for each planned place: its entrance on the ground, its levels, its rooms (an integer rectangle in metres, an outline where the room is rough, and a state of ruin), the links between rooms (doors, passages, stairs, shafts, sealed gates, burrows), and the room in which each inhabitant, prize, book, chronicle, seal and burial of the earlier tables sits. A join table says, for every built site, whether it has a structure, is a member of one, or is a plot of a settlement plan.

What kind of space a place is decides how it is laid out (Paul, 2026-12-22): a mine has a haulage way, long drifts and workings; a creature's cavern rough chambers and winding passages; a tower rooms on each floor; a tomb galleries with chambers off them. Section 7 gives each family its own rule and its own meaning of "room".

## 2. Terms and inputs

- `div`, `mod`, `rnd(a, n)`, `isqrt`, map metres, anchor, plan units (metres from the anchor), `O_s`, E (the history's end year): P6-08 2. `plan_wet`, `plan_height_mm` (h): P6-08 6, 17. `draw`, `pick`, `chance`, `stream_key`: P3-02 4.1 as P6-04a uses them. `as_i64`: P6-04 4.
- **Step**: 2 m (`STRUCTURE_STEP_M`, a constant). Room sizes and positions are whole steps in a **local frame** (f forward, r right), f and r integers. A room is a half-open rectangle [f0, f1) × [r0, r1); wf = f1 − f0, wr = r1 − r0.
- **Cardinals** V_0 = (0, −1) north, V_1 = (1, 0) east, V_2 = (0, 1) south, V_3 = (−1, 0) west. **card(V)**: |V_x| > |V_y| gives 1 when V_x > 0 else 3; otherwise 2 when V_y > 0, else 0 (also for the zero vector).
- **Frame** of a structure: entrance point **En** = (`eu`, `ev`) in plan units from its anchor; `facing` d (the cardinal the entrance looks out to); forward φ = (d + 2) mod 4; F = V_φ, R = V_{(φ + 1) mod 4}. Local metres (a, b) map to plan units **En + a F + b R**. A room's stored rectangle is the image of its corners (2 f0, 2 r0) and (2 f1, 2 r1), as (min u, min v, max u, max v). The map is exact (quarter turns only, no reflection).
- A site's **dungeon row**, inhabitant, goal, prizes: P6-04 8, P6-04a 7. Its **occupant**: `CreatureIndex::occupant_of(site)` (P6-08a 14.2: a tenant or successor creature place, else the dungeon's inhabitant); for a site with no dungeon row, type 8 with the place id when `CreatureIndex::of_site(site)` exists (a haunt), else none. A **sealed horror** is an occupant of type 3.
- **Digger**: an occupant whose kind has `digs` 1 (13.1): type 1 or 2, the kind of its `monster` row; type 7, the monster kind; type 6, the beast; type 8, the creature kind of its place. Types 3, 4 and 5 never dig.
- **Burial ground**, first tomb: P6-04 6.5. rest(f): P6-04 7.1. Mine **depth** and seal: P6-04 2. **Warren depth** of settlement s: the largest value `depth` of its events of kind 98 `warren_delved`, 0 when none; s is **warren-sealed** when an event of kind 99 names it.
- **Plot of a site** x in plan p: the kind-7 part of p whose `ref` is x and whose `use` is the one of 4.2's table for x's kind; the smallest seq when several. **Below plot**: `PlanIndex::below`. **Centroid** of a plot: (rnd(Σu, 4), rnd(Σv, 4)) of its four points. Plan centre C = (`cx`, `cy`).
- **Below settlement**: a settlement whose plan is not empty, whose founder kit (`site_plan.kit`) has `above` < 1000 and `tunnel` > 0 (P6-08c 10.2), and whose plan has at least one part of kind 11 or one below plot. Shipped: dwarven and goblin places.
- Population P of a settlement at its plan year: P6-08 2. Its **age** A: its plan year minus `settlement.founded_year`.
- Readers used: `HistoryView` and the digest tables, `SiteIndex`, `PlanIndex`, `RoadIndex`, `RockIndex`, `CreatureIndex`, `SpellbookIndex`, `HookIndex` (chronicles). Layers: `elevation`, `water`, `river`, `flow_dir`, `rock_district`, `ore`.

## 3. Place in the pipeline

- Stage **`structures`**, **after `creatures` and before `sky`**: `… plans, moods, creatures, structures, sky, hooks`. It needs the occupants of `creatures`; `hooks` stays last so that a later hooks change may name a room without moving a stage. `hooks` and `sky` do not read it, so none of their bytes move. `--until creatures` writes no structure; `--until structures` writes everything but sky and hooks.
- **Chronicles before hooks.** Table `chronicle` is written by `hooks`, which runs later. The stage therefore derives the chronicles itself, by the rule of P6-07 under the run's hooks tuning, and a kind-5 item (11) stores the id the chronicle will have. The reader takes the table when `hooks` ran, and otherwise recomputes the chronicles with the shipped hooks tuning (`HooksTuning{}`). So a world generated `--until structures` with a hand-made hooks tuning can fail ST14; such a world is not supported (31).
- It runs only when `history`, `routes`, `sites`, `marks`, `spellbooks`, `rock`, `plans`, `moods` and `creatures` ran in the same run; a missing one is a fatal precondition (as P6-08d R-5).
- Code: `worldgen/src/derive/structures.cpp` (field tables, kits, pre-pass, the choice of the great dungeons), `structures_stage.cpp` (the stage entry), `structures_ground.cpp` (6), `structures_grow.cpp` (7.1 to 7.4, 7.8, 7.9, 8, 9), `structures_built.cpp` (7.5), `structures_mine.cpp` (7.6), `structures_crypt.cpp` (7.7, 9.3), `structures_hold.cpp` (10), `structures_items.cpp` (11), `structures_wear.cpp` (12), `structures_dug.cpp` (9.6), `structures_internal.hpp`, `structure_checks.cpp`, `src/inspect/structures_draw.cpp`, `src/inspect/structures_report.cpp`; data kinds in `worldgen/src/data/kinds_structures.cpp` (and the optional field `digs` in the loaders of `creature`, `beast` and `monster`); public `worldgen/derive/structures.hpp`, `worldgen/stages/structures.hpp`; reader `worldgen/inspect/structure_index.hpp`. The lint's `DERIVE_DIRS` gains the stage header.
- Structures are independent given the pre-pass (4.4), except that a child mine reads its hold's rooms (holds are built first) and that the burrows between structures (9.6 step 4) are laid in a last pass over finished structures, in id order. An implementation may build in blocks on the run's threads as `plans` does; rows are written in id order and no byte depends on the thread count.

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

### 4.3 Structure types and families

| `type` | Word | Family (13) | What it is |
| --- | --- | --- | --- |
| 1 | tower | 1 built | a caster's tower in the wild: rooms on every storey, a cellar |
| 2 | shrine | 1 built | a marked place: a small house with its altar room |
| 3 | temple | 1 built | a hall of rooms with the sanctuary block rising behind; a crypt floor below when it is a dungeon |
| 4 | sanctum | 4 crypt | a hidden cult's cave or cellar, or a refuge in the wilds: a rough gallery with cells off it |
| 5 | seat | 1 built | an order's fortress in the wild: one block of halls with the keep rising behind |
| 6 | outpost | 1 built | a monster's camp: a rough house |
| 7 | lair | 3 cavern | a cave lair or den: rough chambers and winding passages |
| 8 | mine | 2 mine | a haulage way, drifts and workings on the adit level and on one working level per depth |
| 9 | undercroft | 1 built | the cellars of a fallen town of a people that builds above ground: floors of rooms one under another |
| 10 | tomb | 4 crypt | a caster's tomb |
| 11 | necropolis | 4 crypt | a settlement's burial ground: galleries with one chamber per ruler; a **major catacomb** when large or old (9.3) |
| 12 | barrow | 4 crypt | a mound over the dead of a battle: a passage grave |
| 13 | hold | 5 hold | the halls below of a dwarven or goblin place (10); its delving levels are laid as a mine's |

The family is the kit's field `family`, stored on `structure_kit` and on `structure`. The **shape** (14) says how the place is dressed; the family says how it is laid out. A level is **rough** when its family is 3, or its family is 2, 4 or 5 and the structure's resolved shape is 2 cave or 4 burrow: its rooms have irregular outlines and its passages wind (7.8). So a sanctum is a crypt in a cave, and a goblin ruler's tomb or a goblin warren's delving level is rough because the goblin style builds burrows.

### 4.4 Pre-pass and ids

1. Holds: the below settlements, ascending settlement id. Then site-owned structures: the role-1 sites of 4.2, ascending site id. Structure ids 1, 2, … in that order, gapless.
2. **Key** κ and **way** w of a structure, used in every draw: hold: κ = settlement id, w = 101; site-owned: κ = the owner site id, w = 1 (two id spaces, so two ways).
3. **Builder race**: hold and undercroft: the plan's `kit`; tomb and necropolis: the race of the (first) tomb's `founder_civ`; lair and outpost: 0; others: the race of the site's `founder_civ`. A civilization id that names no row reads as 0. Race 0 uses the style row of race 0 (14).
4. **Resolved kit** of a structure: the kit of its type (13) with the style of its builder race (14): every size field x of the kit becomes `sc(x) = max(1, rnd(x × scale, 1000))` when used; `shape` = the style's `built` when the kit's `shape` is 1, else the kit's; `descent` = the style's when the kit's is 0, else the kit's; `storey_dm` and `hall_m` the style's.
5. Decided in the pre-pass, from earlier tables only: the class of every site (4.2); the candidates for the great dungeons, their order and which are worthy (9.5); the catacomb flag (9.3); each structure's `state`, `decay` and lost storeys (12.1, 12.2); its digger (9.6). The great dungeons themselves are chosen after the pre-pass by trial builds (9.5), before any structure is built for output; ids, keys and the build order are those of step 1 and never depend on the choice.
6. Order within a structure: 6 (entrance), 5 (levels), 7 to 9.5 or 10 (rooms and links), 11 (items), 12.3 (wear), 9.6 steps 1 to 3 (dug ways). After every structure: 9.6 step 4.

## 5. Levels

Level **index**: 0 at the entrance ground, positive above, negative below. Each level has an **ordinal**: 1, 2, … for the main levels counted inward from the entrance, 0 for the others.

For a site-owned structure with owner x: **T** = x's `dungeon.levels` when x has a row, else 1. For a necropolis: T = max(1, the largest `levels` over its tombs' rows), and for a major catacomb T = T_c (9.3). **Base** b and **top** t: a child mine (10.6): b = the level of its parent room, t = −1; a structure whose entrance is at a plot (6.1): b = 0, t = −1 (it lies under the plot's building); otherwise b = 0 and t = the kit's `top` (0 or −1).

| Levels | Index | Ordinal | Kind |
| --- | --- | --- | --- |
| main, o = 1 … T | b + t − (o − 1) | o | by the rule below |
| upper storeys, k = 1 … n_up − n_lost (kit `core` > 0, t = 0) | k | 0 | 2 storey |
| cellar (kit `cellar` 1, x has no row, t = 0) | −1 | 0 | 3 cellar |

n_up = 0 when the kit's `up_max` is 0; else min(6, max(1, `up_min` + pick(draw(K_S, w, κ, 0, 0), `up_max` − `up_min` + 1) + the style's `storeys_add`)). n_lost: the storeys a ruin has lost from the top (12.2); a lost storey has no level row.

Main level kind, the first that holds: type 8: o = 1 gives 5 adit, o ≥ 2 gives 6 working; family 3 gives 4 cave; resolved shape 5 gives 10 mound; family 4 gives 11 crypt; index 0 with kit `yard` > 0 gives 1 ground; else 3 cellar. Hold levels: 10.

`floor_dm` = index × `storey_dm`. `event`: for a working level of ordinal o, the smallest event id of kind 93 with `site` the mine and value `depth` ≥ o − 1; for a delving level k of a hold (10.5), the smallest event id of kind 98 naming the settlement with `depth` ≥ k; else 0. So a mine's depth and a warren's depth show as levels, each with the event that dug it.

So `dungeon.levels` is the number of main levels of an owner's structure (invariant 3; a major catacomb may have more). Level caps: P6-04's `LEVELS_MAX` 4 for main levels, a major catacomb included; at most 6 storeys; a hold has at most 3 quarter levels and 3 delving levels; a child mine hangs up to 4 levels below its parent room (Q-P6-09-2).

## 6. Entrances on real ground

### 6.1 At a plot

When the owner site has a plot in its settlement's plan (4.2's use; the necropolis: the burial-ground plot whose `ref` is the first tomb; the undercroft: the first existing plot of its settlement's plan with use 11, 27, 30, 31 or 10, in that order, smallest seq): anchor = the plan's anchor cell; `plan` = the plan id, `part` = the plot's seq; En = the plot's centroid (the undercroft with no such plot: En = C, `part` 0). Forward φ: a mine: card(M − (O + En)), M the centre of the mine's own cell (the haulage way runs towards the mine's ground); others: card(En − C). `facing` = (φ + 2) mod 4. `road` 0. `entry` 4 (a stair in a surface plot) or 5 (a door in a below plot). The plot is dry at every metre and fronts a street by P6-08b, so the entrance is on real ground and reached by a way.

### 6.2 In the wild

Otherwise the anchor is the site's own cell, `plan` and `part` 0, and:

1. **Ground.** Candidates P = O + (2i, 2j), ordered by (max(|i|, |j|), j, i), for max(|i|, |j|) ≤ `entry_search` steps. The first P that is inside the map, not wet (`plan_wet`), and inside no settlement footprint (`PlanIndex::inside`) other than that of the site's own `settlement`, gives En = P − O. None: En = (0, 0) and `structures.entry_unplaced` += 1.
2. **Approach.** Among the `road` rows that are not sea routes (roads, pass roads and trails; a ferry road's water crossing cells excepted) with `built_year` ≤ E (old roads count: a broken road still leads there) that have a chain cell c with Chebyshev distance ≤ `road_reach_cells` from En's cell: the one of smallest (|centre(c) − (O + En)|², road id, chain index). `road` = its id; d = card(centre(c) − (O + En)), and when that vector is zero, card of the vector to the chain's previous cell (the next, when c is the first). No such road: `road` 0 and d = the cardinal k minimising h(O + En + 16 V_k), ties to the smaller k (the entrance opens downhill).
3. **Threshold.** The outside point O + En + `threshold_m` × V_d must be inside the map and not wet; else d becomes the first of d + 1, d + 2, d + 3 (mod 4) that passes; none: d stays and `structures.threshold_wet` += 1.
4. `entry`: kit `yard` > 0: 1 door; t = 0: 2 mouth (cave, adit, mound); else 3 stair down. `hidden` = the kit's.

A child mine: `entry` 6 (from its parent room, 10.6). A hold: `entry` 7 (its gate, 10.1).

### 6.3 The entrance link (L-2)

The entrance link (kind 1, link 1) runs from the entrance ground to main level 1: `level` = b and `to_level` = b + t (5). So a site-owned structure at ground has (0, 0), one under a plot or with a stair down (0, −1), a child mine (the parent room's level, one below it), a hold (0, −1). Every site-owned structure, a child mine included, stores its two points (7.2) with `a` 0; a hold's has one point, the plan centre (10.1).

## 7. Laying out a level

### 7.0 The families (Q-P6-09-1 and 2, decided)

Every level but a hold's plan levels (10.1 to 10.3) is laid by the rule of its family. "What 5 to 30 rooms means" by family, at scale 1000 and the shipped kits:

| Family | What counts as a room | Per level | Sizes | Passages | Levels |
| --- | --- | --- | --- | --- | --- |
| 1 built (7.5) | a room of a floor: the footprint is divided | 2 to 16 rooms a floor; a tower floor 2 to 4, a seat or undercroft floor 6 to 12 | footprint 8 to 28 m a side; rooms 4 to 10 m | doors between neighbours; one stair that lines up through the storeys | up to 4 main floors, 6 storeys, a cellar |
| 2 mine (7.6) | a **working** (a stope); junctions on the haulage way are stored as rooms but not counted | 2 to 5 drifts of 1 or 2 workings: 2 to 10 workings and 1 to 4 junctions | workings 4 to 12 m | haulage segments 12 to 32 m; drift segments 20 to 80 m, a drift of two workings up to 160 m; shafts between levels | the adit level and one per depth, up to 4 |
| 3 cavern (7.4) | a rough chamber with an irregular outline | 3 to 6 chambers and the special rooms | chambers 4 to 10 m, the main ones up to 16 m | winding, up to 8 m | 1 to 4 |
| 4 crypt (7.7) | a gallery, a burial chamber, a cell or a niche | 1 to 3 galleries (a catacomb up to 5), 2 to 6 cells and niches, one chamber per tomb | galleries 2 m wide; a necropolis's 32 to 56 m long, the others 4 to 20 m; chambers 4 to 8 m; niches 2 m | doors off the galleries | a plain tomb or barrow one chamber; a necropolis by its tombs; a major catacomb 2 to 4 |
| 5 hold (10) | the plan's halls and quarters; delving levels as a mine | 10 | 10 | 10 | 10 |

So a typical dungeon still stores 5 to 30 rooms; what a room is, how large and how far apart depends on the family. The caps on levels are those of section 5.

### 7.1 Indices, sizes and counts

A level has an entry room, its **parts** (rooms of the family's rule) and a list of **specials** (9). Rooms of a level are indexed i = 0, 1, … in the order tried (a dropped room keeps its index; built floors: 7.5). λ = index + 64; b_i = 4096 λ + i.

Sizes: an ordinary room (a cavern chamber, a working, a cell): wf = sc(`room_min` + pick(draw(K_S, w, κ, b_i, 0), `room_max` − `room_min` + 1)), wr likewise with k = 1. Main rooms (entry rooms of main levels outside family 1, inhabitant rooms, burial chambers, gate chambers): the same with `main_min`, `main_max`. Vaults: v = sc(`vault`), square. A junction and a niche are 1 × 1.

The level's **count** n = `count_min` + pick(draw(K_S, w, κ, 4096 λ + 4095, 0), `count_max` − `count_min` + 1): chambers in a cavern, drifts in a mine, galleries in a crypt. For a great dungeon (9.5), n = `count_max` + `great_add` with no draw.

### 7.2 Entry rooms (families 2, 3, 4)

- The level that holds the entrance: f ∈ [0, wf), r ∈ [−(wr div 2), −(wr div 2) + wr). The entrance link (kind 1) has the points local (−`threshold_m`, 1) and (0, 1).
- A level reached from above or below at the local point (a, b) in metres (8): **f0 = (a − wf + 1) div 2** and **r0 = (b − wr + 1) div 2** (floor division, also for negative values). The room spans the metres [2 f0, 2 f0 + 2 wf), so its middle 2 f0 + wf is a or a + 1, and the point lies inside the room since wf, wr ≥ 1. Example: a = −7, wf = 3: f0 = (−9) div 2 = −5, metres [−10, −4), middle −7.

### 7.3 Attaching a room

Room c of size (wf, wr) against a placed room p on **side** σ (0 forward +f, 1 right +r, 2 back −f, 3 left −r) with **gap** γ ≥ 0 steps and **slide** s:

| σ | c | slide range | corridor (γ > 0) |
| --- | --- | --- | --- |
| 0 | f0 = p.f1 + γ, r0 = p.r0 + s | 1 − wr … p.wr − 1 | f ∈ [p.f1, c.f0), r ∈ [m, m + 1) |
| 2 | f0 = p.f0 − γ − wf, r0 = p.r0 + s | the same | f ∈ [c.f1, p.f0), r ∈ [m, m + 1) |
| 1 | r0 = p.r1 + γ, f0 = p.f0 + s | 1 − wf … p.wf − 1 | r ∈ [p.r1, c.r0), f ∈ [m, m + 1) |
| 3 | r0 = p.r0 − γ − wr, f0 = p.f0 + s | the same | r ∈ [c.r1, p.r0), f ∈ [m, m + 1) |

m = (max(p.lo, c.lo) + min(p.hi, c.hi) − 1) div 2 over the shared interval of the lateral axis (r for σ 0 and 2, f for 1 and 3); the slide range makes it at least one step long. The **centred slide** is s = (p.w − c.w) div 2 on the lateral axis (floor division), which lies in the range.

c **fits** when: (a) c overlaps no placed room and no corridor of the level; (b) its corridor overlaps no room and no corridor; (c) where the kit's `extent` > 0 and c is not a gallery, c lies within `extent` steps of the entry room: c.f0 ≥ e.f0 − sc(`extent`), c.f1 ≤ e.f1 + sc(`extent`), and likewise in r; (d) on the level that holds the entrance, c.f0 ≥ 0 and the corridor's f ≥ 0 (nothing is dug out in front of the door). Rectangles are half-open; touching is not overlapping.

The link: γ = 0: a **door** (kind 2), one point on the shared wall at the middle of step m; local metres (2 p.f1, 2m + 1) for σ 0, (2 p.f0, 2m + 1) for σ 2, (2m + 1, 2 p.r1) for σ 1, (2m + 1, 2 p.r0) for σ 3. γ > 0: a **passage** (kind 3): that point, the matching point on c's wall, and on a rough level the winding points between them (7.8). `a` = p, `b` = c, width sc(1) × 2 m. This link is c's **tree link**, and p its **tree parent**; **tree depth** is 0 for a level's entry room and the parent's + 1 otherwise.

### 7.4 Family 3, cavern: placing by attempts

After the entry room, n chambers (role 2), then the specials.

- **A chamber** i: for attempts t = 0 … `attempts` − 1: parent: when chance(draw(K_G, w, κ, b_i, 8t), `branch`), the last placed room that is not special; else the placed non-special rooms in placement order, picked by pick(draw(K_G, w, κ, b_i, 8t + 1), their count). σ = pick(draw(…, 8t + 2), 4); γ = sc0(`gap_min` + pick(draw(…, 8t + 3), `gap_max` − `gap_min` + 1)), sc0(x) = rnd(x × scale, 1000); s = lo + pick(draw(…, 8t + 4), hi − lo + 1). The first attempt that fits places it. None: it is dropped, `structures.rooms_dropped` += 1.
- **A special** (or a unit, 9.1): the same attempts with its parent rule in place of the parent draws (rule **deep**: the placed non-special room of largest tree depth, ties to the larger f1, then the smaller index; rule **any**: the second draw above). None fits: the **frontier placement**: p = the placed room of largest f1 (ties: the smaller index), σ = 0, γ = sc0(`gap_min` + pick(draw(K_G, w, κ, b_i, 64), `gap_max` − `gap_min` + 1)), s by draw (…, 65). It always satisfies (a), (b) and (d): no room and no corridor reaches beyond the largest f1. It is exempt from (c); `structures.frontier` += 1.

The level is rough: every room gets an outline and every passage winds (7.8). The frontier placement is the fallback of specials in families 2 and 4 as well.

### 7.5 Family 1, built: floors of rooms

**Footprint.** W_f = sc(`span_min` + pick(draw(K_S, w, κ, 1, 0), `span_max` − `span_min` + 1)), W_r likewise with k = 1; for a great dungeon both are sc(`span_max` + `great_add`), cut to sc(`yard`) when the kit has a yard. The footprint is f ∈ [0, W_f), r ∈ [−(W_r div 2), −(W_r div 2) + W_r). It is at least 2 × 2 steps (13's ranges).

**Ground.** A footprint that stands at ground (a level of kind 1) must be **grounded**: its four corners and its middle, as map metres, are inside the map and not wet, and: when the anchor cell's centre is inside some settlement footprint (the site stands on a cell that plan reserves, P6-08 5.4), inside the anchor cell's own 16 m square, which is the map metres 16a to 16a + 15 on each axis for the cell index a (half-open at the far edge; L-17); otherwise inside no settlement footprint. For j = 0, 1, …: the footprint (max(2, W_f − j), max(2, W_r − j)); the first grounded one is used. None down to 2 × 2: 2 × 2 is used and `structures.ground_relaxed` += 1. Data keeps `span_max` ≤ `yard`, the ground a building may take.

**Core.** Kit `core` 1: the footprint. `core` 2: its back half, f ∈ [W_f − (W_f + 1) div 2, W_f), all r (the keep or sanctuary block). Storeys and the cellar have the core as their floor rectangle; every main level has the footprint, one under another.

**The stair cell.** With `core` > 0: f_s = core.f0 + pick(draw(K_S, w, κ, 0, 2), core.wf), r_s = core.r0 + pick(draw(K_S, w, κ, 0, 3), core.wr); when that is the door's step (0, 0), f_s = 1. On every floor from the cellar to the top storey, the room that holds this step is the floor's **stair room**; the stair between two adjacent floors is one link of the structure's descent kind at the cell's middle, local metres (2 f_s + 1, 2 r_s + 1), `a` the stair room of the upper floor and `b` that of the lower. So the stair lines up through the storeys.

**Dividing a floor.** split(rect, node, depth), from (the floor rectangle, 1, 0), with m = sc(`room_min`), M = max(m, sc(`room_max`)), L the longer side of rect (f when equal), key b = 4096 λ + node:

1. A **leaf** when L < 2m, or depth = `split_depth`, or L ≤ M and not chance(draw(K_S, w, κ, b, 4), `split_permille`).
2. Otherwise cut the long axis at c = lo + m + pick(draw(K_S, w, κ, b, 5), L − 2m + 1); recurse on the low part (node 2·node, depth + 1) and the high part (node 2·node + 1, depth + 1).
3. A floor that must hold a unit (9.1) and would be a single leaf is cut once at lo + L div 2 on its long axis, with no draw.

The leaves, sorted by (f0, r0), are the floor's rooms, with indices 0, 1, … in that order. Two leaves are **neighbours** when their rectangles share a wall run of at least one step.

**Doors.** The floor's **entry leaf**: on the level that holds the entrance, the leaf with the step (0, 0); on a storey or the cellar, the stair room; on a lower main level, the leaf with the point it is reached at (8). From the entry leaf, breadth first, taking each leaf's unreached neighbours in index order: each newly reached leaf gets a door (kind 2) to the leaf that reached it, at the middle step of their shared run (the m of 7.3), its tree link. Placement order (and seq order) is the order reached. A partition of a rectangle is connected, so every leaf is reached. Loops: 7.9.

**The far leaf** D of a floor: the leaf of largest tree depth, ties to the larger f1, then the smaller index. It has no tree child. Special rooms on a built floor are leaves, not added rooms: see 9.1 and 9.2.

### 7.6 Family 2, mine: haulage way, drifts and workings

Per level (the adit level, each working level, each delving level of a hold):

1. **Mine head.** The entry room e (7.2; main size; role 1). The **haulage row** r_c = e.r0 + e.wr div 2.
2. **The rich side.** With a = 2 e.f1 + `ore_sample_m`: Q_R = local metres (a, `ore_sample_m`) and Q_L = (a, −`ore_sample_m`); ore(Q) = the `ore` layer's value at the cell that holds Q's map metres, 0 outside the map. The rich side ρ is right (σ 1) when ore(Q_R) > ore(Q_L), left (σ 3) when smaller; when equal, right when chance(draw(K_S, w, κ, 4096 λ + 4094, 0), 500), else left.
3. **Drifts** n_d = the level's count (7.1). **Junctions** n_j = (2 n_d + 2) div 3. Junction j = 1 … n_j carries a drift to the rich side; junctions 1 … n_d − n_j also carry one to the other side. So about two drifts in three head for the richer ground.
4. For j = 1 … n_j, in order:
   - **Junction** J_j (role 15, 1 × 1): attached to J_{j−1} (to e for j = 1) on side 0 with γ = sc(`gap_min` + pick(draw(K_S, w, κ, b_i, 0), `gap_max` − `gap_min` + 1)) at row r_c: f0 = p.f1 + γ, r0 = r_c. Its link is a passage (kind 3): a segment of the **haulage way**. It always fits: nothing else lies on row r_c beyond the entry room.
   - Its rich-side drift, then its other-side drift when it has one. A **drift** on side σ: n_w = `sub_min` + pick(draw(K_S, w, κ, b_i, 2), `sub_max` − `sub_min` + 1) workings (b_i of its first working), in a chain p_0 = J_j, p_1, …, p_{n_w}. Working p_k (role 13, ordinary size) is attached to p_{k−1} on side σ with the centred slide and, for attempts t = 0 … `attempts` − 1, γ = sc(`span_min` + pick(draw(K_G, w, κ, b_i, 8t + 3), `span_max` − `span_min` + 1)); the first attempt that fits (7.3 (a), (b), (d)) places it. None: the working and the rest of its drift are dropped, `structures.rooms_dropped` += 1 each. Each link is a passage: a straight **drift segment** of 2γ m.
5. **Specials** (9.1): parent rule **end**: p = the last junction, σ = 0, centred slide, γ = sc(`gap_min` + pick(draw(K_G, w, κ, b_i, 8t + 3), `gap_max` − `gap_min` + 1)) per attempt; none fits: the frontier placement (7.4). So what a mine guards lies at the end of its deepest haulage way.
6. The **shaft station** of the level is its last junction (8).

Passages here are first-class: a level of five drifts stores some 300 to 600 m of them. On a rough level (a goblin warren) workings have outlines and drifts wind (7.8).

### 7.7 Family 4, crypt: galleries and chambers

**Plain form.** A structure of a kit with `sealed_door` 1 none of whose covered sites has a dungeon row, that is not a major catacomb and (type 11) has one tomb, is **plain**: one level with one room, the burial chamber (role 9, main size), which is its entry room (7.2). Nothing else is laid (Q-P6-09-5).

Otherwise, per level:

1. The entry room e (7.2; main size; role 1, the antechamber).
2. **Galleries** n_g = min(9, the level's count + the additions of 9.3). The **spine** G_1 (role 16): size (sc(L_1), 1) with L_k = `span_min` + pick(draw(K_S, w, κ, b_i, 0), `span_max` − `span_min` + 1), attached to e on side 0, γ = 0, centred. **Cross galleries** G_k, k = 2 … n_g (role 16): size (1, sc(L_k)), attached to G_1 on side 1 when k is even, else 3, γ = 0, slide s_k = ((k div 2) × G_1.wf) div (n_g div 2 + 1). A gallery that does not fit ((a), (b), (d)) is dropped (counted). The spine always fits on a level that holds only e.
3. **Cells** n_c = `sub_min` + pick(draw(K_S, w, κ, 4096 λ + 4093, 0), `sub_max` − `sub_min` + 1). Cell i is a **niche** (role 17, 1 × 1) when chance(draw(K_S, w, κ, b_i, 2), `niche_permille`), else a chamber (role 2, ordinary size). For attempts t: the gallery g = the placed galleries in placement order picked by pick(draw(K_G, w, κ, b_i, 8t + 1), their count); σ = base + 2 × pick(draw(…, 8t + 2), 2), base 1 for the spine and 0 for a cross gallery (its two long sides); γ = 0; s by draw (…, 8t + 4). The first that fits places it; none: dropped (counted).
4. **Specials** (9.1 to 9.3): the same attempts with σ = pick(draw(…, 8t + 2), 4) and the gallery by the parent rule (**deep**: the placed gallery of largest tree depth, ties to the larger f1, then the smaller index; **any**: the draw of step 3). None fits: the frontier placement (7.4).

So every chamber, cell and niche opens off a gallery by a door. Loops: 7.9.

### 7.8 Rough rooms and winding passages (stream K_O)

On a rough level (4.3):

- **Outline** of a room with `part` 0, in local metres, from its rectangle [F0, F1] × [R0, R1] (F0 = 2 f0 and so on; Lf = F1 − F0, Lr = R1 − R0). Corners c = 0 … 3 at (F0, R0), (F1, R0), (F1, R1), (F0, R1). Both cuts of a corner are bounded by the room's shorter side (R2-3): with S = max(1, min(Lf, Lr) div 3), cf_c = 1 + pick(draw(K_O, w, κ, b_i, 2c), S) and cr_c = 1 + pick(draw(K_O, w, κ, b_i, 2c + 1), S). So a gallery 2 m wide and 40 m long loses at most 1 m at each corner and does not taper to a point; a square room has the cuts of its own third. The outline is the eight points, in this order: (F0 + cf_0, R0), (F1 − cf_1, R0), (F1, R0 + cr_1), (F1, R1 − cr_2), (F1 − cf_2, R1), (F0 + cf_3, R1), (F0, R1 − cr_3), (F0, R0 + cr_0); a point equal to the one before it (or the last to the first) is stored once. Two cuts on one side sum to at most the side (2 × S ≤ 2 × (L div 3) ≤ L; 1 + 1 = 2 on a 2 m side), so the outline is a convex polygon inside the rectangle with at least four points. It is stored mapped to plan units in the same order.
- The rectangle stays the room's extent for every overlap test, fit test and check. Link points stay on the rectangle's wall; the runtime carries a way from there to the outline (at most one cut away).
- **Winding** of a passage of gap γ that placed room i: spacing q = max(1, (γ + 15) div 16) steps; inner points j = 1 … (γ − 1) div q at 2qj metres along the corridor from p's wall, each at the lateral metre (2m + 1) + pick(draw(K_O, w, κ, b_i, 8 + j), 3) − 1. The stored points are the wall point on p, the inner points, the wall point on c (at most 18). The centre line stays within the corridor's 2 m band; the drawn way may stray up to 1 m beyond it.

On other levels the outline is empty and a passage has its two wall points.

### 7.9 Loops

After a level's rooms: for each pair a < b (level indices) of placed non-special rooms with no link between them whose rectangles share a wall run of at least one step, in (a, b) order, while fewer than `loops_max` loops are laid on the level: when chance(draw(K_W, w, κ, 4096 λ + a, b), `loop_permille`), a door at the middle step of the shared run (the lower middle). Specials never take a loop, so a vault is reached only through its guard room. A room is **special** when it is an inhabitant room, a vault, a gate chamber, a horror's chamber or a burial chamber.

## 8. Between levels

Main levels are joined in ordinal order. The **descent room** and **point** of main level o < T:

| Family | Descent room | Point (local metres) |
| --- | --- | --- |
| built | the inhabitant room when it lies on o (9.1); else the far leaf D | the room's middle (f0 + f1, r0 + r1) |
| mine | the shaft station (7.6) | its middle |
| cavern | the inhabitant room when it lies on o; else the placed room of largest f1 that is not a vault (ties: the smaller index) | its middle |
| crypt | the inhabitant room when it lies on o; else the spine | the room's middle; for the spine the middle of its last step, (2 f1 − 1, r0 + r1) |

The link (kind by the resolved `descent`: 1 stair gives 4, 2 shaft gives 5, 3 ramp gives 6) has one point, the descent point; `level` = the upper level, `to_level` the lower; `a` the descent room, `b` the lower level's entry room, which 7.2 lays under the point (built: the leaf that holds it, since the footprints lie one under another). It is the entry room's tree link. A link between levels that are not adjacent is always kind 5 shaft. Storeys and the cellar of a built structure are joined at the stair cell (7.5).

## 9. What each level holds

### 9.1 The inhabitant, the vault, the gate

For a site-owned structure with a dungeon row (owner x, occupant q):

- **I**, the inhabitant's ordinal: T when the kit's `inhabitant_last` is 1, or T ≤ 2, or q is a sealed horror; else T − 1.
- **Vault needed**: x has a `dungeon_prize` row, or its `goal_type` is 3 (book).
- q ≠ none and not a sealed horror: an **inhabitant room** (role 7, main size) on ordinal I, parent rule deep (mine: end). When I = T and a vault is needed, the room and its vault are one **unit**: the vault (role 8) lies against the inhabitant room on the side away from its parent (the σ of its placement), γ = 0, slide (lateral size − v) div 2 with v cut to the lateral size, and the fit test covers both rectangles; the door between them is **locked** (state 1) and its key lies in the inhabitant room. When I < T the inhabitant room is ordinal I's descent room (the way down passes it), and the vault is a special of ordinal T (rule deep; mine: end).
- q a sealed horror: on ordinal T, one unit of a **gate chamber** (role 10) and behind it the horror's chamber (role 7, main size, placed as the vault above with its own size); the door between them is **sealed** (state 2). A needed vault's prizes lie in the horror's chamber; no vault room is made.
- q = none and a vault is needed: the vault is a special of ordinal T, rule deep (mine: end), its door plain.

**On a built floor** nothing is added; the roles go to leaves: a lone special (an inhabitant room, a plain vault) is the far leaf D; a unit is D (the vault or the horror's chamber) and D's tree parent (the inhabitant room or the gate chamber), and the door between them is locked or sealed as above (7.5 step 3 makes sure the floor has two leaves). When I < T the inhabitant room is D of ordinal I, which is also its descent room.

Because a unit's far room has no link but the one to its guard, loops avoid specials and burrows avoid vaults and sealed chambers (9.6), **every way from the entrance to a vault or a sealed chamber passes its guard room or its gate** (invariant 5).

### 9.2 Per type

| Type | Specials besides 9.1 |
| --- | --- |
| 1 tower | the far leaf of the top stored storey (counted from its stair room) is the **book room** (role 12) when an item of kind 4 or 5 lies there (11) |
| 2 shrine | the **altar** (role 11): the far leaf D of level 0 |
| 3 temple | the **sanctuary** (role 11) on ordinal 1; a needed vault lies in the crypt floor (ordinal T) |
| 5 seat | the **keep** (role 14) on level 0 |
| 8 mine | 7.6 |
| 10 tomb | the **burial chamber** (role 9, main size) on ordinal T stands for the inhabitant room of 9.1, whether or not it has an occupant |
| 12 barrow | as 10: one burial chamber for all who rest there |
| 11 necropolis | 9.3 |
| 13 hold | 10 |

Sanctuary and keep: among the leaves of that floor that have no role from 9.1 and whose middle (f0 + f1, r0 + r1) lies in the doubled core rectangle, the one of largest area (ties: the larger f1, then the smaller index); none: no such room.

### 9.3 The necropolis and the major catacomb

Tombs in ascending id; N their number; s the first tomb's `settlement` (P and A are 0 when s is 0).

**Major catacomb** (Q-P6-09-5): `catacomb` = 1 when N ≥ `catacomb_tombs`, or N ≥ 2 and (P ≥ `catacomb_pop` or A ≥ `catacomb_years`): a long line of rulers, or the burial ground of a city-sized or long-lived place. Then **T_c** = min(4, max(T, `catacomb_levels` + [N ≥ 2 × `catacomb_tombs`])) main levels, and `structures.catacombs` += 1. Other structures have `catacomb` 0.

The ordinal o_x of tomb x:

| | a tomb with a row (`levels` ℓ) | a tomb with no row, the k-th such (k = 0, 1, …) |
| --- | --- | --- |
| necropolis | ℓ | 1 |
| major catacomb | T_c − (T − ℓ), T as before the catacomb rule | 1 + (k mod T_c) |

So in a catacomb the notable dead (those who walk, or lie with a relic) lie deepest, and the plain line of rulers fills every level, the deepest included (R2-2: every level of a major catacomb holds burials). A tomb with a row does not use up a k.

Each main level has, beyond its count, `(tombs on it) div necropolis_spine` galleries, and in a catacomb `catacomb_galleries` more (7.7 step 2). Then, per level, tombs in id order: a burial chamber (role 9, main size, `site` = x), parent rule any; when x needs a vault (9.1), chamber and vault are one unit, locked when x has an occupant. A catacomb level with no tomb still has its galleries, cells and niches.

### 9.4 The heart

The **heart room** of a structure, where anything with no room of its own sits: its inhabitant room or (first) burial chamber when it has one; else the book-room leaf of its top stored storey (9.2), when it has a storey; else its keep, sanctuary or altar; else the placed room of largest f1 on its last main level (ties: smaller index).

### 9.5 The great dungeons (floor F1, "no boring worlds")

Every world with a candidate has one **great dungeon**, a large place worth delving, and up to `great_count` − 1 further ones (Paul, 2026-12-23: prizes matter more than size, and several great dungeons are welcome; the great matter of P6-09b and smaller quest lines use them). When `floor_great` is 0 there is none: no candidate is listed, `structures.great` is 0, and `great_min`, `great_rank` and `great_count` are not read.

1. **Candidates.** The site-owned structures of type 7, 8, 9, 3, 4 or 11 whose owner site has a dungeon row. For each: T, its number of main levels (5), and **prizes**, the number of `dungeon_prize` rows of its covered sites.
2. **Order.** By `great_rank`: 1 (shipped): largest (prizes, T, −owner id) first; 0: largest (T, prizes, −owner id) first. The field swaps the first two keys only; the smaller owner id always breaks the tie.
3. **Worthy.** A candidate is worthy when its owner site's `dungeon` row has an inhabitant (`inhabitant_type` not 0) or a goal (`goal_type` not 0), or when the structure is not in use (its `state` of 12.1, as the pre-pass sets it, is not 1). Only the owner site's row counts: a necropolis is not worthy by a goal of another of its tombs. A working mine of a living hold with nobody and nothing in it is not worthy; a lair with a living inhabitant is worthy through it, an empty lair through its state 2.
4. **Fit.** A candidate is fit when, built with `great` = 1 (a **trial**), it stores at least `great_min` rooms that are not collapsed: all its `structure_room` rows with `state` other than 2, whatever their role (junctions and galleries count). With `great_min` 0 every candidate is fit and no trial is made.
5. **The first great dungeon**, in two passes over the candidates in their order:
   - Over the worthy candidates only: the first fit one. When none is fit (the **fallback**): the worthy candidate with the most rooms that are not collapsed, ties to the earlier in the order.
   - Only when no candidate is worthy: the same rule over all candidates.

   So a worthy candidate always beats an unworthy one, also a small worthy one against a large empty mine, and when some candidate is worthy no unworthy one is ever tried. With `great_min` 0 it is the first worthy candidate, else the first candidate.
6. **Further great dungeons**, until `great_count` are chosen in all (the count includes the first; shipped 3: one and up to two further). Only when the first is a fit worthy candidate: the walk over the worthy candidates continues after it in their order, and each that is fit is chosen; the trials stop at the fit candidate that fills the count. An unworthy or unfit candidate is never a further great dungeon and there is no fallback, so a world may have fewer than `great_count`. A first great dungeon that came from the fallback or from the second pass has no further ones (no other candidate can be worthy and fit). With `great_min` 0: the first `great_count` worthy candidates, untried; with no worthy candidate, the first candidate alone. `great_count` 1 gives exactly one.
7. **What it changes.** Every chosen structure has `great` = 1 and is built as a great dungeon: every main level takes the count `count_max` + `great_add` (chambers, drifts or galleries; 7.1) and a built floor the footprint of 7.5, which the ground may still cut. `structures.great` is the id of the first one; 0 when there is no candidate. The further ones are known by their `great` flag.
8. **Trials leave no trace.** A trial is the whole build of that one structure on a copy of its pre-pass record with `great` set: levels, rooms, links, items and wear (wear needs the items). Dug ways (9.6) add no room and change no room's state, so they do not bear on the count. The trial of a child mine builds its parent hold first, into scratch storage (a hold is never a candidate). A trial writes no row; the counters it touches (`rooms_dropped`, `frontier`, `ground_relaxed`, `entry_unplaced`, `threshold_wet`, `burrow_unplaced`) are restored after the choice, so the stored counters are those of the final builds only. A candidate that is not chosen is built as an ordinary structure, exactly as if it had never been tried. A trial's result depends on that candidate alone, so the chosen set is a function of the candidate list; then every structure is built once, in ascending id, with its final `great` value. A fatal condition met in a trial is fatal.

No draw is used to choose, no key depends on a trial or on the number of great dungeons, and the draws of a great dungeon's rooms keep their keys. The reader's ST14 recomputes the whole set the same way (19).

### 9.6 Dug ways

A structure whose kit has `burrows` 1 (shipped: mine, undercroft, tomb, necropolis, barrow) and one of whose covered sites has a digger for occupant has been dug through. Its **digger** is that of the smallest such site id; **R0** is the room of the digger's item (kind 1 or 2, 11); L0 is R0's level. A **burrow** is a link of kind 8: rough, narrow (width 1 m), open (state 0). Burrows are laid after wear (12.3), numbered n = 1, 2, … in the order laid, and come last among the structure's links.

A room is **closed to burrows** when it is collapsed, has `part` > 0, is a vault, or is the far room of a sealed link.

1. **The way in.** When the structure's built entrance is sealed (12.1: a `sealed_door` kit that a digger holds): one burrow from outside, `a` 0, `b` R0, `level` the entrance link's `level` (b of 6.3, not b + t; L-8), `to_level` L0, two points: the mouth and R0's middle. The mouth: the candidates P = O + En + (2i, 2j) ordered by (max(|i|, |j|), j, i) for `burrow_mouth_min` ≤ max(|i|, |j|) ≤ `burrow_mouth_max`; the first that is inside the map, not wet and inside no settlement footprint other than that of the owner's own settlement. None: the outside point of the threshold (6.2 step 3) and `structures.burrow_unplaced` += 1. Its course under ground is the runtime's. The built door stays sealed; the place is entered by the burrow.
2. **The vault.** When R0 is the guard of a locked unit (9.1) and chance(draw(K_O, w + 2, κ, 0, 1), `burrow_vault_permille`): a burrow from R0 into its vault, one point, the door's. The lock is passed, the guard is not.
3. **Joins.** Candidates: the unordered pairs (p, c), p before c in placement order, of rooms of level L0 that are not closed to burrows and have no link between them, for which some side σ gives a shared lateral interval of at least one step and a gap 0 ≤ γ ≤ `burrow_reach` steps between them, and whose corridor (7.3, with the m of the shared interval) overlaps no room and no corridor or burrow band of the level. In the order (γ, p's seq, c's seq), re-testing each against the bands already laid, the first `burrow_joins` are laid: `a` = p, `b` = c; for γ = 0 one point on the shared wall; else the wall point on p, inner points as 7.8 with the draws draw(K_O, w + 2, κ, 64 n + j, 0), and the wall point on c. So neighbouring burial chambers, workings or cellar rooms that were built separate are joined.
4. **Into a neighbour** (after every structure is built; `burrow_cross` 1). For a dug structure A whose entrance is at a plot (`plan` > 0), in id order: the site-owned structures B ≠ A with the same `plan` and a kit with `burrows` 1, in id order; the first B that has a candidate gets one burrow, and A lays at most one. Candidates: a room ra of A on L0 and a room rb of B on a level with the same `floor_dm`, neither closed to burrows, whose stored rectangles (plan units, one frame since they share the plan) have a shared interval of at least 2 m on one axis and a gap of 2 to 2 × `burrow_reach` metres on the other, and for which the 2 m band between them at the lower middle of the shared interval overlaps no room with `part` 0 of either level. Order (gap, ra's seq, rb's seq). The link is stored in A: `a` = ra, `b` 0, `to_structure` = B, `to_room` = rb's seq, `level` L0, `to_level` rb's level, two points (the ends of the band's centre line on the two walls). Structures on different plans, or in the wild, are never joined (31).

`structures.burrows` counts all burrow links. Every room keeps its built way (its tree path), so every item stays reachable as before; where that way starts at a sealed door, the burrow of step 1 is the open way in, and a prize behind a dug way is reached by it. Burrows never end in a vault other than the digger's own or beyond a sealed gate, so the guards hold.

## 10. Holds: three dimensions

A hold structure records the third dimension of what P6-08c laid flat. It moves no plan part: it gives each below part a level and a room, adds the hall under the gate, and adds what lies deeper. Anchor, `plan`: the plan's. En = C; φ = (d + 2) mod 4 with d the downhill cardinal of 6.2 step 2 at O + C; `road` 0; `entry` 7.

### 10.1 The gate hall and the great hall

Room 1, on level −1: the square [cx − a, cx + a) × [cy − a, cy + a) with a = max(2, (min(`hall_m`, isqrt(m2) × 707 div 1000) div 2) × 2), m2 the smallest |W − C|² over the points W of the plan's surface part (kind 2; the footprint when there is none). It lies under the gate court. Its role is **3 great hall** when the plan has no below square (plot of use 10 that is below), else **1 entry** (the gate hall; the below square is then the great hall). Link 1: the entrance (kind 1, `to_level` −1), one point C, from the court down to room 1.

### 10.2 Halls of the plan

For each below plot of the plan that some hall tunnel (kind 11, use 1) serves, in seq order: a room on level −1 with `part` = the plot's seq, its rectangle the bounding box of the plot's points (a box with no width on an axis is widened by 1 m on the high side, L-6), role: use 10 gives 3 great hall; uses 11, 27, 30, 31 give 4 seat hall; others 5 civic hall. For each hall tunnel and loop of the plan (kind 11, uses 1 and 2), in seq order: a link of kind 7 (plan tunnel), `part` = its seq, `a` = room 1, `b` = the room of the plot it serves (`a` = `b` for a loop), width the part's, no points (the geometry is the part's). A below plot that no hall tunnel serves gets no room, and a loop tunnel does not make a plot served (L-4); a tunnel whose plot has no room gives no link (L-3). So the governing and civic halls open off the hall under the gate; in a mountain hold the great hall is one of them.

### 10.3 Quarters on levels

Galleries (kind 11, use 3) in seq order, g = 0, 1, …, G − 1. q = min(`quarter_levels_max`, 1 + [P ≥ `quarter_pop_2`] + [P ≥ `quarter_pop_3`], G) (0 when G = 0). Gallery g is a room of role **6 quarter** on level −1 − (g mod q), `part` = its seq, rectangle the bounding box of its two points (widened by 1 m on the high side on an axis where it has no width, L-6), `lots` = the sum of the uses of the lot rows whose `ref` is the gallery (its dwellings). Its link from room 1: on level −1 a plan tunnel (kind 7, `part` the gallery's seq); on a lower level a link of the structure's descent kind (shaft when not adjacent), one point, the gallery's first point, `to_level` its level. So a large hold's quarters lie on up to three levels one below another (Q-P6-09-3). With the shipped thresholds a hold or warren of 1,000 people has two quarter levels and one of 3,000 three (R4-3; Paul, 2026-12-23: bigger underground areas, for dwarven holds and goblin warrens alike).

### 10.4 Level rows

−1: kind 7 hall. −2 … −q: kind 8 quarter. Delving levels: kind 9.

### 10.5 The deep warren

D = the settlement's warren depth (2). For k = 1 … D: a delving level at index −max(q, 1) − k, laid as a mine level (7.6) with the hold kit; the first is reached from room 1 by a link at C (7.2, 8), each next from the shaft station of the one above. It is rough when the hold's resolved shape is 2 or 4 (a goblin warren: 4). Of a hold only the delving levels can be rough: hall and quarter levels hold plan boxes with empty outlines (L-12). When the settlement is warren-sealed, the deepest delving level holds a gate unit (9.1) whether or not the horror has a dungeon row.

### 10.6 Mines

A mine whose settlement is a below settlement is a **child** of that hold: `parent` = the hold's id; `parent_room` = the room of the mine's plot (use 28) when that plot is below, else room 1; its entrance (6.1 with the hold's anchor: En = the plot's centroid, or C) is a link of kind 1 from the parent room, `entry` 6; its ordinal o lies at index (the parent room's level) − o. So a mine at depth 3 under a hold is four levels of haulage ways and workings below the hall its head opens on, and a seal is a sealed gate at the end of its deepest haulage way. A mine of a town above ground is entered from its mine-head plot; a mine with no town from its own cell.

### 10.7 Member dungeons

For each member site x (4.2: a lair or a ruin with a row), ascending id: its occupant sits in the horror's chamber of 10.5's gate unit when there is one and the occupant is of type 2 or 3; else in the great hall. Its prizes sit in that chamber when used; else in the first seat hall (smallest seq); else in the great hall. A hold's levels follow its own rules; a member's `dungeon.levels` is not mapped (reading R-3). The hold kit has `burrows` 0: no way is dug in a hold.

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

### 12.1 The structure

**`state`**, the first that holds (o = some covered site has an occupant that is not a sealed horror; "ended": the owner site's `ended_year` is not NULL, or the hold's or undercroft's settlement is a ruin; "violent": that settlement's `ending` is 1 or 2, or bit `site.ending` of `fallen_site_endings` is set):

| Types | Rule |
| --- | --- |
| 10, 11, 12 | o: 5 taken; no covered site has a dungeon row: 4 sealed; else 2 abandoned |
| 7 | o: 1 in use; else 2 abandoned |
| 4 | the occupant is of type 4 (its cult): 1; o: 5; ended: 3 or 2; else 1 |
| others | o: 5 taken; not ended: 1 in use; violent: 3 fallen; else 2 abandoned |

The entrance link has state 2 (sealed) when the structure's state is 4, or its kit has `sealed_door` 1, its state is 5 and it has a digger (9.6: the digger came in by its own way). A hidden kit's entrance has state 4 while the structure is in use.

**`decay`** 0 to 4: 0 when `state` is 1 or the type is 7; else the band of P6-08 13 (`plans.decay_years_*` from meta) of age = E − (the owner's `ended_year`, else its settlement's `ruined_year`, else the owner's `origin_year`).

### 12.2 Lost storeys

With decay d ≥ 2 and n_up > 0: **n_lost** = min(n_up, `storeys_lost_<d>`); else 0. The lost storeys are the top ones; they have no level, room or link, and `storeys_lost` records their number. So the book room and the heart (9.2, 9.4) are found among the storeys that still stand.

### 12.3 Rooms and links (decay d ≥ 2; hold rooms with `part` > 0 and room 1 are never touched)

The **tree link** of a room is the link of smallest seq whose `b` is the room; its **tree path** runs by tree links back to the entrance. The **kept rooms** are the rooms that hold an item and every room on their tree paths, and the structure's first room. Then, in this order:

1. **Collapse.** Rooms in descending seq: a room that is not kept and whose tree children are all collapsed (or that has none) is **collapsed** when chance(draw(K_W, w + 1, κ, room seq, 1), `collapse_<d>`). Tree children always have larger seqs, so one pass decides.
2. **Cave-ins** (families 2 and 5): each passage (kind 3) that is a tree link, in seq order, whose far room is not collapsed and has no kept room in its subtree, is collapsed (state 3) when chance(draw(K_W, w + 1, κ, link seq, 3), `cavein_<d>`). The workings beyond stay stored, cut off.
3. **Loops**: each loop link (7.9) is collapsed when chance(draw(K_W, w + 1, κ, link seq, 0), `collapse_<d>`).
4. Every link with a collapsed room at either end has state 3.
5. **Open to the sky.** When n_lost > 0: the rooms of the top stored storey; when no storey is left, the rooms of level 0 whose middle lies in the doubled core rectangle.
6. **Damage**: every other room is damaged when chance(draw(K_W, w + 1, κ, room seq, 2), `damage_<d>`).

`structure_room.state`: 2 collapsed; else 3 open to the sky; else 1 damaged; else 0 intact. A collapsed room is rubble; a damaged one is passable with part of its roof or walls down; in an open one the floors above are gone. **No kept room collapses and no tree link of a kept room collapses, so the way to every item stays passable** (invariant 5, check ST11). With decay below 2 every room is intact.

### 12.4 Other row values

`family`, `shape`, `descent`, `storey_dm`, `scale`: resolved (4.3, 4.4). `stone` = `RockIndex::at_cell` of En's cell, its `rock_type`. `veil`, `veil_welcome`: the builder race's `plan_kit.veil_m` and `veil_welcome_m` when `veil` (tuning) is 1, `state` is 1 and the type is 1, 2, 3 or 5; else 0 (a faerie tower in the wild is hidden as a faerie town is). `layout_seed`: the owner site's, computed as P6-04's `layout_seed(seed, owner site)`, which is the value `site_layout` stores (L-5; a hand-made `StructureInputs` may give each site its own seed in `layout_seeds`); a hold: as_i64(draw(K_S, w, κ, 0, 1)).

### 12.5 Order of rows

Rooms: levels in the order main (ordinal 1 …), storeys (ascending), cellar; a hold: room 1, plot rooms, quarters, delving levels downward; within a level in placement order (a built floor: the order reached, 7.5); seq 1, 2, … over the rooms placed. Links: the entrance; then per level in the same order its tree links in room order, its loops in (a, b) order, its link to the next level; then the stairs of the stair cell from the lowest floor upward; a hold: the entrance, the plan tunnels, the gallery links, the delving levels; last the burrows in the order laid (9.6).

# Part 2. Data

## 13. Data kind `structure_kit` (`game/data/structure_kits/<word>.toml`)

Required kind, one file per type, file id the word of 4.3; all thirteen must be present (data check `structure_kits_types`: `structure_kit: no kit for type '<word>'`). Flat integer fields, all required, sizes in steps:

| Field | Range | tower | shrine | temple | sanctum | seat | outpost | lair | mine | undercroft | tomb | necropolis | barrow | hold |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `family` | 1–5 | 1 | 1 | 1 | 4 | 1 | 1 | 3 | 2 | 1 | 4 | 4 | 4 | 5 |
| `top` | −1, 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | −1 | −1 | −1 | 0 | −1 |
| `up_min` | 0–6 | 2 | 0 | 0 | 0 | 1 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `up_max` | 0–6 | 4 | 0 | 1 | 0 | 2 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `core` | 0–2 | 1 | 0 | 2 | 0 | 2 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `cellar` | 0–1 | 1 | 0 | 1 | 0 | 1 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `yard` (0: not built at ground) | 0, 4–32 | 8 | 6 | 16 | 0 | 20 | 12 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `count_min` (chambers, drifts, galleries a level) | 0–12 | 0 | 0 | 0 | 1 | 0 | 0 | 2 | 2 | 0 | 1 | 1 | 1 | 2 |
| `count_max` | 0–12 | 0 | 0 | 0 | 2 | 0 | 0 | 5 | 5 | 0 | 1 | 3 | 1 | 4 |
| `span_min` (footprint side, drift segment, gallery length) | 0–60 | 4 | 4 | 8 | 5 | 10 | 5 | 0 | 10 | 8 | 3 | 16 | 2 | 8 |
| `span_max` | 0–60 | 6 | 5 | 12 | 10 | 14 | 8 | 0 | 40 | 14 | 6 | 28 | 4 | 24 |
| `sub_min` (workings a drift, cells a level) | 0–8 | 0 | 0 | 0 | 2 | 0 | 0 | 0 | 1 | 0 | 0 | 2 | 0 | 1 |
| `sub_max` | 0–8 | 0 | 0 | 0 | 5 | 0 | 0 | 0 | 2 | 0 | 2 | 6 | 1 | 2 |
| `gap_min` (passage, haulage segment) | 0–30 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 6 | 0 | 0 | 0 | 0 | 5 |
| `gap_max` | 0–30 | 0 | 0 | 0 | 0 | 0 | 0 | 4 | 16 | 0 | 0 | 0 | 0 | 12 |
| `room_min` | 1–8 | 2 | 2 | 2 | 2 | 2 | 2 | 2 | 2 | 2 | 2 | 2 | 2 | 2 |
| `room_max` | 1–12 | 3 | 3 | 4 | 4 | 5 | 3 | 5 | 6 | 5 | 3 | 4 | 3 | 5 |
| `main_min` | 1–12 | 3 | 2 | 5 | 4 | 5 | 4 | 4 | 3 | 4 | 3 | 3 | 3 | 5 |
| `main_max` | 1–16 | 5 | 3 | 8 | 6 | 8 | 6 | 8 | 5 | 7 | 4 | 4 | 5 | 9 |
| `vault` | 1–4 | 2 | 1 | 2 | 2 | 2 | 1 | 2 | 2 | 2 | 2 | 2 | 2 | 2 |
| `branch` (per mille) | 0–1000 | 0 | 0 | 0 | 0 | 0 | 0 | 500 | 0 | 0 | 0 | 0 | 0 | 0 |
| `extent` (0: no limit) | 0, 4–64 | 0 | 0 | 0 | 20 | 0 | 0 | 28 | 0 | 0 | 10 | 40 | 10 | 0 |
| `loops_max` | 0–4 | 0 | 0 | 1 | 1 | 2 | 0 | 1 | 2 | 2 | 0 | 1 | 0 | 1 |
| `loop_permille` | 0–1000 | 0 | 0 | 500 | 300 | 600 | 0 | 300 | 400 | 500 | 0 | 300 | 0 | 300 |
| `shape` | 1, 2, 5 | 1 | 1 | 1 | 2 | 1 | 1 | 2 | 1 | 1 | 1 | 1 | 5 | 1 |
| `descent` (0: the people's) | 0–3 | 0 | 0 | 0 | 1 | 0 | 0 | 3 | 2 | 1 | 1 | 1 | 3 | 0 |
| `inhabitant_last` | 0–1 | 1 | 1 | 1 | 1 | 1 | 1 | 0 | 1 | 0 | 1 | 1 | 1 | 1 |
| `hidden` | 0–1 | 0 | 0 | 0 | 1 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| `sealed_door` | 0–1 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 1 | 1 | 1 | 0 |
| `burrows` | 0–1 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 1 | 1 | 1 | 1 | 1 | 0 |

**30 fields.** Data check `structure_kit_values` (messages joined by `; ` after `structure_kit <word>: `, in this order): `<a> above <b>` for the pairs `up_min`/`up_max`, `count_min`/`count_max`, `span_min`/`span_max`, `sub_min`/`sub_max`, `gap_min`/`gap_max`, `room_min`/`room_max`, `main_min`/`main_max`; `family 5 is the hold's` (family 5 exactly on the hold kit); `core without storeys` (`core` > 0 needs `up_max` > 0 or `cellar` 1); `storeys without core`; `storeys outside a building` (`up_max` > 0, `cellar` 1 or `yard` > 0 needs family 1); `yard below the top` (`yard` > 0 needs `top` 0); `footprint too small` (family 1 needs `span_min` ≥ 4); `footprint above the yard` (`yard` > 0 needs `span_max` ≤ `yard`); `built with counts` (family 1 needs `count_*`, `sub_*`, `gap_*`, `branch`, `extent` 0); `mine without drifts` (families 2 and 5 need `count_min`, `span_min`, `sub_min`, `gap_min` ≥ 1); `cavern without extent` (family 3 needs `count_min` ≥ 1 and `extent` ≥ 4, and `span_*`, `sub_*` 0); `crypt without galleries` (family 4 needs `count_min` ≥ 1, `span_min` ≥ 2 and `extent` ≥ 4); `sealed door outside a crypt` (`sealed_door` 1 needs family 4); `shape` outside {1, 2, 5}; `yard` outside {0, 4..32}; `extent` outside {0, 4..64}. With `scale` ≥ 400 (14), sc(4) ≥ 2, so a footprint is at least 2 × 2 steps.

As built: the necropolis values `span_min` 16, `span_max` 28, `extent` 40 and `main_max` 4 are the calibrated ones (start values 6, 14, 24 and 5: with the shorter galleries a fifth of the specials, nearly all burial chambers, found no wall). A pair message reads `<p>_min above <p>_max`; the set messages read `shape outside {1, 2, 5}`, `yard outside {0, 4..32}`, `extent outside {0, 4..64}`. The library function `structure_kit_values_problem` and the reader give the messages with the prefix `structure_kit <word>: `; in the data loader the record check has no id, so the loader names the definition and the message follows bare: `check 'structure_kit_values' failed for 'structure_kit.mine': mine without drifts` (L-18). For the same reason the message `family 5 is the hold's` is raised in the loader by the cross check `structure_kits_types` (same text, path `structure_kits`).

### 13.1 The optional field `digs`

The data kinds `creature`, `beast` and `monster` gain the optional integer field `digs` (0 or 1; absent = 0, the earlier rule: nothing digs). It is not stored in their tables, which do not change; this stage echoes it in `structure_digger` (17). Shipped 1: creatures `deep_crawler` and `ghoul`; beast `giant_spider`; monsters `troll`, `ymrach`, `ysgarth` and `zhakul` (Q-P6-09-9). The data root's content hash moves with the new fields and files.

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

Shape codes: 1 masonry, 2 cave, 3 hewn rock, 4 burrow, 5 mound, 6 living wood. So a faerie tower is a small living tree of rooms 60% the size, a dwarven tower squat and hewn, an elven one tall; a goblin tomb is a rough burrow with shafts. The six peoples share the family rules and differ by scale, shape, way down and height (Q-P6-09-8). Faerie places keep their small scale.

## 15. Tuning `derive.structures` (`game/data/derive/structures.toml`)

Flat integer fields in this order, all required; `StructuresTuning{}` equals the shipped file. Every full data root with the kind `derive` gains the file, the thirteen kits and the styles; overlay roots are left alone.

| Field | Range | Shipped | Use |
|---|---|---|---|
| `entry_search` (steps) | 0–64 | 64 | 6.2 |
| `road_reach_cells` | 0–8 | 3 | 6.2 |
| `threshold_m` | 2–16 | 4 | 6.2, 7.2 |
| `attempts` | 1–8 | 8 | 7.4, 7.6, 7.7 |
| `split_permille` | 0–1000 | 350 | 7.5 |
| `split_depth` | 1–5 | 4 | 7.5 |
| `niche_permille` | 0–1000 | 400 | 7.7 |
| `ore_sample_m` | 16–256 | 64 | 7.6 |
| `quarter_pop_2`, `quarter_pop_3` | 0–1000000 | 1000, 3000 | 10.3 |
| `quarter_levels_max` | 1–3 | 3 | 10.3 |
| `necropolis_spine` | 1–16 | 4 | 9.3 |
| `catacomb_tombs` | 2–64 | 12 | 9.3 |
| `catacomb_pop` | 0–1000000 | 15000 | 9.3 |
| `catacomb_years` | 0–12000 | 12000 | 9.3 |
| `catacomb_levels` | 2–4 | 2 | 9.3 |
| `catacomb_galleries` | 0–4 | 2 | 9.3 |
| `collapse_2`, `collapse_3`, `collapse_4` (per mille) | 0–1000 | 150, 350, 600 | 12.3 |
| `damage_2`, `damage_3`, `damage_4` (per mille) | 0–1000 | 200, 400, 600 | 12.3 |
| `cavein_2`, `cavein_3`, `cavein_4` (per mille) | 0–1000 | 100, 250, 450 | 12.3 |
| `storeys_lost_2`, `storeys_lost_3`, `storeys_lost_4` | 0–6 | 1, 2, 6 | 12.2 |
| `burrow_reach` (steps) | 0–16 | 8 | 9.6 |
| `burrow_joins` | 0–4 | 2 | 9.6 |
| `burrow_vault_permille` | 0–1000 | 500 | 9.6 |
| `burrow_cross` | 0–1 | 1 | 9.6 |
| `burrow_mouth_min`, `burrow_mouth_max` (steps) | 1–32 | 4, 16 | 9.6 |
| `fallen_site_endings` (bit per `site.ending` code) | 0–65535 | 816 (codes 4, 5, 8, 9) | 12.1 |
| `veil` | 0–1 | 1 | 12.4 |
| `floor_great` | 0–1 | 1 | 9.5 |
| `great_add` | 0–8 | 4 | 9.5, 7.1, 7.5 |
| `great_min` (rooms not collapsed; 0: no trial) | 0–64 | 12 | 9.5 |
| `great_rank` (0: levels first; 1: prizes first) | 0–1 | 1 | 9.5 |
| `great_count` (great dungeons at most, the first included) | 1–8 | 3 | 9.5 |

**42 fields**; the order ends `great_add`, `great_min`, `great_rank`, `great_count`. Calibrated against the start values of r2 (26): `entry_search` 64 (was 32), `catacomb_tombs` 12 (6), `catacomb_pop` 15000 (5000), `catacomb_years` 12000 (2500; at the default span of 6,000 years the age arm is in effect off). Ruled: `quarter_pop_2` 1000 and `quarter_pop_3` 3000 (R4-3; were 3000 and 8000), `great_min` 12 (R2-1), `great_rank` 1 (R3-2, R4-1), `great_count` 3 (R4-2). Data check `structures_order` (prefix `structures: `): `quarter_pop_2 is above quarter_pop_3`; `collapse chances descend`; `damage chances descend`; `cavein chances descend`; `lost storeys descend`; `burrow_mouth_min is above burrow_mouth_max`. The three last fields have no order message: a value out of range is the loader's range message and a file without the line its missing-field refusal. Loader messages as P6-05 8. Not tuning (constants in `structures.hpp`): the step of 2 m, the level caps of section 5, the offset 64 of λ, the 6-storey cap, the 9-gallery cap, the 16 inner points of a winding passage. `burrow_joins` 0, `burrow_cross` 0 and `burrow_vault_permille` 0 with no `digs` in the data give a world with no burrow.

# Part 3. Schema, readers and checks

## 16. Streams

| # | Name | Keys (w0, a, b, k); w = 1 site-owned, 101 hold; κ the structure's key | Section |
| --- | --- | --- | --- |
| 181 | `derive.structures.shape` (K_S) | (w, κ, 0, 0) storeys; (w, κ, 0, 1) a hold's layout seed; (w, κ, 0, 2..3) the stair cell; (w, κ, 1, 0..1) the footprint; (w, κ, 4096 λ + 4095, 0) the count; (…4094, 0) the rich side; (…4093, 0) cells; (w, κ, b_i, 0..1) sizes and lengths; (w, κ, b_i, 2) workings of a drift, niche; (w, κ, 4096 λ + node, 4..5) the split | 5, 7, 12.4 |
| 182 | `derive.structures.grow` (K_G) | (w, κ, b_i, 8t + 0..4) attempts t = 0..7; (w, κ, b_i, 64..65) frontier | 7.4, 7.6, 7.7 |
| 183 | `derive.structures.wear` (K_W) | (w, κ, 4096 λ + a, b) loops; (w + 1, κ, link seq, 0) a loop's collapse; (w + 1, κ, link seq, 3) cave-in; (w + 1, κ, room seq, 1) collapse; (w + 1, κ, room seq, 2) damage | 7.9, 12.3 |
| 184 | `derive.structures.rough` (K_O) | (w, κ, b_i, 0..7) outline cuts; (w, κ, b_i, 8 + j) winding; (w + 2, κ, 0, 1) the vault burrow; (w + 2, κ, 64 n + j, 0) a burrow's winding | 7.8, 9.6 |

Appended to the registry (184 streams). Keyed only; no earlier draw moves. A level index lies in −32 … 31. A level has fewer than 4093 room indices: the field ranges of 13 and 15 bound a level to about 200 indices, so the bound is unreachable and, as built, no fatal check tests it (audit A4; the keys 4093 to 4095 of a level are the cell count, the rich side and the count). A unit (9.1) takes two consecutive room indices. Split nodes are below 64 and room indices of a built floor are not used as keys, so keys never collide.

## 17. Schema 35

### 17.1 DDL (hard rule 7)

Every table of schema 34 unchanged. Nine tables, created last, in this order:

```sql
CREATE TABLE structure_kit (type INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, family INTEGER NOT NULL, top INTEGER NOT NULL, up_min INTEGER NOT NULL, up_max INTEGER NOT NULL, core INTEGER NOT NULL, cellar INTEGER NOT NULL, yard INTEGER NOT NULL, count_min INTEGER NOT NULL, count_max INTEGER NOT NULL, span_min INTEGER NOT NULL, span_max INTEGER NOT NULL, sub_min INTEGER NOT NULL, sub_max INTEGER NOT NULL, gap_min INTEGER NOT NULL, gap_max INTEGER NOT NULL, room_min INTEGER NOT NULL, room_max INTEGER NOT NULL, main_min INTEGER NOT NULL, main_max INTEGER NOT NULL, vault INTEGER NOT NULL, branch INTEGER NOT NULL, extent INTEGER NOT NULL, loops_max INTEGER NOT NULL, loop_permille INTEGER NOT NULL, shape INTEGER NOT NULL, descent INTEGER NOT NULL, inhabitant_last INTEGER NOT NULL, hidden INTEGER NOT NULL, sealed_door INTEGER NOT NULL, burrows INTEGER NOT NULL) STRICT
CREATE TABLE structure_style (race INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, scale INTEGER NOT NULL, built INTEGER NOT NULL, descent INTEGER NOT NULL, storeys_add INTEGER NOT NULL, storey_dm INTEGER NOT NULL, hall_m INTEGER NOT NULL) STRICT
CREATE TABLE structure_digger (class INTEGER NOT NULL, ref INTEGER NOT NULL, PRIMARY KEY (class, ref)) STRICT, WITHOUT ROWID
CREATE TABLE structure (id INTEGER PRIMARY KEY, type INTEGER NOT NULL, family INTEGER NOT NULL, owner_type INTEGER NOT NULL, owner_id INTEGER NOT NULL, parent INTEGER NOT NULL, parent_room INTEGER NOT NULL, plan INTEGER NOT NULL, part INTEGER NOT NULL, race INTEGER NOT NULL, anchor_x INTEGER NOT NULL, anchor_y INTEGER NOT NULL, unit INTEGER NOT NULL, eu INTEGER NOT NULL, ev INTEGER NOT NULL, facing INTEGER NOT NULL, entry INTEGER NOT NULL, hidden INTEGER NOT NULL, road INTEGER NOT NULL, state INTEGER NOT NULL, decay INTEGER NOT NULL, storeys_lost INTEGER NOT NULL, shape INTEGER NOT NULL, descent INTEGER NOT NULL, storey_dm INTEGER NOT NULL, scale INTEGER NOT NULL, stone INTEGER NOT NULL, veil INTEGER NOT NULL, veil_welcome INTEGER NOT NULL, great INTEGER NOT NULL, catacomb INTEGER NOT NULL, layout_seed INTEGER NOT NULL) STRICT
CREATE TABLE structure_site (site INTEGER PRIMARY KEY, structure INTEGER NOT NULL, role INTEGER NOT NULL, plan INTEGER NOT NULL, part INTEGER NOT NULL) STRICT
CREATE TABLE structure_level (structure INTEGER NOT NULL, level INTEGER NOT NULL, kind INTEGER NOT NULL, ordinal INTEGER NOT NULL, floor_dm INTEGER NOT NULL, event INTEGER NOT NULL, PRIMARY KEY (structure, level)) STRICT, WITHOUT ROWID
CREATE TABLE structure_room (structure INTEGER NOT NULL, seq INTEGER NOT NULL, level INTEGER NOT NULL, role INTEGER NOT NULL, state INTEGER NOT NULL, u0 INTEGER NOT NULL, v0 INTEGER NOT NULL, u1 INTEGER NOT NULL, v1 INTEGER NOT NULL, site INTEGER NOT NULL, part INTEGER NOT NULL, lots INTEGER NOT NULL, outline BLOB NOT NULL, PRIMARY KEY (structure, seq)) STRICT, WITHOUT ROWID
CREATE TABLE structure_link (structure INTEGER NOT NULL, seq INTEGER NOT NULL, kind INTEGER NOT NULL, state INTEGER NOT NULL, level INTEGER NOT NULL, to_level INTEGER NOT NULL, a INTEGER NOT NULL, b INTEGER NOT NULL, to_structure INTEGER NOT NULL, to_room INTEGER NOT NULL, width INTEGER NOT NULL, part INTEGER NOT NULL, points BLOB NOT NULL, PRIMARY KEY (structure, seq)) STRICT, WITHOUT ROWID
CREATE TABLE structure_item (structure INTEGER NOT NULL, seq INTEGER NOT NULL, room INTEGER NOT NULL, kind INTEGER NOT NULL, ref INTEGER NOT NULL, PRIMARY KEY (structure, seq)) STRICT, WITHOUT ROWID
```

Rows: `structure_kit` types 1 to 13; `structure_style` race 0 (key empty, the constants of 14), then one row per `race` row, ascending id; `structure_digger`: one row per row of `monster_kind` (class 1), `beast` (class 2) and `creature_kind` (class 3) whose definition has `digs` 1, ascending (class, ref); `structure` ascending id (4.4); `structure_site` ascending site; the four child tables ascending by their keys. `structure_level` is written in ascending `level`. `points` and `outline` in P6-08 4's codec (a varint count, the first point, then deltas, all zigzag; plan units): `points` empty for a plan tunnel; `outline` empty (zero bytes) for a rectangular room, else the polygon of 7.8. `structure_room.site`: the member tomb of a burial chamber, else 0. `structure_link.to_structure` and `to_room` are 0 except on a burrow into a neighbour (9.6 step 4). `structure_site.structure` 0 for roles 3 to 5; its `plan` and `part` name the plot for role 3 and for an owner whose entrance is at a plot, the plan alone for role 4. `unit` 1000. Empty in a world without the stage. The empty world is **98 pages** (`EMPTY_WORLD_PAGES`, measured at integration), 76 tables. `SCHEMA_VERSION`, `PRAGMA user_version`, `meta.schema_version` 35; readers refuse 34. `schema.md` gains the DDL, the codes and a changelog row; the lead files the proposals entry "Schema 35: site plans (P6-09)" (28.1).

### 17.2 Codes

- `structure.type` 1 to 13 (4.3); `family` 1 built, 2 mine, 3 cavern, 4 crypt, 5 hold; `owner_type` 4 settlement (a hold), 9 site; `facing` 0 to 3 (north, east, south, west); `entry` 1 door, 2 mouth, 3 stair down, 4 plot, 5 below plot, 6 from the parent structure, 7 hold gate; `state` 1 in use, 2 abandoned, 3 fallen, 4 sealed, 5 taken; `decay` 0 to 4; `storeys_lost` 0 to 6; `shape` 1 to 6 (14); `descent` 1 stair, 2 shaft, 3 ramp; `stone` the rock type 0 to 3; `catacomb` 0, 1.
- `structure_site.role` 1 owner, 2 member, 3 plot, 4 plan, 5 none.
- `structure_level.kind` 1 ground, 2 storey, 3 cellar, 4 cave, 5 adit, 6 working, 7 hall, 8 quarter, 9 delving, 10 mound, 11 crypt.
- `structure_room.role` 1 entry, 2 chamber, 3 great hall, 4 seat hall, 5 civic hall, 6 quarter, 7 inhabitant room, 8 vault, 9 burial chamber, 10 gate chamber, 11 altar or sanctuary, 12 book room, 13 working, 14 keep, 15 junction, 16 gallery, 17 niche. `state` 0 intact, 1 damaged, 2 collapsed, 3 open to the sky.
- `structure_link.kind` 1 entrance, 2 door, 3 passage, 4 stair, 5 shaft, 6 ramp, 7 plan tunnel, 8 burrow; `state` 0 open, 1 locked, 2 sealed, 3 collapsed, 4 hidden. `a` 0 is the outside (or the parent room, `entry` 6).
- `structure_item.kind` 1 to 8 (11). `structure_digger.class` 1 monster kind, 2 beast, 3 creature kind.

### 17.3 Meta keys

`structures.<field>` for the 42 fields of 15, and the 11 counters `structures.count`, `structures.unplanned`, `structures.entry_unplaced`, `structures.threshold_wet`, `structures.ground_relaxed`, `structures.rooms_dropped`, `structures.frontier`, `structures.great`, `structures.catacombs`, `structures.burrows`, `structures.burrow_unplaced`: **53 keys**, canonical decimal, in key order, in every world that ran `structures`. `structures.great` is the id of the first great dungeon (9.5), 0 when there is none. A missing or non-canonical key is the general reader error (code `meta_value_invalid`), as for every other stage; a key that is present and canonical but outside its range, or a tuning that fails `structures_order`, is ST0's `structure: meta differs` (L-19). The kits, styles and diggers are echoed as tables, so the reader recomputes without the data root.

### 17.4 `hash --detail` lines that move

Against 0.58.0 on the same seed: `file`, `schema`, `table meta` and the nine new `table` lines. No other line moves; both history reports differ only in `generator_version`.

## 18. Library and reader

`worldgen/derive/structures.hpp` (pure): the constants and codes of 17.2; `StructureKit`, `StructureStyle`, `StructuresTuning` (the field list `WORLDGEN_STRUCTURES_FIELDS`, `STRUCTURES_FIELD_COUNT` 42, indexed field getters and setters, `structures_tuning_from_meta` with `StructuresMeta::out_of_range`); `structure_card`, `structure_local_to_plan`, `structure_room_rect`; `structure_kit_values_problem`, `structures_order_problem` (the first message only); `structure_tables_problem`. The seams as built (L-7; the r2 names `structure_class_of`, `structure_entrance`, `structure_grow_level`, `structure_split_floor`, `structure_mine_level`, `structure_crypt_level`, `structure_winding`, `structure_wear`, `structure_burrows` and `derive_structure_on_grid` do not exist): `StructureInputs`, filled by the stage, by the reader or by hand (a hand grid; its optional `layout_seeds`, (site, seed) ascending, is empty in the stage and the reader), with `derive_structures(const StructureInputs&)` (every structure, the great dungeons and the burrows into neighbours); `structure_for(const StructureInputs&, id)` (one structure from the pre-pass with the choice of 9.5, without the burrows into neighbours); `structure_classes` (4.2); `structure_split_into`, `structure_split_sorted` (7.5); `structure_outline` (7.8, from the eight cuts); `structure_winding_spacing`, `structure_winding_points` (7.8); `structure_catacomb` (9.3; nullopt = no catacomb). The cavern, mine and crypt rules, wear and burrows have no seam of their own and are tested through hand grids and worlds.

`worldgen/inspect/structure_index.hpp` (namespace `worldgen::inspect`):

```cpp
struct StructureRow { std::int64_t id; int type, family, owner_type; std::int64_t owner_id, parent; int parent_room; std::int64_t plan; int part;
                      std::int64_t race; std::int32_t anchor_x, anchor_y, unit, eu, ev; int facing, entry, hidden; std::int64_t road;
                      int state, decay, storeys_lost, shape, descent, storey_dm, scale, stone, veil, veil_welcome, great, catacomb;
                      std::int64_t layout_seed; };
struct StructureSiteRow { std::int64_t site, structure; int role; std::int64_t plan; int part; };
struct StructureLevel { std::int64_t structure; int level, kind, ordinal, floor_dm; std::int64_t event; };
struct StructureRoom { std::int64_t structure; int seq, level, role, state; std::int32_t u0, v0, u1, v1; std::int64_t site; int part, lots;
                       std::vector<PlanPoint> outline; };   // empty: the rectangle
struct StructureLink { std::int64_t structure; int seq, kind, state, level, to_level, a, b; std::int64_t to_structure; int to_room, width, part;
                       std::vector<PlanPoint> points; };
struct StructureItem { std::int64_t structure; int seq, room, kind; std::int64_t ref; };
class StructureIndex {
public:
    static db::Result<StructureIndex> load(const db::WorldReader&, const history::LoadedHistory*, const SiteIndex*, const PlanIndex*);
                                                       // runs ST0 to ST13, first error; as built it reads the tables itself and ignores the two index arguments
    db::Status verify(const db::WorldReader&, const history::LoadedHistory*);   // ST14: the recomputation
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
    int tree_link(std::int64_t id, int room) const;                  // 12.3; 0 for the first room of a hold (L-11)
    bool level_rough(std::int64_t id, int level) const;              // 4.3; of a hold only a delving level (L-12)
    std::vector<int> burrows(std::int64_t id) const;                 // link seqs of kind 8
    std::vector<std::pair<std::int64_t, int>> burrows_into(std::int64_t id) const;   // (structure, link seq) of burrows from neighbours
    bool digs(int occupant_type, std::int64_t occupant_id) const;    // 2, from structure_digger and the earlier tables
    PlanPoint entrance_metres(std::int64_t id) const;                // map metres of En
    int room_count(std::int64_t id) const;                           // rooms that count: every role but 15 junction
    int main_levels(std::int64_t id) const;
    const std::vector<derive::StructureKit>& kits() const; const std::vector<derive::StructureStyle>& styles() const;
};
std::string_view structure_type_word(int); std::string_view structure_family_word(int); std::string_view structure_state_word(int);
std::string_view structure_shape_word(int); std::string_view structure_entry_word(int); std::string_view structure_level_word(int);
std::string_view structure_room_word(int); std::string_view structure_room_state_word(int);
std::string_view structure_link_word(int kind); std::string_view structure_link_state_word(int); std::string_view structure_item_word(int);
std::string structure_text(const StructureRow&, const StructureIndex&);
    // "dwarf mine, hewn rock, 4 levels, 9 workings, sealed gate, abandoned, old"; "human necropolis, a major catacomb, 3 levels, 31 rooms, dug into, taken"
    // the shape is named only when it is not masonry (L-10)
db::Result<std::string> structures_section(const db::WorldReader&);
struct StructurePicture { int width, height; std::vector<std::uint8_t> rgba; };
inline constexpr int STRUCTURE_ALL_LEVELS = 1000;   // level_or_all: every level
inline constexpr int MAX_STRUCTURE_SCALE = 32;
int structure_default_scale(const StructureIndex&, std::int64_t id, int level_or_all);   // 22
StructurePicture render_structure(const StructureIndex&, std::int64_t id, int level_or_all, int scale, const PlanIndex* plans = nullptr);
    // plans null: a hold's plan rooms are drawn as their rectangles (22)
```

Words as built (L-9): `structure_room_word(11)` is `altar or sanctuary`; `structure_item_word` 2 is `creature place` and 4 `book copy`. The **tree link** of a room, as the index computes it: the link of smallest seq, burrows excepted, that joins the room to a room of smaller seq or to the outside. `at_cell` is a linear scan.

Every consumer (report, `render`, the viewer, the 3D track, later hooks) reads through `StructureIndex`. `load` reads no layer; `verify` reads the layers and every earlier index, as `PlanIndex::verify` does, and is run by `report`, the reader tests, the property tests and the reference.

## 19. Reader checks (`structure_tables_problem`, prefix `structure: `; ST0 to ST13 in `load`, first failure; both readers give the same)

| # | Check | Message |
| --- | --- | --- |
| ST0 | rows only when `structures` is in `meta.stages`; then 13 kit rows and a style row for race 0 and for every race, each field in the range of 13 and 14 and passing `structure_kit_values`; every `structure_digger` row names a row of its class's table, in order; the 53 meta keys in range and passing `structures_order` (a missing or non-canonical key is the general reader error `meta_value_invalid`, raised before ST0; L-19) | `rows in a world without structures`; `kit <type> differs`; `style <race> differs` (a missing style row names the race whose row is missing); `digger <class>/<ref> names no kind`; `meta differs` |
| ST1 | `structure` ids 1 … gapless; holds first by ascending settlement, then sites by ascending owner; `owner_type` 4 or 9 and the owner exists; type fits the owner (4.2); `family` = the kit's | `x<id> is out of place` |
| ST2 | `structure_site`: exactly one row for every site of kinds 1 to 10, 12, 13, 15, 16 and no other; role, structure, plan and part as 4.2 and 6.1 (a role-3 part is a kind-7 part of the settlement's plan with `ref` the site and the use of 4.2); the first site in id order whose row is missing, extra or wrong is named | `s<site> has a bad plan link` |
| ST3 | `structure` values in the ranges of 17.2; `unit` 1000; `parent` 0 or a hold with a smaller id, `parent_room` one of its rooms; `plan`, `part` and `road` resolve; `great` 1 on at most `great_count` rows (tested first, over all rows, before the per-structure checks; the row named is the one that passes the count in id order, the `great_count` + 1-th such row; L-27); the row `structures.great` names has `great` 1 (else that row is named); a wrong flag within the count, or a further one unset, is ST14's; `catacomb` 1 only on type 11, their number `structures.catacombs`; `storeys_lost` 0 unless the kit has storeys and `decay` ≥ 2; `veil_welcome` ≥ `veil` | `x<id> has a bad value` |
| ST4 | levels: at least one per structure; `ordinal`s of a site-owned structure are 1 … T with T = the owner's `dungeon.levels` (a necropolis: the largest of its tombs'; 1 with no row; with `catacomb` 1 at least that, at least `catacomb_levels` and at most 4); `floor_dm` = level × `storey_dm`; `event` 0 or an event of kind 93 or 98; storey levels are 1 … gapless | `x<id> has bad levels` |
| ST5 | rooms: seq 1 … gapless; `level` a level of the structure; role and state in range; u0 < u1, v0 < v1, each within ±4096; `part` 0 or a part of the structure's plan of kind 7 or 11; `site` 0 or a member tomb; `lots` 0 unless role 6; roles 13 and 15 only in families 2 and 5, 16 and 17 only in family 4; state 3 only on a level of index ≥ 0 of family 1; state 0 where `decay` < 2 or `part` > 0 | `x<id> room <seq> is malformed` |
| ST6 | no two rooms with `part` 0 on one level overlap (by their rectangles) | `x<id> rooms <a> and <b> overlap` |
| ST7 | links: seq 1 … gapless; kind and state in range; `a`, `b` rooms of the structure (`a` 0 only for kind 1 and for a way-in burrow; `b` 0 only with `to_structure`); for kinds 2 and 3 both on `level` = `to_level`; for kinds 4 to 6 `a` on `level`, `b` on `to_level` ≠ `level`; blob canonical; point counts 2 (kind 1; 1 for a hold's), 1 (2, 4, 5, 6), 2 to 18 (3; exactly 2 on a level that is not rough), 0 (7), 1 to 18 (8); exactly one link of kind 1, with seq 1; every room is reached from link 1 through links other than burrows (collapsed ones included) | `x<id> link <seq> is malformed`; `x<id> room <seq> cannot be reached` |
| ST8 | items: seq 1 … gapless; `room` a room; every `ref` resolves to the kind's table (11; L-21: kind 1 a covered site, 2 `creature_place`, 3 `dungeon_prize`, 4 `spellbook`, 5 `chronicle`, 6 `event`, 7 `figure`, 8 a locked link of the structure); exactly the items of 11's table exist for the covered sites, by count per kind. A locked link with no key item fails here, so a burrow given state 1 is `lacks an item of kind 8`, before ST12 (L-20) | `x<id> item <seq> names a bad ref`; `x<id> lacks an item of kind <k>` |
| ST9 | guards: removing the guard room (the `a` of a locked or sealed link other than link 1) disconnects the link's `b` from link 1 and from every way-in burrow, over all links of the structure and the burrows into it | `x<id> room <seq> is not guarded` |
| ST10 | outlines: empty on a level that is not rough and on a room with `part` > 0; otherwise canonical, 4 to 8 points, no two consecutive equal, every point within the room's rectangle, convex (every turn the same way, by integer cross products) | `x<id> room <seq> has a bad outline` |
| ST11 | ways: no room that holds an item is collapsed; no room and no tree link on the tree path of such a room is collapsed; every link at a collapsed room has state 3 | `x<id> item <seq> is cut off` |
| ST12 | burrows: only in a structure whose kit has `burrows` 1 and that has a digger (2), after every other link; width 1, state 0; no end is a vault other than the vault of the digger's own unit, the far room of a sealed link, a collapsed room or a room with `part` > 0; at most one with `a` 0, only when link 1 is sealed; `to_structure` 0, or another site-owned structure with the same `plan` > 0 and a room `to_room` on a level of the same `floor_dm`; their number is `structures.burrows` | `x<id> link <seq> is a bad burrow` |
| ST13 | entrances: link 1 has state 2 exactly when 12.1 says so; a structure of a plain form (7.7) has one level and one room (its item counts are ST8's: a plain tomb or barrow that a creature of place took holds the creature item beside the burials) | `x<id> has a bad entrance` |
| ST14 | (`verify`) every row of the nine tables equals 4 to 12 recomputed under the meta tuning and the kit, style and digger rows, the whole set of great dungeons included (9.5, by the same trial builds); the counters match | `x<id> differs from the rules` (the first differing structure); `site rows differ at s<site>`; `meta differs` |

A world without the stage needs all nine tables empty and runs no other check. Order as built: the meta keys' presence and form, ST0, ST1, ST2, the count of `great` rows (ST3), then ST3 to ST13 per structure in id order, the totals, and in `verify` ST14. One implementation serves `load` and `verify`.

## 20. Determinism notes (for the auditor)

- Integers only. Largest products: squared map distances ≤ 2 × (16 × 2048)² ≈ 2.1 × 10⁹; `plan_wet`'s products as P6-08 19; room coordinates within ±4096 m (a mine level of five 160 m drifts and four 32 m haulage segments stays well inside; a level that leaves the range is fatal); draw key b_i < 2¹⁹; convexity cross products ≤ 2 × 8192². All int64; narrowing to `int32` columns only after the ±4096 range test (MSVC C4244 is an error).
- `div`, `mod` and `rnd` on negative numerators are written out (`plan_div`, `plan_rnd`): local frames have negative r and f, and 7.2's centring, 7.3's centred slide and 7.5's footprint divide negative values. C++ `/` and `%` appear only on values proved non-negative.
- No `std::clamp` whose bounds may cross: every min/max pair is refused by the data checks at load and again on the echo rows in ST0; clamps are written min(max(v, lo), hi). 7.5's M = max(m, sc(`room_max`)) covers a scale at which the two cross.
- Draws: streams 181 to 184, keyed by stored ids (site or settlement id), level, room index or split node, attempt, room seq or link seq, burrow number; no `Rng` (lint `history-sequential-rng` covers `worldgen/src/derive/`). A dropped room keeps its index, so no later draw moves. Wear draws use seqs, which are final before wear starts; burrows are laid after wear and add no room.
- The `ore` layer is read as stored integers at two cells per mine level; a point outside the map reads 0.
- Every choice is a total order ending in an index or id: the ground scan and the mouth scan (ring, j, i), the approach (distance, road id, chain index), cardinals (ties to the smaller), parents (tree depth, f1, index), leaves ((f0, r0)), the breadth-first order (index), frontier (f1, index), loops (a, b), the sanctuary (area, f1, index), the great dungeons (prizes, T, owner id with `great_rank` 1; T, prizes, owner id with 0; the fallback by rooms then order), burrow joins (gap, seq, seq), neighbours (structure id), plots (seq), tombs and members (site id). Sorts are `std::stable_sort` on full keys; containers are ordered vectors; no unordered container, pointer value, clock or thread count.
- Holds are built before site-owned structures; a child mine reads only its hold's finished rooms. Burrows into neighbours (9.6 step 4) are laid in one sequential pass in id order after every structure is finished, and append links to A only; B's rows do not change. With threads, each structure writes into its own buffer and rows are written in id order.
- The trial builds of 9.5 run before the output builds, each on a copy of one candidate's record into scratch storage; they write no row, and the counters they touch are restored after the choice. A trial's result depends on its candidate alone, so the chosen set does not depend on the order of trials. The protection is by convention (audit A1, 31): nothing else in the shared state may be written by a build.
- The frontier argument (7.4) is exact for half-open integer rectangles: every room and corridor of the level has f < the largest f1. The haulage argument (7.6) likewise: workings lie at least one step off row r_c.
- Outline points and winding points are integer metres; mapping to plan units is a quarter turn, so no rounding occurs anywhere in 7.8.

# Part 4. Report, drawing, viewer

## 21. World report v18

Header `# worldgen report v18`; every v17 line unchanged. Inserted after the creatures block and before `[sky]` when `meta.stages` holds `structures`:

```
[structures]
structures = <rows>
by_type = <counts for types 1..13, '/'-joined>
by_family = <built>/<mine>/<cavern>/<crypt>/<hold>
by_state = <in use>/<abandoned>/<fallen>/<sealed>/<taken>
sites = <owner>/<member>/<plot>/<plan>/<none>
holds = <type 13>/<with a great hall of role 3 in room 1>/<with quarters on 2 or more levels>/<with delving levels>
child_mines = <structures with parent > 0>
levels = <level rows>/<main levels>/<the largest number of levels in one structure>
rooms = <room rows>/<rooms with part > 0>
rooms_by_family = <room rows of built>/<mine>/<cavern>/<crypt>/<hold>
rooms_p50_by_family = <lower median of room_count over the structures of each family, '/'-joined; 0 for a family with none>
rooms_p50 = <lower median of room_count over site-owned structures with a dungeon row>
rooms_max = <the largest room_count>
built = <floors (levels of family 1)>/<rooms>/<storeys lost>
mines = <junctions>/<workings>/<drift segments (passages into a working)>/<metres of passage in families 2 and 5>
caverns = <rooms with an outline>/<passages with more than 2 points>
crypts = <galleries>/<burial chambers>/<niches>/<plain structures>
catacombs = <structures.catacombs>/<the largest number of main levels of one>
room_states = <intact>/<damaged>/<collapsed>/<open to the sky>
links = <entrance>/<door>/<passage>/<stair>/<shaft>/<ramp>/<plan tunnel>/<burrow>
link_states = <open>/<locked>/<sealed>/<collapsed>/<hidden>
burrows = <way in>/<into a vault>/<joins>/<into a neighbour>/<structures with a burrow>
items = <counts for kinds 1..8, '/'-joined>
at_plots = <structures with part > 0>
on_roads = <structures with road > 0>
great = <first>/<further ids ascending>
rooms_dropped = <meta>
frontier = <meta>
ground = <entry_unplaced>/<threshold_wet>/<ground_relaxed>/<burrow_unplaced>
unplanned = <meta>
point_bytes = <Σ lengths of points blobs>/<Σ lengths of outline blobs>
```

The `great` line: `<first>` is `structures.great`, followed by `/<id>` for every other row with `great` 1, in ascending id (not in candidate order, which the tables do not hold); with one great dungeon the line is its id alone, with none `great = 0`. Example: `great = 149/37/212`. `rooms_p50` is over the site-owned structures whose owner site has a dungeon row.

A passage's metres: the sum of |Δu| + |Δv| over its consecutive points. Lower median and zero counts as P6-07a 13.

## 22. Drawing: `render --site-plan <site id> [--level N] [--scale S]`

`worldgen-cli render --db <world> --site-plan <site id> [--level N] [--scale S] [--out PATH]`, S pixels per metre 1 to 32 (`MAX_STRUCTURE_SCALE`); `--hold-plan <settlement id>` draws a hold by its settlement. Without `--scale` the **default scale** is the largest whole scale at which the picture is at most 1600 px wide and 1200 px high, at least 1 and at most 32 (R2-4): with n panels drawn and the box B of du by dv metres, min(max(min((1600 − 8(n − 1)) div (du × n), 1200 div dv), 1), 32) (`structure_default_scale`). It is computed for the panels actually drawn, so `--level` gives a larger default than all levels. Default file `<stem>.site-plan-<site id>.png` (`.hold-plan-<id>.png`), with `-L<N>` before `.png` when `--level` is given. Exit 3 with `structure: site s<id> has no site plan` when the site has no `structure_site` row or role 5; with `structure: site s<id> is plot <seq> of plan p<id>` for role 3 and `… is plan p<id>` for role 4 (use `render --plan`); with `structure: no level <N>` for a level the structure lacks, however far N lies beyond its levels (L-13; a text that is not a canonical integer, and `-0`, are usage errors, exit 2); with `structure: settlement <id> has no hold plan` for `--hold-plan` on a settlement without a hold. A member draws its structure.

Picture (`render_structure`; RGBA, alpha 255; the CLI test and the golden hash the buffer): the box B = the bounding box of every room rectangle and link point of the structure, grown by 6 m. Without `--level`, one panel per level from the highest to the lowest, left to right, each B at scale S, 8 px apart; with it, one panel. Per panel, in order:

1. Background (24, 22, 20); rooms of other levels as 1 px outlines of their rectangles in (60, 56, 52).
2. This level's rooms, each filled over its **shape**: its outline polygon when it has one, else its rectangle. A hold's hall and quarter rooms (`part` > 0) on the drawn level take the stored points of their plan part, not its bounding box, when a `PlanIndex` is given (R2-4; the CLI loads it for a hold): a plot (a polygon of three or more points) is filled and edged by the rules of steps 2 to 4; a gallery (a kind-11 part, a line) is drawn as filled squares of side max(1, width × S) px on every pixel of its line, the rule of a passage, in the room's fill with the state rules and no edge line. Without a `PlanIndex` they are their rectangles. A room on another level stays the faint outline of step 1. The box B is unchanged. A polygon is filled by the even-odd rule at pixel centres, with coordinates doubled so that every test is an integer cross product; a centre on an edge is inside. Fill by role: entry (150, 140, 120), chamber, working and niche (120, 112, 100), junction (150, 140, 120), gallery (135, 128, 118), great hall (200, 170, 90), seat hall (140, 40, 40), civic hall (110, 60, 40), quarter (150, 110, 80), inhabitant room (170, 60, 50), vault (230, 200, 60), burial chamber (90, 90, 100), gate chamber (60, 110, 160), altar (120, 70, 160), book room (200, 90, 140), keep (30, 110, 110).
3. By state: a **collapsed** room is filled (58, 54, 50) instead, with every pixel of its shape where (x + y) mod 4 = 0 in (110, 104, 96) (a hatch); a **damaged** room keeps its fill, with every pixel where (x + y) mod 6 = 0 in (58, 54, 50); an **open** room keeps its fill and takes a 1 px outline in (150, 190, 230).
4. A 1 px outline (20, 18, 16) along each shape's edge (polygon edges by an integer line rule: the Bresenham line between vertex pixels, first vertex to last and back), unless step 3 gave another.
5. Passages as the union of filled squares of their width centred on every pixel of the polyline through their points, in (150, 140, 120); burrows the same with width max(1, S) px in (170, 120, 70); doors as squares of side max(2, S) px in (240, 230, 200); links by state: locked (230, 200, 60), sealed (200, 40, 40), collapsed (90, 90, 90), hidden (120, 70, 160). A way-in burrow is drawn on the panel of `to_level` from the mouth to the room; a burrow into a neighbour ends at its second point with a square of side 2S px in (170, 120, 70).
6. Stairs, shafts and ramps as squares of side 2S px in (255, 255, 255), (120, 200, 255), (200, 255, 200) on both of their levels; the entrance as a triangle of height 3S px pointing in, in (255, 255, 255), or (200, 40, 40) when sealed.
7. Items as discs of radius max(2, S) px (at least 5 px across at any scale, R2-4) at their room's middle, offset 2S px per item in seq order (so at S 1 and 2 two items in one room overlap), in (255, 255, 255) with a 1 px dark rim; the level index in `plan_font_5x7` digits (and `-`) at the panel's top left in (200, 200, 200). Plan-tunnel links are straight runs between their rooms' middles in (110, 100, 90).

All by integer rules. `render --plan <settlement id>` is unchanged. `render --markers` is unchanged (structures add no glyph: their sites already have glyphs).

## 23. The 2D viewer (brief; the viewer engineer writes its notes)

Hover on a site's marker gains `; plan: <structure_text>`, or `; plot of <town>` for role 3. Selecting a site with a structure shows its picture (`render_structure`, all levels) in the browser pane, with the items listed as links to their entities. A hold shows from its settlement's entry. Headless checks proposed: **X0** (`--expect-structures`: the count equals `StructureIndex`; every dungeon site resolves to a structure), **X1** (`--expect-hold`: a hold with quarters on two levels), **X2** (`--expect-sealed-gate`: a mine whose item of kind 6 lies in a gate chamber), **X3** (`--expect-necropolis`: a burial ground of three or more chambers), **X4** (`--expect-catacomb`: a major catacomb of two or more levels), **X5** (`--expect-burrow`: a sealed tomb or barrow entered by a burrow). The scan script gains the witnesses `hold_levels`, `sealed_gate`, `necropolis`, `catacomb`, `burrow_in`, `burrow_join`, `wild_tower`, `lost_storey`, `great_dungeon`. The 23 `gdext` checks stay green; `gdext-terrain-check` is near its limit (P6-08d 26) and gains nothing here.

## 24. For the runtime and the 3D track (told, not specified)

- Load `StructureIndex`. `of_site` answers for any site: a structure (build it), a plot (build the plot's building; nothing stored inside), the plan (a ruin), or nothing.
- A structure's frame: anchor cell, `eu`, `ev`, `facing`. `family` says what kind of space it is. Rooms are rectangles in metres at `floor_dm`, with an `outline` where the room is rough (build the outline, not the rectangle; roughen its walls from `layout_seed`); the height of a storey is `storey_dm`. `shape` says how to dress them (masonry, cave, hewn, burrow, mound, living wood); `stone`, `state` and `decay` drive material and ruin.
- Built places: every floor has its rooms; the stair is at one point through the storeys; `storeys_lost` storeys are gone from the top (rubble, a broken stair), and rooms of state 3 stand open to the sky. Mines: junction rooms mark the haulage way; passages are the haulage segments and drifts, straight unless the level is rough. Crypts: galleries are rooms of role 16; niches are 2 m recesses.
- Room `state`: collapsed rooms are rubble and cannot be entered; damaged ones are passable. Collapsed links are blocked. The way to every item is never blocked.
- Burrows are narrow dug tunnels of 1 m. A way-in burrow gives only its mouth on the ground and the room it reaches; its course is yours. A burrow with `to_structure` leads into the neighbouring structure's room `to_room`; `burrows_into` lists them from the other side.
- The entrance: `entry` and the point; `road` is the way that leads there; level a short approach as a path. A `hidden` entrance is not signposted. A sealed entrance (link 1, state 2) is shut; when the place has a way-in burrow, that is how it is entered. A structure at a plot stands under that plot's building.
- Holds: room 1 lies under the gate court; rooms with `part` > 0 are the plan's parts (true outline from `PlanIndex`), now with a level; quarters hold `lots` dwellings; child mines hang below their parent room. Nothing of a hold shows on the surface but the court. **Do not build hold interiors yet**: in dwarven holds halls and gallery bands overlap on one level (critic F3, 31), so the rooms cannot be built as stored; P6-10 fixes it first. The aim (Paul, 2026-12-23) is multi-level, interesting dwarven holds, which may need a 3D map for the player, as in Daggerfall Unity.
- Great dungeons: every row with `great` 1 (up to three as shipped); `structures.great` names the first. P6-09b's great matter and smaller quest lines may use them.
- Items say in which room the inhabitant, each prize, each book, the seal and the dead are; the locked door's key is where its item says. Clutter, traps and everything else: `layout_seed`.
- `veil` as a settlement's (P6-08c 21).
- Nothing is replayed: every room, link and item is stored.

# Part 5. Invariants, targets, tests

## 25. Invariants (every seed)

1. Coverage: every site of kinds 1 to 10, 12, 13, 15, 16 has one `structure_site` row; every site with a `dungeon` row has role 1 or 2 and a structure; every below settlement has one hold.
2. Identity: every layer and table of 0.58.0 other than `meta` is byte-identical; both history reports differ only in `generator_version`.
3. Levels: a site-owned structure's main levels number its owner's `dungeon.levels` (a necropolis: the largest of its tombs'; a major catacomb: T_c, never fewer); a mine has an adit level and one working level per depth, each with its deepening event; a hold has one delving level per warren depth.
4. Rooms with `part` 0 on one level do not overlap; every room is reached from the entrance by its tree path; on the level of the entrance no room has f < 0. A rough room's outline lies inside its rectangle.
5. Guards and ways: every way from the entrance or from a way-in burrow to the far room of a locked or sealed link passes that link's near room, burrows included. **The way to every item is passable**: no room that holds an item, and no room or tree link on its tree path, is collapsed.
6. Items: every inhabitant, creature tenant or haunt, prize, book copy, chronicle, seal and burial of a covered site has exactly one item row, in a room of its structure; a sealed horror's seal lies in a gate chamber and the horror beyond a sealed link.
7. Ground: when `structures.entry_unplaced` is 0, every entrance of `entry` 1 to 3 is inside the map and not wet; every entrance of `entry` 4 or 5 lies inside its plot. When `structures.ground_relaxed` is 0, every footprint at ground is dry at its corners and middle. When `structures.burrow_unplaced` is 0, every burrow mouth is inside the map and not wet.
8. A plot-only site (role 3) has no structure, no room and no item: nothing is planned twice.
9. Families: a built floor's rooms tile its floor rectangle exactly, and its storeys share one stair point; every working of a mine level hangs on a junction of the haulage way by a chain of passages; every chamber, cell and niche of a crypt level opens off a gallery, unless placed by the frontier rule; a plain tomb or barrow is one sealed chamber.
10. Burrows exist only where a digger holds a place whose kit allows them, never end in another's vault or beyond a sealed gate, and never replace a built way. A sealed place held by a digger has exactly one way-in burrow.
11. Every table equals the recomputation (ST14); the same bytes at any thread count and on every platform.

## 26. Targets (1024 defaults; A seeds 0 to 99, B 100 to 199; X 2048 seeds 0 to 9, reported)

Bounds as restated by the lead after calibration (R2 "not changed", R3 "not changed"). The column "Measured" gives A and B from the calibration census (`docs/reviews/p6-09-calibration.md`, final data, taken before the rulings of rounds 2 to 4) where those rulings do not touch the measure; `validation` marks a figure measured after round 4 and given in the validation review (`docs/reviews/p6-09-site-plans-validation.md`).

| # | Target | Bound | Measured |
| --- | --- | --- | --- |
| SS1 | invariants 1 to 11 | hard, every world of A, B, seed 3 at 2048, and the variant sets of FA-05 | `validation` |
| SS2 | identity | hard; `hash --detail` against 0.58.0 differs only in the lines of 17.4 | `validation` |
| SS3 | structures per world | median 80 to 220; reported by type and family | 160, 175; fewest 38 (seed 25), most 447 (seed 73) |
| SS4 | rooms per dungeon structure (`room_count`) | median 8 to 20 overall; by family the lower medians are reported against 7.0's table (built 6 to 30, mine 6 to 24 workings and chambers, cavern 4 to 16; **crypt 3 to 20 over the crypts of more than one room**, restated: a plain tomb or barrow is one chamber by rule and barrows are most crypts); at most 120 in one site-owned structure, at most 200 in a hold | `validation` (calibration: overall 8, 8; built 9, mine 17 and 18, cavern 6 and 5; crypts of more than one room 10) |
| SS5 | rooms dropped | at most 5% of rooms, drifts' workings, cells and galleries tried, pooled | `validation` (calibration 0.03%) |
| SS6 | frontier placements | at most 3% of specials, pooled | `validation` (calibration 2.7%, 2.3%) |
| SS7 | ground | `entry_unplaced` 0 in at least 99% of worlds; `ground_relaxed` at most **5%** of ground structures (restated from 3%: it follows where P6-04 put the site, as P6-04's own bound); `threshold_wet` at most 1% of wild entrances; `burrow_unplaced` at most 2% of way-in burrows | 100%, 100%; 4.4%, 4.2%; 0; 0 |
| SS8 | on a way | at least 30% of wild structures have `road` > 0 (reported; trails reach settlements, not sites) | 35.8%, 35.2% |
| SS9 | holds | at least one hold in every default world; holds with quarters on two or more levels in at least 60% of worlds; a child mine in at least 50% of worlds (P5-04: mines in 98%); a sealed gate in at least 10% of worlds (P5-07: sealed wakings) | a hold 100%, 100%; quarters `validation` (R4-3 moved the thresholds); a child mine 99%, 99%; a sealed gate 29%, 20% |
| SS10 | variety | at least 8 of the 13 types in at least 90% of worlds; each type in at least 5% of worlds; all four families 1 to 4 in at least 95% of worlds | 100%, 100%; rarest temple 6% and seat 7% (A), 9% and 13% (B); 99%, 99% |
| SS11 | **floor (the poorest world)** | every world: at least 10 structures with rooms, of at least 5 types and at least 3 of the families 1 to 4; a first great dungeon (9.5) of at least 12 rooms, junctions not counted, that is worthy whenever the world has a worthy candidate; at least one structure of 3 or more levels; at least one item of kinds 3 or 4 in a vault. The number of great dungeons per world is reported (at most `great_count`). Validation names the poorest world and prints its structure list | `validation` (calibration, before R2-1: 38 structures and 8 types in the poorest worlds; the great dungeon of seed 102 had 4 rooms, which R2-1 fixed) |
| SS12 | size | the nine tables at most 256 KB at the median and 512 KB at most; the world file at most 320 KB larger at the median (4.4% of 7.2 MB); outline blobs at most 15% of the nine tables | `validation` (calibration 108 and 112 KB, 204 KB at most; outlines 2.4%) |
| SS13 | time | `generate` at most +0.5 s of processor time at 1024 (28 s) and +2 s at 2048; `StructureIndex::load` at most 120 ms, `verify` at most 600 ms | `validation` (calibration +0.02 s; the trial builds cost nothing measurable) |
| SS14 | major catacombs (Q-P6-09-10) | a major catacomb in 40 to 85% of default worlds; at most 6 in one world; at least one of 3 or 4 levels in at least 10% of worlds. The rule's three thresholds were set from this census (15) | 77%, 82%; 5, 4 (median 1); 14%, 21% |
| SS15 | dug ways | a burrow in at least 30% of default worlds; a sealed tomb, barrow or necropolis entered by a burrow in at least 15%; no world with more than 40 burrows. **Dropped** (R3, critic F11): "a burrow into a neighbour in at least 2%"; none occurs in 200 default worlds, the rule stays and rests on fixtures | `validation` (calibration 97%, 97%; 86%, 88%; at most 14) |
| SS16 | ruin | among structures of decay ≥ 2: collapsed rooms 10 to 40% of their rooms, damaged 15 to 50%; a tower or seat with a lost storey in at least 50% of worlds that have a ruined one (reported) | `validation` (calibration 12.0% and 12.5%; 29.2%; 98 of 98, 99 of 99) |
| SS17 | mines | drift segments median 30 to 60 m; at least 60% of drifts on the rich side where the two ore samples differ (the rule gives two in three); passage per mine level median 150 to 500 m | 50 m, 50 m; rich side `validation` (not readable from the tables); 419 m, 418 m |

The first great dungeon is the guaranteed part of the floor; the rest follows from P6-04's dungeons and P6-07b's findables, and is measured. Further great dungeons, catacombs and burrows have no floor: a world with one fit worthy candidate, without a long line of rulers or without a digging tenant has none, and SS11 does not ask for one. The fit test of 9.5 counts every room that is not collapsed, junctions included, while SS11's count leaves junctions out (`room_count`), so the two may differ by a mine's junctions.

## 27. Tests

### 27.1 CTest entries (new)

| Entry | Content |
| --- | --- |
| `worldgen-tests-structures` | `derive_structures_p609_test.cpp`: the two data kinds and their checks (exact messages), the optional `digs` field (absent = 0; a value outside 0, 1 refused) and its echo rows, `structures_order`, schema 35 refusal of 34, the 53 meta keys, `--until`, ST0 to ST13 on corrupt copies (first error, both readers), ST14 through `verify` (a moved room, a changed role in range, a changed room state, a moved outline point inside the rectangle), `StructureIndex` queries, `structure_text`, report v18, `render_structure` buffers |
| `worldgen-tests-structures-unit` | `derive_structures_p609_unit_test.cpp`: `card` (ties, zero); the local map for the four facings; 7.2's centring at negative and odd values; attach on each side with gap 0 and gap > 0 (door and passage points) and the centred slide; fit (a) to (d) each failing alone; the frontier placement on a crowded level; **built**: the split (a leaf by size, by depth, by chance; the forced cut), leaf order, the breadth-first doors, the far leaf and its ties, the stair cell (the (0, 0) move, core 1 and 2), storeys and cellar on the core, the unit on leaves, the sanctuary pick, the footprint shrinking on wet ground; **mine**: the rich side (greater, smaller, equal, outside the map), n_j for n_d = 1 … 9, junctions on the haulage row, a drift of one and of two workings, a dropped drift, the unit at the end, the shaft station; **cavern**: a chamber by attempts, the outline (a 2 m side, a 4 m side, a 16 m side, duplicate points dropped, convexity), winding for γ = 1, 2, 8, 40; **crypt**: the plain form, the spine and cross galleries for n_g = 1 … 5, cells and niches on a gallery's long sides, specials on a gallery; the catacomb rule at each threshold and T_c, the ordinals of tombs with and without rows; the necropolis with 1, 4 and 9 tombs; the class table of 4.2 row by row; the entrance (plot, wild, a wet cell, a road through the cell, downhill ties, a wet threshold on three sides); levels for each type; a child mine under a below plot and under room 1; quarters for q = 1, 2, 3 and G < q; delving and the warren seal; items of every kind and the heart; state for every row of 12.1 and the sealed entrance; decay bands; lost storeys for d = 2, 3, 4; wear: the kept set, collapse only above collapsed children, a cave-in that cuts off workings but no item, open rooms, damage, never on a way to an item; the digger of each occupant type; the way-in mouth scan; the vault burrow; joins in (γ, seq, seq) order with a band blocking the second; rooms closed to burrows; a burrow into a neighbour and its refusals (other plan, other floor height, a room between); the great dungeon's choice and ties per family; scale at 600 and 1100 |
| `worldgen-tests-structures-golden` | `derive_structures_p609_golden_test.cpp` |
| `worldgen-tests-structures-property-a`, `-b` | shipped seeds 0 to 4 and 5 to 9 at 512 and the fixtures: invariants 1 to 11 by an independent scan (overlap, the tiling of built floors, reachability, cut vertices with burrows, item coverage from the earlier tables, tree paths free of collapse, outlines inside rectangles and convex, burrow ends), threads 1 and 4 |
| `worldgen-tests-slow-structures` | suite `structures-slow`: identity against 0.58.0's golden at 1024 (seeds 0 and 1); shipped 0 and 1 at 1024 are the golden's; seed 3 at 2048 meets the invariants |
| `worldgen-cli-tests-structures` | `cli_structures_p609_test.cpp`: `--until creatures`, `--until structures`, the full run; report v18 with and without the block; `render --site-plan` for an owner of each family, a member, a plot-only site (exit 3), `--level`, `--hold-plan`, a bad level |

Adapter `worldgen/tests/derive/p6_09_api.hpp` with `p6_09_api_impl.hpp` (it binds to the seams of 18 as built; `engine_grid` maps a hand grid's lines to a `StructureInputs`); checks `p6_09_checks.hpp`. As built the reader cases are 38 corrupt copies from the golden's `reader_sql` lines, among them `st3_great_count`, `st3_great_first`, `st14_great_extra`, `st14_great_unset`, `st8_ref`, `st12_burrow_state` (which fails ST8, L-20) and `st12_burrow_width`. The older entry `worldgen-tests-slow-sky` drops the nine `structure*` tables by name from its identity comparison (R4-4). New entries only; nothing is added to the long entries (the debug presets' longest run 600 to 1,150 s). Should the unit entry pass 300 s on a debug preset, its family cases split into `-unit-b`. Identity goldens of older slow entries that do not yet exclude tables added since 0.57.0 (P6-08d 26) are the phase close's.

### 27.2 Reference

`worldgen/tests/reference/p6_09_structures_reference.py` recomputes from a world file, the shipped data and this text alone: classes, entrances, levels, the four family rules, outlines and winding, items, states, wear, burrows, the echo rows, the meta keys, the `[structures]` lines and the `render --site-plan` pixel hash. Commands `golden [--check]`, `identity [--check]`, `vectors`, `grids`, `check-world <db> [--tuning shipped|NAME|DIR] [--cli PATH]`, `dump <db> <site>`, `census <dir>` (SS3 to SS17), `selfcheck`. It reads plans, sites, creatures, spellbooks and chronicles from the world file and needs P3-02's `draw`, `pick`, `chance`, P0-01's `stream_key`, P6-08's `plan_wet`, height port and blob codec, and the `ore` layer. `p3_data_reference.py` learns the two kinds, the derive id and the field `digs`.

### 27.3 Golden files

- **New** `worldgen/tests/golden/p6-09-structures.txt`: constants, fields, meta keys, the vectors of 27.1's unit list, the hand grids, data-check messages, reader corruptions, and world cases `structures-small` seeds 0 to 4 at 512, `structures-deep` seed 0 at 512, `structures-dug` seed 0 at 512 and shipped 0 and 1 at 1024 (the nine table hashes, the `[structures]` lines, the meta lines, two `render --site-plan` pixel hashes each, one of them of a rough structure).
- **New** identity golden `worldgen/tests/golden/p6-09-identity.txt`, recorded from 0.58.0 (shipped 0 and 1 at 1024): every `hash --detail` line but `file`, `schema`, `table meta` and the nine new tables, and both history reports without `generator_version`. It must not move.
- **Older goldens** by L-M1 only (version constants, header v18, world-file and whole-report hashes, table lists, `EMPTY_WORLD_PAGES`, `constant streams 184`, `p3-01-data.txt` for the new data files and the `digs` fields).

### 27.4 Fixtures

`worldgen/tests/data/structures/`: `structures-small` (shipped); `structures-deep` (every kit of families 2 to 4 `count_min` = `count_max` = 6 and `extent` 4 where it has one, built kits `span_min` = `span_max` and `split_permille` 1000, so rooms drop and the frontier placement runs; `quarter_pop_2` 0 and `quarter_pop_3` 0; `collapse_*`, `damage_*` and `cavein_*` 1000, `storeys_lost_*` 6; `catacomb_tombs` 2; `floor_great` 0); `structures-dug` (every creature, beast and monster with `digs` 1; `burrow_joins` 4, `burrow_vault_permille` 1000); `structures-flat` (`quarter_levels_max` 1, `attempts` 1, `veil` 0, no `digs`, `burrow_cross` 0, `catacomb_tombs` 64, `catacomb_pop` 1000000, `catacomb_years` 12000). Hand grids `grids.txt`, each run through `derive_structures` on a `StructureInputs` filled by hand (L-7); besides the nineteen below, the rounds added grids for 9.5: two of round 2 (`great_second_fit`, `great_none_fit`), eight of round 3 (among them `great_worthy_beats_large`, `great_worthy_disused`, `great_worthy_min_0` and `great_worthy_none_fit`; both values of `great_rank` are covered) and twelve of round 4 (R4-2). The branches with no worthy candidate, an unfit first worthy candidate and a first great dungeon from the fallback rest on these grids; no golden world case holds them. The nineteen: a wild tower on a slope; a ruined tower of decay 4 with books; a tower whose cell is wet; a site on a reserved cell inside a town; a seat with its keep; a mine at a mine-head plot above ground with richer ore to the left; a child mine at depth 3 with a seal; a mountain hold with a below square; a hill hold without one; a goblin hold with warren depth 2, sealed (rough delving levels); a necropolis of five tombs, two with rows; a major catacomb of twelve tombs; a goblin ruler's tomb (rough crypt); a plain barrow with three fallen figures; the same barrow held by ghouls (sealed door, way-in burrow); a lair with a horror awake (T = 4); a fallen temple with a relic; an undercroft with no plot; an undercroft with a digger beside a necropolis on the same plan. Every full test data root that carries `derive/` gains the shipped tuning, kits and styles.

### 27.5 Hash cases

No case is added when the 23 cases together hold: a hold with quarters on two levels, a child mine with a sealed gate, a delving level, a necropolis of three or more chambers, a major catacomb, a wild tower with a book room, a tower or seat with a lost storey, a lair with a locked vault, an undercroft, a collapsed room, a collapsed link, a way-in burrow and a join burrow. Validation reports the witnesses; a missing one adds the single case `p6-structures-1024` on a seed validation chooses (29 item 3).

# Part 6. Readings, proposals, questions

## 28. Readings

- **R-1 New tables, not codes in the P6-08 tables.** The overview (3.1 row P6-09, 6) and P6-08 16 and 23 ("P6-09 appends plans of `owner_type` 9") expected rows in `site_plan` and `plan_part`. As built, `PlanIndex` defines those tables as the settlements (PL1, PL7), and they have no level and no link. The as-built reader wins; structures are tables of their own (4.1).
- **R-2 Stored, not generated at runtime.** Design 7 "Dungeons" has the runtime generate a dungeon's layout from its site record and `layout_seed`, graph first. Paul's decision for this stage binds: rooms, links, levels and the places of inhabitant, prize, book and goal are stored; the runtime fits pieces and fills rooms. The stored graph has the design's lock, key and goal.
- **R-3 `dungeon.levels` and holds.** For a structure of its own, `dungeon.levels` is its number of main levels. A lair or ruin inside a dwarven or goblin hold is a member of the hold, whose levels follow the hold (10.7); its `dungeon.levels` stays as P6-04 wrote it and is not mapped. `dungeon` is not changed. A major catacomb may have more main levels than its tombs' rows say (9.3); the rows stay.
- **R-4 The plot, not the cell.** P6-08 29 item 6: a site in a town is keyed off its plot. A structure under a town has its entrance at the plot's centroid in the plan's frame, not at the site's map cell.
- **R-5 Mines.** Design 7 and Paul (2026-12-19): a mine is entered from its settlement. A mine's structure starts at its mine-head plot (or its hold's hall); the mine's own cell gives the direction the haulage way runs, and the `ore` layer the side its drifts favour (7.6).
- **R-6 Ended sites in towns.** A temple, guild house or order house that ended before its town's plan year, or whose plot went unplaced, has no plot and gets none here (role 5): the town was built over it.
- **R-7 The necropolis.** Proposals (P6-04, L-S9): the tombs of one settlement share one burial ground, "which P6-09 may plan as one necropolis". Taken: one structure, one chamber per tomb; a major catacomb when large or old (Paul, Q-P6-09-5).
- **R-8 Axis.** Structures are aligned to the map's four cardinals, not to the sixteen directions of settlement plans, so that rooms are exact rectangles and overlap is an exact test. Plan parts referenced by a hold keep their own outlines; their room rectangle is a bounding box. A rough room keeps its rectangle for every test and adds an outline inside it.
- **R-9 `site.ending` codes** (confirmed by the lead): 1 monster slain, 2 monster died of age, 3 monster moved, 4 founder lost the land, 5 founder's realm fell, 6 frontier fell quiet, 7 abandoned, 8 suppressed, 9 taken. "Fallen" for a site reads the mask `fallen_site_endings`, shipped 816 for the codes 4, 5, 8 and 9: the land lost, the realm fallen, the cult suppressed, the seat taken.
- **R-10 Far ferry landings.** P6-08 13 left a landing farther than `reach_m` from its town "to P6-09". No default world has a ferry (P6-06a); not taken here (31).
- **R-11 Family and shape.** Paul's "it depends on what kind of dungeon it is" is read as two things kept apart: the family (how a place is laid out: a kit field) and the shape (how it is dressed: the people's style). A place is rough from its family (a cavern) or from its shape (a cave or burrow dug as a mine or crypt).
- **R-12 The sanctum is a crypt.** A hidden cult's place is a gallery with cells off it and its chamber at the end, in a cave (rough). A barrow is a crypt (a passage grave); its "burrow form" is that crypt entered and joined by a digger's burrows (9.6), not a second layout.
- **R-13 Diggers are data on the creature, not on the place.** Whether an occupant digs is the field `digs` of its kind (13.1), echoed in `structure_digger`; which places can be dug through is the kit's `burrows`. The restless dead, cults and sealed horrors never dig: the dead and the sealed are where they were put, and a cult uses the door.
- **R-14 Burrows between structures only on one plan.** Two structures under one town share a frame, so a burrow between them is exact; structures on different anchors (a caster's tomb at the burial ground's cell and the necropolis at its plot, two wild places) are not joined (31).

- **R-15 Edges of the class table** (as built): a den (kind 16) with a settlement is treated as a lair (a member of the hold, or an undercroft); a ruler's tomb with settlement 0 is its own burial ground and necropolis; a tomb of a figure who is no ruler is a caster's tomb (type 10); an owner whose settlement has no non-empty plan, an undercroft included, is entered in the wild (6.2) and takes its founder realm's race.
- **R-16 Units and specials** (as built): a unit's far room is cut to its guard's lateral size; on a built floor with a unit whose single leaf cannot be cut, the guard room holds the far room's contents, and only the first special of a built floor is applied; altar, keep and sanctuary yield to the roles of 9.1; a sealed horror in a tomb gets its own gate unit; a key item belongs to the covered site whose unit its link locks. In a hold the warren seal is the first item; members' books and chronicles sit in the great hall; a seal with no gate chamber sits in the heart. A hold's levels have ordinal 0, and its decay age counts from `ruined_year`, else `founded_year`.
- **R-17 Mines** (as built): junctions are placed without a fit test (7.6's argument); the rest of a dropped drift keeps its indices and is counted in `rooms_dropped`.
- **R-18 Link widths** (as built): 2 × sc(1) metres for the entrance, doors, passages, stairs, shafts and ramps; 1 for a burrow; the part's for a plan tunnel. A burrow into a neighbour is the 2 m band [c − 1, c + 1) around the middle c of the shared interval.

**Rulings recorded in r3** ((a) to (d) and L-1 to L-29: `docs/reviews/p6-09-integration-notes.md`; R2 to R4: the round rulings; the text of this spec already includes each):

| Id | Ruling (one line) | Section |
| --- | --- | --- |
| (a) | A below plot of a hold that no hall tunnel serves gets no room (= L-4) | 10.2 |
| (b) | A zero-width hold gallery or plot box is widened by 1 m on the high side (= L-6) | 10.2, 10.3 |
| (c) | ST13 on a plain form checks one level and one room; item counts are ST8's | 19 |
| (d) | `family 5 is the hold's` is raised in the loader by the cross check `structure_kits_types` | 13 |
| L-1 | The occupant of a site with no dungeon row is its creature place of smallest id (a haunt), as section 2 says | 2 |
| L-2 | The entrance link runs from the entrance ground to main level 1: `level` b, `to_level` b + t | 6.3 |
| L-3 | A plan tunnel whose plot has no room gives no link | 10.2 |
| L-4 | A below plot that no hall tunnel serves gets no room; a loop tunnel does not serve | 10.2 |
| L-5 | A site-owned `layout_seed` is `layout_seed(seed, owner)`; a hand-made input may supply seeds | 12.4, 18 |
| L-6 | Zero-width hold boxes are widened by 1 m on the high side | 10.2, 10.3 |
| L-7 | The seams of 18 are the names as built | 18, 27 |
| L-8 | A way-in burrow's `level` is the entrance link's `level` | 9.6 |
| L-9 | Room word 11 `altar or sanctuary`; item words 2 `creature place`, 4 `book copy` | 18 |
| L-10 | `structure_text` names the shape only when it is not masonry | 18 |
| L-11 | `tree_link(id, 1)` is 0 for a hold | 18 |
| L-12 | Of a hold only the delving levels can be rough | 10.5, 18 |
| L-13 | `render --level N` beyond any level is exit 3 `structure: no level <N>` | 22 |
| L-14 | The test-side occupant follows L-1 | tests |
| L-15 | The CLI data-check cases use values the checks refuse (`gap_min` 0 on the mine; `burrow_mouth_min` 20) | tests |
| L-16 | `hash --detail` prints `table <name> <hash>`; tests count rows from the file | tests |
| L-17 | The anchor cell's own 16 m square is the metres 16a to 16a + 15 | 7.5 |
| L-18 | In the data loader kit and style messages come without the `structure_kit <word>: ` prefix | 13 |
| L-19 | A missing or non-canonical meta key is `meta_value_invalid`; out of range or out of order is ST0 `meta differs` | 17.3, 19 |
| L-20 | A locked burrow fails ST8 first (`lacks an item of kind 8`) | 19 |
| L-21 | ST8 resolves the `ref` of every item kind | 19 |
| L-22 | Seed 102 at 1024: the fit great dungeon is the lair x198 of site 282, 32 rooms (one structure under two names in the notes) | 9.5 |
| L-23 | Readings of R2-1: `great_min` 0 to 64; all rooms not collapsed count; a trial is the full build and leaves no counter; holds are built before the choice | 9.5 |
| L-24 | The CLI test of the default scale follows R2-4; item radius max(2, S) and rectangles without a `PlanIndex` stand | 22 |
| L-25 | 52 meta keys after round 3 (53 after round 4) | 17.3 |
| L-26 | Readings of R3-1 and R3-2: only the owner's row makes worthy; the pre-pass state is read; no unworthy candidate is tried while one is worthy; `great_rank` swaps the first two keys only | 9.5 |
| L-27 | ST3 names the row that passes `great_count` in id order | 19 |
| L-28 | Three hand grids skip an unworthy first candidate under `great_rank` 1 | tests |
| L-29 | Readings of R4-2: one walk over the worthy candidates; a fallback first has no further ones; `great_count` counts the first; the report line; trials stop when the count is full | 9.5, 21 |
| R2-1 | The great dungeon must be large: `great_min`, fit, trial builds | 9.5 |
| R2-2 | Every level of a major catacomb holds burials: 1 + (k mod T_c) | 9.3 |
| R2-3 | Rough outlines: both cuts of a corner bounded by the shorter side | 7.8 |
| R2-4 | Drawing: plan outlines for a hold's rooms, the default scale, `--scale` 1 to 32, item glyphs at least 5 px | 22 |
| R3-1 | The great dungeon must be worth delving: worthy candidates first | 9.5 |
| R3-2 | The order of candidates is the tuning field `great_rank` | 9.5, 15 |
| R3-3 | Audit A8: `<iterator>` included, two dead stores removed (no world byte) | code |
| R4-1 | Prizes before size: `great_rank` ships as 1 | 9.5, 15 |
| R4-2 | Up to three great dungeons: `great_count` ships as 3 | 9.5, 15, 19, 21 |
| R4-3 | Quarters on more levels: `quarter_pop_2` 1000, `quarter_pop_3` 3000 | 10.3, 15 |
| R4-4 | The sky identity test excludes this stage's tables | 27.1 |

### 28.1 Proposals material (for the lead to file; the design doc is not edited)

"Schema 35: site plans (P6-09)": nine tables (`structure_kit`, `structure_style`, `structure_digger`, `structure`, `structure_site`, `structure_level`, `structure_room`, `structure_link`, `structure_item`), written by the derivation stage `structures` after `creatures`; data kinds `structure_kit` (13 types) and `structure_style` (one per race), the optional field `digs` on creature, beast and monster definitions, tuning `derive.structures`, streams 181 to 184. For the design conversation: (1) design 6 lists `site_plan` and `plan_part` as the plans of settlements; site plans are the `structure*` tables (R-1); (2) design 7 "Dungeons" should say that the room graph, levels and the places of inhabitant, prize and goal are stored at world creation, and the runtime fits pieces (R-2); (3) design 7's "may come later" for underground realms in three dimensions is built here as levels over the P6-08c parts (10); (4) battlefields and graves have no plan; (5) a building on a town plot has no stored interior; (6) design 7 "Dungeons" should name the layout families (a building, a mine, a cavern, a crypt), the ruin of single rooms, major catacombs under large or old burial grounds, and ways dug by an occupant (Paul, 2026-12-22).

## 29. Points for the lead

Ruled on r1 (2026-12-22):

1. **Stage and table names** `structures`, `structure*`: accepted.
2. **`verify` out of `load`** from the start: accepted.
3. **Hash case** only if a witness is missing (27.5): accepted.
4. **`fallen_site_endings`**: the codes are confirmed (R-9); the mask 816 stands.
5. **Hooks**: a later hooks change may name the goal room; none here: accepted.
6. **Report position**: `[structures]` before `[sky]`: accepted.

New in r2, each with the reading the spec is written on:

7. **The shipped `digs` list** (13.1) is chosen from the kinds' names: `deep_crawler`, `ghoul`, `giant_spider`, `troll` and the three deep horrors. It is Q-P6-09-9; the loaders of three older data kinds gain one optional field.
8. **Burrows into a neighbour** (9.6 step 4) are limited to structures on one settlement plan, at most one per digger. Recommend as written; `burrow_cross` 0 switches them off without touching anything else.
9. **Catacomb thresholds**: the r2 estimates (`catacomb_tombs` 6, `catacomb_pop` 5000, `catacomb_years` 2500) gave a major catacomb in every world, 7 at the median and up to 14. Calibrated from SS14's census to 12, 15000 and 12000 (15).
10. **Built places have no yard buildings**: a seat or temple is one block with its keep or sanctuary rising behind; `yard` only bounds the ground it may take. Wings and outbuildings would be a later change to family 1.

## 30. Questions for Paul

Q-P6-09-1 to 8 were **decided by Paul on 2026-12-22**; the rows move to the decided section of `docs/questions-for-paul.md`, and the lead records them in `proposals.md`.

1. **Q-P6-09-1 How big is a dungeon?** Recommended: a level of 4 to 10 rooms, a dungeon of 5 to 30, rooms 4 to 12 m. **Decided, with a caveat:** "I think it depends a lot on what kind of dungeon it is. If this is a former dwarven mine it should have a mine-like structure maybe with levels and long corridors to get to the ores, versus a creatures cavern which would be very rough hewn spaces. A tower would be laid out like a building with rooms on each floor, a ruin of one would have some rooms broken down and falling apart or collapsed partly. Broadly the numbers are fine but maybe in the details it matters what kind of space it is to say what 30 rooms means." Built as the layout families of 7.0 (their table says what a room is in each), rough outlines (7.8) and the ruin of rooms (12.2, 12.3).
2. **Q-P6-09-2 How many levels at most?** Recommended: 4 for a dungeon; a hold 3 quarter and 3 delving levels with a mine up to 4 below; towers up to 6 storeys. **Decided:** "Agreed but with my caveats in 1." The caps stand; what a level holds follows its family (7.0).
3. **Q-P6-09-3 Quarters below each other.** Stack the galleries P6-08c laid on up to three levels by population. **Decided:** "Agreed".
4. **Q-P6-09-4 Buildings on town plots** have no stored interior; only what is a dungeon under a town is stored. **Decided:** "OK".
5. **Q-P6-09-5 Graves, battlefields, plain tombs.** Graves and battlefields get no plan; a tomb or barrow with nothing inside is one sealed chamber. **Decided, with a caveat:** "Agreed, unless this is meant to be a major catacomb which would have many levels or if some monster has dug out the space to connect spaces together?" Built as the major catacomb (9.3) and dug ways (9.6).
6. **Q-P6-09-6 The great dungeon.** Every world's richest dungeon is made larger than the rest. **Decided:** "OK".
7. **Q-P6-09-7 Living holds too.** **Decided:** "Agreed".
8. **Q-P6-09-8 How different are the peoples' places?** One set of rules; the peoples differ by scale, shape, way down and height. **Decided:** "Agreed".

Q-P6-09-9 to 11, decided by Paul (rows in the decided section of the questions file):

9. **Q-P6-09-9 Which creatures dig?** A digging tenant opens its own way into a sealed tomb or barrow and joins chambers that were built apart. As specified: ghouls, deep crawlers, giant spiders, trolls and the three horrors of the deep dig; dragons, giants, ogres, wyverns, bears, wolves, the restless dead and cults do not. Recommended: this list. **Decided:** "Agreed on both" (questions 9 and 10).
10. **Q-P6-09-10 How common is a major catacomb?** At least one in roughly half of all worlds, never more than six in one, with the thresholds set from the first census. **Decided:** "Agreed on both". Built with the calibrated thresholds of 15: twelve or more rulers' tombs, or two or more under a settlement of 15,000 people; measured in 77% and 82% of worlds, at most 5 in one (SS14).
11. **Q-P6-09-11 What makes a dungeon great: levels or prizes?** Put after calibration, where the great dungeon was a mine in 155 of 200 worlds. **Decided (2026-12-23):** "prizes are more important than size". Built as `great_rank` 1 (R4-1). With the same answers Paul said that several great dungeons are welcome, since the great matter (P6-09b) and smaller quest lines will use them (`great_count` 3, R4-2); that quarters should lie on more levels in dwarven holds and goblin warrens, since bigger underground areas add interest without the space problem of surface cities (R4-3); and that the overlapping dwarven halls (critic F3) are fixed at the phase close by the lighter fix, the aim being multi-level, interesting dwarven holds, which may need a 3D map for the player, as in Daggerfall Unity (31).

## 31. Open items

- Far ferry landings (R-10): no default world has a ferry; to P6-10 or the next change to ferries.
- Burrows between structures exist only on one settlement plan (R-14). A caster's tomb on the burial ground's cell is in its own frame and is not joined to the necropolis; neither are two wild places. Joining them needs a common frame for neighbouring structures.
- Structures under one town are not tested against one another: two of them may overlap on one floor height, and a burrow into a neighbour is tested against the two levels it joins only. Reported by the census if it occurs.
- A way-in burrow stores its mouth and its end; its course is the runtime's and is tested against nothing.
- Link points of a rough room lie on its rectangle, up to one corner cut from the outline (7.8).
- Built places are one block (29 item 10); a footprint is tested at five points, not at every metre as plots are, so a river band may cross a large one between them. Tighten if the review images show it.
- A wild structure's footprint test reads settlement footprints only; two wild structures on neighbouring cells may overlap at ground level (P6-04 keeps searched sites apart by the taken mask, history's sites not). Reported by the census if it occurs.
- Trails end at settlements, so most wild structures have no `road` (SS8); a derived path to each site would be a change to `routes`.
- A hold's plan rooms are bounding boxes of rotated parts and may overlap one another on level −1 (ST6 exempts them); they never wear (their ruin is the plan's decay).
- Members of a hold do not use their `dungeon.levels` (R-3).
- A sealed major catacomb with no dungeon row is levels of galleries behind a sealed door with nothing but its dead; whether the floor of P6-07b should favour it is P6-10's.
- `verify` reruns the generator's path, so only the reference's `check-world` is independent (as P6-08c audit A1); a slow entry running `check-world` on one world is suggested for the phase close.
- The targets of 26 are calibrated; the figures marked `validation` there are the validation review's. SS11's floor beyond the first great dungeon is measured, not guaranteed.
- The viewer part (23) and the 3D track's stage (24) are theirs.
- MSVC is proven only by CI.

**For P6-10, from the world critic** (`docs/reviews/p6-09-site-plans-world-critic.md`; F1 is closed by R3-1, F11 by dropping the target):

- **F3, the first:** in dwarven holds halls and gallery bands overlap on one level (every dwarven hold with galleries, 11 to 17 a world; the geometry is P6-08c's), so the rooms cannot be built as stored. Fixed at the phase close by the lighter fix (Paul, 2026-12-23): a gallery whose band crosses a hall drops a level, whatever the population. The aim is multi-level, interesting dwarven holds, which may need a 3D map for the player, as in Daggerfall Unity. Also: the great hall is the smallest hall of a large hold. **For the 3D track: do not build hold interiors until F3 is fixed.**
- F2: most goblin holds are a hall and four galleries on one level (80 to 90% store exactly five rooms). R4-3 lowered the quarter thresholds; still open: below-ground civic plots for the goblin kit.
- F4: a fallen hold shows no wear (12.3 never touches plan rooms): damage on halls and galleries, collapse on galleries off every item path.
- F5: every floor of a tower is the same four rooms, and only the book room has a role: a role per storey, fewer rooms above the ground floor.
- F6: mine levels repeat one herringbone and the workings are small: one larger stope per level, a drift that bends.
- F7: a temple confined to one cell (7.5's grounding) stays a two-room hut (seed 102 site 49).
- F8: undercrofts and outposts are grids: a corridor or yard in the undercroft; fewer, unequal rooms for the outpost.
- F9 (drawing): item discs are all alike and run out of their room: colour by kind, wrap the row.
- F10 (drawing): panels of a large structure use the whole structure's box: crop each to its level.
- F12 (accepted): barrows are one chamber and a third to a half of all structures; the structure count is not a count of dungeons.

**For P6-10, from the determinism audit** (`docs/reviews/p6-09-site-plans-audit.md`; A3 and A4 are corrected in this revision, A8 was fixed by R3-3, A10 is accepted):

- A1: a discarded trial build is undone by restoring the counters only; give the builder a constant world and a scratch counter object.
- A2: the chronicles are derived ahead of `hooks` in three places with separate field lists; one shared function, and store or refuse a non-shipped hooks tuning for `--until structures` (3). No sampled world has a kind-5 item.
- A5: key order of the inputs is a precondition that only the plan parts check.
- A6: the burrows between structures have no generated witness (hand grid `undercroft_dug_necropolis` only).
- A7: the end year comes from two places (as P6-05's A1).
- A9: reader cost (a second pre-pass in ST2, linear lookups in ST8, `structure_for` rerunning the pre-pass and the trials, `report` loading twice); not measured.

**Other, as built:**

- No golden world case has an unfit first candidate, a pass with no worthy candidate or a first great dungeon from the fallback (seed 102 at 1024 shows an unfit first candidate under `check-world` only); no reader case starts from a world with three great dungeons.
- No pixel test of R2-4's hold outlines or glyph size; the reference does not draw.
- L-17 has no witness in a generated world (hand grid `reserved_cell` only).
- The reference's `check-world` should skip SS11 when `floor_great` is 0 (one false line on `structures-deep`).
- The hooks golden's `stage_index 17` and the P6-07 hook world tests switched off since 0.54.0; the identity goldens of `-slow-rock`, `-slow-floor` and `worldgen-cli-tests-slow-other` that do not exclude later tables.
- The viewer's `--expect-great` check and the scan witness `great_dungeon` were not revisited for several great dungeons.

## Revision notes

- r1 (2026-12-22): first text.
- r2 (2026-12-22): Paul's answers to Q-P6-09-1 to 8 (30) and the lead's rulings on section 29. **Layout families** in place of one growth procedure: kit field `family`; built floors divided into rooms with one aligned stair (7.5), mines with a haulage way, drifts toward the richer ore and workings (7.6), caverns with irregular outlines and winding passages (7.4, 7.8), crypts with galleries, chambers and niches and a one-chamber plain form (7.7); the count and size table 7.0. **Ruin of rooms**: `structure_room.state`, lost storeys, collapse, cave-ins and damage, with the passable way to every item as an invariant and check ST11 (12.2, 12.3). **Major catacombs** (9.3, `structure.catacomb`). **Dug ways**: link kind 8 burrow, the optional data field `digs` and the table `structure_digger`, the kit fields `burrows` and `sealed_door`, burrows into a neighbour on one plan (9.6). Schema 35 now has nine tables; new columns `structure.family`, `storeys_lost`, `catacomb`, `structure_room.state`, `outline`, `structure_link.to_structure`, `to_room`; the kit has 30 fields (the r1 fields `rooms_min`, `rooms_max` are `count_*`; `span_*`, `sub_*`, `gap_min` are new), the tuning 39, the meta keys 50; stream 184 `derive.structures.rough`; level kind 11, room roles 15 to 17; checks ST10 to ST13 new and `verify` is ST14; report lines by family; drawing of outlines, room states and burrows; invariants 9 and 10; targets SS14 to SS17. R-9 states the confirmed `site.ending` codes. New questions Q-P6-09-9 and 10. Removed from r1: yard buildings and one-room storeys (7.5), fit rule (e).
- r3 (2026-12-23): as built, generator 0.59.0, schema 35, world report v18.
  - 9.5 rewritten as one rule: candidates, worthy, the order by `great_rank`, fit and `great_min`, the first great dungeon with its two passes and fallback, up to `great_count` great dungeons, trials undone (R2-1, R3-1, R3-2, R4-1, R4-2).
  - 9.3: burials on every level of a major catacomb (R2-2). 7.8: outline cuts bounded by the shorter side (R2-3). 10.3 and 15: `quarter_pop_2` 1000, `quarter_pop_3` 3000 (R4-3).
  - 13 and 15: calibrated values (necropolis kit; `catacomb_*`, `entry_search`); the tuning has 42 fields ending `great_add`, `great_min`, `great_rank`, `great_count`; 53 meta keys (17.3; audit A3); the empty world is 98 pages.
  - New 6.3 (the entrance link's levels, L-2); 10.2 (unserved plots, L-3, L-4, L-6); 7.5 (L-17); 12.4 (L-5); 3 (chronicles before hooks).
  - 16: the 4093-rooms check is unreachable and not built (audit A4).
  - 18: the seams and drawing API as built (L-7, L-9 to L-12). 19: ST0, ST2, ST3, ST8, ST13 as built (L-19, L-20, L-21, L-27).
  - 21: the `great` line. 22: plan outlines, the default scale, `--scale` 1 to 32, item glyphs, exit 3 for any missing level (R2-4, L-13).
  - 26: targets restated (`ground_relaxed` 5%, the crypt median, the neighbour-burrow target dropped) with a "Measured" column.
  - 28: readings R-15 to R-18 and the table of rulings. 30: Q-P6-09-9 to 11 decided. 31: open items for P6-10 (critic F2 to F10 and F12, F3 first; audit advisories) and the 3D track.
