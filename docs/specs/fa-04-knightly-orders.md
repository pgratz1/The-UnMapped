# FA-04 Knightly orders

Status: **r3 (2026-12-07), as built.** The stage as implemented, integrated (parts 1, 1b, 2 and 2c), calibrated (two rounds) and validated: generator 0.39.0, schema 19, history report v20, event kinds 136 to 141, streams 153 to 158. r3 writes in the lead rulings L-O1 to L-O10, the integration readings, the calibrated values, the measured targets, the hash case, the viewer as built and Paul's answers to Q-FA-04-1 to 8; section 26 lists what is carried to FA-04a, FA-05 and the build engineer. Factions stage, sub-stage 4 (`fa-00-factions-overview.md` 3.1, the FA-04 paragraph; 4.1 to 4.7; 5.1's FA-04 row; 6's FA-04 bands; 7.1's order row; 8's FA-04 row). Design doc section 9 ("Knightly orders and faiths": sworn where the company of arms is hired; founded in history by a ruler or a recorded hero, usually after a great war or to guard something, a pass, a border, a holy place; reach follows the founding story; a seat of its own; orders can outlive their realm; each people's own form; a road to the ruler) and section 5 ("Rare happenings"; the decisions of November 24 to December 1). **Base: FA-03a as built and merged** (`docs/specs/fa-03a-guild-followups.md` r2 on `fa-03-guilds.md` r3): generator 0.38.0, schema 18, history report format v19, event kinds 1 to 135, 152 streams, browser groups 0 to 11, marker glyphs to 25, `faction.kind` 1 and 2, `site.kind` to 8, `site.ending` to 8, `faction.status` to 3, `faction.ending` to 2, `figure.role` to 9.

This sub-stage gives generator **0.39.0**, schema **19** (codes only, no DDL: `faction.kind` 3, `faction.subkind` 1 to 6 under kind 3, `faction.status` 4 and 5, `faction.ending` 3, `site.kind` 9, `site.ending` 9, relation keys `sworn` and `serves`, the key `chapter` widened to orders), history report format **v20**, event kinds **136 to 141** (catalogue rows), streams **153 to 158**, marker glyph **26**, no new browser group (orders join group 11 `factions`), no new figure role, and one new subsystem, `orders` (tuning id `history.orders`; no new data kind: the people's forms are a culture field). These numbers are the ones built and merged.

Arithmetic is int64 with `div` floor division of non-negative values; no floating point anywhere; keyed draws only; ordered containers only. The values once marked *to calibrate* are set by the calibration of 17.4 (two rounds, `docs/reviews/fa-04-calibration.md`) and 11.3 holds them; every number is normative. Where the design is silent this spec takes the simpler reading and marks it **simpler**; readings the lead can rule on are listed in 24, questions for Paul in 25. The spec is implementable with every recommendation of 25 as written.

**What changed from r1.** (1) A hero's own deed is an occasion (lead decision): a sixth charge, 6 `hunt`, founded when a realm's hero or champion slays a monster (kind 88) inside the founding window, by that slayer (2.1, 2.2, 4.1 to 4.3, 5.1, 11.3 to 11.5, 12, 13, 14.1, 14.2, 16 item 16, 19). Still schema 19, generator 0.39.0, no new stream, kind or table. (2) Targets: OR3 is tuned first through `found_permille.hunt`; OR5's pass line is restated to 5% and a hunt line added; OR1 counts hunt orders (17.1, 17.4). (3) `order_seat_taken` leaves the rarity census and is reported (17.2). (4) The lead rulings L-O1 to L-O8 and the integration readings of `docs/reviews/fa-04-integration-notes.md` (with the engineer's readings I-1 to I-22 and spec defects D-1 to D-6 of `fa-04-impl-notes.md`) are written into the sections they concern, and 11.3 holds the calibrated values of `docs/reviews/fa-04-calibration.md` as the current values, to be re-tuned once after this change.

**What changed from r2 (as built).** (1) The calibrated values of round 2 (`found_permille` border 250, hunt 1000) in 11.3, with no value left *to calibrate*. (2) L-O9 (the realm `orders:` line) in 14.1 item 3; L-O10 (a P5-08 invariant 8 exemption) and the busy-count reading of the P5-04a check in 19.4; the integration readings of part 2 (the `chapters at E` realm list, the `[pantheon]` god line) in 14.1; reading B-1 (the order-event budget holds for default worlds only) in 16 item 13. (3) The statistics index charges by `charge - 1` (3.4, 14.1 item 7, 18). (4) OR3 restated from 25% to 20% pooled by the lead; every target of 17 with its measured value on seeds 0 to 99 and 100 to 199 and the misses carried. (5) The hash case as recorded (20). (6) The viewer as built, with its checks and check worlds (14.4). (7) Paul's answers to Q-FA-04-1 to 8 (2.4, 23, 25): orders should give some benefit in battles, placed in FA-04a. (8) The open items (26).

**Amended 2026-12-08 by FA-04a r2** (`docs/specs/fa-04a-orders-in-battle.md`, generator 0.41.0, schema 20, report v21; normative there). An order serving a battle's principal with its held seat in or next to the battlefield region adds a bounded term to its realm's win chance and is cited by the battle when its side wins (FA-04a 1; amends 2.4, 3.4 and 7), and a 137 is written only when the order's term was decisive or it fought at its seat, at most one per battle side (FA-04a 2; replaces 7). Also: the values `war` on 136, `decisive` and `strength` on 137, `ruin` on 138, role `former` and value `vacancy` on 140 (4.6, 8, 12, 13.2); a new seat avoids a town on the realm's war front (5.2, 6.2); emblems once a world (4.6); twelve summary pins (14.1); the L-O10 exemption is gone (19.4, 23); the items of 26 that FA-04a took or carried are listed in its sections 9 and 17.

**Amended 2026-12-09 by FA-05 r2** (`docs/specs/fa-05-stage-close.md` 1, 5.2, 6 item 7, 10, 17.1, generator 0.42.0). 3.2: step 5 (fought) runs in every tick year's T6 only, after conflict, so a 137 has its battle's year; E − 1's T6 runs 1 to 4, 5, then the record founding. 4.1, 4.2: with `late_window` 1 (shipped), a realm whose race awakens after Y_open has its own window Y_open(c), Y_close(c) from its awakening year (FA-05 10). 12.1, 12.2: 138 "and disbanded", 139 "disbanded at". 14.1 item 3: the `orders:` line names the master by display name (L-C5). 17.1: OR3 at least **18%** pooled (L-C6; 19.1% at 0.42.0).

## 0. Contents

| Part | Sections |
| --- | --- |
| 1. Rules | 1 Terms; 2 What an order is; 3 Place in the step and seams; 4 Founding; 5 Seats; 6 When the realm falls or the seat is lost; 7 Fighting beside the realm; 8 Masters; 9 Chapters across realms |
| 2. Carried items | 10 Carried items |
| 3. Data and catalogue | 11 Streams, data and tuning; 12 Event kinds and templates; 13 Schema 19 and reader checks |
| 4. Report and viewers | 14 Report v20, timeline, browser, markers, viewer, the 3D track |
| 5. Targets, tests | 15 For P6 and the runtime; 16 Invariants; 17 Targets, census and calibration; 18 Determinism notes; 19 Tests required; 20 Golden values and CI; 21 Work split; 22 Amendments; 23 Deferred; 24 Readings and rulings; 25 Questions for Paul (answered); 26 Open items |

# Part 1. Rules

## 1. Terms

Terms of FA-03 1 and FA-03a 1 hold: D, `chance_pm`, L, Q4, E, live, standing, visible, cap(c), most populous, `quiet_events_left`. In addition:

- **Order** o: a `faction` row of kind 3. Its **charge** ch(o) = `faction.subkind`, 1 to 6 (2.1). Its founding realm `civ`(o); its god `god`(o) (charge 3 only, else 0).
- **Served realm** S(o, Y): the civilization b of o's `serves` row in force at Y; 0 none. o is **serving** when S(o) = `civ`(o), **in exile** when S(o) is another realm, **keeping watch** when S(o) = 0 and o has not ended, **ended** after its ending event.
- **Seat** H(o): o's open site of kind 9 (5); at most one. A **town seat** has `site.settlement` != 0; a **wild seat** has settlement 0. `faction.seat` is the first seat.
- **Master** M(o, Y): the figure named as `founder` by o's 136 or as `figure` by o's latest 140 at or before Y, while that figure is alive at Y (`FigureView::brief(f).alive`); 0 otherwise. Derived from events; not stored.
- **Great war**: a war w of `ConflictSubsystem::wars()` with `end_event` != 0 whose battles won by both sides `w.won[0] + w.won[1]` >= `great_war_battles`, or whose length (the year of `w.end_event` minus `w.start`) >= `great_war_years`.
- **Battle**: an event of kind 22 `battle`, 23 `battle_at_pass`, 71 `allied_battle` or 85 `battle_led` (P5-04 11.1, P5-06's reading). Its **pass** is 23's value `pass`, or the value `pass` of 71 or 85 when non-zero. Its **war** is its cause of kind 21 `war_declared` (P3-06: a battle cites its war), the smallest such id; 0 none.
- **Free town** of a set: a standing visible settlement with no open site of kind 9.
- **New events**: the events with id greater than the last id the subsystem scanned (`scanned_`), up to the last event in the log when the pass starts; scanned once, in ascending id (3.3 step 1).
- **Y_open** = E * `open_permille` div 1000; **Y_close** = E * `close_permille` div 1000 (11.3).

## 2. What an order is

### 2.1 Charges and oaths

Design 9: an order is sworn to a realm, a god or a cause, and is founded after a great war or to guard something. **simpler**: the charge decides the oath, so one code (`faction.subkind`) holds both.

| ch | Word | Founded on (occasion, 4.1) | Oath: the `sworn` row's b | Seat (5) | Founders, in order (fit codes 2.2) |
| --- | --- | --- | --- | --- | --- |
| 1 | `border` | the end of a great war in which the realm was a principal | the realm (type 3) | a town of the realm in a region the war fought over, else its capital | hero, champion, ruler |
| 2 | `pass` | a battle won by the realm at a pass in a region it holds | the seat itself (type 9) | a wild fortress in the pass's region | hero, ruler |
| 3 | `holy` | a champion raised for the realm (102), a sacred mark for it (104, `profane` 0), or a faith taken up (107) | the god (type 2) | the town of the shrine or temple, else the capital | champion, hero, ruler |
| 4 | `horror` | a horror sealed by the realm at a hold's gate (95) or under a warren (99) | the lair beneath (type 9) | the sealed town | hero, ruler |
| 5 | `relic` | an artifact of class 3 regalia or 4 relic made for the realm (111) | the artifact (type 10) | the capital | hero, champion, ruler |
| 6 | `hunt` | a monster slain by the realm's hero or champion (88 `monster_slain_by_hero`) | the realm (type 3): "sworn to the realm, to hunt what preys on it" | the capital, else the most populous free town | the slayer only: hero, champion |

The founder lists are tuning (11.3); a list holds fit words 0 to 2, 1 to 3 of them, distinct; the list of charge 6 holds only `hero` and `champion` (11.3). The lists above are the current shipped values (the calibration of r1 put the hero first for border and relic).

**Why a sixth charge for the hunt** (and not a second occasion row of charge 1): every rule that ties a charge to its occasion stays a one-to-one table (4.1, O7); the hunt order's founder is fixed by the occasion, which no other charge has; a realm's border order (the most common) would otherwise block a hunt order by the one-order-per-charge rule of 4.2; the report, the census and the names keep one word and one emblem list per charge; and the border's foe and war have no meaning for a hunt. Every order also **serves** its founding realm from its founding (the `serves` row), whatever its oath: "most orders belong to one realm" (design 9).

### 2.2 Founders (fit codes, the value `fit` of kind 136)

| fit | Word | Candidate for realm c | Who becomes the founder |
| --- | --- | --- | --- |
| 0 | `ruler` | c has a reign whose start is at or before Y (`reign_brief(c).start <= Y`; L-O8: in a quiet step a reign begun later in the step would give the founder an office after its 136); a realm with no begun reign is skipped | `FigureView::ruler_figure(c)` when the reign is recorded; else the reign is recorded by this deed with the id `next_figure_id()` (3.2, `found_order`) |
| 1 | `hero` | `FiguresSubsystem::realm_hero(c)` != 0 (the realm's hero proper, role 4; L-O6: not `FigureView::hero_of`, which gives a living champion first, P5-08 PN5), its `standing` status 1, not `bearer_corrupted`, and not M(o') of any order o' not ended | that hero |
| 2 | `champion` | `FigureView::champion_of(c)` != 0, status 1, and not M(o') of any order o' not ended | that champion |

The founder is the first candidate of the charge's list that exists.

**Charge 6.** The only possible founder is the entry's slayer H, the 88's `hero` participant (which may be the realm's champion, since a champion hunts ahead of the hero, P5-08). H is a fit 1 candidate when `hero` is in `founders.hunt` and H = `realm_hero(c)`, a fit 2 candidate when `champion` is in the list and H = `champion_of(c)`; in both cases H must pass that row's other tests at the pass (alive by `brief`, status 1, not corrupted, not a master of an order not ended). A slayer who died, was exiled or was corrupted later in the step founds nothing. No ruler founds a hunt order. As built, `hunt_founder` gives no founder for fit 0 without a check of its own: this is correct only because the data check `orders_founder` refuses `ruler` in `founders.hunt` (`kinds_orders.cpp`); an assertion is carried to FA-04a (audit D-A2, 26). Every order therefore has a recorded figure as founder, and no founder of record is needed (figure role 9 is not used here; reading O-R2). A ruler who founds an order enters the record by that deed, as a ruler who casts out a relic does (P5-11a 5.4).

### 2.3 Each people's own form

Names come from the founding culture (11.4): human orders and knights, elven wardens, a dwarven oath-guard, a goblin or orc chieftain's sworn band, faerie thorn-wardens. The form is a name only; every people founds orders by the same rules (Q-FA-04-6).

### 2.4 What an order does in history (decided here; Paul's answers to Q-FA-04-1 and Q-FA-04-2 of 2026-12-07 in 25)

- **It records and acts on itself only.** An order is founded, holds a seat, serves a realm, fights beside it (7, a record), takes masters (8), opens chapters in realms of its god's faith (9), loses its seat (6.2), and outlives, follows into exile or dies with its realm (6.1).
- **It changes no rule of another subsystem.** No battle, war, raid, hunt, faith or figure outcome depends on an order. Reason: FA-01 to FA-03a calibrated wars, T16, blocs, monsters and corruptions with care; an order that weighed in battles would move every one of those targets at once, in the stage the overview reserves for adding rare happenings (FA-00 3.2 item 4). This holds as built. Paul answered Q-FA-04-1 on 2026-12-07 that orders "should give some benefit in battles", in whatever stage makes most sense; the lead placed it in the follow-up stage FA-04a (23, 26), which recalibrates the targets it moves.
- **It may end** (Q-FA-04-2): disbanded when it loses its realm or its seat and has neither a watch to keep nor a host nor a free town. Guilds never end (Q-FA-03-3) because the six are an exit check; orders are not counted that way, and an ended order is itself a quest hook (a ruined seat, a lost oath).
- The only effects outside the order's own rows are: faction, site and figure ids taken from the shared sequences (18), and a ruler recorded by the founding deed (3.2), which adds rulers to the record.

## 3. Place in the step and seams

### 3.1 Run order (confirms FA-00 4.1)

`EngineConfig::subsystems` becomes: peoples, conflict, renaming, monsters, relations, alliances, vassalage, figures, pantheon, guilds, **orders**, artifacts. `steps()` = T4, T6, Q4. Not a tension source (FA-00 4.1).

Why after the guilds: it reads the step's wars, battles, seals, marks, champions, faiths and realm endings, all written earlier in the step; guilds and orders do not read each other (reading O-R1), and FA-00 4.1 puts orders after guilds. Why before artifacts: artifacts stays last. Artifacts made in a step are seen by the orders in the next step (they are new events then).

### 3.2 Steps of a pass

| Step | In this order |
| --- | --- |
| T4, Q4 | 1 scan new events; 2 chapter closings (9.2); 3 realms fallen (6.1); 4 seats lost (6.2); 5 fought (7); 6 masters (8); 7 chapters (9.1); 8 foundings (4), then the record founding (4.4) |
| T6 | in E - 1 only: 1, 2, 3, 4 (no new order, no chapter, no master, no fought) |

When E - 1 is a tick year both the T4 and the T6 pass run in it (FA-03 audit A1). Step 1 in T6 scans only the events written since T4. No key repeats: the fate draw is keyed by the event that ends the service (6.1, 6.2), which is handled once.

Every rule runs over orders in ascending faction id. An order founded in a pass takes part in no rule until the next step (it is created in this step; P3-04 6.2). Civilizations and settlements founded in the step are invisible.

### 3.3 Step 1: the scan (no write, no draw)

Over the new events in ascending id, build two lists:

- **Occasions** (4.1): one entry (e, c, ch) per qualifying event e, by the rules of 4.1, in ascending e and, for a war, attacker before defender.
- **Battles** (7): every battle b, ascending id.

Then `scanned_` = the last event id. A great war is found by its ending event: for e of kind 27 `peace`, 28 `truce` or 34 `war_won`, the war w of `wars()` with `w.end_event` = e (at most one). Events before Y_open give no occasion and are not kept for later.

### 3.4 Seams

**`OrdersSubsystem`** (`worldgen/include/worldgen/history/orders.hpp`; sources `worldgen/src/history/orders.cpp` for 4 to 9, `orders_names.cpp` for 4.6, `order_checks.cpp` for 13.2):

```cpp
OrdersSubsystem(PeoplesSubsystem&, const data::ContentSet&);
OrdersSubsystem(PeoplesSubsystem&, OrdersTuning, std::vector<OrderCultureForms>);  // test seam
void set_figures(FiguresSubsystem*);          // required when enabled (founders, masters, deaths)
void set_pantheon(PantheonSubsystem*);        // required when enabled (faction rows, faiths)
void set_sites(MonstersSubsystem*);           // required when enabled (seats, lairs, cells)
void set_conflict(const ConflictSubsystem*);  // great wars; nullptr: no border occasion
void set_artifacts(const ArtifactsSubsystem*);  // classes; nullptr: no relic occasion
void set_relations(const DispositionView*);   // host class 3 (6.3); nullptr: class 3 empty
void set_renaming(const RenamingSubsystem*);  // a wild seat's place name; nullptr: the region's name
std::span<const Step> steps() const override;  void run(StepContext&) override;
const OrdersTuning& tuning() const; const OrdersStats& stats() const;
```

`stages/history.cpp` constructs it after the guilds and sets each pointer to the stage's subsystem. A founding or a fate with `enabled` 1 and a required pointer null is fatal (`history: orders: ... is not set`).

**`FiguresSubsystem`** (amends P5-06 7.1, P5-11a 5.4):
- `void found_order(StepContext&, std::int64_t figure, std::int64_t civ, std::int64_t event)` (new): for fit 0 only. When civ's reign is recorded, `figure` must be its figure (fatal otherwise) and the deed `order` is added to it; when it is not, `figure` must be `next_figure_id()` and the reign is recorded by the deed with `start_event` = `event` (the 136), exactly as `cast_out` records a ruler (P5-11a 5.4), with no epithet, and names it whatever the figures tuning's `name_rulers` (the deed always records). Fatal when civ has no reign or has ended. The deed key `order` is appended to `figure_deed_keys()` (deed 14, counted in the reign's tally) and not to the epithet data's enumeration, so no epithet uses it.
- `std::int64_t figure_death_event(std::int64_t figure) const` (new; the figure's `death_event`, 0 alive or unknown).
- `std::int64_t realm_hero(std::int64_t civ) const` (new; the realm's living hero of role 4, 0 none; L-O6). Used by 2.2 fit 1 and by 8's hero candidate.
- `champion_of`, `hero_of`, `ruler_figure`, `standing`, `brief`, `next_figure_id`: unchanged.
- Kind 136 **joins** the deed list of P5-11b L-B6 and of the V13 check (L-O7; replaces reading O-R3 of r1): a ruler recorded by `found_order`, whose `start_event` is a 136, dies citing its realm's founding, not the 136, and no death may cite a 136.

**`PantheonSubsystem`** (amends FA-03 3.2):
- `add_faction_seam` accepts kind **3** (fatal unless `row.id == next_faction_id()` and `row.kind` is 2 or 3).
- `void order_state_seam(std::int64_t faction, std::int64_t status, std::int64_t ended_year, std::int64_t ending_event, std::int64_t ending)` (new): sets the four columns of an order's row; fatal unless the row is of kind 3, status is 1, 3, 4 or 5, and (status 3) == (ending 3). Called at every change of state (6), so `faction_rows()` always gives the current state; the row written at E is the state at E.
- Every pantheon rule already acts on kind 1 only; `faction_god` of an order is 0 (an order is never a following); `DivineView::faith(c)` is read for 9 and 6.3.

**`MonstersSubsystem`**: `open_site` accepts kind **9**; `end_site_seam` accepts an open kind 9 site with ending **7** or **9**. `height_cell(ctx, region, avoid, radius)` (P5-04a) is used for wild seats; `site_brief` for lairs and shrines.

**`ArtifactsSubsystem`**: `std::int64_t artifact_class(std::int64_t artifact) const` (new; the class 1 to 5 of an artifact made in an earlier step, 0 unknown). No other change.

**`ConflictSubsystem`**: `wars()` (const, unchanged).

**State** (ids only; ordered containers; P3-04 6.9 and the lint rules `history-live-iteration`, `history-held-reference`, `history-member-held-reference`, `history-sequential-rng` apply): `orders_`: `std::map<faction, Order>` with charge, founding realm, god, oath target, current seat, served realm, emblem, name, state, and the event that opened the current `serves` row; `seats_`: `std::map<site, faction>` (open seats); `seat_towns_`: `std::set<settlement>` (towns with an open seat); `chapters_`: `std::map<std::pair<faction, settlement>, std::int64_t>` (open chapter rows of orders and their opening event); `fought_`: `std::set<std::pair<faction, war>>`; `masters_`: `std::map<faction, figure>` (the last named master, alive or not); `scanned_`; the stats. Rebuilt by the resume replay as every member is (P3-04 16.3).

Every array sized by charge (`OrdersTuning::found_permille`, `founders`, `emblems`, `OrdersStats::by_charge`, the digest's count by charge) has six entries and is read with `charge - 1`. (Before commit 0bf75008, `stats_.by_charge[charge]` wrote one past the array for charge 6, into `by_fit[0]`; generation reads `stats_` only through `founded`, which the write did not reach, so no world byte changed; found by the lead on debug worlds, seeds 270 and 43 at 512.)

**FA-02 audit A2** (`DivineView::hidden_in`): orders do not call it (10, item 1).

## 4. Founding

### 4.1 Occasions (step 1)

For each new event e, in ascending id, the entries (e, c, ch):

| ch | e | c | Extra kept with the entry |
| --- | --- | --- | --- |
| 1 | kind 27, 28 or 34 that is the `end_event` of a great war w | `w.attacker`, then `w.defender` | w, the foe (the other principal) |
| 2 | a battle with a pass | its `winner` | the pass, the battle's region |
| 3 | 102 `divine_champion`, 104 `divine_mark` with `profane` 0, 107 `cult_adopted` | its `civilization` | the god (`actor` of 102 and 104, `god` of 107); the site (104's `site`, 107's `site` when present; 0 for 102) |
| 4 | 95 `deep_sealed`, 99 `warren_sealed` | its `civilization` | the `lair`, the event's settlement |
| 5 | 111 `artifact_made` whose artifact has `artifact_class` 3 or 4 | its `civilization` | the artifact |
| 6 | 88 `monster_slain_by_hero` | its `slayer` | the slayer H (its `hero`), the monster (its `monster`) |

Only events with year >= Y_open are entries. A kind 88 gives no entry of another charge, so the key (e, c, 6) of stream 153 is distinct from every other entry's key.

### 4.2 The founding test (step 8; each entry in list order)

```
skip unless Y_open <= Y < Y_close
skip unless c is live and visible, and no order was founded for c earlier in this pass
skip if the orders serving c (S(o) = c, not ended) number >= realm_orders_max
skip if the orders founded in the world number >= world_orders_max
skip if an order not ended with charge ch already serves c
skip (ch 3) if an order not ended is sworn to that god and serves c
skip (ch 4) if an order is sworn to that lair; (ch 5) if an order is sworn to that artifact
F = the first candidate of founders(ch) (2.2) for c;  skip if none           // no draw
    (ch 6: the slayer H only, by 2.2's paragraph "Charge 6")
P = the seat place (5.1);                              skip if none           // no draw
skip if Q4 and quiet_events_left(c) = 0                                        // no draw
p = found_permille[ch]
if chance_pm(D(hist.orders.found; e, c, ch), p): found(ch, F, c, P, the entry)
```

The draw is per occasion, not per year: a quiet step does not scale p (an occasion is an event). (e, c, ch) is unique per world and each entry is drawn at most once, since each event is scanned once.

The caps and the one-order-per-charge rule are judged at a founding only (L-O3): an exile (6.1) may give a host a third order, or a second of one charge, and no rule forbids it.

### 4.3 found(ch, F, c, P, entry): the writes, in this order

1. o = `pantheon.next_faction_id()`; h = `monsters.next_site_id()` (when the seat is new, always at a founding); for fit 0 with no recorded reign, f = `figures.next_figure_id()`, else f = F's figure.
2. Names (4.6): the order's name and emblem, then the seat's name.
3. Append **`order_founded`** (136): year Y; region the seat's region; settlement the seat's settlement (0 for a wild seat); participants `order` o, `founder` f, `civilization` c, `site` h, `god` (ch 3), `guarded` (the shrine or temple of ch 3 when the entry has one; the lair of ch 4; role 6, named `guarded` by L-O1 since a role and a value may not share the key `charge`), `artifact` (ch 5), `foe` (ch 1, when not 0), `monster` (ch 6, the monster slain); values `charge` ch, `fit`, `record` 0 (1 for 4.4), `telling` = o mod 3; causes: e.
4. fit 0: `figures.found_order(ctx, f, c, the 136)`.
5. `monsters.open_site`: id h, kind 9, the seat's name, region, cell, settlement, `founder_civ` c, origin Y and the 136.
6. `pantheon.add_faction_seam`: id o, the name, kind 3, `subkind` ch, civ c, god (ch 3, else 0), founder f, seat h, `founded_year` Y, `founding_event` the 136, ending 0, status 1.
7. Open `sworn`(o, target) and `serves`(o, c), both with the 136. The target: c (ch 1 and 6), h (ch 2), the god (ch 3), the lair (ch 4), the artifact (ch 5).
8. `masters_[o]` = f; H(o) = h.

### 4.4 The record founding (step 8, after the entries; no draw)

At the first T4 or Q4 pass with Y >= Y_close in which the world has founded no order: c = among the live visible civilizations with a standing visible capital and a reign begun by Y (2.2 fit 0; integration reading 1: a realm without a begun reign is no candidate), the one whose population (sum of its standing visible settlements) is largest, then smallest id; none: wait. Then found(1, the ruler of c, c, P, entry) with w = c's ended war as a principal with the largest `end_event` (0 none; its other principal is the 136's `foe`), the seat by 5.1's whole chain for ch 1 (with w = 0 there is no region to try: cap(c) when free, else the most populous free town of c; integration reading 2), value `record` 1, cause: w's `end_event`, else c's founding event. Q4's budget applies (wait when it is 0). In T6 of E - 1 the record founding runs too when none was made, so every world with a live realm ends with at least one order (16 item 1). (Q-FA-04-4.)

### 4.5 Caps

`realm_orders_max` and `world_orders_max` (11.3) bound orders so that the census sees several orders per world but never a crowd; a realm whose orders ended may found again.

### 4.6 Names (stream 154 for orders, 155 for seats; P3-02 4.4's `NameRegistry` and the name filter)

Forms: for ch 3 the founding culture's `naming.order_holy_forms`, else its `naming.order_forms`; absent or empty, the tuning's `default_holy_forms` or `default_forms` (11.3, 11.4). Slots: `{emblem}` (an emblem of `emblems.<charge word>`), `{place}` (the seat's settlement name, or for a wild seat the region's name now through `RenamingSubsystem::name_now`), `{god}` (the god's name; holy forms only). The loop, the word-repeat test, the " of " / " at " fallback, the Roman numerals and the fatal message are FA-03 4.6 with FA-03a 1.6 item 2, with stream 154 and keys (o, t, 0) for the form and (o, t, 1) for the emblem, t = 0 .. 15. The order's emblem is the accepted attempt's emblem, drawn even when the form has no `{emblem}` slot. Fatal text: `history: orders: no name for order <o>`.

Seats: the culture's `naming.order_seat_forms`, else `default_seat_forms`, slots `{emblem}` (the order's emblem) and `{place}`; stream 155, keys (h, t, 0); the same fallbacks; fatal text `history: orders: no name for seat <h>`. Rebuilt and exiled seats are named the same way with their own site ids and the order's founding culture's seat forms (I-19). The test seam's culture forms are keyed by culture key (`OrderCultureForms::culture`) and mapped to culture ids at the first pass (I-20). Charge 6 uses `order_forms` (or `default_forms`) and `emblems.hunt`.

## 5. Seats

### 5.1 The seat place P at a founding

| ch | P |
| --- | --- |
| 1 | over the regions of `w.fought` in ascending id, the first whose owner is c and that holds a free town of c: the most populous free town of c in it; else cap(c) when it is a free town; else the most populous free town of c; else none |
| 2 | a wild seat in the battle's region r, which must be owned by c (else none): `height_cell(ctx, r, the cells of the open kind 9 sites, seat_spacing)`; else none (L-O5: history holds no `pass` table, so the pass's col cell is not read) |
| 3 | the settlement of the entry's site when it is not 0, owned by c and a free town; else cap(c) when it is a free town; else none |
| 4 | the entry's settlement when it is standing, visible, owned by c and a free town; else none |
| 5 | cap(c) when it is a free town; else the most populous free town of c; else none |
| 6 | as 5 |

A town seat stands on its settlement's cell (as temples and guild houses do), region the settlement's region. "Free town" (1) keeps at most one open order seat per settlement.

### 5.2 A new seat after a founding (6.1 exile, 6.2 rebuild)

In realm r: cap(r) when it is a free town; else the most populous free town of r; else none. Named by 4.6 with the new site id; `founder_civ` r; origin the 138 or 139 that opens it.

## 6. When the realm falls or the seat is lost

### 6.1 A realm fallen (step 3)

For each order o not ended and not keeping watch, ascending, whose served realm s is no longer alive (its `ended_year` is set; its ending event x, the civilization's `ending_event`):

```
watch_ok = H(o) is open and (H(o) is wild, or its settlement is not standing, or its settlement's owner is 0)
host     = 6.3's host for o and s (0 none)
W = (watch_ok ? fate.watch : 0) + (host != 0 ? fate.exile : 0) + fate.end
if W = fate.end: outcome = 2                                                   // no draw
else: u = D(hist.orders.fate; o, x, 0) mod W
      outcome = 0 when watch_ok and u < fate.watch;
                else 1 when host != 0 and u < (watch_ok ? fate.watch : 0) + fate.exile;
                else 2
```

Writes, in this order: for outcome 1, h' = `next_site_id()` and its seat place by 5.2 in the host (none: outcome 2 instead, decided before any write). Append **`order_bereft`** (139): region H(o)'s region, settlement H(o)'s settlement (0 wild); participants `order` o, `civilization` s, `former` H(o), `host` (outcome 1), `site` h' (outcome 1); values `outcome`, `telling` = (o + s) mod 3; cause x. Then close `serves`(o, s) with the 139, and:
- outcome 0 (**keeps watch**): the seat stays open to the end of history; `order_state_seam`(o, 5, ...).
- outcome 1 (**in exile**): `end_site_seam`(H(o), Y, the 139, 7); `open_site` h' (kind 9, in the host's town, origin the 139); open `serves`(o, host) with the 139; H(o) = h'; state 4 (or 1 when the host is `civ`(o), which cannot occur since that realm has fallen; reading O-R5).
- outcome 2 (**disbanded**): `end_site_seam`(H(o), Y, the 139, 7) when open; close `sworn` and every open `chapter` row of o with the 139; state 3 with `ended_year` Y, `ending_event` the 139, `ending` 3.

Q4: when `quiet_events_left(s)` is 0 the order waits for a later step (no draw), except in T6 of E - 1, where the budget does not apply (the record must be closed at E; FA-03 8's practice). An order keeping watch takes no further part in 6, 7 and 8; its chapters (9) stay until 9.2 closes them.

### 6.2 A seat lost while the realm lives (step 4; no draw)

For each order o not ended and not keeping watch, ascending, with served realm s alive and seat H(o) open:

| how | Condition (the first that holds) | Cause x | `taker` |
| --- | --- | --- | --- |
| 0 | town seat whose settlement is not standing | the settlement's `ruin_event` (0: its `owner_event`) | none |
| 1 | town seat whose settlement's owner is not s | the settlement's `owner_event` | the owner (none when 0) |
| 2 | wild seat whose region's owner is not s | the event that opened the region's current `region_control` row; with no owner, the event that closed s's last row there | the owner (none when 0) |

When none holds, nothing happens. Else: h' = `next_site_id()` and the seat place by 5.2 in s; `outcome` 0 (**rebuilt**) when a place exists, else 1 (**disbanded**). Append **`order_seat_lost`** (138): region H(o)'s region, settlement H(o)'s settlement (0 wild); participants `order` o, `civilization` s, `former` H(o), `site` h' (outcome 0), `taker`; values `how`, `outcome`, `telling` = (o + H(o)) mod 3; cause x (when x is 0, the order's latest event). Then `end_site_seam`(H(o), Y, the 138, **9**) (taken), and for outcome 0 `open_site` h' with origin the 138, H(o) = h'; for outcome 1 close `serves`, `sworn` and every open `chapter` of o with the 138 and set state 3 (`ending` 3). An ending event older than the seat's origin event waits (FA-02 7.1). Q4 as 6.1.

### 6.3 The host

For an order o whose served realm s fell: candidates are the live visible civilizations other than s and other than the realm named as `conqueror` or `taker` by x (when x names one), with a free town (5.2), in these classes, the first class that is not empty:

1. ch(o) = 3: those whose open faith (`DivineView::faith(c).faction`) has god `god`(o);
2. those of s's race;
3. those whose race is in friendship (band 2) with s's race (`DispositionView::band`), when the view is set.

The host is the most populous of the class (population as 4.4, then smallest id). No draw. (Design 9: "serve in exile with a friendly realm"; **simpler**: friendship read by race, faith or kin, not by alliance rows, which close when s falls.)

### 6.4 States at E

| `faction.status` | Meaning | Rows at E |
| --- | --- | --- |
| 1 | serving its founding realm | `serves`(o, `civ`(o)) in force |
| 4 | in exile | `serves`(o, host) in force, host != `civ`(o) |
| 5 | keeping watch | no `serves` row in force; the seat open; `sworn` in force |
| 3 | ended (`ending` 3 disbanded) | no row of o in force; seat ended |

## 7. Fighting beside the realm (step 5; a record, no effect)

For each battle b of the scan list, ascending, and each order o not ended and not keeping watch, ascending, founded before this step, whose served realm p is b's `winner` or `loser` (principals only):

```
r = H(o)'s region
skip unless b's region = r, or a region_border row joins b's region and r
war = b's war; skip if war = 0 or (o, war) is in fought_
skip if Q4 and quiet_events_left(p) = 0
append order_fought (137): region b's region, settlement 0; participants order o, civilization p,
    enemy (the other principal), master M(o, Y) when not 0;
    values won (1 when p is the winner), at_seat (1 when b's region = r), telling = (o + b) mod 3; cause b
add (o, war) to fought_
```

No draw. At most one 137 per order and war, so a long war near a seat gives one line.

## 8. Masters (step 6)

For each order o not ended and not keeping watch, ascending, with served realm s, whose master is dead (`masters_[o]` is 0 or not alive by `brief`) or was exiled (alive with `standing` status 2):

```
C = in this order: champion_of(s) (ch 3 only), then realm_hero(s) (2.2's fit 1 test);
    a figure that is M(o') of an order o' not ended is no candidate
skip if C is empty                                                             // no draw
skip if Q4 and quiet_events_left(s) = 0
p = master_permille (Q4: min(1000, p * L))
if chance_pm(D(hist.orders.master; o, 0, 0), p):
    f = the first of C
    append order_master (140): region 0, settlement 0; participants order o, figure f, civilization s;
        values fit (1 hero, 2 champion), telling = (o + f) mod 3;
        cause: figure_death_event(masters_[o]) when not 0, else the former master's exiled (82), else o's 136
    masters_[o] = f
```

At most one per order and step; (stream, year, key) is unique since a step has one year. A ruler is master only as founder (Q-FA-04-8).

## 9. Chapters across realms (orders sworn to a god)

### 9.1 Opening (step 7)

Design 9: "An order sworn to a god may cross realms where its god's story makes sense of it." For each order o of charge 3, not ended and not keeping watch, ascending, at most one opening per step:

```
n = o's open chapters; skip o if n >= chapter_max
for each civilization a ascending, live and visible, a != S(o), whose open faith's god = god(o),
        with cap(a) standing and visible, and no open chapter of o in a's settlements:
    skip if Q4 and quiet_events_left(a) = 0
    p = chapter_permille (Q4: min(1000, p * L))
    if chance_pm(D(hist.orders.chapter; o, a, 0), p):
        append order_chapter (141): region cap(a)'s region, settlement cap(a); participants order o,
            civilization a, settlement cap(a), god god(o); value telling = (o + a) mod 3;
            causes: DivineView::faith(a).event and o's 136, ascending, distinct
        open chapter(o, cap(a)) with it; stop for o this step
```

A chapter is a relation row, not a site (FA-00 4.4); P6 places its building.

### 9.2 Closing (step 2; no event, no draw)

For each open chapter row (o, u) of an order, ascending, the first that applies: u not standing: close with u's `ruin_event` (0: `owner_event`); u's owner is 0, or its open faith's god is not `god`(o): close with the event that opened the owner's current faith (`DivineView::faith(owner).event`) when that is later than the row's opening, else with u's `owner_event`. An ending event older than the row's opening waits (FA-02 7.1). A disbanded order's chapters close with its ending event (6.1, 6.2).

# Part 2. Carried items

## 10. Carried items

FA-00 3.4 assigns no item to FA-04 by name. Taken here:

| # | Item (source) | Handling |
| --- | --- | --- |
| 1 | FA-02 audit A2, the span of `DivineView::hidden_in`; FA-03 22 "chapters beside hidden cults" (to FA-04) | Not used: no rule here needs a hidden presence. Both stay open for FA-05 (23) |
| 2 | FA-03a audit A1: `chance_ppm` is a local copy in `guilds.cpp` of `chance_scaled` in `peoples.cpp` and `monsters_deep.cpp` | The orders need `chance_pm`; `chance_scaled`, `chance_pm` and `chance_ppm` move into one header `worldgen/src/history/chance.hpp` used by peoples, monsters, guilds and orders. Same formula; no world byte changes from the move (a test compares the three old call sites) |
| 3 | FA-00 8, FA-04 row: the Markers group's `Order seats` box, glyph 26, order hover, orders in the Factions tab | 14.4 |
| 4 | Test entries near their timeouts (FA-02 25, FA-03 25 item 16) | FA-04 adds tests only to its own entries (19.1); nothing to `-guilds*`, `-faiths*`, `-figures*`, `-artifacts*`, `-pantheon*`, `-vassalage*` or `-other` |

# Part 3. Data and catalogue

## 11. Streams, data and tuning

### 11.1 Streams (appended to `core/streams.hpp` after the 152nd, in this order; 158 in all)

| # | Stream | Key (a, b, k) | Year | Drawn |
| --- | --- | --- | --- | --- |
| 153 | `hist.orders.found` | (e, c, ch), ch 1 to 6 | Y | once per occasion entry that passes 4.2's tests (4.2); a hunt entry is keyed (the 88, its slayer, 6) |
| 154 | `hist.orders.name` | (o, t, 0), (o, t, 1) | Y | at the founding, t = 0 .. 15 as needed (4.6) |
| 155 | `hist.orders.seat_name` | (h, t, 0) | Y | per seat, h its site id (4.6) |
| 156 | `hist.orders.fate` | (o, x, 0) | Y | once per order whose served realm fell, when more than the end is possible (6.1) |
| 157 | `hist.orders.master` | (o, 0, 0) | Y | once per order with a vacant mastership and a candidate per step (8) |
| 158 | `hist.orders.chapter` | (o, a, 0) | Y | once per eligible order and realm per step, until one opens (9.1) |

Each (stream, year, key) is drawn at most once: 153's e is scanned once; 156's x ends the service it is drawn for; 157 and 158 run in T4 and Q4 only, one step per year there.

### 11.2 Data

No new data kind. Culture field (11.4) and tuning (11.3) only. `p3_data_reference.py` learns both.

### 11.3 `history.orders` (new fixed id of kind `history`; `game/data/history/orders.toml` and both fixture roots)

Every field required unless marked optional. "Default" is the code default of a hand-made tuning; with `enabled` 0 nothing happens (I0, 16 item 14). The "Shipped" column holds the values of `game/data/history/orders.toml` as merged: round 1 of the calibration set every field but `found_permille.border` and `hunt`, round 2 set those two (`docs/reviews/fa-04-calibration.md`; round 2 changed border from 450 to 250 and hunt from 900 to 1000, and kept `realm_orders_max` at 2, since a larger cap adds ruler-founded orders and lowers OR3). The fixture data roots `worldgen/tests/data/geo` and `geo-small` hold a copy of the shipped `orders.toml` and `report.toml` (they mirror `game/data`), as does the in-memory listing `p3_01_history_data.hpp` (`ORDERS_TOML`, `add_order_files()`); the shared zero tuning `p503api::figures_zero_of` sets `enabled` 0.

| Field | Type | Shipped | Default | Rule |
| --- | --- | --- | --- | --- |
| `enabled` | int(0, 1) | 1 | 0 | all |
| `open_permille`, `close_permille` | int(0, 1000), open < close | 200, 800 (Paul's guild windows, Q-FA-03-7; Q-FA-04-5) | 0, 1000 | 4.2, 4.4 |
| `great_war_battles` | int(1, 1000) | 3 (calibrated in 3 to 8) | 1 | 1 |
| `great_war_years` | int(1, 10000) | 40 (calibrated in 15 to 60) | 1 | 1 |
| `found_permille` | record {border, pass, holy, horror, relic, hunt} int(0, 1000) | 250, 1000, 400, 1000, 600, 1000 | all 0 | 4.2 |
| `founders` | record {border, pass, holy, horror, relic, hunt}, each a list of 1 to 3 distinct words of `ruler`, `hero`, `champion`; `hunt` 1 or 2 words of `hero`, `champion` | as 2.1: border [`hero`, `champion`, `ruler`], pass [`hero`, `ruler`], holy [`champion`, `hero`, `ruler`], horror [`hero`, `ruler`], relic [`hero`, `champion`, `ruler`], hunt [`hero`, `champion`] | all [`ruler`], hunt [`hero`] | 2.2 |
| `realm_orders_max` | int(1, 8) | 2 | 1 | 4.2 |
| `world_orders_max` | int(1, 64) | 12 | 1 | 4.2 |
| `seat_spacing` | int(0, 200) | 30 (as towers, P5-04a) | 0 | 5.1 |
| `fate` | record {watch, exile, end} int(0, 1000) | 600, 300, 100 | 0, 0, 1000 | 6.1 |
| `master_permille` | int(0, 1000) | 100 | 0 | 8 |
| `chapter_permille` | int(0, 1000) | 5 | 0 | 9.1 |
| `chapter_max` | int(0, 16) | 3 | 0 | 9.1 |
| `emblems` | record {border, pass, holy, horror, relic, hunt}, each a list of 4 to 32 strings | 11.5 | none (required) | 4.6 |
| `default_forms`, `default_holy_forms`, `default_seat_forms` | lists of 1 to 9 strings | 11.5 | none (required) | 4.6 |

Data checks (P3-01's form, messages exact): `orders_window`: `orders open_permille <a> is not below close_permille <b>`; `orders_founder`: `orders founders <charge> word <w> is unknown` (also for a repeated word, and for `ruler` in `founders.hunt`); `orders_form_emblem`: `orders default form "<form>" has no {emblem}` (each of `default_forms` and `default_seat_forms`); `orders_form_god`: `orders default holy form "<form>" has no {god}`; `orders_fate`: `orders fate end is 0` (when `enabled` is 1; O-R6). `founders.hunt` has no count message of its own: a third distinct word can only be `ruler`, which `orders_founder` refuses, so both sides give that message (integration part 1b, reading 2). Forms follow FA-03 10.2's grammar with the slots `{emblem}`, `{place}`, `{god}` (`{god}` only in holy forms), each at most once.

**Fixture tunings** (in memory and under `worldgen/tests/data/orders/`, written by the reference's `fixtures` command): **`orders-small`**: shipped with `open_permille` 50, `close_permille` 900, `great_war_battles` 1, `great_war_years` 1, every `found_permille` 500 (`hunt` included), `master_permille` 500, `chapter_permille` 300, `world_orders_max` 24, so that every charge, fate, master and chapter path occurs in a 512 world; **`orders-forced`**: `orders-small` with every `found_permille` 1000 and `fate` {watch 1000, exile 1000, end 1}; **`zero`**: shipped with `enabled` 0.

### 11.4 Culture fields (optional; `naming`)

| Field | Type | Meaning |
| --- | --- | --- |
| `order_forms` | list of 0 to 9 strings, each with `{emblem}` | names of orders of charges 1, 2, 4, 5 and 6 |
| `order_holy_forms` | list of 0 to 9 strings, each with `{god}` | names of orders of charge 3 |
| `order_seat_forms` | list of 0 to 9 strings, each with `{emblem}` | seat names |

Absent or empty: the tuning's defaults. Checks: `culture <key> order form "<form>" has no {emblem}`, `culture <key> order holy form "<form>" has no {god}`, `culture <key> order seat form "<form>" has no {emblem}`.

### 11.5 Shipped forms and emblems (names are taste; the critic reads them)

| Culture | `order_forms` | `order_holy_forms` | `order_seat_forms` |
| --- | --- | --- | --- |
| human | `The Order of the {emblem}`, `The Knights of the {emblem}`, `The Brotherhood of the {emblem}` | `The Knights of {god}`, `The Order of {god}` | `The Commandery of the {emblem}`, `{emblem} Keep` |
| elven | `The {emblem} Wardens`, `The Wardens of the {emblem}` | `The Wardens of {god}` | `The {emblem} Watch`, `The Bower of the {emblem}` |
| dwarven | `The Oath-Guard of the {emblem}`, `The {emblem} Oathguard` | `The Oath-Guard of {god}` | `The {emblem} Gatehall`, `The Oathhall of the {emblem}` |
| faerie | `The Thorn Wardens of the {emblem}`, `The {emblem} Briarguard` | `The Thorn Wardens of {god}` | `The {emblem} Thicket`, `The Hollow of the {emblem}` |
| goblin | `The Sworn Band of the {emblem}`, `The {emblem} Sworn` | `The Sworn of {god}` | `The {emblem} Redoubt`, `The Den of the {emblem}` |
| orcish | `The Sworn Band of the {emblem}`, `The Chief's Blades of the {emblem}` | `The Blades of {god}` | `The {emblem} Stockade`, `The War Hall of the {emblem}` |

Tuning defaults: `default_forms` = `The Order of the {emblem}`, `The Sworn of the {emblem}`; `default_holy_forms` = `The Order of {god}`; `default_seat_forms` = `The Hall of the {emblem}`, `{emblem} Keep`.

Emblems (twelve each): border `Grey Tower`, `Iron Gate`, `Long Wall`, `Red Rampart`, `Watchfire`, `Shield Wall`, `Broken Lance`, `Silver Bastion`, `Last Stand`, `Stone March`, `High Beacon`, `Sable Hound`; pass `Cold Col`, `High Road`, `Narrow Way`, `Eagle Gate`, `Snow Crown`, `Stone Stair`, `Windward Path`, `Hidden Saddle`, `Grey Notch`, `Iron Pass`, `White Ridge`, `Mountain Door`; holy `Sacred Flame`, `White Lamp`, `Golden Bell`, `Seventh Seal`, `Open Hand`, `Holy Spring`, `Silver Chalice`, `Morning Hymn`, `Blessed Shield`, `Bright Altar`, `Kneeling Knight`, `Pilgrim Staff`; horror `Sealed Gate`, `Deep Watch`, `Iron Seal`, `Last Door`, `Black Chain`, `Unsleeping Eye`, `Buried Dark`, `Stone Ward`, `Barred Deep`, `Silent Lock`, `Ninth Bolt`, `Long Vigil`; relic `Kept Flame`, `Golden Key`, `Hidden Crown`, `Silver Casket`, `Holy Relic`, `Ancient Oath`, `Sleeping King`, `Guarded Hoard`, `Bright Gem`, `First Blade`, `Old Charter`, `Faithful Hand`; hunt `Hunting Horn`, `Black Arrow`, `Slain Wyrm`, `Broken Fang`, `Red Spear`, `Silver Boar`, `Grey Falcon`, `Long Bow`, `Watchful Hound`, `Iron Snare`, `Burning Lair`, `Wolfsbane`. (The fixture roots and the test seam's tuning gain the same `hunt` lists.)

## 12. Event kinds and templates

### 12.1 Catalogue (appended after 135; caused 1 for every kind; charged civilization = the first civilization role)

| id | key | region | settlement | roles (seq: role, type, min-max) | values (seq: key, range) |
| --- | --- | --- | --- | --- | --- |
| 136 | `order_founded` | 1 | 2 | 1 `order` faction 1-1; 2 `founder` figure 1-1; 3 `civilization` civ 1-1; 4 `site` site 1-1; 5 `god` god 0-1; 6 `guarded` site 0-1 (L-O1); 7 `artifact` artifact 0-1; 8 `foe` civ 0-1; 9 `monster` monster 0-1 (r2) | 1 `charge` 1-6; 2 `fit` 0-2; 3 `record` 0-1; 4 `telling` 0-2 |
| 137 | `order_fought` | 1 | 0 | 1 `order` faction 1-1; 2 `civilization` civ 1-1; 3 `enemy` civ 1-1; 4 `master` figure 0-1 | 1 `won` 0-1; 2 `at_seat` 0-1; 3 `telling` 0-2 |
| 138 | `order_seat_lost` | 1 | 2 | 1 `order` faction 1-1; 2 `civilization` civ 1-1; 3 `former` site 1-1; 4 `site` site 0-1; 5 `taker` civ 0-1 | 1 `how` 0-2; 2 `outcome` 0-1; 3 `telling` 0-2 |
| 139 | `order_bereft` | 1 | 2 | 1 `order` faction 1-1; 2 `civilization` civ 1-1; 3 `former` site 1-1; 4 `host` civ 0-1; 5 `site` site 0-1 | 1 `outcome` 0-2; 2 `telling` 0-2 |
| 140 | `order_master` | 0 | 0 | 1 `order` faction 1-1; 2 `figure` figure 1-1; 3 `civilization` civ 1-1 | 1 `fit` 1-2; 2 `telling` 0-2 |
| 141 | `order_chapter` | 1 | 1 | 1 `order` faction 1-1; 2 `civilization` civ 1-1; 3 `settlement` settlement 1-1; 4 `god` god 1-1 | 1 `telling` 0-2 |

Settlement flag 2 means the event's settlement may be 0 (a wild seat), as kind 90. Charged civilization: 136 the founding realm, 137 the served realm, 138 the served realm, 139 the fallen realm, 140 the served realm, 141 the realm of the chapter. **Browser** (amends P4-05 4.4, FA-03 11.1): kinds 136 to 141 join group 11 `factions`; `ALL_GROUPS` stays 0xFFF. `event_symbol` plain. Milestones (P3-07 24.5 `own`): 136 for its `civilization`; 139 for its `host` when outcome 1.

### 12.2 Templates and salience (data, `history.report`; words are taste, the structure is not)

`{order}` renders the faction's name; `{x:all}` renders an optional role or nothing (as kind 82's `{host:all}`); a two-word choice renders word 1 for value 1 and word 2 otherwise; longer choices index from 0 (P3-04 8.4).

| Kind | Sal. | Summary? | Template |
| --- | --- | --- | --- |
| 136 | 60 | yes | `{record?At the close of an age of wars, \|}{charge?\|\|where its people had held the pass, \|hallowed by the favour of its god, \|above the sealed deep, \|to keep a treasure of the realm, \|}{founder} of {civilization} founded {order}{charge?\|, sworn to the realm\|, sworn to hold the pass\|, sworn to \|, sworn to keep the horror bound\|, sworn to guard \|, sworn to hunt what preys on the realm, having slain }{god:all}{artifact:all}{monster:all}{foe:against}, {telling?with its seat at\|raising its hall at\|and raised} {site}.` |
| 137 | 15 | no | `{order} {won?fought beside\|stood in vain with} {civilization} against {enemy}{master:under}{at_seat?, beneath the walls of its seat\|}.` |
| 138 | 45 | yes | `{order} lost {former}{how? to ruin\| to the enemy\| with its land}{outcome?, and was disbanded\|, and raised a new seat at }{site:all}.` |
| 139 | 55 | yes | `When {civilization} fell, {order} {outcome?kept its watch at\|left\|was disbanded at} {former}{outcome?\| for exile with \|}{host:all}.` |
| 140 | 25 | no | `{@causes:figure_died=the death of its master,fell_in_battle=the fall of its master,hero_slain=the fall of its master\|After \|, }{figure} {fit?the hero\|the champion} took up the mastery of {order}.` |
| 141 | 20 | no | `{order} {telling?opened a chapter house in\|was welcomed in\|came to} {settlement} of {civilization}, where {god} was worshipped.` |

(These are the templates as built, L-O4. The renderer refuses a role inside a choice word, so every role stands outside the choice, an optional role in the form `all`, which renders nothing when absent, and the choice words carry the spacing (reading O-R7, settled). The `charge` choices have seven words, index 0 unused. The two-word `outcome` choice of 138 renders word 1 for value 1, disbanded; the three-word `outcome` choices of 139 index from 0. The openers are lower case, since the renderer capitalises a sentence's first letter. A record founding is always of charge 1, so the border opener is empty and the war is named by its foe (`, sworn to the realm against the Kingdom of Edod`); `{civilization:under}` is dropped, since it repeated a ruler founder; 137 uses `{master:under}` (" under <master>") and 138 leaves the taker out of the text (it stays a participant and a link). Charge 6 names the monster slain; its slaying (88) stands in the chronicle just before.) **No dull stream**: 137 at most once per order and war; 140 and 141 are not summary candidates and not companions.

**Summary pins** (amends FA-03a 4.2): after the pinned guild events, the floor gains P_O, each added while |P_O| < `SUMMARY_ORDER_PINNED` (6, `digest.hpp`): every 139, ascending id; every 136 with `fit` 1 or 2, ascending; every 138 with `outcome` 1, ascending. Other 136 and 138 compete by salience. No units; the budget B is unchanged and the floor counts toward it.

Samples (illustrative names): `Aldred II of the Kingdom of Harl founded the Order of the Grey Tower, sworn to the realm against the Duchy of Esk, with its seat at Harl March Commandery.` / `Where its people had held the pass, Thrain Wyrmbane of the Hold of Durn founded the Oath-Guard of the Cold Col, sworn to hold the pass, and raised The Cold Col Gatehall.` / `Ulric of the Kingdom of Harl founded the Order of the Black Arrow, sworn to hunt what preys on the realm, having slain Grimtooth, raising its hall at Harl.` / `When the Kingdom of Harl fell, the Order of the Grey Tower left Harl March Commandery for exile with the Duchy of Esk.` / `When the Hold of Durn fell, the Oath-Guard of the Cold Col kept its watch at The Cold Col Gatehall.`

## 13. Schema 19 and reader checks

### 13.1 Schema 19 (hard rule 7)

- **No DDL change.** No table or column is added; the empty world stays **55 pages**, and its bytes change (`PRAGMA user_version`, `meta.schema_version`), so `p0-worlds.txt` is re-recorded.
- **Codes**: `faction.kind` **3** order; `faction.subkind` for kind 3 the charge 1 to 6 (6 `hunt`, r2); `faction.status` **4** in exile, **5** keeping watch (kind 3 only); `faction.ending` **3** disbanded (kind 3 only); `site.kind` **9** order seat (`settlement` its town or 0 in the wild, `founder_civ` the realm it served at the opening, `monster` 0, `origin_event` a 136, 138 or 139; `ending` 0 open, 7 abandoned by a 139 with `outcome` 1 or 2, **9** taken by a 138 whatever its outcome); `relation.kind` **`sworn`** (a = a faction of kind 3, type 7; b = a civilization 3 (charges 1 and 6), god 2, site 9 or artifact 10 by charge (2.1; the generic relation check of `digest_tables.cpp` admits `b_type` 10, D-6); opened by its 136; closed by the order's disbanding event, else open at E) and **`serves`** (a = a faction of kind 3, type 7; b = a civilization, type 3; opened by a 136 or a 139 with `outcome` 1; closed by a 138 with `outcome` 1 or a 139); **`chapter`** (FA-03) also admits a = a faction of kind 3, opened by a 141 and closed as 9.2 or by the disbanding event.
- `SCHEMA_VERSION`, `PRAGMA user_version` and `meta.schema_version` become **19**; readers refuse 18 (`world schema version 18, this build reads 19`).
- `docs/specs/schema.md`: section 5's row "18 -> 19 with generator 0.39.0 (FA-04): faction.kind 3 order with subkind the charge 1 to 6; faction.status 4 in exile, 5 keeping watch; faction.ending 3 disbanded; site.kind 9 order seat; site.ending 9 taken; relation kinds sworn and serves; relation chapter admits orders; event kinds 136 to 141; no DDL change; the empty world stays 55 pages; readers refuse 18. Proposals 'Schema 19: knightly orders (FA-04)'"; the text on `faction` and `site`; section 6's rows of 136 to 141. The proposals entry is added by the lead at merge.

### 13.2 Checks (one function `order_tables_problem` in `worldgen/src/history/order_checks.cpp`, called by both readers after `guild_tables_problem`, so both give the same first error; forms and message prefixes as FA-03 12.2; value ranges and role counts first by the generic checks)

Order: the faction rows of kind 3 in id order (O1, O2), the `sworn` rows in key order (O3), the `serves` rows (O4), the `chapter` rows of orders (O5), the kind 9 sites in id order (O6), then the events 136 to 141 in id order (O7 to O12), then O13.

| # | Check | Reason text |
| --- | --- | --- |
| O1 | a faction of kind 3: subkind 1 to 6; god != 0 exactly when subkind is 3; founder the 136's `founder`; seat a kind 9 site whose `origin_event` is the `founding_event`; `founding_event` a 136 naming it as `order`, of year `founded_year`, with `charge` = subkind | `order fa<k> columns do not fit its founding` |
| O2 | status 1, 3, 4 or 5; status 3 exactly when ending 3, with `ending_event` a 138 (`outcome` 1) or 139 (`outcome` 2) naming it and `ended_year` its year; else ending 0, `ended_year` NULL, `ending_event` 0. FA-03's G3 amended: kinds 1 to 3 allowed, two orders may share a subkind | `order fa<k> state does not fit its events` |
| O3 | a `sworn` row: a a faction of kind 3, exactly one per order; `since_event` its 136; b of the type and id 2.1 gives (the 136's `civilization` for charges 1 and 6, `site`, `god`, `guarded` or `artifact`); open, or closed by the order's ending event | `sworn row of fa<k> does not fit its oath` |
| O4 | a `serves` row: b_type 3; `since_event` a 136 naming a and b as `civilization`, or a 139 with `outcome` 1 naming a and b as `host`; closed only by a 139 naming a and b as `civilization` or a 138 with `outcome` 1; rows of one order never overlap, judged by event ids (`since_event <= e < until_event`), since in E - 1 the T4 and T6 passes share a year (I-9; so also O8 and O11's "in force at its year") | `serves row of fa<k> does not fit its events` |
| O5 | a `chapter` row of an order: a of charge 3; `since_event` a 141 naming a and b; `until_event` as FA-03 G6 (amended for orders: or the event that opened the owner's faith, a `cult_founded`, `cult_adopted` or `faith_changed`, or the order's ending event; I-8) | `order chapter since_event <e> does not open it`; a bad `until_event`: `order chapter until_event <e> does not close it` |
| O6 | a kind 9 site: `origin_event` a 136, 138 or 139 naming it as `site`; for a seat opened by a 136, `settlement` that event's settlement; for one opened by a 138 or 139 (which stand at the former seat), `settlement` != 0 (5.2 places it in a town; L-O2); ending 0, or 7 with `ending_event` a 139 with `outcome` 1 or 2 naming it as `former`, or 9 with `ending_event` a 138 naming it as `former`; `ended_year` that event's year | `order seat si<id> does not fit its events` |
| O7 | every 136: `fit` 0 with a founder of role 1, 1 with role 4, 2 with role 6, the founder's `civ` = `civilization`; `god` present exactly when `charge` is 3; `artifact` present exactly when 5; `monster` present exactly when 6; `foe` only when 1; exactly one cause; with `charge` 6: `fit` 1 or 2, and the cause a 88 whose `hero` is the `founder`, whose `slayer` is the `civilization` and whose `monster` is the `monster` | `order_founded e<id> and its order disagree` |
| O8 | every 137: a `serves` row of the order to `civilization` in force at its year; its cause a battle naming `civilization` and `enemy` as `winner` and `loser` (`won` 1 when `civilization` is the winner); no other 137 of the order cites a battle of the same war | `order_fought e<id> and its battle disagree` |
| O9 | every 138: its `former` is a kind 9 site ended with 9 by it; `site` present and opened by it exactly when `outcome` is 0; with `outcome` 1 the order ends by it | `order_seat_lost e<id> and its seat disagree` |
| O10 | every 139: `civilization` has `ended_year` <= its year and a `serves` row of the order to it closes by it; `outcome` 1: `host` and `site` present, the site opened by it, a `serves` row to the host opened by it; `outcome` 0: neither, and `former` is open at E; `outcome` 2: the order ends by it | `order_bereft e<id> and its rows disagree` |
| O11 | every 140: `figure` of role 4 (`fit` 1) or 6 (`fit` 2) and of `civilization`, alive at its year; a `serves` row of the order to `civilization` in force at its year | `order_master e<id> and its figure disagree` |
| O12 | every 141: the order is of charge 3 and `god` is its god; `settlement` owned by `civilization` at its year (census, as FA-03 F-I10); it opens exactly one `chapter` row | `order_chapter e<id> and its row disagree` |
| O13 | status at E agrees with 6.4: 1 with a `serves` row in force at E to `civ`, 4 to another realm, 5 with none and the seat open | `order fa<k> status <s> does not fit its rows at the end` |

**Amended existing checks**: P5-06 8.5 accepts a ruler's `start_event` of kind 136 (as 119); V13 (`artifact_checks.cpp`) refuses a death that cites a 136, and kind 136 joins its deed list (L-O7); the generic relation check admits `b_type` 10 (D-6); the guild counts of FA-03 (the `[guilds]` count, the realm `guilds:` line, the digest's guild statistics, `Timeline::chapters_at`) read `chapter` rows of guilds (faction kind 2) only (I-15); P5-02 11.4's site checks and the shared site check of `monster_tables_problem` accept kind 9 (origin kinds 136, 138, 139; ending 0, 7 or 9); FA-03 G3 as O2 says; FA-03 G4 to G6 apply to `chapter` rows of guilds only (a of kind 2). The checks of the older tests and references amended in integration (L-O10, the busy count, and others; no reader of the library changed for them) are in 19.4.

# Part 4. Report and viewers

## 14. Report v20, timeline, browser, markers, viewer, the 3D track

### 14.1 History report (amends P3-07; new section for v20)

1. Header **`# worldgen history v20`** at both levels.
2. **`[orders]`** (new block directly after `[guilds]`):
   ```
   [orders]
   orders: <n> (by rulers <a>, heroes <b>, champions <c>[; at the close of the age <r>]); at E serving <s>, in exile <x>, keeping watch <w>, disbanded <d>; seats lost <l>; masters <m>; chapters at E <k>
     fa<id> <name> (<charge word>): founded <year> e<id> by f<id> <name> (<fit word>) for c<id> <name>; sworn to <tag> <name>; seat si<id> <name>[ in s<id> <name>]; <state>[; masters f<id> <name>[, ...]][; chapters at E <k>: c<id> <name>[, ...]]
   ```
   Charge words: `border`, `pass`, `holy`, `horror`, `relic`, `hunt`. The seat named is the order's open seat at E, else its last one (I-13). A hunt order's line has the same form (sworn to `c<id>`); its monster is named in its founding sentence only. Fit words: `a ruler`, `a hero`, `a champion`. `<tag>` is `c<id>`, `si<id>`, `g<id>` or `ar<id>`. `<state>`: `serving c<id> <name>`, `in exile with c<id> <name> since <year>`, `keeping watch since <year>`, `disbanded <year> e<id>`. `[; at the close of the age <r>]` only when r > 0. **Full**: every order in faction id order, and after each order line one line per seat it held, `    si<id> <name> <from>-<to or E> (<ending word or open>)`. **Summary**: every order line, without the seat lines. `orders: none` when no order exists. All references are segments (P4-05). **`chapters at E <k>: ...`** (integration part 2, a reading the lead accepted; the reference follows the C++): one entry per open chapter row of the order at E, naming the owner of the chapter's town, in settlement order; a realm that holds two chapters of the order is named twice. `<k>` counts the chapter rows.
3. **`[civilizations]`**: after `guilds:`, `  orders: fa<id> <name> (<charge word>)[, ...][; sworn to it: fa<id> <name> (<state word>)[, ...]]`: the orders serving the realm at E (or in its last year), ascending; then, when any exists, the orders of charge 1 or 6 sworn to it that, at the same year, neither serve it nor have ended (L-O9: an order serving an ended realm in its last year is listed once, in the serving list, not again after `sworn to it:`); with no serving order the line reads `  orders: sworn to it: ...` (I-11). Printed only when not empty; tagged segments.
4. **`[sites]`**: a seat line, indented as the block's other lines, `si<id> <name>: seat of <order name> (fa<k>)` with the block's usual tail; ending words `abandoned` (7) and `taken` (9, new).
5. **`[figures]`**: a ruler who founded an order with fit 0 shows `founded fa<id> <name>` in its deed list (I-12), after its corruptions and before a casting out.
6. **Chronicle**: the templates of 12.2; summary candidates 136, 138, 139; pins as 12.2.
7. **`[stats]`** (full; appended after FA-03a's guild stats, in this order): `orders_founded`, `orders_by_charge` (`<c1>/.../<c6>`, six counts, charge c at index c - 1), `orders_by_fit` (`<f0>/<f1>/<f2>`), `orders_record`, `orders_at_end` (`<serving>/<exile>/<watch>/<disbanded>`), `order_fates` (`<watch>/<exile>/<disbanded>` of 139), `order_seats_lost` (`<rebuilt>/<disbanded>` of 138), `orders_fought`, `order_masters`, `order_chapters_opened`, `order_chapters_at_end`, `order_events` (136 to 141), `order_summary_pinned`. Printed always, zero when the catalogue lacks the kinds.
8. **Length**: the default summary median at most **770** lines on each sample (FA-03a: 699, 699). Measured: 704.5 on seeds 0 to 99 and 709.5 on 100 to 199 (OR10).
9. **`[pantheon]`** (a defect fixed in integration part 2; report text only, no world byte): the god line's `; cult fa<id> <name>` names the god's latest faction of kind 1 in id order (`cult_of_god` in `history_report.cpp`), never an order sworn to the god (P5-08 10 item 2 names the cult). Before the fix a holy order was printed as its god's cult (`civs4` seeds 0, 3, 7, 12 and `hist-dense`).

### 14.2 Timeline (amends P4-01)

From the `faction`, `site` and `relation` rows and the events (in force: since <= Y < until):

```cpp
std::vector<std::int64_t> orders_at(std::int64_t year) const;                          // founded by year, not ended before it (an order is listed in its ending year); ascending
std::int64_t order_charge_of(std::int64_t faction) const;                              // subkind; 0 not an order
std::int64_t order_seat_at(std::int64_t order, std::int64_t year) const;               // site, 0 none
std::int64_t order_serves_at(std::int64_t order, std::int64_t year) const;             // civilization, 0 none
std::int64_t order_master_at(std::int64_t order, std::int64_t year) const;             // figure, 0 none (1's M; alive as born <= Y < died, as figures_alive)
std::vector<std::int64_t> order_chapters_at(std::int64_t order, std::int64_t year) const;  // settlements
std::vector<std::int64_t> orders_in(std::int64_t settlement, std::int64_t year) const;  // orders with a seat or chapter there
```

Library: `std::string_view order_charge_word(std::int64_t)` (1 to 6: `border`, `pass`, `holy`, `horror`, `relic`, `hunt`; the browser, the Factions tab and the hover text take the word from it, so the viewer needs no change for charge 6), `order_state_word(std::int64_t status)` (`serving`, `in exile`, `keeping watch`, `disbanded`). `following_word_at` returns nothing for kind 3; `sites_existing` and `site_at` include kind 9. Dumps D(Y) gain `order <o> <seat> <serves> <master>` per order in force and `ochapter <o> <u> <since>`, ascending.

### 14.3 Browser (amends P4-05)

Group 11 as 12.1. An order (type 7, kind 3) is selectable; its block is its `[orders]` line at full with its seat lines, through a public **`BrowserIndex::faction_block`** that serves cults, guilds and orders (closes FA-03 25 item 15; `cult_block` stays as a name for it). `civilization_block` gains the `orders:` line of 14.1 item 3. `search` finds orders by name after the guilds. `EventFilter` gains no field.

### 14.4 Markers and viewer (viewer engineer)

- **Markers** (amends P4-04; as built): glyph **26 `order seat`** (`MarkerOptions::order_seats`, the Markers group's `Order seats` box, on by default). A town seat at the free corner (+7, +7) of its settlement; a wild seat on its own cell. Draw order from the bottom as FA-03 9 item 1 with order seats between guild houses and artifacts: ... shrines and temples, guild houses (25), **order seats (26)**, artifacts, towers. The glyph: a shield on a 3-cell grid (filled from dx -1 to 1, dy -2 to 1, the point at (0, 2); inked at its edge, read as: every cell outside the shield at Chebyshev distance 1 is ink (I-10); then the halo rule; `p4_markers_reference.py --version 0.39.0` holds the same reading); fill `MARKER_ORDER_SEAT` (80, 110, 170). Glyph cache slot 31 (the viewer engineer widens the cache when it is full). `SiteMarker` gains kind 9; `markers_at` returns it; a seat ended with 9 or 7 is not drawn after its ending year.
- **Hover** (as built): seat `<name> (seat of <order>), since <year>`; for a watch `, keeping watch`; a seat drawn in its ending year adds `, taken in <year>` (ending 9) or `, abandoned in <year>` (7) in place of the watch; settlement hover appends `, orders: <name>[, <name>]` from `orders_in`, after the guilds; territory hover unchanged.
- **Factions tab** (as built): the tab has two sections with heading rows, `Guilds` then `Orders` (a section is left out while empty); the `Orders` section, following the shown year, lists each order founded by then (a disbanded one too, with the state `disbanded`) with its charge (`<word> order`), state (`serving`, `in exile`, `keeping watch`, `disbanded`, derived from `order_serves_at` and the order's `ended_year`), founding year, and child link rows: founder, oath (the `sworn` row's b), seat (with its town), served realm, master and chapter towns; selecting an order frames its seat's town and its chapter towns in gold. A search result of an order reads kind `order`. The marker key row and box are `order seat` and `Order seats`.
- **Headless checks** (as built): **O0** (`--expect-orders`): at the present the tab's Orders section lists every order founded by then, in id order, each row with its charge, state, year and links; no Orders section the year before the first founding; following an order's link selects it (its events with its 136, its `[orders]` line, the gold frames); searching its name lists it as kind `order`; a standing town with an order names it in its hover; the first seat at the present has glyph `order seat`, its fill, its offset and its hover, and (main world) glyph 26's pixels equal `worldgen-cli render --markers`'s; the Order seats box removes the seat entries and key row, follows Sites, and restores them. **O1** (`--expect-order-exile`): for the first 139 with `outcome` 1, the order's row the year before and in its year (state, served realm, seat), the new seat's hover, and the sentence links the host. **O2** (`--expect-order-watch`): an order keeping watch at the present shows `keeping watch` and its seat is drawn with `, keeping watch`. **O3** (`--expect-seat-lost`, added): a 138 (a rebuilt one first): the former seat drawn the year before, the new seat in its year with its hover and on the order's row in place of the former, or for outcome 1 the order disbanded. **O4** (`--expect-order-chapter`, added): a 141 in a standing town: the town on the order's row in its year and not the year before, and named in its hover. **M23**: where a seat and a guild house share a pixel the seat is drawn; where a seat and an artifact share one the artifact is; the viewer's draw layers agree. **B20 and B21**: the group `factions` lists the events of kinds 132 to 141. M7 expects the `, orders: ...` part of a standing town's hover.
- **Check worlds** (as built, all at 512 on `game/data`; `gdext/README.md`, "Headless check", and `gdext/cmake/headless_check.cmake`): seed **270** the real world (O0, O3; it replaces seed 119, which has no guild driven out or return at 0.39.0); seed **368** the depths and vassal world (O2, O4); seed **282** the pantheon world (G0 to G2, O1); seed **402** the library world (M12). `gdext-terrain-check` keeps seed 43.
- **The 3D track** reads history through `MarkerIndex`, `Timeline` and the colour API. It is told: `MarkerIndex` gains site kind 9 (an order seat: a fortress in the wild or a chapter house in its town, built in its race's kit, which the preview may draw); `Timeline` gains the reads of 14.2; the colour API is unchanged. A wild seat is a place off any settlement; whether the terrain levels a pad under it is the 3D track's choice. `gdext-terrain-check` (seed 43 at 512) must stay green in this branch.

# Part 5. Targets, tests

## 15. For P6 and the runtime

| Who | Reads | From |
| --- | --- | --- |
| P6 site plans | a fortress or chapter house for every open kind 9 site at E, in the race's kit; a ruined seat for each seat ended with 9; a chapter house in each town holding an order's chapter | sites of kind 9, `chapter` rows of orders at E |
| P6 quest hooks | an order keeping watch at a ruin or a lone fortress; an order in exile sworn to a fallen realm; a seat taken; an order sworn to a lost relic or a sealed horror | 139, 138, `sworn` and `serves` rows, the artifact's holding, the lair |
| Enrichment (design 9 order lines, on demand) | founder, founding, oath, seat, masters, battles fought, exile and host | the faction row, 136 to 141, the relation rows by year |
| Runtime | which orders exist where at the present, whom they serve, their seats; the road to the ruler (rank counts toward an audience with the served realm's ruler) | `serves` at E, `Timeline::orders_in` |

Each is a query on rows and the log; nothing needs a replay.

## 16. Invariants (every seed; property tests and `check-world --replay`)

1. **An order in every world**: every world generated with `enabled` 1 that has a live realm at Y_close has at least one order founded by E - 1 (4.4).
2. **Founder, oath, seat** (FA-00 7.1, hard): every order has a founder who is a participant of its 136, exactly one `sworn` row, and a first seat.
3. **Founding**: every 136 with `record` 0 satisfies 4.2 at its year (replayed: the entry, every skip, the founder, the place, the draw of 153); its year is in [Y_open, Y_close). Every 136 with `record` 1 satisfies 4.4. A ruler founder's reign began at or before the 136's year (L-O8).
4. **Caps** (judged at a founding, L-O3): at each founding, fewer than `realm_orders_max` orders served the realm and no order of its charge served it; at most `world_orders_max` orders are founded in a world. An exile may later exceed the realm's cap (the property tests print `exile_over_cap`).
5. **Seats**: every order not ended has exactly one open kind 9 site at every year after its founding; no settlement holds two open kind 9 sites at once; wild seats are more than `seat_spacing` apart when opened.
6. **Service**: at most one `serves` row of an order in force at a year; none in force to a realm after its `ended_year` beyond the step's bookkeeping; a 139 for each order whose served realm fell before E - 1 ended.
7. **Fates**: every 139 and 138 is replayed (6.1 to 6.3, the draw of 156); a watching order's seat is open at E.
8. **Fought**: every 137 satisfies 7; at most one per (order, war).
9. **Masters**: every 140 satisfies 8 (replayed with 157); a figure masters at most one order not ended at a time.
10. **Chapters**: every 141 satisfies 9.1 (replayed with 158); at most `chapter_max` open chapters per order; every open chapter at E is in a town whose owner's faith has the order's god.
11. **Names**: order and seat names are unique, pass the name filter, repeat no word; holy names hold the god's name.
12. **States at E** agree with 6.4 (O13).
13. **Budget** (hard): order events (136 to 141) at most 150 in any default world (shipped tuning only, as FA-03 L-G6). A default world is one made with the default settings; worlds with `--civs-per-race 4`, `--races goblin,orc` or `--event-intensity turbulent` are not held to it (reading B-1 of integration part 1b: the property suite `orders-b-slow` checks them against every other invariant and prints their counts). Measured: at most 138 in 200 default worlds; `civs4` up to 148 and `turbulent` up to 175 in ten worlds each (validation F3), reported and carried to FA-04a (26).
14. **I0** (proof obligation): with `zero`, the orders write no row, event or relation and draw none of streams 153 to 158, and every history table equals the same build with `OrdersSubsystem` not installed, except the catalogue rows of kinds 136 to 141 and the content hash.
15. Every invariant of P5-02 to FA-03a holds as amended (22, 19.4); no death cites a 136 (V13, L-O7). P5-08 invariant 8 carries the temporary exemption L-O10 (19.4).
16. **Hunt** (r2): every 136 of charge 6 has `fit` 1 or 2 and cites exactly one 88 of year at least Y_open, whose `slayer` is its `civilization`, whose `hero` is its `founder` and whose `monster` is its `monster`; the founder was alive at the 136, of standing status 1, had no `bearer_corrupted` before it, and was master of no order not ended; its `sworn` row's b is its `civilization`.

## 17. Targets, census and calibration

### 17.1 Order targets (1024 defaults; A = seeds 0-99, B = 100-199)

Measured by validation (`docs/reviews/fa-04-knightly-orders-validation.md` 3) on the merged head with the calibrated data; every figure it shares with calibration round 2 is identical (same worlds). Percentages of worlds or of orders as the definition says.

| Target | Definition | Bound | A | B | Pooled | Result |
| --- | --- | --- | --- | --- | --- | --- |
| OR0 (hard) | invariants 1, 2, 4, 5, 6, 12 | every world, defaults and every variant of 17.5 | | | | pass: 0 errors in 200 default worlds and in every variant world of 17.5; replay 0 problems (19.3) |
| OR1 | orders founded per world, hunt orders included | median 3 to 8 on each sample (FA-00 7.1); max at most 12 (hard by the cap) | median 3, max 11 | 3, 8 | 3 | pass, at the lower edge |
| OR2 | worlds whose only order is the record founding | at most 10% pooled | 5 | 5 | 5 | pass |
| OR3 | orders founded by a hero or a champion (fit 1 or 2), hunt orders included | at least **20%** pooled, restated by the lead from 25% (Paul: heroes tied into the story; 5.9% at r1; the hero supply is the limit, since a lower `found_permille.border` would drop OR1's median under 3, calibration round 2 miss 1) | 24.3 | 23.4 | 23.9 | pass against 20% (a miss against r2's 25%) |
| OR4 | orders founded by a ruler | at least 30% pooled (design 9: "by a ruler or a recorded hero") | 75.7 | 76.6 | 76.1 | pass |
| OR5 | worlds with an order of each charge | border, holy, relic at least 10% each; pass at least 5% (restated in r2, since eligible pass battles average 0.28 per world in the window); horror at least 2% (FA-00 6); hunt at least 20% pooled | border 84, pass 7, holy 37, horror 5, relic 27, hunt 54 | 78, 11, 33, 7, 29, 51 | 81, 9, 35, 6, 28, 52.5 | pass |
| OR6 | 136 with `record` 0 after Y_close | 0 in 200 worlds (hard) | 0 | 0 | 0 | pass |
| OR7 | order events per world | median at most 40; max at most 150 (hard, 16 item 13, default worlds) | median 17, max 138 | 18.5, 68 | 18, 138 | pass |
| OR8 | 137 per world | median at most 15 | 9.5 | 11 | 10 | pass |
| OR9 | worlds where a hero or champion is master of an order at some year (by 136 or 140) | at least 30% pooled; reported | 79 | 72 | 75.5 | pass |
| OR10 | summary lines | median at most 770 on each sample | 704.5 | 709.5 | 708 | pass |
| OR11 | timing | `generate` seed 0 1024 release: processor time at most 10% over 0.38.0 (and at most +3 s, FA-00 7.2); three runs each | 26.0, 26.1, 26.0 s (9.4 s wall) | | | pass against 26 s at P5-11 and the 26.5 s median of FA-03a (no 0.38.0 binary was built); per world median 26.4 s, max 28.2 s over 200 |
| OR12 | every race | worlds where a realm of each present race founded or served an order, per race, reported (FA-00 7.1 is met by the guilds) | | | | not in the validation table; the world critic's count over 16 worlds (founding realms: goblins and orcs 32 of 63, elves 14, humans 8, faeries 6, dwarves 1) is carried to FA-04a (critic F6) |

Orders by charge, pooled over 200 worlds (border, pass, holy, horror, relic, hunt): 355, 21, 91, 12, 65, 134; every hunt order has a hero or champion founder, so hunt gives 134 of the 162 such founders. Fates (139 watch, exile, end), pooled: 13, 31, 8. Orders at E (serving, in exile, keeping watch, disbanded), pooled: 606, 28, 13, 31.

### 17.2 Rare happenings for the census (FA-00 6; read from the world file)

| Item | Definition | Band | A | B | Pooled |
| --- | --- | --- | --- | --- | --- |
| `order_outlived_realm` | a 139 with `outcome` 0 or 1 | 5% to 40% (FA-00) | 19 | 19 | 19 |
| `order_in_exile_at_end` | an order with status 4 | 2% to 30% | 9 | 15 | 12 |
| `order_keeps_watch_at_end` | an order with status 5 | 2% to 30% | 8 | 4 | 6 |
| `order_guards_horror` | an order of charge 4 | at least 2%, at most 30% (FA-00) | 5 | 7 | 6 |
| `order_god_across_realms` | a 141 | 5% to 40% (FA-00) | 24 | 24 | 24 |
| `order_disbanded` | an order with status 3 | 2% to 40% | 14 | 11 | 12.5 |
| `order_relic` | an order of charge 5 whose artifact is not kept by its founding realm at E | 2% to 30% | 18 | 17 | 17.5 |

Every item is in its band (validation 3).

**Reported, not in the census** (r2): `order_seat_taken`, worlds with a 138 (75% pooled at r1's calibration; at the final values 77% on A, 71% on B, 74% pooled), is natural background, not a rare happening: seats in towns are lost whenever the town falls or changes hands. It leaves the census script's item list, as FA-03 did for guild house moves, and is reported with its split by `how` (0, 1, 2). The seat rule of 6.2 is unchanged.

### 17.3 Held targets (FA-03a 8.1 and earlier; each measured and reported A / B)

The orders change no rule of another subsystem (2.4). They take faction, site and figure ids from the shared sequences and record rulers by the founding deed, so every keyed draw after the first founding moves: these are compared as distributions, not world for world. All must hold:

| Target | Bound | A | B | Pooled | Result |
| --- | --- | --- | --- | --- | --- |
| Wars, median | 22 to 28 each sample | 24 | 25 | 24 | pass |
| T16 repeated battles | at most 2 per thousand pooled | 1.52 | 2.08 | 1.82 | pass |
| Standing settlements, median | at least 81 | 82 | 88 | 84 | pass |
| Largest bloc | soft 620 per mille (reported, carried to FA-05 as at FA-03); hard: no bloc above 800 per mille for more than 1,000 years (`bloc_over_800_years` 0) | 623, 0 years | 600, 0 | 623, 0 | hard holds; soft missed on A by 3 (640 with orders off), carried |
| M4 a living monster at the end; M4b a lair on a former settlement | at least 85 of 100 worlds; average of two samples at least 65, neither below 60 | 98; 80 | 98; 85 | 196 of 200; 82.5 | pass |
| CI1 corruptions cited by a later event | at least 60% pooled | 79.6 | 76.0 | 77.6 | pass |
| AR8 most figures in a world | at most 320 (the founding deed adds rulers: reported) | 281 | 265 | 281 | pass |
| GU1' company and war band by a recorded general or hero | at least 65% pooled | 71.0 | 66.5 | 68.8 | pass (70.8 with orders off) |
| GU2 colleges and covens by a caster | at least 50% pooled | 49.0 | 54.5 | 51.8 | pass |
| GU6 chapters by the top-up | at most 10% | 2.8 | 2.5 | 2.7 | pass |
| GU7 guild events, median and max | 120, 400 | 93, 165 | 97, 192 | 94, 192 | pass |
| RB1, RB2 | at most 25% pooled, 0 (hard) | 27.8, 0 | 26.7, 0 | 17.0, 0 | pass (RB1 is the FA-03a script's crowded-bin measure; 35.3 and 26.7 with orders off) |
| OC1, OC2 | at least 50% pooled | 58.1, 54.3 | 51.1, 49.7 | 54.7, 52.0 | pass |
| DR1, DR2, RT1, SU1 and SU2 | 5% to 35% each, 2% to 15%, at least 40%, 0 (hard) | 21, 6, 87.5, 0 | 33, 8, 94.1, 0 | 27, 7, 90.9, 0 | pass |
| Summary length | median at most 770 each sample | 704.5 | 709.5 | 708 | pass |
| Betrayals of ended alliances (reported, carried) | at most 20% pooled | 25.2 | 22.3 | **23.7** (214 of 904) | **miss**, carried to FA-05; 20.9% with orders off (191 of 912) |

GU0 and OC3 are not reported by the validation or the calibration review. The orders change no alliance rule (2.4), so the rise in betrayals is the shift of keyed draws, not a rule effect, but 2.8 points is more than the spread of earlier rounds (validation F2). Betrayals (22.1% pooled at FA-03, 20.9% at FA-03a, 23.7% here) and the largest bloc's soft bound are reported, not judged here (FA-05).

### 17.4 Calibration (data only; a separate Sonnet agent; at most 8 sweeps on seeds 0-49, then A and B once; a miss is reported, not looped on)

Done in two rounds (`docs/reviews/fa-04-calibration.md`). The rule as run: **first OR3 by `found_permille.hunt`** (interim 900, range 0 to 1000); should OR3 still miss with `hunt` at 1000, `realm_orders_max` may go to 3 (inside its range), provided OR1's median stays at most 8; a miss is reported. Then, in order: OR1 and OR5 by `found_permille` per charge and `great_war_battles`, `great_war_years` (inside 11.3's ranges), with OR3 checked after each step; the census bands of 17.2 by `fate`; OR9 by `master_permille`; `order_god_across_realms` by `chapter_permille`. After each step every held target of 17.3 is checked; a step that breaks one is undone and reported. The windows 200 and 800 are not tuned (Q-FA-04-5).

- **Round 1** (r1, three sweeps of seeds 0 to 49, then A and B): `great_war_battles` 4 to 3, `great_war_years` 25 to 40, `found_permille` to border 450, pass 1000, holy 400, horror 1000, relic 600, `fate` to 600, 300, 100, `chapter_permille` 10 to 5, `founders.border` and `founders.relic` to [`hero`, `champion`, `ruler`]; `master_permille` stayed 100. Misses: OR3 5.9% (a rule change was needed, which r2's hunt charge is), OR5 pass 7.5% (restated), `order_seat_taken` 75% (moved out of the census).
- **Round 2** (r2, two sweeps of seeds 0 to 49, then A and B): `found_permille.hunt` 900 to 1000 (OR3 17.7% on the sweep), then `found_permille.border` 450 to 250 (OR3 25.3% on 50 worlds, 23.9% pooled on 200); `realm_orders_max` stays 2 (a larger cap adds ruler-founded orders and lowers OR3). No step was undone. OR1 and OR3 cannot both be met by data (the hero supply is the limit), so the lead restated OR3 to 20% (17.1).

### 17.5 Variants

Twenty worlds each (five at 2048): `--map-size 512`, `--map-size 2048`, `--civs-per-race 4`, `calm`, `turbulent`, `--divine-activity meddling` and `distant`, `--races goblin,orc`, `--races human`, `--history-span 2000` (5), `--history-span 12000` (3). Each passes OR0 and both readers. Validation first measures the 0.38.0 baseline time (release, seed 0, three runs).

As run (validation 4): ten worlds a set (seeds 0 to 9; five at 2048 and at span 2000, three at span 12000): 93 worlds by the review's table, whose text says 83. Generation and both report levels succeeded in every world, every world has at least one order and at most 12. Order events, most in a world: 512 60, 2048 136, `civs4` 148, `calm` 24, `turbulent` **175**, `meddling` 55, `distant` 43, `goblin,orc` 3, `human` 3, span 2000 4, span 12000 51. The 150 of 16 item 13 holds for default worlds only; `turbulent` is 17% over it (validation F3, carried to FA-04a). The sets `--races human` and `--races goblin,orc` found exactly one order in every world (the record or a single drawn one), so the paths of single-race worlds are thinly exercised. No 0.38.0 binary was built for the baseline time (OR11).

## 18. Determinism notes (for the auditor)

- Six keyed streams (153 to 158) keyed by event, civilization, faction, site and figure ids stored in the world, charge codes and attempt numbers; each (stream, year, key) at most once (11.1). No sequential generator.
- In E - 1 the orders run in T4 and in T6 at the same year. T6 writes only 6.1 and 6.2 (fate draws keyed by the event that ended the service, handled once) and the record founding (no draw). No key repeats.
- Every loop runs over ids copied before the loop: the scan lists, orders by faction id, chapter keys copied before 9.2 closes any, civilizations ascending. Relations are opened and closed outside any loop over `relations()` (P3-04 6.9 rule 1). Ordered maps and sets only.
- **Shared id sequences**: order factions take ids from the pantheon's sequence after any guild founded in the same step; seats from the monsters' site sequence; a ruler recorded by `found_order` takes the next figure id. Every later id and draw keyed by one differs from 0.38.0 after the first founding; nothing depends on anything but ids and order.
- The fate draw: u = D mod W with W >= `fate.end` >= 1 (the data check requires `fate.end` >= 1 when `enabled`; reading O-R6). The host and the founder are chosen without a draw.
- The quiet-step budget changes whether an event is written, never a draw's value: budget checks come before draws.
- Integer arithmetic only; `checked_mul` on products of two non-constant terms; E * permille < 2^63 (E <= 12,000). `static_cast` between `std::size_t` and `std::int64_t` everywhere (MSVC `/W4`).
- A pass seat is placed by `height_cell` (no col cell is read, L-O5); Chebyshev distances are integer.
- The hunt entry (r2) reads only the 88's participants and the figures' state at the pass; its key (the 88, its slayer, 6) is distinct from every other key of stream 153.
- Report, timeline and browser changes are text from stored rows, integers and ordered lists only, and part of the cross-platform contract.
- Arrays sized by charge have six entries and are read with `charge - 1` (3.4). The out-of-bounds write of `by_charge` fixed in 0bf75008 passed `linux-clang-asan`, since it stayed inside the `OrdersStats` object; the audit's D-A1 (`-D_GLIBCXX_ASSERTIONS`, and `_LIBCPP_HARDENING_MODE` where libc++ is used, on the debug and asan presets) is the build engineer's (26).
- Audit result (`docs/reviews/fa-04-knightly-orders-audit.md`): pass for the stage and for the hunt delta, no blocking finding; advisories A1 to A6, D-A1 and D-A2 (26).

## 19. Tests required

### 19.1 Shards (FA-00 4.7)

New files and entries with their own `SHARD` lines; nothing is added to an existing entry. Each entry is planned at most 300 s on `linux-gcc-debug` (about 1,200 s on `windows-msvc-debug`, well inside 3600 s); a part above it is split before merge.

| Entry | Files | Expected size (`linux-gcc-debug`) |
| --- | --- | --- |
| `worldgen-tests-orders` | data, catalogue, template, reader and report files | under 120 s |
| `-orders-unit` | the rule unit tests on hand-made states (19.2 items 2 to 10) | under 120 s |
| `-orders-golden` | the golden file's vectors and fixture worlds | under 240 s |
| `-orders-property-a` to `-d` | the property file in four parts: `orders-small` seeds 0-4, 5-9; shipped seeds 0-4, 5-9 at 512 | under 300 s each |
| `-slow-orders`, `-slow-orders-b` | slow suite `orders-slow` (shipped seeds 0-19 at 1024) and `orders-b-slow` (`civs4` 0-4, `--races goblin,orc` 0-4) | under 900 s each on release |

As built there is also `worldgen-tests-orders-engineer` (the engineer's file `fa_04_engineer_test.cpp`). Adapter `worldgen/tests/history/fa_04_api.hpp` (switch `UNMAPPED_FA04_API`), checks `fa_04_checks.hpp`. Validation: each of the five Linux presets passes all 117 default entries and the slow suite its 34 (slowest `-slow-relations` 850 s on `linux-gcc-release` under load); no assertion in orders code on the debug and asan presets.

### 19.2 Required tests (numbered)

1. **Data**: every field of 11.3 and 11.4 (bounds, absence, defaults, record shapes), each data check with its exact message, the culture fields and their fallback, the shipped lists (11.5).
2. **Scan and occasions**: each charge's event kinds found; a great war by battles and by years, and a war that is neither; a mark with `profane` 1 refused; an artifact of each class; a 88 whose `hero` is the realm's hero and one whose `hero` is its champion; events before Y_open dropped; each event scanned once across steps.
3. **Founding test**: every skip of 4.2 in turn; the founder list order for each charge (a hero that is corrupted, a champion that is a master, a ruler with and without a recorded reign, a reign begun later in a quiet step); charge 6: the slayer as hero (fit 1) and as champion (fit 2), a slayer dead, exiled or corrupted by the pass, a slayer already a master, a slayer whose role is not in `founders.hunt`, a realm already served by a hunt order, the realm at its cap; the founding sentence naming the monster; u = p - 1 and u = p; Q4 with and without budget; one founding per realm per pass; the record founding (4.4) with and without an ended war, and in T6 of E - 1.
4. **Seat places**: each row of 5.1 and 5.2; a town already holding a seat; a pass seat by `height_cell` with `seat_spacing`; the record founding's seat with and without a war.
5. **Writes of 4.3** in order: ids, participants, values, the cause, the site, the faction row, the two relations; `found_order` recording an unnamed reign with the right id, and fatal with a wrong one.
6. **Names**: the attempt loop, the culture forms and defaults, holy forms with the god's name, the fallbacks and the fatal messages; seats keyed by site id.
7. **Realm fallen**: watch_ok in each case; each host class and the exclusions; W with each combination and the draw at the class edges; the writes of each outcome; Q4 waiting and T6 not waiting.
8. **Seat lost**: each `how`; rebuilt and disbanded; the site ended with 9; a waiting ending event.
9. **Fought, masters, chapters**: 7 (region and neighbour, one per war, no war cause); 8 (each candidate, exiled master, a master of another order refused, the cause chain); 9.1 and 9.2 (faith match, `chapter_max`, closing by ruin, owner and faith change).
10. **Seams**: `add_faction_seam` kind 3, `order_state_seam` (fatal cases), `open_site` and `end_site_seam` for kind 9, `artifact_class`, `figure_death_event`, the pantheon's loops ignoring an order row, the shared `chance.hpp` (10 item 2: equal results at the old call sites).
11. **Templates**: 136 at each charge (6 included), fit and `record`; 137 at each `won` and `at_seat`; 138 at each `how` and `outcome`; 139 at each `outcome`; 140 at each `fit` and cause; 141.
12. **Reader**: O1 to O13 and the amended checks on corrupt copies of an `orders-forced` world, exact messages, both readers the same first error; O7's charge 6 rules (a hunt order without `monster`, with fit 0, citing a 88 of another hero or monster); V13 refusing a death that cites a 136; a schema 18 world refused.
13. **Report v20** on fixture **H29** (`worldgen/tests/data/history-report/h29-v20.toml` and `.expected.txt`, from `fa_04_h29_fixture.py`, built from H28): orders of every charge (6 included) and fit, a record founding, each fate, a seat lost of each `outcome`, a master, a chapter, the realm lines, the `[sites]` and `[figures]` lines, the pins, the stats; both levels.
14. **Timeline and browser**: the reads of 14.2 at row edges; dumps; group 11 with 136 to 141; `faction_block` for a cult, a guild and an order; `search`.
15. **Markers**: glyph 26, the town corner and the wild cell, the draw order of 14.4.
16. **Property** (19.1's seeds): invariants 1 to 15, and resume (P3-04 16.3) with an order founded, an exile and a pending master across the resume point.

### 19.3 Reference

An independent `worldgen/tests/reference/fa_04_orders_reference.py`: the orders subsystem in the Python chain, installed by `p3_conflict_reference.World` after the guilds on every 0.39.0 history run (`fa_04_serve.attach_orders`; a fixture tuning through `ORDER_OVERRIDE`), taking faction, site and figure ids from the same sequences as the engine (with `found_order` in `p5_06_figures_reference.py`). Commands: `golden`, `vectors`, `fixtures`, `check-world [--tuning shipped|small|forced|zero] [--replay]` and `selfcheck`. `check-world --tuning shipped --replay` replays a whole world and compares **every history table** with the file; it must give 0 differences on shipped seeds 0-19 at 1024, 0-9 at 512 and the fixture worlds before the merge (validation widens it to seeds 0-39 at 1024). `fa_04_serve.py` runs the older references at 0.39.0. For r2 the reference learns charge 6 (the 88 entry, the slayer as founder, the seat row, the role `monster`, the template, O7 and invariant 16), the `hunt` fields of `found_permille`, `founders` and `emblems`, and the census without `order_seat_taken`; `fa-04-orders.txt` and H29 are re-recorded from it. References learned: `p3_data_reference.py` (0.39.0, the tuning and culture fields, `strip_039`), `p3_report_reference.py` (v20), `p4_timeline_reference.py`, `p4_browser_reference.py`, `p4_markers_reference.py` (glyph 26, draw order), `p5_08_pantheon_reference.py` and `fa_02_faiths_reference.py` (kind 1 only), `fa_03_guilds_reference.py` (G3 and the chapter checks amended).

As run: `check-world --tuning shipped --replay` gave 0 differences and 0 problems on default seeds 0 to 19 at 1024 and 0 to 9 at 512 (validation, 30 worlds on the merged head), and before it on seeds 0 to 9 at 512 and 1024 and the fixture worlds (integration parts 1, 1b and 2). The 13 report inputs of `p3_report_reference.py` equal the C++ worlds table for table, and the C++ report equals the reference's at both levels. Also brought to 0.39.0 in integration part 2: `p3_data_reference.py` (`KINDS_039`, `content_hash_039`; its content hash of `game/data` equals the C++ meta), `p4_timeline_reference.py` (the dump lines of 14.2), `p4_browser_reference.py --version 0.39.0`, `fa_04_serve.py` (one module state as a script), `fa_03_guilds_reference.run_named` (the 0.39.0 chain when served).

### 19.4 Older checks amended in integration (no generator change)

| Check | Change | Why |
| --- | --- | --- |
| P5-08 invariant 8 (`p5_08_checks.hpp`, `p5_08_pantheon_reference.py`; the only copies) | **L-O10**: exempts a temple ended with code 8 by a `cult_suppressed` of the same cult, after the cult's ending event and at most one year after the cult's ending year, when the cult ended by its realms' fall | A pantheon ordering defect that the orders' shift of draws exposed (`artifacts-small-a` seed 1 at 512: cult fa12 ends in 3030 by the conquest e930, its temples si44 and si47 end in 3031 with code 8 by the suppression e937, since the step of 3031 closes the `cult_in` row by the suppression before it applies the realm's end). P5-08 6 says such temples end with code 7 and the realm's ending event. Both sides agree, so it is not FA-04's. The generator fix is carried to FA-04a, which removes the exemption from both files (26) |
| P5-04a 16 item 13, the busy count (`open_wars_at` in `p5_04a_checks.hpp` and `p5_04_alliances_reference.py`) | A joined war row counts only for its joiner: the `ally` of an `ally_joined_war`, the `vassal` of a `vassal_joined_war`, the `overlord` of an `overlord_defended` | The rule (conflict's `open_wars_of`, C++ and reference simulation alike) counts a joined record for its joiner only; the check had counted both rows of c6 at e3078 (`civs4` seed 6 at 1024: c24's declaration and c28's `vassal_joined_war`). The count is derivable from the tables, so the check now reads it exactly (part 2c) |
| `p5_04_alliances_reference.py` reader check | accepts the site kinds of the world's schema (up to 9 at schema 19) | it refused site kinds above 4 |
| `p5_11_artifacts_reference.py` move check | knows kind 127 (an absorption is move M11 by the overlord, FA-01 6.4) | stale since FA-01; seed 7 of the stress golden now has one |
| `p3_06_conflict_support.hpp` (no open relation row names an ended realm) | a `sworn` row is exempt | 13.1 keeps it open at E while the order keeps watch or is in exile |
| Witnesses and expectations of older tests (integration part 2): the hunt witness of `fa_04_engineer_test.cpp` (now seeds 0 and 4 at 512), `standing_changed` back in P5-03 24.3's expected set, H21's `maker 2` dropped (covered by seven cases of `p5-11-artifacts.txt`), FA-01a 3.3's openers checked without the following `the ` | moved or loosened | the shift of keyed draws |

Still stale after part 2c (26): `p5_04_alliances_reference.py check-world` expects schema 12, and its relation reader check refuses war rows opened by kinds 123 (`vassal_joined_war`) and 128 (`overlord_defended`), FA-01's joined rows (21 such rows in `civs4` seed 6 at 1024).

## 20. Golden values and CI

- **Golden file** `worldgen/tests/golden/fa-04-orders.txt` from the reference: the formula vectors (fate weights, record founding, seat places), the streams and kinds lines, the v20 templates' hashes and salience, and the world cases `orders-small` seeds 0-4, `orders-forced` 0, `zero` 0 at 512 and shipped seeds 0 and 1 at 1024, each with the kind 3 faction rows, the `sworn`, `serves` and order `chapter` rows, the kind 9 sites, the events 136 to 141 with values and causes, the stats of 14.1 item 7, and `table history` over every history table.
- Every world file and history golden is re-recorded once, after the cross-preset comparison, by their references, never from C++ output (generator 0.39.0, schema 19, report v20). Must not move: `core_vectors.txt`, `p3-02-names.txt`, `p3-03-chronology.txt`, `fa-01a-vassalage.txt`, `fa-03a-guilds.txt`'s formula vectors. `p4-04-markers.txt` and the `markers.txt` hashes move (glyph 26).
- **Hash case** `world-hashes.sh` gains **`fa-orders-exile-1024`**, the nineteenth case. The rule was: the lowest default seed at 1024 whose history holds a 139 with `outcome` 1, a 139 with `outcome` 0, a 138, a 141, an order of charge 4 if any seed up to 199 has one, and a 136 with `fit` 1 or 2 (a hunt order if one of the candidates has one). No seed of 0 to 299 holds all of them, so validation took the best scorer: **seed 60 at 1024** (`--seed 60 --map-size 1024`; 10 of 12 scored items; seeds 249 and 59 also score 10). It holds seven 136 (all `record` 0; fit 0 and fit 1; border 3, holy 1, relic 1, hunt 2), 28 137, four 138 (`outcome` 0; `how` 0 and 1), one 139 (`outcome` 0), three 140 (fit 1), two 141 of a holy order, and at E one order keeping watch (relic) and six serving. It **lacks** a record founding (exclusive with a drawn one by 4.4), a 139 with `outcome` 1, a wild seat and an order in exile at E: the name overstates it, and the comment in `world-hashes.sh` states the gaps. The exile and record paths are covered by the fixtures and the replay only (validation F1; a twentieth case on a record-only seed such as 27 is the cheap fix, 26). All nineteen cases are identical across the five Linux presets; `p0-worlds.txt`, `p1-worlds.txt` and `p3-worlds.txt` (with the new line, `fc83caeb...`) and the no-data hashes of `db_determinism_test.cpp` and `stages_pipeline_test.cpp` were recorded from that output.

## 21. Work split

| Part | Kind | Agent | Sections |
| --- | --- | --- | --- |
| A | the subsystem, the seams in figures, pantheon, monsters and artifacts, the tuning and culture fields, the catalogue, the streams, schema 19, the reader checks, `chance.hpp` | generator engineer | 1 to 13 |
| B | report v20, digest, timeline, browser library (`faction_block`), `draw_markers` and glyph 26 | the same engineer, after A | 14.1 to 14.4 (library) |
| C | tests and references | test writer, from this spec | 16, 19 |
| D | calibration (data only) | separate Sonnet agent | 17.4 |
| E | goldens, sweeps, census, variants, hash case | validation | 17, 20 |
| F | viewer | viewer engineer | 14.4 |
| G | world critic | after E: order names by people, the founding lines, fates and watches, the `[orders]` block | |

Part A also updates `docs/specs/schema.md` (13.1).

## 22. Amendments

For the agent writing the as-built revisions.

| Spec | Section | What |
| --- | --- | --- |
| P3-04 | 6.4's subsystem list | orders after the guilds (3.1) |
| P5-08, FA-03 | faction rows (kind 3 through `add_faction_seam`, `order_state_seam`; the G3 change) | 3.4, 13.2 |
| P5-06 | 7.1 (`found_order`, `figure_death_event`, `realm_hero`), the deed keys, 8.5 | 3.4, 13.2 |
| P5-11b | L-B6's list of deeds whose ruler dies citing the realm's founding, and V13: kind 136 joins (L-O7) | 3.4, 13.2 |
| P5-02, P5-04a | 11.4, 21.4 (site kind 9 in `open_site`, `end_site_seam`, the site checks) | 3.4, 13.2 |
| P5-11 | 7 (`artifact_class`) | 3.4 |
| FA-03 | 12.2 (G3, G4 to G6 for guilds only), 13.3 (`faction_block`) | 13.2, 14.3 |
| FA-03a | 4.2 (pins), 12 A1 (`chance.hpp`) | 12.2, 10 |
| P4-04 | 3.6 (glyph 26, draw order) | 14.4 |
| P4-05 | 4.4 (group 11 gains 136 to 141) | 12.1 |
| P4-01 | timeline reads | 14.2 |
| P3-07 | new section for v20; 24.5 `own` for 136 and 139 | 14.1, 12.1 |
| `schema.md` | version 19, sections 1, 5 and 6 | 13.1 |

## 23. Deferred

| Item | Why | To |
| --- | --- | --- |
| An order's weight in battles, sieges of its seat or the defence of its realm | 2.4; Paul's answer to Q-FA-04-1 (2026-12-07): orders "should give some benefit in battles" | **FA-04a** (placed by the lead), with a recalibration of wars, T16 and blocs |
| Orders hunting monsters, slaying a horror, or guarding a relic against theft (a hunt order of r2 is founded by a slaying but hunts nothing in history) | would move the monster and artifact calibrations (M4, AR targets) | a later stage |
| An order returning from exile to a refounded realm, or a watch ending | no refounding of realms exists | none |
| Orders uncovering hidden cults (FA-02 audit A2; FA-03 22) | not needed by any rule here | FA-05 |
| An artifact made for an order (an occasion row) | artifacts unchanged here | FA-05 if the critic asks |
| Rivalries between orders and guilds; membership; ranks; the road to the ruler | design 9: runtime | runtime, enrichment |
| The seat's building | P6 site plans | P6 |
| Orders of a vassal following its overlord; orders sworn to an overlord | one level of realm links is enough for now | FA-05 critic |
| Founders other than rulers, heroes and champions (a victorious general) | design 9 names a ruler or a hero; Q-FA-04-3 | if Paul asks |

## 24. Readings and rulings

To be recorded in `proposals.md`, "Factions: FA-04 knightly orders readings". All stand as built:

- **O-R1** Orders run after the guilds and before artifacts; guilds and orders do not read each other (seat spacing does not avoid guild houses; the two use different corners of a town).
- **O-R2** Founders are rulers, heroes and champions only; a ruler enters the record by the founding deed, so no founder of record (role 9) is ever made for an order.
- **O-R3** (superseded by L-O7) Kind 136 joins the deed list of P5-11b L-B6 and V13: a ruler recorded by `found_order` dies citing its realm's founding, and no death cites a 136.
- **O-R4** The charge decides the oath (2.1), so `faction.subkind` holds one code; a pass order is sworn to its own fortress, a horror order to the lair beneath.
- **O-R5** An order in exile has status 4 even when its oath is to a god; an order can never return to its founding realm, since that realm has fallen.
- **O-R6** `fate.end` must be at least 1 when the orders are enabled (a data check), so the fate draw always has a non-empty range; an order with no watch and no host is always disbanded.
- **O-R7** (settled) The renderer refuses a role inside a choice word, so every role stands outside the choice (12.2, L-O4).
- **O-R8** A great war is read from `ConflictSubsystem::wars()` (battles won by both sides, or its length), not from the log.
- **O-R9** (settled by L-O5) The pass fortress stands on the battle region's highest free cell by `height_cell`, since history holds no `pass` table; P6 places the building.
- **O-R10** The host is chosen by faith, kin and race friendship, not by alliance rows, which close when the served realm falls.
- **O-R11** Battles fought by an order are recorded only for principals, once per war, near its seat (its region or a neighbouring one).
- **O-R12** A watching order keeps its seat to the end of history and takes no master; its chapters close only by 9.2.
- **O-R13** Schema 19 has no DDL; status and ending codes of kind 3 and the relation keys `sworn` and `serves` are the schema change; `chapter` admitting orders is counted in it.
- **O-R14** (r2, lead decision) A hero's own deed is an occasion: charge 6 `hunt`, founded on a 88 by its slayer (the realm's hero, or its champion hunting ahead of the hero), sworn to the realm, seated as a relic order. A sixth charge rather than a second occasion of charge 1, for the reasons in 2.1.

The lead rulings on r1, as applied in integration part 1 and written into this revision: L-O1 (role `guarded`, 4.3, 12.1, O3), L-O2 (O6), L-O3 (caps at a founding, 4.2, 16 item 4), L-O4 (templates, 12.2), L-O5 (pass seat by `height_cell`, 5.1), L-O6 (`realm_hero`, 2.2, 3.4, 8), L-O7 (kind 136 in the deed list, 3.4, 13.2), L-O8 (a begun reign, 2.2, 4.4, 16 item 3). Integration readings 1 (the record founding among realms with a begun reign) and 2 (its seat with no war) are in 4.4, reading 3 (`orders_at` in the ending year) in 14.2, reading 4 (the `[sites]` seat line keeps the block's indent) in 14.1 item 4, reading 6 (glyph 26's grid, `p4_markers_reference.py --version 0.39.0`) in 14.4.

Later rulings and readings, written into r3:

- **H-1 to H-3** (part 1b): the hunt charge as the engineer wrote it; the slayer must be alive and still `realm_hero(c)` or `champion_of(c)` at the founding pass (2.2); role `monster` is appended last, seq 9 (12.1).
- **L-O9** (part 1b): the realm `orders:` line lists an order once; the `sworn to it:` part holds the orders of charge 1 or 6 sworn to the realm that, at the same year, neither serve it nor have ended (14.1 item 3).
- **B-1** (part 1b): the order-event budget binds default worlds only (16 item 13).
- **Part 1b reading 2**: `founders.hunt` has no count message of its own (11.3).
- **Part 2 readings**: the `chapters at E` realm list follows the C++, one owner per chapter in settlement order (14.1 item 2); the `[pantheon]` god line names kind-1 cults only (14.1 item 9); the figure deed reads `founded fa<id> <name>` (14.1 item 5, a reference fix).
- **Busy count** (part 2c): `open_wars_at` counts a joined war row only for its joiner (19.4).
- **L-O10** (part 2c): P5-08 invariant 8 exempts a temple ended with code 8 by a `cult_suppressed` in the same step as its cult's realm-end ending; the generator fix and the removal of the exemption are carried to FA-04a (19.4, 26).
- **OR3** restated from 25% to 20% pooled (17.1).

## 25. Questions for Paul (answered 2026-12-07)

Each with the options, the recommendation, and what the build did meanwhile (the recommendation in every case). **Paul's answers of 2026-12-07**: Q-FA-04-2 to Q-FA-04-8 agree with the recommendations, as built. On Q-FA-04-1 Paul said orders "should give some benefit in battles", in whatever stage makes most sense; the lead placed it in the follow-up stage FA-04a (23, 26). This stage stays records only.

- **Q-FA-04-1. Do orders change other history?** As specified, an order fights beside its realm as a record only: the chronicle shows it at battles near its seat, but no battle, siege or war turns on it. **Recommendation:** records only in this stage, as for guilds (Q-FA-03-4), so FA-01's conflict calibration holds. Alternative: a small battle bonus for the realm near an order's seat, which moves wars, T16 and blocs and needs a recalibration. *Meanwhile: records only.* **Answer:** some benefit in battles; FA-04a.
- **Q-FA-04-2. Can an order end?** As specified, an order that loses its realm or its seat with no watch to keep, no host and no free town is disbanded (about one fate in five). **Recommendation:** yes; a disbanded order is a rare happening and a quest hook, and orders are not an exit-check count as guilds are. Alternative: orders never end (always exile or watch). *Meanwhile: they may end.*
- **Q-FA-04-3. Who founds an order?** As specified: a ruler (recorded by the deed), a hero, or a god's champion, by a list per charge (as calibrated: a champion first for a holy order, a hero first for every other charge, a ruler last), and from r2 a hero or champion who slays a monster may found a hunt order. **Recommendation:** accept. Alternative: also the general who led a great war. *Meanwhile: rulers, heroes and champions.*
- **Q-FA-04-4. An order in every world.** As specified, a world that founds no order by the close of the founding window gets one, founded by the ruler of its most populous realm "at the close of an age of wars". **Recommendation:** yes, so every world has an order to join (target: at most 10% of worlds rely on it). Alternative: a world may have no order. *Meanwhile: at least one.*
- **Q-FA-04-5. Founding window.** As specified, orders are founded between 20% and 80% of history, as the guilds' windows you approved (Q-FA-03-7), so every order is old at the present. **Recommendation:** accept. Alternative: open to the end, so orders also follow the last great wars and seals. *Meanwhile: 200 to 800 per mille.*
- **Q-FA-04-6. Dark orders.** As specified, goblins and orcs found sworn bands by the same rules, and an order may be sworn to any god a realm favours, an evil one included. **Recommendation:** accept; design 9 names "a chieftain's sworn band". Alternative: no holy orders of evil gods. *Meanwhile: as specified.*
- **Q-FA-04-7. How many orders.** As specified, at most two orders serve a realm at once, at most twelve are founded in a world, and calibration aims at a median of three to eight per world (FA-00). **Recommendation:** accept. Alternative: one order per realm. *Meanwhile: as specified.*
- **Q-FA-04-8. Masters after the founder.** As specified, when an order's master dies its realm's champion or hero may take up the mastery (a draw per step); a ruler is master only as founder; an order keeping watch takes no master. **Recommendation:** accept, which ties heroes and champions into orders as you asked for guilds. Alternative: record only the founder. *Meanwhile: as specified.*

## 26. Open items

Carried from this stage, by where they land.

**FA-04a (orders follow-ups, the next change to orders):**

1. **Orders' benefit in battles** (Paul's answer to Q-FA-04-1): a rule by which an order weighs in its realm's battles, with a recalibration of the held targets it moves (wars, T16, blocs). The critic's F3 asks that the 137 lines then carry the effect.
2. **The L-O10 generator fix**: in a step where a realm's end and a suppression of its cult meet, the pantheon must apply the realm's end first, so the temples end with code 7 and the realm's ending event (P5-08 6); then the exemption L-O10 is removed from `p5_08_checks.hpp` and `p5_08_pantheon_reference.py` (19.4).
3. **The world critic's notes** (`docs/reviews/fa-04-knightly-orders-world-critic.md`, 16 worlds): F1 the border founding is one sentence repeated (33 of 63 foundings), with no clause for its great war; F2 the summary hides most orders (36 of 63 foundings, 5 of 49 seat losses, no fate unless pinned); F3 `order_fought` is a dull stream (271 lines, a duplicate line for each order of a realm at one battle); F4 seat losses stutter (a new seat lost again within years, "to ruin" in 26 of 49 lines with no cause named); F5 fates have thin stories (3 bereft and 3 disbanded in 16 worlds); F6 races unevenly served (dwarves found 1 order in 16 worlds, goblins and orcs 32 of 63); F7 names (duplicate emblems in one world, holy seats named apart from their order, "Wardens of Camo was welcomed", "X the Gravewarden the hero"); F8 masters read as filler (31 of 31 lines one sentence, every master a hero); F9 chapters only for holy orders and none at E in the 16 worlds.
4. **Audit D-A2**: an assertion in `hunt_founder` that fit 0 never reaches it (2.2).
5. **Order events in turbulent worlds** (validation F3): up to 175 against the 150 worded for default worlds (16 item 13); `civs4` up to 148.

**Build engineer:**

6. **Audit D-A1**: `-D_GLIBCXX_ASSERTIONS` (and `_LIBCPP_HARDENING_MODE` where libc++ is used) on the debug presets and `linux-clang-asan`, so that `std::array` bounds are checked; checks only, no world byte (18).

**FA-05 (stage close):**

7. **Betrayals** of ended alliances 23.7% pooled against the carried 20% (20.9% with orders off; validation F2).
8. **Largest bloc** 623 per mille on seeds 0 to 99 against the soft 620 (600 on 100 to 199; the hard bound holds; validation F5).
9. **Validation findings** F1 (the hash case `fa-orders-exile-1024` lacks a record founding, a 139 with `outcome` 1, a wild seat and an order in exile at E; a twentieth case on a record-only seed would put the record path in the comparison), F3 (the single-race variant sets found exactly one order a world, so those paths are thinly exercised) and F4 (OR3 restated; the calibration review still says 25%).
10. The audit's advisories A1 (local copies of `chance_pm` and its kin outside `chance.hpp`, in `monsters.cpp`, `conflict.cpp`, `relations.cpp`, `renaming.cpp` and `figures.cpp`; then a lint rule `history-local-chance`), A2 (`OLog::row` and `digest.cpp` assume dense event ids), A3 (`guild_checks.cpp` `side = -1`), A4 (`Entry::war` is an index into `wars()`, safe while `wars()` is append-only), A5 (the generic relation type check runs only in the digest reader).
11. Carried from earlier stages and untouched here (10 item 1): FA-02 audit A2 (`DivineView::hidden_in`) and FA-03 22 (chapters beside hidden cults).

**Stale reference checks** (for the next change that touches them):

12. `p5_04_alliances_reference.py check-world` expects schema 12, and its relation reader check refuses war rows opened by kinds 123 (`vassal_joined_war`) and 128 (`overlord_defended`), FA-01's joined rows (19.4).

## Revision notes

- r1 (2026-12-07): first text, from FA-00 r2 (3.1's FA-04 paragraph, 3.4, 4.1 to 4.7, 5.1, 6, 7.1, 8), design 9 ("Knightly orders and faiths") and 5 ("Rare happenings"), FA-03 r3 and FA-03a r2 as the model and base (faction rows, seats as sites, names, windows, report forms, reader-check form, tests and references), FA-02 r3 (faiths, `DivineView`), FA-01 r3 (realm links), the open items of `CLAUDE.md` after FA-03a, and the headers at 0.38.0 (`guilds.hpp`, `figures.hpp`, `figures_view.hpp`, `pantheon.hpp`, `monsters.hpp`, `conflict.hpp`).
- r2 (2026-12-07): after implementation, integration part 1 and calibration. Adds charge 6 `hunt` (a hero's or champion's slaying of a monster, kind 88, as an occasion; role 9 `monster` on kind 136; `found_permille`, `founders` and `emblems` gain `hunt`; O7 and invariant 16; no new stream, kind or table; still schema 19 and generator 0.39.0). Restates OR5 (pass at least 5%, hunt at least 20%), has calibration tune OR3 first through `found_permille.hunt`, and moves `order_seat_taken` out of the rarity census. Writes in the lead rulings L-O1 to L-O8, integration readings 1 to 3, the engineer's readings I-1 to I-22 that the integration kept and spec defects D-1 to D-6, and the calibrated values of `docs/reviews/fa-04-calibration.md` as current values.
- r3 (2026-12-07): as built. The calibrated values of round 2 (11.3, 17.4); L-O9, B-1, H-1 to H-3 and the part 2 readings (14.1, 16, 24); L-O10 and the busy-count reading of the P5-04a check (19.4); arrays by charge read with `charge - 1` (3.4, 18); OR3 restated to 20% and every target with its measured value (17); the hash case seed 60 at 1024 with what it lacks (20); the viewer's checks and check worlds (14.4); Paul's answers to Q-FA-04-1 to 8 (2.4, 23, 25); the open items (26). No rule changes.
