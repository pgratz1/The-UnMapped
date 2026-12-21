# P6-07 Quest hooks and placed chronicles

Status: **r3, 2026-12-17, as built.** Generator **0.51.0**, schema **28**, world report **v10**, history report v23 unchanged, **no history byte changes**, **no new stream** (165 streams; 166 stays free), no event kind, site kind or glyph. Lead rulings L-H1 to L-H10 (26.1); the engineer's and the test writer's accepted readings are written into their rules and listed in 26.2; measured targets in 16; open items in 27. r2 was approved by the lead on 2026-12-16. Baseline: P6-06a (generator 0.50.0, schema 27, world report v9, 49 DDL statements, an empty world 63 pages, twelve stages ending with `spellbooks`).

**As-built note (P6-08a, generator 0.57.0, 2026-12-21).** P6-08a adds template **T26 `creature_sought`** (class R, form `find`, target entity type **13** creature place, shipped cap 2, data file `game/data/quest_hooks/creature_sought.toml`): one hook per friendly creature place, computed after the floor of 7.2 and outside its counts, its rows sorting after every T1 to T25 row. The `hooks` stage now runs **last** in the pipeline, after `moods` and `creatures` (`… spellbooks, rock, plans, moods, creatures, hooks`), so `--until rock` and `--until plans` write no hook rows. Reader checks H2 (26 templates), H4 (type 13), H6 and H8 and the report's `templates` and `by_template` lines are amended there. The rows, rules and caps of T1 to T25 are unchanged. At P6-08a r4 (Paul's P-4, lead rulings L-18 and L-20) every T26 row after the first takes as giver the nearest standing town other than the first row's giver (the first row is the first candidate with a giver, before the cap), keeping that town when only one stands. The rule is in `docs/specs/p6-08a-creatures-of-place.md` r4, 12a.

Read: P6-00 r2 (row P6-07 of 3.1, items 23, 26, 43, 44 of 4, 5, 6, 8 X9, Q-P6-00-5); design 5 ("From history to play": Quest hooks, Lore, What a dungeon holds, The restless dead, Lost relics), 6 ("How derivation reads the schema"), 9 (Quests, Guilds, Knightly orders and faiths, Rulers, "Quests that history sets up"); proposals "Placed chronicles in P6-07", "The digest of 2026-12-13 applied", "Both digests applied", Q-FA-02-3, Q-FA-03-5, the P5-11 and P5-11a notes on Forsworn heroes and cast-out relics; questions Q-P6-00-5, Q-P6-04a-7, Q-P6-07-A, Q-FA-03-5, Q-FA-04-2, Q-FA-00-5, Q-DOC-5; P6-06 r2 (2, 4, 8, 9) and its audit A5; P6-04 r4 (8.2, 8.2a, 8.3), P6-04a r2 (8.4); P6-06a 19; FA-02 (`hidden_in`, refuges), FA-03 (2: sides), FA-04 (1, 6.4); `schema.md` section 6 (event catalogue); `worldgen/include/worldgen/{db,derive,inspect,stages}/`; the lead's census of r1 on 200 default worlds (`lead-rulings-r2.md`, 2026-12-16).

## 0. Contents

1 purpose and scope; 2 terms; 3 place in the pipeline; 4 chronicles; 5 hook rules common to all templates; 6 the templates (6.3 history's claims); 7 caps and the floor; 8 data and tuning; 9 schema 28; 10 `places.hpp` (audit A5); 11 public API; 12 reader checks; 13 world report v10; 14 viewer; 15 invariants; 16 targets and the Q-P6-04a-7 measurements; 17 determinism; 18 tests, reference, goldens; 19 cost and size; 20 work split; 21 carried items; 22 for the runtime; 23 readings for proposals; 24 questions for Paul; 25 notes for the lead; 26 lead rulings and accepted readings (r3); 27 open after this stage (r3).

## 1. Purpose and scope

The stage **`hooks`** reads the frozen record and writes (a) **quest hooks**: one row per matter the end state leaves open, each naming a template from data, a giver, a target, a place and integer parameters, never text; and (b) **placed chronicles**: one row per great chronicle (a realm's annals, an order's roll of battles) with its subject, span, place and state. A hook may name a chronicle. Every id a hook or chronicle stores is real, and every state its template asserts holds at the end year E; a reader check proves both (exit check X9).

| Here | Not here | Where |
| --- | --- | --- |
| hooks from recorded facts at E | invented events, persons or places; quest text, steps, rewards | runtime, enrichment (design 9, 14) |
| the giver as an entity (realm, settlement, faction, living figure) | the person who speaks | runtime (Q-P6-00-5) |
| a Forsworn hero as a hook | the hero's outlaw band (its members, camp, size) | runtime: bandit bands exist only as a Forsworn hero's outlaws (item 44, interim) |
| a realm's annals, an order's roll | ordinary lore books, tales, songs, letters, inscriptions | runtime or enrichment after P6 (proposals 2026-12-15) |
| | guild, order, faith and ruler quest lines | enrichment (design 9) |
| | changes to dungeon prizes (Q-P6-04a-7) | measured here (16.3); decided 2026-12-16: stage P6-07b |

History is closed: no history byte, no row of `site`, `derived_site`, `site_layout`, `dungeon`, `event_site`, `dungeon_prize`, `land_mark`, `road` or `spellbook` changes (P6-00 5.2).

## 2. Terms

- E = `meta.history_end_year` (the stage reads `history_params().span`, the reader `HistoryTables::end_year`; they are equal by P3-04, the two-source note of P6-06 15).
- **Live** realm c: a `civilization` row with `ended_year` NULL. **Alive** figure f: `died` NULL. **Living** monster m: `died` NULL. A faction is **not ended** when `ended_year` is NULL. Settlement u **stands** and site s is **open** as P6-06 2 (`derive::settlement_stands`, `derive::site_open_at_end`).
- **Role lookups** use `derive::first_in_role` (by role key through the compiled catalogue): "x naming y as role" and "the first role of x" mean the first participant of x in that role (by seq). **Value lookups** take the `event_value` row of the key's `seq` found by key; a missing value row reads 0 (P6-02 L-R8).
- **Latest** event means the largest event id, also where a year order would agree; **smallest** row means the smallest id.
- A realm's **host**, **overlord**, `serves` or `sworn` row is the first row of that kind in table order that is in force at E.
- **Kinds by key.** Every event kind below is named by its key and found through the compiled catalogue; the numbers in brackets are for the reader only.
- **Cell** of a site: its (`region`, `x`, `y`); of a settlement: its (`region`, `x`, `y`); of a region R: (R, `seed_x`, `seed_y`).
- **d²**(p, q) = (p.x − q.x)² + (p.y − q.y)² in int64.
- **Nearest town** N(p, X): the standing settlement u ≠ X minimising (d²(u, p), u.id); 0 when none. X is the hook's target when that is a settlement, else 0.
- **Capital** cap(c) = `civilization.capital` when that settlement stands, else 0. The **seat cell** of a realm c: cap(c)'s cell, else the cell of region `home_region`.
- **Open holding** of artifact a: its `artifact_holding` row with `to_year` NULL. **Class** of a: `artifact_kind.class` of `a.kind` (1 arms, 2 armour, 3 regalia, 4 relic, 5 staff).
- **Dark** artifact: one with at least one event of kind `artifact_corrupted` (117) or `bearer_corrupted` (118) naming it as `artifact`. (Read from the record, not from the god's camp.)
- **Prize site** of artifact a: the `site` of the smallest-id `dungeon_prize` row of kind 1 with `ref` = a (P6-04a; `SiteIndex::dungeon_of_artifact`); 0 none.
- **Ruler at E** of c: the `a_id` of the `relation` row of kind `ruled` with `a_type` 6, `b_type` 3, `b_id` c, `until` NULL; 0 none.
- **In force at E** for a `relation` row: `until` NULL. **In force at event X**: `since_event` < X.id and (`until` NULL or `until_event` > X.id). Event ids ascend in the order history wrote them, so "after C" below means a larger event id, never a year test.
- **Order seats** of an order o (faction kind 3): the `site` rows of kind 9 whose `origin_event` is of kind `order_founded` (136) or `order_seat_lost` (138) and whose first `order` participant is o. **Last seat** L(o): the largest such id; 0 none. o's **open seat**: L(o) when it is open.
- **Guilds of learning** and **house** H(g): as P6-06 2 (faction kind 2 whose `subkind` is the `guild_kind` with `key` `college` or `coven`, found by key; H(g) the smallest open kind-8 site whose origin event is a 132 or 135 with first `guild` g).
- **Side** of a race r: 1 (bright) when `race.camp` is 0 or 1, 2 (dark) when 2 (FA-03 2). A guild kind's side is `guild_kind.side` (0 both, 1 bright, 2 dark).
- **Points at.** A hook points at site s when s is its `site`, or its target is (9, s), or a parameter of type 9 holds s, or its target is a chronicle (12, k) with `k.site` = s. A **dungeon** is a site with a `dungeon` row; a **prize dungeon** one with at least one `dungeon_prize` row.
- **Findable** prize: a `dungeon_prize` row of kind 1 (artifact) or 3 (lesser item).

## 3. Place in the pipeline

- Stage **`hooks`**, after `spellbooks`, the thirteenth stage; `STAGE_NAMES` and `implemented_stages()` gain it last; listed in `meta.stages`. `generate --until spellbooks` (or earlier) skips it and leaves all five of its tables empty (`quest_template` is written only when the stage runs). (P6-07a places its own stage in its spec.)
- Precondition as P6-06 L-B4: `hooks: input precondition: no region rows`.
- Code (as built): `worldgen/src/derive/hooks.cpp` (the shared lookups of 2, caps, T25, the floor, the order of 9.2, meta, the stage `run_hooks`), `hooks_templates.cpp` (the compiled catalogue of 6.1 and the rules T1 to T24), `chronicles.cpp` (4), `hooks_internal.hpp` (`HookFacts`, `Candidate`, `TemplateRun`, `HooksRun`), `hook_checks.cpp` (12); public `worldgen/derive/hooks.hpp`, `worldgen/stages/hooks.hpp` (`HOOKS_STAGE`, `run_hooks`); `places.hpp` additions (10); reader `worldgen/inspect/hook_index.hpp` (`src/inspect/hook_index.cpp`); report `src/inspect/hooks_report.cpp`; data kind in `src/data/kinds_hooks.cpp` (kind check `quest_hook_catalogue`, schema `derive_hooks_schema`). `worldgen-cli generate --until` names `spellbooks` and `hooks` in its help.
- Inputs, committed by the run (P6-04 S-R9): `region`, `race`, `god` (added in build: H4 resolves type 2 against it, so `HooksInput` carries `gods`), `civilization`, `settlement`, `figure`, `book`, `faction`, `guild_kind`, `monster`, `monster_kind`, `artifact`, `artifact_holding`, `site`, `derived_site`, `event`, `event_participant`, `event_value`, `event_cause`, `relation`, `region_control`, `road`, and new to `StageContext`/`CommittedRows`: **`artifact_kinds()`**, **`dungeons()`**, **`dungeon_prizes()`**, **`spellbooks()`** (filled from `write_artifact_kind`, `write_dungeon`, `write_dungeon_prize`, `write_spellbook`). Resting places from `stages::sites_input_from` and `derive::resting_places` (one copy of the rule, P6-06 audit A3). Data kind `quest_hook`, tuning `derive.hooks` (8).
- One thread; no draw. Order of work: chronicles (4); templates 1 to 24 in number order, each capped (7.1) as soon as its candidates are complete (T24 reads T6's rows); T25 and its cap; the floor (7.2); sort and write (9.2); meta (9.3).

## 4. Chronicles

### 4.1 Kinds

| `kind` | Subject | Exists when (all hold) | `from_year`, `to_year` | `events` |
| --- | --- | --- | --- | --- |
| 1 **annals** | a civilization c (`subject_type` 3) | `annals` is 1; c.`capital` ≠ 0; (`to_year` − `from_year`) ≥ `annals_min_years` | c.`founded_year`; c.`ended_year`, else E | distinct events with a participant of type 3 and id c, year in the span |
| 2 **roll** of battles | an order o (faction kind 3, `subject_type` 7) | `rolls` is 1; o has at least `roll_min_battles` events of kind `order_fought` (137) naming it as `order` | o.`founded_year`; o.`ended_year`, else E | o's 137 events |

No other kind: the record carries no other body of deeds kept at one place (reading CH-R1). Census (r1 rules, 200 default worlds): annals 7 / 8 / 10 / 20 per world (min / 5th percentile / median / max), rolls 0 / 0 / 3 / 10.

### 4.2 Place and state

`state`: 1 **kept**, 2 **left** (in a ruin or an ended place), 3 **plundered** (carried to a sacker's capital), 4 **carried** (an order's roll taken into exile).

**Annals** of c, u = c.`capital` (the last capital, standing or not): `settlement_fate(u, c.founding_event, {plunder 0})` (10.2), so only S3 and S4 apply: state 1 at u when u stands (whoever owns u now keeps it), else state 2 at u's ruin. Annals are never plundered, whatever the tuning says, and never lost (L-H7: a conqueror carries off books of spells, not the chronicle of the realm it destroyed; design 5 "surviving in its ruins"; 102 of the 108 ruined last capitals in 200 worlds were sacked, so a plunder rule would empty nearly all of them).

**Roll** of o, L = L(o) (o with L = 0 gets no row, meta `chronicles.no_place`):

| # | Condition | `state`, `site`, `settlement`, `from_site`, `event` |
| --- | --- | --- |
| R1 | o not ended and L open | 1, L, L.`settlement`, 0, L.`origin_event` |
| R2 | o.`status` 4 (in exile), its `serves` row in force at E names host h, h live, cap(h) ≠ 0, and o has a 139 with `outcome` 1 | 4, 0, cap(h), L, o's latest `order_bereft` (139) with `outcome` 1 |
| R3 | otherwise | `place_fate(L, e, {plunder, keeper_ended = o ended})` with e = L.`ending_event`, else o.`ending_event`, else L.`origin_event`; F2 (lost) gives state 2 at L with event e (`chronicles.survived` +1) |

R2 as built (r3): the host must be live (audit A4; r2 asked only cap(h) ≠ 0). The result is the same while a `serves` row closes with its host (`close_relations_of`). Without a 139 of `outcome` 1, R3 applies. `chronicles.survived` counts rolls only (L-H7).

### 4.3 Rows

Ascending (`kind`, `subject`); ids from 1, contiguous. At most one row per (kind, subject). Measured (0.51.0, seeds 0 to 99): chronicles 7 / 13 / 28 a world (min / median / max); states pooled kept 1,322, left 54, plundered 3, carried 10; `chronicles.survived` 0 in every world.

## 5. Hook rules common to all templates

1. Each template t (6) yields **candidates** from its source rows, scanned in ascending id of the table named. A candidate is (giver, target, place, event, params, rank).
2. **Giver.** Each template names its natural giver and the test it must pass at E (live realm, standing settlement, faction not ended, alive figure). When the natural giver fails, the giver is N(place cell, X) with `fallback` 1. A natural giver equal to the target fails its test, so the fallback is used. Where the natural giver **is** N(place cell, X) (T24, T25), `fallback` is 0. When N is 0 the candidate is dropped (`hooks.skipped` +1). Giver types: 3, 4, 6, 7 only. Giver ≠ target.
3. **Place.** One entity: a site s (place = s's cell, `site` = s, `settlement` = s.`settlement`), a settlement u (`site` 0, `settlement` u), or a region (`site` 0, `settlement` 0; the region's seed cell). `region`, `x`, `y` are its cell. The one exception is T1 with no prize site, which stores the lost holding's cell (6.2).
4. **Event and year.** The defining event e of the table in 6 (never 0); `year` = e.`year`. A candidate whose defining event is missing is skipped (`hooks.skipped` +1): T2 with lair 0 or a lair that does not exist, T5 with no event in a region, T12 without a 139 of `outcome` 1, T13 without a 139 of `outcome` 0, T17 with event 0. None of these happened in 200 default worlds. T25 does not go through this test (audit A1, 27).
5. **Parameters.** Exactly the template's parameter list (6.1); a missing value is 0. A typed parameter value 0 is always allowed by the reader (H4).
6. **Duplicates.** Within a template, candidates with the same (giver_type, giver_id, target_type, target_id) keep only the one with the largest event id; on equal event ids the first scanned is kept.
7. A template whose data `cap` is 0 yields no regular row (7.1).

### 5.1 Type codes

Entity types of `giver_type`, `target_type` and parameters: 1 race, 2 god, 3 civilization, 4 settlement, 5 region, 6 figure, 7 faction, 8 monster, 9 site (either table), 10 artifact (history's codes), and for this stage only **11 road** (`road.id`), **12 chronicle** (`chronicle.id`). Parameter-only types: **0** plain integer, **20** event, **21** prize (`dungeon_prize.id`), **22** book (`book.id`), **23** copy (`spellbook.id`).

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
| 18 | `claim_unpressed` | T | deliver | 0 (5 or 4) | 1 holder 3 | 4 |
| 19 | `vassal_grievance` | T | deliver | civilization 3 | 1 grievance 0; 2 submission 20 | 12 |
| 20 | `hero_lost` | T | find | site 9 | 1 hero 6; 2 monster 8; 3 artifact 10 | 16 |
| 21 | `road_given_up` | R | find | road 11 | 1 from 4; 2 to 4; 3 bridges 0 | 3 |
| 22 | `chronicle_sought` | R | recover | chronicle 12 | 1 state 0 | 12 |
| 23 | `book_sought` | R | recover | site 9 | 1 copy 23; 2 book 22; 3 author 6 | 4 |
| 24 | `restless_dead` | R | clear | site 9 | 1 dead 6; 2 artifact 10 | 4 |
| 25 | `prize_talk` | P | recover | site 9 | 1 prize 21 | 6 |

Target 0 means the type varies with the row (stated below). T25 always runs last.

### 6.2 Rules

Each entry: **source**, **condition at E**, **giver** (natural), **target**, **place**, **event**, **params**, **left to the runtime**.

**T1 `relic_lost`** (design 5 "a relic lost or cast out at a known place"; item 43). Source: artifacts a with open holding h of `state` 4 (lost). Condition: none beyond h being open (P6-04a puts every such relic in a lair or a den). Giver: a.`civ` if live; else the holder of a's latest holding of state 1 if live; else fallback. Target (10, a). Place: the prize site s when ≠ 0, else h's (`region`, `x`, `y`) with `site` 0 and `settlement` h.`settlement` (unchecked by the generator and by H4; only H8 compares it; audit A2). With every `derive.prizes` setting P6-04a carries off or dens every lost relic, so s is never 0 as built. Event h.`event`. Params: site s; cast_out 1 when h.`event` is of kind `artifact_cast_out` (119), else 0; carried 1 when s is a `site` row of kind 1 (a lair carried it off), else 0; monster: the dungeon's `inhabitant` when its `inhabitant_type` is 1, else 0. Runtime: who in the court remembers it, the trail to the dungeon.

**T2 `relic_hoarded`** ("a stolen heirloom never recovered"). Source: artifacts a with open holding h of `state` 3, holder m living. Giver: a.`civ` if live; else the first `civilization` participant of h.`event` if live; else fallback. Target (10, a). Place: site m.`lair_site`; lair 0 or a lair that does not exist: skipped (5.4). Event h.`event`. Params: monster m; lair m.`lair_site`.

**T3 `regalia_held`** (design 5, 9: "a realm's regalia held by its enemy"). Source: artifacts a of class 3 or 4 with open holding h of `state` 1, keeper k = h.`holder` ≠ a.`civ`. Condition: a.`civ` live and k live. Giver (3, a.`civ`). Target (10, a). Place: k's seat cell (settlement cap(k), else region). Event: the latest event of kind `artifact_taken` (112) naming a as `artifact` and k as `taker` with year ≤ h.`from_year`; else h.`event`. Params: keeper k; taken = the event chosen (h.`event` when no 112 qualifies), so never 0.

**T4 `corrupt_court`** (design 5, 9: "a court under a corrupting relic may ask to be rid of it"). Source: artifacts a with open holding h of `state` 1, holder r live, and at least one 117 naming a and r (`civilization`) with year ≥ h.`from_year`. Giver (3, r). Target (10, a). Place: r's seat cell. Event: the latest such 117. Params: ruler = ruler at E of r; corruption = that 117. Runtime: carrying it off lifts the corruption (design 9). A relic enshrined at a temple of the realm's faith is not taken (reading H-R4).

**T5 `forsworn_hero`** (design 5; proposals P5-11, Paul "Forsworn as a quest hook"). Source: figures f of role 4 (hero), `status` 2, alive, with at least one 118 naming f as `figure`. Giver: f.`civ` if live; else fallback. Target (6, f). Place: region R of the latest event (largest id) with a participant (6, f) and `region` ≠ 0, at R's seed cell; no such event: skipped (5.4). Event: f's latest 118. Params: artifact = smallest a whose open holding is `state` 2 with holder f, else 0; corruption = that 118; realm = f.`civ`. Runtime: the outlaw band (item 44), the hero's lair or camp.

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

**T12 `order_exile`** (design 5, FA-04). Source: orders o with `status` 4; host h from o's `serves` row in force at E. Condition: h live, L(o) ≠ 0. Giver (7, o). Target (9, L(o)), the lost seat. Place L(o). Event: o's latest 139 with `outcome` 1; none: skipped (5.4). Params: host h; realm o.`civ`; chronicle = o's roll id, else 0.

**T13 `order_watch`**. Source: orders o with `status` 5; H = o's open seat. Condition H ≠ 0. Giver (7, o). Target (9, H). Place H. Event: o's latest 139 with `outcome` 0; none: skipped (5.4). Params: sworn_type, sworn_id = `b_type`, `b_id` of o's `sworn` row in force at E (0, 0 none); chronicle as T12. Runtime: what the watch guards (a ruin, relic or pass, from the sworn row).

**T14 `order_disbanded`** (Q-FA-04-2: "a rare happening and a quest hook"). Source: orders o with `ending` 3; L = L(o) ≠ 0. Giver: o.`civ` if live; else fallback. Target (9, L). Place L. Event o.`ending_event`. Params: order o; chronicle as T12.

**T15 `guild_barred`** (Q-FA-03-5). Source: events x of kind `guild_driven_out` (134); r = first `civilization`, g = first `guild`. Condition: r live; no event of kind `chapter_opened` (133) with `guild` g and `civilization` r and year > x.`year`. Giver (7, g). Target (3, r). Place r's seat cell. Event x. Params: motive = x's value `motive`; town = x's first `settlement`. Runtime: the guild working there in secret (design 5).

**T16 `lair_near_town`** (design 5 "a lair near a village"). Source: living monsters m with L = m.`lair_site` open, m not a T7 row. u = the standing settlement minimising (d²(L, u), u.id) with u ≠ L.`settlement`. Condition: u ≠ 0 and d² ≤ `near_cells`². Giver (4, u). Target (8, m). Place L. Event L.`origin_event`. Params: lair L; cells = isqrt(d²) (the project's integer square root, floor); raid = the latest `monster_raid` (48) naming m as `monster` whose `event.settlement` column is u (kind 48 has no `settlement` role), else 0. Rank: d² ascending, then m. Runtime: whether it raids during play. (Census: lair to nearest town, deciles 18 to 93 cells, so `near_cells` 128 admits nearly every lair.)

**T17 `heir_in_exile`** (design 5; item 23). Source: figures f of role 2 (claimant), `status` 2, alive; c = f.`civ`. Condition c live. x = f's latest `exiled` (82) naming f as `figure` (event; when none, f.`start_event`; x = 0: skipped, 5.4). h = x's `host` (0 none), read from x also when x is the start event. Giver (6, f). Target (3, c). Place: h's seat cell when h is live and cap(h) ≠ 0, else c's seat cell. Event x. Params: host h; ruler = ruler at E of c.

**T18 `claim_unpressed`** (design 9 "claims never won"; reading H-R6; L-H1). Source: events C of kind `claim` (20) or `claim_settlements` (39); c = `claimant`, h = `holder`. Condition at E, all of (6.3 shows which rule of history each covers):

- (a) c and h live;
- (b) E − C.`year` ≤ `claim_years`;
- (c) no `claim_dropped` (41) has C as a cause;
- (d) no `relation` row of kind `war` between c and h (either order, types 3) has `since_event` > C.id;
- (e) no `relation` row of kind `alliance` between c and h (either order) has `since_event` > C.id, and none is in force at E;
- (f) no `vassal_submitted` (121) X with X.id > C.id, `vassal` v and `overlord` o, has {c, h} = {v, z} where z = o, or z ≠ v is the other party of an `alliance` row with o in force at X, or z ≠ v is the `a_id` of a `vassal` row with `b_id` o in force at X;
- (g) c and h are not **bound** at E (FA-01 8.1): no `vassal` row in force at E between them; no o with `vassal` rows (c, o) and (h, o) both in force at E; and neither's overlord at E has an `alliance` row in force at E with the other.

Target: for 20, (5, R) with R = C.`region` and the `region_control` row of R with `to_year` NULL naming h; for 39, (4, u) with u the first `settlement` participant (by seq) that stands with `owner_civ` h. No such target: no candidate. Giver (3, c). Place: R's seed cell or u. Event C. Params: holder h.

**T19 `vassal_grievance`** (item 23). Source: `relation` rows of kind `vassal` with `until` NULL (a = v, b = o), both live. G = the latest event, year ≥ the row's `since`, among: `vassal_tribute` (122) with `payer` v and `payee` o (grievance 1); `vassal_refused` (124) with `vassal` v, `overlord` o and value `counted` 1 (2); `vassal_rebelled` (125) with `rebel` v and `overlord` o (3). Condition G exists. Giver (3, v). Target (3, o). Place o's seat cell. Event G. Params: grievance 1 to 3; submission = the row's `since_event`.

**T20 `hero_lost`** (Q-P6-00-5: "a lost expedition is a hero who fell to a monster at its lair"). Source: events x of kind `hero_slain` (89); f = `figure`, m = `monster`. Condition: m living and L = m.`lair_site` open. Giver: f.`civ` if live; else fallback. Target (9, L). Place L. Event x. Params: hero f; monster m; artifact = the smallest a with open holding of `state` 3 and holder m that has an earlier holding of `state` 2 with holder f, else 0.

**T21 `road_given_up`** (design 5 "a road given up, with its broken bridges"). Source: `road` rows of kind 1 or 2 with `ended_year` not NULL; a = `from_settlement`, b = `to_settlement`. Condition: a or b stands. Giver (4, a) if a stands, else (4, b). Target (11, road id). Place: the giver's settlement. Event: the row's `ending_event`, else its `built_event`. Params: from a; to b; bridges = value `bridges` of `built_event` when it is a `road_built` (142), else 0. Rank: bridges descending, `ended_year` descending, road id.

**T22 `chronicle_sought`** (Lore, design 5: "a quest hook may point at one"). Source: chronicle rows k with `state` 2 or 3. Giver: kind 1: the subject realm if live; kind 2: the order if not ended; else fallback. Target (12, k). Place: k.`site` if ≠ 0, else k.`settlement`. Event k.`event`. Params: state.

**T23 `book_sought`** (L-H3; design 9: the college and the coven seek lost lore). Source: `spellbook` rows k, ascending id, with `state` 2 (left) or 4 (entombed) whose `site` s ≠ 0 is a dungeon; b = k.`book`, f = b.`author`. Condition: none beyond the row (a copy is a fact at E; P6-06 4). Giver: among the guilds of learning that are not ended, ascending faction id, the first rule that gives one:

| # | Rule | Columns read |
| --- | --- | --- |
| G1 | the guild the author founded: the smallest g with g.`founder` = f | `faction.founder`, `faction.kind`, `faction.subkind` |
| G2 | the guild of the author's side: the smallest g whose kind's `side` = side(r), r = `civilization.race` of f.`civ` when f.`civ` ≠ 0 (the realm the caster served), else f.`race` | `figure.civ`, `figure.race`, `civilization.race`, `race.camp`, `guild_kind.side` |
| G3 | the guild of learning whose house H(g) is nearest s: minimising (d²(H(g), s), g); a g with no house is skipped; H(g) is open by `site_open_at_end`, not only `ended_year` NULL | `site` kind 8 (P6-06 2) |

None: fallback. With shipped data G2 always gives the college (bright) or the coven (dark); G3 serves data whose guilds of learning are of side 0 or of one side only. Target (9, s). Place s. Event k.`event`. Params: copy k; book b; author f. Runtime: the guild's offer, the tomb's guardian.

**T24 `restless_dead`** (L-H4; design 5 "the restless dead"). Source: `dungeon` rows d, ascending `site`, with `inhabitant_type` 5; s = d.`site` (a barrow or tomb, P6-04 8.2a). Condition: s is not the target of a T6 row (that hook already sends the player there). Giver: N(s, 0), the nearest standing town, with `fallback` 0 (5.2). Target (9, s). Place s. Event: s's `origin_event`. Params: dead = d.`inhabitant` (0 by rule c with no fallen figure); artifact = the smallest a whose open holding is `state` 5 with holder = dead (dead ≠ 0), else 0. Runtime: what walks there and why (P6-04 8.2a's rule).

**T25 `prize_talk`** (talk of a dungeon's prize; L-H2). Source: prize dungeons s not pointed at by any row of templates 1 to 24 after their caps ("points at", 2). Prize p of s: the row of s minimising (q(p.`kind`), −p.`worth`, p.id), with q = 0 for kinds 1 and 3 (findables), 1 for kind 2 (hoard), 2 for kind 4 (cache). Giver: N(s, 0), with `fallback` 0. Target (9, s). Place s. Event p.`source_event` (written as stored, without the test of 5.4: a `source_event` 0 would give a hook with event 0, which H4 refuses; unreachable as built, audit A1). Params: prize p. Rank: (q(p.`kind`), −p.`worth`, s). Regular rows up to its cap; the floor (7.2) draws further rows from the same ranked list, recomputing "not pointed at" after each added row. T25 is capped in 78% of default worlds and stays as built (L-H9).

### 6.3 History's claims and T18 (the check of H-R6)

History holds open claims only in memory (`ConflictSubsystem::claims_`); nothing in the tables says a claim ended. Every place in `worldgen/src/history/` that removes or replaces a claim, and the condition of T18 that excludes such a claim:

| Code | What clears it | Covered by |
| --- | --- | --- |
| `conflict.cpp` `housekeeping` (erase loop after the wars) | either side ended | (a) |
| `conflict.cpp` `absorb` (erase loop) | the vassal absorbed, so ended | (a) |
| `conflict_war.cpp` conquest (erase loop after `close_relations_of`) | a side conquered, so ended | (a) |
| `conflict.cpp` `declare`, no allowed goal | a `claim_dropped` caused by C | (c) |
| `conflict.cpp` `declare` → `drop_pair` | war declared: clears **both** directions, so a claim of the defender on the attacker goes uncited | (d) — r1 tested only a 21 citing C and missed it |
| `conflict.cpp` `declare`, goal moved | the claim is replaced by a fresh claim that the 21 cites; the old claim is cited only by the fresh claim | (d) — r1 missed it |
| `conflict.cpp` `rebel_declare` | a rebel's claim, overwritten and pressed at once | (d) |
| `conflict.cpp` `join_war` → `drop_pair` | an ally joins a war against the other | (d) — r1 missed it |
| `conflict_war.cpp` `close_war`, `close_allies`, `withdrawals` → `drop_pair` | peace | (d): these act only on a pair at war, and no claim is made on a pair at war (`update_strain` and `deed_claim_target` test `at_war`, allies included), so the claim predates the war row |
| `alliances.cpp` `open_alliance` → `forgive` | an alliance formed | (e), by event id (r1's year test could exclude a claim made later in the alliance's year) |
| `vassalage.cpp` `submit` → `forgive` | a submission: claims between the vassal and the overlord, the overlord's allies and its other vassals | (f) — r1 covered only the overlord, through a vassal row in force at E |
| `conflict.cpp` `bound` (tested by `update_strain`, `best_claim`, `deed_war_target`) | not cleared, but never pressed while bound | (g) |

The only other writes create a claim on a free key (`update_strain`, `deed_claim`) or are the overwrites listed above. A claim passing (a) to (g) is in `claims_` at E. The reference checks this against a replay of history on the property worlds (18.2); a mismatch is a defect of this table, not of history.

## 7. Caps and the floor

### 7.1 Caps

After duplicates (5.6), each template's candidates are sorted by its rank, then (target_type, target_id, giver_type, giver_id) (a `stable_sort` on a total key), and the first `cap` are kept; the rest are counted in `hooks.capped`. `hooks.capped` counts every candidate beyond its cap, T25 included, and the floor does not lower it when it later takes one of them as a floor row. Caps are data (8.1); no cap on the total (Q-P6-00-5). T25 is computed last, after every other template has its rows.

### 7.2 The floor (X9; Paul's "no boring worlds")

When `floor` is 1, let n be the rows and K the templates with at least one row after 7.1. Floor rows ignore caps, carry `floor` 1 and are counted in `hooks.floor_added`.

1. **Variety** (while K < `floor_templates`): in this order, (i) when there is no T25 row, the next T25 candidate of 6.2 (its list beyond the cap); (ii) when there is no T22 row, the first chronicle of step 3's order that is not yet a hook's target, as a T22 row. Each added row raises n and K by 1. The step ends when K = `floor_templates` or neither applies; `hooks.variety_short` = max(0, `floor_templates` − K).
2. **Count, prize talk** (while n < `floor_hooks`): T25 candidates not yet rows, by T25's rank, recomputing "not pointed at" after each.
3. **Count, chronicles** (while n < `floor_hooks`): chronicle rows of `state` 1 that are not yet a hook's target, by (`events` descending, id), each as a T22 row (giver as T22).
4. Any shortfall of n is written to `hooks.floor_short`.

As built: step 1 (ii) takes its chronicle from step 3's list (state 1 only, by `events` descending, then id); a chronicle in state 2 or 3 is a regular T22 candidate already. A floor candidate whose giver N is 0 is passed over and not counted in `hooks.skipped`; a T25 candidate dropped for N = 0 is counted once, when T25 is computed. The floor added no row in any of 200 default worlds (16.1 HK2).

Only T25 and T22 have sources outside the regular rows (a template with no row has no candidate unless its cap is 0), so the variety step can add at most two templates; that is enough for the bound of 16.1 HK4. Every live realm of 100 years with a standing capital has kept annals, so step 1 (ii) is available in practice in every world.

## 8. Data and tuning

### 8.1 Data kind `quest_hook` (`game/data/quest_hooks/<key>.toml`)

One file per template; the definition id is the template key. Registered in `src/data/kinds_hooks.cpp`, required in every data root that has the kind `derive`. As built, the full test roots `geo`, `geo-small` and `ferry` hold copies of `quest_hooks/`; the overlay roots `routes`, `sites`, `marks`, `prizes` and `spellbooks` hold only `derive/hooks.toml` (with `geo`, `geo-small` and `ferry`); the fixture root `worldgen/tests/data/hooks` has its own. Every data root built by older tests (the `p3_01_history_fixture.hpp` lists and the geography fixture roots) gained the kind. Enters `content_hash`. Titles are the engineer's ("A relic lost", "A relic in a monster's hoard", …, "Talk of treasure"); field order number, title, form, cap.

| Field | Type | Meaning |
| --- | --- | --- |
| `number` | int(1, 64) | the template id; must equal the compiled number (6.1) |
| `title` | string, 1 to 48 bytes, printable ASCII | the viewer's heading ("A relic lost") |
| `form` | one of `recover`, `clear`, `find`, `deliver` | the runtime's quest form (design 9) |
| `cap` | int(0, 1000) | 7.1; 0: no regular rows (T25 still serves the floor) |

Checks (kind check `quest_hook_catalogue`; every message starts `quest_hook <id>: `): an id not in the compiled catalogue (`unknown template`), a compiled template without a file (`quest_hook <key>: template <key> has no data`), a `number` that differs (`number <n> differs from the compiled number <m>`), a duplicate `number` (`number <n> is also the number of <other id>`). A bad `form`, a title out of range and a `cap` out of range give the schema's own messages (enumeration; string grammar "a title of 1 to 48 printable ASCII bytes"; integer range). Data cannot add a template: a rule is code.

### 8.2 Tuning `derive.hooks` (fixed id `hooks`, `game/data/derive/hooks.toml`)

Required where the kind `derive` is; every field is a meta key `hooks.<field>` and the reader takes the tuning from meta (P6-04a L-P9). `HooksTuning{}` equals the shipped file. Every field is optional; an absent field gives the shipped value.

| Field | Type | Shipped | Meaning |
| --- | --- | --- | --- |
| `annals` | int(0, 1) | 1 | chronicle kind 1 |
| `annals_min_years` | int(0, 12000) | 100 | 4.1 |
| `rolls` | int(0, 1) | 1 | chronicle kind 2 |
| `roll_min_battles` | int(1, 1000) | 1 | 4.1 |
| `plunder` | int(0, 1) | 1 | F1 and F2 for rolls in 4.2 (annals are never plundered, L-H7) |
| `near_cells` | int(1, 1024) | 128 | T16 (2 km at 16 m a cell) |
| `claim_years` | int(0, 12000) | 500 | T18 (b), L-H1 |
| `floor` | int(0, 1) | 1 | 7.2 |
| `floor_hooks` | int(0, 1000) | 10 | 7.2 (X9) |
| `floor_templates` | int(0, 25) | 4 | 7.2 step 1 |

Ten fields in this order (`hooks_fields()`).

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

Design 6's `quest_hook (id, template, giver_id, target_type, target_id, params)` with `giver_type` added (the giver is any of four types), `params` as child rows, and the place, year and event stored so the runtime replays nothing. The empty world grows by six pages (five roots and `sqlite_autoindex_quest_template_1`), to 69 pages (the pinned empty-world hashes moved under L-M1; validation did not record the page count separately). A default 1024 world grows by 28,672 bytes (7 pages) in all 200 sampled worlds (19, L-H8). `SCHEMA_VERSION`, `PRAGMA user_version`, `meta.schema_version` 28; readers refuse 27.

### 9.2 Rows and codes

- `quest_template`: one row per compiled template, ascending id 1 to 25, written whenever the stage runs (also with `cap` 0); `class` 1 ready, 2 tension, 3 prize talk; `target_type` as 6.1 (0 varies); `form`, `title`, `cap` from data. `quest_template_param`: one row per (template, seq) of 6.1; `type` 0 to 12 or 20 to 23.
- `chronicle`: 4.3; `kind` 1, 2; `subject_type` 3 or 7; `state` 1 to 4; `site` 0 for state 3 and 4; `from_site` ≠ 0 exactly for state 3 (the plundered seat; rolls only, L-H7) and 4 (the last seat).
- `quest_hook`: ascending (`template`, `target_type`, `target_id`, `giver_type`, `giver_id`), ids from 1, contiguous; unique on those five; `fallback`, `floor` 0 or 1. `quest_hook_param`: every seq of the template, ascending (hook, seq).

### 9.3 Meta keys

In key (byte) order, each required in a world that ran the stage: `chronicles.no_place`, `chronicles.survived`, the ten `hooks.<field>` of 8.2, and six counts `hooks.capped`, `hooks.fallback` (rows with `fallback` 1), `hooks.floor_added`, `hooks.floor_short`, `hooks.skipped`, `hooks.variety_short`. Counts 0 to `INT64_MAX`.

### 9.4 `hash --detail` lines that move

`file`, `schema`, `table meta`, and five new lines `table quest_template`, `table quest_template_param`, `table chronicle`, `table quest_hook`, `table quest_hook_param`. Every other line is identical to 0.50.0 (identity golden 18.4). Measured: seeds 0 to 19 at 1024 against 0.50.0, only these lines differ; the world report differs only in the header, the meta keys of 9.3, `generator_version`, `schema_version`, `stages`, `content_hash`, the table counts and the two new blocks.

## 10. `places.hpp` (P6-06 audit A5)

### 10.1 Preconditions

`PlaceWorld` spans must be in key order (ascending id; participants ascending (event, seq)); lookups are binary searches. New: `void check_place_world(const PlaceWorld& w)`: an O(n) pass, run in every build by every caller before the first lookup (the stages `spellbooks` and `hooks`, and their readers), throwing `FatalError` `places: <table> rows are not in key order` (table names `settlement`, `civilization`, `event`, `event_participant`, `site`, `derived_site`). The header comment states the precondition. No world byte depends on it. As built it runs first in `HookFacts`, in the spellbooks stage (`BookFacts`), in the spellbooks reader after SP2 (which does no lookup) and in both hook readers. Spans outside `PlaceWorld` (figures, factions, monsters, artifacts, holdings, books, roads, dungeons, prizes, copies, event values and others) have no such check yet (audit A3, 27).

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

`worldgen/derive/hooks.hpp`: constants `CHRONICLE_ANNALS` 1, `CHRONICLE_ROLL` 2, `CHRONICLE_KEPT` 1 … `CHRONICLE_CARRIED` 4, `HOOK_TYPE_ROAD` 11, `HOOK_TYPE_CHRONICLE` 12, `PARAM_TYPE_EVENT` 20, `PARAM_TYPE_PRIZE` 21, `PARAM_TYPE_BOOK` 22, `PARAM_TYPE_COPY` 23, `HOOK_TEMPLATE_COUNT` 25; `HookTemplate {number, key, cls, target_type, params}` and `hook_templates()` (the compiled catalogue, ascending number); `HooksTuning`, `hooks_fields()`, `hooks_tuning_from`; `HooksMeta`, `hooks_meta_keys()`, `hooks_meta_from(meta)`; `HooksInput` (spans of 3, the template data, E); `derive_chronicles(input, t)` → `ChroniclesResult{rows, no_place, survived}`; `derive_hooks(input, chronicles, t)` → `HooksResult{rows, params, capped, fallback, floor_added, floor_short, skipped, variety_short}`; `hook_tables_problem(...)` and `chronicle_tables_problem(...)`; as built also `HookTemplateData` (title, form, cap of a template from data or from `quest_template`), `quest_template_rows`, `quest_template_param_rows` and `hook_points_at` (the "points at" of 2), and `HooksInput` carries `gods`. In `db`: `QuestTemplateRow`, `QuestTemplateParamRow`, `ChronicleRow`, `QuestHookRow`, `QuestHookParamRow`, their `StageWriter::write_*` and `read_*` functions.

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
                                      const RoadIndex*, const SpellbookIndex*);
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
db::Result<std::string> quest_hooks_section(const db::WorldReader&);  // 13: both blocks, [chronicles] then [quest_hooks]
```

Sorted vectors with binary search; no unordered container. `SiteIndex`, `RoadIndex`, `SpellbookIndex` may be null only when `quest_hook` is empty. `of_entity` does not index types 22 and 23 (no entity of the browser).

## 12. Reader checks

One reader path: `HookIndex::load` (the report and viewer load through it); the history readers run none. Order: C0 to C6, then H0 to H9. A failing check returns `corrupt_layer` (`meta_value_invalid` for C1/H1). The reader recomputes chronicles and hooks with the tuning from meta and the template rows from `quest_template` (title, form, cap) and compares (C5, H8).

| # | Check | Message |
| --- | --- | --- |
| C0 | no `chronicle` row in a world without the stage | `chronicle: rows in a world without hooks` |
| C1 | `chronicles.*` and the ten `hooks.<field>` meta keys present, canonical, in range | `meta: <key> is missing or not valid` |
| C2 | ids contiguous from 1, ascending (kind, subject), unique | `chronicle: k<id> is out of place` |
| C3 | kind 1 or 2 with its subject type; subject, site, settlement, from_site, event resolve (0 allowed as 9.2); state 1 to 4 | `chronicle: k<id> names a missing <column>` |
| C4 | 9.2's state rules (state 3 ⇒ kind 2 and site 0; state 4 ⇒ kind 2 and site 0) | `chronicle: k<id> has state <s>` |
| C5 | rows equal the recomputation (4), by (kind, subject) | `chronicle: rows disagree at <kind>/<subject>` |
| C6 | `chronicles.no_place`, `chronicles.survived` equal the recomputation | `meta: chronicles.<key> is <v> and does not fit the chronicles` |
| H0 | no `quest_hook`, `quest_hook_param`, `quest_template` or `quest_template_param` row in a world without the stage | `quest_hook: rows in a world without hooks` |
| H1 | the six count keys of 9.3 present and canonical | as C1 |
| H2 | `quest_template` rows are 1 to 25 with the compiled keys, class and target type; `form` one of four, `title` 1 to 48 ASCII bytes, `cap` 0 to 1000; `quest_template_param` equals 6.1 | `quest_template: t<id> does not match the catalogue` |
| H3 | hook ids contiguous, order and uniqueness of 9.2; params one per seq of its template | `quest_hook: h<id> is out of place` |
| H4 | template, giver, target, site, settlement, region, event and each typed parameter resolve to a row of their type (types 11, 12 and 20 to 23 included; a typed value 0 allowed where 6.2 gives 0); `x`, `y` and `region` are the place's cell; `year` = event's year; giver type 3, 4, 6 or 7 | `quest_hook: h<id> names a missing <column>` |
| H5 | the giver is live, standing, not ended or alive at E (by type) | `quest_hook: h<id> has a giver gone at E` |
| H6 | the template's condition at E holds for the row (6.2; for T18 all of (a) to (g)), tested alone before H8 so the first error names the row | `quest_hook: h<id> does not hold at E` |
| H7 | rows with `floor` 1 only when `floor` is 1 and, after 7.1, n < `floor_hooks` or K < `floor_templates` | `quest_hook: h<id> is a floor row it should not be` |
| H8 | rows and params equal the recomputation (6, 7), by sort key | `quest_hook: rows disagree at t<template>` |
| H9 | the six counts equal the recomputation | `meta: hooks.<key> is <v> and does not fit the hooks` |

As built (r3):

- Each check runs over all rows in id order before the next check, so the first error is of the first check that fails and names its first misfit row.
- The reader loads the history inputs only when the stage ran and both `LoadedHistory` and `SiteIndex` are given; rows with no indexes fail with `quest_hook: the table has rows but no history was given` (as the spellbooks reader). A `FatalError` of `places.hpp` is returned with the prefix of 10.3.
- C4 tests only the two rules in its parenthesis; the `from_site` rule of 9.2 is left to C5.
- H2 names a missing template row by its expected id, else by the row's id.
- H3 also refuses `fallback` or `floor` outside {0, 1}.
- H4's place-cell test uses the site when `site` ≠ 0, else the settlement, else the region's seed cell. A T1 row with `site` 0 stores the holding's cell, which H4 does not test and only H8 compares (audit A2). Columns are named as in 9.1, a typed parameter by its key. A typed parameter value 0 is always allowed. Type 2 resolves against `god`.
- H6 checks the row's (target_type, target_id, event) against its template's set of condition-true candidates, built before givers are resolved (a candidate dropped for N = 0 still holds). For T25 the set is every prize dungeon not pointed at by templates 1 to 24; for T22 every chronicle, so floor rows of state 1 pass.
- C5 runs before the hook checks, so T12 to T14 and T22 read stored chronicles equal to the generated ones. H7 uses the same n and K as the generator. Template caps come from `quest_template` after H2 has passed.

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
templates_present = <templates with a row>
by_template = <n1>/<n2>/.../<n25>
by_class = <ready>/<tension>/<prize talk>
givers = <realm>/<settlement>/<faction>/<figure>
fallback = <hooks.fallback>
capped = <hooks.capped>
floor_added = <hooks.floor_added>
floor_short = <hooks.floor_short>
variety_short = <hooks.variety_short>
dungeons_hooked = <distinct dungeons pointed at (2)>
prize_dungeons = <prize dungeons>
prize_dungeons_unhooked = <of those, not pointed at>
findables = <F (16.3)>
findables_hooked = <of F, those at a dungeon pointed at>
```

`prize_dungeons` counts distinct sites with a `dungeon_prize` row; `dungeons_hooked` distinct `dungeon` sites a hook points at; `findables` F of 16.3. Each line ends with LF.

## 14. Viewer (viewer engineer; everything under `gdext/`, no library code)

As built (r3; `docs/reviews/p6-07-viewer-notes.md`):

- **Reading**: `HistoryState` loads `HookIndex::load(reader, history, sites, roads, spellbooks)` after the routes (`history_state_hooks.cpp`); when the road index was not loaded it loads its own for the call, since the index keeps no pointer to it. A failure leaves the rest loaded.
- **Hooks tab**: the sixth of the Browser's entity tabs (beside Civilizations, Gods, Factions and the others); key **H** or `--tab hooks`. A header `N quest hooks at the end of history (E)`, then each template's `title` with its count in template order, then one indented, wrapping line per hook: `<giver> -> <target>[ at <place>] (<year>)[ [floor]]` (`ViewerModel::get_hook_lines`, `viewer_model_hooks.cpp`). ` at <place>` is dropped when the target is the place. Giver and target select their entity; a monster, race, road, chronicle or derived site has no browser entry and is a cell link to the hook's cell; a place is always a cell link; following a link keeps the Hooks tab in front. A site without a name reads `<site word> of <town>`, or `<site word> (x, y)` without a town; a chronicle reads `<kind word> of <subject>`.
- **Faction entries** (carried item 26, the cheap part): a guild's, order's or cult's entry ends with `hooks:` and one line per hook in `of_entity(7, id)`, same form; an order's entry also with `roll of battles: n battle(s), <place>, <state>` (`get_faction_tail`, so the B4 block check is unchanged).
- **Civilization entries**: `annals: <place> (x, y), <state>` (`get_civilization_tail`, cell link).
- **Hover, at E only** (hooks are the present): sites, derived sites, burial grounds, standing settlements and ruins append `; hooks: <title>[, <title>]` (distinct titles, at most three, then ` and <k> more`) and `; chronicles: <kind word> of <subject> (<state word>)`. The hooks of a settlement are those placed at it with no site, those whose target is it, those with a settlement parameter equal to it, and those at its derived ruin site (kind 15) or its kind-1 site. Annals left in a ruin sit at the derived ruin site, so the ruin's hover shows them.
- **Headless checks** (`viewer_check_hooks.*`; option `--expect-hook <key>`, repeatable): **Q0** the Hooks tab lists exactly `rows()`, grouped and ordered as above, every link resolving; **Q1** the first faction with a hook: its entry ends with its hooks lines; **Q2** the first hook place that is a site with a glyph at E: its hover holds `; hooks:` with the title; **Q3** the first chronicle of state 2 at a site with a glyph (else at a ruin), and the first annals of state 1: their hovers and civilization lines; **Q4** each `--expect-hook` key has a row. The existing checks M7, O0, O2, S0, S7, the prize and book checks, B14 and B17 now expect the hook suffix or six tabs.
- **Check worlds** unchanged (seed 90, 272, 161, 39 at 512; 40, 32, 27 and 31 hooks); each passes `--expect-hook` for the templates it holds (`headless_check.cmake`). No check world holds `regalia_held`, `dark_blade_rest` or `heir_in_exile` (27). Scan witnesses `hook_<key>` for each of the 25 templates and `chronicle_left`, `chronicle_plundered`, `chronicle_carried`.
- Measured on `linux-gcc-release`: `gdext-headless-check` 203 s, `gdext-terrain-check` 715 s (timeout 900). Seed 5 at 2048: 60 hooks under 17 headings, Q0 with 162 links, fill 0 ms.
- 3D track: told that `HookIndex` exists; nothing to draw.

## 15. Invariants (every seed)

1. **Identity** (hard): every table of 0.50.0 except `meta` byte-identical; both history reports identical but for `generator_version`; the blocks `[routes]` to `[spellbooks]` identical.
2. **Real and true** (hard, X9): C3, C4, H4 to H6 hold.
3. **Floor** (hard with shipped tuning): every world with a history has at least `floor_hooks` hooks unless `hooks.floor_short` > 0, and at least `floor_templates` templates unless `hooks.variety_short` > 0; each short count > 0 only when no candidate of its steps in 7.2 remains.
4. **Chronicles**: one annals per realm meeting 4.1, never lost; one roll per order meeting 4.1 with L ≠ 0.
5. **Ranges and order** of 9.2; caps of 7.1 respected by regular rows.
6. **Prize dungeons**: with T25's cap κ ≥ 0, the prize dungeons a hook points at number at least min(P, κ) of the world's P prize dungeons (T25 hooks min(u, κ) of the u unhooked ones), unless a T25 candidate was dropped for want of a standing settlement.
7. **T25 distinct**: no T25 row points at a dungeon that a row of templates 1 to 24 points at; no two T25 rows share a target.
8. **Determinism**: two runs identical; earlier stages' thread count changes nothing.

## 16. Targets

1024 defaults, A seeds 0 to 99, B 100 to 199. **Measured (r3)**: generator 0.51.0, the reference's `census` in validation (`docs/reviews/p6-07-quest-hooks-validation.md`), with 0 invariant failures in all 200 worlds; it agrees with the engineer's census of seeds 0 to 99. The basis column keeps r2's estimates from the lead's census of r1 (0.50.0). 2048 was not swept; seed 5 at 2048 has 60 hooks under 17 templates (14).

### 16.1 Hooks and chronicles

| # | Target | Bound | Measured r3: A / B / pooled | Verdict | Basis (r2) |
| --- | --- | --- | --- | --- | --- |
| HK1 | hooks per world | min ≥ 10 in every default world (hard, X9); median reported, expected 18 to 28 | min 10 / 11 / 10; median 25 / 23 / 24; max 53 | met | r1: 5 / 10 / 24 / 50 |
| HK2 | floor | applied (`floor_added` > 0) in at most 10% of default worlds; `floor_short` 0 and `variety_short` 0 in every default world (hard) | applied in 0 worlds; both short counts 0 | met | estimate |
| HK3 | template coverage | each ready template in at least one of 200 worlds where its source exists (X9); per template, the share of worlds reported | all 25 present; rarest T5 4 worlds (2 / 2), T13 8, T3 17, T14 17, T6 18, T20 20 | met | r1: T5 4, T13 8 |
| HK4 | variety | **every default world holds at least 4 templates** (hard, by 7.2 step 1); at least 80% of worlds hold 6 or more; median reported, expected 8 or more | min 5; 6 or more 96% / 94% / 95%; median 10 / 9 / 9 | met | r1: min 3, median 7 |
| HK5 | fallback givers | at most 35% of hooks pooled | 3.2% / 3.4% / 3.3% | met | estimate |
| HK6 | caps | `hooks.capped` reported per template; T18 and T21 are capped in most worlds by design; any other template capped in more than 50% of worlds is a note for the lead | worlds capped A/B (median capped): T18 39/40 (0), T21 87/80 (5 / 4), T23 37/24 (0), T24 5/10 (0), T25 83/74 (4 / 3); T25 capped in 157 of 200 worlds (78%) | note answered by L-H9 | r1: T18, T21 medians 9 and 8 |
| HK7 | tensions | T16 in at least 90% of worlds; T18 in at least 85%; T18 or T19 in at least 90% | T16 97 / 95 / 96%; T18 91 / 87 / 89%; T18 or T19 98 / 98 / 98% | met | r1: T16 96%, T18 99%, T19 59% |
| HK8 | sameness | the median over worlds of max template share ≤ 350 per mille; the worst world reported | 240 / 250 / 240; worst 461 (seed 56), 500 (seed 115) | met | estimate about 250 |
| HK9 | prize dungeons hooked | pooled, at least 50% of prize dungeons are pointed at by a hook; every default world at least min(P, 6) (hard, invariant 6) | 63.6% / 65.9% / 64.7%; no world below min(P, 6) | met | r1 about 23% |
| HK10 | new ready hooks | T24 in at least 40% of worlds; T23 share of worlds reported | T24 48 / 49 / 48.5%; T23 98.5% pooled | met | P6-04: restless dead 48%, 49% |
| CH1 | annals | every realm meeting 4.1 has one (hard); at least one in state 2 or 3 in at least 35% of worlds | 37 / 41 / 39% (all left; no annals is plundered, L-H7) | met | 39% |
| CH2 | rolls | in at least 60% of worlds | 92 / 90 / 91% | met | |
| CH3 | a chronicle in a dungeon | at least 25% of worlds | 25.0 / 30.0 / 27.5% (A at the bound) | met | 27.5% |

Template shares, seeds 0 to 99 (worlds with a row; median; max): T1 57; 1; 4. T2 26; 0; 4. T3 11; 0; 2. T4 24; 0; 2. T5 2; 0; 1. T6 13; 0; 2. T7 41; 0; 2. T8 45; 0; 9. T9 16; 0; 2. T10 17; 0; 4. T11 23; 0; 7. T12 11; 0; 2. T13 4; 0; 2. T14 7; 0; 1. T15 13; 0; 2. T16 97; 3; 9. T17 33; 0; 1. T18 91; 4; 4. T19 57; 1; 4. T20 12; 0; 1. T21 99; 3; 3. T22 38; 0; 5. T23 98; 4; 4. T24 48; 0; 4. T25 100; 6; 6. On seeds 0 to 199, T9 is in 42 worlds (21%) and T12 in 27 (13.5%).

### 16.2 The poorest world

Floors with shipped tuning: 10 hooks (HK1), 4 templates (HK4), min(P, 6) prize dungeons hooked (HK9). Measured r1 poorest: 5 hooks, 3 templates, 0 dungeons hooked. Measured r3:

| Measure | A | B |
| --- | --- | --- |
| fewest hooks | seed 25: 10 | seed 142: 11 |
| fewest templates | seed 28: 5 | seed 115: 5 |
| fewest prize dungeons hooked | seed 25: 3 of 3 | seed 142: 1 of 1 |
| largest template share | seed 56: 461 per mille | seed 115: 500 per mille |
| worlds below min(P, 6) | none | none |

The floor rows of 7.2 were needed in no world: the poorest world reaches 10 hooks without them. The world critic reads seed 25 as having one hook worth walking to (27).

### 16.3 Measurements for Q-P6-04a-7 (reported, no bound)

Per world, and as median, minimum and the count of worlds at 0:

- **Q1** distinct dungeons pointed at by a hook (`dungeons_hooked`). Measured r1: 0 / 1 / 4 / 13 of 9 / 18 / 31 / 86 dungeons.
- **Q2** prize dungeons that no hook points at (`prize_dungeons_unhooked`), and the same restricted to prize kinds 1 and 3.
- **Q3** findables F = artifact prizes (kind 1) + item prizes (kind 3) + `spellbook` rows whose site has a `dungeon` row + chronicles of state 2 whose site has a `dungeon` row. Worlds with F ≤ 3 beside worlds with kinds 1 and 3 ≤ 3, and worlds whose hooked findables are ≤ 3. Measured: kinds 1 and 3 per world 1 / 1 / 4 / 31, ≤ 3 in 93 of 200 worlds; F 1 / 3 / 8 / 43, ≤ 3 in 16 of 200.
- **Q4** the undead share of den tenants and of carried relics among hooked dungeons (to see whether hooks steer the player past the undead).

Measured r3 (A / B / pooled): **Q1** dungeons hooked median 14 / 14 / 14, min 5 / 6, none at 0. **Q2** prize dungeons unhooked median 4 / 3 / 4, at 0 in 17 / 26 worlds; of kinds 1 and 3 only median 0, at 0 in 95 / 92 worlds (the unhooked ones are caches and hoards). **Q3** F median 8, min 2 / 1; F ≤ 3 in 5 / 11 worlds (16 pooled, as at 0.50.0); kinds 1 and 3 ≤ 3 in 45 / 48 (93 pooled); hooked findables ≤ 3 in 5 / 11. **Q4** the undead hold 74 of 109 hooked dens (68%) and 36 of 66 hooked carried relics (55%); 476 of 2,878 hooked dungeons are undead (16.5%). Paul decided Q-P6-04a-7 on 2026-12-16 from these numbers: stage P6-07b (25 item 1, 27).

### 16.4 Size and time

`generate` +0.3 s processor time at 1024, +1.2 s at 2048; a 1024 world grows by at most **32 KB** median (L-H8; r2 said 16 KB).

Measured r3: processor time at 1024 0.50.0 27.87, 27.92, 27.92 s against 0.51.0 27.82, 27.91, 27.96 s (no cost measurable; the engineer's seed 5: well under 0.1 s); maximum resident memory 154 to 160 MB (+5.7 MB); `report` 0.30 s against 0.25 s (the reader recomputes once). File 6,914,048 to 6,942,720 bytes, **+28,672 bytes (7 pages) in all 200 worlds**: the page cost of five new tables, not volume (L-H8). 2048 not measured.

## 17. Determinism

- **No draw.** Every row follows from stored rows; stream 166 stays free. Variety comes from history; the floor's variety step is a fixed order of two sources.
- Integer arithmetic only: d² in int64 (map ≤ 2048, so ≤ 2³³), the project's `isqrt`, counts. No floating point.
- Every scan is in ascending id of a table in key order; every choice ends in an id (5.6, 7.1, 7.2, and each "smallest", "latest", "first" and "nearest" in 6.2). Ordered containers and sorted vectors only; no pointer values.
- Relation rows are read in table order; "in force at E" is `until` NULL; "in force at X" and "after C" compare event ids (2).
- E from two sources as P6-06 15; both equal.
- The template data enters `content_hash`; the reader reads titles, forms and caps from `quest_template`, not from data.

## 18. Tests, reference and golden values

### 18.1 Tests (test writer, from this spec alone)

1. Data (`derive_hooks_p607_test.cpp`): the 25 files and the compiled catalogue; each data check of 8.1 with its message; the ten tuning fields, bounds and defaults; `HooksTuning{}` equals the shipped file.
2. Rules (`derive_hooks_p607_unit_test.cpp`): hand grids `worldgen/tests/data/hooks/grids.txt`, for each template at least one case true and one false per condition of 6.2 (giver live and fallback, N excluding the target settlement, duplicates keeping the largest event, caps and rank ties, T11 each deed and a missing deed event, T18 each of (a) to (g) and each row of 6.3, including a defender's claim cleared by the attacker's declaration, a superseded claim, an ally joining, a claim on an ally of the overlord cleared by a submission, and `claim_years` at exactly 500, T16 at exactly `near_cells`, T20 a dead monster, T23 each of G1 to G3 and the fallback, T24 a site that is a T6 target, T25 the class order and a dungeon pointed at by an earlier template); chronicles R1 to R3 and S1 to S4 (a sacked capital whose sacker's capital fell, a conquered standing capital, an order in exile whose host has no capital); the floor steps 1 to 3, the variety step choosing T25 then T22, and both shortfalls; `settlement_fate`, `ruin_site_of`, `check_place_world` (each table out of order).
3. Reader: C0 to C6 and H0 to H9 on corrupt copies with exact first errors (C0 and H0 on a `--until spellbooks` world); schema 28, a schema-27 copy refused; meta keys in key order.
4. Report v10 blocks; `HookIndex`, `ChronicleIndex` accessors, words, `from_rows`.
5. Property A (`derive_hooks_p607_property_a_test.cpp`): invariants 1 to 7 on shipped seeds 0 to 9 at 512; invariant 8.
6. Property B (`..._property_b_test.cpp`): invariants on `hooks-small` seeds 0 to 9 at 512 (`floor_hooks` 200 and `floor_templates` 25, so every floor step and both shortfalls run); each switch at 0 removes its rows.
7. Slow suite `hooks-slow`: world cases and identity of shipped 0 and 1 at 1024; invariants on shipped 3 at 2048.
8. CLI (`cli_hooks_test.cpp`): the five tables in `hash --detail`, report v10, `--until spellbooks`.

Adapter `worldgen/tests/derive/p6_07_api.hpp` with `p6_07_api_impl.hpp` (the only file calling the new API), checks `p6_07_checks.hpp`.

As built (r3): items 5 and 6 are split for time into `derive_hooks_p607_property_a_test.cpp`, `_property_b_test.cpp` and `_property_c_test.cpp` (item 6's switches at 0, on `hooks-small` seed 1 at 512, and invariant 8: two runs identical, four threads for the earlier stages identical to one), with shared helpers `p6_07_property_common.hpp`; the golden file's test is `derive_hooks_p607_golden_test.cpp`, which also holds the slow suite `hooks-slow`. The data tests check the prefix and the words of each loader message (8.1). The engineer's smoke checks are `worldgen/tests/p6_07_engineer_test.cpp` (in `worldgen-tests-other`). The grids file holds 146 hand grids and the grid `fate`.

### 18.2 Reference

`worldgen/tests/reference/p6_07_hooks_reference.py`: recomputes from a world file, without the C++, the chronicles, the hooks with params, the meta keys and both report blocks, and runs C0 to C6 and H0 to H9 with exact messages; the census of 16 (including Q1 to Q4 and HK8, HK9). Commands `golden [--check]`, `identity`, `check-world <db> [--tuning shipped|DIR] [--cli PATH]`, `dump <db>`, `census`, `claims <db>`, `selfcheck`, `inputs`. `claims` replays history's claim bookkeeping from the event and relation tables by 6.3's rows and reports any claim T18 admits that a replay of `claims_` (through the existing replays of `p3_conflict_reference.py` and `fa_01_vassalage_reference.py`) does not hold at E; run on shipped seeds 0 to 19 at 1024 in validation. Where two readings are possible it takes the most literal (P6-04a L-P5). `p3_data_reference.py` learns the kind `quest_hook` and the id `hooks` (`kinds_051()`, `CURRENT` 0.51.0).

As built (r3): the reference's readings H-T1 to H-T18 agree with the generator on every world sampled (`check-world --tuning shipped --cli` on seeds 100 to 119: 0 differences; `claims` on seeds 0 to 19: 0 mismatches, T18 admitting 86 claims of the 108 the replay holds between live realms). Two readings are stricter than the code and have never fired: the reference counts the drops of 5.4 apart from `hooks.skipped` (H-T7), and it resolves a typed parameter of 0 only where 6.2 says "else 0" (H-T9), where the reader allows 0 always. If either case ever occurs, the code's rule (5.4, H4) is the contract and the reference follows it.

### 18.3 Fixtures

`hooks-small`: the `spellbooks-small` world at 512 with `worldgen/tests/data/hooks/` (all switches 1, `floor_hooks` 200, `floor_templates` 25, caps 2 on T16, T18 and T25 so caps bite). Grids as 18.1 item 2.

### 18.4 Golden files

- **New** `worldgen/tests/golden/p6-07-hooks.txt` (catalogue, codes, fields, meta keys, grid results, reader corruptions on `hooks-small` 1, world cases `hooks-small` 0 to 4 at 512 and shipped 0 and 1 at 1024: row counts, the five table hashes, both blocks, meta lines).
- **New** identity golden `worldgen/tests/golden/p6-07-identity.txt`, recorded from 0.50.0 (shipped 0 and 1 at 1024, `roads-sea` 8 at 512): every `hash --detail` line but those of 9.4, both history report hashes, and the hashes of the blocks `[routes]` to `[spellbooks]`.
- **Moved** by L-M1 (version constants and the new tables' lines only): the files P6-06 16.4 lists, and the pinned hashes of `db_determinism_test.cpp` and `stages_pipeline_test.cpp`.
- **Hash cases**: validation lists which of the twenty-two cases hold each template; a case `p6-hooks-1024` is added only if a ready template present in at least 10% of default worlds appears in none.

As built (r3): the twenty-two cases held every template but T5, T9 and T12; T9 (21% of worlds) and T12 (13.5%) passed the 10% rule, so the case **`p6-hooks-1024`** (seed 85 at 1024, default settings; fifteen templates, T9 and T12 among them) is the twenty-third case of `world-hashes.sh` (L-H10), identical over the five Linux presets, its hash in `worldgen/tests/golden/p3-worlds.txt`. T5 (4 worlds in 200) stays in no case. Templates in one case only: T3, T4, T13, T15, T17, T20. The golden files recorded: `p6-07-hooks.txt` (300 grid lines, 16 fate and 8 `ruin_site_of` lines, 6 place messages, 24 reader corruptions on `hooks-small` 1, world cases as above) and `p6-07-identity.txt` (73 lines per world); moved by L-M1 at integration: `p3-01-data.txt`, `p3-07-report.txt`, `p4-01-timeline.txt`, `p4-05-browser.txt`, `p6-02-roads.txt`, `p4-04-markers.txt`, the pinned hashes of `db_determinism_test.cpp` and `stages_pipeline_test.cpp`, and the C++ literals of older tests (report header, version, schema, identity tests that drop the five new `table` lines).

### 18.5 CTest entries

As registered: `worldgen-tests-hooks`, `-hooks-unit`, `-hooks-golden`, `-hooks-property-a`, `-hooks-property-b`, `-hooks-property-c` (the split of 18.1), `worldgen-tests-slow-hooks` (suite `hooks-slow` of the golden file's test), `worldgen-cli-tests-hooks` (`cli_hooks_test.cpp`); none in an existing entry but `p6_07_engineer_test.cpp` in `-other`. 176 default entries and 46 slow ones after this stage. Split a property file before it passes 300 s on `linux-gcc-release` (P6-06 23 item 4); none of the hooks entries is among the longest (validation: `-slow-hooks` 124 s on `linux-gcc-release`).

## 19. Cost and size

A default 1024 world: about 10 annals and 0 to 10 rolls, and a median of 24 hooks with 1 to 4 params each; the file grows by 28,672 bytes (7 pages) whatever the rows, under the restated bound of 32 KB (L-H8). Every rule is linear in its source table with binary-search lookups; T16 is O(monsters × settlements) (under 10⁴ per world at 1024); T18's "cited by a 41" uses one pass over `event_cause`, and its (d) to (g) one pass over `relation` sorted by pair and `since_event`; T23's G3 is O(copies × guilds). Expected under 0.3 s at 1024; measured below the run-to-run noise (16.4).

## 20. Work split

1. **Generator engineer**: 3 to 13 (stage, data kind and files, tuning, `places.hpp` additions and A5, schema, reader, report, `StageContext` accessors).
2. **Test writer**, separately: 18.
3. **Determinism auditor**: the usual review, with 10, 17 and 6.3 (that the table is complete for the code as merged).
4. **Viewer engineer**: 14, after 1 merges into the branch.
5. **Validation**: the gate of `CLAUDE.md`, 16 including the Q-P6-04a-7 measurements, `claims` of 18.2, the hash cases of 18.4.
6. **World critic**: reads the Hooks tab and the report on sixteen worlds: does each hook name a fair quest that the record supports; do any read the same over and over; which matter is missing.

## 21. Carried items

| # (P6-00 4) | Item | Here |
| --- | --- | --- |
| 23 | a vassal's grievance and an heir's claim as hooks | T19, T17; new vassal paths stay deferred |
| 26 | no public `guild_block`; Hooks tab lists hooks by faction | `faction_block` is public (FA-04 14.3); the faction entry lists its hooks (14). The reference dump of a guild's browser block is **not** taken: it would need the history report's block text in Python; deferred to P6-10 |
| 43 | cast-out and lost artifacts at a definite cell | T1 (the prize site from P6-04a, else the holding's cell); buried ones T6 |
| 44 | a guild driven out; the faithful of an uncovered cult; bandit bands; an order's victories near its seat | T15; T10 and T9; bandit bands only as T5's outlaws (runtime); the roll of battles (4) |

## 22. For the runtime

The game reads `HookIndex` (or the tables): for a giver (a realm, town, guild, order, cult or person), its hooks; for each, the template's key, form and class, the target, the place (cell, site, settlement) and the parameters, all ids of the world file (a book or copy parameter is a `book` or `spellbook` id). It picks the person who speaks (for a realm, its ruler or a court figure; for a settlement, a townsperson; for a faction, a member), words the quest, and checks the save file for a matter the player has already settled. Chronicles: `ChronicleIndex` gives each annals or roll its place and state; its text is rendered from the events in its span (design 5 Lore). Nothing needs replaying.

## 23. Readings for proposals

### 23.1 Readings

- **H-R1** Hooks are only facts at E: every template's condition is a state of stored rows at E, and its event is a stored event. No hook invents a person, place or event.
- **H-R2** A giver whose natural party is gone falls back to the nearest standing town to the hook's place (the runtime picks someone there).
- **H-R3** Hook targets and parameters use history's entity codes plus 11 road and 12 chronicle; parameters add 20 event, 21 prize, 22 book and 23 copy.
- **H-R4** A court under a corrupting relic means a relic the realm keeps that has corrupted one of its rulers while kept; corruption through a faith's enshrined relic is left out (7 such rulers in 200 worlds).
- **H-R5** A dark blade's grave has no natural giver; the nearest town gives it.
- **H-R6** (r2) History keeps open claims only in memory. "A claim never pressed" is a claim of at most `claim_years` between two live realms that no war, alliance, dropping or submission has cleared since and that are not bound at E, whose region (or town) the holder still holds; 6.3 lists every rule of history that clears a claim and the condition that mirrors it.
- **H-R7** A lair near a village is a living monster's open lair within `near_cells` (2 km) of a standing settlement, which gives the hook.
- **H-R8** A lost expedition is a hero (or champion) slain by a monster that still lives in its lair; the hook points at the lair.
- **H-R9** Design 5's "road given up" is a ready hook (T21), though the brief's list did not name it.
- **H-R10** No draw: the stage needs no choice that the record does not settle.
- **H-R11** (r2) A lost book is sought by a guild of learning: the one its author founded, else the one of the author's side (the college for a caster who served a bright realm, the coven for a dark one), else the guild whose house is nearest. Only left and entombed copies in dungeons count; a kept copy is not lost, a plundered one lies in a standing capital.
- **H-R12** (r2) The restless dead are given by the nearest standing town, the people who live in their shadow; a tomb already pointed at by a dark blade's rest gets no second hook.
- **H-R13** (r2) Talk of a prize is a regular hook (cap 6) that prefers findables, then hoards, then caches, and never points at a dungeon another hook already names; it is also the floor's first source.
- **H-R14** (r2) The floor adds variety before count: a world with fewer than `floor_templates` (4) templates first gains a talk of a prize and a sought chronicle if it lacks them.
- **H-R15** (r2) Claims and old roads are capped low (4 and 3) because they were 70% of a typical world's hooks and read alike; a claim older than 500 years is history, not a tension.
- **CH-R1** Two kinds of chronicle: a realm's annals (one per realm that stood at least 100 years, at its last capital; a median of 10 a world) and an order's roll (one per order that fought). The record carries no other body of deeds kept at one place.
- **CH-R2** Annals are never lost and never plundered: they are kept where the last capital stands, else they survive in its ruins (L-H7). A roll goes with an order into exile, to its host's capital.

### 23.2 Proposals entry ("Schema 28: quest hooks and placed chronicles (P6-07)", filed by the lead)

Schema 28 adds tables `quest_template` and `quest_template_param` (an echo of the data kind `quest_hook` and the compiled parameter lists), `quest_hook` (template, giver type and id, target type and id, the place as site, settlement, region and cell, the year and event, fallback and floor flags) with `quest_hook_param` (integer values by seq), and `chronicle` (kind, subject, span, event count, state and place), derived after history by the stage `hooks`. Twenty-five templates: nineteen ready hooks (the fifteen of design 5's list, the road given up, the chronicle sought, the book sought and the restless dead), five unresolved tensions, and talk of a prize, a regular hook that also serves the floor of ten hooks and four templates per world. Hook codes add 11 road and 12 chronicle to the entity types, and 20 event, 21 prize, 22 book and 23 copy as parameter types. No history byte changes; no draw. World report v10.

## 24. Questions for Paul

None (L-H5). Q-P6-07-1 (talk of a prize) is settled by L-H2: a regular hook with cap 6 that is also the floor's first step. Q-P6-07-2 (annals for which realms) is settled as every realm of 100 years: the census shows a median of 10 annals a world, not 20 to 40. If either row was filed in `docs/questions-for-paul.md`, the lead moves it to the settled section.

## 25. Notes for the lead

1. **Q-P6-04a-7** (Paul's; **decided 2026-12-16**: the floor of four findable items, built in stage P6-07b with the world critic's other changes listed in 27; the note below is r2's, kept for the record, and 16.3 holds the validated numbers). The census on 200 default worlds: 93 worlds are thin by P6-04a's measure (at most 3 artifact and lesser prizes), but only 16 by the extended count F (prizes plus spellbook copies and annals in dungeons); F is 1 / 3 / 8 / 43 per world. Under r1's rules hooks pointed at 4 dungeons in the median world and at none in the poorest, and 10 of the median world's 13 prize dungeons had no hook. r2 changes what the player is led to, not what lies there: T25 hooks up to 6 unhooked prize dungeons a world, findables first; T23 points at books left or entombed in dungeons; T24 at the restless dead; so every world has at least min(P, 6) prize dungeons hooked. Thin worlds stay thin in contents. The cheapest lift for contents is still one follow-up on P6-04a with no history change: raise its floor from one item to a per-world minimum of findables (say 4), laying the extra items first in dungeons a hook points at (lairs and mines that are now empty). A second: spread den tenants by taking the region's beasts before the dead for relics that are not evil (the undead hold 74 of 109 dens). Bring both back with 16.3's validated numbers.
2. A5 is settled by 10: the precondition check, the settlement form and the error prefixes.
3. `StageContext` gains four accessors (3); check that `CommittedRows` stays the one copy of each.
4. T18: the claim check of 6.3 found four ways r1 would name a claim that history had cleared: a declaration clears both directions of a pair, a superseded claim is cited only by its successor, an ally joining a war clears the pair, and a submission clears claims with the overlord's allies and other vassals. (d) and (f) now cover them, (e) compares event ids, and (g) leaves out bound pairs. The determinism auditor confirms the table against the code as merged.
5. P6-07a: its spec places its stage; if it runs before `hooks`, the identity golden here includes its layer.
6. The design table of section 6 lists `quest_hook (id, template, giver_id, target_type, target_id, params)`; the next digest brings `giver_type`, the place columns, the child tables and `chronicle`, with schema versions 23 to 28.
7. After merge, `schema.md` gains version 28's row and the five tables.
8. HK2, HK4 (the 80%), HK5, HK8, HK9 (the 50%) and CH3 are estimates; if validation misses one by a small margin, restate it from the measurement rather than tune (L-H6). The hard bounds (HK1, HK2's short counts, HK4's 4, HK9's min(P, 6)) follow from the rules. (r3: every target of 16.1 is met; only the size bound of 16.4 missed and is restated by L-H8.)

## 26. Lead rulings and accepted readings (r3)

### 26.1 Lead rulings

- **L-H1** caps T18 4 and T21 3; T18 only for claims at most `claim_years` (500) old.
- **L-H2** `prize_talk` is a regular hook with cap 6 that ranks findables first, numbered T25 so it runs last, and is the floor's first source.
- **L-H3** template T23 `book_sought`, giver G1 to G3.
- **L-H4** template T24 `restless_dead`, given by the nearest town.
- **L-H5** no questions for Paul from this stage.
- **L-H6** a target missed by a small margin is restated from the measurement, not tuned.
- **L-H7** annals are never plundered or lost: kept at the standing last capital, else left at its ruin.
- **L-H8** (r3) the size bound of 16.4 and 19 is restated from 16 KB to 32 KB median: measured 28,672 bytes (7 pages) in all 200 worlds, the page cost of five new tables, not volume.
- **L-H9** (r3) T25 is capped in 78% of worlds and stays as built: HK6's note is answered, since its rows are ranked and the floor reaches past the cap.
- **L-H10** (r3) the hash case `p6-hooks-1024` (seed 85 at 1024: fifteen templates, T9 and T12 among them) is added as the twenty-third case; T5 (4 worlds in 200) stays in none.

### 26.2 Accepted readings (written into the rules above)

Engineer (`docs/reviews/p6-07-impl-notes.md`, numbers as there):

| # | Reading | Where |
| --- | --- | --- |
| 1 | loader messages; bad form, title and cap give the schema's messages | 8.1 |
| 2 | every `derive.hooks` field optional, shipped value as default | 8.2 |
| 3 | T16's raid filter reads `event.settlement` | 6.2 T16 |
| 4 | latest = largest event id | 2 |
| 5 | R2 needs a 139 of outcome 1, else R3; T12, T13 without their 139 skipped | 4.2, 5.4, 6.2 |
| 6 | T3's `taken` is the event chosen, never 0 | 6.2 T3 |
| 7 | T5 with no region event, T2 with no lair, T17 with event 0 skipped | 5.4, 6.2 |
| 8 | a natural giver equal to the target falls back | 5.2 |
| 9 | `hooks.capped` counts every candidate past its cap, T25 included | 7.1 |
| 10 | floor step 1 (ii) uses step 3's list; floor drops for N = 0 not counted | 7.2 |
| 11 | H4's cell test by site, settlement, region; T1 with site 0 checked only by H8; typed 0 always allowed; type 2 against `god` | 5.3, 12 |
| 12 | `fallback`, `floor` outside {0, 1} fail H3 | 12 |
| 13 | H6 against the condition-true sets before givers | 12 |
| 14 | C4 tests its two rules; `from_site` left to C5 | 12 |
| 15 | H2 names a missing row by its expected id | 12 |
| 16 | duplicates with equal event ids keep the first scanned | 5.6 |
| 17 | E from `history_params().span` and `HistoryTables::end_year` | 2 |
| 18 | where `check_place_world` runs | 10.1 |
| 19 | a guild house is open by `site_open_at_end` | 6.2 T23 |
| 20 | "in force at X" by event ids | 2, 6.2 T18 |
| 21 | template titles are the engineer's | 8.1 |
| 22 | the report's counts | 13 |
| 23 | the reader needs both indexes when rows exist | 12 |
| 24 | L-H7 built: annals with plunder 0; `survived` counts rolls | 4.2 |

Test writer (`docs/reviews/p6-07-tests-notes.md`): H-T1 first participant in a role (2); H-T2 and H-T3 the seat and region seed cell (2, 5.3); H-T4 the smallest prize row (2); H-T5 the first relation row in force (2); H-T6 duplicates (5.6); H-T7 drops counted apart from `skipped` in the reference only (18.2); H-T8 check order (12); H-T9 stricter typed 0 in the reference only (18.2); H-T10 H6 by template (12); H-T11 H4's cell (12); H-T12 T17's host from the start event (6.2 T17); H-T13 the event's `settlement` column (6.2 T16); H-T14 floor step 1 (ii) (7.2); H-T15 loader words (8.1); H-T16 absent fields (8.2); H-T17 field order (8.1); H-T18 `quest_hooks_section` returns both blocks (11).

## 27. Open after this stage (r3)

### 27.1 Audit advisories (`docs/reviews/p6-07-quest-hooks-audit.md`; pass, no defect)

| # | Advisory | State |
| --- | --- | --- |
| A1 | T25 writes `source_event` without the test of 5.4; an event 0 would be refused by H4 | closed by P6-07b (generator 0.52.0) |
| A2 | T1 with no prize site writes the holding's cell unchecked; H4 does not test it | closed by P6-07b |
| A3 | spans outside `PlaceWorld` have no key-order check | closed by P6-07b |
| A4 | R2 asks for a live host where r2 asked only cap(h) ≠ 0 (r3 states the code's rule, 4.2) | closed by P6-07b |
| A5 | `settlement_fate` S1 can return `from_site` 0 when the plundered town has no ruin; unreachable from this stage | carried to P6-10 |
| A6 | T18 leaves out claims history still holds (allied at E, older than `claim_years`, bound, target lost); by design, 6.3 claims one direction only | carried to P6-10 |
| A7 | `meta_range` and `set_meta_field` call `key.substr(6)` unguarded | closed by P6-07b |

### 27.2 The world critic's notes (`docs/reviews/p6-07-quest-hooks-world-critic.md`)

To P6-07b (with Paul's decision on Q-P6-04a-7, 2026-12-16):

- F2, F3: a floor of four findable items (prize kinds 1 and 3) per world, laid in hooked dungeons, guarded by beasts where empty.
- F1: a relic cast out by its realm is not asked back by that realm (`relic_lost` given by a.`civ` for an evil relic it threw away).
- F5: one `road_given_up` hook per ruin.
- F6: at most three hooks per faction.
- F7 (books): `book_sought` keeps the oldest books first.

To P6-10:

- F4: most `lair_near_town` hooks name a quiet lair (11 of 68 cite a raid).
- F5 (rest): roads given up with no bridge, ending at a ruined town.
- F7 (talk): `prize_talk` dates from the prize's source year, often over 1,500 years old.
- F8: claims between realms that trade at the end; `vassal_grievance` is tribute in 14 of 15 hooks; `chronicle_sought` rows on fallback.
- F9: buried and enshrined relics without a hook, no blight-wood template, no `forsworn_hero` in the critic's sample, a hoarded relic and a lost hero told as two hooks.
- Chronicles in dungeons are rare in the critic's sample (3 of 24 worlds), though CH3 is met at 27.5% over 200.

### 27.3 The viewer

- With six entity tabs the tab bar scrolls, and `Civilizations` hides behind the arrows while Hooks is in front.
- No check world holds `regalia_held` (T3), `dark_blade_rest` (T6) or `heir_in_exile` (T17); T5, T9 and T12 also have no viewer check world.

### 27.4 Other

- T5 is in no hash case (L-H10).
- The full debug suites, the slow suites other than `-slow-hooks`, the viewer checks on Windows and CI scope `full` were not run for this stage, by the gate.

## Revision notes

- **r3 (2026-12-17), as built.** No rule and no byte changes. Status line; the engineer's 24 readings and the test writer's H-T1 to H-T18 written into 2, 4.2, 5, 6.2, 7, 8.1, 8.2, 10.1, 11, 12 and 13, and listed in 26.2; rulings L-H8 (size 32 KB), L-H9 (T25's caps) and L-H10 (hash case `p6-hooks-1024`) in 26.1; measured targets and poorest worlds in 16; viewer as built in 14; tests, goldens, hash case and CTest entries as registered in 18; Q-P6-04a-7 decided (25 item 1); new sections 26 and 27. Where the documents and the code disagreed, r3 follows the code: R2 requires a live host (audit A4); H4 does not test the cell of a T1 row with `site` 0 (reading 11); a bad form, title or cap gives the schema's message and a duplicate number reads `is also the number of` (8.1); `quest_hooks/` copies are in `geo`, `geo-small` and `ferry` only, the overlay roots carrying only `derive/hooks.toml`; `HooksInput` carries `gods`; a seventh library entry `-hooks-property-c`; the Hooks tab is a Browser entity tab, loaded after the routes, and the chronicle hover reads `<kind word> of <subject>`.

- **Amendment to r2 (2026-12-16)**, ruling L-H7: annals are never plundered; they stay where the last capital stands, else in its ruins. Touches 4.2, 8.2 (`plunder` is for rolls), 9.2, 12 C4 (state 3 ⇒ kind 2 and site 0), 16.1 CH3 (bound 25%, measured) and CH-R2. `settlement_fate` keeps S1 and S2 for its callers and its unit tests.
- **r2 (2026-12-16)**, the lead's rulings L-H1 to L-H6 on the census of r1 (200 default worlds): caps T18 4 and T21 3, and T18 only for claims at most `claim_years` (500) old (L-H1); `prize_talk` a regular hook with cap 6 that ranks findables first, renumbered T25 so it still runs last (L-H2); new ready templates T23 `book_sought` (giver G1 to G3 of 6.2) and T24 `restless_dead` (L-H3, L-H4); parameter types 22 book and 23 copy; the floor's variety step and tuning `floor_templates` 4 (ten tuning fields, six count keys, `hooks.variety_short`); T18 corrected after a check of every place history clears a claim (6.3): conditions (d) to (g) replace r1's citation test; the condition of H7; targets restated from the census with their basis (16), new targets HK8 sameness, HK9 prize dungeons hooked and HK10, and invariants 6 and 7; no questions for Paul (L-H5); the Q-P6-04a-7 note with the census numbers. No DDL change against r1.
- **r1 (2026-12-16)**: first version.
