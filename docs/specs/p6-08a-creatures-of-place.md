# P6-08a Creatures of place and land moods

Status: **r1, 2026-12-20, for approval.** Generator **0.57.0**, schema **33**, world report **v16**, history report v23 unchanged, streams **173 to 176** (176 streams), marker glyphs **34** `creature` and **35** `focus`.

A derivation stage of phase P6 (`p6-00-derivation-polish-overview.md` r3, 3.1 row "P6-08a Creatures of place", 3.2, 5, 6). Baseline: generator **0.56.0** (P6-08c), schema 32, world report v15, history report v23, 148 event kinds, 172 streams, twenty-three `world-hashes.sh` cases. **No history byte changes**, and **no row of any table that exists at 0.56.0 changes** except `meta` (overview 5.2): `dungeon`, `dungeon_prize`, `derived_site`, `land_mark`, `quest_hook` and the plan tables included.

Read: design 4 ("Peoples, beasts and monsters", "Creatures of place"), 5 ("From history to play"), 7 ("Land marked by history", the land moods), 12 (decided: "Land moods", "Blighted waste"); proposals "More mythical and magical creatures (P6-08a, P6-09a)", "The digest of 2026-12-20 applied …" (Q-D20-4, Q-D20-5), "An enchantment or mood layer in the world file (V3D-14)", "The dead wood …", "V3D-14 fairy motes …", "The faerie veil …"; P6-05 r2 (the model for `land_mood`); P6-04 r4 8; P6-04a r2 6, 7, 12 to 14; P6-07b r4 4.6, 20; P6-07a r3 2, 9, 10; P6-08b r6 11, 21, 31; P6-07 r3 (template list).

## 0. Contents

Part 1 rules (1 to 8), Part 2 data (9 to 11), Part 3 streams, schema, readers and checks (12 to 16), Part 4 report and drawing (17 to 19), Part 5 targets and tests (20 to 23; 24 unused), Part 6 readings, proposals, questions (25 to 29).

# Part 1. Rules

## 1. Purpose and scope

Two derived records, written after history and after the settlement plans:

1. **Land moods** (Paul, 2026-12-20, Q-D20-4, Q-D20-5): a table of mood sources shaped like `land_mark`, with three moods, **corrupted**, **enchanted** and **hallowed** ground, each with a place, a radius or a whole region, a core, years, a strength, its cause and, for enchanted woods, focal places (rings, groves, springs). Blighted waste is the dead **core** of a blight's corrupted mood; the corrupted wood is the ring around it. The 3D track reads this table for place moods and fairy motes in place of its stand-ins (`fairy_standin`, the fixed blight radius, V3D-09's corruption guesses for the sources listed here).
2. **Creatures of place** (Paul, 2026-12-17): mythical and magical creatures, each tied to the stored thing that explains it, written as places: dungeon tenants, haunts at sites without an interior, wild dwellers on a cell, and dwellers at broken bridges. Each kind is hand-edited TOML (new data kind `creature`, 9) with the conditions of its places. They never act in history. The stage also answers P6-07b's carried item (guards that fit the place and the prize; the undead holding most dens; unnamed den tenants; mines 61% and lairs 54% empty).

### 1.1 The decision: a separate table, `dungeon` unchanged

Creatures are stored in a new table `creature_place`; **`dungeon` rows are not changed**. A creature may be a dungeon's **tenant** (the dungeon had no inhabitant) or its **successor** (it takes the place of P6-04a's or P6-07b's unnamed beasts or drawn kind, types 6 and 7); the reader `CreatureIndex::occupant_of(site)` gives the one answer. Why:

- `dungeon` is written by `sites` and fully recomputed by its reader (P6-04 D2, P6-04a P4, P6-07b D2); a second writer would need those checks rewritten and would move `dungeon`, the hooks (which read inhabitants: `lair_raid_first`, the floor guard pool) and four identity goldens.
- The creature rules read moods, and moods read `land_mark`, which runs after `sites` and reads its battlefields. Putting creatures inside `sites` would be a cycle.
- Creatures have places that are not dungeons (the wild, battlefields, bridges), so a table is needed anyway; one table for all keeps one reader for P6-09, the runtime and the 3D track.
- The unnamed tenant stays in the record (what the prize rules placed) and the successor says who holds the place now. History-grounded inhabitants (types 1 to 5: a named monster, a horror awake or sealed, a cult, the restless dead) are never replaced.

### 1.2 Scope

| In P6-08a | Not here | Where |
| --- | --- | --- |
| `land_mood`: sources, cores, foci, years | the falloff inside a radius, particles, light | runtime, 3D track (V3D) |
| data kind `creature`, 27 shipped kinds; `creature_kind`, `creature_rule`, `creature_place` | named creatures that raid, hoard and die in history | P6-09a (reopens history) |
| tenants and successors in dungeons; haunts; wild and bridge dwellers | room plans built around the occupant | P6-09 (reads `CreatureIndex`) |
| floors for the poorest world | quest hooks for creatures | deferred to P6-10 (25 R-12, Q-P6-08a-4) |
| | changing the `biome` layer to blighted waste | never: the waste is the mood core (R-3) |
| | live-state corruption (living lairs, evil-held land) | 3D track, as today |

## 2. Terms and inputs

- N map size; cell (x, y), index i = y × N + x; **cells are 16 m at every map size**; E the history's end year from meta (P6-05 L-K3). `div` floor division of non-negative values; `isqrt` exact (P6-05 2). `rad(base, unit, max, s) = min(max, base + isqrt(s div unit))` (P6-05 4.2). `cheb(a, b) = max(|dx|, |dy|)`.
- **Layers** read: `region`, `biome`, `water`, `river`, `lake`, `elevation`, `timber`, `rock_district`. **Never `walk_area`.** Heights only through `height_mm` (P1-07); h_m(c) = `height_mm(elevation(c)) div 1000` in true metres (floor toward −∞).
- **Readers**, on the rows committed in the same run (P6-04 S-R9): the digest reader and `HistoryView` (events, participants, values, settlements, census, `region_control`, sites, monsters, artifacts and holdings, gods, factions, civilizations, races), `SiteIndex` (derived sites, dungeons, prizes), `LandMarkIndex`, `RoadIndex`, `RockIndex`, `PlanIndex`; the `biome` table (keys).
- **Woodland**: the biome codes whose key is `temperate_forest` or `wet_woodland` (`MOOD_WOODLAND`).
- **Rock cell**, **rise**(c): P6-07a 2, with `rock.rock_rise_mm` and `rock.rock_height_mm` from meta.
- **Evil**: a god of `camp` 2; an artifact whose `god` ≠ 0 is of that god's camp (P6-05 2); camp 0 good, 1 neutral.
- **Faerie civ**: a `civilization` whose `race` row has key `faerie`.
- **Standing at E**: a settlement with `ruined_year` NULL. **Clear cell**: cheb ≥ `town_clear_cells` from the cell of every standing settlement and from its plan centre cell (anchor cell + (`cx` div 16, `cy` div 16), floor division; P6-08b 21: a moved plan's centre may lie 240 m from its anchor).
- **Keyed draws** (P3-02 4.1): `draw(K, w0, a, b, k)` on stream K, keys from ids stored in the world; `weighted(d, w)` P3-02's keyed weighted pick over a list in stated order; `chance(d, f)` = (d mod 1000) < f.

## 3. Place in the pipeline

- Two pipeline stages appended after `plans`, in this order: **`moods`**, then **`creatures`**. `generate --until plans` skips both; `--until moods` writes moods only; `--until creatures` is the full run. Each runs only when `history`, `routes`, `sites`, `marks`, `rock` and `plans` ran in the same run (check it; P6-05 audit A4's lesson), and `creatures` only after `moods`.
- **No cycle**: moods never read creatures; creatures read moods as conditions (10.3). A creature makes no mood.
- Code: `worldgen/src/derive/moods.cpp`, `mood_checks.cpp`, `creatures.cpp`, `creatures_anchor.cpp`, `creature_checks.cpp`; public `worldgen/derive/moods.hpp`, `worldgen/derive/creatures.hpp`, `worldgen/stages/moods.hpp`, `worldgen/stages/creatures.hpp`; readers `worldgen/inspect/land_mood_index.hpp`, `creature_index.hpp`; report `src/inspect/creatures_report.cpp`; drawing `src/inspect/creatures_draw.cpp`. Data: kind `creature` (`src/data/kinds_creatures.cpp`); tuning ids **`moods`** and **`creatures`** of the kind `derive` (`game/data/derive/moods.toml`, `creatures.toml`).
- Each stage writes only its tables, its `meta.stages` entry and its meta keys, on one thread. No history code changes.

## 4. Land moods: sources

### 4.1 Moods, sources and codes

`mood` 1 corrupted, 2 enchanted, 3 hallowed. Every row has one `source` (codes below, which decide the mood and what `cause` names). A **region row** has `radius` 0 and (x, y) the region's seed cell; a **point row** has `radius` ≥ 1. `core` ≥ 0 is a smaller disc at the same centre (only C1 has one). `ground` 0 covers every cell, 1 only woodland cells (region rows of N1). `parent` is 0 except for foci (F1 to F3), whose parent is their N1 row.

| Src | Code | Mood | Every … | Centre, radius | `core` | `from_year`; `to_year` | `event` | `cause` | `strength` |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| C1 blight | 1 | 1 | `land_mark` of source M11 | the mark's (x, y), radius | max(1, radius × `blight_core_permille_<s>` div 1000), s the mark's strength | mark year; NULL | mark event | mark id | s (1 to 3) |
| C2 horror's land | 2 | 1 | `land_mark` of source M12 | region row of the mark's region | 0 | mark year; NULL | mark event | mark id | mark strength |
| C3 dark sanctum | 3 | 1 | `land_mark` of source M13 | mark (x, y), radius | 0 | mark year; NULL | mark event | mark id | mark strength |
| C4 hold lost | 4 | 1 | `land_mark` of source M14 | mark (x, y), radius | 0 | as C3 | | mark id | mark strength |
| C5 cursed relic lost | 5 | 1 | `land_mark` of source M15 | mark (x, y), radius | 0 | as C3 | | mark id | 0 |
| C6 cursed relic at rest | 6 | 1 | pair (dungeon site s, evil artifact a) with a `dungeon_prize` of kind 1 `ref` a at s, unless a C5 of a has the cell of s | s's cell, `relic_rest_radius` | 0 | a's open holding `from_year`; NULL | the prize's `source_event` | a | 0 |
| C7 restless dead | 7 | 1 | dungeon with `inhabitant_type` 5 | its site's cell, `restless_radius` | 0 | site `origin_year`; NULL | site `origin_event` | site id | 0 |
| N1 fae wood | 8 | 2 | region R with Y_f(R) ≥ `fae_wood_years` and at least `fae_wood_cells` woodland cells (4.2) | region row, `ground` 1 | 0 | y*(R) (4.2); NULL | the control row's event at y* | R | min(Y_f, 1000000) |
| N2 fae town | 9 | 2 | settlement founded by a faerie civ, span ≥ `fae_town_years` (4.3) | its cell, `rad(fae_town, span)` | 0 | `founded_year` + `fae_town_years`; t_end (4.3) | `founding_event` | settlement id | span |
| N3 fae refuge | 10 | 2 | `land_mark` of source M9 whose settlement's founder civ is faerie (when `fae_refuge` 1) | mark (x, y), radius | 0 | mark year; NULL | mark event | mark id | mark strength |
| N4 tower | 11 | 2 | `site` of kind 4 | its cell, `tower_radius` | 0 | `origin_year`; NULL | `origin_event` | site id | span (P6-05 2) |
| N5 fair relic at rest | 12 | 2 | pair (site s, artifact a not evil) with a kind-1 prize `ref` a at s | s's cell, `relic_fair_radius` | 0 | a's open holding `from_year`; NULL | prize `source_event` | a | 0 |
| F1 ring, F2 grove, F3 spring | 13, 14, 15 | 2 | focus of an N1 row (4.4) | the focus cell, `focus_radius` | 0 | parent's `from_year`; NULL | parent's `event` | R | 0 |
| H1 sacred shrine | 16 | 3 | `site` of kind 5 whose origin `divine_mark` has `profane` 0 and whose god is of camp 0 | its cell, `shrine_radius` | 0 | `origin_year`; NULL | `origin_event` | site id | 0 |
| H2 old temple | 17 | 3 | `site` of kind 6 with span ≥ `temple_years` whose cult's god is not evil (4.5) | its cell, `rad(temple, span)` | 0 | `origin_year` + `temple_years`; `ended_year` when `ending` is 8 (suppressed), else NULL | `origin_event` | site id | span |
| H3 blessing | 18 | 3 | event of kind 100 `divine_bless` whose `god` participant is not evil and which has a place (4.5) | the place's cell, `bless_radius` | 0 | its year; NULL | it | event id | 0 |

`to_year` is the first year the mood no longer holds; a row holds in year Y when `from_year` ≤ Y and (`to_year` NULL or Y < `to_year`). Every source but N2 and H2 is open for ever (moods, like marks, never end; the runtime softens them with age).

### 4.2 N1, the fae wood

For region R: the rows of `region_control` with `region` R and a faerie civ, ascending `from_year`; each row's years = (`to_year` or E) − `from_year` (at least 0). Y_f(R) = their sum. Walking the rows in order with a running sum S before each row, y*(R) = the first row's `from_year` + (`fae_wood_years` − S) where S < `fae_wood_years` ≤ S + years; its `event` is that row's `event`. The wood **stays** after the faeries lose it (Paul's motes note: an old faerie wood after the realm fell still glows).

### 4.3 N2, the fae town

span = (`ruined_year` or E) − `founded_year`. t_end = the smallest of: `ruined_year`; the first `settlement_census` year after `founded_year` whose `owner_civ` is not a faerie civ (0 counts as not faerie); NULL when neither. A faerie ruin and a town held by another people lose their own enchantment, as they lose the veil (proposals "The faerie veil"), but not the wood around them (N1).

### 4.4 Foci of a fae wood (stream 173)

For each N1 row, ascending region R. W = R's woodland cells with `water` 0. Candidates by kind:

- **ring** (F1): c ∈ W with rise(c) ≤ `ring_rise_mm`;
- **grove** (F2): c ∈ W with `timber` ≥ `grove_timber_min`;
- **spring** (F3): c ∈ W with an 8-neighbour inside the map whose `water` is 1 (river) or 2 (lake).

n = min(`focus_max`, 1 + |W| div `focus_cells`). For j = 0 … n − 1: the wanted kind is j mod 3 (0 ring, 1 grove, 2 spring); take the first kind in the order wanted, wanted + 1, wanted + 2 (mod 3) whose candidate list, less every cell within cheb `focus_gap_cells` of an earlier focus of R, is not empty; pick `weighted(draw(K_F, 1, R, j, 0), [1, …, 1])` over that list in ascending cell index. When no kind has a candidate, stop and add n − j to `moods.foci_short`.

### 4.5 Gods and places of H2 and H3

- A temple's **cult god**: the `god` of the faction named by the `faction` participant of the temple's `origin_event` (P5-08 6.7, FA-02); none (0) counts as not evil.
- H3's **place**: the event's `settlement` column when > 0, else its first `settlement` participant by `seq`; else none, and the event is counted in `moods.bless_unplaced` (no row).

### 4.6 Order and ids

Every row is an intent with the key (`source`, `cause`, k), k the focus index j for F1 to F3, the artifact's dungeon site id for C6 and N5, else 0. Intents are sorted ascending by that key and numbered 1, 2, … (the row order). Since F1 to F3 sort after N1, a focus's `parent` has a smaller id. A duplicate key is fatal (`moods: duplicate source <s> cause <c>`).

### 4.7 Cover

One rule for every reader (`mood_covers`): a point row covers (x, y) inside the map when (x − mx)² + (y − my)² ≤ radius²; a region row covers the cells whose `region` layer is its region and, with `ground` 1, whose biome is woodland. A cell is in the **core** of a C1 row when (x − mx)² + (y − my)² ≤ core². Water cells are covered like land (the runtime decides).

## 5. Creatures: anchors

An **anchor** is a thing a creature can be tied to. Each rule (10.2) names one anchor; the candidates and the stored explanation are fixed here. An anchor qualifies only when its cell is **clear** (2).

| # | Anchor (`anchor` word) | Candidates | Site class (fill field, 6.2) | `event` stored | Strength (for `strength_min`) |
| --- | --- | --- | --- | --- | --- |
| 1 | `battlefield` | `derived_site` kind 11 | battlefield | its `origin_event` | the battle's dead D_b |
| 2 | `barrow` | `derived_site` kind 12 | tomb if it has a `dungeon` row, else barrow | `origin_event` | D_b of its origin battle |
| 3 | `tomb` | `derived_site` kind 13 | tomb | `origin_event` | 0 |
| 4 | `fortress` | sites with a `dungeon` row of `origin` 3 | fortress | h(s) (below) | 0 |
| 5 | `mine` | sites with a `dungeon` row of `origin` 2 whose `ended_year` is not NULL or whose `settlement` is 0 or ruined | mine | h(s) | `mine_depth_at(s, E)` (P5-07, 0 to 3) |
| 6 | `lair` | `site` kind 1 with a `dungeon` row of `origin` 5 | lair | h(s) | 0 |
| 7 | `den` | `derived_site` kind 16 | den | `origin_event` | 0 |
| 8 | `temple` | `site` kind 6 with `ended_year` not NULL | sanctum if it has a `dungeon` row, else temple | h(s) | 0 |
| 9 | `shrine` | `site` kind 5 | shrine | `origin_event` | 0 |
| 10 | `sanctum` | `site` kind 7 (with its `dungeon` row, `origin` 4) | sanctum | h(s) | 0 |
| 11 | `tower` | `site` kind 4 with `ended_year` not NULL, or whose event of largest id among kinds 109 and 110 naming it is a 110 (`tower_abandoned`: standing empty) | tower | h(s) | 0 |
| 12 | `relic` | sites with a `dungeon` row holding a kind-1 prize of an evil artifact; `ref` = the smallest such artifact id | by the dungeon's origin | that artifact's prize `source_event` | 0 |
| 13 | `wild` | patches (6.4) | wild | the stored mood row's `event`, else 0 | 0 |
| 14 | `crossing` | broken bridges (5.1) | crossing | the road's `ending_event` | 0 |

h(s) for a history site s: its `ending_event` when `ended_year` is not NULL, else its settlement's `ruin_event` when that settlement is ruined, else its `origin_event`. Anchors 4, 5, 6, 8, 10 and 12 also require the site's `settlement` (when > 0) to be ruined; for the others the clear-cell rule alone keeps creatures out of living towns (R-10).

**Site god** (for `camp`): temple, the cult god (4.5); shrine, its `divine_mark`'s `god`; sanctum, its origin event's `god` participant (P6-05 4.2); relic, the artifact's god; 0 for the other anchors.

**Prize classes** of a dungeon site (for `prize`): over its `dungeon_prize` rows, kind 1 → its `artifact_kind.class` (1 arms … 5 staff), kind 3 → `subkind` (1 … 5), kind 4 → `subkind` + 5 (6 coin, 7 jewels, 8 plate, 9 ore, 10 offerings), kind 2 → 11 hoard; as a bit mask, bit c for class c.

### 5.1 Broken bridges

For each `road` with `ended_year` not NULL, ascending id: walk its chain (`RoadIndex`); a **bridge run** is a maximal run of consecutive chain cells each with `water` 2 or 3, or with `water` 1 and `river` ≥ `bridge_river_class`. The anchor cell of run r (numbered 0, 1, … along the chain) is the run's cell at index ⌊len / 2⌋. Ferry crossings (`trace` 4) are not bridges. `ref` = the road id.

### 5.2 Roles and who may take a site

| `role` | When |
| --- | --- |
| 1 tenant | a site with a `dungeon` row whose `inhabitant_type` is 0 |
| 2 successor | a site with a `dungeon` row whose `inhabitant_type` is 6 or 7; the creature's `nature` is not `undead` (Paul, P6-07b: no more undead; and the dens' dead give way) |
| 3 haunt | a site with no `dungeon` row (anchors 1, 2, 3, 8, 9, 11 without one) |
| 4 wild | anchor 13 |
| 5 crossing | anchor 14 |

A site whose `dungeon` row has `inhabitant_type` 1 to 5 is never a candidate. At most one creature place per site and per cell (the first placed wins).

## 6. Creatures: choice

### 6.1 Candidates of an anchor

For an anchor instance A with cell c: the candidate list C(A) holds, for each creature kind k in ascending id, the **best rule** of k that matches A: a rule matches when its `anchor` is A's anchor and every filter holds (10.3) at c, A's site, god, prize classes and strength. Best = the largest **effective weight** w(k, r) = `weight` × (`prize_fit_permille` div 1000 when the rule has a `prize` filter and it matched, else 1) × (`new_kind_permille` div 1000 when no place of k exists yet, else 1), checked arithmetic; ties by smaller rule `seq`. Then remove from C(A): kinds at their cap (6.5); kinds with a place within cheb `kind_gap_cells` of c; for role 2, kinds of nature `undead`. The effective weight is recomputed when C(A) is built (so "no place yet" sees the places made before A).

### 6.2 Pass S: sites (streams 174 to 176)

Every site of anchors 1 to 12 that is a candidate (5, 5.2), ascending site id (history ids are below derived ids). A site matching several anchors (a den holding an evil relic is both 7 and 12) gathers the rules of all of them into one C(A). If C(A) is empty, skip. The fill chance f is `successor_permille` for role 2, else the field `fill_<class>` of the site's class (5). If `chance(draw(K_P, 1, s, 0, 0), f)` fails, skip (the site stays a floor candidate, 6.6). Else the kind is `weighted(draw(K_K, 1, s, 0, 0), [w(k, r)])` over C(A) in ascending kind id; `count` = `group_min` + (draw(K_N, 1, s, 0, 0) mod (`group_max` − `group_min` + 1)).

### 6.3 Pass B: broken bridges

Each bridge run (road ascending, run ascending): as 6.2 with keys (2, road, run, 0), fill `fill_crossing`.

### 6.4 Pass W: the wild

The map is cut into **patches** of `patch_cells` × `patch_cells` cells (the last row and column clipped), index p = py × ⌈N / patch_cells⌉ + px, visited ascending. For each wild rule r of each kind k: Q(r, p) = the clear cells of p meeting r's cell filters (10.3); r qualifies in p when |Q| ≥ r's `min_cells`; its **representative cell** is the cell of Q nearest (squared distance) to (⌊mean x⌋, ⌊mean y⌋) of Q, ties by smaller index. C(p) is built as 6.1 from the qualifying rules, with the gap test at each kind's own representative cell. Fill `fill_wild`; keys (3, p, 0, 0); the place's cell is the chosen rule's representative cell; skipped when that cell is taken.

### 6.5 Caps

cap(k) = `world_max` × max(1, N² div 1048576) when `world_max` > 0 (so the same density at 2048 as at 1024), else none.

### 6.6 The floor ("no boring worlds", no draw)

After pass W, with P the places made: the world needs |P| ≥ `floor_places`, distinct kinds ≥ `floor_kinds` and places of `temper` other than hostile ≥ `floor_gentle`. While one of the three is short: U = every anchor instance of passes S, B and W (in pass order, then their own order) with no place, and for each its candidate list built as 6.1 at this moment; the floor takes the first (instance, kind) in the order:

1. while kinds are short, a kind with no place first;
2. while gentle places are short, a kind whose `temper` is not hostile first;
3. larger effective weight;
4. pass S, B, W; then the instance's own order; then smaller kind id.

It places that kind there with `count` = `group_min`, `floor` 1, no draw, and repeats. When U offers nothing, it stops; `creatures.floor_added` counts the floor's places and `creatures.floor_short_places`, `_kinds`, `_gentle` the shortfalls (0 when met). Every floor place still matches a rule, so it is explained like any other.

### 6.7 What each place stores (13.1)

`kind`, `role`, `anchor`, `rule` (the matched rule's `seq`), `site` (0 for wild and crossing), `ref` (the road for a crossing, the artifact for a relic anchor, else 0), `region` (the `region` layer at the cell; ≥ 1 by the clear and water rules), (x, y), `count`, `event` (5's column), `mood` (7.1), `floor`.

## 7. Explanation and ordering

### 7.1 The mood of a place

When the matched rule's `mood` is corrupted, enchanted or hallowed: the smallest id of a `land_mood` row of that mood that holds at E and covers the cell; `blight_core`: the smallest C1 row whose core holds the cell; with a `focus`, the smallest focus row of that source covering the cell. Otherwise 0. For anchor 13 the place's `event` is that row's `event` (0 when `mood` is 0).

### 7.2 Row order

Places are numbered in the order they are made (passes S, B, W, then the floor). This is also ascending (pass, instance order) with the floor's rows last.

## 8. For the runtime, P6-09 and the 3D track

| Who | Reads | How |
| --- | --- | --- |
| Runtime: encounters | who lives in a dungeon: the creature tenant or successor, else the dungeon's inhabitant; haunts and wild dwellers by cell; `temper` (a unicorn or a tree warden may be glad news); `count` | `CreatureIndex::occupant_of`, `at_cell`, `kind` |
| Runtime and lore | why it is there: anchor, rule, site, event, mood | `creature_why_text` (14.3) |
| P6-09 site plans | the occupant of each site, to lay out the place around it | `occupant_of` |
| 3D track | moods per cell and year, cores (blighted waste: dead ground), foci for motes, the kind of a source for colours and hours | `LandMoodIndex::at_cell`, `mood_covers`, `foci` |
| Hooks (P6-10) | creature places as hook targets | deferred (25 R-12) |

The record answers "what lives here, why, and what mood lies on this ground" without replaying history.

# Part 2. Data

## 9. Data kind `creature` (`game/data/creatures/`)

Open ids (the TOML key, lower-case ASCII and `_`), **not required** (a data root without the directory has no creature kinds; the stage then writes `creature_kind` and `creature_rule` empty and no places, and the floor reports its shortfall). One file per kind.

| Field | Type | Meaning |
| --- | --- | --- |
| `name` | string(32, display name grammar) | "Hydra" |
| `plural` | string(32, the beast plural grammar) | "hydras" |
| `noun` | string(48, the monster noun grammar) | "a hydra of the deep fen" |
| `nature` | enum `beast`, `monster`, `undead`, `spirit`, `fey`, `construct`, `warped`, `holy` | codes 1 to 8 |
| `temper` | enum `hostile`, `wary`, `friendly` | codes 1 to 3; not every creature is an enemy |
| `might` | int(1, 10000000) | for the runtime; reported |
| `group_min`, `group_max` | int(1, 64) each | how many dwell together |
| `world_max` | int(0, 64), optional, default 0 | cap per 1024² cells (6.5); 0 none |
| `places` | array(1, 8) of rule records (10.2) | where it dwells |

Data checks (kind check `creature_values`; all failing messages joined by `; `, P6-04 L-S4's form): `group_min <a> is above group_max <b>`; per rule (10.4).

## 10. Rules

### 10.1 Anchor words

`battlefield`, `barrow`, `tomb`, `fortress`, `mine`, `lair`, `den`, `temple`, `shrine`, `sanctum`, `tower`, `relic`, `wild`, `crossing` (codes 1 to 14, 5).

### 10.2 Rule record

| Field | Type, default | Condition (absent: no condition) |
| --- | --- | --- |
| `anchor` | enum 10.1, required | |
| `weight` | int(1, 1000), required | |
| `biomes` | array(0, 12) of biome keys | the cell's biome is one of them |
| `height_min`, `height_max` | int(−1000, 5000) m, defaults −1000 and 5000 | `height_min` ≤ h_m(c) ≤ `height_max` |
| `rock` | array(0, 6) of `bare`, `boulder`, `buttress`, `pavement`, `jointed`, `scree` | c is a rock cell and its district's character is listed |
| `timber_min` | int(0, 255), default 0 | `timber` ≥ |
| `water` | enum `any`, `dry`, `river`, `lake`, `lake_shore`, `coast`; default `dry` for `wild`, else `any` | dry: `water` 0; river: `water` 1 and `river` ≥ `river_class_min`; lake: `water` 2 in a lake of at least `lake_cells_min` cells; lake_shore: `water` 0 with an 8-neighbour in such a lake; coast: `water` 0 with an 8-neighbour of `water` 3 |
| `mood` | enum `any`, `none`, `corrupted`, `enchanted`, `hallowed`, `blight_core`; default `any` | none: no mood row holding at E covers c; the three moods: some row of it does; blight_core: c is in some C1 core |
| `focus` | enum `any`, `ring`, `grove`, `spring`; default `any` | c is covered by a focus row of that source |
| `camp` | enum `any`, `good`, `neutral`, `evil`, `not_evil`; default `any` | the site god's camp (not_evil: camp 0 or 1, or no god) |
| `profane` | enum `any`, `no`, `yes`; default `any` | the shrine's `divine_mark` `profane` value |
| `prize` | array(0, 11) of `arms`, `armour`, `regalia`, `relic`, `staff`, `coin`, `jewels`, `plate`, `ore`, `offerings`, `hoard` | the site's prize classes include one |
| `strength_min` | int(0, 1000000000), default 0 | the anchor's strength (5) ≥ |
| `min_cells` | int(1, 16384), default 64 | `wild` only: qualifying cells in the patch (6.4) |

The cell filters are `biomes`, `height_*`, `rock`, `timber_min`, `water`, `mood`, `focus`; they apply at the anchor's cell for every anchor.

### 10.3 Filters as stored (`creature_rule`, 13.3)

`biomes` a mask, bit b for biome code b (codes 1 to 62); `rock` a mask, bit (character code + 1); `water` 0 any … 5 coast; `mood` 0 any, 1 none, 2 corrupted, 3 enchanted, 4 hallowed, 5 blight_core; `focus` 0 any, 1 ring, 2 grove, 3 spring; `camp` 0 any, 1 good, 2 neutral, 3 evil, 4 not_evil; `profane` 0 any, 1 no, 2 yes; `prize` a mask, bit c for class c (5). Defaults resolved (a wild rule stores `water` 1).

### 10.4 Rule checks (messages prefixed `places[<i>]: `)

`height_min <a> is above height_max <b>`; `biome <key> is not a biome`; `biome <key> has code <c> above 62`; `focus needs mood enchanted`; `prize needs a dungeon anchor` (anchors 2 to 8, 10, 12; at 2, 3 and 8 it matches only sites with a dungeon row); `camp needs a temple, shrine, sanctum or relic anchor`; `profane needs a shrine anchor`; `strength_min needs a battlefield, barrow or mine anchor`; `min_cells needs the wild anchor`; `two rules of one anchor with the same filters`.

## 11. Shipped roster (27 kinds) and tuning

### 11.1 Roster

Places as rules (`;` separates rules; w weight; filters in brackets). Biome groups: **wood** = `temperate_forest`, `wet_woodland`; **fen** = `fen`, `marsh`.

| Key, name | Nature, temper, might, group, cap | Places | Why |
| --- | --- | --- | --- |
| `barrow_wight` Barrow wight | undead, hostile, 600, 1–3 | barrow w600 [strength_min 400]; tomb w300 | the old dead of great battles and old graves |
| `ghoul` Ghoul | monster, hostile, 400, 3–8 | battlefield w500 [strength_min 1000]; fortress w300; barrow w200 | corpse-eaters where many fell |
| `carrion_crow` Great carrion crow | beast, wary, 80, 6–20 | battlefield w800 [strength_min 200]; fortress w100 | birds grown too large on the dead |
| `walking_thorn` Walking thorn | warped, hostile, 900, 1–4 | wild w600 [mood corrupted, biomes wood heath, min_cells 16]; sanctum w200 [camp evil] | trees twisted by evil that walk |
| `blight_hound` Blight hound | warped, hostile, 500, 3–6 | wild w800 [mood blight_core, min_cells 8]; wild w300 [mood corrupted, min_cells 16]; den w400 [mood corrupted]; lair w200 [mood corrupted] | beasts warped by the blight |
| `tree_warden` Tree warden | spirit, wary, 3000, 1 | wild w500 [mood enchanted, biomes wood]; wild w200 [biomes wood, timber_min 200, min_cells 400] | old forests, faerie ones above all |
| `unicorn` Unicorn | fey, friendly, 1500, 1, cap 2 | wild w600 [mood enchanted, focus grove, min_cells 1]; wild w150 [mood hallowed, biomes wood, min_cells 4] | the heart of an enchanted wood |
| `white_stag` White stag | fey, friendly, 300, 1, cap 1 | wild w400 [mood enchanted, min_cells 16]; wild w100 [biomes wood, timber_min 200, min_cells 256] | the one white stag of the world's oldest wood |
| `wisp` Wisp | spirit, wary, 50, 2–6 | wild w500 [biomes fen, min_cells 64]; wild w400 [mood enchanted, focus spring, min_cells 1]; crossing w200 [biomes fen] | lights over fen water |
| `hydra` Hydra | monster, hostile, 4000, 1, cap 2 | wild w300 [biomes fen, min_cells 512]; lair w400 [biomes fen] | great fens |
| `fen_hag` Fen hag | monster, hostile, 1200, 1–3 | wild w400 [biomes fen wet_woodland, min_cells 128]; sanctum w200 [biomes fen wet_woodland]; fortress w200 [biomes fen] | hags of the fens |
| `drowned_dead` Drowned dead | undead, hostile, 500, 3–8 | crossing w600; battlefield w400 [biomes fen, strength_min 500] | those lost at a broken bridge or in a fen battle |
| `griffin` Griffin | beast, wary, 1800, 1–3 | wild w500 [height_min 450, rock buttress bare jointed, min_cells 32]; lair w500 [height_min 350] | eyries on high crags |
| `roc` Roc | beast, hostile, 5000, 1, cap 2 | wild w400 [height_min 650, min_cells 16]; lair w300 [height_min 550] | the highest peaks |
| `basilisk` Basilisk | monster, hostile, 2000, 1 | wild w400 [height_min 300, rock scree pavement bare, min_cells 32]; mine w300 [strength_min 2] | stone-skinned, on bare high rock and in deep mines |
| `water_horse` Water horse | spirit, hostile, 900, 1 | wild w400 [water river, min_cells 8]; wild w200 [water lake_shore, min_cells 8] | rivers and lake shores |
| `lake_serpent` Lake serpent | monster, hostile, 3500, 1, cap 3 | wild w600 [water lake, min_cells 128]; wild w200 [water coast, min_cells 64] | great lakes and coasts |
| `selkie` Selkie | fey, wary, 300, 1–4 | wild w500 [water coast, min_cells 32] | seal-folk of the shore |
| `bound_elemental` Bound elemental | construct, hostile, 2500, 1 | tower w700; fortress w300 [prize staff] | a caster's servant left behind |
| `animated_armour` Animated armour | construct, hostile, 1000, 2–6 | fortress w500 [prize arms armour regalia]; tower w300; tomb w300 [prize arms armour] | arms that keep their watch |
| `misbegotten` Misbegotten | warped, hostile, 700, 1–4 | tower w400 | a caster's failed experiments |
| `gargoyle` Gargoyle | construct, hostile, 1200, 2–4 | temple w700; sanctum w300 [camp not_evil]; shrine w200 [profane yes] | stone guardians of fallen temples |
| `forsaken_warden` Forsaken warden | holy, wary, 2500, 1 | temple w500 [camp not_evil, prize relic offerings]; shrine w400 [camp good, profane no]; wild w100 [mood hallowed, min_cells 4] | a guardian the god left behind |
| `relic_thrall` Relic thrall | warped, hostile, 800, 2–6 | relic w1000 | creatures slowly changed by an evil relic |
| `deep_crawler` Deep crawler | monster, hostile, 900, 2–5 | mine w600 | what moves into an empty mine |
| `great_bat` Great bat | beast, wary, 60, 8–30 | mine w400; lair w200; wild w100 [rock buttress jointed, min_cells 64] | caves and crags |
| `shade` Shade | spirit, hostile, 700, 1–3 | sanctum w600 [camp evil]; fortress w200 [mood corrupted]; wild w100 [mood corrupted, min_cells 16] | dark sanctums and corrupted ruins |

Two of 27 are undead; nine are not hostile. Names, plurals and nouns are data and may change without touching a rule (Q-P6-08a-1). The `noun` of each is written by the engineer within the grammar ("a hydra of the deep fen", "the drowned dead of the old crossing", …).

### 11.2 Tuning `derive.moods` (`game/data/derive/moods.toml`; all required, in this order; `MoodsTuning{}` equals the file)

| Field | Type | Shipped | Meaning |
| --- | --- | --- | --- |
| `blight_core_permille_1`, `_2`, `_3` | int(0, 1000) | 250, 350, 450 | C1 core share of the mark radius (120 m, 280 m, 576 m) |
| `relic_rest_radius` | int(1, 64) | 4 | C6 |
| `restless_radius` | int(1, 64) | 3 | C7 |
| `fae_wood_years` | int(1, 12000) | 400 | N1 |
| `fae_wood_cells` | int(1, 100000) | 64 | N1 least woodland cells |
| `fae_town_years` | int(1, 12000) | 100 | N2 |
| `fae_town_base`, `fae_town_unit`, `fae_town_max` | int(1, 64), int(1, 100000), int(1, 128) | 4, 50, 16 | N2 radius by span |
| `fae_refuge` | int(0, 1) | 1 | N3 on |
| `tower_radius` | int(1, 64) | 5 | N4 |
| `relic_fair_radius` | int(1, 64) | 3 | N5 |
| `focus_cells` | int(1, 100000) | 400 | woodland cells per focus |
| `focus_max` | int(0, 16) | 4 | foci per region |
| `focus_gap_cells` | int(0, 256) | 12 | |
| `focus_radius` | int(1, 16) | 2 | |
| `grove_timber_min` | int(0, 255) | 180 | F2 |
| `ring_rise_mm` | int(0, 100000) | 1500 | F1 |
| `shrine_radius` | int(1, 64) | 6 | H1 |
| `temple_years` | int(1, 12000) | 300 | H2 |
| `temple_base`, `temple_unit`, `temple_max` | as N2's | 4, 100, 12 | H2 radius by span |
| `bless_radius` | int(1, 64) | 6 | H3 |

28 fields. Data check `moods_radii`: `fae_town_base <a> is above fae_town_max <b>`, `temple_base …`, and `blight_core_permille_1 <a> is above blight_core_permille_2 <b>`, `_2` above `_3`.

### 11.3 Tuning `derive.creatures` (`game/data/derive/creatures.toml`)

| Field | Type | Shipped | Meaning |
| --- | --- | --- | --- |
| `patch_cells` | int(8, 128) | 32 | 512 m patches |
| `town_clear_cells` | int(0, 256) | 16 | clear cells (2) |
| `kind_gap_cells` | int(0, 1024) | 24 | 6.1 |
| `fill_battlefield`, `fill_barrow`, `fill_tomb`, `fill_fortress`, `fill_mine`, `fill_lair`, `fill_den`, `fill_temple`, `fill_shrine`, `fill_sanctum`, `fill_tower`, `fill_crossing`, `fill_wild` | int(0, 1000) each | 150, 400, 600, 500, 700, 700, 1000, 600, 300, 600, 700, 300, 60 | per mille, 6.2 to 6.4 |
| `successor_permille` | int(0, 1000) | 600 | role 2 chance |
| `prize_fit_permille` | int(1000, 10000) | 3000 | 6.1 |
| `new_kind_permille` | int(1000, 10000) | 2000 | 6.1 |
| `river_class_min` | int(1, 15) | 3 | `water` river |
| `lake_cells_min` | int(1, 1000000) | 64 | `water` lake, lake_shore |
| `bridge_river_class` | int(1, 15) | 4 | 5.1 |
| `floor_places`, `floor_kinds`, `floor_gentle` | int(0, 1000), int(0, 64), int(0, 64) | 12, 6, 1 | 6.6 |

27 fields. All shipped values are first proposals; calibration (21) may move the `fill_*`, `successor_permille` and the mood years once.

Both ids are required in every data root that has the kind `derive` (the test roots `geo`, `geo-small`, `worldgen/tests/data/routes`, `sites`, `marks`, `prizes`, … gain the shipped files; `worldgen/tests/data/creatures` the fixture of 23.4). Loader messages as P6-04 10.

# Part 3. Schema, readers and checks

## 12. Streams

| # | Name | Key (w0, a, b, k) | Section |
| --- | --- | --- | --- |
| 173 | `derive.moods.focus` (K_F) | (1, region, j, 0) | 4.4 |
| 174 | `derive.creatures.fill` (K_P) | (1, site, 0, 0), (2, road, run, 0), (3, patch, 0, 0) | 6.2 to 6.4 |
| 175 | `derive.creatures.kind` (K_K) | the same keys | 6.2 |
| 176 | `derive.creatures.count` (K_N) | the same keys | 6.2 |

Appended to the registry (176 streams). Keyed only; no earlier draw moves.

## 13. Schema 33

### 13.1 DDL (hard rule 7)

Every table of schema 32 unchanged. Four tables, created last, in this order:

```sql
CREATE TABLE land_mood (id INTEGER PRIMARY KEY, mood INTEGER NOT NULL, source INTEGER NOT NULL, parent INTEGER NOT NULL, region INTEGER NOT NULL, x INTEGER NOT NULL, y INTEGER NOT NULL, radius INTEGER NOT NULL, core INTEGER NOT NULL, ground INTEGER NOT NULL, from_year INTEGER NOT NULL, to_year INTEGER, event INTEGER NOT NULL, cause INTEGER NOT NULL, strength INTEGER NOT NULL) STRICT
CREATE TABLE creature_kind (id INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, name TEXT NOT NULL, plural TEXT NOT NULL, noun TEXT NOT NULL, nature INTEGER NOT NULL, temper INTEGER NOT NULL, might INTEGER NOT NULL, group_min INTEGER NOT NULL, group_max INTEGER NOT NULL, world_max INTEGER NOT NULL) STRICT
CREATE TABLE creature_rule (kind INTEGER NOT NULL, seq INTEGER NOT NULL, anchor INTEGER NOT NULL, weight INTEGER NOT NULL, biomes INTEGER NOT NULL, height_min INTEGER NOT NULL, height_max INTEGER NOT NULL, rock INTEGER NOT NULL, timber_min INTEGER NOT NULL, water INTEGER NOT NULL, mood INTEGER NOT NULL, focus INTEGER NOT NULL, camp INTEGER NOT NULL, profane INTEGER NOT NULL, prize INTEGER NOT NULL, strength_min INTEGER NOT NULL, min_cells INTEGER NOT NULL, PRIMARY KEY (kind, seq)) STRICT, WITHOUT ROWID
CREATE TABLE creature_place (id INTEGER PRIMARY KEY, kind INTEGER NOT NULL, role INTEGER NOT NULL, anchor INTEGER NOT NULL, rule INTEGER NOT NULL, site INTEGER NOT NULL, ref INTEGER NOT NULL, region INTEGER NOT NULL, x INTEGER NOT NULL, y INTEGER NOT NULL, count INTEGER NOT NULL, event INTEGER NOT NULL, mood INTEGER NOT NULL, floor INTEGER NOT NULL) STRICT
```

Row order: `land_mood` ascending id (4.6); `creature_kind` ids 1 … n in ascending byte order of `key`; `creature_rule` ascending (`kind`, `seq`), `seq` 1 … the rule's 1-based place in `places`; `creature_place` ascending id (7.2). Empty in a world without the stage that writes them (`land_mood`: `moods`; the other three: `creatures`). The empty world grows by four pages. `SCHEMA_VERSION`, `PRAGMA user_version`, `meta.schema_version` 33; readers refuse 32. `schema.md` gains the DDL, codes and a changelog row (P6-05's missing `land_mark` DDL may be added in the same edit).

### 13.2 Codes

`land_mood.mood` 1 to 3; `source` 1 to 18 (4.1); `ground` 0, 1; `radius` 0 to 128; `core` 0 to `radius`. `creature_kind.nature` 1 beast … 8 holy; `temper` 1 hostile, 2 wary, 3 friendly. `creature_place.role` 1 tenant, 2 successor, 3 haunt, 4 wild, 5 crossing; `anchor` 1 to 14; `floor` 0, 1. No code of an existing column changes.

### 13.3 Meta keys

`moods.<field>` for the 28 fields of 11.2, `moods.foci_short`, `moods.bless_unplaced` (30 keys, in every world that ran `moods`); `creatures.<field>` for the 27 fields of 11.3, `creatures.floor_added`, `creatures.floor_short_places`, `creatures.floor_short_kinds`, `creatures.floor_short_gentle` (31 keys, in every world that ran `creatures`). Canonical decimal, in key order; missing or not canonical is `meta_value_invalid`. The reader recomputes from them and the stored rule rows.

### 13.4 `hash --detail` lines that move

Against 0.56.0 on the same seed: `file`, `schema`, `table meta`, and the four new `table` lines. **No other line moves** (`dungeon`, `dungeon_prize`, `derived_site`, `site_layout`, `event_site`, `land_mark`, `road`, the plan tables, `quest_hook`, every layer, every history table). Both history reports differ only in `generator_version`.

## 14. Readers

### 14.1 `LandMoodIndex` (`worldgen/inspect/land_mood_index.hpp`)

```cpp
struct LandMoodRow { std::int64_t id; int mood, source; std::int64_t parent, region; std::int32_t x, y, radius, core; int ground;
                     std::int64_t from_year; std::optional<std::int64_t> to_year; std::int64_t event, cause, strength; };
struct MoodAt { bool corrupted, enchanted, hallowed, core; std::int64_t focus; };   // focus: the smallest focus row id covering, 0 none
class LandMoodIndex {
public:
    static db::Result<LandMoodIndex> load(const db::WorldReader&, const history::LoadedHistory*, const SiteIndex*,
                                          const LandMarkIndex*);       // runs land_mood_tables_problem
    static LandMoodIndex from_rows(std::vector<LandMoodRow>, std::vector<std::uint16_t> region_layer,
                                   std::vector<std::uint8_t> biome_layer, std::vector<std::uint8_t> woodland, std::int32_t n);
    bool has_moods() const;
    const std::vector<LandMoodRow>& rows() const;                       // ascending id
    const LandMoodRow* row(std::int64_t id) const;
    std::vector<std::int64_t> at_cell(std::int32_t x, std::int32_t y, std::int64_t year) const;  // rows holding at year, covering, ascending id
    MoodAt mood_at(std::int32_t x, std::int32_t y, std::int64_t year) const;
    std::vector<std::int64_t> foci() const;                             // F1 to F3 rows, ascending id
    std::vector<std::int64_t> of_cause(int source, std::int64_t cause) const;
};
bool mood_covers(const LandMoodRow&, std::int32_t x, std::int32_t y, std::span<const std::uint16_t> region_layer,
                 std::span<const std::uint8_t> biome_layer, std::span<const std::uint8_t> woodland, std::int32_t n);
bool mood_core_covers(const LandMoodRow&, std::int32_t x, std::int32_t y);
std::string_view mood_word(int);          // "corrupted", "enchanted", "hallowed"
std::string_view mood_source_word(int);   // "blight", "horror's land", "dark sanctum", "hold lost", "cursed relic", "cursed relic at rest",
                                          // "restless dead", "fae wood", "fae town", "fae refuge", "tower", "relic at rest",
                                          // "ring", "grove", "spring", "sacred shrine", "old temple", "blessing"
```

Sorted vectors and a bounding-box list as `LandMarkIndex`; no unordered container.

### 14.2 `CreatureIndex` (`worldgen/inspect/creature_index.hpp`)

```cpp
struct CreatureKindRow { std::int64_t id; std::string key, name, plural, noun; int nature, temper; std::int64_t might; int group_min, group_max, world_max; };
struct CreatureRuleRow { std::int64_t kind; int seq, anchor, weight; std::int64_t biomes; int height_min, height_max, rock, timber_min,
                         water, mood, focus, camp, profane; std::int64_t prize, strength_min; int min_cells; };
struct CreaturePlaceRow { std::int64_t id, kind; int role, anchor, rule; std::int64_t site, ref, region; std::int32_t x, y;
                          int count; std::int64_t event, mood; int floor; };
struct Occupant { int type; std::int64_t id; };   // type: 0 none; 1..7 the dungeon's inhabitant_type with its inhabitant; 8 a creature place id
class CreatureIndex {
public:
    static db::Result<CreatureIndex> load(const db::WorldReader&, const history::LoadedHistory*, const SiteIndex*,
                                          const LandMoodIndex*, const RoadIndex*, const RockIndex*, const PlanIndex*);
    bool has_creatures() const;
    const std::vector<CreatureKindRow>& kinds() const;
    const CreatureKindRow* kind(std::int64_t id) const;
    std::vector<const CreatureRuleRow*> rules_of(std::int64_t kind) const;
    const std::vector<CreaturePlaceRow>& places() const;              // ascending id
    const CreaturePlaceRow* place(std::int64_t id) const;
    const CreaturePlaceRow* of_site(std::int64_t site) const;          // 0 or 1 per site
    std::vector<std::int64_t> at_cell(std::int32_t x, std::int32_t y) const;
    std::vector<std::int64_t> in_region(std::int64_t region) const;
    std::vector<std::int64_t> of_kind(std::int64_t kind) const;
    Occupant occupant_of(std::int64_t site) const;   // a tenant or successor place, else the dungeon's inhabitant, else none
};
std::string_view creature_nature_word(int);   // "beast", "monster", "undead", "spirit", "fey", "construct", "warped", "holy"
std::string_view creature_temper_word(int);   // "hostile", "wary", "friendly"
std::string_view creature_anchor_word(int);   // 10.1
std::string_view creature_role_word(int);     // "tenant", "successor", "haunt", "wild", "crossing"
std::string creature_why_text(const CreatureIndex&, const SiteIndex&, const LandMoodIndex&, const CreaturePlaceRow&);
```

Places exist at every year shown (they describe the land at E); the viewer shows them at every year from the latest of `event`'s year and the site's `origin_year`.

### 14.3 `creature_why_text`

`<count> <plural, or name when count 1> (<temper word>), <role phrase>[, <mood phrase>][ (floor)]`: role phrase by anchor: battlefield `on the battlefield of e<event>`; barrow, tomb `at the <barrow|tomb> s<site>`; fortress, mine, lair, den, temple, sanctum `in the <fallen fortress|abandoned mine|empty lair|den|fallen temple|sanctum> s<site>`, with `, after <inhabitant word>` for a successor; shrine `at the <sacred|profane> shrine s<site>`; tower `in the abandoned tower s<site>`; relic `drawn to a<ref>`; wild `in the wild: <biome name>[ at <h> m][ on <rock character>]`; crossing `at the broken bridge of road r<ref>`. Mood phrase: `<mood word> ground (<source word>)`, or `the heart of a blight`, or `at a fae <ring|grove|spring>`. Integers only; the text is part of the viewer and report contract.

## 15. Reader checks

### 15.1 `land_mood_tables_problem` (`mood_checks.cpp`), in order, prefix `land_mood: `

| # | Check | Message |
| --- | --- | --- |
| LD0 | rows only when `moods` ran; then a history and land marks exist | `rows in a world without moods` |
| LD1 | ids 1, 2, … ascending, no gap | `md<id> is out of place` |
| LD2 | `mood` 1 to 3 and the mood of `source`; `source` 1 to 18; `radius` 0 to 128; 0 ≤ `core` ≤ `radius`, `core` > 0 only for C1; `ground` 1 only for N1; `region` a region id; (x, y) inside; `to_year` NULL or > `from_year`; `strength` ≥ 0 | `md<id> has a bad value` |
| LD3 | `parent` 0 except F1 to F3, whose parent is a smaller id of source N1 with the same `region` | `md<id> has a bad parent` |
| LD4 | point row: `radius` ≥ 1, `region` the layer at (x, y); region row: `radius` 0 at the region's seed | `md<id> has a bad place` |
| LD5 | the rows are exactly the intents of 4 with the meta tuning, the stream-173 draws and the order of 4.6 | `<source word> <cause> has <n> moods`; `md<id> has bad values`; `rows out of order at md<id>` |
| LD6 | `moods.foci_short`, `moods.bless_unplaced` equal the recomputation | `meta: moods.<key> is <v> and does not fit the moods` |

### 15.2 `creature_tables_problem` (`creature_checks.cpp`), prefix `creature: `

| # | Check | Message |
| --- | --- | --- |
| CP0 | rows of the three tables only when `creatures` ran; then `moods` ran | `rows in a world without creatures` |
| CP1 | `creature_kind` ids 1 … n ascending `key`; values in 9's ranges, `group_min` ≤ `group_max` | `kind k<id> is out of place` / `kind k<id> has a bad value` |
| CP2 | `creature_rule`: every kind has 1 to 8 rules, `seq` 1 …; values in 10.3's ranges; 10.4's checks hold | `rule k<kind>.<seq> has a bad value` |
| CP3 | `creature_place` ids contiguous ascending; `kind` exists; `rule` is a rule of that kind whose `anchor` equals `anchor`; `role` 1 to 5; `count` in [`group_min`, `group_max`] (= `group_min` when `floor` 1) | `place p<id> has a bad value` |
| CP4 | place: (x, y) inside, `region` the layer there; a site anchor names an existing site of the anchor's kind at its cell; a crossing names an ended road whose chain holds the cell; wild and crossing have `site` 0 | `place p<id> has a bad place` |
| CP5 | role: as 5.2 against the stored `dungeon` row; never on `inhabitant_type` 1 to 5; successor not `undead`; one place per site and per cell | `place p<id> has a bad role` |
| CP6 | `event` and `mood` as 5 and 7.1 | `place p<id> is not explained` |
| CP7 | the rows are exactly those of 6 (all passes, draws, caps, gaps, floor) with the meta tuning and the stored rules | `places disagree at p<id>` (or `at the end` for a missing row) |
| CP8 | the four floor keys equal the recomputation | `meta: creatures.<key> is <v> and does not fit the places` |

Both readers (the digest reader's derived path and the index `load`) give the same first error; `load` runs `land_mood_tables_problem` then `creature_tables_problem`.

## 16. Determinism notes (for the auditor)

- Integer arithmetic only; squares in `checked_mul`; heights through `height_mm`; no floating point anywhere, drawing included.
- Draws: streams 173 to 176, keyed by region, site, road, run and patch ids; `weighted` over lists in ascending id or index.
- Order: sources and anchors in ascending id of their table; patches ascending; the floor's order total (6.6, ending in kind id); sorts are `std::stable_sort` on total orders.
- Sequential effects (caps, gaps, "no place yet") depend only on the order above, which is fixed.
- Inputs are rows committed in the same run, read through the readers (P6-03 audit D2).
- No REAL column; no unordered container, pointer value, clock or thread count in any output. The lint rule `history-sequential-rng` covers `worldgen/src/derive/`.

# Part 4. Report and drawing

## 17. World report v16

Header `# worldgen report v16`; every v15 line unchanged. Appended after the last v15 section, each only when its stage ran:

```
[moods]
moods = <rows>
by_mood = <c>/<e>/<h>
by_source = <1>/.../<18>
region_moods = <rows with radius 0>
foci = <F1>/<F2>/<F3>
blight_cores = <C1 rows>/<cells in some core>
ended = <rows with to_year>
covered_land_permille = <c>/<e>/<h>/<any>          (cells with region layer > 0 covered at E, x 1000 div land cells)
foci_short = <moods.foci_short>
bless_unplaced = <moods.bless_unplaced>
[creatures]
kinds = <creature_kind rows>/<creature_rule rows>
places = <rows>
by_role = <1>/<2>/<3>/<4>/<5>
by_anchor = <1>/.../<14>
by_temper = <hostile>/<wary>/<friendly>
by_nature = <1>/.../<8>
kinds_placed = <distinct kinds>
undead_places = <places of nature undead>
dungeons_occupied = <dungeons with occupant_of != none>/<dungeons>
dungeons_undead = <occupied dungeons whose occupant is type 5, a type 7 of a monster_kind with wake dead, or an undead creature>
mines_empty = <mine dungeons with no occupant>/<mine dungeons>
lairs_empty = <lair dungeons (origin 5) with no occupant>/<lair dungeons>
floor = <floor_added>/<short_places>/<short_kinds>/<short_gentle>
```

Zero denominators print 0. Part of the cross-platform contract.

## 18. Drawing (`src/inspect/creatures_draw.cpp`)

- **`draw_land_moods`** (`MarkerOptions::moods`, default true), before `draw_land_marks`. Per cell, the shown mood is the first holding row covering it by priority corrupted, hallowed, enchanted, point rows before region rows, then smallest id. An **edge cell** (some 4-neighbour inside the map not covered by a row of the same mood) is tinted at a = 10 of 16, an interior cell only where (x − y) mod 4 = 0 at a = 6 (a hatch the other way from region marks), by P6-05 14.1's formula; a C1 core cell where x mod 2 = 0 and y mod 2 = 0 is tinted `MOOD_COLOUR_CORE` (60, 50, 40) at a = 10. Colours `MOOD_COLOUR_CORRUPTED` (130, 30, 150), `_ENCHANTED` (40, 170, 150), `_HALLOWED` (230, 200, 90). Open sea (`region` 0) is untouched.
- **Glyph 35 `focus`**: radius 2, the cells with max(|dx|, |dy|) = 2 that are not corners, fill enchanted colour, P6-04 16.1's outline; one per focus row at its cell.
- **Glyph 34 `creature`** (`MarkerOptions::creatures`, default true): radius 3, the cells with |dx| + |dy| = 3 and the centre; fill by temper: hostile (170, 40, 30), wary (210, 150, 40), friendly (60, 170, 80); outline as P6-04 16.1. A place at a site is drawn at its cell + (+6, +6); wild and crossing at the cell. Ascending id.
- **Overlay order** (CLI `render --markers` and the viewer): `draw_land_moods`, `draw_land_marks`, `draw_routes`, `draw_site_markers`, creature and focus glyphs, `draw_markers`. CLI options `--no-moods` and `--no-creatures` (default on).

## 19. The 2D viewer

- **Load**: `HistoryState` loads `LandMoodIndex` after `LandMarkIndex` and `CreatureIndex` after `PlanIndex`; a failure shows `land moods: …` or `creatures: …` and leaves the rest loaded.
- **Markers group**: boxes `Land moods` and `Creatures` (after `Land marks`, on by default); key rows for the three moods, `blighted waste`, `fae focus` and the three tempers.
- **Hover**: a creature glyph reads `creature_why_text`; a cell's hover adds `; mood: <mood word> (<source word>, <from_year>[ to <to_year>])` per holding row, at most three, then `; and <k> more`, and `; blighted waste` in a core; a dungeon's hover gives the occupant from `occupant_of` (a successor reads `<creature text>, after <beasts plural|drawn noun>`).
- **Browser**: a site's or an event's detail gains `creatures: <why text>` for each place with that `site` or `event`, a link that centres the map.
- **Headless checks**: **MD0** (`--expect-moods`): the overlay equals `draw_land_moods` from the check's own index at three years; with the box off no mood pixel remains. **MD1** (`--expect-fae-wood`): an N1 region hatched on its woodland only, and a focus glyph whose hover names ring, grove or spring. **MD2** (`--expect-blight-core`): a core cell's hover says `blighted waste`. **CR0** (`--expect-creatures`): creature glyphs equal the library's; the box removes and restores them; a wild place's hover equals `creature_why_text`. **CR1** (`--expect-successor`): a successor's dungeon hover names the creature and the tenant it followed. **CR2** (`--expect-crossing`). **CR3** (`--expect-gentle`): a friendly or wary creature. **M30**: every `markers-<Y>.png` comparison includes moods and creatures.
- **Check worlds**: the four at 512 (seeds 90, 272, 161, 39) where they hold the witnesses; scan witnesses `mood_<word>` (three), `fae_wood`, `focus_<ring|grove|spring>`, `blight_core`, `creature_<role word>` (five), `creature_gentle`, `creature_floor`. A witness missing from seeds 0 to 499 at 512 is reported to the lead.
- **3D track** (told, its own V3D stage): read `LandMoodIndex` for corrupted, enchanted and hallowed ground in place of `fairy_standin`, the fixed blight radius and V3D-09's rows for blights, horror's land, dark sanctums, lost holds and lost relics; draw dead ground in C1 cores; put mote focal peaks at foci; `CreatureIndex` for what it may show. `gdext-terrain-check` stays green (nothing in `gdext/src/terrain/` changes here).

# Part 5. Targets and tests

## 20. Invariants (every seed; property tests and the reference)

1. **Mood coverage** (hard): every M11 to M15 mark has exactly one C1 to C5 row; every blight's row has a core ≥ 1; every region meeting 4.2 an N1; every faerie town meeting 4.3 an N2; no other row.
2. **No cycle, no change** (hard): every table of 0.56.0 but `meta` byte-identical; both history reports identical but for `generator_version`.
3. **Explained** (hard): every creature place matches its stored rule at its anchor (CP6); its `event` exists or is 0 only for a wild place with `mood` 0.
4. **Roles** (hard): 5.2 and CP5; no place on a history-grounded inhabitant; no undead successor.
5. **Floor** (hard): after the stage, |places| ≥ `floor_places`, kinds ≥ `floor_kinds` and non-hostile ≥ `floor_gentle`, unless a shortfall key is > 0, and a shortfall key is > 0 only when U was empty.
6. **Caps and gaps**: no kind above cap(k); no two places of one kind within `kind_gap_cells`, the floor included.
7. **Determinism**: two runs give identical bytes; thread counts of earlier stages change nothing.

## 21. Targets (1024 defaults; A seeds 0 to 99, B 100 to 199; X 2048 seeds 0 to 9)

| # | Target | Bound | Kind |
| --- | --- | --- | --- |
| CT1 | invariants 1 and 3 to 6 | every world of A, B, X | hard |
| CT2 | identity, invariant 2; `hash --detail` as 13.4 | A seeds 0 to 9, X seed 0 | hard |
| CT3 | **poorest world**: at least 12 places of at least 6 kinds with at least 1 not hostile | every world of A and B (floor shortfall 0); the floor applies in at most 10% of worlds (reported; a higher share means the rules are thin) | hard / soft |
| CT4 | variety | kinds placed per world median ≥ 12; every kind in at least 10 of 200 worlds; no kind above 20% of places pooled | soft |
| CT5 | empties | mine dungeons with no occupant ≤ 35% pooled (61% at 0.56.0); lair dungeons ≤ 35% (54%); dungeons occupied ≥ 60% | soft |
| CT6 | undead | `dungeons_undead` ≤ 30% of occupied dungeons pooled (37.9% at 0.52.0); undead places ≤ 15% of places | soft |
| CT7 | fit | of successors, the share whose rule has a matched `prize` or a height, rock or water filter, reported; no beast of `beast` remains the occupant of a lair at h_m ≥ 450 where a creature rule matched | reported |
| CT8 | density | places per world median 40 to 150; wild places median 15 to 60; at 2048 about four times (reported) | soft |
| CT9 | gentle | a not-hostile place without the floor in at least 90% of worlds | soft |
| MT1 | moods present | corrupted in at least 80% of worlds, enchanted in at least 90%, hallowed in at least 60% (interim; the lead restates after the first measurement, since the sources are history's) | soft |
| MT2 | extent | `covered_land_permille` any mood median ≤ 200, enchanted ≤ 150 | soft |
| MT3 | **poorest world** (moods) | the fewest mood rows in a world and its moods, reported; no source is invented to meet a floor (R-8) | reported |
| CT10 | cost | `generate` seed 0 release: at most 0.56.0 + 0.5 s processor time at 1024, + 2 s at 2048; the four tables at most 32 KB median at 1024 and 128 KB at 2048; `LandMoodIndex::load` and `CreatureIndex::load` each under 50 ms at 1024 | soft |

Reported only: places by kind, role, anchor and temper (median, max); foci by kind; N1 regions per world; H3 places found and unplaced; successors by the tenant type they followed; the poorest world of each set by places, kinds and moods.

**Calibration**: at most one round (a Sonnet agent) on the `fill_*` fields, `successor_permille`, `fae_wood_years` and `temple_years` for CT5, CT8, MT1 and MT2. A move changes only the four new tables and `meta`. Any other miss goes to the lead.

## 22. Hash cases

Twenty-three at 0.56.0. Validation reports which of: an N1 with each focus kind, a C1 core, an H1, an H3, a successor, a crossing, a floor place and a friendly creature the cases hold. If any is missing from every case and one 1024 seed of 0 to 199 holds all that are missing, add **`p6-creatures-1024`** (the twenty-fourth); else none, and the miss is listed in the open items. (Floor worlds are the poorest, so a floor place may have to stay in fixtures only.)

## 23. Tests

### 23.1 Shards

| Entry | Files |
| --- | --- |
| `worldgen-tests-creatures` | `derive_creatures_p608a_test.cpp`: data kind and every check message, the two tunings and `moods_radii`, schema 33 refusal of 32, meta keys, reader LD0 to LD6 and CP0 to CP8 on corrupt copies (exact messages, first error, both readers), report v16, drawing |
| `worldgen-tests-creatures-unit` | `derive_creatures_p608a_unit_test.cpp`: each mood source C1 to H3 and each anchor 1 to 14 on hand grids; filters at their edges; roles; caps (also at N = 2048); gaps; the floor's order |
| `worldgen-tests-creatures-golden` | `derive_creatures_p608a_golden_test.cpp` |
| `worldgen-tests-creatures-property-a`, `-b` | `creatures-small` seeds 0 to 9 at 512; shipped seeds 0 to 9 at 512 |
| `worldgen-tests-slow-creatures` | suite `creatures-slow`: shipped 0 and 1 at 1024, 3 at 2048 |
| `worldgen-cli-tests-creatures` | `cli_creatures_test.cpp`: `--until plans`, `--until moods`, `--until creatures`; report v16 present and absent; `render --markers` with and without `--no-moods` and `--no-creatures` |

Adapter `worldgen/tests/derive/p6_08a_api.hpp` with `_impl.hpp`, checks `p6_08a_checks.hpp`. Keep the property entries small: they join the longest entries on the debug presets.

### 23.2 Required tests

1. Data: every field bound; each 10.4 message alone and all at once; `creature_values`; the shipped 27 kinds load; a root without `creatures/` loads and gives no places.
2. Moods: C1 core per strength and the `max(1, …)`; C6 skipped when a C5 has the cell; N1's y* across two control rows and after the faeries leave; N2's t_end by ruin, by census owner and open; H2 suppressed and abandoned; H3 by column, by participant, unplaced; foci kind fallback, gap, shortfall.
3. Creatures: each anchor's candidate rule and its `event`; h(s) three ways; tower standing empty by a 110; relic anchor with two evil artifacts; prize mask and fit weight; `new_kind_permille`; a site of two anchors; type 1 to 5 skipped; role 2 refuses undead; bridge runs (lake, sea, river class, ferry excluded); patch representative cell ties; cap scaling; floor: kinds first, gentle first, weight, pass order, shortfall.
4. Reader: each LD and CP check by one corrupted copy (a core on a C2, a focus with a wrong parent, a successor undead, a place on a cult dungeon, two places in one cell, a count above `group_max`, a missing meta key, two rows swapped).
5. Report v16 on a fixture world; absent under `--until plans`.
6. Drawing: hatch, edge and core arithmetic, priority, glyphs 34 and 35, offsets, overlay order.
7. Property: invariants 1 to 7; identity against `--until plans`.

### 23.3 Reference

`worldgen/tests/reference/p6_08a_creatures_reference.py` recomputes, from this text without the C++, every row of the four tables, the meta keys and the two report blocks from a generated world file and a data root. Commands: `golden [--check]`, `vectors`, `identity`, `check-world <db> [--tuning shipped|DIR] [--data DIR]`, `dump <db>`, `census <dir>` (21's measures over a set of worlds), `selfcheck`. `p4_markers_reference.py --version 0.57.0` draws 18; `p3_data_reference.py` knows the kind `creature` and the ids `moods` and `creatures`.

### 23.4 Fixtures

`creatures-small`: the `prizes-small` world at 512 with `worldgen/tests/data/creatures/` (six kinds whose rules use every anchor and filter at least once; tunings with high fills and `floor_*` raised so the floor runs); hand data `worldgen/tests/data/creatures/grids.txt` for 23.2 items 2, 3 and 6.

### 23.5 Golden files

- **New** `worldgen/tests/golden/p6-08a-creatures.txt` from the reference: constants, codes, fields, keyed draws, glyphs, grid results, and world cases `creatures-small` 0 to 4 at 512 and shipped 0 and 1 at 1024 (four table hashes, both report blocks, meta lines).
- **New** identity golden `p6-08a-identity.txt`, recorded from 0.56.0 (shipped 0 and 1 at 1024, `roads-sea` 8 at 512): every `hash --detail` line but those of 13.4, and both history reports without `generator_version`.
- **Older goldens**: only by L-M1 (version constants, header v16, world-file and whole-report hashes, table lists of fixtures that print the empty new tables, `p3-01-data.txt` for the new data files) and the marker goldens (`p4-04-markers.txt`, every hash case's `markers.txt`), since moods and creatures draw in `render --markers`. No other line may move.

### 23.6 Work split

| Part | Agent | Sections |
| --- | --- | --- |
| A | generator engineer: data kind, tunings, both stages, schema 33, readers, checks, report | 2 to 17 |
| B | generator engineer: drawing and CLI | 18 |
| C | test writer: tests, reference, fixtures, goldens | 20, 23 |
| D | viewer engineer: 19 | 19 |
| E | determinism auditor | 16 |
| F | Sonnet: one calibration round | 21 |
| G | validation: A, B, X, hash cases | 20 to 22 |
| H | world critic: 16 worlds (four at 2048): crops with moods and creatures, hover texts, the poorest worlds | 17 to 19 |

# Part 6. Readings, proposals, questions

## 25. Readings (for `proposals.md`)

- **R-1** Creatures live in `creature_place`; `dungeon` is unchanged; `occupant_of` merges them (1.1).
- **R-2** A creature takes an empty dungeon (tenant) or follows an unnamed tenant of type 6 or 7 (successor), never a named monster, horror, cult or the restless dead; a successor is never undead (Q-P6-08a-2).
- **R-3** Blighted waste is stored as the core of a C1 mood, not in the `biome` layer, which is geography and history's; the runtime draws the core as waste and the ring as the corrupted wood (design 7, 12).
- **R-4** Corrupted moods repeat the corrupted land marks (C1 to C5) so the 3D track reads one table for moods; they add relics at rest (C6) and the restless dead (C7).
- **R-5** Enchanted ground: woods long held by faeries (N1, which outlast the realm), faerie towns while they stand and stay faerie (N2), faerie refuges (N3), casters' towers (N4) and good relics at rest (N5), with rings, groves and springs as foci of the woods. Arcane and fae enchantment share mood 2 and are told apart by `source`.
- **R-6** Hallowed ground: shrines marked by a good god (H1, camp 0, as design 7 says), temples standing at least 300 years of a god not evil, until suppressed (H2), and places of a blessing by a god not evil (H3). Neutral gods hallow by temples and blessings, not by shrines (Q-P6-08a-5).
- **R-7** Moods have years: N2 ends when its town falls or passes to another people, H2 when its temple is suppressed; every other source is open, as marks never end.
- **R-8** Moods are derived only from causes in the record: no mood floor invents a source; the creature floor makes every world rich enough instead.
- **R-9** Creatures in the wild sit on 512 m patches at the patch's most central qualifying cell, a sparse first density (about one wild place per 6 km² of land at the shipped `fill_wild`) to be judged in play (Q-P6-08a-3, design 12 "Wilderness density").
- **R-10** No creature dwells within 256 m of a standing town or its plan centre; living towns get no creature of place.
- **R-11** The creature kind is an optional data kind, so the earlier test data roots and their content hashes stay.
- **R-12** No quest hook for creatures in this stage: `hooks` runs before `rock`, `plans`, `moods` and `creatures`, and moving it would change stage order and reopen its calibrated caps; P6-10 may add one or two templates (a creature sighted, a gentle creature in danger) once Paul says (Q-P6-08a-4).
- **R-13** Creatures of place named hydra, griffin, fen hag and lake serpent are unnamed dwellers; P6-09a's named monsters of those kinds act in history and are a separate data kind; P6-09a decides whether the creature rules give way where a named one lairs.

## 26. Proposals entries (one entry "P6-08a Creatures of place and land moods", filed by the lead)

1. **Schema 33**: tables `land_mood`, `creature_kind`, `creature_rule`, `creature_place` (13.1); stages `moods` and `creatures` after `plans`; data kind `creature`; streams 173 to 176; world report v16; generator 0.57.0.
2. **The land mood sources** (R-3 to R-8), answering the open entries "An enchantment or mood layer in the world file (V3D-14)" and "The dead wood" (item 1; the biome atmosphere table, item 2, stays open) and the motes entry (kind by source, foci, years, a fact of the land).
3. **Creatures beside dungeons, not in them** (R-1, R-2), closing P6-07b's carried guard item.
4. **The roster** of 27 kinds (11.1) as data.
5. **Creature hooks deferred** (R-12).

## 27. Questions for Paul

The lead adds rows Q-P6-08a-1 to 5 to `docs/questions-for-paul.md`. The build follows each recommendation meanwhile.

**Q-P6-08a-1. The roster.** 27 kinds (11.1): on battlefields and barrows barrow wights, ghouls and great carrion crows; in corrupted woods walking thorns and blight hounds (in the blight's dead heart); in old and enchanted woods tree wardens, unicorns (at most two) and one white stag; in fens wisps, hydras, fen hags and the drowned dead (also at broken bridges); on high mountains griffins, rocs and basilisks (also in deep mines); in waters water horses, lake serpents and selkies; in abandoned towers bound elementals, animated armour and the misbegotten; in fallen temples gargoyles and a forsaken warden; at evil relics relic thralls; in empty mines deep crawlers and great bats; in dark sanctums shades. Unicorns and the white stag are friendly; crows, tree wardens, wisps, griffins, selkies, the warden and bats are wary. **Recommendation:** ship as listed; names are data and can change later. **Meanwhile:** as listed.

**Q-P6-08a-2. May a creature of place take over a guarded dungeon?** Where P6-04a or P6-07b left unnamed beasts or creatures of a monster kind (wolves in an eyrie, the dead in a relic's den), a fitting creature takes the place about six times in ten (a griffin in the eyrie, relic thralls round the dark relic, gargoyles over a temple's relic), never an undead one and never over a named monster, a horror, a cult or the restless dead. **Recommendation:** yes. **Meanwhile:** yes (`successor_permille` 600).

**Q-P6-08a-3. How many in the wild?** At first about one wild creature place per 6 km² of land (some 25 in a 1024 world, about 100 at 2048), beside 30 to 100 in ruins, mines, lairs, towers, temples and battlefields; every world has at least 12 places of at least 6 kinds with one that is not hostile. **Recommendation:** start sparse and judge in playtests. **Meanwhile:** as recommended.

**Q-P6-08a-4. Quests for creatures.** Should P6-10 add hooks such as "a unicorn seen in the wood" or "a hydra in the fen", or leave creatures to be found? **Recommendation:** a small number of hooks in P6-10, after the critic has read the placements. **Meanwhile:** no hook.

**Q-P6-08a-5. Hallowed and enchanted ground.** Hallowed: shrines of good gods, temples that stood 300 years of any god not evil (ending when the temple is put down), places a non-evil god blessed. Enchanted: woods held 400 years by faeries (they stay enchanted after the faeries lose them), faerie towns while they stand, faerie refuges, casters' towers and good relics where they rest. Blighted waste is the dead heart of a blight, about a quarter to a half of its corrupted wood across. **Recommendation:** as stated. **Meanwhile:** as stated.

## 28. Points for the lead

1. `dungeon` stays byte-identical (1.1); review the successor rule's interaction with hooks that name a guard in their text (none store the guard; the runtime reads `occupant_of`).
2. Two stages, not one, so `--until moods` exists for the 3D track's stage; the stage list grows by two.
3. `creature` is an optional kind (R-11); the derive ids are required as for earlier stages, so the test roots gain two files each.
4. The floor (6.6) and CT3 follow Paul's "no boring worlds"; MT3 is reported only, by R-8.
5. Readings that need checking against the code by the engineer and recording if wrong: the temple's cult god through the origin event's `faction` participant (4.5); H3's place (4.5); `mine_depth_at` as P5-07 defines it (5); the plan centre as anchor plus `cx`, `cy` div 16 (2).

## 29. Deferred

1. Creature hooks (R-12).
2. The biome atmosphere table of the dead-wood proposal (item 2).
3. Moods from divine curses (101), divine marks other than sacred shrines, tyranny (120): no ground named in the design.
4. A mood or creature field for the runtime's seasons and tides (the death god's tide making the restless dead bolder is the runtime's; design 7).
5. P6-09a's overlap with same-named creature kinds (R-13).

## Revision notes

- r1 (2026-12-20): first text, from design 4, 5, 7 and 12 as of 64d73ade, P6-00 r3, P6-05 r2, P6-04 r4, P6-04a r2, P6-07b r4, P6-07a r3, P6-08b r6, P6-07 r3, proposals of 2026-12-12 to 2026-12-20 and Paul's answers of 2026-12-17 and 2026-12-20.
