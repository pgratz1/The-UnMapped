# FA-03 The six guilds

Status: **r3 (2026-12-05), as built, final tuning.** r3 changes no rule: it writes in the recalibration inside Paul's founding windows (Q-FA-03-7; `fa-03-calibration.md`, section "Recalibration inside the approved founding windows"), the whole-world guild replay and the older tests moved back to guild worlds (`fa-03-integration-notes.md` part 3; Paul's decision of 2026-12-05, superseding P2-R1), the validation's second pass (`fa-03-guilds-validation.md` 10) and the re-picked viewer check worlds; changes are marked "(r3)". The stage is implemented, calibrated, audited and reviewed (generator 0.37.0, schema 18, history report v18). r2 writes in the lead's rulings L-G1 to L-G11 and P2-R1, R-1, K10 and K11 (`docs/reviews/fa-03-integration-notes.md`), the engineer's readings F-I1 to F-I16 and the capital rule trace (`fa-03-impl-notes.md`), the test writer's spec readings (`fa-03-tests-notes.md`), the calibrated values (`fa-03-calibration.md`), the audit's advisories (`fa-03-guilds-audit.md`) and the open items (25). Changes are marked "(r2)" in the text and listed in the revision notes. r1 (2026-12-04) was approved by Paul. Factions stage, sub-stage 3 (`fa-00-factions-overview.md` 3.1, the FA-03 paragraph; 3.4's FA-03 row; 4.3 to 4.5; 7.1's guild rows; 8's FA-03 row; Paul's answer to Q-FA-00-3: every world has six guilds). Design doc section 5 ("Guilds are founded in history") and section 9 ("Guilds"). **Base: FA-02 as built and merged** (`docs/specs/fa-02-faiths.md` r3): generator 0.36.0, schema 17, history report format v17, event kinds 1 to 131, 142 streams, browser groups 0 to 10, marker glyphs to 24, `faction.kind` 1, `figure.role` to 8, `site.kind` to 7.

This sub-stage gives generator **0.37.0**, schema **18** (a new table `guild_kind`, a new column `faction.subkind`, the codes `faction.kind` 2, `site.kind` 8, `figure.role` 9 and the relation key `chapter`), history report format **v18**, event kinds **132 to 135** (catalogue rows), streams **143 to 150**, browser group **11 `factions`**, marker glyph **25**, and one new subsystem, `guilds` (tuning id `history.guilds`, data kind `guild`). The numbers are as built (r2; unchanged in r3).

(r2, r3) The values that r1 marked *to calibrate* are now the shipped values of `fa-03-calibration.md`, as recalibrated on 2026-12-05 (10.2, 10.4; the files under `game/data/` are the truth); every other number is normative. Arithmetic is int64 with `div` floor division of non-negative values; no floating point anywhere. Where the overview or the design leaves a choice, this spec takes the simpler reading and says so (marked **simpler**); real design choices are put to Paul in section 24.

**Amended 2026-12-09 by FA-05 r2** (`docs/specs/fa-05-stage-close.md` 5.2, 7 items 4 to 7). 11.2: kind 133's `how` 2 reads "came by word to", and kind 135's `how` 2 reads "fled" (was "was driven from"). 3.2: `FiguresSubsystem::figure_name` returns a string; the guild test seam's refusal of more than six definitions stands as FA-03a built it. Local copies of `chance_ppm` and kin are gone (lint rule `history-local-chance`), and `guild_returns_by_other` relies on a dense-id check.

## 0. Contents

| Part | Sections |
| --- | --- |
| 1. Rules | 1 Terms; 2 The six guilds; 3 Place in the step and seams; 4 Founding; 5 Chapters; 6 The mother house; 7 Driven out; 8 The end of history |
| 2. Carried items | 9 Carried items |
| 3. Data and catalogue | 10 Streams, data and tuning; 11 Event kinds and templates; 12 Schema 18 and reader checks |
| 4. Report and viewers | 13 Report v18, timeline, browser, viewer |
| 5. Targets, tests | 14 For P6 and the runtime; 15 Invariants; 16 Targets, census and calibration; 17 Determinism notes; 18 Tests required; 19 Golden values and CI; 20 Work split; 21 Amendments; 22 Deferred; 23 Readings taken; 24 Questions for Paul; 25 Open after FA-03 (r2) |

# Part 1. Rules

## 1. Terms

- **Guild** g: a `faction` row of kind 2. Its **guild kind** s(g) = `faction.subkind`, 1 to 6, the `order` of its `guild` definition (2). At most one guild of each kind in a world.
- **Side** of a civilization c: side(c) = 1 (**bright**) when its race's `camp` is 0 good or 1 neutral, 2 (**dark**) when 2 evil (P3-03 `race.camp`).
- **Side of a guild kind** K(s): 1 bright, 2 dark or 0 both, from the data (2).
- **Effective side** K'(g): K(s(g)) when some race of side K(s(g)) has `race.present` = 1, else 0. A guild with K(s(g)) != 0 and K'(g) = 0 is **renegade** (Paul, Q-FA-00-3: a side with no present race still has its two guilds, founded by renegades of the other side).
- **Of the side**: civilization c is of g's side when K'(g) = 0 or side(c) = K'(g).
- **Chapter** of g in settlement u: a `chapter` relation row (a = g, type 7; b = u, type 4) in force. A guild holds at most one chapter per settlement at a time.
- **Reach** R_g: the civilizations that own a settlement holding an open chapter of g, ascending; **reached** c means c is in R_g.
- **House** H(g): g's open **mother house**, a site of kind 8 standing in a settlement that holds a chapter of g (6). `faction.seat` is the first house (the founding's); later houses are sites of kind 8 opened by a `guild_house_moved`.
- **Live realm**: alive and visible (P3-04 6.2). **Standing**: a settlement whose status is 1 or 2. **Capital** cap(c): `PeoplesSubsystem`'s capital of c (0 none); (r2, F-I4) taken only when that settlement is standing, visible and owned by c. **Most populous** settlement of a set: largest population, then smallest id.
- **Bar**: B(g, c), the year until which g may not open a chapter in c after being driven out (7); 0 none. **Barred** at Y when Y < B(g, c).
- **Link list** L(a) (FA-02 4's list): every c in `AllianceView::partners(a)` with its opening event, then, when the vassal view is set, Ov(a) and every member of Vas(a) not already listed, each with the bond's `vassal_submitted` (`VassalView::bond_event` of the vassal of the pair); ascending civilization id; a partner that is also a vassal link carries the partner's event.
- **Link code** of a link event e: 1 when e = 0 (an origin alliance) or e is an `alliance_formed`, 2 a `trade_opened`, 3 a `vassal_submitted`.
- **Temper** tau(c) = `FigureView::temper(c)` (the effective temper), -1 with no reign. **Corrupted** c: `FigureView::reign_brief(c).corrupt_event` != 0.
- **Draws**: D(stream; a, b, k) is the keyed draw at the step's year Y (a quiet step's start); `chance_pm(u, p)` as P3-05 3.3. L is the step's length in years; Q4 means a quiet step and every chance p of a rule below becomes min(1000, p * L) there. A rule in Q4 that would write an event charged to a civilization c with `quiet_events_left(c)` = 0 is skipped before its draw.
- **E** is the history span: the last simulated year is E - 1; "at E" means the state after it (FA-02's usage).

## 2. The six guilds

Design 9 names four kinds and "two systems"; FA-00 3.1 and Paul's Q-FA-00-3 make six in every world. The data kind `guild` (10.2) holds exactly six definitions:

| s | Key | Title | Side | Work (design 9) | Founders, in order of preference | Recorded founder's ages | Growth town kind |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | `company` | Company of arms | bright | Fighting for hire, guarding, hunting monsters | `general` (r1 `general`, `hero`) | general | 3 town |
| 2 | `college` | College of mages | bright | Study and teaching of magic, spell research | `tower_caster` | caster | 4 city |
| 3 | `warband` | War band | dark | Fighting for hire, raiding, hunting monsters | `general` (r1 `general`, `hero`) | general | 3 town |
| 4 | `coven` | Dark college | dark | Study of dark magic, curses and binding | `tower_caster` | caster | 4 city |
| 5 | `thieves` | Thieves' guild | both | Theft, smuggling, information | `exiled_claimant`, `exile`, `forsworn` | hero | 3 town |
| 6 | `assassins` | Assassins' guild | both | Killing for pay | `forsworn`, `butcher`, `deed_exile`, `exile` | hero | 4 city |

(r3) The founder lists are data (10.2); the recalibration changed them: heroes no longer found the company or the war band (a hero, ranked by `slain`, took the founding before any general), the thieves also take a forsworn hero and the assassins also take an exile (Q-FA-03-2's alternative), so fewer of them are founders of record. Fit 1 `hero` stays a rule but no shipped guild lists it; removing heroes from the martial guilds is put to Paul (25). By the rule of 4.1 a figure is a candidate only for the first kind tried in a step, so while both are unfounded a forsworn hero with a place is offered to the thieves (s = 5) before the assassins (s = 6).

Thieves and assassins are **hidden** guilds (design 9, "no sign on the door"): `guild_kind.hidden` = 1. History records their chapters like any other; hiding them is the runtime's (reading G-R5).

**Founder kinds** (fit codes, the value `fit` of kind 132). Candidates are read from `FigureView::living_figures()` (3.2), ascending id, skipping any figure that already founded a guild:

| fit | Word | Candidate | Order among candidates | Place (4.2) |
| --- | --- | --- | --- | --- |
| 0 | `general` | role 3, status 1, not `bearer_corrupted`, and skill >= `founder_skill_min` or `battles_won` >= `founder_battles_min` | `battles_won` desc, skill desc, id | own realm |
| 1 | `hero` | role 4, status 1, not `bearer_corrupted`, `slain` >= `founder_slain_min` | `slain` desc, id | own realm |
| 2 | `tower_caster` | role 5, status 1, `tower` != 0 (its open tower) | id | the tower's settlement when it has one, else own realm |
| 3 | `exiled_claimant` | role 2, status 2, `host` != 0 | id | host |
| 4 | `exile` | role 2, 3 or 4, status 2, `host` != 0, not `bearer_corrupted` | id | host |
| 5 | `forsworn` | role 4, `bearer_corrupted` | id | wild (`place_region`) |
| 6 | `butcher` | role 3, status 1, `bearer_corrupted` | id | own realm |
| 7 | `deed_exile` | role 3 or 4, status 2, `exile_event` != 0 and that event cites a kind 117 | id | host, else wild |
| 8 | `recorded` | none: a founder of record (figure role 9) created with the founding (4.3) | | 4.3 |

For fit 0 to 2 and 6 the figure's own civilization must be live and of the guild's side; for every fit the place's owner must be (4.2).

(r2) As built, fit 5 checks no status, but `place_region` is filled only for a figure of status 2 (F-I3), so a forsworn hero of status 1 has no place and is skipped (audit, "noted in passing"). (r3) Measured founders by fit at the final tuning, 1,200 guilds of 200 default worlds (validation 10.3): 0 general 271, 1 hero 0, 2 caster 219, 3 claimant 125, 4 exile 81, 5 forsworn 2, 6 butcher 5, 7 deed exile 1, 8 recorded 496 (41.4%).

## 3. Place in the step and seams

### 3.1 Run order (confirms FA-00 4.1)

`EngineConfig::subsystems` becomes: peoples, conflict, renaming, monsters, relations, alliances, vassalage, figures, pantheon, **guilds**, artifacts. `steps()` = T4, T6, Q4. Not a tension source (FA-00 4.1).

Why after the pantheon: it reads every realm link, figure, tower and settlement change of the step, and the pantheon's faction ids (3.2). Why before artifacts: artifacts stays last and may cite a guild's events in a later stage (no occasion row is added here, 22).

| Step | In this order |
| --- | --- |
| T4, Q4 | 5.1 closings; 7 driven out; 6 house moves; 5.2 capital rule; 5.3 growth; 5.4 spread and word; 4 founding |
| T6 | nothing, except in the last year E - 1: 5.1 closings; 6 house moves; 4.4 late founding; 8 the end sweep |

(r2, audit A1) The engine runs T1 to T7 in every tick year, so when E - 1 is a tick year the guilds run twice in it: the T4 pass, then the T6 pass, both at year E - 1.

Every rule runs over the guilds in ascending faction id, except founding (guild kinds 1 to 6 in order). A guild founded in a step takes part in no rule until the next step (P3-04 6.2: it is created in this step), so founding comes last.

**What it sees**: every change of the step by the earlier subsystems, live. Civilizations and settlements founded in the step are invisible (P3-04 6.2). Its own writes are seen by artifacts in the same step and by everyone from the next.

### 3.2 Seams

**`FigureView`** (amends P5-06 7.1; defaults for views that keep no figures, so every existing view compiles unchanged):

```cpp
struct Standing {
    std::int64_t role = 0, civ = 0, status = 0;          // status as figure.status
    std::int64_t skill = 0, battles_won = 0, slain = 0;  // a general's skill and battles won; monsters slain
    std::int64_t tower = 0;                              // the open kind 4 site whose master it is, 0 none
    std::int64_t host = 0, place_region = 0;             // an exile's host (0 the wilds) and the region it is in
    std::int64_t deed_event = 0;                         // 3.2 below
    std::int64_t exile_event = 0;                        // its kind 82 `exiled`, 0 none
    bool bearer_corrupted = false;
};
[[nodiscard]] virtual std::vector<std::int64_t> living_figures() const { return {}; }  // status 1 or 2, ascending id
[[nodiscard]] virtual Standing standing(std::int64_t figure) const { (void)figure; return {}; }
```

`deed_event` is the largest event id among the figure's events of kinds 85 `battle_led`, 87 `hero_rose`, 88 `monster_slain_by_hero`, 90 `tower_founded`, 82 `exiled` and 118 `bearer_corrupted` that name it as a participant; its `start_event` when it has none. `place_region`: the host's capital region at the exile (`host_region`) for an exile, the region of its `bearer_corrupted` for an outlaw; (r2, F-I3) 0 for every figure not of status 2, since a const `FigureView` cannot read a capital's region (only fits 3, 4, 5 and 7 use it).

(r2, F-I2) `deed_event` and `exile_event` are kept by `FiguresSubsystem::sync_deeds(ctx)`, which reads the log appended since its last call (kinds 82, 85, 87, 88, 90, 118; roles `figure`, `winner_general`, `loser_general`, `hero`). The guilds call it at the start of each founding pass, so events of the current step written before the guilds are seen. `FiguresSubsystem::figure_name` returns a `std::string_view` into the figure store; a caller copies it at once (audit A2, 25).

**`FiguresSubsystem::raise_founder(StepContext&, std::int64_t figure, std::int64_t civ, std::int64_t ages, std::int64_t event)`** (new, modelled on `raise_maker`): creates figure `figure` (fatal unless it is `next_figure_id()`) of role **9 `founder`** for civ (race and culture of civ), start_event `event` (its `guild_founded`), with its person name (P5-06's name draw, keyed by the figure id) and its life drawn with the age record `ages` (3 general, 4 hero, 5 caster: `general_age_*`, `hero_age_*`, `caster_age_*`). No epithet. A founder lives and dies of age by P5-06's rules like every figure; it holds no office.

**`PantheonSubsystem`** owns the `faction` rows (P5-08 9); guild rows share its id sequence (FA-00 4.4):
- `next_faction_id() const` (new; the id the next faction of any kind takes);
- `add_faction_seam(const db::FactionRow&)` (new; fatal unless `row.id == next_faction_id()` and `row.kind == 2`): appends a guild row;
- every pantheon rule that iterates factions acts on kind 1 only (a guild is never a following); `DivineView::faction_god` of a guild is 0; `faction_rows()` returns every row, ascending id.

**`MonstersSubsystem::open_site`** accepts kind **8** (guild house), and **`end_site_seam`** accepts an open kind 8 site with ending 7 (P5-04a 21.4's guard, amended).

**`GuildsSubsystem`** (`worldgen/include/worldgen/history/guilds.hpp`; sources `worldgen/src/history/guilds.cpp` for the rules, `guilds_names.cpp` for 4.5, `guild_checks.cpp` for 12.2):

```cpp
GuildsSubsystem(PeoplesSubsystem&, const data::ContentSet&);
GuildsSubsystem(PeoplesSubsystem&, GuildsTuning, std::vector<GuildDef>);   // test seam
void set_figures(FiguresSubsystem*);       // candidates and founders of record (required when enabled; a founding without it is fatal)
void set_pantheon(PantheonSubsystem*);     // faction ids and rows (required when enabled)
void set_sites(MonstersSubsystem*);        // houses (required when enabled)
void set_alliances(const AllianceView*);   // links; nullptr: no link
void set_vassals(const VassalView*);       // links; nullptr: no vassal link
void set_conflict(const ConflictSubsystem*);  // 7 motive 2 (`open_war_events`)
std::span<const Step> steps() const override;  void run(StepContext&) override;
std::vector<db::GuildKindRow> guild_kind_rows() const;   // 12.1, ascending id
const GuildsTuning& tuning() const; const GuildsStats& stats() const;
```

(r2, L-G11) The seams of this section (`raise_founder`, `add_faction_seam`, `open_site` and `end_site_seam` with kind 8) have no test entry of their own; G2, G7, G8 and G12 on every generated world check the rows they write. (r2, audit A3) The test-seam constructor checks only that the orders are 1 to n; it should also refuse more than six definitions (25).

`stages/history.cpp` constructs it after the pantheon and sets: `guilds.set_figures(&figures)`, `guilds.set_pantheon(&pantheon)`, `guilds.set_sites(&monsters)`, `guilds.set_alliances(&alliances)`, `guilds.set_vassals(&vassalage)`, `guilds.set_conflict(&conflict)`; `result.guild_kinds = guilds.guild_kind_rows()`.

**State** (ids only; ordered containers; P3-04 6.9 and the lint rules `history-live-iteration`, `history-held-reference`, `history-member-held-reference`, `history-sequential-rng` apply): per guild kind the faction id (0 unfounded); per guild its current house site and the event that opened it; `chapters_`: `std::map<std::pair<guild, settlement>, std::int64_t>` (open rows and their opening event); `bars_`: `std::map<std::pair<guild, civ>, std::int64_t>` (B); `closed_at_`: `std::map<std::pair<guild, settlement>, std::int64_t>` (the year the last chapter row of the pair closed, for `reopen_years`); `founders_`: `std::set<figure>`; the stats. Rebuilt by the resume replay as every member is (P3-04 16.3).

**Audit A2 of FA-02** (`DivineView::hidden_in`'s span): FA-03 does not call `hidden_in` (reading G-R12).

## 4. Founding

### 4.1 The founding test (T4 and Q4, last in the step; guild kinds s = 1 to 6, each unfounded)

With Y_open(s) = E * `open_permille`(s) div 1000 and Y_late(s) = E * `late_permille`(s) div 1000 (data, 10.2):

```
skip unless Y >= Y_open(s)
F = the first candidate f, over the founder kinds of s in their data order and within a kind in 2's order,
    whose place P(f) (4.2) exists                                        // no draw
if Y < Y_late(s):
    skip if F is none                                                    // no draw
    p = found_permille; Q4: min(1000, p * L); skip if Q4 and quiet_events_left(owner(P(F))) = 0
    if chance_pm(D(hist.guilds.found; s, 0, 0), p): found(s, F, fit(F))
else:
    if F exists: found(s, F, fit(F))                                     // certain, no draw
    else 4.3 (a founder of record)
```

In Q4 the late branch also waits (no write) when the founding realm's `quiet_events_left` is 0, checked after 4.3's draw where 4.3 applies (a later step draws again at its own year); 4.4 guarantees the founding by the last year. A figure is a candidate for at most one guild, the first kind tried; (r2, F-I1, F-T4) this holds per step: the figure chosen as F for a kind (whether or not its draw passes or the budget stops it) is no candidate for a later kind in the same step, and may be one again in a later step unless it founded a guild. `fit(F)` is F's founder kind code (2). (r3) At the shipped `found_permille` 1000 the draw of 143 is still taken but always passes, so a guild is founded at the first tick year at or after Y_open(s) that has a candidate (outside Q4's budget); a kind with no candidate by Y_late(s) gets a founder of record at the first tick year at or after Y_late(s), which is why the founders of record bunch a few years after each kind's late year (16.1).

### 4.2 The place P(f)

1. "own realm": cap(f.civ) when standing and visible, else the most populous standing visible settlement of f.civ, else none.
2. "the tower's settlement": the `settlement` of f's tower site when it is not 0 and is standing and visible; else as 1.
3. "host": cap(f.host) when standing and visible, else the most populous standing visible settlement of f.host; with host 0 (an outlaw), as 4.
4. "wild": the most populous standing visible settlement of `place_region` whose owner is live; else none.

(r2, F-T17) Fit 7 "host, else wild": the host's place when the host is not 0 and has one, else rule 4.

The place must be owned by a live civilization of g's side; otherwise P(f) is none and f is skipped. The founding realm is that owner (`faction.civ`), which for an exile or outlaw is not f's own realm (reading G-R3).

### 4.3 A founder of record (fit 8)

```
C = the live civilizations of the side with a standing visible capital, ascending id
skip (wait for a later step) if C is empty
w(c) = max(1, population of c); W = sum of w(c)
u = D(hist.guilds.place; s, 0, 0) mod W; c = the first in C with cumulative w > u
found(s, recorded founder of c, 8) at P = cap(c)
```

The founder is created by `raise_founder` with the guild's `founder_ages` (10.2). (r2, F-I7) The population of c is the sum of the populations of c's standing visible settlements.

(r2, audit A1) Stream 144's key (s, 0, 0) is not drawn twice in E - 1 although T4 and T6 both run then (3.1): a T4 draw of 144 always ends in a founding (outside Q4 the budget holds, and C was not empty), so 4.4 skips that kind. A separate key for the T6 draw is carried to FA-05 (25).

### 4.4 Late founding in the last year (T6 of E - 1)

Any guild kind still unfounded is founded now by 4.1's late branch (and 4.3), before 8. If no live civilization of its side exists then (cannot happen while a present race keeps a realm; P3 "no race dies out"), it is founded with K' = 0 for this purpose, `renegade` 1, as if its side had no present race. (r2, F-I14) K' 0 is then kept for the guild's whole life, and the late branch or 4.3 runs over every live realm. The invariant of 15 item 1 is checked on the result.

### 4.5 found(s, f, fit): the writes, in this order

1. g = `pantheon.next_faction_id()`; h = `monsters.next_site_id()`; for fit 8, f = `figures.next_figure_id()`. P is the place, c its owner.
2. Append **`guild_founded`** (132): year Y, region P's region, settlement P; participants `guild` g, `founder` f, `civilization` c, `settlement` P, `site` h; values `fit`, `renegade` (1 when K(s) != 0 and K'(g) = 0), `guild_kind` s, `telling` = g mod 3; causes, ascending and distinct: for fit 0 to 7, f's `deed_event`; for fit 8, the event that founded P (P3-05's settlement founding).
3. fit 8: `figures.raise_founder(ctx, f, c, founder_ages(s), the 132)`.
4. Names (4.6): the guild's name, then the house's name.
5. `monsters.open_site`: id h, kind 8, the house name, region and cell (x, y) of P (as a temple stands on its settlement's cell), settlement P, `founder_civ` c, origin Y and the 132.
6. `pantheon.add_faction_seam`: id g, the guild name, kind 2, `subkind` s, civ c, god 0, founder f, seat h, `founded_year` Y, `founding_event` the 132, ending 0, status 1.
7. Open `chapter`(g, P) with the 132. H(g) = h. Add f to `founders_`.

### 4.6 Names (stream 145 for guilds, 146 for houses; P3-02 4.4's `NameRegistry`, the name filter)

Forms: the founding culture's `guild_forms.<key>` when the culture defines it (10.3), else the definition's `forms`. Slots: `{emblem}`, `{place}` (P's name at Y), `{founder}` (f's bare person name, P5-11b's `{figure:bare}`). Emblems: the definition's `emblems`.

```
for t = 0 .. 15:
    form   = forms[D(hist.guilds.name; s, t, 0) mod |forms|]
    emblem = emblems[D(hist.guilds.name; s, t, 1) mod |emblems|]
    name   = form with its slots filled
    accept when name is not in the registry, passes name_filtered_at_joins, and repeats no word
          (a word of four letters or more appearing twice, compared case-insensitively; P5-07 critic F4)
otherwise (r2, F-I8): over the attempts made, in order, the first "<attempt name> of <P's name>" accepted
           under the same tests; otherwise the first such name that passes the filter and the word test
           (attempt 0's when none does) + " " + the smallest Roman numeral from II to C that makes it new
           (as P5-08's places); else fatal `history: guilds: no name for ...`
add the name to the registry; the guild's emblem is the accepted attempt's emblem
```

The house: the same loop over the definition's `house_forms` with stream **146** and keys (h, t, 0) for the form; slots `{emblem}` (the guild's emblem), `{place}` (the house settlement's name); the same fallbacks with the settlement's name (r2: a house form can repeat a word on every attempt with the emblem fixed, e.g. "The Hollow Moon Hollow", seed 7 at 1024, hence the fallback over every attempt). A moved house (6) is named the same way with its own site id. (r2) `{founder}` is the figure's bare person name. A word for the repeat test is a run split at spaces, of which only the ASCII letters count, lower-cased (so `Kank-Grik` is one word).

## 5. Chapters

### 5.1 Closings (T4, Q4, first; T6 of E - 1; no event, no draw)

For each open row (g, u), ascending (g, u), the first that applies:

1. u is not standing: close with u's `ruin_event`; (r2, F-I5) with `ruin_event` 0, with its `owner_event`.
2. (r2, F-I5) u is standing and its owner is 0 (abandoned): close with u's `owner_event`, for every guild.
3. K'(g) != 0 and u's owner is not of the side: close with u's `owner_event`.

An ending event older than the row's opening event waits (as FA-02 7.1). The row's `until` is the bookkeeping year of the step (FA-02 L-F3); a reader treats the row as ended from its closing event's year. On close, `closed_at_[(g, u)]` = Y. A settlement passing to a realm of the same side keeps its chapter (the new owner is then reached without an event).

### 5.2 Capital rule (no draw)

For each guild g, each c in R_g (the reach at this point), ascending: when c is live, not barred, and cap(c) is standing, visible and holds no chapter of g: open a chapter at cap(c) with **`chapter_opened`** (133) `how` 3, `from` none, `link` 0; cause: the opening event of g's chapter in c with the smallest settlement id. (A realm that moved or lost its capital keeps the guild at its seat.)

### 5.3 Growth within a realm

For each guild g, each c in R_g, ascending, live and not barred:

```
n_c = g's open chapters in c's settlements
skip if n_c >= realm_chapters_max
T = c's standing visible settlements of kind >= min_kind(s(g)) with no open chapter of g and
    no chapter of g closed at a year > Y - reopen_years (closed_at_)
skip if T is empty                                                       // no draw
p = grow_permille (Q4 x L)
if chance_pm(D(hist.guilds.grow; g, c, 0), p):
    u = the most populous of T; open chapter_opened (133) at u, how 0, cause as 5.2
```

At most one growth per guild and realm per step. (r2, L-G10) This is the rule; r1's grouped growth sample in 11.2 contradicted it and is corrected.

### 5.4 Spread and word (one budget)

```
S = R_g at the start of 5.4 (a snapshot: a realm reached in 5.4 is no source this step)
n = 0
for each civilization a ascending, live, of the side, not in S, not barred, while n < spread_step_max:
    t = cap(a) when standing and visible, else the most populous standing visible settlement of a; skip if none
    from = the smallest c in L(a) with c in S, with its link event e
    if from exists:
        p = spread_permille (Q4 x L)
        if chance_pm(D(hist.guilds.spread; g, a, 0), p):
            open at t: chapter_opened (133), how 1, `from` = from, `link` = link code of e;
            causes: the opening event of from's chapter with the smallest settlement id, and e when e != 0
            n = n + 1
    else if Y - founded_year(g) >= word_years:
        p = word_permille (Q4 x L)
        if chance_pm(D(hist.guilds.word; g, a, 0), p):
            open at t: chapter_opened (133), how 2, cause g's guild_founded; n = n + 1
```

A spread or word opening is the realm's first chapter; its capital receives it (design 9: "a realm's capital has all four").

### 5.5 What a chapter_opened writes

Region u's region, settlement u; participants `guild` g, `civilization` owner(u), `settlement` u, `from` (only for how 1); values `how` (0 grown, 1 along a link, 2 by word, 3 at the capital, 4 at the end of the age), `link` (0 to 3), `telling` = (g + u) mod 3. Then open `chapter`(g, u) with it.

## 6. The mother house (T4, Q4 after 7; T6 of E - 1 after 5.1)

For each guild g ascending, when the chapter at H(g)'s settlement v has closed in this step or earlier (not open):

```
how = 0 when the closing event is v's ruin_event, 1 when it is v's owner_event, 2 when it is a guild_driven_out
U = g's open chapters in standing visible settlements whose owner is live and of the side
if U not empty: u = the most populous of U; opened = 0
else: u = the most populous standing visible settlement of a live, unbarred civilization of the side; opened = 1
      (none: the most populous of any live civilization; none at all: the rule waits)
      (r2, L-G9) when u already holds an open chapter of g (one U refused and 5.1 has not yet closed, a closing
      that waits): opened = 0, the house moves into it and no chapter row is opened
h' = monsters.next_site_id(); name it (4.6, stream 146, key h')
append guild_house_moved (135): region u's region, settlement u; participants guild g, civilization owner(u),
    settlement u, site h', former H(g), from_settlement v; values how, opened, telling = (g + h') mod 3;
    cause: the event that closed the chapter at v
end_site_seam(H(g), Y, the 135, 7)                       // abandoned
open_site kind 8 at u (as 4.5 item 5, origin the 135); H(g) = h'
if opened: open chapter(g, u) with the 135
```

Q4: skipped (and retried next step) when `quiet_events_left(owner(u))` = 0. (r2) Through L-G9's case a sided guild's house can stand in a town of the other side while that town's closing waits (audit, "noted in passing"); G12 holds. A guild therefore never ends in history: it always has an open house in one of its chapters (reading G-R4). `faction.ending` stays 0 and `status` 1 for every guild.

## 7. Driven out (T4, Q4 after 5.1; rare)

For each guild g ascending with |R_g| >= 2, then each c in R_g ascending, live: the motive m is the first that holds:

| m | Condition | Cause (with g's opening event of its smallest-settlement chapter in c) |
| --- | --- | --- |
| 1 a dark heart | c is corrupted and s(g) != 6 (assassins thrive under a dark ruler) | the reign's `corrupt_event` (a 117) |
| 2 war with its founders | civ(g) is live, != c, and a principal of an open war of c on the other side from c (r2, F-I6: c the other principal, or c joined on the other side; a realm that joined the founding realm's war as its ally does not qualify), read from `ConflictSubsystem::wars()`, the smallest such `war_declared` | that `war_declared` |
| 0 a just ruler | g is hidden (s = 5 or 6) and tau(c) = 4 just | c's reigning ruler's `came_to_rule` when recorded, else none |

No motive: no draw.

```
p = drive_permille; factor drive_motive_permille[m] (p = min(1000000, p * f div 1000)); cap 1000; Q4 x L
if chance_pm(D(hist.guilds.drive; g, c, 0), p):
    k = g's open chapters in c
    append guild_driven_out (134): region 0, settlement 0; participants civilization c, guild g;
        values motive m, chapters k, telling = (g + c) mod 3; causes as the table, ascending, distinct
    close each of those chapter rows with it (ascending settlement); B(g, c) = Y + return_years
```

At most one driving-out per guild per step (the loop stops for g after a success). (r2, L-G7) For motive 2 a reader takes civ(g) as live until its ending event: founded by an earlier event and not ended by an earlier one, so a founding realm ended later in the same year still counts. (r2) With the shipped `drive_permille` 1 and factors just 0, dark 3000, war 1000 (10.4), p is 0 for motive 0, 3 for motive 1 and 1 for motive 2: motive 0 does not occur at the shipped tuning. Kind 134 joins P5-06 6.4 rule 3's deed list (the ruler is named, as for 107 and 108).

## 8. The end of history (T6 of E - 1, after 4.4 and 6)

For each guild g ascending that is not renegade, each live civilization c of the side, ascending, not barred, visible in this step, with cap(c) standing and visible and holding no chapter of g (r2: a capital founded in this last step, for instance a refuge a realm fled to in E - 1, is not visible and is skipped; see 15 item 2): open a chapter at cap(c) with **`chapter_opened`** `how` 4 (cause: g's `guild_founded`; no draw, no budget). This keeps design 9's "a realm's capital has all four" as a hard rule at E (Q-FA-03-1); calibration keeps it a safety net (target GU6).

# Part 2. Carried items

## 9. Carried items (FA-00 3.4; FA-02 25)

| # | Item (source) | Handling |
| --- | --- | --- |
| 1 | The viewer draws towers above artifacts while `draw_markers` draws artifacts above towers (P5-11; FA-00 3.4, FA-03 as the first sub-stage to add a marker) | `draw_markers` takes the viewer's order, which the P5-04a ruling set (towers drawn last and hit first). (r2, F-I12, K11) As built, from the bottom: passes, places, faded and old ruins, ruins, mines and sanctums (in their old place, between ruins and standing settlements), standing settlements, capitals, shrines and temples, **guild houses (25)**, artifacts, towers. The `markers.txt` hashes of `world-hashes.sh` and `p4-04-markers.txt` move (19); headless check M22 (13.4). Done |
| 2 | FA-02 audit A2: the span of `DivineView::hidden_in` dies at the next change of a hidden row | FA-03 does not call it (3.2); stays open for FA-04 |
| 3 | FA-02 25 item 7: three debug test entries above 600 s | The build engineer splits them before this branch adds tests; FA-03 adds nothing to them or to `-faiths*` (18.1). (r2) At integration the slowest `linux-clang-debug` entry was `-artifacts-property-b` at 523 s, none above 600 s |
| 4 | FA-02 25 item 6: `fa_02_faiths_reference.py check-world --replay` needs `--tuning shipped` and ignores `--divine-activity` | (r2) Done in integration part 2, not by the test writer (F-T27): the replay reads `param.divine_activity` from the world's meta and the usage line says a shipped world needs `--tuning shipped` (no golden moved) |

# Part 3. Data and catalogue

## 10. Streams, data and tuning

### 10.1 Streams (appended to `core/streams.hpp` after the 142nd, in this order; 150 in all)

| # | Stream | Key (a, b, k) | Year | Drawn |
| --- | --- | --- | --- | --- |
| 143 | `hist.guilds.found` | (s, 0, 0) | Y | once per unfounded kind per step before its late year, when a candidate exists (4.1) |
| 144 | `hist.guilds.place` | (s, 0, 0) | Y | once per step in which 4.3 runs for kind s (once per world unless a quiet step's budget defers it) |
| 145 | `hist.guilds.name` | (s, t, 0) and (s, t, 1) | Y | at the founding, t = 0 .. 15 as needed (4.6) |
| 146 | `hist.guilds.house_name` | (h, t, 0) | Y | per house, h its site id (4.6, 6) |
| 147 | `hist.guilds.grow` | (g, c, 0) | Y | once per eligible guild and realm per step (5.3) |
| 148 | `hist.guilds.spread` | (g, a, 0) | Y | once per candidate with a link per step (5.4) |
| 149 | `hist.guilds.word` | (g, a, 0) | Y | once per candidate without a link per step (5.4) |
| 150 | `hist.guilds.drive` | (g, c, 0) | Y | once per guild and realm with a motive per step (7) |

Each (stream, year, key) is drawn at most once: one guild per kind, unique site ids, and 5.4 draws each a at most once per guild and step. (r2, audit A1) r1 also gave "one step per year", which does not hold in E - 1 (T4 and T6 both run, 3.1). There only 4.4's draws can repeat a T4 key: 143 is not drawn after Y_late(s), which is below E - 1 at every shipped window, and 144 is not drawn again because a T4 draw of it always ends in a founding (4.3).

### 10.2 Data kind `guild` (new, required; `game/data/guilds/*.toml`, one file per guild; enters `content_hash`)

| Field | Type | Meaning |
| --- | --- | --- |
| `order` | int(1, 6) | the guild kind id s; the six values 1 to 6 each once |
| `title`, `noun` | string | "Company of arms", "company" (report, viewer, template words) |
| `side` | `bright`, `dark`, `both` | K |
| `work` | string | design 9's work (echoed) |
| `hidden` | int(0, 1) | no sign on the door |
| `founders` | list of founder-kind words (2), 1 to 4, distinct, without `recorded` | 4.1 |
| `founder_ages` | `general`, `hero`, `caster` | 4.3 |
| `min_kind` | int(1, 5) | 5.3 |
| `open_permille`, `late_permille` | int(0, 1000) | 4.1; open < late |
| `forms` | list of strings, 1 to 9 | 4.6, slots `{emblem}`, `{place}`, `{founder}` |
| `emblems` | list of strings, 4 to 32 | 4.6 |
| `house_forms` | list of strings, 1 to 9 | 4.6, slots `{emblem}`, `{place}` |

(r2, F-I11) The forms are checked by a `StringGrammar` of the data loader (letters, single spaces, `'` and `-`, and the slots `{emblem}`, `{place}`, `{founder}`, each at most once; house forms without `{founder}`), not by `check_names_form_text`, which knows only the culture name forms.

Shipped (names are taste, the critic reads them). (r3) Final tuning: every window opens at 200 per mille and closes between 650 and 800, inside Paul's answer to Q-FA-03-7 (open at 200 to 350, close at 650 to 800); the late years are spread over the six kinds so the founders of record do not all fall together. r1's windows and founder lists are in brackets where they differ; r2's interim 150, 920 for every kind is withdrawn.

| Key | order | side | hidden | founders | ages | min_kind | open, late | forms | house_forms |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `company` | 1 | bright | 0 | general (r1 general, hero) | general | 3 | 200, 650 | `The Company of the {emblem}`, `The {emblem} Company`, `The Free Company of {place}` | `The Hall of the {emblem}`, `The {emblem} Hall` |
| `college` | 2 | bright | 0 | tower_caster | caster | 4 | 200, 800 (r1 250, 700) | `The College of the {emblem}`, `The {emblem} College`, `The Collegium of {place}` | `The House of the {emblem}`, `The {emblem} Schola` |
| `warband` | 3 | dark | 0 | general (r1 general, hero) | general | 3 | 200, 700 (r1 200, 650) | `The {emblem} Band`, `The Horde of the {emblem}`, `The {emblem} Warband` | `The {emblem} Pit`, `The Camp of the {emblem}` |
| `coven` | 4 | dark | 0 | tower_caster | caster | 4 | 200, 775 (r1 250, 700) | `The Coven of the {emblem}`, `The {emblem} Circle`, `The Black School of {place}` | `The {emblem} Hollow`, `The Den of the {emblem}` |
| `thieves` | 5 | both | 1 | exiled_claimant, exile, forsworn (r1 without forsworn) | hero | 3 | 200, 750 (r1 300, 750) | `The {emblem}`, `The Brotherhood of the {emblem}`, `The {emblem} of {place}` | `The {emblem} Cellar`, `The Back Room of the {emblem}` |
| `assassins` | 6 | both | 1 | forsworn, butcher, deed_exile, exile (r1 without exile) | hero | 4 | 200, 800 (r1 350, 800) | `The {emblem}`, `The House of the {emblem}`, `The {emblem} Brotherhood` | `The {emblem} Hall`, `The Quiet House of the {emblem}` |

With the default span E = 6000 the late years are 3900 (company), 4200 (war band), 4500 (thieves), 4650 (coven) and 4800 (college, assassins); no guild is founded after about 4825 in a default world (16.1 GU3).

Emblems (eight each): company `Grey Shield`, `Iron Banner`, `Red Lance`, `Silver Spur`, `Broken Spear`, `White Hart`, `Black Boar`, `Golden Helm`; college `Seventh Star`, `Silver Key`, `Open Eye`, `Azure Flame`, `Quiet Lamp`, `Ninefold Ring`, `White Quill`, `Moon Gate`; warband `Red Fang`, `Broken Skull`, `Black Hand`, `Bloody Axe`, `Iron Tusk`, `Burning Eye`, `Crow Banner`, `Gnawed Bone`; coven `Withered Hand`, `Green Flame`, `Hollow Moon`, `Bone Crown`, `Weeping Eye`, `Seventh Curse`, `Smoking Mirror`, `Grey Rot`; thieves `Velvet Glove`, `Quiet Feet`, `Open Door`, `Grey Cloak`, `Silent Key`, `Crooked Coin`, `Night Market`, `Soft Step`; assassins `Black Lily`, `Silent Blade`, `Last Breath`, `Red Thread`, `Pale Hand`, `Hidden Thorn`, `Cold Kiss`, `Long Night`. Work texts: 2's table.

**Data checks** (P3-01's form, messages exact): `guilds_six`: `guild definitions are not six with order 1 to 6`; `guilds_sides`: `guild sides are not two bright, two dark and two both`; `guild_window`: `guild <key> open_permille <a> is not below late_permille <b>`; `guild_founder`: `guild <key> founder <word> is unknown`; the slot grammar through `check_names_form_text` (unknown slot: P3-02's message).

### 10.3 Culture field (optional)

`naming.guild_forms`: a table keyed by guild keys, each a list of (r2, L-G5) 0 to 9 forms with 4.6's slots; absent, a missing key or an empty list: the definition's `forms`. The keys are the six shipped guild keys; any other key is a load error of the record (F-I9). Shipped: `dwarven` gives `company = ["The {emblem} Hammers", "The Company of the {emblem}"]` and `elven` gives `college = ["The {emblem} Conclave", "The College of the {emblem}"]`; no other culture defines it (interim). `p3_data_reference.py` learns the field.

### 10.4 `history.guilds` (new fixed id of kind `history`; `game/data/history/guilds.toml` and both fixture roots)

Every field required. "Default" is the code default of a hand-made tuning; with `enabled` 0 nothing happens (I0, 15 item 12).

| Field | Type | Shipped | Default | Rule |
| --- | --- | --- | --- | --- |
| `enabled` | int(0, 1) | 1 | 0 | all |
| `found_permille` | int(0, 1000) | 1000 (r1 4; r2 200): certain at the first tick year with a candidate (4.1) | 0 | 4.1 (per tick year) |
| `founder_skill_min` | int(0, 1000000) | 0 (r1 780; r2 600): every living general qualifies by skill | 0 | 2 |
| `founder_battles_min` | int(0, 1000) | 1 (r1 3) | 0 | 2 |
| `founder_slain_min` | int(0, 1000) | 0 (r1 1); no shipped guild lists the hero founder kind (2) | 0 | 2 |
| `grow_permille` | int(0, 1000) | 8 | 0 | 5.3 |
| `realm_chapters_max` | int(1, 16) | 3 | 1 | 5.3 |
| `reopen_years` | int(0, 10000) | 100 | 0 | 5.3 |
| `spread_permille` | int(0, 1000) | 12 | 0 | 5.4 |
| `spread_step_max` | int(1, 16) | 2 | 1 | 5.4 |
| `word_permille` | int(0, 1000) | 2 | 0 | 5.4 |
| `word_years` | int(0, 10000) | 300 | 0 | 5.4 |
| `drive_permille` | int(0, 1000) | 1 (r1 2; the lowest non-zero value) | 0 | 7 (0: none) |
| `drive_motive_permille` | record {just, dark, war} int(0, 4000) | 0, 3000, 1000 (r1 1000, 2000, 1500). (r3) Motive 0 "just" stays off: with `drive_permille` 1, p = 1 * f div 1000 is 0 for any factor below 1000, and at 1000 a driving-out falls in about 90% of worlds; it waits for a finer rate unit (FA-03a, 25) | all 1000 | 7 |
| `return_years` | int(0, 10000) | 300 | 0 | 7 |

Data check `guilds_spread`: `spread_permille <a> is below word_permille <b>` (word is the slower path). No setting scales this tuning (FA-00 4.6).

**Fixture tunings** (in memory): **`guilds-small`**: shipped with `found_permille` 200, `grow_permille` 200, `spread_permille` 300, `word_permille` 100, `word_years` 20, `drive_permille` 300, `return_years` 50, `reopen_years` 10, and every definition's windows at 50, 300 (r2, F-T21: written as the two fixture fields `guild_open_permille` and `guild_late_permille`, applied to every definition), so that every kind and path occurs in a 512 world; **`guilds-forced`**: `guilds-small` with `found_permille` 1000, `drive_permille` 1000 and `founder_skill_min` 0; **`zero`**: shipped with `enabled` 0.

## 11. Event kinds and templates

### 11.1 Catalogue (appended after 131; caused 1 for every kind; charged civilization = first civilization role)

| id | key | region | settlement | roles (seq: role, type, min-max) | values (seq: key, range) |
| --- | --- | --- | --- | --- | --- |
| 132 | `guild_founded` | 1 | 1 | 1 `guild` faction 1-1; 2 `founder` figure 1-1; 3 `civilization` civ 1-1; 4 `settlement` settlement 1-1; 5 `site` site 1-1 | 1 `fit` 0-8; 2 `renegade` 0-1; 3 `guild_kind` 1-6; 4 `telling` 0-2 |
| 133 | `chapter_opened` | 1 | 1 | 1 `guild` faction 1-1; 2 `civilization` civ 1-1; 3 `settlement` settlement 1-1; 4 `from` civ 0-1 | 1 `how` 0-4; 2 `link` 0-3; 3 `telling` 0-2 |
| 134 | `guild_driven_out` | 0 | 0 | 1 `civilization` civ 1-1; 2 `guild` faction 1-1 | 1 `motive` 0-2; 2 `chapters` >= 1; 3 `telling` 0-2 |
| 135 | `guild_house_moved` | 1 | 1 | 1 `guild` faction 1-1; 2 `civilization` civ 1-1; 3 `settlement` settlement 1-1; 4 `site` site 1-1; 5 `former` site 1-1; 6 `from_settlement` settlement 1-1 | 1 `how` 0-2; 2 `opened` 0-1; 3 `telling` 0-2 |

The charged civilization of 132 is the founding realm, of 133 the owner, of 134 the realm, of 135 the new house's owner. No value is appended to an existing kind. **Browser** (amends P4-05 4.4): the twelfth kind group, **`factions` = 11**, for kinds 132 to 135 (`ALL_GROUPS` 0xFFF); FA-04 adds its kinds to it. `event_symbol` plain.

### 11.2 Templates and salience (data, `history.report`; words are taste, the structure is not)

The k-word form `{v?w0|w1|...}` indexes from 0 (P3-04 8.4, P5-08's nine-word limit); `{guild}` renders the faction's name.

| Kind | Sal. | Summary? | Template |
| --- | --- | --- | --- |
| 132 | 60 | yes | `{telling?In\|At\|Within} {settlement} of {civilization}{civilization:under}, {founder} founded {guild}{fit?, gathering the veterans of its campaigns\|, gathering the hunters of monsters\|, from among the students of its tower\|, in the bitterness of exile\|, far from home\|, an outlaw with blood on its hands\|, with the butchers of its wars\|, cast out by a dark ruler\|}{renegade?, a renegade among its own people\|}.` |
| 133 | 10 | no | `{guild} {how?opened a further house\|came\|was heard of by word and came\|followed the court and opened a house\|had a house by the end of the age} in {settlement} of {civilization}{@causes:trade_opened=the roads of trade,alliance_formed=the bonds of alliance,vassal_submitted=the bonds of fealty\| along \|}.` |
| 134 | 55 | yes | `{motive?Under a just ruler\|Its ruler's heart darkened\|At war with the realm that founded it}, {civilization}{civilization:under} {telling?drove out\|banished\|closed the houses of} {guild}.` |
| 135 | 45 | yes | `{guild} {how?left the ruins of\|left\|was driven from} {from_settlement} and {telling?raised a new house\|moved its house\|made its seat} in {settlement} of {civilization}.` |

`{founder}` uses the figure form with its epithet; at fit 8 it is the bare name (`{founder:bare}` is not needed: a founder of record has no epithet). **No dull stream** (FA-00; critics of P5-04a F1, FA-01 F6): 133 is never a summary candidate and not a companion; at full, consecutive 133 events of one year whose sentences are equal with the `settlement` role's text replaced form one line (amends P5-04a 12.4's grouping; names joined `A, B and C`); `telling` is a function of ids (11.1), so neighbouring lines vary; growth is capped per realm (5.3) and reopening waits `reopen_years`. **Milestones** (P3-07 24.5 `own`): 132 for its `civilization`, 134 for its `civilization`. Cause words of P5-08 8.2 and later lists gain nothing.

Samples (illustrative names): `In Harlford of the Kingdom of Harl under Aldred II, Berec the Hammer founded the Company of the Grey Shield, gathering the veterans of its campaigns.` / `The Company of the Grey Shield came to Durnhold of the Hold of Durn along the bonds of alliance.` / `The Company of the Grey Shield opened a further house in Ashby of the Kingdom of Harl.` (r2, L-G10: r1 showed two growths of one realm grouped, which 5.3 forbids; grouping still applies to same-year 133 lines of equal text, e.g. two realms reached by word, and H27 tests it on a hand-made pair) / `Under a just ruler, the Kingdom of Harl under Edda drove out the Velvet Glove.` / `The Iron Tusk Band left the ruins of Gorrak and moved its house in Snagmire of the Horde of Krug.`

## 12. Schema 18 and reader checks

### 12.1 Schema 18 (hard rule 7)

- **DDL**: the `faction` statement gains `subkind INTEGER NOT NULL` as its last column (after `status`): `CREATE TABLE faction (id INTEGER PRIMARY KEY, name TEXT NOT NULL, kind INTEGER NOT NULL, civ INTEGER NOT NULL, god INTEGER NOT NULL, founder INTEGER NOT NULL, seat INTEGER NOT NULL, founded_year INTEGER NOT NULL, founding_event INTEGER NOT NULL, ended_year INTEGER, ending_event INTEGER NOT NULL, ending INTEGER NOT NULL, status INTEGER NOT NULL, subkind INTEGER NOT NULL) STRICT`. A new statement is appended after `artifact_holding`: `CREATE TABLE guild_kind (id INTEGER PRIMARY KEY, key TEXT NOT NULL UNIQUE, title TEXT NOT NULL, noun TEXT NOT NULL, side INTEGER NOT NULL, hidden INTEGER NOT NULL, min_kind INTEGER NOT NULL, work TEXT NOT NULL) STRICT` ((r2) 41 tables and 9 indexes; `DDL_STATEMENTS` holds 41; r1's "38" was counted from P5-08).
- **`guild_kind`**: an echo of the `guild` data (as `artifact_kind` echoes its data), written by the history stage in id order whenever it runs, six rows with the shipped data: `id` = `order`, `side` 0 both, 1 bright, 2 dark.
- **Codes**: `faction.kind` 2 guild; `faction.subkind` 0 for a cult, the `guild_kind` id for a guild (FA-04 may use it for orders); `site.kind` 8 guild house (ending 0 or 7); `figure.role` 9 founder; `relation.kind` key **`chapter`** (a = a faction of kind 2, type 7; b = a settlement, type 4; asymmetric; opened by 132, 133 or 135; closed by the settlement's ruin event, its owner event or a 134).
- `db::FactionRow` gains `subkind`; `db::GuildKindRow` is new; `read_faction_rows` and the digest read both.
- `SCHEMA_VERSION`, `PRAGMA user_version` and `meta.schema_version` become **18**; readers refuse 17 (`world schema version 17, this build reads 18`). (r2, L-G1) The empty world is **55 pages** (225,280 bytes; schema 18 adds two root pages, the `guild_kind` table and its key autoindex; r1's estimate of 49 started from P5-08's 48) and its bytes change, so `p0-worlds.txt` is re-recorded.
- `docs/specs/schema.md`: the DDL section at version 18; section 5's row "17 -> 18 with generator 0.37.0 (FA-03): table guild_kind; column faction.subkind; faction.kind 2 guild; site.kind 8 guild house; figure.role 9 founder; relation kind chapter; event kinds 132 to 135; readers refuse 17. Proposals 'Schema 18: the six guilds (FA-03)'"; section 6's rows of 132 to 135. Proposals entry text: this section. (r2, audit A4) The proposals entry "Schema 18: the six guilds (FA-03)" is added by the lead at merge.

### 12.2 Checks (one function `guild_tables_problem` in `worldgen/src/history/guild_checks.cpp`, called by both readers after `faith_tables_problem`, so both give the same first error; forms as FA-01 15.2; first failing row in id or key order)

Order: the `guild_kind` rows (G1), the faction rows of kind 2 (G2, G3), the `chapter` rows in key order (G4 to G6), the kind 8 sites in id order (G7), the role 9 figures in id order (G8), then the events 132 to 135 in id order (G9 to G12); value ranges first, by the generic check (P5-03 16.4).

| # | Check | Reason text |
| --- | --- | --- |
| G1 | `guild_kind` ids 1 to n consecutive, n <= 6, side 0 to 2, hidden 0 to 1, min_kind 1 to 5 | `guild_kind row <id> is not an echo of the data` |
| G2 | a faction of kind 2: subkind a `guild_kind` id, god 0, founder a figure, seat a kind 8 site whose `origin_event` is the `founding_event`, `founding_event` a 132 naming it as `guild` of year `founded_year`; status 1, ending 0, `ended_year` NULL, `ending_event` 0 | `guild fa<k> columns do not fit its founding` |
| G3 | no two factions of kind 2 share a subkind; a faction of kind 1 has subkind 0; no kind other than 1 or 2 | `faction fa<k> kind <kind> subkind <s> is not allowed` |
| G4 | a `chapter` row: a_type 7 of a faction of kind 2, b_type 4; its `since_event` is a 132 or 133 naming a as `guild` and b as `settlement`, or a 135 naming them with `opened` 1, of year `since` | `chapter since_event <e> does not open it` |
| G5 | no two `chapter` rows of one pair in force in one year | `chapter rows overlap for fa<g> in s<u> in <year>` |
| G6 | (r2, L-G2) a closed row's `until_event` closes b: it names b as a participant or as its `event.settlement`, or is b's `ruin_event`, or falls in a year b changed owner (a `sacked`, `region_ceded` or `civ_conquered` may name only a region or a realm); or it is a 134 naming a as `guild` and, as `civilization`, b's owner at the 134's year | `chapter until_event <e> does not close it` |
| G7 | a kind 8 site: `origin_event` a 132 or 135 naming it as `site`, `settlement` that event's settlement; ending 0, or 7 with `ending_event` a 135 naming it as `former` (and its year) | `guild house si<id> does not fit its events` |
| G8 | a figure of role 9: `start_event` a 132 naming it as `founder` with `fit` 8 | `founder f<id> was not recorded by its founding` |
| G9 | every 132: opens exactly one `chapter` row (its guild, its settlement); its `founder` is the faction's founder; `fit` 0 or 6 with role 3, 1 or 5 with role 4, 2 with role 5, 3 with role 2, 4 or 7 with role 2, 3 or 4, 8 with role 9; `guild_kind` = the faction's subkind | `guild_founded e<id> and its guild disagree` |
| G10 | every 133: opens exactly one `chapter` row; `from` present exactly when `how` is 1; `link` 0 exactly when `how` != 1 | `chapter_opened e<id> and its row disagree` |
| G11 | every 134 closes exactly `chapters` rows of its guild, each in a settlement its civilization owned at the 134's year | `guild_driven_out e<id> and its rows disagree` |
| G12 | every 135: its `site` is a kind 8 opened by it in its settlement; its `former` ends with code 7 by it; `opened` 1 exactly when it opens a `chapter` row | `guild_house_moved e<id> and its houses disagree` |

(r2) As built: a settlement's owner at a year is read from `settlement_census` (the latest row at or before the year); G6 and G11 also accept the row before the year, since a change later in the same year is booked at it (F-I10, F-T23). Value ranges are checked first; `chapters` is at least 1. Message prefixes as FA-01 15.2 and FA-02 (F-T2): `corrupt table '<table>': row <id>: ` for `guild_kind`, `faction`, `site` and `figure`; `corrupt table 'relation': row (<a_type>, <a_id>, <b_type>, <b_id>, chapter, <since>): ` for chapter rows; `corrupt table 'event': row <id>: ` for G9 to G12. G2 and G3 run per faction row in id order, G2 first; a duplicate subkind is reported at the later row (F-T3).

**Amended existing checks**: (r2, L-G3) P5-08 9's faction checks, invariants and stats apply to cults (kind 1) only (its `kind <k> is not 1` becomes G3's); P5-06 8.5's figure checks accept role 9; P5-02 11.4's site checks accept kind 8 (origin kinds 132 and 135; ending 0 or 7); the shared site check of `monster_tables_problem` lists 132 and 135 among origin kinds for kind 8.

# Part 4. Report and viewers

## 13. Report v18, timeline, browser, viewer (amends P3-07, new section for v18; P4-01, P4-04, P4-05)

### 13.1 History report

1. Header **`# worldgen history v18`** at both levels.
2. **`[guilds]`** (new block directly after `[faiths]`):
   ```
   [guilds]
   guilds: <n> (by a figure of the chronicle <f>, by a founder of record <r>, renegade <x>); chapters at E <c> in <m> realms; opened <o> (by link <l>, by word <w>, at the end <z>); driven out <d>; houses moved <h>
     fa<id> <name>, <title>[, hidden][, renegade]: founded <year> e<id> by f<id> <name> (<fit word>) in s<id> <name> of c<id> <name>; house si<id> <name> in s<id> <name>; chapters at E <k> in <j> realms[: c<id> <name> <k1>[, ...][ and <q> more]][; driven out of c<id> <name> <year>[, ...]][; houses moved <h>]
   ```
   Fit words: `a general`, `a hero`, `a caster of a tower`, `a claimant in exile`, `an exile`, `a forsworn hero`, `a butcher`, `an exile of a dark deed`, `a founder of record`. Realms in the chapter list by chapters descending, then id. **Full**: every guild in faction id order, the full realm list, and after each guild line one line per open chapter at E, `    s<id> <name> (c<id> <name>) since <year> e<id>`, ascending settlement. **Summary**: the six guild lines, the realm list at most 4 then ` and <q> more`, no chapter lines. `guilds: none` when no guild exists (a hand-made world or `enabled` 0). All references are segments (P4-05).
   (r2) `renegade <x>` counts guilds whose 132 has `renegade` 1 (sided guilds with no present race of their side), not founders from exile; `chapters at E 1 in 1 realms` keeps the plural form (F-T15, F-T16).
3. **`[civilizations]`**: after `vassals:`, `  guilds: fa<id> <name> <k>[, ...]` (guilds with open chapters in the realm's settlements at E, or at its end, ascending faction id; k the count); printed only when not empty; tagged segments. (r2, F-I13, F-T12) For an ended realm: the chapter rows in force in its last year (its ending year - 1) in the settlements it owned then (census).
4. **`[sites]`**: a house line `si<id> <name>: house of <guild> (fa<k>)` followed by the block's usual tail; a moved house has the existing ending word `abandoned`.
5. **`[figures]`**: role 9's word is `founder`; the summary gains a pick for role 9 as for every role. (r2, R-1, F-I13) The count line gains `, founders <n>` after the smiths; the summary's reserved picks gain role 9 after the general (only four roles had a reserved pick before). The `[faiths]` block and the pantheon's stats count factions of kind 1 only.
6. **Chronicle**: the templates of 11.2; summary candidates 132, 134, 135; grouping of 133 at full.
7. **`[stats]`** (full; appended after `refuges_at_end`, in this order): `guilds_founded`, `guilds_by_fit` (`<f0>/<f1>/.../<f8>`), `guilds_renegade`, `guild_founding_last_500` (132 with year >= E - 500), `guild_chapters_opened`, `chapters_by_how` (`<h0>/<h1>/<h2>/<h3>/<h4>`), `guild_chapters_at_end`, `guild_realms_at_end` (distinct realms reached by any guild at E), `guild_capitals_held` (standing capitals at E holding every guild of their side, of all standing capitals; `<a>/<b>`), `guilds_driven_out`, `guild_houses_moved`, `guild_events` (132 to 135). Printed always, zero when the catalogue lacks the kinds. (r2) `guild_capitals_held` counts every standing capital as defined, including those exempt from the capital rule (15 item 2: barred, or not standing and visible at E - 1), so `<a>` below `<b>` does not mean the hard rule failed; a renegade guild (K' 0) counts as of every realm's side (F-T10). `guild_chapters_opened` counts 133 events only (the sum of `chapters_by_how`), and `guild_realms_at_end` the distinct owners of settlements holding an open chapter at E (F-T10, F-T11).
8. **Length**: the default summary median at most **770** lines on each sample (FA-02: 689.5, 690.5; the block adds 8 lines, the chronicle about 6 to 10). FA-00's 800 stays the ceiling. (r3) Measured at the final tuning (validation 10.3): 704.5 and 706.5.

### 13.2 Timeline (amends P4-01)

From the `faction`, `site`, `guild_kind` and `relation` rows (in force: since <= Y < until):

```cpp
std::vector<std::int64_t> guilds_at(std::int64_t year) const;                              // founded by year, ascending
std::int64_t guild_kind_of(std::int64_t faction) const;                                    // subkind; 0 not a guild
std::vector<std::int64_t> chapters_at(std::int64_t settlement, std::int64_t year) const;   // guilds, ascending
std::vector<std::int64_t> chapter_places_at(std::int64_t guild, std::int64_t year) const;  // settlements, ascending
std::int64_t guild_house_at(std::int64_t guild, std::int64_t year) const;                  // site, 0 none
```

Library: `std::string_view guild_side_word(std::int64_t side)` (`both`, `bright`, `dark`) and the `guild_kind` rows by id (title, noun, hidden). `following_word_at` returns 0 for a faction of kind 2; `sites_existing` and `site_at` include kind 8. Dumps D(Y) gain `chapter <g> <u> <since>` per row in force, ascending (g, u). (r2) The static dump has no guild lines (only D(Y) was named).

### 13.3 Browser (amends P4-05)

Group 11 as 11.1. A guild (type 7, kind 2) is selectable; `block` returns its `[guilds]` line at full (with its chapter lines); `civilization_block`'s `guilds:` line as 13.1 item 3; `search` finds guilds by name. `EventFilter` gains no field. (r2, F-I15) As built there is no public `guild_block`: `BrowserIndex::cult_block` of a guild faction returns its `[guilds]` line at full with its chapter lines; `search` finds factions of kind 2 by name, after the artifacts.

### 13.4 Viewer (viewer engineer)

(r2) As built:

- **Factions tab** (the fifth tab, beside Gods), following the shown year: the guilds founded by that year, each with its title, side, `hidden` mark, founder (link), founding year, house and its chapters at the year by realm; selecting a guild selects it in the browser, and its chapter towns are framed in gold (in place of r1's dimming mask). FA-04 adds orders to it.
- **Markers**: glyph **25 `guild house`** (`MarkerOptions::guild_houses`, the Markers group's `Guild houses` box, on by default), at the free corner (+7, -7) of its settlement; drawn in 9 item 1's order. (K10) The glyph is a banner on a pole on a 3-cell grid: the pole in ink from (-1, -2) to (-1, 2), the banner filled at dx 0 to 1, dy -2 to 0, inked at its edge (2, -2) to (2, 0), then the halo rule; fill `MARKER_GUILD_HOUSE` (190, 120, 50); glyph cache slot 30 of 31 (L-G8). House hover `<name> (house of <guild>), since <year>`. Settlement hover appends `, guilds: <name>[, <name>]` from `chapters_at` (hidden guilds shown, as hidden cults are, FA-02 Q-FA-02-4; reading G-R5).
- **Headless checks**: **K0** (option `--expect-guilds`): on the main check world at the present the Factions tab lists six guilds; at a year before the first founding it lists none; a settlement with a chapter names its guilds in the hover; the house glyph pixels equal `worldgen-cli render --markers`'s. **K1** (`--expect-guild-driven-out`): a 134's detail has its motive and its sentence links the guild and the realm; the guild's chapters in that realm are listed the year before and gone in its year (tab and hover). **K2** (`--expect-house-move`): for a 135, the former house's entry the year before, the new house's entry and hover in its year, and the tab's house row follows. **M22**: where a tower and an artifact share a pixel, the viewer and `draw_markers` show the tower. **B20**: kinds 132 to 135 in `factions`.
- **Check worlds** at 512 (r3, re-picked after the recalibration, from validation 10.7): seed **93** (main: dark deed, casting out, refuge, and the guild checks K0 to K2, M22 and B20), **61** (library), **90** (depths and pantheon), **54** (vassal and faith change). `gdext-terrain-check` uses seed **43** at 512. (r2's seeds 85, 46 and 53 lost their features at the final tuning.)
- The 3D track is told: `MarkerIndex` gains site kind 8 (a building it may draw in its town), `Timeline` gains the reads of 13.2, the colour API is unchanged; `gdext-terrain-check` stays green.

# Part 5. Targets, tests

## 14. For P6 and the runtime

| Who | Reads | From |
| --- | --- | --- |
| P6 site plans | a chapter house in every settlement holding a chapter at E; the mother house as the larger building | `chapter` rows at E; sites of kind 8 open at E |
| P6 quest hooks | a guild driven out of a realm (grievance, a return); an abandoned house in a ruin; a founder's grave or legend | 134 with motive and year; kind 8 sites with ending 7; the founder figure and its death |
| Enrichment pass (design 9 dossier) | founder, founding place and year, side, chapters, rival realms, the realm that drove it out | the faction row, 132 to 135, `chapter` rows by year |
| Runtime | which guilds exist where at the present, hidden or not; NPC membership by town | `chapter` rows at E, `guild_kind.hidden`; `Timeline::chapters_at` |
| FA-04 | guild houses for the spacing of order seats; `faction.subkind` | sites of kind 8, the column |

Each question is a query on the rows and the log; nothing needs a replay.

## 15. Invariants (every seed; property tests and `check-world`)

1. **Six guilds** (FA-00 7.1, hard): every world generated with `enabled` 1 has six faction rows of kind 2, subkinds 1 to 6, each founded at a year < E by a 132 that names its founder as `founder`, each with at least one open `chapter` at E in a standing settlement whose owner is live and of its side (K'), and an open house in one of them.
2. **Capitals** (hard): at E, every standing capital of a live civilization c holds an open chapter of every non-renegade guild of c's side and of the thieves and the assassins, unless c is barred from that guild at E - 1 (`return_years` after a driving-out; F-T8) or c or its capital was not standing and visible at E - 1 (for instance created in the last step; r2, the lead's ruling after the capital rule trace of `fa-03-impl-notes.md`: 25 pairs in 200 worlds, 21 barred and 4 a refuge capital made in E - 1, none a failure).
3. **Founding**: every 132 satisfies 4.1 at its year (replayed: the candidate order, the place, the draw of 143 before the late year, certainty after it, 4.3's weighted draw); no figure founds two guilds; no guild is founded before Y_open(s); a founder of record exists exactly for fit 8.
4. **Chapters**: every 133 satisfies 5.2, 5.3, 5.4 or 8 at its year (replayed with its draw); at most `spread_step_max` 133 of how 1 or 2 per guild and step; growth leaves at most `realm_chapters_max` open chapters of a guild in a realm except through the capital rule; how 1's `from` held a chapter at the step's start and a link to the civilization was in force at the event.
5. **Closings**: every closed `chapter` row is closed by 5.1's event (replayed), by a 134, or by nothing else; no row of a sided guild stays in force (past the step's bookkeeping) in a settlement whose owner is of the other side. (r2, L-G2) "Closed by 5.1's event" reads as G6: the event names the town as a participant or as its settlement, is its ruin event, or falls in a year the town changed owner. The checkers test the side condition at E and on closing events (F-T19).
6. **Houses**: at every year after its founding a guild has exactly one open kind 8 site, standing in a settlement holding its chapter (in force by event ids, FA-02 L-F3); every 135 follows the closing of the old house's chapter in the same or an earlier step.
7. **Driven out**: every 134 has its motive (replayed) and |R_g| >= 2 before it; no 133 or 135 opens a chapter of g in c while barred.
8. **No guild ends**: status 1 and ending 0 for every guild.
9. **Names**: guild and house names are unique in the world, pass the name filter and repeat no word (4.6).
10. **Budget** (hard): guild events at most 400 in any default world (16.1 GU7). (r2, L-G6) Checked only for worlds at the shipped guild tuning; a fixture tuning with high rates may exceed it (guilds-small seed 4 at 512: 457).
11. Every invariant of P5-08, P5-06, P5-02, FA-01 and FA-02 holds as amended (21).
12. **I0** (proof obligation): with `zero`, the guilds write no row, event or relation and draw none of streams 143 to 150, and every history table equals the same build with `GuildsSubsystem` not installed, except the catalogue rows of kinds 132 to 135, the `guild_kind` rows and the content hash. (r2) As built, the `guild_kind` rows are written in both builds (the subsystem is constructed but not installed; F-T26), and the two worlds are equal table for table.

## 16. Targets, census and calibration

### 16.1 Targets (1024 defaults; A = seeds 0-99, B = 100-199)

Guild targets (FA-00 7.1):

(r3) Measured at the final tuning by the validation's second pass (`fa-03-guilds-validation.md` 10.3, A / B, pooled where the bound is pooled); the recalibration's own sweep (`fa-03-calibration.md`, last section) gave the same guild figures. r2's first-calibration values are superseded.

| Target | Definition | Bound | Measured A / B (r3) |
| --- | --- | --- | --- |
| GU0 (hard) | invariants 1 and 2 | every world, defaults and every variant of 16.4 | holds with 15 item 2's exemptions; six guilds in all 200 worlds and in all 43 variant worlds; the whole-world replay accepts every capital of every replayed world (18.3); the raw stat misses 19 / 15 capitals of about 1,030, all exempt |
| GU1 | companies and war bands founded by a general (fit 0) | at least 60% pooled (FA-00 7.1) | 68.5% / 67.0%, 67.8% pooled |
| GU2 | colleges and covens founded by a caster with a tower (fit 2) | (r3, lead ruling) at least **50%** pooled (r1 60%) | 54.0% / 55.5%, 54.8% pooled (colleges almost all by a caster; covens about 75% to 80% by a founder of record, since dark realms rarely keep a caster with a tower) |
| GU3 | guilds founded in the last 500 years | at most 50% pooled (FA-00 7.1) | **0% / 0%**. With the windows Paul approved (10.2) no guild is founded after about year 4825 of 6000 in any default world (latest 4824 / 4825), so the last 1,175 years of every history have chapters, moves and drivings-out but no new guild. This is a consequence of the closing windows, not a defect; the bound is met trivially (25) |
| GU4 | guilds reaching at least two realms at some year | at least 90% of (world, guild) pairs where two realms of its side ever live at once | 100% / 100% |
| GU5 | chapters per guild at E | median 4 to 15 per sample; reported by kind | 13.0 / 12.6 (per world median 78 / 75.5, range 45 to 136 / 39 to 156) |
| GU6 | chapters opened by the end sweep (how 4) | at most 10% of all 133 pooled (the capital rule is a safety net) | 2.9% / 2.6% |
| GU7 | guild events (132 to 135) per world | median at most 120; max at most 400 (hard, 15 item 10) | median 97 / 95.5, max 167 / 214 |
| GU8 | founders of record (fit 8) | reported per kind; thieves and assassins expected high (reading G-R3) | 247 / 249 of 600 each (41.4% pooled); by kind on A: coven 79, assassins 56, war band 38, thieves 36, company 25, college 13; founding years of records 3900 to 4825, a few years after each kind's late year; every guild by a record in 3 / 3 worlds; fits 0 to 8 in 2's note |
| GU9 | every race in the factions: a realm of each present race holds a chapter at some year | at least 90% of worlds per race (FA-00 7.1; faeries reported) | 100% each race |
| GU10 | timing | `generate` seed 0 1024 release at most +3 s over 0.36.0 (FA-00 7.2); expected under 1 s | 26.0 s processor time with guilds and 26.0 s with guilds off (0.36.0: 25.8 s) |
| GU11 | summary lines | median at most 770 each sample (13.1 item 8) | 704.5 / 706.5 |

Founding years, all guilds (min / p10 / median / p90 / max): A 1200 / 2421 / 3924 / 4800 / 4824, B 1200 / 2297 / 3912 / 4801 / 4825. Chapters by how (0 to 4): A 4263 / 3375 / 695 / 333 / 259, B 4292 / 3501 / 699 / 351 / 240. Capitals holding every guild of their side at E (stat `guild_capitals_held`, counting the exempt ones): 1012 of 1031 / 1024 of 1039.

Held (FA-02 14.1): wars 22 to 28, standing settlements at least 81, T16 at most 2 pooled, M4 at least 85, M4b average 65, betrayals (carried at 20.5% to FA-05), largest bloc 620 soft and 800 hard, CI1 at least 60%, **AR8 most figures at most 320** (founders of record add at most 6), the VS and PN rows, CU1 to CU6 and FX1 to FX5. The guilds change no rule of another subsystem, but they take faction ids and site ids, so every cult and site keyed draw after the first founding moves: held targets are compared as distributions, not world for world (17).

(r3) Held, measured at the final tuning (validation 10.3, A / B): wars median 25 / 27 (26 pooled); standing settlements 83.5 / 87; T16 0.86 / 0.79 per thousand (0.82 pooled; r2's miss of about 2.7 is gone); a living monster at the end 99 / 97; a lair on a former settlement 83 / 69 (average 76); most figures 253 / 305 (bound 320); corruptions cited 77.9% pooled; submissions 69 / 70, a bond at the end 59 / 55, a rebellion 33 / 35 worlds; summary 704.5 / 706.5. **Over:** betrayals 22.1% pooled of ended alliances (21.9 / 22.3) against 20% (FA-02 was already over at 20.5%; the guilds touch no alliance, the excess comes from the moved ids), accepted by the lead for this stage and carried to FA-05; largest bloc 593 / **700** per mille in one world of B (soft 620; `bloc_over_800_years` 0 in all 200, so the hard 800 holds), carried to FA-05 (25).

### 16.2 Rare happenings for the census (FA-00 6; definitions read from the world file)

| Item | Definition | Band | Measured A / B (r3, validation 10.3) |
| --- | --- | --- | --- |
| `guild_by_outlaw` | a 132 with `fit` 5, 6 or 7 | 2% to 30% | 3 / 5 worlds, 4% pooled (forsworn 1 and 1, butcher 2 and 3, dark-deed exile 0 and 1 per sample); low, carried (25). With fit 4 (exile) counted as well: 42 / 39 worlds (informational) |
| `guild_driven_out` | a 134 | (r3, lead ruling) **5% to 35%** (r1 5% to 30%) | 29% / 35%, 32% pooled (B at the edge); motives 0 / 1 / 2: A 0 / 14 / 27, B 0 / 22 / 33 |
| `guild_founder_fell` | a guild whose founder has figure status 4 (fell in battle) or 5 (slain) | 2% to 30% | not measured in FA-03; FA-05's census measures it |
| `guild_realm_ended` | a guild whose `faction.civ` has an `ended_year` | 5% to 75% (an item only while at most 75%) | not measured in FA-03; FA-05's census measures it |
| `guild_dark_heart` | a 134 with `motive` 1 | at least 2% (cites a corruption) | 11% / 17% |

(r2, r3, lead ruling) r1's item `guild_house_moved` (a 135, band 5% to 50%) is **out of the rarity census** as natural background: measured 65% / 68% of worlds at the final tuning (r2: 71% / 62%), since a house moves after most falls of its town. FA-05's census script drops it.

### 16.3 Calibration (data only; a separate Sonnet agent; at most 8 sweeps on seeds 0-49, then A and B once; a miss is reported, not looped on)

In order: GU1 and GU2 by `found_permille`, `founder_skill_min` and the windows (`open_permille` no earlier than 150; (r3) the recalibration held them inside Paul's Q-FA-03-7 answer, open 200 to 350 and late 650 to 800); GU5 and GU6 by `spread_permille`, `word_permille`, `grow_permille`; GU7 by `realm_chapters_max` and `reopen_years`; the census bands by `drive_permille` and `drive_motive_permille`. After each step every held target is checked; a step that breaks one is undone and reported.

(r3) Done in two rounds (`fa-03-calibration.md`). The first round (r2) widened every window to 150 and 920 per mille, which broke Paul's answer to Q-FA-03-7; the lead had it redone with Paul's windows as a hard constraint (seven probe sweeps on seeds 0 to 19 or 0 to 39, then A and B). Final: `found_permille` 1000, `founder_skill_min` 0, `founder_battles_min` 1, `founder_slain_min` 0, windows as in 10.2 (open 200 for all; late 650, 700, 750, 775, 800, 800), company and war band founded by generals only, thieves gaining the forsworn and assassins the exile; `drive_permille` 1 and motive factors 0, 3000, 1000; growth, spread, word, `realm_chapters_max`, `reopen_years` and `return_years` unchanged from r1. At r1's values about 80% of guilds had a founder of record; now 41%. Lead rulings with it: GU2 restated to 50%, the driven-out band to 5% to 35%, motive "just" off until FA-03a, the bunching of record foundings at each late year a rule question for FA-03a. Misses not fixable by data: covens mostly by a founder of record (GU2 holds only at the restated bound); motive 0.

### 16.4 Variants and first measures

Twenty worlds each (five at 2048): `--map-size 512`, `--map-size 2048`, `--civs-per-race 4`, `calm`, `turbulent`, `--races human,elf,dwarf,faerie` (no dark side: two renegade guilds), `--races goblin,orc` (no bright side), `--races human` (one race: two renegade guilds, both sides' guilds in human realms). Each must pass GU0 and both readers. Validation first measures the 0.36.0 baseline time (release, seed 0, three runs).

(r3) Measured at the final tuning (validation 10.5): 43 worlds (`--map-size 512` 10, `2048` 5, `--monster-pressure high` 10, `turbulent` 10, `--divine-activity meddling` 10, `--civs-per-race 4` 10, `--history-span 2000` 5, `--history-span 12000` 3), every one generated and reported at both levels, six guilds in each, guild events at most 334 (2048; `civs4` 299). Raw capitals missing at E: at most 7 of 219 (`civs4`), and 3 of 29 in the 12000-year worlds, the highest raw rate; the replay does not cover a 12000-year span, so those three are not proved exempt (25).

## 17. Determinism notes (for the auditor)

- Eight keyed streams (143 to 150), keyed by guild kinds, faction, civilization, settlement and site ids stored in the world, and attempt numbers; each (stream, year, key) at most once (10.1). No sequential generator. (r2, audit A1) In E - 1 the guilds run in T4 and in T6 at the same year; 10.1 and 4.3 say why no key repeats there today. A change that lets a T4 draw of 144 end without a founding must key 4.4's draw apart (carried to FA-05).
- (r2) The audit (`fa-03-guilds-audit.md`) passed with advisories A1 to A4; worlds at seeds 42 and 7 at 512 and 105 at 1024, and a guilds-off world, are byte-identical across `linux-gcc-release` and `linux-clang-debug` and across `--threads 1` and `4`.
- Every loop runs over ids copied before the loop: guild kinds 1 to 6, guilds by faction id, the reach R_g and the snapshot S (5.4), chapter keys copied before 5.1 closes any, `living_figures()` copied before founding. Relations are opened and closed outside any loop over `relations()` (P3-04 6.9 rule 1). Ordered maps and sets only.
- **Shared id sequences**: guild factions take ids from the pantheon's sequence and houses from the monsters' site sequence, at the founding's point in the step (after the pantheon's run, before artifacts). Every later cult, site and figure id, and every draw keyed by them, therefore differs from 0.36.0 after the first founding; nothing depends on anything but ids and order. The pantheon's loops skip kind 2 by its stored kind, never by id range.
- The weighted draw (4.3) sums int64 populations over ascending ids; u = draw mod W with W >= |C| >= 1.
- The quiet-step budget changes whether an event is written, never a draw's value: budget checks come before draws, and a skipped draw is not taken later in the same step.
- Integer arithmetic only, `checked_mul` on products of two non-constant terms; E * permille < 2^63 (E <= 12,000). `static_cast` between `std::size_t` and `std::int64_t` everywhere (MSVC `/W4`); temper index -1 never indexes a record (7 reads tau = 4 only).
- Report changes are text only, integer and ordered, and part of the cross-platform contract.

## 18. Tests required

### 18.1 Shards (FA-00 4.7)

New CTest entries with their own `SHARD` lines: `worldgen-tests-guilds` (data, unit, reader and report files), `-guilds-golden`, `-guilds-property-a`, `-guilds-property-b`, `-guilds-property-c` (the property file in three parts by seed range), and the slow entry `-slow-guilds`. Each entry is planned to stay under 300 s on `linux-gcc-debug` (the 600 s problem of FA-02 25 item 7); a part that exceeds it is split before merge. (r2) As built: `worldgen-tests-guilds` (data, reader and report files), `-guilds-unit`, `-guilds-golden`, `-guilds-property-a` to `-d` (four parts, F-T24), and the slow entries `-slow-guilds` and `-slow-guilds-b` (suite `guilds-b-slow`: the civs4 and race-set cases; split after `-slow-guilds` took 906 s under load). Nothing is added to `-pantheon*`, `-faiths*`, `-figures*`, `-vassalage*`, `-artifacts*` or `-other`; the amended checks of other stages are tested here. Adapter `worldgen/tests/history/fa_03_api.hpp`.

### 18.2 Required tests (numbered)

1. **Data**: every field of 10.2 to 10.4 (bounds, absence, the record shape), each data check with its exact message, the culture field and its fallback.
2. **Sides**: side() for each camp; K' and `renegade` with each side's races absent.
3. **Founder candidates**: each fit's predicate true and false in turn (skill and battles thresholds, corruption, status, host, tower, the 117 citation); the order within a kind; a figure that already founded; the place rules 1 to 4 and an owner of the wrong side.
4. **Founding**: before Y_open (no draw); before Y_late with and without a candidate; u = p - 1 and u = p; certain at Y_late; fit 8 with the weighted draw at the edges of the cumulative sums; the writes of 4.5 in order (ids, the participants, causes, the house's cell, the faction row, the chapter); Q4 with and without budget; 4.4 in the last year.
5. **Names**: the attempt loop (a registry collision, a filtered join, a repeated word), the fallback with " of ", the fatal message; the culture override; house names keyed by site id.
6. **Closings**: ruin, owner of the other side, owner of the same side (kept), a hidden guild kept across sides, an older event waiting, `closed_at_`.
7. **Capital rule**, **growth** (`min_kind`, `realm_chapters_max`, `reopen_years`), **spread** (link codes 1 to 3 and an origin alliance with event 0, the snapshot, `spread_step_max`, the bar), **word** (`word_years`), each with draws at u = p - 1 and u = p.
8. **House moves**: each `how`; `opened` 0 and 1; the fallback to any realm; the old site ended with 7; Q4 waiting.
9. **Driven out**: each motive and their priority; |R_g| = 1 excluded; the assassins under a dark ruler; the bar blocking spread, word, capital rule, sweep and house moves; the ruler named by the deed (P5-06 6.4 rule 3).
10. **End sweep**: a capital reached only by the sweep; a barred realm skipped; a realm created in the last step skipped; renegade guilds skipped.
11. **Seams**: `living_figures`, `standing` (each field, `deed_event` largest id), `raise_founder` (fatal on a wrong id; ages by record), `add_faction_seam` (fatal on kind 1 or a wrong id), the pantheon's loops ignoring a guild row (a world with guilds whose cult rules equal a run where the same ids are taken by placeholders), `open_site` and `end_site_seam` for kind 8. (r2, L-G11) Not tested: there is no test entry for these seams; G2, G7, G8 and G12 on every generated world stand in for them.
12. **Templates**: 132 at each `fit` and `renegade`; 133 at each `how` with and without the cause clause, and grouped; 134 at each motive; 135 at each `how`.
13. **Reader**: G1 to G12 and the amended checks on corrupt fixtures, exact messages, both readers the same first error; a schema 17 world refused with the version message.
14. **Report v18** on fixture **H27** (`worldgen/tests/data/history-report/h27-v18.toml`, from `fa_03_h27_fixture.py`, built from H26): six guilds of every fit class present in the fixture (at least 0, 2, 3, 5 and 8), a renegade guild, a driven-out guild, a moved house, the `guilds:` realm line, the `[sites]` and `[figures]` lines, the stats; both levels.
15. **Timeline and browser**: the reads of 13.2 at the edges of rows; dumps; group 11; `block` for a guild; `search`.
16. **Markers**: glyph 25 and the draw order of 9 item 1 in `draw_markers`.
17. **Property** (seeds 0-9 at 512 with `guilds-small` and with shipped data; slow: seeds 0-19 at 1024 shipped, 0-4 `civs4`, 0-4 `--races human,elf,dwarf,faerie`, 0-4 `--races goblin,orc`): invariants 1 to 12, and resume (P3-04 16.3) with a guild founded, a pending house move and a bar across the resume point.

### 18.3 Golden file and reference

`worldgen/tests/golden/fa-03-guilds.txt` from an independent `worldgen/tests/reference/fa_03_guilds_reference.py` (fixtures under `worldgen/tests/data/guilds/`: `guilds-small`, `guilds-forced`, `zero`, and `renegade` = `guilds-small` with `--races human,elf`): per case the hash of the kind 2 faction rows, the `guild_kind` rows, the `chapter` rows, the kind 8 sites, the role 9 figures, the events 132 to 135 with values and causes, the stats of 13.1 item 7, and `check-world` for section 15 (`--replay` for items 3 to 7). Existing references gain: `p5_08_pantheon_reference.py` (shared faction ids, kind 1 loops), `p5_06_figures_reference.py` (role 9, kind 134 in the deed list), `p3_report_reference.py` (v18), `p4_browser_reference.py` (group 11, guild blocks), `p4_markers_reference.py` (glyph 25, draw order), `p3_data_reference.py` (0.37.0 data, the `guild` kind, `guild_forms`; default version 0.37.0).

(r2) As built:

- (r3) **Whole-world replay.** `fa_03_guilds_reference.Guilds` is the guild subsystem in the Python chain (3 to 8: closings, driving out, house moves, the capital rule, growth, spread and word, founding with candidates and places, the founder of record, names, the end sweep in E - 1), installed by `p3_conflict_reference.World` after the pantheon on every 0.37.0 history run (`fa_03_serve.attach_guilds`; a fixture tuning through `GUILD_OVERRIDE`); it takes faction, site and figure ids from the same sequences as the engine (`raise_founder`, role 9, in `p5_06_figures_reference.py`, with kind 134 in P5-06 6.4 rule 3). `fa_03_guilds_reference.py check-world --tuning shipped --replay` replays a whole world and compares **every history table** with the file (the draw-level checks of F-T1 still run). **0 differences** on shipped seeds 0 to 39 at 1024 (40 worlds), shipped seeds 0 to 19 at 512 (20 worlds), and the fixture worlds `guilds-small` seeds 0 to 9, `guilds-forced` 0, `zero` 0 and `renegade` 0 at 512; the 13 report inputs equal the C++ worlds table for table and the reports at both levels. Readings F-T28 to F-T39 (`fa-03-tests-notes.md`; F-T30, F-T32, F-T35 and F-T36 are exercised by no replayed world). r2's draw-level-only replay and its `PENDING` world cases are superseded: `fa-03-guilds.txt` now holds **the fourteen world cases** (guild rows, `table history` over every history table, the stats; the C++ property parts a, b, d and the slow suite compare their stats through `fa03_prop::golden_case`) besides the formula vectors, the streams and kinds lines, the fixture hashes and the six definitions.
- (r3) **Older stages on guild worlds** (Paul's decision of 2026-12-05, which supersedes the integration reading **P2-R1** that ran them on guilds-off data). Every older test and golden runs on `game/data` or its fixture roots as they are, guilds on; `worldgen/tests/guilds_off.hpp`, the CLI tests' `guilds_off_data`, `fa_03_serve.guilds_off_root` and `content_hash_off` are removed. The one guilds-off configuration left is `p503api::figures_zero_of` (the I0 configurations "without" a subsystem install no guilds, and a guild founding without the figures is fatal). Witnesses that moved with the ids are listed in `fa-03-integration-notes.md` part 3.
- References learned: `p3_data_reference.py` (0.37.0, `strip_037` for earlier versions), the new `fa_03_serve.py` (the older references at 0.37.0), `p3_report_reference.py` (v18, R-1), `p5_08_pantheon_reference.py` and `fa_02_faiths_reference.py` (kind 1 only; `following_word_at` 0 for a guild), `p4_timeline_reference.py` (`chapter` lines), `p4_markers_reference.py` (glyph 25 from the engine, K10; draw order K11), `p4_browser_reference.py` (group 11, the `guilds:` line, guilds searched after the artifacts), (r3) `p5_06_figures_reference.py` (role 9, kind 134 in the deed list). **Not done**: a reference dump of the browser's guild `block` (25).
- (r3) Re-recorded from their references, on guild worlds: `p3-01-data` (the recalibrated content hash), `p3-06-conflict`, `p3-07-report`, `p4-01-timeline`, `p4-04-markers`, `p4-05-browser`, `p5-02-monsters`, `p5-03-relations`, `p5-04-alliances`, `p5-06-figures`, `p5-07-depths`, `p5-08-pantheon`, `p5-11-artifacts`, `p5-11a-followups`, `p5-11b-dark-deed`, `p5-12-renaming`, `fa-01-vassalage`, `fa-02-faiths` and `fa-03-guilds`. Unchanged on re-run: `p3-03-chronology`, `p3-04-engine`, `p3-05-peoples` (no pantheon, so no guilds) and `fa-01a-vassalage`. The world hashes (`p0-worlds.txt`, `p1-worlds.txt`, `p3-worlds.txt`) from C++ after the cross-compiler compare.

## 19. Golden values and CI

Every world file and history golden is re-recorded once, after the cross-preset comparison (generator 0.37.0, schema 18, report v18), by their references, never from C++ output. Must not move: `core_vectors.txt`, `p3-02-names.txt`, `p3-03-chronology.txt`; `p1-0*` only where they carry the content hash. `p4-04-markers.txt` and the `markers.txt` hashes move (9 item 1, glyph 25). `world-hashes.sh` gains the case **`fa-guilds-renegade-1024`** (`--races human,elf,dwarf,faerie`, a seed chosen by validation whose history holds a 134 and a 135), so that a renegade founding is compared across compilers; eighteen cases. Validation reports which cases hold each of 132 to 135 and each `fit`. (r3) As built, the case is **seed 6 at 1024 with default settings** (default races): an exile founder (fit 4), one 134 and two 135, the lowest of 29 qualifying seeds in the 200 default worlds of the final tuning (validation 10.2; r2's seed 66 no longer qualifies). It holds no renegade guild despite its name, and no fit 5 to 7 founder (those are rare, 16.2). **Eighteen cases**, identical across the five Linux presets; its line `fa-guilds-renegade-1024 fe18413f6a6222091b9d32dfeea7b08339ac6499232c6135ddaf089a93ccd8f8` is recorded in `p3-worlds.txt`.

## 20. Work split

| Part | Kind | Agent | Sections |
| --- | --- | --- | --- |
| A | the subsystem, seams in figures, pantheon and monsters, data kind, tuning, catalogue, streams, schema 18, reader checks | generator engineer | 1 to 12 |
| B | report v18, digest, timeline, browser library, `draw_markers` and glyph 25 | the same engineer, after A | 9 item 1, 13.1 to 13.3 |
| C | tests and references | test writer, from this spec | 15, 18, 9 item 4 |
| D | calibration (data only) | separate Sonnet agent | 16.3 |
| E | goldens, sweeps, census, variants | validation | 16, 19 |
| F | viewer | viewer engineer | 13.4 |
| G | world critic | after E: guild names, founding lines, chapter lines at full, the `[guilds]` block | |

Part A also updates `docs/specs/schema.md` (12.1).

## 21. Amendments

For the agent writing the as-built revisions; not done in this branch's spec work.

| Spec | Section | What |
| --- | --- | --- |
| P3-04 | 6.4's subsystem list | guilds after the pantheon (3.1) |
| P5-08 | 5 and 9 (faction rows shared, kind 1 loops, `next_faction_id`, `add_faction_seam`, faction checks for kind 1 only; `faction_god` 0 for a guild) | 3.2, 12.2 |
| P5-06 | 7.1 (`living_figures`, `standing`), 6.11 (`raise_founder`, role 9), 6.4 rule 3 (kind 134), 8.5 and 9.1 (role 9) | 3.2, 7, 12 |
| P5-02, P5-04a | 11.4 and 21.4 (site kind 8 in `open_site`, `end_site_seam` and the site checks) | 3.2, 12.2 |
| P5-04a | 12.4 (grouped kind 133) | 11.2 |
| P4-04 | 3.6 (glyph 25, draw order) | 9, 13.4 |
| P4-05 | 4.4 (group 11, `ALL_GROUPS` 0xFFF) | 11.1, 13.3 |
| P4-01 | timeline reads; `following_word_at` for kind 2 | 13.2 |
| P3-07 | new section for v18; 24.5 `own` for 132 and 134 | 13.1 |
| FA-02 | 13.2 (`following_word_at` returns 0 for a guild) | 13.2 |
| `schema.md` | version 18, sections 1, 5 and 6 | 12.1 |

## 22. Deferred

| Item | Why | To |
| --- | --- | --- |
| Guilds acting in history (a company fighting in battles, a college raising casters, an assassination) | records only in this stage (Q-FA-03-4) | a later stage if Paul wishes |
| Guild masters after the founder | no succession recorded; the founder is the first master | runtime or enrichment |
| Rivalries between guilds | FA-00 3.1: runtime | runtime |
| A guild's end and refounding | 6 keeps every guild alive (Q-FA-03-3) | none |
| An artifact made for a guild (occasion row) | artifacts unchanged here | FA-05 if the critic asks |
| Chapters beside hidden cults (`DivineView::hidden_in`) | not needed by any rule here | FA-04 |
| Membership, ranks, quest lines, guild work, discovery of hidden guilds | design 9 | runtime, enrichment |

## 23. Readings taken (for `proposals.md`, "Factions: FA-03 guilds readings")

- **G-R1** The six: company of arms and college of mages for the bright side (good and neutral races), a war band and a coven (the dark college) for the dark side (evil races), thieves and assassins for both; sides are read from `race.camp`.
- **G-R2** A sided guild whose side has no present race is a renegade guild: founded and spread in realms of the other side, never bound by the capital rule (Paul, Q-FA-00-3).
- **G-R3** A guild is founded by the best-fitting living figure of its kinds (general or hero; caster with a tower; claimant in exile or exile; forsworn hero, butcher or exile of a dark deed), at the figure's realm, tower town or host's capital; the founding realm is the place's owner. Where none fits by the guild's late year, a founder of record (figure role 9) is created in a realm drawn by population.
- **G-R4** Guilds never end in history: a guild that loses its house moves it to its largest chapter, or rehouses itself in its side's most populous town.
- **G-R5** Hidden guilds are recorded and shown in the viewer like any other; the runtime hides them (as FA-02 Q-FA-02-4).
- **G-R6** A chapter is a relation row of a faction and a settlement; the founding chapter's town holds the mother house, a site of kind 8 at the town's cell; ordinary chapters are not sites.
- **G-R7** A guild reaches a realm along an alliance, trade or vassal link (as faiths spread), or by word after `word_years`; it grows inside a realm to towns of its size; it follows a realm's capital.
- **G-R8** "A realm's capital has all four" is a hard rule at E, kept by a sweep in the last year that calibration keeps rare (Q-FA-03-1).
- **G-R9** A realm may rarely drive a guild out (a just ruler and a hidden guild, a corrupted ruler, a war with the guild's founding realm), barring it for `return_years`; a barred realm's capital is exempt from the capital rule.
- **G-R10** The schema change is a table (`guild_kind`), a column (`faction.subkind`), three codes and a relation key; the four kinds are catalogue rows.
- **G-R11** Guild factions share the pantheon's faction ids and the monsters' site ids, in creation order.
- **G-R12** FA-03 reads no hidden presence; FA-02's audit A2 stays for FA-04.
- **G-R13** No new world-creation setting; no setting scales the guild tuning.

## 24. Questions for Paul

(r2) All seven were answered by Paul on 2026-12-04, each as recommended (`docs/questions-for-paul.md`). (r3) Note on Q-FA-03-7: the windows now hold as Paul answered. The first calibration had widened them to 15% to 92% of history; the recalibration of 2026-12-05 kept them as a hard constraint, and every guild now opens at 20% and closes between 65% and 80% (10.2). As a consequence no guild is founded in the last 500 years of a default world (GU3 0%), nor after about year 4825 of 6000. Q-FA-03-2 is answered with part of its alternative in the data: the assassins also take an exile, and the thieves a forsworn hero (2).

The questions as put in r1, each with the recommendation:

- **Q-FA-03-1. Capitals holding all their side's guilds as a hard rule.** Design 9 says "a realm's capital has all four". As specified, every standing capital at the end of history holds a chapter of each guild of its side (and of thieves and assassins), mostly reached along trade, alliance and vassal links or by word, the remainder by a quiet sweep in the last year (target: at most 10% of chapters). **Recommendation:** yes, a hard rule. Alternative: a strong tendency only, so an isolated realm may lack a guild at the end. *Interim: hard rule.*
- **Q-FA-03-2. Founders of the thieves and the assassins.** As specified, the thieves are founded by a claimant in exile or another exile, the assassins by a forsworn hero, a butcher general or a figure exiled by a dark deed; with none at hand by the late year, a founder of record is made. Expected: most assassins' guilds have a founder of record, since corrupted heroes and deed exiles are rare. **Recommendation:** accept. Alternative: let the assassins also take any exile, which raises founders from the chronicle but blurs the two. *Interim: as specified.*
- **Q-FA-03-3. Guilds never end in history.** As specified, a guild that loses its house moves it, and if it loses every chapter it rehouses itself; so all six stand at the end in every world. **Recommendation:** yes, it keeps the exit check true by construction. Alternative: guilds may fall and be refounded under a new name, which adds a story and a risk of a world with a guild founded at the very end. *Interim: never end.*
- **Q-FA-03-4. Do guilds change other history?** As specified, guilds only record: they fight in no battle, kill no one and raise no figure. **Recommendation:** records only in this stage; a company of arms in battles or an assassination could follow in a later stage once the chronicle shows guilds well. *Interim: records only.*
- **Q-FA-03-5. Being driven out.** As specified, a realm rarely drives a guild out (a just ruler against the thieves or assassins, a corrupted ruler against any but the assassins, a realm at war with the guild's founding realm), and the guild may not return for 300 years; its capital is then exempt from Q-FA-03-1. Band 5% to 30% of worlds. **Recommendation:** accept. Alternative: no driving out in history (one rare happening fewer). *Interim: as specified.*
- **Q-FA-03-6. Guild names from emblems.** As specified, a guild's name comes from its kind's emblem list ("the Company of the Grey Shield"), the founding town or the founder's name, with optional per-culture forms; no syllable roots. **Recommendation:** accept; the critic reads the names and the lists grow by data. Alternative: names built from each culture's syllables, which needs a new name kind in P3-02's builder. *Interim: emblems.*
- **Q-FA-03-7. Founding windows.** As specified, no guild before 20% to 35% of history and every guild by 65% to 80%, so founders come from realms that have had wars, towers and exiles, and the end of history is not crowded. **Recommendation:** accept. Alternative: earlier windows, which make founders of record far more common. *Interim: as specified.*

## 25. Open after FA-03 (r3)

For the follow-up stage FA-03a, FA-04, FA-05 or the next change that alters world bytes. (r3) r2's items on T16 (now 0.82 pooled, held), on the validation's numbers (now in 16) and on the missing whole-world replay (done, 18.3) are closed.

| # | Item | Source | To |
| --- | --- | --- | --- |
| 1 | Betrayals 22.1% pooled of ended alliances against 20% (FA-02 was at 20.5%; the guilds touch no alliance, the moved ids do it); accepted by the lead for this stage | validation F7 | FA-05 |
| 2 | Largest bloc 700 per mille in one world of seeds 100 to 199 (soft bound 620; the hard 800 holds, `bloc_over_800_years` 0 in 200 worlds) | validation F8 | FA-05 |
| 3 | No guild is founded in the last 1,175 years of a default world (latest 4825 of 6000): a consequence of Paul's closing windows (Q-FA-03-7), not a defect; GU3 is met at 0%. Founders of record bunch a few years after each kind's late year (4.1's certain branch); a record founding drawn over the window or made earlier is a rule question | validation F9, calibration, world critic | FA-03a |
| 4 | Outlaw founders of fit 5 to 7 in only 4% of worlds (forsworn 2, butcher 5, dark-deed exile 1 of 1,200 guilds); the census band 2% to 30% holds at its low end. Fit 4 (exile) is common (40.5% of worlds). Covens are about 75% to 80% founded by a record | validation F10, calibration | FA-03a |
| 5 | Raw capital misses of 3 of 29 in the 12000-year worlds (10%, the highest raw rate); the whole-world replay does not cover that span, so they are not proved exempt under 15 item 2 | validation 10.5 | FA-05 |
| 6 | The drive motive 0 "just" is off (factor 0): with `drive_permille` 1 the rate has no step between 0 and about 90% of worlds; it needs a finer rate unit | calibration, lead | FA-03a |
| 7 | A1: T4 and T6 both run in E - 1; stream 144's T6 draw shares the T4 key (safe today, 4.3, 10.1); give 4.4 its own key | audit | FA-05 |
| 8 | Heroes were removed as founders of the company and the war band by the recalibration (data, 2 and 10.2), so fit 1 occurs in no shipped world; whether heroes should found the martial guilds is put to Paul | calibration, lead | question to Paul (`questions-for-paul.md`) |
| 9 | World critic, first read: F1 (founders of record bunched, citing an old town, with a bare founding line), F2 (the header's and the 132's `renegade 0` reads as if renegades never occur), F3 (the end sweep's how 4 chapters as an ungrouped batch in the last year), F4 (driving-out names no town, never by a just ruler, a return reads like a first arrival), F5 (house moves cluster, guilds share a house town, moves rarely in a summary), F6 (the hidden guilds are the widest), F7 (names: double "of", unrelated house names, "House" for a guild, a realm and a seat, small emblem pools), F8 (guilds are never a cause of a later event), F9 (uneven summary coverage) | world critic | FA-03a |
| 10 | World critic, second read (after the recalibration; verdict acceptable to merge): founders of record are 47 of 96 in its 16 worlds and bunch on six years, one cluster per kind; record founders still get a bare line; 10 of 16 company lines read "gathering the veterans of its campaigns"; F2's `renegade 0` unchanged; F3 46 how 4 lines in the last year (seed 8: 10); F4 5 drivings-out in 5 of 16 worlds, no town named, no return; F5 23 moves in 9 worlds, one chain of 8 moves in 12 years (seed 137); summary coverage of `guild_founded` lumpy (0 in two worlds); company, war band and assassin names repeat across worlds | world critic | FA-03a |
| 11 | A2: `FiguresSubsystem::figure_name` returns a view into the figure store; return `std::string` or document "copy at once" | audit | next change to figures |
| 12 | A3: the test-seam constructor accepts more than six definitions (out-of-bounds index); fail in `prepare` | audit | next change to guilds |
| 13 | Census item `guild_house_moved` (65% / 68%) out of the rarity census as natural background (16.2); FA-05's census script drops it. `guild_founder_fell` and `guild_realm_ended` are not yet measured | calibration, lead | FA-05 |
| 14 | Missing reference coverage: no dump of the browser's guild `block`; glyph 25's pixels are referenced only through K10; readings F-T30, F-T32, F-T35 and F-T36 are exercised by no replayed world | integration parts 2 and 3 | FA-05 or a follow-up |
| 15 | No public `guild_block` in `BrowserIndex`: a guild's block comes from `cult_block` (13.3) | integration (F-I15) | next browser change |
| 16 | Test times: `-slow-guilds` 551 s (after its split from `-slow-guilds-b`); the slow suite is 31 entries (`-slow-relations-b`, `-slow-vassalage-b` and `-c` added); slowest debug entry `-artifacts-property-b` 523 s on `linux-clang-debug`; Windows not measured | integration, validation 10.1 | watch on debug presets |
| 17 | Two stale words in `tools/worldgen-cli/tests/cli_history_test.cpp` ("sixteen cases" in the file comment and a test title; the check is 18) | validation 10.2 | next change to that file |

## Revision notes

- r1 (2026-12-04): first text, from FA-00 r2 (3.1, 3.4, 4.1 to 4.7, 5, 6, 7, 8; Q-FA-00-3 as Paul decided), design 5 and 9, FA-02 r3 as the model and base (links, closing dates, checks, report form), FA-01 r3 (relation key, reader-check form), and the code at 0.36.0 (`figures_view.hpp`, `figures.hpp`, `pantheon.hpp`, `monsters.hpp`, `conflict.hpp`, `event_catalogue.cpp`, `stages/history.cpp`, `game/data/`).
- r2 (2026-12-05), as built: no rule changes beyond the lead's rulings on readings; marked "(r2)". Status line and preamble (numbers as built, calibrated values). 1 (cap(c), F-I4). 2 (fit 5 and status, founders by fit measured). 3.1 (T4 and T6 both run in E - 1, audit A1). 3.2 (`place_region` F-I3, `sync_deeds` F-I2, `figure_name` A2, seams untested L-G11, A3). 4.1 (candidate per step, F-I1). 4.2 (fit 7, F-T17). 4.3 (population F-I7; stream 144 not drawn twice, A1). 4.4 (renegade for life, F-I14). 4.6 (fallback over every attempt with Roman numerals, F-I8; word test). 5.1 (ownerless town and `ruin_event` 0, F-I5). 5.3 (L-G10). 6 (house move into an existing chapter, L-G9). 7 (motive 2 on the other side F-I6, live until its ending event L-G7, motive 0 off at the shipped tuning). 8 (a capital made in the last step). 9 items 1, 3, 4 (draw order K11; timing; F-T27 done in integration). 10.1 ("one step per year" corrected, A1). 10.2 (grammar F-I11; windows 150, 920). 10.3 (0 to 9 forms, L-G5). 10.4 (calibrated values; fixture windows F-T21). 11.2 (sample, L-G10). 12.1 (41 tables, 55 pages L-G1; proposals entry A4). 12.2 (G6 L-G2; census reads F-I10; prefixes F-T2; order F-T3; P5-08 checks kind 1 only L-G3). 13.1 items 2, 3, 5, 7, 8 (renegade count, ended realm F-I13, `founders N` R-1, stat definitions F-T10 and F-T11, measured length). 13.2 (no static dump lines). 13.3 (`cult_block`, F-I15). 13.4 (viewer as built: fifth tab, gold frames, glyph K10, checks K0 to K2, M22, B20, check worlds). 15 items 2, 5, 10, 12 (capital exemptions; L-G2; L-G6; I0 as built). 16.1 to 16.3 (measured values, held targets, T16 miss, census item removed, calibration done). 17 (A1; audit result). 18.1 (shards as built). 18.2 item 11 (L-G11). 18.3 (draw-level replay, pending cases, P2-R1, references learned and missing). 19 (hash case as in the working tree). 24 (answers; note on Q-FA-03-7). New 25 (open items).
- r3 (2026-12-05), as built with the final tuning; no rule changed; marked "(r3)". The first calibration (r2: every window 150 to 920 per mille, `found_permille` 200, `founder_skill_min` 600, GU3 32.7%) is replaced by the recalibration inside Paul's windows (Q-FA-03-7). Status line and preamble. 2 (founder lists as shipped; heroes out of the martial guilds; measured fits). 4.1 (what `found_permille` 1000 means). 10.2 (windows 200 and 650 to 800 per kind, founder lists). 10.4 (`found_permille` 1000, `founder_skill_min` 0, `founder_battles_min` 1, `founder_slain_min` 0; why motive 0 stays off). 13.1 item 8 and 13.4 (summary length; check worlds 93, 61, 90, 54, terrain check 43). 16.1 to 16.4 (second-pass measurements; GU2 restated to 50%, the driven-out band to 5% to 35%, GU3 0%, house moves out of the census, held targets, variants). 18.3 (whole-world replay; older tests on guild worlds by Paul's decision superseding P2-R1; references and goldens re-recorded). 19 (hash case seed 6, eighteen cases). 24 (the windows hold). 25 (rewritten).
