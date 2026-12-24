# P6-09a New named monsters

Stage spec, **r1**. Amends `docs/specs/p5-02-beasts-monsters.md` (below "P5-02"; with its amendments by P5-03 9, P5-06 7.7, P5-07 and P5-08) and, in one rule, `docs/specs/p6-08a-creatures-of-place.md` (below "P6-08a"). Generator **0.61.0** (P6-09d is 0.60.0), schema **36 with no DDL change** (new code values, section 10), history report format **v24**, world report format **v21**. **History bytes change in every world made from the shipped data**, once, and every derived table is made again from the new history.

Section numbers of other specs are written "P5-02 6.4.2"; plain numbers are this spec's.

## 0. Scope and words

In scope: four new `monster` kinds in the shipped data; eleven optional fields of the `monster` record and four optional tuning fields, each of which gives the earlier rule when absent; one new event kind, three new event values, one new site ending code, one new stream; one give-way rule in the `creatures` stage; reports, reader checks, the re-recording of goldens.

Out of scope: any rule of peoples, conflict, relations, alliances, vassalage, figures, pantheon, guilds, orders, artifacts or roads (each reads the new monsters through the seams it already has, section 13); new structure kits for the new lairs, a lair glyph, runtime behaviour (P6-10 or later, section 26).

- **New kind**: one of `griffin`, `hag`, `hydra`, `lake_serpent`. **Old kind**: one of the nine shipped at 0.60.0.
- **Kinds-off root**: the shipped data root with the four new monster files removed and `floor_after_permille` set to 0 in `history/monsters.toml`. Every other file as shipped at 0.61.0.
- **Led hunt**: a hunt of P5-02 6.4.2 for which P5-06 7.7, as amended by P5-08 (a champion hunts ahead of the hero), has a figure for the role `hero`.
- **Shore cell** of region r: a cell with layer `region` = r and `water` = 0 that has a 4-neighbour inside the map with `water` = 2 (lake).
- E: the history's end year (years 0 … E − 1). Y: the step's year. M: the pressure factor of P5-02 4.3. `div` is floor division of non-negative integers unless stated.

## 1. Purpose

Paul, 2026-12-17: "we'll need more variety than that. We should think of more mythical and magical monsters to add to the world in places where it makes sense" (proposals entry "More mythical and magical creatures"; Q-P6-09a-1, decided). The named monsters are trolls, ogres, giants, wyverns, dragons, the undead and three deep horrors: all but the undead live on high or poor ground and all act alike (raid, sleep, are hunted). This stage adds four kinds that act in history as those do, each tied to the place that explains it and each giving history one thing no old kind gives:

| Kind | Its place | What it gives history |
| --- | --- | --- |
| **Hydra** | the heart of a great fen | A monster no levy can kill: an unled hunt that would slay it only maims it, and it comes back. Only a hero or a god's champion ends it (6.5) |
| **Griffin** | the highest crag of a mountain region | A monster with a path: driven off, it leaves its eyrie and takes a new one in another region, carrying its hoard; it leaves old eyries behind (6.6) |
| **Hag** | deep in a wet wood, a fen or an old forest, near people | A monster of slow harm: her raids kill few, but each lays a wasting on the region that slows its growth for years (6.7) |
| **Lake serpent** | the shore of a great lake | A monster of one water: it strikes only settlements on a lake shore, sleeps for centuries and never dies of age (6.4) |

It reopens history, which P6-02 had closed (design section 6: "History is reopened once more at the end of phase P6"). The change is controlled: with the kinds-off root every history and derived table equals 0.60.0 but for the catalogue tables and `meta` (section 16, the control), so nothing moves except through the four data files and the fields they set.

## 2. Inputs

As P5-02 3. Besides: layers `water` and `biome` (read once, at the subsystem's first run, with `elevation` and `habitability`); table `biome` (key by id). No other new input. The `creatures` stage reads `monster`, `monster_kind` and `site`, which it already reads.

## 3. Place in the code

No new subsystem, stage or table. The rules are in `worldgen/src/history/monsters.cpp` (a new file `monsters_myth.cpp` for 6.4 to 6.8 is suggested), the data kind in `src/data/kinds_history.cpp`, the catalogue in `event_catalogue.cpp`, the reader checks in the monster part of `monster_tables_problem`, the give-way rule in `worldgen/src/derive/creatures*.cpp`. Step order, the engine and `EngineConfig` are unchanged.

**Switches.** There is no master switch; each rule is switched by its data:

| Rule | On when | Absent or 0 gives |
| --- | --- | --- |
| 6.1 kind ids | a kind has `id_rank` > 0 | canonical id order, as built |
| 6.2 shore habitat, habitat floor | `shore_weight` > 0; `habitat_min` > 0 | P5-02 6.3.1 as built |
| 6.3 lair ground | `lair_ground` ≠ `any` | P5-02 6.6.1's wild cell |
| 6.4 prey | `prey` = `shore` | P5-02 6.4.1's candidates |
| 6.5 hero only | `hero_only` = true | P5-02 6.4.2 as built |
| 6.6 roaming | `roams` > 0 | a driven-off monster stays |
| 6.7 wasting | `curse_permille` > 0 | no wasting |
| 6.8 floor | tuning `floor_after_permille` > 0 and a kind with `floor_rank` > 0 | no floor |
| 14 give way | tuning `derive.creatures.kin` non-empty | P6-08a 6.1 as built |

No old kind sets any of these fields, and the fixture data roots (`geo`, `geo-small`, `ferry` and every root under `worldgen/tests/data/` that carries its own monster files) **keep their nine kinds and gain no field**, on purpose: their histories are the control (section 16).

## 4. Data

### 4.1 Kind `monster`: eleven optional fields

Appended to the record after `digs`, in this order. "Absent" is the value the loader supplies.

| Field | Type | Absent | Meaning |
| --- | --- | --- | --- |
| `id_rank` | int(0, 100) | 0 | 6.1: kinds are numbered by (`id_rank`, canonical id) |
| `habitat_min` | int(0, 10000000) | 0 | 6.2: the least habitat H_k(r) of a region it may appear in or roam to |
| `shore_weight` | int(0, 1000) | 0 | 6.2: habitat per shore cell, per mille |
| `lair_ground` | enum(`any`, `high`, `biome`, `lake_shore`) | `any` | 6.3: where in its region the lair lies |
| `lair_biomes` | array(string(32), 0, 8) | [] | 6.3: the biome keys of `lair_ground` = `biome` |
| `prey` | enum(`any`, `shore`) | `any` | 6.4: which settlements it raids |
| `hero_only` | bool | false | 6.5: only a led hunt slays it |
| `roams` | int(0, 4) | 0 | 6.6: driven off, it moves up to this many borders |
| `curse_permille` | int(0, 500) | 0 | 6.7: growth lost in a region under its wasting |
| `curse_years` | int(0, 1000) | 0 | 6.7: how long a wasting lasts |
| `floor_rank` | int(0, 100) | 0 | 6.8: its place in the floor's order; 0 = not a floor kind |

Checks, appended after `monster_deep_biomes`, in this order (message in brackets):

1. `monster_wild_habitat` is amended: a `wild` kind has a biome weight above 0 **or** `shore_weight` above 0 (message unchanged).
2. `monster_lair_biomes`: `lair_ground` = `biome` exactly when `lair_biomes` is non-empty (`lair_biomes needs lair_ground 'biome'` / `lair_ground 'biome' needs lair_biomes`); each entry names a `biome` definition (`lair_biomes[<i>] '<k>' is not a biome`); no entry repeats an earlier one (`lair_biomes[<i>] '<k>' repeats lair_biomes[<j>]`).
3. `monster_curse_pair`: `curse_permille` > 0 exactly when `curse_years` > 0 (`curse_permille and curse_years must both be 0 or both above 0`).
4. `monster_myth_wild`: a kind with `roams` > 0, `shore_weight` > 0, `habitat_min` > 0, `lair_ground` ≠ `any` or `floor_rank` > 0 has `wake` = `wild` (`<field> needs wake 'wild'`, the first such field in the order of the table above).
5. `monster_roams_no_overrun`: `roams` > 0 needs an empty `overruns` (`a roaming monster overruns nothing`).

`monster_kind` (the table) gains no column: none of the eleven fields is stored (as `digs`, P6-09 13.1). The content hash of a data root moves with new files and, where the loader hashes supplied values, with the new fields (section 24 item 3).

### 4.2 Shipped: the four kinds

`game/data/monsters/<id>.toml`, one file each. Values marked † are starting values that the calibration (19) may move; every other value is fixed by this spec. Habitat weights not listed are 0.

| id | name | noun | grouped | wake | biomes | wake_rate | naming_culture |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `griffin` | Griffin | a great griffin of the peaks | false | wild | alpine 700, highland_moor 500 | 35† | human |
| `hag` | Hag | a hag of the old wood | false | wild | wet_woodland 700, fen 500, marsh 500, temperate_forest 250 | 12† | human |
| `hydra` | Hydra | a hydra of many heads | false | wild | fen 900, marsh 700 | 80† | orcish |
| `lake_serpent` | Lake Serpent | a great serpent of the lake | false | wild | (none) | 250† | elven |

| id | name_forms | lair_forms | raid_phrases | slayer_epithet |
| --- | --- | --- | --- | --- |
| `griffin` | `{root} Goldwing`, `{root} Stormcrest`, `{root} of the High Airs`, `{root} the Sky-King`, `{root}` | `{root}'s Aerie`, `The High Nest of {root}` | `stooped on the herds of`, `carried off the gold of`, `harried the high pastures of` | `Skyhunter` |
| `hag` | `Old Mother {root}`, `{root} the Crone`, `Black {root}`, `{root} of the Reeds`, `Granny {root}`, `{root}` | `The Black Hearth of {root}`, `{root}'s Hovel` | `laid a wasting on`, `soured the wells of`, `came by night among the cradles of` | `Witchbane` |
| `hydra` | `{root} the Many-Headed`, `{root} the Undying`, `{root} Fenmaw`, `{root}` | `The Mire of {root}`, `{root}'s Wallow` | `crawled out of the fen upon`, `fouled the waters of`, `fell upon` | `Hydrabane` |
| `lake_serpent` | `{root} the Long`, `{root} Coldcoil`, `{root} of the Deep Water`, `{root}` | `The Drowned Cave of {root}`, `{root}'s Water` | `rose from the lake against`, `dragged down the boats of`, `took the fishers of` | `Serpentbane` |

| id | might | range_hops | raid ‰ | toll min–max ‰ | kill_max | overruns | overrun ‰ | active_years | rewake_ppm | lifespan_years | max_alive | flare | hoard ‰ | digs |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `griffin` | 900 | 3 | 140† | 5–30 | 25 | — | 0 | 50 | 3000† | 1500 | 2† | false | 30 | 0 |
| `hag` | 250 | 1 | 90† | 10–40 | 30 | — | 0 | 200 | 4000† | 600 | 2† | false | 4 | 0 |
| `hydra` | 3500 | 1 | 70† | 30–110 | 180 | hamlet | 1000 | 80 | 1500† | 0 | 1 | false | 6 | 0 |
| `lake_serpent` | 2500 | 1 | 50† | 20–90 | 120 | — | 0 | 25 | 500† | 0 | 1 | false | 10 | 0 |

| id | id_rank | habitat_min | shore_weight | lair_ground | lair_biomes | prey | hero_only | roams | curse_permille | curse_years | floor_rank |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `griffin` | 1 | 0 | 0 | high | — | any | false | 2 | 0 | 0 | 3 |
| `hag` | 1 | 0 | 0 | biome | wet_woodland, fen, marsh, temperate_forest | any | false | 0 | 60† | 40† | 4 |
| `hydra` | 1 | 400† | 0 | biome | fen, marsh | any | true | 0 | 0 | 0 | 1 |
| `lake_serpent` | 1 | 150† | 1000 | lake_shore | — | shore | false | 0 | 0 | 0 | 2 |

Why these values: none of the four is a `flare` kind, so none starts a flare-up and the count of active years, and with it the wars, moves only through raids. The hydra is the one great kind (might above the undead's 1,500, below the dragon's 6,000). The griffin loves gold (`hoard` 30 per mille, the dragon's is 40) and kills few. The hag is weak in arms (250) and long awake. The serpent wakes for a generation and sleeps for some two thousand years.

Names: `Old Mother Edra`, `Edra the Crone`; `Karth Goldwing`; `Urzag the Many-Headed`; `Saelith Coldcoil`. The nouns differ from the nouns of the creatures of place of the same kind (14), so a sentence tells the named one from its lesser kin.

### 4.3 Tuning

`history.monsters` gains three optional fields, after `deep_stir_permille`, in this order:

| Field | Type | Absent | Shipped | Meaning |
| --- | --- | --- | --- | --- |
| `prey_shore_cells` | int(1, 32) | 4 | 4 | 6.4: how near a lake a settlement must lie (Chebyshev, cells) |
| `curse_max_permille` | int(0, 500) | 150 | 150 | 6.7: the most growth all wastings take from one region |
| `floor_after_permille` | int(0, 1000) | 0 | 600† | 6.8: the share of the span after which the floor acts; 0 off |

`derive.creatures` gains one optional field, last: `kin`, array(record {`creature`: string(32), `monster`: string(32)}, 0, 16), absent = empty. Shipped: (`fen_hag`, `hag`), (`griffin`, `griffin`), (`hydra`, `hydra`), (`lake_serpent`, `lake_serpent`). Check `creatures_kin`: each `creature` names a `creature` definition and each `monster` a `monster` definition, no `creature` twice (`kin[<i>]: '<k>' is not a creature` / `is not a monster` / `repeats kin[<j>]`). The seven fixture roots that carry `creatures.toml` keep it without the field.

`history.report` (every data root, fixture roots included, since the catalogue is compiled in): the template of kind 149 and the amended templates of kinds 48 and 51 (8.2).

## 5. State (additions to P5-02 5)

- Per region: `shore(r)`, the number of its shore cells (fixed; 6.2).
- Per kind and region: H_k(r) as 6.2 (replaces the as-built `habitat_kind_` value; equal to it for a kind with `shore_weight` 0).
- **Wastings**: a list of (region, monster, until year, per mille, event), in the order laid; at most one entry per (monster, region).
- Per settlement, computed on first use and kept: `near_lake(u)` (6.4). Cells do not move, so the value is fixed.
- Members hold ids and integers only (P3-04 6.9; lint `history-member-held-reference`).

## 6. Rules

### 6.1 Kind ids

`monster_kind.id` = 1, 2, … over the `monster` definitions sorted by (`id_rank` ascending, canonical id order). With the shipped data the nine old kinds keep ids 1 to 9 (`dragon` 1 … `zhakul` 9) and the new kinds are `griffin` 10, `hag` 11, `hydra` 12, `lake_serpent` 13. Every loop "over the kinds in ascending id" and every draw key that holds a kind id (P5-02 6.3.1's `D(hist.monsters.wake; r, k, 0)`, `rise`, P5-07's kind draws) uses this id, so no key of an old kind changes. A data root in which every `id_rank` is 0 is numbered as at 0.60.0.

### 6.2 Habitat (amends P5-02 6.2.1 for monster kinds, and 6.3.1)

At the first run, one row-major scan counts `shore(r)` for every region. Then, for each kind k and region r:

```
H_k(r) = ( Σ over r's region_biome rows (r, b, cells): cells × weight_k(key(b))  +  shore(r) × shore_weight_k ) div 1000
```

(one division of the whole sum, as built). In 6.3.1 the test "H_k(r) > 0" becomes **H_k(r) ≥ max(1, `habitat_min`_k)**; nothing else of 6.3.1 changes (the chance p, its key, the order of kinds and regions, one creation per step). So a serpent appears only at a region with at least 150 lake-shore cells and a hydra only where fen and marsh weigh at least 400.

### 6.3 Lair ground (amends P5-02 6.6.1 for `appear` and for 6.6)

F(r) = the cells of region r with `water` = 0 that are not taken (P5-02 6.6.1's "taken"), in row-major order. The lair cell of a kind k in region r is the first cell of its candidate set C under its ranking; when C is empty, the wild cell of P5-02 6.6.1 (which itself falls back to the region's seed cell).

| `lair_ground` | C | Ranking (each ends: smaller y, then smaller x) |
| --- | --- | --- |
| `any` | F(r) | smallest `habitability`, then largest `elevation` (as built) |
| `high` | F(r) | largest `elevation` |
| `biome` | the cells of F(r) whose `biome` layer value is the id of a biome named in `lair_biomes` | smallest `habitability`, then smallest `elevation` |
| `lake_shore` | the shore cells of r that are in F(r) | smallest `habitability`, then smallest `elevation` |

A lair of an overrun (P5-02 6.4.3) and a rising at a ruin (6.3.2) are at the settlement's cell, as built. `high` is the ranking of the outposts' height (P5-02 6.6.1) and of `height_cell`; a cell an open tower, outpost or refuge holds is taken, so an eyrie never shares one.

### 6.4 Prey (amends P5-02 6.4.1's candidates)

`near_lake(u)`: some cell (x′, y′) inside the map with |x′ − x_u| ≤ c and |y′ − y_u| ≤ c has `water` = 2, c = `prey_shore_cells`. For a monster whose kind has `prey` = `shore`, a settlement u is a candidate of a raid only when `near_lake(u)`. Weights, the draw, the toll and the overrun test are unchanged. No candidate: no raid and no draw, as built. The lake need not be the lair's own; within `range_hops` 1 it nearly always is.

### 6.5 Hero only (amends P5-02 6.4.2 and P5-06 7.7)

For a monster whose kind has `hero_only`: when the outcome draw of a hunt by civilization c gives **slain** and the hunt is **not led**, the outcome is **driven off** instead: `monster_driven_off` as built (asleep, `drive_until` = Y + `drive_years`), with the value `maimed` = 1. The odds, both draws and their keys are unchanged; a led hunt, a "driven off" outcome and a failed hunt are exactly as built (a `maimed` row is written only when it is 1; a reader reads a missing row as 0). So a `hero_only` monster's death event is never a `monster_slain` (kind 50): it is a `monster_slain_by_hero` (88), or `monster_died` (52) when it has a lifespan.

### 6.6 Roaming (new; after a driving off)

Directly after a `monster_driven_off` event d is appended for monster m of kind k with `roams`_k = h > 0, in the same step (T4), when m is not `holds_settlement`:

1. Targets: the regions r′ with 1 ≤ hops(lair region, r′) ≤ h (m's hop distances, P5-02 5), not an islet, with no open lair, with H_k(r′) ≥ max(1, `habitat_min`_k), in ascending id. Weight w(r′) = min(H_k(r′), 1000000). No target: nothing more happens (it sleeps where it is, as built), and nothing is drawn.
2. r′ = `weighted(D(hist.monsters.roam; m, 0, 0), [w])` (P3-02 4.1; w0 the step's year, as every monsters draw).
3. A new site s′ = `next_site_id()` (kind 1, region r′, cell by 6.3 for k, settlement 0, founder 0, monster m), named by P5-02 9.2 with the monster's root (stream `hist.monsters.lair_name` keyed by s′, as an overrun's lair).
4. Append **`monster_moved`** (kind 149; year Y, region r′, settlement 0; participants m `monster`, s′ `lair`, the old lair `former`; cause d). s′ has origin year Y and that event.
5. The old lair ends in year Y with that event and **ending 10** (its monster moved on). m's lair = s′; its hop distances are recomputed from r′. Its sleep, `drive_until`, hoard, waking and sleeping events and its last-raid list are unchanged.

The caps of P5-02 6.3 hold: the monster is not new, and r′ had no lair. A move is not a creation and does not use the step's one creation. A monster may move any number of times in its life, at most once per driving off.

### 6.7 The wasting (new; amends P5-02 6.2.2's growth factor)

After a `monster_raid` (48) by monster m of kind k with `curse_permille`_k > 0 on a settlement in region r: the event carries the value `curse` = `curse_years`_k (a row written only for such a kind; missing reads as 0), and the wasting entry (r, m) is set to until = Y + `curse_years`_k, per mille `curse_permille`_k, event = the raid (a new entry, or the existing entry of (m, r) replaced in place).

Wherever P5-02 6.2.2 computes g(r) (the end of T1 and of Q1, Y the step's year, a quiet step's first year):

```
drop every entry with until ≤ Y
W(r) = min(curse_max_permille, Σ per mille over the entries of r)
g(r) = max(500, g(r) − W(r))
```

Peoples reads g(r) as before (P5-02 7.1); no rule of peoples changes. A wasting outlives its monster: the entry stays until its year. With the shipped values g(r) ≥ 900 − 150 = 750 (P5-02 invariant 2, amended in 17). A raid in T4 acts on growth from the next step.

### 6.8 The floor ("no boring worlds"; no draw)

A **floor kind** has `floor_rank` > 0. With f = `floor_after_permille` > 0, in T4 and in Q4, after the step's ordinary creation attempts (P5-02 6.3.2, then 6.3.1), when all of these hold: no creation happened this step; Y ≥ E × f div 1000; no monster of any floor kind has ever been created (any status); in Q4, `quiet_events_left(0)` > 0:

1. For each floor kind k in the order (`floor_rank` ascending, id ascending): its candidates are the regions r, not islets, with `caps_allow(k, r)` (P5-02 6.3) and H_k(r) ≥ max(1, `habitat_min`_k). The first kind with a candidate is taken; its region is the candidate of the largest H_k(r), then the smaller id.
2. `appear(k, r)` as P5-02 6.3.1 (name, lair cell by 6.3, `monster_appeared`, site and monster), the event carrying the value `floor` = 1 (written only here; missing reads as 0).
3. No kind has a candidate: nothing; the test is made again in the next step.

It is the step's one creation. It makes at most one monster in a world, since afterwards a floor kind has been created. Shipped ranks put the hydra first, then the serpent, the griffin and the hag, so a floor world gets the rarest kind its land can hold.

### 6.9 P3-04 6.9

No founding, no `open_relation` or `close_relation`. Roaming creates a site through the subsystem's own site list and never loops over the live site list while adding to it (the targets are collected first). `tension()` stays pure: no new kind is a flare kind and no new rule sets `pending_flare`.

## 7. Names

P5-02 9.1 and 9.2 unchanged: the four kinds are named by `wild_name` from their culture's syllables and their `name_forms`; every form but the bare `{root}` has a literal part, and the bare form is last (`monster_bare_form_last`). A roamed lair is named like an overrun's lair. The name filter and the registry apply. The renaming rule `ravage` (P5-02 9.3) takes a hydra's overrun like any other.

## 8. Events

### 8.1 Catalogue changes (149 kinds)

| Change | Row |
| --- | --- |
| New kind **149 `monster_moved`** | caused 1, region 1, settlement 0; roles: 1 `monster` monster 1–1; 2 `lair` site 1–1; 3 `former` site 1–1; no value. Charged civilization (W9): 0. Never written in a quiet step |
| Kind 44 `monster_appeared` | new value `floor` (1 only) |
| Kind 48 `monster_raid` | new value `curse` (1 to 1000) |
| Kind 51 `monster_driven_off` | new value `maimed` (1 only) |

Appended to `event_kind_value` after the kinds' existing values. The three values are written only where they apply (the rule of L-R8, P6-02); every reader reads a missing row as 0. Causes: a 149 cites its driving off; the others as built. `monster_tables()`' test of consecutive kind ids covers 149.

Browser: kind 149 is in the kind group `monsters` (5). Timeline, markers and the report read it as below.

### 8.2 Templates and salience (`history.report`)

| key | salience | template | summary |
| --- | --- | --- | --- |
| `monster_moved` | 35 | `Driven from {former}, {monster} took a new lair at {lair} in {@region}.` | yes |
| `monster_raid` | as built | the as-built template with, directly before its final full stop, `{curse?\|, and a wasting lay on the land for a year\|, and a wasting lay on the land for # years}` | as built |
| `monster_driven_off` | as built | the as-built template with, directly before its final full stop, `{maimed?\|; its wounds closed, and it was not slain}` | as built |
| `monster_appeared` | as built | unchanged (the floor is not told) | as built |

The choices are value choices of the existing grammar, as `{dead?no one died|one died|# died}` (the text for 0, for 1, for more, `#` the value), and hold no placeholder; `maimed` is only ever 0 or 1. The engineer confirms against `template_problem` that a two-text choice is accepted for a 0-or-1 value and otherwise repeats the second text. Samples: `Driven from Karth's Aerie, Karth Goldwing took a new lair at the High Nest of Karth in the Cold Peaks.` · `Old Mother Edra laid a wasting on Brannock; four died, and a wasting lay on the land for 40 years.` · `The Kingdom of Cear drove Urzag the Many-Headed back to its lair in the Black Mere; its wounds closed, and it was not slain.`

`{monster:kind}`, `{monster:aside}` and `{monster:where}` need no change: they read `monster_kind.noun`.

## 9. Streams

One new stream, appended last: **185 `hist.monsters.roam`** (key: monster, 0, 0; w0 the step's year). **185 streams.** The floor, the wasting, lair ground, prey and the give-way rule draw nothing. Every existing draw keeps its stream and key.

## 10. Schema 36 (no DDL)

`SCHEMA_VERSION`, `user_version` and `meta.schema_version` become **36**; readers refuse 35 (`world schema version 35, this build reads 36`). No table, column or index changes; the empty world keeps its page count. New code values, recorded in `docs/specs/schema.md` with a changelog row and a proposals entry (hard rule 7; precedent: schema 13, P5-07, and schema 19, FA-04):

- `site.ending` **10**: its monster moved on (6.6).
- Event kind 149 and the three values of 8.1.
- `monster_kind`: thirteen rows with the shipped data (rows 1 to 9 unchanged).

Meta: two new keys in a world that ran `creatures`, `creatures.kin` (text: `<creature key>:<monster key>` joined by `,` in data order; empty when the field is absent) and `creatures.kin_removed` (14). No other key.

`hash --detail` against 0.60.0 on the same seed, shipped data: `file`, `schema`, `table meta`, every history table and every table derived from history may move. What must not move is section 16.

## 11. Reader checks

`monster_tables_problem` (both readers, same first error), amending P5-02 11.4:

| # | Check | Message (`corrupt table '<table>': row <key>: …`) |
| --- | --- | --- |
| N1 | `site.ending` range is 0 to 10 | as built, with the new range |
| N2 | a lair's `origin_event` may be a `monster_moved` naming the site in role `lair`; every 149 is the `origin_event` of exactly one site | as built (`origin_event <e> is not an event of its year naming this site`; `monster_moved without its site row`) |
| N3 | a site with ending 10: kind 1; its `ending_event` is a 149 of `ended_year` whose `former` is this site and whose `monster` is the site's monster | `ending_event <e> is not this lair's leaving` |
| N4 | a 149: its `lair` and `former` are different lairs of its `monster`; `former` ends with this event; its one cause is a 51 of the same year and monster | `event`: `monster_moved <e> does not join two lairs of its monster` / `is not caused by its driving off` |
| N5 | `monster.lair_site` is the lair of this monster with the largest id | `lair_site <s> is not this monster's last lair` |
| N6 | at any year at most one open lair per monster: a lair of ending 3 or 10 ends in the origin year of the monster's next lair | `site`: `lair overlaps the next lair of monster <m>` |
| N7 | value ranges: `floor` 1 on a 44, `maimed` 1 on a 51, `curse` 1 to 1000 on a 48 | the catalogue's range message |
| N8 | at most one 44 with `floor` 1 in a world | `event`: `a second floor appearance` |

The as-built checks "every lair of an ended monster is ended" and the status tests stand. The reader cannot see `hero_only`, `prey` or `lair_ground` (not stored); those are invariants of the property tests (17).

`creature_tables_problem` gains **CP11** (14). The derive readers that test `site.ending` (`site_checks.cpp`, `SiteIndex`, `MarkerIndex`, the structures pre-pass) accept 10 and treat it as any ended lair.

## 12. Reports

**History report v24.**

- `[monsters]`: a monster with more than one lair gains `; lairs <n>` after its lair reference, and its line lists the lair it holds or last held; a monster maimed at least once gains `; maimed <n>`. Order and the summary budget (P5-02 12.9) are unchanged.
- `[sites]`: the ending word for 10 is `moved on`.
- `[stats]`, appended at the end (full only): `monsters_moved`, `monsters_maimed`, `wastings_laid` (events), `monster_floor` (0 or 1), and `monsters_new_kinds` as four counts in id order of the new kinds (monster rows).
- A hag's raid and a 149 are told by their templates; no new note.

**World report v21.** `[creatures]` gains the line `kin_removed = <n>` after its floor lines. `[history]`'s `monster_kinds` reads 13 with no format change.

## 13. What every later reader of monsters does

No rule of these changes; the table states what each sees and what validation checks.

| Reader | What it sees | Stance |
| --- | --- | --- |
| Peoples (growth, shunned regions, ruin) | g(r) with wastings; lairs in fens, woods and lake shores, some in settled regions | seam unchanged; guards G2, G3 (19) |
| Relations (P5-03 9: raid chains, fear, flight, the hunt chance) | raids of the new kinds | unchanged; a hag's repeated raids can empty a hamlet by fear |
| Figures: heroes (P5-06 7.7), `slayer_epithet`, `slew_might` | four more kinds to hunt; the hydra only they can end | unchanged; guards on figures per world and on the hero share |
| Pantheon: a champion's hunt; a sent monster (kind 103) | the new kinds wherever its rule is generic over wild kinds | unchanged; the engineer lists every loop over the monster kinds outside `monsters*.cpp` and reports which new kinds each can pick (24 item 4) |
| Orders: the hunt charge | more slayings by heroes, so more hunt orders | unchanged; reported, the cap of twelve orders holds |
| Artifacts: hoarding (kind 114), a slain monster's hoard, the cast-out relic | the new kinds hoard like the old; a griffin carries its hoard to its new lair (the holding names the monster, not the site) | unchanged; `artifacts_placed` resolves a monster's lair by year (N6 makes it unique) |
| Renaming (`ravage`) | a hydra's overrun | unchanged |
| Timeline (`monster_at`, `site_at`, `sites_existing`) | a monster with several lairs over time | must resolve the lair open at the year; test T-5 (20.3) |
| `sites` (P6-04): lair dungeons, hoard goals, `event_site` | every lair, old eyries included, is a site of history; an ended eyrie is an empty lair dungeon by the as-built rule; a hoard is a goal only at `lair_site` (D1b), the last lair | unchanged; `event_site` gains rows for 149 by its generic rule (the event's sites) |
| Prizes (P6-04a, P6-07b) | a lost relic may be carried off by a new kind; a den's drawn monster kind may be a new kind | unchanged; reported per kind |
| Land marks (P6-05) | raids and a hydra's overrun leave marks by the as-built sources; a wasting leaves none | unchanged (26 item 3) |
| Spellbooks, plans, rock, sky | nothing of monsters | derived again from the new history; rock and sky must not move (16) |
| Creatures of place (P6-08a) | section 14 | one new removal |
| Structures (P6-09, P6-09d) | a new kind's lair is structure type 7, family cavern, like any wild lair; no new kind digs | unchanged; an eyrie drawn as a cave is an open item (26 item 1) |
| Hooks (P6-07) | lair, raid and hoard templates fire for the new kinds | unchanged; floors re-measured |
| Land moods | no source reads a monster kind | unchanged |

## 14. Creatures of place: named and unnamed of one kind (closes P6-08a R-13)

Both stay. The creature kinds `hydra`, `griffin`, `fen_hag` and `lake_serpent` are the unnamed lesser kin; the named monster is the old one of its kind that history remembers. They never share a home ground:

**Give way** (amends P6-08a 6.1's removals; no draw). With K the `kin` list (4.3): for a creature kind c with (c, k) in K, an anchor instance whose cell's `region` layer value is ρ, c is removed from the candidate list when a `monster` row of kind k with status 1 or 2 (alive at E) has its `lair_site` in region ρ. The removal applies in every pass (S, B, H, W, the friendly pass, the floor). `creatures.kin_removed` counts the anchor instances at which at least one kind was removed for this reason and which got no place of that kind.

The as-built rule that a creature never takes a dungeon held by a named monster stands. An **ended** lair is an ordinary `lair` anchor: an old eyrie may hold unnamed griffins (rule `lair w500 [height_min 350]` of the creature `griffin`), which reads well and is wanted.

**CP11** (`creature_tables_problem`): for each pair of `creatures.kin`, no `creature_place` of that creature kind lies in a region holding the `lair_site` of a living monster of that monster kind (`creature: place <id> shares a region with its named kin`). Unknown keys in the meta text fail CP0.

P6-08a's floors (twelve places of six kinds, one or two friendly places) are unchanged and re-measured (19).

## 15. Viewer, markers, browser

- **Library.** `MarkerIndex` and `SiteIndex` accept ending 10. Hover and browser text for a lair of ending 10: `<name> (former lair of <monster>), left in <year>`. `monster_at(m, year)` and the artifact reads return the lair open at the year. No new glyph; a wild lair still has none (26 item 2).
- **Browser.** `monster` blocks list every lair in order with its years; kind 149 in group `monsters`.
- **Headless checks**, new: N0 `--expect-monster-kind <key>` (a monster of that kind is listed with its kind noun, and its lair is found on the map), N1 `--expect-monster-moved` (a 149's two lairs are links, the former one reading "left in"), N2 `--expect-wasting` (a 48 with `curse` shows its clause in the event detail). `scan_check_worlds.sh` gains the witnesses `kind_griffin`, `kind_hag`, `kind_hydra`, `kind_lake_serpent`, `moved`, `maimed`, `wasting`.
- **Check worlds.** Every history check world made from the shipped data changes. The viewer engineer re-scans seeds at 512 for all existing witnesses and the new ones and names the new set; R6's ferry world (the `ferry` data root) keeps its history. `gdext-terrain-check`'s world (seed 43 at 512) changes: its pinned field hashes (T143) are re-recorded by the 3D track's rule, and T91's peace cell is re-chosen if it fails (24 item 8).

## 16. Identity: what must not move

**I-1, shipped data, every seed, against 0.60.0.** Byte-identical: every geography layer and table (the layers of P1 and `rock_district`; tables `pass`, `climate`, `biome`, `region`, `region_border`, `region_biome`, `rock_district`), the chronology tables (`race`, `race_biome`, `culture`, `god`, `age`), `beast`, and the data tables `artifact_kind`, `guild_kind`, `quest_template`, `quest_template_param`, `plan_kit`, `structure_kit`, `structure_style`, `creature_kind`, `creature_rule`, `sky_day`. Expected identical, and reported by validation if not (a line that moves shows a read of history nobody listed): `sky_tide`, `sky_constellation`, `sky_star`, `sky_line`. `monster_kind`: rows 1 to 9 equal (the table's hash line moves). Everything else may move.

**I-2, the control: the kinds-off root, every seed, against 0.60.0.** Every `hash --detail` line equals 0.60.0's except `file`, `schema`, `table meta`, `table event_kind`, `table event_kind_role` and `table event_kind_value`; both history reports differ only in their header (format, generator and schema versions) and the five new `[stats]` lines, which read 0. This proves that no rule moved except through the new data.

**I-3, fixture roots.** A world made from a fixture root differs from 0.60.0 in the same lines as I-2 and in nothing else.

Identity golden `worldgen/tests/golden/p6-09a-identity.txt`, recorded from 0.60.0 before the engineer's branch changes any rule: for seeds 0, 1 and 42 at 512 and 0 and 7 at 1024, every `hash --detail` line (I-2 uses all but the six named; I-1 uses the lines of the tables listed).

## 17. Invariants (every seed and tuning unless stated)

1. P5-02's invariants 3 to 13 hold, with these amendments: 6 reads "every lair of a living monster's current home is open; a lair ended with code 3 or 10 ends in the origin year of the monster's next lair; the last lair of an ended monster ends in its death year"; 2 reads 1000 − `drag_max_permille` − `curse_max_permille` ≤ g(r) and g(r) ≥ 500.
2. At any year a living monster has exactly one open lair; no region holds two open lairs (a move included).
3. Every lair created by `appear` or a move for a kind with `lair_ground` `high`, `biome` or `lake_shore` lies on a cell of its candidate set whenever that set was not empty at its origin year (by an independent scan of the layers and of the cells taken then).
4. Every raid target of a `prey` = `shore` kind has a lake cell within `prey_shore_cells`.
5. No monster of a `hero_only` kind has a death event of kind 50; every 51 with `maimed` 1 names a monster of such a kind, and its civilization had no hero or champion to lead the hunt that year.
6. Every 149 names a monster of a kind with `roams` > 0, follows a 51 of the same monster in the same year, and its new region lies within `roams` borders of the old, had no open lair and has H_k ≥ max(1, `habitat_min`).
7. Every 48 with `curse` names a monster of a kind with `curse_permille` > 0 and carries `curse` = its `curse_years`; no other 48 carries it.
8. At most one 44 carries `floor`; when one does, no monster of a floor kind was created before it and its year is at least E × `floor_after_permille` div 1000.
9. Every monster of a kind with `habitat_min` > 0 or `shore_weight` > 0 was born in a region meeting 6.2's test.
10. CP11; P6-08a's invariants; the hard invariants of every derive stage (their reader checks pass on every world).
11. I-1 on every shipped-data seed; I-2 and I-3 on the seeds tested.
12. Old kinds keep ids 1 to 9 in every world of the shipped data.

## 18. Determinism notes (for the auditor)

- Integers only; int64 with checked multiplication. The largest new product is shore(r) × `shore_weight` ≤ 4 × 10⁶ × 1000 (a region's cells at 2048) added to a sum already bounded by P5-02; w(r′) is capped at 10⁶ and the weight sum is below 10⁹.
- One new keyed draw (9), made only after its targets are known to be non-empty; its key holds the monster id and the step's year, never a list position. A monster is driven off at most once a year (a driving off ends the year's hunts), so the key is used once.
- Scans are row-major; candidate sets are ranked by integer layer values ending in (y, x). Targets, kinds, regions, wastings in ascending id or in the order laid. Sorting the kinds by (`id_rank`, canonical id) is a stable sort of the canonical list.
- `near_lake` scans a (2c + 1)² window clipped to the map; the result depends only on the settlement's cell.
- The wasting list is walked in insertion order; replacing an entry keeps its position.
- The floor compares integers and ends in ids. It reads E from the engine's configuration, the value `meta` records.
- The give-way rule reads committed tables (`monster`, `site`) by id; no hash container, no thread dependence (the creature passes are sequential).
- Lint: `history-sequential-rng`, `history-live-iteration`, `history-held-reference` and `history-local-chance` cover the new file.

## 19. Targets (1024 defaults; A seeds 0 to 99, B 100 to 199)

**Baseline first.** Before any tuning, validation measures the guard rows on the same 200 seeds at 0.60.0 (history is that of 0.44.0, but several stage records below were taken on other samples or builds). "Base" below is that measurement; the figure in brackets is the last one in the stage records, given for orientation only.

**Knobs, in this order:** the four `wake_rate`s (shares of worlds), `raid_permille` and `rewake_ppm` (pressure on settlements), `habitat_min` (serpent and hydra shares), `curse_permille` and `curse_years`, `max_alive` of the griffin and hag, `floor_after_permille`. Old kinds' data and every other tuning value are **not** knobs. At most **three** calibration sweeps of the 200 worlds, then report the miss instead of looping.

### 19.1 The new kinds

| # | Target | Bound | Floor for the poorest world |
| --- | --- | --- | --- |
| NM1 | worlds with a monster of the kind, pooled | griffin 45 to 80%; hag 50 to 85%; hydra 30 to 65%; lake serpent 20 to 50%; each kind in at least one event in each sample | **every world holds at least one monster of a new kind** (hard with the floor on: 6.8 can fail only in a world with no eligible region, which validation must not find in 200) |
| NM2 | new-kind monsters per world (rows) | median 2 to 4; at most 10 in one world | at least 1 (NM1) |
| NM3 | the floor | `monster_floor` 1 in at most 10% of worlds (the rule should seldom act) | reported: the floor worlds and the kind each got |
| NM4 | kinds of named monster per world (old and new, over history) | median at least 6 | **at least 4 kinds in every world**; validation names the poorest world and its kinds. A miss is reported, not restated |
| NM5 | hydra | no hydra slain by a levy (hard, invariant 5); a `maimed` 51 in at least 15% of worlds; of the worlds with a hydra, one alive at E in at least 50% and one slain by a hero or champion in at least 15% | none |
| NM6 | griffin | a `monster_moved` in 25 to 60% of worlds; at most 6 moves by one monster; griffins with a hoard above 0 at least 60% | none |
| NM7 | hag | `wastings_laid` at least 1 in at least 45% of worlds; regions under a wasting in a year at most 4 in any world at any year; hags ended by a hunt at least 40% of ended hags | none |
| NM8 | lake serpent | every raid on a shore settlement (hard, invariant 4); a serpent with at least one raid in at least 70% of the worlds that have one (a lake with nobody on it gives a monster with no deeds: reported) | none |
| NM9 | place | invariant 3 (hard); lairs that fell back to the wild cell at most 2% of new-kind lairs | none |

### 19.2 Guards: the existing balance holds

| # | Guard | Bound | Base (last record) |
| --- | --- | --- | --- |
| G-1 | wars per world, median | 23 to 28, and within ±2 of base | (26) |
| G-2 | standing settlements at E, median | at least 81, and at least 96% of base | (85.5) |
| G-3 | world population at E, median | at least 96% of base | measured |
| G-4 | a living monster at E | at least 190 of 200 worlds | (192) |
| G-5 | monsters slain by heroes, share of slain | at least 25% pooled | (33.8%; 33.6%) |
| G-6 | holds lost in one world | at most 8 | (bound 8) |
| G-7 | a lair on a former settlement open at E | the mean of A and B at least 65 worlds, neither below 60 | (73; 77) |
| G-8 | each old kind: worlds with the kind | at least 85% of its base share (the new kinds must not crowd the old out of the caps) | measured |
| G-9 | monsters per world (rows), raids per world | reported against base; rows at most 30 in one world; raids at most 140% of base at the median | measured |
| G-10 | T16, repeated battles | at most 2 per thousand, pooled | (1.39) |
| G-11 | largest bloc | soft 700, hard 800 | (at most 660) |
| G-12 | figures in one world | at most 320 | (269) |
| G-13 | orders | median 3 to 5; at most 12; worlds with a hunt order reported | (4; 52.5%) |
| G-14 | ghost places, free regions at E, overruns per world | reported against base; overruns median within ±1 | measured |
| G-15 | summary lines, median | at most base + 30 | (726.5) |
| G-16 | no abort in 480 worlds (the 200, 512 seeds 0 to 19, `civs4` 20, `turbulent` 20, `--monster-pressure low` and `high` 20 each, 2048 seeds 0 to 9 reported) | hard | — |

### 19.3 Derived floors, re-measured on the new histories

Each is the as-built bound of its stage; a miss is a finding for the lead, not a knob of this stage: findables at least 4 in every world (P6-07b); hooks at least 10 of at least 4 templates (P6-07); creature places at least 12 of 6 kinds with one or two friendly places in different regions (P6-08a); corrupted mood rows at least 3 (P6-08a); three great dungeons in at least 95% of worlds and none by the fallback (P6-09); RH7 and RH12 to RH17 (P6-09d); no road untraced (P6-03); every city, hold and town with its governing building (P6-08c). Reported besides: dungeons with content, dens by tenant, `kin_removed` per world (expected median 1 to 3), creature places of the four kin kinds against base.

### 19.4 Cost

`generate` at 1024, seed 42: at most +0.4 s of processor time against 0.60.0; `report --history` unchanged within noise; the world file at most +16 KB at the median (more events, sites and derived rows).

## 20. Goldens and tests

History moved last at 0.44.0, and every golden and many tests since rest on it. This is the costly part of the stage; the plan below is the cheapest that keeps the rule that a golden comes from an independent reference and is never regenerated to make a C++ test pass.

### 20.1 Principles

1. **The control carries most of the proof.** I-2 and I-3 show that with the new data absent the engine is 0.60.0. So every golden line made from a fixture root, a hand grid, a formula or a hand-made fixture **must not move** except in the lines of rule L-M1 extended (item 2). That is a gate, not a re-recording.
2. **L-M1 extended (for the lead to rule; 24 item 1).** A golden line may be re-recorded with only constants changed when its change is one of: generator version, schema version, report format numbers, stream count 185, event-kind count 149 and the catalogue rows of 8.1 (hash lines of `event_kind`, `event_kind_role`, `event_kind_value`, whole-file and whole-report hashes that contain them), data content hashes, `table meta`. The gate: no other line of that golden differs.
3. **Shipped-world history lines come from one replay.** The Python replay of a whole history (the chain that `p6_02_serve.py` serves; `check-world --replay` compares every history table) learns this spec once, in the monsters model. No golden holding a shipped-world line is recorded until the replay gives **0 differences on 40 worlds at 1024 and 20 at 512** against the engine.
4. **Old shipped-world lines are retired where a newer golden holds the same tables** (precedent `P608_RETIRED_AT_055`). The replay compares every history table, so one new golden with whole-history table hashes replaces the shipped-world table lines of the older history goldens; their fixture lines, which hold each stage's rule coverage, stay.
5. **Derived references take history as input.** The references of P6-03 to P6-09d read the stored history tables and recompute the derived tables, so they need no history model: each re-records its shipped-world cases from the new worlds after `check-world` gives 0 differences on 20 worlds.

### 20.2 Steps (in order; each a task for the role named)

| # | Step | Role |
| --- | --- | --- |
| 1 | Record `p6-09a-identity.txt` from 0.60.0 (16) and the base measurements of 19 | validation |
| 2 | **Inventory.** A script classifies every line of every golden file as F (fixture root, grid, formula, hand fixture), S-H (shipped world, history tables or history report), S-D (shipped world, derived tables or world report) or V (version, schema, catalogue, data hash, meta). Its output is committed with the stage's test notes; it fixes the scope of steps 5 to 8 | test writer |
| 3 | Engine: sections 4 to 14 | engineer |
| 4 | Reference: `p5_02_monsters_reference.py` gains `use_061()` (6.1 to 6.8, the catalogue rows, the reader checks N1 to N8, report v24 lines), written from this spec alone; the replay chain gains `p6_09a_serve.py` (the older references at 0.61.0); `p3_data_reference.py` learns the fifteen optional fields, the four files and `kin`; `p6_08a_creatures_reference.py` learns the give-way rule and CP11; `p6_04_sites_reference.py` and `p4_markers_reference.py` accept ending 10 | test writer |
| 5 | Gate I-2 and I-3 pass on the engine; the replay gate of 20.1 item 3 passes | validation |
| 6 | V and F lines: re-record by L-M1 extended; any F line that moves otherwise is a defect of the engine or of the control and goes back with the line named | test writer |
| 7 | S-H lines: new golden `p6-09a-history.txt` (20.4). In the goldens `p3-04` to `p6-02` (history) and `p3-07-report.txt`, `p4-01`, `p4-04`, `p4-05`: S-H lines whose reference runs through `p6_09a_serve.py` are re-recorded; S-H lines whose reference cannot run at 0.61.0 are retired with a named flag (`RETIRED_AT_061` in that golden's adapter) and listed in the test notes with the table hashes of `p6-09a-history.txt` that cover them. Known not to run or not to reproduce today: `p5_07_h19_fixture.py`, `fa_04a_h30_fixture.py`, the `golden` commands of the hooks and prizes references (L-B15), 35 `hgrid` lines of `p6_07b_floor_reference.py`; their F lines fall under step 6 and stay as they are when they do not move | test writer |
| 8 | S-D lines: each derived reference (`p6_03` to `p6_09`, with `use_060_r3()` for holds) re-records its shipped-world cases after its `check-world` gate. Where a case names a witness (a seed and an id chosen for what it shows, such as RH4's settlement), the witness is found again by the reference's census; a witness not found in seeds 0 to 199 is reported and its case retired | test writer |
| 9 | Identity goldens `p1-07-identity.txt` and `p6-01-identity.txt` to `p6-09d-identity.txt` are records of past versions and are **not** re-recorded. Their tests are narrowed to the lines of I-1 (geography, chronology, the static data tables; precedent: the `p1-07-identity.txt` test at FA-04a), by one shared helper. This also ends the three slow entries that fail today on identity goldens that do not exclude later tables | test writer |
| 10 | World-file pins `p0-worlds.txt`, `p1-worlds.txt`, `p3-worlds.txt`, the pin in `history_alliances_data_test.cpp`, `p3-01-data.txt`: after `world-hashes.sh local` agrees across the five Linux presets | validation |
| 11 | Tests that name a shipped seed for what it shows (property witnesses, slow cases, CLI cases): triaged from one full run of the default suite on the stage branch into pins (step 6), golden lines (7, 8), witnesses (new seed from a scan, or retired with a note) and defects. The triage table goes into the test notes | test writer, validation |

Caps: at most two rounds of step 11's triage; what is still red after them is reported to the lead with its class, not looped on.

### 20.3 New tests

CTest entries (new; nothing is added to an existing entry, and the longest debug entries are not touched):

| Entry | File | Holds |
| --- | --- | --- |
| `worldgen-tests-named-monsters` | `history_monsters_p609a_test.cpp` | data: the eleven fields, absent values, the five checks and their messages, the tuning fields, `kin`; catalogue: kind 149, the three values, 149 kinds, 185 streams; reader N1 to N8 and CP11 by corruption, the same first error from both readers; report v24 and v21 lines |
| `-named-monsters-unit` | `history_monsters_p609a_unit_test.cpp` | vectors and hand grids (below) |
| `-named-monsters-golden` | `history_monsters_p609a_golden_test.cpp` | `p6-09a-history.txt` |
| `-named-monsters-property-a` | `history_monsters_p609a_property_test.cpp` | invariants 1 to 9 and 12 by an independent scan, shipped seeds 0 to 9 at 512, pressure `high` seeds 0 to 3, threads 1 and 4 |
| `-named-monsters-property-b` | `history_monsters_p609a_control_test.cpp` | I-1 on shipped seeds 0, 1, 42 at 512; I-2 on the kinds-off root (assembled in a scratch directory under the build tree) for the same seeds; I-3 on `geo-small` and `ferry` |
| `worldgen-tests-slow-named-monsters` | the `*-slow` suites of the files above | I-1 and I-2 at 1024, seeds 0 and 7; the witnesses of NM5 to NM8 at 1024 |
| `worldgen-cli-tests-named-monsters` | `cli_monsters_p609a_test.cpp` | `report --history` v24 at both levels, `report` v21, `hash --detail` lines of the control |

Six default entries and one slow entry are added.

**Unit vectors.** Kind ids for rank lists (all 0; one rank; equal ranks; a rank below an old kind's). H_k(r) with biome rows only, shore only, both, at the `habitat_min` edge (H = min − 1, min). Lair ground: each of the four values on a hand grid of 16 × 16 with a lake, a fen patch, a peak and taken cells; each with an empty candidate set (falls back); ties on (y, x). `near_lake` at distance c, c + 1, at the map edge, with a river cell (not a lake) and an ocean cell (not a lake). Hunt outcomes for a `hero_only` kind: slain unled (maimed), slain led (88), driven off (no `maimed`), failed. Roam: no target; one target; three targets with weights 1, 10⁶ and 2 × 10⁶ (capped); a target with an open lair (excluded); hops 0 and h + 1 (excluded); a monster that holds a settlement (never moves). Wasting: an entry laid, replaced by a later raid, dropped at until = Y, two monsters on one region capped at `curse_max_permille`, g at the floor of 500, a quiet step using its first year. Floor: before the year (nothing), at the year with a hydra region (hydra), with no fen (serpent), with a floor kind already dead (nothing), with the world cap full (waits), in Q4 with no quiet event left (waits).

**Hand fixtures** (`worldgen/tests/data/named-monsters/`, a data root of its own: `geo-small` plus the four kinds with rates raised so that each rule fires in a 2,000-year history; and H33 `h33-v24.toml`, a hand-made history for the report with a moved griffin, a maimed hydra, a wasting and a floor appearance).

**Timeline and index tests** (in the first entry): T-5, `monster_at` and the artifact reads at the year before, of and after a move; a lair of ending 10 in `SiteIndex`, `MarkerIndex` and the browser block.

### 20.4 Golden files

- New `worldgen/tests/golden/p6-09a-history.txt`, from the replay with `use_061()`: the fields and checks, the unit vectors, the fixture-root histories of `named-monsters` (table hashes, both history reports), H33's report at both levels, the reader cases, and for shipped seeds 0 to 4 at 512 and 0, 1, 7 and 42 at 1024 the hash of **every history table** and of both history reports with their `[stats]` lines.
- New `p6-09a-identity.txt` (16).
- Every other golden by 20.2.

### 20.5 Work split

Engineer: sections 4 to 14 and the kinds-off assembly helper's engine side (none: it is test code). Test writer: steps 2, 4, 6 to 9 and 11, the new entries. Validation: steps 1, 5 and 10, the sweeps of 19, the hash cases. Viewer engineer: section 15. World critic: reads sixteen worlds at both report levels for the four kinds (do they read as different creatures; are wastings and moves told well; do old and new kinds crowd one region) and the map images of the lairs.

## 21. Cross-compiler hash cases

After the calibration validation reports, for the 23 cases, which hold: each new kind, a 149, a `maimed` 51, a 48 with `curse`, a floor appearance. A case is added, **`p6-named-1024`**, a default seed from the sweep whose world holds all four kinds, a move, a maiming and a wasting; when no one seed of the 200 holds all, the seed holding the most, and the missing witnesses are named in the validation review. 24 cases. All 23 existing cases with a history are re-recorded (20.2 step 10); `p5-monsters-high-1024` is the high-pressure case for the new kinds too.

## 22. Readings and proposals material

- R-1: "act in history as the existing named monsters do" is read as: the same life (appear, raid, sleep, wake, be hunted, die), through the same events, with one rule of its own per kind. A kind that only differed in numbers would be a reskin.
- R-2: "no rule of another subsystem changes" is read strictly for history. The one rule outside the monsters subsystem is the give-way removal in the `creatures` stage, which P6-08a R-13 left to this stage.
- R-3: "places where it makes sense" is read as place by rule, not by chance: a habitat test for the region and a ground rule for the cell.
- R-4: the lake serpent lives on lakes only; the sea has no named monster in this stage (Q-P6-09a-6).
- R-5: a hydra's regrowth is told as a failed kill, not as a second monster: one row, one name, one lair.
- For the lead to file in `proposals.md`: "Schema 36: new named monsters (P6-09a): `site.ending` 10, event kind 149, values `floor`, `curse`, `maimed`; no DDL"; "Design section 5: the named monsters now number thirteen kinds; a hydra is ended only by a hero, a griffin moves its eyrie, a hag lays a wasting, a lake serpent keeps to its lake; the unnamed kin give way in the named one's region"; "Design section 6: the version table needs row 36 and the reopening is done".

## 23. Order of implementation

1. Baseline and identity golden (validation).
2. Data kind fields and checks; kind ids (6.1); catalogue and templates. Gate: I-2 and I-3 already hold (nothing uses the fields yet).
3. Rules 6.2 to 6.8, one commit each, the control re-run after each.
4. The four data files; the give-way rule; reports; reader checks.
5. Replay gate; calibration (at most three sweeps); goldens by 20.2; hash case; viewer; audit; world critic.

## 24. Points for the lead

1. **L-M1 extended** (20.1 item 2) needs a ruling: it widens L-M1 from version constants to the catalogue rows and the stream and kind counts. Without it every fixture golden that hashes `event_kind` would need its full reference run.
2. **Schema number.** Written as 36 with no DDL, on the precedents of schemas 13 and 19 (new code values). Keeping 35 would be the R-g7 reading for the event rows, but `site.ending` 10 is a new code in a stored column.
3. **Content hashes.** If the loader hashes supplied values of absent optional fields (as P6-04a states for `derive.prizes`), every data root's content hash moves with the eleven fields; either way only `meta` and the pins of 20.2 step 10 move. The engineer states which in the implementation notes.
4. **Loops over the monster kinds outside the monsters subsystem** (a god's sent monster, a den's drawn kind in `sites_prizes.cpp`, any other) pick up the new kinds by data. The spec lets them; the engineer lists each with the kinds it can choose, and validation reports the counts. If one reads badly (a lake serpent sent to a mountain), the fix is a data field in a follow-up, not a rule here.
5. **Hard-coded kind ids.** Any code or reference that assumes kinds 1 to 6 are the wild ones or 7 to 9 the deep ones, or sorts keys itself, must use the stored order; the audit checks it.
6. **Fixture roots keep nine kinds** on purpose (3). Each gains only the three template lines of 8.2 in its `history/report.toml`.
7. **Retiring old shipped-world golden lines** (20.2 step 7) is proposed where a reference cannot run at 0.61.0. The alternative, repairing each stale reference, is a stage of work per reference; the replay golden covers the same tables.
8. **The 3D track**: `gdext-terrain-check`'s world changes (T143's pinned hashes, T91's peace cell); `MarkerIndex` and `Timeline` signatures do not change. Tell the track before the merge.
9. **Timing of the merge gate.** This stage touches most goldens, so the phase-end gate (full debug suites, slow suites, CI scope `full`) is likely to find its faults; running the slow suites once on `linux-gcc-release` before the merge is recommended although the stage gate does not ask for it.
10. **P6-09b and P6-09c** read the finished history and should be specified against 0.61.0 worlds.

## 25. Questions for Paul

Q-P6-09a-1 (add named monsters, at the end of the phase) is decided. The spec is written on the recommendations below.

- **Q-P6-09a-2 Which kinds.** Four are specified: hydra (great fens), griffin (high crags), hag (wet woods and fens), lake serpent (great lakes). *Recommendation:* all four; each has its own place and its own rule, and dropping one is a data change.
- **Q-P6-09a-3 How dangerous.** None of the four takes a town. The hydra is the one great one: a realm's levy can only maim it, and only a hero or a god's champion can kill it, so some worlds end with a hydra nobody could slay. It may drive out a hamlet. The griffin and the hag kill few; the serpent strikes only lakeside places. *Recommendation:* as specified.
- **Q-P6-09a-4 Always hostile, or may one be befriended.** In history all four act as raiders. Nothing stored says how they meet the player. *Recommendation:* keep history as it is and store nothing new now; when the runtime is designed, let the hag be one who can be bargained with at a price and the griffin one that can be left in peace or won over, and keep the hydra and the serpent as enemies. If you want that decided now, it becomes a `temper` column on `monster_kind` in P6-10.
- **Q-P6-09a-5 How often.** Aimed at: each kind in about a third to three quarters of worlds (hags and griffins common, hydras in about half, serpents in about a third), two to four new named monsters in a world's history, and never none: a world that has met none by six tenths of its span is given the rarest one its land can hold. *Recommendation:* as specified; say if any kind should be rarer or commoner.
- **Q-P6-09a-6 Lakes only for the serpent.** The named serpent lives on great lakes and never on the sea coast, so worlds without a great lake have none (the unnamed serpents of place still appear on coasts). *Recommendation:* lakes only now; a sea serpent belongs with sea battles and shipping, which are not built.
- **Q-P6-09a-7 Named and unnamed of one kind.** The creatures of place keep their unnamed hydras, griffins, fen hags and lake serpents, but none lives in the region where a living named one of its kind has its lair; an abandoned eyrie may hold unnamed griffins. *Recommendation:* yes.

## 26. Left for P6-10 or later

1. A lair's structure does not follow its occupant: an eyrie, a hag's hut and a serpent's shore cave are all stored as a cavern lair (P6-09 4.3). Kits by occupant kind, and `digs` for none of the four, are for P6-10 with the critic's other structure notes.
2. A wild lair has no map glyph (open since P6-04a); with thirteen kinds it is more wanted.
3. A wasting leaves no land mark and no mood. A corrupted or sickened ground around a hag's wood would be a new mark source (P6-08e's organic edges are the place for it).
4. No quest template is specific to a new kind (the hydra nobody could slay, the griffin's hoard, the lifted wasting); the generic lair, raid and hoard templates fire. P6-10 takes hooks for hostile creatures and monsters together (P6-08a Q-P6-08a-4).
5. `temper` for named monsters (Q-P6-09a-4).
6. A per-rule exclusion of kinds for sent monsters and den tenants (24 item 4), if the reports ask for it.
7. Reader checks for what is not stored (`hero_only`, `prey`, lair ground) would need columns on `monster_kind`; left as property-test invariants.
8. The 2048 scaling of the new kinds (caps do not scale with area: `max_alive` is per world) is reported, not tuned.
9. Stale references listed in 20.2 step 7 stay stale where their lines were retired.

## Revision notes

- r1: first version.
