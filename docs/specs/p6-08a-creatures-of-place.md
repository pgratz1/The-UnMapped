# P6-08a Creatures of place and land moods

Status: **r4, 2026-12-21, as built.** [r4] r4 builds Paul's decision P-4 (Q-P6-08a-7: the two friendly creatures lie in different regions) through lead rulings L-18 to L-21: the region rule of the friendly pass and floor (6.1, 6.5a, 6.6), T26's second giver (12a.2), reader check CP10 (15.2) and the measured targets of the validation sweep (21, 22). Generator, schema, report versions and streams are unchanged from r3. Generator **0.57.0**, schema **33** (the DDL of 13.1 with r2's two columns), world report **v16**, history report v23 unchanged, streams **173 to 176** (176 streams), 62 tables, 17 stages ending `plans, moods, creatures, hooks`, an empty world 81 pages, marker glyphs **34** `creature_hostile`, **35** `focus`, **36** `creature_wary`, **37** `creature_friendly`. r3 adds no rule: it writes in the lead's rulings L-1 to L-17 and Paul's decisions P-1 to P-3 (31), the engineer's readings E-1 to E-19, the test writer's T-1 to T-32, the audit's advisories and the viewer as built, and lists what stays open (32). Text that r3 changes carries **[r3]**.

A derivation stage of phase P6 (`p6-00-derivation-polish-overview.md` r3, 3.1 row "P6-08a Creatures of place", 3.2, 5, 6). Baseline: generator **0.56.0** (P6-08c), schema 32, world report v15, history report v23, 148 event kinds, 172 streams, twenty-three `world-hashes.sh` cases. **No history byte changes.** [r2] **No row of any table that exists at 0.56.0 changes** except `meta`; the four hooks tables (`quest_template`, `quest_template_param`, `quest_hook`, `quest_hook_param`) gain rows of the new template T26 **after** every 0.56.0 row, whose ids and values stay (12a). `dungeon`, `dungeon_prize`, `derived_site`, `land_mark` and the plan tables are untouched.

Read: design 4 ("Peoples, beasts and monsters", "Creatures of place"), 5 ("From history to play"), 7 ("Land marked by history", the land moods), 12 (decided: "Land moods", "Blighted waste"); proposals "More mythical and magical creatures (P6-08a, P6-09a)", "The digest of 2026-12-20 applied …" (Q-D20-4, Q-D20-5), "An enchantment or mood layer in the world file (V3D-14)", "The dead wood …", "V3D-14 fairy motes …", "The faerie veil …"; P6-05 r2 (the model for `land_mood`); P6-04 r4 8; P6-04a r2 6, 7, 12 to 14; P6-06a r3 (mark drawing); P6-07b r4 4.6, 20; P6-07a r3 2, 9, 10; P6-08b r6 11, 21, 31; P6-07 r3 (templates, 5, 6, 7, 12, 13). r2 also reads the lead's rulings L-1 to L-9 and Paul's decisions P-1 and P-2 (`~/.cache/the-unmapped/out/p6-08a/lead-rulings.md`), the world critic's review `docs/reviews/p6-08a-creatures-of-place-world-critic.md` (F1 to F8), the baseline census of 200 worlds and the audit `docs/reviews/p6-08a-creatures-of-place-audit.md`.

**Delta marks.** Every rule, row or value that r2 changed or added carries **[r2]** at its start; text without it is r1 as built (with L-1 to L-9 written in, also marked); **[r3]** marks the as-built corrections of this revision (rulings L-10 to L-17, readings, audit); **[r4]** marks P-4 and L-18 to L-21. 30 lists the r2 changes in one place; the revision notes list r3's and r4's.

Reports: `docs/reviews/p6-08a-impl-notes.md`, `-tests-notes.md`, `-integration-notes.md`, `-viewer-notes.md`, `p6-08a-creatures-of-place-audit.md` (with the r2 delta audit) and `-world-critic.md` (first and second read).

## 0. Contents

Part 1 rules (1 to 8), Part 2 data (9 to 11), Part 3 streams, schema, readers and checks (12 to 16), Part 4 report and drawing (17 to 19), Part 5 targets and tests (20 to 23; 24 unused), Part 6 readings, proposals, questions (25 to 29), the r2 delta list (30), [r3] lead rulings and Paul's decisions (31), open after this stage (32).

# Part 1. Rules

## 1. Purpose and scope

Two derived records, written after history and after the settlement plans, and [r2] one quest template that reads them:

1. **Land moods** (Paul, 2026-12-20, Q-D20-4, Q-D20-5): a table of mood sources shaped like `land_mark`, with three moods, **corrupted**, **enchanted** and **hallowed** ground, each with a place, a radius or a whole region, a core, years, a strength, its cause and, for enchanted woods, focal places (rings, groves, springs). Blighted waste is the dead **core** of a blight's corrupted mood; the corrupted wood is the ring around it. The 3D track reads this table for place moods and fairy motes in place of its stand-ins (`fairy_standin`, the fixed blight radius, V3D-09's corruption guesses for the sources listed here). [r2] **Every world has corrupted ground** (Paul, P-2): more dark sources are read from history (C8 to C14) and a floor of three corrupted rows promotes the worst unmarked dark events (4.8).
2. **Creatures of place** (Paul, 2026-12-17): mythical and magical creatures, each tied to the stored thing that explains it, written as places: dungeon tenants, haunts at sites without an interior, wild dwellers on a cell, dwellers at broken bridges and [r2] dwellers at the heart of a mood (anchor `heart`, 6.3a). Each kind is hand-edited TOML (new data kind `creature`, 9) with the conditions of its places. They never act in history. The stage also answers P6-07b's carried item (guards that fit the place and the prize; the undead holding most dens; unnamed den tenants; mines 61% and lairs 54% empty). [r2] **Every world has one or two friendly creatures** (Paul, P-1; 6.5a), each with a quest reason to seek it (3). [r3] They are placed first, by a keyed order of the friendly kinds per world (L-10).
3. [r2] **A quest hook to seek a friendly creature**: template T26 `creature_sought` in the `hooks` stage, which therefore moves to run last (12a).

### 1.1 The decision: a separate table, `dungeon` unchanged

Creatures are stored in a new table `creature_place`; **`dungeon` rows are not changed**. A creature may be a dungeon's **tenant** (the dungeon had no inhabitant) or its **successor** (it takes the place of P6-04a's or P6-07b's unnamed beasts or drawn kind, types 6 and 7); the reader `CreatureIndex::occupant_of(site)` gives the one answer. Why:

- `dungeon` is written by `sites` and fully recomputed by its reader (P6-04 D2, P6-04a P4, P6-07b D2); a second writer would need those checks rewritten and would move `dungeon`, the hooks (which read inhabitants: `lair_raid_first`, the floor guard pool) and four identity goldens.
- The creature rules read moods, and moods read `land_mark`, which runs after `sites` and reads its battlefields. Putting creatures inside `sites` would be a cycle.
- Creatures have places that are not dungeons (the wild, battlefields, bridges, mood hearts), so a table is needed anyway; one table for all keeps one reader for P6-09, the runtime and the 3D track.
- The unnamed tenant stays in the record (what the prize rules placed) and the successor says who holds the place now. History-grounded inhabitants (types 1 to 5: a named monster, a horror awake or sealed, a cult, the restless dead) are never replaced.

### 1.2 Scope

| In P6-08a | Not here | Where |
| --- | --- | --- |
| `land_mood`: sources, cores, foci, years; [r2] dark sources C8 to C14 and the corrupted floor | the falloff inside a radius, particles, light | runtime, 3D track (V3D) |
| data kind `creature`, [r2] 29 shipped kinds; `creature_kind`, `creature_rule`, `creature_place` | named creatures that raid, hoard and die in history | P6-09a (reopens history) |
| tenants and successors in dungeons; haunts; wild, bridge and [r2] heart dwellers | room plans built around the occupant | P6-09 (reads `CreatureIndex`) |
| floors for the poorest world; [r2] one or two friendly creatures | | |
| [r2] quest template T26 `creature_sought` (12a) | hooks for hostile creatures ("a hydra in the fen") | P6-10 if Paul asks |
| | changing the `biome` layer to blighted waste | never: the waste is the mood core (R-3) |
| | live-state corruption (living lairs, evil-held land) | 3D track, as today |

## 2. Terms and inputs

- N map size; cell (x, y), index i = y × N + x; **cells are 16 m at every map size**; E the history's end year from meta (P6-05 L-K3). `div` floor division of non-negative values; `isqrt` exact (P6-05 2). `rad(base, unit, max, s) = min(max, base + isqrt(s div unit))` (P6-05 4.2). `cheb(a, b) = max(|dx|, |dy|)`.
- **Layers** read: `region`, `biome`, `water`, `river`, `lake`, `elevation`, `timber`, `rock_district`. **Never `walk_area`.** Heights only through `height_mm` (P1-07); h_m(c) = `height_mm(elevation(c)) div 1000` in true metres (floor toward −∞).
- **Readers**, on the rows committed in the same run (P6-04 S-R9): the digest reader and `HistoryView` (events, participants, values, [r2] causes, settlements, census, `region_control`, `region_name`, sites, monsters, artifacts and holdings, gods, factions, civilizations, races), `SiteIndex` (derived sites, dungeons, prizes), `LandMarkIndex`, `RoadIndex`, `RockIndex`, `PlanIndex`; the `biome` table (keys).
- **Woodland**: the biome codes whose key is `temperate_forest` or `wet_woodland` (`MOOD_WOODLAND`).
- **Rock cell**, **rise**(c): P6-07a 2, with `rock.rock_rise_mm` and `rock.rock_height_mm` from meta.
- **Evil**: a god of `camp` 2; an artifact whose `god` ≠ 0 is of that god's camp (P6-05 2); camp 0 good, 1 neutral.
- **Faerie civ**: a `civilization` whose `race` row has key `faerie`.
- **Standing at E**: a settlement with `ruined_year` NULL. **Clear cell**: cheb ≥ `town_clear_cells` from the cell of every standing settlement and from its plan centre cell (anchor cell + (`cx` div 16, `cy` div 16), floor division; P6-08b 21: a moved plan's centre may lie 240 m from its anchor).
- [r2] **Capital at year Y** of realm c (L-2, L-8): the settlement the timeline and `MarkerIndex::capital` give for c at Y; it **stood** at Y when `founded_year` ≤ Y and not (`ruined_year` < Y). No owner check.
- [r2] **Cites**: event x cites kind k when some `event_cause` row (x, y) has y of kind k (kinds found by key through the catalogue).
- [r2] **Region name at E** of region R: the `name` of the `region_name` row of R with the largest `from_year` ≤ E, else `region.name` (P5-12).
- **Keyed draws** (P3-02 4.1): `draw(K, w0, a, b, k)` on stream K, keys from ids stored in the world; `weighted(d, w)` P3-02's keyed weighted pick over a list in stated order; `chance(d, f)` = (d mod 1000) < f.

## 3. Place in the pipeline

- Two pipeline stages appended after `plans`, in this order: **`moods`**, then **`creatures`**. [r2] Then **`hooks`**, moved from its place after `spellbooks` to the end (12a). The stage order becomes `… spellbooks, rock, plans, moods, creatures, hooks`. `generate --until plans` skips moods, creatures and hooks; `--until moods` writes moods only; `--until creatures` writes both and no hooks; `--until hooks` is the full run. Each of moods and creatures runs only when `history`, `routes`, `sites`, `marks`, `rock` and `plans` ran in the same run (check it; P6-05 audit A4's lesson), `creatures` only after `moods`, and [r2] `hooks` only after `creatures` ([r3] as built, `hooks` refuses to run when `creatures` did not run in the same run; it reads the in-run rows through `StageContext::creature_kinds()` and `creature_places()`).
- **No cycle**: moods never read creatures; creatures read moods as conditions (10.3). A creature makes no mood. [r2] Hooks read creatures; nothing reads hooks ([r3] confirmed by grep of `rock`, `plans`, `moods`, `creatures` and `derived_world.*`, reading E-14 and the r2 delta audit).
- [r3] The moods stage recomputes the land-mark intents with `derive_marks` from the same input and refuses any difference from the committed `land_mark` rows (E-2, L-4); the readers do the same from meta.
- Code: `worldgen/src/derive/moods.cpp`, `mood_checks.cpp`, `creatures.cpp`, `creatures_anchor.cpp`, `creature_checks.cpp`; public `worldgen/derive/moods.hpp`, `worldgen/derive/creatures.hpp`, `worldgen/stages/moods.hpp`, `worldgen/stages/creatures.hpp`; [r3] also `moods_internal.hpp`, `creatures_internal.hpp` and the private `src/inspect/derived_world.*` (the readers rebuild the stage input from the world); readers `worldgen/inspect/land_mood_index.hpp`, `creature_index.hpp`; report `src/inspect/creatures_report.cpp`; drawing `src/inspect/creatures_draw.cpp`. Data: kind `creature` (`src/data/kinds_creatures.cpp`); tuning ids **`moods`** and **`creatures`** of the kind `derive` (`game/data/derive/moods.toml`, `creatures.toml`). [r2] T26 in `worldgen/src/derive/hooks_templates.cpp` with its data file `game/data/quest_hooks/creature_sought.toml`.
- Each stage writes only its tables, its `meta.stages` entry and its meta keys, on one thread. No history code changes.

## 4. Land moods: sources

### 4.1 Moods, sources and codes

`mood` 1 corrupted, 2 enchanted, 3 hallowed. Every row has one `source` (codes below, which decide the mood and what `cause` names). A **region row** has `radius` 0 and (x, y) the region's seed cell; a **point row** has `radius` ≥ 1. `core` ≥ 0 is a smaller disc at the same centre (only C1 has one). `ground` 0 covers every cell, 1 only woodland cells (region rows of N1). `parent` is 0 except for foci (F1 to F3), whose parent is their N1 row. A point row whose centre has `region` layer 0 is fatal (`moods: source <s> cause <c> lies on open sea`; audit A1, as built).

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
| [r2] C8 dark sack | 19 | 1 | `land_mark` of source M4 (a sack) whose event cites kind 117 `artifact_corrupted` (a sack by a corrupted ruler's side, P5-11a) | mark (x, y), radius | 0 | mark year; NULL | mark event | mark id | mark strength |
| [r2] C9 butcher's field | 20 | 1 | `land_mark` of source M1 (a battle) whose battle cites kind 118 `bearer_corrupted` (a Butcher's battle, P5-11a L-11) | mark (x, y), radius | 0 | mark year; NULL | mark event | mark id | mark strength |
| [r2] C10 overrun | 21 | 1 | `land_mark` of source M7 (`settlement_overrun`, 49) | mark (x, y), radius | 0 | mark year; NULL | mark event | mark id | mark strength |
| [r2] C11 dark temple | 22 | 1 | `site` of kind 6 with span ≥ `dark_temple_years` whose cult god is evil (4.5) | its cell, `rad(temple, span)` | 0 | `origin_year` + `dark_temple_years`; `ended_year` when `ending` is 8, else NULL | `origin_event` | site id | span |
| [r2] C12 profane shrine | 23 | 1 | `site` of kind 5 whose origin `divine_mark` has `profane` 1, or whose god is of camp 2 | its cell, `profane_radius` | 0 | `origin_year`; NULL | `origin_event` | site id | 0 |
| [r2] C13 curse | 24 | 1 | event of kind 101 `divine_curse` whose `god` participant is evil and which has a place (4.5, the H3 rule) | the place's cell, `curse_radius` | 0 | its year; NULL | it | event id | 0 |
| [r2] C14 dark court | 25 | 1 | event of kind 117 with value `deed` ≥ 1 (a ruler's corruption and its dark deed, P5-11b) whose first `civilization` participant c had a capital at its year that stood (2) | that capital's cell, `court_radius` | 0 | its year; NULL | it | event id | 0 |
| [r2] C15 lingering evil | 26 | 1 | the corrupted floor (4.8) | the chosen mark's (x, y), radius | 0 | mark year; NULL | mark event | mark id | mark strength |

`to_year` is the first year the mood no longer holds; a row holds in year Y when `from_year` ≤ Y and (`to_year` NULL or Y < `to_year`). Every source but N2, H2 and [r2] C11 is open for ever (moods, like marks, never end; the runtime softens them with age). [r3] An N2, H2 or C11 intent whose `to_year` would be at or before its `from_year` is not written (a town lost, or a temple suppressed, before its mood began; E-4, T-9). C4 and C5 store the mark's event (E-3).

[r3] Gods as built (E-12, T-8): H1's and C12's god is the `divine_mark`'s `god`; H3's and C13's is the event's participant of role `actor`.

[r2] A C14 event with no standing capital at its year gives no row and adds 1 to `moods.court_unplaced`. A C8 or C9 mark is used once: the same mark id is the `cause` of at most one row of C8, C9 and C15 together (C8 and C9 cannot both hold, since M4 and M1 are distinct marks).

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

### 4.5 Gods and places of H2, H3, [r2] C11 and C13

- A temple's **cult god**: the `god` of the faction named by the `faction` participant of the temple's `origin_event` (P5-08 6.7, FA-02); none (0) counts as not evil (so a temple with no cult god is never C11).
- [L-2, L-8] H3's **place**, and [r2] C13's by the same rule, in this order: (a) the event's `settlement` column when > 0; (b) its first `settlement` participant by `seq`; (c) the capital at the event's year (2) of the realm the event names: its `civilization` participant that is not the actor, the first by `seq` when several, provided that capital stood at that year; (d) else none, and the event is counted in `moods.bless_unplaced` (H3) or [r2] `moods.curse_unplaced` (C13); no row.
- [r3] As built (L-8, I-3, T-28, T-29): the realm named is the event's first participant of entity type 3 (civilization) that is not the actor; the capital at Y is the `MarkerIndex` reading, the last event in id order with year ≤ Y of kind `settlement_founded` (role founder), `civ_seceded` or `capital_moved` (role civilization) whose `event.settlement` > 0, the scan stopping at the first event later than Y; there is no owner check; "stood" fails when `ruined_year` < Y. C14 uses the same capital. `bless_unplaced` was 0 on all 21 check worlds after L-2.

### 4.6 Order and ids

Every row is an intent with the key (`source`, `cause`, k), k the focus index j for F1 to F3, the artifact's dungeon site id for C6 and N5, else 0. Intents are sorted ascending by that key and numbered 1, 2, … (the row order). Since F1 to F3 sort after N1, a focus's `parent` has a smaller id. A duplicate key is fatal (`moods: duplicate source <s> cause <c>`). [r2] Codes 19 to 26 sort after code 18, so the ids of every r1 row are unchanged by r2's sources.

### 4.7 Cover

One rule for every reader (`mood_covers`): a point row covers (x, y) inside the map when (x − mx)² + (y − my)² ≤ radius²; a region row covers the cells whose `region` layer is its region and, with `ground` 1, whose biome is woodland. A cell is in the **core** of a C1 row when (x − mx)² + (y − my)² ≤ core². Water cells are covered like land (the runtime decides).

### 4.8 [r2] The corrupted floor (P-2; no draw)

After the intents of C1 to C14 are formed (before numbering), let K = the number of them of mood 1 that hold at E. While K < `corrupt_floor`:

1. Pool: every `land_mark` row m of source **M4** (sacked), **M6** (monster raid) or **M1** (battle) whose id is not the `cause` of a C8, C9 or C15 intent already formed.
2. Rank by the key (class, −`strength`, m.id), class 0 for M4, 1 for M6, 2 for M1. (A massacre at a sack first, then a monster's raid, then a field of the dead; the greater first.)
3. Take the first; form the C15 intent with key (26, m.id, 0) and the geometry, year, event and strength of m. K += 1.
4. When the pool is empty, stop: `moods.corrupt_floor_short` = `corrupt_floor` − K (else 0).

`moods.corrupt_floor_added` = the C15 intents formed. C15 promotes a recorded dark event to corrupted ground; it invents no source (R-8 as amended). **Blight cores stay tied to real blights**: only C1 has a core, and C15 never does.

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
| [r2] 15 | `heart` | mood hearts (6.3a) | heart of its mood: `fill_heart_corrupted`, `_enchanted`, `_hallowed` | the mood row's `event` | 0 |

h(s) for a history site s: its `ending_event` when `ended_year` is not NULL, else its settlement's `ruin_event` when that settlement is ruined, else its `origin_event`. Anchors 4, 5, 6, 8, 10 and 12 also require the site's `settlement` (when > 0) to be ruined; for the others the clear-cell rule alone keeps creatures out of living towns (R-10).

A mine or lair dungeon that is a candidate of anchor 5 or 6 is **eligible** ([r2] used by CT5 and the report); a mine dungeon of a standing settlement or within the clear distance of one is not. [r3] A dungeon with two eligible anchors (mine and lair) counts once (E-17); eligibility is computed by `derive::creature_eligibility` with no draw.

[r3] **Readings as built** (L-5): every anchor cell has `region` ≥ 1, so a site on region 0 is skipped, and a wild rule with `water` `any` never places on open sea (E-5); a site of several anchors takes the fill class of its smallest anchor, its god and event per anchor (E-8, T-13); anchors 4, 5, 6, 7 (den), 10 and 12 need a `dungeon` row (E-9); the mine test is read literally, (ended or `settlement` 0 or ruined) and, when `settlement` > 0, ruined (E-10, T-19); the temple anchor needs its settlement ruined (T-19); h(s) of a derived site is its settlement's `ruin_event` when that settlement is ruined, else its `origin_event` (T-10); a relic anchor's class follows the dungeon's origin, a den of origin 5 counting as a lair (T-11); an artifact's open holding is its last open holding, else its last holding (T-7); a filter mask of 0 means no filter, and "within cheb g" means at most g (T-19).

**Site god** (for `camp`): temple, the cult god (4.5); shrine, its `divine_mark`'s `god`; sanctum, its origin event's `god` participant (P6-05 4.2); relic, the artifact's god; 0 for the other anchors.

**Prize classes** of a dungeon site (for `prize`): over its `dungeon_prize` rows, kind 1 → its `artifact_kind.class` (1 arms … 5 staff), kind 3 → `subkind` (1 … 5), kind 4 → `subkind` + 5 (6 coin, 7 jewels, 8 plate, 9 ore, 10 offerings), kind 2 → 11 hoard; as a bit mask, bit c for class c.

### 5.1 Broken bridges

For each `road` with `ended_year` not NULL, ascending id, [r3] other than a sea route (road kind 4; E-6): walk its chain (`RoadIndex`); a **bridge run** is a maximal run of consecutive chain cells each with `water` 2 or 3, or with `water` 1 and `river` ≥ `bridge_river_class`. The anchor cell of run r (numbered 0, 1, … along the chain) is the run's cell at index ⌊len / 2⌋. `ref` = the road id. [L-7, audit A2] On a ferry road (`trace` 4) a maximal run that holds **any** cell of `water` 2 or 3 is left out whole (it is the ferry crossing, or a river run joined to it with no land cell between); a run with no such cell (a river crossed on a land leg) is a bridge run like any other. Runs are numbered before any is left out.

### 5.2 Roles and who may take a site

| `role` | When |
| --- | --- |
| 1 tenant | a site with a `dungeon` row whose `inhabitant_type` is 0 |
| 2 successor | a site with a `dungeon` row whose `inhabitant_type` is 6 or 7; the creature's `nature` is not `undead` (Paul, P6-07b: no more undead; and the dens' dead give way) |
| 3 haunt | a site with no `dungeon` row (anchors 1, 2, 3, 8, 9, 11 without one) |
| 4 wild | anchor 13 |
| 5 crossing | anchor 14 |
| [r2] 6 heart | anchor 15 |

A site whose `dungeon` row has `inhabitant_type` 1 to 5 is never a candidate. At most one creature place per site and per cell (the first placed wins).

## 6. Creatures: choice

### 6.1 Candidates of an anchor

For an anchor instance A with cell c: the candidate list C(A) holds, for each creature kind k in ascending id, the **best rule** of k that matches A: a rule matches when its `anchor` is A's anchor and every filter holds (10.3) at c, A's site, god, prize classes, strength and [r2] mood source. Best = the largest **effective weight** [L-3] w(k, r) = ((`weight` × P) div 1000 × Q) div 1000, multiplying before each division in 64-bit checked arithmetic, with P = `prize_fit_permille` when the rule has a `prize` filter and it matched, else 1000, and Q = `new_kind_permille` when no place of k exists yet, else 1000; ties by smaller rule `seq`. Then remove from C(A): kinds at their cap (6.5); kinds with a place within cheb `kind_gap_cells` of c; for role 2, kinds of nature `undead`; [r3] **in passes S, B, H and W, every kind of `temper` friendly** (L-10: only the friendly pass of 6.5a and the floor of 6.6 place them); and, wherever a friendly kind is a candidate, a friendly kind that already has a place, every friendly kind once the friendly places number `friendly_max` (6.5a), and [r4] every friendly kind when c lies in a region that already holds a friendly place (P-4, L-18 (a); the region is the `region` layer at c, the value stored in `creature_place.region`, compared by value, so region 0 counts as a region; T-33). The effective weight is recomputed when C(A) is built (so "no place yet" sees the places made before A). [r3] As built, the prize factor is folded into the rule's weight when the instance is built, and the best rule is chosen before the new-kind factor is applied; the audit shows this equal to the rule above for any factor ≥ 1000.

### 6.2 Pass S: sites (streams 174 to 176)

Every site of anchors 1 to 12 that is a candidate (5, 5.2), ascending site id (history ids are below derived ids). A site matching several anchors (a den holding an evil relic is both 7 and 12) gathers the rules of all of them into one C(A). [r3] An instance the friendly pass took (6.5a) is skipped with no draw. If C(A) is empty, skip (no draw). The fill chance f is `successor_permille` for role 2, else the field `fill_<class>` of the site's class (5). If `chance(draw(K_P, 1, s, 0, 0), f)` fails, skip (the site stays a floor candidate, 6.6). Else the kind is `weighted(draw(K_K, 1, s, 0, 0), [w(k, r)])` over C(A) in ascending kind id; `count` = `group_min` + (draw(K_N, 1, s, 0, 0) mod (`group_max` − `group_min` + 1)). [r3] The three draws are made before the taken-cell test, so a taken cell moves no later key (E-11); the floor also skips taken cells.

### 6.3 Pass B: broken bridges

Each bridge run (road ascending, run ascending): as 6.2 with keys (2, road, run, 0), fill `fill_crossing`.

### 6.3a [r2] Pass H: mood hearts

Runs after pass B and before pass W. A **heart** is a `land_mood` row h that is a point row (`radius` ≥ 1), holds at E, and whose source is **not** C6, C7, N2 or N5 (those lie on a dungeon site or a living town, which pass S or the clear rule serve). Its cell c is h's centre (x, y). The heart is an anchor instance when c is clear, `water` at c is 0, and c is not the cell of a site with a `dungeon` row. Hearts are visited ascending h.id. C(A) is built as 6.1 from the rules of anchor `heart`, with the mood source of h for the `sources` filter. Fill f by h's mood: `fill_heart_corrupted`, `fill_heart_enchanted` or `fill_heart_hallowed`. Keys (4, h.id, 0, 0) on streams 174 (K_P), 175 (K_K) and 176 (K_N), as 6.2; skipped when c is taken. The place stores `ref` = h.id, `site` 0, `mood` = h.id (7.1), `event` = h's `event`. No new stream: pass number 4 is a new key space of the existing streams.

### 6.4 Pass W: the wild

The map is cut into **patches** of `patch_cells` × `patch_cells` cells (the last row and column clipped), index p = py × ⌈N / patch_cells⌉ + px, visited ascending. For each wild rule r of each kind k: Q(r, p) = the clear cells of p meeting r's cell filters (10.3); r qualifies in p when |Q| ≥ r's `min_cells`; its **representative cell** is the cell of Q nearest (squared distance) to (⌊mean x⌋, ⌊mean y⌋) of Q, ties by smaller index. C(p) is built as 6.1 from the qualifying rules, with the gap test at each kind's own representative cell. Fill `fill_wild`; keys (3, p, 0, 0); the place's cell is the chosen rule's representative cell; skipped when that cell is taken.

### 6.5 Caps

cap(k) = `world_max` × max(1, N² div 1048576) when `world_max` > 0 (so the same density at 2048 as at 1024), else none.

### 6.5a [r2] Friendly creatures (P-1)

**Friendly** means `temper` 3. The shipped friendly kinds are `unicorn`, `white_stag`, `firebird` and `spring_nymph` (11.1). Every world has **at least `friendly_min` (1) and at most `friendly_max` (2)** places of friendly kinds. `friendly_max` does **not** scale with N (Paul asked for one or two per world at any size). [r3] A friendly kind has **at most one place in a world at any size**, whatever its `world_max` (L-10; T-31 superseded).

[r3] **The friendly pass** (L-10, built in its full "walk until two" form). After the instances of passes S, B, H and W are built and before any of those passes runs:

1. **Order.** For each friendly kind k of the roster: d(k) = draw(K_K, 5, k, 0, 0) on stream 175 (the key space w0 = 5 is used nowhere else). Sort the pairs (d(k), k) ascending (`std::stable_sort`; ties by kind id).
2. **Walk.** For each kind k in that order, while the friendly places number less than `friendly_max`: over every instance of every pass that is not yet placed, every raw of k whose cell is not taken and which passes the removals of 6.1 (cap, gap, one place per friendly kind, the friendly cap), take the one with the smallest key (pass rank, −effective weight, instance index), pass rank H 0, S 1, W 2, B 3, instance index in the order S, B, H, W of 7.2. Place k there with `count` = `group_min`, `floor` 0, no fill draw and no kind or count draw. A kind with no such raw is passed over and the walk goes on to the next.
3. No friendly kind is placed by passes S, B, H or W (6.1). An instance the friendly pass took is skipped by its own pass.

The places that keep the cap are thus the first `friendly_max` kinds of the permutation that have an eligible anchor. No place is ever removed.

[r4] **Different regions** (P-4, L-18 (a), (b)). Once a friendly place is placed, a raw of a later kind whose cell lies in a region that holds a friendly place is not eligible (6.1). The keyed order, the instance order and every draw are otherwise unchanged; no new stream or key. An instance offers one raw per kind, its best anchor (6.1); when that raw is refused, the instance tries no other anchor for that kind (T-34, E-20). A kind left with no eligible raw is passed over as in step 2. There is no fallback into the same region: when no later kind has an eligible raw in another region, the world has one friendly place (allowed by P-1; `friendly_min` stays 1). As built, the test sits in `kept()` in `creatures_anchor.cpp`, beside the one-place-per-friendly-kind rule (E-20).

- **The floor of one** (no draw): part of 6.6, criterion 0.

### 6.6 The floor ("no boring worlds", no draw)

After pass W, with P the places made: the world needs |P| ≥ `floor_places`, distinct kinds ≥ `floor_kinds`, places of `temper` other than hostile ≥ `floor_gentle` and [r2] friendly places ≥ `friendly_min`. While one of the four is short: U = every anchor instance of passes S, B, [r2] H and W (in pass order, then their own order) with no place, and for each its candidate list built as 6.1 at this moment; the floor takes the first (instance, kind) in the order:

0. [r2] while friendly places are short, a friendly kind first, and among friendly candidates the **best-fitting place**: pass H before S before W before B, then larger effective weight, then the instance's own order, then smaller kind id;
1. while kinds are short, a kind with no place first;
2. while gentle places are short, a kind whose `temper` is not hostile first;
3. larger effective weight;
4. pass S, B, [r2] H, W; then the instance's own order; then smaller kind id.

It places that kind there with `count` = `group_min`, `floor` 1, no draw, and repeats. When U offers nothing for a shortage, it stops; `creatures.floor_added` counts the floor's places and `creatures.floor_short_places`, `_kinds`, `_gentle` and [r2] `creatures.friendly_short` the shortfalls (0 when met). Every floor place still matches a rule, so it is explained like any other. The friendly cap of 6.1 holds in the floor too.

[r3] As built (E-13): a candidate is considered only when it serves a shortage still open when it is chosen (places short; kinds short and the kind has no place; gentle short and the kind is not hostile; friendly short and the kind is friendly). The choice key is (criterion 0 applies ? 0 : 1, pass rank H S W B under criterion 0, kind with no place first while kinds are short, not hostile first while gentle places are short, −effective weight, instance index, kind id). Since the friendly pass has already tried every instance for every friendly kind with the same removals, criterion 0 finds no candidate the walk did not; so `creatures.friendly_short` > 0 exactly when the walk placed fewer than `friendly_min` kinds. The friendly floor was used in no world of seeds 0 to 99 after L-10.

[r4] The floor is unchanged by L-18 (b): its criterion 0 is active only while no friendly place exists. The region rule of 6.1 still holds for every floor pick, so a pick made for a places, kinds or gentle shortage never puts a friendly kind into a region that already holds one (E-20, T-35; grid `friendly-floor-region`). The friendly floor was used in no world of A, B or X at r4.

### 6.7 What each place stores (13.1)

`kind`, `role`, `anchor`, `rule` (the matched rule's `seq`), `site` (0 for wild, crossing and [r2] heart), `ref` (the road for a crossing, the artifact for a relic anchor, [r2] the mood row for a heart, else 0), `region` (the `region` layer at the cell; ≥ 1 by the clear and water rules), (x, y), `count`, `event` (5's column), `mood` (7.1), `floor`.

## 7. Explanation and ordering

### 7.1 The mood of a place

[r2] For a heart place: the heart's row id. Otherwise: when the matched rule's `mood` is corrupted, enchanted or hallowed: the smallest id of a `land_mood` row of that mood that holds at E and covers the cell; `blight_core`: the smallest C1 row whose core holds the cell; with a `focus`, the smallest focus row of that source covering the cell. Otherwise 0. For anchor 13 the place's `event` is that row's `event` (0 when `mood` is 0).

### 7.2 Row order

[r3] Places are numbered in the order they are made: **the friendly pass first** (6.5a), so the friendly places take row ids 1 … n (n = 1 or 2) in the order of the permutation (L-14, audit D-A1); then passes S, B, [r2] H and W in instance order (an instance of a pass is visited in the order of 6.2 to 6.4); then the floor.

## 8. For the runtime, P6-09 and the 3D track

| Who | Reads | How |
| --- | --- | --- |
| Runtime: encounters | who lives in a dungeon: the creature tenant or successor, else the dungeon's inhabitant; haunts, wild and heart dwellers by cell; `temper` ([r2] the one or two friendly creatures are glad finds; their reason is `creature_kind.quest`); `count` | `CreatureIndex::occupant_of`, `at_cell`, `kind` |
| Runtime and lore | why it is there: anchor, rule, site, event, mood | `creature_why_text` (14.3) |
| P6-09 site plans | the occupant of each site, to lay out the place around it | `occupant_of` |
| 3D track | moods per cell and year, cores (blighted waste: dead ground), foci for motes, the kind of a source for colours and hours | `LandMoodIndex::at_cell`, `mood_covers`, `foci` |
| [r2] Runtime: quests | the hook to seek each friendly creature, its giver and reason | `HookIndex`, template T26 (12a) |

The record answers "what lives here, why, and what mood lies on this ground" without replaying history.

# Part 2. Data

## 9. Data kind `creature` (`game/data/creatures/`)

Open ids (the TOML key, lower-case ASCII and `_`), **not required** (a data root without the directory has no creature kinds; the stage then writes `creature_kind` and `creature_rule` empty and no places, and the floor reports its shortfall). One file per kind.

| Field | Type | Meaning |
| --- | --- | --- |
| `name` | string(32, display name grammar) | "Hydra" |
| `plural` | string(32, the beast plural grammar) | "hydras" |
| `noun` | string(48, the monster noun grammar) | "a hydra of the deep fen"; [r3] the grammar (lower-case letters, space and `'`) requires it to begin with `a ` or `an ` and refuses `the ` (L-15); 14.3 uses it as the subject of a single creature |
| `nature` | enum `beast`, `monster`, `undead`, `spirit`, `fey`, `construct`, `warped`, `holy` | codes 1 to 8 |
| `temper` | enum `hostile`, `wary`, `friendly` | codes 1 to 3; not every creature is an enemy |
| `might` | int(1, 10000000) | for the runtime; reported |
| `group_min`, `group_max` | int(1, 64) each | how many dwell together |
| `world_max` | int(0, 64), optional, default 0 | cap per 1024² cells (6.5); 0 none |
| [r2] `quest` | enum `none`, `blessing`, `cure`, `guide`, `token`, optional, default `none` | codes 0 to 4: why a quest seeks it (12a.3) |
| `places` | array(1, 8) of rule records (10.2) | where it dwells |

Data checks (kind check `creature_values`; all failing messages joined by `; `, P6-04 L-S4's form): `group_min <a> is above group_max <b>`; [r2] `noun must begin with a, an or the` ([r3] the kind check still holds this message, but the field grammar refuses any noun without `a ` or `an ` first, with the grammar's message, so it is never reached; L-15); [r2] `quest needs temper friendly`; [r2] `a friendly kind needs a quest`; per rule (10.4). [r3] A creature's biome key that is not in the biome set is reported by `src/history/data_checks.cpp`; the 10.4 messages name `places[<i>]` with i 0-based, and `min_cells` is flagged only when given (T-5).

## 10. Rules

### 10.1 Anchor words

`battlefield`, `barrow`, `tomb`, `fortress`, `mine`, `lair`, `den`, `temple`, `shrine`, `sanctum`, `tower`, `relic`, `wild`, `crossing`, [r2] `heart` (codes 1 to 15, 5).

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
| [r2] `sources` | array(0, 26) of source keys (below) | `heart` only: the heart's mood source is listed |

[r2] Source keys, codes 1 to 26 of 4.1 in order: `blight`, `horror_land`, `dark_sanctum`, `hold_lost`, `cursed_relic`, `cursed_relic_rest`, `restless_dead`, `fae_wood`, `fae_town`, `fae_refuge`, `tower`, `fair_relic`, `ring`, `grove`, `spring`, `sacred_shrine`, `old_temple`, `blessing`, `dark_sack`, `butcher_field`, `overrun`, `dark_temple`, `profane_shrine`, `curse`, `dark_court`, `lingering_evil`.

The cell filters are `biomes`, `height_*`, `rock`, `timber_min`, `water`, `mood`, `focus`; they apply at the anchor's cell for every anchor ([r2] at the heart's centre for anchor 15).

### 10.3 Filters as stored (`creature_rule`, 13.3)

`biomes` a mask, bit b for biome code b (codes 1 to 62); `rock` a mask, bit (character code + 1); `water` 0 any … 5 coast; `mood` 0 any, 1 none, 2 corrupted, 3 enchanted, 4 hallowed, 5 blight_core; `focus` 0 any, 1 ring, 2 grove, 3 spring; `camp` 0 any, 1 good, 2 neutral, 3 evil, 4 not_evil; `profane` 0 any, 1 no, 2 yes; `prize` a mask, bit c for class c (5); [r2] `sources` a mask, bit s for source code s (0 = no condition). Defaults resolved (a wild rule stores `water` 1).

### 10.4 Rule checks (messages prefixed `places[<i>]: `)

`height_min <a> is above height_max <b>`; `biome <key> is not a biome`; `biome <key> has code <c> above 62`; `focus needs mood enchanted`; `prize needs a dungeon anchor` (anchors 2 to 8, 10, 12; at 2, 3 and 8 it matches only sites with a dungeon row); `camp needs a temple, shrine, sanctum or relic anchor`; `profane needs a shrine anchor`; `strength_min needs a battlefield, barrow or mine anchor`; `min_cells needs the wild anchor`; [r2] `sources needs the heart anchor`; [r2] `source <key> is not a source`; `two rules of one anchor with the same filters`.

## 11. Shipped roster ([r2] 29 kinds) and tuning

### 11.1 Roster

Places as rules (`;` separates rules; w weight; filters in brackets). Biome groups: **wood** = `temperate_forest`, `wet_woodland`; **fen** = `fen`, `marsh` (both biomes in the data wherever the table says fen). [r3] The table is the shipped data as built, after the calibration (values marked ‡ moved from r2's within their † bounds; 11.1b); 11.1a lists every change from r1 to r2.

| Key, name | Nature, temper, might, group, cap, [r2] quest | Places | Why |
| --- | --- | --- | --- |
| `barrow_wight` Barrow wight | undead, hostile, 600, 1–3, [r2] cap 5 | barrow w600 [strength_min 400]; tomb [r2] w150 | the old dead of great battles and old graves |
| `ghoul` Ghoul | monster, hostile, 400, 3–8, [r2] cap 6 | battlefield w500 [strength_min 1000]; fortress w300; barrow w200 | corpse-eaters where many fell |
| `carrion_crow` Great carrion crow | beast, wary, 80, 6–20 | battlefield w800 [strength_min 200]; fortress w100 | birds grown too large on the dead |
| `walking_thorn` Walking thorn | warped, hostile, 900, 1–4 | wild w600 [mood corrupted, biomes wood heath, min_cells [r2] 8]; sanctum w200 [camp evil]; [r2] heart w700 [mood corrupted, biomes wood heath] | trees twisted by evil that walk |
| `blight_hound` Blight hound | warped, hostile, 500, 3–6 | wild w800 [mood blight_core, min_cells 8]; wild w300 [mood corrupted, min_cells 16]; den w400 [mood corrupted]; lair w200 [mood corrupted]; [r2] heart w800 [mood blight_core]; [r2] heart w300 [mood corrupted] | beasts warped by the blight |
| `tree_warden` Tree warden | spirit, wary, 3000, 1, [r2] cap ‡4 | [r2] heart w500 [mood enchanted, focus grove]; [r2] heart w400 [mood enchanted, focus ring]; wild w200 [biomes wood, timber_min 200, min_cells 400] | old forests, faerie ones above all |
| `unicorn` Unicorn | fey, friendly, 1500, 1, cap [r2] 1, [r2] cure | [r2] heart ‡w300 [mood enchanted, focus grove]; [r2] heart ‡w150 [mood hallowed, biomes wood]; [r2] wild w100 [mood enchanted, biomes wood, min_cells 64] | the heart of an enchanted wood |
| `white_stag` White stag | fey, friendly, 300, 1, cap 1, [r2] guide | wild ‡w100 [mood enchanted, min_cells 16]; wild w100 [biomes wood, timber_min 200, min_cells 256]; [r2] heart ‡w150 [mood enchanted, focus ring] | the one white stag of the world's oldest wood |
| [r2] `firebird` Firebird | holy, friendly, 1200, 1, cap 1, blessing | heart ‡w1000 [mood hallowed, sources sacred_shrine old_temple]; shrine ‡w1000 [camp good, profane no]; wild ‡w400 [mood hallowed, min_cells 4] | a bird of the god's fire on hallowed ground |
| [r2] `spring_nymph` Spring nymph | fey, friendly, 400, 1, cap 1, token | heart w500 [mood enchanted, focus spring]; wild w100 [water lake_shore, biomes wood, min_cells 8] | the keeper of a hidden spring |
| `wisp` Wisp | spirit, wary, 50, 2–6 | wild w500 [biomes fen, min_cells 64]; [r2] heart w500 [mood enchanted, focus spring]; crossing w200 [biomes fen] | lights over fen water |
| `hydra` Hydra | monster, hostile, 4000, 1, cap 2 | wild w300 [biomes fen, min_cells 512]; lair w400 [biomes fen] | great fens |
| `fen_hag` Fen hag | monster, hostile, 1200, 1–3 | wild w400 [biomes fen wet_woodland, min_cells 128]; sanctum w200 [biomes fen wet_woodland]; fortress w200 [biomes fen] | hags of the fens |
| `drowned_dead` Drowned dead | undead, hostile, 500, 3–8, [r2] cap 4 | crossing w600; battlefield [r2] w200 [biomes fen, strength_min 500] | those lost at a broken bridge or in a fen battle |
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
| `forsaken_warden` Forsaken warden | holy, wary, 2500, 1 | temple w500 [camp not_evil, prize relic offerings]; shrine w400 [camp good, profane no]; [r2] heart w600 [mood hallowed, sources sacred_shrine old_temple] | a guardian the god left behind |
| `relic_thrall` Relic thrall | warped, hostile, 800, 2–6 | relic w1000; [r2] heart w800 [mood corrupted, sources cursed_relic] | creatures slowly changed by an evil relic |
| `deep_crawler` Deep crawler | monster, hostile, 900, 2–5 | mine w600 | what moves into an empty mine |
| `great_bat` Great bat | beast, wary, 60, [r2] 4–12 | mine w400; lair w200; wild w100 [rock buttress jointed, min_cells 64] | caves and crags |
| `shade` Shade | spirit, hostile, 700, 1–3 | sanctum w600 [camp evil]; fortress w200 [mood corrupted]; wild w100 [mood corrupted, min_cells 16]; [r2] heart w600 [mood corrupted, sources dark_sanctum dark_temple profane_shrine curse dark_court]; [r2] heart w300 [mood corrupted] | dark sanctums and corrupted ruins |

[r2] Two of 29 are undead (both capped); four are friendly, seven wary. Names, plurals and nouns are data and may change without touching a rule (Q-P6-08a-1). The `noun` of each is written by the engineer within the grammar and begins with `a ` or `an ` ([r3] L-15). [r3] **As shipped: 29 files in `game/data/creatures/`**, one per kind of the table.

### 11.1a [r2] Data changes from r1 (the engineer applies exactly; the calibration may then move only the values marked † within the bound given)

| Kind | Field | r1 | r2 | Bound † |
| --- | --- | --- | --- | --- |
| `barrow_wight` | `world_max` | 0 | 5 | † 3 to 8 |
| `barrow_wight` | `places[2]` (tomb) `weight` | 300 | 150 | † 50 to 300 |
| `drowned_dead` | `world_max` | 0 | 4 | † 3 to 6 |
| `drowned_dead` | `places[2]` (battlefield) `weight` | 400 | 200 | |
| `ghoul` | `world_max` | 0 | 6 | † 4 to 10 |
| `great_bat` | `group_min`, `group_max` | 8, 30 | 4, 12 | |
| `animated_armour` | `plural` | `animated armours` | `suits of animated armour` | |
| `tree_warden` | `world_max` | 0 | 6 | † 4 to 10 |
| `tree_warden` | `places[1]` | wild w500 [mood enchanted, biomes wood] | heart w500 [mood enchanted, focus grove] | |
| `tree_warden` | `places[2]` | wild w200 [biomes wood, timber_min 200, min_cells 400] | heart w400 [mood enchanted, focus ring] | |
| `tree_warden` | `places[3]` | — | wild w200 [biomes wood, timber_min 200, min_cells 400] (r1's `places[2]`) | |
| `unicorn` | `world_max` | 2 | 1 | |
| `unicorn` | `quest` | — | `cure` | |
| `unicorn` | `places` | wild w600 [mood enchanted, focus grove, min_cells 1]; wild w150 [mood hallowed, biomes wood, min_cells 4] | heart w600 [mood enchanted, focus grove]; heart w300 [mood hallowed, biomes wood]; wild w100 [mood enchanted, biomes wood, min_cells 64] | † weights 50 to 1000 |
| `white_stag` | `quest` | — | `guide` | |
| `white_stag` | `places[1]` `weight` | 400 | 200 | † 50 to 600 |
| `white_stag` | `places[3]` | — | heart w300 [mood enchanted, focus ring] | † 50 to 1000 |
| `wisp` | `places[2]` | wild w400 [mood enchanted, focus spring, min_cells 1] | heart w500 [mood enchanted, focus spring] | |
| `forsaken_warden` | `places[3]` | wild w100 [mood hallowed, min_cells 4] | heart w600 [mood hallowed, sources sacred_shrine old_temple] | † 300 to 1000 |
| `walking_thorn` | `places[1]` `min_cells` | 16 | 8 | |
| `walking_thorn` | `places[3]` | — | heart w700 [mood corrupted, biomes wood heath] | † 300 to 1000 |
| `blight_hound` | `places[5]`, `places[6]` | — | heart w800 [mood blight_core]; heart w300 [mood corrupted] | † second 100 to 600 |
| `shade` | `places[4]`, `places[5]` | — | heart w600 [mood corrupted, sources dark_sanctum dark_temple profane_shrine curse dark_court]; heart w300 [mood corrupted] | † second 100 to 600 |
| `relic_thrall` | `places[2]` | — | heart w800 [mood corrupted, sources cursed_relic] | |
| `firebird` (new file) | all | — | as 11.1; `noun` "a firebird of the hallowed ground", `plural` "firebirds" | † weights 50 to 1000 |
| `spring_nymph` (new file) | all | — | as 11.1; `noun` "a nymph of the hidden spring", `plural` "spring nymphs" | † weights 50 to 1000 |
| every kind | `noun` | as shipped | unchanged; each already begins with `a ` | |

### 11.1b [r3] The calibration as built (three sweeps of seeds 0 to 99, before L-10)

| Kind or field | r2 | Shipped | Bound † |
| --- | --- | --- | --- |
| `fill_heart_enchanted` (11.3) | 450 | 650 | 300 to 1000 |
| `tree_warden` `world_max` | 6 | 4 | 4 to 10 |
| `white_stag` `places[1]` (wild, enchanted) `weight` | 200 | 100 | 50 to 600 |
| `white_stag` `places[3]` (heart, ring) `weight` | 300 | 150 | 50 to 1000 |
| `firebird` heart, shrine, wild `weight` | 500, 300, 100 | 1000, 1000, 400 | 50 to 1000 |
| `unicorn` heart (grove), heart (hallowed) `weight` | 600, 300 | 300, 150 | 50 to 1000 |

Every other value as 11.1a, 11.2 and 11.3. After L-10 the integrator measured the carrion crow at 102 per mille against CT4's 100 and changed no value (L-12 reads the bound as 105). The friendly weights now decide only where a friendly kind is placed, not which kinds a world gets (L-10).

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
| `temple_base`, `temple_unit`, `temple_max` | as N2's | 4, 100, 12 | H2 and [r2] C11 radius by span |
| `bless_radius` | int(1, 64) | 6 | H3 |
| [r2] `dark_temple_years` | int(1, 12000) | 300 | C11 († 100 to 600) |
| [r2] `profane_radius` | int(1, 64) | 5 | C12 |
| [r2] `curse_radius` | int(1, 64) | 6 | C13 |
| [r2] `court_radius` | int(1, 64) | 4 | C14 |
| [r2] `corrupt_floor` | int(0, 64) | 3 | 4.8 (P-2; not moved by calibration) |

[L-1, r2] 31 fields. Data check `moods_radii`: `fae_town_base <a> is above fae_town_max <b>`, `temple_base …`, and `blight_core_permille_1 <a> is above blight_core_permille_2 <b>`, `_2` above `_3`. [audit A3, as built] The readers refuse meta that fails `moods_radii` as `meta_value_invalid`.

### 11.3 Tuning `derive.creatures` (`game/data/derive/creatures.toml`)

| Field | Type | Shipped | Meaning |
| --- | --- | --- | --- |
| `patch_cells` | int(8, 128) | 32 | 512 m patches |
| `town_clear_cells` | int(0, 256) | 16 | clear cells (2) |
| `kind_gap_cells` | int(0, 1024) | 24 | 6.1 |
| `fill_battlefield`, `fill_barrow`, `fill_tomb`, `fill_fortress`, `fill_mine`, `fill_lair`, `fill_den`, `fill_temple`, `fill_shrine`, `fill_sanctum`, `fill_tower`, `fill_crossing`, `fill_wild` | int(0, 1000) each | 150, [r2] 300 (r1 400), 600, 500, [r2] 900 (r1 700), [r2] 850 (r1 700), 1000, 600, 300, 600, 700, 300, 60 | per mille, 6.2 to 6.4; † barrow 200 to 400, mine 700 to 1000, lair 700 to 1000, wild 40 to 100 |
| `successor_permille` | int(0, 1000) | 600 | role 2 chance |
| `prize_fit_permille` | int(1000, 10000) | 3000 | 6.1 |
| `new_kind_permille` | int(1000, 10000) | 2000 | 6.1 († 1500 to 4000) |
| `river_class_min` | int(1, 15) | 3 | `water` river |
| `lake_cells_min` | int(1, 1000000) | 64 | `water` lake, lake_shore |
| `bridge_river_class` | int(1, 15) | 4 | 5.1 |
| `floor_places`, `floor_kinds`, `floor_gentle` | int(0, 1000), int(0, 64), int(0, 64) | 12, 6, 1 | 6.6 |
| [r2] `fill_heart_corrupted`, `fill_heart_enchanted`, `fill_heart_hallowed` | int(0, 1000) each | 700, [r3] 650 (r2 450), 700 | 6.3a († each 300 to 1000) |
| [r2] `friendly_min`, `friendly_max` | int(0, 64) each | 1, 2 | 6.5a (P-1; not moved by calibration) |

[L-1, r2] 30 fields. [r2] Data check `creatures_friendly`: `friendly_min <a> is above friendly_max <b>`. Calibration (21) may move only the † values, within their bounds. [r3] `CreaturesTuning{}` equals the file (650 in the header, the reference and the data).

Both ids are required in every data root that has the kind `derive` (the test roots `geo`, `geo-small`, `worldgen/tests/data/routes`, `sites`, `marks`, `prizes`, … gain the shipped files; `worldgen/tests/data/creatures` the fixture of 23.4). Loader messages as P6-04 10. [r3] As built, the shipped copies are in `geo`, `geo-small`, `ferry`, `marks`, `rock`, `rock/forced`, `rock/plain`, `routes` and `sites`; `ferry` also holds a copy of `creatures/` (the ferry root must be the shipped data with `bridge_cells` 0).

# Part 3. Schema, readers and checks

## 12. Streams

| # | Name | Key (w0, a, b, k) | Section |
| --- | --- | --- | --- |
| 173 | `derive.moods.focus` (K_F) | (1, region, j, 0) | 4.4 |
| 174 | `derive.creatures.fill` (K_P) | (1, site, 0, 0), (2, road, run, 0), (3, patch, 0, 0), [r2] (4, mood row, 0, 0) | 6.2 to 6.4 |
| 175 | `derive.creatures.kind` (K_K) | the same keys; [r3] and (5, kind id, 0, 0), the friendly order (L-10) | 6.2, [r3] 6.5a |
| 176 | `derive.creatures.count` (K_N) | the same keys (not 5) | 6.2 |

Appended to the registry (176 streams). Keyed only; no earlier draw moves. [r2] The corrupted floor, the friendly cap and floor and T26 draw nothing; [r3] the friendly pass draws only its order (one draw per friendly kind on stream 175) and nothing for the place itself. `chance(d, f)` takes `d mod 1000` of the whole 64-bit draw (T-6).

## 12a. [r2] Quest template T26 `creature_sought` (P-1: "a quest reason to seek them")

### 12a.1 Stage order

`hooks` moves to run last, after `creatures` (3). Its inputs gain `creature_kind` and `creature_place` (committed rows). It reads no table of `rock`, `plans` or `moods`, so **every row of templates 1 to 25, every chronicle and every meta key of 0.56.0 is unchanged**; T26 is computed **after the floor of P6-07 7.2** and is not counted in its n or K, in `hooks.floor_added`, `hooks.floor_short` or `hooks.variety_short`. Rows sort by template first (P6-07 9.2), so T26 rows take the ids after every 0.56.0 row. [r3] As built, the floor's template loop is pinned to the first 25 templates (not `HOOK_TEMPLATE_COUNT`), and T26 runs after it. A dropped T26 row (N = 0) still counts in `hooks.skipped` and a row past the cap in `hooks.capped` (12a.2); only the floor's counts leave T26 out (L-13, T-24).

### 12a.2 The template (P6-07 6 form)

| # | key | class | form | target | params (seq: key, type) | shipped cap |
| --- | --- | --- | --- | --- | --- | --- |
| 26 | `creature_sought` | R (1) | find | creature place **13** | 1 kind 0; 2 reason 0; 3 mood 0; 4 site 9 | 2 |

- **Type 13** `creature place` (`creature_place.id`) is a new stage-only entity type, beside 11 road and 12 chronicle (P6-07 5.1).
- **Source**: `creature_place` rows p, ascending id, whose kind has `temper` friendly.
- **Condition at E**: none beyond the row (a place is a fact at E).
- **Giver**: N(p's cell, 0), the nearest standing town (P6-07 2), with `fallback` 0; N = 0: dropped, `hooks.skipped` +1. [r3] As built, the smallest squared distance over the standing towns in ascending id, a tie keeping the smaller id. [r4] **Later rows** (P-4, L-18 (c), L-20, E-21): the first row is the first candidate p, in ascending id, that has a giver (a place dropped for N = 0 does not count; the cap is applied after the giver is chosen, so a row past the cap still counts). Every later candidate takes N(p's cell, first giver), the nearest standing town other than the first row's giver, with the same metric and tie rule; when that is 0 (the world has one standing town) it keeps N(p's cell, 0). The event fallback below follows the new giver. With the shipped `friendly_max` 2 only the second row is affected; only a hand-made cap of 0 could tell "first candidate" from "first written row" (audit R4-A1).
- **Target** (13, p.id). **Place**: p's site when p.`site` ≠ 0 (P6-07 5.3's site form: [r3] the site's region and cell, not the creature row's; T-25), else p's (`region`, `x`, `y`) with `site` 0 and `settlement` 0.
- **Event**: p.`event` when ≠ 0, else the giver's `founding_event` (a wild place on a rule with no mood has `event` 0; the giver's town then remembers the tale). `year` = that event's year.
- **Params**: kind = p.`kind`; reason = the kind's `quest` code (12a.3); mood = p.`mood`; site = p.`site`.
- **Rank**: p.id. Cap from data; `hooks.capped` counts rows past it (none while `friendly_max` ≤ cap).
- **Left to the runtime**: who asks, the trial on the way, what the creature gives.

### 12a.3 Reasons (data field `quest`; Q-P6-08a-6)

| Code | Word | Kind | Reason (one line) |
| --- | --- | --- | --- |
| 1 | `blessing` | firebird | a feather from its fire blesses its bearer and wards off the dead for a season |
| 2 | `cure` | unicorn | the touch of its horn cures a wasting sickness, plague or blight-rot, that no healer can |
| 3 | `guide` | white stag | who follows it is led to a place long lost (the runtime picks one of the world's lost relics or ruins) |
| 4 | `token` | spring nymph | a token from her spring is honoured by the faerie folk and opens the veil to its bearer |

### 12a.4 Data, readers and report

- **Data**: `game/data/quest_hooks/creature_sought.toml` (`number` 26, `title` "A creature to seek", `form` "find", `cap` 2). Every data root that holds a copy of `quest_hooks/` (`geo`, `geo-small`, `ferry`, `worldgen/tests/data/hooks`) gains the file (a compiled template without a file is a data error, P6-07 8.1). `floor_templates` stays int(0, 25).
- **Rows**: `quest_template` gains row 26 and `quest_template_param` its four rows; `quest_hook` gains one row per friendly place (1 or 2), `quest_hook_param` four per row. No other row of the four tables moves.
- **Reader checks** (P6-07 12, amended): H2 expects templates 1 to **26**; H4 resolves type 13 against `creature_place` and requires the hook's cell to be the place's (site cell when `site` ≠ 0); H6 for T26: the target is a place of a friendly kind; H8 recomputes T26 after the floor. `HookIndex::load` reads `creature_kind` and `creature_place` (rows, not `CreatureIndex`). [r3] H6's set of held places also records a dropped place (N = 0) with its own event, so a hand-made T26 row for a dropped place fails H8, not H6 (E-16). The P6-07 grid adapter passes 26 templates, T26 with cap 1 (no creature rows, so no T26 row).
- **World report** `[quest_hooks]` (P6-07 13): `templates` 26; `by_template` gains a 26th field; `hooks`, `templates_present`, `by_class` (ready), `givers` (settlement) and `dungeons_hooked` (when a friendly place is at a dungeon site; firebird at a shrine is not) may move; no other line.
- **Viewer**: the Hooks tab lists T26 with its data title; a type-13 target links to the place's cell. [r3] As built, the target is named by its kind's noun (count 1) or `<count> <plural>`, and the line reads `<town> -> <creature>` (check Q5, 19).

## 13. Schema 33

### 13.1 DDL (hard rule 7)

Every table of schema 32 unchanged. Four tables, created last, in this order ([r2] two columns added inside schema 33, marked; the stage is unmerged, so no version bump):

```sql
CREATE TABLE land_mood (id INTEGER PRIMARY KEY, mood INTEGER NOT NULL, source INTEGER NOT NULL, parent INTEGER NOT NULL, region INTEGER NOT NULL, x INTEGER NOT NULL, y INTEGER NOT NULL, radius INTEGER NOT NULL, core INTEGER NOT NULL, ground INTEGER NOT NULL, from_year INTEGER NOT NULL, to_year INTEGER, event INTEGER NOT NULL, cause INTEGER NOT NULL, strength INTEGER NOT NULL) STRICT
CREATE TABLE creature_kind (id INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, name TEXT NOT NULL, plural TEXT NOT NULL, noun TEXT NOT NULL, nature INTEGER NOT NULL, temper INTEGER NOT NULL, might INTEGER NOT NULL, group_min INTEGER NOT NULL, group_max INTEGER NOT NULL, world_max INTEGER NOT NULL, quest INTEGER NOT NULL) STRICT
CREATE TABLE creature_rule (kind INTEGER NOT NULL, seq INTEGER NOT NULL, anchor INTEGER NOT NULL, weight INTEGER NOT NULL, biomes INTEGER NOT NULL, height_min INTEGER NOT NULL, height_max INTEGER NOT NULL, rock INTEGER NOT NULL, timber_min INTEGER NOT NULL, water INTEGER NOT NULL, mood INTEGER NOT NULL, focus INTEGER NOT NULL, camp INTEGER NOT NULL, profane INTEGER NOT NULL, prize INTEGER NOT NULL, strength_min INTEGER NOT NULL, min_cells INTEGER NOT NULL, sources INTEGER NOT NULL, PRIMARY KEY (kind, seq)) STRICT, WITHOUT ROWID
CREATE TABLE creature_place (id INTEGER PRIMARY KEY, kind INTEGER NOT NULL, role INTEGER NOT NULL, anchor INTEGER NOT NULL, rule INTEGER NOT NULL, site INTEGER NOT NULL, ref INTEGER NOT NULL, region INTEGER NOT NULL, x INTEGER NOT NULL, y INTEGER NOT NULL, count INTEGER NOT NULL, event INTEGER NOT NULL, mood INTEGER NOT NULL, floor INTEGER NOT NULL) STRICT
```

[r2] New columns: `creature_kind.quest` (last), `creature_rule.sources` (last). [r3] Added inside schema 33 with no version bump, since 33 was not on `main` (28 item 8); the empty-table hashes of `creature_kind` and `creature_rule` moved with them in the goldens of worlds without creatures (L-16). Row order: `land_mood` ascending id (4.6); `creature_kind` ids 1 … n in ascending byte order of `key`; `creature_rule` ascending (`kind`, `seq`), `seq` 1 … the rule's 1-based place in `places`; `creature_place` ascending id (7.2). Empty in a world without the stage that writes them (`land_mood`: `moods`; the other three: `creatures`). The empty world grows by [r3] six pages, to 81 (331,776 bytes; r1 said four). `SCHEMA_VERSION`, `PRAGMA user_version`, `meta.schema_version` 33; readers refuse 32. `schema.md` gains the DDL, codes and a changelog row (P6-05's missing `land_mark` DDL may be added in the same edit).

### 13.2 Codes

`land_mood.mood` 1 to 3; `source` 1 to [r2] 26 (4.1); `ground` 0, 1; `radius` 0 to 128; `core` 0 to `radius`. `creature_kind.nature` 1 beast … 8 holy; `temper` 1 hostile, 2 wary, 3 friendly; [r2] `quest` 0 none, 1 blessing, 2 cure, 3 guide, 4 token. `creature_rule.sources` [r2] a mask of bits 1 to 26. `creature_place.role` 1 tenant, 2 successor, 3 haunt, 4 wild, 5 crossing, [r2] 6 heart; `anchor` 1 to [r2] 15; `floor` 0, 1. [r2] `quest_hook.target_type` and `quest_template.target_type` may hold 13 (creature place). No code of an existing column changes otherwise.

### 13.3 Meta keys

[L-1, r2] `moods.<field>` for the 31 fields of 11.2, `moods.foci_short`, `moods.bless_unplaced`, [r2] `moods.curse_unplaced`, `moods.court_unplaced`, `moods.corrupt_floor_added`, `moods.corrupt_floor_short` (37 keys, in every world that ran `moods`); `creatures.<field>` for the 30 fields of 11.3, `creatures.floor_added`, `creatures.floor_short_places`, `creatures.floor_short_kinds`, `creatures.floor_short_gentle`, [r2] `creatures.friendly_short` (35 keys, in every world that ran `creatures`). Canonical decimal, in key order; missing or not canonical is `meta_value_invalid`. The reader recomputes from them and the stored rule rows. [r2] The hooks meta keys are unchanged (T26's cap is data).

### 13.4 `hash --detail` lines that move

Against 0.56.0 on the same seed: `file`, `schema`, `table meta`, the four new `table` lines and [r2] `table quest_template`, `table quest_template_param`, `table quest_hook`, `table quest_hook_param` (T26 rows appended; 12a.1). **No other line moves** (`dungeon`, `dungeon_prize`, `derived_site`, `site_layout`, `event_site`, `land_mark`, `road`, the plan tables, `chronicle`, every layer, every history table). Both history reports differ only in `generator_version`. [r2] A row test (23.2 item 7) compares the 0.56.0 rows of the four hooks tables with templates 1 to 25 against the new world's.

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
                                          // "ring", "grove", "spring", "sacred shrine", "old temple", "blessing",
                                          // [r2] "dark sack", "butcher's field", "overrun", "dark temple", "profane shrine",
                                          // "curse", "dark court", "lingering evil"
std::string_view mood_source_key(int);    // [r2] the data keys of 10.2
```

Sorted vectors and a bounding-box list as `LandMarkIndex`; no unordered container.

### 14.2 `CreatureIndex` (`worldgen/inspect/creature_index.hpp`)

```cpp
struct CreatureKindRow { std::int64_t id; std::string key, name, plural, noun; int nature, temper; std::int64_t might; int group_min, group_max, world_max, quest; };
struct CreatureRuleRow { std::int64_t kind; int seq, anchor, weight; std::int64_t biomes; int height_min, height_max, rock, timber_min,
                         water, mood, focus, camp, profane; std::int64_t prize, strength_min; int min_cells; std::int64_t sources; };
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
    std::vector<std::int64_t> friendly() const;      // [r2] places of friendly kinds, ascending id (1 or 2)
    Occupant occupant_of(std::int64_t site) const;   // a tenant or successor place, else the dungeon's inhabitant, else none
};
std::string_view creature_nature_word(int);   // "beast", "monster", "undead", "spirit", "fey", "construct", "warped", "holy"
std::string_view creature_temper_word(int);   // "hostile", "wary", "friendly"
std::string_view creature_anchor_word(int);   // 10.1
std::string_view creature_role_word(int);     // "tenant", "successor", "haunt", "wild", "crossing", [r2] "heart"
std::string_view creature_quest_word(int);    // [r2] "none", "blessing", "cure", "guide", "token"
std::string creature_why_text(const CreatureIndex&, const SiteIndex&, const LandMoodIndex&, const RoadIndex&,
                              const history::LoadedHistory&, const CreaturePlaceRow&);   // [r2] names need roads and history
```

Places exist at every year shown (they describe the land at E); the viewer shows them at every year from the latest of `event`'s year and the site's `origin_year`. [r3] As built, `CreatureIndex::shown_from(id)` gives that year (computed at load, from a history site or a derived site; 0 in a `from_rows` index), and both `draw_creature_glyphs` and the viewer draw a place only from it, so `render --markers --year Y` and the viewer agree. `CreatureIndex::load` reloads the land moods only when no `LandMoodIndex` is given. The why phrases are resolved at load: the four-argument `creature_why_text(index, …)` is the real one and the six-argument form above delegates to it (E-18); `inspect::creatures_listing` gives the lines of 17.1.

### 14.3 [r2] `creature_why_text` (F6)

One line, ASCII, ending with `.`, no entity tags (`s123`, `e123`, `a123`, `r123` never appear):

`<subject> (<temper word>), <role phrase>[, <mood phrase>][, after <successor phrase>][ (floor)].`

- **Subject** (one capital rule for single and group): count 1: the kind's `noun`; count ≥ 2: `<count> <plural>` (decimal). Then the first character of the line is upper-cased when it is a letter (a digit stays). So `A griffin of the high crags (wary), …` and `3 griffins (wary), …`.
- **Where** W(s) of a site s: `of <settlement name>` when s's `settlement` > 0, else `in <region name at E>` (2) of the site's region.
- **Role phrase** by anchor:

| Anchor | Phrase |
| --- | --- |
| battlefield | `on the battlefield of <battle year> <W>`, W from the battle event's `settlement` (> 0: `near <settlement name>`) else `in <region name at E>` |
| barrow | `at a barrow of the battle of <battle year> <W>` (its origin battle, as battlefield) |
| tomb | `at a tomb <W(s)>` |
| fortress, mine, lair, den, temple, sanctum, tower | `in the <fallen fortress | abandoned mine | old lair | den | fallen temple | sanctum | abandoned tower> <W(s)>` |
| shrine | `at the <sacred | profane> shrine <W(s)>` (`profane` value) |
| relic | `drawn to <artifact name> <W(s)>` |
| wild | `in the wilds of <region name at E> (<biome name>[, <h> m][, <rock character> rock])`; h when the rule has a height filter, rock when it has a rock filter |
| crossing | `at the broken bridge on the road from <A> to <B>` (the road's two settlement names); when either is 0: `at a broken bridge in <region name at E>` |
| heart | focus: `at a fae <ring | grove | spring> in <region name at E>`; C1: `in the heart of a blight in <region name at E>`; else `on <mood word> ground of the <source word> in <region name at E>` |

- **Mood phrase** (not for a heart; when `mood` ≠ 0): `on <mood word> ground (<source word>)`, or `in the heart of a blight`, or `at a fae <ring | grove | spring>`.
- **Successor phrase**: `the <beast plural>` for type 6, `<the drawn kind's noun>` for type 7 (as r1). [r3] As built, `the beasts` when the beast row is missing and `a monster` when the monster kind is missing. Region names at E are taken for the place's region (T-30); a wild place's height is `height_mm div 1000` at its cell.
- Examples: `A unicorn of the enchanted wood (friendly), at a fae grove in Elmwold.`; `3 griffins (wary), in the old lair of Tor Ezra.`; `5 ghouls (hostile), on the battlefield of 4211 near Kaldmoor, on corrupted ground (butcher's field).`
- Integers only; the text is part of the viewer, report and CLI contract.

## 15. Reader checks

### 15.1 `land_mood_tables_problem` (`mood_checks.cpp`), in order, prefix `land_mood: `

| # | Check | Message |
| --- | --- | --- |
| LD0 | rows only when `moods` ran; then a history and land marks exist | `rows in a world without moods` |
| LD1 | ids 1, 2, … ascending, no gap | `md<id> is out of place` |
| LD2 | `mood` 1 to 3 and the mood of `source`; `source` 1 to [r2] 26; `radius` 0 to 128; 0 ≤ `core` ≤ `radius`, `core` > 0 only for C1; `ground` 1 only for N1; `region` a region id; (x, y) inside; `to_year` NULL or > `from_year`; `strength` ≥ 0 | `md<id> has a bad value` |
| LD3 | `parent` 0 except F1 to F3, whose parent is a smaller id of source N1 with the same `region` | `md<id> has a bad parent` |
| LD4 | point row: `radius` ≥ 1, `region` the layer at (x, y); region row: `radius` 0 at the region's seed | `md<id> has a bad place` |
| LD5 | the rows are exactly the intents of 4 with the meta tuning, the stream-173 draws, [r2] the floor of 4.8 and the order of 4.6 | `<source word> <cause> has <n> moods`; `md<id> has bad values`; `rows out of order at md<id>` |
| LD6 | `moods.foci_short`, `moods.bless_unplaced`, [r2] `moods.curse_unplaced`, `moods.court_unplaced`, `moods.corrupt_floor_added`, `moods.corrupt_floor_short` equal the recomputation | `meta: moods.<key> is <v> and does not fit the moods` |
| [r2] LD7 | rows of mood 1 holding at E number at least `corrupt_floor`, or `moods.corrupt_floor_short` > 0 | `fewer than <n> corrupted moods` |

[r3] LD7 is never the first error of a corrupt copy, since LD5 and LD6 recompute the floor and its counters first; it stays a stated check and is tested through its own function (`corrupt_floor_problem`; L-13, T-23). The readers refuse meta that fails `moods_radii` as `meta_value_invalid`, naming the first field of the first bad pair (audit A3).

### 15.2 `creature_tables_problem` (`creature_checks.cpp`), prefix `creature: `

| # | Check | Message |
| --- | --- | --- |
| CP0 | rows of the three tables only when `creatures` ran; then `moods` ran | `rows in a world without creatures` |
| CP1 | `creature_kind` ids 1 … n ascending `key`; values in 9's ranges, `group_min` ≤ `group_max`; [r2] `quest` 0 to 4, ≠ 0 exactly for `temper` 3 | `kind k<id> is out of place` / `kind k<id> has a bad value` |
| CP2 | `creature_rule`: every kind has 1 to 8 rules, `seq` 1 …; values in 10.3's ranges; 10.4's checks hold ([r2] `sources` only on anchor 15, bits 1 to 26) | `rule k<kind>.<seq> has a bad value` |
| CP3 | `creature_place` ids contiguous ascending; `kind` exists; `rule` is a rule of that kind whose `anchor` equals `anchor`; `role` 1 to [r2] 6; `count` in [`group_min`, `group_max`] (= `group_min` when `floor` 1) | `place p<id> has a bad value` |
| CP4 | place: (x, y) inside, `region` the layer there; a site anchor names an existing site of the anchor's kind at its cell; a crossing names an ended road whose chain holds the cell; wild, crossing and [r2] heart have `site` 0; [r2] a heart's `ref` is a point row of 6.3a holding at E whose centre is the place's cell | `place p<id> has a bad place` |
| CP5 | role: as 5.2 against the stored `dungeon` row; never on `inhabitant_type` 1 to 5; successor not `undead`; one place per site and per cell | `place p<id> has a bad role` |
| CP6 | `event` and `mood` as 5 and 7.1 | `place p<id> is not explained` |
| CP7 | the rows are exactly those of 6 (all passes, draws, caps, gaps, [r2] friendly cap, floor) with the meta tuning and the stored rules | `places disagree at p<id>` (or `at the end` for a missing row) |
| CP8 | the [r2] five floor keys equal the recomputation | `meta: creatures.<key> is <v> and does not fit the places` |
| [r2] CP9 | friendly places ≤ `friendly_max`, and ≥ `friendly_min` unless `creatures.friendly_short` > 0 (run before CP7 so the first error names it) | `<n> friendly creatures` |
| [r4] CP10 | no two friendly places share a `region` (the stored column, compared by value; region 0 counts), inside the same "creatures ran" guard as CP9 (P-4, L-18 (d), E-22) | `friendly places p<a> and p<b> share region <r>` (a the smaller id) |

Both readers (the digest reader's derived path and the index `load`) give the same first error; `load` runs `land_mood_tables_problem` then `creature_tables_problem`. [r2] The order is CP0 to CP6, CP9, [r4] CP10, CP7, CP8 (eleven checks). [r4] CP7 and the hooks reader's H6 recompute the places and the T26 givers and so follow 6.1, 6.5a and 12a.2 as written.

## 16. Determinism notes (for the auditor)

- Integer arithmetic only; squares in `checked_mul`; heights through `height_mm`; no floating point anywhere, drawing included.
- Draws: streams 173 to 176, keyed by region, site, road, run, patch and [r2] mood row ids, [r3] and on stream 175 by friendly kind id (key space 5); `weighted` over lists in ascending id or index.
- [r3] The friendly order sorts (draw, kind id) pairs with `std::stable_sort` (a total key); its instance choice (pass rank, −effective weight, instance index) is total, since an instance holds at most one rule per kind. Friendly kinds are dropped from the candidates of passes S to W, so those passes make the same draws whether or not a friendly kind matches.
- Order: sources and anchors in ascending id of their table; patches ascending; [r2] hearts ascending mood row id; the floor's order total (6.6, ending in kind id); [r2] the corrupted floor's order total (4.8, ending in mark id); sorts are `std::stable_sort` on total orders.
- Sequential effects (caps, gaps, "no place yet", [r2] the friendly cap) depend only on the order above, which is fixed.
- Inputs are rows committed in the same run, read through the readers (P6-03 audit D2).
- [r2] T26 draws nothing and is ordered by place id; moving `hooks` last changes no input it reads for templates 1 to 25.
- [r4] The region rule only filters candidates before the existing draws; the held regions are a vector searched for membership only, so its order cannot matter. CP10 walks the places in ascending id. The second giver uses `nearest_town` with its `exclude` argument (integer squared distance, smaller id on a tie). Audited in the r4 delta audit: pass with advisories R4-A1 (12a.2) and R4-A2 (MSVC by CI, 32).
- No REAL column; no unordered container, pointer value, clock or thread count in any output. The lint rule `history-sequential-rng` covers `worldgen/src/derive/`.
- [r3] As audited: the fill test is `d % 1000 < f` on the unsigned 64-bit draw (spec 2), a third per-mille formula beside `history::pick(u, 1000) < p` of `sites_prizes.cpp` and history's `chance_pm`, each right for its own spec; the lint rule `history-local-chance` does not cover `derive/` (audit A6, to P6-10). MSVC is proven only by CI (A5, D-A2). `--threads 1` and the default give the same file (seeds 3, 5 and 11), and `linux-clang-release` equals `linux-gcc-release` on all 23 hash cases.

# Part 4. Report and drawing

## 17. World report v16

Header `# worldgen report v16`; every v15 line unchanged except [r2] the `[quest_hooks]` lines of 12a.4. Appended after the last v15 section, each only when its stage ran:

```
[moods]
moods = <rows>
by_mood = <c>/<e>/<h>
by_source = <1>/.../<26>
region_moods = <rows with radius 0>
foci = <F1>/<F2>/<F3>
blight_cores = <C1 rows>/<cells in some core>
ended = <rows with to_year>
covered_land_permille = <c>/<e>/<h>/<any>          (cells with region layer > 0 covered at E, x 1000 div land cells)
foci_short = <moods.foci_short>
bless_unplaced = <moods.bless_unplaced>
curse_unplaced = <moods.curse_unplaced>
court_unplaced = <moods.court_unplaced>
corrupt_floor = <moods.corrupt_floor_added>/<moods.corrupt_floor_short>
[creatures]
kinds = <creature_kind rows>/<creature_rule rows>
places = <rows>
by_role = <1>/<2>/<3>/<4>/<5>/<6>
by_anchor = <1>/.../<15>
by_temper = <hostile>/<wary>/<friendly>
by_nature = <1>/.../<8>
kinds_placed = <distinct kinds>
undead_places = <places of nature undead>
dungeons_occupied = <dungeons with occupant_of != none>/<dungeons>
dungeons_undead = <occupied dungeons whose occupant is type 5, a type 7 of a monster_kind with wake dead, or an undead creature>
mines_empty = <eligible mine dungeons with no occupant>/<eligible mine dungeons>/<all mine dungeons with no occupant>/<all mine dungeons>
lairs_empty = <eligible lair dungeons with no occupant>/<eligible lair dungeons>/<all lair dungeons (origin 5) with no occupant>/<all lair dungeons>
hearts = <heart instances (6.3a)>/<heart places>
dwellers = <F1-F3 rows covering a place>/<F1-F3 rows>/<hallowed clear-centred point rows covering a place>/<hallowed clear-centred point rows>/<corrupted clear-centred point rows covering a place>/<corrupted clear-centred point rows>
friendly = <friendly places>/<creatures.friendly_short>
floor = <floor_added>/<short_places>/<short_kinds>/<short_gentle>
```

[r2] lines are `by_source` (26 fields), `curse_unplaced`, `court_unplaced`, `corrupt_floor`, `by_role` (6), `by_anchor` (15), `mines_empty` and `lairs_empty` (four fields), `hearts`, `dwellers`, `friendly`. "Clear-centred": a point row holding at E whose centre is a clear cell (2); "covering a place": some creature place's cell is covered by the row (4.7). Zero denominators print 0. Part of the cross-platform contract. [r3] The cover count clamps a region's box to the map, as `for_cover` does (audit A4).

### 17.1 [r2] `report --creatures` (F6: the why lines from the CLI)

`worldgen-cli report --db <world.db> --creatures [--out PATH] [--force]` prints `# worldgen creatures v1`, then one line per creature place, ascending id: `p<id> <x>,<y> <why text>` (the id and cell are a listing key, not part of the why text), LF. A world without the `creatures` stage prints the header only. Failing readers give their first error as `report` does. Part of the CLI contract; not hashed by `world-hashes.sh` (its golden is in 23.5).

## 18. Drawing (`src/inspect/creatures_draw.cpp`)

- [r2] **`draw_land_moods`** (`MarkerOptions::moods`, default true), before `draw_land_marks`. Per cell, the shown mood is the first holding row covering it by priority corrupted, hallowed, enchanted, point rows before region rows, then smallest id. With the P6-06a pattern (stronger fill, edge ring, contrast rule), by P6-05 14.1's blend out = (colour × a + base × (16 − a)) div 16 per channel:
  - **fill**: every covered cell at a = 4; a hatch cell, (x − y) mod 4 = 0, at a = 8;
  - **edge ring**: a cell with some cell within cheb 2 inside the map not covered by a row of the same mood, at a = 12;
  - **contrast**: luma L = (299 R + 587 G + 114 B) div 1000; where |L(base) − L(colour)| < 48, the edge ring uses the colour with each channel div 2 (a dark ring) in place of the colour;
  - **core**: a C1 core cell where x mod 2 = 0 and y mod 2 = 0 is tinted `MOOD_COLOUR_CORE` (60, 50, 40) at a = 12;
  - colours `MOOD_COLOUR_CORRUPTED` (130, 30, 150), `_ENCHANTED` (40, 170, 150), `_HALLOWED` (230, 200, 90). Open sea (`region` 0) is untouched. Region rows (N1, C2) draw the same rules over their cells.
- **Glyph 35 `focus`**: radius 2, the cells with max(|dx|, |dy|) = 2 that are not corners, fill enchanted colour, P6-04 16.1's outline; one per focus row at its cell.
- [r2] **Creature glyphs by temper** (`MarkerOptions::creatures`, default true), each with a 1-cell outline on the 8-neighbours of the shape that are not in it:

| Glyph | Temper | Cells (dx, dy) | Fill | Outline |
| --- | --- | --- | --- | --- |
| 34 `creature_hostile` | hostile | a downward triangle: dy = −2: |dx| ≤ 3; dy = −1: |dx| ≤ 2; dy = 0: |dx| ≤ 1; dy = 1: dx = 0 | (240, 110, 20) | (0, 0, 0) |
| 36 `creature_wary` | wary | a ring: 4 ≤ dx² + dy² ≤ 9 (centre left open) | (150, 190, 230) | (0, 0, 0) |
| 37 `creature_friendly` | friendly | a star: dx = 0 and |dy| ≤ 3; dy = 0 and |dx| ≤ 3; |dx| = |dy| = 1 | (140, 230, 40) | (255, 255, 255) |

  None of these fills is a colour of the P6-04 16, P6-05 14 or P6-06a markers (the engineer checks against the colour constants and reports a clash). A place at a site is drawn at its cell + (+6, +6); wild, crossing and heart places at the cell. Ascending id ([r3] since the friendly places take ids 1 … n, every later glyph is drawn over them). [r3] Only places with `shown_from` ≤ the year drawn (14.2). `GLYPH_CREATURE` stays as an alias of `GLYPH_CREATURE_HOSTILE` (34) for the viewer (E-19). The blend truncates (`div 16`, no rounding term).
- **Overlay order** (CLI `render --markers` and the viewer): `draw_land_moods`, `draw_land_marks`, `draw_routes`, `draw_site_markers`, creature and focus glyphs, `draw_markers`. CLI options `--no-moods` and `--no-creatures` (default on).
- [r2] **Goldens that move** with the drawing: `p4-04-markers.txt` and every hash case's `markers.txt` (already moving for r1), the drawing vectors of `p6-08a-creatures.txt`, and the viewer checks MD0 and CR0 (which compare against the library). No other image golden.

## 19. The 2D viewer

[r3] As built (`docs/reviews/p6-08a-viewer-notes.md`, r1 and r2; code under `gdext/` and `game/viewer/viewer.tscn`, nothing under `worldgen/` or `gdext/src/terrain/`).

- **Load**: `HistoryState::load` reads `LandMoodIndex` after the land marks and the spellbooks, then `CreatureIndex` (with null road, rock and plan indices: the reader takes its inputs from the world); a failure leaves the rest loaded, with worldgen's code and message.
- **Mood overlay**: drawn into the map's tiles like the land marks. `HistoryState::update_land_moods` runs `draw_land_moods` for the year over black and decodes each tinted cell into one of nine tints, 3 (mood − 1) + level (level 1 fill, 2 hatch, 3 edge), plus a bit for the core; the decoding is exact (all 19 pixels over black differ, checked before decoding). `LayerMapView` applies `mood_pixel(base, code)` with the contrast rule against the real base, before the land marks, in the raster tiles and the smooth view from zoom 2. The overlay is recomputed when the set of rows holding at the year changes.
- **Markers group**: boxes `Land moods` and `Creatures` (after `Land marks`, on by default); key rows `corrupted ground`, `enchanted ground`, `hallowed ground`, `blighted waste` (edge-tint swatches), `fae focus`, and `hostile creature`, `wary creature`, `friendly creature` (glyph 37 with its white outline). Creature and focus entries come after the derived sites and before the history glyphs, hidden below zoom 0.5 with the hamlets.
- **Hover**: a creature glyph reads `creature_why_text`; [r2] a friendly place's hover adds `; sought for: <blessing|cure|guide|token>`; a heart's hover is its why text. A focus glyph reads `fae <ring|grove|spring> of the fae wood of <region name at Y>, since <from_year>` (the viewer's wording). A cell's hover adds `; mood: <mood word> (<source word>, <from_year>[ to <to_year>])` per holding row, ascending id, at most three, then `; and <k> more`, and `; blighted waste` in a core. A dungeon line whose `occupant_of` is a creature place ends with `; creatures: <why text>` (a successor's text already carries `, after …`).
- **Browser**: the browser has no site detail, so the event detail carries the lines: `creatures: <why text>`, one per place whose `event` is the event or whose `site` is one of the event's `event_site` sites, ascending place id, at every year, a link to the place's own cell (not the glyph's offset) that centres the map. [r2] The Hooks tab shows T26 rows (12a.4).
- **Headless checks** (`viewer_check_creatures.*`; L-17): **MD0** (`--expect-moods`): at three years the model's `draw_land_moods` equals the check's and the tiles equal the view's image; one cell of each mood has the check's own mood text in its hover; the box removes and restores tint, key rows, focus entries and hover line. **MD1** (`--expect-fae-wood`): a fae wood tints only woodland cells of its region, and a focus entry's fill and hover. **MD2** (`--expect-blight-core`): a core centre's hover says `blighted waste` and the core-tinted cells lie in the core. **CR0** (`--expect-creatures`): the creature entries at E equal the check's places (cell, offset, temper colour), the model's `draw_creature_glyphs` equals the check's, the box removes and restores them, and a mouse motion over a wild place's glyph at zoom 8 hits it with hover `creature_why_text` (a wild place hidden under an artifact or tower glyph is skipped for the next). **CR1** (`--expect-successor`): a successor's dungeon text ends with `; creatures: <text>` naming the tenant it followed. **CR2** (`--expect-crossing`): a crossing place at its cell (no offset) with the crossing phrase of 14.3. **CR3** (`--expect-gentle`): a wary or friendly creature's colour, hover and key row. **CR4** (with `--expect-creatures`): the browser's `creatures:` rows of the first event with a place, and the link centring the map. [r2] **CR5** (with `--expect-creatures`): one or two friendly places at E, each glyph 37 in `CREATURE_FRIENDLY` at its cell (plus the site offset), hover the why text plus `; sought for:`. [r2] **CR6** (`--expect-dark-place`): the first shown place whose mood row is corrupted; its hover cites the row's source word. [r2] **Q5** (`--expect-hook creature_sought`): the first T26 row under its data title, `<town> -> <creature>`, the giver linking to the town and the target to the place's cell, of a friendly kind, centring the map. **M30**: `image_with_markers` draws moods and creatures with the default options, so every `markers-<Y>.png` comparison includes them. There is no separate heart check (in the four worlds the friendly places are hearts, which CR5 covers) and no dark-source cell check beyond CR6.
- **Check worlds**: unchanged, the four at 512: seed 90 (`--expect-moods --expect-fae-wood --expect-creatures --expect-crossing --expect-gentle`), 272 (`--expect-moods --expect-creatures --expect-successor`, CR6), 161 (`--expect-moods --expect-creatures`) and 39 (`--expect-moods --expect-blight-core`, CR6), each with `--expect-hook creature_sought`. Seeds 90 and 161 have no place on corrupted ground, so CR6 is not asked of them; no check world has a floor creature.
- **Scan witnesses** (`scan_check_worlds.sh`) as built: `mood_corrupted`, `mood_enchanted`, `mood_hallowed`, `fae_wood`, `focus_ring`, `focus_grove`, `focus_spring`, `blight_core`, `creature_<tenant|successor|haunt|wild|crossing>`, `creature_gentle`, `creature_floor`; `hook_creature_sought` comes from the existing `hook_<key>`. **Not built**: `dark_source`, `corrupt_floor`, `creature_friendly`, `creature_heart` (32).
- **3D track** (told, its own V3D stage): read `LandMoodIndex` for corrupted, enchanted and hallowed ground in place of `fairy_standin`, the fixed blight radius and V3D-09's rows for blights, horror's land, dark sanctums, lost holds and lost relics; draw dead ground in C1 cores only; put mote focal peaks at foci; `CreatureIndex` for what it may show. `gdext-terrain-check` stays green (nothing in `gdext/src/terrain/` changes here); [r3] it passed in 877 s of its 900 s limit on `linux-gcc-release`, so its limit needs raising (32).

# Part 5. Targets and tests

## 20. Invariants (every seed; property tests and the reference)

1. **Mood coverage** (hard): every M11 to M15 mark has exactly one C1 to C5 row; every blight's row has a core ≥ 1; every region meeting 4.2 an N1; every faerie town meeting 4.3 an N2; [r2] every M4 mark citing a 117 a C8, every M1 mark citing a 118 a C9, every M7 mark a C10, every evil temple meeting C11 and every shrine meeting C12 a row, every placed C13 and C14 event a row; no other row except C15.
2. [r2] **Corrupted ground** (hard, P-2): rows of mood 1 holding at E ≥ `corrupt_floor` (3) in every world, unless `moods.corrupt_floor_short` > 0, which happens only when the pool of 4.8 was empty; C15 rows exist only when K was short; no C15 row has a core; a mark is the cause of at most one of C8, C9, C15.
3. **No cycle, no change** (hard): every table of 0.56.0 but `meta` and [r2] the four hooks tables byte-identical; in those four, every 0.56.0 row identical and the only new rows those of T26 (13.4); both history reports identical but for `generator_version`.
4. **Explained** (hard): every creature place matches its stored rule at its anchor (CP6); its `event` exists or is 0 only for a wild place with `mood` 0; [r2] a heart place's `mood` and `ref` are its heart row.
5. **Roles** (hard): 5.2 and CP5; no place on a history-grounded inhabitant; no undead successor.
6. **Floor** (hard): after the stage, |places| ≥ `floor_places`, kinds ≥ `floor_kinds`, non-hostile ≥ `floor_gentle` and [r2] friendly ≥ `friendly_min`, unless a shortfall key is > 0, and a shortfall key is > 0 only when U offered nothing.
7. [r2] **Friendly** (hard, P-1): 1 ≤ friendly places ≤ 2 (`friendly_min`, `friendly_max`), the lower bound waived only by `creatures.friendly_short` > 0; [r3] each friendly kind at most once at any map size (L-10); the friendly places are rows 1 … n (L-14); corrupted rows (2) outnumber friendly places; [r4] no two friendly places share a region (CP10, P-4).
8. [r2] **Friendly hooks** (hard): T26 rows = friendly places less those whose N is 0; each T26 row's reason equals its kind's `quest`; [r4] no later T26 row has the first row's giver unless the world has one standing town (12a.2).
9. **Caps and gaps**: no kind above cap(k); no two places of one kind within `kind_gap_cells`, the floor included.
10. **Determinism**: two runs give identical bytes; thread counts of earlier stages change nothing.

## 21. Targets (1024 defaults; A seeds 0 to 99, B 100 to 199; X 2048 seeds 0 to 9)

[r2] "Base" is the r1 baseline census (200 worlds, 0.57.0 r1). [r3] "Before L-10" is the engineer's r2 sweep after the calibration (impl notes; A / B), on the build before the friendly pass; [r4] "Measured" is the build as merged at r4: the validation sweep (`docs/reviews/p6-08a-creatures-of-place-validation.md`, "Sweep (r4)"; generator 0.57.0, shipped data, `--threads 1`), given as A / B / X, pooled where the bound is pooled. `check-world --tuning shipped` ran on seeds 0 to 19 of A and seed 0 of X (0 problems); invariants 6, 7 and 8 and the mood and kind counts were checked on all 210 worlds. Bounds restated by the rulings are marked with the ruling.

| # | Target | Bound | Kind | Base | Before L-10 (A / B) | Measured |
| --- | --- | --- | --- | --- | --- | --- |
| CT1 | invariants 1, 2 and 4 to 9 | every world of A, B, X | hard | | | met: `check-world` on 21 worlds, 0 problems; invariants 6, 7, 8 on all 210 (the others not recomputed on every world, 32) |
| CT2 | identity, invariant 3; `hash --detail` as 13.4 | A seeds 0 to 9, X seed 0 | hard | | seeds 0 to 4 at 1024 hold (E identity) | [r4] proven by the identity golden `p6-08a-identity.txt` and integration's `hash --detail` comparison, seeds 0 to 4 (L-21); not run by the sweep (no 0.56.0 binary) |
| CT3 | **poorest world**: at least 12 places of at least 6 kinds with at least 1 not hostile and [r2] 1 or 2 friendly | every world of A and B (floor shortfalls 0); the floor applies in at most 10% of worlds ([r2] the friendly floor counted apart in CT9) | hard / soft | 0 shortfalls; floor 0% | poorest 29/13/15 and 24/13/11 (places/kinds/gentle); floor 0% | met: poorest 29/14/16, 25/14/12, 142/22/69 (places/kinds/gentle; the fewest of each, not one world); no shortfall; floor 0% / 0% / 0% |
| CT4 | variety | kinds placed per world median ≥ 12; every kind in at least 10 of 200 worlds; [r2] no kind above 100 per mille of places pooled ([r3] read as **105**, L-12) | soft | median 17; max 176 (barrow wight) | median 20 / 19; max 102 (carrion crow) / 97 | met: median 20 / 19 / 23; max 102 (carrion crow) / 97 / 154 (no bound at 2048), met under L-12; every kind in at least 10 of 200 (rarest relic thrall, 29) |
| CT5 | [r2] empties, **eligible** dungeons (5) | eligible mines empty ≤ 350 per mille pooled; eligible lairs empty ≤ 350; dungeons occupied [r3] ≥ **520** of all dungeons (L-11; r2 600), reported; the all-mines and all-lairs shares reported. Reason for the restatement of the empties: a mine of a standing hold, or within 256 m of a standing town, is worked by living people and is never a candidate (R-10); the r1 bound counted those. Rule changes: `fill_mine` 900, `fill_lair` 850 | soft | all mines 784, lairs 390, occupied 537 (eligible not measured) | mines 101 / 125, lairs 211 / 231, occupied 546 / 543 | met: eligible mines empty 101 / 137 / 58, lairs 212 / 233 / 173, occupied 546 / 542 / 526; all mines 736 / 746 / 676, all lairs 299 / 317 / 297 |
| CT6 | undead | [r2] undead places ≤ 150 per mille of places pooled; `dungeons_undead` ≤ 300 per mille of occupied dungeons | soft | 247; not measured | 147 / 149; 144 / 145 | met at 1024: 147 / 149 / 173 (pooled 148); 144 / 145 / 113 (pooled 145) |
| CT7 | fit | of successors, the share whose rule has a matched `prize` or a height, rock or water filter, reported; no beast of `beast` remains the occupant of a lair at h_m ≥ 450 where a creature rule matched | reported | | | reported: 30 of 65 / 38 of 73 / 1 of 5 successors; every successor has a stored rule; the second clause not measured (32) |
| CT8 | density | places per world median 40 to [r2] 160; wild places median 15 to 60; [r2] heart places median 5 to 30; at 2048 about four times (reported) | soft | 51.5; wild 21 | 53 / 49; wild 18 / 18; hearts 6 / 5; 2048 seeds 0 to 2: 170, hearts 20 | met: places median 53 / 50 / 191 (3.6 to 3.8 times); wild 18 / 18 / 58; hearts 6 / 5 / 16.5 |
| CT9 | [r2] **friendly** (P-1) | 1 or 2 friendly places in every world of A, B and X (hard, invariant 7); the friendly floor (criterion 0) in at most 15% of worlds; [r3] each friendly kind in at least 15% and at most 70% of default worlds, reported (L-10; r2's band on worlds with two friendly places is dropped) | hard / soft | 1 in 199, 2 in 1 (stag 196 worlds, unicorn 27) | two friendly 88% / 89%; firebird 10 / 21, nymph 22 / 25, unicorn 67 / 58, stag 89 / 85 (of 100) | met: two friendly in 100 of 100 / 100 of 100 / 10 of 10, floor in none; firebird 38 / 32 / 4, spring nymph 49 / 53 / 6, unicorn 58 / 50 / 6, white stag 55 / 65 / 4 (of 100, 100, 10); pooled A+B firebird 35%, nymph 51%, unicorn 54%, stag 60% |
| CT10 | cost | `generate` seed 0 release: at most 0.56.0 + 0.5 s processor time at 1024, + 2 s at 2048; the four tables at most 32 KB median at 1024 and 128 KB at 2048; `LandMoodIndex::load` and `CreatureIndex::load` each under 50 ms at 1024 | soft | | r1: +0.11 s, file +24 KB at seed 0 | tables met: 24 KB at seed 0 at 1024, 36 KB at seed 0 at 2048 (page granularity); absolute cost only (no 0.56.0 binary): 27.8 s user, 160 MB, file 7.25 MB at 1024; 108.1 s, 583 MB, 27.0 MB at 2048; the processor-time delta against 0.56.0 and the two `load` times not measured (32) |
| CT11 | [r2] **mood dwellers** (F2; report `dwellers`) | fae foci covering a place ≥ 35% pooled; clear-centred hallowed point rows covering a place ≥ 50%; clear-centred corrupted point rows covering a place ≥ 50% | soft | foci 34 of 2,089 (1.6%); hallowed 241 of 1,698 (14%, all rows) | 41.8% / 40.9%; 88.4% / 89.3%; 56.2% / 57.8% | met: foci 43.0% / 43.2% / 46.4%; hallowed 91.1% / 89.3% / 75.0%; corrupted 56.4% / 57.9% / 54.7% |
| CT12 | [r2] **rare kinds** | unicorn, forsaken warden, walking thorn, blight hound and shade each in ≥ 40 of 200 worlds; relic thrall [r4] in **at least 25 of 200 worlds, reported** (L-19; r2's ≥ 30 and its alternative clause on C5 and C6 rows are dropped); firebird and spring nymph as CT9 | soft | 22 to 35 worlds | of 100: unicorn 67 / 58, warden 24 / 19, thorn 47 / 31, hound 47 / 42, shade 66 / 57, thrall 18 / 11 | met (A+B pooled, of 200): unicorn 108, warden 40, thorn 78, hound 89, shade 123; relic thrall 29, met under L-19 (missed r2's 30 by one) |
| CT13 | [r2] bat colonies (F7) | great bat `count` ≤ 12 everywhere (by data) | hard | 8 to 30 | 12 / 12 | met by data (`group_max` 12) |
| MT1 | moods present | [r2] corrupted in **every** world (hard, invariant 2); enchanted in at least 90%, hallowed in at least 60% | hard / soft | corrupted 155 of 200; 200; 199 | 100 / 100; 100 / 100; 100 / 99 | met: corrupted 100 / 100 / 10; enchanted 100 / 100 / 10; hallowed 100 / 99 / 10 |
| MT2 | extent | `covered_land_permille` any mood median ≤ 200, enchanted ≤ 150, [r2] corrupted reported (expected to rise) | soft | | | met: any 51.5 / 45 / 39.5; enchanted 40 / 34.5 / 34; corrupted 3 / 2 / 5.5; hallowed 1 / 1; largest single world any 183, enchanted 181 (A; a maximum, not a median) |
| MT3 | **poorest world** (moods) | [r2] at least 3 corrupted rows in every world; the fewest mood rows and their moods reported | hard / reported | 45 worlds with 0 corrupted | least corrupted at E 3 / 3 | met: fewest corrupted 3 (seed 52) / 3 (seed 113) / 9 (seed 0); fewest mood rows 26 (seed 4) / 26 (seed 121) / 76 (seed 3) |
| MT4 | [r2] **corrupted floor** | `moods.corrupt_floor_added` > 0 in at most 10% of worlds of A and B; corrupted rows per world median ≥ 6; C8 to C14 each reported (worlds, rows) | soft | median 3 | floor 2% / 6%; median 12.5 / 11; worlds with C8 … C14: 5, 19, 100, 25, 88, 71, 41 / 3, 9, 98, 23, 87, 57, 47 | met: floor 2 / 6 / 0 worlds; median 12.5 / 11 / 25; C8 to C15 (worlds, rows) pooled A+B: 8/13, 28/73, 198/873, 48/80, 175/449, 128/280, 88/236, 8/10 |
| FR1 | [r4] **friendly regions** (P-4, L-18 (e)) | no two friendly places share a region (hard, CP10, invariant 7); worlds with two friendly places ≥ 90% of default worlds; each friendly kind in 15% to 70% of default worlds (as CT9) | hard / reported | | | met: sharing 0 / 0 / 0; two friendly in 100 / 100 / 10 of 100, 100, 10 (one friendly in none); kinds as CT9 |
| FR2 | [r4] **T26 givers** (L-18 (c), L-20) | no world whose two T26 hooks share a giver unless it has one standing town | hard | | | met: 0 / 0 / 0; every world has exactly 2 T26 rows |

[r3] The engineer's poorest worlds before L-10: A seed 25 (29 places, 17 kinds, 2 friendly, 70 moods, 4 corrupted), B seed 121 (24 places, 13 kinds, 1 friendly, 26 moods, 3 corrupted at E, the moods floor not applied). The world critic's second read (seeds 0 to 7, 100 to 107, 25 and 121 at 1024, after L-10) found 2 friendly places and 2 T26 hooks in each of 18 worlds and corrupted rows 3 to 45 (median 13), more than the friendly places in every world.

[r4] The poorest worlds of the r4 sweep: A seed 25 (29 places, 17 kinds, 16 gentle, 70 moods, 4 corrupted), seed 56 (fewest kinds, 14), seed 52 (fewest corrupted, 3), seed 4 (fewest mood rows, 26); B seed 121 (25 places, 14 kinds, 12 gentle, 26 moods, 4 corrupted; the fewest of each), seed 113 (3 corrupted); X seed 0 (142 places, 22 kinds, 69 gentle, 9 corrupted), seed 3 (76 mood rows). Each has two friendly places in two regions.

Reported only: places by kind, role, anchor and temper (median, max); foci by kind; N1 regions per world; H3 and [r2] C13, C14 places found and unplaced; successors by the tenant type they followed; the poorest world of each set by places, kinds, friendly and moods; [r2] enchanted `from_year` median (F8, 5091 at base).

**Calibration**: at most one round (a Sonnet agent) on the values marked † in 11.1a, 11.2 and 11.3, within their bounds, and on `fae_wood_years` († 250 to 400) and `temple_years` († 200 to 400), for CT4, CT5, CT6, CT8, CT9, CT11, CT12, MT1, MT2 and MT4. `corrupt_floor`, `friendly_min`, `friendly_max` and the T26 cap are Paul's and not moved. A move changes only the moods and creatures tables, the T26 rows and `meta`. Any other miss goes to the lead. [r3] Done by the engineer in three sweeps of A (11.1b); `fae_wood_years` and `temple_years` were not moved. After L-10 the integrator ran one sweep of A and moved nothing.

## 22. Hash cases

Twenty-three at 0.56.0. Validation reports which of: an N1 with each focus kind, a C1 core, an H1, an H3, a successor, a crossing, a floor place, [r2] a heart place, a dark source of C8 to C14, a C15 row, two friendly places and a T26 hook the cases hold. If any is missing from every case and one 1024 seed of 0 to 199 holds all that are missing, add **`p6-creatures-1024`** (the twenty-fourth); else none, and the miss is listed in the open items. (Floor worlds are the poorest, so a floor place or a C15 row may have to stay in fixtures only.) [r3] At integration no case was added; all 23 cases (each with history now runs both stages) were identical on `linux-gcc-release` and `linux-clang-release`. [r4] What the r4 sweep found (`linux-gcc-release` hash-case worlds): eight cases are empty or pattern worlds with no creatures. The fifteen history worlds all hold two friendly places, a T26 hook and a dark mood source (C8 to C14), and all but `hist-races-elf-orc-1024` a heart place and a fae focus. A successor is in 8 cases, a crossing in 13, a C1 core in 4 (`geo-seed-1-1024`, `p6-bridge-1024`, `p6-hooks-1024`, `p6-marks-1024`), a C15 row in 2 (`hist-races-elf-orc-1024`, `hist-span-2000-512`) and a floor place in 1 (`hist-span-2000-512`). Whether any case holds an H1 or an H3 place was not determined (not cheap to tell from the tables), nor whether every focus kind appears. **No twenty-fourth case is added**; the H1 and H3 witnesses stay open (32). At r4 integration all 23 cases were identical on `linux-gcc-release` and `linux-clang-release`.

## 23. Tests

### 23.1 Shards

| Entry | Files |
| --- | --- |
| `worldgen-tests-creatures` | `derive_creatures_p608a_test.cpp`: data kind and every check message, the two tunings and `moods_radii`, [r2] `creatures_friendly`, schema 33 refusal of 32, meta keys, reader LD0 to LD7 and CP0 to CP9 ([r4] and CP10) on corrupt copies (exact messages, first error, both readers), report v16, [r2] `report --creatures`, drawing |
| `worldgen-tests-creatures-unit` | `derive_creatures_p608a_unit_test.cpp`: each mood source C1 to [r2] C15 and each anchor 1 to [r2] 15 on hand grids; filters at their edges; roles; caps (also at N = 2048); gaps; the floor's order; [r2] the friendly cap and floor; the corrupted floor's order |
| `worldgen-tests-creatures-golden` | `derive_creatures_p608a_golden_test.cpp` |
| `worldgen-tests-creatures-property-a`, `-b` | `creatures-small` seeds 0 to 9 at 512; shipped seeds 0 to 9 at 512 |
| `worldgen-tests-slow-creatures` | suite `creatures-slow`: shipped 0 and 1 at 1024, 3 at 2048 |
| `worldgen-cli-tests-creatures` | `cli_creatures_test.cpp`: `--until plans`, `--until moods`, `--until creatures`, [r2] `--until hooks`; report v16 present and absent; [r2] `report --creatures`; `render --markers` with and without `--no-moods` and `--no-creatures` |
| [r2] `worldgen-tests-hooks` (existing) | gains the T26 cases of 23.2 item 8 in `derive_hooks_p607_test.cpp`'s shard, or a new file `derive_hooks_p608a_test.cpp` in `worldgen-tests-creatures` if the hooks shards are near their limits (the test writer decides and says so) |

Adapter `worldgen/tests/derive/p6_08a_api.hpp` with `_impl.hpp`, checks `p6_08a_checks.hpp`. Keep the property entries small: they join the longest entries on the debug presets.

[r3] As built: the T26 cases are in a new file `derive_hooks_p608a_test.cpp` in the `worldgen-tests-creatures` shard (the hooks shards are near their limits on the debug presets); the CLI file is `cli_creatures_p608a_test.cpp`; helpers `p6_08a_property_common.hpp` (`check_world`, `check_until`, the identity cut); the switches `UNMAPPED_P608A_API` and `UNMAPPED_P608A_R2` are defined, and `build_creatures_text` is bound to `inspect::creatures_listing`. Times on `linux-gcc-release` under load: `-creatures` 57 s, `-creatures-unit` 0.01 s, `-creatures-golden` 36 s, `-creatures-property-a` 136 s, `-property-b` 101 s, `worldgen-cli-tests-creatures` 34 s, `-slow-creatures` 200 s (r1). The `--until` CLI test compares hash lines, since every world holds every table written empty (I-2): the `land_mood` line differs between `--until moods` and `--until plans`, the creature lines are equal there, and the full run differs from `--until plans`. The marker CLI test passes `--no-moods --no-creatures` wherever it compares images pinned from P4-04.

### 23.2 Required tests

1. Data: every field bound; each 10.4 message alone and all at once; `creature_values` ([r2] noun article, quest and temper); the shipped [r2] 29 kinds load; a root without `creatures/` loads and gives no places.
2. Moods: C1 core per strength and the `max(1, …)`; C6 skipped when a C5 has the cell; N1's y* across two control rows and after the faeries leave; N2's t_end by ruin, by census owner and open; H2 suppressed and abandoned; H3 by column, by participant, [L-2] by the blessed realm's capital (standing, ruined before the year, ruined in the year), unplaced; foci kind fallback, gap, shortfall. [r2] C8 with and without a cited 117; C9 with and without a cited 118; C10; C11 below and at `dark_temple_years` and ended by suppression; C12 by `profane` and by an evil god; C13 placed and unplaced; C14 with a standing capital, with none, two corruptions at one capital; C15: K = 0, 1, 2 and 3 before the floor, the class order (sack before raid before battle), strength and id ties, a mark already used by C8 or C9 skipped, an empty pool and its shortfall.
3. Creatures: each anchor's candidate rule and its `event`; h(s) three ways; tower standing empty by a 110; relic anchor with two evil artifacts; prize mask and fit weight; [L-3] effective weight 2500 → 2.5 times; `new_kind_permille`; a site of two anchors; type 1 to 5 skipped; role 2 refuses undead; bridge runs (lake, sea, river class, [L-7] a river run on a ferry road's land leg kept, a river run joined to the crossing left out); patch representative cell ties; cap scaling; floor: kinds first, gentle first, weight, pass order, shortfall. [r2] Hearts: sources excluded (C6, C7, N2, N5, region rows), a centre not clear, on water, on a dungeon site, taken by pass S; the `sources` filter; the friendly cap (a third friendly candidate refused in each pass, the first two kept by 7.2's order); `friendly_max` not scaled at 2048; the friendly floor's order (H before S before W before B) and its shortfall. [r3] As built after L-10: friendly kinds placed first, once each, in the keyed order of stream 175, a prefix of length `friendly_max` (C++ case and grids `friendly-cap`, `friendly-best-h`, `-s`, `-wb`, which replace r2's three `friendly-floor-*` grids).
4. Reader: each LD and CP check by one corrupted copy (a core on a C2, a focus with a wrong parent, a successor undead, a place on a cult dungeon, two places in one cell, a count above `group_max`, a missing meta key, two rows swapped, [r2] a C15 row with K already 3, a third friendly place, a heart whose `ref` is a region row, a quest on a hostile kind, [r4] two friendly places in one region).
5. Report v16 on a fixture world; absent under `--until plans`.
6. Drawing: fill, hatch, edge ring and contrast arithmetic, core, priority, glyphs [r2] 34, 35, 36 and 37, offsets, overlay order.
7. Property: invariants 1 to 10; identity against `--until plans`; [r2] the row identity of the four hooks tables against 0.56.0 for templates 1 to 25.
8. [r2] T26: one row per friendly place; giver N with `fallback` 0; event fallback to the giver's founding; place by site and by cell; params; H2 with 26 templates, H4 type 13, H6, H8 on corrupt copies; the 0.56.0 hooks rows and meta unchanged; `[quest_hooks]` lines; [r4] the second giver recomputed from the stored rows, and the one-town case (grid `t26-one-town`).
9. [r2] Why text: each anchor's phrase, single and group subjects with the capital rule, a group starting with a digit, a battle with and without a settlement, a road with a missing end, a renamed region, no tag in any line of the property worlds.

### 23.3 Reference

`worldgen/tests/reference/p6_08a_creatures_reference.py` recomputes, from this text without the C++, every row of the four tables, the meta keys, the two report blocks and [r2] the T26 rows and the `report --creatures` lines from a generated world file and a data root. Commands: `golden [--check]`, `vectors`, `identity`, `check-world <db> [--tuning shipped|DIR] [--data DIR]`, `dump <db>`, `census <dir>` (21's measures over a set of worlds), `selfcheck`. [L-7] Its ferry rule conforms to 5.1. [r3] As built also `grids [-v]` (24 hand grids, among them `friendly-cap` and `friendly-best-h`, `-s` and `-wb` for the friendly pass; [r4] 30 grids, adding `friendly-region-skip`, `friendly-one-region`, `friendly-floor-region`, `friendly-first-two-regions`, `t26-second-giver` and `t26-one-town`, with `friendly-cap` given three regions so the cap still bites), `identity --from-recording` (the 0.56.0 CLI is gone, so `p6-08a-identity.txt` was re-recorded by filtering the kept 0.56.0 recording; T-26) and `creatures-lines <db>` (17.1); the friendly pass as `FRIENDLY_PASS` in `creature_places`, the capital as `capital_at` with `CAPITAL_SETTERS`. `check-world --tuning shipped` gave 0 problems on seeds 0 to 19 at 1024 and seed 3 at 2048; `selfcheck` and `grids` 0 failures. Grids are checked by the reference only (T-21). `p6_07_hooks_reference.py` learns T26 through `use_057()` (flag `--057`, also on `p6_07b_floor_reference.py`), from the stored creature tables (T-32), and `stamped_copy` accepts a world that already ran hooks; `p3_data_reference.py` knows `sources` and `quest`. `p4_markers_reference.py --version 0.57.0` draws 18; `p3_data_reference.py` knows the kind `creature` and the ids `moods` and `creatures`; [r2] `p6_07_hooks_reference.py` learns T26 from 12a (or its world cases strip template 26; the test writer says which).

### 23.4 Fixtures

`creatures-small`: the `prizes-small` world at 512 with `worldgen/tests/data/creatures/` (six kinds whose rules use every anchor and filter at least once, [r2] with three friendly kinds so the cap bites and one heart rule per mood; tunings with high fills, `floor_*` raised so the floor runs, and [r2] `corrupt_floor` 12 so C15 runs); hand data `worldgen/tests/data/creatures/grids.txt` for 23.2 items 2, 3 and 6. [r3] As built: fills 1000 but wild 100, heart fills 1000, `floor_places` 150 (the floor adds places in 4 of 5 golden worlds), `corrupt_floor` 12, `dark_temple_years` 300, `friendly_min` 1, `friendly_max` 2; three friendly kinds with a quest (`glade_hart` with `quest = "guide"` and `world_max` 2, which L-10 still limits to one place), four heart rules and one `sources` filter. The C++ side builds creatures-small as `p604aapi::prizes_small()` plus the fixture (T-17).

### 23.5 Golden files

- **New** `worldgen/tests/golden/p6-08a-creatures.txt` from the reference: constants, codes, fields, keyed draws, glyphs, grid results, and world cases `creatures-small` 0 to 4 at 512 and shipped 0 and 1 at 1024 (four table hashes, both report blocks, meta lines, [r2] the T26 rows and the `report --creatures` hash).
- **New** identity golden `p6-08a-identity.txt`, recorded from 0.56.0 (shipped 0 and 1 at 1024, `roads-sea` 8 at 512): every `hash --detail` line but those of 13.4 ([r2] so without the four hooks table lines, which the row test of 23.2 item 7 covers), and both history reports without `generator_version`.
- **Older goldens**: only by L-M1 (version constants, header v16, world-file and whole-report hashes, table lists of fixtures that print the empty new tables, `p3-01-data.txt` for the new data files) and the marker goldens (`p4-04-markers.txt`, every hash case's `markers.txt`), since moods and creatures draw in `render --markers`. [r2] And the hooks goldens `p6-07-hooks.txt` and `p6-07b-floor.txt`: their version lines, their catalogue lines (26 templates, the T26 row and params), and in their world cases the four hooks table hashes and the `[quest_hooks]` lines of 12a.4; no line of a T1 to T25 row moves. [L-9] `p6-02-roads`, `p6-04a-prizes`, `p6-06a-ferries`, `p6-07-hooks` and `p6-07b-floor` had constant lines edited by hand under L-M1. No other line may move. [r3] Also as built: `p3-01-data.txt` moved in three content hashes (`game/data`, `geo`, `geo-small`); `p3-07-report`, `p4-01-timeline`, `p4-04-markers` and `p4-05-browser` gained the empty-table lines of the four tables; [L-16] in `p3-07-report`, `p4-01-timeline`, `p4-04-markers`, `p4-05-browser`, `p6-07-hooks` and `p6-07b-floor` the `creature_kind` and `creature_rule` lines of worlds without creatures moved with r2's two columns (a mechanical substitution of the empty-table hashes); `p6-07b-floor.txt` keeps its committed `constant` lines and its 57-line hgrid block (a known non-reproduction from before this stage); `EMPTY_WORLD_PAGES` is 81. The world-file pins of `p0-worlds.txt` (`db_determinism_test`, `stages_pipeline_test`, `cli_golden_test`, `cli_p1_generate_test`) were left at integration for validation to re-record after its cross-preset comparison.

### 23.6 Work split

| Part | Agent | Sections |
| --- | --- | --- |
| A | generator engineer: data kind, tunings, both stages, schema 33, readers, checks, report, [r2] the r2 delta (30) | 2 to 17 |
| B | generator engineer: drawing, CLI, [r2] T26 and the stage move | 12a, 17.1, 18 |
| C | test writer: tests, reference, fixtures, goldens | 20, 23 |
| D | viewer engineer: 19 | 19 |
| E | determinism auditor | 16 |
| F | Sonnet: one calibration round | 21 |
| G | validation: A, B, X, hash cases | 20 to 22 |
| H | world critic: 16 worlds (four at 2048): crops with moods and creatures, hover texts, `report --creatures`, the poorest worlds | 17 to 19 |

# Part 6. Readings, proposals, questions

## 25. Readings (for `proposals.md`)

- **R-1** Creatures live in `creature_place`; `dungeon` is unchanged; `occupant_of` merges them (1.1).
- **R-2** A creature takes an empty dungeon (tenant) or follows an unnamed tenant of type 6 or 7 (successor), never a named monster, horror, cult or the restless dead; a successor is never undead (Q-P6-08a-2).
- **R-3** Blighted waste is stored as the core of a C1 mood, not in the `biome` layer, which is geography and history's; the runtime draws the core as waste and the ring as the corrupted wood (design 7, 12).
- **R-4** Corrupted moods repeat the corrupted land marks (C1 to C5) so the 3D track reads one table for moods; they add relics at rest (C6), the restless dead (C7) and [r2] the dark events of the record that leave no corrupted mark: a corrupted ruler's sack (C8), a Butcher's battle (C9), an overrun town (C10), an evil god's old temple (C11), a profane or evil shrine (C12), an evil god's curse (C13) and a ruler's corruption at the court (C14).
- **R-5** Enchanted ground: woods long held by faeries (N1, which outlast the realm), faerie towns while they stand and stay faerie (N2), faerie refuges (N3), casters' towers (N4) and good relics at rest (N5), with rings, groves and springs as foci of the woods. Arcane and fae enchantment share mood 2 and are told apart by `source`.
- **R-6** Hallowed ground: shrines marked by a good god (H1, camp 0, as design 7 says), temples standing at least 300 years of a god not evil, until suppressed (H2), and places of a blessing by a god not evil (H3). Neutral gods hallow by temples and blessings, not by shrines (Q-P6-08a-5).
- **R-7** Moods have years: N2 ends when its town falls or passes to another people, H2 and [r2] C11 when the temple is suppressed; every other source is open, as marks never end.
- **R-8** [r2] Moods are derived only from causes in the record. The one mood floor (4.8, P-2) promotes a recorded sack, raid or battle to corrupted ground and invents no place or event; no floor applies to enchanted or hallowed ground.
- **R-9** Creatures in the wild sit on 512 m patches at the patch's most central qualifying cell, a sparse first density (about one wild place per 6 km² of land at the shipped `fill_wild`) to be judged in play (Q-P6-08a-3, design 12 "Wilderness density").
- **R-10** No creature dwells within 256 m of a standing town or its plan centre; living towns get no creature of place.
- **R-11** The creature kind is an optional data kind, so the earlier test data roots and their content hashes stay.
- **R-12** [r2] (replaces r1's deferral) Friendly creatures get a quest hook in this stage (P-1): template T26 in `hooks`, which moves to the end of the pipeline; T26 runs after P6-07's floor and outside its counts, so every calibrated row of templates 1 to 25 stays. Hooks for hostile creatures remain P6-10's, if Paul asks.
- **R-13** Creatures of place named hydra, griffin, fen hag and lake serpent are unnamed dwellers; P6-09a's named monsters of those kinds act in history and are a separate data kind; P6-09a decides whether the creature rules give way where a named one lairs.
- [r2] **R-14** "Friendly" is `temper` 3 only; wary kinds (selkies, tree wardens, the forsaken warden) are not friendly and are not capped by P-1.
- [r2] **R-15** A mood's heart (its centre) is an anchor of its own, so a creature is tied to the mood row that explains it (the unicorn to its grove, the shade to its dark temple); the wild pass keeps its sparse density.
- [r2] **R-16** The two new friendly kinds (firebird for hallowed ground, spring nymph for fae springs) give four reasons to seek a friendly creature and spread the one or two per world over four kinds.
- [r2] **R-17** F8 (enchanted woods begin late, median year 5091) is accepted: the year follows faerie awakening and 400 years of holding, both history's; inventing earlier enchantment would break R-8. The calibration may lower `fae_wood_years` to 250 at most. [r3] It was not lowered.
- [r3] **R-18** Which friendly kinds a world gets is a keyed draw per world, not the result of the placement passes, so no one kind (before L-10 the white stag, in 85 to 89 of 100 worlds) fills the cap everywhere; each friendly kind is placed at most once, at its best eligible anchor, and the friendly places come first in the table (L-10, L-14).
- [r3] **R-19** A creature noun begins with `a ` or `an `; the monster-noun grammar refuses `the ` (L-15).

## 26. Proposals entries (one entry "P6-08a Creatures of place and land moods", filed by the lead)

1. **Schema 33**: tables `land_mood`, `creature_kind` ([r2] with `quest`), `creature_rule` ([r2] with `sources`), `creature_place` (13.1); stages `moods` and `creatures` after `plans`, [r2] then `hooks` moved last; data kind `creature`; streams 173 to 176; world report v16; generator 0.57.0.
2. **The land mood sources** (R-3 to R-8), answering the open entries "An enchantment or mood layer in the world file (V3D-14)" and "The dead wood" (item 1; the biome atmosphere table, item 2, stays open) and the motes entry (kind by source, foci, years, a fact of the land). [r2] With Paul's P-2: dark sources C8 to C14 and the corrupted floor.
3. **Creatures beside dungeons, not in them** (R-1, R-2), closing P6-07b's carried guard item.
4. **The roster** of [r2] 29 kinds (11.1) as data.
5. [r2] **Friendly creatures and their hook** (P-1; R-12, R-14, R-16): one or two per world, template T26, entity type 13, the reasons table ([r3] approved by Paul, P-3), [r3] the friendly pass of L-10 (R-18). [r3] With a note for the next digest: the friendly-creature hooks are candidates for a larger quest line (Paul, P-3, 2026-12-20).

## 27. Questions for Paul

The lead adds rows to `docs/questions-for-paul.md`. The build follows each recommendation meanwhile.

**Decided** (2026-12-20, after the world critic's first read):

- **P-1 Friendly creatures** (recorded as Q-P6-08a-D1): one or two per world, never fewer than one, never more than two; rare is wanted; there must be a quest reason to seek them. Built as 6.5a and 12a. It answers Q-P6-08a-4 for friendly creatures.
- **P-2 Corrupted ground** (Q-P6-08a-D2): every world has corrupted ground, and more of it than friendly creatures. Built as C8 to C14 and the floor of three (4.8).
- [r3] **P-3 Why seek a friendly creature** (Q-P6-08a-6, decided 2026-12-20): Paul accepts the four reasons and the two new friendly kinds for now; they may later be tied to a larger quest line.
- [r3] **Q-P6-08a-1 to 5**: answered by Paul in the session on 2026-12-20, all as recommended (questions file, "P6-08a creatures of place and land moods").
- [r4] **P-4 Friendly creatures in two regions** (Q-P6-08a-7, critic G1, decided 2026-12-21): "I agree they should be in two different regions." Built as 6.1, 6.5a, 12a.2 and CP10 (L-18).

[r3] The questions below keep their r2 text for the record; 1 to 6 are decided as above. [r4] Q-P6-08a-7 is decided by P-4; no question of this stage is open.

**As asked in r2**:

**Q-P6-08a-1. The roster.** [r2] 29 kinds (11.1): on battlefields and barrows barrow wights (at most five a world), ghouls (at most six) and great carrion crows; in corrupted woods walking thorns and blight hounds (in the blight's dead heart); in old and enchanted woods tree wardens, a unicorn and the white stag; at fae springs wisps and a spring nymph; on hallowed ground a forsaken warden and a firebird; in fens wisps, hydras, fen hags and the drowned dead (also at broken bridges; at most four); on high mountains griffins, rocs and basilisks (also in deep mines); in waters water horses, lake serpents and selkies; in abandoned towers bound elementals, animated armour and the misbegotten; in fallen temples gargoyles and a forsaken warden; at evil relics relic thralls; in empty mines deep crawlers and great bats (colonies of 4 to 12); in dark sanctums and on corrupted ground shades. Unicorn, white stag, firebird and spring nymph are friendly (one or two of them a world); crows, tree wardens, wisps, griffins, selkies, the warden and bats are wary. **Recommendation:** ship as listed; names are data and can change later. **Meanwhile:** as listed.

**Q-P6-08a-2. May a creature of place take over a guarded dungeon?** As r1. **Recommendation:** yes. **Meanwhile:** yes (`successor_permille` 600).

**Q-P6-08a-3. How many in the wild?** As r1, plus [r2] about 5 to 30 dwellers at the hearts of moods. **Recommendation:** start sparse and judge in playtests. **Meanwhile:** as recommended.

**Q-P6-08a-4. Quests for creatures.** [r2] Decided for friendly creatures by P-1 (T26). Hooks for hostile creatures ("a hydra in the fen") stay open for P6-10. **Recommendation:** none until the critic has read the r2 placements. **Meanwhile:** none.

**Q-P6-08a-5. Hallowed and enchanted ground.** As r1. **Recommendation:** as stated. **Meanwhile:** as stated.

**[r2] Q-P6-08a-6. Why seek a friendly creature?** One reason per friendly kind (12a.3): the **firebird** gives a feather that blesses and wards off the dead for a season; the **unicorn**'s horn cures a wasting sickness (plague or blight-rot) no healer can; the **white stag** leads whoever follows it to a place long lost; the **spring nymph** gives a token the faerie folk honour, which opens the veil. Two of the four kinds (firebird, spring nymph) are new in r2, so that the one or two per world are not always the stag and the unicorn. **Recommendation:** approve the four reasons and the two new kinds; the giver is the nearest standing town, and the runtime decides who there asks and why now. **Meanwhile:** as recommended.

## 28. Points for the lead

1. `dungeon` stays byte-identical (1.1); review the successor rule's interaction with hooks that name a guard in their text (none store the guard; the runtime reads `occupant_of`).
2. Two stages, not one, so `--until moods` exists for the 3D track's stage; the stage list grows by two.
3. `creature` is an optional kind (R-11); the derive ids are required as for earlier stages, so the test roots gain two files each.
4. The floors (4.8, 6.6) and CT3, CT9 and MT3 follow Paul's "no boring worlds" and P-1, P-2.
5. Readings that need checking against the code by the engineer and recording if wrong: the temple's cult god through the origin event's `faction` participant (4.5); `mine_depth_at` as P5-07 defines it (5); the plan centre as anchor plus `cx`, `cy` div 16 (2); [r2] that a P5-11a corrupted sack cites the 117 and a Butcher's battle the 118 through `event_cause` (C8, C9), and that a ruler's 117 carries `deed` (C14). [r3] All hold as written (impl notes, the r1 check and E-15: mine depth is the largest `depth` value of kind 93 with role `site` at or before E; seeds 1 and 3 hold sacks citing a 117, 19 of seeds 0 to 99 hold C9 rows, and every ruler's 117 checked carries `deed`).
6. [r2] **Moving `hooks` last** changes `STAGE_NAMES`, `implemented_stages()`, `meta.stages` order and the meaning of `--until rock` and `--until plans` (no hook tables any more). The engineer confirms that `rock`, `plans`, `moods` and `creatures` read no hooks table (if one does, stop and report). Tests that generate `--until rock` or `--until plans` and expect hooks must move to `--until hooks`. [r3] Confirmed (E-14); the P6-07a tests' `--until hooks` became `--until spellbooks`, and the stage lists of nine older tests end `…,spellbooks,rock,plans,moods,creatures,hooks`.
7. [r2] T26 amends P6-07 (template list 6.1, type 13 in 5.1, reader checks H2, H4, H6, H8, report `by_template`); [r3] P6-07's spec carries an as-built note pointing here. Data roots with a `quest_hooks/` copy gain `creature_sought.toml`.
8. [r2] The DDL of schema 33 gains two columns without a version bump, since 33 is not on `main`; the generator stays 0.57.0. If the lead prefers, it is a 0.57.0 r2 note in the changelog.
9. [r2] The four hooks table lines leave the identity golden `p6-08a-identity.txt`, which must be re-recorded from 0.56.0 without them; the row test (23.2 item 7) takes their place.
10. [L-1 to L-9] are written into 4.1, 4.5, 5.1, 6.1, 11.2, 11.3, 13.3, 23.2, 23.3 and 23.5; audit A1, A3 and A4 (fixed in fix round 1) are stated as built in 4.1, 11.2 and the report; A5 (MSVC) stays with validation's CI run; A6 goes to P6-10. [r3] L-10 to L-17 are written into 6, 7.2, 9, 12, 12a, 13.1, 15, 19, 20 and 21, and every ruling is listed in 31.

## 29. Deferred

1. [r2] Hooks for hostile creatures (Q-P6-08a-4, P6-10).
2. The biome atmosphere table of the dead-wood proposal (item 2).
3. [r2] Moods from divine marks other than sacred and profane shrines; curses by gods not evil; the other dark deeds' own events (claims, wars, betrayals, expulsions, exiles), which C14 covers at the court.
4. A mood or creature field for the runtime's seasons and tides (the death god's tide making the restless dead bolder is the runtime's; design 7).
5. P6-09a's overlap with same-named creature kinds (R-13).
6. [L-6] At 2048 enchanted ground is 5 per mille and foci stay 4/2/2 per region: reported, not changed here.
7. [r2] A larger plate for a group of five or more (F5's second suggestion): the temper glyphs come first; judged by the critic after r2.

## 30. [r2] The delta from r1, in one list

| # | Change | Sections |
| --- | --- | --- |
| 1 | Dark sources C8 dark sack, C9 butcher's field, C10 overrun, C11 dark temple, C12 profane shrine, C13 curse, C14 dark court (codes 19 to 25) | 4.1, 4.5, 10.2, 11.2 |
| 2 | Corrupted floor C15 lingering evil (code 26), `corrupt_floor` 3, two meta counters, LD7 | 4.8, 11.2, 13.3, 15.1, 20.2 |
| 3 | Anchor 15 `heart`, role 6, pass H with keys (4, row, 0, 0), three heart fills, rule filter `sources`, column `creature_rule.sources` | 5, 5.2, 6.3a, 10, 11.3, 13 |
| 4 | Friendly cap (`friendly_max` 2, unscaled) and floor (`friendly_min` 1, criterion 0), `friendly_short`, CP9 | 6.1, 6.5a, 6.6, 15.2 |
| 5 | Field `quest` and column `creature_kind.quest`; two new kinds firebird and spring nymph; data changes of 11.1a | 9, 11.1, 11.1a, 13.1 |
| 6 | Template T26 `creature_sought`, entity type 13, `hooks` moved last | 3, 12a, 13.4 |
| 7 | Fill changes `fill_barrow` 300, `fill_mine` 900, `fill_lair` 850 | 11.3 |
| 8 | Why text formats; `report --creatures` | 14.3, 17.1 |
| 9 | Mood tints (fill, edge ring, contrast), creature glyphs 34, 36, 37 by temper | 18 |
| 10 | Report lines: `by_source`, `curse_unplaced`, `court_unplaced`, `corrupt_floor`, `by_role`, `by_anchor`, `mines_empty`, `lairs_empty`, `hearts`, `dwellers`, `friendly`; `[quest_hooks]` | 12a.4, 17 |
| 11 | Targets CT4, CT5 (restated), CT6, CT8, CT9, CT11 to CT13, MT1, MT3, MT4; invariants 2, 3, 6 to 8 | 20, 21 |
| 12 | Rulings L-1 to L-9 and audit A1 to A4 written in | 4.1, 4.5, 5.1, 6.1, 11, 13.3, 23 |

## 31. [r3] Lead rulings and Paul's decisions

| # | Ruling or decision | Where |
| --- | --- | --- |
| L-1 | The tuning tables are right (r1: 26 `derive.moods` and 25 `derive.creatures` fields; 28 and 29 meta keys); the counts in r1's text were wrong. With r2: 31 and 30 fields, 37 and 35 keys. | 11.2, 11.3, 13.3 |
| L-2 | H3's place: the event's `settlement`; its first `settlement` participant; the capital at the event's year of the blessed realm (its civilization participant that is not the actor, the first by `seq`), if it stood; else unplaced. C13 takes the same rule. | 4.5 |
| L-3 | Effective weight = ((weight × `prize_fit_permille`) div 1000 × `new_kind_permille`) div 1000, multiplying before each division in 64-bit; 2500 means 2.5 times. | 6.1 |
| L-4 | The moods stage recomputes the land-mark intents; a difference from the committed rows is fatal. | 3 |
| L-5 | Readings E-3 to E-12 and T-13, T-16, T-17 accepted as built; where the two readings differ the integrator reports before choosing, except for a plain bug. | 4.1, 5, 6.2 |
| L-6 | At 2048 enchanted ground is 5 per mille and foci stay 4/2/2 per region: reported, not changed here. | 29, 32 |
| L-7 | On a ferry road only the runs holding water 2 or 3 are left out; a river run on a land leg is a bridge run. The reference conforms. | 5.1 |
| L-8 | L-2's step (c) has no owner check; "stood" fails when `ruined_year` < Y. | 4.5 |
| L-9 | The five goldens whose constant lines were edited by hand are accepted under L-M1; `EMPTY_WORLD_PAGES` 81. The 11 stale failures of `p3_data_reference.py check` go to P6-10. | 23.5, 32 |
| L-10 | The friendly kinds are tried in one keyed permutation per world (stream 175, key (5, kind, 0, 0), ties by kind id); walking it, each kind is placed once at its best eligible anchor by its own rules, until `friendly_max` are placed; no other pass places a friendly kind; the floor applies only where none could be placed. Built in the full "walk until two" form. CT9's band on two-friendly worlds is dropped; each friendly kind in 15% to 70% of default worlds, reported. | 6.1, 6.5a, 6.6, 12, 20, 21 |
| L-11 | CT5: dungeons occupied restated to at least 520 per mille, reported. | 21 |
| L-12 | CT4: the carrion crow at 102 per mille; no weight was lowered, so the bound is read as 105. | 11.1b, 21 |
| L-13 | LD7 stays a stated check, tested through its function (T-23); 12a.2 stands (T26's dropped and capped rows count in `hooks.skipped` and `hooks.capped`; T26 is outside the floor's counts; T-24); T-31 is superseded by L-10. | 12a.1, 15.1, 23.4 |
| L-14 | Friendly places take row ids 1 … n, since the friendly pass runs before passes S to W. | 7.2, 20 |
| L-15 | The monster-noun grammar refuses a noun starting with `the `; the grammar stands. | 9, 11.1, 25 |
| L-16 | In goldens of worlds without creatures, the `creature_kind` and `creature_rule` empty-table lines move with r2's columns; within L-M1, since schema 33 is not yet on `main`. | 13.1, 23.5 |
| L-17 | Viewer checks are named as built: CR5 friendly, CR6 dark place, Q5 `creature_sought`; no separate heart check. The scan witnesses `dark_source`, `corrupt_floor`, `creature_friendly` and `creature_heart` go to P6-10. | 19, 32 |
| P-1 | Paul: one or two friendly creatures per world, never fewer than one, never more than two; rare is wanted; there must be a quest reason to seek them. | 6.5a, 12a |
| P-2 | Paul: every world has corrupted ground, and more of it than friendly creatures (the lead's reading: at least three corrupted mood rows). | 4.1, 4.8 |
| P-3 | Paul (Q-P6-08a-6): the four reasons and the two new friendly kinds are accepted for now; they may later be tied to a larger quest line. | 12a.3, 26 |
| [r4] P-4 | Paul (Q-P6-08a-7, 2026-12-21): "I agree they should be in two different regions." The two friendly creatures of a world lie in different regions. | 6.1, 6.5a, 27 |
| [r4] L-18 | How P-4 is built: (a) in the friendly pass, once a friendly place is placed, a candidate of a later kind in a region that already holds a friendly place is not eligible; order, instances and draws otherwise unchanged; no new stream or key; (b) no fallback into the same region, so a world may have one friendly place; the friendly floor unchanged; (c) T26's second hook takes the nearest standing town other than the first hook's giver, same metric and tie rule, keeping the one town when only one stands; (d) reader check CP10, and the recomputing checks follow (a) to (c); (e) reported targets: two friendly places in at least 90% of default worlds, each friendly kind in 15% to 70%. | 6.1, 6.5a, 6.6, 12a.2, 15.2, 20, 21 |
| [r4] L-19 | CT12 relic thrall at 29 of 200 worlds against 30 is accepted as built; the bound is restated to at least 25 of 200, reported; the alternative clause on C5 and C6 rows is dropped as unmeasured. | 21 |
| [r4] L-20 | T26 givers (E-21, audit R4-A1): every row after the first takes the nearest standing town other than the first row's giver; the first row is the first candidate in order, before the cap is applied. | 12a.2 |
| [r4] L-21 | CT2's identity is proven by the identity golden and integration's `hash --detail` comparison (seeds 0 to 4), not by the sweep. CT7's second clause and the two `load` times are not measured; they go to P6-10. | 21, 32 |

Accepted readings, by where they are written: E-1 and T-1, T-2 (L-1); E-2 (3); E-3, E-4, E-12, T-8, T-9 (4.1); T-28, T-29, I-3 (4.5); E-5, E-8 to E-10, E-17, T-7, T-10, T-11, T-13, T-19 (5); E-6, T-14, T-27 (5.1); E-7, T-12 (6.1); E-11 (6.2); E-13 (6.6); T-3 (meta keys in key order, 13.3); T-4 (the golden hashes `creature_kind` without its text columns); T-5 (9); T-6 (12); E-14 (3, 28); E-15 (28); E-16, T-24, T-25, T-32 (12a); T-16 (the readers' outer prefix is the engineer's; 15); E-18, T-30 (14); E-19 (18); T-17, T-21 (23.3, 23.4); T-15, T-18, T-20, T-22, T-26 (tests and goldens, 23); T-23 (15.1); T-31 (superseded by L-10). The integrator's settlements of r2: E-13 against the reference (the C++ was right), the eligibility of a dungeon with an inhabitant of type 1 to 5 (the C++ was right), the successor phrase (`the <plural>`), `fill_heart_enchanted` 650 in header, reference and data, the noun (L-15), and the P6-07 grid adapter passing 26 templates. [r4] E-20, T-33 to T-35 (6.1, 6.5a, 6.6); E-21 and T-36 as settled by integration (12a.2: every later row, not only the second; L-20); E-22 (15.2; the reference took the engine's message); T-37 (the hooks goldens regenerated from r4 engine inputs, no line moved); T-38 (the one-town and one-region branches held by grids only, 23.3).

## 32. [r3] Open after this stage

1. **Audit A5 and D-A2**: MSVC is proven only by CI (`stage` scope with `windows-msvc-release` and its hash comparison on the exact commit), for the `uint16` comparisons, the `sources` shift and the `uint32` luma arithmetic. [r4] Also the audit's R4-A2: the r4 diff (the region test, CP10 and the second giver) is proven on MSVC only by CI on the exact commit; nothing in it is expected to warn.
2. **Audit A6**: a third copy of the per-mille chance formula (`d % 1000 < f` in `creatures_anchor.cpp`, beside `sites_prizes.cpp` and history's `chance_pm`); the lint rule `history-local-chance` does not cover `derive/`. One helper for derivation in P6-10.
3. [r4] **Not measured by the r4 sweep** (L-21), to P6-10: CT7's second clause (no beast left in a lair at h_m ≥ 450 where a creature rule matched); the `LandMoodIndex::load` and `CreatureIndex::load` times and CT10's processor-time delta against 0.56.0 (no 0.56.0 binary was at hand); invariants 1, 2, 4, 5, 9 and 10 recomputed on only 21 of 210 worlds by `check-world`; the hash-case witnesses H1, H3 and each focus kind (22). (r3's item 3, Q-P6-08a-7 on the critic's G1, is closed by P-4.)
4. **Critic G2**: great bats and carrion crows are about 20% of all places (98 and 100 of about 1,000 in 18 worlds); the critic suggests a `world_max` of about 8 each.
5. **Critic G3**: the shade's noun "a shade of the dark sanctum" stands in fallen fortresses on corrupted ground from an overrun; the noun should follow the mood source or change.
6. **Critic G4**: corrupted rows are small (radius 3 to 5 cells) and faint at map scale.
7. **Scan witnesses not built**: `dark_source`, `corrupt_floor`, `creature_friendly` and `creature_heart` (L-17), to P6-10.
8. **P6-07 hook tests**: `engine_is_051()` in `p6_07_api.hpp` accepts only 0.51.0 and 0.53.0, so the P6-07 cases of `worldgen-tests-hooks`, `-hooks-unit` and `-hooks-property-a` to `-c` have returned with a message since 0.54.0 (they run in 0.01 s); the P6-08a hook cases run in `-creatures`. To P6-10.
9. **`p3_data_reference.py check`**: 11 stale self-check failures from before this stage, cause not traced (L-9). To P6-10.
10. **2048 scaling** (L-6): enchanted ground about 5 per mille and foci 4/2/2 per region at 2048; before L-10 every 2048 world of seeds 0 to 2 had two white stags as its friendly pair (the keyed order of L-10 now decides). [r4] Measured at 2048 (X, seeds 0 to 9): friendly pairs firebird 4, spring nymph 6, unicorn 6, white stag 4 of 10 worlds, two friendly places in two regions in every world; places median 191 (3.6 to 3.8 times 1024), hearts 16.5; covered land median 39.5 per mille for any mood and 34 enchanted; the carrion crow at 154 per mille of places (no bound at 2048); hallowed dwellers 75.0% against about 90% at 1024. Reported, not changed.
11. **Larger quest line**: the friendly-creature hooks may later be tied into a larger quest line (Paul, P-3, 2026-12-20); a note for the next digest.
12. Also open: the critic's G5 (four friendly kinds only, so pairs repeat; accepted for now) and F7 (stacked crags); the viewer engineer's notes that the blight core's dark dots are faint on the corrupted disc and that no check world's event holds more than one creature line; `gdext-terrain-check` at 877 s of its 900 s limit on `linux-gcc-release` (the 3D track's; the limit needs raising); the hand-edited constant lines of five goldens (L-9) and the 57-line hgrid block of `p6-07b-floor.txt`, which their references do not reproduce; the full debug suites, the slow suites other than the stage's own and CI scope `full`, not run for this stage by the gate.

## Revision notes

- r1 (2026-12-20): first text, from design 4, 5, 7 and 12 as of 64d73ade, P6-00 r3, P6-05 r2, P6-04 r4, P6-04a r2, P6-07b r4, P6-07a r3, P6-08b r6, P6-07 r3, proposals of 2026-12-12 to 2026-12-20 and Paul's answers of 2026-12-17 and 2026-12-20.
- r2 (2026-12-20): the calibration round after the world critic's first read (F1 to F8), the baseline census of 200 worlds and Paul's decisions P-1 (one or two friendly creatures, with a quest reason) and P-2 (corrupted ground in every world). Changes, each marked [r2] and listed in 30: dark mood sources C8 to C14 and a corrupted floor of three rows (C15); mood hearts as an anchor with their own pass and fills, and the rule filter `sources`; the friendly cap of two and floor of one; two new friendly kinds and the `quest` field; quest template T26 with `hooks` moved to the end of the pipeline; the roster's undead and barrow caps, bat colonies and the data table 11.1a; CT5 restated to eligible dungeons; the why text without tags and with names, and `report --creatures`; mood tints with an edge ring and creature glyphs by temper; new targets and invariants with floors for the poorest world; L-1 to L-9 and audit A1 to A4 written in.
- **r3 (2026-12-21), as built.** No rule and no byte changes. Status line; the friendly pass of L-10 (6.1, 6.5a, 6.6, stream 175's key (5, kind, 0, 0) in 12, determinism in 16) and the row order of L-14 (7.2, audit D-A1); the noun article of L-15 (9); the calibrated data (11.1, 11.1b, `fill_heart_enchanted` 650 in 11.3); T26 as built (12a: the floor's loop pinned to 25 templates, L-13, E-16, the giver tie, the site place); the empty world 81 pages (13.1) and L-16; `shown_from` and the why text as built (14.2, 14.3); LD7 and A3 (15.1); audit A4 to A6 (16, 17); drawing (18: `shown_from`, the glyph alias, the blend); the viewer as built (19: checks MD0 to MD2, CR0 to CR6, M30 and Q5, scan witnesses); invariant 7 (20); targets restated by L-10 to L-12, with the measurements before and after L-10 and the rest left for validation (21); hash cases (22); tests, reference, fixtures and goldens as registered (23); readings E-1 to E-19 and T-1 to T-32 written into their sections; questions decided (27); new sections 31 (every ruling and decision) and 32 (open after this stage). Where the text and the code disagreed and no ruling covered it, r3 follows the code: the friendly floor's criterion 0 finds nothing the friendly pass did not (6.6), friendly glyphs are drawn first and so lie under later glyphs (18), the kind check's article message is unreachable (9), and the browser shows creature lines in the event detail only (19).
- **r4 (2026-12-21), as built.** Paul's P-4 (Q-P6-08a-7) and lead rulings L-18 to L-21. Generator 0.57.0 and schema 33 unchanged; no new stream, key, draw, table or column. The friendly pass and the floor refuse a friendly kind in a region that already holds a friendly place, with no fallback (6.1, 6.5a, 6.6); every T26 row after the first takes the nearest standing town other than the first row's giver (12a.2, L-20); reader check CP10 after CP9 and before CP7 (15.2); determinism note (16); invariants 7 and 8 (20); the measured values of the validation sweep in every place r3 left to validation, CT12 restated (L-19), CT2 by the identity golden (L-21), new targets FR1 and FR2 (21); hash-case witnesses, no case added (22); tests and grids (23); P-4 (27); rulings and readings E-20 to E-22, T-33 to T-38 (31); open items, with G1 closed and R4-A2 and the unmeasured items added (32). Against r3, of the world files of seeds 0 to 4 at 1024 only seed 4 moved (`creature_place` and the hooks tables).
