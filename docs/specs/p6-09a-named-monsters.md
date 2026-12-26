# P6-09a New named monsters

Stage spec, **r2, as built**. Amends `docs/specs/p5-02-beasts-monsters.md` (below "P5-02"; with its amendments by P5-03 9, P5-06 7.7, P5-07 and P5-08) and, in one rule, `docs/specs/p6-08a-creatures-of-place.md` (below "P6-08a"). Generator **0.61.0** (P6-09d is 0.60.0), schema **36 with no DDL change** (new code values, section 10), history report format **v24**, world report format **v21**. **History bytes change in every world made from the shipped data**, once, and every derived table is made again from the new history.

Section numbers of other specs are written "P5-02 6.4.2"; plain numbers are this spec's. "L-A<n>" is a lead ruling in `docs/reviews/p6-09a-lead-rulings.md`; where a ruling and r1 differed, this revision states the ruling. Figures that validation records (the hash-case seed, the pins, suite counts) are in `docs/reviews/p6-09a-validation.md` and are not repeated here.

**Changes r1 → r2** (each in the section that states the rule):

- Shipped values at their final calibration (4.2, 4.3); `prey_shore_cells` 16, `floor_after_permille` 800.
- Two more optional fields, `near_people` and `own_water` (thirteen in all), with their rules (4.1, 6.2, 6.4, 6.8) and one new data check.
- `curse` is stored only on the raid that lays a new wasting (6.7); new value `moved` on `monster_driven_off` (6.6, 8.1); templates of kinds 48 and 51 as built, the hag's first raid phrase (8.2).
- `prepare_ground` throws on an unknown `lair_biomes` key (6.3). A third meta key `monsters.new_kinds` (10). N7 accepts a stored 0 (11). `; lairs <n>` only after a move (12). The give-way rule reads the candidate's cell (14).
- Two corrections outside the monsters subsystem: the dry rule for lanes and arcs in the plans writer, and the marks reader's naming of a relic mark (13.1).
- Targets and guards restated with the measured final figures (19): NM6, NM8, G-6, G-8 for the deep kinds, G-9, NM1's floor; the poorest world per kind.
- Goldens as built: older suites run their shipped-world cases on the control root (20.6, a deviation from 20.2).
- Viewer as built (15). Q-P6-09a-8 (25). The closing list for P6-10 (26).

## 0. Scope and words

In scope: four new `monster` kinds in the shipped data; thirteen optional fields of the `monster` record and four optional tuning fields, each of which gives the earlier rule when absent; one new event kind, four new event values, one new site ending code, one new stream; one give-way rule in the `creatures` stage; reports, reader checks, the re-recording of goldens.

Out of scope: any rule of peoples, conflict, relations, alliances, vassalage, figures, pantheon, guilds, orders, artifacts or roads (each reads the new monsters through the seams it already has, section 13); new structure kits for the new lairs, a lair glyph, runtime behaviour (P6-10 or later, section 26).

- **New kind**: one of `griffin`, `hag`, `hydra`, `lake_serpent`. **Old kind**: one of the nine shipped at 0.60.0.
- **Kinds-off root** (the **control root**): the shipped data root with the four new monster files removed, the `kin` lines removed from `derive/creatures.toml` (L-A23: a `kin` naming a missing monster is refused by `creatures_kin`) and `floor_after_permille` set to 0 in `history/monsters.toml`. Every other file as shipped at 0.61.0.
- **Lake body**: a maximal set of cells with `water` = 2 joined through their 8 neighbours inside the map. Rivers and the ocean belong to no body and join none. A body **touches** a cell when it holds one of the cell's 4 neighbours inside the map.
- **Living settlement** (in a step): status thriving or declining, visible to the step (`created_step` below the engine's serial), `owner_civ` ≥ 1, region in 1 … region count; the candidate test of P5-02 6.4.1 before range and prey. A region is **peopled** when it holds one.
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
| 6.4 prey | `prey` = `shore`; its own water: `own_water` = true | P5-02 6.4.1's candidates; any lake |
| 6.2, 6.8 near people | `near_people` = true | no test of people |
| 6.5 hero only | `hero_only` = true | P5-02 6.4.2 as built |
| 6.6 roaming | `roams` > 0 | a driven-off monster stays |
| 6.7 wasting | `curse_permille` > 0 | no wasting |
| 6.8 floor | tuning `floor_after_permille` > 0 and a kind with `floor_rank` > 0 | no floor |
| 14 give way | tuning `derive.creatures.kin` non-empty | P6-08a 6.1 as built |

No old kind sets any of these fields, and the fixture data roots (`geo`, `geo-small`, `ferry` and every root under `worldgen/tests/data/` that carries its own monster files) **keep their nine kinds and gain no field**, on purpose: their histories are the control (section 16).

## 4. Data

### 4.1 Kind `monster`: thirteen optional fields

Appended to the record after `digs`, in this order. "Absent" is the value the loader supplies; the loader adds it to the record, so the content hash of every data root includes the thirteen defaults (L-A3).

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
| `near_people` | bool | false | 6.2, 6.8: it appears only within `range_hops` of a peopled region (L-A53) |
| `own_water` | bool | false | 6.4: it raids only settlements on a lake body its lair cell touches (L-A54) |

Checks, appended after `monster_deep_biomes`, in this order (message in brackets). Checks 3 to 6 need no other definition and are record checks in `kinds_history.cpp`; where the spec gives no message text (ranges, enums) the engine's wording stands (L-A14):

1. `monster_wild_habitat` is amended: a `wild` kind has a biome weight above 0 **or** `shore_weight` above 0 (message unchanged).
2. `monster_lair_biomes`: `lair_ground` = `biome` exactly when `lair_biomes` is non-empty (`lair_biomes needs lair_ground 'biome'` / `lair_ground 'biome' needs lair_biomes`); each entry names a `biome` definition (`lair_biomes[<i>] '<k>' is not a biome`); no entry repeats an earlier one (`lair_biomes[<i>] '<k>' repeats lair_biomes[<j>]`).
3. `monster_curse_pair`: `curse_permille` > 0 exactly when `curse_years` > 0 (`curse_permille and curse_years must both be 0 or both above 0`).
4. `monster_myth_wild`: a kind with `roams` > 0, `shore_weight` > 0, `habitat_min` > 0, `lair_ground` ≠ `any`, `floor_rank` > 0 or `near_people` = true has `wake` = `wild` (`<field> needs wake 'wild'`, the first such field in the order of the table above; `near_people` is last in the chain). `hero_only` is not one of its fields: a kind of any `wake` may set it (L-A12).
5. `monster_own_water`, directly after check 4: `own_water` = true needs `prey` = `shore` (`own_water needs prey 'shore'`).
6. `monster_roams_no_overrun`: `roams` > 0 needs an empty `overruns` (`a roaming monster overruns nothing`).

`monster_kind` (the table) gains no column: none of the thirteen fields is stored (as `digs`, P6-09 13.1). The content hash of a data root moves with new files and with the new fields' defaults.

A **new kind**, wherever a count is made by data (the report's `monsters_new_kinds`, the meta key of section 10), is a monster kind that sets at least one of the thirteen fields to a value other than its absent value (L-A13). No kind key is hard-coded.

### 4.2 Shipped: the four kinds

`game/data/monsters/<id>.toml`, one file each. Values marked † were starting values in r1; the tables give the **final** values, checked against the four files (r1's value in brackets where the calibration moved it). Habitat weights not listed are 0.

| id | name | noun | grouped | wake | biomes | wake_rate | naming_culture |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `griffin` | Griffin | a great griffin of the peaks | false | wild | alpine 700, highland_moor 500 | 90† (35) | human |
| `hag` | Hag | a hag of the old wood | false | wild | wet_woodland 700, fen 500, marsh 500, temperate_forest 250 | 55† (12) | human |
| `hydra` | Hydra | a hydra of many heads | false | wild | fen 900, marsh 700 | 125† (80) | orcish |
| `lake_serpent` | Lake Serpent | a great serpent of the lake | false | wild | (none) | 1000† (250) | elven |

| id | name_forms | lair_forms | raid_phrases | slayer_epithet |
| --- | --- | --- | --- | --- |
| `griffin` | `{root} Goldwing`, `{root} Stormcrest`, `{root} of the High Airs`, `{root} the Sky-King`, `{root}` | `{root}'s Aerie`, `The High Nest of {root}` | `stooped on the herds of`, `carried off the gold of`, `harried the high pastures of` | `Skyhunter` |
| `hag` | `Old Mother {root}`, `{root} the Crone`, `Black {root}`, `{root} of the Reeds`, `Granny {root}`, `{root}` | `The Black Hearth of {root}`, `{root}'s Hovel` | `came hungry to the doors of`, `soured the wells of`, `came by night among the cradles of` | `Witchbane` |
| `hydra` | `{root} the Many-Headed`, `{root} the Undying`, `{root} Fenmaw`, `{root}` | `The Mire of {root}`, `{root}'s Wallow` | `crawled out of the fen upon`, `fouled the waters of`, `fell upon` | `Hydrabane` |
| `lake_serpent` | `{root} the Long`, `{root} Coldcoil`, `{root} of the Deep Water`, `{root}` | `The Drowned Cave of {root}`, `{root}'s Water` | `rose from the lake against`, `dragged down the boats of`, `took the fishers of` | `Serpentbane` |

| id | might | range_hops | raid ‰ | toll min–max ‰ | kill_max | overruns | overrun ‰ | active_years | rewake_ppm | lifespan_years | max_alive | flare | hoard ‰ | digs |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `griffin` | 900 | 3 | 170† (140) | 5–30 | 25 | — | 0 | 50 | 4000† (3000) | 1500 | 3† (2) | false | 30 | 0 |
| `hag` | 250 | 1 | 160† (90) | 10–40 | 30 | — | 0 | 200 | 8000† (4000) | 600 | 2† | false | 4 | 0 |
| `hydra` | 3500 | 1 | 80† (70) | 30–110 | 180 | hamlet | 1000 | 80 | 2500† (1500) | 0 | 1 | false | 6 | 0 |
| `lake_serpent` | 2500 | 1 | 150† (50) | 20–90 | 120 | — | 0 | 25 | 2500† (500) | 0 | 1 | false | 10 | 0 |

| id | id_rank | habitat_min | shore_weight | lair_ground | lair_biomes | prey | hero_only | roams | curse_permille | curse_years | floor_rank | near_people | own_water |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `griffin` | 1 | 0 | 0 | high | — | any | false | 2 | 0 | 0 | 3 | false | false |
| `hag` | 1 | 0 | 0 | biome | wet_woodland, fen, marsh, temperate_forest | any | false | 0 | 60† | 40† | 4 | true | false |
| `hydra` | 1 | 400† | 0 | biome | fen, marsh | any | true | 0 | 0 | 0 | 1 | false | false |
| `lake_serpent` | 1 | 120† (150) | 1000 | lake_shore | — | shore | false | 0 | 0 | 0 | 2 | false | true |

Why these values: none of the four is a `flare` kind, so none starts a flare-up and the count of active years, and with it the wars, moves only through raids. The hydra is the one great kind (might above the undead's 1,500, below the dragon's 6,000). The griffin loves gold (`hoard` 30 per mille, the dragon's is 40) and kills few. The hag is weak in arms (250) and long awake. The serpent wakes for a generation and sleeps for centuries.

The fixture root `worldgen/tests/data/named-monsters/` has its own tuning on purpose (raised rates, `floor_after_permille` 600, `prey_shore_cells` 4): it exists to make every rule fire, and it holds the shore rule at a second value.

Names: `Old Mother Edra`, `Edra the Crone`; `Karth Goldwing`; `Urzag the Many-Headed`; `Saelith Coldcoil`. The nouns differ from the nouns of the creatures of place of the same kind (14), so a sentence tells the named one from its lesser kin.

### 4.3 Tuning

`history.monsters` gains three optional fields, after `deep_stir_permille`, in this order:

| Field | Type | Absent | Shipped | Meaning |
| --- | --- | --- | --- | --- |
| `prey_shore_cells` | int(1, 32) | 4 | **16** (r1: 4; L-A66, L-A69, L-A72) | 6.4: how near a lake a settlement must lie (Chebyshev, cells) |
| `curse_max_permille` | int(0, 500) | 150 | 150 | 6.7: the most growth all wastings take from one region |
| `floor_after_permille` | int(0, 1000) | 0 | **800**† (r1: 600) | 6.8: the share of the span after which the floor acts; 0 off |

All three are as `game/data/history/monsters.toml` holds them.

`derive.creatures` gains one optional field, last: `kin`, array(record {`creature`: string(32), `monster`: string(32)}, 0, 16), absent = empty. Shipped: (`fen_hag`, `hag`), (`griffin`, `griffin`), (`hydra`, `hydra`), (`lake_serpent`, `lake_serpent`). Check `creatures_kin`: each `creature` names a `creature` definition and each `monster` a `monster` definition, no `creature` twice (`kin[<i>]: '<k>' is not a creature` / `is not a monster` / `repeats kin[<j>]`). The seven fixture roots that carry `creatures.toml` keep it without the field.

`history.report` (every data root, fixture roots included, since the catalogue is compiled in): the template of kind 149 and the amended templates of kinds 48 and 51 (8.2). The copies under `worldgen/tests/data/{geo,geo-small,ferry}/history/` are byte-equal to the shipped file.

## 5. State (additions to P5-02 5)

- Per cell, built once at the first run and only when some kind has `own_water`: the lake body of each lake cell. Bodies are numbered in the row-major order of their first cell; the numbering does not reach the output.
- Per region, rebuilt at each use (the head of the wild appearance and of the floor) and only when some kind has `near_people`: peopled or not.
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

(one division of the whole sum, as built). In 6.3.1 the test "H_k(r) > 0" becomes **H_k(r) ≥ max(1, `habitat_min`_k) and near(k, r)**; nothing else of 6.3.1 changes (the chance p, its key, the order of kinds and regions, one creation per step). A region that fails the test gets no draw; the draws of the others keep their keys. So a serpent appears only at a region with at least 120 lake-shore cells and a hydra only where fen and marsh weigh at least 400.

**near(k, r)** (L-A53, L-A59). For a kind without `near_people` it is true. For a kind with it: some peopled region q has hops(r, q) ≤ `range_hops`_k, hops the breadth-first border count of P5-02 15 with r itself at 0. The peopled regions are computed once at the head of the wild appearance, from the state as it stands then (the rising of 6.3.2 in the same step created nothing). The test is made once, at the appearance; the people may leave later. It applies to the wild appearance and to the floor (6.8) and nowhere else: not to roaming (6.6), not to a monster sent by a god, not to a rising.

### 6.3 Lair ground (amends P5-02 6.6.1 for `appear` and for 6.6)

F(r) = the cells of region r with `water` = 0 that are not taken (P5-02 6.6.1's "taken"), in row-major order. The lair cell of a kind k in region r is the first cell of its candidate set C under its ranking; when C is empty, the wild cell of P5-02 6.6.1 (which itself falls back to the region's seed cell).

| `lair_ground` | C | Ranking (each ends: smaller y, then smaller x) |
| --- | --- | --- |
| `any` | F(r) | smallest `habitability`, then largest `elevation` (as built) |
| `high` | F(r) | largest `elevation` |
| `biome` | the cells of F(r) whose `biome` layer value is the id of a biome named in `lair_biomes` | smallest `habitability`, then smallest `elevation` |
| `lake_shore` | the shore cells of r that are in F(r) | smallest `habitability`, then smallest `elevation` |

A lair of an overrun (P5-02 6.4.3) and a rising at a ruin (6.3.2) are at the settlement's cell, as built. `high` is the ranking of the outposts' height (P5-02 6.6.1) and of `height_cell`; a cell an open tower, outpost or refuge holds is taken, so an eyrie never shares one.

A `lair_biomes` key that names no row of the world's `biome` table stops the run in `prepare_ground` with `history: monsters: monsters/<kind>.toml: lair_biomes '<key>' is not a biome`, for every kind with `lair_ground` = `biome` (L-A35, audit A1). The data check `monster_lair_biomes` refuses it at load; the throw covers a caller that skips `check_history_data`, and a hand-made test world with partial biome rows gains the rows (L-A41). A kind with another `lair_ground` never reads its `lair_biomes`.

### 6.4 Prey (amends P5-02 6.4.1's candidates)

`near_lake(u)`: some cell (x′, y′) inside the map with |x′ − x_u| ≤ c and |y′ − y_u| ≤ c has `water` = 2, c = `prey_shore_cells`. For a monster whose kind has `prey` = `shore`, a settlement u is a candidate of a raid only when `near_lake(u)`. Weights, the draw, the toll and the overrun test are unchanged. No candidate: no raid and no draw, as built.

**Its own water** (L-A54, L-A59). own(m) = the lake bodies that touch the cell of monster m's current lair (at most 4). For a kind with `prey` = `shore` and `own_water`, u is a candidate only when some cell within c of u's cell (Chebyshev, inside the map) is a lake cell of a body in own(m). This implies `near_lake(u)`; both tests are made. When own(m) is empty (the lair fell back to a cell that touches no lake) the monster has no candidate. Range in hops, the weights, the capital factor and the ascending-id order are unchanged. Without `own_water` the lake need not be the lair's own.

The distance is taken from the settlement's centre cell; a town's ground is larger, which is why the shipped c is 16 (L-A66).

### 6.5 Hero only (amends P5-02 6.4.2 and P5-06 7.7)

For a monster whose kind has `hero_only`: when the outcome draw of a hunt by civilization c gives **slain** and the hunt is **not led**, the outcome is **driven off** instead: `monster_driven_off` as built (asleep, `drive_until` = Y + `drive_years`), with the value `maimed` = 1. The odds, both draws and their keys are unchanged; a led hunt, a "driven off" outcome and a failed hunt are exactly as built (a `maimed` row is written only when it is 1; a reader reads a missing row as 0). So a `hero_only` monster's death event is never a `monster_slain` (kind 50): it is a `monster_slain_by_hero` (88), or `monster_died` (52) when it has a lifespan.

### 6.6 Roaming (new; after a driving off)

**The value `moved`** (L-A55, L-A62). Directly before a `monster_driven_off` event is appended, the targets of step 1 below are computed from the state as it stands. The event carries `moved` = 1 when the kind has `roams` > 0, the monster holds no settlement and at least one target exists; else no row (read as 0). The append and the sleep change nothing that step 1 reads, so `moved` = 1 exactly when the next event is the `monster_moved` this event causes.

Directly after a `monster_driven_off` event d is appended for monster m of kind k with `roams`_k = h > 0, in the same step (T4), when m is not `holds_settlement`:

1. Targets: the regions r′ with 1 ≤ hops(lair region, r′) ≤ h (m's hop distances, P5-02 5), not an islet, with no open lair, with H_k(r′) ≥ max(1, `habitat_min`_k), in ascending id. Weight w(r′) = min(H_k(r′), 1000000). No target: nothing more happens (it sleeps where it is, as built), and nothing is drawn.
2. r′ = `weighted(D(hist.monsters.roam; m, 0, 0), [w])` (P3-02 4.1; w0 the step's year, as every monsters draw).
3. A new site s′ = `next_site_id()` (kind 1, region r′, cell by 6.3 for k, settlement 0, founder 0, monster m), named by P5-02 9.2 with the monster's root (stream `hist.monsters.lair_name` keyed by s′, as an overrun's lair).
4. Append **`monster_moved`** (kind 149; year Y, region r′, settlement 0; participants m `monster`, s′ `lair`, the old lair `former`; cause d). s′ has origin year Y and that event.
5. The old lair ends in year Y with that event and **ending 10** (its monster moved on). m's lair = s′; its hop distances are recomputed from r′. Its sleep, `drive_until`, hoard, waking and sleeping events and its last-raid list are unchanged.

The caps of P5-02 6.3 hold: the monster is not new, and r′ had no lair. A move is not a creation and does not use the step's one creation. A monster may move any number of times in its life, at most once per driving off.

### 6.7 The wasting (new; amends P5-02 6.2.2's growth factor)

After a `monster_raid` (48) by monster m of kind k with `curse_permille`_k > 0 on a settlement in region r, in year Y:

1. **The wasting lies** when the list holds an entry (r, m) with until > Y. The year is tested explicitly on the list as it stands at the raid, since expired entries are dropped only where g(r) is computed.
2. The event carries the value `curse` = `curse_years`_k **when no wasting of m lies on r**, else no row (L-A55, L-A62; missing reads as 0). So the value marks the raid that lays a new wasting; a raid with no `curse` row by a monster of such a kind is a renewal.
3. In both cases the wasting entry (r, m) is set to until = Y + `curse_years`_k, per mille `curse_permille`_k, event = the raid (a new entry, or the existing entry of (m, r) replaced in place).

Read from the rows alone: m's wasting lies on r at a raid when m's last raid into r was less than `curse_years`_k before.

Wherever P5-02 6.2.2 computes g(r) (the end of T1 and of Q1, Y the step's year, a quiet step's first year):

```
drop every entry with until ≤ Y
W(r) = min(curse_max_permille, Σ per mille over the entries of r)
g(r) = max(500, g(r) − W(r))
```

Peoples reads g(r) as before (P5-02 7.1); no rule of peoples changes. A wasting outlives its monster: the entry stays until its year. With the shipped values g(r) ≥ 900 − 150 = 750 (P5-02 invariant 2, amended in 17). A raid in T4 acts on growth from the next step.

### 6.8 The floor ("no boring worlds"; no draw)

A **floor kind** has `floor_rank` > 0. With f = `floor_after_permille` > 0, in T4 and in Q4, after the step's ordinary creation attempts (P5-02 6.3.2, then 6.3.1), when all of these hold: no creation happened this step; Y ≥ E × f div 1000; no monster of any floor kind has ever been created (any status); in Q4, `quiet_events_left(0)` > 0:

1. For each floor kind k in the order (`floor_rank` ascending, id ascending): its candidates are the regions r, not islets, with `caps_allow(k, r)` (P5-02 6.3), H_k(r) ≥ max(1, `habitat_min`_k) and near(k, r) (6.2; the peopled regions are computed again at this point). The first kind with a candidate is taken; its region is the candidate of the largest H_k(r), then the smaller id.
2. `appear(k, r)` as P5-02 6.3.1 (name, lair cell by 6.3, `monster_appeared`, site and monster), the event carrying the value `floor` = 1 (written only here; missing reads as 0).
3. No kind has a candidate: nothing; the test is made again in the next step.

It is the step's one creation. It makes at most one monster in a world, since afterwards a floor kind has been created. Shipped ranks put the hydra first, then the serpent, the griffin and the hag, so a floor world gets the rarest kind its land can hold.

**Where the floor cannot act** (L-A32, L-A40). `caps_allow` needs fewer living monsters than `living_permille` × regions div 1000. A small world whose living cap is full from before year E × f div 1000 to the end has no candidate in any step, and step 3 applies throughout: at 512, seeds 9 and 12 (13 and 11 regions, a cap of 2, two living monsters from before year 4800) hold no new kind. The floor is therefore a hard guarantee at 1024 and above only (19.1 NM1).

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
| Kind 48 `monster_raid` | new value `curse` (1 to 1000; only on the raid that lays a new wasting, 6.7) |
| Kind 51 `monster_driven_off` | new values `maimed` (seq 1; 1 only) and `moved` (seq 2; 1 only; 6.6), written in that order |

Appended to `event_kind_value` after the kinds' existing values. The four values are written only where they apply (the rule of L-R8, P6-02): the engine never writes a 0, and **every reader reads a missing row as 0**. `moved` came with the critic round (L-A62); like the others it is a catalogue change that this stage's schema 36 covers (FA-03a R-g7). Causes: a 149 cites its driving off; the others as built. `monster_tables()`' test of consecutive kind ids covers 149.

Browser: kind 149 is in the kind group `monsters` (5). Timeline, markers and the report read it as below. The history report leaves a value of 0 out of an event's value list (`value_untold_when_zero`); the browser's event detail lists `value <key> 0` for an absent row, as it does for `landing` and `gate` (L-A45).

### 8.2 Templates and salience (`history.report`)

The templates are stored text (`event_kind.template`), as the shipped `history/report.toml` holds them:

| key | salience | template | summary |
| --- | --- | --- | --- |
| `monster_moved` | 35 | `Driven from {former}, {monster} took a new lair at {lair} in {@region}.` | yes |
| `monster_raid` | 15, as built | `{monster} {monster:raid} {@settlement}{curse?\|, and a wasting lay on the land for a year\|, and a wasting lay on the land for # years}; {dead?no one died\|one died\|# died}.` | as built |
| `monster_driven_off` | 30, as built | `{civilization} drove {monster}{moved? from\| back to} {monster:its} lair{monster:where}{maimed?\|; its wounds closed, and it was not slain\|; its wounds closed, and it was not slain}.` | as built |
| `monster_appeared` | as built | unchanged (the floor is not told) | as built |

The choices are value choices of the existing grammar and hold no placeholder. A three-text choice gives the text for 0, for 1 and for more (`#` the value); a **two-text choice gives its first text at 1 and its second otherwise**. So `curse` and `maimed` are three-text choices with an empty first text (r1's two-text form would have printed the clause at 0), and `moved` is a two-text choice.

Why the wasting clause stands before the dead (L-A55, L-A62): the report writer spells a number only when every number of its clause is 1 to 9 (P3-04 22.1), and a clause is cut only by `; ` or `, ` in a literal. With the clause after the dead, the 40 of the wasting turned the dead into digits. The report writer is unchanged; a raid without `curse` and a driving off with `moved` and `maimed` both 0 read as at 0.60.0, byte for byte.

The clause is printed only on the raid that lays a new wasting (6.7), and the hag's first raid phrase no longer names a wasting (4.2), so no sentence says it twice. A hunt that causes a move reads "drove … from its lair", any other "drove … back to its lair".

Samples (seeds 4 and 7 at 1024): `Old Mother Geard came hungry to the doors of Lomo, and a wasting lay on the land for 40 years; seven died.` · a renewal: `Old Mother Geard came by night among the cradles of Elaenaedell; two died.` · `The Realm of Rasglae drove Meas the Sky-King from its lair in Illwood.` then `Driven from Meas' Aerie, Meas the Sky-King took a new lair at the High Nest of Meas in the Drear Pikes.`

`{monster:kind}`, `{monster:aside}` and `{monster:where}` need no change: they read `monster_kind.noun`.

## 9. Streams

One new stream, appended last: **185 `hist.monsters.roam`** (key: monster, 0, 0; w0 the step's year). **185 streams.** The floor, the wasting, lair ground, prey, `near_people`, `own_water`, the value `moved` and the give-way rule draw nothing: `near_people` and `own_water` only remove candidates before keyed draws. Every existing draw keeps its stream and key.

## 10. Schema 36 (no DDL)

`SCHEMA_VERSION`, `user_version` and `meta.schema_version` become **36**; readers refuse 35 (`world schema version 35, this build reads 36`). No table, column or index changes; the empty world keeps its page count. New code values, recorded in `docs/specs/schema.md` with a changelog row and a proposals entry (hard rule 7; precedent: schema 13, P5-07, and schema 19, FA-04):

- `site.ending` **10**: its monster moved on (6.6).
- Event kind 149 and the four values of 8.1.
- `monster_kind`: thirteen rows with the shipped data (rows 1 to 9 unchanged).

Meta: two new keys in a world that ran `creatures`, `creatures.kin` (text: `<creature key>:<monster key>` joined by `,` in data order; empty when the field is absent) and `creatures.kin_removed` (14). A third key, written by the history stage: **`monsters.new_kinds`** (text: the ids of the new kinds of 4.1, ascending, joined by `,`; empty when the data has none). The report reads only the world file and `monster_kind` stores none of the new fields, so the statistic `monsters_new_kinds` (12) cannot be made without it (L-A18). The three history tuning fields of 4.3 are `meta` keys like every tuning field. No other key.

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
| N7 | value ranges: `floor` 0 to 1 on a 44, `maimed` and `moved` 0 to 1 on a 51, `curse` 0 to 1000 on a 48. A stored 0 is accepted, by the rule that a missing row reads as 0 (L-A25); the engine never writes one | the catalogue's range message |
| N8 | at most one 44 with `floor` 1 in a world | `event`: `a second floor appearance` |

The as-built checks "every lair of an ended monster is ended" and the status tests stand. The reader cannot see `hero_only`, `prey`, `own_water`, `near_people` or `lair_ground` (not stored); those are invariants of the property tests (17). No reader ties `moved` to the `monster_moved` that follows, or a `curse` row to the wasting that lay (26 items 12 and 13); the Python references' row checks and the C++ property scan hold both, in both directions.

The N6 reader case uses a lair of ending 3; where an older reader check fires first on a corrupted case, the test compares the port only (L-A15).

`creature_tables_problem` gains **CP11** (14). The derive readers that test `site.ending` (`site_checks.cpp`, `SiteIndex`, `MarkerIndex`, the structures pre-pass) accept 10 and treat it as any ended lair.

## 12. Reports

**History report v24.**

- `[monsters]`: a monster with a lair of ending 10 (a lair it moved from) gains `; lairs <n>` after its lair reference, n counting all its lairs, and its line lists the lair it holds or last held. r1's "more than one lair" would have changed the 0.60.0 reports of worlds with an overrun, which I-2 forbids (L-A17). A monster maimed at least once gains `; maimed <n>` at the end of its line, after the hoard (L-A26). Order and the summary budget (P5-02 12.9) are unchanged.
- `[sites]`: the ending word for 10 is `moved on`.
- `[stats]`, appended at the end (full only): `monsters_moved`, `monsters_maimed`, `wastings_laid` (raids with `curse` above 0, so new layings only, not renewals), `monster_floor` (0 or 1), and `monsters_new_kinds`: one count of monster rows per new kind of `meta` `monsters.new_kinds`, in kind id order, joined by `/`; `0` when the data has none (L-A13).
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

Loops over the monster kinds outside the monsters subsystem (a god's sent monster, a den's drawn kind) take the new kinds by data (L-A4); the list is section 5 of `docs/reviews/p6-09a-impl-notes.md`. No code or reference assumes kind ids 1 to 6 wild and 7 to 9 deep (L-A5).

### 13.1 Corrections outside the monsters subsystem

The new histories met two older faults, each of which made the world report refuse a world that `generate` had written (L-A28). Both are corrected in this stage; neither changes a byte of a world that the readers accepted before.

**The dry rule for lanes and arcs (plans writer; P6-08 9.3 and 9.4, P6-08c 10.3; L-A36).** Lanes and arcs are dry and carry no bridge; that was always the rule, and reader check PL3 allows a bridge only the uses 1 to 4 and 8. The writer tested one polyline for water and stored another (an arc run was tested over the samples of the whole arc and stored from a point inside a chord; a joined lane's closing piece ended on a sample of the tested step), so a stored piece could cross a river metre and the stage's last step gave it a bridge of use 5 or 7. As built, "dry" is tested for river on the **stored piece's own samples**, with the integer sampling a reader uses:

- an arc piece with a river sample is not laid;
- a lane whose closing piece (p, end) has a river sample ends at its last point p and has not joined: a warren keeps it as a blind lane, any other kit counts it in `lanes_blind`, both as P6-08 9.4 has them;
- the assembly stops with `plans: a bridge on a dry street in plan <N>` if a bridge of another use is ever formed, so `generate` cannot write a world that `report` refuses.

Both tests are on river only, not on built ground or plots. The fault is about one plan in 15,000 (seed 111 at 1024 and seed 4 at 2048 at the final values; none of the 200 base worlds). The plans references gain the rule, and `derive_refusals_p609a_test.cpp` holds a case from seed 111.

**The relic mark of a hoard lost in one event (marks reader; P6-05 4.2 row M15, L5; L-A37).** When one event leaves several artifacts lost on one cell (a monster that dies holding a hoard), the writer marks only the evil ones. The reader named a stored M15 row by the first open lost holding of its event and cell, evil or not. As built the reader names the artifact by M15's own conditions (evil, state 4, open, inside the map), and the nth stored row of one event, kind and cell names the nth such artifact in holding order. The writer and every stored byte are unchanged.

## 14. Creatures of place: named and unnamed of one kind (closes P6-08a R-13)

Both stay. The creature kinds `hydra`, `griffin`, `fen_hag` and `lake_serpent` are the unnamed lesser kin; the named monster is the old one of its kind that history remembers. They never share a home ground:

**Give way** (amends P6-08a 6.1's removals; no draw). With K the `kin` list (4.3): for a creature kind c with (c, k) in K and a **candidate cell** whose `region` layer value is ρ, c is removed from the candidate list when a `monster` row of kind k with status 1 or 2 (alive at E) has its `lair_site` in region ρ. The region read is that of the candidate's cell, not of the anchor instance's: that is what guarantees CP11 (L-A24). The removal applies in every pass (S, B, H, W, the friendly pass, the floor). `creatures.kin_removed` counts the anchor instances at which at least one kind was removed for this reason and which got no place of that kind.

The as-built rule that a creature never takes a dungeon held by a named monster stands. An **ended** lair is an ordinary `lair` anchor: an old eyrie may hold unnamed griffins (rule `lair w500 [height_min 350]` of the creature `griffin`), which reads well and is wanted.

**CP11** (`creature_tables_problem`): for each pair of `creatures.kin`, no `creature_place` of that creature kind lies in a region holding the `lair_site` of a living monster of that monster kind (`creature: place <id> shares a region with its named kin`). Unknown keys in the meta text fail CP0.

P6-08a's floors (twelve places of six kinds, one or two friendly places) are unchanged and re-measured (19).

## 15. Viewer, markers, browser

As built (`docs/reviews/p6-09a-viewer-notes.md`).

- **Library** (`worldgen/inspect`). Two new functions, no existing text changed:
  - `former_lair_text(tables, site)`: `<name> (former lair of <monster>), left in <year>` for a site of kind 1 with ending 10, the year its `ended_year`; empty for any other site.
  - `monster_block(view, tables, monster)` and `BrowserIndex::monster_block`: the line `m<id> <name>: <kind name>, <kind noun>; <awake|asleep|slain|died>, <born>-<died or E>[; maimed <n>]`, then `lairs: <n>` (for every monster; L-A17 binds the report's line only), then one line per lair in ascending site id, `  <from>-<to or E>: <name>`, the name an entity segment of type 9; a lair of ending 10 continues with ` (former lair of <monster>), left in <year>`.
  - `MarkerIndex`, `SiteIndex` and `Timeline` needed no change: none tests the range of `site.ending`, and `monster_at(m, year)` already returns the lair open at the year. Their signatures are unchanged.
- **Hover.** A cell's hover gains, after the region part, `<name> (lair of <monster>)` while the monster holds the lair at the year shown, and the former-lair text once it has moved on. Naming the held lair too is a reading of this section (L-A52). A lair ended by its monster's death adds nothing. No glyph: a wild lair still has none (26 item 2).
- **Browser.** A monster is a selectable entity (type 8, `BROWSER_MONSTER`), reached by an `m<id>` link: the event list of scope Selected holds the events with the monster as a participant, and the pane shows the monster block, each lair's name a link that centres the map on its cell. There is no Monsters tab and the search does not list monsters (L-A52). Kind 149 is in group `monsters`. The event detail lists a `floor`, `curse`, `maimed` or `moved` of 0 for an absent row (L-A45); the `details` hashes of `p4-05-browser.txt` that moved for it (eight for the first three values, five for `moved`) are a reader change of this stage.
- **Headless checks**, new: N0 `--expect-monster-kind <key>` (a monster of that kind is listed with its kind noun, and its lair is found on the map), N1 `--expect-monster-moved` (a 149's two lairs are links; the former one reads "left in" on the monster's entry and on the cell's hover), N2 `--expect-wasting` (a 48 with `curse` shows its clause, before the `; ` of the dead, in the event detail). `scan_check_worlds.sh` gains the witnesses `kind_griffin`, `kind_hag`, `kind_hydra`, `kind_lake_serpent`, `moved`, `maimed`, `wasting`; `maimed` has no check of its own (the entry's first line is compared whole in N0 and N1).
- **Check worlds** (512, from a scan of seeds 0 to 419 at the final values; L-A71):

| World | Seed | Holds, of this stage |
| --- | --- | --- |
| real, `loaded` | 415 | hydra (N0) |
| library, depths and pantheon | 90 | hydra, a maiming; also G0 (`--expect-hidden-cult`) and O4 (`--expect-order-chapter`), moved here from the real world |
| vassal and sea | 388 | hydra; S5 (`--expect-site-group`) is asserted here only |
| refuge, exile and sea route | 401 | griffin |
| blight and spellbooks | 53 | |
| ruin books | 283 | the `heir_in_exile` hook |
| lake serpent (a ninth world, about 10 s) | 322 | lake serpent (N0) |
| moved monster | 213 | a move and a wasting; griffin and hag (N0, N1, N2) |
| ferry | 251, `ferry` data root | history unchanged |

  `--expect-dark-place` (CR6) is passed to no world, and no check world holds the `guild_barred` hook (23 of 420 seeds have it); both are in 26.
- **Terrain check** (`gdext-terrain-check`, seed 43 at 512). T143's pinned triple was re-recorded once (L-A50), after the same run with `--no-markers` gave the triple recorded at 0.44.0: only history's pads moved. It did not move again at the final values. T91 passes unchanged. **T172 is loosened** (L-A51): 23 of 10,303 rock pieces sit outside the tone bounds with their tint at the cap, and the check allows 5 per mille of such pieces and fails as before on any other. No terrain code changed; the bound or the tint rule is the 3D track's to settle (26).

## 16. Identity: what must not move

**I-1, shipped data, every seed, against 0.60.0.** Byte-identical: every geography layer and table (the layers of P1 and `rock_district`; tables `pass`, `climate`, `biome`, `region`, `region_border`, `region_biome`, `rock_district`), the chronology tables (`race`, `race_biome`, `culture`, `god`, `age`), `beast`, and the data tables `artifact_kind`, `guild_kind`, `quest_template`, `quest_template_param`, `plan_kit`, `structure_kit`, `structure_style`, `creature_kind`, `creature_rule`, `sky_day`. Expected identical, and reported by validation if not (a line that moves shows a read of history nobody listed): `sky_tide`, `sky_constellation`, `sky_star`, `sky_line`. `monster_kind`: rows 1 to 9 equal (the table's hash line moves). Everything else may move.

**I-2, the control: the kinds-off root, every seed, against 0.60.0.** Every `hash --detail` line equals 0.60.0's except `file`, `schema`, `table meta`, `table event_kind`, `table event_kind_role` and `table event_kind_value`; both history reports differ only in their header (format, generator and schema versions) and the five new `[stats]` lines, which read 0. This proves that no rule moved except through the new data.

**I-3, fixture roots.** A world made from a fixture root differs from 0.60.0 in the same lines as I-2 and in nothing else.

Identity golden `worldgen/tests/golden/p6-09a-identity.txt`, recorded from 0.60.0 before the engineer's branch changes any rule: for seeds 0, 1 and 42 at 512 and 0 and 7 at 1024, every `hash --detail` line (I-2 uses all but the six named; I-1 uses the lines of the tables listed), and the SHA-256 of the 0.60.0 history reports of the five worlds, so that the report half of I-2 does not rest on a cache folder (L-A16).

The control passed at every data setting of the calibration, the final one included, and the content-hash defaults of the thirteen fields do not disturb it (L-A3). The synthetic and stress hashes that differed on the control root in the first golden round were traced before any re-recording (L-A44; `docs/reviews/p6-09a-control-trace.md`).

## 17. Invariants (every seed and tuning unless stated)

1. P5-02's invariants 3 to 13 hold, with these amendments: 6 reads "every lair of a living monster's current home is open; a lair ended with code 3 or 10 ends in the origin year of the monster's next lair; the last lair of an ended monster ends in its death year"; 2 reads 1000 − `drag_max_permille` − `curse_max_permille` ≤ g(r) and g(r) ≥ 500.
2. At any year a living monster has exactly one open lair; no region holds two open lairs of monsters that woke `wild` (a move included). A deep kind wakes from a mine and makes no caps test, as built since P5-02, so a deep monster's lair may be open in a region that holds another (L-A38); the property test skips a pair when either monster woke deep.
3. Every lair created by `appear` or a move for a kind with `lair_ground` `high`, `biome` or `lake_shore` lies on a cell of its candidate set whenever that set was not empty at its origin year (by an independent scan of the layers and of the cells taken then).
4. Every raid target of a `prey` = `shore` kind has a lake cell within `prey_shore_cells`; for a kind with `own_water` that cell belongs to a lake body touching the lair the monster held at the raid.
5. No monster of a `hero_only` kind has a death event of kind 50; every 51 with `maimed` 1 names a monster of such a kind, and its civilization had no hero or champion to lead the hunt that year.
6. Every 149 names a monster of a kind with `roams` > 0, follows a 51 of the same monster in the same year, and its new region lies within `roams` borders of the old, had no open lair and has H_k ≥ max(1, `habitat_min`). A 51 carries `moved` 1 if and only if the next event is the 149 it causes.
7. A 48 carries `curse` if and only if its monster's kind has `curse_permille` > 0 and the monster's last raid into that region, if any, was at least `curse_years` before; the value is the kind's `curse_years`.
7a. Every monster of a `near_people` kind born by a 44 has, within `range_hops` of its birth region, a settlement founded before the appearance and not yet a ruin at it. This is the half of 6.2's test that the rows show; the exact rule (living in the step) is held by the replay.
8. At most one 44 carries `floor`; when one does, no monster of a floor kind was created before it and its year is at least E × `floor_after_permille` div 1000.
9. Every monster of a kind with `habitat_min` > 0 or `shore_weight` > 0 was born in a region meeting 6.2's test.
10. CP11; P6-08a's invariants; the hard invariants of every derive stage (their reader checks pass on every world).
11. I-1 on every shipped-data seed; I-2 and I-3 on the seeds tested.
12. Old kinds keep ids 1 to 9 in every world of the shipped data.

## 18. Determinism notes (for the auditor)

- Integers only; int64 with checked multiplication. The largest new product is shore(r) × `shore_weight` ≤ 4 × 10⁶ × 1000 (a region's cells at 2048) added to a sum already bounded by P5-02; w(r′) is capped at 10⁶ and the weight sum is a checked int64 sum (nothing bounds the number of targets, and the code does not rely on a bound; audit A6).
- One new keyed draw (9), made only after its targets are known to be non-empty; its key holds the monster id and the step's year, never a list position. A monster is driven off at most once a year (the hunts are the one writer of kind 51 and run once per monster per year), so the key is used once. A later second path to a driving off would reuse the key (26, audit A4).
- Lake bodies are numbered in the row-major order of each body's first cell, and a cell's label does not depend on the order of the fill. The peopled flags are set, not accumulated, so the order of the settlements does not matter; they are rebuilt at the head of both users, so no stale value is read. Both structures are filled under the condition that guards their readers (some kind has the field).
- `moved` is computed from one reading of the roam targets before the event is appended, and the move itself from a second reading after it; they agree because the append and the sleep change nothing the targets read (26, audit A9).
- The wasting test `until > Y` does not depend on whether the expired entries have been dropped yet.
- Scans are row-major; candidate sets are ranked by integer layer values ending in (y, x). Targets, kinds, regions, wastings in ascending id or in the order laid. Sorting the kinds by (`id_rank`, canonical id) is a stable sort of the canonical list.
- `near_lake` scans a (2c + 1)² window clipped to the map; the result depends only on the settlement's cell.
- The wasting list is walked in insertion order; replacing an entry keeps its position.
- The floor compares integers and ends in ids. It reads E from the engine's configuration, the value `meta` records.
- The give-way rule reads committed tables (`monster`, `site`) by id; no hash container, no thread dependence (the creature passes are sequential).
- Lint: `history-sequential-rng`, `history-live-iteration`, `history-held-reference` and `history-local-chance` cover the new file.

## 19. Targets (1024 defaults; A seeds 0 to 99, B 100 to 199)

**Baseline first.** Before any tuning, validation measures the guard rows on the same 200 seeds at 0.60.0 (history is that of 0.44.0, but several stage records below were taken on other samples or builds). "Base" below is that measurement; the figure in brackets is the last one in the stage records, given for orientation only.

**Knobs, in this order:** the four `wake_rate`s (shares of worlds), `raid_permille` and `rewake_ppm` (pressure on settlements), `habitat_min` (serpent and hydra shares), `curse_permille` and `curse_years`, `max_alive` of the griffin and hag, `floor_after_permille`. Old kinds' data and every other tuning value are **not** knobs. At most **three** calibration sweeps of the 200 worlds, then report the miss instead of looping.

**As built.** The calibration ran in three rounds (`docs/reviews/p6-09a-calibration.md`): three sweeps of the knobs (the cap; L-A11), two sweeps after the rules of the critic round in which only the hag's and the serpent's values moved (L-A58), and two for `prey_shore_cells` (L-A66). The values of 4.2 and 4.3 are final (L-A69). "Final" below is the last sweep of the 200 worlds at those values, generator 0.61.0; where the calibration review does not restate a row for that sweep, the row says so. The bounds are as restated by the lead; r1's bound is given where it changed.

### 19.1 The new kinds

| # | Target | Bound | Final | Floor for the poorest world |
| --- | --- | --- | --- | --- |
| NM1 | worlds with a monster of the kind, pooled | griffin 45 to 80%; hag 50 to 85%; hydra 30 to 65%; lake serpent 20 to 50% | 76.5%; 52.0% (at the edge); 58.0%; 32.0% | **every world of size 1024 or larger holds at least one monster of a new kind**: 0 of 200 without one. Hard at 1024 and above only (6.8; L-A32, L-A40): at 512, seeds 9 and 12 have none |
| NM2 | new-kind monsters per world (rows) | median 2 to 4; at most 10 in one world | median 3; most 9 (seed 72) | at least 1: fewest 1 |
| NM3 | the floor | `monster_floor` 1 in at most 10% of worlds | 13 worlds (6.5%) | reported: seeds 1, 36, 45, 59, 84, 90, 98, 121, 123, 131, 156, 187, 199, each a hydra |
| NM4 | kinds of named monster per world (old and new, over history) | median at least 6 | 7 | **at least 4 kinds in every world: missed by one world**, seed 129 (griffin, ogre, troll). Reported, not restated (L-A30); 15 worlds were below 4 at base. P6-10 re-measures (26) |
| NM5 | hydra | no hydra slain by a levy (hard, invariant 5); a `maimed` 51 in at least 15% of worlds; of the worlds with a hydra, one alive at E in at least 50% and one slain by a hero or champion in at least 15% | 0; 17.0%; 83.6%; 17.2% (20 of 116) | none |
| NM6 | griffin | a `monster_moved` in **20 to 60%** of worlds (r1: 25 to 60%; L-A29: moves come with raids, and G-9 is the more important bound); at most 6 moves by one monster; griffins with a hoard above 0 at least 60% | 20.0% (40 worlds, 53 moves); at most 2; 87.9% | none |
| NM7 | hag | `wastings_laid` at least 1 in at least 45% of worlds; regions under a wasting in a year at most 4 in any world at any year; hags ended by a hunt at least 40% of ended hags. From L-A53: a hag raids in at least 85% of the worlds that hold one; no hag appears with no living settlement within `range_hops` | 49.5%; 4; 76.5%; 95.2% (99 of 104) and 0 of 159 hags, both measured in the critic round's sweep and not restated after it | none |
| NM8 | lake serpent | every raid on a shore settlement (hard, invariant 4); no raid across dry land (hard with `own_water`; L-A54); **at least 40% of serpents raid** (r1: 70% of serpent worlds; L-A60: a serpent in a lonely lake is a legend to seek, and no rule puts the lair on a peopled lake) | 0 of 273 raids off its own lake; 59.4% (38 of 64) | none |
| NM9 | place | invariant 3 (hard); lairs that fell back to the wild cell at most 2% of new-kind lairs | 0 of 682 | none |

**The poorest world of each kind** (final; the two samples A and B; L-A11): griffin, seeds 39 and 110 (one griffin, 2 events); hag, seeds 44 and 112 (one hag, 2 events, no raid); hydra, seeds 11 and 102 (one hydra, 4 events); lake serpent, seeds 56 and 151 (one serpent, 2 events, no raid). By kinds: seed 129. The 26 seeds whose serpent never raids, and the 17 of 64 serpents with no settlement in reach on their own lake while they live, are listed in the calibration review's appendix "The serpent's reach".

### 19.2 Guards: the existing balance holds

Base is the 0.60.0 measurement on the same 200 seeds (`docs/reviews/p6-09a-validation.md`).

| # | Guard | Bound | Base | Final |
| --- | --- | --- | --- | --- |
| G-1 | wars per world, median | 23 to 28, and within ±2 of base | 26 | 26 |
| G-2 | standing settlements at E, median | at least 81, and at least 96% of base (82.1) | 85.5 | 83 (fewest 41, seed 72) |
| G-3 | world population at E, median | at least 96% of base (208,856) | 217,558 | 218,915 |
| G-4 | a living monster at E | at least 190 of 200 worlds | 194 | 197 |
| G-5 | monsters slain by heroes, share of slain | at least 25% pooled | 32.6% | 36.8% |
| G-6 | holds lost in one world | **reported only** (r1: at most 8; L-A61, L-A68) | 4 | 11 (seed 154: four wakings take eleven holds and both dwarf realms stand); no other world above 4 |
| G-7 | a lair on a former settlement open at E | the mean of A and B at least 65 worlds, neither below 60 | 158 of 200 | 79; 78 at the first sweep of the final kind values; state unchanged after it, figure not restated (see the calibration review) |
| G-8 | each old kind that wakes `wild` or rises: worlds with the kind | at least 85% of its base worlds (the new kinds must not crowd the old out of the caps): dragon 113, giant 77, ogre 144, troll 164, undead 150, wyvern 131 | 133, 91, 170, 193, 177, 154 | 133, 84, 167, 193, 165, 150 |
| G-8 | each deep kind (`ymrach`, `ysgarth`, `zhakul`) | **its share of deep wakings within 85% of base** (r1: worlds with the kind; L-A31, L-A39, L-A61). A deep kind is chosen by one weighted draw among the deep kinds when a mine wakes the deep; the new kinds are not in that draw, and what fell is the number of wakings (below) | worlds 47, 45, 26; rows 54, 50, 26; 129 wakings | worlds 55, 31, 18 of 113 wakings; rows 61, 34, 18 (shares 54.0%, 30.1%, 15.9%; base 41.5%, 38.5%, 20.0%). The literal bound is missed by the ysgarth (32.7%) and the zhakul (17.0%); the ysgarth is within about one standard deviation of its draw weight (35%), and the base stood above it. Reported only (L-A73); P6-10 re-measures |
| G-9 | monsters per world (rows) | at most 30 in one world | most 19, median 11 | most 25 (seed 7), median 14 |
| G-9 | raids per world, median | **at most 78** (r1: 140% of base, 77; L-A69: the reach of 16 costs half a raid, and 12 costs the same) | 55 | 77.5; most 186 (seed 152) |
| G-10 | T16, repeated battles | at most 2 per thousand, pooled | 1.57 | 1.998 (14 of 7,008) |
| G-11 | largest bloc | soft 700, hard 800 | 660 | 640 |
| G-12 | figures in one world | at most 320 | 278 | 314 |
| G-13 | orders | median 3 to 5; at most 12; worlds with a hunt order reported | 5; 12; 105 | 5; 12; 132 at the first sweep of the final kind values |
| G-14 | ghost places, free regions at E, overruns per world | reported against base; overruns median within ±1 | overruns 4 | overruns 4 |
| G-15 | summary lines, median | at most base + 30 (756.5) | 726.5 | 730 |
| G-16 | no abort: the 200, 512 seeds 0 to 19, `civs4` 20, `turbulent` 20, `--monster-pressure low` and `high` 20 each, 2048 seeds 0 to 9 reported | hard, for `generate` and for the reports | — | at the final values the 200 worlds generate, and the world report and both history levels pass on all 200. The other samples ran at the first sweep of the final kind values (no `generate` abort in 310 worlds; the three report refusals found there are corrected, 13.1, and the 2048 sample passed again after the correction); for the final values see the validation review, which also states that no world stops on the new plans error (audit A10, L-A70) |

**Mines and the holds lost to the deep** (reported; L-A39, L-A56, L-A64). Over the 200 worlds: mines opened 638 (base 646), deep wakings 113 in 87 worlds (129 in 105), holds lost 70 in 35 worlds (88 in 48). No rule of the new kinds touches a mine: 48 of their 4,387 raids fell on a settlement with a mine, and the same rules gave 597 to 638 mines and 62 to 74 holds lost across the sweeps, against a sweep-to-sweep spread of about 17 holds. Nothing is tuned for it; it is Q-P6-09a-8 (25) and is measured again at the phase close (26).

### 19.3 Derived floors, re-measured on the new histories

Each is the as-built bound of its stage; a miss is a finding for the lead, not a knob of this stage: findables at least 4 in every world (P6-07b); hooks at least 10 of at least 4 templates (P6-07); creature places at least 12 of 6 kinds with one or two friendly places in different regions (P6-08a); corrupted mood rows at least 3 (P6-08a); three great dungeons in at least 95% of worlds and none by the fallback (P6-09); RH7 and RH12 to RH17 (P6-09d); no road untraced (P6-03); every city, hold and town with its governing building (P6-08c). Reported besides: dungeons with content, dens by tenant, `kin_removed` per world, creature places of the four kin kinds against base.

Final: findables fewest 4; hooks fewest 13 of 5 templates; creature places fewest 24 of 12 kinds; corrupted mood rows fewest 3; three great dungeons in 199 worlds and two in 1; no road untraced. **`kin_removed` has a median of 0** and at most 10 in a world, against r1's expected median of 1 to 3; recorded as measured, no rule change (L-A34). The RH rows, the governing buildings and the reported rows were measured at the first sweep of the final kind values and all held (calibration review, "19.3 Derived floors"); they were not run again after it.

### 19.4 Cost

`generate` at 1024, seed 42: at most +0.4 s of processor time against 0.60.0; `report --history` unchanged within noise; the world file at most +16 KB at the median (more events, sites and derived rows).

Measured at the first sweep of the final kind values: `generate` 27.34 to 27.40 s against 27.32 to 27.38 s; `report --history` 0.06 s full and 0.05 s summary; world file median 7,450,624 bytes against 7,454,720. Not measured again after the critic round's rules (one labelling of the lake cells and one pass over the settlements per appearance step).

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
| 4 | Reference: `p5_02_monsters_reference.py` gains `use_061()` (6.1 to 6.8, the catalogue rows, the reader checks N1 to N8, report v24 lines), written from this spec alone; the replay chain gains `p6_09a_serve.py` (the older references at 0.61.0); `p3_data_reference.py` learns the seventeen optional fields (thirteen of the kind, three of `history.monsters`, `kin`), the four files, `kin` and the check `monster_own_water`; `p6_08a_creatures_reference.py` learns the give-way rule and CP11; `p6_04_sites_reference.py` and `p4_markers_reference.py` accept ending 10 | test writer |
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
| `worldgen-tests-named-monsters` | `history_monsters_p609a_test.cpp` | data: the thirteen fields, absent values, the six checks and their messages, the tuning fields, `kin`; catalogue: kind 149, the four values, 149 kinds, 185 streams; reader N1 to N8 and CP11 by corruption, the same first error from both readers; report v24 and v21 lines |
| `-named-monsters-unit` | `history_monsters_p609a_unit_test.cpp` | vectors and hand grids (below) |
| `-named-monsters-golden` | `history_monsters_p609a_golden_test.cpp` | `p6-09a-history.txt` |
| `-named-monsters-property-a` | `history_monsters_p609a_property_test.cpp` | invariants 1 to 9 and 12 by an independent scan, shipped seeds 0 to 9 at 512, pressure `high` seeds 0 to 3, threads 1 and 4 |
| `-named-monsters-property-b` | `history_monsters_p609a_control_test.cpp` | I-1 on shipped seeds 0, 1, 42 at 512; I-2 on the kinds-off root (assembled in a scratch directory under the build tree) for the same seeds; I-3 on `geo-small` and `ferry` |
| `worldgen-tests-slow-named-monsters` | the `*-slow` suites of the files above | I-1 and I-2 at 1024, seeds 0 and 7; the witnesses of NM5 to NM8 at 1024 |
| `worldgen-cli-tests-named-monsters` | `cli_monsters_p609a_test.cpp` | `report --history` v24 at both levels, `report` v21, `hash --detail` lines of the control |

As built a seventh default entry stands beside them: `worldgen-tests-named-monsters-refusals` (`derive_refusals_p609a_test.cpp`), the two report refusals of 13.1: the seed 111 plan (L-A36) and the hoard lost on one cell (L-A37; 20.6 item 6). Seven default entries and one slow entry are added. The unit entry also holds the vectors of the critic round on a 16 × 16 grid: lake bodies through corners, a river and the ocean joining nothing, a lair touching no lake or two lakes, own water against `near_lake`, `near`, `curse` on the laying raid only, `moved`; the main entry holds the two new fields, `monster_own_water`'s message and the reader case `n7-moved-2`.

**Unit vectors.** Kind ids for rank lists (all 0; one rank; equal ranks; a rank below an old kind's). H_k(r) with biome rows only, shore only, both, at the `habitat_min` edge (H = min − 1, min). Lair ground: each of the four values on a hand grid of 16 × 16 with a lake, a fen patch, a peak and taken cells; each with an empty candidate set (falls back); ties on (y, x). `near_lake` at distance c, c + 1, at the map edge, with a river cell (not a lake) and an ocean cell (not a lake). Hunt outcomes for a `hero_only` kind: slain unled (maimed), slain led (88), driven off (no `maimed`), failed. Roam: no target; one target; three targets with weights 1, 10⁶ and 2 × 10⁶ (capped); a target with an open lair (excluded); hops 0 and h + 1 (excluded); a monster that holds a settlement (never moves). Wasting: an entry laid, replaced by a later raid, dropped at until = Y, two monsters on one region capped at `curse_max_permille`, g at the floor of 500, a quiet step using its first year. Floor: before the year (nothing), at the year with a hydra region (hydra), with no fen (serpent), with a floor kind already dead (nothing), with the world cap full (waits), in Q4 with no quiet event left (waits).

**Hand fixtures** (`worldgen/tests/data/named-monsters/`, a data root of its own: `geo-small` plus the four kinds with rates raised so that each rule fires in a 2,000-year history; and H33 `h33-v24.toml`, a hand-made history for the report with a moved griffin, a maimed hydra, a wasting and a floor appearance).

**Timeline and index tests** (in the first entry): T-5, `monster_at` and the artifact reads at the year before, of and after a move; a lair of ending 10 in `SiteIndex`, `MarkerIndex` and the browser block.

### 20.4 Golden files

- New `worldgen/tests/golden/p6-09a-history.txt`, from the replay with `use_061()`: the fields and checks, the unit vectors, the fixture-root histories of `named-monsters` (table hashes, both history reports), H33's report at both levels, the reader cases, and for shipped seeds 0 to 4 at 512 and 0, 1, 7 and 42 at 1024 the hash of **every history table** and of both history reports with their `[stats]` lines.
- New `p6-09a-identity.txt` (16).
- Every other golden by 20.2.

### 20.5 Work split

Engineer: sections 4 to 14 and the kinds-off assembly helper's engine side (none: it is test code). Test writer: steps 2, 4, 6 to 9 and 11, the new entries. Validation: steps 1, 5 and 10, the sweeps of 19, the hash cases. Viewer engineer: section 15. World critic: reads sixteen worlds at both report levels for the four kinds (do they read as different creatures; are wastings and moves told well; do old and new kinds crowd one region) and the map images of the lairs.

### 20.6 As built: the deviation from 20.2

The detail and the per-file line counts are in `docs/reviews/p6-09a-tests-notes.md` sections 10 to 13.

1. **Older suites run their shipped-world cases on the control root (L-A42).** By I-2 the control root gives the 0.60.0 world, so a golden of an earlier stage that names a shipped world stays valid on that root and keeps testing the earlier rule exactly. This replaces "re-record or retire" of steps 7 and 8 wherever it applies, for history suites and derivation suites alike. In the tests `chrono_test::shipped()` and `p603api::shipped()` are the control root; **`shipped_061()` is the real `game/data`**, used by this stage's own suites and by the refusals entry. The conditions of the ruling, as met:
   - (a) one helper assembles the control root from `game/data` (`worldgen/tests/p6_09a_control_root.hpp`, loaded once by `p6_09a_control_content.hpp`); every suite uses it, and the CLI tests through `--data` (`clitest::control_data()`);
   - (b) in those goldens only V and F lines were re-recorded, by L-M1 extended (L-A1), each from its Python reference and never from the C++ engine;
   - (c) the real 0.61.0 worlds are covered by `p6-09a-history.txt`, by the replay gate, and for each derivation stage by its Python reference's `check-world` and the world report passing on the kept 0.61.0 worlds; that result is recorded in the validation review.
2. **No line was retired.** `RETIRED_AT_061` (L-A7) is not used: the world cases of the P3-04 to P3-06 goldens take geography only as input and reproduce on the control root with only catalogue lines differing.
3. **Earlier stages' derivation property suites run on control-root worlds only (L-A46).** They no longer see a real 0.61.0 world; condition (c) and the report pass over the 200 final worlds stand in for it.
4. **The substituted `constant` lines (L-A43).** For each of the eleven goldens whose constant lines had been changed by substitution, the reference's `golden` was run against the file. Empty diff: `p6-04a-prizes`, `p6-06a-ferries`, `p6-07a-rock`, `p6-08a-creatures`, `p6-08c-plans`, `p6-08d-sky`, `p6-09-structures`, `p6-09d-holds`. Constant lines equal but world cases not reproducible (their inputs are worlds of older versions): `p6-07-hooks`, `p6-07b-floor`, `p6-02-roads`.
5. **Pins (L-A49).** Lines 528 and 542 of `cli_history_settings_test.cpp` build on the content hashes of `p3-01-data.txt` and belong to step 10 with the other pins. Every pin moves with each change of a shipped value; the recorded pins are in the validation review.
6. **Step 9 (L-A47).** The identity tests drop the six lines of I-2 and I-3 and the report hashes through one helper (`p6_09a_identity.hpp`); the identity goldens are untouched. The hand scenes of `history_monsters_render_test.cpp` and `history_monsters_p503a_test.cpp` now end the old lair at an overrun, as N5 and N6 need (L-A48).
7. **A witness was lost.** The refusals entry asked seed 104 at 1024 for a hoard lost on one cell with a later evil artifact (the shape of 13.1's marks fault). After the critic round the seed 104 world no longer holds it, and none of the 200 final worlds does: every open lost holding is alone on its event and cell. The count is a message, not a failure; the readers' acceptance of the world stays a hard check, and the rule is held by the hand grid `relic-hoard`. The seed 111 case passes at the final values.
8. **The replay gate** (20.1 item 3) as run at the final values: 0 differences on the 53 kept worlds at 1024 and on the twelve world cases of `p6-09a-history.txt` (shipped seeds 0 to 4 at 512; 0, 1, 7 and 42 at 1024; `named-monsters` 0 to 2 at 512). This is fewer 512 worlds than item 3 names; whether the gate was also run at item 3's counts is for the validation review to state.
9. **Not run by the test writer:** the other presets and the slow suites (L-A9: once on `linux-gcc-release` before the merge). See the validation review.

## 21. Cross-compiler hash cases

After the calibration validation reports, for the 23 cases, which hold: each new kind, a 149, a `maimed` 51, a 48 with `curse`, a floor appearance. A case is added, **`p6-named-1024`**, a default seed from the sweep whose world holds all four kinds, a move, a maiming and a wasting; when no one seed of the 200 holds all, the seed holding the most, and the missing witnesses are named in the validation review. As built, **no default world of the 200 holds all four kinds with a move, a maiming and a wasting** (15 hold all four kinds); the candidates are in the calibration review, and the seed chosen and its missing witnesses are in the validation review. 24 cases. All 23 existing cases with a history are re-recorded (20.2 step 10); `p5-monsters-high-1024` is the high-pressure case for the new kinds too.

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
- **Q-P6-09a-8 Fewer holds lost to the deep (decided by Paul, 2026-12-26: accepted as recommended; nothing is changed, P6-10 measures again).** With the new monsters fewer dwarf holds fall to a deep horror: 88 over the 200 worlds before this stage, 70 now, and the worlds that have one fall from 48 to 35. No rule of the new kinds does it directly: the dwarves end up holding somewhat fewer regions, so they open fewer mines and wake the deep less often, and a good part of the difference is the spread between samples (19.2). A lost hold is the darkest ruin the generator makes and the seat of a great dungeon. *The lead's recommendation:* accept, and measure again at the phase close over more seeds (L-A56, L-A64).

Also put to Paul, with no decision asked: the three seeds that held three kinds before the critic round (69, 129, 195; one, seed 129, at the final values), under L-A30.

## 26. Left for P6-10

Items 1 to 9 are r1's (some are "or later"); items 10 onward are what the reviews and rulings of this stage sent to the phase close.

1. A lair's structure does not follow its occupant: an eyrie, a hag's hut and a serpent's shore cave are all stored as a cavern lair (P6-09 4.3). Kits by occupant kind, and `digs` for none of the four, are for P6-10 with the critic's other structure notes.
2. A wild lair has no map glyph (open since P6-04a); with thirteen kinds it is more wanted.
3. A wasting leaves no land mark and no mood. A corrupted or sickened ground around a hag's wood would be a new mark source (P6-08e's organic edges are the place for it).
4. No quest template is specific to a new kind (the hydra nobody could slay, the griffin's hoard, the lifted wasting); the generic lair, raid and hoard templates fire. P6-10 takes hooks for hostile creatures and monsters together (P6-08a Q-P6-08a-4).
5. `temper` for named monsters (Q-P6-09a-4).
6. A per-rule exclusion of kinds for sent monsters and den tenants (24 item 4), if the reports ask for it.
7. Reader checks for what is not stored (`hero_only`, `prey`, lair ground) would need columns on `monster_kind`; left as property-test invariants.
8. The 2048 scaling of the new kinds (caps do not scale with area: `max_alive` is per world) is reported, not tuned.
9. Stale references listed in 20.2 step 7 stay stale where their lines were retired. As built none was retired (20.6); the world cases of `p6-07-hooks`, `p6-07b-floor` and `p6-02-roads` still cannot be reproduced from their references.

**Reader checks and code (audit advisories A2 to A10; L-A35, L-A70).**

10. A2: no reader checks the meta key `monsters.new_kinds`. The digest reader should require ascending ids within 1 to the number of `monster_kind` rows.
11. A3: N7 accepts a stored 0 for `floor`, `curse`, `maimed` and `moved` (L-A25), so "stored only where it applies" is not enforced by a reader; the digest reader could refuse a stored 0.
12. L-A63 and A8: N4 should demand `moved` = 1 on the 51 that causes a `monster_moved`, and a 51 with `moved` = 1 should have its 149. The references' row checks and the C++ property scan already hold both.
13. A8: no reader refuses a `curse` row on a raid made while that monster's earlier wasting still lay on the region.
14. A4: the roam key (monster, year) is unique only while the hunts are the one writer of kind 51; a comment at `roam` or a per-monster `roamed_year` guard.
15. A5: `taken_cells` is a second copy of the "taken" set inside `wild_cell`; `wild_cell` should call it.
16. A6: done in this revision (section 18's sentence on the weight sum).
17. A7: `creature_kin_from` accepts a `creatures.kin` text that names one creature twice; CP0 should refuse it as the data check does.
18. A9: `moved` and the move come from two calls of `roam_targets`; compute the targets once and pass them, or throw when they differ.
19. A10: a bridge on a lane or an arc stops generation (13.1). Whether the per-step samples of a lane equal the samples of the stored polyline at every vertex was not traced; every sweep must show no such stop.
20. L-A36: an **open-water** sample (lake or sea, not river) on a stored lane or arc is untested by the writer and by the references.

**Viewer (L-A45, L-A51, L-A52, L-A71).**

21. Whether the browser's event detail should hide a 0 of a rarely written value (`floor`, `curse`, `maimed`, `moved`, and `landing` and `gate` before them).
22. `--expect-dark-place` (CR6) is passed to no check world.
23. No doctest covers `former_lair_text` and `monster_block`; the headless checks N0 and N1 compare them with texts built from the tables.
24. A Monsters tab and monsters in the search, if wanted (with item 2's glyph).
25. No check world holds the `guild_barred` hook; a witness is owed (23 of 420 seeds at 512 have it).
26. T172's allowance of 5 per mille of rock pieces with a capped tint: the 3D track decides whether the bound or the tint rule is right.

**The worlds (the critic's findings; L-A57, L-A65, L-A67).**

27. F7 and R2: a lair whose monster died without a hoard is an empty dungeon (no inhabitant, goal or prize), and a living serpent that never raids has a name and nothing to win or learn. With the tenants and prizes decided for empty fallen holds (Q-P6-09d-6): a modest prize, capped per world; the sleep and waking lines of a monster that never raided could leave the summary levels.
28. F8: lairs stack on one cell (a closed eyrie frees the region's highest cell and the next monster takes it under a new name): one place with two tenants, or two sites.
29. F9 and R4: the floor is always a hydra and always appears just after year E × `floor_after_permille` div 1000 (the critic saw years 4800 to 4824 in thirteen floor worlds). A year drawn over some centuries, or a rank that turns by seed, would hide it; either needs history bytes.
30. F10: a hydra that overruns a hamlet keeps a fen name ("The Mire of …") on ground that is not fen.
31. F13 and L-A65: bare human roots read as English words on a griffin ("Brick", "Dont", "Tint") and a hag ("Cold the Crone"). They come from the human culture's syllables, older than this stage; with the name tables.
32. R6, the text pass: "its" for a hag; an order named "the Wardens of the Slain Wyrm" after a hag's slaying.
33. F15: the summary report shows none of the three new behaviours (saliences 35, 15 and 30 under the thresholds); nothing is lost for a careful reader, noted for the report pass.

**To measure again at the phase close.**

34. NM4's floor (seed 129 holds three kinds; L-A30), after P6-09b and P6-09c have added to those worlds. The critic's measure for it: a living named monster or an open lair at the present for seed 129, hooks and ruins for seed 69.
35. Mines, deep wakings and holds lost to the deep, over more seeds (400 worlds halve the error).
36. G-8 for the deep kinds: re-measure the shares of deep wakings against the draw weights over a larger sample (L-A73).
37. The rows of 19 that were not run again after the critic round: the RH rows, the samples of G-16 other than the 200, the cost.
38. P6-08 section 24 invariant 4: its wording exempts quay leads from "built" but not their bridges (part kind 6, use 4), which lie outside the build ring with the lead; the reference exempts them since L-A75, and the P6-08 spec text is amended at the phase close. The world file's size (19.4): the median grew by 22.5 KB against a bound of 16 KB (L-A76), reported.

## Revision notes

- r1: first version.
- r2, as built: the change list at the head of this file. Sources: the lead's rulings L-A1 to L-A72, the calibration review with its two appendices, implementation notes sections 9 and 10, tests notes sections 11 to 13, viewer notes sections 8 and 9, the determinism audit and re-audit, the world critic's review and re-read. Section 24's points are answered by L-A1 to L-A10 and are left as written.
