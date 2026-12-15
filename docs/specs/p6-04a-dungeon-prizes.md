# P6-04a Dungeon prizes

Status: **r2, as built, 2026-12-15.** Generator **0.48.0**, schema **25**, world report **v7**, history report v23 unchanged, stream **165** `derive.sites.prize` (165 streams), site kind **16** den, glyph **33** den. Built as r1 with the lead's rulings L-P1 to L-P11 and L-P10a (27), each written into the section it changes; as-built facts in 28; measured targets in 18.1; open items in 29. Paul's answers: Q-P6-04-8 and Q-P6-04a-1 to 4 on 2026-12-14, Q-P6-04a-5 and 6 on 2026-12-15 (25).

A change spec on P6-04 (`p6-04-sites-dungeon-records.md` r4, "P6-04" below; section numbers without a prefix are this spec's, "P6-04 8.3" is the base). Derivation only: no history table moves by one byte (P6-04 ruling L-S1, overview 5.2). Baseline: P6-05 (generator 0.47.0, schema 24, world report v6, 164 streams, glyph 32 the site group). One new table `dungeon_prize`, one new site kind code, one new stream.

Why (Paul, 2026-12-14, Q-P6-04-8): "28% sounds too low, we don't want books to be the primary/only prizes in many cases. I like the idea of a lost or cast-out artifact drawing a monster to it. Also we could have dungeon's prizes be lesser magic items or large caches of gold, jewels etc." At 0.46.0 an artifact is a dungeon's goal in 28% of default worlds (pooled), a book in 98%, and 70% of dungeon rows hold nothing (world critic, second look: 1,104 of 1,259 fallen fortresses, 755 of 959 lairs, 328 of 347 mines). And (Paul, 2026-12-15, Q-P6-04a-6): "we should also ensure no boring worlds where none of these things happen" (8.4, PZ11).

Read: P6-04 r4 (2, 5 to 8, 12 to 17, 20, 21, 27, 32); the P6-04 world critic's F1 and second look; design 5 ("From history to play"), 7 ("Dungeons": "The origin type selects the kit, inhabitants and loot tables"), 8 ("Inventory and equipment": "item quality tiers ... Named items can carry a history record"), 9 (spellbooks); P6-00 rows P6-06 and P6-07; P5-02 (`monster`, `beast_population`, kind 48's `plunder`, `hoard`); P5-11 and P5-11a (holding states, cast-out cell); P5-06 (roles 1 ruler, 3 general, 4 hero, 5 caster; P5-08 6 champion; P5-11 8 smith); P1-06 (`region_border`).

## 0. Contents

1 purpose and scope; 2 terms; 3 order of work; 4 artifacts that draw a monster; 5 dens; 6 the tenant rule; 7 goals and prize rows; 8 lesser prizes and the floor; 9 levels; 10 tuning; 11 streams; 12 schema; 13 `SiteIndex`; 14 reader checks; 15 report; 16 drawing and viewer; 17 invariants; 18 targets; 19 determinism; 20 tests and golden values; 21 carried items; 22 deferred; 23 readings; 24 proposals entry; 25 questions for Paul (decided); 26 points for the lead (resolved); 27 rulings; 28 as built; 29 open after this stage.

## 1. Purpose and scope

Three additions to the dungeon records of P6-04, all derived from the frozen record:

1. **An artifact that draws a monster.** Every artifact lost or cast out at the end of history (an open holding of state 4) is a prize of exactly one dungeon, and that dungeon has an inhabitant wherever the history of the place offers one: the lair of a living monster close by, in the relic's region or a neighbouring one, which carried it off; or a new derived site, a **den** at the artifact's cell, held by the region's dangerous beasts or by creatures of a kind the region's history knows (an evil relic draws the dead). A relic still enshrined at a temple that has fallen makes that temple a dungeon (`ended_temple_relics`).
2. **Lesser prizes.** A dungeon with no goal may hold up to `lesser_max` **lesser prizes**, a **lesser magic item** (a class, a quality tier, the realm that made or owned it, the figure whose it was, the event it is evidence of) or a **cache** (coin, jewels, plate, ore or offerings, with a worth in the unit of P5-02's `plunder`). Each comes from a fixed list of **sources** (8.2), each a condition on the place's history; a keyed draw decides which sources yield. A prize therefore reads as evidence: the arms of the order whose seat fell here, the staff of the tower's library, the leavings of the troll that the hero slew, the ore of the hold lost to the deep.
3. **The floor** (8.4). A world in which no dungeon holds an artifact or a lesser item gets exactly one lesser item, without a draw.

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
- **Laid** artifact: one that P6-04 8.3 item 1 already places in a dungeon, whatever its state (state 4 or 6 with `site` = the dungeon's site, state 4 with `holder_type` 4 and `holder` = the dungeon site's `settlement`, state 3 with `holder` the inhabitant, state 5 with rest(`holder`) = the site), evaluated on the dungeon rows of P6-04 8.1 and of 4.4. An artifact that matches two dungeons is laid in the one of smallest site id (L-P8).
- **Living monster near a cell**: m with `status` 1 or 2, its kind's `wake` not 3 (deep), its `lair_site` L a `site` row of kind 1 with `ended_year` NULL. A **living lair** is such an L. (P6-04 8.2's inhabitant, "alive at E" with no `wake` test, stays a distinct term: a horror is an inhabitant, never a lure.)
- **Neighbouring regions** of R: the regions b with a `region_border` row (R, b) or (b, R).
- **Beasts of a region R at E**: for each beast b, the `count` of the `beast_population` row (R, b, Y) of largest Y ≤ E; 0 when none. E is `meta.history_end_year`.
- `wake` codes of `monster_kind`: 1 wild, 2 dead, 3 deep. Settlement `ending`: 1 sacked, 2 overrun, 3 plague, 4 famine, 5 left, 6 fled. Mine site `ending` 4: lost to the deep (P5-07). Roles of 86, 88, 89 and 107 found by name through the catalogue (`figure`, `monster`, `hero`, the faction role).
- **Held** dungeon (no lesser prize, Q-P6-04a-3): a mine whose site's `ended_year` is NULL, or a tomb (kind 13) whose `settlement` exists and has no `ruined_year`. A caster's tomb with `settlement` 0 is never held. Fallen fortresses, lairs, dens, cult sanctums, fallen temples and barrows are never held.
- **Fallen fortress**: a dungeon of `origin` 3 whose site is of kind 1 (a lair on a ruin) or kind 15 (ruin) and has a `settlement` s.
- `chance(u, p)` = `pick(u, 1000) < p` and `weighted(u, w[])` as P3-02 4.1; `div` floor division; every product of two non-constant terms is a `checked_mul`.
- L = the largest id of `derived_site` written by P6-04's rules (kinds 11 to 15) in this world; with no P6-04 row, H as P6-04 5.2.
- **Item source**: a source of 8.2 whose prize is an item (kind 3): 2, 3, 4, 5, 7, 9, 11, 13, 14, 15 and 16. Cache sources (1, 6, 8, 10, 12) never count for the floor.

## 3. Order of work (inside the stage `sites`, after P6-04's rules, one thread)

1. P6-04 5 to 8.3 exactly as at its version: intents, ids H + 1 to L, placement, the taken mask, rest(f), `event_site` rows, and the provisional dungeon rows (8.1, 8.2, 8.2a, 8.3). Nothing of P6-04's `derived_site`, `site_layout` or `event_site` rows changes.
2. Fallen temples (4.4) gain dungeon rows when `ended_temple_relics` is 1.
3. The **qualifying** artifacts (4.1); the laid ones stay; the loose ones are grouped (4.2).
4. Each group, in ascending order of its key: the lair rule (4.3), else a den intent (5).
5. Dens: ids L + 1 upward, placed in id order on P6-04's final taken mask (5.2); their `site_layout`, `event_site` and `dungeon` rows.
6. Pass 1, ascending site: the tenant rule (6), artifact goals and the artifact and hoard prize rows (7), lesser prizes (8.1 to 8.3), and the floor's misses (8.4).
7. Pass 2: the floor (8.4), at most one dungeon re-run.
8. Pass 3, ascending site: lesser goals (7.1 item 3), prize ids, levels (9).
9. Rows written as 12.1.

## 4. Artifacts that draw a monster

### 4.1 Qualifying artifacts

An artifact qualifies when its open holding is of state 4, or (4.4) of state 6 at a temple with `ended_year` not NULL while `ended_temple_relics` is 1. A qualifying artifact that is **laid** (2) stays in its dungeon. The others are **loose**.

### 4.2 Groups

Loose artifacts with the same anchor (x, y) form one **group** (ascending artifact id; its **key** is the smallest artifact id; its region is the holdings' region, which is the same for one cell). Several relics lost on one field lie together.

### 4.3 The lair rule (carried off)

For a group G with anchor A and region R, the candidate lairs are the living lairs L (2) with D(L) = `octile5(L.x − A.x, L.y − A.y)` ≤ 5 × `lure_cells` whose `region` is R or, when `lure_neighbours` is 1, a neighbouring region of R (L-P11, Paul's Q-P6-04a-5). The lair of smallest (D, L id) over all candidates **takes** G, whatever its region: the own region has no preference. D is measured from the anchor in both cases. `region_border` is read once per world into a sorted, de-duplicated vector of both orders and tested by binary search; candidates are visited in ascending site id with a strict `<` on D, so ties keep the smaller id.

When a lair takes G: every artifact of G is a prize of L's dungeon (L has a dungeon row by P6-04 8.1: origin 5, or 3 when `settlement` > 0) with `subkind` 2 carried (7.2), and `event_site` gains (e, L) with `link` 4 carried for each artifact's open-holding `event` e, unless (e, L) is already a row (L-P2: link 4 is the one `event_site` link to a history site). A chosen lair without a `dungeon` row is fatal (audit A2). No draw. L's inhabitant is already type 1 by P6-04 8.2. A lair has no capacity, so the order of groups does not change the outcome. With `lure_cells` 0 no lair takes a relic, even at D = 0. Otherwise G makes a den (5).

### 4.4 Fallen temples (`ended_temple_relics` = 1)

A site t of kind 6 temple with `ended_year` not NULL that is the `site` of an open state-6 holding gets a `dungeon` row of `origin` 4 cult sanctum (an addition to P6-04 8.1's table). Its artifacts are laid there (P6-04 8.3 item 1 already reads state 6 with `site` = t). Its inhabitant is the tenant rule's (6). With the field 0 no temple has a row.

## 5. Dens

### 5.1 The row

One `derived_site` row of kind **16 den** per group that no lair takes: `region` R; (x, y) by 5.2; `settlement` 0; `founder_civ` 0; `origin_year` the `from_year` and `origin_event` the `event` of the open holding of the group's key artifact. Dens are sorted ascending by (`origin_event`, key) and take ids L + 1 upward in that order, so every id of P6-04 is unchanged. P6-05 reads only kind-11 rows, so a den makes and moves no land mark (L-P4).

### 5.2 Placement

- When the anchor A is dry, in R, not taken and not near (P6-04 6.1): the den is at A. No draw, not a fallback.
- Else P6-04 6.2's `place(16, key, R, A, 0, den_max_cells, f ≡ 1000, none)` without the `walk_area` condition at level 0 (a den may be a cave in a crag), draws `draw(K_P, 16, key, 0, 0)` and `draw(K_P, 16, key, 0, 1)` on stream 163 (keyed, so no P6-04 draw moves). A den placed at level 1 to 3 is counted in the meta key `sites.den_fallbacks`, not in `sites.fallbacks`.
- The den's cell joins the taken mask before the next den. The den mask is P6-04's final mask (its initial mask plus every P6-04 cell).

### 5.3 Its other rows

`site_layout` (den id, `layout_seed(seed, id)`) as P6-04 4; `event_site` (`origin_event`, den) `link` 1 origin (a new row, outside invariant 2); a `dungeon` row of `origin` 5 lair. Every artifact of the group is a prize of the den with `subkind` 3 denned. The den is never a resting place and never ends.

## 6. The tenant rule

Applied, ascending site, to each den and to each dungeon that holds a laid artifact of state 4 or (4.4) a fallen temple's artifact and has `inhabitant_type` 0 (type 5 with `inhabitant` 0 counts as inhabited and is skipped). R is the site's region; the first rule that applies sets the inhabitant:

| # | Rule | `inhabitant_type`, `inhabitant` |
| --- | --- | --- |
| T1 | an artifact prize of the site is evil, and some `monster_kind` of `wake` 2 (dead) has at least one `monster` row in the world: the smallest such kind id | 7 drawn, the kind id ("the dark relic draws the dead") |
| T2 | the beasts of R at E with `menace` ≥ `den_menace_min`, count > 0 and count × menace > 0 exist: `weighted(draw(K_Z, 3, site, 0, 0), [count × menace])` over them in ascending beast id | 6 beasts, the beast id |
| T3 | the monsters (any `status`) whose `lair_site` is a site of region R and whose kind's `wake` is 1 or 2: kinds in ascending id, weight the number of such monsters of the kind; `weighted(draw(K_Z, 3, site, 0, 1), …)` | 7 drawn, the kind id |
| T4 | otherwise | 0, 0 |

Type 6 and 7 inhabitants are unnamed: a pack or brood of the region's beasts, or creatures of a monster kind that history has seen, which never acted in the chronicle (reading PR1). No `monster` or `beast_population` row is read for anything but these choices, and none is written.

## 7. Goals and prize rows

### 7.1 Goal (replaces P6-04 8.3's list; the first that applies)

1. **artifact** (`goal_type` 1): the smallest artifact id among the dungeon's artifact prizes (laid of any state, carried or denned);
2. **seal** (4), **book** (3), **hoard** (2): as P6-04 8.3 items 2 to 4 (L-S10 kept);
3. **lesser item** (5) or **cache** (6): the dungeon's lesser prize of smallest prize id (8), after the floor; `goal` = that prize's `id` (a floor item laid beside an earlier cache leaves the goal a cache);
4. none.

### 7.2 Prize rows of artifacts and hoards

Every dungeon gets, in this rank order:

1. one `dungeon_prize` row of `kind` 1 artifact per artifact prize, ascending artifact id: every artifact laid there (L-P7: every holding state P6-04 8.3 item 1 places, 3, 4, 5 or 6, qualifying or not) with `subkind` 1 laid, every carried one with 2, every denned one with 3; `ref` the artifact id; `civ` `artifact.civ`; `figure` the open holding's holder when `holder_type` is a figure, else 0; `quality` 0; `worth` 0; `source_event` the open holding's `event`;
2. when the dungeon's site is the `lair_site` of a monster m whose hoard P6-04 8.3 item 4 would give it (P6-04's inhabitant, before the tenant rule), one row of `kind` 2 hoard: `subkind` 0, `ref` m, `quality` 0, `worth` min(`worth_max`, m's `hoard`), `civ` and `figure` 0, `source_event` the `monster_raid` of largest id naming m, else 0; whether or not the hoard is the goal. So a lair that takes a relic keeps its hoard as a second prize.

Books and seals have no prize row (books are P6-06's to copy).

## 8. Lesser prizes and the floor

### 8.1 Which dungeons

A dungeon is **eligible** when its goal after 7.1 items 1 and 2 is none and it is not held (2). An eligible dungeon gets at most `lesser_max` lesser prizes: its sources 1 to 15 (8.2) are tried in ascending source code; source i **yields** when its condition holds and `chance(draw(K_Z, 1, site, i, 0), p_i)`; the first `lesser_max` that yield become prize rows, in source-code order, after the rows of 7.2. Once the dungeon has `lesser_max` rows no later source is tried. Source 16 is never tried here (it has no chance and no yield draw); only the floor lays it (8.4). Lesser prizes create no tomb or barrow dungeon row (L-S7 kept), so a fallen ruler's tomb with no P6-04 row has no sources.

### 8.2 Sources

s is the dungeon site's `settlement` (fortress), L its site, c the realm named. "Item a/a" means `subkind` 1 arms or 2 armour by `weighted(draw(K_Z, 2, site, i, 0), [1, 1])`. Item `quality` 1 to 3; caches have `quality` 0. A fixed-class item (staff, relic, regalia) and source 10's offerings take no draw at w0 2.

| i | Where | Condition | Prize, `subkind` | `civ`, `figure` | `source_event` | `quality` or `worth` | p_i |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | fallen fortress | always | cache by C-town | s.`owner_civ`, 0 | s.`ruin_event` | worth W-town | by s.`ending`: 1 `cache_sacked`, 2 `cache_overrun`, 3 `cache_plague`, 4 `cache_famine`, 5 and other `cache_left`, 6 `cache_fled` |
| 2 | fallen fortress | a site of kind 9 order seat with `settlement` s and `ended_year` not NULL (smallest id) | item a/a | the seat's `founder_civ`, 0 | the seat's `ending_event`, else its `origin_event` | 2 | `order_arms` |
| 3 | fallen fortress | a site of kind 4 tower with `settlement` s (smallest id) | item 5 staff | its `founder_civ`, 0 | its `origin_event` | 2 | `tower_staff` |
| 4 | fallen fortress | a site of kind 6 temple with `settlement` s (smallest id) | item 4 relic | its `founder_civ`, 0 | its `origin_event` | 1 | `temple_relic` |
| 5 | fallen fortress | c = s.`owner_civ` ≠ 0 and forge(c) (8.3) exists with an event ≠ 0 | item a/a | c, forge's smith | forge's event | 1 + [forge depth ≥ 2] + [forge depth ≥ 3] | `smithwork` |
| 6 | site of kind 1 | Σ `hoard` of the monsters with `lair_site` L and `status` 3 (slain) > 0 | cache by C-leavings | 0, 0 | `death_event` of the smallest such monster | W-leavings | `leavings` |
| 7 | site of kind 1 | an event of kind 89 `hero_slain` naming in role `monster` a monster with `lair_site` L (largest such event id) | item a/a | the hero's `figure.civ`, the hero (role `figure`) | that 89 | 1 + [the hero is named in role `hero` by some 88 `monster_slain_by_hero`] | `spoils` |
| 8 | mine | always (not held, so ended) | cache by C-mine | the mine's `founder_civ`, 0 | the mine's 93 of largest id, else its `origin_event` | W-ore | `ore_lost` when the mine's `ending` is 4, else `ore` |
| 9 | mine | depth ≥ 1 (P6-04 2) | item a/a | the mine's `founder_civ`, 0 | as 8 | 1 + [depth ≥ 2] + [depth ≥ 3] | `mine_smith` |
| 10 | cult sanctum, kind 7 | always | cache 5 offerings | 0, 0 | the sanctum's `origin_event` | W-offerings | `offerings` |
| 11 | cult sanctum, kind 7 | always | item 4 relic | 0, 0 | the sanctum's `origin_event` | 1 + [`inhabitant_type` 4] | `sanctum_relic` |
| 12 | tomb of a ruler (kind 13, role 1) | always | cache by C-grave | f's `civ`, f | f's `death_event` | W-grave | `grave_goods` |
| 13 | tomb of a ruler | always | item 3 regalia | f's `civ`, f | f's `death_event` | 1 + [reign ≥ `long_reign_years`] | `regalia` |
| 14 | tomb of a caster (role 5) | always (eligible means it has no book) | item 5 staff | f's `civ`, f | f's `death_event` | 1 | `caster_staff` |
| 15 | barrow (kind 12) | a figure of role 3, 4 or 6 with `status` 4 whose `death_event` is an 86 whose battle (P6-04 2) is the barrow's `origin_event` (smallest id) | item a/a | its `civ`, it | that 86 | 1 + [role 4 or 6] | `barrow_arms` |
| 16 | fallen fortress | laid only by the floor's second step (8.4); "arms of the fallen" (L-P10a) | item a/a, by `weighted(draw(K_Z, 2, site, 16, 0), [1, 1])` | s.`owner_civ`, 0 | s.`ruin_event` | 1 | none |

A fortress site of kind 1 (a lair on a ruin) tries 1 to 7; a fortress of kind 15 tries 1 to 5; a lair (settlement 0) tries 6 and 7. Dens and fallen temples always hold an artifact and are never eligible. f is the tomb's figure (P6-04 5.1 key); **reign** = f's `died` − the year of the `since_event` of f's `ruled` relation row of smallest `since_event` (0 when none).

### 8.3 Forge, cache kinds and worths

- **forge(c)**: the largest depth (P6-04 2) d over every mine (site kind 3) with `founder_civ` c, ended or not, and the figure of role 8 smith with `civ` c of smallest id (0 when none). It exists when d ≥ 1 or such a smith exists. Its event: the `made_event` of the artifact of smallest id with `maker_civ` c; else the 93 of largest id over c's mines; else 0 (then source 5's condition does not hold). Depth 0 with a smith gives quality 1.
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

### 8.4 The floor (L-P10, L-P10a; Paul's "no boring worlds")

Runs once per world after pass 1 (3), only when `floor_item` is 1 and no `dungeon_prize` row of the world is of kind 1 artifact or kind 3 item (caches and hoards do not count). At most one floor item per world.

**Step 1 (L-P10).** A **miss** is a pair (dungeon, item source i) where the dungeon is eligible (8.1), i is an item source of its list (1 to 15), i was reached before the dungeon had `lesser_max` rows, i's condition held (source 5 with a forge event of 0 is not a miss), its yield draw failed, and the dungeon ended pass 1 with fewer than `lesser_max` lesser rows. A source of chance 0 whose condition holds is a miss (its draw always fails; see 29). The miss of highest p_i is taken; ties by smallest site id, then by source code. Its dungeon's sources are tried again with i forced to yield: no yield draw for i, every other draw with its normal key, so the earlier rows are unchanged and i's row takes its source-code place among them; every later prize id shifts by one.

**Step 2 (L-P10a).** When step 1 found no miss: among the fallen-fortress dungeons that are eligible (8.1: no goal from 7.1 items 1 and 2, not held; R2a-1) and hold fewer than `lesser_max` lesser rows, the one of largest W-town (as source 1 computes it, with the `worth_max` cap, whether or not source 1 yielded; R2a-4), ties by smallest site id, gets source 16. Its row follows the dungeon's other lesser rows (R2a-2: 16 is above every fortress source). Its one draw is (2, site, 16, 0).

When neither step finds a dungeon nothing is laid. Goals and levels of the chosen dungeon follow from pass 3 by the normal rules. `prizes.floor_applied` is 1 when either step laid an item, else 0; the step is not stored. The public `lesser_prizes_of` (one dungeon) knows nothing of the floor.

## 9. Levels (amends P6-04 8.4)

`a` = [the dungeon holds an artifact prize]. Cap `LEVELS_MAX` 4 as before.

| Origin and site | `levels` |
| --- | --- |
| tomb (kinds 12, 13) | as P6-04: 1 + [goal ≠ 0] + [inhabited] (L-S11; a lesser goal also adds a level, literal reading) |
| mine | 1 + depth (unchanged; a deep mine is already deep) |
| fallen fortress | 1 + [s.`kind` ≥ 4] + [inhabitant ≠ 0] + a |
| cult sanctum (kind 7; kind 6 fallen temple) | 1 + [inhabitant ≠ 0] + a |
| lair (kind 1, kind 16 den) | 1 + 2 × [type 2 or 3] + [type 6 or 7] + a |

## 10. Tuning `derive.prizes` (fixed id `prizes` of the kind `derive`; `game/data/derive/prizes.toml`)

Required in every data root that has the kind `derive` (the test roots `geo`, `geo-small`, `worldgen/tests/data/routes`, `sites` and `marks` carry a copy; `worldgen/tests/data/prizes` the fixture of 20.4). `PrizesTuning{}` equals the shipped file field for field (audit A1). Every field is written to meta (12.3), and the reader takes the tuning from meta (L-P9). The shipped values are those of one calibration round (18.3) with the lead's round-2 changes.

| Field | Type | Shipped | Meaning |
| --- | --- | --- | --- |
| `lure_cells` | int(0, 256) | 192 | a living lair at most this far (octile, cells; 192 cells is about 3 km) takes a lost relic (4.3); 0 turns the lair rule off |
| `lure_neighbours` | int(0, 1), optional | 1 | 1: a lair in a neighbouring region may take the relic too (L-P11); 0 or absent: own region only |
| `den_max_cells` | int(1, 64) | 8 | a den's greatest distance from its anchor when the anchor is not free |
| `den_menace_min` | int(0, 1000) | 10 | least `beast.menace` of a den's beasts (wolves, bears, giant spiders; not boar or deer) |
| `ended_temple_relics` | int(0, 1) | 1 | 4.4 on or off (Q-P6-04a-4) |
| `lesser_max` | int(0, 4) | 3 | lesser prizes per dungeon |
| `cache_sacked`, `cache_overrun`, `cache_plague`, `cache_famine`, `cache_left`, `cache_fled` | int(0, 1000) each | 500, 800, 800, 550, 350, 650 | source 1's chance by the town's ending (per mille) |
| `order_arms`, `tower_staff`, `temple_relic`, `smithwork` | int(0, 1000) | 900, 1000, 1000, 1000 | sources 2 to 5 |
| `leavings`, `spoils` | int(0, 1000) | 800, 1000 | sources 6, 7 |
| `ore`, `ore_lost`, `mine_smith` | int(0, 1000) | 500, 900, 1000 | sources 8, 9 (ore caches stay: lead, 2026-12-15) |
| `offerings`, `sanctum_relic` | int(0, 1000) | 200, 1000 | sources 10, 11 |
| `grave_goods`, `regalia`, `caster_staff`, `barrow_arms` | int(0, 1000) | 100, 1000, 1000, 800 | sources 12 to 15 |
| `town_worth_permille` | int(0, 1000) | 50 | W-town |
| `leavings_worth_permille` | int(0, 1000) | 250 | W-leavings |
| `ore_worth_per_level` | int(1, 100000) | 400 | W-ore |
| `offerings_worth` | int(1, 100000) | 150 | W-offerings |
| `grave_worth_permille` | int(0, 1000) | 20 | W-grave |
| `worth_max` | int(1, 1000000000) | 1000000 | cap on any worth |
| `long_reign_years` | int(1, 1000) | 50 | source 13's quality step |
| `floor_item` | int(0, 1), optional | 1 | 1: the floor of 8.4; 0 or absent: none (L-P10) |

35 fields, in the file in the table's order. The two optional fields read as 0 when absent, which gives the earlier rule; the canonical encoding of the definition includes their defaults, so a root without them still changes its content hash. The copies in the test roots carry neither field. Loader messages as P6-04 10 (`'derive.prizes.<field>' is <v>; expected an integer from <lo> to <hi>`). No cross-field data check.

## 11. Streams

| # | Stream | draw(key, w0, a, b, k) | Section |
| --- | --- | --- | --- |
| 163 | `derive.sites.place` (P6-04) | gains (16, group key, 0, level 0 or 1) for a den that needs a search | 5.2 |
| 165 | **`derive.sites.prize`** (K_Z), appended last | (1, site, source 1 to 15, 0) yield; (2, site, source 1 to 16, 0) item class or cache kind; (3, site, 0, 0 or 1) tenant T2 or T3 | 6, 8 |

All keyed (P3-02 4.1) by ids stored in the world; no P6-04 draw changes (P6-04's keys use w0 11 to 14 on stream 163).

## 12. Schema 25

### 12.1 DDL (hard rule 7)

Every table of schema 24 unchanged in its DDL. One table, created last, after `land_mark` (48 statements):

```sql
CREATE TABLE dungeon_prize (id INTEGER PRIMARY KEY, site INTEGER NOT NULL, kind INTEGER NOT NULL, subkind INTEGER NOT NULL, ref INTEGER NOT NULL, quality INTEGER NOT NULL, worth INTEGER NOT NULL, civ INTEGER NOT NULL, figure INTEGER NOT NULL, source_event INTEGER NOT NULL) STRICT
```

(`DDL_DUNGEON_PRIZE`.) Rows ascending by (`site`, rank of 7.2 and 8), ids from 1 contiguous in that order. `site` names a site with a `dungeon` row. Empty in a world without `sites`. The empty world grows by one page, to 62 pages (253,952 bytes). `SCHEMA_VERSION`, `PRAGMA user_version`, `meta.schema_version` 25; readers refuse 24.

### 12.2 Codes (new values; no other DDL)

| Column | New values |
| --- | --- |
| `derived_site.kind` | 16 den (shared code space; next free 17) |
| `dungeon.inhabitant_type` | 6 beasts (`inhabitant` a `beast` id), 7 drawn (`inhabitant` a `monster_kind` id) |
| `dungeon.goal_type` | 5 lesser item, 6 cache (`goal` a `dungeon_prize` id) |
| `dungeon.origin` | unchanged (a den is 5 lair; a fallen temple 4 cult sanctum) |
| `event_site.link` | 4 carried (the holding's event and the lair that took the artifact; the one link to a history site, L-P2) |
| `dungeon_prize.kind` | 1 artifact (`ref` artifact; `subkind` 1 laid, 2 carried, 3 denned), 2 hoard (`ref` monster; `subkind` 0), 3 lesser item (`subkind` the class 1 arms, 2 armour, 3 regalia, 4 relic, 5 staff, P5-11's codes; `quality` 1 to 3), 4 cache (`subkind` 1 coin, 2 jewels, 3 plate, 4 ore, 5 offerings) |
| `dungeon_prize` | `quality` 0 unless kind 3; `worth` 1 to `worth_max` for kinds 2 and 4, else 0; `civ`, `figure`, `source_event` 0 when none |

### 12.3 Meta keys

Written with P6-04's keys, in key order, in every world that runs `sites`; each is required there, and a missing, non-canonical or out-of-range value is `meta_value_invalid`:

- `sites.den_fallbacks`: dens placed at level 1 to 3;
- 36 `prizes.*` keys (L-P9): one per field of 10, `prizes.<field>` for `lure_cells`, `lure_neighbours`, `den_max_cells`, `den_menace_min`, `ended_temple_relics`, `lesser_max`, `cache_sacked`, `cache_overrun`, `cache_plague`, `cache_famine`, `cache_left`, `cache_fled`, `order_arms`, `tower_staff`, `temple_relic`, `smithwork`, `leavings`, `spoils`, `ore`, `ore_lost`, `mine_smith`, `offerings`, `sanctum_relic`, `grave_goods`, `regalia`, `caster_staff`, `barrow_arms`, `town_worth_permille`, `leavings_worth_permille`, `ore_worth_per_level`, `offerings_worth`, `grave_worth_permille`, `worth_max`, `long_reign_years`, `floor_item` (an absent optional field is written 0); and `prizes.floor_applied` (0 or 1, 8.4).

### 12.4 Library (`worldgen/derive/sites.hpp`)

Constants `SITE_KIND_DEN` 16, `INHABITANT_BEASTS` 6, `INHABITANT_DRAWN` 7, `GOAL_ITEM` 5, `GOAL_CACHE` 6, `LINK_CARRIED` 4, `PRIZE_ARTIFACT` 1 … `PRIZE_CACHE` 4, `PRIZE_LAID` 1, `PRIZE_CARRIED` 2, `PRIZE_DENNED` 3, the source codes `SOURCE_*` 1 to 15, `SOURCE_FALLEN_ARMS` 16, `PRIZE_SOURCE_COUNT` 15 (the sources 8.1 tries). `PrizesTuning` (35 members) and `prizes_tuning_from` with the field table `prizes_fields()`; pure `tenant_of`, `lesser_prizes_of`. `derive_sites(input, t, pt)`; the two-argument form uses `PrizesTuning{}`, the shipped values. `SitesInput` gains `beasts`, `beast_populations`, `settlement_census` and, last, `region_borders`. `PrizeOutcome::floor_applied` and `SitesResult::floor_applied`. `StageContext::beasts()` and `beast_populations()`; `StageWriter::write_dungeon_prize`, `read_dungeon_prize_rows`.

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

`load` also reads `dungeon_prize`, `beast`, `beast_population`, `monster_kind`, `region_border`, the 37 meta keys of 12.3 and the other inputs of 8; sorted vectors only. `SiteIndex::derived(Y)` still returns kinds 11 to 14 only; a caller that draws dens adds kind 16 itself (16).

## 14. Reader checks (amend `site_tables_problem`)

The reader runs the same `plan_prizes` and `finish_prizes` as the stage on the stored rows, with the tuning from the `prizes.*` meta keys (L-P9), and compares.

Amended: **S1** kinds 11 to 16, and every kind-16 id above every kind 11 to 15 id; when a den comes before a row of kind 11 to 15, the first error names that following row, not the den (R-I1); **S4** a den is dry and in its region; **S5** a den: `origin_event`/`origin_year` of its key artifact's open holding, `settlement` and `founder_civ` 0; **S6** coverage gains "one den per loose group no lair takes" (`derived_site: artifact a<id> has <n> dens`); the den checks run after P6-04's S1 to S8 and match each stored den to the first unused group with its `origin_event` in (`origin_event`, key) order; a den's cell is not recomputed (audit A6); **D1** fallen-temple rows (4.4); **D2** types 6 and 7 as 6 (first match); **D3** goals as 7.1; **D4** levels as 9; **E1** link 4 as 4.3.

New:

| # | Where | Check | Message |
| --- | --- | --- | --- |
| F1 | first after the test that `sites` ran | `prizes.floor_applied` 1 only with `prizes.floor_item` 1 | `meta: prizes.floor_applied is 1 while prizes.floor_item is <v>` |
| F2 | after the recomputation, before D1 to D4 | `prizes.floor_applied` equals the recomputed floor (8.4) | `meta: prizes.floor_applied is <v> and does not fit the prizes` |
| P1 | after D1b, before D2 | `dungeon_prize` ids contiguous from 1, ascending (`site`, rank: kind 1 by ascending `ref`, kind 2, then kinds 3 and 4 together); `site` has a `dungeon` row; `kind` 1 to 4, `subkind`, `quality` and `worth` in 12.2's ranges | `dungeon_prize: p<id> is out of place` |
| P2 | | every qualifying artifact (4.1) is the `ref` of exactly one kind-1 row; any other artifact of at most one (its row, a laid one of L-P7, is held to the recomputation by P4); artifacts checked in ascending id | `dungeon_prize: artifact a<id> is a prize <n> times` |
| P3 | | every kind-2 row's site is the `lair_site` of monster `ref` (L-S10) | `dungeon_prize: p<id> holds the hoard of m<ref> away from its lair` |
| P4 | | the rows are exactly those of 7.2 and 8 (recomputed, draws and floor included) | `dungeon_prize: rows disagree at s<site>` |
| P5 | | `goal_type` 5 or 6: `goal` is the smallest kind-3 or kind-4 row id of the site, of that kind | `dungeon: s<site> has a bad lesser goal` |

A world without `sites`: `dungeon_prize: rows in a world without sites` after the four tables of P6-04.

## 15. World report v7

Header `REPORT_HEADER_V7`. In `[derived_sites]`: `dungeon_inhabitants` gains counts 6 and 7 (eight parts) and `dungeon_goals` 5 and 6 (seven parts); after `dungeon_levels_p50`:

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
floor_item = <prizes.floor_applied>
```

`lost_artifacts` counts qualifying artifacts only (4.1, reading `prizes.ended_temple_relics` from meta), and its parts split those by subkind; the laid rows of other states (L-P7) are prizes but not lost relics (R-I2). `prize_cache_worth`'s p50 is P6-04's percentile over kind-4 rows. Zero denominators print 0. `event_site_rows` stays last; other lines unchanged.

## 16. Drawing and the viewer

As built (viewer notes; the lead moved the glyph and the check names because P6-05 took glyph 32 and checks S5, S6 and M28).

- **Glyph 33 `den`** (`GLYPH_DEN`; radius 3, P6-04 16.1's outline rule): 7 fill cells, (|dx| = 2 and dy ∈ {0, 1}) or (dy = −1 and |dx| ≤ 1), a cave mouth; fill `MARKER_DEN` (139, 90, 43). `MarkerOptions::dens` (default true); dens are drawn by `draw_site_markers` after the other derived sites, ascending id. Fallen temples keep history's temple glyph. The first undefined glyph is 34. The CLI has no new option: `render --markers` draws dens.
- **Markers group**: box `Dens` (after `Tombs and graves`, on by default), model option `dens`, key row `den`. `HistoryState::update_markers` appends the dens of year Y (`origin_year` ≤ Y) to the derived list; their ids are above every other derived id (S1), so they are drawn and hit above the other derived sites.
- **Hover**:
  - den: `den[ of <tenant>] where <artifact> was <lost|cast out>, <year>`, then its dungeon line. The artifact is the den's smallest artifact prize (the group's key); `cast out` when its origin event is kind 119. The tenant is a beast's plural, lower case, or a drawn kind's `noun` (`den of a host of the restless dead`); with no tenant, `den where …`.
  - dungeon line (P6-04 17) gains the inhabitant `, beasts <plural>` and `, drawn <kind name>` (the kind's `name`: `drawn Undead`); lesser goals read `holds the <class> of <figure>` when `figure` ≠ 0, else `holds a <quality> <class>[ of <civilization>]`, and `holds a cache of <cache word>, worth <worth>`; ` (carried off)` follows a carried artifact, in `holds` too; then `; also <prize>, …` for the other prizes in rank order, at most three, joined by commas, then ` and <k> more` (no comma); artifacts by name, hoards as P6-04.
  - A fallen temple has no glyph once ended, so its dungeon line follows the hover of the artifact enshrined there (`fallen_temple_text`); a standing temple's hover already carries its dungeon line (P6-04).
  - A wild lair has no glyph, so a relic carried there is shown only in the browser and the event detail.
- **Browser**: an artifact's entry gains `lies in the den at (<x>, <y>)` or `carried to the lair of <monster> (<x>, <y>)` (the place a cell link; the monster is the dungeon's monster inhabitant, else the site's monster); a figure's entry gains `<class> lies in <site word> (<x>, <y>)` for each kind-3 row naming it; the event detail of a holding event shows `at: lair (<x>, <y>)` for link 4 (no change was needed).
- **Headless checks** (`check_prizes` in `viewer_check.cpp`; options `--expect-den`, `--expect-carried`, `--expect-lesser`; also run with `--expect-dungeon` or a loaded history):
  - **S7** the first den's entry, its hover (built by the check from its own `SiteIndex`), the mouse over its glyph at zoom 8, and its key artifact's `lies in the den` line;
  - **S8** a carried prize whose holding event has a link-4 row to its lair: the lair's dungeon text names it ` (carried off)` and ends the lair's place hover (for a wild lair the text alone), the holding event's `at: lair` line and the artifact's `carried to the lair of` line;
  - **S9** a dungeon with an item goal and one with a cache goal in their places' hovers (the Faded box on, since old ruins are drawn only with it); a figure's item line; a fallen temple's line (reported);
  - **M29** the model's derived pixels with dens equal `draw_site_markers`; the Dens box removes and restores the den entries, key row and every `MARKER_DEN` pixel; `markers-<E>.png` shows a den's mouth and equals the map;
  - amended: S0, the expected marker rows and the key rows include dens; S3's dungeon text is one function, `expected_dungeon_text`, with prizes, and covers inhabitant types 6 and 7; M19 and M21 add `fallen_temple_text`. `headless_check.cmake` requires a den in seed 90 and accepts eight `dungeon_inhabitants` counts.
- **Scan witnesses** (`scan_check_worlds.sh`): `den`, `carried`, `tenant_beasts`, `tenant_drawn`, `fallen_temple`, `goal_item`, `goal_cache`. Check worlds unchanged at 512: seed 90 (a den with a drawn tenant, cast out; item and cache goals; S7, M29, S9), 161 (two carried artifacts; S8, S9), 272 (a beasts tenant at a dungeon and a fallen temple; all checks without expect options).
- **3D track** (told): it may draw a den's mouth at its cell from its `layout_seed`; no check changes.

## 17. Invariants (every seed)

1. **History identity** (hard): every table that exists at P6-03's version except `meta` is byte-identical to the previous generator's on the same seed and parameters; both history reports byte-identical but for `generator_version`.
2. **P6-04 and P6-05 identity** (hard, L-P6): every `derived_site` row with id ≤ L, every `site_layout` row with `site` ≤ L, and every `event_site` row of link 1 to 3 at a site ≤ L is identical to the previous generator's (a den's own link-1 row is new); `land_mark` is identical (L-P4). P6-04's `dungeon` rows are not in the invariant: they carry this stage's goals and levels.
3. **Every lost relic is a prize** (hard): each qualifying artifact is a kind-1 prize of exactly one dungeon (P2); a carried one of a living lair within `lure_cells` in its region or, with `lure_neighbours` 1, a neighbouring region; a denned one of a den within `den_max_cells` of the anchor (or at a fallback level).
4. **Inhabited relics**: every den and every dungeon given a tenant has type 6 or 7 unless T1 to T3 all fail (reported, 18).
5. **Lesser prizes**: only in eligible dungeons (no artifact, seal, book or hoard goal; not held), at most `lesser_max`, each source's condition true; source 16 only by the floor; goal 5 or 6 names the smallest such row.
6. **One hoard, one dungeon** (L-S10) and **one artifact, at most one dungeon**.
7. **Ranges** of 12.2; worths ≤ `worth_max`; levels 1 to 4.
8. **The floor**: with `floor_item` 1, a world holds an artifact or an item row unless no dungeon qualifies for either step; at most one floor item; `prizes.floor_applied` as 8.4.
9. **Determinism**: two runs identical; earlier stages' thread count changes nothing.

## 18. Targets and calibration

### 18.1 Targets and measured values (1024 defaults; A seeds 0 to 99, B 100 to 199; validation review)

| # | Target | Bound | A | B | Verdict |
| --- | --- | --- | --- | --- | --- |
| PZ1 | artifact prize | a dungeon with an artifact prize in at least 50% of worlds, pooled (Paul) | 71% | 66% (pooled 68.5%) | pass |
| PZ1r | ceiling, reported | worlds with a qualifying artifact | 57% | 54% | PZ1 is above it because laid rows of states 3, 5 and 6 count (L-P7) |
| PZ2 | coverage | invariant 3, hard, every world | 200 worlds, 0 failures | | pass |
| PZ3 | inhabited relics | dens and tenanted dungeons with type 6 or 7: at least 90% pooled | not measured by validation's targets part; validation's first pass 108 of 109 dens tenanted; calibration 79 and 69 dens, all inhabited | | met as far as measured (29) |
| PZ4 | content | `dungeons_with_content` per-world median at least 60% and at most 90%, in A and in B | 61.95% (min 45.1%) | 60.55% (min 38.0%) | pass, close to the floor |
| PZ5 | no kind dominates | **restated (lead, 2026-12-15): no `goal_type` above 55%** of the dungeon rows with a goal, in A and in B (r1: 45%) | cache 54.0% of 1,870 (book 20.2, hoard 8.6, item 7.2, artifact 7.0, seal 3.1) | cache 53.2% of 1,720 (book 20.2, hoard 9.0, item 8.8, artifact 6.5, seal 2.3) | pass, 1 to 2 points of margin |
| PZ6 | books not alone | worlds whose every goal-holding dungeon holds a book: at most 5% | 0 | 0 | pass |
| PZ7 | lesser prizes | a lesser item in at least 80% of worlds and a cache in at least 90%; **neither kind above 80% of lesser prizes (restated by the lead, 2026-12-15; r1: 70%)**; no item class above 40% of items; no cache kind above 50% of caches | items 98%, caches 100%; caches 77.2% (1,113 against 328 items); class max 37.5%; coin 49.6% | 96%, 100%; 74.4% (999, 344); 34.6%; coin 49.7% | pass |
| PZ8 | depth | worlds with a dungeon of 3 or more levels: at least 50% | 99% | 99% | pass |
| PZ9 | identity | invariants 1 and 2 on seeds 0 to 9; `--threads 1` against default on seeds 0 to 2 | pass (moved only `file`, `schema`, `table meta`, `dungeon`, `dungeon_prize`, and for dens or carried relics, on seeds 3, 5 and 8, new rows only of `derived_site`, `site_layout`, `event_site`) | | pass |
| PZ10 | size and time | `dungeon_prize` plus the den rows at most 20 KB median at 1024; `generate` at most +0.3 s processor time at 1024, +1 s at 2048 | +4,096 bytes per world (one page); payload 173 to 274 bytes at 1024, 712 to 822 at 2048; +0.04 s mean at 1024, +0.0 s at 2048 | | pass |
| PZ11 | no boring worlds (Paul, 2026-12-15) | no world without an artifact prize or a lesser item, in every set | 0 of 100 | 0 of 100 | pass; the floor applied in 5 (seeds 0, 25, 36, 52, 80) and 9 (121, 123, 124, 126, 142, 144, 165, 193, 197), 14 of 200, all by step 2 (read by row signature: one item, fallen fortress, quality 1, no figure) |

The restated ceilings of PZ5 and PZ7 are a lead ruling of 2026-12-15: Paul wants caches kept and ore caches stay in abandoned mines, and content (PZ4) and the cache share trade against each other, so the bounds on the cache share are set where the content target can be met.

Poorest worlds (PZ11 floor, reported): set A, seed 25, 5 dungeons with content and 5 prize rows (set medians 20 and 16); set B, seed 124, the fewest dungeons with content (7), and seed 142, the fewest prize rows (2), beside 7 hoards (medians 18 and 15). All are floor worlds; none of the floor worlds has a den or a carried relic.

Reported: carried relics in 29 worlds of A (9 at a lair of the relic's own region, 23 at a neighbouring region's) and 17 of B (6 and 13); worlds with a den 39 (52 dens) and 43 (57 dens); dungeons per world median 31 and 29; dungeons with content median 20 and 18. Before L-P11 a relic was carried in about 9% of worlds (88 of 98 loose relics had no living lair in their own region).

### 18.2 What may miss

PZ1 rests on how many worlds end with a lost relic or one at a fallen temple; no artifact is moved by any other rule here.

### 18.3 Calibration (done)

One round (`docs/reviews/p6-04a-calibration.md`) on the chance fields, `lesser_max` (2 to 3) and `lure_cells` (48 to 96). The lead's round 2 then set `lure_cells` 192 with `lure_neighbours` 1 (L-P11), restored `ore` 500 and `ore_lost` 900, and added `floor_item` 1 (L-P10). Every move changes only `derived_site` rows above L, `site_layout` rows above L, `event_site` links 1 and 4 of dens and lairs, `dungeon`, `dungeon_prize` and `meta`.

## 19. Determinism notes

- Integer arithmetic; worths by `checked_mul`/`checked_add` then the cap; weights in T2 by `checked_mul(count, menace)` (counts are populations, menace ≤ 1000). The report's worth sum is at most 10^9 per row.
- One new keyed stream, appended last; every key is (w0, site id or group key, source code, k). No draw depends on how many draws came before; P6-04's draws are untouched since its keys are unchanged and dens draw only under w0 16. Source 16's one draw (2, site, 16, 0) is used by nothing else.
- Groups in ascending key; lairs by (D, id) over ascending site ids with a strict `<`; `region_border` as a sorted unique vector of both orders; kinds and beasts by ascending id; sources by code; dungeons ascending site (stable sort); the floor's choice by (chance descending, site, source) with a strict `>`. Sorted vectors and id-keyed `std::map`/`std::set` only; no unordered container.
- The tenant rule and sources read committed rows of the same run (P6-04 S-R9); every "smallest" or "largest by id" rests on tables read in key order. E has two sources (stage and reader; audit A5).
- No REAL column; rows in the orders of 12.1. `chance` here is `pick(u, 1000) < p`, distinct from history's `chance_pm` (audit A4).

## 20. Tests and golden values

### 20.1 Shards (as built)

| Entry | Files |
| --- | --- |
| `worldgen-tests-prizes` | `derive_prizes_p604a_test.cpp`: data, schema 25 refusal of 24, reader P1, P2, P5, F1, S1, S4 on corrupt copies (exact messages), the 37 meta keys and the `floor_applied` refusals, absent optional fields, report v7, words, accessors, both `from_rows` overloads, glyph 33 |
| `worldgen-tests-prizes-unit` | `derive_prizes_p604a_unit_test.cpp`: the grids |
| `worldgen-tests-prizes-golden` | `derive_prizes_p604a_golden_test.cpp` |
| `worldgen-tests-prizes-property-a`, `-b` | shipped seeds 0 to 9 at 512 and determinism; `prizes-small` seeds 0 to 9 |
| `worldgen-tests-slow-prizes` | suite `prizes-slow` of the golden and property-b files: `prizes-small` 3 and 4, shipped 0 and 1 at 1024, shipped 3 at 2048 |
| `worldgen-cli-tests-prizes` | `cli_prizes_test.cpp` |

Adapter `worldgen/tests/derive/p6_04a_api.hpp` with `p6_04a_api_impl.hpp` (switches `UNMAPPED_P604A_API` and `UNMAPPED_P604A_R2`, both defined), checks `p6_04a_checks.hpp`, property helpers `p6_04a_property_common.hpp`; the engineer's test `p6_04a_engineer_test.cpp` runs in `-other`.

### 20.2 Required tests

1. Data: bounds, `PrizesTuning{}` equal to the shipped file, the id required, the two optional fields absent = 0.
2. Qualifying and laid: lost in a dungeon ruin, in a hamlet ruin (loose), in an empty lair (laid), on a field, cast out; state 6 at a standing and at a fallen temple with the switch on and off; laid rows of states 3, 5 and 6.
3. Groups: two relics at one cell, one den.
4. Lair rule: a living lair at D = 5 `lure_cells` and one cell beyond; in another region not bordering; in a bordering region with `lure_neighbours` 1 and 0; a nearer neighbour beating the own region; a sleeping monster; a horror (wake 3) refused; an ended lair site refused; ties by id; `lure_cells` 0; the hoard kept as a second prize; the link-4 row and its de-duplication.
5. Dens: anchor free (no draw), anchor taken (search, level 1, level 3), ids after L, `sites.den_fallbacks`, P6-04's rows unchanged.
6. Tenant: T1 with and without a dead kind in the world; T2 menace filter and weights; T3; T4; a type-5 inhabitant (`inhabitant` 0) skipped.
7. Sources: each of 1 to 15 with its condition true and false; the yield draw at p = 0 and 1000; `lesser_max` 0, 1, 2; held mine and held tomb; quality steps; each worth formula at 0, 1 and the cap.
8. Floor: off and absent; step 1 by highest chance, ties by site then source; a world with an artifact or item needs none; step 2 by largest W-town, the cap tie, after a cache below `lesser_max`, `lesser_max` 0; step 1 preferred to step 2 (a chance-0 miss); nothing eligible.
9. Goals: artifact over hoard; lesser goal is the smallest row; levels of 9 for each origin.
10. Reader and report on fixtures; F1 and F2; `SiteIndex` accessors and both `from_rows` overloads.
11. Property: invariants 1 to 9 on 20.1's seeds; identity against the previous generator (P6-04's and P6-05's tables).

### 20.3 Reference

`worldgen/tests/reference/p6_04a_prizes_reference.py` (imports `p6_04_sites_reference.py` for P6-04's rows, draws and placement; L-P5: where the spec allowed two readings the reference took the most literal): recomputes from a world file, without the C++, the dens and their placement, links, dungeon rows, prize rows, the floor, the 37 meta keys and the `[derived_sites]` lines. Commands `inputs`, `golden [--check]`, `vectors`, `identity`, `check-world <db> [--tuning shipped|small|DIR] [--cli PATH]`, `dump <db>`, `census`, `selfcheck`, `fixture-tuning`. `check-world --tuning shipped --cli` gave 0 differences on 48 worlds (1024 seeds 0 to 39, 512 seeds 0 to 4, 2048 seeds 0 and 1, 1024 seed 0 `--monster-pressure high`). `p3_data_reference.py` knows the id `prizes` (`kinds_048()`) and the optional fields; `p4_markers_reference.py --version 0.48.0` draws glyph 33.

### 20.4 Fixtures

`prizes-small`: the `sites-small` world at 512 with `worldgen/tests/data/prizes/derive/prizes.toml` (every chance 1000, `lure_cells` 96, no optional field). Hand-made grids in `worldgen/tests/data/prizes/grids.txt` (beast populations, monster kinds with wake, holdings of states 3 to 6, temples, order seats, towers, census rows, 89 and 88 events, region borders, floors), on r1's interim tuning table (the reference's `SPEC_R1`) with both optional fields absent unless a grid sets them.

### 20.5 Golden files

- **New** `worldgen/tests/golden/p6-04a-prizes.txt` (reference: constants, codes, fields, fixture values, data messages, keyed draws, glyph 33, grid result lines, and world cases `prizes-small` 0 to 4 at 512 and shipped 0 and 1 at 1024: row counts, five table hashes, the `[derived_sites]` block, meta lines).
- **New** identity golden `worldgen/tests/golden/p6-04a-identity.txt`, recorded from 0.47.0 (shipped 0 and 1 at 1024, `roads-sea` 8 at 512): every `hash --detail` line but `file`, `schema`, `table meta` and the five tables this stage writes, the row-range hashes of invariant 2, L, and both history reports without `generator_version`.
- **Moved** (each re-recorded from its reference by L-M1; no other line moved): `p3-01-data.txt`, `p3-07-report.txt`, `p6-02-roads.txt` (constants), `p4-01-timeline.txt`, `p4-05-browser.txt`, `p4-04-markers.txt` (header, `table meta`, `table dungeon_prize`, the overlays of the world cases that hold a den); by validation `p0-worlds.txt`, `p1-worlds.txt`, `p3-worlds.txt` and the pinned no-data hashes of `db_determinism_test.cpp` and `stages_pipeline_test.cpp`. `p6-04-identity.txt` and `p6-05-identity.txt` did not move.
- **Hash cases**: none added. Among the twenty-two, dens are in `fa-orders-exile-1024` and `geo-seed-42-512`; carried relics in `p5-monsters-high-1024`, `p6-bridge-1024`, `p6-marks-1024` and `p6-sea-1024`; a floor item in `geo-seed-0-512`, `hist-races-elf-orc-1024` and `hist-span-2000-512`. No case holds all three (29).

### 20.6 Work split

As done: A stage, tuning, stream, schema, `SiteIndex`, checks, report, glyph and CLI (generator engineer); C tests, reference, fixtures, goldens (test writer); D viewer 16 (viewer engineer); E audit (two rounds); F calibration (Sonnet, one round); G validation; integration in two rounds.

## 21. Carried items

| Source | Item | Here |
| --- | --- | --- |
| P6-04 25 item 10, critic F1 (c) and suggestion 4 | an artifact lost with no site gets no dungeon | closed by 4 and 5 (L-P3: P6-04 25 item 10 is superseded; P6-07 hooks the dungeon) |
| P6-04 critic F1 (second look) | 70% of dungeons empty | 8; PZ4 |
| P6-04 critic F6 | levels uniform | 9; PZ8 |
| P6-04 32 A1, A2, A4, A5, A6 | audit advisories (end year from the tables; null tests in `anchor_for`; H as the largest id; max and min of corruption and fallen figure; sort `burial_`) | no build note records a change; A1 is still open as this stage's audit A5 (29) |
| P6-04 21.1 SD6, SD11 | restated bounds | superseded by PZ1 and PZ4 |

## 22. Deferred

1. Names and powers of lesser items (runtime; Q-P6-04a-2).
2. Prizes in tombs of a living realm and working mines (Q-P6-04a-3).
3. A relic kept by a realm that still stands, or borne by a living figure, is not a dungeon prize (it is in the world's hands; P6-07 hooks it).
4. P6-05 might mark corrupted ground round an evil relic's den; not specified here.
5. Copies of books in dungeons (P6-06 may place them in sanctums or towers' ruins).

## 23. Readings

- **PR1** History is closed, so no named monster is added. A relic draws (i) a living monster already in history, whose lair is close (4.3), or else a derived den whose inhabitant is (ii) the region's beasts or (iii) a new derived inhabitant type, unnamed creatures of a monster kind history has seen. The rule picks among them in that order of grounding (T1 puts the dead before beasts for an evil relic). Q-P6-04a-1.
- **PR2** "Lost or cast out at the end of history" is an open state-4 holding. One that P6-04 already lays in a dungeon stays there.
- **PR3** A carried relic leaves its recorded cell for a lair at most `lure_cells` (192 cells, about 3 km) away, in its region or a neighbouring one. The holding keeps the cell; the prize row (`subkind` 2) and link 4 tell the move; P6-07's hook "a relic lost or cast out at a known place" names both.
- **PR4** Design 7 and 8 say nothing of money. Worth is in P5-02's plunder unit, so that a cache and a monster's hoard compare; the runtime turns it into objects.
- **PR5** Design 8: "item quality tiers ... Named items can carry a history record". A lesser item is a stored class and quality tier with its record (realm, figure, source event), no name and no powers.
- **PR6** Books stay P6-06's; nothing here places a book. P6-04's caster-tomb book goal is unchanged.
- **PR7** Codes found by name in the data or as P5-02, P5-07 and P3-06 wrote them (2); confirmed at integration.
- **PR8** P6-04 S-R3 kept `event_site` for derived sites; link 4 is the one link to a history site (L-P2).
- **PR9** Kind 16 is the next free site code after P6-04; P6-05 took glyph 32, so the den is glyph 33 (L-P1).
- **PR10** A fallen temple (4.4) is a dungeon of origin 4, which P6-04 25 item 4 left to P6-09; only when it still enshrines a relic.
- **PR11** Lesser prizes only where the goal would be none, so a book tomb, a hoard lair or a sealed mine is unchanged except for the artifacts of 4 and 4.4.
- **PR12** (impl) Source 5 needs a realm: `owner_civ` 0 has no forge. T2 drops a beast whose count × menace is 0.
- **PR13** (tests R-3, R-4, R-12) An artifact laid at two sites goes to the smaller (L-P8); a hoard prize uses P6-04's inhabitant; a den's `origin_year` is its key holding's `from_year`.
- **PR14** (floor) An "item source" is a source whose prize is kind 3; a miss whose source chance is 0 is eligible in step 1 (open, 29).

## 24. Proposals entry ("P6-04a Dungeon prizes", filed by the lead)

**Dungeon prizes: relics that draw a monster, lesser items and caches (P6-04a).** For design 5 ("Dungeons"), 7 ("Dungeons": loot tables) and 8 (items). Schema 25 adds table `dungeon_prize` and the codes `derived_site.kind` 16 den, `inhabitant_type` 6 beasts and 7 drawn, `goal_type` 5 lesser item and 6 cache, `event_site.link` 4 carried. Every relic lost or cast out at the end of history lies in a dungeon: a living monster's lair close by, in the relic's region or a neighbouring one, carried it off, or a den at its cell holds it, guarded by the region's dangerous beasts or by unnamed creatures of a kind the region has seen (the dead for an evil relic); a relic left in a fallen temple makes the temple a dungeon. A dungeon with no goal may hold up to three lesser prizes chosen from its history: a lesser magic item (class, quality tier, maker or owner realm, the figure whose it was, the event it bears witness to) or a cache of coin, jewels, plate, ore or offerings with a worth in the plunder unit of monster hoards. A world in which no dungeon holds an artifact or a lesser item gets one item without a draw (Paul's "no boring worlds"). The design says nothing of lesser magic items or money; it is asked to adopt "a lesser item is a class and quality tier with a history record; its name and powers are the runtime's" and "worth is in the hoard unit". History is unchanged.

## 25. Questions for Paul (decided)

- **Q-P6-04-8** (2026-12-14): dungeon prizes changed, as quoted at the top; this stage.
- **Q-P6-04a-1** (2026-12-14, as recommended; widened by Q-P6-04a-5): what guards a lost or cast-out relic. A living monster (not a horror) with a lair close by carries it off; otherwise a den at its cell, held by the dead if the relic is evil, else by the region's dangerous beasts, else by unnamed creatures of a monster kind that has laired in the region.
- **Q-P6-04a-2** (2026-12-14, as recommended): a lesser magic item is a stored record only: class, quality 1 to 3, realm, figure and event; names and powers at runtime.
- **Q-P6-04a-3** (2026-12-14, as recommended): no caches or items in places a living realm still holds (working mines, tombs of standing towns).
- **Q-P6-04a-4** (2026-12-14, as recommended): a relic still enshrined in a fallen temple makes the temple a dungeon (`ended_temple_relics` 1).
- **Q-P6-04a-5** (2026-12-15, "yes I think so"): a monster whose lair is in a neighbouring region within about 3 km (192 cells) may carry off a relic (L-P11).
- **Q-P6-04a-6** (2026-12-15): the measured shares of worlds with each outcome are acceptable, with a principle: "we should also ensure no boring worlds where none of these things happen" (L-P10, L-P10a, PZ11).

## 26. Points for the lead (resolved)

1. PZ1 depends on history: met (68.5% pooled) with the laid rows of L-P7.
2. P6-04 25 item 10 is superseded (L-P3).
3. Link 4 names a history lair (L-P2).
4. Moving a relic (PR3): the recorded cell is kept and the hook can name both.
5. Versions: L-P1 (0.48.0, schema 25, report v7, stream 165, kind 16, glyph 33).
6. Design silence on lesser items and money: proposals entry 24.
7. T2 and T3 read `beast_population` and `monster` only.

## 27. Rulings (lead, 2026-12-14 and 2026-12-15)

Each is written into the section named.

- **L-P1** Versions: generator 0.48.0, schema 25, world report v7, stream 165 `derive.sites.prize`, site kind 16, glyph 33 (P6-05 took 32), viewer checks S7 to S9 and M29 (P6-05 holds S5, S6, M28) (header, 11, 12, 16).
- **L-P2** Link 4 is an `event_site` row at a history lair (4.3, 12.2).
- **L-P3** P6-04 25 item 10 is superseded by this stage (21).
- **L-P4** History and `land_mark` stay byte-identical; a den makes no land mark (5.1, 17).
- **L-P5** The reference takes the most literal reading where two were possible (20.3).
- **L-P6** Invariant 2 covers the rows at sites ≤ L only; a den's own link-1 row is new (17).
- **L-P7** Laid prize rows cover every holding state P6-04 8.3 item 1 places in a dungeon; P2 holds qualifying artifacts to exactly one row and others to at most one (7.2, 14).
- **L-P8** An artifact laid at two dungeon sites goes to the smallest (2).
- **L-P9** Every `derive.prizes` field is a `prizes.*` meta key; the reader takes the tuning from meta (10, 12.3, 14).
- **R-I1** S1 names the first kind 11 to 15 row that follows a den (14).
- **R-I2** `lost_artifacts` counts qualifying artifacts only (15).
- **L-P10** The floor's first step, `floor_item`, `prizes.floor_applied`, the report line (8.4, 10, 12.3, 14, 15).
- **L-P10a** The floor's second step and source 16 "arms of the fallen"; readings R2a-1 (a step-2 dungeon is eligible by 8.1), R2a-2 (its row follows the other lesser rows), R2a-3 (16 is never tried, its draw is (2, site, 16, 0)), R2a-4 (W-town with the cap) accepted (8.2, 8.4).
- **L-P11** Neighbouring lairs and `lure_neighbours` (4.3, 10).
- Audit A1 (`PrizesTuning{}` equals the shipped file) and A2 (a carried relic whose lair has no `dungeon` row is fatal) (4.3, 10); round-2 advisory R2-A1 (F2, `floor_applied` equals the recomputed floor) (14).
- Restated PZ5 and PZ7 ceilings (18.1).

## 28. As built

- Code: `worldgen/src/derive/sites_prizes.cpp` (new: `plan_prizes`, `finish_prizes` in three passes, `tenant_of`, `lesser_prizes_of`, `w_town`), `place_dens` in `sites_place.cpp`, `sites.cpp`, `sites_dungeon.cpp`, `site_checks.cpp` (den checks, P1 to P5, F1, F2), `site_index.cpp`, `sites_report.cpp`, `sites_draw.cpp`, `markers.cpp`; tuning schema `derive_prizes_schema` in `src/data/kinds_roads.cpp`. One definition of a living lair (`Facts::living_near`, `living_lair`, a sorted vector); borders in `Facts::borders_` with `Facts::borders(a, b)`.
- 165 streams; 48 DDL statements; an empty world 62 pages.
- Identity against 0.47.0: only `file`, `schema`, `table meta`, `dungeon` and `dungeon_prize` move, and on a world with a den or a carried relic new rows of `derived_site`, `site_layout` and `event_site`; history reports identical but for `generator_version`; `land_mark` identical.
- No engine defect was found in round 2. Round 1's integration fixed two engine differences (laid rows of other states, L-P7; `lost_artifacts`, R-I2).
- World bytes moved in round 2 at the unmerged 0.48.0 without a version bump (lead ruling): any round-1 0.48.0 world fails `SiteIndex::load` (no `prizes.floor_applied`).

## 29. Open after this stage

1. Audit A4 (round 1): `chance` in `sites_prizes.cpp` is a second per-mille chance formula, outside the lint rule `history-local-chance`; move it to a shared derive header and extend the rule when a second derivation stage needs one.
2. Audit A5 (round 1): E has two sources (stage `history_params().span`, reader `meta.history_end_year`), and here it reaches T2's weights; one accessor (with P6-04's A1 and P6-05's A1).
3. Audit A6 (round 1): the reader does not recompute a den's cell; a den moved to another free cell of its region passes. The reference's `check-world` covers cells.
4. Audit R2-A2: step 1 of the floor may pick a miss whose source chance is 0 (a hand-made tuning that switches a source off may still see it laid). Shipped tuning has no zero chance. The rule should say whether chance 0 is eligible.
5. Step 1 of the floor never fired in 240 worlds (40 at integration, 200 in validation): with most item chances at 1000 a source whose condition holds yields. Every floor item so far is source 16. The step is not stored, so validation read it by row signature (validation finding 2).
6. Coin is 49.6% (A) and 49.7% (B) of caches against the bound of 50%.
7. PZ3 was not measured in validation's targets part (108 of 109 dens tenanted in its first pass; calibration found every den inhabited).
8. A wild lair has no glyph, so a relic carried to it shows only in the browser and the event detail.
9. No check world has a den held by beasts (seeds 129 and 151 at 512 have one).
10. No single hash case holds a den, a carried relic and a floor item together (floor worlds are the poorest, with no den or carried relic); 1024 seed 5 holds a den and a carried relic.
11. PZ4 is close to its floor in B (60.55%, one world at 38.0%), and PZ5's cache share has 1 to 2 points of margin.
12. P6-04's reference port was not taught kind 16 and link 4; P6-04's tests compare only invariant 2's rows at 0.48.0.
13. `lesser_prizes_of` (one dungeon) does not apply the floor.

## Revision notes

- r2 (2026-12-15): as built. Rulings L-P1 to L-P11, L-P10a, R-I1, R-I2 and audit A1 and A2 written into the sections they change (27): the neighbouring-lair rule (4.3), laid rows of every state (7.2), source 16 and the floor (8.2, 8.4), the optional fields and shipped values (10), the 37 meta keys (12.3), F1 and F2 (14), report line `floor_item` (15), invariant 2 (17); versions, glyph 33 and the viewer as built (16); measured targets with PZ5 and PZ7 restated and PZ11 added (18.1); Paul's answers (25); open items (29).
- r1 (2026-12-14): first text.
