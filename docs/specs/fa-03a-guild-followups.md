# FA-03a Guild follow-ups

Status: **r2 (2026-12-06), as built.** r1 was written by the spec writer on `fa/03a-guild-followups` from the world critic's review of FA-03 (`docs/reviews/fa-03-guilds-world-critic.md`: F1 to F9, its suggestions and its second read of 2026-12-05), FA-03 r3's open items (`docs/specs/fa-03-guilds.md` 25, items 3, 4, 6, 8, 9, 10 and 12) and the validation's second pass (`docs/reviews/fa-03-guilds-validation.md` 10.3, 10.4). r2 records the stage as implemented, integrated, calibrated, audited and reviewed, with the lead's rulings and Paul's decisions; a later reader needs no review file to know the rules. **Base: FA-03 as built** (`fa-03-guilds.md` r3): generator 0.37.0, schema 18, history report v18, event kinds 1 to 135, 150 streams. This stage gives generator **0.38.0**; **schema stays 18**; history report format **v19**; **152 streams**.

**No schema version change.** No table or column is added. The change:
- changes rules of `GuildsSubsystem` only (occasions, the record year, towns on a driving-out, returns, the drive rate unit, the choice of a new house town, the name joiner);
- appends two values to kind 132 (`occasion`, `band`), widens 133 `how` to 0 to 5 and appends the role `settlement` to kind 134: catalogue rows and `schema.md` section 6's code lists, no DDL (as P5-11a's value `gift` on 111). A participant role added to an existing event kind is a catalogue change like a value, with no schema version bump (lead ruling on R-g7, 10);
- appends two streams (151, 152);
- replaces one tuning field, appends four, and changes the `guild` data (forms, emblems, house forms, founders of the martial guilds, a new optional field `occasions`);
- rewrites the templates of kinds 132 to 134 and parts of the history report (format v19).

Normative text is here; FA-03 gets a pointer (10). "FA-03 4.1" means section 4.1 of FA-03 r3. Integer arithmetic only (int64, `div` floor division of non-negative values); keyed draws only; ordered containers only. Readings are cited by their ids: I-n are the engineer's readings (`docs/reviews/fa-03a-impl-notes.md`), R-Tn the test writer's (`fa-03a-tests-notes.md`), INT-n the integration's part 1 readings (`fa-03a-integration-notes.md`), A-n the audit's advisories, F-n the world critic's findings on 0.38.0 (`fa-03a-guild-followups-world-critic.md`).

### What changed from r1

- 1.2: the record-year ranges at the calibrated values (span 150, margin 30).
- 1.3: a return waits until the year after its driving-out at the earliest (lead ruling on I4); the drop rule "reached by g" is judged in the returns pass, after the step's house moves (R-T4).
- 1.1, 3.3: kind 132's `renegade` choice keeps the 0.37.0 order `{renegade?, a renegade among its own people|}` (r1 had the two words inverted; I3, R-T13, lead ruling).
- 1.7: Paul decided on 2026-12-06 that heroes found guilds (Q-FA-03-8): **option B ships**. r1's claim that B cannot lower the general-founded share was wrong; GU1 is restated as GU1'.
- 3.1: the calibrated values; a leftover `drive_permille` gets the loader's generic unknown-key message (lead ruling on I1).
- 3.2: a duplicate occasion word gets the unknown-word message (lead ruling on I2).
- 4.3: the grouping of end chapters joins every 133 `how` 4 of one guild and year, adjacent in the chronicle or not (INT-4); the line's ids need not be ascending.
- 5: G13 counts only qualifying causes (INT-1, R-T1); G11's own message needs two towns to be reachable (INT-2).
- 7: the files, CTest entries, fixtures and goldens as built; P3-04 and P3-05 goldens moved in their catalogue lines.
- 8: measured values per sample and pooled; OC1 restated to 50%; GU1 to GU1'.
- 11: both questions decided.
- 12 (new): open after FA-03a.

**Amended 2026-12-09 by FA-05 r2** (`docs/specs/fa-05-stage-close.md` 5.3, 13). 3.3: kind 132 gains the value `opener` (0 to 16; value 7): 0 with no occasion, the `occasion` when the cited occasion is at most `OCCASION_LATE_YEARS` (100) years older than the founding, else `occasion` + 8, which opens "In the years after ...". The template's opener choice has seventeen words. 12.2: the opener is checked in **G13** with G13's message (FA-05 r1 said G10).

## 0. Items

| # | Source | In short | Section | Changes worlds |
| --- | --- | --- | --- | --- |
| 1 | critic F1, second read 2; scope 1 | Every founding cites an occasion from the chronicle when one is at hand (eight classes), with an opening clause; founders of record prefer a realm with one; the bare record line gains a clause per guild kind (`band`) | 1.1, 3.3 | yes |
| 2 | critic F1, second read 1; FA-03 25 item 3; scope 2 | The record year is a keyed draw over a late part of each window, ending `record_margin_years` before the close | 1.2 | yes |
| 3 | critic F4; scope 3 | A driving-out names its towns; a return rule brings the guild back after the bar, with its own line | 1.3, 3.3 | yes |
| 4 | FA-03 25 item 6; scope 4 | The drive rate is per million (`drive_ppm`), so the motive "just" is on | 1.4 | yes |
| 5 | critic F2, F9, second read 4; scope 5 | `[guilds]` header: `renegade` only when non-zero, exiles and outlaws counted; every founding pinned to the summary with the drivings-out, returns and first house moves | 4.1, 4.2 | report |
| 6 | critic F3 | The end sweep's chapter lines grouped per guild and year | 4.3 | report |
| 7 | critic F5 | A new house avoids a town that already holds another guild's house | 1.5 | yes |
| 8 | critic F7 | Every guild form holds `{emblem}`; 20 emblems and 4 forms and 4 house forms per kind; the name fallback joins with " at " after an "of"; no "House" in a guild's name; the realm `guilds:` line names the kind | 1.6, 3.2, 4.4 | yes |
| 9 | FA-03 25 item 8, Q-FA-03-8; scope 7 | Heroes as founders of the company and the war band: decided yes by Paul (option B) | 1.7, 11 | yes (data) |
| 10 | FA-03 audit A3 (25 item 12) | The test-seam constructor refuses more than six definitions | 1.8 | no |
| 11 | critic F2, F6, F8, F4 (part), F5 (part), F7 (part) | Deferred with reasons | 9 | no |

## 1. Rules

Terms, sides, draws, D, L, Q4, E, live, standing, cap(c), most populous, reach R_g, bar B(g, c) are as FA-03 1. Step order (amends FA-03 3.1):

| Step | In this order |
| --- | --- |
| T4, Q4 | 5.1 closings; 7 driven out; 6 house moves; **1.3 returns**; 5.2 capital rule; 5.3 growth; 5.4 spread and word; 4 founding |
| T6 | in E - 1 only, as FA-03 (no returns) |

### 1.1 Occasions (critic F1; amends FA-03 4.3 and 4.5 item 2)

**Classes.** An occasion is an earlier event that touched the founding realm c. Eight classes; class o's kinds and the roles that must name c (code: `guild_occasion_kinds`, `guild_occasion_of` in `guild_checks.cpp`, declared in `event_catalogue.hpp`):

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

None of these kinds is a founder's deed kind (FA-03 3.2: 82, 85, 87, 88, 90, 118) or a settlement founding. Every shipped fit's candidate has such a deed (an exile its 82, a general its 85, a hero its 87, a caster its 90, an outlaw its 118). A founder's `deed_event` may still be a class kind naming another realm (an exiled claimant's 81 of the realm it fled; R-T1); it is cited as the deed and does not count as an occasion (G13, 5). Should a `deed_event` fall back to a `start_event` of a class kind naming c (a non-shipped founder list), that event is cited once and `occasion` is still set from e; G13 would refuse such a founding when that event lies outside the window or is of a class the guild does not list (R-T1; never seen in shipped or fixture worlds).

**Search.** occ(s, c, Y) = among the events already in the log with year in [Y - `occasion_years`, Y], whose kind belongs to a class listed in guild s's `occasions` (3.2) and that name c as the table says, the one with the **largest id**; its class is o. None (or `occasion_years` 0, or an empty list): o = 0. The log is in year order (P3-04, enforced by `append_event`), so the window's first event is found by binary search on `event_year`, and the scan runs down from the last event and takes the first match, which is the largest qualifying id; events with a year after Y are skipped (none expected) (I5). No draw. Participants are a membership test, so their order does not matter.

**Use.**
- Fits 0 to 7 (FA-03 4.1, 4.2): c is the place's owner; e = occ(s, c, Y).
- Fit 8 (replaces FA-03 4.3's selection): with C as FA-03 4.3, C_occ = the members of C with occ(s, c, Y) != none. The weighted draw of FA-03 4.3 (stream 144, key (s, 0, 0), same weights) runs over **C_occ when it is not empty**, else over C. e = occ(s, c, Y) for the chosen c. C_occ keeps C's ascending order.

**Writes** (amends FA-03 4.5 item 2): kind 132 gains the values `occasion` = o and `band` (below). Causes:
- with o = 0: exactly FA-03's causes (fits 0 to 7: `{deed_event}`; fit 8: `{the event that founded P}`), including FA-03's handling when that id is 0 (I6);
- with o != 0: fits 0 to 7, the figure's `deed_event` and e; fit 8, e alone; ascending, distinct, zeros removed.

**band** (a clause per guild kind where the fit gives none; the fit clause of fits 0 and 8 is empty, 3.3):

| Fit | band |
| --- | --- |
| 0 (general) | 2 when K(s) = 2 (dark), else 1 |
| 8 (record) | 2 + s (3 company, 4 college, 5 war band, 6 coven, 7 thieves, 8 assassins) |
| any other | 0 |

K(s) is the guild kind's data side (`guild_kind.side`), not the renegade side K'(s) (I7). Code: `guild_band`.

Example (critic's s0 of FA-03). Before: `At Bozz Pit of the Baskeeb Mob, Zob founded the Black School of Bozz Pit.` After: `Under a darkened reign, at Bozz Pit of the Baskeeb Mob under Ark'thu the Dark, Zob founded the Black School of the Green Flame, gathering those who dabbled in curses.` [causes the 117]. A line seen at 0.38.0 (seed 8 e390): `As a cult was put down, at Kank-Grik of the Kriskruzz Horde, Drib founded the Still Water, gathering knives for hire.`

### 1.2 The record year (critic F1, FA-03 25 item 3; amends FA-03 4.1)

For each guild kind s, once per world:

```
Y_to(s)   = max(Y_open(s), Y_late(s) - record_margin_years)
Y_from(s) = max(Y_open(s), Y_to(s) - (Y_late(s) - Y_open(s)) * record_span_permille div 1000)
Y_rec(s)  = Y_from(s) + D(hist.guilds.record_year; s, 0, 0 at year Y_open(s)) mod (Y_to(s) - Y_from(s) + 1)
```

Y_open, Y_late as FA-03 4.1 (Y_late is the window's **close**, Paul's Q-FA-03-7: 65% to 80% of history). The width is clamped at 0, so the modulus is at least 1; the multiplication comes before the division (`checked_mul`). The draw is a pure function of the seed, s, E and the data; it is computed once in `prepare` (`GuildsSubsystem::record_years`, member `record_year_`) and identically on resume, which replays history from the start. FA-03 4.1's test becomes:

```
skip unless Y >= Y_open(s)
F = the first candidate (as now)
if Y < Y_rec(s):    as FA-03's "Y < Y_late(s)" branch (draw 143)
else:               as FA-03's late branch (certain: F, else a founder of record by 1.1)
```

With `record_span_permille` 0 and `record_margin_years` 0, Y_rec = Y_late and the rule is FA-03's. At the shipped values (3.1: span 150, margin 30), the shipped windows (open 200 per mille for every kind; close company 650, college 800, war band 700, coven 775, thieves 750, assassins 800) and E = 6000, the record years fall in: company 3465 to 3870, college 4230 to 4770, war band 3720 to 4170, coven 4103 to 4620, thieves 3975 to 4470, assassins 4230 to 4770. A founding never waits past the close for want of a year; it can wait only for Q4's budget or an empty C (FA-03 4.1, 4.3), and 4.4 still guarantees it by E - 1. Measured: no 132 after Y_late(s) in 200 default worlds (RB2, 8.1).

### 1.3 Driven out: towns and return (critic F4; amends FA-03 7 and 5)

**Towns.** A `guild_driven_out` (134) gains the role **3 `settlement`** (settlement, 1 to unbounded; the catalogue writes 0 as the unbounded maximum, P3-04): one participant per chapter row it closes, ascending settlement id (the rows FA-03 7 already closes), appended after roles 1 and 2. `chapters` = their count. `event.region` and `event.settlement` stay 0.

**Pending returns.** At each 134 the subsystem records `pending_[(g, c)] = the 134's id` (a `std::map`). An entry is dropped, with no event and no draw, at the first T4 or Q4 step in which, with Y >= B(g, c): c is not live; or c is reached by g (a chapter came by conquest, spread or a house move); or K'(g) != 0 and side(c) != K'(g). These conditions are judged in the returns pass, after the step's house moves, so a house move that opens a chapter in c drops the entry (R-T4). An entry is never dropped while Y < B (I9).

**Returns** (T4, Q4, after 6; each entry ascending (g, c) over a copy of `pending_`, skipped while Y < B(g, c) **or while the 134's year is not before Y**):

```
T = c's standing visible settlements named by the 134; t = the most populous of T
    else cap(c) when standing and visible; else the most populous standing visible settlement of c
skip if none (wait)
p = return_permille; Q4: min(1000, p * L); skip if Q4 and quiet_events_left(c) = 0
if chance_pm(D(hist.guilds.return; g, c, 0), p):
    chapter_opened (133) at t: how 5, from none, link 0; causes: the 134
    open chapter(g, t) with it; drop the entry
```

The wait for a later year than the 134 is a lead ruling on I4: G10 asks for a 134 of an earlier year, and with `return_years` 0 a return could otherwise be drawn in the 134's own step. At the shipped and fixture values (`return_years` 300 and 50) it changes nothing.

One draw per entry and step, after the budget check. A realm reached by spread or word in the same step after its return draw failed loses its entry at the next step (the guild came back without a "returned" line; counted by the stat `guild_returns_by_other`, 4.5). A return is not a spread: it does not count against `spread_step_max`. The end sweep (FA-03 8) and invariant FA-03 15 item 2 are unchanged.

### 1.4 The drive rate per million (FA-03 25 item 6; amends FA-03 7 and 10.4)

`drive_permille` is replaced by **`drive_ppm`** (per million per guild, realm and step; Q4: min(1000000, p * L)):

```
p = min(1000000, drive_ppm * drive_motive_permille[m] div 1000)
if chance_ppm(D(hist.guilds.drive; g, c, 0), p): ...           // stream 150, key unchanged
```

`chance_ppm(u, p)` is `chance_scaled(u, p, 1000000)`. As built it is a local copy in `guilds.cpp` of the function in `peoples.cpp` and `monsters_deep.cpp`, with the same formula (audit A1, open, 12). Why per million: motive 0 (just), whose condition (a hidden guild and a just ruler) holds in many realm-years, gave a driving-out in about 90% of worlds at 1 per mille; bringing it into the 5% to 35% band needs about 0.03 per mille, a step a permille or per-ten-thousand unit cannot express. Shipped (calibrated, 8.2): `drive_ppm` 800, factors just 30, dark 2000, war 600 (p = 24, 1600 and 480 ppm).

### 1.5 The new house town (critic F5; amends FA-03 6)

In FA-03 6, after U (or a fallback set) is formed: let U' be its members that hold no open kind 8 site of **another** guild. Choose the most populous of U' when U' is not empty, else of the set as before; ties go to the lowest settlement id. U' is applied to U and then to each fallback set in turn, and "not empty" is judged after the standing-visible filter (R-T9). The houses of other guilds are those held in the subsystem at that moment: a guild that moved earlier in the same step counts at its new house (I8). L-G9's case and every other line of FA-03 6 stay. No draw.

### 1.6 Names (critic F7; amends FA-03 4.6 and 10.2)

1. **Every guild form holds `{emblem}`** (data check, 3.2), so a house name always shares the guild's emblem. `{place}` and `{founder}` stay allowed beside it. The culture field `guild_forms` follows the same check.
2. **Joiner.** FA-03 4.6's fallback "<attempt name> of <P's name>" (guild and house names) uses **" at "** in place of " of " when the attempt name already holds the word "of": a run between spaces with its non-letters dropped, compared lower-case on ASCII letters (so "of-the" and "of'the" read "ofthe" and do not count; "OF" counts; R-T2); else " of " as before. Example: `The Den of the Hollow Moon at Muuld Camp`. Code: `holds_of`, `with_of` in `guilds_names.cpp`.
3. The shipped lists are 20 emblems, 4 forms and 4 house forms per kind (3.2), so a moved house reaches the fallback only at its fifth house.
4. No shipped guild form uses the word "House"; "House" stays a house (seat) word only.

### 1.7 Founders of the martial guilds (Q-FA-03-8, decided; data)

| Option | `founders` | `founder_slain_min` | Effect |
| --- | --- | --- | --- |
| A (as at 0.37.0) | `["general"]` | 0 | fit 1 never occurs |
| **B (shipped)** | `["general", "hero"]` | 1 | a living hero, not corrupted, with at least one monster slain (ordered by most slain) is a candidate for the company and the war band; kinds are taken in data order |

**Option B ships** (Paul, 2026-12-06: "I would like heroes to found guilds as a way to better connect them into the story of the world"). r1 said that under B a hero would replace only founders of record and never a general. Measured, B also lowers the general-founded share, because a hero is often a candidate earlier in the window than a general and takes the guild first (calibration, seeds 0 to 49: general share 59.0% under B against 68.0% under A at the final record values). The lead first shipped A on the rule "keep B unless it breaks a held target"; Paul's decision replaced it with B, and GU1 is restated as **GU1'**: companies and war bands founded by a recorded general or hero, at least 65% pooled (8.1). Fit 1's clause stays `gathering the hunters of monsters`. Example (seed 0 at 1024, e61 of 2116): the hero Saerigle Wyrmbane founds the Sworn Swords of the Bronze Bell.

### 1.8 Audit A3 of FA-03

`GuildsSubsystem`'s test-seam constructor (FA-03 3.2) is fatal in `prepare` when given more than six definitions: `history: guilds: more than six guild definitions`. No world changes.

### 1.9 What stays

Every other rule of FA-03 sections 3 to 8 with L-G1 to L-G11. Streams 143 to 150 keep their keys and years.

## 2. Seams, code and determinism

### 2.1 Code

All rules in `guilds.cpp` (`occasion`, `foundings`, `found`, `record_years`, `driving_out`, `house_moves`, `returns`, `prepare`) and `guilds_names.cpp`; reader checks in `guild_checks.cpp`; data in `worldgen/src/data/kinds_guilds.cpp` and `kinds.cpp` (culture checks); catalogue in `event_catalogue.cpp`; report in `history_report.cpp` and `digest.cpp`. New members: `record_year_` (array of six int64), `pending_` (`std::map<std::pair<std::int64_t, std::int64_t>, std::int64_t>`). Both are rebuilt by the resume replay (P3-04 16.3) as every member is. The occasion search reads the event log through `StepContext` (read-only: kinds, years, participants); no new seam in another subsystem. `ConflictSubsystem`, `FiguresSubsystem`, `PantheonSubsystem` and `MonstersSubsystem` are unchanged. `GuildsStats::returns_dropped` (not stored) counts the drops because c was reached.

### 2.2 Streams (appended to `core/streams.hpp` after the 150th, in this order; 152 in all)

| # | Stream | Key (a, b, k) | Year | Drawn |
| --- | --- | --- | --- | --- |
| 151 | `hist.guilds.record_year` | (s, 0, 0) | Y_open(s) | once per guild kind per world, in `prepare` (1.2) |
| 152 | `hist.guilds.return` | (g, c, 0) | Y | once per pending entry per T4 or Q4 step with Y >= B and Y after the 134's year (1.3) |

### 2.3 Determinism notes (confirmed by the audit, `docs/reviews/fa-03a-guild-followups-audit.md`: pass)

- Each (stream, year, key) at most once: 151 is drawn with `history::draw` at year Y_open(s), the same hash composition as `StepContext::draw`, and cached; 152 runs only in T4 and Q4 (never in T6 of E - 1), one step per year there, one draw per entry. Stream 150's draw is unchanged in key; only the threshold scale differs.
- `chance_ppm`: p <= 1,000,000 * 4000 div 1000 before the cap; `checked_mul` on `drive_ppm * factor`, on p * L and on p * 2^32 inside `chance_ppm`. The return chance uses `over_step` (capped at 1000).
- The occasion search keeps the largest qualifying id; ties cannot occur. C_occ keeps C's ascending order, so the weighted draw's cumulative sums are as FA-03 4.3.
- Budget checks before draws, as FA-03 17. A dropped pending entry leaves no trace (every draw keyed).
- Y_rec arithmetic: (Y_late - Y_open) * `record_span_permille` < 12,000 * 1000.
- Containers: `pending_`, the occasion map of the record branch, the digest's first-move map and the data and reader sets are `std::map` or `std::set`; `returns` iterates a vector copy of `pending_` in ascending (g, c) and erases from the map.
- Name tests (1.6) are on ASCII letters of stored strings with the project's `lower`; no locale.
- Report changes (4) are text from stored rows, integers and ordered lists only; part of the cross-platform contract.

## 3. Data and catalogue

### 3.1 `history.guilds` (FA-03 10.4; `game/data/history/guilds.toml` and both fixture roots)

Removed: `drive_permille`. Added (in this order, after `return_years`; optional, absent loads the default):

| Field | Type | Shipped | Default | Rule |
| --- | --- | --- | --- | --- |
| `drive_ppm` | int(0, 1000000) | 800 | 0 | 1.4 |
| `record_span_permille` | int(0, 1000) | 150 | 0 | 1.2 |
| `record_margin_years` | int(0, 1000) | 30 | 0 | 1.2 |
| `occasion_years` | int(0, 1000) | 200 | 0 | 1.1 (0 off) |
| `return_permille` | int(0, 1000) | 100 | 0 | 1.3 (0 off) |

Changed: `drive_motive_permille` = { just = 30, dark = 2000, war = 600 } (was 0, 3000, 1000); `founder_slain_min` 1 (option B, 1.7). Unchanged: `return_years` 300 and every other field of FA-03 10.4.

A tuning that still holds `drive_permille` fails to load with the loader's generic unknown-key message (`unknown key "history.guilds.drive_permille"; expected one of ...`). r1 asked for `history.guilds: drive_permille is replaced by drive_ppm`, which would need a phantom field in the schema and so in the canonical encoding and content hash; the lead accepted the generic message (I1). The test requires a refusal naming `drive_permille`.

Fixture tunings (`worldgen/tests/data/guilds/`, written by `fa_03_guilds_reference.py fixtures` from game/data with FA-03 10.4's edits; I12): `guilds-small` `drive_ppm` 300000, `return_permille` 500, `return_years` 50, `occasion_years` 200, `record_span_permille` 500, `record_margin_years` 10; `guilds-forced` the same with `drive_ppm` 1000000, `return_permille` 1000; `zero` every new field 0. All three carry `founder_slain_min` 1 and the shipped factors.

### 3.2 Data kind `guild` (FA-03 10.2)

New optional field `occasions`: a list of 0 to 8 distinct class words of 1.1 (absent or empty: no occasion). New data checks (P3-01 form, exact messages):
- `guild_occasion`: `guild <key> occasion <word> is unknown`. A repeated word gets the same message (lead ruling on I2, following `guild_founder`); the reference's own text for it, `... is repeated` (R-T3), is not compared.
- `guild_form_emblem`: `guild <key> form "<form>" has no {emblem}` (each of `forms` and `house_forms`), and `culture <key> guild form "<form>" has no {emblem}` for `naming.guild_forms`.

Shipped (names are taste; the critic reads them):

| Key | founders | occasions |
| --- | --- | --- |
| `company` | `general`, `hero` | `war_end`, `fallen_city`, `monsters`, `trade` |
| `college` | `tower_caster` | `pestilence`, `trade`, `war_end`, `monsters` |
| `warband` | `general`, `hero` | `fallen_city`, `war_end`, `monsters`, `dark_reign` |
| `coven` | `tower_caster` | `cult_put_down`, `pestilence`, `dark_reign`, `fallen_city` |
| `thieves` | `exiled_claimant`, `exile`, `forsworn` (unchanged) | `trade`, `fallen_city`, `pestilence`, `throne_disputed` |
| `assassins` | `forsworn`, `butcher`, `deed_exile`, `exile` (unchanged) | `throne_disputed`, `dark_reign`, `war_end`, `cult_put_down` |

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

The windows (`open_permille`, `late_permille`) are FA-03's calibrated values, unchanged. The culture forms of FA-03 10.3 already hold `{emblem}` and stay. Both fixture roots (`worldgen/tests/data/geo/`, `geo-small/`) and the in-memory listings of `p3_01_history_data.hpp` copy the `guilds/` files, `history/guilds.toml` and `history/report.toml`.

### 3.3 Catalogue and templates

Catalogue (no kind added; a lead ruling on R-g7: a role appended to an existing kind is a catalogue change, no schema bump):

| Kind | Change |
| --- | --- |
| 132 `guild_founded` | values 5 `occasion` 0-8, 6 `band` 0-8 (appended) |
| 133 `chapter_opened` | `how` 0-5 (5 returned) |
| 134 `guild_driven_out` | role 3 `settlement` settlement 1-0 (unbounded) (appended) |

`schema.md` section 6: these rows, and a version note "0.38.0 (FA-03a): 132 values occasion and band, 133 how 5, 134 role settlement; no DDL, schema 18".

Templates (data, `history.report`; salience unchanged except 134, 4.2). A two-word choice renders word 1 for value 1 and word 2 otherwise (P3-04 8.4); longer choices are indexed by value from 0.

| Kind | v19 template |
| --- | --- |
| 132 | `{occasion?\|When the war was done, \|After a city fell, \|As plague and hunger walked the land, \|With monsters preying on the land, \|As a cult was put down, \|On the new roads of trade, \|Under a darkened reign, \|While the throne stood in dispute, }{telling?in\|at\|within} {settlement} of {civilization}{civilization:under}, {founder} founded {guild}{fit?\|, gathering the hunters of monsters\|, from among the students of its tower\|, in the bitterness of exile\|, far from home\|, an outlaw with blood on its hands\|, with the butchers of its wars\|, cast out by a dark ruler\|}{band?\|, gathering the veterans of its campaigns\|, gathering the reavers of its war-host\|, gathering sellswords and wardens of the roads\|, gathering scholars of the art\|, gathering raiders who would follow no chief\|, gathering those who dabbled in curses\|, gathering cutpurses and fences\|, gathering knives for hire}{renegade?, a renegade among its own people\|}.` |
| 133 | `{guild} {how?opened a further house in\|came to\|was heard of by word and came to\|followed the court and opened a house in\|had a house by the end of the age in\|returned to} {settlement} of {civilization}{@causes:trade_opened=the roads of trade,alliance_formed=the bonds of alliance,vassal_submitted=the bonds of fealty\| along \|}{how?\|\|\|\|\|, long after it was driven out}.` |
| 134 | `{motive?Under a just ruler\|Its ruler's heart darkened\|At war with the realm that founded it}, {civilization}{civilization:under} {telling?drove out\|banished\|closed the houses of} {guild} {telling?from\|from\|in} {settlement:all}.` |

132's `renegade` choice is two words, so its order is the 0.37.0 one: the clause first, the empty word second (r1 had them inverted, which would print the clause for every guild that is not renegade; I3, R-T13, lead ruling). A lower-case first letter is capitalised by the renderer (P5-03). 135 is unchanged. Examples:
- 132 fit 0 with o 1: `When the war was done, in Harlford of the Kingdom of Harl under Aldred II, Berec the Hammer founded the Company of the Grey Shield, gathering the veterans of its campaigns.`
- 132 fit 3, o 0: `In Esonn of ..., Thoithao the Exile founded the Night Market, in the bitterness of exile.`
- 133 how 5: `The Fellowship of the Copper Ring returned to Innglinn of the House of Vefal, long after it was driven out.`
- 134 (seed 3 e838): `Its ruler's heart darkened, the House of Vefal under Vorno the Dark banished the Fellowship of the Copper Ring from Gloafedell, Innglinn, Lece and Buzgrork Pit.`

## 4. Report v19 (amends FA-03 13.1, P3-07)

Header `# worldgen history v19` at both levels.

### 4.1 `[guilds]` header (critic F2, second read 3)

```
guilds: <n> (by a figure of the chronicle <f>, <o> of them exiles or outlaws; by a founder of record <r>[; renegade guilds <x>]); chapters at E <c> in <m> realms; opened <p> (by link <l>, by word <w>, at the end <z>, returned <t>); driven out <d>; houses moved <h>
```

o = 132 with `fit` 3 to 7; `; renegade guilds <x>` only when x > 0, where x counts the 132 with `renegade` 1, as FA-03's header did (I11). The per-guild line's `driven out of c<id> <name> <year>` becomes `driven out of c<id> <name> <year> (s<id> <name>[, ...])[, returned <year> s<id> <name>]`: the towns are the 134's `settlement` participants in their order, and the return is the first later 133 `how` 5 citing that 134. The value `renegade` of kind 132 keeps its meaning and its template clause.

### 4.2 Summary pins (critic F9, second read 4)

After FA-01a 4.1's pinned vassal events, the floor gains the **pinned guild events** P_G, walked in this order, each added while |P_G| < `SUMMARY_GUILD_PINNED` (12, `digest.hpp`):
1. every 132, ascending id (six; always fits);
2. every 134, ascending id;
3. every 133 with `how` 5, ascending id;
4. for each guild ascending, its first 135.

No units. The budget B is unchanged; the floor counts toward it (P5-02 12.9). Salience of 134 55 -> **65**. Milestones (P3-07 24.5 `own`): 133 `how` 5 for its `civilization` joins 132 and 134.

### 4.3 End-of-age chapters grouped (critic F3; amends FA-03 11.2's grouping at full)

At full only, every 133 with `how` 4 of one guild and one year forms **one line** whatever their realms, and whether or not they are adjacent in the listed chronicle (INT-4: the first build grouped only adjacent events, which H27-v19 showed wrong). The line stands at the first of them, and its items are in id order:

```
<guild> had houses by the end of the age in <s1> of <c1>, <s2> of <c2> and <s3> of <c3>.
```

Each item is the span from the settlement's link to the end of the civilization's link that follows it; the text before the first item has "had a house by" replaced by "had houses by" (I10). One event alone keeps the template's sentence. The line's event list is every grouped id. Because a grouped line stands at its first event, the full chronicle's ids are no longer in id order: a later event of another kind may be listed before an end chapter that is part of an earlier line. Tests (the P3-07 invariant in `history_report_checks.hpp`, the browser fixture check) compare the sorted ids, every event exactly once (lead ruling). At summary FA-03's grouping by town is unchanged. Other 133 lines are grouped as before.

### 4.4 `guilds:` realm lines (critic F7 item 4)

`  guilds: fa<id> <name> (<title, first letter lower-case>) <k>[, ...]`, e.g. `fa12 The Night Market (thieves' guild) 3`; the lower-casing is ASCII. The browser's `civilization_block` uses the same lines (tag, title and count segments).

### 4.5 `[stats]` (full; appended after `guild_events`, in this order, closing `[stats]`)

`guild_occasions` (`<o0>/.../<o8>`: 132 by `occasion`), `guild_returns` (133 `how` 5), `guild_returns_by_other`, `guilds_driven_by_motive` (`<m0>/<m1>/<m2>`), `guild_summary_pinned` (|P_G|). `chapters_by_how` gains a sixth field (`<h0>/.../<h5>`). Printed always, zero when the catalogue lacks the kinds.

`guild_returns_by_other` is computed from rows (I9, R-T8): for each 134 (g, c), search the later events in id order for the first opening of a chapter of g in a town of c: a 133 of g naming c whose `how` is not 5, or a 135 of g naming c with `opened` 1, counts the 134; a 133 `how` 5 citing the 134 ends the search without counting. A reach by conquest opens no row and is not counted.

### 4.6 Length

Default summary median at most **770** lines on each sample (FA-03: 704.5, 706.5). Measured: 699 and 699 (8.1).

## 5. Reader checks (amend FA-03 12.2; `guild_tables_problem`, one function used by both readers, so the first error is the same)

| # | Check | Reason text |
| --- | --- | --- |
| G10 (amended) | as FA-03, and `how` 5: `from` absent, `link` 0, exactly one cause, a 134 of an earlier year naming the same `guild` and, as `civilization`, the 133's civilization; no other 133 `how` 5 cites that 134 | `chapter_opened e<id> and its row disagree` (unchanged) |
| G11 (amended) | as FA-03, and its `settlement` participants are exactly the settlements of the rows it closes, ascending, as many as `chapters` | `guild_driven_out e<id> and its rows disagree` (unchanged) |
| G13 (new) | every 132: a cause **qualifies** when it is of a class kind (1.1), names the 132's `civilization` in that class's role and is of a year not after the 132's. With `occasion` o != 0, exactly one qualifying cause is of class o; with o = 0, no cause qualifies. `band` equals 1.1's function of `fit`, `guild_kind` and that kind's `guild_kind.side` | `guild_founded e<id> occasion <o> band <b> and its causes disagree` |

G13 runs after the G9 to G12 loop, in event id order. Only qualifying causes count, for o = 0 and for o != 0 (INT-1, R-T1): a founder's deed of a class kind naming another realm (H27-v19's claimant: a `succession_disputed` of c2, guild founded in c3) is allowed beside o = 0. r1's literal "no cause of any class kind" refused it; the first C++ build followed r1 and was corrected. Value ranges (`occasion`, `band` 0 to 8, `how` 0 to 5) and role counts are checked first by the generic checks; so a 134 stripped of every town fails the generic role count (1 to unbounded) before G11, and G11's own message is reached by dropping one of two towns (INT-2). If no `guild_kind` row matched, `side` would stay -1 and the band test would name the band (audit A5); earlier G checks already require the row. `occasion_years`, `return_years` and the record year are tuning, not in the file, and are replayed by the reference (6), not by the readers.

## 6. Invariants (every seed; property tests and `check-world --replay`)

FA-03 15 holds as amended, plus:

1. **Window**: every 132 not written by 4.4 has year <= Y_late(s) + (the gap to the next T4 or Q4 step); in default worlds no 132 has year > Y_late(s) (RB2). The gap is the replay's, not in the rows (R-T5).
2. **Record year**: a fit 8 founding happens at the first T4 or Q4 step with Y >= Y_rec(s) at which C is not empty and the budget allows, replayed with 151 and 144 (the replay; R-T5).
3. **Occasion**: every 132's occasion is occ(s, c, Y) (replayed); a fit 8 founding's realm is drawn from C_occ when C_occ was not empty.
4. **Towns**: every 134 names exactly the towns it closes (G11).
5. **Returns**: every 133 `how` 5 is at a year >= (its 134's year) + `return_years` and after its 134's year, in a realm not reached at the step's start (on rows: no chapter of g in force at the return in a settlement owned by c the year before; R-T7), at 1.3's t, replayed with 152; at most one per 134.
6. **Houses**: every 135's settlement satisfies 1.5 (replayed; on rows reported only when the destination holds another guild's open house, the move opened no chapter, and another chapter town of the guild standing at the end held none; R-T6).
7. **Summary**: the six 132 are in every summary set; |P_G| <= 12.
8. **Names**: every guild and house name holds its guild's emblem; no name holds the word "of" twice through the fallback.
9. **I0**: with the `zero` tuning the history equals the build without guilds, as FA-03 15 item 12.

The reduction to 0.37.0 (R-T15): with `drive_ppm` = 1000 * `drive_permille`, the four other new fields 0 and 1.5 and 1.6 item 2 switched off (`--neutral`), the reference's 0.38.0 replay of eleven 0.37.0 worlds gave 0 differences in every history table apart from what 0.38.0 always adds (132 `occasion` and `band`, 134 `settlement`, 134's salience 65).

## 7. Tests

### 7.1 Shards

New files with their own `SHARD` lines, not in `-guilds*`: `worldgen-tests-guilds-fa03a` (`history_guilds_fa03a_test.cpp`: golden vectors, data, templates, reader, report, 1.8); the property tests are two files, since shards select files (R-T11): `history_guilds_fa03a_property_test.cpp` (`-guilds-fa03a-property-a`: `guilds-small` seeds 0-9 and `guilds-forced` 0 at 512, the neutral case of 7.2 item 2, the resume) and `history_guilds_fa03a_property_b_test.cpp` (`-guilds-fa03a-property-b`: shipped seeds 0-9 at 512, threads, I0). Slow cases in the suite `guilds-fa03a-slow`, entry `-slow-guilds-fa03a` (shipped 0-19 at 1024, `civs4` 0-4). Adapter `worldgen/tests/history/fa_03a_api.hpp` (switch `UNMAPPED_FA03A_API`, seam `six_definitions_problem()`), checks `fa_03a_checks.hpp` (`fa03a_f`, `fa03a_check::violations`); FA-03's `fa_03_checks.hpp` takes 0.38.0 branches when the world's catalogue has the value `occasion` on 132 and checks 0.37.0 worlds as before.

### 7.2 Required tests

1. **Data**: the five tuning fields (bounds, absence, defaults), a refusal naming `drive_permille`, `occasions` (unknown word, duplicates: a refusal naming the key and the word), `guild_form_emblem` for a guild form, a house form and a culture form, exact messages; the shipped lists (20 emblems, 4 and 4 forms).
2. **Record year**: Y_rec at the edges (span 0 and margin 0 give Y_late; span 1000; margin larger than the window clamps to Y_open), computed once (a resumed world equals the generated one).
3. **Occasions**: each class found and refused by role; the window edges (year Y - `occasion_years` in, one year earlier out); largest id wins across classes; a class not listed in the guild's `occasions` ignored; C_occ empty and not empty for fit 8; the causes list for fits 0 to 7 and 8; `band` for each fit and side.
4. **Drive rate**: p for each motive at the shipped values, the cap, Q4 * L, u at the threshold.
5. **Returns**: the bar, the year after the 134, the drop conditions (not live, reached otherwise, side), t (a named town, the capital, the most populous), Q4 budget, one return per 134, no return in T6.
6. **House choice**: U' empty and not empty; L-G9's case unchanged.
7. **Names**: the " at " joiner (name with and without "of", R-T2's cases), the fifth house of one guild.
8. **Templates**: 132 at each `occasion`, each `band`, fits 1 to 7 and `renegade`; 133 at `how` 1 and 5; 134 at each `telling` with one and three towns.
9. **Reader**: G10, G11 and G13 on corrupt `guilds-forced` copies, exact messages, both readers the same first error.
10. **Report v19** on fixture **H28** (`worldgen/tests/data/history-report/h28-v19.toml`, `.expected.txt`, from `fa_03a_h28_fixture.py`, built from H26 with H27's machinery): occasions of classes 1, 5, 6, 7 and none, bands 0, 3, 4, 6 and 8, a driving-out of two towns, two returns and a driving-out without one, two houses moved to separate towns (1.5 steering the second), a grouped end sweep of three realms, more pins than 12, the stats; both levels. Six guilds give six bands, so bands 1, 2, 5 and 7 are covered by the vectors and the template's choice count only; H28 has no renegade guild, so the header's `; renegade guilds` part is checked as absent there and present by the reference's code path only (R-T12). H27 at v19 is the fixture `h27-v19` beside `h27-v18` (kept for the 0.37.0 references only); `hrtest::fixture_names()` lists `h27-v19` and `h28-v19`.
11. **Property** (seeds 0-9 at 512 with `guilds-small` and shipped; slow: seeds 0-19 at 1024 shipped, 0-4 `civs4`): invariants 6.1 to 6.9 and FA-03 15. RB2 is printed by the property tests, not judged (R-T5).
12. **Viewer** (viewer engineer, text only): K1 also checks that the 134's towns are links; the new check **K3** (`--expect-guild-return`): a 133 `how` 5 after a 134 of its guild and realm, the 134's towns are links that select them, both sentences are `render_event`'s, the returned town is on the guild's Factions row in its year and not the year before, and the guild's and the realm's events list it. Check worlds re-picked from seeds 42 to 120 at 512: seed 119 is the main world (every earlier feature, a return for K3, and a library, so the separate library world seed 61 is gone and the main run adds `--expect-library <site id>` for M12); the depths and pantheon world stays seed 90; the vassal world is seed 59.

### 7.3 Reference and goldens

`fa_03_guilds_reference.py` holds the 0.38.0 rules behind `use_038()` (1.1 to 1.7, both new streams, `chance_ppm`, report v19's guild parts, `summary_pins`, `violations_038`), with the commands `golden-038`, `vectors-038`, `root-038`, `check-world [--version V] [--neutral [--with-house] [--with-join]]` and `selfcheck`; its `golden` replays each case with the input world's meta (INT-3: it first used seed 0 for Y_rec). Golden file `worldgen/tests/golden/fa-03a-guilds.txt`: 15 formula vectors, the streams line, the v19 templates' hashes and the salience (from `golden-038`). `fa-03-guilds.txt` keeps FA-03's formula vectors at 0.37.0 and has its fixture lines and world cases at the version run (R-T10). `p3_report_reference.py` v19 (`use_version("0.38.0")`, default), `p4_browser_reference.py` (`--version 0.38.0`: the 134's town segments, the grouped 133, the `guilds:` line), `p3_data_reference.py` (0.38.0 default; `strip_038`), `p4_markers_reference.py` (`--version 0.38.0`, no marker change), and `fa_03_serve.py --038` serves the older references at 0.38.0 (it writes 0 for an unbounded role's `max_count` and the 0.38.0 content hash).

As integrated (part 3, option B): `check-world --tuning shipped --replay` gives 0 differences and 0 problems on default seeds 0-9 at 512 and 0-9 at 1024; the 13 report inputs equal the C++ worlds table for table and the C++ report equals the reference's at both levels. r1 required 0 differences on seeds 0-39 at 1024, 0-19 at 512 and the fixture worlds; the wider set is validation's (12).

Re-recorded from their references on guild worlds, never from C++ output: `p3-01-data`, `p3-04-engine` and `p3-05-peoples` (only the catalogue lines `event_kind`, `event_kind_role` and `event_kind_value` move, since every world with a history carries the 0.38.0 catalogue; r1 expected them unchanged, which holds for every other table), `p3-06-conflict`, `p3-07-report`, `p4-01-timeline`, `p4-04-markers`, `p4-05-browser`, `p5-02-monsters`, `p5-03-relations`, `p5-04-alliances`, `p5-06-figures`, `p5-07-depths`, `p5-08-pantheon`, `p5-11-artifacts`, `p5-11a-followups`, `p5-11b-dark-deed`, `p5-12-renaming`, `fa-01-vassalage`, `fa-02-faiths`, `fa-03-guilds`, and the three fixture tunings. Unchanged: `core_vectors.txt`, `p3-02-names.txt`, `p3-03-chronology.txt`, `fa-01a-vassalage.txt`. From C++ by precedent: the no-data world hashes of `db_determinism_test.cpp` and `stages_pipeline_test.cpp`. The world hashes (`p0-worlds.txt`, `p1-worlds.txt`, `p3-worlds.txt`) are recorded by validation after the cross-preset compare. The `world-hashes.sh` case `fa-guilds-renegade-1024` (seed 6) stays if its world still holds a 134 and a 135; otherwise validation picks the lowest default seed at 1024 that holds a 134, a 135 and, if any seed does, a 133 `how` 5, and the case keeps its name.

Witnesses changed in older tests: P3-06 21.6's order check searches stress seed 16 beside the golden seeds; P5-02 6.2.3 `beasts_bold` on geo-seed-0-512 is 1; P3-07 24.11 item 8 (slow): seed-0-1024's c1 milestones hold the battle led e165 of 3223 and the hero's founding e61 of 2116, c2 its two declarations; FA-01's V3 reader case names the first overlapping row in key order computed from the world. Loosened: P5-02 18's `kinds_seen` of the monsters-small golden no longer holds `ymrach`.

## 8. Targets and calibration

### 8.1 Targets (1024 defaults; A = seeds 0-99, B = 100-199; measured at 0.38.0 with option B, `docs/reviews/fa-03a-calibration.md`, "Option B as shipped")

Held:

| Target | Bound | A | B | Pooled | Result |
| --- | --- | --- | --- | --- | --- |
| GU0 six guilds, capital rule | hard, every world and variant | holds | holds | | pass (see `guild_capitals_held`, 12) |
| GU1' companies and war bands by a recorded general or hero (restated from GU1, 1.7) | at least 65% pooled | 73.0% | 68.5% | 70.75% | pass |
| GU1 by a general alone | reported (was at least 60%) | 56.5% | 53.5% | 55.0% | reported |
| GU2 colleges and covens by a caster | at least 50% pooled | 51.0% | 54.5% | 52.8% | pass |
| GU6 chapters by the end sweep | at most 10% pooled | 2.7% | 2.6% | 2.7% | pass |
| GU7 guild events, median / max | median at most 120; max at most 400 (hard) | 98 / 186 | 91 / 172 | 96 / 186 | pass |
| GU11 summary lines, median | at most 770 each | 699 | 699 | | pass |
| Wars, median | 22 to 28 each | 25 | 24.5 | | pass |
| Standing settlements, median | at least 81 | 84 | 86 | | pass |
| T16 repeated battles per thousand | at most 2 pooled | 1.40 | 1.98 | 1.69 | pass |
| M4 living monster at the end / M4b lair on a former settlement (worlds) | as FA-03 16.1 | 98 / 85 | 97 / 76 | 195 / 161 | as at 0.37.0 |

Split of the 400 martial foundings, pooled: general 55.0%, hero 15.8%, founder of record 29.2%. Founders by fit 0 to 8 over all 1,200 foundings, pooled: 220, 63, 211, 110, 78, 3, 5, 0, 510. A hero founds a guild in 58 of 200 worlds; none of the 63 hero founders was dead, of an ended realm or forsworn at the founding year.

Reported, not judged here (FA-05): betrayals, the largest bloc, the rarity census.

New:

| Target | Definition | Bound | A | B | Pooled | Result |
| --- | --- | --- | --- | --- | --- | --- |
| RB1 | per guild kind, the most crowded 50-year bin of its fit 8 foundings | at most 25% pooled | 35.3% | 26.7% | 21.4% | pass (pooled; per-sample values rest on 7 to 20 foundings a kind) |
| RB2 | 132 with year > Y_late(s), not written by 4.4 | 0 in 200 worlds (hard) | 0 | 0 | 0 | pass |
| OC1 | fit 8 foundings citing an occasion | at least 50% pooled (restated from 70%) | 57.5% | 54.3% | 55.9% | pass |
| OC2 | all 132 citing an occasion | at least 50% pooled; reported by class | 54.3% | 50.3% | 52.3% | pass |
| OC3 | the most common pair (fit clause or band, occasion) among all 132 | at most 25% pooled | 9.2% | 9.0% | 9.1% | pass |
| DR1 | worlds with a 134 | 5% to 35% each sample | 16% | 29% | 22.5% | pass |
| DR2 | worlds with a 134 `motive` 0 | at least 2% pooled; at most 15% | 5% | 4% | 4.5% | pass |
| DR3 | 134 without a `settlement` participant | 0 (hard, G11) | 0 | 0 | 0 | pass |
| RT1 | 134 whose bar ends at least 100 years before E, returned by a 133 `how` 5 by E | at least 40% pooled | 92.3% | 75.0% | 82.8% (24 of 29) | pass |
| SU1 | worlds whose summary lacks a 132 | 0 (hard) | 0 | 0 | 0 | pass |
| SU2 | summaries holding at least one 134 when the world has one | 100% (hard) | 100% | 100% | 100% | pass |
| FN1 | founders by fit | under B fit 1 at least 1% of companies and war bands pooled; fit 8 of them lower than under A | | | fit 1 15.8%; fit 8 29.2% (A: 35.2%) | pass |
| HM1 | 135 in one year sharing their destination with another guild's 135 | reported | | | | see 12 |
| NM1 | guild names repeated across the 200 worlds, most frequent | reported | | | | see 12 |

OC1 was restated from 70% to 50% by the lead on the world critic's advice: reaching 70% would need an `occasion_years` window above 200, which would make more cited occasions stale (F1). OC2's occasions by class 0 to 8 were measured only at option A's values (pooled 614, 121, 33, 262, 68, 6, 68, 5, 23; class 0 is none); the class shares at option B are in the validation review if measured there.

### 8.2 Calibration (data only; done)

Four sweeps of 50 worlds (seeds 0-49) were used of the six allowed, then samples A and B; steps 2 and 5 were measured together, and steps 3 and 4 needed no change. Results: `record_span_permille` 300 and margin 50 left GU2 at 41% on 50 worlds; the narrowest values of the range, 150 and 30, were needed (48%). `occasion_years` 100 gave OC1 35.5%, 200 (the top of the range) 67.2% on seeds 0-49 and 55.9% pooled over 200 worlds. `drive_ppm` 1000 gave DR1 38% on sample B (above 35%); 800 gives 29%. `return_permille` 100 holds RT1. Option A against B (seeds 0-49, final record values): B gave fit 1 to 18% of martial guilds, fit 8 23%, general share 59.0%; A gave fit 1 0%, fit 8 32%, general share 68.0%. The lead first kept A; Paul chose B (1.7), measured once at A and B with no further tuning. Final values: 3.1.

## 9. Deferred and not in scope

| Item | Why | To |
| --- | --- | --- |
| Critic F2 of FA-03: outlaw founders (fits 5 to 7) in 4% of worlds; thieves by exiles | the census band 2% to 30% holds; fits 5 to 7 need corrupted heroes and butchers, which are rare by P5-11's rules; the header and the clauses of 1.1 close the reading part | FA-05 census |
| Critic F6 of FA-03: thieves and assassins in nearly every realm | decided by Paul (Q-FA-03a-2, 11): the capital rule stands for the hidden guilds | none |
| Critic F8 of FA-03: guilds as causes of later events | Q-FA-03-4: records only in this stage; the occasions of 1.1 tie guilds to the chronicle the other way | a later stage if Paul wishes |
| Critic F4 of FA-03 (part): a driving-out also citing the realm's latest event touching the guild | guilds write no event that another kind could cite; the towns and the return close the hook | with F8 |
| Critic F5 of FA-03 (part): grouping of same-day moves of two guilds | 1.5 separates their destinations, so the case is rare (HM1) | FA-05 critic |
| Critic F7 of FA-03 (part): a guild named after its founding town keeps that name after its house moves | a name is history; no rule | none |
| Critic F1 of FA-03 (part): a founder of record's short life | P5-06's life rules; see F3 of FA-03a (12) | FA-05 critic |
| The end sweep spread over the last 100 years | grouping closes the reading; GU6 is 2.7% | none |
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
| FA-03 | 11.1, 11.2 | 3.3, 4.3 |
| FA-03 | 12.2 | G10, G11 amended; G13 |
| FA-03 | 13.1 | 4.1 to 4.5 |
| FA-03 | 15 | 6 |
| P3-07 | 24.3, 24.5 | 4.2's floor and own roles |
| `schema.md` | 6 | 3.3 |

Readings for `proposals.md` ("Factions: FA-03a guild follow-ups"):
- **R-g1** A guild's founding names the latest event in its realm's last two centuries that fits the guild (a war's end, a fallen city, plague or famine, monsters, a cult put down, trade, a darkened reign, a disputed throne); a founder of record is raised where such an event is at hand.
- **R-g2** When no figure fits, the founder of record comes at a year drawn over the late part of the guild's window, never after its close (Q-FA-03-7 kept).
- **R-g3** A driving-out names its towns; when the bar ends, a guild may return to a town it was driven from, never in the year of its driving-out, and the line says so.
- **R-g4** The drive rate is per million, and a just ruler may drive out a hidden guild again.
- **R-g5** A moved house avoids a town that holds another guild's house.
- **R-g6** Every guild's name holds its emblem, and its houses share it.
- **R-g7** Adding a participant role to an existing event kind (134 `settlement`) is a catalogue change like a value, with no schema version change. **Confirmed by the lead.**
- **R-g8** Heroes who have slain a monster may found the company of arms and the war band (Paul, Q-FA-03-8, 2026-12-06).
- **R-g9** The loader's generic messages stand for a leftover `drive_permille` and for a repeated occasion word (lead).

## 11. Questions for Paul (decided)

- **Q-FA-03-8 (put again in r1 as Q-FA-03a-1). Heroes as founders of the company of arms and the war band.** Decided 2026-12-06: "I would like heroes to found guilds as a way to better connect them into the story of the world". Option B ships (1.7); GU1 restated as GU1' (8.1).
- **Q-FA-03a-2. Hidden guilds in every capital.** Decided 2026-12-06: the rule that every standing capital holds its side's guilds at the end stands for the thieves and the assassins too ("the capitals will be big enough that knowing the guild should be there is probably not enough for the player to easily find it"). No change.

## 12. Open after FA-03a

Audit advisories (`docs/reviews/fa-03a-guild-followups-audit.md`, verdict pass):
- **A1** `chance_ppm` is a local copy in `guilds.cpp` of `chance_scaled(u, p, 1000000)` in `peoples.cpp` and `monsters_deep.cpp`; move `chance_scaled`, `chance_pm` and `chance_ppm` into one shared history header.
- **A2** No cross-compiler hash case was known to hold a 134 and a 133 `how` 5, so streams 150 and 152 at the per-million scale were not shown identical across compilers; to be closed in validation by the re-pick of `fa-guilds-renegade-1024` (7.3) or by confirming that an existing case holds both (see the validation review).
- **A3** `occasion()` allocates a participant vector per candidate event for every realm in C at a fit 8 founding; check the kind before reading participants, cache per step if profiling shows a cost.
- **A4** `guild_returns_by_other` in `digest.cpp` indexes `events_[id - 1]`, which assumes dense ids (true for files the readers accept, unchecked at that site); O(n) per 134.
- **A5** G13's `side` stays -1 when no `guild_kind` row matches; unreachable in a valid file, affects only the error text of a corrupt one.

World critic's findings on 0.38.0 (`docs/reviews/fa-03a-guild-followups-world-critic.md`, verdict accept with notes; read on 16 worlds generated before option B shipped, so it saw no hero founder):
- **F1** The pestilence opener begins 26 of 51 cited foundings (12 of 16 covens); the dark-reign opener never fired; cited occasions up to 199 years old read stale ("When the war was done" for a war 165 years before). Suggestions: an "in the years after" wording for occasions older than about 100 years, more classes reaching the coven.
- **F2** The 15 uncited founders of record cite their realm's founding, 1,700 to 4,700 years earlier, and their lines have no lead clause.
- **F3** Every death of a founder of record cites the founding, and 28 of 45 die exactly 25 years after it.
- **F4** Returns arrive 304 to 321 years after the driving-out, within 21 years of the bar, and cite nothing that changed (no new ruler).
- **F5** A just ruler's driving-out has no visible aftermath.
- **F6** "was driven" for a plural guild name in 135's line (`The Sworn Swords of the Silver Spur was driven from Misos`).
- **F7** End-of-age chapter lines of several guilds in one town do not group (4.3 groups by guild and year); a town-and-year group would read better.
- **F8** 92 of 96 names distinct, with some repeats across worlds; town-tagged thieves' names say the town twice in a founding line; the seat word "House" beside realms called "House of ...".
- **F9** Covens, thieves and assassins crowd 4000 to 4750; company and war band are often founded in the same year.

Thin margins: RB1 is 35.3% on seeds 0-99 alone and 26.7% on seeds 100-199, passing only pooled (21.4% against 25%); T16 is 1.98 per thousand on seeds 100-199 (bound 2 pooled; 1.69 pooled).

`guild_capitals_held` reads 2023 of 2041 over 200 default worlds (A 1019 of 1025, B 1004 of 1016; every world short by at most a few, as before the final values). The shortfall is expected to be FA-03's exemptions (a realm that drove the guild out within `return_years`, a capital not standing and visible at E - 1); validation is to confirm what the stat counts, since GU0 is hard.

HM1 and NM1: not measured in calibration. The world critic counted, on 16 worlds before option B, one same-town pair among 28 house moves and 92 distinct names of 96 with four repeats inside the sample; the figures over 200 worlds are in the validation review.

Also open: the wider replay set of r1 7.3 (seeds 0-39 at 1024, 0-19 at 512 and the fixture worlds) and the world hashes are validation's; `p4_browser_reference.py check --quick` reports 637 failures on every fixture from H21 on (artifact links of type 10, stale since P5-11, not FA-03a's); the fixture scripts of H22 to H26 were not re-run (only their header lines changed), and `fa_03_h27_fixture.py` no longer renders its sentences at HEAD; T18's soft check on `civs4-seed-0-1024` warns at 1,107 summary lines against 1,100.

Viewer: the new headless check K3 (`--expect-guild-return`) and the towns of a 134 as links in K1, on the check worlds 119, 90 and 59 at 512 (7.2 item 12).

## Revision notes

- r1 (2026-12-06): first text, from the FA-03 critic's F1 to F9 and second read, FA-03 r3 sections 4 to 13 and 25, the validation's 10.3 and 10.4, FA-01a r2 as the model, and the code and data at 0.37.0 (`game/data/history/guilds.toml`, `game/data/guilds/`, `game/data/history/report.toml`, `chance_scaled`).
- r2 (2026-12-06): as built, from the implementation notes (I1 to I13), the tests notes (R-T1 to R-T15), the integration notes (parts 1 to 3), the calibration (final section, option B), the audit (A1 to A5) and the world critic (F1 to F9), with the lead's rulings and Paul's decisions of 2026-12-06. See "What changed from r1" at the head.
