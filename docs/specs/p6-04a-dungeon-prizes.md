# P6-04a Dungeon prizes

Status: **r1, for the lead's approval, 2026-12-14.** A change spec on P6-04 (`p6-04-sites-dungeon-records.md` r4, "P6-04" below; section numbers without a prefix are this spec's, "P6-04 8.3" is the base). Derivation only: no history table moves by one byte (P6-04 ruling L-S1, overview 5.2). Baseline: the generator and schema of P6-05 (land marks, in progress on its own branch; expected generator 0.47.0, schema 24). This stage is **the next schema and generator version after P6-05** (schema 25 and generator 0.48.0 if P6-05 takes 24 and 0.47.0; written **S+1** and **G+1** below), one new table `dungeon_prize`, one new site kind code, one new stream, and the next world report version after P6-05's (written **vR+1**). History report v23 unchanged.

Why (Paul, 2026-12-14): "28% sounds too low, we don't want books to be the primary/only prizes in many cases. I like the idea of a lost or cast-out artifact drawing a monster to it. Also we could have dungeon's prizes be lesser magic items or large caches of gold, jewels etc." At 0.46.0 an artifact is a dungeon's goal in 28% of default worlds (pooled), a book in 98%, and 70% of dungeon rows hold nothing (world critic, second look: 1,104 of 1,259 fallen fortresses, 755 of 959 lairs, 328 of 347 mines).

Read: P6-04 r4 (2, 5 to 8, 12 to 17, 20, 21, 27, 32); the P6-04 world critic's F1 and second look; design 5 ("From history to play"), 7 ("Dungeons": "The origin type selects the kit, inhabitants and loot tables"), 8 ("Inventory and equipment": "item quality tiers ... Named items can carry a history record"), 9 (spellbooks); P6-00 rows P6-06 and P6-07; P5-02 (`monster`, `beast_population`, kind 48's `plunder`, `hoard`); P5-11 and P5-11a (holding states, cast-out cell); P5-06 (roles 1 ruler, 3 general, 4 hero, 5 caster; P5-08 6 champion; P5-11 8 smith).

## 0. Contents

1 purpose and scope; 2 terms; 3 order of work; 4 artifacts that draw a monster; 5 dens; 6 the tenant rule; 7 goals and prize rows; 8 lesser prizes; 9 levels; 10 tuning; 11 streams; 12 schema; 13 `SiteIndex`; 14 reader checks; 15 report; 16 drawing and viewer; 17 invariants; 18 targets; 19 determinism; 20 tests and golden values; 21 carried items; 22 deferred; 23 readings; 24 proposals entry; 25 questions for Paul; 26 points for the lead.

## 1. Purpose and scope

Two additions to the dungeon records of P6-04, both derived from the frozen record:

1. **An artifact that draws a monster.** Every artifact lost or cast out at the end of history (an open holding of state 4) is a prize of exactly one dungeon, and that dungeon has an inhabitant wherever the history of the place offers one: the lair of a living monster close by, which carried it off; or a new derived site, a **den** at the artifact's cell, held by the region's dangerous beasts or by creatures of a kind the region's history knows (an evil relic draws the dead). Optionally (10, `ended_temple_relics`) a relic still enshrined at a temple that has fallen makes that temple a dungeon.
2. **Lesser prizes.** A dungeon with no goal may hold up to two **lesser prizes**, a **lesser magic item** (a class, a quality tier, the realm that made or owned it, the figure whose it was, the event it is evidence of) or a **cache** (coin, jewels, plate, ore or offerings, with a worth in the unit of P5-02's `plunder`). Each comes from a fixed list of **sources** (8.2), each a condition on the place's history; a keyed draw decides which sources yield. A prize therefore reads as evidence: the arms of the order whose seat fell here, the staff of the tower's library, the leavings of the troll that the hero slew, the ore of the hold lost to the deep.

| In P6-04a | Not here | Where |
| --- | --- | --- |
| which dungeon holds each lost or cast-out artifact; dens; inhabitants of artifact dungeons | a named monster, an event, any history row | history is closed (P6-02) |
| lesser items as a stored kind with a record | names, powers, stats of lesser items | runtime (design 8) |
| caches with a worth | coins, objects, containers in rooms | runtime loot tables and clutter (design 7) |
| | spellbooks (copies of books) | P6-06 (a book stays only P6-04's caster-tomb goal) |
| | hooks that send the player to a prize | P6-07 (a hook may name a prize row, 12.1) |
| | room plans of a den or a fallen temple | P6-09 |

## 2. Terms

As P6-04 2, plus:

- **Open holding** of artifact a: its `artifact_holding` row with `to_year` NULL (exactly one per artifact, P5-11). **Lost**: state 4. Its **anchor** is the holding's (`x`, `y`) and its **region** the holding's `region` (P5-11 5: a field's region seed cell; a ruin's or lair's cell; for a cast-out artifact, P5-11a, the highest free cell of the seat's region).
- **Cast out**: the open holding's `event` is of kind 119 `artifact_cast_out`. (Text only; no rule depends on it but the hover, 16.)
- **Evil** artifact: P6-04 2 (`artifact.god` of camp 2). A group (4.2) is evil when any of its artifacts is.
- **Laid** artifact: one that P6-04 8.3 item 1 already places in a dungeon (state 4 or 6 with `site` = the dungeon's site, state 4 with `holder_type` 4 and `holder` = the dungeon site's `settlement`, state 3 with `holder` the inhabitant, state 5 with rest(`holder`) = the site), evaluated on the dungeon rows of P6-04 8.1 and of 4.4.
- **Living monster near a cell**: m with `status` 1 or 2, its kind's `wake` not 3 (deep), its `lair_site` L a `site` row of kind 1 with `ended_year` NULL.
- **Beasts of a region R at E**: for each beast b, the `count` of the `beast_population` row (R, b, Y) of largest Y ≤ E; 0 when none.
- `wake` codes of `monster_kind`: 1 wild, 2 dead, 3 deep (reading PR7). Settlement `ending`: 1 sacked, 2 overrun, 3 plague, 4 famine, 5 left, 6 fled (PR7). Mine site `ending` 4: lost to the deep (P5-07).
- **Held** dungeon (no lesser prize, Q-P6-04a-3): a mine whose site's `ended_year` is NULL, or a tomb (kind 13) whose `settlement` stands at E. Fallen fortresses, lairs, dens, cult sanctums, fallen temples and barrows are never held.
- `chance(u, p)` = `pick(u, 1000) < p` and `weighted(u, w[])` as P3-02 4.1; `div` floor division; every product of two non-constant terms is a `checked_mul`.
- L = the largest id of `derived_site` written by P6-04's rules (kinds 11 to 15) in this world; H as P6-04 5.2.

## 3. Order of work (inside the stage `sites`, after P6-04's rules, one thread)

1. P6-04 5 to 8.3 exactly as at its version: intents, ids H + 1 to L, placement, the taken mask, rest(f), `event_site` rows, and the provisional dungeon rows (8.1, 8.2, 8.2a, 8.3). Nothing of P6-04's `derived_site`, `site_layout` or `event_site` rows changes.
2. Fallen temples (4.4) gain dungeon rows when `ended_temple_relics` is 1.
3. The **qualifying** artifacts (4.1); the laid ones stay; the loose ones are grouped (4.2).
4. Each group, in ascending order of its smallest artifact id: the lair rule (4.3), else a den intent (5).
5. Dens: ids L + 1 upward, placed in id order on P6-04's final taken mask (5.2); their `site_layout`, `event_site` and `dungeon` rows.
6. The tenant rule (6) for every den and every dungeon that holds a laid lost artifact and has `inhabitant_type` 0, ascending site.
7. Goals and the artifact and hoard prize rows (7).
8. Lesser prizes (8), ascending site.
9. Levels (9).
10. Rows written as 12.1.

## 4. Artifacts that draw a monster

### 4.1 Qualifying artifacts

An artifact qualifies when its open holding is of state 4, or (4.4) of state 6 at a temple with `ended_year` not NULL while `ended_temple_relics` is 1. A qualifying artifact that is **laid** (2) stays in its dungeon. The others are **loose**.

### 4.2 Groups

Loose artifacts with the same anchor (x, y) form one **group** (ascending artifact id; its **key** is the smallest artifact id; its region is the holdings' region, which is the same for one cell). Several relics lost on one field lie together.

### 4.3 The lair rule (carried off)

For a group G with anchor A and region R: the candidate lairs are the sites L of kind 1, `ended_year` NULL, `region` = R, with D(L) = `octile5(L.x − A.x, L.y − A.y)` ≤ 5 × `lure_cells`, that are the `lair_site` of a living monster (2). When there is one, the lair of smallest (D, L id) **takes** G: every artifact of G is a prize of L's dungeon (L has a dungeon row by P6-04 8.1: origin 5, or 3 when `settlement` > 0) with `subkind` 2 carried (7.2), and `event_site` gains (e, L) with `link` 4 carried for each artifact's open-holding `event` e, unless (e, L) is already a row. No draw. L's inhabitant is already type 1 by P6-04 8.2 (the living monster of smallest id). Otherwise G makes a den (5).

### 4.4 Fallen temples (`ended_temple_relics` = 1)

A site t of kind 6 temple with `ended_year` not NULL that is the `site` of an open state-6 holding gets a `dungeon` row of `origin` 4 cult sanctum (an addition to P6-04 8.1's table). Its artifacts are laid there (P6-04 8.3 item 1 already reads state 6 with `site` = t). Its inhabitant is the tenant rule's (6). With the field 0 no temple has a row.

## 5. Dens

### 5.1 The row

One `derived_site` row of kind **16 den** per group that no lair takes (the next free kind code after P6-04's 15; reading PR9): `region` R; (x, y) by 5.2; `settlement` 0; `founder_civ` 0; `origin_year` the `from_year` and `origin_event` the `event` of the open holding of the group's key artifact. Dens are sorted ascending by (`origin_event`, key) and take ids L + 1 upward in that order, so every id of P6-04 is unchanged (P6-05 reads battlefield ids and cells; nothing of theirs moves).

### 5.2 Placement

- When the anchor A is dry, in R, not taken and not near (P6-04 6.1): the den is at A. No draw, not a fallback.
- Else P6-04 6.2's `place(16, key, R, A, 0, den_max_cells, f ≡ 1000, none)` without the `walk_area` condition at level 0 (a den may be a cave in a crag), draws `draw(K_P, 16, key, 0, 0)` and `draw(K_P, 16, key, 0, 1)` on stream 163 (keyed, so no P6-04 draw moves). A den placed at level 1 to 3 is counted in the new meta key `sites.den_fallbacks`, not in `sites.fallbacks`.
- The den's cell joins the taken mask before the next den.

### 5.3 Its other rows

`site_layout` (den id, `layout_seed(seed, id)`) as P6-04 4; `event_site` (`origin_event`, den) `link` 1 origin; a `dungeon` row of `origin` 5 lair. Every artifact of the group is a prize of the den with `subkind` 3 denned. The den is never a resting place and never ends.

## 6. The tenant rule

Applied, ascending site, to each den and to each dungeon that holds a laid artifact of state 4 or (4.4) a fallen temple's artifact and has `inhabitant_type` 0 (type 5 with `inhabitant` 0 counts as inhabited and is skipped). R is the site's region; the first rule that applies sets the inhabitant:

| # | Rule | `inhabitant_type`, `inhabitant` |
| --- | --- | --- |
| T1 | the site holds an evil artifact, and some `monster_kind` of `wake` 2 (dead) has at least one `monster` row in the world: the smallest such kind id | 7 drawn, the kind id ("the dark relic draws the dead") |
| T2 | the beasts of R at E with `menace` ≥ `den_menace_min` and count > 0 exist: `weighted(draw(K_Z, 3, site, 0, 0), [count × menace])` over them in ascending beast id | 6 beasts, the beast id |
| T3 | the monsters (any `status`) whose `lair_site` is a site of region R and whose kind's `wake` is 1 or 2: kinds in ascending id, weight the number of such monsters of the kind; `weighted(draw(K_Z, 3, site, 0, 1), …)` | 7 drawn, the kind id |
| T4 | otherwise | 0, 0 |

Type 6 and 7 inhabitants are unnamed: a pack or brood of the region's beasts, or creatures of a monster kind that history has seen, which never acted in the chronicle (reading PR1). No `monster` or `beast_population` row is read for anything but these choices, and none is written.

## 7. Goals and prize rows

### 7.1 Goal (replaces P6-04 8.3's list; the first that applies)

1. **artifact** (`goal_type` 1): the smallest artifact id among the dungeon's artifact prizes (laid, carried or denned);
2. **seal** (4), **book** (3), **hoard** (2): as P6-04 8.3 items 2 to 4 (L-S10 kept);
3. **lesser item** (5) or **cache** (6): the dungeon's lesser prize of smallest prize id (8), `goal` = that prize's `id`;
4. none.

### 7.2 Prize rows of artifacts and hoards

Every dungeon gets, in this rank order: one `dungeon_prize` row of `kind` 1 artifact per artifact prize, ascending artifact id (`subkind` 1 laid, 2 carried, 3 denned; `ref` the artifact id; `civ` `artifact.civ`; `figure` the open holding's holder when `holder_type` is a figure, else 0; `source_event` the open holding's `event`); then, when the dungeon's site is the `lair_site` of a monster m whose hoard P6-04 8.3 item 4 would give it, one row of `kind` 2 hoard (`ref` m; `worth` m's `hoard`; `source_event` the `monster_raid` of largest id naming m, else 0), whether or not the hoard is the goal. So a lair that takes a relic keeps its hoard as a second prize. Books and seals have no prize row (books are P6-06's to copy).

## 8. Lesser prizes

### 8.1 Which dungeons

A dungeon is **eligible** when its goal after 7.1 items 1 and 2 is none and it is not held (2). An eligible dungeon gets at most `lesser_max` lesser prizes: its sources (8.2) are tried in ascending source code; source i **yields** when its condition holds and `chance(draw(K_Z, 1, site, i, 0), p_i)`; the first `lesser_max` that yield become prize rows, in source-code order, after the rows of 7.2.

### 8.2 Sources

s is the dungeon site's `settlement` (fortress), L its site, c the realm named. "Item a/a" means `subkind` 1 arms or 2 armour by `weighted(draw(K_Z, 2, site, i, 0), [1, 1])`. Item `quality` 1 to 3; caches have `quality` 0.

| i | Where | Condition | Prize, `subkind` | `civ`, `figure` | `source_event` | `quality` or `worth` | p_i |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | fallen fortress | always | cache by C-town | s.`owner_civ`, 0 | s.`ruin_event` | worth W-town | by s.`ending`: 1 `cache_sacked`, 2 `cache_overrun`, 3 `cache_plague`, 4 `cache_famine`, 5 and other `cache_left`, 6 `cache_fled` |
| 2 | fallen fortress | a site of kind 9 order seat with `settlement` s and `ended_year` not NULL (smallest id) | item a/a | the seat's `founder_civ`, 0 | the seat's `ending_event`, else its `origin_event` | 2 | `order_arms` |
| 3 | fallen fortress | a site of kind 4 tower with `settlement` s (smallest id) | item 5 staff | its `founder_civ`, 0 | its `origin_event` | 2 | `tower_staff` |
| 4 | fallen fortress | a site of kind 6 temple with `settlement` s (smallest id) | item 4 relic | its `founder_civ`, 0 | its `origin_event` | 1 | `temple_relic` |
| 5 | fallen fortress | forge(c) (8.3) exists, c = s.`owner_civ` | item a/a | c, forge's smith | forge's event | 1 + [forge depth ≥ 2] + [forge depth ≥ 3] | `smithwork` |
| 6 | site of kind 1 | Σ `hoard` of the monsters with `lair_site` L and `status` 3 (slain) > 0 | cache by C-leavings | 0, 0 | `death_event` of the smallest such monster | W-leavings | `leavings` |
| 7 | site of kind 1 | an event of kind 89 `hero_slain` naming in role `monster` a monster with `lair_site` L (largest such event id) | item a/a | the hero's `civ`, the hero (role `figure`) | that 89 | 1 + [the hero is named by some 88 `monster_slain_by_hero`] | `spoils` |
| 8 | mine | always (not held, so ended) | cache by C-mine | the mine's `founder_civ`, 0 | the mine's 93 of largest id, else its `origin_event` | W-ore | `ore_lost` when the mine's `ending` is 4, else `ore` |
| 9 | mine | depth ≥ 1 (P6-04 2) | item a/a | the mine's `founder_civ`, 0 | as 8 | 1 + [depth ≥ 2] + [depth ≥ 3] | `mine_smith` |
| 10 | cult sanctum, kind 7 | always | cache 5 offerings | 0, 0 | the sanctum's `origin_event` | W-offerings | `offerings` |
| 11 | cult sanctum, kind 7 | always | item 4 relic | 0, 0 | the sanctum's `origin_event` | 1 + [`inhabitant_type` 4] | `sanctum_relic` |
| 12 | tomb of a ruler (kind 13, role 1) | always | cache by C-grave | f's `civ`, f | f's `death_event` | W-grave | `grave_goods` |
| 13 | tomb of a ruler | always | item 3 regalia | f's `civ`, f | f's `death_event` | 1 + [reign ≥ `long_reign_years`] | `regalia` |
| 14 | tomb of a caster (role 5) | always (eligible means it has no book) | item 5 staff | f's `civ`, f | f's `death_event` | 1 | `caster_staff` |
| 15 | barrow (kind 12) | a figure of role 3, 4 or 6 with `status` 4 whose `death_event` is an 86 whose battle (P6-04 2) is the barrow's `origin_event` (smallest id) | item a/a | its `civ`, it | that 86 | 1 + [role 4 or 6] | `barrow_arms` |

A fortress site of kind 1 (a lair on a ruin) tries 1 to 7; a fortress of kind 15 tries 1 to 5; a lair (settlement 0) tries 6 and 7. Dens and fallen temples always hold an artifact and are never eligible. f is the tomb's figure (P6-04 5.1 key); **reign** = f's `died` − the year of the `since_event` of f's `ruled` relation row of smallest `since_event` (0 when none).

### 8.3 Forge, cache kinds and worths

- **forge(c)**: the largest depth (P6-04 2) d over the mines (site kind 3) with `founder_civ` c, and the figure of role 8 smith with `civ` c of smallest id (0 when none). It exists when d ≥ 1 or such a smith exists. Its event: the `made_event` of the artifact of smallest id with `maker_civ` c; else the 93 of largest id over c's mines; else 0 (then the source does not yield). Depth 0 with a smith gives quality 1.
- **Cache kinds**, `subkind` 1 coin, 2 jewels, 3 plate, 4 ore, 5 offerings, chosen by `weighted(draw(K_Z, 2, site, i, 0), w)` over the kinds with w > 0, ascending subkind:

| Table | coin | jewels | plate | ore | offerings |
| --- | --- | --- | --- | --- | --- |
| C-town | 3 | 2 when s.`kind` ≥ 4, else 0 | 2 | 0 | 0 |
| C-leavings | 2 | 1 | 2 | 0 | 0 |
| C-mine | 0 | 2 when depth ≥ 2, else 0 | 0 | 3 | 0 |
| C-grave | 1 | 2 | 2 | 0 | 0 |

- **Worth**, in P5-02's plunder unit (one unit for a head of population robbed at `hoard_permille`; reading PR4), each min(`worth_max`, max(1, value)):
  - W-town = P × `town_worth_permille` div 1000 × (2 when s.`kind` ≥ 4, else 1), P the largest `population` of s's `settlement_census` rows, else s.`population`;
  - W-leavings = Σ hoard (source 6) × `leavings_worth_permille` div 1000;
  - W-ore = `ore_worth_per_level` × max(1, depth);
  - W-offerings = `offerings_worth` × (1 + the number of events of kind 107 `cult_adopted` naming the sanctum's faction, P6-04 8.2's faction);
  - W-grave = P_f × `grave_worth_permille` div 1000, P_f the `population` of f's `death_settlement` in its census row of largest year ≤ `died`, else its `population`.

## 9. Levels (amends P6-04 8.4)

`a` = [the dungeon holds an artifact prize]. Cap `LEVELS_MAX` 4 as before.

| Origin and site | `levels` |
| --- | --- |
| tomb (kinds 12, 13) | as P6-04 (L-S11; an artifact is already in [goal]) |
| mine | 1 + depth (unchanged; a deep mine is already deep) |
| fallen fortress | 1 + [s.`kind` ≥ 4] + [inhabitant ≠ 0] + a |
| cult sanctum (kind 7; kind 6 fallen temple) | 1 + [inhabitant ≠ 0] + a |
| lair (kind 1, kind 16 den) | 1 + 2 × [type 2 or 3] + [type 6 or 7] + a |

## 10. Tuning `derive.prizes` (new fixed id `prizes` of the kind `derive`; `game/data/derive/prizes.toml`)

Required in every data root that has the kind `derive` (the test roots `geo`, `geo-small`, `worldgen/tests/data/routes` and `worldgen/tests/data/sites` gain the shipped file; `worldgen/tests/data/prizes` the fixture values of 20.4). `PrizesTuning{}` equals the shipped file. Values are interim; one calibration round (18.3).

| Field | Type | Shipped | Meaning |
| --- | --- | --- | --- |
| `lure_cells` | int(0, 256) | 48 | a living monster's lair at most this far (octile, cells) takes a lost relic (4.3); 0 turns the lair rule off |
| `den_max_cells` | int(1, 64) | 8 | a den's greatest distance from its anchor when the anchor is not free |
| `den_menace_min` | int(0, 1000) | 10 | least `beast.menace` of a den's beasts (wolves, bears, giant spiders; not boar or deer) |
| `ended_temple_relics` | int(0, 1) | 1 | 4.4 on or off (Q-P6-04a-4) |
| `lesser_max` | int(0, 4) | 2 | lesser prizes per dungeon |
| `cache_sacked`, `cache_overrun`, `cache_plague`, `cache_famine`, `cache_left`, `cache_fled` | int(0, 1000) each | 300, 700, 800, 400, 150, 600 | source 1's chance by the town's ending (per mille) |
| `order_arms`, `tower_staff`, `temple_relic`, `smithwork` | int(0, 1000) | 600, 500, 500, 300 | sources 2 to 5 |
| `leavings`, `spoils` | int(0, 1000) | 600, 700 | sources 6, 7 |
| `ore`, `ore_lost`, `mine_smith` | int(0, 1000) | 500, 900, 300 | sources 8, 9 |
| `offerings`, `sanctum_relic` | int(0, 1000) | 700, 400 | sources 10, 11 |
| `grave_goods`, `regalia`, `caster_staff`, `barrow_arms` | int(0, 1000) | 700, 300, 600, 600 | sources 12 to 15 |
| `town_worth_permille` | int(0, 1000) | 50 | W-town |
| `leavings_worth_permille` | int(0, 1000) | 250 | W-leavings |
| `ore_worth_per_level` | int(1, 100000) | 400 | W-ore |
| `offerings_worth` | int(1, 100000) | 150 | W-offerings |
| `grave_worth_permille` | int(0, 1000) | 20 | W-grave |
| `worth_max` | int(1, 1000000000) | 1000000 | cap on any worth |
| `long_reign_years` | int(1, 1000) | 50 | source 13's quality step |

Field order in the file is the table's. Loader messages as P6-04 10 (`'derive.prizes.<field>' is <v>; expected an integer from <lo> to <hi>`). No cross-field data check.

## 11. Streams

| # | Stream | draw(key, w0, a, b, k) | Section |
| --- | --- | --- | --- |
| 163 | `derive.sites.place` (P6-04) | gains (16, group key, 0, level 0 or 1) for a den that needs a search | 5.2 |
| next free after P6-05's (165 if P6-05 adds none) | **`derive.sites.prize`** (K_Z) | (1, site, source i, 0) yield; (2, site, source i, 0) item class or cache kind; (3, site, 0, 0 or 1) tenant T2 or T3 | 6, 8 |

All keyed (P3-02 4.1) by ids stored in the world; no P6-04 draw changes.

## 12. Schema S+1

### 12.1 DDL (hard rule 7)

Every table of schema S unchanged in its DDL. One table, executed after `event_site` (and after any table P6-05 adds):

```sql
CREATE TABLE dungeon_prize (id INTEGER PRIMARY KEY, site INTEGER NOT NULL, kind INTEGER NOT NULL, subkind INTEGER NOT NULL, ref INTEGER NOT NULL, quality INTEGER NOT NULL, worth INTEGER NOT NULL, civ INTEGER NOT NULL, figure INTEGER NOT NULL, source_event INTEGER NOT NULL) STRICT
```

(`DDL_DUNGEON_PRIZE`.) Rows ascending by (`site`, rank of 7.2 and 8.1), ids from 1 contiguous in that order. `site` names a site with a `dungeon` row. Empty in a world without `sites`. The empty world grows by one page (expected; validation measures). `SCHEMA_VERSION`, `PRAGMA user_version`, `meta.schema_version` S+1; readers refuse S.

### 12.2 Codes (new values; no other DDL)

| Column | New values |
| --- | --- |
| `derived_site.kind` | 16 den (shared code space; next free 17) |
| `dungeon.inhabitant_type` | 6 beasts (`inhabitant` a `beast` id), 7 drawn (`inhabitant` a `monster_kind` id) |
| `dungeon.goal_type` | 5 lesser item, 6 cache (`goal` a `dungeon_prize` id) |
| `dungeon.origin` | unchanged (a den is 5 lair; a fallen temple 4 cult sanctum) |
| `event_site.link` | 4 carried (the holding's event and the lair that took the artifact; the one link to a history site, reading PR8) |
| `dungeon_prize.kind` | 1 artifact (`ref` artifact; `subkind` 1 laid, 2 carried, 3 denned), 2 hoard (`ref` monster), 3 lesser item (`subkind` the class 1 arms, 2 armour, 3 regalia, 4 relic, 5 staff, P5-11's codes; `quality` 1 to 3), 4 cache (`subkind` 1 coin, 2 jewels, 3 plate, 4 ore, 5 offerings) |
| `dungeon_prize` | `quality` 0 unless kind 3; `worth` ≥ 1 for kinds 2 and 4, else 0; `civ`, `figure`, `source_event` 0 when none |

### 12.3 Meta keys

`sites.den_fallbacks` (dens placed at level 1 to 3), written with P6-04's keys in key order; missing or not canonical in a world that ran `sites` = `meta_value_invalid`.

### 12.4 Library (`worldgen/derive/sites.hpp`)

Constants `SITE_KIND_DEN` 16, `INHABITANT_BEASTS` 6, `INHABITANT_DRAWN` 7, `GOAL_ITEM` 5, `GOAL_CACHE` 6, `LINK_CARRIED` 4, `PRIZE_ARTIFACT` 1 … `PRIZE_CACHE` 4, `PRIZE_LAID` 1, `PRIZE_CARRIED` 2, `PRIZE_DENNED` 3, the source codes `SOURCE_*` 1 to 15; pure `prizes_tuning_from`, `tenant_of`, `lesser_prizes_of`.

## 13. `SiteIndex` (amends P6-04 13)

```cpp
struct PrizeRow { std::int64_t id, site; int kind, subkind; std::int64_t ref; int quality; std::int64_t worth, civ, figure, source_event; };
// SiteIndex gains:
const std::vector<PrizeRow>& prizes() const;                    // ascending id
std::vector<const PrizeRow*> prizes_of(std::int64_t site) const; // rank order
const PrizeRow* prize(std::int64_t id) const;
std::int64_t dungeon_of_artifact(std::int64_t artifact) const;  // the site whose prize it is, 0 none
static SiteIndex from_rows(std::vector<SiteRow>, std::vector<DungeonRow>, std::vector<EventSiteRow>,
                           std::vector<PrizeRow>, std::int32_t n);   // new overload; the old one passes no prizes
std::string_view prize_kind_word(int kind);   // "artifact", "hoard", "item", "cache"
std::string_view item_class_word(int c);      // "arms", "armour", "regalia", "relic", "staff"
std::string_view quality_word(int q);         // "", "fine", "rare", "masterwork"
std::string_view cache_word(int k);           // "coin", "jewels", "plate", "ore", "offerings"
// inhabitant_word(6) "beasts", (7) "drawn"; goal_word(5) "item", (6) "cache"; site_kind_word(16) "den"
```

`load` also reads `dungeon_prize`, `beast`, `beast_population`, `monster_kind` and the tuning-free inputs of 8; sorted vectors only.

## 14. Reader checks (amend `site_tables_problem`)

Amended: **S1** kinds 11 to 16, and every kind-16 id above every kind 11 to 15 id; **S5** a den: `origin_event`/`origin_year` of its key artifact's open holding, `settlement` and `founder_civ` 0; **S6** coverage gains "one den per loose group no lair takes" (`derived_site: artifact a<id> has <n> dens`); **S4** a den is dry and in its region; **D1** fallen-temple rows (4.4); **D2** types 6 and 7 as 6 (first match); **D3** goals as 7.1; **D4** levels as 9; **E1** link 4 as 4.3. New, run after D1b and before D2:

| # | Check | Message |
| --- | --- | --- |
| P1 | `dungeon_prize` ids contiguous from 1, ascending (`site`, rank); `site` has a `dungeon` row; `kind` 1 to 4, `subkind`, `quality` and `worth` in 12.2's ranges | `dungeon_prize: p<id> is out of place` |
| P2 | every qualifying artifact (4.1) is the `ref` of exactly one kind-1 row, and no other artifact is | `dungeon_prize: artifact a<id> is a prize <n> times` |
| P3 | every kind-2 row's site is the `lair_site` of monster `ref` (L-S10) | `dungeon_prize: p<id> holds the hoard of m<ref> away from its lair` |
| P4 | the rows are exactly those of 7.2 and 8 (recomputed, draws included) | `dungeon_prize: rows disagree at s<site>` |
| P5 | `goal_type` 5 or 6: `goal` is the smallest kind-3 or kind-4 row id of the site, of that kind | `dungeon: s<site> has a bad lesser goal` |

A world without `sites`: `dungeon_prize: rows in a world without sites` after the four tables of P6-04.

## 15. World report vR+1

Header bumped. In `[derived_sites]`: `dungeon_inhabitants` gains counts 6 and 7 (eight parts) and `dungeon_goals` 5 and 6 (seven parts); after `dungeon_levels_p50`:

```
dens = <rows of kind 16>/<placed at level 1 to 3>
lost_artifacts = <qualifying artifacts>/<laid>/<carried>/<denned>
fallen_temples = <dungeon rows of kind-6 sites>
prizes = <rows of dungeon_prize>
prizes_by_kind = <1>/<2>/<3>/<4>
prize_items_by_class = <1>/<2>/<3>/<4>/<5>
prize_items_by_quality = <1>/<2>/<3>
prize_caches_by_kind = <1>/<2>/<3>/<4>/<5>
prize_cache_worth = <sum>/<p50>/<max>
dungeons_with_prize = <rows with goal_type != 0> x 1000 div <rows of dungeon>
```

Zero denominators print 0. Other lines unchanged.

## 16. Drawing and the viewer

- **Glyph 32 `den`** (radius 3, P6-04 16.1's outline rule): body (|dx| = 2 and dy ∈ {0, 1}) or (dy = −1 and |dx| ≤ 1), a cave mouth; fill `MARKER_DEN` (139, 90, 43). `MarkerOptions::dens` (default true); drawn by `draw_site_markers` with the derived sites, ascending id. Fallen temples keep history's temple glyph.
- **Markers group**: box `Dens`, on by default; key row `den`.
- **Hover**:
  - den: `den of <tenant> where <artifact> was <lost|cast out>, <year>` (tenant: the beast's plural, lower case; a drawn kind's name in plural form as the history report names a kind; T4 `den where …`); then the dungeon line;
  - dungeon line (P6-04 17) gains inhabitant `, beasts <plural>` and `, drawn <kind>`; the `holds` part for type 5 reads `the <class> of <figure>` when `figure` ≠ 0, else `a <quality> <class> of <civilization>` (`a <quality> <class>` when `civ` 0), and for type 6 `a cache of <cache word>, worth <worth>`; then `; also <p>, …` for the other prizes in rank order, at most three, then `and <k> more` (artifacts by name, ` (carried off)` after a carried one; hoards as P6-04);
  - a fallen temple's hover appends its dungeon line.
- **Browser**: an artifact's entry gains `lies in the den at (<x>, <y>)` or `carried to the lair of <monster> (<x>, <y>)` (links centring the map); a figure's entry gains `<class> lies in <site word> (<x>, <y>)` for each kind-3 row naming it; the event detail of a holding event gains `at: lair (<x>, <y>)` for link 4.
- **Headless checks** (viewer engineer): **S5** `--expect-den`: a den's hover names its tenant and artifact, and the artifact's entry names the den; **S6** `--expect-carried`: a carried artifact appears in its lair's hover with ` (carried off)` and in its holding event's `at:` line; **S7** `--expect-lesser`: one dungeon with goal type 5 and one with type 6, hover text as above; **M28**: every `markers-<Y>.png` comparison includes dens. Scan witnesses `den`, `carried`, `tenant_beasts`, `tenant_drawn`, `fallen_temple`, `goal_item`, `goal_cache`. Check worlds keep the current set unless a witness is missing.
- **3D track** (told): it may draw a den's mouth at its cell from its `layout_seed`; no check changes.

## 17. Invariants (every seed)

1. **History identity** (hard): every table that exists at P6-03's version except `meta` is byte-identical to the previous generator's on the same seed and parameters; both history reports byte-identical.
2. **P6-04 identity** (hard): every `derived_site` row with id ≤ L, every `site_layout` row with `site` ≤ L, and every `event_site` row with `link` 1 to 3 is identical to the previous generator's; so is every table P6-05 writes.
3. **Every lost relic is a prize** (hard): each qualifying artifact is a kind-1 prize of exactly one dungeon (P2); carried ones of a living monster's lair within `lure_cells` in its region; denned ones of a den within `den_max_cells` of the anchor (or at a fallback level).
4. **Inhabited relics**: every den and every dungeon given a tenant has type 6 or 7 unless T1 to T3 all fail (reported, 18).
5. **Lesser prizes**: only in eligible dungeons (no artifact, seal, book or hoard goal; not held), at most `lesser_max`, each source's condition true; goal 5 or 6 names the smallest such row.
6. **One hoard, one dungeon** (L-S10) and **one artifact, one dungeon**.
7. **Ranges** of 12.2; worths ≤ `worth_max`; levels 1 to 4.
8. **Determinism**: two runs identical; earlier stages' thread count changes nothing.

## 18. Targets and calibration

### 18.1 Targets (1024 defaults; A seeds 0 to 99, B 100 to 199; X 2048 seeds 0 to 4)

| # | Target | Bound |
| --- | --- | --- |
| PZ1 | artifact prize | a dungeon with an artifact prize in **at least 50%** of worlds, pooled A and B (Paul); the ceiling reported: worlds with any qualifying artifact |
| PZ2 | coverage | invariant 3, hard, every world of every set |
| PZ3 | inhabited relics | dens and tenanted dungeons with type 6 or 7: at least 90% pooled |
| PZ4 | content | `dungeons_with_content` per-world median **at least 60% and at most 90%** in A and in B (from 30%; an empty ruin stays a fair dungeon) |
| PZ5 | no kind dominates | no `goal_type` above **45%** of the dungeon rows with a goal, pooled (book is 59% at 0.46.0) |
| PZ6 | books not alone | worlds whose every goal-holding dungeon holds a book: at most **5%** pooled |
| PZ7 | lesser prizes | a lesser item in at least 80% of worlds and a cache in at least 90%; neither kind above 70% of lesser prizes; no item class above 40% of items; no cache kind above 50% of caches (pooled) |
| PZ8 | depth | worlds with a dungeon of 3 or more levels: at least 50% (6 dungeons in 100 worlds at 0.46.0) |
| PZ9 | identity | invariants 1 and 2 on seeds 0 to 9 and threads 1 against default on seeds 0 to 2 |
| PZ10 | size and time | `dungeon_prize` plus the den rows at most 20 KB median at 1024; `generate` at most +0.3 s processor time at 1024, +1 s at 2048 |

Reported only: carried, denned and laid relics; tenants by rule T1 to T4; fallen temples; prizes per dungeon by origin; sources that yielded, by code; cache worth by kind (median, max); dens at a fallback level; P6-04's SD5, SD12 and SD13 as measured (SD6 and SD11 are superseded by PZ1 and PZ4).

### 18.2 What may miss

PZ1 rests on how many worlds end with a lost relic (or one at a fallen temple). If the ceiling is under 50%, the miss goes to the lead with the counts by holding state; no artifact is moved by any other rule here.

### 18.3 Calibration

At most one round (a Sonnet agent) on the chance fields of 10 for PZ4 and PZ7, and `lure_cells` only if carried relics exceed half of the loose groups. Every move changes only `derived_site` rows above L, `site_layout` rows above L, `event_site` links 1 and 4 of dens and lairs, `dungeon`, `dungeon_prize` and `meta`.

## 19. Determinism notes

- Integer arithmetic; worths by `checked_mul` then the cap; weights in T2 bounded by count × menace < 2^40 (counts are populations, menace ≤ 1000).
- One new keyed stream; every key is (w0, site id or group key, source code, k). No draw depends on how many draws came before; P6-04's draws are untouched since its keys are unchanged and dens draw only under kind 16.
- Groups by anchor cell in ascending smallest artifact id; lairs by (D, id); kinds and beasts by ascending id; sources by code; dungeons ascending site. Sorted vectors only; no unordered container.
- The tenant rule and sources read committed rows of the same run (P6-04 S-R9).
- No REAL column; rows in the orders of 12.1.

## 20. Tests and golden values

### 20.1 Shards (new entries only; none near its timeout)

| Entry | Files |
| --- | --- |
| `worldgen-tests-prizes` | `derive_prizes_p604a_test.cpp`: data, schema S+1 refusal of S, reader P1 to P5 and the amended S1, S4 to S6, D1 to D4, E1 on corrupt copies (exact messages), meta key, report vR+1, glyph 32 |
| `worldgen-tests-prizes-unit` | `derive_prizes_p604a_unit_test.cpp`: 4 to 9 on hand grids |
| `worldgen-tests-prizes-golden` | `derive_prizes_p604a_golden_test.cpp` |
| `worldgen-tests-prizes-property-a`, `-b` | shipped seeds 0 to 9 at 512; `prizes-small` seeds 0 to 9 |
| `worldgen-tests-slow-prizes` | suite `prizes-slow`: shipped 0 and 1 at 1024, seed 3 at 2048 |

Adapter `worldgen/tests/derive/p6_04a_api.hpp`, checks `p6_04a_checks.hpp`.

### 20.2 Required tests

1. Data: bounds, `PrizesTuning{}` equal to the shipped file, the id required.
2. Qualifying and laid: lost in a dungeon ruin, in a hamlet ruin (loose), in an empty lair (laid), on a field, cast out; state 6 at a standing and at a fallen temple with the switch on and off.
3. Groups: two relics at one cell, one den.
4. Lair rule: a living monster's lair at D = 5 `lure_cells` and one cell beyond; in another region; a sleeping monster; a horror (wake 3) refused; an ended lair site refused; ties by id; `lure_cells` 0; the hoard kept as a second prize; the link-4 row and its de-duplication.
5. Dens: anchor free (no draw), anchor taken (search, level 1, level 3), ids after L, `sites.den_fallbacks`, P6-04's rows unchanged.
6. Tenant: T1 with and without a dead kind in the world; T2 menace filter and weights; T3; T4; a type-5 inhabitant (`inhabitant` 0) skipped.
7. Sources: each of 1 to 15 with its condition true and false; the yield draw at p = 0 and 1000; `lesser_max` 0, 1, 2; held mine and held tomb; quality steps; each worth formula at 0, 1 and the cap.
8. Goals: artifact over hoard; lesser goal is the smallest row; levels of 9 for each origin.
9. Reader and report on fixtures; `SiteIndex` accessors and both `from_rows` overloads.
10. Property: invariants 1 to 8 on 20.1's seeds; identity against the previous generator (P6-04's and P6-05's tables).

### 20.3 Reference

`worldgen/tests/reference/p6_04a_prizes_reference.py` (extends the model of `p6_04_sites_reference.py`, which gains `--version` for the older lines): recomputes from a world file, without the C++, the dens and their placement, links, dungeon rows, prize rows, meta key and the `[derived_sites]` lines. Commands `golden [--check]`, `vectors`, `identity`, `check-world <db> [--tuning shipped|DIR]`, `dump <db>` (per relic: laid, carried or denned with distance; per dungeon: sources tried and yielded; tenants by rule), `selfcheck`. `p3_data_reference.py` knows the id `prizes` and the new stream; `p4_markers_reference.py` draws glyph 32.

### 20.4 Fixtures

`prizes-small`: the `sites-small` world at 512 with `worldgen/tests/data/prizes/derive/prizes.toml` (every chance 1000, `lure_cells` 96, so that carried relics and every source occur); grid lines in `worldgen/tests/data/prizes/grids.txt` (beast populations, monster kinds with wake, holdings of state 4 and 6, temples, order seats, towers, census rows, 89 and 88 events).

### 20.5 Golden files

- **New** `worldgen/tests/golden/p6-04a-prizes.txt` (reference: constants, codes, fields, grid cases, glyph 32, report lines, table hashes of `derived_site`, `site_layout`, `dungeon`, `event_site` and `dungeon_prize` for `prizes-small` 0 to 4 and shipped 0 and 1 at 1024).
- **New** identity golden `worldgen/tests/golden/p6-04a-identity.txt`, recorded from the previous generator: every history table, every P6-05 table, and the P6-04 rows of invariant 2 (as row-range hashes), of shipped 0 and 1 at 1024 and `roads-sea` 8 at 512.
- **Moved** (each re-recorded from its reference, gate: no other line moves): `p6-04-sites.txt` world-case lines of `derived_site`, `site_layout`, `dungeon` and `event_site` (grids, drawings and constants stay); `table meta` lines and world-file and whole-report hashes by L-M1; `p3-01-data.txt` (data roots gain `derive/prizes.toml`); the marker goldens where dens are drawn (`p4-04-markers.txt` overlays, every hash case's `markers.txt`); P6-05's golden lines only where they hash `meta` or a whole world report.
- **Hash cases**: none added unless validation finds no case with a den, a carried relic, goal 5 and goal 6 among the existing cases; then one 1024 case `p6-prizes-1024`.

### 20.6 Work split

A stage, tuning, stream, schema, `SiteIndex`, checks, report (generator engineer); B glyph 32 and the CLI (generator engineer); C tests, reference, fixtures, goldens (test writer); D viewer 16 (viewer engineer); E audit; F calibration (Sonnet, one round); G validation; H world critic (hover texts and `dump` of 16 worlds: do prizes read as evidence?).

## 21. Carried items

| Source | Item | Here |
| --- | --- | --- |
| P6-04 25 item 10, critic F1 (c) and suggestion 4 | an artifact lost with no site gets no dungeon | closed by 4 and 5 |
| P6-04 critic F1 (second look) | 70% of dungeons empty | 8; PZ4 |
| P6-04 critic F6 | levels uniform | 9; PZ8 |
| P6-04 32 A1, A2, A4, A5, A6 | audit advisories (end year from the tables; null tests in `anchor_for`; H as the largest id; max and min of corruption and fallen figure; sort `burial_`) | fixed in the same code (no byte moves today); A3 stays |
| P6-04 21.1 SD6, SD11 | restated bounds | superseded by PZ1 and PZ4 |

## 22. Deferred

1. Names and powers of lesser items (runtime; Q-P6-04a-2).
2. Prizes in tombs of a living realm and working mines (Q-P6-04a-3).
3. A relic kept by a realm that still stands, or borne by a living figure, is not a dungeon prize (it is in the world's hands; P6-07 hooks it).
4. P6-05 might mark corrupted ground round an evil relic's den; not specified here.
5. Copies of books in dungeons (P6-06 may place them in sanctums or towers' ruins).

## 23. Readings

- **PR1** History is closed, so no named monster is added. A relic draws (i) a living monster already in history, whose lair is close (4.3), or else a derived den whose inhabitant is (ii) the region's beasts or (iii) a new derived inhabitant type, unnamed creatures of a monster kind history has seen. Option (i) alone would leave most relics unguarded (lairs are few and far); (ii) alone fails where a region has no dangerous beasts; (iii) alone invents a creature with no tie to the place. The rule picks among them in that order of grounding (T1 puts the dead before beasts for an evil relic, since corruption is history's strongest tie). Q-P6-04a-1.
- **PR2** "Lost or cast out at the end of history" is an open state-4 holding. One that P6-04 already lays in a dungeon stays there.
- **PR3** A carried relic leaves its recorded cell for a lair at most `lure_cells` (768 m) away in its region. The holding keeps the cell; the prize row (`subkind` 2) and link 4 tell the move; P6-07's hook "a relic lost or cast out at a known place" names both.
- **PR4** Design 7 and 8 say nothing of money. Worth is in P5-02's plunder unit, so that a cache and a monster's hoard compare; the runtime turns it into objects.
- **PR5** Design 8: "item quality tiers ... Named items can carry a history record". A lesser item is read as a stored class and quality tier with its record (realm, figure, source event), no name and no powers.
- **PR6** Books stay P6-06's; nothing here places a book. P6-04's caster-tomb book goal is unchanged.
- **PR7** Codes found by name in the data or as P5-02, P5-07 and P3-06 wrote them: `wake` 1 wild, 2 dead, 3 deep; settlement `ending` 1 to 6; mine `ending` 4; roles of 86, 88, 89 and 107 found by name through the catalogue (`figure`, `monster`, the faction role). The engineer confirms each against the catalogue and records any difference at integration.
- **PR8** P6-04 S-R3 kept `event_site` for derived sites; link 4 is the one link to a history site, since the holding's event does not name the lair.
- **PR9** Kind 16 is the next free site code after P6-04 (P6-04 12.2). If P6-05 takes 16, a den is the next free code and glyph 32 the next free glyph.
- **PR10** A fallen temple (4.4) is a dungeon of origin 4, which P6-04 25 item 4 left to P6-09; only when it still enshrines a relic.
- **PR11** Lesser prizes only where the goal would be none, so a book tomb, a hoard lair or a sealed mine is unchanged except for the artifacts of 4 and 4.4.

## 24. Proposals entry (for the lead, "P6-04a Dungeon prizes")

**Dungeon prizes: relics that draw a monster, lesser items and caches (P6-04a).** For design 5 ("Dungeons"), 7 ("Dungeons": loot tables) and 8 (items). Schema S+1 adds table `dungeon_prize` and the codes `derived_site.kind` 16 den, `inhabitant_type` 6 beasts and 7 drawn, `goal_type` 5 lesser item and 6 cache, `event_site.link` 4 carried. Every relic lost or cast out at the end of history lies in a dungeon: a living monster's lair close by carried it off, or a den at its cell holds it, guarded by the region's dangerous beasts or by unnamed creatures of a kind the region has seen (the dead for an evil relic); a relic left in a fallen temple makes the temple a dungeon. A dungeon with no goal may hold up to two lesser prizes chosen from its history: a lesser magic item (class, quality tier, maker or owner realm, the figure whose it was, the event it bears witness to) or a cache of coin, jewels, plate, ore or offerings with a worth in the plunder unit of monster hoards. The design says nothing of lesser magic items or money; it is asked to adopt "a lesser item is a class and quality tier with a history record; its name and powers are the runtime's" and "worth is in the hoard unit". History is unchanged.

## 25. Questions for Paul

Rows Q-P6-04a-1 to 4 for `docs/questions-for-paul.md`. The build follows each recommendation meanwhile.

**Q-P6-04a-1. What guards a lost or cast-out relic?** History is closed, so no new named monster can be made. **Recommendation:** a living monster whose lair is within about 750 m in the same region carries the relic off to its lair; otherwise a den forms at the relic's cell, held by the region's dangerous beasts (wolves, bears, giant spiders), or by the dead if the relic is evil, or by unnamed creatures of a monster kind that has laired in the region. **Meanwhile:** as recommended.

**Q-P6-04a-2. What is a "lesser magic item" at this stage?** **Recommendation:** a stored record only: its class (arms, armour, regalia, relic, staff), a quality tier (fine, rare, masterwork), the realm that made or owned it, the figure whose it was, and the event it bears witness to ("the arms of the hero slain by this troll"). No name and no powers; the game gives those at runtime. **Meanwhile:** as recommended.

**Q-P6-04a-3. Are caches and items found in places a living realm still holds?** **Recommendation:** no; only in ruins, lairs, dens, abandoned or lost mines, cult sanctums, fallen temples, barrows and the tombs of fallen towns. A working mine or the royal tomb of a standing town holds none (robbing them is for quests). **Meanwhile:** as recommended.

**Q-P6-04a-4. Does a relic still enshrined in a fallen temple make that temple a dungeon?** **Recommendation:** yes; it is the same idea as a lost relic drawing something to it, and it raises the number of worlds with an artifact prize. **Meanwhile:** on (`ended_temple_relics` 1).

## 26. Points for the lead

1. **PZ1 depends on history.** No count of worlds with an open state-4 holding at E is in the reviews; if under half, the 50% target cannot be met by derivation alone (18.2). The fallen-temple rule is the one widening offered here.
2. **Conflict with P6-04 25 item 10**, which left a relic lost with no site to P6-07. This stage takes it, as Paul asked; P6-07 hooks the dungeon instead.
3. **Conflict with P6-04 S-R3** (`event_site` only for derived sites): link 4 names a history lair (PR8).
4. **Moving a relic** (PR3) departs from "lost at a known place" in design 5's ready hooks; the recorded cell is kept and the hook can name both.
5. **Versions** depend on P6-05 (schema, generator, report version, stream number, site kind 16 and glyph 32); the spec writes them relative to P6-05.
6. **Design silence** on lesser items and money (PR4, PR5; proposals entry 24).
7. **No history count of live monsters per region** was used; T2 and T3 read `beast_population` and `monster` only.
