# P6-09c Outlaw camps

Status: **r1, 2026-12-24, for approval.** Not built. Written on `main` at generator 0.60.0, schema 35, for a stage that builds after P6-09a, P6-09b and P6-08e. Every number that depends on those three stages is an assumption, listed in 1.2 and marked **(A-n)** where used; the lead fixes them when the spec is approved.

A derivation stage of phase P6 (design 5 "Outlaws" and "What stays cleared", design 12 "Wildlife and encounters", design 13 stage list; proposals entry "Design doc at e9fe6e9a: outlaw camps as a P6 stage" of 2026-12-23; Paul's Q-P6-09d-6). **No history byte changes.** No row of any table that exists at the baseline changes except `meta` and the four hooks tables, which gain rows of two new templates after every baseline row.

Read: P6-04 r4 (2, 6, 8, 12 to 14), P6-04a r2 (8.4, 12), P6-07 r3 (2, 5 to 9, 12), P6-07b r4, P6-08a r4 (1.1, 2, 5, 6, 12a, 13 to 16), P6-09 r3 (3, 4, 17), P6-09d r5 (Q-P6-09d-6), P5-06 (figures), FA-02, FA-03a, FA-04, the event catalogue `worldgen/src/history/event_catalogue.cpp` (kind numbers, roles and values below were checked against it at 0.60.0).

## 0. Contents

Part 1 rules (1 to 9), Part 2 data (10, 11), Part 3 schema, readers and checks (12 to 17), Part 4 report, drawing, viewer (18 to 20), Part 5 invariants, targets, tests (21 to 25), Part 6 readings, proposals, questions, points for the lead (26 to 30).

# Part 1. Rules

## 1. Purpose and scope

Hostile people on the roads and in the ruins come from the history of their region. This stage reads the finished history and writes one row per **camp**: where it stands, why it is there (a cause from a closed list), who the band is (people, realm of origin, the realm it is set against, a leader or faction of record where history names one), how strong it is as a class, and the events behind it. A camp can carry a quest hook and shows in the viewer. Two quest templates point at camps.

### 1.1 What a camp row holds, and what it does not (design of 2026-12-24)

| Stored | Not stored | Why |
| --- | --- | --- |
| place: region, cell, host site when it sits in a ruin, hold, mine or seat | tents, palisade, where each member stands | the runtime dresses the camp from `layout_seed` |
| cause, band kind, people, realm of origin, foe | a member list or a head count | lesser enemies are placed by the runtime and need not be the same in two playthroughs; the row gives a **strength class** only |
| leader of record (a living exile or Forsworn hero), faction of record (a guild, a cult, an order) | an invented chief with a name | history does not record the later lives of exiles and outlaws; an unnamed chief is the runtime's |
| the defining event and the events behind it | any state of play | a cleared camp stays cleared; "a different band much later" is a runtime chance and needs nothing in the world file |

The camp's chief (the leader of record, else the runtime's unnamed chief) is the **chief occupant** of the place in design 5's sense: once killed it never returns.

### 1.2 Assumptions about the three stages before this one

| # | Assumption | If wrong |
| --- | --- | --- |
| A-1 | P6-09a is generator 0.61.0, P6-09b 0.62.0, P6-08e 0.63.0. Baseline **0.63.0**; this stage **0.64.0** | baseline + one minor |
| A-2 | Baseline schema **37** (P6-09a 36, P6-09b 37, P6-08e none); this stage **38** | baseline + 1 |
| A-3 | Baseline world report format v21; this stage **v22**. History report format unchanged from the baseline | baseline + 1 |
| A-4 | Streams 185 `derive.camps.form` and 186 `derive.camps.place` | the next two free numbers |
| A-5 | Quest templates **27** and **28**, stage-only entity type **14** `camp`, marker glyph **38** `camp` | the next free of each |
| A-6 | Event kinds 1 to 148 keep their keys, roles and values. Kinds that P6-09a adds are not sources here | sources are found by key, so only a renamed key matters |
| A-7 | `LandMoodIndex::mood_at` and `CreatureIndex::of_site`, `occupant_of` keep their meaning after P6-08e and P6-09a | the rules of 6.1 are restated on the new API |
| A-8 | P6-09b's record is written by a stage of its own or inside `hooks`; camps never read it | see 3 and 30 |

### 1.3 Decisions

1. **A table of its own, `dungeon` and `derived_site` unchanged** (the decision of P6-08a 1.1, for the same reasons): `sites` writes `derived_site` and `dungeon` and its reader recomputes both; a second writer would move those rows, their checks and the identity goldens. A camp in a ruin, hold, mine or seat names the host site in `camp.site`; `CampIndex::occupant_of` gives the one answer to "who holds this place".
2. **No structure plan in this stage.** A camp at a host site uses that site's stored structure (P6-09) unchanged. A camp in the wild or in a cave has no stored plan; the runtime lays it out from `camp.layout_seed`. A stored plan for wild camps is a question for P6-10 (Q-P6-09c-6).
3. **Named outlaws always have a camp.** A living exile in the wilds and a Forsworn hero are somewhere; they skip the chance draw and the caps.
4. **Everyone else forms a band by chance**, less often in a quiet region (design: "a region long at peace under a strong realm has few").

### 1.4 Scope

| In P6-09c | Not here | Where |
| --- | --- | --- |
| tables `camp`, `camp_event`; stage `camps`; `CampIndex`; report block; glyph; templates T27, T28 | members, patrols on the roads, refill of a cleared camp | runtime |
| camps in empty ruins, holds, mines and seats where history gives a cause | a tenant for every empty fallen hold (Q-P6-09d-6) | P6-10, which may add camps of the reserved cause 12 |
| | a stored plan for wild and cave camps | P6-10 if Paul asks |
| | camps acting in history | never: history is final |

## 2. Terms and inputs

- N map size; cell (x, y), index i = y × N + x; cells are 16 m. `cheb`, `octile5`, `div`, `isqrt`, `checked_mul` as P6-04 2 and P6-08a 2. d²(p, q) in int64. E the history's end year from meta (P6-05 L-K3). age(x) = E − x.`year`.
- **Layers** read: `region`, `water`, `timber`, `rock_district`, `elevation` (only through `RockIndex`). **Never `walk_area`.**
- **Readers**, on the rows committed in the same run (P6-04 S-R9): the digest reader and `HistoryView` (events, participants, values, causes, civilizations, settlements, census, `region_control`, `region_border`, `pass`, figures, factions, `guild_kind`, relations, sites), `SiteIndex`, `RoadIndex`, `RockIndex`, `PlanIndex`, `LandMoodIndex`, `CreatureIndex`.
- **Kinds by key.** Every event kind is found by key through the compiled catalogue; numbers in brackets are for the reader. Roles and values by name; a missing value row reads 0 (P6-02 L-R8). "x naming y as role" means the first participant of x in that role by seq (`derive::first_in_role`).
- **Battle**, its **winner**, **loser** and dead D_b: P6-04 2 (kinds `battle` 22, `battle_at_pass` 23, `allied_battle` 71, `battle_led` 85).
- **Live** realm: `ended_year` NULL. **Alive** figure: `died` NULL. A settlement **stands** when `ruined_year` is NULL. cap(c): P6-07 2. **Holder at E** of region R: the `civ` of R's `region_control` row with `to_year` NULL; 0 none.
- **Race of a realm** c: `civilization.race`; 0 when c names no row.
- **Clear cell**: cheb ≥ `town_clear_cells` from the cell of every standing settlement and from its plan centre cell (P6-08a 2), **and** `PlanIndex::at_cell` gives no plan of a standing settlement there.
- **Rock cell**: P6-07a 2, read through `RockIndex`.
- **Road cell**: a cell of the chain of a `road` row of kind 1, 2 or 3 (road, pass road, trail) with `ended_year` NULL. **Any-road cell**: the same without the `ended_year` test, sea routes and ferry crossings left out.
- **Keyed draws** (P3-02 4.1): `draw(K, w0, a, b, k)`; `chance(d, f)` = (d mod 1000) < f on the whole unsigned 64-bit draw; `weighted(d, w)` over a list in stated order.
- **Scale** σ = max(1, N² div 1048576) (P6-08a 6.5).

## 3. Place in the pipeline

- A pipeline stage **`camps`**, after `structures` and before `sky`: `… plans, moods, creatures, structures, camps, sky, hooks`. `hooks` stays last and now reads camps. `--until structures` writes no camp; `--until camps` writes camps and no sky or hooks. It runs only when `history`, `routes`, `sites`, `marks`, `rock`, `plans`, `moods` and `creatures` ran in the same run; a missing one is a fatal precondition. It does not read the structure tables; it sits after `structures` so that no structure byte can depend on it.
- **No cycle.** Camps read sites, creatures, moods, plans, roads and rock. Nothing but `hooks` reads camps. T27 and T28 are computed after P6-07's floor and after every earlier template, so no row of templates 1 to 26 moves.
- Code: `worldgen/src/derive/camps.cpp` (sources, order, caps, the floor), `camps_place.cpp` (6), `camp_checks.cpp` (15), `camps_internal.hpp`; public `worldgen/derive/camps.hpp`, `worldgen/stages/camps.hpp`; reader `worldgen/inspect/camp_index.hpp`; report `src/inspect/camps_report.cpp`; drawing `src/inspect/camps_draw.cpp`; the two templates in `hooks_templates.cpp`. Tuning: kind `derive`, id **`camps`**, `game/data/derive/camps.toml` (10). The lint's `DERIVE_DIRS` gains the stage header.
- One thread. It writes `camp`, `camp_event`, its `meta.stages` entry and its meta keys (13.3).

## 4. Causes

A **candidate** is (cause, event, subject, region R, anchor cell A, own site O, people, strength). `event` is the **defining event** x (never 0). (cause, event, subject) is unique. A candidate whose R is 0, or whose anchor region does not exist, is dropped and counted in `camps.skipped`.

### 4.1 The closed list

`cause` codes 1 to 11. Code 12 `squatters` is reserved for P6-10 (Q-P6-09d-6) and never written here. Age limits are tuning fields (10); "age" is age(x).

| # | Cause word | Band word | Source rows, ascending id | Condition | Age limit |
| --- | --- | --- | --- | --- | --- |
| 1 | `deserters` | deserters | events x of kind `peace` (27) or `war_won` (34); W = `winner`, L = `loser` | the war row w and the last lost battle b* exist (4.2) | `war_years` |
| 2 | `survivors` | survivors of a sack | events x of kind `sacked` (25); u = x.`settlement` | u is ruined at E with `ruin_event` = x; value `survivors` ≥ `sack_min_survivors` | `sack_years` |
| 3 | `remnant` | remnant of a fallen realm | civilizations c with `ended_year` not NULL whose `ending_event` x is of kind `civ_conquered` (30) | none | `remnant_years` |
| 4 | `exiles` | an exile's following | events x of kind `exiled` (82) with no `host` participant; f = `figure` | f alive with `status` 2; f has no candidate of cause 5; x is f's latest 82 | none (f lives) |
| 5 | `forsworn` | a Forsworn hero's outlaws | figures f of `role` 4, `status` 2, alive, with at least one `bearer_corrupted` (118) naming f as `figure`; x = the latest such 118 | a region as P6-07 T5 exists (4.3) | none |
| 6 | `guild` | men of a guild driven out | events x of kind `guild_driven_out` (134); r = `civilization`, g = `guild` | r live; no `chapter_opened` (133) with `guild` g and `civilization` r and year > x.`year` (the test of P6-07 T15); an anchor town exists (4.3) | `guild_years` |
| 7 | `cult` | cult exiles | (a) events x of kind `cult_uncovered` (131) with value `refuge` 0; (b) events x of kind `cult_suppressed` (108) with value `hidden` 0 and no `sanctum` participant; f = `faction` | none | `cult_years` |
| 8 | `expelled` | the dispossessed | events x of kind `people_expelled` (62); u = `settlement`, r = `civilization`, p = `race` | value `people` ≥ `expel_min_people` | `expel_years` |
| 9 | `raiders` | raiders | `relation` rows w of kind `war` with `a_type` = `b_type` = 3 and `until` NULL, in table order; for each, both orders (n, h) of its two realms; x = w.`since_event` | n and h live; a raid border exists (4.4) | none (the war is open) |
| 10 | `knights` | masterless knights | factions o of `kind` 3 with `ending` 3 (disbanded); x = o.`ending_event`; L = L(o), the last seat (P6-07 2) | L ≠ 0 | `order_years` |
| 11 | `landless` | landless men | events x of kind `famine` (11) or `plague_outbreak` (37); u = x.`settlement` | u stands; value `dead` ≥ `hardship_min_dead` | `hardship_years` |

Design 5's list is deserters and survivors of a lost war (1, 2), exiles (4, 5), the remnant of a guild driven out (6), cult exiles (7) and raiders from a hostile neighbour (9). Causes 3, 8, 10 and 11 are additions of the same kind ("and the like" in the brief); 27 lists them for the design conversation.

### 4.2 The war of cause 1

For x with winner W and loser L: the **war row** w is the first `relation` row in table order of kind `war`, types 3 and 3, whose two realms are {W, L} in either order and whose `until_event` is x.id. None: dropped, `camps.no_war` +1. The **last lost battle** b* is the battle of largest id with w.`since_event` < id < x.id, `loser` L and `winner` W. None: no candidate (a war with no lost field leaves no deserters; not counted).

### 4.3 Region, anchor, own site, people and strength

`civ` is the band's realm of origin (it may have ended), `foe` the realm it is set against, 0 none. [t] is 1 when t holds. S2(v, a, b) = 1 + [v ≥ a] + [v ≥ b].

| # | `subject` | R | A | Own site O | `race`, `civ`, `foe` | `leader`, `faction` | `strength` |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | 0 | b*.`region` | the cell of `SiteIndex::battlefield_of(b*)` | 0 | race of L, L, W | 0, 0 | S2(D_b of b*, `strong_dead`, `host_dead`) |
| 2 | 0 | u.`region` | u's cell | u's ruin place (below) | race of `defender`, `defender`, `attacker` | 0, 0 | S2(`survivors`, `strong_people`, `host_people`) |
| 3 | c | k.`region`, k = c.`capital`; when k = 0: x.`region` | k's cell; when k = 0: R's seed cell | k's ruin place when k is ruined | race of c, c, x's `conqueror` | 0, 0 | 2 + [k ≠ 0 and k.`kind` ≥ 4] |
| 4 | f | x.`region` | R's seed cell | 0 | f.`race`, f.`civ`, x's `civilization` | f, 0 | 1 + [value `driven` = 1] |
| 5 | f | the `region` of the latest event (largest id) with a participant (6, f) and `region` ≠ 0; none: no candidate | R's seed cell | 0 | f.`race`, f.`civ`, f.`civ` | f, 0 | 2 |
| 6 | g | t.`region`, t = x's first `settlement` participant, else cap(r); neither: no candidate | t's cell | t's ruin place when t is ruined | race of g.`civ`, g.`civ`, r | 0, g | 1 + [value `chapters` ≥ 3] |
| 7 | f | x.`region` | (a) the cell of x.`settlement`; (b) R's seed cell | 0 | race of f.`civ`, f.`civ`, x's `civilization` | 0, f | (a) 1, (b) 2 |
| 8 | p | x.`region` | u's cell | 0 | p, 0, r | 0, 0 | S2(`people`, `strong_people`, `host_people`) |
| 9 | n | the victim's region of the raid border (4.4) | (4.4) | 0 | race of n, n, h | 0, 0 | 2 |
| 10 | o | L.`region` | L's cell | L | race of o.`civ`, o.`civ`, 0 | 0, o | 2 |
| 11 | 0 | u.`region` | u's cell | 0 | race of u.`owner_civ`, u.`owner_civ`, 0 | 0, 0 | 1 |

The **ruin place** of a ruined settlement s: the kind-1 `site` of smallest id with `settlement` = s when one exists (the lair is the ruin's dungeon, P6-04 8.1), else s's kind-15 `derived_site`.

`band` (the runtime's key for its lists of members) is fixed by the cause: 1 soldiers (causes 1, 3, 9, 10), 2 brigands (2, 8, 11), 3 a figure's following (4, 5), 4 guild men (6), 5 cultists (7).

### 4.4 The raid border of cause 9

For raider n and victim h: over the `region_border` rows (a, b) where one region is held at E by h (call it R) and the other by n (R'), and (`pass_id` ≠ 0 or `walk_pairs` > 0), take the row minimising (−[`pass_id` ≠ 0], −`walk_pairs`, R, R'). None: no candidate. A = (`low_x`, `low_y`) of that row. The camp stands in R, the victim's land.

### 4.5 The events behind a camp (`camp_event`)

For each camp, rows (camp, seq, event, link) with seq 1, 2, …; an event appears once, at its first place in this order:

| `link` | Name | Events |
| --- | --- | --- |
| 1 | cause | the defining event x |
| 2 | behind | the causes of x in `event_cause`, ascending id, the first `behind_max` (3). A reader that wants the war looks for the `war_declared` among them, not the first |
| 3 | field | cause 1: b*; cause 9: the latest battle (largest id) whose winner and loser are {n, h} with id > w.`since_event`, when one exists |
| 4 | war | cause 1: w.`since_event`; cause 2: the smallest cause of x of kind `war_declared` when x cites one |
| 5 | rise | causes 4 and 5: f.`start_event` when ≠ 0; cause 3: c.`founding_event`; causes 6, 7, 10: the faction's `founding_event` |

## 5. Which candidates become camps

### 5.1 Quiet regions

Region R is **quiet** when (a) its `region_control` row with `to_year` NULL names a live realm and has `from_year` ≤ E − `peace_years`, and (b) no event of kind 22, 23, 71, 85, `siege` (24), `sacked` (25), `settlement_captured` (26), `monster_raid` (48) or `settlement_overrun` (49) has `region` = R and `year` > E − `peace_years`. A region with no holder is never quiet.

### 5.2 Caps

- World: `world_max` × σ camps.
- Per cause: `cause_max` × σ.
- Per region: `quiet_max` in a quiet region, else `region_max`.
- One camp per (cause, event, subject) and one per leader.

Camps of causes 4 and 5 are never refused by a cap, and they count toward the caps for the others.

### 5.3 The regular pass (streams K_F and K_P)

All candidates of 4, sorted ascending by the total key (c ∉ {4, 5}, −x.`year`, −x.id, cause, subject): named outlaws first, then the newest matter first. For each candidate q in that order:

1. q of cause 4 or 5: go to step 4.
2. A cap of 5.2 is full: `camps.capped` +1; q stays a floor candidate. Next q.
3. f = `fill_<cause word>`; in a quiet region f = (f × `quiet_permille`) div 1000. If not `chance(draw(K_F, cause, x.id, subject, 0), f)`: `camps.unformed` +1; q stays a floor candidate. Next q.
4. Place q (6). No place: `camps.unplaced` +1 (not a floor candidate). Else a camp row with `floor` 0.

Ids are 1, 2, … in the order camps are placed, the floor's after the regular ones.

## 6. Where a camp stands

### 6.1 Hard rules (never relaxed, also in the floor)

A camp cell c:

1. lies in R (`region`(c) = R ≥ 1) and is dry (`water`(c) = 0);
2. is a **clear** cell (2): never inside a living settlement's plan, never within `town_clear_cells` of one;
3. is not a C1 core cell of a land mood holding at E (`mood_at(c, E).core` false: no camp on blighted waste);
4. lies at cheb ≥ `lair_clear_cells` from the cell of every `site` of kind 1 whose `dungeon` row has `inhabitant_type` 1, 2 or 3.

A **free site** s for a camp in R is a site with s.`region` = R whose cell meets rules 1 to 4, that no earlier camp names, with `CreatureIndex::of_site(s)` null, with `settlement` 0 or ruined, and that is one of:

| `place` | Word | Site | Further condition |
| --- | --- | --- | --- |
| 1 | ruin | `derived_site` kind 15 with no `dungeon` row | its settlement has no kind-1 site |
| 2 | hold | a site with a `dungeon` row of `origin` 3 (a fallen town, city or fortress; kind 15, or kind 1 with `settlement` > 0) | `inhabitant_type` 0 |
| 3 | mine | `site` kind 3 with a `dungeon` row of `origin` 2 | `inhabitant_type` 0; `ended_year` not NULL or `settlement` 0 or ruined |
| 4 | seat | `site` kind 9 (order seat) with `ended_year` not NULL and `ending` ≠ 9 (taken), or `site` kind 2 (outpost) with `ended_year` not NULL | none |

So a camp never takes a dungeon held by a named monster, a horror awake or sealed, a cult or the restless dead (types 1 to 5), nor one guarded by beasts or a drawn kind (6, 7), nor a site with a creature of place. Tombs, barrows, temples, sanctums, shrines, towers, dens, wild lairs, battlefields, graves, harbours and guild houses are never camp sites. A hold with a prize may be taken: the band then sits on it (Q-P6-09c-3).

### 6.2 The wild search

**Taken** holds the cell of every site of `SiteIndex`, every settlement, every `creature_place` and every earlier camp. **Wild candidates** at radius r: the cells c with cheb(c, A) ≤ r, in ascending index, meeting 6.1, not taken, not an any-road cell, and with `PlanIndex::at_cell(c)` empty (no plan at all, so not inside a ruin's outline either). D(c) = `octile5`(c − A).

- **Level 0.** r = `near_max_cells`; also 5 × `near_min_cells` ≤ D(c) ≤ 5 r, and cheb ≥ `camp_gap_cells` from every earlier camp. With W = 5 r + 1: w(c) = (W − D(c)) × f(c), and the cell is `weighted(draw(K_P, cause, x.id, subject, 0), [w(c)])`. f(c) is the largest that applies of: `pass_permille` when cheb ≤ `pass_near_cells` from the col (`col_x`, `col_y`) of some `pass` row; `road_permille` when cheb ≤ `road_near_cells` from a road cell; `rock_permille` when c is a rock cell; `cover_permille` when `timber`(c) ≥ `timber_min`; else 1000.
- **Level 1.** r' = `near_max_cells` × `fallback_factor`, no lower bound on D, W' = 5 r' + 1, the same f and gap, the draw `draw(K_P, cause, x.id, subject, 1)`.
- **Level 2.** No draw, no gap rule: over the cells of R's bounds that meet 6.1, are not taken, not any-road cells and under no plan, the smallest (D(c), index).

`place` is 6 (cave) when the chosen cell is a rock cell, else 5 (wild). Bound of the weights: r' ≤ 256 × 4, W' ≤ 5121, f ≤ 20000, at most 2049² cells: Σ w < 4.4 × 10^14 < 2^63; sums are overflow-checked all the same.

### 6.3 The order of trial

**Nearest free site**: among the free sites with cheb(site cell, A) ≤ `site_reach_cells`, the one minimising (d²(site cell, A), id).

| Causes | Order (the first that gives a place) | `level` |
| --- | --- | --- |
| 2, 3, 4, 5, 6, 7, 8, 10 (in the ruins) | O when it is a free site; the nearest free site; wild level 0; level 1; level 2 | 0, 0, 0, 1, 2 |
| 1, 9, 11 (on the roads) | wild level 0; level 1; the nearest free site; level 2 | 0, 1, 1, 2 |

A camp at a site takes the site's (`region`, `x`, `y`), `site` = its id and `place` 1 to 4. A wild camp has `site` 0. `camps.relaxed` counts camps with `level` ≥ 1.

## 7. The floor ("no boring worlds", no draw)

When `floor` is 1: after the regular pass the world needs at least `floor_camps` (4) camps of at least `floor_causes` (2) distinct causes. While either is short, the floor takes the first offer of the first step that has one; "preferred" means: while causes are short, an offer whose cause has no camp comes first.

1. **Unformed and capped** (`floor` 1): the floor candidates of 5.3, in 5.3's order, preferred first. Caps are ignored.
2. **Old matters** (`floor` 2): the sources of causes 1, 2, 3, 6, 7, 8, 10 and 11 computed again with no age limit and with the three thresholds (`sack_min_survivors`, `expel_min_people`, `hardship_min_dead`) at 0, less every candidate already tried; order (preferred, −x.`year`, −x.id, cause, subject). `strength` 1: the band is what is left of them.
3. **Landless men** (`floor` 3, cause 11): the standing settlements u in order (−`population`, id) with no camp of cause 11 on the same event; x = the event of largest id with `event.settlement` = u of kind 11, 37 or `monster_raid` (48), else u.`founding_event`; R, A and people as cause 11.

A floor camp is placed by 6.3 with **no draw**: at wild level 0 and 1 the cell maximising (w(c), −index) in place of the weighted pick. An offer with no place is passed over. The loop ends when both needs are met or no step offers anything. Meta: `camps.floor_added`, `camps.floor_short_camps`, `camps.floor_short_causes` (0 when met).

Guarantee: step 3 offers one camp for every standing settlement with a legal cell in its region, so a world with four standing settlements meets the count. The second cause comes from steps 1 and 2; it can fail only in a world whose whole history holds no source of causes 1 to 10 at any age, which the sweep reports by seed (22).

## 8. Row values

`camp`: `id`; `cause` 1 to 11; `band` 1 to 5 (4.3); `strength` 1 band, 2 company, 3 host; `place` 1 to 6; `site`; `region`, `x`, `y`; `race`, `civ`, `foe`, `leader`, `faction` (0 none); `since_year` = x.`year`; `event` = x; `subject`; `level` 0 to 2; `floor` 0 to 3; `layout_seed` = `as_i64(draw(K_L, 1, id, 0, 0))` on stream 164 `derive.sites.layout` (P6-04 4 uses w0 = 0 for sites; w0 = 1 is a new key space, no new stream).

## 9. For the runtime, P6-10 and the 3D track (told, not specified)

- The band is hostile to travellers and to `foe`'s people first. Its members come from the runtime's list for (`band`, `race`); their number follows `strength`. The chief is `leader` when ≠ 0.
- A camp at a host site with a structure: the chief sits in the structure's inhabitant room (role 7) when it has one, else its largest hall, else the entry room. This stage stores no room; P6-10 may (30).
- P6-10 (Q-P6-09d-6): an empty fallen hold with no camp may get a tenant band as a `camp` row of cause 12 with `floor` 0 and a defining event of the hold's fall. That needs a bump only for the new code.
- A camp shows from `since_year`; it describes the land at E.

# Part 2. Data

## 10. Tuning `derive.camps` (fixed id `camps`, `game/data/derive/camps.toml`)

Required where the kind `derive` is. Every field is a meta key `camps.<field>` and the reader takes the tuning from meta. `CampsTuning{}` equals the shipped file. All 48 fields are required, in this order. Shipped values are starting points for the calibration (22).

| Field | Type | Shipped | Meaning |
| --- | --- | --- | --- |
| `war_years`, `sack_years`, `remnant_years`, `guild_years`, `cult_years`, `expel_years`, `order_years`, `hardship_years` | int(0, 12000) | 60, 80, 150, 300, 200, 100, 100, 40 | age limits (4.1) |
| `sack_min_survivors`, `expel_min_people`, `hardship_min_dead` | int(0, 1000000) | 40, 40, 100 | thresholds (4.1) |
| `strong_dead`, `host_dead` | int(1, 1000000) | 400, 1500 | strength of cause 1 |
| `strong_people`, `host_people` | int(1, 1000000) | 300, 1000 | strength of causes 2 and 8 |
| `behind_max` | int(0, 8) | 3 | 4.5 |
| `fill_deserters`, `fill_survivors`, `fill_remnant`, `fill_guild`, `fill_cult`, `fill_expelled`, `fill_raiders`, `fill_knights`, `fill_landless` | int(0, 1000) | 500, 400, 700, 500, 500, 500, 600, 700, 150 | 5.3 |
| `quiet_permille` | int(0, 1000) | 250 | 5.3 |
| `peace_years` | int(1, 12000) | 300 | 5.1 |
| `region_max`, `quiet_max` | int(0, 16) | 3, 1 | 5.2 |
| `cause_max`, `world_max` | int(0, 1000) | 6, 24 | 5.2 |
| `town_clear_cells` | int(0, 256) | 16 | 2 |
| `lair_clear_cells` | int(0, 256) | 24 | 6.1 |
| `camp_gap_cells` | int(0, 1024) | 48 | 6.2 |
| `site_reach_cells` | int(0, 1024) | 96 | 6.3 (1.5 km) |
| `near_min_cells`, `near_max_cells` | int(0, 256) | 12, 96 | 6.2 |
| `fallback_factor` | int(1, 4) | 3 | 6.2 |
| `road_near_cells`, `pass_near_cells` | int(0, 64) | 3, 8 | 6.2 |
| `road_permille`, `pass_permille`, `rock_permille`, `cover_permille` | int(1000, 20000) | 4000, 6000, 2000, 1500 | 6.2 |
| `timber_min` | int(0, 65535) | 120 | 6.2, in the stored units of layer `timber` |
| `floor` | int(0, 1) | 1 | 7 |
| `floor_camps`, `floor_causes` | int(0, 64), int(0, 11) | 4, 2 | 7 |

Data check `camps_order` (messages prefixed `camps: `): `strong_dead` ≤ `host_dead`, `strong_people` ≤ `host_people`, `near_min_cells` ≤ `near_max_cells`, `quiet_max` ≤ `region_max`. No `std::clamp` anywhere (the MSVC rule). The file enters the content hash, so `p3-01-data.txt`, the pin in `history_alliances_data_test.cpp`, the three `*-worlds.txt` files and every test data root that carries the shipped derive tuning move with it.

## 11. Quest templates T27 and T28 (A-5)

In the `hooks` stage, computed after P6-07's floor and after every template below 27; not counted in the floor's n or K, in `hooks.floor_added`, `hooks.floor_short` or `hooks.variety_short`; a dropped row counts in `hooks.skipped` and a row past its cap in `hooks.capped` (the rule of P6-08a 12a.1). Rows sort by template first, so the new rows take the ids after every baseline row.

| # | key | class | form | target | params (seq: key, type) | shipped cap |
| --- | --- | --- | --- | --- | --- | --- |
| 27 | `outlaw_camp` | R (1) | clear | camp **14** | 1 cause 0; 2 strength 0; 3 leader 6; 4 faction 7; 5 site 9; 6 foe 3 | 6 |
| 28 | `band_plea` | T (2) | deliver | camp **14** | 1 cause 0; 2 foe 3; 3 site 9 | 3 |

**Type 14** `camp` (`camp.id`) is a new stage-only entity type beside 11 road, 12 chronicle and 13 creature place.

**T27 `outlaw_camp`** (design 5: "a camp can carry a quest hook"). Source: `camp` rows p, ascending id. Condition: not (p.`leader` ≠ 0 and (6, p.`leader`) is the giver or the target of a row of a template below 27): a Forsworn hero and an heir in exile already have their hooks (T5, T11, T17), and the runtime finds their camp through `CampIndex::of_leader`. Giver: N(p's cell, 0), the nearest standing town (P6-07 2), `fallback` 0; N = 0: dropped. Target (14, p.id). Place: p's site when p.`site` ≠ 0 (P6-07 5.3's site form), else p's (`region`, `x`, `y`) with `site` 0 and `settlement` 0. Event p.`event`; `year` its year. Params as named, from p's columns. Rank: (−`strength`, d²(giver, p), p.id). Left to the runtime: who in the town asks, the bounty, whether the band can be talked down.

**T28 `band_plea`** (the band's side: bring them home). Source: `camp` rows p of cause 2, 3 or 8, ascending id. Giver: the live realm k with `race` = p.`race`, k ≠ p.`foe`, cap(k) ≠ 0, minimising (d²(cap(k)'s cell, p's cell), k.id), as (3, k) with `fallback` 0; none: dropped. Target, place, event as T27. Rank: (−`strength`, p.id). Left to the runtime: the kin realm asks the player to find its scattered people and bring them in; a camp may carry both hooks, so the player may clear it or help it.

Data: `game/data/quest_hooks/outlaw_camp.toml` (`number` 27, `title` "An outlaw camp", `form` "clear", `cap` 6) and `band_plea.toml` (`number` 28, `title` "A scattered people", `form` "deliver", `cap` 3), in every data root that holds `quest_hooks/`. `floor_templates` stays int(0, 25). Neither template feeds back: T25's "not pointed at" and P6-07b's floor are computed before them.

# Part 3. Schema, readers and checks

## 12. Streams (A-4)

| # | Name | Key (w0, a, b, k) | Section |
| --- | --- | --- | --- |
| 185 | `derive.camps.form` (K_F) | (cause, event, subject, 0) | 5.3 |
| 186 | `derive.camps.place` (K_P) | (cause, event, subject, level 0 or 1) | 6.2 |
| 164 | `derive.sites.layout` (K_L), existing | (1, camp id, 0, 0) | 8 |

Appended to the registry. Keyed only; no earlier draw moves. The floor draws nothing.

## 13. Schema 38 (A-2)

### 13.1 DDL (hard rule 7)

Every table of the baseline unchanged. Two tables, created last, in this order:

```sql
CREATE TABLE camp (id INTEGER PRIMARY KEY, cause INTEGER NOT NULL, band INTEGER NOT NULL, strength INTEGER NOT NULL, place INTEGER NOT NULL, site INTEGER NOT NULL, region INTEGER NOT NULL, x INTEGER NOT NULL, y INTEGER NOT NULL, race INTEGER NOT NULL, civ INTEGER NOT NULL, foe INTEGER NOT NULL, leader INTEGER NOT NULL, faction INTEGER NOT NULL, since_year INTEGER NOT NULL, event INTEGER NOT NULL, subject INTEGER NOT NULL, level INTEGER NOT NULL, floor INTEGER NOT NULL, layout_seed INTEGER NOT NULL) STRICT
CREATE TABLE camp_event (camp INTEGER NOT NULL, seq INTEGER NOT NULL, event INTEGER NOT NULL, link INTEGER NOT NULL, PRIMARY KEY (camp, seq)) STRICT, WITHOUT ROWID
```

Rows: `camp` ascending id; `camp_event` ascending (`camp`, `seq`). Empty in a world without the stage. The empty world grows by two pages (measured at integration). `SCHEMA_VERSION`, `PRAGMA user_version`, `meta.schema_version` 38; readers refuse the baseline. `schema.md` gains the DDL, the codes and a changelog row.

### 13.2 Codes

`camp.cause` 1 to 11 (12 reserved); `band` 1 to 5; `strength` 1 to 3; `place` 1 ruin, 2 hold, 3 mine, 4 seat, 5 wild, 6 cave; `level` 0 to 2; `floor` 0 regular, 1 unformed, 2 old matter, 3 landless. `camp_event.link` 1 cause, 2 behind, 3 field, 4 war, 5 rise. `quest_hook.target_type` and `quest_template.target_type` may hold 14. No code of an existing column changes otherwise; the shared site kind space is untouched (next free still 17).

### 13.3 Meta keys

`camps.<field>` for the 48 fields of 10 and eleven counters: `camps.count`, `camps.candidates`, `camps.skipped`, `camps.no_war`, `camps.capped`, `camps.unformed`, `camps.unplaced`, `camps.relaxed`, `camps.floor_added`, `camps.floor_short_camps`, `camps.floor_short_causes` (**59 keys**), canonical decimal, in key order, in every world that ran `camps`. Missing or not canonical is `meta_value_invalid`. The hooks meta keys are unchanged (caps are data).

### 13.4 Identity: `hash --detail` lines that move

Against the baseline on the same seed: `file`, `schema`, `table meta`, the new `table camp` and `table camp_event`, and `table quest_template`, `table quest_template_param`, `table quest_hook`, `table quest_hook_param` (rows of T27 and T28 appended). **No other line moves**: every layer, every history table, `derived_site`, `dungeon`, `dungeon_prize`, `site_layout`, `land_mark`, `land_mood`, `creature_place`, the plan and structure tables, `chronicle`, the sky tables and P6-09b's record. Both history reports differ only in `generator_version`. The identity golden `worldgen/tests/golden/p6-09c-identity.txt` is recorded from the baseline and holds those lines; a row test compares the baseline's rows of the four hooks tables for templates below 27 with the new world's.

## 14. `CampIndex` (`worldgen/inspect/camp_index.hpp`)

```cpp
struct CampRow { std::int64_t id; int cause, band, strength, place; std::int64_t site, region; std::int32_t x, y;
                 std::int64_t race, civ, foe, leader, faction, since_year, event, subject; int level, floor;
                 std::int64_t layout_seed; };
struct CampEventRow { std::int64_t camp; int seq; std::int64_t event; int link; };
struct CampOccupant { int type; std::int64_t id; };   // 0 none; 1..7 the dungeon's inhabitant; 8 a creature place; 9 a camp
class CampIndex {
public:
    static db::Result<CampIndex> load(const db::WorldReader&, const history::LoadedHistory*, const SiteIndex*,
                                      const CreatureIndex*, const LandMoodIndex*, const RoadIndex*, const RockIndex*,
                                      const PlanIndex*);              // runs camp_tables_problem; a null index is loaded
    static CampIndex from_rows(std::vector<CampRow>, std::vector<CampEventRow>, std::int32_t n);   // test seam, rows in id order
    bool has_camps() const;
    const std::vector<CampRow>& rows() const;                          // ascending id
    const CampRow* row(std::int64_t id) const;
    const CampRow* of_site(std::int64_t site) const;                   // 0 or 1 per site
    const CampRow* of_leader(std::int64_t figure) const;
    std::vector<std::int64_t> at_cell(std::int32_t x, std::int32_t y) const;
    std::vector<std::int64_t> in_region(std::int64_t region) const;
    std::vector<std::int64_t> of_cause(int cause) const;
    std::vector<std::int64_t> shown(std::int64_t year) const;          // since_year <= year, ascending id
    std::vector<CampEventRow> events_of(std::int64_t camp) const;
    std::vector<std::int64_t> of_event(std::int64_t event) const;      // camps with a camp_event row of the event
    CampOccupant occupant_of(std::int64_t site, const SiteIndex&, const CreatureIndex&) const;  // camp, else creature, else dungeon
};
std::string_view camp_cause_word(int);     // 4.1's cause words
std::string_view camp_band_word(int);      // "soldiers", "brigands", "following", "guild men", "cultists"
std::string_view camp_strength_word(int);  // "band", "company", "host"
std::string_view camp_place_word(int);     // "ruin", "hold", "mine", "seat", "wild", "cave"
std::string camp_why_text(const CampIndex&, const SiteIndex&, const history::LoadedHistory&, const CampRow&);
```

Sorted vectors; no unordered container. `SiteIndex` and `CreatureIndex` are unchanged; no caller needs the table names.

**`camp_why_text`**: one line, ASCII, ending `.`, no entity tags, integers only; part of the report, CLI and viewer contract:

`<Subject> (<strength word>), <place phrase>, <cause phrase>[ (floor)].`

- **Subject**: `leader` ≠ 0: `<figure name> and <his following | outlaws>` (cause 4, 5); else the band word of 4.1 with its people: `<Race name> <band word>`; race 0: the band word alone. The first letter is upper-cased.
- **Place phrase**: place 1 to 4: `in the <ruins | fallen hold | abandoned mine | empty seat> of <settlement name>` when the site's `settlement` > 0, else `in an <…> in <region name at E>`; 5: `in the wilds of <region name at E>`; 6: `in a cave in <region name at E>`.
- **Cause phrase** by cause: 1 `after the war lost to <foe name> in <since_year>`; 2 `after the sack of <settlement name> in <since_year>`; 3 `after the fall of <civ name> in <since_year>`; 4 `cast out of <foe name> in <since_year>`; 5 `forsworn since <since_year>`; 6 `driven out of <foe name> in <since_year>`; 7 `put down by <foe name> in <since_year>`; 8 `expelled from <settlement name> in <since_year>`; 9 `raiding <foe name> since <since_year>`; 10 `masterless since <since_year>`; 11 `after the <famine | plague | raid | hard years> of <since_year>` (the word by the defining event's kind; `hard years` for a founding event). A realm that names no row prints `a lost realm`.

## 15. Reader checks (`camp_tables_problem`, `camp_checks.cpp`, prefix `camp: `)

In order; the first failure is returned; both readers (the digest reader's derived path and `CampIndex::load`) give the same first error.

| # | Check | Message |
| --- | --- | --- |
| CA0 | rows of the two tables only when `camps` ran; then `creatures` ran | `rows in a world without camps` |
| CA1 | `camp` ids 1, 2, … with no gap | `c<id> is out of place` |
| CA2 | codes in 13.2's ranges; `band` is the band of `cause`; `since_year` = the year of `event`; `event` exists; `layout_seed` as 8 | `c<id> has a bad value` |
| CA3 | (x, y) inside; `region` the layer there, ≥ 1; dry; a clear cell; not a blight core; rule 4 of 6.1 | `c<id> has a bad place` |
| CA4 | `place` 1 to 4: `site` is a free site of that class at the camp's cell (6.1, against the stored `dungeon` and `creature_place` rows); `place` 5, 6: `site` 0, no plan at the cell, not an any-road cell, and 6 exactly on a rock cell | `c<id> has a bad site` |
| CA5 | no two camps share a site, a cell, a leader or a (cause, event, subject) | `c<a> and c<b> are the same camp` (a the smaller) |
| CA6 | `race`, `civ`, `foe`, `leader`, `faction`, `strength`, `subject` as 4.3 for the cause and the defining event (floor 2: `strength` 1) | `c<id> does not fit e<event>` |
| CA7 | `camp_event`: ascending (`camp`, `seq`), seq 1 …, exactly the rows of 4.5 | `events disagree at c<camp>.<seq>` |
| CA8 | the camps are exactly those of 4 to 7 (sources, order, caps, draws, places, the floor) with the meta tuning | `camps disagree at c<id>` (or `at the end`) |
| CA9 | the eleven counters equal the recomputation | `meta: camps.<key> is <v> and does not fit the camps` |
| CA10 | camps ≥ `floor_camps` or `camps.floor_short_camps` > 0; distinct causes ≥ `floor_causes` or `camps.floor_short_causes` > 0 (run before CA8, through its own function `camp_floor_problem`) | `fewer than <n> camps` / `fewer than <n> causes` |

Hooks reader (P6-07 12, amended): H2 expects the two new templates; H4 resolves type 14 against `camp` and requires the hook's cell to be the camp's; H6: a T28 target is a camp of cause 2, 3 or 8; H8 recomputes T27 and T28 after the floor. `HookIndex::load` reads `camp` rows, not `CampIndex`.

## 16. Determinism notes (for the auditor)

- Integer arithmetic only; squares and weight products in `checked_mul`; no floating point, drawing included; no REAL column.
- Draws: K_F and K_P keyed by (cause, event id, subject id, level), all ids stored in the world; `layout_seed` keyed by camp id. `weighted` runs over cells in ascending index.
- Orders are total: sources in ascending id of their table (`relation` in table order, which is its primary key order); 5.3's key ends in (cause, subject); the floor's keys end in ids; sorts are `std::stable_sort` on those keys.
- Sequential effects (caps, the gap, taken cells, free sites) depend only on that order. The fill draw of a capped candidate is never made, and since draws are keyed that moves no other draw.
- Inputs are the rows committed in the same run, read through the readers. No unordered container, pointer value, clock or thread count. The lint rules `history-sequential-rng` and `history-local-chance` should cover `worldgen/src/derive/camps*.cpp` (the second does not cover `derive/` today, P6-08a audit A6; `chance` here is spec 2's formula).
- MSVC: explicit casts on every 64-bit narrowing; no `std::clamp`, no `std::getenv`.

# Part 4. Report, drawing, viewer

## 17. World report (A-3)

A block `[camps]` after `[structures]`, only in a world that ran the stage:

```
[camps]
camps = <n>
by_cause = <11 counts in code order, comma separated>
by_place = <6 counts>
by_strength = <3 counts>
leaders = <camps with a leader>, factions = <camps with a faction>
in_dungeons = <camps at a site with a dungeon row>
quiet = <camps in quiet regions> in <quiet regions> of <regions with a holder>
candidates = <n>, capped = <n>, unformed = <n>, unplaced = <n>, relaxed = <n>, skipped = <n>, no_war = <n>
floor = <added>, short <camps>/<causes>
```

`[quest_hooks]`: `templates` and `by_template` gain two fields. `report --camps` prints one `camp_why_text` line per camp, ascending id, prefixed `c<id> (<x>,<y>): `.

## 18. Drawing (`src/inspect/camps_draw.cpp`)

- **Glyph 38 `camp`** (A-5), `MarkerOptions::camps` (default true): a tent, the cells dy = −3: dx = 0; dy = −2: |dx| ≤ 1; dy = −1: |dx| ≤ 2; dy = 0: |dx| ≤ 3, less the door cell (0, 0); fill (175, 35, 45), a 1-cell outline (0, 0, 0) on the 8-neighbours of the shape. The engineer checks the fill against the marker colour constants and reports a clash.
- A camp at a site is drawn at its cell + (−6, +6); a wild or cave camp at its cell. Ascending id; only camps with `since_year` ≤ the year drawn. Overlay order: after the creature and focus glyphs, before `draw_markers`. CLI option `--no-camps`.
- Goldens that move with the drawing: `p4-04-markers.txt`, every hash case's `markers.txt`, the drawing vectors of the stage golden.

## 19. The 2D viewer (brief; the viewer engineer writes its notes)

Markers group box `Camps` with a key row; hover `camp_why_text`; a dungeon or ruin line whose `occupant_of` is a camp ends `; camp: <why text>`; the event detail lists `camp:` lines for `CampIndex::of_event` with a link to the camp's cell; the Hooks tab shows T27 and T28, a type-14 target linking to the camp's cell, the line `<giver> -> <band word> (<cause word>)`. Headless checks OC0 (`--expect-camps`: entries, pixels against the library, the box), OC1 (`--expect-camp-site`: a camp in a ruin or hold and its dungeon line), OC2 (`--expect-camp-leader`), OC3 (`--expect-hook outlaw_camp`), OC4 (`--expect-hook band_plea`); scan witnesses `camp_<cause word>`, `camp_site`, `camp_leader`, `camp_floor`. Check worlds are chosen with the scan script.

## 20. The 3D track (told)

`CampIndex` gives camp places; nothing in `gdext/src/terrain/` changes here and `gdext-terrain-check` must stay green. A camp moves no settlement pad.

# Part 5. Invariants, targets, tests

## 21. Invariants (every seed; property tests and the reference)

1. Every camp cell meets 6.1; no camp lies inside the plan of a standing settlement or within `town_clear_cells` of one.
2. No camp names a site whose `dungeon` row has `inhabitant_type` ≠ 0 or that has a `creature_place`; no two camps share a site, a cell or a leader.
3. A wild or cave camp is on no road cell, under no plan and on no cell of a site, settlement or creature place.
4. Every camp's `event` exists, has year `since_year` ≤ E, and is the first row of its `camp_event` rows; every `camp_event` event exists.
5. Every regular camp (floor 0) of a cause with an age limit is within it.
6. A leader is alive at E with `status` 2; a faction named by causes 6 and 7 exists; cause 10's faction has `ending` 3.
7. Camps in a region ≤ its cap, camps of a cause ≤ its cap and camps ≤ the world cap, counting regular camps of causes other than 4 and 5.
8. Camps ≥ `floor_camps` and causes ≥ `floor_causes`, or the matching shortfall key is > 0.
9. Every row of the hooks tables for templates below 27 equals the baseline's; every T27 and T28 target is a camp.
10. `--threads 1` and the default give the same file.

## 22. Targets (1024 defaults; A seeds 0 to 99, B 100 to 199; X 2048 seeds 0 to 9, reported). Uncalibrated.

| # | Target | Bound |
| --- | --- | --- |
| OC-1 | camps per world, median | 8 to 16 |
| OC-2 | **the poorest world**: camps and distinct causes, reported by seed with its causes | at least 4 and 2 in every world |
| OC-3 | distinct causes per world, median | at least 4 |
| OC-4 | worlds where the floor added a camp | at most 20% |
| OC-5 | `camps.floor_short_camps` or `_causes` > 0 | no world |
| OC-6 | each of causes 1, 2, 3, 6, 7, 8, 9 in a share of worlds | at least 15% each; 4, 5, 10, 11 reported |
| OC-7 | the most common cause, share of all camps pooled | at most 35% |
| OC-8 | camps at a site (places 1 to 4), pooled | 30 to 70% |
| OC-9 | wild camps within `road_near_cells` of a road or `pass_near_cells` of a col | at least 50% |
| OC-10 | camps per held region: quiet regions against the others | the quiet rate at most half |
| OC-11 | `camps.relaxed` of camps; `camps.unplaced` of candidates | at most 10%; at most 2% |
| OC-12 | worlds with a T27 row; with a T28 row | at least 95%; at least 25% |
| OC-13 | world file growth, median; processor time | at most 12 KB; at most 0.3 s |

Calibration (validation specialist, at most 6 sweeps of A, then B once): only the fill fields, the age limits, the three thresholds and the four caps may move; a miss after that is reported, not looped on.

## 23. Tests

### 23.1 CTest entries (new shards, none added to an existing entry)

`worldgen-tests-camps` (data, reader, report), `-camps-unit`, `-camps-golden`, `-camps-property-a`, `-camps-property-b`, `-slow-camps`, `worldgen-cli-tests-camps`.

### 23.2 Required tests (test writer, from this spec alone)

1. Data: every field's range, `camps_order`, an absent field refused.
2. Each cause on a hand-made history: the candidate, its region, anchor, own site, people, strength and `camp_event` rows; the war row and b* of 4.2; the raid border order of 4.4; cause 4 against cause 5 for one figure.
3. Quiet regions (5.1), each cap, the exemption of causes 4 and 5.
4. Placement on hand grids (`worldgen/tests/data/camps/grids.txt`): each hard rule, each free-site class and each refusal (inhabitant types 1 to 7, a creature place, a standing settlement, a taken seat), both trial orders, levels 0 to 2, the weights and the gap, a cave on a rock cell.
5. The floor: each step, the preference while causes are short, no draw, both shortfalls.
6. Reader: one corrupt world per check CA0 to CA10, the first error equal in both readers.
7. Identity: 13.4 on the hash cases with history; the row test of the hooks tables.
8. T27 and T28: the skip of a leader with a hook, givers, ranks, caps, `hooks.skipped`.
9. Property tests over seeds: invariants 1 to 10 at 512 and, slow, at 1024 and with the variant settings of FA-05.
10. `camp_why_text` for every cause and place; the drawing vectors; `report --camps`.

### 23.3 Reference, goldens, fixtures

Reference `worldgen/tests/reference/p6_09c_camps_reference.py` (independent; commands `golden`, `check-world --tuning shipped --cli`, `census`). Golden `worldgen/tests/golden/p6-09c-camps.txt` (source vectors, placement grids, floor cases, why texts, drawing vectors, hook rows), never regenerated from the engine. Identity golden `p6-09c-identity.txt` from the baseline. Goldens that carry versions, template counts or hook rows (`p6-07-hooks.txt`, `p6-07b-floor.txt`, `p6-08a-creatures.txt` where it lists templates) are re-recorded under L-M1 as extended by P6-09a's rulings. Adapter `p6_09c_api.hpp`, checks `p6_09c_checks.hpp`.

### 23.4 Hash case

One new `world-hashes.sh` case `p6-camps-1024`: a default seed, chosen by validation, with at least five causes, a camp with a leader, a camp at a site with a `dungeon` row, a raider camp and a T28 row.

## 24. Cost and size

One pass over events, relations, figures and factions; one bounded window search per camp (at most (2 × 288 + 1)² cells at level 1, level 2 over a region's bounds). Expected under 0.2 s for a default world and under 8 KB (two pages for the tables at about 12 camps, plus hook rows); bounds in OC-13.

## 25. Work split

| Role | Work |
| --- | --- |
| generator engineer | the stage, tuning and data files, `CampIndex`, checks, report, drawing, CLI options, T27 and T28, `schema.md` |
| test writer | 23.2, the reference, goldens and grids, from this spec alone |
| determinism auditor | 16; the identity of 13.4 |
| validation specialist | the gate, the calibration of 22, the hash case, the pins |
| viewer engineer | 19 |
| world critic | sixteen worlds: do the camps read as the history's own, are any regions crowded or bare |

# Part 6. Readings, proposals, questions

## 26. Readings

- R-1: "survivors of a lost war" is read as two causes: the losing side's deserters at its last lost field (1) and the people of a sacked town in its ruin (2).
- R-2: an exile with a host lives at the host's court and has no camp (T17 covers him); only an exile with no `host` participant camps.
- R-3: a cult with a refuge or sanctum (131 `refuge` 1 or 2, 108 with a sanctum) is already a cult dungeon (T9, T10) and gets no camp; only the scattered do.
- R-4: "raiders from a hostile neighbour" is read as an open war at E across a passable border. Hatred between races without a war gives none (Q-P6-09c-4).
- R-5: "a strong realm" is read as a live realm that has held the region for `peace_years` without a battle, siege, sack or raid there.
- R-6: a camp is not a site: it has no row in `site` or `derived_site` and the site kind space is unchanged. Hooks name it by the new type 14.
- R-7: the role and value names of 4.1 are those of the catalogue at 0.60.0; the two integers after the "caused" flag of a `KindDef` are read as "has a region" and "has a settlement", so kinds 27, 34 and 134 carry no region, which is why causes 1 and 6 take theirs from a battle and a town. The engineer confirms this reading before building.

## 27. Proposals entry (for the lead to file: "Schema 38: outlaw camps (P6-09c)")

- Tables `camp` and `camp_event`, stage `camps`, two streams, templates T27 and T28, entity type 14, glyph 38; no history byte and no earlier table changes.
- For the design doc (read-only here): design 5 "Outlaws" could name the four added causes (the remnant of a conquered realm, a people expelled, the knights of a disbanded order, landless men after famine or plague); design 6's table list gains `camp`; design 5 "What stays cleared" needs nothing stored for the later band; the camp's chief is a chief occupant.
- A deviation to record: camps are a separate table joined by `CampIndex`, not rows of the site table.

## 28. Questions for Paul

| # | Question | Recommendation | For the player |
| --- | --- | --- | --- |
| Q-P6-09c-1 | How many camps? | About 8 to 16 in a default world, at most 3 in a region and 1 in a quiet one, never fewer than 4 of 2 causes | a camp every few regions; troubled borderlands feel dangerous, old heartlands safe |
| Q-P6-09c-2 | Does every lost war, sack or expulsion leave a band? | No: by chance per cause (40 to 70%), so camps differ from world to world; named outlaws always have one | not every ruin is a bandit den, so finding one means something |
| Q-P6-09c-3 | May a band hold an empty ruin or hold that has a prize? | Yes | bandits sitting on old loot; a reason to clear them beyond the bounty |
| Q-P6-09c-4 | Raiders: only from an open war at the end of history, or also where two peoples hate each other without a war? | Open wars only for now; measure, and add hatred in P6-10 if raiders are too rare | with hatred added, orc and goblin borders would always have raiders |
| Q-P6-09c-5 | The second hook: may the player help a band instead of clearing it (bring the survivors of a sack, a fallen realm or an expulsion to their kin)? | Yes, at most three a world | outlaws are people with a history, and some can be led home |
| Q-P6-09c-6 | Should a camp in the wild or a cave have a stored plan like a dungeon? | Not now: the runtime lays out tents and a palisade; P6-10 may store a cave for cave camps if wanted | no difference in what is found, only in whether two players see the same tents |
| Q-P6-09c-7 | When recent history gives too few camps, the floor brings back old matters (the descendants of a band from centuries ago) and landless men by the largest towns. Acceptable? | Yes | a peaceful world still has a few outlaws, each with a true if old reason |
| Q-P6-09c-8 | More causes later: the men of a crushed rebellion, the followers of a ruler cast down? | Defer to P6-10; both need rules to tell a lost rebellion from a won one | more variety in who the outlaws are |

Each gets a row in `docs/questions-for-paul.md` (the lead).

## 29. Deferred and known limits

- No stored plan and no stored chief room (1.3, 9). No members. No camp acts in history.
- Cause 12 for empty fallen holds is P6-10's (Q-P6-09d-6).
- A camp does not avoid the great matter's places; P6-09b's record is not read (A-8).
- The floor's second cause can fail in a world with no war, sack, exile, cult, guild or order matter at any age; reported, not forced.
- A band's `race` is its realm's race, not the mix of a mixed town.

## 30. Points for the lead

1. Fix the assumptions of 1.2 (versions, stream numbers, template numbers, type 14, glyph 38) once P6-09a, P6-09b and P6-08e are merged; the rules do not depend on them.
2. If P6-09b's stage runs after `structures`, say whether `camps` goes before or after it; neither reads the other.
3. The data change moves the content hash and its pins (10, 11): `camps.toml` and the two `quest_hooks` files go into every test data root that carries the shipped derive tuning or `quest_hooks/`.
4. R-7 needs the engineer's check before the build; a different reading changes only where causes 1 and 6 take their region.
5. T27's skip rule reads rows of every template below 27, including any template P6-09a or P6-09b adds.
6. P6-10 decides the stored chief room and cause 12 together; both are a code bump on this table.
7. Tell the 3D track that `CampIndex` exists; nothing it reads changes.
8. The timber threshold assumes the stored range of layer `timber`; the calibration sets it from a census of the layer.

## Revision notes

- r1 (2026-12-24): first version, for approval.
