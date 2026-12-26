# P6-09b The great matter

Stage spec, **r3, as built** (revision notes at the end). Generator **0.62.0** (P6-09a is 0.61.0), schema **37** (eight new tables, section 14), world report format **v22**, history report format v24 unchanged. **No history byte changes and no earlier derived table changes** (section 20). **No stream and no draw** (185 streams stay).

Section numbers of other specs are written "P6-07 5.3"; plain numbers are this spec's. "L-B<n>" is a lead ruling in `docs/reviews/p6-09b-lead-rulings.md`; where a ruling and r2 differed, this revision states the ruling. Every value is as shipped after calibration; 13.1 and 13.2 say which values moved from their starting values. Figures that validation records (the identity golden, the hash-case seed, the pins, cost and size, the other sets of GM14) are in the validation report and are not repeated here.

**Changes r2 → r3** (each in the section that states the rule):

- Catalogue corrections (L-B1): K3's fallen figures, K5's patron, K8's parties, and the inputs `event_site` and `structures.great` (2, 5).
- K9's bearer (L-B2, 5). K8: one candidate per declaration; label `An open war`; the Long War title only for a war of `war_min_years` (L-B18; 5, 10.4, 13.1).
- The regular choice walks the eligible set with the floor test and widens only when none passes (L-B3, L-B10; 7.1, 7.2, 14.3, invariants 4 and 9, GM6).
- Calibrated values (L-B13; 13.1, 13.2). `blighted_land` is a lesser matter only (L-B14; 5, 22).
- Reader: GM4's message on `matter_dungeon` (L-B9), `enabled` 0, a corrupt `structure.great` (15). Printing of ruins and graves (L-B19; 17, 18). Viewer as built (18).
- Measured results (22), Paul's decisions on Q-P6-09b-7 to 11 (27), what is left (29).

Read: design 5 ("From history to play": The great matter, Quest hooks, Rumours carry the hooks, Outlaws), 7 (great dungeons), 9, 12 ("Great matters: one or several"); proposals "The great matter: a new P6 stage" and "The moon, seasonal looks and one great matter" (2026-12-20, Q-GM-1); P6-07 r3 (terms, givers, places, type codes, floors), P6-07b, P6-04a, P6-08a (moods), P6-09 r4 9.5 (great dungeons), P6-09a r1 (the world at 0.61.0), `schema.md`.

## 0. Scope and words

In scope: one new pipeline stage, `matter`, which chooses the world's great matter and up to three lesser matters from the final tables and stores each as a record of places, actors, events and keys; a tie between the great matter and the world's great dungeons, with the unused ones marked free; a link table from matters to quest hooks; a title; the data kind `matter` and the tuning `derive.matter`; reader, reports, viewer.

Out of scope, and never stored: quest steps, an ending, rewards, who speaks, how far rumours travel, any text but the title (runtime and enrichment, design 9); any change to `quest_hook`, `structure` or any other earlier table; outlaw camps (P6-09c); organic mark edges (P6-08e).

- Every term of P6-07 2 applies: E, live, alive, living, not ended, stands, open, role and value lookups, latest and smallest, cell, d², nearest town N(p, X), capital cap(c), seat cell, open holding, class, dark artifact, prize site, ruler at E, in force at E, order seats and L(o), points at, dungeon, findable. Event kinds are named by key and found through the compiled catalogue; numbers in brackets are for the reader only.
- **Matter**: one candidate that was chosen. **The great matter**: the matter of rank 1. **Lesser matter**: rank 2 and up.
- **Subject**: the one entity a matter is about, (`subject_type`, `subject`).
- **X(m)**: the event set of candidate m, a set of distinct event ids defined per kind (5).
- **Evil god**: `god.camp` = 2. **Evil artifact**: one whose `god` ≠ 0 is evil.
- **Great structure**: a `structure` row with `great` = 1. It **covers** site s when `structure_site` has (s, that structure) with `role` 1 or 2.
- **Region name at E** of region R: the `name` of R's `region_name` row with the largest `from_year`, else `region.name`.
- n: the map size in cells (`meta` map size). `div` is floor division of non-negative integers.
- Type codes: P6-07 5.1 (1 race, 2 god, 3 civilization, 4 settlement, 5 region, 6 figure, 7 faction, 8 monster, 9 site of either table, 10 artifact, 12 chronicle, 20 event, 21 prize, 23 copy) and new here **24 structure** (`structure.id`).

## 1. Purpose

Design 5: the game has no scripted main quest. Every world has one great matter, the largest thing its history left unresolved; the generator chooses it in derivation and stores it with its places, so the choice is the same for everyone, can be measured and shows in the viewer; it needs things held by several realms and found in several kinds of place; where they fit, its places are the great dungeons. Paul, 2026-12-23: several great dungeons give the arc more to work with, and those it does not use serve smaller quest lines.

The stage answers four questions from the frozen record and stores the answers:

1. **What** is unresolved and how large it is: a closed list of eleven kinds, each with an exact test at E and an integer score (5, 6).
2. **Which** one is the world's: the largest score in a total order; a ladder of fallbacks that always ends in a matter (7).
3. **Where and who**: the heart, the approach, strongholds, seats, scars, the realms, figures, factions, monsters, gods and peoples in it, the events that made it, and the keys (relics, items, books, chronicles) that bear on it, spread over several regions and holders (8 to 10).
4. **What it uses**: which great dungeons and which quest hooks belong to it, and which great dungeons are free (11, 12).

The record states a situation. It scripts nothing (25).

## 2. Inputs

Committed rows, through `StageContext` as P6-07 3: `region`, `region_name`, `region_control`, `race`, `god`, `civilization`, `settlement`, `figure`, `book`, `faction`, `monster`, `monster_kind`, `artifact`, `artifact_kind`, `artifact_holding`, `site`, `derived_site`, `event`, `event_participant`, `event_value`, `event_cause`, `relation`, `dungeon`, `dungeon_prize`, `spellbook`, `chronicle`, `land_mark`, `quest_hook`, `quest_hook_param`, `quest_template_param`, `structure`, `structure_site`, `event_site` (K12; L-B1); the meta key `structures.great` (K12's G), read through `StageContext::stage_meta(key)`; new accessors where `StageContext` lacks one (`structures()`, `structure_sites()`, `quest_hooks()`, `quest_hook_params()`, `chronicles()`, `land_marks()`, `region_names()`, `event_sites()`). The type of a hook parameter is read from the committed `quest_template_param` rows by (template, seq), never from the compiled template catalogue (L-B12). Resting places from `derive::resting_places`; `derive::ruin_site_of`, `settlement_stands`, `site_open_at_end`, `first_in_role` (`places.hpp`; `check_place_world` runs first). Data kind `matter` (13.1), tuning `derive.matter` (13.2). No layer is read. No seed is read.

## 3. Place in the pipeline and in the code

- Stage **`matter`**, the twentieth and **last**, after `hooks` (it reads the final hooks). `STAGE_NAMES` and `implemented_stages()` gain it last; listed in `meta.stages`; `generate --until hooks` (or earlier) skips it and leaves its eight tables empty.
- Precondition: `matter: input precondition: no region rows` (P6-06 L-B4). A world in which `hooks` or `structures` did not run cannot reach this stage: the stage refuses to run unless both ran in the same run.
- Files: `worldgen/src/derive/matter.cpp` (stage, choice, ladder, order of rows, meta), `matter_kinds.cpp` (5, 6), `matter_compose.cpp` (8 to 12), `matter_title.cpp` (10.4), `matter_internal.hpp`, `matter_checks.cpp` (15); public `worldgen/derive/matter.hpp`, `worldgen/stages/matter.hpp`; reader `worldgen/inspect/matter_index.hpp` (`src/inspect/matter_index.cpp`); report `src/inspect/matter_report.cpp`; data kind in `src/data/kinds_matter.cpp`.
- One thread. Order of work: candidates of kinds 1 to 11 in number order (5); scores (6); the choice and the ladder (7; every candidate for rank 1, regular or from the ladder, is composed as rank 1 before it is accepted, 7.1 and 7.2); for each chosen matter in rank order: actors (8), places (9), events (10.1), keys and great dungeons (10.2, 11; rank 1 only for keys), hooks (12), title (10.4); sort and write (14.2); meta (14.3).

## 4. Rules common to all kinds

1. Each kind yields **candidates** from its source rows, scanned in ascending id of the table named. A candidate is (kind, subject, state, heart, defining event, X, core actors, bonus B).
2. **One candidate per (kind, subject).**
3. **State** (what "unresolved" means now): **1 at large** (it acts or may act), **2 contained** (sealed, hidden or watched; it holds only while someone keeps it so), **3 unredressed** (the harm is done and stands: a hold taken, a people reduced, a realm fallen). An unredressed matter is one to undo or avenge, never one that cannot be completed, and the stored hooks for it must name what can still be done. (This stage stores no hook of its own, 12: the sentence binds the hooks linked by `matter_hook` and the quest line the runtime writes; the census reports every state-3 great matter that has neither a linked hook nor an actor of role 1 or 3, GM11.) The state was called "lost" in r1; Paul accepted such matters as great matters (Q-P6-09b-2, 2026-12-24) and the word was changed because "lost" reads as unwinnable. A state-3 candidate is eligible for rank 1 only when `allow_unredressed` is 1; it is always eligible as a lesser matter.
4. **Heart**: one place, in one of four forms: 1 a site s (cell of s; `settlement` = s.`settlement`), 2 a settlement u, 3 a region R (its seed cell), 4 a bare cell (region, x, y) with no entity. A candidate whose heart cannot be formed is dropped (`matter.skipped` +1).
5. **Defining event**: never 0; a candidate without one is dropped (`matter.skipped` +1).
6. A kind whose data `enabled` is 0 yields no candidate.
7. **Location of an artifact** a, loc(a), from its open holding h: state 1 (kept by realm k): the seat place of k (form 2 at cap(k), else form 3 at k.`home_region`), holder realm k. State 2 (borne by figure f): the seat place of f.`civ` when that realm is live, else none. State 3 (hoarded by monster m): form 1 at m.`lair_site`; none when that site does not exist. State 4 (lost): form 1 at the prize site of a when ≠ 0, else form 4 at h's (`region`, `x`, `y`). State 5 (buried): form 1 at the prize site, else at the resting place of the holder, else none. State 6: form 1 at h.`site`. The holder realm is 0 except for state 1.
8. **Seat place** of a realm c: live: as above. Ended: u = c.`capital`; form 2 at u when u stands; else form 1 at `ruin_site_of(u)` when ≠ 0; else form 2 at u; u = 0: form 3 at c.`home_region`.

## 5. The kinds

Eleven regular kinds and two floor kinds (7). For each: **source**, **eligible at E** (this is the test of "unresolved"), **state**, **heart**, **defining event**, **X**, **core actors** (role: entity; roles in 8.1), **bonus B** (before the cap of 6). Thresholds in backticks are tuning (13.2).

**K1 `horror_awake`** (design: "a horror awake in a lost hold"). Source: living monsters m whose kind has `wake` 3. Let x = the latest event naming m as `monster` among kinds `deep_woken` (94), `deep_sealed` (95), `hold_lost` (96), `warren_sealed` (99). Eligible: x is a 94 or a 96, and L = m.`lair_site` exists. State 3 when m has at least one 96, else 1. Heart: site L. Event x. X: every event with a participant (8, m). Core: threat m; heir = the first `civilization` of m's latest 96 (else of x) when live, else that realm as fallen. B = 150 × (number of 96 naming m).

**K2 `horror_sealed`**. Source and x as K1. Eligible: x is a 95 or a 99, and L is open (the condition of P6-07 T7). State 2. Heart L. Event x. X as K1. Core: threat m; warden = the first `civilization` of x when live; heir = the owner of x.`settlement` when it stands, the owner is live and is not the warden. B = 100 when an order's `sworn` row in force at E names (9, L) or (4, x.`settlement`), else 0.

**K3 `dark_relic`** (design: "an evil relic corrupting a line of rulers"). Source: artifacts a. Let c = the number of events of kind `artifact_corrupted` (117) or `bearer_corrupted` (118) naming a as `artifact`. Eligible: c ≥ `relic_min_corruptions`, and loc(a) is not none. (An artifact is never destroyed, so it is unresolved while it exists; a casting out moves it, it does not end it.) State 1 when the open holding is state 1 with a live holder, state 2 (borne), state 3 or state 6 at an open site; else 2. Heart loc(a). Event: the latest such 117 or 118. X: every event with a participant (10, a), and every event that has one of those 117 or 118 among its causes. Core: bearer = the holder realm and its ruler at E (state 1), the bearing figure (2), the monster (3); heir = a.`civ` when live and not the holder; fallen = the `figure` of each `bearer_corrupted` (118) naming a whose figure is dead, then the three latest of those (117 names no figure in the catalogue; L-B1, L-B6); patron a.`god` when ≠ 0. B = 80 × c, plus 60 when the state is 1.

**K4 `hoard_regalia`** (design: "a dragon on a realm's regalia"). Source: artifacts a of class 3 or 4 with open holding of state 3, holder m living, a.`civ` ≠ 0, a not eligible for K3 (under the thresholds in use: the shipped ones, or the relaxed ones on ladder step 2), m.`lair_site` existing. Eligible: as the source (a living monster keeps it). State 1. Heart: site m.`lair_site`. Event: the open holding's `event`. X: events with a participant (10, a) or (8, m). Core: threat m; heir a.`civ` when live, else that realm as fallen. B = 150 when a.`civ` is live, plus min(150, `monster_kind.might` of m div 40).

**K5 `scourge`** (a monster nobody could end; P6-09a: the hydra a levy can only maim). Source: living monsters m whose kind has `wake` ≠ 3, with L = m.`lair_site` existing. Let r = the number of `monster_raid` (48) naming m, h = the number of `hero_slain` (89) naming m as `monster`, w = 1 when a `monster_driven_off` (51) naming m has value `maimed` 1, else 0, o = 1 when L.`settlement` ≠ 0 (it lairs in a place it took), else 0. Eligible: r ≥ `scourge_min_raids`, or h ≥ 1, or w = 1, or o = 1. State 3 when o = 1, else 1. Heart L. Event: the latest event naming m among kinds 48, 89 and 51; none: m.`born_event`. X: events with a participant (8, m). Core: threat m; heir = the realm of record of L.`settlement` (its `founder_civ`) when live, when o = 1; patron = the god in role `actor` of m.`born_event` when that is a `divine_monster` (103; the catalogue's role for the god is `actor`, L-B1). B = 100 × min(2, h) + 100 × w + 100 × o + min(100, might div 60).

**K6 `last_refuge`** (design: "a people reduced to its last refuge"). Source: races r with `present` 1. C_r = the realms of race r; L_r = the live ones. lost(r) = the settlements whose `founder_civ` is in C_r and which do not stand or whose `owner_civ` is not in L_r. Eligible: |L_r| = 1 (its realm c); c owns 1 to `refuge_max_towns` standing settlements; |lost(r)| ≥ `refuge_min_lost`. State 3. Heart: form 2, the standing settlement of c of the largest `population`, then the smaller id. Event: the largest `ruin_event` among the settlements of lost(r) that do not stand; none: the largest `ending_event` of an ended realm of C_r; none: dropped. X: the non-zero `ruin_event`s of lost(r), the `ending_event`s of the ended realms of C_r, and every `people_expelled` (62) naming (1, r). Core: people r; heir c; threat = the foe: the live realm not in C_r that owns the most settlements of lost(r) which stand, then the smaller id; when none stands in another's hands, the realm not in C_r, live, named as a type-3 participant by the most events of X, then the smaller id; none: no threat. B = 200 when c owns exactly one standing settlement.

**K7 `fallen_realm`** (an unavenged fall). Source: ended realms c with `ending_event` e ≠ 0. k = the first type-3 participant of e with id ≠ c. Remnants of c: (a) an artifact with `civ` = c whose open holding is state 1 with a live holder ≠ c; (b) an artifact with `civ` = c whose open holding is state 3, 4 or 5; (c) an order (faction kind 3) with `civ` = c, not ended; (d) c's annals (`chronicle` kind 1, subject c) in `state` 2. ρ = the number of the classes (a) to (d) present. T = the settlements with `founder_civ` = c. Eligible: k exists and is live; ρ ≥ 1; |T| ≥ `fallen_min_towns` or c.`ended_year` − c.`founded_year` ≥ `fallen_min_years`. State 3. Heart: the seat place of c (4.8). Event e. X: events with a participant (3, c) and year ≥ c.`ended_year` − `fallen_window_years`. Core: fallen c; threat k; people c.`race`; heir = each order of (c), ascending id, at most two. B = 80 × ρ, plus 60 when c.`capital` stands with `owner_civ` k.

**K8 `long_war`** (a war open at the end). Source: `relation` rows of kind `war` with `until` NULL, types 3 and 3, whose `since_event` w is of kind `war_declared` (so joined rows are not sources). Eligible: both realms live; E − `since` ≥ `war_min_years`. State 1. Subject (20, w). Heart: form 3 at the `region` of the latest event of X with `region` ≠ 0; none: the seat place of `b_id`. Event w. X: w, and every event with id > w that names both realms as type-3 participants. Core: party = the first type-3 participant of w by seq (the attacker; the catalogue's roles are `attacker` and `defender`, L-B1), then the other realm. B = min(200, (E − `since`) div 5). One candidate per declaration: when two open `war` rows share a `since_event`, the row of the smaller relation id gives the candidate, its heart and its parties (4.2; audit A6). The **age** of a war at E is E minus the year of its `war_declared` event w, which is the row's `since`; the eligibility test, B and the title rule of 10.4 all read this age.

**K9 `dominion`** (realms under a yoke). Source: live realms o that are `b_id` of at least one `vassal` row in force at E with a live `a_id`. V = those vassals. q = 1 when some v in V has a `vassal_rebelled` (125) with `rebel` v and `overlord` o and id > that row's `since_event` (a rebellion that did not free it), else 0. Eligible: |V| ≥ `dominion_min_vassals`, or q = 1. State 1. Heart: the seat place of o. Event: the largest `since_event` of the rows of V. X: events of kinds 121 to 128 with a participant (3, o). Core: threat o; bearer = o's ruler at E (the figure of o's open `ruled` row) when either a `bearer_corrupted` (118) names that figure in role `figure`, or an `artifact_corrupted` (117) names o as `civilization` with an id above the `since_event` of that `ruled` row (the court was corrupted in this ruler's time; a 117 whose id equals the `since_event` gives no bearer) (L-B2; r2's rule, "a 117 names that figure", could not occur); heir = the vassals of V by ascending `since`, then id, at most four. B = 80 × min(3, |V|) + 80 × q, plus 80 when the bearer exists.

**K10 `hidden_faith`** (a faith driven under). Source: factions f of kind 1, not ended, with `status` 2. H = the `hidden_in` rows in force at E with `a_id` f whose settlement stands. S = the smallest open `site` of kind 7 whose `origin_event` is a `cult_suppressed` (108) or `cult_uncovered` (131) with first `faction` f; 0 none. Eligible: |H| ≥ `faith_min_towns` or S ≠ 0. State 2. Heart: form 1 at S when ≠ 0; else form 2 at the settlement of H of the largest `population`, then the smaller id. Event: the latest event naming (7, f) among kinds 108, 129 `cult_hidden`, 131; none: f.`founding_event`. X: events with a participant (7, f). Core: threat f when f.`god` is evil, else party f; patron f.`god`; warden = the first `civilization` of the latest 108 naming f, when live. B = 100 when the god is evil, plus 60 × min(3, |H|).

**K11 `blighted_land`** (a great blight that never lifted). Source: events b of kind `blight` (92) with value `strength` ≥ `blight_min_strength`, that have a `land_mark` row with `event` = b (the smallest such row, k). Eligible: as the source (a mark never ends). State 1 when b's first `figure` is alive, else 3. Subject (20, b). Heart: form 4 at k's (`region`, `x`, `y`). Event b. X: b, and every event with b among its causes. Core: threat = b's first `figure` when alive, else that figure as fallen (none when b names no figure); heir = the realm of the `region_control` row of k.`region` with `to_year` NULL, when live. B = 100 × (`strength` − 1), capped by 6. **At this version a blighted land is a lesser matter only (L-B14).** Its X is the blight and the events it caused, one event in ten of the eleven worlds of 200 that have a candidate and two in the other, so composed as rank 1 it stores fewer than three events and fails the floor test of 7.2 whatever its base (tried at 500 and 600); the walk of 7.1 passes over it. It could be the great matter only as the one eligible candidate of a world, by widening. It is a lesser matter in 10 worlds of 200. Giving it a third stored event is a rule change left to P6-09e (29).

Floor kinds (candidates only on the ladder, 7.2):

**K12 `great_delve`** (the world's greatest dungeon and what lies unrecovered in it). Source: the structure G = the meta key `structures.great` when ≠ 0 (`MatterInput::great_first`); s = its owner site (`owner_id` when `owner_type` is 9, else none). State 2 when the `dungeon` row of s has an inhabitant, else 3. Subject (24, G). Heart: form 1 at s. Event: s.`origin_event`. X: every event with an `event_site` row for a site that G covers. Core: threat = the dungeon's inhabitant when its `inhabitant_type` is 1 to 3 (a living monster); heir = s.`founder_civ` when live, else as fallen when ≠ 0. B = 0.

**K13 `elder_seat`** (the oldest realm's seat and what became of it). Source: the `civilization` row minimising (`founded_year`, id) among the ended realms; none ended: among all. State 3 when ended, else 2. Subject (3, c). Heart: the seat place of c. Event: c.`ending_event` when ≠ 0, else c.`founding_event`. X: events with a participant (3, c). Core: fallen c when ended, else heir c; people c.`race`. B = 0.

Kinds deliberately not on the list (readings, 24): a corrupt court alone (it is K3 when the relic has done it twice, a hook otherwise); an heir in exile, a guild barred, a disbanded order (hooks, never the largest thing); an order keeping watch (a warden of another matter, 8.2); a wasting (it ends in history).

## 6. Score

For a candidate m of kind κ, with X = X(m):

```
n_e  = |X|
n_r  = number of distinct civilization ids among the type-3 participants of X
n_u  = number of settlements that do not stand and whose ruin_event is in X
span = (largest year in X) − (smallest year in X)            (0 when X is empty)

S(m) = base_κ
     + min(events_cap, events_w × n_e)
     + min(realms_cap, realms_w × n_r)
     + min(ruins_cap,  ruins_w  × n_u)
     + span × span_cap div max(1, E)
     + min(bonus_cap, B)
```

`base_κ` is the kind's data value (13.1); the other names are tuning. All int64; with the ranges of 13 S < 2³¹.

**Total order** of candidates, largest first: (S descending, kind number ascending, `subject_type` ascending, `subject` ascending). No two candidates share (kind, subject), so the order is total.

Why this shape: "largest" is read as the weight a thing has in the record (how many events, how many realms, how many ruins, how long), plus what its kind makes of it. The generic terms are the same for every kind, so a kind's base alone sets how readily it wins, and the calibration has one knob per kind.

## 7. The choice

### 7.1 Regular choice

1. Build every candidate of K1 to K11 (5) with the shipped thresholds; score each.
2. The **eligible set** for rank 1: candidates with S ≥ `worthy_score`, without the state-3 ones when `allow_unredressed` is 0.
3. Walk the eligible set in the total order, composing each candidate as rank 1, and take the first that passes the floor test of 7.2. `matter.floor` = 0. (L-B3: Paul's "no boring worlds" binds the regular choice as it binds the ladder. r2 took the first of the set untested, which gave thin great matters in seeds 13 and 81.)
4. When the eligible set is not empty and none of it passes, take its first candidate and widen it by the three rules of 7.2: `matter.widened` = 1, `matter.floor` = 0. This path occurs in no default world of 200 at the shipped values (29).

`matter.skipped` counts the candidates dropped (4.4, 4.5) in the build of step 1 only, not in the relaxed build of the ladder.

### 7.2 The ladder ("no boring worlds")

When the eligible set is empty, in this order, the first step that gives a candidate:

| `matter.floor` | Step | Candidates |
| --- | --- | --- |
| 1 | **Below the bar** | every candidate of 7.1 step 1, whatever its score and state: the first in the total order |
| 2 | **Relaxed** | K1 to K11 built again with the relaxed thresholds: `relic_min_corruptions` 1; `scourge_min_raids` 1; `refuge_min_lost` 2; `fallen_min_towns` 1 and `fallen_min_years` 0 and ρ ≥ 0; `war_min_years` 0; `dominion_min_vassals` 1; `faith_min_towns` 1; `blight_min_strength` 1. The first in the total order |
| 3 | **Great delve** | K12 |
| 4 | **Elder seat** | K13 |

K13 has a candidate in every world with a `civilization` row. A world with none has no matter: no `matter` row, `matter.kind` 0 (not seen in any generated world; a history founds at least one realm). The ladder draws nothing.

**A matter from the ladder meets the full richness floor** (Paul, 2026-12-24: "no boring worlds, we don't want the player to invest in a character for a world and then find out that there isn't much to do in that world"). This holds for every step, the floor kinds K12 and K13 included.

- **Floor test.** A candidate passes when, composed as rank 1 (8 to 11, with it as M₁), it has at least 3 places in at least 2 distinct regions, at least 2 actors, at least 2 keys and at least 3 stored events (the five counts of invariant 9).
- **Next rung.** On each step the step's candidates are walked in the total order and the first that passes the floor test is taken. A step none of whose candidates passes gives no candidate, and the next step is tried. Steps 3 and 4 have at most one candidate each, so a K12 that fails goes to step 4.
- **Widening (ladder step 4, and the regular choice by 7.1 step 4).** When K13's candidate fails the test it is taken all the same (`matter.floor` 4), and so is the first eligible candidate of 7.1 when none passes (`matter.floor` 0). The composition of the candidate taken is widened, `matter.widened` = 1, by these rules in this order, each applied only while a count it names is short. In the rules c is the matter's subject when the subject is a realm (K13, and K7 or K9 on the regular path). **When the subject is not a realm** (a monster, an artifact, a race, a faction, an event) rule 1 excludes no realm, and rule 3 has no race step and takes the events not yet stored in ascending id (L-B10):
  1. *Realms*, while places < 3, regions < 2 or actors < 2: each other `civilization` row in ascending (`founded_year`, id) whose seat place (4.8) is not yet a place and, when only the regions are short, lies in a region not among the places: the realm joins the actors (role 5 when live, else 7; `event` as 8.2) and its seat place joins the places with role 6 and ref (3, id).
  2. *Regions*, while places < 3 or regions < 2: each `region` row in ascending id that is not the region of a place: a place of form 3 at its seed cell, role 6, ref 0, 0.
  3. *Events*, while the stored events number fewer than 3: the events not yet stored that name (1, c.`race`) as a participant, in ascending id, then any event not yet stored, in ascending id; role 2. X, the score, `origin_event` and the actors do not change.
  
  Widened actors and places are laid after all others of the matter, in the order added. `matter.widened` is 1 whenever the widening ran, even when no rule added a row. Keys, the great-dungeon ties and the record are those computed before the widening and are not recomputed after it (L-B6). Keys are not widened: step 3 of 10.2 already takes findables up to `keys_floor`. K13's core gives two actors (the realm and its race) in every world. So with the shipped tuning the floor holds after widening in every world with at least 3 `region` rows, 3 `event` rows and 2 findables (P6-07b gives four); only a world short of those rows ends with `matter.thin` 1.

A matter from the ladder is otherwise composed like any other (8 to 12), so it too has its approach, its keys in several regions and its great dungeons. Whether it is worth the name is still measured and judged, not assumed (22, GM2 and GM12).

### 7.3 Lesser matters (Q-P6-09b-4)

After the great matter M₁, when `lesser_max` > 0: walk the candidates of 7.1 step 1 in the total order (floor candidates never), and take q as the next lesser matter when all hold, until `lesser_max` are taken:

- S(q) ≥ `lesser_min_score`;
- q's kind differs from the kind of every matter taken so far;
- q's **core set** (its subject and its core actors of roles threat, bearer and heir, as (type, id) pairs) is disjoint from the core set of every matter taken so far;
- q's heart is not the heart of a matter taken so far (same form and same entity or cell).

Ranks 2, 3, … in the order taken. A lesser matter is composed like the great one except that it gets no keys (10.2) and ties great dungeons only by its heart (11).

## 8. Actors

### 8.1 Roles

| `role` | Word | Who |
| --- | --- | --- |
| 1 | threat | what or who does the harm |
| 2 | bearer | who holds or carries the bane now |
| 3 | heir | who lost by it and lives, or would gain by its end |
| 4 | warden | who contains it or watches it |
| 5 | witness | a live realm it touched besides |
| 6 | patron | a god behind it |
| 7 | fallen | a dead figure or ended realm at its centre |
| 8 | people | a race |
| 9 | party | one side of a matter with no single wrongdoer |

Actor types: 1, 2, 3, 6, 7, 8.

### 8.2 Composition

In this order; an entity already present (same type and id) is not added again:

1. **Core**: the kind's core actors, in the order 5 names them. A core actor whose entity is 0 or does not exist is left out.
2. **Wardens**: every order o (faction kind 3, not ended) with a `sworn` row in force at E naming the subject (same type and id), (9, the heart's site), (4, the heart's settlement) or, for a subject artifact, (10, a); ascending faction id; role 4.
3. **Patrons**: the gods named as type-2 participants of X, by the number of events of X naming them descending, then id; at most two; role 6.
4. **Witnesses**: the live realms named as type-3 participants of X, by the number of events of X naming them descending, then id; at most `witness_max`; role 5.

The caps (two patrons, `witness_max`) count rows added by that step: an entity already an actor is skipped and does not use the cap (L-B6).

Each row stores `event`: the latest event of X naming the entity; when none, the matter's defining event.

## 9. Places

### 9.1 Roles

| `role` | Word | Rule, in this order |
| --- | --- | --- |
| 1 | heart | the candidate's heart |
| 2 | approach | N(heart cell, the heart's settlement when its form is 2, else 0): the standing town nearest the heart, where talk of it is loudest (design 5); none when no other settlement stands |
| 3 | stronghold | for each actor of role 1, 2 or 9 in actor order: a live realm: its seat place; a faction of kind 3: form 1 at its open seat, else at L(o); a faction of kind 1: form 1 at its `seat` when that site is open; a living monster: form 1 at its `lair_site`; an alive figure: the seat place of its `civ` when live |
| 6 | seat | for each actor of role 3, 4 or 7 in actor order, at most `seats_max`: a realm: its seat place (4.8); a faction of kind 3: its open seat, else L(o); a dead figure: form 1 at its resting place when ≠ 0 |
| 7 | scar | the settlements counted in n_u (6), by `ruin_event` descending, at most `scars_max`: form 1 at `ruin_site_of(u)` when ≠ 0, else form 2 at u |
| 4 | key place | 10.2: where a key lies |
| 5 | record | 10.3: where the chronicle lies |

Rows are laid in the order of the table (heart, approach, strongholds, seats, scars, key places, record). A place equal to an earlier one of the same matter (same form and same site, settlement or region; for form 4 the same cell) is not added again; whatever would have named it names the earlier row. `seats_max` and `scars_max` count rows laid, not folded duplicates (L-B6).

How a place is printed (a ruin as `the ruin of <settlement>`, a grave as `the grave of <figure>`) is a matter of the dossier and the viewer only and changes no stored byte (L-B19; 17, 18).

### 9.2 Columns

`form` 1 to 4 (4.4); `site`, `settlement`, `region`, `x`, `y` as P6-07 5.3 (form 4: `site` 0, `settlement` 0, the cell itself); `structure` = the structure covering `site` (role 1 or 2 of `structure_site`) when `site` ≠ 0, else the hold structure (`owner_type` 4) of `settlement` when one exists, else 0; `ref_type`, `ref_id` = the actor (strongholds and seats), the settlement (scars), else 0, 0.

## 10. Events, keys, record, title

### 10.1 Events

From X (and always the defining event d): the **origin** o = the smallest id; the **latest** l = the largest id; and the events of X other than o, l and d by (`salience` descending, id ascending) until `events_max` are held in all. Stored in ascending event id; `role` 1 origin, 3 latest, 4 defining, 2 any other; an event that is two of these takes the largest role number. X empty: the defining event alone (role 4).

### 10.2 Keys (rank 1 only)

Design 5: the matter "needs things held by several realms and found in several kinds of place". A **key** is a stored thing that bears on the matter: an artifact (type 10), a lesser item (type 21, a `dungeon_prize` of kind 3), a book copy (type 23) or a chronicle (type 12). The record says that it bears and where it lies; what the player does with it is the runtime's.

**Location** of an item: an artifact: loc(a) (4.7; none: not a candidate); a lesser item: form 1 at its `site`; a copy: form 1 at its `site` when ≠ 0, else form 2 at its `settlement`; a chronicle: likewise. Its **holder realm**: loc's holder realm; else the `owner_civ` of the location's settlement when it stands and that realm is live; else 0.

**Bound items** (class 1), the matter's actors being A:

- artifacts a other than the subject with a.`civ`, a.`maker`, a.`god` or the holder of any of a's holdings (by its `holder_type`) in A;
- copies whose book's `author` is in A;
- chronicles whose subject is in A, other than the one taken as the record (10.3).

**Steps:**

1. **Bound keys.** Repeat up to `keys_bound_max` times: among the bound items not yet taken, take the one minimising (ur, uh, −g, type, ref), where ur = 1 when its location's region already holds the heart or a key, else 0; uh = 1 when its holder realm is ≠ 0 and already holds a key, else 0; g = 1 when its location's site is covered by a great structure, else 0. Class 1.
2. **Great keys.** For each great structure tied by 11 with tie 3, 4 or 5, in ascending structure id: its best item not yet taken, among the findables at the sites it covers (a kind-1 prize as the artifact (10, `ref`), a kind-3 prize as (21, id)) and the copies at those sites: minimising (q, −`worth`, type, ref) with q = 0 for an artifact, 1 for a lesser item, 2 for a copy (`worth` 0). Class 2. A tied great structure with no such item gives no key (`matter.great_keyless` +1).
3. **Floor keys.** While the keys number fewer than `keys_floor`: among the findables of all dungeons not yet taken, the one minimising (ur, −`worth`, type, ref), ur as in step 1. Class 3. None left: `matter.keys_short` = `keys_floor` − keys.

Each key adds its location as a place of role 4 (9.1) and stores that place's `seq`. Keys are stored in the order taken.

### 10.3 Record

Design 5: "the oldest chronicles point at it". Among the `chronicle` rows whose subject is an actor of the matter (kind 1 for a realm, kind 2 for an order), the one minimising (`from_year`, id): `matter.chronicle` = its id, and its location (10.2) is the place of role 5. None: 0, no place. A chronicle with no location keeps `matter.chronicle` and adds no record place.

### 10.4 Title

A title is built from the kind's `forms` (13.1), with no draw.

- Placeholders: `{subject}` the subject's name (a monster's, artifact's, realm's or faction's `name`; a race's `plural`; for types 20 and 24, empty); `{heart}` the heart's name (a `site` row's `name`; else its settlement's `name`; else the region name at E of its region); `{realm}` and `{realm2}` the names of the first and second realm among the actors in actor order; `{people}` the `plural` of the first role-8 actor, else of `{realm}`'s race; `{god}` the name of the first role-6 actor. A name that is missing gives the empty string.
- With F the number of forms and i₀ = (`subject` + 31 × heart region) mod F: try forms i₀, i₀ + 1, … (mod F); take the first all of whose placeholders are non-empty and whose text is at most 96 bytes. None: the compiled form `The Matter of {heart}` (`matter.title_fallback` +1); when that passes 96 bytes, the heart's name cut to fit at a byte that ends a character.
- Inside a title a substituted name that starts with `The ` after the title's first byte has it written `the ` (the history renderer's rule, restated in `matter_title.cpp`: the renderer's helper is private to `history/digest.cpp`).
- **K8 `long_war` (L-B18).** Its first form, `The Long War of {realm} and {realm2}`, is used only when the war's age at E (5, K8: E minus the year of the subject, the `war_declared` event) is at least the shipped `war_min_years`, never the relaxed threshold. For a younger war, which only ladder step 2 admits, form 0 is skipped and the walk goes on from i₀ as written, so the title is `The War for {heart}`. No tuning field was added. A war old enough takes either form by i₀ as any kind does: of the seven `long_war` great matters in 200 worlds four are titled `The Long War of …` and three `The War for …`, one of the three by this rule (seed 123, a war two years old).
- A title is not a registered name: it is not entered in the name registry, need not be unique, and is not passed through the name filter (it joins names that already passed).

Shipped forms (data; the last form of each kind uses only `{heart}`, which is never empty):

| Kind | `label` | `forms` |
| --- | --- | --- |
| `horror_awake` | A horror awake | `{subject} Unbound` · `The Dark under {heart}` · `The Loss of {heart}` |
| `horror_sealed` | A horror sealed | `The Sleeper of {heart}` · `The Seal on {subject}` · `The Shut Gate of {heart}` |
| `dark_relic` | A dark relic | `The Shadow of {subject}` · `The Curse on {realm}` · `The Bane of {heart}` |
| `hoard_regalia` | Regalia in a hoard | `{subject} in the Hoard of {heart}` · `The Lost Crown of {realm}` · `The Hoard of {heart}` |
| `scourge` | A scourge | `{subject}, Scourge of {realm}` · `The Terror of {heart}` |
| `last_refuge` | A last refuge | `The Last Hearth of {people}` · `The Twilight of {people}` · `The Last Days of {heart}` |
| `fallen_realm` | A fallen realm | `The Fall of {subject}` · `The Unavenged of {heart}` · `The Ashes of {heart}` |
| `long_war` | An open war (L-B18; r2: "A war without end") | `The Long War of {realm} and {realm2}` (only for a war at least `war_min_years` old at E) · `The War for {heart}` |
| `dominion` | A dominion | `The Yoke of {subject}` · `The Bound Crowns of {heart}` · `The Dominion of {heart}` |
| `hidden_faith` | A hidden faith | `The Hidden Fire of {god}` · `{subject} in the Dark` · `The Whisper in {heart}` |
| `blighted_land` | A blighted land | `The Blight on {heart}` · `The Withering of {heart}` |
| `great_delve` | A great delve | `The Depths of {heart}` |
| `elder_seat` | An elder seat | `The First Seat of {people}` · `The Old Seat at {heart}` |

## 11. Great dungeons

One row of `matter_dungeon` per great structure x, ascending structure id; s = its owner site. For the great matter M₁, the first tie that holds:

| `tie` | Word | Holds when |
| --- | --- | --- |
| 1 | heart | x covers the heart's site of M₁ |
| 2 | holds a key | x covers the location site of a bound key of M₁ (10.2 step 1) |
| 3 | near | d²(cell of s, heart cell) ≤ r² with r = n × `great_reach_permille` div 1000 |
| 4 | on its land | the `region_control` row of s's region with `to_year` NULL names a realm that is an actor of M₁ in role 1, 2, 3, 4 or 9 |
| 5 | kin | s.`founder_civ` ≠ 0 is a realm actor of M₁, or s.`monster` ≠ 0 (a `site` row) is a monster actor of M₁ |

Ties 1 and 2 are found after step 1 of 10.2; ties 3 to 5 before step 2, which reads them. A tied structure stores `matter` = 1.

A structure not tied to M₁ is then offered to the lesser matters in rank order: the first whose heart's site it covers takes it with `tie` 1 and `matter` = that rank. Otherwise it is **free**: `matter` 0, `tie` 0. A free great dungeon is one the great matter does not use; smaller quest lines may (Paul, 2026-12-23).

`structure.great` and `structures.great` are not changed; "the first great dungeon" keeps its meaning.

## 12. Hooks

`quest_hook` gains no column and no row (20). The link is the table `matter_hook`: for each matter M in rank order and each hook h in ascending id, the first tie that holds:

| `tie` | Holds when |
| --- | --- |
| 1 subject | h's target, or one of its typed parameters, is M's subject (same type and id; a hook type 9 matches a subject site; subject types 20 and 24 match a parameter of type 20 or a hook that points at a site the structure covers) |
| 2 actor | h's giver, target or a typed parameter is an actor of M of role 1, 2, 3, 4 or 9 |
| 3 place | h points at (P6-07 2) the `site` of a place of M of role 1 or 4, or h's `settlement` with `site` 0 is the settlement of M's heart |

The type of each parameter comes from the `quest_template_param` row of (the hook's template, the parameter's seq) (2; L-B12). A hook may be linked to several matters. Rows ascending (`matter`, `hook`). The runtime uses the links to let talk of the matter travel with those hooks; hooks with no link are the world's other business.

No hook is added for the matter: the approach town (9.1) is where its talk starts, and its quest line is written on demand (design 5).

## 13. Data and tuning

### 13.1 Data kind `matter` (`game/data/matters/<key>.toml`)

One file per kind; the definition id is the kind key. Required in every data root that has the kind `derive` (the fixture roots gain copies of the shipped files, or their own); as built the kind is registered as required for every root, like `structure_kit`, directory `matters`. Enters `content_hash`. Data cannot add a kind: a rule is code.

| Field | Type | Meaning |
| --- | --- | --- |
| `number` | int(1, 32) | the kind number; must equal the compiled number (K1 = 1 … K13 = 13) |
| `label` | string, 1 to 48 printable ASCII bytes | the viewer's heading |
| `base` | int(0, 5000) | 6 |
| `enabled` | int(0, 1) | 4.6; a floor kind must be 1 |
| `forms` | array(string(1, 96), 1, 8) | 10.4 |

Shipped `base`, as calibrated (L-B13): `horror_awake` 520, `horror_sealed` 420, `dark_relic` 420, `hoard_regalia` 400, `scourge` **180**, `last_refuge` 480, `fallen_realm` 200, `long_war` **550**, `dominion` 240, `hidden_faith` **520**, `blighted_land` 380, `great_delve` 0, `elder_seat` 0. Three moved from their starting values: `scourge` from 260, `long_war` from 300, `hidden_faith` from 300. The other eight regular bases are the starting values of r2, kept by the calibration: a higher `horror_sealed` base only bought great matters of three events and one realm, and `blighted_land`'s base is not what keeps it from first place (5, K11).

Checks (kind check `matter_catalogue`; messages start `matter <id>: `): `unknown kind`; `kind <key> has no data`; `number <n> differs from the compiled number <m>`; `a floor kind cannot be disabled`; `forms[<i>]: unknown placeholder '<p>'`; `forms[<i>]: unbalanced braces`; `the last form may use only {heart}`; `forms[<i>] holds '|'` (the forms are stored joined by `|`).

### 13.2 Tuning `derive.matter` (fixed id `matter`, `game/data/derive/matter.toml`)

Required where the kind `derive` is. Every field is optional, an absent field gives the shipped value, `MatterTuning{}` equals the shipped file, and every field is a meta key `matter.<field>` from which the reader takes the tuning (P6-04a L-P9). Thirty-one fields, in this order (`matter_fields()`):

| Field | Type | Shipped | Meaning |
| --- | --- | --- | --- |
| `enabled` | int(0, 1) | 1 | 0: the stage writes `matter_kind` only; such a world passes its own reader (15, GM4) |
| `allow_unredressed` | int(0, 1) | 1 | 4.3 (r1: `allow_lost`) |
| `worthy_score` | int(0, 10000) | 300 (start 450) | 7.1 |
| `lesser_max` | int(0, 8) | 3 | 7.3 |
| `lesser_min_score` | int(0, 10000) | 300 | 7.3 |
| `events_w` | int(0, 1000) | 10 | 6 |
| `events_cap` | int(0, 5000) | 200 | 6 |
| `realms_w` | int(0, 1000) | 40 | 6 |
| `realms_cap` | int(0, 5000) | 200 | 6 |
| `ruins_w` | int(0, 1000) | 60 | 6 |
| `ruins_cap` | int(0, 5000) | 240 | 6 |
| `span_cap` | int(0, 5000) | 100 | 6 |
| `bonus_cap` | int(0, 5000) | 300 | 6 |
| `relic_min_corruptions` | int(1, 100) | 2 | K3 |
| `scourge_min_raids` | int(1, 1000) | 3 | K5 |
| `refuge_max_towns` | int(1, 100) | 2 | K6 |
| `refuge_min_lost` | int(1, 1000) | 5 | K6 |
| `fallen_min_towns` | int(0, 1000) | 4 | K7 |
| `fallen_min_years` | int(0, 12000) | 800 | K7 |
| `fallen_window_years` | int(0, 12000) | 300 | K7 |
| `war_min_years` | int(0, 12000) | 15 (start 150) | K8; 10.4 |
| `dominion_min_vassals` | int(1, 100) | 2 | K9 |
| `faith_min_towns` | int(1, 100) | 1 | K10 |
| `blight_min_strength` | int(1, 3) | 3 | K11 |
| `witness_max` | int(0, 16) | 4 | 8.2 |
| `seats_max` | int(0, 16) | 3 | 9.1 |
| `scars_max` | int(0, 16) | 3 | 9.1 |
| `events_max` | int(1, 64) | 12 | 10.1 |
| `keys_bound_max` | int(0, 16) | 3 | 10.2 |
| `keys_floor` | int(0, 16) | 2 | 10.2 |
| `great_reach_permille` | int(0, 1000) | 250 | 11 |

The relaxed thresholds of 7.2 and the bonus weights of 5 are compiled constants.

**Calibration (L-B13).** Two fields moved: `worthy_score` 450 to 300 (at 450 and at 350 the only rich candidate of seeds 159 and 13 fell under the bar once the scourge base was lowered, and the world was widened) and `war_min_years` 150 to 15 (L-B4: the 86 wars open at the end of 200 worlds have ages with quartiles 4, 9 and 13 years and a longest of 36, so 150 could never be met; at 15 the kind is eligible in 17 worlds, 8.5%). The six other fields that r2 marked as starting values (`lesser_min_score` 300, `relic_min_corruptions` 2, `scourge_min_raids` 3, `refuge_min_lost` 5, `fallen_min_towns` 4, `fallen_min_years` 800) were weighed and kept: `lesser_min_score` 200 and `scourge_min_raids` 5 changed nothing that the targets measure. `MatterTuning{}` carries the calibrated values.

## 14. Schema 37

### 14.1 DDL (hard rule 7; proposals entry 24)

Every table of schema 36 unchanged. Eight tables, created last, in this order:

```sql
CREATE TABLE matter_kind (id INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, label TEXT NOT NULL, base INTEGER NOT NULL, enabled INTEGER NOT NULL, floor_only INTEGER NOT NULL, forms TEXT NOT NULL) STRICT
CREATE TABLE matter (id INTEGER PRIMARY KEY, kind INTEGER NOT NULL, state INTEGER NOT NULL, floor INTEGER NOT NULL, score INTEGER NOT NULL, subject_type INTEGER NOT NULL, subject INTEGER NOT NULL, title TEXT NOT NULL, year INTEGER NOT NULL, event INTEGER NOT NULL, origin_event INTEGER NOT NULL, chronicle INTEGER NOT NULL) STRICT
CREATE TABLE matter_place (matter INTEGER NOT NULL, seq INTEGER NOT NULL, role INTEGER NOT NULL, form INTEGER NOT NULL, site INTEGER NOT NULL, settlement INTEGER NOT NULL, region INTEGER NOT NULL, x INTEGER NOT NULL, y INTEGER NOT NULL, structure INTEGER NOT NULL, ref_type INTEGER NOT NULL, ref_id INTEGER NOT NULL, PRIMARY KEY (matter, seq)) STRICT, WITHOUT ROWID
CREATE TABLE matter_actor (matter INTEGER NOT NULL, seq INTEGER NOT NULL, role INTEGER NOT NULL, type INTEGER NOT NULL, ref INTEGER NOT NULL, event INTEGER NOT NULL, PRIMARY KEY (matter, seq)) STRICT, WITHOUT ROWID
CREATE TABLE matter_event (matter INTEGER NOT NULL, event INTEGER NOT NULL, role INTEGER NOT NULL, PRIMARY KEY (matter, event)) STRICT, WITHOUT ROWID
CREATE TABLE matter_key (matter INTEGER NOT NULL, seq INTEGER NOT NULL, type INTEGER NOT NULL, ref INTEGER NOT NULL, class INTEGER NOT NULL, place INTEGER NOT NULL, holder_civ INTEGER NOT NULL, PRIMARY KEY (matter, seq)) STRICT, WITHOUT ROWID
CREATE TABLE matter_dungeon (structure INTEGER PRIMARY KEY, matter INTEGER NOT NULL, tie INTEGER NOT NULL) STRICT
CREATE TABLE matter_hook (matter INTEGER NOT NULL, hook INTEGER NOT NULL, tie INTEGER NOT NULL, PRIMARY KEY (matter, hook)) STRICT, WITHOUT ROWID
```

The table is `matter`, not `great_matter`, because it also holds the lesser matters; **the great matter is the row with `id` 1**. `SCHEMA_VERSION`, `PRAGMA user_version` and `meta.schema_version` 37; readers refuse 36. The world file has 84 tables. r2 expected the empty world to grow by nine pages (eight roots and `sqlite_autoindex_matter_kind_1`); the integration notes record the empty world at 108 pages (442,368 bytes) against 98 at 0.61.0. The pinned page count is the validation report's.

### 14.2 Rows and codes

- `matter_kind`: thirteen rows, ascending id, written whenever the stage runs; `floor_only` 1 for ids 12 and 13; `forms` the data's forms joined by `|` in data order.
- `matter`: `id` = rank, 1 … (1 + lesser matters), contiguous; `kind` 1 to 13; `state` 1 to 3; `floor` = `matter.floor` for id 1 (0 to 4) and 0 for the others; `score` S; `subject_type` 1, 3, 7, 8, 10, 20 or 24; `year` = the year of `event`; `event` the defining event; `origin_event` the smallest id of X (the defining event when X is empty); `chronicle` 10.3.
- `matter_place`: ascending (`matter`, `seq`), seq from 1; row 1 is the heart; codes of 9.
- `matter_actor`: ascending (`matter`, `seq`), seq from 1, in the order of 8.2; `role` 1 to 9; `type` 1, 2, 3, 6, 7 or 8.
- `matter_event`: ascending (`matter`, `event`); `role` 1 to 4.
- `matter_key`: ascending (`matter`, `seq`); `matter` is always 1; `type` 10, 12, 21 or 23; `class` 1 bound, 2 great, 3 floor; `place` a `seq` of that matter's places with role 4 (or an earlier row that the place equalled, 9.1); `holder_civ` the holder realm or 0.
- `matter_dungeon`: one row per `structure` with `great` 1, ascending; `matter` 0 with `tie` 0 (free), else a rank with `tie` 1 to 5 (rank ≥ 2 only with tie 1).
- `matter_hook`: ascending (`matter`, `hook`); `tie` 1 to 3.

### 14.3 Meta keys

In key (byte) order, each required in a world that ran the stage: the tuning fields `matter.<field>` of 13.2, and the counts `matter.candidates` (7.1 step 1), `matter.floor` (0 to 4), `matter.great_free`, `matter.great_keyless`, `matter.great_tied` (rows of `matter_dungeon` with `matter` 1), `matter.hooks` (links of matter 1), `matter.keys_short`, `matter.kind` (the great matter's kind; 0 none), `matter.lesser`, `matter.margin` (S of rank 1 minus S of the next candidate in the total order, 0 when there is none or on the ladder steps 2 to 4), `matter.score`, `matter.skipped`, `matter.thin` (invariant 9), `matter.title_fallback`, `matter.widened` (0 or 1; 1 whenever the widening ran: with `matter.floor` 4 by 7.2, or with `matter.floor` 0 by 7.1 step 4, L-B3; never with floor 1 to 3). No field of 13.2 shares a name with a count.

`matter.margin` is taken against the candidate that follows the great matter in the total order, also when earlier eligible candidates were passed over by the floor test (7.1); in such a world it does not measure the lead over the candidate that was passed over. `matter.skipped` is defined in 7.1.

### 14.4 `hash --detail` lines that move

`file`, `schema`, `table meta` and eight new lines `table matter_kind` … `table matter_hook`. Every other line equals 0.61.0 (20).

## 15. Reader checks

One reader path: `MatterIndex::load` (report and viewer load through it); the history readers run none. A failing check returns `corrupt_layer` (`meta_value_invalid` for GM1). Each check runs over all rows in key order before the next, so the first error is of the first failing check and names its first misfit row. The reader recomputes everything from the stored tables with the tuning from meta and the kind rows from `matter_kind`.

| # | Check | Message |
| --- | --- | --- |
| GM0 | no row in the eight tables in a world without the stage | `matter: rows in a world without the stage` |
| GM1 | every meta key of 14.3 present, canonical, in range | `meta: <key> is missing or not valid` |
| GM2 | `matter_kind` rows are 1 to 13 with the compiled keys and `floor_only`; `label`, `base`, `enabled` in range; `forms` splits into 1 to 8 valid forms | `matter_kind: k<id> does not match the catalogue` |
| GM3 | `matter` ids contiguous from 1; codes in range; child rows in key order with contiguous `seq` from 1; every matter has place 1 of role 1 and at least one event; keys only for matter 1 | `<table>: m<id> is out of place` |
| GM4 | subject, events, chronicle, each place's site, settlement, region and structure, each actor, each key's ref, each `matter_dungeon.structure` (a great one, and every great one present), each `matter_hook.hook` resolve to a row of their type; a place's cell is its entity's cell (forms 1 to 3); a key's `place` is a place of its matter. "Every great one present" is not asked when meta `matter.enabled` is 0 (13.2) | `<table>: m<id> names a missing <column>`. On `matter_dungeon` the one form is `matter_dungeon: m<matter> names a missing structure`, with the row's `matter` as the id, and `m0` for a great structure that has no row (L-B9; no `x<structure>` form in GM4) |
| GM5 | the kind's eligibility test of 5 holds at E for each matter's (kind, subject), under the shipped thresholds for `floor` 0 and 1 and lesser matters, the relaxed ones for `floor` 2; tested alone before GM7 | `matter: m<id> does not hold at E` |
| GM6 | `floor` of matter 1 is the ladder step the recomputation reaches, floor test included (7.2; with `floor` 0 the walk and the widening of 7.1, L-B3); no lesser matter is of a floor kind | `matter: m1 has floor <f>` |
| GM7 | every row of `matter`, `matter_place`, `matter_actor`, `matter_event`, `matter_key`, `matter_dungeon` and `matter_hook` equals the recomputation (5 to 12), the title byte for byte | `<table>: rows disagree at m<id>` (`matter_dungeon: rows disagree at x<structure>`) |
| GM8 | the counts of 14.3 equal the recomputation | `meta: matter.<key> is <v> and does not fit the matters` |

A `FatalError` of `places.hpp` reaching the reader is returned as `matter: places: …` (P6-07 10.3). `HookIndex`, `SiteIndex` and the structure tables are read through their own readers first; their first error is returned unchanged. When the stage ran and one of the indexes passed to `load` is null, the result is `corrupt_layer` with `matter: the tables cannot be checked without the history`. In a world without the stage the world report still runs GM0.

**A corrupt `structure.great`.** The world report runs the matter reader before it reaches P6-09's check ST14, so a world whose `structure.great` was corrupted is reported by GM4: an extra great structure gives `matter_dungeon: m0 names a missing structure`, and a great structure whose flag was cleared gives `matter_dungeon: m<n> names a missing structure`, n being its row's `matter`. `verify` still gives the ST14 message. P6-09 18 says only that the report runs verify, so both specs allow it.

## 16. Public API

`worldgen/derive/matter.hpp`: constants `MATTER_KIND_COUNT` 13, `MATTER_STATE_*`, `MATTER_ROLE_*` (actors), `MATTER_PLACE_*`, `MATTER_TIE_*`, `TYPE_STRUCTURE` 24; `MatterKind {number, key, floor_only}` and `matter_kinds()`; `MatterKindData {label, base, enabled, forms}`; `MatterTuning`, `matter_fields()`, `matter_tuning_from`; `MatterMeta`, `matter_meta_keys()`, `matter_meta_from(meta)`; `MatterInput` (the spans of 2, the kind data, E, n; as built it holds the hooks stage's input in `world`, a `HooksInput` with E in `world.end_year`, and beside it the further spans, `quest_template_params` and `great_first`); `derive_matters(input, tuning)` → `MatterResult {matters, places, actors, events, keys, dungeons, hooks, counts}`; `matter_candidates(input, tuning, relaxed)` (a test seam: every candidate with its score, in the total order); `matter_tables_problem(...)`. In `db`: the eight row types with `StageWriter::write_*` and `read_*`.

`worldgen/inspect/matter_index.hpp`:

```cpp
struct MatterPlace { int seq, role, form; std::int64_t site, settlement, region, x, y, structure; int ref_type; std::int64_t ref_id; };
struct MatterActor { int seq, role, type; std::int64_t ref, event; };
struct MatterEvent { std::int64_t event; int role; };
struct MatterKey   { int seq, type; std::int64_t ref; int cls, place; std::int64_t holder_civ; };
struct MatterEntry { int id, kind, state, floor; std::int64_t score; int subject_type; std::int64_t subject;
                     std::string title; std::int64_t year, event, origin_event, chronicle;
                     std::vector<MatterPlace> places; std::vector<MatterActor> actors;
                     std::vector<MatterEvent> events; std::vector<MatterKey> keys;
                     std::vector<std::pair<std::int64_t, int>> hooks; };          // (hook id, tie), ascending
struct MatterDungeon { std::int64_t structure; int matter, tie; };
class MatterIndex {
public:
    static db::Result<MatterIndex> load(const db::WorldReader&, const history::LoadedHistory*, const SiteIndex*, const HookIndex*);
    static MatterIndex from_rows(std::vector<MatterEntry>, std::vector<MatterDungeon>);   // test seam; ran() true
    const std::vector<MatterEntry>& rows() const;                 // ascending id
    const MatterEntry* great() const;                             // row 1, null when none
    const std::vector<MatterDungeon>& dungeons() const;           // ascending structure
    const MatterDungeon* dungeon(std::int64_t structure) const;
    std::vector<std::pair<int, int>> of_entity(int type, std::int64_t id) const;  // (matter, actor role; 0 = subject), ascending
    std::vector<std::pair<int, int>> at_site(std::int64_t site) const;            // (matter, place role), ascending
    std::vector<std::pair<int, int>> at_settlement(std::int64_t s) const;         // site 0 places
    bool ran() const;
};
std::string_view matter_kind_word(int kind);     // the key
std::string_view matter_state_word(int state);   // "", "at large", "contained", "unredressed"
std::string_view matter_actor_word(int role);    // "", "threat", "bearer", "heir", "warden", "witness", "patron", "fallen", "people", "party"
std::string_view matter_place_word(int role);    // "", "heart", "approach", "stronghold", "key place", "record", "seat", "scar"
std::string_view matter_tie_word(int tie);       // "free", "heart", "holds a key", "near", "on its land", "kin"
db::Result<std::string> great_matter_section(const db::WorldReader&);   // 17
db::Result<std::string> matter_dossier(const db::WorldReader&);         // 17: report --matter
```

Sorted vectors with binary search; no unordered container. The index holds no pointer to the indexes it was loaded with.

## 17. Reports and command line

**World report v22** (`REPORT_HEADER_V22`): one block immediately after `[quest_hooks]` (before `[rock]`), only when the stage ran. Each line ends with LF. A line with an empty value is `<key> =` with no trailing space (P0-04 7; L-B12).

```
[great_matter]
kind = <key, or none>
title = <title>
state = <state word>
floor = <matter.floor>
score = <S>
margin = <matter.margin>
candidates = <matter.candidates>
subject = <type>/<id>
places = <rows>/<distinct regions>
places_by_role = <1>/<2>/<3>/<4>/<5>/<6>/<7>
actors = <rows>
actors_by_role = <1>/…/<9>
realms = <distinct civilization actors>
events = <rows>
keys = <rows>
keys_by_class = <1>/<2>/<3>
key_holders = <distinct non-zero holder_civ>
keys_short = <matter.keys_short>
great = <tied>/<free>
great_ties = <structure>:<matter>:<tie>[,…]        (ascending structure; empty when no great structure)
hooks = <matter.hooks>
hooks_by_tie = <1>/<2>/<3>
lesser = <n>
lesser_kinds = <key>[,<key>…]                       (rank order; empty when none)
thin = <matter.thin>
widened = <matter.widened>
```

**`worldgen-cli report --db W --matter [--out PATH] [--force]`**: a readable dossier, part of the cross-platform text contract: for each matter in rank order a heading `great matter: <title>` or `lesser matter <rank>: <title>`, the line `<label>; <state word>; score <S>[; floor <f>]`, then the blocks `actors:`, `places:`, `events:` (each event rendered by `render_event` with its year), `keys:` (matter 1), `great dungeons:` (matter 1: every row of `matter_dungeon` with its tie word and owner site name) and `hooks:` (`<template title>: <giver> -> <target>`), one indented line per row with names resolved as the history report resolves them. A world without the stage gives `ErrorCode::history_missing` (exit 3) with the message `the world has no great matter record`. The dossier holds nothing but the matters: it opens with `great matter: `, block headers stand at column 0 and rows are indented. The exact form of each line is in the header comment of `worldgen/src/inspect/matter_report.cpp`.

**Names of places in the dossier (L-B19, print only).** A derived site without a name prints as `<kind word> (si<id>)`, with two exceptions wherever the dossier names a site (places, heart lines included, key places, great dungeons, hook ends): an unnamed derived ruin (kind 15) prints as `the ruin of <settlement> (si<id>)`, and a grave (kind 14) as `the grave of <figure> (si<id>)`, the figure being the first by id that rests there, else the figure of the grave's origin event. The scar tail `; of <settlement> (s<id>)` is kept. Tombs, barrows and dens print as before. No stored byte moves by this rule. Over the 200 worlds no place line is a bare `ruin` or `grave`; 20 hearts read `the ruin of`, 2 `the grave of`, and 7 hearts are a bare `den` (29).

`world-hashes.sh` saves `<preset>-<case>.matter.txt` (`report --matter`) for every case with a history and compares it across presets (file kind `matter.txt`).

`render --markers` gains `--matter`: a ring of two cells around the heart of matter 1 and a one-cell ring around its other places, in the colour `MARKER_MATTER`, drawn above every glyph; off by default, so no existing marker hash moves. A ring is the square of cells at Chebyshev distance 2 (heart) or 1 (other places); the heart is drawn last. On a world without the stage the option fails with `history_missing`, as the dossier does.

## 18. Viewer (viewer engineer; under `gdext/`, no library code)

- **Reading**: `HistoryState` loads `MatterIndex::load` after the hooks; a failure leaves the rest loaded.
- **Hooks tab**: its first block, above the hooks: `The great matter: <title>` with `<label>; <state word>`, then `actors:`, `places:`, `keys:`, `great dungeons:` lines (entity and cell links as the Hooks tab makes them; a free great dungeon reads `<site> (free)`), then one line per lesser matter `Lesser: <title> (<label>)`, a link that expands its block. No seventh tab (six already pass the pane's width; P6-10 takes the tab bar). As built: the four groups are one line each, their rows separated by commas as `<name> (<word>)`; a great dungeon that a lesser matter took reads `<site> (lesser <rank>: heart)`; an actor links to its browser entry, a place to its cell, an artifact key to its entry, a key's holder to the realm, a great dungeon to its owner's cell. Names follow L-B19 as in the dossier (17): `the ruin of <settlement>`, `the grave of <figure display name>`, for the block's places, key places and great dungeons. A world whose stage chose no matter shows `No great matter in this world.`; a world without the stage shows nothing.
- **Hooks**: a hook line linked to matter 1 ends ` [great matter]`; to a lesser one ` [lesser <rank>]`. A hook linked to several matters carries every tag in rank order, after ` [floor]`.
- **Map**: the Markers group's `Great matter` box (off by default; key G; marker option `great_matter`): the rings of 17 at E, each a band one cell wide and at least 2 px. `--great-matter` turns the box on at the start.
- **Hover, at E**: a site or settlement that is a place of a matter appends `; great matter: <place word>` (or `; lesser matter <rank>: <place word>`); a great dungeon's site appends `; great dungeon: <tie word>`. **Places without a visible glyph are named too**: a lair and an ended site (a hold's sealed delvings) have no glyph, a ruin's glyph is hidden while the `Old ruins` box is off, and a heart of form 3 or 4 is no entity. So a settlement's hover also carries the matter places at its derived ruin, at a lair on it and at its ended sites, and the cell's own hover names every such place after the lair part (`HistoryState::matter_cell_text`). Without this GM-V1 fails on long wars (hearts of form 3) and GM-V2 on every free delving. The hovers carry no place name, so L-B19 does not touch them.
- **Entity entries**: a civilization, figure, god, faction, monster or artifact that is an actor or the subject: a tail line `great matter: <actor word> in <title>` (`lesser matter <rank>: …` for a lesser one; `subject` in place of the actor word for a subject that is no actor). The line stands before the entry's annals, roll and hooks.
- **Headless checks** (`viewer_check_matter.*`): **GM-V0** the block lists exactly matter 1's actors, places and keys with every link resolving; **GM-V1** the heart's hover holds `; great matter: heart`, and with the box on the ring is drawn at the heart's cell; **GM-V2** every `matter_dungeon` row's site hover holds its tie word; **GM-V3** each `--expect-matter <kind key>` is the kind of matter 1, and `--expect-lesser-matter <kind key>` the kind of some lesser matter (r2 wrote `--expect-lesser`, which is already check S9's flag of P6-04a and takes no value). The checks run on every world that has the tables. Scan witnesses `matter_<key>` and `lesser_<key>` for the thirteen kinds, `matter_floor`, `great_tied`, `great_free`, `great_heart`.
- **Check worlds**: the set P6-09a leaves; each passes `--expect-matter` for the kind it has. None was re-picked. The nine history worlds hold as great matter: `last_refuge` (seeds 415, 401, 251), `dark_relic` (90), `fallen_realm` (388), `scourge` (53, 322, 213), `horror_awake` (283); as lesser matters: `fallen_realm`, `scourge`, `dark_relic`, `hidden_faith`, `horror_sealed`, `last_refuge`. **No check world holds** as its great matter `dominion`, `long_war`, `hidden_faith`, `horror_sealed`, `hoard_regalia`, or a floor kind (`great_delve`, `elder_seat`; no check world stands on the ladder, so `matter_floor` is not witnessed); `blighted_land` is never a great matter (L-B14) and no check world has it as a lesser matter; nor is `long_war`, `dominion`, `horror_awake` or `hoard_regalia` a lesser matter in any. GM-V0 to GM-V2 were run by hand, and pass, on the stored worlds of the witnesses of the missing kinds (seeds 25, 3, 123, 21, 125, 19); these are not registered checks (29).
- **Checks that moved**: Q0 strips the matter tags before it tests a hook line's end; the helpers that cut a hover at `; hooks: ` or `; chronicles: ` also cut at the three matter parts; S6's expected tomb-ground hover adds the matter text. T143 did not move.
- 3D track: told that `MatterIndex` exists; nothing to draw.

## 19. Invariants (every seed; shipped tuning unless stated)

1. **Identity** (hard, 20).
2. **One great matter** (hard): every world with a `civilization` row has exactly one `matter` row with `id` 1.
3. **True at E** (hard): GM4 and GM5 hold for every matter.
4. **Order** (as ruled, L-B3): with `floor` 0 the great matter is a candidate of the eligible set; no eligible candidate that passes the floor test precedes it in the total order; when it is widened it is the first eligible candidate and none passes. `floor` > 0 only when the eligible set of 7.1 is empty.
5. **Lesser matters** differ from the great matter and from each other in kind, core set and heart; none is of a floor kind; at most `lesser_max`.
6. **Composition**: place 1 is the heart; no two places of a matter are equal (9.1); no entity is an actor twice in one matter; every key's place has role 4 or equals an earlier place; events ascend and number at most `events_max`.
7. **Keys**: matter 1 has at least `keys_floor` keys unless `matter.keys_short` > 0; class-3 keys exist only when classes 1 and 2 gave fewer than `keys_floor`; no item is a key twice; the subject artifact is never a key.
8. **Great dungeons**: `matter_dungeon` has exactly one row per great structure; a row is free exactly when no tie of 11 holds for the great matter and no lesser matter's heart lies in it.
9. **The floor of richness** (hard unless `matter.thin` = 1): matter 1 has at least 3 places in at least 2 regions, at least 2 actors, at least 2 keys and at least 3 events. `matter.thin` is 1 exactly when one of these fails; it must be 0 in every default world (GM12). With `matter.floor` 1 to 3 the floor always holds (the floor test of 7.2); with `matter.floor` 0 or 4 it holds unless the widening ran out of rows; `matter.widened` is 1 only with `matter.floor` 0 or 4, and a regular choice below the floor is always widened (L-B3). An unwidened great matter that is not thin therefore stores at least three events.
10. **Hooks**: every `matter_hook` row satisfies its tie and no smaller one.
11. **Determinism**: two runs identical; the thread count of earlier stages changes nothing; no stream is added.

## 20. Identity: what must not move

Against 0.61.0, every seed, every data root: every layer and every table of schema 36 except `meta` is byte-identical; both history reports are identical but for the generator and schema versions in their headers; the world report is identical but for its header, `generator_version`, `schema_version`, `stages`, `content_hash`, the table counts, the new meta keys and the new block; every existing `world-hashes.sh` file kind is identical but for those lines. Identity golden `worldgen/tests/golden/p6-09b-identity.txt`, recorded from 0.61.0 before the engineer's branch changes anything: every `hash --detail` line for seeds 0, 1 and 42 at 512 and 0 and 7 at 1024.

## 21. Determinism notes (for the auditor)

- Integers only; int64 sums and products; the largest product is `events_w` × n_e ≤ 1000 × 2 × 10⁶ and d² ≤ 2 × 4096². `div` only on non-negative operands; no C++ `/` on a value that may be negative.
- No draw, no stream, no seed. The title's form index is a function of stored ids.
- Every scan is in ascending key of its table; every choice is a minimum over a total integer key ending in an id; X is a sorted vector of distinct ids; participant counts are taken per (event, entity) once.
- "First participant of type 3 with id ≠ c" (K7) and every role lookup read participants in (event, seq) order.
- Sets (actors, places, taken items, core sets) are sorted vectors; no unordered container, no pointer order.
- The reader and the stage call one implementation (`derive_matters`); the reader's inputs are the stored rows, the stage's the committed rows (the two-source note of P6-06 15 applies to E).
- Text reaching the database: `title`, `label`, `forms`: bytes from data and stored names, joined by code; no locale, no case mapping beyond the one `The `/`the ` rule on ASCII bytes.

## 22. Targets

1024 defaults at 0.61.0 histories; A seeds 0 to 99, B 100 to 199; pooled unless stated. The calibration ran the reference's census once with the starting values, then three sweeps, the most the stage allowed, over the knobs in this order: the eleven `base` values, `worthy_score`, `lesser_min_score`, the thresholds. A miss after the third sweep is reported, not looped on. The table below holds the targets as set; the measured results are in 22.1 to 22.4.

| # | Target | Bound | Floor for the poorest world |
| --- | --- | --- | --- |
| GM1 | a great matter | in every world (hard, invariant 2) | — |
| GM2 | the ladder | `matter.floor` 0 in at least 90% of worlds; steps 3 and 4 together (a floor kind) in at most 3 worlds of 100; step 4 in none (the bounds Paul accepted, Q-P6-09b-6); `matter.widened` 0 in every world | every ladder world meets the full richness floor (hard, 7.2); reported: every ladder world with its step, kind, title and five counts |
| GM3 | kinds of the great matter | all eleven regular kinds count (Q-P6-09b-1); no kind first in more than 3 worlds of 10 (30%); at least 8 of the 11 regular kinds each in at least 2% (4 worlds); every regular kind seen as a great or lesser matter in at least one world of 200 (else named) | — |
| GM4 | score | median of matter 1 reported (expected 700 to 1,100); `matter.margin` 0 with `floor` 0 (a tie on score, broken by kind) in at most 5% of worlds; the share of worlds won on base alone (generic terms and bonus together below 100) at most 5% | the lowest winning score, with its seed |
| GM5 | places of matter 1 | median at least 6; distinct regions median at least 3 | at least 3 places in 2 regions (hard, invariant 9) |
| GM6 | actors of matter 1 | median at least 4; at least 2 distinct realms among them in at least 80% of worlds | at least 2 |
| GM7 | keys | median 3 to 5; at least 2 distinct holders or regions among the key places in at least 90%; class-3 keys in at most 15% of worlds; `keys_short` 0 in every world (hard: P6-07b gives four findables) | at least 2 |
| GM8 | great dungeons | at least one tied to matter 1 in at least 60% of worlds; all of a world's great dungeons tied to matter 1 in at most 40% (some stay free); tie 1 (the heart is a great dungeon) reported, expected 15 to 40%; shares per tie reported | reported: worlds with no great dungeon tied |
| GM9 | hooks | matter 1 has a linked hook in at least 90% of worlds; median at least 3; at most half of a world's hooks linked to matter 1, at the median | reported: worlds with none |
| GM10 | lesser matters | median 3; at least one in at least 95% of worlds | reported |
| GM11 | state of matter 1 | at large, contained and unredressed each in at least 15% of worlds | reported: every unredressed great matter with neither a linked hook nor an actor of role 1 or 3 (4.3), by seed and title |
| GM12 | **the poorest world** | richness = places + actors + keys + events of matter 1; median reported (expected 22 or more) | **at least 10 in every world and `matter.thin` 0 in every world** (hard); validation reports the poorest world's great matter (fewest places, actors, keys and events together; ties by seed) by seed and title, with its kind, state, `floor` and the four counts, for the lead and Paul to judge, and beside it the poorest ladder world when there is one; a miss is reported, not restated |
| GM13 | titles | `title_fallback` 0 in every default world; the same title in two of 200 worlds: none; the commonest form at most 60% of its kind's titles | — |
| GM14 | other sets | reported, no bound: 512 seeds 0 to 19, `civs4` 20, `turbulent` 20, `--monster-pressure low` and `high` 20 each, single-race worlds 10, 2048 seeds 0 to 9; GM1 and invariant 9 are hard in all | — |

**Cost and size.** `generate` at 1024, seed 42: at most +0.1 s of processor time against 0.61.0; `MatterIndex::load` at most 50 ms beyond the indexes it needs; the world file at most +44 KB at the median: 36 KB for the nine pages that the eight empty tables and one index take in every world (4 KB pages), and at most 8 KB of rows (bounds as set in r2; see 14.1 for the page count). Measured cost and size: validation report.

### 22.1 Measured: seeds 0 to 199 at 1024, shipped values

From `docs/reviews/p6-09b-calibration.md`, measured by the reference on worlds of the engine; the engine and the reference agree on the great matter, the lesser kinds, `widened` and `thin` in all 200 worlds. Counts from the world critic's review are marked (critic).

| # | Measured | Verdict |
| --- | --- | --- |
| GM1 | a great matter in 200 of 200 | met |
| GM2 | `matter.floor` 0 in 198 (99%); step 2 in two worlds (seeds 34 and 123, 22.3); steps 3 and 4 in none; `matter.widened` 0 in all | met |
| GM3 | the largest kind is the scourge at 25.0% pooled (A 29, B 21); ten of the eleven regular kinds are the great matter of at least 4 worlds each; every kind is seen as a great or a lesser matter (22.2) | met; `blighted_land` is a lesser matter only (L-B14) |
| GM4 | score of matter 1: median 893, p10 551, p90 1,151; `matter.margin` 0 with `floor` 0 in 3 worlds (1.5%); won on base alone: none; lowest winning score 348, seed 13, "The Terror of the Eyrie of Bitgratch" (then seed 159 at 413, seed 157 at 442) | met |
| GM5 | places median 7; distinct regions median 5 | met |
| GM6 | actors median 4; two realms or more in 177 worlds (88.5%) | met |
| GM7 | keys median 4; two holders or regions among the key places in 194 worlds (97%); class-3 keys in 5 worlds (2.5%); `keys_short` per world: validation report | met |
| GM8 | at least one great dungeon tied to matter 1 in 178 worlds (89%); all tied in 41 (20.5%); all three free in 16 worlds (critic); shares per tie: validation report | met |
| GM9 | a linked hook in 199 worlds; median 4; none in seed 146 (critic); one or none in 16 worlds (critic); the share of a world's hooks: validation report | met |
| GM10 | lesser matters 0/1/2/3 in 29/69/64/38 worlds (311 in all); at least one in 171 worlds (85.5%); the median is reported as 1 by the calibration and by L-B15, though the distribution stated puts the 100th and 101st worlds at 2; the validation report settles the figure, and the target is missed either way | **miss** (median 3, 95%), accepted by L-B15 |
| GM11 | at large 54 (27%), contained 20 (10%), unredressed 126 (63%); the list of unredressed matters with neither hook nor actor of role 1 or 3: validation report | **miss** on contained (15%), accepted by L-B15 |
| GM12 | richness median 25; no thin world; the poorest world has richness 11 (22.3) | met |
| GM13 | repeated titles, all of `last_refuge`: thirty worlds share seven titles (critic): "The Twilight of Elves" 8, "The Last Hearth of Elves" 7, "The Twilight of Humans" 4, "The Last Hearth of Humans" 4, "The Last Hearth of Faeries" 3, "The Twilight of Orcs" 2, "The Last Hearth of Orcs" 2; `title_fallback` and the commonest form per kind: validation report | **miss** on repeated titles, accepted by L-B15 |
| GM14 | validation report | — |

Why the three misses were not forced (L-B15). GM11: contained matters come from `horror_sealed`, `hidden_faith` and some `dark_relic`; reaching 15% needs `horror_sealed` near base 700, and those great matters have three stored events and one realm. GM10: the limit is the rule of 7.3 (another kind, a disjoint core set, another heart), not the score. GM13: the two `last_refuge` forms that repeat hold nothing but a race's name; it is a change of forms, not of tuning. All three go to P6-09e (29).

### 22.2 Kinds of the great matter, with witnesses

| Kind | A (0 to 99) | B (100 to 199) | Pooled | As a lesser matter | Witness, great (seed) | Witness, lesser (seed) |
| --- | --- | --- | --- | --- | --- | --- |
| `horror_awake` | 7 | 5 | 12 (6.0%) | 11 | 9 | 5 |
| `horror_sealed` | 0 | 4 | 4 (2.0%) | 49 | 125 | 0 |
| `dark_relic` | 14 | 11 | 25 (12.5%) | 27 | 4 | 7 |
| `hoard_regalia` | 1 | 3 | 4 (2.0%) | 0 | 19 | none |
| `scourge` | 29 | 21 | 50 (25.0%) | 124 | 0 | 2 |
| `last_refuge` | 27 | 18 | 45 (22.5%) | 8 | 6 | 86 |
| `fallen_realm` | 12 | 21 | 33 (16.5%) | 22 | 2 | 6 |
| `long_war` | 3 | 4 | 7 (3.5%) | 11 | 3 | 5 |
| `dominion` | 4 | 11 | 15 (7.5%) | 12 | 25 | 1 |
| `hidden_faith` | 3 | 2 | 5 (2.5%) | 37 | 21 | 0 |
| `blighted_land` | 0 | 0 | 0 | 10 | none (L-B14) | 10 |
| `great_delve`, `elder_seat` | 0 | 0 | 0 | never (7.3) | none | — |

With the starting values the scourge led in 34.5% of worlds (A 39, B 30), and `long_war` and `hidden_faith` in none. The witness worlds of the slow test entry are the great-matter witnesses above (L-B14, L-B17); for `blighted_land` it is the lesser matter of rank 3 in seed 19 ("The Withering of Glaefanland", score 630, one stored event), and for the ladder seed 123.

### 22.3 The poorest world and the ladder worlds (GM2, GM12)

- **Poorest world: seed 160, "The Bound Crowns of Sildstordton"**: `dominion`, at large, `floor` 0, score 512, richness 11: 3 places in 2 regions, 2 actors, 3 keys, 3 events. It stands exactly at the floor. Next: seed 63 "The Loss of Midinmai's Delving" (`horror_awake`), seed 124 "The Terror of Ithesori's Deep" (`scourge`) and seed 142 "The Sleeper of the Coils of Drurnbru" (`horror_sealed`), each 13. The critic finds seed 160 poor by gathering, not by history (F10; 29).
- **Ladder worlds**, both at step 2 because they have no candidate at the shipped thresholds: seed 34, `fallen_realm`, "The Ashes of Reald", score 663, 5 places in 3 regions, 4 actors, 3 keys, 12 events; seed 123, `long_war`, "The War for Sprayholt", score 750, a war two years old admitted by the relaxed `war_min_years` 0, 6 places in 5 regions, 4 actors, 4 keys, 4 events.
- **Widening**: in no world of 200. With the starting values seed 13 was widened.

### 22.4 One-sided and thin matters (L-B16; Paul's direction of 2026-12-26, 27)

- In 20 worlds of 200 the great matter names one realm or order only: 15 `scourge`, 4 `horror_awake`, 1 `dark_relic` (seed 182, which the critic reads as many-sided through its hooks and lesser matters). Two in 52 worlds, three in 55, four or more in 73.
- Of the 50 scourge great matters 17 have under 500 dead, and one has under 500 dead at a single settlement: seed 124 (443 dead), which no knob moves. The score has no term for deaths or settlements (29).
- The critic counts three kinds as one-sided as stored (`scourge`, `horror_awake`, `horror_sealed`: 66 worlds) and, among eight doubtful worlds read closely, seven where a reader of the history would have named another matter (F1, F2). These are the scope of P6-09e (27, 29).

## 23. Tests, reference and golden values

**Reference** (test writer, from this spec alone): `worldgen/tests/reference/p6_09b_matter_reference.py`, reading a world file's stored tables: commands `golden`, `check-world [--cli]` (recomputes the eight tables and the dossier, compares; gate: 0 differences on 30 worlds at 1024 and 10 at 512 before any shipped-world line is recorded), `candidates` (every candidate with its score, for the calibration) and `census` (the rows of 22).

**Hand fixtures** (`worldgen/tests/data/matter/`): one per kind, `k01-horror-awake` … `k13-elder-seat`, each a hand-made world in the format of the H fixtures extended with the derived rows this stage reads, built through the test seam `MatterInput`; each holds one eligible subject and one subject that fails each clause of its test by one (a sealed horror for K1, c = `relic_min_corruptions` − 1 for K3, a war of `war_min_years` − 1 for K8, and so on). Besides: `order-ties` (two candidates of equal score: kind, then subject type, then subject decide), `ladder-1` to `ladder-4` (each step reached, step 4 on a world with one realm and no ruin), `ladder-floor` (7.2: on step 1 a leader that fails the floor test by one count is passed over for the next candidate, once for each of the five counts; a step with no passing candidate goes to the next; a K12 that fails goes to step 4; a K13 that fails is widened by each of the three rules in turn; a world too small for the widening ends with `matter.thin` 1), `lesser` (kind, core-set and heart exclusions each refusing one candidate; `lesser_max` 0), `unredressed-off` (`allow_unredressed` 0 passes over a state-3 leader), `keys` (region and holder spreading; the subject artifact refused; a great key; a floor key; `keys_short`), `great` (each tie 1 to 5, a free structure, a lesser matter's heart taking a free one, a tied structure with no item), `hooks` (each tie; a hook linked to two matters), `titles` (every placeholder, an empty one skipping its form, the wrap of the index, the 96-byte limit, the fallback, the `the` rule), `places` (each role; a duplicate place folded; forms 1 to 4; a realm with no capital; an ended realm's ruin).

**Golden files**: new `worldgen/tests/golden/p6-09b-matter.txt` (from the reference: the kind data and its checks, the tuning fields, the score vectors, every fixture's rows, the reader cases, and for shipped seeds 0 to 4 at 512 and 0, 1, 7 and 42 at 1024 the hash of each of the eight tables, of the `[great_matter]` block and of the dossier); new `p6-09b-identity.txt` (20). Golden lines that carry the generator or schema version are re-recorded by L-M1 (as extended by P6-09a 20.1), the gate being that no other line of that golden differs. The world-file pins and `p3-01-data.txt` move with the new data kind and tuning file; all test data roots that carry `derive/` gain `derive/matter.toml` and `matters/`.

**CTest entries** (new; nothing is added to an existing entry):

| Entry | File | Holds |
| --- | --- | --- |
| `worldgen-tests-matter` | `derive_matter_p609b_test.cpp` | data kind and tuning: fields, absent values, checks and messages; schema 37, the eight tables, codes; reader GM0 to GM8 by corruption, each first error; report v22 block and the dossier on fixtures; `--until hooks` leaves the tables empty |
| `-matter-unit` | `derive_matter_p609b_unit_test.cpp` | the fixtures above through `matter_candidates` and `derive_matters`; score vectors at each cap; loc(a) for the six holding states; the seat place |
| `-matter-golden` | `derive_matter_p609b_golden_test.cpp` | `p6-09b-matter.txt` |
| `-matter-property` | `derive_matter_p609b_property_test.cpp` | invariants 2 to 11 by an independent scan, shipped seeds 0 to 9 at 512, threads 1 and 4; identity (20) on seeds 0, 1 and 42 at 512 |
| `worldgen-tests-slow-matter` | the `*-slow` suites | identity and invariants at 1024, seeds 0 and 7; one witness world per regular kind from the census, as far as seeds 0 to 199 hold one |
| `worldgen-cli-tests-matter` | `cli_matter_p609b_test.cpp` | `report` v22, `report --matter`, its error on a world without the stage, `render --markers --matter`, the `hash --detail` lines |

Five default entries and one slow entry.

**As built.** Every hand fixture is a grid of one file, `worldgen/tests/data/matter/grids.txt`: 55 grids with 249 `expect` lines worked by hand before the reference ran (`ladder-3` is the grid `k12-great-delve`; `titles` and `ladder-floor` are families of grids). The rulings added `k09-bearer-118`, `k09-bearer-117`, `k09-bearer-before` (L-B2), `choice-floor-next`, `choice-floor-widen` (L-B3) and `choice-floor-blight` (L-B14: an eligible blight second in the total order is passed over for its two stored events and becomes a lesser matter). Grid `base` sets the five starting values of 13.1 and 13.2, which every grid inherits, so the hand-worked lines stand after calibration (L-B17). The reference has no event renderer: it derives the dossier's skeleton (headings, label line, row count of each block), and the full dossier hashes are recorded by validation (L-B8). The golden has `witness` lines for the seeds of 22.2 and one `witness_lesser` line. The property entry also checks, in every default world it generates, `matter.widened` 0 and that a stored matter with fewer than three events is a lesser matter. The tests of this stage read the real `game/data` (`chrono_test::shipped_061()`); the older suites keep the control root. Older tests that compared a full run with an `--until <stage>` run, or with a past identity record, leave the eight matter tables out and compare everything else as before. The two test support headers `p3_01_history_fixture.hpp` and `p3_01_history_support.hpp` name the directory `matters` (L-B7). `check-world --cli`: 0 differences on 33 worlds at integration (5 at 512, 28 at 1024), on 32 of the 200 after calibration and on ten fresh worlds after L-B18.

**Hash case**: `p6-matter-1024`, a default seed from the sweep whose great matter is of a regular kind with at least one great dungeon tied, one free, a lesser matter and a class-1 key; when no seed holds all, the one holding the most, the rest named in the validation review. The seed chosen: validation report. The existing cases gain the `matter.txt` file kind (16 of the 24 cases have a history and so a dossier).

**Work split.** Engineer: sections 3 to 17 but the reference. Test writer: the reference, fixtures, goldens and entries above. Validation: the identity golden, the census and calibration of 22, the hash case, the pins. Viewer engineer: 18. World critic: reads the dossier and the history summary of sixteen worlds and answers: is the great matter the thing a reader of the history would have named; do the titles read; do the keys and great dungeons feel bound to it or bolted on; are the lesser matters distinct stories; which ladder worlds, if any, are dull.

**Order of implementation.** 1 identity golden and the starting census by the reference (validation, test writer). 2 data kind, tuning, schema, empty tables; gate: identity holds. 3 candidates and scores (5, 6) with the `candidates` seam; gate: reference agreement on 30 worlds. 4 choice, ladder, lesser (7). 5 composition (8 to 12), title. 6 reader, reports, CLI. 7 calibration (at most three sweeps), goldens, hash case, viewer, audit, critic.

## 24. Readings and proposals material

- R-1: "largest" is read as weight in the record (events, realms, ruins, span) plus a kind term, not as a count of the dead: no single value key holds the dead of every event kind.
- R-2: "unresolved" is read as a test at E that is true of stored rows, one per kind; nothing is unresolved by opinion.
- R-3: "its places are the great dungeons where they fit" is read as five explicit ties; a great dungeon is never forced into a matter it has no bond with, and the free ones are stored as free.
- R-4: "it needs things held by several realms and found in several kinds of place" is read as the keys of 10.2 with the spreading keys ur and uh; the record names what bears on the matter and never says what must be done with it.
- R-5: one great matter is built (Q-GM-1); the lesser matters are runners-up for smaller quest lines, not a second or third great matter, and `lesser_max` 0 removes them.
- R-6: the title is the only text stored; it is built from stored names by code.
- R-7: `quest_hook` is not altered; the link is a table, so the hooks stage and its goldens do not move.
- R-8: a standing war (K8) is a situation in a frozen world, not a clock: nothing worsens while the player waits (design 5).
- For the lead to file in `proposals.md`: "Schema 37: the great matter (P6-09b): tables `matter_kind`, `matter`, `matter_place`, `matter_actor`, `matter_event`, `matter_key`, `matter_dungeon`, `matter_hook`; type code 24 structure"; "Design section 5: the great matter is one of eleven kinds chosen by score, with a ladder; it is stored with actors, places, events, keys and its great dungeons, free great dungeons are marked, and up to three lesser matters are stored beside it"; "Design section 6: the version table needs row 37; the derived-record list needs the matter tables"; "Design section 12, 'Great matters: one or several': lesser matters are stored as runners-up (Q-P6-09b-4, decided)"; "Design section 9: the great matter has three states, at large, contained and unredressed; an unredressed matter is one where evil has already won somewhere, to undo or avenge".

## 25. What the runtime may assume

- Row 1 of `matter` is the great matter; it exists in every world with a history. Its kind, state, subject, title, heart, defining event and origin event are facts of the stored world at E, proven by the reader.
- Its places, actors, events and keys are complete as stored: the runtime replays no history to find them. Every id resolves; every place has a cell.
- A key **bears on** the matter and lies where the row says. The record does not say that the key is needed, in what order, or what it does.
- `matter_dungeon` says which great dungeons the great matter uses and how, which a lesser matter's heart lies in, and which are free for other quest lines.
- `matter_hook` says which hooks are about the matter.
- The record states the unresolved situation. It does **not** script steps, an ending, a reward or a deadline, name a speaker, or say whether resolving it is good; a contained matter may be resolved by breaking what contains it (design 9: only by the player's choice). An unredressed matter (state 3) can always be completed, by undoing or avenging the harm (4.3).
- The game never announces it (design 5); nothing stored here is shown to the player by rule.

## 26. Points for the lead

1. **Event keys and roles.** The rules name kinds and roles by key (`deep_woken`, `hold_lost`, `artifact_corrupted`, `monster_raid`, `hero_slain`, `people_expelled`, `war_declared`, `vassal_rebelled`, `cult_suppressed`, `cult_hidden`, `cult_uncovered`, `blight`, `divine_monster`; roles `monster`, `artifact`, `figure`, `civilization`, `faction`, `god`, `rebel`, `overlord`). The engineer confirms each against the compiled catalogue before coding and reports any that differs; a difference is a spec correction, not a reading.
2. **Subject types 20 and 24** are new in a stored column outside `quest_hook_param`; 24 is new altogether.
3. **Stage order.** `matter` runs last because it reads the final hooks. P6-09c (outlaw camps) and P6-08e (edges) come after this stage in the plan; if P6-09c adds hooks, `matter` must still run after `hooks`, and its `matter_hook` rows will move then.
4. **Meta keys**: 31 tuning keys and 15 counts, 46 `matter.*` keys.
5. **K7 will be common and K6 rare**; the starting bases reflect that, and GM3 is the check. If three sweeps cannot bring every kind under 30%, the likely fix is a threshold (K7's ρ ≥ 2), not a base.
6. **K11 rests on `land_mark.event`** equalling the blight event for source M11; the engineer confirms it in `marks.cpp`.
7. **`world-hashes.sh` gains a file kind**, so `compare` covers the dossier on every platform; CI needs no other change.
8. **Test data roots**: every root with `derive/` gains two things (13.1, 13.2); the content hash of each moves.
9. **The questions file** gets rows Q-P6-09b-1 to 6; Q-GM-1 stays as decided.
10. **The gate**: this stage changes no earlier byte, so the stage gate applies as written; the identity golden is the main proof.

How the points closed: item 1 gave the corrections of L-B1 and L-B2 (2, 5); item 5: GM3 was met with three bases and no change to K7's ρ; item 6 was confirmed in `marks.cpp`; item 8: 50 test data roots carry the copies, the stage's own overlay `worldgen/tests/data/matter/` among them; item 9: the questions file also gets Q-P6-09b-7 to 11 (27). The lint's `DERIVE_DIRS` gained `worldgen/include/worldgen/stages/matter` (L-B7).

## 27. Questions for Paul

All eleven are **decided**, all as recommended: Q-P6-09b-1 to 6 on 2026-12-24 (proposals entry "P6-09b the great matter: Paul's decisions (2026-12-24)"), Q-P6-09b-7 to 11 on 2026-12-27 after the world critic's review (L-B16, L-B20). None is open. The answers:

- Q-P6-09b-1: **decided.** All eleven kinds count; no kind first in more than 3 worlds of 10 (GM3).
- Q-P6-09b-2: **decided, yes** ("if written well 'lost' could be very compelling, 'lost' can maybe be even better in some cases than 'could fall'"), on the understanding that the player can still complete such a matter by undoing or avenging the harm. The state is renamed **unredressed** so that it does not read as unwinnable (4.3).
- Q-P6-09b-3: **decided.** Found, not told; only the tools (viewer, report, dossier) show it.
- Q-P6-09b-4: **decided.** Up to three lesser matters.
- Q-P6-09b-5: **decided.** Great dungeons are tied by fit; the rest are stored free.
- Q-P6-09b-6: **decided, accepted with a condition**: "no boring worlds, we don't want the player to invest in a character for a world and then find out that there isn't much to do in that world". A matter from any step of the ladder meets the full richness floor (7.2); the last two steps together in at most 3 worlds of 100 and the last in none (GM2); the poorest world's great matter is reported by seed and title for judgement (GM12).

- Q-P6-09b-7 (when the critic's findings are acted on): **decided.** A follow-up stage, **P6-09e matter: sides and choice**, before the phase close P6-10. This stage merges as the first cut.
- Q-P6-09b-8 (what a party wants): **decided.** A stored stance and want per actor, and stored endings with the actors that favour each (critic R1; a schema change of P6-09e).
- Q-P6-09b-9 (one-sided matters): **decided.** A second side by rule for scourges and horrors; where no second side exists, the choice prefers a candidate that has one (R3).
- Q-P6-09b-10 (people as actors): **decided.** Named living people become actors (R2). Paul's note: the giver need not be one person; where the matter is in a realm's interest its ruler may speak for the realm, and the line unlocks after service to that realm.
- Q-P6-09b-11 (what the choice weighs): **decided.** Score weight for deaths and for recency, and the two new kinds "a realm besieged" and "an old enmity" (R4).

**Paul's direction of 2026-12-26**, which P6-09e and the quest stage are held to: quests that come from the great matter must not be shallow or conventional, with one or two fetch steps in a line at most; for instance, the first giver may have to be won over by work done for them before telling the player of the matter. The model is the main quest of Daggerfall: a detailed set of lines that interact and intersect. Enemy realms that the player can side with should give competing choices. This stage stores no quest step (25); the direction is recorded here because the record of this stage is what those quests are written from, and 22.4 measures how far it supports them.

The questions as put in r1:

- **Q-P6-09b-1 Which kinds count.** Eleven: a horror awake in a lost hold; a horror sealed; a dark relic that has corrupted more than once; regalia in a monster's hoard; a scourge nobody could end; a people at its last refuge; a fallen realm unavenged; a war still open at the end; a dominion over vassals; a faith driven into hiding; a great blight. *Recommendation:* all eleven; the calibration keeps any one from being the great matter in more than three worlds in ten. Say if any should never be a world's great matter (the weakest claims are the dominion and the open war) — it would stay as a lesser matter.
- **Q-P6-09b-2 May a matter be already lost.** A hold taken, a people reduced or a realm fallen is a matter where evil has won somewhere; the design's own examples are of this sort. *Recommendation:* yes; the record stores whether it is at large, contained or unredressed (r1: "lost"), and `allow_unredressed` 0 would bar unredressed ones from first place.
- **Q-P6-09b-3 Told at the start, or found.** The design says the game never announces it. The viewer, the report and the dossier show it in full, since they are tools. *Recommendation:* found; nothing is stored for telling it, and the world-creation screen shows at most the title's kind word, or nothing.
- **Q-P6-09b-4 Lesser matters.** Up to three runners-up of other kinds, about other subjects and other places, stored like the great one but without keys, for smaller quest lines. *Recommendation:* yes; it costs a few rows and leaves "one or several" to playtests without another schema change.
- **Q-P6-09b-5 Great dungeons by fit, not by force.** A great dungeon joins the great matter only by one of five bonds (it is the heart, it holds a bound relic, it lies near, it lies on an actor's land, it was an actor's place); the rest are stored as free. The aim is at least one tied in six worlds of ten and some free in six of ten. *Recommendation:* by fit; forcing all three in would bolt unrelated places onto the story.
- **Q-P6-09b-6 The quiet world.** A world with nothing on the list above gets, in order: its best candidate below the bar, then the list with every threshold loosened, then its greatest dungeon, then its oldest realm's seat. *Recommendation:* accept, with the bound that the last two happen in at most three worlds in a hundred and the last in none; if the census shows more, the bar is lowered before the stage merges.

## 28. Left for P6-10, later stages and the runtime

The list as written in r2; section 29 adds what the building, the audit and the reviews left, by number and source.

- **P6-10**: a tab bar that fits a Matter tab; the world critic's notes on titles and bonds; reader cases from generated worlds for each kind not in a check world; load time of `MatterIndex` at 2048; 2048 scaling of the scores (the caps do not scale with area: reported in GM14, not tuned); kinds specific to the P6-09a monsters beyond the scourge (a lake nobody fishes, a wasting that outlived its hag).
- **P6-09c**: an outlaw camp may be a place or an actor of a matter (deserters of the long war, the remnant of the fallen realm); a new place role or a link table then, and `matter_hook` moves if camps add hooks.
- **P6-08e**: the blighted land's heart is a cell; when marks get organic edges nothing here changes.
- **Runtime and enrichment**: the quest line, written on demand from the dossier; how far and how often rumours of it travel; which keys the line uses and how; the ending; whether a lesser matter becomes a quest line; history mode's events when the player resolves it.
- **Playtests**: one great matter or several (Q-GM-1).

## 29. Left for later stages

Each item names its source. "Audit" is `docs/reviews/p6-09b-great-matter-audit.md`, "critic" `docs/reviews/p6-09b-world-critic.md` (findings F, recommendations R).

**For P6-09e matter: sides and choice** (L-B20; Paul's decisions Q-P6-09b-7 to 11 and his direction of 2026-12-26, 27). Specified before the phase close.

1. **Stance and want per actor, and endings** (critic F1, R1; Q-8). Roles give standing, not intent: `witness` is the largest role (711 rows in 200 worlds) and covers allies, refusers and vassals of the other side alike. Store per actor a stance with the actor it points at and a want from a short list, and two to four endings per matter with the actors that favour each. A schema change.
2. **More actors** (F1, R2; Q-10): the present holder of the heart, the realm sheltering an exiled order, every key holder, orders named in the matter's events, and the living ruler or order master of each main party as a figure; a ruler may speak for the realm, the line unlocking after service to it.
3. **A second side for one-sided kinds** (F1, R3; Q-9; L-B16): `scourge`, `horror_awake` and `horror_sealed` are one-sided as stored (66 worlds of 200; 20 worlds name one realm or order only, 22.4). A second side by rule (the god that loosed a monster with its faithful, a realm the monster shields, rival claimants to the scar's land, the hold that wants its mines back against those who held the gate), and where none exists the choice prefers a candidate that has one.
4. **Score terms for deaths and recency; the kinds "a realm besieged" and "an old enmity"** (F2, R4; Q-11; calibration 5.4). In 37 of 200 worlds the newest event of the great matter is older than year 5500; seed 124's scourge (443 dead at one settlement) is moved by no knob.
5. **Wider gathering** (F2, F10, R5): the wars that follow a rebellion (the poorest world, seed 160), the earlier wars of the same pair (seed 123), other matters sharing a god or a realm with the subject (seed 124).
6. **A reason per key** (F5, R8): stored and printed (forged for, taken from, buried with, named in, held by an actor, prize of a tied dungeon); keys with a reason other than distance preferred. In 28 worlds no key is held by an actor of the matter. With it F6: great dungeons tied only by nearness, and 16 worlds with all three free.
7. **`last_refuge` titles** by place or realm (F7, R9; GM13's miss, L-B15).
8. **A third stored event for sealed horrors, hidden faiths and blights** (F9, R10; L-B14; GM10's and GM11's misses, L-B15): 63 of 311 lesser matters have two events or fewer; with a third event `blighted_land` can pass the floor test and be a great matter. L-B14 first put the blight's part on the P6-10 list; L-B20 moved it here. A two-event lesser matter should not count toward GM10.
9. **Awkward titles** (F8): stacked genitives, a numeral, "… in the Dark" after an order's name, "The Terror of …" heading 28 great matters.
10. **Not assigned by a ruling:** the second half of the critic's R6, that ladder step 2 prefer a candidate with events in more than one year. L-B18 took the wording half only. For the P6-09e spec to take or refuse.

**For P6-10, the phase close.**

11. **Names** (F4, the rest of R7; L-B19): names for dens and other unnamed great dungeons (great dungeons are a bare `den` or `ruin` in 103 worlds), prizes by name instead of `item (pz<id>)` (116 worlds), chronicles by title instead of `annals (ch<id>)` (34 worlds). These need stored names or wider readers. After L-B19, 7 hearts are still a bare `den`, and place lines hold 71 `den`, 7 `tomb` and 1 `barrow`.
12. **Text faults of the history report** (F11, R11; L-B21): "tolerated them for 0 years"; an appositive that repeats the name ("Kudrak's Sceptre, a sceptre"); runs of "woke again"; a ruler and realm of one name ("The Kingdom of Tead under Tead"). Also from F11, for whoever takes it: hooks linked to a matter that name no actor of it (seeds 123, 34, 125), and a "contained" relic whose court is under another dark relic (seed 4).
13. **Viewer: kinds no check world holds** (viewer notes 3 and 8; 18): `dominion`, `long_war`, `hidden_faith`, `horror_sealed` and `hoard_regalia` as a great matter, the ladder (`matter_floor`), and `blighted_land`, `long_war`, `dominion`, `horror_awake` and `hoard_regalia` as a lesser matter. Registered witnesses need new check worlds, each about 10 s of the headless check.
14. **Viewer, other** (viewer notes 8): the entity tail's title is plain text and could link to the Hooks tab; the block is not searchable, matters are not browser entities and the lesser blocks show no events; the tab bar (28).
15. **The widening occurs in no generated world** (audit A1; calibration 5.2): the path of 7.1 step 4 (L-B3) and `widen` are reached only by fixtures in 200 worlds, and no `world-hashes.sh` case compares their output across compilers. It joins the list of paths unproven outside fixtures (ferry roads, the remnant rule of spellbooks, forced joins in holds), unless validation names a seed with `matter.widened` 1 at some map size.
16. **Null tests** (audit A2): `matter_kinds.cpp` dereferences pointers on invariants held by helpers elsewhere (`h->state`, `m->lair_site`, `u->population`, `*e`, `civ->ended_year`); a null test with `fail(...)` at each would keep a later rule change from becoming undefined behaviour.
17. **Two sources for four inputs** (audit A3): E, n, the resting places and `structures.great` reach the stage and the reader by different paths; GM7 fails loudly if they ever differ. No action while the reader runs in the gate on every hash case.
18. **Products bounded by ranges, not checked** (audit A4): the score uses plain `*` and `+`; with the ranges of 13 the largest term is below 10¹⁰. A stage that widens a range or adds a term from an unbounded stored value (item 4 does) restates the bound in 21 or uses the checked helpers.
19. **`events()[id − 1]` in the dossier** (audit A5): it assumes event ids without a gap, as other reports do; a lookup by id would not.
20. **Two open wars on one declaration** (audit A6): the rule is now stated in 5, K8; nothing further.
21. **Tests not written** (tests notes 7): the colour `MARKER_MATTER` and the ring shapes of `render --markers --matter` are not pinned; the texts of tuning range messages are not specified, so the test asks only that a message names the field.
22. **Stage order with P6-09c** (26 item 3): if outlaw camps add hooks, `matter` still runs after `hooks` and its `matter_hook` rows move then.

## Revision notes

- r1: first version.
- r2 (2026-12-24): Paul's decisions on Q-P6-09b-1 to 6, all as recommended (27). State 3 renamed from "lost" to **unredressed** (4.3, `matter_state_word`, tuning field `allow_unredressed` in place of `allow_lost`, GM11, fixture `unredressed-off`), with the rule that such a matter is one to undo or avenge. Quiet worlds (7.2): every ladder candidate must pass the floor test before it is taken, a failing step goes to the next rung, and a failing K13 is widened with no draw; new count `matter.widened` (46 meta keys), report line `widened`, fixture `ladder-floor`; GM2 with Paul's bounds, GM11 and GM12 with their reports by seed and title. No section renumbered; no table or column changed.
- r3, as built at generator 0.62.0, schema 37, world report v22: the lead rulings L-B1 to L-B21 taken into the text at the places they apply (the list is at the head); the calibrated values and the measured results; Paul's decisions on Q-P6-09b-7 to 11 and his direction of 2026-12-26; new sections 22.1 to 22.4 and 29. No section renumbered; no table or column changed against r2.
