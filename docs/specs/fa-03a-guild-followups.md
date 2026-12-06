# FA-03a Guild follow-ups

Status: **r1 (2026-12-06)**, for the lead's approval. Written by the spec writer on `fa/03a-guild-followups` from the world critic's review of FA-03 (`docs/reviews/fa-03-guilds-world-critic.md`: F1 to F9, its suggestions and its second read of 2026-12-05), FA-03 r3's open items (`docs/specs/fa-03-guilds.md` 25, items 3, 4, 6, 8, 9, 10 and 12) and the validation's second pass (`docs/reviews/fa-03-guilds-validation.md` 10.3, 10.4). **Base: FA-03 as built** (`fa-03-guilds.md` r3): generator 0.37.0, schema 18, history report v18, event kinds 1 to 135, 150 streams. This stage gives generator **0.38.0**; **schema stays 18**; history report format **v19**; **152 streams**.

**No schema version change.** No table or column is added. The change:
- changes rules of `GuildsSubsystem` only (occasions, the record year, towns on a driving-out, returns, the drive rate unit, the choice of a new house town, the name joiner);
- appends two values to kind 132 (`occasion`, `band`), widens 133 `how` to 0 to 5 and appends the role `settlement` to kind 134: catalogue rows and `schema.md` section 6's code lists, no DDL (as P5-11a's value `gift` on 111; the role is a reading, 10);
- appends two streams (151, 152);
- replaces one tuning field, appends four, and changes the `guild` data (forms, emblems, house forms, founders of the martial guilds, a new optional field `occasions`);
- rewrites the templates of kinds 132 to 134 and parts of the history report (format v19).

Normative text is here; FA-03 gets a pointer (10). "FA-03 4.1" means section 4.1 of FA-03 r3. Integer arithmetic only (int64, `div` floor division of non-negative values); keyed draws only; ordered containers only.

## 0. Items

| # | Source | In short | Section | Changes worlds |
| --- | --- | --- | --- | --- |
| 1 | critic F1, second read 2; scope 1 | Every founding cites an occasion from the chronicle when one is at hand (eight classes), with an opening clause; founders of record prefer a realm with one; the bare record line gains a clause per guild kind (`band`) | 1.1, 3.3 | yes |
| 2 | critic F1, second read 1; FA-03 25 item 3; scope 2 | The record year is a keyed draw over a late part of each window, ending `record_margin_years` before the close | 1.2 | yes |
| 3 | critic F4; scope 3 | A driving-out names its towns; a return rule brings the guild back after the bar, with its own line | 1.3, 3.3 | yes |
| 4 | FA-03 25 item 6; scope 4 | The drive rate is per million (`chance_ppm`), so the motive "just" is on | 1.4 | yes |
| 5 | critic F2, F9, second read 4; scope 5 | `[guilds]` header: `renegade` only when non-zero, exiles and outlaws counted; every founding pinned to the summary with the drivings-out, returns and first house moves | 4.1, 4.2 | report |
| 6 | critic F3 | The end sweep's chapter lines grouped per guild and year | 4.3 | report |
| 7 | critic F5 | A new house avoids a town that already holds another guild's house | 1.5 | yes |
| 8 | critic F7 | Every guild form holds `{emblem}`; 20 emblems and 4 forms and 4 house forms per kind; the name fallback joins with " at " after an "of"; no "House" in a guild's name; the realm `guilds:` line names the kind | 1.6, 3.2, 4.4 | yes |
| 9 | FA-03 25 item 8, Q-FA-03-8; scope 7 | Heroes as founders of the company and the war band: measured both ways, recommended yes | 1.7, 11 | yes (data) |
| 10 | FA-03 audit A3 (25 item 12) | The test-seam constructor refuses more than six definitions | 1.8 | no |
| 11 | critic F2, F6, F8, F4 (part), F5 (part), F7 (part) | Deferred with reasons | 9 | no |

## 1. Rules

Terms, sides, draws, D, L, Q4, E, live, standing, cap(c), most populous, reach R_g, bar B(g, c) are as FA-03 1. Step order (amends FA-03 3.1):

| Step | In this order |
| --- | --- |
| T4, Q4 | 5.1 closings; 7 driven out; 6 house moves; **1.3 returns**; 5.2 capital rule; 5.3 growth; 5.4 spread and word; 4 founding |
| T6 | in E - 1 only, as FA-03 (no returns) |

### 1.1 Occasions (critic F1; amends FA-03 4.3 and 4.5 item 2)

**Classes.** An occasion is an earlier event that touched the founding realm c. Eight classes; class o's kinds and the roles that must name c:

| o | Word (data) | Kinds | c named as |
| --- | --- | --- | --- |
| 1 | `war_end` | 27 `peace`, 34 `war_won` | `winner` or `loser` |
| | | 28 `truce` | `parties` |
| 2 | `fallen_city` | 25 `sacked`, 26 `settlement_captured` | `attacker` or `defender` |
| 3 | `pestilence` | 37 `plague_outbreak`, 11 `famine` | `civilization` |
| 4 | `monsters` | 48 `monster_raid`, 49 `settlement_overrun`, 103 `divine_monster` | `civilization` |
| 5 | `cult_put_down` | 108 `cult_suppressed` | `civilization` |
| 6 | `trade` | 72 `trade_opened` | `partner_a` or `partner_b` |
| 7 | `dark_reign` | 117 `artifact_corrupted`, 120 `tyranny` | `civilization` |
| 8 | `throne_disputed` | 81 `succession_disputed` | `civilization` |

None of these kinds is a founder's deed kind (FA-03 3.2: 82, 85, 87, 88, 90, 118) or a settlement founding. Every shipped fit's candidate has such a deed (an exile its 82, a general its 85, a hero its 87, a caster its 90, an outlaw its 118), so an occasion is never also the founding's other cause; should a `deed_event` fall back to a `start_event` of a class kind (a non-shipped founder list), that event is cited once and `occasion` is still set from e.

**Search.** occ(s, c, Y) = among the events already in the log with year in [Y - `occasion_years`, Y], whose kind belongs to a class listed in guild s's `occasions` (3.2) and that name c as the table says, the one with the **largest id**; its class is o. None (or `occasion_years` 0, or an empty list): o = 0. The log is in year order (P3-04), so the search starts at the first event of year Y - `occasion_years` (binary search on the log) and scans ascending; no draw.

**Use.**
- Fits 0 to 7 (FA-03 4.1, 4.2): c is the place's owner; e = occ(s, c, Y).
- Fit 8 (replaces FA-03 4.3's selection): with C as FA-03 4.3, C_occ = the members of C with occ(s, c, Y) != none. The weighted draw of FA-03 4.3 (stream 144, key (s, 0, 0), same weights) runs over **C_occ when it is not empty**, else over C. e = occ(s, c, Y) for the chosen c.

**Writes** (amends FA-03 4.5 item 2): kind 132 gains the values `occasion` = o and `band` (below). Causes, ascending and distinct: fits 0 to 7, the figure's `deed_event` and e when o != 0; fit 8, e when o != 0, else the event that founded P (as now).

**band** (a clause per guild kind where the fit gives none; the fit clause of fits 0 and 8 becomes empty, 3.3):

| Fit | band |
| --- | --- |
| 0 (general) | 2 when K(s) = 2 (dark), else 1 |
| 8 (record) | 2 + s (3 company, 4 college, 5 war band, 6 coven, 7 thieves, 8 assassins) |
| any other | 0 |

Examples (critic's s0, illustrative wording of 3.3). Before: `At Bozz Pit of the Baskeeb Mob, Zob founded the Black School of Bozz Pit.` After: `Under a darkened reign, at Bozz Pit of the Baskeeb Mob under Ark'thu the Dark, Zob founded the Black School of the Green Flame, gathering those who dabbled in curses.` [causes the 117]

### 1.2 The record year (critic F1, FA-03 25 item 3; amends FA-03 4.1)

For each guild kind s, once per world:

```
Y_to(s)   = max(Y_open(s), Y_late(s) - record_margin_years)
Y_from(s) = max(Y_open(s), Y_to(s) - (Y_late(s) - Y_open(s)) * record_span_permille div 1000)
Y_rec(s)  = Y_from(s) + D(hist.guilds.record_year; s, 0, 0 at year Y_open(s)) mod (Y_to(s) - Y_from(s) + 1)
```

Y_open, Y_late as FA-03 4.1 (Y_late is the window's **close**, Paul's Q-FA-03-7: 65% to 80% of history). The draw is a pure function of the seed, s and Y_open(s); it is computed once at the guilds' first step (`record_year_[s]`) and recomputed identically on resume. FA-03 4.1's test becomes:

```
skip unless Y >= Y_open(s)
F = the first candidate (as now)
if Y < Y_rec(s):    as FA-03's "Y < Y_late(s)" branch (draw 143)
else:               as FA-03's late branch (certain: F, else a founder of record by 1.1)
```

With `record_span_permille` 0 and `record_margin_years` 0, Y_rec = Y_late and the rule is FA-03's. At the shipped interim values (3.1: span 300, margin 50) and E = 6000, the record years fall in: company 3040 to 3850, college 3670 to 4750, war band 3250 to 4150, coven 3565 to 4600, thieves 3460 to 4450, assassins 3670 to 4750. A founding never waits past the close for want of a year; it can wait only for Q4's budget or an empty C (FA-03 4.1, 4.3), and 4.4 still guarantees it by E - 1. Target RB2 (8.1): no 132 after Y_late(s) in a default world.

### 1.3 Driven out: towns and return (critic F4; amends FA-03 7 and 5)

**Towns.** A `guild_driven_out` (134) gains the role **3 `settlement`** (settlement, 1 to unbounded): one participant per chapter row it closes, ascending settlement id (the rows FA-03 7 already closes). `chapters` = their count. `event.region` and `event.settlement` stay 0.

**Pending returns.** At each 134 the subsystem records `pending_[(g, c)] = the 134's id` (an ordered map). An entry is dropped, with no event and no draw, at the first T4 or Q4 step in which, with Y >= B(g, c): c is not live; or c is reached by g (a chapter came by conquest or spread); or K'(g) != 0 and side(c) != K'(g).

**Returns** (T4, Q4, after 6; each entry ascending (g, c), skipped while Y < B(g, c)):

```
T = c's standing visible settlements named by the 134; t = the most populous of T
    else cap(c) when standing and visible; else the most populous standing visible settlement of c
skip if none (wait)
p = return_permille; Q4: min(1000, p * L); skip if Q4 and quiet_events_left(c) = 0
if chance_pm(D(hist.guilds.return; g, c, 0), p):
    chapter_opened (133) at t: how 5, from none, link 0; causes: the 134
    open chapter(g, t) with it; drop the entry
```

One draw per entry and step. A realm reached by spread or word in the same step after its return draw failed loses its entry at the next step (the guild came back without a "returned" line; counted by stat `guild_returns_by_other`, 4.5). A return is not a spread: it does not count against `spread_step_max`. The end sweep (FA-03 8) and invariant FA-03 15 item 2 are unchanged.

### 1.4 The drive rate per million (FA-03 25 item 6; amends FA-03 7 and 10.4)

`drive_permille` is replaced by **`drive_ppm`** (per million per guild, realm and step; Q4: min(1000000, p × L)):

```
p = min(1000000, drive_ppm * drive_motive_permille[m] div 1000)
if chance_ppm(D(hist.guilds.drive; g, c, 0), p): ...           // stream 150, key unchanged
```

`chance_ppm(u, p)` is the project's existing `chance_scaled(u, p, 1000000)` (peoples, monsters). Why per million: at the shipped factor of motive 1 (dark, 3000) FA-03 needs about 3 per mille, while motive 0 (just), whose condition (a hidden guild and a just ruler) holds in many realm-years, gave a driving-out in about 90% of worlds at 1 per mille. Bringing "just" into the 5% to 35% band alone needs about 0.03 per mille, a step a permille or per-ten-thousand unit cannot express (one unit of 1/10,000 already gives about 20% of worlds); per million gives 1/30 of that unit's step and uses a chance function the project already has. Shipped interim (calibrated, 8.2): `drive_ppm` 1000, factors just 30, dark 2000, war 600 (p = 30, 2000, 600 ppm).

### 1.5 The new house town (critic F5; amends FA-03 6)

In FA-03 6, after U (or the fallback set) is formed: let U' be its members that hold no open kind 8 site of **another** guild. Choose the most populous of U' when U' is not empty, else of the set as before. L-G9's case and every other line of FA-03 6 stay. No draw.

### 1.6 Names (critic F7; amends FA-03 4.6 and 10.2)

1. **Every guild form holds `{emblem}`** (data check, 3.2), so a house name always shares the guild's emblem (F7 item 2). `{place}` and `{founder}` stay allowed beside it. The culture field `guild_forms` follows the same check.
2. **Joiner.** FA-03 4.6's fallback "<attempt name> of <P's name>" (guild and house names) uses **" at "** in place of " of " when the attempt name already holds the word "of" (a run between spaces, ASCII letters only, compared lower-case); else " of " as now. Example: `The Hall of the Golden Helm at Nourd Deep`, not `... of Nourd Deep` (F7 item 1).
3. The shipped lists grow (3.2): 20 emblems, 4 forms and 4 house forms per kind, so a moved house reaches the fallback only at its fifth house.
4. No shipped guild form uses the word "House" (F7 item 3); "House" stays a house (seat) word only.

### 1.7 Founders of the martial guilds (Q-FA-03-8; data)

Two data options for `founders` of `company` and `warband`, both measured in calibration (8.2 step 1):

| Option | `founders` | `founder_slain_min` | Effect |
| --- | --- | --- | --- |
| A (as at 0.37.0) | `["general"]` | 0 | fit 1 never occurs |
| **B (recommended)** | `["general", "hero"]` | 1 | a hero with at least one monster slain founds the guild only when no general has a place (4.1 takes kinds in data order), so heroes replace founders of record, never generals; GU1 cannot fall by it |

The build proceeds with **B**; Paul decides (11, Q-FA-03a-1). Fit 1's clause stays `gathering the hunters of monsters`.

### 1.8 Audit A3 of FA-03

`GuildsSubsystem`'s test-seam constructor (FA-03 3.2) is fatal in `prepare` when given more than six definitions: `history: guilds: more than six guild definitions`. No world changes.

### 1.9 What stays

Every other rule of FA-03 sections 3 to 8 with L-G1 to L-G11. Streams 143 to 150 keep their keys and years.

## 2. Seams, code and determinism

### 2.1 Code

All rules in `guilds.cpp` and `guilds_names.cpp`; reader checks in `guild_checks.cpp`. New members: `record_year_` (array of six int64), `pending_` (`std::map<std::pair<std::int64_t, std::int64_t>, std::int64_t>`). Both are rebuilt by the resume replay (P3-04 16.3) as every member is. The occasion search reads the event log through `StepContext` (read-only: kinds, years, participants); no new seam in another subsystem. `ConflictSubsystem`, `FiguresSubsystem`, `PantheonSubsystem` and `MonstersSubsystem` are unchanged.

### 2.2 Streams (appended to `core/streams.hpp` after the 150th, in this order; 152 in all)

| # | Stream | Key (a, b, k) | Year | Drawn |
| --- | --- | --- | --- | --- |
| 151 | `hist.guilds.record_year` | (s, 0, 0) | Y_open(s) | once per guild kind per world (1.2) |
| 152 | `hist.guilds.return` | (g, c, 0) | Y | once per pending entry per T4 or Q4 step with Y >= B (1.3) |

### 2.3 Determinism notes (for the auditor)

- Each (stream, year, key) at most once: 151's year is fixed per kind and its value is cached; 152 runs only in T4 and Q4 (never in T6 of E - 1), one step per year there, one draw per entry. Stream 150's draw is unchanged in key; only the threshold scale differs.
- `chance_ppm`: p ≤ 1,000,000 × 4000 div 1000 = 4,000,000 before the cap; `checked_mul` on `drive_ppm × factor` and on p × L.
- The occasion search scans log entries in ascending id and keeps the largest qualifying id; ties cannot occur. C_occ keeps C's ascending order, so the weighted draw's cumulative sums are as FA-03 4.3.
- Budget checks before draws, as FA-03 17. A dropped pending entry leaves no trace (every draw keyed).
- Y_rec arithmetic: (Y_late - Y_open) × `record_span_permille` < 12,000 × 1000.
- Name tests (1.6) are on ASCII letters of stored strings; no locale.
- Report changes (4) are text from stored rows, integers and ordered lists only; part of the cross-platform contract.

## 3. Data and catalogue

### 3.1 `history.guilds` (FA-03 10.4; `game/data/history/guilds.toml` and both fixture roots)

Removed: `drive_permille`. Added (in this order, after `return_years`; optional, absent loads the default):

| Field | Type | Shipped (interim, 8.2) | Default | Rule |
| --- | --- | --- | --- | --- |
| `drive_ppm` | int(0, 1000000) | 1000 | 0 | 1.4 |
| `record_span_permille` | int(0, 1000) | 300 | 0 | 1.2 |
| `record_margin_years` | int(0, 1000) | 50 | 0 | 1.2 |
| `occasion_years` | int(0, 1000) | 100 | 0 | 1.1 (0 off) |
| `return_permille` | int(0, 1000) | 100 | 0 | 1.3 (0 off) |

Changed: `drive_motive_permille` = { just = 30, dark = 2000, war = 600 } (was 0, 3000, 1000). `founder_slain_min` 1 (option B, 1.7). A tuning that still holds `drive_permille` is a load error (`history.guilds: drive_permille is replaced by drive_ppm`). Fixture tunings: `guilds-small` `drive_ppm` 300000, `return_permille` 500, `occasion_years` 200, `record_span_permille` 500, `record_margin_years` 10; `guilds-forced` `drive_ppm` 1000000, `return_permille` 1000; `zero` every new field 0.

### 3.2 Data kind `guild` (FA-03 10.2)

New optional field `occasions`: a list of 0 to 8 distinct class words of 1.1 (absent or empty: no occasion). New data checks (P3-01 form, exact messages):
- `guild_occasion`: `guild <key> occasion <word> is unknown`;
- `guild_form_emblem`: `guild <key> form "<form>" has no {emblem}` (each of `forms` and `house_forms`), and `culture <key> guild form "<form>" has no {emblem}` for `naming.guild_forms`.

Shipped (names are taste; the critic reads them):

| Key | founders | occasions |
| --- | --- | --- |
| `company` | `general`, `hero` (B) | `war_end`, `fallen_city`, `monsters`, `trade` |
| `college` | `tower_caster` | `pestilence`, `trade`, `war_end`, `monsters` |
| `warband` | `general`, `hero` (B) | `fallen_city`, `war_end`, `monsters`, `dark_reign` |
| `coven` | `tower_caster` | `cult_put_down`, `pestilence`, `dark_reign`, `fallen_city` |
| `thieves` | unchanged | `trade`, `fallen_city`, `pestilence`, `throne_disputed` |
| `assassins` | unchanged | `throne_disputed`, `dark_reign`, `war_end`, `cult_put_down` |

Forms and house forms (each form holds `{emblem}`):

| Key | forms | house_forms |
| --- | --- | --- |
| `company` | `The Company of the {emblem}`, `The {emblem} Company`, `The Free Company of the {emblem}`, `The Sworn Swords of the {emblem}` | `The Hall of the {emblem}`, `The {emblem} Hall`, `The {emblem} Barracks`, `The Mustering Yard of the {emblem}` |
| `college` | `The College of the {emblem}`, `The {emblem} College`, `The Collegium of the {emblem}`, `The {emblem} Academy` | `The Library of the {emblem}`, `The {emblem} Schola`, `The Reading Hall of the {emblem}`, `The {emblem} Lyceum` |
| `warband` | `The {emblem} Band`, `The Horde of the {emblem}`, `The {emblem} Warband`, `The Reavers of the {emblem}` | `The {emblem} Pit`, `The Camp of the {emblem}`, `The {emblem} Stockade`, `The Fighting Ring of the {emblem}` |
| `coven` | `The Coven of the {emblem}`, `The {emblem} Circle`, `The Black School of the {emblem}`, `The Covenant of the {emblem}` | `The {emblem} Hollow`, `The Den of the {emblem}`, `The {emblem} Crypt`, `The Undercroft of the {emblem}` |
| `thieves` | `The {emblem}`, `The Brotherhood of the {emblem}`, `The {emblem} of {place}`, `The Fellowship of the {emblem}` | `The {emblem} Cellar`, `The Back Room of the {emblem}`, `The {emblem} Tavern`, `The Counting Room of the {emblem}` |
| `assassins` | `The {emblem}`, `The Brethren of the {emblem}`, `The {emblem} Brotherhood`, `The Hand of the {emblem}` | `The {emblem} Hall`, `The Quiet House of the {emblem}`, `The {emblem} Garden`, `The Shuttered House of the {emblem}` |

Emblems: the eight of FA-03 10.2 each, followed by these twelve (20 per kind):
- company: `Oaken Shield`, `Blue Pennon`, `Steel Gauntlet`, `Hunting Horn`, `Red Lion`, `Crossed Swords`, `Green Mantle`, `Bronze Bell`, `Swift Arrow`, `Stone Tower`, `Morning Star`, `Wolf's Head`
- college: `Hidden Sun`, `Crystal Sphere`, `Golden Compass`, `Endless Scroll`, `Starry Veil`, `Iron Astrolabe`, `Second Sight`, `Silver Thread`, `Burning Glass`, `Pale Comet`, `Twelve Keys`, `Green Lantern`
- warband: `Split Tongue`, `Rusted Blade`, `Howling Wolf`, `Spiked Club`, `Severed Ear`, `Torn Hide`, `Blood Moon`, `Cracked Shield`, `Red Maw`, `Bone Drum`, `Black Spear`, `Iron Jaw`
- coven: `Black Candle`, `Thorned Heart`, `Drowned Bell`, `Ashen Veil`, `Nailed Tongue`, `Silent Raven`, `Seven Knots`, `Ninth Shadow`, `Bleeding Star`, `Rotting Rose`, `Cold Cauldron`, `Hanged Man`
- thieves: `Loaded Dice`, `Empty Purse`, `Hooded Lantern`, `Painted Mask`, `Black Cat`, `Lifted Latch`, `Golden Sparrow`, `Narrow Stair`, `Whispering Wall`, `Sly Fox`, `Copper Ring`, `Shuttered Window`
- assassins: `Velvet Noose`, `Final Hour`, `Silver Needle`, `Nightshade`, `Grey Widow`, `Still Water`, `Bitter Cup`, `Folded Knife`, `Quiet Mercy`, `Black Feather`, `Crimson Silk`, `Hollow Bell`

The culture forms of FA-03 10.3 already hold `{emblem}` and stay. Both fixture roots copy the `guilds/` files.

### 3.3 Catalogue and templates

Catalogue (no kind added):

| Kind | Change |
| --- | --- |
| 132 `guild_founded` | values 5 `occasion` 0-8, 6 `band` 0-8 (appended) |
| 133 `chapter_opened` | `how` 0-5 (5 returned) |
| 134 `guild_driven_out` | role 3 `settlement` settlement 1-0 (unbounded) (appended) |

`schema.md` section 6: these rows, and a version note "0.38.0 (FA-03a): 132 values occasion and band, 133 how 5, 134 role settlement; no DDL, schema 18".

Templates (data, `history.report`; salience unchanged except 134, 4.2):

| Kind | v19 template |
| --- | --- |
| 132 | `{occasion?\|When the war was done, \|After a city fell, \|As plague and hunger walked the land, \|With monsters preying on the land, \|As a cult was put down, \|On the new roads of trade, \|Under a darkened reign, \|While the throne stood in dispute, }{telling?in\|at\|within} {settlement} of {civilization}{civilization:under}, {founder} founded {guild}{fit?\|, gathering the hunters of monsters\|, from among the students of its tower\|, in the bitterness of exile\|, far from home\|, an outlaw with blood on its hands\|, with the butchers of its wars\|, cast out by a dark ruler\|}{band?\|, gathering the veterans of its campaigns\|, gathering the reavers of its war-host\|, gathering sellswords and wardens of the roads\|, gathering scholars of the art\|, gathering raiders who would follow no chief\|, gathering those who dabbled in curses\|, gathering cutpurses and fences\|, gathering knives for hire}{renegade?\|, a renegade among its own people}.` |
| 133 | `{guild} {how?opened a further house in\|came to\|was heard of by word and came to\|followed the court and opened a house in\|had a house by the end of the age in\|returned to} {settlement} of {civilization}{@causes:trade_opened=the roads of trade,alliance_formed=the bonds of alliance,vassal_submitted=the bonds of fealty\| along \|}{how?\|\|\|\|\|, long after it was driven out}.` |
| 134 | `{motive?Under a just ruler\|Its ruler's heart darkened\|At war with the realm that founded it}, {civilization}{civilization:under} {telling?drove out\|banished\|closed the houses of} {guild} {telling?from\|from\|in} {settlement:all}.` |

A lower-case first letter is capitalised by the renderer (P5-03). 135 is unchanged. Examples:
- 132 fit 0 with o 1: `When the war was done, in Harlford of the Kingdom of Harl under Aldred II, Berec the Hammer founded the Company of the Grey Shield, gathering the veterans of its campaigns.`
- 132 fit 3, o 0: `In Esonn of ..., Thoithao the Exile founded the Night Market, in the bitterness of exile.` (as before but for the opener's case)
- 133 how 5 (critic s6 e1074). Before: `The Quiet Feet came in Fosath Hollow of the Miataae Court.` After: `The Quiet Feet returned to Fosath Hollow of the Miataae Court, long after it was driven out.`
- 134 (critic s1 e1320). Before: `Its ruler's heart darkened, the Baam'thurz Horde under Ark'thu the Dark drove out the Brotherhood of the Velvet Glove.` After: `... drove out the Brotherhood of the Velvet Glove from Sha'kraark.`

## 4. Report v19 (amends FA-03 13.1, P3-07)

Header `# worldgen history v19` at both levels.

### 4.1 `[guilds]` header (critic F2, second read 3)

```
guilds: <n> (by a figure of the chronicle <f>, <o> of them exiles or outlaws; by a founder of record <r>[; renegade guilds <x>]); chapters at E <c> in <m> realms; opened <p> (by link <l>, by word <w>, at the end <z>, returned <t>); driven out <d>; houses moved <h>
```

o = 132 with `fit` 3 to 7; `; renegade guilds <x>` only when x > 0 (x as FA-03 13.1 item 2: sided guilds with no present race of their side). The per-guild line's `driven out of c<id> <name> <year>` becomes `driven out of c<id> <name> <year> (s<id> <name>[, ...])[, returned <year> s<id> <name>]`. The value `renegade` of kind 132 keeps its meaning and its template clause.

### 4.2 Summary pins (critic F9, second read 4)

After FA-01a 4.1's pinned vassal events, the floor gains the **pinned guild events** P_G, walked in this order, each added while |P_G| < `SUMMARY_GUILD_PINNED` (12, `digest.hpp`):
1. every 132, ascending id (six; always fits);
2. every 134, ascending id;
3. every 133 with `how` 5, ascending id;
4. for each guild ascending, its first 135.

No units. The budget B is unchanged; the floor counts toward it (P5-02 12.9). Salience of 134 55 → **65** (F9). Milestones (P3-07 24.5 `own`): 133 `how` 5 for its `civilization` joins 132 and 134.

### 4.3 End-of-age chapters grouped (critic F3; amends FA-03 11.2's grouping at full)

At full, 133 events with `how` 4 of one guild and one year form **one line** whatever their realms, in id order:

```
<guild> had houses by the end of the age in <s1> of <c1>, <s2> of <c2> and <s3> of <c3>.
```

One event alone keeps the template's sentence. Items are segments as now; the line's event list is every grouped id. Grouping of other 133 lines is unchanged.

### 4.4 `guilds:` realm lines (critic F7 item 4)

`  guilds: fa<id> <name> (<title, first letter lower-case>) <k>[, ...]`, e.g. `fa12 The Night Market (thieves' guild) 3`. The browser's `civilization_block` uses the same lines.

### 4.5 `[stats]` (full; appended after `guild_events`, in this order)

`guild_occasions` (`<o0>/.../<o8>`: 132 by `occasion`), `guild_returns` (133 `how` 5), `guild_returns_by_other` (pending entries dropped because c was reached otherwise, 1.3; computed from rows: a 134 (g, c) followed by a chapter of g in c opened by a 133 of `how` != 5 or a 135 before any 133 `how` 5 citing it), `guilds_driven_by_motive` (`<m0>/<m1>/<m2>`), `guild_summary_pinned` (|P_G|). `chapters_by_how` gains a sixth field (`<h0>/.../<h5>`). Printed always, zero when the catalogue lacks the kinds.

### 4.6 Length

Default summary median at most **770** lines on each sample (FA-03: 704.5, 706.5); expected about +6.

## 5. Reader checks (amend FA-03 12.2; `guild_tables_problem`, both readers the same first error)

| # | Check | Reason text |
| --- | --- | --- |
| G10 (amended) | as FA-03, and `how` 5: `from` absent, `link` 0, exactly one cause, a 134 of an earlier year naming the same `guild` and, as `civilization`, the 133's civilization; no other 133 `how` 5 cites that 134 | `chapter_opened e<id> and its row disagree` (unchanged) |
| G11 (amended) | as FA-03, and its `settlement` participants are exactly the settlements of the rows it closes, ascending, as many as `chapters` | `guild_driven_out e<id> and its rows disagree` (unchanged) |
| G13 (new) | every 132: `occasion` o != 0 exactly when it has a cause of a kind of class o (1.1) naming its `civilization` in that class's role, of a year not after the 132's, and then exactly one such cause; with o = 0 no cause of any class kind; `band` equals 1.1's function of `fit`, `guild_kind` and that kind's `guild_kind.side` | `guild_founded e<id> occasion <o> band <b> and its causes disagree` |

G13 runs after G12, in event id order. Value ranges are checked first by the generic check. `occasion_years`, `return_years` and the record year are tuning, not in the file, and are replayed by the reference (6), not by the readers.

## 6. Invariants (every seed; property tests and `check-world --replay`)

FA-03 15 holds as amended, plus:

1. **Window**: every 132 not written by 4.4 has year ≤ Y_late(s) + (the gap to the next T4 or Q4 step); in default worlds no 132 has year > Y_late(s) (RB2).
2. **Record year**: a fit 8 founding happens at the first T4 or Q4 step with Y ≥ Y_rec(s) at which C is not empty and the budget allows, replayed with 151 and 144.
3. **Occasion**: every 132's occasion is occ(s, c, Y) (replayed); a fit 8 founding's realm is drawn from C_occ when C_occ was not empty.
4. **Towns**: every 134 names exactly the towns it closes (G11).
5. **Returns**: every 133 `how` 5 is at year ≥ (its 134's year) + `return_years`, in a realm not reached at the step's start, at 1.3's t, replayed with 152; at most one per 134.
6. **Houses**: every 135's settlement satisfies 1.5 (replayed).
7. **Summary**: the six 132 are in every summary set; |P_G| ≤ 12.
8. **Names**: every guild and house name holds its guild's emblem; no name holds the word "of" twice through the fallback.
9. **I0**: with the `zero` tuning the history equals the build without guilds, as FA-03 15 item 12.

## 7. Tests

### 7.1 Shards

New files with their own `SHARD` lines, not added to `-guilds*`: `worldgen-tests-guilds-fa03a` (`history_guilds_fa03a_test.cpp`: data, templates, reader, report) and the property file `history_guilds_fa03a_property_test.cpp` in two entries `-guilds-fa03a-property-a` and `-b` by seed range (each planned under 300 s on `linux-gcc-debug`); slow cases in a new suite `guilds-fa03a-slow`, entry `-slow-guilds-fa03a`. Adapter `worldgen/tests/history/fa_03a_api.hpp`.

### 7.2 Required tests

1. **Data**: the five tuning fields (bounds, absence, defaults), the `drive_permille` refusal message, `occasions` (unknown word, duplicates), `guild_form_emblem` for a guild form, a house form and a culture form, exact messages; the shipped lists (20 emblems, 4 and 4 forms).
2. **Record year**: Y_rec at the edges (span 0 and margin 0 give Y_late; span 1000; margin larger than the window clamps to Y_open), computed once (a resumed world equals the generated one).
3. **Occasions**: each class found and refused by role; the window edges (year Y - `occasion_years` in, one year earlier out); largest id wins across classes; a class not listed in the guild's `occasions` ignored; C_occ empty and not empty for fit 8; the causes list for fits 0 to 7 and 8; `band` for each fit and side.
4. **Drive rate**: p for each motive at the shipped values, the cap, Q4 × L, u at the threshold (`chance_ppm` u = p - 1 and p in scaled form).
5. **Returns**: the bar, the drop conditions (not live, reached otherwise, side), t (a named town, the capital, the most populous), Q4 budget, one return per 134, no return in T6.
6. **House choice**: U' empty and not empty; L-G9's case unchanged.
7. **Names**: the " at " joiner (name with and without "of"), the fifth house of one guild.
8. **Templates**: 132 at each `occasion`, each `band`, fits 1 to 7 and `renegade`; 133 at `how` 1 and 5; 134 at each `telling` with one and three towns.
9. **Reader**: G10, G11 and G13 on corrupt fixtures, exact messages, both readers the same first error.
10. **Report v19** on fixture **H28** (`worldgen/tests/data/history-report/h28-v19.toml`, from `fa_03a_h28_fixture.py`, built on H27): foundings with occasions of at least four classes and with none, every band, a driving-out of two towns, a return and a driving-out without one, two guilds moving to separate towns, a grouped end sweep of three realms, the header with and without renegade guilds, more pins than 12 (the walk stops), the stats; both levels. H27 at v19 is a new fixture `h27-v19` beside `h27-v18` (its 134 has no `settlement` role and its 132 no `occasion`, so it fails G11 and G13); `h27-v18` stays for the 0.37.0 references only.
11. **Property** (seeds 0-9 at 512 with `guilds-small` and shipped; slow: seeds 0-19 at 1024 shipped, 0-4 `civs4`): invariants 6.1 to 6.9 and FA-03 15.
12. **Viewer** (viewer engineer, text only): K1 also checks that the 134's towns are links; a new check **K3** (`--expect-guild-return`) on a check world that holds a 133 `how` 5, when validation finds one at 512: the returned chapter is listed in its year and not the year before. Check worlds are re-picked by validation if seed 93, 61, 90 or 54 loses a feature.

### 7.3 Reference and goldens

`fa_03_guilds_reference.py` gains the 0.38.0 rules (flag `use_038()`): 1.1 to 1.6, both new streams, `chance_ppm`; `check-world --tuning shipped --replay` must give **0 differences** on shipped seeds 0-39 at 1024, 0-19 at 512 and the fixture worlds (`guilds-small` 0-9, `guilds-forced` 0, `zero` 0, `renegade` 0). `p3_report_reference.py` v19 (4.1 to 4.5), `p4_browser_reference.py` (the 134 segments, the grouped 133, the `guilds:` line), `p3_data_reference.py` (0.38.0 fields and checks; default version 0.38.0; `strip_038` for earlier versions), `fa_03_serve.py` serves the older references at 0.38.0. Re-recorded from their references, never from C++ output: every golden FA-03 18.3 lists as re-recorded (`p3-01-data`, `p3-06-conflict`, `p3-07-report`, `p4-01-timeline`, `p4-04-markers`, `p4-05-browser`, `p5-02-monsters`, `p5-03-relations`, `p5-04-alliances`, `p5-06-figures`, `p5-07-depths`, `p5-08-pantheon`, `p5-11-artifacts`, `p5-11a-followups`, `p5-11b-dark-deed`, `p5-12-renaming`, `fa-01-vassalage`, `fa-02-faiths`, `fa-03-guilds`) and the world hashes (`p0-worlds.txt`, `p1-worlds.txt`, `p3-worlds.txt`) after the cross-preset compare. Must not move: `core_vectors.txt`, `p3-02-names.txt`, `p3-03-chronology.txt`; `p3-04`, `p3-05` and `fa-01a-vassalage` are expected unchanged (no pantheon or no guilds in their worlds); `p1-0*` move only where they carry the content hash. The `world-hashes.sh` case `fa-guilds-renegade-1024` (seed 6) stays if its world still holds a 134 and a 135; otherwise validation picks the lowest default seed at 1024 that holds a 134, a 135 and, if any seed does, a 133 `how` 5, and the case keeps its name.

## 8. Targets and calibration

### 8.1 Targets (1024 defaults; A = seeds 0-99, B = 100-199)

Held (validation's definitions, FA-03 16.1 and 16.2):

| Target | FA-03 (A, B) | Bound |
| --- | --- | --- |
| GU0 six guilds, capital rule | holds | hard, every world and variant |
| GU1 companies and war bands by a general | 67.8% pooled | at least 60% pooled |
| GU2 colleges and covens by a caster | 54.8% pooled | at least 50% pooled |
| GU6 chapters by the end sweep | 2.9%, 2.6% | at most 10% pooled |
| GU7 guild events | median 97, 95.5; max 167, 214 | median at most 120; max at most 400 (hard) |
| GU11 summary lines, median | 704.5, 706.5 | at most 770 each |
| Wars, median | 25, 27 | 22 to 28 each |
| Standing settlements, median | 83.5, 87 | at least 81 |
| T16, living monster M4, lair M4b, most figures AR8, corruptions cited, VS rows | FA-03 16.1 | as FA-03 16.1 |

Reported, not judged here (FA-05): betrayals (22.1% at 0.37.0), the largest bloc (700), the rarity census.

New:

| Target | Definition | Bound |
| --- | --- | --- |
| RB1 | per guild kind, the most crowded 50-year bin of its fit 8 foundings, pooled | at most 25% of that kind's fit 8 foundings |
| RB2 | 132 with year > Y_late(s), not written by 4.4 | 0 in 200 worlds (hard) |
| OC1 | fit 8 foundings citing an occasion | at least 70% pooled |
| OC2 | all 132 citing an occasion | at least 50% pooled; reported by class |
| OC3 | the most common pair (fit clause or band, occasion) among all 132 | at most 25% pooled (critic: 10 of 16 company lines alike) |
| DR1 | worlds with a 134 | 5% to 35% each sample |
| DR2 | worlds with a 134 `motive` 0 | at least 2% pooled; at most 15% |
| DR3 | 134 without a `settlement` participant | 0 (hard, G11) |
| RT1 | 134 whose bar ends at least 100 years before E, returned by a 133 `how` 5 by E | at least 40% pooled; reported with `guild_returns_by_other` |
| HM1 | 135 in one year sharing their destination with another guild's 135 | reported; expected well below 0.37.0's |
| SU1 | worlds whose summary lacks a 132 | 0 (hard) |
| SU2 | summaries holding at least one 134 when the world has one | 100% (hard) |
| FN1 | founders by fit, per option of 1.7 | reported; under B fit 1 at least 1% of companies and war bands pooled, fit 8 of companies and war bands lower than under A |
| NM1 | guild names repeated across the 200 worlds, most frequent | reported (critic: "Bloody Axe" 6 in 16 worlds) |

### 8.2 Calibration (data only; separate Sonnet agent)

Order, at most **6 sweeps** on seeds 0-49, then A and B once; after each step every held target of 8.1 is checked, and a step that breaks one is undone and reported. A miss is reported, not looped on.

1. Option A and option B of 1.7, both measured on seeds 0-49 (FN1, GU1, GU8); keep B unless it breaks a held target. Both sets of figures go into the calibration review for Paul.
2. `record_span_permille` in 150 to 500 and `record_margin_years` in 30 to 100 (RB1, RB2, GU1, GU2).
3. `drive_ppm` and `drive_motive_permille` (DR1, DR2).
4. `return_permille` in 50 to 300 (RT1).
5. `occasion_years` in 50 to 200 (OC1, OC2).

## 9. Deferred and not in scope

| Item | Why | To |
| --- | --- | --- |
| Critic F2: outlaw founders (fits 5 to 7) in 4% of worlds; thieves by exiles | the census band 2% to 30% holds; fits 5 to 7 need corrupted heroes and butchers, which are rare by P5-11's rules; the header and the clauses of 1.1 close the reading part | FA-05 census |
| Critic F6: thieves and assassins in nearly every realm | the capital rule (Q-FA-03-1, design 9 "a realm's capital has all four") puts them in every capital; lowering their spread would only move chapters to the end sweep (GU6). Hiding is the runtime's (G-R5). Put to Paul (11, Q-FA-03a-2) | Paul |
| Critic F8: guilds as causes of later events (assassinations, suppressions) | Q-FA-03-4: records only in this stage, answered by Paul; the occasions of 1.1 tie guilds to the chronicle the other way | a later stage if Paul wishes |
| Critic F4 (part): a driving-out also citing the realm's latest event touching the guild | guilds write no event that another kind could cite; the towns and the return close the hook | with F8 |
| Critic F5 (part): grouping of same-day moves of two guilds | 1.5 separates their destinations, so the case becomes rare (HM1 reported) | FA-05 critic |
| Critic F7 (part): a guild named after its founding town keeps that name after its house moves | a name is history; no rule | none |
| Critic F1 (part): a founder of record's short life | P5-06's life rules; a founder of record is drawn at its founding | FA-05 critic |
| The end sweep spread over the last 100 years (F3's rule option) | grouping closes the reading; GU6 is 2.7% | none |
| FA-03 25 items 1, 2, 5, 7, 13, 14 (betrayals, the largest bloc, 12000-year capitals, stream 144's T6 key, the census, reference coverage) | by the stage plan | FA-05 |
| Knightly orders | own stage | FA-04 |
| Viewer features beyond the changed text and K3 | not needed | none |
| FA-03 25 item 11 (`figure_name` view), item 15 (`guild_block`), item 17 (stale CLI test words) | no change to figures, the browser API or that file here | their next change |

## 10. Amendments and readings

| Spec | Section | What |
| --- | --- | --- |
| FA-03 | 3.1 | step order of 1 (returns after house moves) |
| FA-03 | 4.1, 4.3, 4.5 | 1.1, 1.2 |
| FA-03 | 4.6, 10.2, 10.3 | 1.6, 3.2 |
| FA-03 | 6 | 1.5 |
| FA-03 | 7, 10.4 | 1.3, 1.4, 3.1 |
| FA-03 | 10.1 | streams 151, 152 |
| FA-03 | 11.1, 11.2 | 3.3 |
| FA-03 | 12.2 | G10, G11 amended; G13 |
| FA-03 | 13.1 | 4.1 to 4.5 |
| FA-03 | 15 | 6 |
| P3-07 | 24.3, 24.5 | 4.2's floor and own roles |
| `schema.md` | 6 | 3.3 |

Readings for `proposals.md` ("Factions: FA-03a guild follow-ups"):
- **R-g1** A guild's founding names the latest event in its realm's last century that fits the guild (a war's end, a fallen city, plague or famine, monsters, a cult put down, trade, a darkened reign, a disputed throne); a founder of record is raised where such an event is at hand.
- **R-g2** When no figure fits, the founder of record comes at a year drawn over the late part of the guild's window, never after its close (Q-FA-03-7 kept).
- **R-g3** A driving-out names its towns; when the bar ends, a guild may return to a town it was driven from, and the line says so.
- **R-g4** The drive rate is per million, and a just ruler may drive out a hidden guild again.
- **R-g5** A moved house avoids a town that holds another guild's house.
- **R-g6** Every guild's name holds its emblem, and its houses share it.
- **R-g7** Adding a participant role to an existing event kind (134 `settlement`) is a catalogue change like a value, with no schema version change. The lead confirms or rules otherwise; if a role needs a bump, item 3's towns move to a value-free note and the role is dropped.

## 11. Questions for Paul

- **Q-FA-03a-1. Heroes as founders of the company of arms and the war band.** At 0.37.0 only a general can found them; when no general is at hand by the guild's late year, a made-up founder of record does it. Option B lets a hero who has slain a monster found the guild when no general is at hand, so heroes replace founders of record and never displace generals ("Saerigle Wyrmbane, a hero, founds the Free Company of Iensath, gathering the hunters of monsters", which the critic counted among the best lines). Both options are measured in calibration. **Recommendation:** B, heroes as the second choice. *Interim: B.*
- **Q-FA-03a-2. Hidden guilds in every capital.** By the rule you approved (Q-FA-03-1) every capital holds the thieves and the assassins at the end, so the two hidden guilds are the widest in every world (critic F6: 7 to 13 realms). Alternative: exempt them from the capital rule, so they reach only about half the realms and finding one is a discovery. **Recommendation:** keep as is; design 9 says a capital has all four, and hiding them is the runtime's work (no sign on the door). *Interim: keep.*

## Revision notes

- r1 (2026-12-06): first text, from the FA-03 critic's F1 to F9 and second read, FA-03 r3 sections 4 to 13 and 25, the validation's 10.3 and 10.4, FA-01a r2 as the model, and the code and data at 0.37.0 (`game/data/history/guilds.toml`, `game/data/guilds/`, `game/data/history/report.toml`, `chance_scaled`).
