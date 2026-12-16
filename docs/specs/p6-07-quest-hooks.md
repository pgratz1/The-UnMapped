# P6-07 Quest hooks and placed chronicles

Status: **r1, 2026-12-16**, for the lead's approval. Generator **0.51.0**, schema **28**, world report **v10**, history report v23 unchanged, **no new stream** (165 streams; 166 stays free), no event kind, site kind or glyph. Baseline: P6-06a (generator 0.50.0, schema 27, world report v9, 49 DDL statements, an empty world 63 pages, twelve stages ending with `spellbooks`).

Read: P6-00 r2 (row P6-07 of 3.1, items 23, 26, 43, 44 of 4, 5, 6, 8 X9, Q-P6-00-5); design 5 ("From history to play": Quest hooks, Lore, What a dungeon holds, The restless dead, Lost relics), 6 ("How derivation reads the schema"), 9 (Quests, Guilds, Knightly orders and faiths, Rulers, "Quests that history sets up"); proposals "Placed chronicles in P6-07", "The digest of 2026-12-13 applied", "Both digests applied", Q-FA-02-3, Q-FA-03-5, the P5-11 and P5-11a notes on Forsworn heroes and cast-out relics; questions Q-P6-00-5, Q-P6-04a-7, Q-P6-07-A, Q-FA-03-5, Q-FA-04-2, Q-FA-00-5, Q-DOC-5; P6-06 r2 and its audit A5; P6-04 r4 (8.2, 8.3), P6-04a r2 (8.4); P6-06a 19; FA-02 (`hidden_in`, refuges), FA-04 (1, 6.4); `schema.md` section 6 (event catalogue); `worldgen/include/worldgen/{db,derive,inspect,stages}/`.

## 0. Contents

1 purpose and scope; 2 terms; 3 place in the pipeline; 4 chronicles; 5 hook rules common to all templates; 6 the templates; 7 caps and the floor; 8 data and tuning; 9 schema 28; 10 `places.hpp` (audit A5); 11 public API; 12 reader checks; 13 world report v10; 14 viewer; 15 invariants; 16 targets and the Q-P6-04a-7 measurements; 17 determinism; 18 tests, reference, goldens; 19 cost and size; 20 work split; 21 carried items; 22 for the runtime; 23 readings for proposals; 24 questions for Paul; 25 notes for the lead.

## 1. Purpose and scope

The stage **`hooks`** reads the frozen record and writes (a) **quest hooks**: one row per matter the end state leaves open, each naming a template from data, a giver, a target, a place and integer parameters, never text; and (b) **placed chronicles**: one row per great chronicle (a realm's annals, an order's roll of battles) with its subject, span, place and state. A hook may name a chronicle. Every id a hook or chronicle stores is real, and every state its template asserts holds at the end year E; a reader check proves both (exit check X9).

| Here | Not here | Where |
| --- | --- | --- |
| hooks from recorded facts at E | invented events, persons or places; quest text, steps, rewards | runtime, enrichment (design 9, 14) |
| the giver as an entity (realm, settlement, faction, living figure) | the person who speaks | runtime (Q-P6-00-5) |
| a Forsworn hero as a hook | the hero's outlaw band (its members, camp, size) | runtime: bandit bands exist only as a Forsworn hero's outlaws (item 44, interim) |
| a realm's annals, an order's roll | ordinary lore books, tales, songs, letters, inscriptions | runtime or enrichment after P6 (proposals 2026-12-15) |
| | guild, order, faith and ruler quest lines | enrichment (design 9) |
| | changes to dungeon prizes (Q-P6-04a-7) | measured here (16.3), decided after |

History is closed: no history byte, no row of `site`, `derived_site`, `site_layout`, `dungeon`, `event_site`, `dungeon_prize`, `land_mark`, `road` or `spellbook` changes (P6-00 5.2).

## 2. Terms

- E = `meta.history_end_year` (the stage reads `history_params().span`, the reader reads meta; they are equal by P3-04, the two-source note of P6-06 15).
- **Live** realm c: a `civilization` row with `ended_year` NULL. **Alive** figure f: `died` NULL. **Living** monster m: `died` NULL. A faction is **not ended** when `ended_year` is NULL. Settlement u **stands** and site s is **open** as P6-06 2 (`derive::settlement_stands`, `derive::site_open_at_end`).
- **Role lookups** use `derive::first_in_role` (by role key through the compiled catalogue); **value lookups** take the `event_value` row of the key's `seq` found by key; a missing value row reads 0 (P6-02 L-R8).
- **Kinds by key.** Every event kind below is named by its key and found through the compiled catalogue; the numbers in brackets are for the reader only.
- **Cell** of a site: its (`region`, `x`, `y`); of a settlement: its (`region`, `x`, `y`); of a region R: (R, `seed_x`, `seed_y`).
- **d²**(p, q) = (p.x − q.x)² + (p.y − q.y)² in int64.
- **Nearest town** N(p, X): the standing settlement u ≠ X minimising (d²(u, p), u.id); 0 when none. X is the hook's target when that is a settlement, else 0.
- **Capital** cap(c) = `civilization.capital` when that settlement stands, else 0. The **seat cell** of a realm c: cap(c)'s cell, else the cell of region `home_region`.
- **Open holding** of artifact a: its `artifact_holding` row with `to_year` NULL. **Class** of a: `artifact_kind.class` of `a.kind` (1 arms, 2 armour, 3 regalia, 4 relic, 5 staff).
- **Dark** artifact: one with at least one event of kind `artifact_corrupted` (117) or `bearer_corrupted` (118) naming it as `artifact`. (Read from the record, not from the god's camp.)
- **Prize site** of artifact a: the `site` of the `dungeon_prize` row of kind 1 with `ref` = a (P6-04a; `SiteIndex::dungeon_of_artifact`); 0 none.
- **Ruler at E** of c: the `a_id` of the `relation` row of kind `ruled` with `a_type` 6, `b_type` 3, `b_id` c, `until` NULL; 0 none.
- **Order seats** of an order o (faction kind 3): the `site` rows of kind 9 whose `origin_event` is of kind `order_founded` (136) or `order_seat_lost` (138) and whose first `order` participant is o. **Last seat** L(o): the largest such id; 0 none. o's **open seat**: L(o) when it is open.
- **Points at.** A hook points at site s when s is its `site`, or its target is (9, s), or a parameter of type 9 holds s, or its target is a chronicle (12, k) with `k.site` = s. A **dungeon** is a site with a `dungeon` row.

## 3. Place in the pipeline

- Stage **`hooks`**, after `spellbooks`, the thirteenth stage; `STAGE_NAMES` and `implemented_stages()` gain it last; listed in `meta.stages`. `generate --until spellbooks` (or earlier) skips it and leaves all five of its tables empty (`quest_template` is written only when the stage runs). (P6-07a places its own stage in its spec.)
- Precondition as P6-06 L-B4: `hooks: input precondition: no region rows`.
- Code: `worldgen/src/derive/hooks.cpp` (rules, floor, stage), `hooks_templates.cpp` (the compiled template catalogue, 6), `chronicles.cpp` (4), `hooks_internal.hpp`, `hook_checks.cpp` (12); public `worldgen/derive/hooks.hpp`, `worldgen/stages/hooks.hpp`; `places.hpp` additions (10); reader `worldgen/inspect/hook_index.hpp` (`src/inspect/hook_index.cpp`); report `src/inspect/hooks_report.cpp`; data kind in `src/data/kinds_hooks.cpp`.
- Inputs, committed by the run (P6-04 S-R9): `region`, `civilization`, `settlement`, `figure`, `faction`, `guild_kind`, `monster`, `monster_kind`, `artifact`, `artifact_holding`, `site`, `derived_site`, `event`, `event_participant`, `event_value`, `event_cause`, `relation`, `region_control`, `road`, and new to `StageContext`/`CommittedRows`: **`artifact_kinds()`**, **`dungeons()`**, **`dungeon_prizes()`** (filled from `write_artifact_kind`, `write_dungeon`, `write_dungeon_prize`). Resting places from `stages::sites_input_from` and `derive::resting_places` (one copy of the rule, P6-06 audit A3). Data kind `quest_hook`, tuning `derive.hooks` (8).
- One thread; no draw. Order of work: chronicles (4), then templates 1 to 23 (6), then caps (7.1), then the floor (7.2), then sort and write (9.2), then meta (9.3).

## 4. Chronicles

### 4.1 Kinds

| `kind` | Subject | Exists when (all hold) | `from_year`, `to_year` | `events` |
| --- | --- | --- | --- | --- |
| 1 **annals** | a civilization c (`subject_type` 3) | `annals` is 1; c.`capital` ≠ 0; (`to_year` − `from_year`) ≥ `annals_min_years` | c.`founded_year`; c.`ended_year`, else E | distinct events with a participant of type 3 and id c, year in the span |
| 2 **roll** of battles | an order o (faction kind 3, `subject_type` 7) | `rolls` is 1; o has at least `roll_min_battles` events of kind `order_fought` (137) naming it as `order` | o.`founded_year`; o.`ended_year`, else E | o's 137 events |

No other kind: the record carries no other body of deeds kept at one place (reading CH-R1).

### 4.2 Place and state

`state`: 1 **kept**, 2 **left** (in a ruin or an ended place), 3 **plundered** (carried to a sacker's capital), 4 **carried** (an order's roll taken into exile).

**Annals** of c, u = c.`capital` (the last capital, standing or not): `settlement_fate(u, c.founding_event, {plunder})` (10.2). S1 gives state 3 at the sacker's capital; S3 state 1 at u (whoever owns u now keeps it); S4 state 2 at u's ruin. **S2 (the sackers' capital is gone): state 2 at u's ruin**, "surviving in its ruins" (design 5; counted in meta `chronicles.survived`). Annals are never lost.

**Roll** of o, L = L(o) (o with L = 0 gets no row, meta `chronicles.no_place`):

| # | Condition | `state`, `site`, `settlement`, `from_site`, `event` |
| --- | --- | --- |
| R1 | o not ended and L open | 1, L, L.`settlement`, 0, L.`origin_event` |
| R2 | o.`status` 4 (in exile), its `serves` row in force at E names host h, cap(h) ≠ 0 | 4, 0, cap(h), L, o's latest `order_bereft` (139) with `outcome` 1 |
| R3 | otherwise | `place_fate(L, e, {plunder, keeper_ended = o ended})` with e = L.`ending_event`, else o.`ending_event`, else L.`origin_event`; F2 (lost) gives state 2 at L with event e (`chronicles.survived` +1) |

### 4.3 Rows

Ascending (`kind`, `subject`); ids from 1, contiguous. At most one row per (kind, subject).

## 5. Hook rules common to all templates

1. Each template t (6) yields **candidates** from its source rows, scanned in ascending id of the table named. A candidate is (giver, target, place, event, params, rank).
2. **Giver.** Each template names its natural giver and the test it must pass at E (live realm, standing settlement, faction not ended, alive figure). When the natural giver fails, the giver is N(place cell, X) with `fallback` 1. When N is 0 the candidate is dropped (`hooks.skipped` +1). Giver types: 3, 4, 6, 7 only. Giver ≠ target.
3. **Place.** One entity: a site s (place = s's cell, `site` = s, `settlement` = s.`settlement`), a settlement u (`site` 0, `settlement` u), or a region (`site` 0, `settlement` 0). `region`, `x`, `y` are its cell.
4. **Event and year.** The defining event e of the table in 6 (never 0); `year` = e.`year`.
5. **Parameters.** Exactly the template's parameter list (6.1); a missing value is 0.
6. **Duplicates.** Within a template, candidates with the same (giver_type, giver_id, target_type, target_id) keep only the one with the largest event id.
7. A template whose data `cap` is 0 yields no regular row (7.1).

### 5.1 Type codes

Entity types of `giver_type`, `target_type` and parameters: 1 race, 2 god, 3 civilization, 4 settlement, 5 region, 6 figure, 7 faction, 8 monster, 9 site (either table), 10 artifact (history's codes), and for this stage only **11 road** (`road.id`), **12 chronicle** (`chronicle.id`). Parameter-only types: **0** plain integer, **20** event, **21** prize (`dungeon_prize.id`).

## 6. The templates

`class`: R ready hook (design 5's list), T unresolved tension, P prize talk. Form words from design 9: recover, clear, find, deliver. Rank (7.1) is **newest** (event year descending, then event id descending) unless stated.

### 6.1 Catalogue (compiled; echoed into `quest_template` and `quest_template_param`)

| # | key | class | form | target | params (seq: key, type) | shipped cap |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | `relic_lost` | R | recover | artifact 10 | 1 site 9; 2 cast_out 0; 3 carried 0; 4 monster 8 | 64 |
| 2 | `relic_hoarded` | R | recover | artifact 10 | 1 monster 8; 2 lair 9 | 64 |
| 3 | `regalia_held` | R | recover | artifact 10 | 1 keeper 3; 2 taken 20 | 64 |
| 4 | `corrupt_court` | R | recover | artifact 10 | 1 ruler 6; 2 corruption 20 | 64 |
| 5 | `forsworn_hero` | R | find | figure 6 | 1 artifact 10; 2 corruption 20; 3 realm 3 | 64 |
| 6 | `dark_blade_rest` | R | recover | site 9 | 1 artifact 10; 2 buried 6; 3 corruptions 0 | 64 |
| 7 | `sealed_horror` | R | clear | monster 8 | 1 lair 9; 2 hold 4; 3 warren 0 | 64 |
| 8 | `hidden_cult_town` | R | find | settlement 4 | 1 faction 7; 2 god 2 | 64 |
| 9 | `hidden_cult_sanctum` | R | clear | site 9 | 1 faction 7; 2 god 2 | 64 |
| 10 | `cult_exiles` | R | clear | site 9 | 1 faction 7; 2 town 4; 3 refuge 0 | 64 |
| 11 | `dark_deed_wrong` | R | deliver | 0 (3 or 4) | 1 deed 0; 2 corruption 20; 3 race 1 | 64 |
| 12 | `order_exile` | R | deliver | site 9 | 1 host 3; 2 realm 3; 3 chronicle 12 | 64 |
| 13 | `order_watch` | R | deliver | site 9 | 1 sworn_type 0; 2 sworn_id 0; 3 chronicle 12 | 64 |
| 14 | `order_disbanded` | R | find | site 9 | 1 order 7; 2 chronicle 12 | 64 |
| 15 | `guild_barred` | R | deliver | civilization 3 | 1 motive 0; 2 town 4 | 64 |
| 16 | `lair_near_town` | T | clear | monster 8 | 1 lair 9; 2 cells 0; 3 raid 20 | 24 |
| 17 | `heir_in_exile` | T | deliver | civilization 3 | 1 host 3; 2 ruler 6 | 16 |
| 18 | `claim_unpressed` | T | deliver | 0 (5 or 4) | 1 holder 3 | 12 |
| 19 | `vassal_grievance` | T | deliver | civilization 3 | 1 grievance 0; 2 submission 20 | 12 |
| 20 | `hero_lost` | T | find | site 9 | 1 hero 6; 2 monster 8; 3 artifact 10 | 16 |
| 21 | `road_given_up` | R | find | road 11 | 1 from 4; 2 to 4; 3 bridges 0 | 8 |
| 22 | `chronicle_sought` | R | recover | chronicle 12 | 1 state 0 | 12 |
| 23 | `prize_talk` | P | recover | site 9 | 1 prize 21 | 0 (floor only) |

Target 0 means the type varies with the row (stated below).

### 6.2 Rules

Each entry: **source**, **condition at E**, **giver** (natural), **target**, **place**, **event**, **params**, **left to the runtime**.

**T1 `relic_lost`** (design 5 "a relic lost or cast out at a known place"; item 43). Source: artifacts a with open holding h of `state` 4 (lost). Condition: none beyond h being open (P6-04a puts every such relic in a lair or a den). Giver: a.`civ` if live; else the holder of a's latest holding of state 1 if live; else fallback. Target (10, a). Place: the prize site s when ≠ 0, else h's (`region`, `x`, `y`) with `site` 0 and `settlement` h.`settlement`. Event h.`event`. Params: site s; cast_out 1 when h.`event` is of kind `artifact_cast_out` (119), else 0; carried 1 when s is a `site` row of kind 1 (a lair carried it off), else 0; monster: the dungeon's `inhabitant` when its `inhabitant_type` is 1, else 0. Runtime: who in the court remembers it, the trail to the dungeon.

**T2 `relic_hoarded`** ("a stolen heirloom never recovered"). Source: artifacts a with open holding h of `state` 3, holder m living. Giver: a.`civ` if live; else the first `civilization` participant of h.`event` if live; else fallback. Target (10, a). Place: site m.`lair_site`. Event h.`event`. Params: monster m; lair m.`lair_site`.

**T3 `regalia_held`** (design 5, 9: "a realm's regalia held by its enemy"). Source: artifacts a of class 3 or 4 with open holding h of `state` 1, keeper k = h.`holder` ≠ a.`civ`. Condition: a.`civ` live and k live. Giver (3, a.`civ`). Target (10, a). Place: k's seat cell (settlement cap(k), else region). Event: the latest event of kind `artifact_taken` (112) naming a as `artifact` and k as `taker` with year ≤ h.`from_year`; else h.`event`. Params: keeper k; taken = that event.

**T4 `corrupt_court`** (design 5, 9: "a court under a corrupting relic may ask to be rid of it"). Source: artifacts a with open holding h of `state` 1, holder r live, and at least one 117 naming a and r (`civilization`) with year ≥ h.`from_year`. Giver (3, r). Target (10, a). Place: r's seat cell. Event: the latest such 117. Params: ruler = ruler at E of r; corruption = that 117. Runtime: carrying it off lifts the corruption (design 9). A relic enshrined at a temple of the realm's faith is not taken (reading H-R4).

**T5 `forsworn_hero`** (design 5; proposals P5-11, Paul "Forsworn as a quest hook"). Source: figures f of role 4 (hero), `status` 2, alive, with at least one 118 naming f as `figure`. Giver: f.`civ` if live; else fallback. Target (6, f). Place: region R of the latest event (largest id) with a participant (6, f) and `region` ≠ 0, at R's seed cell. Event: f's latest 118. Params: artifact = smallest a whose open holding is `state` 2 with holder f, else 0; corruption = that 118; realm = f.`civ`. Runtime: the outlaw band (item 44), the hero's lair or camp.

**T6 `dark_blade_rest`** (design 5 "the graves … where such blades came to rest"). Source: dark artifacts a with at least one 118, open holding h of `state` 5 (buried; holder g a dead figure). Place: site s = the prize site of a, else rest(g) (`resting_place`); no row when both are 0 (`hooks.skipped`). Giver: fallback always (no natural giver; reading H-R5). Target (9, s). Event h.`event`. Params: artifact a; buried g; corruptions = the count of 118 naming a. Runtime: the restless dead there (P6-04 8.2a). Treasuries: a dark blade kept by a realm is T3 or T4.

**T7 `sealed_horror`** (design 5, 9). Source: living monsters m whose kind has `wake` 3 (deep), whose latest event among kinds `deep_woken` (94), `deep_sealed` (95), `hold_lost` (96), `warren_sealed` (99) naming m as `monster` is a 95 or 99 (event x). Condition: lair L = m.`lair_site` open. Giver: the first `civilization` of x if live; else the owner of x.`settlement` if it stands and the owner is live; else fallback. Target (8, m). Place: site L. Event x. Params: lair L; hold x.`settlement`; warren 1 for 99, else 0. Runtime: whether the seal is renewed or broken (design 9: only by the player's choice).

**T8 `hidden_cult_town`** (design 5 "a hidden cult in a town"). Source: `relation` rows of kind `hidden_in` with `until` NULL (a = faction f, b = settlement u). Condition: u stands, f not ended. Giver: u.`owner_civ` if live (the realm that forbids it); else fallback. Target (4, u). Place: settlement u. Event: the row's `since_event` (129). Params: faction f; god f.`god`.

**T9 `hidden_cult_sanctum`** (design 5 "a hidden cult at its sanctum"). Source: `site` rows s of kind 7 whose `origin_event` is of kind `cult_suppressed` (108); f = its first `faction`. Condition: f not ended. Giver: s.`founder_civ` (the suppressor) if live; else fallback. Target (9, s). Place s. Event s.`origin_event`. Params: faction f; god f.`god`.

**T10 `cult_exiles`** (Paul, 2026-12-15, Q-DOC-5; Q-FA-02-3). Source: events x of kind `cult_uncovered` (131) with value `refuge` 1 or 2; S = first `site`, f = first `faction`, u = first `settlement`, r = first `civilization`. Condition: S ≠ 0 and open, f not ended, r live. Giver (3, r) (the realm that cast them out, which they work against). Target (9, S). Place S. Event x. Params: faction f; town u; refuge = the value. Runtime: whether the player sides with the realm or the exiles.

**T11 `dark_deed_wrong`** (design 5 "a people driven out, a cult put down or a general exiled"; P5-11b). Source: events k of kind 117 with value `deed` d in {3, 4, 5, 6}; r = first `civilization` of k. The deed event D: the smallest-id event with k among its causes and of kind 67 `alliance_betrayed` (d 3), 62 `people_expelled` (4), 108 `cult_suppressed` (5), 82 `exiled` (6); none: skip (`hooks.skipped`). Condition r live, and by d:

| d | Also holds at E | Giver | Target | Place |
| --- | --- | --- | --- | --- |
| 3 | b = D's `betrayed` live | (3, b) | (3, r) | r's seat cell |
| 4 | u = D's `settlement` stands; R = D's `race` | the live realm of race R with cap ≠ 0 minimising (d²(cap cell, u), id); else fallback | (4, u) | settlement u |
| 5 | f = D's `faction` not ended | (7, f) | (3, r) | r's seat cell |
| 6 | g = D's `figure` alive | (6, g) | (3, r) | r's seat cell |

Event D. Params: deed d; corruption k; race R for d 4, else 0. Deeds 1, 2 and 7 are left out: a deed war or claim is covered by T18 where still open; tyranny is words only.

**T12 `order_exile`** (design 5, FA-04). Source: orders o with `status` 4; host h from o's `serves` row in force at E. Condition: h live, L(o) ≠ 0. Giver (7, o). Target (9, L(o)), the lost seat. Place L(o). Event: o's latest 139 with `outcome` 1. Params: host h; realm o.`civ`; chronicle = o's roll id, else 0.

**T13 `order_watch`**. Source: orders o with `status` 5; H = o's open seat. Condition H ≠ 0. Giver (7, o). Target (9, H). Place H. Event: o's latest 139 with `outcome` 0. Params: sworn_type, sworn_id = `b_type`, `b_id` of o's `sworn` row in force at E (0, 0 none); chronicle as T12. Runtime: what the watch guards (a ruin, relic or pass, from the sworn row).

**T14 `order_disbanded`** (Q-FA-04-2: "a rare happening and a quest hook"). Source: orders o with `ending` 3; L = L(o) ≠ 0. Giver: o.`civ` if live; else fallback. Target (9, L). Place L. Event o.`ending_event`. Params: order o; chronicle as T12.

**T15 `guild_barred`** (Q-FA-03-5). Source: events x of kind `guild_driven_out` (134); r = first `civilization`, g = first `guild`. Condition: r live; no event of kind `chapter_opened` (133) with `guild` g and `civilization` r and year > x.`year`. Giver (7, g). Target (3, r). Place r's seat cell. Event x. Params: motive = x's value `motive`; town = x's first `settlement`. Runtime: the guild working there in secret (design 5).

**T16 `lair_near_town`** (design 5 "a lair near a village"). Source: living monsters m with L = m.`lair_site` open, m not a T7 row. u = the standing settlement minimising (d²(L, u), u.id) with u ≠ L.`settlement`. Condition: u ≠ 0 and d² ≤ `near_cells`². Giver (4, u). Target (8, m). Place L. Event L.`origin_event`. Params: lair L; cells = isqrt(d²) (the project's integer square root, floor); raid = the latest `monster_raid` (48) naming m as `monster` with `settlement` u, else 0. Rank: d² ascending, then m. Runtime: whether it raids during play.

**T17 `heir_in_exile`** (design 5; item 23). Source: figures f of role 2 (claimant), `status` 2, alive; c = f.`civ`. Condition c live. x = f's latest `exiled` (82) naming f as `figure` (event; when none, f.`start_event`). h = x's `host` (0 none). Giver (6, f). Target (3, c). Place: h's seat cell when h is live and cap(h) ≠ 0, else c's seat cell. Event x. Params: host h; ruler = ruler at E of c.

**T18 `claim_unpressed`** (design 9 "claims never won"; reading H-R6). Source: events C of kind `claim` (20) or `claim_settlements` (39); c = `claimant`, h = `holder`. Condition: c and h live; no event of kind `war_declared` (21) or `claim_dropped` (41) has C as a cause; no `alliance_formed` (63) naming both c and h with year ≥ C.`year`; no `alliance` or `vassal` row between c and h (either order) in force at E. Target: for 20, (5, R) with R = C.`region` and the `region_control` row of R with `to_year` NULL naming h; for 39, (4, u) with u the first `settlement` participant (by seq) that stands with `owner_civ` h. No such target: no candidate. Giver (3, c). Place: R's seed cell or u. Event C. Params: holder h.

**T19 `vassal_grievance`** (item 23). Source: `relation` rows of kind `vassal` with `until` NULL (a = v, b = o), both live. G = the latest event, year ≥ the row's `since`, among: `vassal_tribute` (122) with `payer` v and `payee` o (grievance 1); `vassal_refused` (124) with `vassal` v, `overlord` o and value `counted` 1 (2); `vassal_rebelled` (125) with `rebel` v and `overlord` o (3). Condition G exists. Giver (3, v). Target (3, o). Place o's seat cell. Event G. Params: grievance 1 to 3; submission = the row's `since_event`.

**T20 `hero_lost`** (Q-P6-00-5: "a lost expedition is a hero who fell to a monster at its lair"). Source: events x of kind `hero_slain` (89); f = `figure`, m = `monster`. Condition: m living and L = m.`lair_site` open. Giver: f.`civ` if live; else fallback. Target (9, L). Place L. Event x. Params: hero f; monster m; artifact = the smallest a with open holding of `state` 3 and holder m that has an earlier holding of `state` 2 with holder f, else 0.

**T21 `road_given_up`** (design 5 "a road given up, with its broken bridges"). Source: `road` rows of kind 1 or 2 with `ended_year` not NULL; a = `from_settlement`, b = `to_settlement`. Condition: a or b stands. Giver (4, a) if a stands, else (4, b). Target (11, road id). Place: the giver's settlement. Event: the row's `ending_event`, else its `built_event`. Params: from a; to b; bridges = value `bridges` of `built_event` when it is a `road_built` (142), else 0. Rank: bridges descending, `ended_year` descending, road id.

**T22 `chronicle_sought`** (Lore, design 5: "a quest hook may point at one"). Source: chronicle rows k with `state` 2 or 3. Giver: kind 1: the subject realm if live; kind 2: the order if not ended; else fallback. Target (12, k). Place: k.`site` if ≠ 0, else k.`settlement`. Event k.`event`. Params: state.

**T23 `prize_talk`** (talk of a dungeon's prize; floor 7.2 and Q-P6-07-1). Source: dungeons s with at least one `dungeon_prize` row, not pointed at by any earlier hook. Prize p: the row of s with the largest `worth`, ties smallest id. Giver: fallback always. Target (9, s). Place s. Event p.`source_event`. Params: prize p. Rank: p.`worth` descending, then s.

## 7. Caps and the floor

### 7.1 Caps

After duplicates (5.6), each template's candidates are sorted by its rank, then (target_type, target_id, giver_type, giver_id), and the first `cap` are kept; the rest are counted in `hooks.capped`. Caps are data (8.1); no cap on the total (Q-P6-00-5). T23 is computed last, after every other template has its rows.

### 7.2 The floor (X9; Paul's "no boring worlds")

When `floor` is 1 and the world has n < `floor_hooks` rows after 7.1:

1. **Step 1:** T23 candidates not yet rows (by T23's rank, recomputing "not pointed at" after each added row), each added with `floor` 1, until n = `floor_hooks`.
2. **Step 2:** chronicle rows of `state` 1 that are not yet a hook's target, by (`events` descending, id), each added as a T22 row (giver as T22) with `floor` 1, until n = `floor_hooks`.
3. Any shortfall is written to `hooks.floor_short`; floor rows to `hooks.floor_added`. Floor rows ignore caps.

A default world holds dungeons with prizes (P6-04a: median 62% of about 30 dungeons have content) and realms with annals, so with shipped tuning every world with a history is expected to reach `floor_hooks` (10); validation confirms on 200 worlds (HK2), and a world with too few candidates in all is reported by seed (as P6-06 4.5).

## 8. Data and tuning

### 8.1 Data kind `quest_hook` (`game/data/quest_hooks/<key>.toml`)

One file per template; the definition id is the template key. Registered in `src/data/kinds_hooks.cpp`, required in every data root that has the kind `derive` (the test roots `geo`, `geo-small`, `routes`, `sites`, `marks`, `prizes`, `spellbooks` get copies; the fixture root `worldgen/tests/data/hooks` its own). Enters `content_hash`.

| Field | Type | Meaning |
| --- | --- | --- |
| `number` | int(1, 64) | the template id; must equal the compiled number (6.1) |
| `title` | string, 1 to 48 bytes, printable ASCII | the viewer's heading ("A relic lost") |
| `form` | one of `recover`, `clear`, `find`, `deliver` | the runtime's quest form (design 9) |
| `cap` | int(0, 1000) | 7.1; 0: no regular rows (T23 still serves the floor) |

Checks (loader messages as P6-04 10, `quest_hook <id>: ...`): an id not in the compiled catalogue (`unknown template`), a compiled template without a file (`template <key> has no data`), a `number` that differs, a duplicate `number`, a bad `form`, a title out of range. Data cannot add a template: a rule is code.

### 8.2 Tuning `derive.hooks` (fixed id `hooks`, `game/data/derive/hooks.toml`)

Required where the kind `derive` is; every field is a meta key `hooks.<field>` and the reader takes the tuning from meta (P6-04a L-P9). `HooksTuning{}` equals the shipped file. An absent optional field gives the shipped value.

| Field | Type | Shipped | Meaning |
| --- | --- | --- | --- |
| `annals` | int(0, 1) | 1 | chronicle kind 1 |
| `annals_min_years` | int(0, 12000) | 100 | 4.1 |
| `rolls` | int(0, 1) | 1 | chronicle kind 2 |
| `roll_min_battles` | int(1, 1000) | 1 | 4.1 |
| `plunder` | int(0, 1) | 1 | S1, F1 in 4.2 |
| `near_cells` | int(1, 1024) | 128 | T16 (2 km at 16 m a cell) |
| `floor` | int(0, 1) | 1 | 7.2 |
| `floor_hooks` | int(0, 1000) | 10 | 7.2 (X9) |

Eight fields in this order (`hooks_fields()`).

## 9. Schema 28

### 9.1 DDL (hard rule 7; proposals entry 23.2)

Every table of schema 27 unchanged. Five tables, created last, after `spellbook` (54 statements):

```sql
CREATE TABLE quest_template (id INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, title TEXT NOT NULL, form TEXT NOT NULL, class INTEGER NOT NULL, target_type INTEGER NOT NULL, cap INTEGER NOT NULL) STRICT
CREATE TABLE quest_template_param (template INTEGER NOT NULL, seq INTEGER NOT NULL, key TEXT NOT NULL, type INTEGER NOT NULL, PRIMARY KEY (template, seq)) STRICT, WITHOUT ROWID
CREATE TABLE chronicle (id INTEGER PRIMARY KEY, kind INTEGER NOT NULL, subject_type INTEGER NOT NULL, subject INTEGER NOT NULL, from_year INTEGER NOT NULL, to_year INTEGER NOT NULL, events INTEGER NOT NULL, state INTEGER NOT NULL, site INTEGER NOT NULL, settlement INTEGER NOT NULL, from_site INTEGER NOT NULL, event INTEGER NOT NULL) STRICT
CREATE TABLE quest_hook (id INTEGER PRIMARY KEY, template INTEGER NOT NULL, giver_type INTEGER NOT NULL, giver_id INTEGER NOT NULL, target_type INTEGER NOT NULL, target_id INTEGER NOT NULL, site INTEGER NOT NULL, settlement INTEGER NOT NULL, region INTEGER NOT NULL, x INTEGER NOT NULL, y INTEGER NOT NULL, year INTEGER NOT NULL, event INTEGER NOT NULL, fallback INTEGER NOT NULL, floor INTEGER NOT NULL) STRICT
CREATE TABLE quest_hook_param (hook INTEGER NOT NULL, seq INTEGER NOT NULL, value INTEGER NOT NULL, PRIMARY KEY (hook, seq)) STRICT, WITHOUT ROWID
```

Design 6's `quest_hook (id, template, giver_id, target_type, target_id, params)` with `giver_type` added (the giver is any of four types), `params` as child rows, and the place, year and event stored so the runtime replays nothing. The empty world grows by six pages (five roots and `sqlite_autoindex_quest_template_1`), to 69 pages (validation confirms). `SCHEMA_VERSION`, `PRAGMA user_version`, `meta.schema_version` 28; readers refuse 27.

### 9.2 Rows and codes

- `quest_template`: one row per compiled template, ascending id 1 to 23, written whenever the stage runs (also with `cap` 0); `class` 1 ready, 2 tension, 3 prize talk; `target_type` as 6.1 (0 varies); `form`, `title`, `cap` from data. `quest_template_param`: one row per (template, seq) of 6.1.
- `chronicle`: 4.3; `kind` 1, 2; `subject_type` 3 or 7; `state` 1 to 4; `site` 0 for state 3 and 4; `from_site` ≠ 0 exactly for state 3 (the ruin site of the sacked capital or the plundered seat; 0 when the sacked capital has no ruin site) and 4 (the last seat).
- `quest_hook`: ascending (`template`, `target_type`, `target_id`, `giver_type`, `giver_id`), ids from 1, contiguous; unique on those five; `fallback`, `floor` 0 or 1. `quest_hook_param`: every seq of the template, ascending (hook, seq).

### 9.3 Meta keys

In key (byte) order, each required in a world that ran the stage: `chronicles.no_place`, `chronicles.survived`, the eight `hooks.<field>` of 8.2, `hooks.capped`, `hooks.fallback` (rows with `fallback` 1), `hooks.floor_added`, `hooks.floor_short`, `hooks.skipped`. Counts 0 to `INT64_MAX`.

### 9.4 `hash --detail` lines that move

`file`, `schema`, `table meta`, and five new lines `table quest_template`, `table quest_template_param`, `table chronicle`, `table quest_hook`, `table quest_hook_param`. Every other line is identical to 0.50.0 (identity golden 18.4).

## 10. `places.hpp` (P6-06 audit A5)

### 10.1 Preconditions

`PlaceWorld` spans must be in key order (ascending id; participants ascending (event, seq)); lookups are binary searches. New: `void check_place_world(const PlaceWorld& w)`: an O(n) pass, run in every build by every caller before the first lookup (the stages `spellbooks` and `hooks`, and their readers), throwing `FatalError` `places: <table> rows are not in key order` (table names `settlement`, `civilization`, `event`, `event_participant`, `site`, `derived_site`). The header comment states the precondition. No world byte depends on it.

### 10.2 The settlement form

`std::int64_t ruin_site_of(const PlaceWorld&, std::int64_t settlement)`: the smallest `derived_site` id of kind 15 (ruin) with that `settlement`; 0 none.

`PlaceFate settlement_fate(const PlaceWorld& w, std::int64_t u, std::int64_t event, const FateOptions& o)` (`o.keeper_ended` ignored). u not a settlement: `FatalError` `places: settlement u<id> does not exist`. The first that applies (`rule`):

| # | Condition | Result: `state`, `site`, `settlement`, `from_site`, event |
| --- | --- | --- |
| S1 | `o.plunder`, `plunder_target(u)` = capital C | 3, 0, C, `ruin_site_of(u)`, the sack |
| S2 | `o.plunder`, `plunder_target(u)` = lost | `lost` true; the other fields as S4 |
| S3 | u stands | 1, 0, u, 0, `event` |
| S4 | otherwise | 2, `ruin_site_of(u)`, u, 0, u.`ruin_event` (when 0, `event`) |

`place_fate` (site form) is unchanged.

### 10.3 Error prefixes

A `FatalError` from `places.hpp` reaching a reader is returned with the reader's table prefix: `chronicle: places: …` from the chronicle checks, `quest_hook: places: …` from the hook checks (as `spellbook_tables_problem`).

## 11. Public API

`worldgen/derive/hooks.hpp`: constants `CHRONICLE_ANNALS` 1, `CHRONICLE_ROLL` 2, `CHRONICLE_KEPT` 1 … `CHRONICLE_CARRIED` 4, `HOOK_TYPE_ROAD` 11, `HOOK_TYPE_CHRONICLE` 12, `PARAM_TYPE_EVENT` 20, `PARAM_TYPE_PRIZE` 21; `HookTemplate {number, key, cls, target_type, params}` and `hook_templates()` (the compiled catalogue, ascending number); `HooksTuning`, `hooks_fields()`, `hooks_tuning_from`; `HooksMeta`, `hooks_meta_keys()`, `hooks_meta_from(meta)`; `HooksInput` (spans of 3, the template data, E); `derive_chronicles(input, t)` → `ChroniclesResult{rows, no_place, survived}`; `derive_hooks(input, chronicles, t)` → `HooksResult{rows, params, capped, fallback, floor_added, floor_short, skipped}`; `hook_tables_problem(...)` and `chronicle_tables_problem(...)`. In `db`: `QuestTemplateRow`, `QuestTemplateParamRow`, `ChronicleRow`, `QuestHookRow`, `QuestHookParamRow`, their `StageWriter::write_*` and `read_*` functions.

`worldgen/inspect/hook_index.hpp`:

```cpp
struct ChronicleEntry { std::int64_t id; int kind, subject_type; std::int64_t subject, from_year, to_year, events;
                        int state; std::int64_t site, settlement, from_site, event; };
struct HookParam { std::string key; int type; std::int64_t value; };
struct HookEntry { std::int64_t id; int templ; int giver_type; std::int64_t giver_id; int target_type;
                   std::int64_t target_id, site, settlement, region, x, y, year, event; bool fallback, floor;
                   std::vector<HookParam> params; };
struct TemplateEntry { int id; std::string key, title, form; int cls, target_type, cap; };
class ChronicleIndex {
public:
    static db::Result<ChronicleIndex> load(const db::WorldReader&, const history::LoadedHistory*, const SiteIndex*);
    static ChronicleIndex from_rows(std::vector<ChronicleEntry>);           // test seam; ran() true
    const std::vector<ChronicleEntry>& rows() const;                         // ascending id
    const ChronicleEntry* of_subject(int kind, std::int64_t subject) const;
    std::vector<const ChronicleEntry*> at_site(std::int64_t site) const;     // ascending id
    std::vector<const ChronicleEntry*> at_settlement(std::int64_t s) const;  // site 0 rows, ascending id
    bool ran() const;
};
class HookIndex {
public:
    // Runs ChronicleIndex::load first and returns its first error, then H0 to H9.
    static db::Result<HookIndex> load(const db::WorldReader&, const history::LoadedHistory*, const SiteIndex*,
                                      const RoadIndex*);
    static HookIndex from_rows(std::vector<TemplateEntry>, std::vector<HookEntry>, ChronicleIndex);
    const std::vector<TemplateEntry>& templates() const;                     // ascending id
    const std::vector<HookEntry>& rows() const;                              // ascending id
    std::vector<const HookEntry*> of_template(int templ) const;              // ascending id
    std::vector<const HookEntry*> of_entity(int type, std::int64_t id) const; // as giver, target or typed param; ascending id
    std::vector<const HookEntry*> at_site(std::int64_t site) const;          // points at (2), ascending id
    const ChronicleIndex& chronicles() const;
    bool ran() const;
};
std::string_view chronicle_kind_word(int kind);   // "", "annals", "roll of battles"
std::string_view chronicle_state_word(int state); // "", "kept", "left", "plundered", "carried"
std::string_view hook_class_word(int cls);        // "", "ready", "tension", "prize talk"
db::Result<std::string> quest_hooks_section(const db::WorldReader&);  // 13
```

Sorted vectors with binary search; no unordered container. `SiteIndex`, `RoadIndex` may be null only when `quest_hook` is empty.

## 12. Reader checks

One reader path: `HookIndex::load` (the report and viewer load through it); the history readers run none. Order: C0 to C6, then H0 to H9. A failing check returns `corrupt_layer` (`meta_value_invalid` for C1/H1). The reader recomputes chronicles and hooks with the tuning from meta and the template rows from `quest_template` (title, form, cap) and compares (C5, H8).

| # | Check | Message |
| --- | --- | --- |
| C0 | no `chronicle` row in a world without the stage | `chronicle: rows in a world without hooks` |
| C1 | `chronicles.*` and `hooks.<field>` meta keys present, canonical, in range | `meta: <key> is missing or not valid` |
| C2 | ids contiguous from 1, ascending (kind, subject), unique | `chronicle: k<id> is out of place` |
| C3 | kind 1 or 2 with its subject type; subject, site, settlement, from_site, event resolve (0 allowed as 9.2); state 1 to 4 | `chronicle: k<id> names a missing <column>` |
| C4 | 9.2's state rules (state 3 ⇒ site 0; state 4 ⇒ kind 2 and site 0) | `chronicle: k<id> has state <s>` |
| C5 | rows equal the recomputation (4), by (kind, subject) | `chronicle: rows disagree at <kind>/<subject>` |
| C6 | `chronicles.no_place`, `chronicles.survived` equal the recomputation | `meta: chronicles.<key> is <v> and does not fit the chronicles` |
| H0 | no `quest_hook`, `quest_hook_param`, `quest_template` or `quest_template_param` row in a world without the stage | `quest_hook: rows in a world without hooks` |
| H1 | the five count keys of 9.3 present and canonical | as C1 |
| H2 | `quest_template` rows are 1 to 23 with the compiled keys, class and target type; `form` one of four, `title` 1 to 48 ASCII bytes, `cap` 0 to 1000; `quest_template_param` equals 6.1 | `quest_template: t<id> does not match the catalogue` |
| H3 | hook ids contiguous, order and uniqueness of 9.2; params one per seq of its template | `quest_hook: h<id> is out of place` |
| H4 | template, giver, target, site, settlement, region, event and each typed parameter resolve to a row of their type (types 11, 12, 20, 21 included); `x`, `y` and `region` are the place's cell; `year` = event's year; giver type 3, 4, 6 or 7 | `quest_hook: h<id> names a missing <column>` |
| H5 | the giver is live, standing, not ended or alive at E (by type) | `quest_hook: h<id> has a giver gone at E` |
| H6 | the template's condition at E holds for the row (6.2), tested alone before H8 so the first error names the row | `quest_hook: h<id> does not hold at E` |
| H7 | rows with `floor` 1 only when `floor` is 1 and n_regular < `floor_hooks` | `quest_hook: h<id> is a floor row it should not be` |
| H8 | rows and params equal the recomputation (6, 7), by sort key | `quest_hook: rows disagree at t<template>` |
| H9 | the five counts equal the recomputation | `meta: hooks.<key> is <v> and does not fit the hooks` |

## 13. World report v10

Header `REPORT_HEADER_V10`. Two blocks after `[spellbooks]`, only when the stage ran:

```
[chronicles]
chronicles = <rows>
by_kind = <annals>/<rolls>
by_state = <1>/<2>/<3>/<4>
in_dungeons = <rows whose site has a dungeon row>
survived = <chronicles.survived>
[quest_hooks]
templates = <quest_template rows>
hooks = <rows>
by_template = <n1>/<n2>/.../<n23>
by_class = <ready>/<tension>/<prize talk>
givers = <realm>/<settlement>/<faction>/<figure>
fallback = <hooks.fallback>
capped = <hooks.capped>
floor_added = <hooks.floor_added>
floor_short = <hooks.floor_short>
dungeons_hooked = <distinct dungeons pointed at (2)>
prize_dungeons = <dungeons with a dungeon_prize row>
prize_dungeons_unhooked = <of those, not pointed at>
findables = <F (16.3)>
findables_hooked = <of F, those at a dungeon pointed at>
```

## 14. Viewer (viewer engineer; everything under `gdext/`, no library code)

- **Reading**: `HistoryState` loads `HookIndex::load(reader, history, sites, roads)` after the spellbooks; a failure leaves the rest loaded.
- **Hooks tab** in the right pane (beside Browser, Legend, Gods, Factions…): hooks grouped by template in template order under its `title`, one line each: `<giver> -> <target> at <place> (<year>)`, the three names as links (giver and target select their entity; place is a cell link), then ` [floor]` for floor rows. Key H opens it.
- **Faction entries** (carried item 26, the cheap part): a guild's, order's or cult's entry (`get_faction_block`) ends with `hooks:` and one line per hook in `of_entity(7, id)`, same form.
- **Hover**: any site or settlement that a hook points at (2) or is a hook's place appends `; hooks: <title>[, <title>]` (at most three, then ` and <k> more`), from E only (hooks are the present). Chronicles: a settlement's or site's hover appends `; chronicles: <subject name> <kind word> (<state word>)`, same limits.
- **Browser**: a civilization's entry gains `annals: <place> (<x>, <y>), <state word>` (cell link); an order's entry `roll of battles: <n> battles, <place>, <state word>`.
- **Headless checks** (`viewer_check_hooks.cpp`; option `--expect-hook <key>`, repeatable): **Q0** the Hooks tab lists exactly `rows()`, grouped and ordered as above, every link resolving; **Q1** the first faction with a hook: its entry ends with its hooks lines; **Q2** the first hook place that is a site with a glyph at E: its hover holds `; hooks:` with the title; **Q3** the first chronicle of state 2 at a site with a glyph, and the first annals of state 1: their hovers and civilization lines; **Q4** each `--expect-hook` key has a row.
- **Check worlds** unchanged (seed 90, 272, 161, 39 at 512) unless a witness is missing; scan witnesses `hook_<key>` for every template and `chronicle_left`, `chronicle_plundered`, `chronicle_carried`. Each check world passes `--expect-hook` for the templates it holds.
- 3D track: told that `HookIndex` exists; nothing to draw.

## 15. Invariants (every seed)

1. **Identity** (hard): every table of 0.50.0 except `meta` byte-identical; both history reports identical but for `generator_version`; the blocks `[routes]` to `[spellbooks]` identical.
2. **Real and true** (hard, X9): C3, C4, H4 to H6 hold.
3. **Floor** (hard with shipped tuning): every world with a history has at least `floor_hooks` hooks unless `hooks.floor_short` > 0, and `floor_short` > 0 only when no candidate of 7.2 remains.
4. **Chronicles**: one annals per realm meeting 4.1, never lost; one roll per order meeting 4.1 with L ≠ 0.
5. **Ranges and order** of 9.2; caps of 7.1 respected by regular rows.
6. **Determinism**: two runs identical; earlier stages' thread count changes nothing.

## 16. Targets

1024 defaults, A seeds 0 to 99, B 100 to 199; 2048 seeds 0 to 9 reported. Measured by the reference's `census` in validation. "Expected" figures are the writer's estimates, not bounds.

### 16.1 Hooks and chronicles

| # | Target | Bound |
| --- | --- | --- |
| HK1 | hooks per world | min ≥ 10 in every default world (hard, X9); median reported (expected 60 to 150) |
| HK2 | floor | applied in at most 5% of default worlds; `floor_short` 0 in every default world |
| HK3 | template coverage | each ready template (class 1) in at least one of 200 worlds where its source exists (X9); per template, the share of worlds reported |
| HK4 | variety | at least 90% of worlds hold hooks of 6 or more templates; poorest world's template count reported |
| HK5 | fallback givers | at most 35% of hooks pooled |
| HK6 | caps | `hooks.capped` reported per template; a template capped in more than 50% of worlds is a note for the lead |
| HK7 | tensions | T16 in at least 80% of worlds; T18 or T19 in at least 50% |
| CH1 | annals | every realm meeting 4.1 has one (hard); at least one in state 2 or 3 in 80% of worlds |
| CH2 | rolls | in at least 60% of worlds |
| CH3 | a chronicle in a dungeon | at least 40% of worlds |

### 16.2 The poorest world

Reported by seed for A and B: fewest hooks, fewest templates, fewest distinct dungeons hooked. The floor guarantees 10 hooks; nothing guarantees template variety (history decides), so HK4's poorest world is the number Paul reads.

### 16.3 Measurements for Q-P6-04a-7 (reported, no bound)

Per world, and as median, minimum and the count of worlds at 0:

- **Q1** distinct dungeons pointed at by a hook (`dungeons_hooked`).
- **Q2** dungeons holding a `dungeon_prize` row that no hook points at (`prize_dungeons_unhooked`), and the same restricted to prize kinds 1 and 3.
- **Q3** findables F = artifact prizes (kind 1) + item prizes (kind 3) + `spellbook` rows whose site has a `dungeon` row + chronicles of state 2 whose site has a `dungeon` row. Worlds with F ≤ 3 (the critic's measure, extended) beside worlds with kinds 1 and 3 ≤ 3 (P6-04a's measure: 93 of 200), and worlds whose hooked findables are ≤ 3.
- **Q4** the undead share of den tenants and of carried relics among hooked dungeons (to see whether hooks steer the player past the undead).

### 16.4 Size and time

`generate` +0.3 s processor time at 1024, +1.2 s at 2048; a 1024 world grows by at most 16 KB median.

## 17. Determinism

- **No draw.** Every row follows from stored rows; stream 166 stays free. Variety comes from history.
- Integer arithmetic only: d² in int64 (map ≤ 2048, so ≤ 2³³), the project's `isqrt`, counts. No floating point.
- Every scan is in ascending id of a table in key order; every choice ends in an id (5.6, 7.1, 7.2, and each "smallest", "latest" and "nearest" in 6.2). Ordered containers and sorted vectors only; no pointer values.
- Relation rows are read in table order; "in force at E" is `until` NULL.
- E from two sources as P6-06 15; both equal.
- The template data enters `content_hash`; the reader reads titles, forms and caps from `quest_template`, not from data.

## 18. Tests, reference and golden values

### 18.1 Tests (test writer, from this spec alone)

1. Data (`derive_hooks_p607_test.cpp`): the 23 files and the compiled catalogue; each data check of 8.1 with its message; the tuning fields, bounds and defaults; `HooksTuning{}` equals the shipped file.
2. Rules (`derive_hooks_p607_unit_test.cpp`): hand grids `worldgen/tests/data/hooks/grids.txt`, for each template at least one case true and one false per condition of 6.2 (giver live and fallback, N excluding the target settlement, duplicates keeping the largest event, caps and rank ties, T11 each deed and a missing deed event, T18 each disqualifier, T16 at exactly `near_cells`, T20 a dead monster); chronicles R1 to R3 and S1 to S4 (a sacked capital whose sacker's capital fell, a conquered standing capital, an order in exile whose host has no capital); the floor steps 1 and 2 and a shortfall; `settlement_fate`, `ruin_site_of`, `check_place_world` (each table out of order).
3. Reader: C0 to C6 and H0 to H9 on corrupt copies with exact first errors (C0 and H0 on a `--until spellbooks` world); schema 28, a schema-27 copy refused; meta keys in key order.
4. Report v10 blocks; `HookIndex`, `ChronicleIndex` accessors, words, `from_rows`.
5. Property A (`derive_hooks_p607_property_a_test.cpp`): invariants 1 to 5 on shipped seeds 0 to 9 at 512; invariant 6.
6. Property B (`..._property_b_test.cpp`): invariants on `hooks-small` seeds 0 to 9 at 512 (`floor_hooks` 200, so the floor's both steps and a shortfall run); each switch at 0 removes its rows.
7. Slow suite `hooks-slow`: world cases and identity of shipped 0 and 1 at 1024; invariants on shipped 3 at 2048.
8. CLI (`cli_hooks_test.cpp`): the five tables in `hash --detail`, report v10, `--until spellbooks`.

Adapter `worldgen/tests/derive/p6_07_api.hpp` with `p6_07_api_impl.hpp` (the only file calling the new API), checks `p6_07_checks.hpp`.

### 18.2 Reference

`worldgen/tests/reference/p6_07_hooks_reference.py`: recomputes from a world file, without the C++, the chronicles, the hooks with params, the meta keys and both report blocks, and runs C0 to C6 and H0 to H9 with exact messages; the census of 16 (including Q1 to Q4). Commands `golden [--check]`, `identity`, `check-world <db> [--tuning shipped|DIR] [--cli PATH]`, `dump <db>`, `census`, `selfcheck`, `inputs`. Where two readings are possible it takes the most literal (P6-04a L-P5). `p3_data_reference.py` learns the kind `quest_hook` and the id `hooks`.

### 18.3 Fixtures

`hooks-small`: the `spellbooks-small` world at 512 with `worldgen/tests/data/hooks/` (all switches 1, `floor_hooks` 200, caps 2 on T16 and T18 so caps bite). Grids as 18.1 item 2.

### 18.4 Golden files

- **New** `worldgen/tests/golden/p6-07-hooks.txt` (catalogue, codes, fields, meta keys, grid results, reader corruptions on `hooks-small` 1, world cases `hooks-small` 0 to 4 at 512 and shipped 0 and 1 at 1024: row counts, the five table hashes, both blocks, meta lines).
- **New** identity golden `worldgen/tests/golden/p6-07-identity.txt`, recorded from 0.50.0 (shipped 0 and 1 at 1024, `roads-sea` 8 at 512): every `hash --detail` line but those of 9.4, both history report hashes, and the hashes of the blocks `[routes]` to `[spellbooks]`.
- **Moved** by L-M1 (version constants and the new tables' lines only): the files P6-06 16.4 lists, and the pinned hashes of `db_determinism_test.cpp` and `stages_pipeline_test.cpp`.
- **Hash cases**: validation lists which of the twenty-two cases hold each template; a case `p6-hooks-1024` is added only if a ready template present in at least 10% of default worlds appears in none.

### 18.5 CTest entries

`worldgen-tests-hooks`, `-hooks-unit`, `-hooks-golden`, `-hooks-property-a`, `-hooks-property-b`, `worldgen-tests-slow-hooks`, `worldgen-cli-tests-hooks`; none in an existing entry. Split a property file before it passes 300 s on `linux-gcc-release` (P6-06 23 item 4).

## 19. Cost and size

A default 1024 world: about 20 to 40 chronicles and 60 to 150 hooks with 2 to 4 params each, under 16 KB. Every rule is linear in its source table with binary-search lookups; T16 is O(monsters × settlements) (under 10⁴ per world at 1024); T18's "cited by a 21 or 41" uses one pass over `event_cause`. Expected under 0.3 s at 1024.

## 20. Work split

1. **Generator engineer**: 3 to 13 (stage, data kind and files, tuning, `places.hpp` additions and A5, schema, reader, report, `StageContext` accessors).
2. **Test writer**, separately: 18.
3. **Determinism auditor**: the usual review, with 10 and 17.
4. **Viewer engineer**: 14, after 1 merges into the branch.
5. **Validation**: the gate of `CLAUDE.md`, 16 including the Q-P6-04a-7 measurements, the hash cases of 18.4.
6. **World critic**: reads the Hooks tab and the report on sixteen worlds: does each hook name a fair quest that the record supports; do any read the same over and over; which matter is missing.

## 21. Carried items

| # (P6-00 4) | Item | Here |
| --- | --- | --- |
| 23 | a vassal's grievance and an heir's claim as hooks | T19, T17; new vassal paths stay deferred |
| 26 | no public `guild_block`; Hooks tab lists hooks by faction | `faction_block` is public (FA-04 14.3); the faction entry lists its hooks (14). The reference dump of a guild's browser block is **not** taken: it would need the history report's block text in Python; deferred to P6-10 |
| 43 | cast-out and lost artifacts at a definite cell | T1 (the prize site from P6-04a, else the holding's cell); buried ones T6 |
| 44 | a guild driven out; the faithful of an uncovered cult; bandit bands; an order's victories near its seat | T15; T10 and T9; bandit bands only as T5's outlaws (runtime); the roll of battles (4) |

## 22. For the runtime

The game reads `HookIndex` (or the tables): for a giver (a realm, town, guild, order, cult or person), its hooks; for each, the template's key, form and class, the target, the place (cell, site, settlement) and the parameters, all ids of the world file. It picks the person who speaks (for a realm, its ruler or a court figure; for a settlement, a townsperson; for a faction, a member), words the quest, and checks the save file for a matter the player has already settled. Chronicles: `ChronicleIndex` gives each annals or roll its place and state; its text is rendered from the events in its span (design 5 Lore). Nothing needs replaying.

## 23. Readings for proposals

### 23.1 Readings

- **H-R1** Hooks are only facts at E: every template's condition is a state of stored rows at E, and its event is a stored event. No hook invents a person, place or event.
- **H-R2** A giver whose natural party is gone falls back to the nearest standing town to the hook's place (the runtime picks someone there).
- **H-R3** Hook targets and parameters use history's entity codes plus 11 road and 12 chronicle; parameters add 20 event and 21 prize.
- **H-R4** A court under a corrupting relic means a relic the realm keeps that has corrupted one of its rulers while kept; corruption through a faith's enshrined relic is left out (7 such rulers in 200 worlds).
- **H-R5** A dark blade's grave has no natural giver; the nearest town gives it.
- **H-R6** History keeps open claims only in memory. A claim that was never cited by a declaration or a dropping, between two live realms not allied since and not bound as vassal and overlord, whose region the holder still holds, is "a claim never pressed".
- **H-R7** A lair near a village is a living monster's open lair within `near_cells` (2 km) of a standing settlement, which gives the hook.
- **H-R8** A lost expedition is a hero (or champion) slain by a monster that still lives in its lair; the hook points at the lair.
- **H-R9** Design 5's "road given up" is a ready hook (T21), though the brief's list did not name it.
- **H-R10** No draw: the stage needs no choice that the record does not settle.
- **CH-R1** Two kinds of chronicle: a realm's annals (one per realm that stood at least 100 years, at its last capital) and an order's roll (one per order that fought). The record carries no other body of deeds kept at one place.
- **CH-R2** Annals are never lost: plundered to a standing sacker's capital, else they survive in the ruins. A roll goes with an order into exile, to its host's capital.

### 23.2 Proposals entry ("Schema 28: quest hooks and placed chronicles (P6-07)", filed by the lead)

Schema 28 adds tables `quest_template` and `quest_template_param` (an echo of the data kind `quest_hook` and the compiled parameter lists), `quest_hook` (template, giver type and id, target type and id, the place as site, settlement, region and cell, the year and event, fallback and floor flags) with `quest_hook_param` (integer values by seq), and `chronicle` (kind, subject, span, event count, state and place), derived after history by the stage `hooks`. Twenty-three templates: fifteen ready hooks and the road given up and the chronicle sought from design 5, five unresolved tensions, and talk of a prize, used by the floor of ten hooks per world. Hook codes add 11 road and 12 chronicle to the entity types. No history byte changes; no draw. World report v10.

## 24. Questions for Paul

Also to `docs/questions-for-paul.md`. The build follows each recommendation meanwhile.

**Q-P6-07-1. Talk of a prize in every world, or only to make up the floor?** A hook "talk of a prize" sends the player to a dungeon whose prize no other hook names. As written it is used only when a world would have fewer than ten hooks, so that the measurements for Q-P6-04a-7 still show which prized dungeons nothing leads to. Making it a regular hook (a cap of about 8 per world) would lead the player to the best of those dungeons in every world. **Recommendation:** floor only now; decide together with Q-P6-04a-7 when the numbers of 16.3 are in (it is one data value).

**Q-P6-07-2. Annals for which realms?** As written, every realm that stood at least 100 years has annals at its last capital (about 20 to 40 per world; many lie in ruins). The alternative is only great realms (those that held a city or lasted 500 years), so annals are rarer and each matters more. **Recommendation:** every realm of 100 years; the runtime can make small annals thin.

## 25. Notes for the lead

1. **Q-P6-04a-7.** Bring it back with 16.3: Q1 (dungeons hooked), Q2 (prized dungeons no hook leads to), Q3 (thin worlds by the extended count F). Expected reading: hooks reach many dungeons, but thin worlds stay thin, since chronicles and books add few findables to dungeons. The cheapest lift, one follow-up stage on P6-04a with no history change: raise the P6-04a floor from one item to a per-world minimum of findables (say 4), laying the extra items first in dungeons a hook points at (lairs and mines that are now empty), and set T23's cap to about 8 (Q-P6-07-1). A second, also cheap: spread den tenants by taking the region's beasts before the dead for relics that are not evil (the undead hold 74 of 109 dens).
2. A5 is settled by 10: the precondition check, the settlement form and the error prefixes.
3. `StageContext` gains three accessors (3); check that `CommittedRows` stays the one copy of each.
4. T18 rests on reading H-R6; if the audit finds a silent claim-clearing rule besides alliance forgiveness, add it to the condition and the reference together.
5. P6-07a: its spec places its stage; if it runs before `hooks`, the identity golden here includes its layer.
6. The design table of section 6 lists `quest_hook (id, template, giver_id, target_type, target_id, params)`; the next digest brings `giver_type`, the place columns, the child tables and `chronicle`, with schema versions 23 to 28.
7. After merge, `schema.md` gains version 28's row and the five tables.
