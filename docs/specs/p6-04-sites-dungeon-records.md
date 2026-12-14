# P6-04 Sites and dungeon records

Status: **r2, 2026-12-13, with the lead's ruling L-S1 (27).** The second derivation stage of phase P6 (`p6-00-derivation-polish-overview.md` 3.1 row "P6-04 Sites and dungeon records", 5.1 to 5.8, 6 row P6-04, 8 X6, 9 "Buried artifacts' place" and "`event.site_id`"). Baseline: generator **0.45.0** (P6-03), schema 22, world report v4, history report v23, 148 event kinds, 162 streams. This stage is generator **0.46.0**, schema **23** (four new tables, `derived_site`, `site_layout`, `dungeon` and `event_site`; five site kind codes 11 to 15 in `derived_site`), world report **v5**, history report v23 unchanged, 148 event kinds, **164** streams. It changes no history byte and no history code (overview 5.2, ruling L-S1): every table that exists at 0.45.0 but `meta`, `site` and `road` included, is identical to 0.45.0.

Read: design 5 ("From history to play": points of interest, dungeons, quest hooks), 6 (`site`, `event.site_id`, "Coordinates are integer world-map cells. Sub-cell placement is derived at runtime from `layout_seed`"), 7 ("Land marked by history": battlefields; "Dungeons": origin type selects kit, inhabitants and loot), 9 (spellbooks in tombs of known casters); P6-00 whole; P6-03 r2 (2, 3, 13, 14, 16 to 20, 23, 24; `RoadIndex`, `octile5`, the stage pattern); P6-02 r3 9.7 (the battle values `landing` and `gate`); P5-02 11.2 (`monster`, `site`); P5-06 6.9 and 9.1 (`figure`, deaths); P5-07 (mines, depth by `delving_deepened`, seals); P5-08 9 (sanctums); P5-11 9 and M2 (`artifact_holding`, burial); FA-04 (the battle, its pass and its war); P4-04 5 and 6 (glyphs and drawing order); P3-02 4.1 (`draw`, `pick`, `weighted`); P1-07 3 (`height_mm`).

## 0. Contents

Part 1 rules (1 to 9), Part 2 data (10, 11), Part 3 schema, reader and checks (12 to 14), Part 4 report and drawing (15 to 18), Part 5 targets and tests (19 to 24), Part 6 deferred, readings, proposals, questions (25 to 30).

# Part 1. Rules

## 1. Purpose

History records where battles were fought by region only, records that rulers and casters died but not where they lie, records that an artifact was "laid in the grave" of a figure but gives the grave no place, and records ruined settlements but no site for the ruin. It also records lairs, mines and sanctums but says nothing of what the player would find inside. This stage, the pipeline stage **`sites`**, derives from the frozen record:

1. **Derived sites** (rows of the new table `derived_site`, kinds 11 to 15, with ids that continue after history's `site` ids): a **battlefield** for every battle, a **barrow** for the fallen of every great battle and of every battle a recorded figure fell in, a **tomb** for every ruler and caster who died at home, a **grave** for every figure buried with an artifact who has no tomb or barrow, and a **ruin** for every ruined settlement. Each has a cell inside its region, on dry ground.
2. **`site_layout`**: a `layout_seed` for every site, history's and derived, in a table of its own: a keyed hash of the world seed and the site id, from which the runtime derives sub-cell placement, rooms and clutter (design 6, 7).
3. **`event_site`**: the join of events and the derived sites (design 6's `event.site_id`, kept out of `event` so that history stays byte-identical; overview R2).
4. **`dungeon`**: one record for every site with an interior: its origin type (tomb, mine, fallen fortress, cult sanctum, lair; design 5), its inhabitant at the end of history (a living monster, a horror awake or sealed, a cult, none), its goal (an artifact, a hoard, a book, a seal, none) and its number of levels.

No draw changes any history row, no history table gains a row or a column, and nothing here is an event. `SiteIndex` (13) presents `site` and `derived_site` as one list of sites, so no consumer needs to know there are two tables.

### 1.1 Scope and non-goals

| In P6-04 | Not here | Where |
| --- | --- | --- |
| the cell of each derived site | footprints, rooms, corridors, levels' geometry | P6-09 site plans (lairs and tombs: entrance and footprint); dungeon geometry is the runtime's, from `layout_seed` |
| the number of levels of a dungeon | its room graph, locks, keys, loot tables | runtime (design 7 "Dungeons") |
| a battlefield's cell | its extent, grave mounds, earthworks on the ground | P6-05 land marks (reads the battlefield cell) |
| a caster's tomb | the spellbooks found there | P6-06 (reads tombs) |
| the grave of a buried artifact, a sealed horror under a mine, a cult in its sanctum | the hooks that send a player there | P6-07 quest hooks |
| ruins as sites | a ruin's plan and decay | P6-08 settlement plans |
| | names for derived sites (Q-P6-04-1) | runtime text from records |
| | ruined bridges on abandoned roads (Paul, 2026-12-12) | no record needed: `RoadIndex::old_roads` and `crossing` already say where an old road crossed water; the 3D track's road stage and P6-05 |

Paul on roads in rough ground (jogs and switchbacks are wanted character) binds nothing here; this stage reads roads and never changes them.

## 2. Terms and inputs

- N the map size; cell (x, y) has index i = y × N + x, y southward. `octile5(dx, dy)` = 5 max(|dx|, |dy|) + 2 min(|dx|, |dy|) (P6-03 9.5). For a cell c and an anchor A, **D(c)** = `octile5(c.x − A.x, c.y − A.y)`; cheb the Chebyshev distance.
- Layers read: `water` (0 dry, 1 river, 2 lake, 3 ocean), `walk_area` (u16), `region` (u16), `elevation` (i16). **Dry** means `water` = 0. A **beach cell** is a dry cell with an ocean cell among its 8 neighbours. h(c) = `height_mm(e(c))` (P1-07 3.2); never raw stored units.
- History tables read (as committed by the pipeline in the same run, reading S-R9): `region` (`seed_x`, `seed_y`, bounds), `pass` (`col_x`, `col_y`, `path` decoded as P1-01 9.1), `event`, `event_participant`, `event_cause`, `event_value` (roles and values found by name through the event catalogue), `settlement`, `site`, `figure`, `monster`, `monster_kind`, `artifact_holding`, `book`, `faction`. From P6-03: the `road` rows through `RoadIndex` (`in_force`, `at_cell`, `row`).
- E is the history's end year. Settlement s **stands** in year Y when `founded_year` ≤ Y and (`ruined_year` NULL or Y < `ruined_year`).
- A **battle** is an event of kind 22 `battle`, 23 `battle_at_pass`, 71 `allied_battle` or 85 `battle_led` (FA-04 2). Its **pass** p is 23's value `pass`, or the value `pass` of 71 or 85 when non-zero, else 0 (a `pass` row id). Its **dead** D_b = value `winner_dead` + value `loser_dead`. Its `landing` and `gate` values read 0 when absent (P6-02 L-R8). Its **winner** and **loser** are the participants of those roles.
- The **battle of an 86** (`fell_in_battle`) is its smallest cause that is a battle; 0 when it cites none.
- A monster m is **alive at E** when `monster.status` is 1 (awake) or 2 (asleep). Its **horror** flag: `monster_kind.wake` of its kind is 3 (deep). Its **seal state**: let e be the event of largest id among the events of kinds 94 to 99 that name m in the role `monster`; m is **sealed** when e exists and is of kind 95 `deep_sealed` or 99 `warren_sealed`; e is then **m's seal**.
- A mine's **depth** = the largest value `depth` of the events of kind 93 `delving_deepened` whose `site` is the mine, 0 when none (P5-07).
- A caster's **tower**: the `site` participant of the event of largest id of kind 90 `tower_founded` or 109 `tower_taken_up` that names the figure as `figure` and has year ≤ its `died`; none when there is no such event.
- `div` is floor division of non-negative values; every product of two non-constant terms is a `checked_mul`; sums of weights are formed with overflow checks (`weighted`, P3-02 4.1).

## 3. Place in the pipeline

- A pipeline stage named **`sites`**, after `routes`, the last of ten, listed in `meta.stages`. `generate --until routes` skips it; `--until sites` is the full run. It runs only when `history` and `routes` ran in the same run (no resume path into `sites`; P6-03 audit D2 carried). A world generated with `--until routes` or an earlier stage has the four tables of 12.1 empty (no `derived_site`, `site_layout`, `dungeon` or `event_site` row); its `site` table is history's, as at 0.45.0.
- Code: `worldgen/src/derive/` (`sites.cpp` the stage and the order, `sites_place.cpp` anchors and placement, `sites_dungeon.cpp` the dungeon rules and resting places, `site_checks.cpp` the reader checks, `sites_internal.hpp`); public `worldgen/derive/sites.hpp` and `worldgen/stages/sites.hpp`; the reader `worldgen/inspect/site_index.hpp` (`src/inspect/site_index.cpp`), the report `src/inspect/sites_report.cpp`, the drawing `src/inspect/sites_draw.cpp`. Tuning: the fixed-id tuning kind `derive` (P6-03 3), id **`sites`**, file `game/data/derive/sites.toml` (10), entering `content_hash`.
- It writes the `derived_site`, `site_layout`, `dungeon` and `event_site` rows, its `meta.stages` entry and two meta keys (12.4), on one thread, in the orders of 5 and 12.1. It never writes, updates or deletes a row of `site` or of any other table that exists at 0.45.0 but `meta`. No history code changes.

## 4. `layout_seed`

```
K_L = stream_key(seed, "derive.sites.layout")                      stream 164
layout_seed(id) = as_i64( draw(K_L, 0, id, 0, 0) )                 draw: P3-02 4.1 (TAG_HIST)
as_i64(u) = u            when u < 2^63
          = u - 2^64     otherwise (two's complement, the SQLite INTEGER)
```

The value depends only on the world seed and the site id. **Every** site has one row (`site`, `layout_seed`) in table `site_layout`: the stage `sites` writes it, after the `derived_site` rows, for every id of `site` and of `derived_site`, ascending id (history's ids first, then the derived ones). History computes nothing and `site` gains no column (ruling L-S1). The runtime keys every sub-cell decision of a site from this value, read through `SiteIndex`.

## 5. Derived sites: which, and in what order

### 5.1 The five kinds

| Kind | Name | One for each | Key | `origin_event`, `origin_year` | `settlement` | `founder_civ` |
| --- | --- | --- | --- | --- | --- | --- |
| 11 | battlefield | battle b | 0 | b, its year | 0 | b's winner |
| 12 | barrow | battle b with D_b ≥ `barrow_min_dead`, or that is the battle of some 86 | 0 | b, its year | 0 | b's winner |
| 13 | tomb | figure f that **died at home** (below) | f | f's `death_event`, `died` | ruler: f's `death_settlement`; caster: the tower's `settlement` | f's `civ` |
| 14 | grave | figure f named as `figure` by an event of kind 116 `artifact_buried`, with no tomb (kind 13) and not resting in a barrow (7.1 rule 2) | f | the smallest such 116 of f, its year | 0 | that 116's `civilization` |
| 15 | ruin | settlement s with `ruined_year` not NULL | s | s's `ruin_event`, `ruined_year` | s | s's `owner_civ` |

**Died at home** (reading S-R5): (a) a **ruler**: `role` 1, `status` 3 (died, of age or at a crisis; never in exile, P5-06 6.9), `death_settlement` > 0; or (b) a **caster**: `role` 5, `status` 3, with a tower (2). Generals, heroes, champions and the rest get no tomb (Q-P6-04-3).

A `derived_site` row holds `id`, `kind`, `region`, `x`, `y`, `settlement`, `founder_civ`, `origin_year`, `origin_event` (12.1). It has no `name` (Q-P6-04-1), `monster`, `ended_year`, `ending_event` or `ending` column, since for every derived site they would always be "", 0, NULL, 0 and 0: a derived site never ends (S-R12). `SiteIndex` presents those values for it. `region`, `x`, `y` come from 6 (kind 15: s's `region`, `x`, `y`).

### 5.2 Order and ids

The derived rows are the **intents** of 5.1 sorted ascending by (`origin_event`, `kind`, key), with ids from H + 1 upward in that order, H the largest `site.id` of the world (0 when `site` is empty), so one id names one site across `site` and `derived_site`; the kind codes 11 to 15 share one code space with `site.kind` (1 to 10). They are placed (6) and inserted into `derived_site` in id order. A battlefield precedes its barrow (kind 11 < 12; the barrow is anchored on it). Several ruins of one ruin event are ordered by settlement id.

## 6. Placement

### 6.1 The taken mask and the settlement gap

Before the first intent: **taken** holds the cell of every `site` row (history's sites) and of every `settlement` row (standing or not). **Near** holds every cell within Chebyshev distance `settlement_gap_cells` − 1 of a settlement cell (empty when the field is 0). After each derived row is placed, its cell joins taken. A ruin (kind 15) takes its settlement's cell with no search (the cell is already taken).

### 6.2 The search

`place(kind, key, R, A, rmin, rmax, weight, level0_extra)` returns a cell and the level that found it. K_P = `stream_key(seed, "derive.sites.place")` (stream 163).

**Level 0.** Candidates: the cells c with cheb(c, A) ≤ rmax, inside the map, in ascending cell index, such that region(c) = R, c is dry, c is not taken and not near, 5 rmin ≤ D(c) ≤ 5 rmax, `walk_area`(c) > 0 (except where 6.3 drops it), and `level0_extra`(c) (6.3: a beach for a landing). With W = 5 rmax + 1:

```
w(c) = (W - D(c)) * f(c)                                   f by kind (6.3), every w >= 1000
pick = weighted( draw(K_P, kind, key, 0, 0), [w(c) for c in candidates] )
```

**Level 1** (no candidate at level 0). rmin' = 0, rmax' = rmax × `fallback_factor`; the same conditions without `walk_area` and without `level0_extra`; W' = 5 rmax' + 1, w with W' and the same f; the draw `draw(K_P, kind, key, 0, 1)`.

**Level 2** (none at level 1). No draw: among the cells of R (the region's bounds) that are dry, not taken and not near, the one with the smallest (D(c), index).

**Level 3** (none at level 2). No draw: among the dry cells of R, taken or near allowed, the smallest (D(c), index). None: fatal `sites: region <R> has no dry cell`.

A row placed at level 1, 2 or 3 is counted in meta `sites.fallbacks` (12.4).

**Bound of the weights.** rmax' ≤ 128 × 4 = 512, so W' ≤ 2561, f ≤ 20000: w < 5.2 × 10^7; at most 1025² candidates: Σ w < 5.5 × 10^13 < 2^63.

### 6.3 Anchors, rings and weights by kind

**beside(c, Y)**: some cell within Chebyshev distance 1 of c is a cell of a `road` row of kind 1 or 2 in force in year Y (P6-03 10: `built_year` ≤ Y and (`ended_year` NULL or Y < `ended_year`)).

| Kind | R | A (first that applies) | rmin, rmax | walk_area at level 0 | f(c) |
| --- | --- | --- | --- | --- | --- |
| 11 battlefield, **pass battle** (p > 0) | b's region | (`col_x`, `col_y`) of pass p when region(col) = R; else the first cell of p's decoded `path`, in path order, with region R; else the default anchor | 0, `pass_field_cells` | not required | 1000 |
| 11, **over a built way** (`gate` ≥ 1) | b's region | let r be the `road` row whose `built_event` is the smallest cause of b of kind 142: the first chain position i ≥ 1 with region(c[i]) = R and region(c[i − 1]) ≠ R, else the first position with region R; else (no such cause, row or cell) the default anchor | 0, `field_max_cells` | required | `road_permille` if beside(c, Y_b), else 1000 |
| 11, **landing** (`landing` = 1) | b's region | the default anchor; `level0_extra`(c) = c is a beach cell | `field_min_cells`, `field_max_cells` | required | as above |
| 11, other battles | b's region | the default anchor | `field_min_cells`, `field_max_cells` | required | as above |
| 12 barrow | b's region | the cell of b's battlefield | 1, `barrow_max_cells` | required | 2000 if h(c) ≥ h(A), else 1000 (a mound on the rise) |
| 13 tomb, ruler | region of f's `death_settlement` | that settlement's cell | `tomb_min_cells`, `tomb_max_cells` | required | `road_permille` if beside(c, `died`), else 1000 (tombs line the roads) |
| 13 tomb, caster | the tower's `region` | the tower's cell | 1, `caster_tomb_max_cells` | required | as the ruler's |
| 14 grave | (below) | (below) | 1, `grave_max_cells` | required | 1000 |

The rows are tested in order: pass, then built way, then landing (P6-02: a battle at a pass is never over a built way, and a landing never is).

**Default anchor** of a battle b of year Y in region R (reading S-R4): the cell of the settlement s of R that stands in Y with the smallest (`founded_year`, id) (the oldest town of the region, the usual goal of a campaign); when none stands, the region's seed cell (`seed_x`, `seed_y`).

**Grave** of figure f, with e its first 116 and H_e the `artifact_holding` row whose `event` is e (state 5; the smallest artifact id when several): when f's `status` is 5 (slain by a monster), m the `monster` of f's `death_event` (an 89), L = m's `lair_site`, and L's `region` = f's `death_region`: R = that region, A = L's cell. Otherwise R = H_e's `region`, A = (H_e's `x`, `y`) (history's place for the burial: the death settlement's cell, else the region's seed cell, P5-11 9).

### 6.4 Worked example

Battlefield with `field_min_cells` 3, `field_max_cells` 24, `road_permille` 3000: W = 121. A candidate at (dx, dy) = (12, 5) from A: D = 60 + 10 = 70, w = 51 × 1000 = 51000, or 153000 when beside a road in force. A cell at (2, 1): D = 12 < 15, not a candidate (inside the walls). With `fallback_factor` 2 at level 1: W' = 241, rmin' 0.

## 7. Resting places and `event_site`

### 7.1 rest(f)

For a figure f, the **resting place** rest(f) is the first that exists:

1. the tomb (kind 13) whose `origin_event` is f's `death_event`;
2. when f's `status` is 4 (fell in battle): the barrow of the battle of f's `death_event` (it exists by 5.1 whenever that battle is not 0);
3. the grave (kind 14) of f;

else 0. A buried artifact lies at rest(f) of the figure that holds it (holding state 5): this is the place overview item 43 asks for; `artifact_holding` is unchanged (reading S-R6).

### 7.2 Rows of `event_site`

| `link` | Name | Rows |
| --- | --- | --- |
| 1 | origin | (`origin_event`, s) for every derived site s |
| 2 | resting | (f's `death_event`, rest(f)) for every figure f with rest(f) a barrow or a grave (a tomb's death event is already its origin) |
| 3 | laid | (e, rest(f)) for every event e of kind 116 naming figure f with rest(f) ≠ 0, unless (e, rest(f)) is already a row |

Rows in ascending (`event`, `site`); (`event`, `site`) is unique (a 116 that is a grave's origin has link 1 only; an 86 is never an origin). History's own sites already have their events as `site` participants; `event_site` does not repeat them (reading S-R3).

## 8. Dungeons

### 8.1 Which sites, and their origin

One row for each site of the table below, ascending `site`. History's sites (ids of `site`) and derived ones (ids of `derived_site`) alike; graves, battlefields and the other history kinds have none (reading S-R8).

| Site | Origin |
| --- | --- |
| kind 13 tomb, kind 12 barrow | 1 tomb |
| kind 3 mine | 2 mine |
| kind 1 lair with `settlement` > 0 (a monster in a ruin: overrun, a hold lost, undead risen in a ruin) | 3 fallen fortress |
| kind 15 ruin of a settlement with `kind` ≥ 3 (town, city, fortress) and no kind-1 site with that `settlement` | 3 fallen fortress |
| kind 7 sanctum (also a refuge, FA-02) | 4 cult sanctum |
| kind 1 lair with `settlement` = 0 | 5 lair |

### 8.2 Inhabitant at E

Codes: `inhabitant_type` 0 none, 1 monster, 2 horror awake, 3 horror sealed, 4 cult; `inhabitant` the monster id (1 to 3), the faction id (4), 0 for none.

| Site | Rule |
| --- | --- |
| kind 1 lair L | m = the smallest monster id with `lair_site` = L and alive at E; none: 0. Else 3 when m is sealed and m's seal names L as `lair`; else 2 when m is a horror; else 1 |
| kind 3 mine M | the event e of largest id of kind 95 with `site` M or kind 94 with `site` M; m its `monster`: when m is alive at E and e is m's last event of kinds 94 to 99, 3 for a 95 and 2 for a 94; else 0 |
| kind 7 sanctum | the `faction` of its `origin_event` (a 108 or a 131), when that faction's `status` is 1 or 2: 4; else 0 |
| kind 12, 13, 15 | 0 |

### 8.3 Goal

Codes: `goal_type` 0 none, 1 artifact, 2 hoard (the monster id), 3 book, 4 seal (the event id of the seal). The first that applies:

1. **artifact**: the smallest artifact id whose open holding (`to_year` NULL) is (state 6 or 4) with `site` = this site; or state 4 with `holder_type` 4 and `holder` = this site's `settlement` (kinds 1 and 15 with `settlement` > 0); or state 3 with `holder` = the inhabitant (types 1 to 3); or state 5 with rest(`holder`) = this site.
2. **seal**: inhabitant type 3: its monster's seal (kind 1) or the 95 of 8.2 (kind 3).
3. **book**: a caster's tomb: the largest `book` id with `author` = f.
4. **hoard**: kinds 1 and 3: the inhabitant monster, or for a lair L with no inhabitant `site.monster` of L when that monster's `status` is 4 (died of age); in either case only when its `hoard` > 0.
5. none: 0, 0.

### 8.4 Levels

| Origin and site | `levels` |
| --- | --- |
| tomb: kind 13 | 2 |
| tomb: kind 12 | 1 + [D_b ≥ 2 × `barrow_min_dead`] |
| mine | 1 + depth (1 to 4) |
| fallen fortress | 1 + [the ruined settlement's `kind` ≥ 4] + [inhabitant ≠ 0] (kind 1: its `settlement`'s kind) |
| cult sanctum | 1 + [inhabitant ≠ 0] |
| lair | 1 + 2 × [inhabitant type 2 or 3] |

[x] is 1 when x holds, else 0. `LEVELS_MAX` = 4 (a constant). No draw: the runtime varies the rest by `layout_seed` (reading S-R13).

## 9. Row values summary

Every `derived_site` row: 5.1 and 6; every `site_layout` row: 4; every `dungeon` row: 8; every `event_site` row: 7.2. Inhabitant and goal are the state at E only (S-R13); a reader wanting "who held it in year Y" reads history.

# Part 2. Data

## 10. Tuning `derive.sites` (fixed id `sites` of the kind `derive`; `game/data/derive/sites.toml`)

Fields in this order, all required. `SitesTuning{}` equals the shipped file. The id is required in every data root that has the kind `derive` (the test roots `geo`, `geo-small` and `worldgen/tests/data/routes` gain the shipped file; `worldgen/tests/data/sites` the fixture values of 23.4).

| Field | Type | Shipped | Meaning |
| --- | --- | --- | --- |
| `field_min_cells` | int(0, 64) | 3 | a battlefield's least distance from its default anchor (outside the walls) |
| `field_max_cells` | int(1, 128) | 24 | its greatest (384 m) |
| `pass_field_cells` | int(1, 64) | 6 | a pass battle's greatest distance from its col |
| `road_permille` | int(1000, 20000) | 3000 | weight factor of a battlefield or tomb cell beside a road in force |
| `barrow_min_dead` | int(1, 1000000) | 400 (interim; 21.3) | the dead of a battle that raise a barrow |
| `barrow_max_cells` | int(1, 32) | 4 | a barrow's greatest distance from its battlefield |
| `tomb_min_cells` | int(0, 64) | 4 | a ruler's tomb's least distance from the capital |
| `tomb_max_cells` | int(1, 128) | 16 | its greatest (256 m) |
| `caster_tomb_max_cells` | int(1, 64) | 6 | a caster's tomb's greatest distance from the tower |
| `grave_max_cells` | int(1, 64) | 8 | a grave's greatest distance from its anchor |
| `settlement_gap_cells` | int(0, 16) | 2 | no searched site within Chebyshev distance gap − 1 of a settlement cell |
| `fallback_factor` | int(1, 4) | 2 | level 1's widening of rmax |

Bounds give the loader's form `'derive.sites.<field>' is <v>; expected an integer from <lo> to <hi>`. Data check `sites_rings`: `field_min_cells <a> is above field_max_cells <b>`; `tomb_min_cells <a> is above tomb_max_cells <b>` (in that order).

## 11. Streams

| # | Stream | draw(key, w0, a, b, k) | Section |
| --- | --- | --- | --- |
| 163 | `derive.sites.place` | (kind 11 to 14, key, 0, level 0 or 1); key = the battle id (11, 12) or the figure id (13, 14) | 6.2 |
| 164 | `derive.sites.layout` | (0, site id, 0, 0) | 4 |

Appended after the 162nd (overview 5.1). No other draw: anchors, levels 2 and 3, resting places, dungeons and links are decided by integers alone.

# Part 3. Schema, reader and checks

## 12. Schema 23

### 12.1 DDL (hard rule 7)

`site` and every other table of schema 22 are unchanged (ruling L-S1). Four tables are executed after `road`, in this order:

```sql
CREATE TABLE derived_site (id INTEGER PRIMARY KEY, kind INTEGER NOT NULL, region INTEGER NOT NULL, x INTEGER NOT NULL, y INTEGER NOT NULL, settlement INTEGER NOT NULL, founder_civ INTEGER NOT NULL, origin_year INTEGER NOT NULL, origin_event INTEGER NOT NULL) STRICT
CREATE TABLE site_layout (site INTEGER PRIMARY KEY, layout_seed INTEGER NOT NULL) STRICT
CREATE TABLE dungeon (site INTEGER PRIMARY KEY, origin INTEGER NOT NULL, inhabitant_type INTEGER NOT NULL, inhabitant INTEGER NOT NULL, goal_type INTEGER NOT NULL, goal INTEGER NOT NULL, levels INTEGER NOT NULL) STRICT
CREATE TABLE event_site (event INTEGER NOT NULL, site INTEGER NOT NULL, link INTEGER NOT NULL, PRIMARY KEY (event, site)) STRICT, WITHOUT ROWID
```

(`DDL_DERIVED_SITE`, `DDL_SITE_LAYOUT`, `DDL_DUNGEON`, `DDL_EVENT_SITE`.) `derived_site` takes the columns of `site` that a derived row fills, in `site`'s order and types; it drops `name`, `monster`, `ended_year`, `ending_event` and `ending` (always "", 0, NULL, 0, 0 for a derived site, 5.1). Its ids are above every `site.id` (5.2). **Site references:** `site_layout.site`, `dungeon.site` and `event_site.site` each name an id of either `site` or `derived_site`; since the two id ranges are disjoint, an id is in exactly one of them (checks S1, D1, E1). Rows: `derived_site` ascending `id`; `site_layout` ascending `site`, one row for every id of `site` and of `derived_site`; `dungeon` ascending `site`; `event_site` ascending (`event`, `site`). The tables are created in every world, empty unless `sites` ran. The empty world is expected to grow from 56 to 60 pages; validation records the measured count in `schema.md`. `SCHEMA_VERSION`, `PRAGMA user_version` and `meta.schema_version` are **23**; readers refuse 22 (`world schema version 22, this build reads 23`).

### 12.2 Codes

- `derived_site.kind` 11 battlefield, 12 barrow, 13 tomb, 14 grave, 15 ruin, in the one site kind code space shared with `site.kind` 1 to 10 (the overview's "from 10" is 11 since P6-02 took 10; next free 16, for either table). `site.ending` unchanged (next free 10).
- `dungeon.origin` 1 tomb, 2 mine, 3 fallen fortress, 4 cult sanctum, 5 lair; `inhabitant_type` 0 to 4 (8.2); `goal_type` 0 to 4 (8.3); `levels` 1 to 4.
- `event_site.link` 1 origin, 2 resting, 3 laid.

### 12.3 History readers (unchanged)

The digest reader, `HistoryView::load`, the history report (v23, its `[sites]` block and stats), the timeline, the browser and `MarkerIndex`'s reading of `site` are unchanged: `site` is as at 0.45.0, and none of them reads `derived_site`, `site_layout`, `dungeon` or `event_site`. Derived sites, layout seeds, dungeons and links are read through `SiteIndex` only.

### 12.4 Meta keys

Written by `sites` through `StageContext::set_meta_integer`, canonical decimal, with the other keys in key order:

| Key | Value | Read by |
| --- | --- | --- |
| `sites.barrow_min_dead` | the run's `barrow_min_dead` | S6, 8.4 in the reader; missing or not canonical in a world that ran `sites` = `meta_value_invalid` |
| `sites.fallbacks` | derived rows placed at level 1 to 3 | report v5; as above |

### 12.5 Library functions (`worldgen/derive/sites.hpp`, pure)

`layout_seed(seed, id)`, `battle_anchor`, `place_site`, `resting_place`, `dungeon_of`, `sites_tuning_from`, `site_tables_problem`; constants `SITE_KIND_BATTLEFIELD` 11 … `SITE_KIND_RUIN` 15, `ORIGIN_*`, `INHABITANT_*`, `GOAL_*`, `LINK_*`, `LEVELS_MAX` 4, and the meta keys.

## 13. `SiteIndex` (`worldgen/inspect/site_index.hpp`)

```cpp
struct SiteRow { std::int64_t id; std::string name; int kind; std::int64_t region, x, y, settlement, founder_civ, monster,
                 origin_year, origin_event; std::optional<std::int64_t> ended_year; std::int64_t ending_event; int ending;
                 std::int64_t layout_seed; };
struct DungeonRow { std::int64_t site; int origin, inhabitant_type; std::int64_t inhabitant; int goal_type; std::int64_t goal; int levels; };
struct EventSiteRow { std::int64_t event, site; int link; };
class SiteIndex {
public:
    static db::Result<SiteIndex> load(const db::WorldReader& world, const history::LoadedHistory* history);
    static SiteIndex from_rows(std::vector<SiteRow>, std::vector<DungeonRow>, std::vector<EventSiteRow>, std::int32_t n);  // test seam
    const std::vector<SiteRow>& rows() const;          // every site of `site` and `derived_site`, ascending id
    bool has_layouts() const;                          // site_layout has rows (sites ran)
    const SiteRow* row(std::int64_t id) const;
    std::vector<std::int64_t> derived(std::int64_t year) const;   // kinds 11 to 14 with origin_year <= year, ascending id
    std::vector<std::int64_t> at_cell(std::int32_t cell) const;
    const DungeonRow* dungeon(std::int64_t site) const;
    std::vector<EventSiteRow> of_event(std::int64_t event) const;
    std::vector<EventSiteRow> of_site(std::int64_t site) const;
    std::int64_t battlefield_of(std::int64_t battle) const;      // 0 none
    std::int64_t resting_place(std::int64_t figure) const;       // 7.1, 0 none
};
std::string_view site_kind_word(int kind);          // 11 "battlefield" ... 15 "ruin"; history kinds as their words
std::string_view dungeon_origin_word(int origin);   // "tomb", "mine", "fallen fortress", "cult sanctum", "lair"
std::string_view inhabitant_word(int type);         // "", "monster", "horror awake", "horror sealed", "cult"
std::string_view goal_word(int type);               // "", "artifact", "hoard", "book", "seal"
```

`SiteIndex` presents the two tables as one list (ruling L-S1): a `SiteRow` of a `site` row carries that row's columns; a `SiteRow` of a `derived_site` row carries its columns and `name` "", `monster` 0, `ended_year` none, `ending_event` 0, `ending` 0; `layout_seed` comes from `site_layout` (0 for every row, and `has_layouts()` false, in a world without `sites`). `from_rows` takes merged `SiteRow`s; no caller (the viewer, the markers, the 3D track, later stages) names either table. `load` reads `site`, `derived_site`, `site_layout`, `dungeon`, `event_site`, the meta keys of 12.4, the layers `water` and `region`, and through `history` the tables of 2; it runs `site_tables_problem` and returns its first error. `history` may be null only when no derived row, dungeon or link exists. Indexes are sorted vectors; no unordered container. Every consumer (world report, `render`, the viewer, the 3D track, P6-05 to P6-07) loads through it.

## 14. Reader checks (`site_tables_problem`, `worldgen/src/derive/site_checks.cpp`)

In this order; the first failure is returned. Prefix `derived_site: `, `site_layout: `, `dungeon: ` or `event_site: ` as named. The checks recompute every value of 5 to 8 except the cell of a searched site (whose distance rules are invariant 4's). `site` itself is the history readers' to check (12.3); these checks only read it.

| # | Check | Message |
| --- | --- | --- |
| S1 | `derived_site` ids: contiguous from H + 1 (H the largest `site.id`, 0 when none), so none is an id of `site`; `kind` in 11 to 15 | `derived_site: s<id> is out of place` |
| S2 | `site_layout`: ascending `site`, exactly one row for each id of `site` and of `derived_site` (an id in exactly one of the two tables) and no other | `site_layout: rows disagree at s<id>` |
| S3 | every `site_layout` row: `layout_seed` = `layout_seed(seed, site)` | `site_layout: s<id> has a bad layout seed` |
| S4 | `derived_site` rows: (x, y) inside the map; region(x, y) = `region`; dry (kind 15: (x, y), `region` = its settlement's) | `derived_site: s<id> has a bad place` |
| S5 | `derived_site` rows: `origin_event`, `origin_year`, `settlement`, `founder_civ` as 5.1 for the kind | `derived_site: s<id> does not fit e<event>` |
| S6 | coverage: one battlefield per battle; one barrow per battle that qualifies (with `sites.barrow_min_dead`) and none for another; one tomb per figure that died at home; one grave per figure that qualifies; one ruin per ruined settlement | `derived_site: <battle e<id>|figure f<id>|settlement t<id>> has <n> sites of kind <k>` |
| S7 | `derived_site` rows ascending by (`origin_event`, `kind`, key) | `derived_site: rows out of order at s<id>` |
| D1 | `dungeon` ascending `site`; each `site` an id of exactly one of `site` and `derived_site`; exactly the sites of 8.1 have a row; `origin` as 8.1 | `dungeon: s<site> does not fit its site` |
| D2 | `inhabitant_type`, `inhabitant` as 8.2 | `dungeon: s<site> has a bad inhabitant` |
| D3 | `goal_type`, `goal` as 8.3 | `dungeon: s<site> has a bad goal` |
| D4 | `levels` as 8.4 | `dungeon: s<site> has bad levels` |
| E1 | `event_site` ascending (`event`, `site`), no duplicate; each `site` an id of exactly one of `site` and `derived_site`; exactly the rows of 7.2 with their `link` | `event_site: rows disagree at e<event> s<site>` |

A world without `sites` in `meta.stages` needs all four tables empty and runs no other check (`derived_site: rows in a world without sites`, and likewise `site_layout: `, `dungeon: `, `event_site: `, tested in that order).

# Part 4. Report and drawing

## 15. World report v5 (`report`)

Header `# worldgen report v5`. Every v4 line is unchanged. A section **`[derived_sites]`** (named so, not `[sites]`, which the history report uses; reading S-R10) is appended after `[routes]` when `meta.stages` holds `sites`. Integers only; pQ as P6-03 16.

```
[derived_sites]
battles = <events of kinds 22, 23, 71, 85>
battlefields = <derived_site rows of kind 11>
battlefields_at_pass = <battlefields of battles with p > 0>
battlefields_beside_road_permille = <battlefields c with beside(c, battle year) x 1000 div battlefields>
barrows = <rows of kind 12>
tombs = <rows of kind 13>/<of rulers>/<of casters>
graves = <rows of kind 14>
ruins = <rows of kind 15>
placement_fallbacks = <meta sites.fallbacks>
resting_artifacts = <artifacts in open state 5 whose holder has rest != 0>/<artifacts in open state 5>
dungeons = <rows of dungeon>
dungeons_by_origin = <1>/<2>/<3>/<4>/<5>
dungeon_inhabitants = <0>/<1>/<2>/<3>/<4>
dungeon_goals = <0>/<1>/<2>/<3>/<4>
dungeon_levels_p50 = <p50 of levels>
event_site_rows = <rows of event_site>
```

Keys with a zero denominator print 0. "Rows of kind k" are `derived_site` rows. The text is part of the cross-platform contract.

## 16. Drawing (library; `worldgen/inspect/markers.hpp`, `src/inspect/sites_draw.cpp`)

### 16.1 Glyphs (P4-04 5.1's predicates and halo rule; radius 3 unless stated)

| Glyph | Site | Rule |
| --- | --- | --- |
| 28 `battlefield` | kind 11 | 3 where \|dx\| = \|dy\| ≤ 2; 2 at (±1, 0) and (0, ±1), fill `MARKER_BATTLE` (170, 30, 30); halo |
| 29 `barrow` | kind 12 | 3 where dy = 1 and \|dx\| ≤ 2, or dy ≤ 0 and 3 ≤ dx² + dy² ≤ 6; 2 where dy ≤ 0 and dx² + dy² ≤ 2, fill `MARKER_BARROW` (112, 132, 82); halo |
| 30 `tomb` | kind 13 | 3 where dx = 0 and \|dy\| ≤ 2, or dy = −1 and \|dx\| ≤ 1; halo |
| 31 `grave` | kind 14 (radius 2) | 3 where \|dx\| + \|dy\| ≤ 1 and dx × dy = 0; halo |

```
battlefield   barrow      tomb        grave
hhh·hhh       ·hhhhh·     ··hhh··     ·hhh·
hKhhhKh       hhKKKhh     ·hhKhh·     hhKhh
hhKFKhh       hKFFFKh     ·hKKKh·     hKKKh
·hFKFh·       hKFFFKh     ·hhKhh·     hhKhh
hhKFKhh       hKKKKKh     ··hKh··     ·hhh·
hKhhhKh       hhhhhhh     ··hKh··
hhh·hhh       ·······     ··hhh··
```

Counts (halo, fill, ink): battlefield 32, 4, 9; barrow 22, 6, 12; tomb 20, 0, 7; grave 16, 0, 5. Ruins (kind 15) have no glyph: the settlement's ruin glyph (P4-04 base 8) marks them. Dungeons have no glyph.

### 16.2 The function

```cpp
struct MarkerOptions { ...; bool battlefields = true; bool tombs = true; };   // tombs: tombs, barrows and graves
void draw_site_markers(std::span<std::uint8_t> rgb, std::uint32_t width, std::uint32_t height, std::uint32_t scale,
                       const SiteIndex& index, std::int64_t year, const MarkerOptions& options);
```

It draws, at the site's cell with no offset, every site of `index.derived(year)`: battlefields when `battlefields`, kinds 12 to 14 when `tombs`, ascending id, pixels as P4-04 6.2. Checks and FatalErrors as `draw_routes`. Order of the whole overlay (CLI `render --markers` and the viewer): `draw_routes`, then `draw_site_markers`, then `draw_markers`, so every history glyph lies above a derived one.

## 17. The 2D viewer

- **Load.** `HistoryState` loads `SiteIndex` with the history and `RoadIndex`; a load error is shown as the history error is.
- **Markers group.** Boxes `Battlefields` and `Tombs and graves`, after `Roads` and its kin, both on by default. Key list rows `battlefield`, `barrow`, `tomb`, `grave` (each shown while its box is on).
- **Hover.** History markers are hit first; then a derived glyph cell, smallest id. Texts:
  - battlefield: `battlefield of <winner> against <loser>, <year>` (` at <pass word>` for a pass battle as the history report names the pass);
  - barrow: `barrow of the fallen of <year>, <winner> against <loser>` and `, resting: <figure>, …` for figures with rest = this barrow, ascending id;
  - tomb: `tomb of <figure> of <civilization>, died <year>`;
  - grave: `grave of <figure> of <civilization>, <year>`;
  - every site hover (history's included) that has a dungeon row appends `; dungeon: <origin word>, <levels> levels`, then `, <inhabitant word> <monster or faction name>` when not 0, then `, holds <artifact name | the hoard of <monster> | <book title> | the seal of e<event>>` when not 0;
  - a ruin's dungeon is appended to the ruined settlement's hover.
- **Browser.** An event's detail gains a line `at: <site word> (<x>, <y>)` for each of its `event_site` rows (a link that centres the map on the cell); a figure's entry gains `rests in <site word> (<x>, <y>)` when rest ≠ 0; an artifact in state 5 gains `in the <site word> of <figure>`.
- **Headless checks.** S0 (`--expect-sites`): the derived overlay equals `draw_site_markers` from the check's own `SiteIndex`; a battlefield's hover names the battle's winner and loser and year; with both boxes off no derived glyph pixel remains. S1 (`--expect-tomb`): a ruler's tomb hover and the figure's `rests in` line. S2 (`--expect-grave`): a grave whose holding artifact's entry names it. S3 (`--expect-dungeon`): a dungeon of each origin present in the check worlds, with an inhabitant of type 1 and of type 2 or 3 between them. M27: every `markers-<Y>.png` comparison draws routes, derived sites, then markers. Scan witnesses `battlefield`, `barrow`, `tomb_ruler`, `tomb_caster`, `grave`, `dungeon_<origin>`, `horror_sealed`, `cult_inhabitant` from `[derived_sites]` and the reference's dump. The check worlds keep P6-03's unless a witness is missing; the scan script picks replacements at 512.

## 18. The 3D track (told, not specified)

- Read `SiteIndex` only. It may draw barrows (mounds), tombs (a small built tomb or cairn) and graves (a marker stone) at their cells, from their `layout_seed`; battlefields wait for P6-05's marks (earthworks, broken arms). Ruins are already drawn from settlements.
- The pads levelled under every place that ever stood (V3D-06) may include tombs and barrows; graves need none.
- `gdext-terrain-check` stays green on seed 43; the track adopts derived sites in its own V3D stage.
- Abandoned roads and ruined bridges: no new record (1.1).

# Part 5. Targets and tests

## 19. For later stages and the runtime

| Who | Reads | From |
| --- | --- | --- |
| P6-05 land marks | battlefields' cells (a battlefield mark), barrows | sites of kinds 11 and 12 through `SiteIndex`; `battlefield_of` |
| P6-06 spellbooks | casters' tombs | sites of kind 13 whose `origin_event` is a caster's death |
| P6-07 quest hooks | the grave or tomb of a buried blade; a sealed horror under a mine; a cult in its sanctum; a lair near a village with its monster and hoard | `resting_place`, `dungeon`, `event_site` |
| P6-08, P6-09 plans | a ruin's site; tombs near capitals (a plan footprint must treat derived site cells as plots or obstacles, 25 item 3) | kinds 13, 15; `at_cell` |
| Runtime | a dungeon's kit by origin, its inhabitant, its goal room, its levels; every site's sub-cell layout | `dungeon`, `SiteRow::layout_seed` (table `site_layout`) |

Every reader goes through `SiteIndex` and sees one list of sites; none reads `site` and `derived_site` separately.

## 20. Invariants (every seed; property tests and the reference)

1. **Coverage** (hard, X6): every battle has exactly one battlefield; every qualifying battle one barrow; every ruler and caster who died at home one tomb; every figure buried with an artifact a resting place (`resting_artifacts` equal parts); every ruined settlement one ruin.
2. **Ground** (hard): every derived site is on a dry cell of its region; every site of either table has an existing `origin_event` and a cell in its region.
3. **Distinct cells**: no two searched derived sites share a cell, and none shares a settlement's or a history site's cell, except at level 3.
4. **Rings**: a site placed at level 0 satisfies its ring, region, `walk_area` (where required), gap and landing conditions; at level 1 the widened ring; levels 2 and 3 are the nearest by (D, index).
5. **Placement** (replayed by the reference): each derived cell is 6.2's result with the taken mask of the rows before it.
6. **Dungeons and links**: `dungeon` and `event_site` are exactly 7.2 and 8 (the reader recomputes them).
7. **Layout seeds and ids**: `derived_site` ids continue from the largest `site.id` with no gap and no shared id; `site_layout` has exactly one row per id of the two tables, with 4's value.
8. **History identity** (overview 5.2, ruling L-S1): every table that exists at 0.45.0 except `meta` equals 0.45.0's on the same seed and parameters, `site` and `road` included; the history reports at both levels are byte-identical.
9. **Determinism**: two runs give identical bytes; the thread count of earlier stages changes nothing.

## 21. Targets and calibration

### 21.1 Targets (1024 defaults; A = seeds 0 to 99, B = 100 to 199; also 2048 seeds 0 to 9 and FA-05's variant sets for the invariants)

| # | Target | Bound |
| --- | --- | --- |
| SD1 | invariants 1 to 3 | hard, every world of every set |
| SD2 | placement | rows placed at level ≥ 1 at most 3% of derived searched rows, per-world median; level-3 rows reported with seed and id |
| SD3 | barrows | 20% to 60% of battles, pooled (calibrated by `barrow_min_dead`) |
| SD4 | origins (X6) | tomb, fallen fortress and lair dungeons each in at least 90% of default worlds; cult sanctum and mine each in at least 30% |
| SD5 | inhabitants | a dungeon with a living monster (types 1 to 3) in at least 90% of default worlds; types 3 and 4 reported |
| SD6 | goals | an artifact goal in at least 50% of default worlds; every goal type reported |
| SD7 | roads | `battlefields_beside_road_permille` reported per world; a tomb beside a road in at least 50% of the worlds with a ruler's tomb and a road |
| SD8 | size | `derived_site`, `site_layout`, `dungeon` and `event_site` together at most 100 KB at 1024, median (about 1.5% of the 6.78 MB world of 0.45.0) |
| SD9 | time | `generate` seed 0 at 1024, release, three runs: at most 0.45.0's processor time + 1 s; at 2048 + 4 s (overview 7.1 allows 3 s and 12 s) |
| SD10 | identity | invariant 8, hard |

### 21.2 Reported only

Battlefields by anchor (pass, built way, landing, settlement, seed cell); tombs per realm; graves by the holder's status; dungeons per world by origin; levels by origin; derived rows per world (median, max).

### 21.3 Calibration

At most one round (a Sonnet agent): `barrow_min_dead` for SD3. Any other miss is reported to the lead, not tuned. Every move changes only `derived_site` rows from the first barrow on, `site_layout` rows of derived ids, `dungeon`, `event_site` and `meta`; never a table that exists at 0.45.0 but `meta`.

## 22. Determinism notes (for the auditor)

- Integer arithmetic only; `height_mm` on i16; weights by `checked_mul`, their sum inside `weighted` (overflow fatal; bound in 6.2).
- Two keyed streams (163, 164), keyed by ids stored in the world (battle event, figure, site); no sequential generator, no year-of-loop in a key.
- Candidates in ascending cell index; levels 2 and 3 by the total order (D, index); intents by (`origin_event`, `kind`, key); resting places, dungeons and links by ascending ids; "the smallest" and "the largest" are always by id.
- The taken mask is a vector by cell, updated after each row in id order; one thread.
- `layout_seed` is a pure function of (seed, id), computed only by `sites` (history code is untouched, L-S1); the stored value is the two's-complement int64. `derived_site` ids come from max(`site.id`) read in the same run, never from a counter shared with history.
- Inputs are the rows the pipeline committed in the same run (S-R9; P6-03 audit D2 carried: a later resume path into `sites` must load both through the readers).
- No REAL column; rows written in the orders of 12.1; meta keys in key order. The drawing reads integers; colours are constants; hover choices by smallest id.
- No unordered container, pointer value, clock or thread count in any output.

## 23. Tests required

### 23.1 Shards

| Entry | Files |
| --- | --- |
| `worldgen-tests-sites` | `derive_sites_p604_test.cpp`: data and `sites_rings`, schema 23 refusal of 22, `layout_seed`, reader S1 to E1 on corrupt copies (exact messages, first error), meta keys, report v5, `draw_site_markers` |
| `worldgen-tests-sites-unit` | `derive_sites_p604_unit_test.cpp`: anchors, the four levels, weights, gap, taken, rest(f), 8.1 to 8.4 on hand data |
| `worldgen-tests-sites-golden` | `derive_sites_p604_golden_test.cpp` |
| `worldgen-tests-sites-property-a`, `-b` | `derive_sites_p604_property_a_test.cpp`, `_b_test.cpp`: `sites-small` seeds 0 to 9 at 512; shipped seeds 0 to 9 at 512 |
| `worldgen-tests-slow-sites` | suite `sites-slow` (shipped seeds 0 and 1 at 1024, seed 3 at 2048) |
| `worldgen-cli-tests-sites` | `cli_sites_test.cpp`: `--until routes` and `--until sites`, report v5 absent and present, `render --markers` |

New entries only (overview 7.4); none goes into an entry near its timeout. Adapter `worldgen/tests/derive/p6_04_api.hpp`; checks `p6_04_checks.hpp` (the C++ port of the reference's rules).

### 23.2 Required tests

1. **Data**: every field's bounds; `sites_rings` both messages; `SitesTuning{}` equal to the shipped file; the id required.
2. **Layout seed and ids**: known vectors from the reference; the int64 conversion at 2^63 − 1 and 2^63; `site_layout` holds history's ids then the derived ones; first derived id max(`site.id`) + 1, and 1 on a hand-made world with `site` empty; an `--until routes` world has the four tables empty and `site` equal to 0.45.0's.
3. **Anchors**: pass with the col in R, col outside and path inside, neither; built way (entry, no entry, trace-0 road, no 142 cause); landing with and without beach cells; default with zero, one and two standing settlements (founding ties by id); grave at a lair in and out of the death region.
4. **Placement**: ring bounds at D = 5 rmin and 5 rmax; walk requirement; gap at 0 and 2; taken from history sites and earlier derived rows; levels 1, 2, 3 each forced; the fatal message; the road factor in and out of force.
5. **Resting places**: tomb before barrow before grave; a ruler in exile (no tomb), a caster with no tower; an 86 with no battle cause (grave at the holding cell).
6. **Dungeons**: each row of 8.1 to 8.4, the lair-on-ruin rule, sealed versus awake versus later broken out (a 96 after a 95), a faction ended, goal priority.
7. **Links**: 7.2's three kinds and the de-duplication of a grave's origin 116.
8. **Reader**: S1 to E1 each by one corrupted copy (among them a `site_layout` row missing for a history id, a derived id equal to a `site` id, a `dungeon` and an `event_site` row naming an id in neither table); `sites` missing from `meta.stages` with rows present in each of the four tables. `SiteIndex::rows()` merges both tables in id order with the presented values of 13.
9. **Report v5**: every key on a fixture world; absent under `--until routes`.
10. **Drawing**: each glyph's class counts and reference drawing; order with routes and history markers; boxes off; scale 3 equals scale 1 scaled.
11. **Property**: invariants 1 to 9 on 23.1's seeds; identity against `--until routes` (every table of 0.45.0 but `meta`, `site` included).

### 23.3 Reference

`worldgen/tests/reference/p6_04_sites_reference.py` reads a generated world file and recomputes, from the rule text without the C++, the `derived_site` rows (placement included), the `site_layout` rows, `dungeon`, `event_site`, the meta keys and the `[derived_sites]` lines. Commands: `golden [--check]`, `vectors`, `identity`, `check-world <db> [--tuning shipped|DIR]`, `dump <db>` (per-site anchor and level, for validation's 21.2), `selfcheck`. `p4_markers_reference.py --version 0.46.0` draws 16; `p3_data_reference.py` knows the id `sites` and streams 163 and 164.

### 23.4 Fixtures

`sites-small`: the `roads-small` world (P6-02) at 512 with `worldgen/tests/data/sites/derive/sites.toml` (`barrow_min_dead` 50, `field_max_cells` 8, `fallback_factor` 1, others shipped, so that fallbacks occur); hand data `worldgen/tests/data/sites/grids.txt` (small grids with regions, water, walk area, settlements, sites, roads and battle, figure and holding lines) for 23.2 items 3 to 7.

## 24. Golden values and CI

- **Golden file** `worldgen/tests/golden/p6-04-sites.txt` from the reference: constants, codes, fields, layout-seed vectors, glyph drawings, grid placements, rest and dungeon rows of the grids, reader lines, the `[derived_sites]` lines, and the world cases `sites-small` 0 to 4 at 512 and shipped 0 and 1 at 1024 (table hashes of `derived_site`, `site_layout`, `dungeon`, `event_site`).
- **Identity golden** `worldgen/tests/golden/p6-04-identity.txt`: every layer, every table that exists at 0.45.0 except `meta`, each whole (`site` and `road` included), and both history reports, of shipped 0 and 1 at 1024 and `roads-sea` 8 at 512, recorded from 0.45.0; it must not move.
- **Older goldens.** No older golden line moves except (a) by L-M1, version constants only (generator 0.46.0, schema 23, world report header v5): the `table meta` lines, the world-file hashes of `p0-worlds.txt`, `p1-worlds.txt` and `p3-worlds.txt`, and whole-report hashes, each re-recorded from its reference with only those constants changed; and (b) the marker goldens where new glyphs are drawn: `p4-04-markers.txt` and every hash case's `markers.txt`. Every `table` line of a table that exists at 0.45.0 other than `meta`, `site` included, stays, in every stage golden; so do `core_vectors.txt`, `p3-02-names.txt`, `p3-03-chronology.txt`, `p1-07-identity.txt`, `p6-01-identity.txt`, `p6-03-identity.txt` and every history-report line. A whole-report hash of a world that ran `sites` also covers its appended `[derived_sites]` section, which an older reference takes from `p6_04_sites_reference.py` (as with v4's `[routes]`); this is the one place a world-report golden moves by more than its header.
- **Hash cases**: twenty-one cases at 0.45.0. No new case unless the existing ones lack a witness. Validation reports which of these the cases hold: a pass battlefield, a built-way battlefield, a landing battlefield, a barrow with a fallen figure, a ruler's and a caster's tomb, a grave, each dungeon origin, inhabitant types 1 to 4 and goal types 1 to 4; if types 3 or 4 or a grave are missing from every case, it proposes one 1024 case (`p6-sites-1024`, the twenty-second).

### 24.1 Work split

| Part | Kind | Agent | Sections |
| --- | --- | --- | --- |
| A | the stage, tuning id, streams 163 and 164, schema 23 (four tables), `site_layout`, `SiteIndex` over both site tables, reader checks, report v5; no history code | generator engineer | 2 to 15 |
| B | `draw_site_markers`, glyphs 28 to 31, the CLI | generator engineer | 16 |
| C | tests, reference, fixtures, golden files | test writer | 20, 23, 24 |
| D | boxes, key list, hover, browser lines, checks S0 to S3 and M27, scan witnesses | viewer engineer | 17 |
| E | audit | determinism auditor | 22 |
| F | calibration (one round) | Sonnet agent | 21.3 |
| G | validation | validation specialist | 20, 21, 24 |
| H | world critic: maps with markers and the hover texts of 16 worlds | world critic | 16, 17 |

# Part 6. Deferred, readings, proposals, questions

## 25. Deferred and known limits

1. Names of derived sites (Q-P6-04-1).
2. Battlefields' extent and the ground's marks: P6-05.
3. Tombs within a large town's future footprint: P6-08 must treat derived site cells as plots or keep them outside walls (the tomb ring of 4 to 16 cells may fall inside a city's plan).
4. Order seats, outposts, towers, temples and harbours have no dungeon row; their interiors are P6-09's plans (an order seat taken or abandoned in the wild might become a fallen fortress there).
5. Inhabitants and goals are the state at E only; a lair's former monsters and a tomb's robbers are history's to tell.
6. A sealed horror's lair and its mine may both carry records of the same horror (the chamber and the hold above it).
7. Hidden cults in towns have no site (FA-02 `hidden_in` is a settlement relation); P6-07 hooks them.
8. Abandoned roads and ruined bridges: derived from `RoadIndex` by the 3D track and P6-05; no table here.

## 26. Carried items

| Source | Item | Here |
| --- | --- | --- |
| Overview 4 item 43 | A buried artifact's place | 7.1: rest(f) and `event_site` link 3; `artifact_holding` unchanged |
| Overview 6, 9 | `site.layout_seed` on every site; `event_site` | 4 (as table `site_layout`, L-S1), 7 |
| Proposals "Factions" (2026-11-25) | A battle's cell: a keyed draw within the region near the goal | 6.3 (S-R4) |
| P6-03 audit D2 | Inputs from the rows committed in the same run | 3, 22 |
| Paul 2026-12-12 | Old roads "broken down and maybe with their bridges in ruins" | 1.1, 18: no record needed |

## 27. Readings and rulings

**Lead ruling L-S1 (2026-12-13; replaces reading S-R1 of r1 and makes S-R2 unnecessary).** Table `site` and the whole history stage are untouched: every history table is byte-identical to 0.45.0 and no history code changes. Derived sites go in a new table `derived_site` (the `site` columns a derived row fills, in `site`'s order and types; `name`, `monster`, `ended_year`, `ending_event` and `ending` dropped), with ids continuing after the largest `site.id` (1 when `site` is empty) so one id names one site across both tables, and kinds 11 to 15 in one code space with `site.kind`. `layout_seed` (4's formula, stream 164, TAG_HIST, two's-complement int64) goes in a new table `site_layout`, one row for every id of both tables in id order, written by `sites`. `dungeon.site` and `event_site.site` name an id of either table. `SiteIndex` presents both tables as one list. **Reason:** r1's column `site.layout_seed` and derived rows in `site` moved the hash of `site` in every world and 232 `table site` lines in about fifteen older golden files (`p6-03-identity.txt` among them); re-recording those through their old Python references is the most expensive kind of work in the project, and history has been closed since P6-02.

Readings S-R3 to S-R14 are **accepted by the lead, 2026-12-13**, as written.

- ~~S-R1~~ replaced by L-S1. ~~S-R2~~ not needed: the history readers do not change (12.3).
- **S-R3** `event_site` holds only links to derived sites (origin, resting, laid); history's own site links stay as event participants. Design 6's single `site_id` per event is read as this join.
- **S-R4** A battle's "goal" is read as the oldest standing settlement of its region; a pass battle is anchored at its col, a battle over a built way where its road enters the region, a landing on the beach.
- **S-R5** "Died at home": a ruler of status 3 with a death settlement; a caster of status 3 with a tower.
- **S-R6** A buried artifact lies at its holder's resting place (tomb, then the barrow of its last battle, then a grave).
- **S-R7** A lair on a ruin is the ruin's dungeon, of origin fallen fortress; the ruin site then has none. Ruins of hamlets and villages are not dungeons.
- **S-R8** Graves, battlefields and the other history kinds have no dungeon row.
- **S-R9** Inputs are the committed rows of the same run (P6-03 I-1), not readers over the file; the reference reads the file (overview 5.3 as P6-03 applied it).
- **S-R10** The world report's section is `[derived_sites]`.
- **S-R11** One ruin site per ruined settlement, at its own cell, even where a lair or other site stands there.
- **S-R12** Derived sites never end.
- **S-R13** Levels by rule, no draw; inhabitant and goal at E only.
- **S-R14** Site kinds start at 11 (P6-02 took 10); glyphs at 28 (harbour took 27).

## 28. Proposals entries (for the lead to file as one entry, "P6-04 Sites and dungeon records")

1. **"Schema 23: derived sites and dungeon records (P6-04)."** Tables `derived_site` (kinds 11 battlefield, 12 barrow, 13 tomb, 14 grave, 15 ruin, ids after `site`'s), `site_layout`, `dungeon` and `event_site`; `site` unchanged; empty world expected 60 pages.
2. **"`event.site_id` as a join table."** As S-R3.
3. **"Where a battle was fought."** S-R4.
4. **"Who gets a tomb."** S-R5 and Q-P6-04-3.
5. **"The place of a buried artifact."** S-R6.
6. **"Dungeon origins from history."** 8.1 and S-R7; inhabitants and goals at E.
7. **"World report v5."** `[derived_sites]`.
8. **"Derived sites and layout seeds outside `site` (L-S1)."** For the design conversation: a deviation from the overview (P6-00 6 and 9: a column `site.layout_seed`, derived kinds in `site`) and from design section 6, which has one `site` table with `layout_seed`. The world file has two site tables, `site` (history's, frozen since P6-02) and `derived_site`, sharing one id space and one kind code space, and the layout seed in `site_layout`; `SiteIndex` joins them, so the runtime sees design 6's single list. Reason: keeping every history table and older golden byte-identical (27). The design may keep its single-table description as the logical model.

## 29. Questions for Paul

Each with a recommendation the build follows meanwhile. The lead adds rows Q-P6-04-1 to 5 to `docs/questions-for-paul.md`.

**Q-P6-04-1. Names for battlefields, barrows, tombs and graves?** History names lairs and towers; derived sites have no name. **Recommendation:** store no name; the viewer and the game say "the barrow of the fallen of 3412" or "the tomb of Aldric the Wise" from the records, and the lore pass may name the famous ones later. **Meanwhile:** `name` "".

**Q-P6-04-2. One tomb per ruler, or one royal necropolis per capital?** **Recommendation:** one tomb per ruler, placed near the capital and beside its roads, so a long line leaves a cluster of tombs; a necropolis as one dungeon can come with P6-09's plans if wanted. **Meanwhile:** one per ruler.

**Q-P6-04-3. Who besides rulers and casters gets a tomb?** Generals, heroes, champions and prophets who died of age at home have none. **Recommendation:** rulers and casters only, as the design says; any figure buried with an artifact gets a grave or lies in a barrow. **Meanwhile:** as recommended.

**Q-P6-04-4. Which ruins are dungeons?** **Recommendation:** ruins of towns, cities and fortresses (fallen fortress), and every ruin a monster has made its lair; ruins of hamlets and villages are places to walk through, without an interior. **Meanwhile:** as recommended.

**Q-P6-04-5. When does a battle leave barrows?** **Recommendation:** when at least 400 died (calibrated so 20% to 60% of battles have one), or a named figure fell there; every battle leaves a battlefield. **Meanwhile:** as recommended.

## 30. Points for the lead

1. The overview's 6 row names `site.kind` "10 onward" and glyphs "from 27"; both moved with P6-02 (S-R14).
2. The hash case count at 0.45.0 is **twenty-one** (lead, 2026-12-13; `p6-03-road-network.md` 25's "no new hash case" stands beside a test that counts twenty-one). A case added here would be the twenty-second (24).
3. Resolved by L-S1: history computes nothing; `site_layout` is written by `sites`, and an `--until routes` world has no layout seeds (`SiteIndex::has_layouts()` false).
4. The reader recomputes dungeons and links from history (14), so `SiteIndex::load` costs one pass over events, holdings and monsters; validation reports its time at 1024 (budget: under 50 ms).

## Revision notes

- r1 (2026-12-13): first text, from P6-00 r1, P6-03 r2, P6-02 r3 9.7, P5-02, P5-06 6.9, P5-07, P5-08, P5-11 9, FA-02, FA-04 2, P4-04 5 and 6, P3-02 4.1, `schema.md` at version 22, design 5, 6, 7 and 9, and the lead's brief of 2026-12-13.
- r2 (2026-12-13): the lead's ruling L-S1. Derived sites move from `site` to the new table `derived_site` (ids after `site`'s, kinds 11 to 15 in one code space; `name`, `monster`, `ended_year`, `ending_event`, `ending` dropped), `layout_seed` from a `site` column to the new table `site_layout` written by `sites`; `site`, every history table and all history code unchanged; `SiteIndex` merges the two tables; reader checks renumbered S1 to S7 with the id rule (an id in exactly one table); invariants 7 and 8, 12, 13, 21.3, 22, 23.2, 24 (older goldens move only by L-M1 and the marker goldens; `p6-03-identity.txt` stays), 24.1 (no history readers' amendment), 27 (L-S1, S-R3 to S-R14 accepted), 28 item 8, 30 points 2 and 3. Why: r1 moved the hash of `site` in every world and 232 `table site` lines in about fifteen older goldens, whose re-recording is costly, and history is closed since P6-02. No rule of placement, resting places or dungeons changed.
