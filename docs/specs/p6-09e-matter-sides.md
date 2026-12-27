# P6-09e Matter: sides and choice

Stage spec, **r3** (as built after round 1, with the rules of round 2). Generator **0.63.0** (P6-09b is 0.62.0), schema **38** (two tables changed, four new, section 15), world report format **v23**, history report format v24 unchanged. **No history byte changes and no derived table other than the matter tables changes** (section 21). **No stream and no draw** (185 streams stay).

**Changed in r3** (lead ruling L-E26: a second round before validation; the world critic's F1, F2, F5, F6, F10 and the dossier's wording). **No column, no table and no code of schema 38 as built changes; no tuning field and no `meta` key is added.** Rows of the matter tables move. Read only these:

| Section | Change |
| --- | --- |
| 0 | new words: R(p), RL(s), parted, cast out K(a), allied, co-lead |
| 3 | the order of work as built (I-1) and with round 2 |
| 4.3.1 | **new**: K6 gathers the wars with its foe; a priority for its stored events (F5) |
| 6.2 | the floor test counts actors of steps 1 to 8 |
| 7.2 | step 4 takes co-leads; **new** step 10 advocates |
| 8 | a voice of any role (L-E14); co-leads as targets; test 5 void for a parted pair; L-E7 |
| 9.2 | K3: the caster-out (F10); **new** 9.2.1 cast out, 9.2.2 merged sides (F2a) |
| 9.3 | the fallback's ending (L-E6) |
| 9.5 | routes; **new** 9.5.1 bars (F1) |
| 10.1 | wants of the uncommitted (a freed vassal, the caster-out, the holder, a realm that refused) |
| 10.2 | the loser of recover and possess (L-E13) |
| 10.3 | **new**: advocates (F2b) |
| 11.1.1 | **new**: a borrowed voice (F6); 12.1 its court |
| 12.2 | reason 6 as ruled (L-E15) |
| 14.1, 14.2 | calibrated bases (L-E20); the loader's message (L-E16); `sides_margin` 0 (L-E8) |
| 16 | GM3, GM9, GM10 as ruled (L-E6, L-E17, L-E18); GM9 gains the loser clause |
| 17, 18, 19 | `co_leads`; **new** 18.1 dossier wording |
| 20 | invariants 15 and 16 amended; **new** 23 to 28 |
| 23 | **new** 23.1 measured after round 1 (MS8 an accepted miss), 23.2 targets of round 2 (MS17 to MS22) |
| 24.1 | **new**: fixtures, witness seeds and the work split of round 2 |
| 26 to 29 | D-24 to D-31; Q-P6-09e-9; readings R3-1 to R3-9 and the engineer's readings now rule; what is left |

**r2 against r1** (Paul's decisions of 2026-12-27, Q-P6-09e-1 to 8, all as recommended; section 27):

- **Rumours** (Q-P6-09e-6): new table `matter_rumour`, the settlements where a matter and each of its sides can be heard of and what the talk points at (12.5); tuning field `rumours_per_side`; reader check GM10; target MS16.
- **The dark side** (Q-P6-09e-8): new want and outcome 12 `unleash`, new side rule 11, sub-rule DARK (9.1, 9.6): where a matter holds something contained or containable and history holds an evil god's cult or a realm of an evil people at enmity with the victims, that party is a side with opener, voice, service and rumour settlements; tuning field `dark_reach_cells`; reported row MS15.
- `endings_max` ≥ `sides_max` is now a load check of the tuning (14.2; r1 assumed it).
- Counts: 47 tuning fields, 72 `matter.*` keys, 88 tables, twelve matter tables, four new `hash --detail` lines.
- "Variety is good" beside the margin rule (6.2); the questions of 27 marked decided; Ollie in 29.

This spec **amends** `docs/specs/p6-09b-great-matter.md` (r3, as built). "09b 7.1" is section 7.1 of that spec; plain numbers are this spec's. Everything of P6-09b that this spec does not name stands as built. "L-B<n>" is a lead ruling in `docs/reviews/p6-09b-lead-rulings.md`; "F<n>" and "R<n>" are findings and recommendations of `docs/reviews/p6-09b-world-critic.md`; "A<n>" is an advisory of `docs/reviews/p6-09b-great-matter-audit.md`. Every threshold and base marked † is a starting value for the calibration of 23.

Read: design 5 (The great matter, Quest hooks, Rumours carry the hooks, Outlaws), 9 (Rulers and their realms: Audience, Rival realms; Quests that history sets up; Earned standing), 12 ("Great matters: one or several"); P6-09b r3; its critic, rulings, calibration and audit; P6-07 r3 (terms, hook templates); FA-01 (vassalage), FA-02 (faiths), FA-04 and FA-04a (orders); the event catalogue (`worldgen/src/history/event_catalogue.cpp`); `schema.md`.

## 0. Scope and words

In scope: the stage `matter` of P6-09b, amended. Two new kinds; two new score terms; a choice that prefers a matter with two sides; wider event sets; more actors; per actor a stance and a want; per matter its sides, each with a voice and what opens it; the dark side where history holds one; per matter two to four endings; a reason per key; links between matters; the settlements where each side is heard of; new `last_refuge` titles; reader, reports, viewer.

Out of scope, and never stored: quest steps, rewards, dialogue, who in an inn speaks a rumour and its words, how far talk travels beyond the stored settlements, how standing is earned or counted (runtime, design 9), any text but the title. Any change to a table other than the matter tables. Outlaw camps (P6-09c), organic edges (P6-08e).

- Every term of 09b 0 and of P6-07 2 applies (E, live, alive, living, not ended, stands, open, in force at E, ruler at E, seat place, loc(a), X(m), `div`, type codes 1 to 24).
- **Kn** is kind n of 09b 5; **K14**, **K15** are new (4).
- **Heart entity** of a matter: (9, site) for a heart of form 1, (4, settlement) for form 2, (5, region) for forms 3 and 4.
- **Prize group** G(m): the set {the subject (type, id), the heart entity}. Two objects are **equivalent** in m when they are equal or both are in G(m).
- **Side**: a party of a matter with a lead actor and a want (9). **Lead**: the actor a side is named for. **Voice**: the living figure who speaks for a lead (11). **Opener**: the entity whose standing, earned by service, opens a side to the player (11).
- **Master at E** of an order o, M(o): the figure named last, by event id, among the `founder` of o's `order_founded` (136) and the `figure` of every `order_master` (140) naming o as `order`, when that figure has `died` NULL and `status` 1; else 0.
- **S(o)**: the `b_id` of the `serves` row in force at E with `a_id` o (FA-04 2); 0 none.
- **wars(p, q)**: the number of `war_declared` (21) events naming both realms p and q, in either role.
- **dead(x)** of an event x: the sum of its values `dead`, `winner_dead` and `loser_dead`, each read as 0 when missing.
- **Aggrieved** vassal v of overlord o, the `vassal` row in force at E being r: a `vassal_rebelled` (125; `rebel` v, `overlord` o) or a `vassal_refused` (124; `vassal` v, `overlord` o) with id > r.`since_event`; or a `quest_hook` row of template `vassal_grievance` (19) whose giver or target is (3, v).
- **Evil**: a god g with `god.camp` = 2 (09b 0); a race r with `race.camp` = 2; a realm c whose `civilization.race` is an evil race. No other stored field is read for it (28 item 10).
- **Asleep**: a living monster whose `monster.status` is the code that `monster_block` prints as `asleep` (P6-09a 18; 28 item 11).
- **Dark side**: the side of rule 11 (9.6). **Rumour settlement**: a settlement of a `matter_rumour` row (12.5).
- (r3) **Realm of an entity**, R(p): a realm: itself; a figure: its `civ`; an order (faction kind 3): S(o) when ≠ 0, else its `civ`; any other entity: 0. A result that is not a live realm is read as 0.
- (r3) **Co-lead**: the lead of a side that 9.2.2 merged into an earlier side. **Leads of a side** s: its lead, then its co-leads in the order merged. **RL(s)**: the set of R(a) ≠ 0 over the leads a of s.
- (r3) **Parted**(p, q), two realms: let z be the event of the largest id among the `vassal_freed` (126) and `vassal_rebelled` (125) events that name the two, one as `vassal` or `rebel` and the other as `overlord`, in either assignment, over the whole event table. Parted holds when z exists; no `vassal` row in force at E joins the two; and no `alliance` row in force at E joins them with `since_event` > z. The **freed** realm of the pair is the `vassal` or `rebel` of z.
- (r3) **Cast out**, K(a) for an artifact a: the `civilization` k of the latest `artifact_cast_out` (119) naming a, x being that event, when k is live; k is not the holder of a's open holding; and no `artifact_taken` (112) with `taker` k and no `artifact_recovered` (115) with `civilization` k names a with an id > x. Else 0.
- (r3) **Allied**(a, b), two leads: test 1 (the vassal not aggrieved), test 2 or test 5 of section 8 holds for (a, b) or for (b, a); no `war` or `enmity` row in force at E joins R(a) and R(b); and R(a), R(b) are not parted.
- d²(p, q) is the squared distance of two cells in cells, int64. N(cell, u) is 09b 9.1's nearest standing town, u excluded.
- Event kinds and roles are named by key and found through the compiled catalogue; numbers in brackets are for the reader only.

## 1. Purpose

P6-09b gave every world a great matter and lesser matters. Its world critic read 200 worlds and found the record one-sided in a third of them (F1), wrongly chosen in most of the doubtful ones (F2), and silent on what any party wants. Paul decided (2026-12-27, Q-P6-09b-7 to 11, all as recommended; L-B20) that this stage fixes that before the phase close.

Paul's direction, which binds this spec:

- Quests that come from the great matter must not be shallow or conventional: one or two fetch steps in a line at most. "Maybe the initial quest giver needs to be convinced to tell the player about it by doing some work for them."
- The model is the main quest of Daggerfall: a detailed set of quest lines that interact and intersect.
- "Since we have different realms that are enemies that the players can align with there could be similar competing choices the player makes."
- On who speaks for a party: "It doesn't always have to be a single actor, I can imagine if it is in the realm's interest the ruler could represent that and it would unlock after service to that realm."
- No boring worlds: every stage states and measures a floor for its poorest world and reports that world by seed.
- On who first tells the player (2026-12-27): no stored informant, "maybe with some rumors to be heard in an inn or pub to point the player towards the right direction."
- On dark endings (2026-12-27): "the goal of an evil version of the great matter might be to unleash it, maybe given by an evil god cult or goblins."

The generator writes no quest. This stage stores what a later quest generator and the runtime need, each fact derived from stored history and proven by the reader:

1. **Who the sides are** (9): two to four parties per matter, each led by an actor.
2. **What each wants** (8, 10): a stance and a want per actor; an ending per want, with who gains, who loses and what is sealed or loosed.
3. **Who speaks and what opens the side** (11): the living ruler or master as voice; the realm or order whose standing opens it; a hint of the service it would value.
4. **Which lines cross** (12.4): links between the great matter and the lesser ones.
5. **Who would loose it** (9.6): where something is contained or could be, the evil god's cult or the realm of an evil people that would have it loosed, as a side the player can serve.
6. **Where it is heard of** (12.5): per matter and per side, the standing settlements where talk of it can be heard and what that talk points at.

And it corrects the choice (4 to 6) so that the matter chosen is the one a reader of the history would name.

## 2. Inputs

As 09b 2, and besides: `race_relation` (K6's sides), `race.camp` and `god.camp` (9.6), `monster.status` (9.6), the relations `hidden_in`, `war` and `enmity` in force at E, `matter` rows of the same run (links). New `StageContext` accessor `race_relations()` where it is missing. No layer, no seed.

## 3. Place in the pipeline and in the code

- The stage is still **`matter`**, the twentieth and last, after `hooks`. No stage is added: every new row is a function of the rows the stage already reads and of its own composition, and a second stage would need a second reader path over the same tables.
- Files: as 09b 3, with new `worldgen/src/derive/matter_sides.cpp` (7.2 steps 4 to 9, 8 to 11, 9.6), `matter_links.cpp` (12.4), `matter_rumours.cpp` (12.5); `matter_kinds.cpp` gains K14, K15 and 4.3; `matter_checks.cpp` gains 16.
- Order of work: candidates of kinds 1 to 11, 14, 15 in number order; scores (5); the choice (6); for each chosen matter in rank order: actors steps 1 to 7 (7.2), places (09b 9 and 12.1), events, keys (rank 1; 12.2), actors steps 8 and 9, stances (8), sides (9; the dark lead of 9.6 is found before the lines of 9.2), wants and endings (10), voices and openers (11), hooks (12.3), rumours (12.5), title (13); then links (12.4); sort and write; meta.
- A candidate walked by 6 is composed to the end of step 11 before the tests of 6 are applied.
- **Order as built, with round 2 (r3; reading I-1 is the rule).** The sides are a function of the candidate and of history, not of the actor rows, and are built first. Per matter: (a) sides: the dark lead (9.6), the lines of 9.2 with 9.2.1, the dark side, the merge of 9.2.2, the fallback of 9.3 (its approach town computed directly as N(heart cell, the heart's settlement)); (b) endings (10.2), which read the sides only; (c) voices and openers (11.1, 11.1.1); (d) actors steps 1 to 7; (e) places with the courts, events (09b 10.1; 4.3.1 for K6), keys (rank 1), actors step 8; (f) stances (8), then the side of each actor (9.5, 9.5.1), then wants (10.1); (g) actors step 9 (voices), then step 10 (advocates, 10.3); (h) the `ending` of each actor; (i) services, hooks, rumours, title. After a widening (09b 7.1 step 4) steps (f) to (h) are run again; keys, hooks, services and rumours are not (I-8).

## 4. Kinds

Fifteen kinds: K1 to K11 regular, K12 and K13 floor kinds (numbers unchanged), **K14 and K15 regular**. `MATTER_KIND_COUNT` 15. The total order of 09b 6 is unchanged (kind number ascending as the second key).

### 4.1 K14 `realm_besieged` (a realm being ground down now; F2, R4)

Source: live realms c. Y₀ = E − `besieged_window_years`.

- **Loss events** of c: events x with year ≥ Y₀ that are a `sacked` (25) or `settlement_captured` (26) with `defender` c; a `settlement_overrun` (49), `settlement_fled` (56) or `hold_lost` (96) with `civilization` c; or a `settlements_ceded` (40) with `from` c.
- U = the settlements named by them (x.`settlement`; for a 40 each `settlement` participant) that at E do not stand or have `owner_civ` ≠ c.
- sec = the sum of the value `settlements` of the `civ_seceded` (15) events with `from` c and year ≥ Y₀. (A secession stores a count, not the settlements, 28.)
- lost = |U| + sec. held = the standing settlements with `owner_civ` c.

Eligible: held ≥ 1; lost ≥ `besieged_min_lost`; 1000 × lost ≥ `besieged_permille` × (lost + held). State 1 when a `war` row in force at E joins c and a live realm, else 3. Subject (3, c). Heart: the seat place of c. Defining event: the loss event or counted 15 of the largest id. X: the loss events, the counted 15s, every `war_declared` with year ≥ Y₀ naming c, and every event with year ≥ Y₀ naming both c and k as type-3 participants. Core: heir c; threat k = the live realm ≠ c named as `attacker` (25, 26), `to` (40) or `civilization` (15) by the most of those events, then the smaller id; when no such realm, the living monster named by the most loss events, then the smaller id; people c.`race`. B = 60 × min(4, lost), plus 60 when the state is 1.

### 4.2 K15 `old_enmity` (many wars between two living realms; F2, R4)

Source: unordered pairs {p, q} of live realms with wars(p, q) ≥ 1, found by scanning the `war_declared` events in ascending id; W = those events. Eligible: |W| ≥ `enmity_min_wars`; and no K8 candidate that is eligible under the thresholds in use has this pair as its parties (the open war is then the matter, and 4.3 gives it the earlier wars). State 1 when a `war` row in force at E joins p and q, else 2 (the peace holds only while it is kept). Subject (20, the smallest id of W). Heart: form 3 at the `region` of the latest event of X with `region` ≠ 0; none: the seat place of the larger realm id. Defining event: the largest id of W. X: every event with id ≥ the subject that names both realms as type-3 participants. Core: party = the `attacker` of the defining event, then the other realm. B = 50 × min(6, |W|).

### 4.3 Wider event sets (R5, R10)

Each line adds events to the X of 09b 5; X stays a sorted set of distinct ids.

| Kind | Added to X |
| --- | --- |
| K1, K2, K5 | m.`born_event` when it is a `divine_monster` (103), and the causes of that event (`event_cause` rows with `event` = it): the god's grievance (seed 14) |
| K2 | every event with a participant (9, s) for s the lair L and the `site` named by the latest `deep_woken` (94) and by x; the `founding_event` of x.`settlement`; every `order_founded` (136) with `guarded` L |
| K8 | every event that names both realms as type-3 participants, whatever its id (the earlier wars of the pair, seed 123) |
| K9 | for each `vassal_rebelled` (125) of X with `overlord` o: every event with a larger id that names both its `rebel` and o as type-3 participants (the war that followed, seed 160) |
| K10 | the events of kinds `divine_bless`, `divine_curse`, `divine_mark` (100, 101, 104) with `actor` f.`god` and `civilization` equal to f.`civ` or to the warden; every `faith_changed` (130) naming f as `faction` or `former` |
| K11 | the causes of b; every event with a participant (6, b's first `figure`); every `famine` (11), `settlement_dwindled` (10), `settlement_abandoned` (16) and `settlement_abandoned_to` (31) with b.year ≤ year ≤ b.year + `blight_after_years` whose `settlement` u has d²(cell of u, cell of the mark k) ≤ k.`radius`² (what the blight took) |

`n_u` (09b 6) therefore counts the settlements a rebellion's war or a blight ruined, and they become scars.

### 4.3.1 K6 gathers its wars (r3; F5)

A last refuge stored three or four events where its history held a long war (seeds 60, 87). With C_r the realms of the race (09b 5 K6) and k the foe (the core threat); k none: nothing below applies.

- **W** = the events of kinds 21 to 30, 34, 36, 40, 71 and 85 (`war_declared`, `battle`, `battle_at_pass`, `siege`, `sacked`, `settlement_captured`, `peace`, `truce`, `region_ceded`, `civ_conquered`, `war_won`, `refuge_held`, `settlements_ceded`, `allied_battle`, `battle_led`) that name (3, k) and (3, c′) for some c′ in C_r as participants, whatever the year.
- **The score does not move.** Section 5 and 09b 6 read the X of 09b 5 K6 alone, so the calibrated spread of kinds (L-E20) stands. **Every other rule that reads X reads X ∪ W for a K6 matter**: the stored events, the `event` of an actor row, witnesses, scars, the stance tests, 9.5.1, 10.3, the bound items of 12.2 and the reasons.
- **Stored events** (replaces the salience walk of 09b 10.1 for K6 only). Origin, latest and defining event are held as 09b 10.1 has them, over X ∪ W. The others are taken in this order until `events_max` are held; an event already held is passed over:
  1. **The last war.** w = the `war_declared` of W of the largest id. Then its end: the event of W of kind 27, 28, 30 or 34 of the smallest id > w. Then its takings: the events of W of kind 25, 26 or 40 with id > w, by (dead(x) descending, id ascending), at most three. When fewer than two takings were taken: the events of W of kind 22, 23, 71 or 85 with id > w, by (dead(x) descending, id ascending), until takings and battles number three.
  2. **Earlier wars**, at most four events: for each other `war_declared` v of W in descending id: v, then the event of W of kind 27, 28, 30 or 34 of the smallest id > v that is below the next `war_declared` of W.
  3. **The rest** of X ∪ W by (`salience` descending, id ascending), as 09b 10.1.
- Roles of the stored rows and their ascending order are as 09b 10.1. No `war_declared` in W: steps 1 and 2 take nothing.

### 4.4 Other changes to kinds

- **K11 may be the great matter.** The last three sentences of 09b 5 K11 (L-B14) fall: with 4.3 a blight is walked like any candidate.
- **K8's title rule** (L-B18) is unchanged: it reads the age of the open war, not the age of the pair's first war.
- **Relaxed thresholds** (ladder step 2) gain: `besieged_min_lost` 2 and `besieged_permille` 334; `enmity_min_wars` 2.

## 5. Score

Two terms are added to S(m) of 09b 6, after the span term:

```
n_d  = sum of dead(x) over x in X
age  = E − (largest year in X)                                  (E when X is empty)

     + min(deaths_cap, n_d div deaths_div)
     + recent_cap × max(0, recent_window_years − age) div recent_window_years
```

All int64. `n_d` is a sum of stored values, each below 2³¹, over at most 2 × 10⁶ events: below 2⁵². The products are bounded by the ranges of 14.2 (A4 restated in 22). "Won on base alone" (GM4) now means every term but the base together below 100.

## 6. The choice

### 6.1 Two-sided

A matter is **two-sided** when, composed, it has two sides s < t that are **opposed** (9.4) and each has an opener (`open_type` ≠ 0, 11).

### 6.2 Regular choice (amends 09b 7.1 step 3)

Let P be the candidates of the eligible set that pass the floor test of 09b 7.2, in the total order, and p₀ the first of P.

1. p₀ is two-sided: take p₀. `matter.side_pass` 0.
2. Else, the first p of P after p₀ that is two-sided and has S(p) ≥ S(p₀) − `sides_margin`: take p. `matter.side_pass` 1.
3. Else take p₀.

Why a margin and not a strict preference (Q-P6-09e-1, decided): a strict rule would put a small feud above a dragon that emptied a realm, and would make every world's matter a quarrel of two realms. Paul: "variety is good." The margin keeps the one-sided kinds among the great matters; MS5 measures the spread of kinds and MS1 the one-sided remainder.

P empty with a non-empty eligible set: 09b 7.1 step 4 (widening) as built. **The floor test is unchanged and is applied first** (L-B3): the sides test never widens a matter, never sends a world to the ladder and never takes a candidate that fails the floor. `matter.margin` is as 09b 14.3, measured against the candidate that follows the matter taken in the total order.

The floor test counts **the actors of steps 1 to 8 of 7.2**: not the voices of step 9 (a realm and its own ruler are not two actors) and not the advocates of step 10 (r3: an advocate never lifts a thin candidate over the floor). Places and events are counted as stored. `matter.margin` is measured against the candidate that follows the matter taken in the total order of the step's list, as 0.62.0 did (I-18).

**Sides are counted as stored** (r3): 6.1 reads the sides after the merge of 9.2.2. The merge never makes a two-sided matter one-sided (9.2.2), so every candidate that was two-sided before round 2 with the same leads still is.

### 6.3 The ladder (amends 09b 7.2)

- Steps 1 and 2 apply 6.2 to the step's candidates (P = those that pass the floor test, in the step's order).
- **Step 2 order** (R6, second half): candidates whose X holds events of at least two distinct years come first; within each group the total order. A war whose every event is of one year (seed 123) is taken only when no relaxed candidate has a past.
- Steps 3 and 4 and the widening are unchanged.

### 6.4 Lesser matters

09b 7.3 is unchanged. A lesser matter is composed as 7 to 11 (sides, endings and voices included) but for keys. **A full lesser matter** is one that stores at least three events; only full ones count toward the targets (R10; 23).

## 7. Actors

### 7.1 Roles

Roles 1 to 9 as 09b 8.1. New:

| `role` | Word | Who |
| --- | --- | --- |
| 10 | voice | the living ruler or master who speaks for a side's lead (11.1) |
| 11 | holder | the realm that holds the heart now |
| 12 | keeper | a realm that holds a key |
| 13 | host | a realm sheltering an exiled order of the matter |
| 14 | order | an order named in the matter's events |

Role 9 `party` is also the role of a side's lead that no earlier step made an actor. Actor types stay 1, 2, 3, 6, 7, 8.

### 7.2 Composition (replaces 09b 8.2)

In this order; an entity already present is not added again and uses no cap:

1. **Core**, 2. **Wardens**, 3. **Patrons**: as 09b 8.2 steps 1 to 3.
4. **Side leads**: each lead that the rules of 9 name (the dark lead of 9.6 included) and that is not yet an actor, in side order, each side's co-leads (9.2.2) after its lead; role 9.
5. **Orders** (R2): the factions of kind 3, not ended, named as a type-7 participant of an event of X, by the number of such events descending, then id; at most `orders_max`; role 14.
6. **Hosts** (R2): for each actor that is an order o with S(o) ≠ 0 and S(o) ≠ o.`civ`, in actor order: the realm S(o) when live; role 13.
7. **Holder** (R2): the live realm that is the `owner_civ` of the heart's settlement when that settlement stands; else the realm of the `region_control` row of the heart's region with `to_year` NULL, when live; role 11. Then **Witnesses** as 09b 8.2 step 4.
8. **Keepers** (R2; rank 1, after the keys of 12.2): each non-zero `holder_civ` of a key, live, in key order; at most `keepers_max`; role 12. Keepers do not feed back into the bound items of the keys (as L-B6 for the widening).
9. **Voices**: 11.1 and 11.1.1, in side order; role 10.
10. **Advocates** (r3; 10.3): each advocate that is not yet an actor, in ending order; role 5 (`witness`). At most one per ending, so at most `endings_max` rows; no cap of an earlier step is used.

`event` of a row is as 09b 8.2; for a voice it is its side lead's `event`.

Readings of the build that are now the rule: an alternative of an "else" chain that gives no usable lead (none, not live, ended, dead, already a lead) is passed over, in 9.1 and 9.2 alike (I-2, T-6); the holder of step 7 falls through to the region's controller when the heart's settlement gives no live realm (I-6, T-9).

Rules of P6-09b that name roles read the new ones so: strongholds (09b 9.1) and the great-dungeon ties 4 and 5 (09b 11) are unchanged; the hook tie 2 (09b 12) holds for roles 1 to 4 and 9 to 14 (F11: hooks that named no actor); the core set of 09b 7.3 is unchanged.

## 8. Stances

Every actor row stores a `stance` and the entity it points at (`toward_type`, `toward`). 0, 0, 0 when no test holds.

| `stance` | Word | | `stance` | Word |
| --- | --- | --- | --- | --- |
| 1 | ally of | | 6 | holding |
| 2 | enemy of | | 7 | hunting |
| 3 | vassal of | | 8 | victim of |
| 4 | refused | | 9 | speaks for |
| 5 | sheltering | | 10 | patron of |

**By type of actor.** A voice: 9, toward its lead: this holds for every actor that is the stored `voice` of a side and is not that side's lead, whatever its role and whichever step added it (L-E14; one figure voices one side only; a figure that leads a side is its own voice and keeps the stance of its tests). A co-lead (r3): the first of tests 1, 2 and 5 that holds toward its side's lead, else 1, toward that lead; no other target is tried. A god: 10, toward the first of (the subject monster it loosed by a 103; the subject artifact whose `god` it is; the first faction actor whose `god` it is); none: 0. A race, a dead figure, an ended realm: 0. A monster or an alive figure that is the holder of the open holding of an artifact that is the subject or a key: 6, toward (10, that artifact). Every other actor p (a live realm, a faction not ended, an alive figure) is tested against the **targets** q in this order: the leads of each side in side order (a side's lead, then its co-leads, r3), then the actors of role 1 in actor order; p itself is never a target. The tests are tried in the order of the table, and within a test the targets in their order; the first hit gives the stance and q.

| # | Stance | p | q | Holds when |
| --- | --- | --- | --- | --- |
| 1 | 3 vassal of | realm | realm | a `vassal` row in force at E with `a_id` p, `b_id` q |
| 2 | 5 sheltering | realm | order | S(q) = p and p ≠ q.`civ` |
| | | realm | figure | the latest `exiled` (82) naming q as `figure` has `host` p, and q.`status` is 2 |
| 3 | 4 refused | realm | realm | an event of X of kind `ally_refused` (69) or `ally_withdrew` (70) with `ally` p and `partner` q |
| 4 | 2 enemy of | realm | realm | a `war` row in force at E joining p and q (either order); else an `enmity` row in force |
| | | order | realm | q is the `taker` of the latest `order_seat_lost` (138) naming p |
| 5 | 1 ally of | realm | realm | an `alliance` row in force joining them; else an event of X of kind 68 or 97 (`ally` p, `partner` q), 128 (`overlord` p, `vassal` q), or 71 or 85 naming p as `winner_ally` with q `winner`, or p as `loser_ally` with q `loser` |
| | | order | realm | S(p) = q |
| | | realm | order | S(q) = p and p = q.`civ` |
| 6 | 7 hunting | realm | monster | an event of kind `monster_driven_off` (51) or `hero_rose` (87) naming q with `civilization` p; or an `order_founded` (136) with `civilization` p and `monster` q whose order is not ended |
| | | order | monster | its 136 names q as `monster` |
| 7 | 8 victim of | realm | monster | an event of kind 48, 49, 56 or 96 naming q with `civilization` p |
| | | realm | realm | an event of X of kind 25 or 26 with `attacker` q and `defender` p |
| | | faction | realm | a `cult_suppressed` (108) or `cult_uncovered` (131) naming p with `civilization` q |
| 8 | 6 holding | realm | — | p is the holder of 7.2 step 7: toward the heart entity; else p is the `holder_civ` of a key: toward the first such key (`type`, `ref`); else p is the holder of the subject artifact's open holding of state 1: toward (10, a) |
| | | order | — | a `sworn` row in force with `a_id` p names the subject, the heart's site, the heart's settlement or a key artifact: toward that entity |

A vassal that also refused its overlord's call (124) is stored as a vassal; it is aggrieved (0), and 9.5 sends it to the other side. `toward` always resolves to the subject, an actor, a key or the heart entity of the same matter (GM9).

Amendments (r3 and rulings):

- **Test 5 and a parted pair (F1).** The event clause of test 5 (kinds 68, 97, 128, 71, 85) does not hold for a pair of realms that is parted (0): an overlord that once defended a vassal which later broke free is not its ally, nor the reverse. The clause of the `alliance` row in force is unchanged; parted already yields to a newer alliance.
- **Test 8, an order sworn to a settlement (L-E7).** When the `sworn` row names the heart's settlement and that settlement is no actor, key or subject, `toward` is the heart entity.
- **A lead that is "ally of" the lead it opposes (L-E9)** is stored as the record has it; the dossier marks it (18.1).
- In 9.5 "the side of q" is read as computed so far: leads and co-leads first, then the actors in order (I-7).

The role `witness` is kept as a role and split by the stance: a witness with stance 0 is a realm the events name and nothing more. Their share is measured (MS4).

## 9. Sides

### 9.1 Sub-rules

Each gives one live realm (or a faction), or none. Z is the set of entities excluded: every lead already taken and, where stated, others.

- **FAITHFUL(g)**: the faction of kind 1 with `god` g, not ended, minimising (`status` 1 before 2, id). None: the god g itself (a lead with no opener).
- **CLAIM(R)** for a region R: the first live realm not in Z of: (i) the realm of the `region_control` row of R with `to_year` NULL; (ii) the `claimant` of the latest `claim` (20) or `claim_settlements` (39) with `region` R; (iii) the `owner_civ` of N(heart cell, 0), the standing town nearest the heart.
- **SHIELD(m)** for a monster m, V being the realms named as `civilization` by an event of kind 48, 49, 56 or 96 naming m: the live realm r not in V and not in Z that has a `war` or `enmity` row in force at E with a live realm of V, maximising the sum of wars(r, v) over v in V, then the smaller id. (A realm the monster never struck, at odds with those it did.)
- **SUCCESSOR(c)** for an ended realm c with conqueror k: the first of: the smallest order of K7's class (c); the live realm named as `civilization` of a `civ_seceded` (15) with `from` c, smallest id; the live realm of c.`race`, not k, owning the most standing settlements with `founder_civ` c, then the smaller id.
- **ENEMY(o)** for a realm o: the live realm e not in Z, not a vassal of o in force, with a `war` or `enmity` row in force with o, maximising wars(e, o), then the smaller id.
- **VICTIM(m)**: the live realm named as `civilization` by the most events of kind 48, 49, 56 or 96 naming m, then the smaller id.
- **DARK**: 9.6.

### 9.2 Sides by kind

Sides are built in the order of the table; a line whose lead is none, is not live (a realm), is ended (a faction), is dead (a figure) or is already a lead is skipped; at most `sides_max` sides. When the matter has a dark lead (9.6) it is found first, is in Z and counts as already a lead for every line below, and the lines build at most `sides_max` − 1 sides, so the dark side is never cut by the cap. `rule` is stored. A want is written `word (object)`; "heart" is the heart entity.

| Kind | Side: lead → want (object) [`rule`] |
| --- | --- |
| K1 | the heir → `recover` (heart) in state 3, `destroy` (8, m) in state 1 [1]. Then K1's second sides: in state 3 CLAIM(L.`region`) → `possess` (heart) [5]; SHIELD(m) → `keep` (8, m) [4] |
| K2 | the smallest order with a `sworn` row in force naming (9, L) or (4, x.`settlement`); else the live `ally` of the earliest `ally_aided_hold` (97) naming m; else the warden → `keep sealed` (8, m) [7]. The first `civilization` h of x, when x names a `site` or is a 99 (its delvings went with the seal) → `reopen` (heart) [2]; else K2's heir → `reopen` (heart) [2]. CLAIM(L.`region`) → `reopen` (heart) [5]. SHIELD(m) → `reopen` (heart) [4] |
| K3 | the bearer: the holder realm (state 1) or the bearing figure (state 2) → `keep` (10, a) [1]. a.`civ`, when it is not K(a) (9.2.1) → `recover` (10, a) [2]. K(a); else the smallest order with a `sworn` row in force naming (10, a) → `destroy` (10, a) for the realm, `keep sealed` (10, a) for the order [8]. When a.`god` is evil: FAITHFUL(a.`god`) → `possess` (10, a) [3] |
| K4 | a.`civ` → `recover` (10, a) [1]. When a.`occasion_event` is a `succession_disputed` (81): its `new_realm`, else its `claimant` figure when alive → `possess` (10, a) [5]. The `from` of the latest `artifact_taken` (112) naming a → `recover` (10, a) [5]. SHIELD(m) → `keep` (heart) [4] |
| K5 | the heir when o = 1, else VICTIM(m) → `recover` (heart) when o = 1, else `destroy` (8, m) [1]. The patron of 09b 5: FAITHFUL(that god) → `keep` (8, m) [3]. SHIELD(m) → `keep` (8, m) [4]. When o = 1: CLAIM(L.`region`) → `possess` (heart) [5] |
| K6 | c → `restore` (1, r) [1]. The foe k → `destroy` (1, r) when a `war` row in force joins k and c and the latest `race_relation` row of the two races has `band` 0, else `keep` (1, r) [2]. The live realm, not k, named as `civilization` by the most `people_expelled` (62) of X → `keep` (1, r) [8] |
| K7 | SUCCESSOR(c) → `restore` (3, c) [9]. k → `keep` (3, c) [2]. The holder of 7.2 step 7 → `keep` (heart) [6] |
| K8 | the two parties in core order. The one that is the realm of the open `region_control` row of the heart's region → `keep` (heart), the other → `possess` (heart); when neither holds it, both → `possess` (heart) [1, 2] |
| K9 | the first vassal of V (by `since`, id) that is aggrieved, else the first of V → `throw off` (3, o) [1]. o → `keep` (3, o) [2]. ENEMY(o) → `destroy` (3, o) [8] |
| K10 | f → `keep hidden` (7, f) when f.`god` is evil, else `restore` (7, f) [1]. The warden → `expose` (7, f) when the god is evil, else `destroy` (7, f) [2]. The holder of 7.2 step 7 when it is not the warden → `expose` or `destroy` likewise [6] |
| K11 | the heir → `restore` (heart) [1]. b's first `figure` when alive → `keep` (heart) [2]; when dead: that figure's `civ` when it has a `war` or `enmity` row in force with the heir → `keep` (heart) [2]. CLAIM(k.`region`) → `possess` (heart) [5] |
| K12 | s.`founder_civ` → `recover` (heart) [1]. CLAIM(s.`region`) → `possess` (heart) [5] |
| K13 | c ended: SUCCESSOR(c) → `restore` (3, c) [9]; the first type-3 participant of c.`ending_event` other than c → `keep` (3, c) [2]; the holder of 7.2 step 7 → `keep` (heart) [6]. c live: c → `keep` (3, c) [1]; ENEMY(c) → `possess` (3, c) [8] |
| K14 | c → `restore` (3, c) [1]. k when a realm → `possess` (3, c) [2]. Each live `civilization` of a counted 15, ascending id → `keep` (3, c) [8]. k a monster: SHIELD(k) → `keep` (3, c) [4] |
| K15 | as K8 |

Readings of the build that are now the rule: "the smallest order of K7's class (c)" is the smallest faction of kind 3, not ended, with `civ` c, and SUCCESSOR passes over an alternative that gives no usable lead (I-2, I-3); K5's "o = 1" is the candidate's state 3, and with o = 1 and no live heir the first line is skipped, VICTIM not being tried (I-4).

### 9.2.1 The realm that cast a relic out (r3; F10)

A realm that "saw the evil" in a relic and cast it out does not want it back (seed 70). With k = K(a) (0):

- K3's `recover` line is not built for a.`civ` when a.`civ` = k. It has no "else": no other realm takes the line.
- K3's third line names k (r2 named the realm of the latest 119 whatever happened after): k leads `destroy` (10, a), `rule` 8. When k = 0 the line passes to the sworn order as before.
- So where the caster-out was the lead of "recover" at round 1, **that side is not stored; the same realm leads a side that wants the relic destroyed**. A `recover` ending is stored only when another side wants it (K3 has no `recover` extra).
- A realm k that is an actor and not a lead is kept off every side that would have the relic held or loosed (bar B4, 9.5.1) and wants it destroyed (10.1).
- K4's lines are not changed (its subjects are regalia); bar B4 and 10.1 apply to it as to any matter. The calibration reports whether any K4 subject has a 119.

### 9.2.2 Merged sides (r3; F2a)

Allies that want the same thing are one side, not two with duplicate endings (seeds 183, 21). After the lines of 9.2 and the dark side of 9.6, and before 9.3:

For t = 2, 3, … in `seq` order, find the smallest s < t, s not itself merged away, such that

1. neither s nor t has `rule` 11 (the dark side is never merged, so invariant 21 stands);
2. their wants are the same code and their objects are **equal**: the same `want_type` and the same `want_ref`. Equivalent objects (0) do not suffice;
3. lead(t) and lead(s) are allied (0), and when the want is `recover` or `possess` the holder H(object) of 10.2 is neither lead(t) nor (3, R(lead(t))): a co-lead is never the loser of its own side's ending;
4. **the guard**: the matter, with the sides merged so far, is not two-sided (6.1), or it is still two-sided with t removed.

When such an s exists, t is **merged into** s: the row of t is not stored; its lead becomes a co-lead of s; s keeps its lead, `rule`, want and object. After the pass the kept sides are numbered from 1 in their order.

- **Rival claimants stay two sides**: leads with the same want that are not allied fail test 3. K8's and K15's two parties are merged only if allied at E and only when the guard allows, which it cannot when they are the only two sides.
- **The guard is why MS1 holds**: a merge never takes a matter's two-sidedness away. A pair kept apart by the guard alone is reported by seed (MS18).
- The merge is not applied while the lines are built: `sides_max` counts the sides before the merge, and a slot freed by a merge is not refilled.
- A co-lead is an actor of the merged side (7.2 step 4), a target of the stance tests after its lead (8), and counts as a lead in 9.5.1. It has no row in `matter_side`, no ending of its own, no court and no rumour row. Its ruler may become the side's voice (11.1.1).
- **Stored form.** No column marks a co-lead: it is the actor row of that side with the stance of 8 toward the lead. The reader recomputes it, and `MatterIndex::load` keeps the list for the dossier and the viewer (17).

### 9.3 The fallback side

When, after 9.2, 9.6 and 9.2.2, no side has an opener (11.2): one more side, `rule` 10, led by the `owner_civ` of the approach town (place role 2) when live, else the first live realm in ascending id; its want is the first default ending of 10.2. `matter.sideless` is 1 only when even this gives none (a world with no live realm).

The fallback side stores as its `ending` the kind's first extra ending, whose gainer is 0; it is exempt from the clause of GM9 that a side's ending names that side (L-E6; I-9 is withdrawn). No stored matter in 300 worlds has a fallback side (L-E23): the rule is proved by fixtures only.

### 9.4 Opposed

Sides s and t are **opposed** when their want objects are equivalent (0) and

- the unordered pair of their wants is one of: destroy–keep, destroy–possess, destroy–recover, destroy–restore, destroy–keep hidden, destroy–keep sealed, keep sealed–reopen, keep sealed–possess, keep sealed–recover, recover–keep, recover–possess, restore–keep, restore–possess, throw off–keep, possess–keep, expose–keep hidden, unleash–destroy, unleash–keep sealed, unleash–recover, unleash–restore; or
- both want the same of `recover`, `possess` or `restore` (rival claimants).

`unleash` is not opposed to `reopen` or to `keep` (a hold that wants its delvings back and a realm that profits by the monster are no enemies of the party that would loose it). The table is compiled (`MATTER_OPPOSED`).

### 9.5 The side of an actor

`side` of an actor row: evaluated for the leads and co-leads first, then in actor order. Each actor has a **route**: an ordered list of candidate sides. Its side is the first candidate from which it is not barred (9.5.1); none: 0. (r2 took the first candidate unconditionally.)

| Actor | Route (candidates in this order) | Bars apply |
| --- | --- | --- |
| a lead, a co-lead | its side | no |
| stance 9 or 10 toward q | the side of q (none when q has none) | no |
| stance 1 or 5 toward q; stance 3 toward q, not aggrieved | the side of q | yes |
| stance 3 toward q, aggrieved | the sides whose want is `throw off` (3, q), in `seq` order; then the sides opposed to q's side, in `seq` order | yes |
| stance 2 or 8 toward q | q has a side: the sides opposed to it, in `seq` order; q has none (a monster): the sides whose want is `destroy` or `recover` with an object equivalent to q or to the heart entity, in `seq` order | yes |
| stance 7 toward q (a monster) | the sides whose want is `destroy` with object q, in `seq` order (r3: a hunter is no longer sent to a `recover` side; with no such side it is uncommitted and wants the monster destroyed, 10.1) | yes |
| stance 4, 6 or 0 | none | — |

**Side 0 is the uncommitted**: an ally that refused, a holder, a keeper, an aggrieved vassal with no rebel side, and (r3) every actor that the bars keep off the sides its stance points to. These are the parties a quest line may have the player win over.

### 9.5.1 Bars (r3; F1, F10)

At round 1 a realm stood on the side that works its own loss (seed 15), victims stood with their tormentor (22, 70, 119, 187) and a freed vassal upheld the yoke (56). An actor p is **barred** from a side s when one of the four tests holds. They are tried in the order B1, B2, B3, B4; the first that holds is the bar the reference reports. The stored result does not depend on that order.

| Bar | p is barred from s when |
| --- | --- |
| **B1** loser | the `loser` of s's ending (10.2) is p's entity, or is (3, R(p)) with R(p) ≠ 0 |
| **B2** wronged | (a) for some realm a of RL(s): a `war` or `enmity` row in force at E joins a and R(p); or an event x of X of kind `sacked` (25) or `settlement_captured` (26) has `attacker` a and `defender` R(p), and no `alliance` or `vassal` row in force at E joins a and R(p) with `since_event` > x. (b) s **profits by the dark thing** and R(p) is in V⁺ |
| **B3** parted | R(p) and some realm a of RL(s) are parted (0) |
| **B4** cast out | s's want is `recover`, `possess`, `keep` or `unleash` with object (10, a), and R(p) = K(a) ≠ 0 |

- R(p) = 0 (a cult, a figure of no live realm): only the first clause of B1 can hold.
- **Which events count, and how recent (B2a).** Sacks and captures count from the matter's event set X only (X ∪ W for K6, 4.3.1), whatever their year: X is the bound, and a matter's X is the history that the matter is about. A newer alliance or vassal bond between the two realms, in force at E, sets a sack aside. A war or enmity counts only as a row in force at E. A bare `war_declared` of the past is not a bar: two old enemies may stand together against a third.
- **Profits by the dark thing**: the matter is of kind 1, 2, 3 or 5 with D as 9.6, and s has `rule` 11, or `rule` 3, or the want `keep` or `unleash` with object D.
- **V⁺**, an ordered set of realms: V of 9.6 (computed whether or not the matter has a dark side); the `defender` of every event of X of kind 24, 25 or 26 and the `loser` of every event of X of kind 22, 23, 71 or 85 (for a relic, X holds the events its corruptions caused, so these are the realms its bearers struck); and, for a relic a, the `civilization` of every `tyranny` (120) naming a. V itself is not changed: DARK (9.6) reads V as before.
- **What a barred actor becomes.** The next candidate of its route from which it is not barred: another side that the same stance supports. When the route is exhausted it is uncommitted, side 0, with the want of 10.1. An actor on the one-candidate route of stance 1, 5 or 3 (not aggrieved) is uncommitted at once: an ally kept off its ally's side is not sent to that ally's opponents.
- The stance of a barred actor is stored unchanged: it is a fact of the record. The dossier prints `uncommitted` beside it.
- Leads, co-leads, voices and gods are never barred: a lead's side is the rule of 9.2, a voice follows its lead (GM9), a god follows what it is patron of.

### 9.6 The dark side (Q-P6-09e-8)

Paul: "the goal of an evil version of the great matter might be to unleash it, maybe given by an evil god cult or goblins." Where a matter holds something contained or containable, and history holds a party that would have it loosed, that party is a side like any other: it has a lead, a want, an ending, an opener, a voice, a service hint (11) and rumour settlements (12.5), so the dark line can be given to the player by it.

**The dark thing** D and whether it is **contained at E**, by kind; no other kind has a dark side:

| Kind | D | Contained at E |
| --- | --- | --- |
| K1 `horror_awake` | (8, m) | never (it is awake and could be sealed) |
| K2 `horror_sealed` | (8, m) | always |
| K3 `dark_relic` | (10, a) | when the matter's state is 2 |
| K5 `scourge` | (8, m) | when m is asleep (0) |

**Victims** V, a set of realms: for a monster m, every realm named as `civilization` by an event of kind 48, 49, 56, 95, 96 or 99 naming m, the `ally` of every `ally_aided_hold` (97) naming m, and the core actors of roles heir and warden that are realms; for a relic a, a.`civ`, the holder realm of its open holding (state 1), and every realm named as `civilization` by an `artifact_corrupted` (117) or `artifact_cast_out` (119) naming a. Ended realms stay in V for the exclusions and are passed over where a live realm is asked for.

**DARK**: the lead is the first of these that gives one; "cult" is a faction of kind 1, not ended, whose `god` is evil.

| Step | Party | Rule |
| --- | --- | --- |
| 1 | its god's cult | g = the `actor` of m.`born_event` when that is a `divine_monster` (103), or a.`god`; g evil: the cult with `god` g minimising (`status` 1 before 2, id) |
| 2 | a wronged cult | the cults f for which a live realm v of V has a `cult_suppressed` (108) or `cult_uncovered` (131) naming f with `civilization` v, or owns a standing settlement of a `hidden_in` row in force with `a_id` f: maximising the number of those events, then the smaller id |
| 3 | an evil people at enmity | the live evil realm r (0) not in V with a `war` or `enmity` row in force at E with a live realm of V, maximising the sum of wars(r, v) over the live v of V, then the smaller id |
| 4 | a cult near by | the cults f whose court cell (the rule of 12.1 for a cult) has d² to the heart cell ≤ `dark_reach_cells`²: the smallest d², then the smaller id; `dark_reach_cells` 0 turns the step off |

None: the matter has no dark side, and no `unleash` ending is stored for it (10.2 has no `unleash` extra: the ending exists exactly when a party favours it).

**The side.** `rule` 11; built after the lines of 9.2 and before the fallback of 9.3, so its `seq` follows theirs. Its want:

| D is | Want |
| --- | --- |
| contained at E | **`unleash` D** (want 12, new) |
| at large, a monster | `keep` (8, m): the existing code of the faithful and the shielded (rules 3 and 4), which fits a thing already loose |
| at large, a relic | `possess` (10, a): the existing code of K3's faithful (rule 3) |

A line of 9.2 that would name the dark lead (K3's and K5's FAITHFUL, any SHIELD or CLAIM) is skipped or passes to its next realm (9.2); the party is stored once, under rule 11. FAITHFUL's fallback to the god itself (no cult) is unchanged and is no dark side: it has no opener.

The dark side counts as a side in 6.1: a horror with one victim realm and a cult that would loose it is two-sided. MS1 reports how many worlds are two-sided through it alone. Nothing marks the side or its ending as evil but the `rule` code and the `seal` 2 of its ending (25).

## 10. Wants and endings

### 10.1 Wants

| `want` | Word | | `want` | Word |
| --- | --- | --- | --- | --- |
| 1 | destroy | | 7 | throw off |
| 2 | keep sealed | | 8 | possess |
| 3 | reopen | | 9 | expose |
| 4 | recover | | 10 | keep hidden |
| 5 | restore | | 11 | reconcile |
| 6 | keep | | 12 | unleash |
| 0 | none | | | |

Each actor row stores `want`, `want_type`, `want_ref`:

- `side` ≠ 0: its side's want and object.
- `side` 0: the first of these that holds (r3 adds 2, 3, 5 and 7; `matter_want_word(0)` is `none`, L-E17):

| # | Holds when | Want (object) |
| --- | --- | --- |
| 1 | stance 3 and aggrieved | `throw off` (its overlord) |
| 2 | R(p) is parted from a realm o that is a lead or co-lead, and R(p) is the freed realm of the pair | `throw off` (3, o); the first such o in target order |
| 3 | R(p) = K(a) ≠ 0 for the subject artifact a | `destroy` (10, a) |
| 4 | stance 6 | `keep` (what it holds) |
| 5 | p is the holder of 7.2 step 7 | `keep` (the heart entity) |
| 6 | stance 7 or 8 toward a monster | `destroy` (that monster) |
| 7 | the matter is of K8 or K15, the stance is 4 toward one of the two parties, and no `war` or `enmity` row in force at E joins R(p) and either party | `reconcile` (the heart entity) |
| 8 | the matter is of K8 or K15 and p is a live realm with an `alliance` or `trade` row in force with both parties | `reconcile` (the heart entity) |
| 9 | none of the above | 0, 0, 0 |

Section 10.3 may then give a want to an actor that row 9 left without one.

### 10.2 Endings

An ending is a want fulfilled, in stored form: `outcome` (a want code), its object, who gains, who loses, and `seal`.

Built in this order, an ending being new when no earlier one has its (`outcome`, object, gainer):

1. For each side in order: (its want, its object, gainer its lead); `side` = that side.
2. The kind's **extra endings**, in the order of the table, gainer 0, `side` 0: those marked ★ whenever fewer than `endings_max` are held and none has that (`outcome`, object); the others only while fewer than two are held.

At most `endings_max`, which the tuning check of 14.2 keeps at or above `sides_max`; the fallback side adds no ending of its own (9.3), so step 1 never drops a side's ending and the dark side's ending is always stored. Every kind has two extras, so every matter has at least two endings. `unleash` is never an extra (9.6).

| Kind | Extra endings |
| --- | --- |
| K1 | ★ `destroy` (8, m) · `keep sealed` (8, m) |
| K2 | ★ `destroy` (8, m) · `keep sealed` (8, m) |
| K3 | ★ `destroy` (10, a) · `keep sealed` (10, a) |
| K4 | ★ `destroy` (8, m) · `recover` (10, a) |
| K5 | ★ `destroy` (8, m) · `keep sealed` (8, m) |
| K6 | `restore` (1, r) · `keep` (heart) |
| K7 | `restore` (3, c) · `destroy` (3, k) |
| K8, K15 | ★ `reconcile` (heart) · `possess` (heart) |
| K9 | `throw off` (3, o) · `keep` (3, o) |
| K10 | `expose` (7, f) · `keep hidden` (7, f) |
| K11 | `restore` (heart) · `keep` (heart) |
| K12 | `recover` (heart) · `keep sealed` (heart) |
| K13 | `restore` (3, c) · `keep` (heart) |
| K14 | `restore` (3, c) · `possess` (3, c) |

**What it would change.** H(obj) is the present holder of an object: an artifact: the holder of its open holding (`holder_type`, `holder`; 0 for states 4 to 6); a site: its living `monster` when it is a lair, else its settlement's `owner_civ` when that stands; a settlement: its `owner_civ` when it stands; a region: the realm of its open `region_control` row; else 0. "Opp" is the lead of the first side opposed to the ending's side, 0 when none or when `side` is 0.

| `outcome` | `gainer` | `loser` | `seal` |
| --- | --- | --- | --- |
| destroy X | the lead | X | 2 when the matter's state is 2, else 0 |
| keep sealed X | the lead | 0 | 1 |
| reopen X | the lead | 0 | 2 |
| recover X, possess X | the lead | H(X) when it is not 0 and not the lead, else Opp (L-E13: an item with no holder names the opposing side as loser) | 0 |
| restore X | the lead | Opp | 0 |
| keep X | the lead | Opp | 1 when the matter's state is 2, else 0 |
| throw off X | the lead | X | 0 |
| expose X | the lead | X | 2 |
| keep hidden X | the lead | 0 | 1 |
| reconcile | 0 | 0 | 0 |
| unleash X | the lead | Opp when ≠ 0, else the live realm of V (9.6) of the smallest id, else 0 | 2 |

`seal`: 0 nothing sealed or hidden is concerned; 1 it stays or becomes contained; 2 it is loosed or brought into the open. Gainer and loser are (type, id) pairs, 0, 0 for none.

**Who favours an ending.** Each actor row stores `ending`: for `side` ≠ 0 the ending of its side; for `side` 0 the first ending with its (`want`, object); none: 0. The actors that favour ending e are the rows with `ending` = e. An extra ending whose object does not exist (K7 with no conqueror) takes the heart entity as its object (I-10).

### 10.3 Advocates (r3; F2b)

At round 1, 88 endings of great matters were favoured by no one, while the history stored who would speak for them (seed 14: two realms that refused the call to war). An **advocate** is the natural party of an ending that no side leads.

**Stored form, within schema 38 as built.** An advocate is an actor row with `side` 0 whose `want`, `want_type`, `want_ref` are the ending's outcome and object and whose `ending` is that ending. These are the columns and codes that an uncommitted actor already uses (10.1); want 11 `reconcile` is already a stored actor want. The ending row is not changed: its `side` and `gainer` stay 0. No voice, opener, court or rumour row is stored for an advocate (29).

**Rule.** After the wants of 10.1 and the voices of step 9, for each ending e in `seq` order that has `side` 0, an outcome `reconcile` or `destroy`, and no actor row that would favour it: take the first candidate of the list below that **qualifies**. A candidate p qualifies when it is not a lead, co-lead or voice and

- p is an actor with `side` 0 and want 0; or
- p is no actor, and evaluated as an actor (stance by 8, side by 9.5 and 9.5.1, want by 10.1) it has side 0 and want 0.

A qualifying actor gets e's want and object. A qualifying non-actor is added as an actor (7.2 step 10, role 5) with its stance of 8, side 0 and e's want and object. One advocate per ending; an advocate taken for one ending is not a candidate for a later one. No candidate qualifies: the ending stays without an advocate (reported, MS19).

| Outcome | Candidates, in this order |
| --- | --- |
| `reconcile` (K8, K15) | 1. the live realms that are the `ally` of an `ally_refused` (69) or `ally_withdrew` (70) of X whose `partner` is one of the two parties, and that have no `war` or `enmity` row in force at E with either party: by the number of such events descending, then the smaller id. 2. the live realms with an `alliance` or `trade` row in force at E with both parties: ascending id |
| `destroy` (10, a) | K(a) when ≠ 0 |
| `destroy` (8, m) | 1. the orders, not ended, whose `order_founded` (136) names m as `monster`: ascending id. 2. the live realms named as `civilization` by a `monster_driven_off` (51) or `hero_rose` (87) naming m, or by a 136 naming m as `monster`: by the id of the latest such event descending, then the smaller id |

- Refused realms and hunters that are already actors get their want from 10.1 rows 6 and 7 (and, for hunters, from the route of stance 7), so this rule mostly adds the ones that `witness_max` and `orders_max` left out.
- An actor that sits on a side is never moved to make an advocate.
- Other outcomes (`keep sealed`, `possess`, `restore`, `keep`) have no stored natural advocate; their unfavoured endings are counted and left (MS19).

## 11. Voices and what opens a side

### 11.1 Voice

By the lead of each side, in side order:

| Lead | Voice | Opener (`open_type`, `open_ref`) |
| --- | --- | --- |
| a live realm c | the ruler at E of c when alive | (3, c): standing with the realm |
| an order o | M(o) | (7, o): standing with the order |
| a cult f (kind 1) | f.`founder` when alive | (7, f): standing with the faith |
| an alive figure g | g itself (no row is added) | (6, g): a person to be won over |
| a god, a monster, a race | none | 0, 0 |

A voice not yet an actor is added with role 10 (7.2 step 9). `matter_side.voice` is the voice's actor `seq`, 0 for none. The realm case is the rule and the person case the exception (Paul, 1): a figure opens a side only when the lead is itself a figure (an exiled claimant, a relic's bearer, the caster of a blight). A figure is the voice of one side only: a figure already the voice of an earlier side is not the voice of a later one (I-5, GM9).

### 11.1.1 A borrowed voice (r3; F6)

At round 1 the first side had nobody to meet in 13 great matters: an order in exile, a guard order, a cult (seed 42: the wardens cannot be spoken to; their host has a ruler). A side whose lead is an order or a cult and has no voice by 11.1 takes a living ruler who stands with it.

Two passes. **Pass 1**: every side in `seq` order takes its own voice by 11.1. **Pass 2**: every side in `seq` order that still has none and whose opener is of type 7 takes the first candidate of this list that is an alive figure and is not yet the voice of any side:

| # | Candidate |
| --- | --- |
| 1 | the voice by 11.1 of each co-lead of the side, in co-lead order |
| 2 | lead an order o: the ruler at E of S(o), when S(o) is a live realm (the realm it serves or that shelters it) |
| 3 | lead an order o: the ruler at E of o.`civ`, when live and ≠ S(o) |
| 4 | lead a cult f: the ruler at E of the live realm c of the smallest id whose latest event, by id, among `cult_adopted` (107), `cult_suppressed` (108), `faith_changed` (130) and `cult_uncovered` (131) naming (7, f) with `civilization` c is a 107, or a 130 naming f as `faction`: a realm that took the faith in and has not turned on it |

- Pass 1 comes first so that no ruler is taken from its own realm's side.
- The opener does not change: the side still opens by standing with the order or the faith; the ruler is who speaks. The service of 11.2 is read for the opener as before.
- The borrowed voice is an actor of that side with stance 9 toward the lead (8; added at step 9 with role 10 when it is no actor yet).
- A side whose lead is a god, a monster or a race stays without a voice and cannot be joined (Q-P6-09e-5). A hidden cult that no realm took in stays without one: no present leader of a cult is stored (28, R3-6).
- `matter.voices` counts borrowed voices.

### 11.2 The service a side would value

A stored hint, not a quest: `service`, its object (`service_type`, `service_ref`) and `service_hook`. For an opener realm c (for an order or cult opener, c is S(o) or the faction itself as stated), the first that holds:

| `service` | Word | Holds when | Object |
| --- | --- | --- | --- |
| 1 | its own work | a hook **of the opener** is not linked to this matter by `matter_hook`: the smallest such id | `service_hook` = that hook |
| 2 | against its foe | a `war` row in force joins c and a live realm (smallest id); else an `enmity` row in force (the realm maximising wars, then id) | (3, that realm) |
| 3 | against a monster | a living monster that is no actor of this matter is named with `civilization` c by an event of kind 48, 49 or 56: the one of the latest such event | (8, it) |
| 4 | a relic to recover | an artifact with `civ` c, not the subject, whose open holding is not of state 1 with holder c: the smallest id | (10, it) |
| 5 | a town to retake | a standing settlement with `founder_civ` c and a live `owner_civ` ≠ c: the largest `population`, then the smaller id | (4, it) |
| 6 | its god's work | the opener is a cult | (2, its `god`) |
| 7 | its part in the matter | a hook of the opener is linked to this matter: the smallest such id | `service_hook` = that hook |
| 0 | standing only | none of the above | 0, 0 |

A hook is **of the opener** when its giver (`giver_type`, `giver_id`) is the opener; a standing settlement whose `owner_civ` is the opener realm; the side's voice; or, for a realm, an order o with S(o) = that realm. Rows 2 to 5 are read for realm openers only. The order of the table puts work unrelated to the matter first, so that the first service is "some work for them" and not the matter itself (Paul, 1).

## 12. Places, keys, hooks, links

### 12.1 Court (a new place role)

| `role` | Word | Rule |
| --- | --- | --- |
| 8 | court | for each side in order, where its lead's voice is found: a realm: its seat place; an order: its open seat, else L(o); a cult: its `seat` when that site is open, else the settlement of its `hidden_in` rows in force of the largest `population`, then the smaller id; a figure: the seat place of its `civ` when live |

A side whose voice is borrowed by rows 2 to 4 of 11.1.1 has its court at the seat place of that ruler's realm (r3: the court is where the voice is found); a voice borrowed from a co-lead (row 1) leaves the court where the lead's rule puts it. Rumour source 1 follows the court (12.5; it uses the stored place the court folded into, I-14).

Courts are laid after the scars and before the key places; a court equal to an earlier place folds into it (09b 9.1). `ref_type`, `ref_id` = the lead. `matter_side.place` is the `seq` of the row that holds it, 0 for none. Courts are computed with the sides, so the stage composes actors steps 1 to 7 and sides before places.

### 12.2 Keys: a reason each (R8; rank 1)

Each key stores `reason` and (`reason_type`, `reason_ref`): the first that holds, A being the actors of steps 1 to 7.

| `reason` | Word | Holds when | Points at |
| --- | --- | --- | --- |
| 1 | forged for | an artifact whose `civ` is in A | (3, `civ`) |
| 2 | taken from | an artifact with an `artifact_taken` (112) whose `from` is in A (the latest) | (3, `from`) |
| 3 | buried with | an artifact whose open holding is of state 5 with a holder figure in A; a lesser item whose `figure` is in A | (6, the figure) |
| 4 | named in | an artifact that is a participant of an event of X (the latest); a chronicle whose subject is in A; a copy whose book's `author` is in A | (20, the event); the subject; (6, the author) |
| 5 | held by | its holder (`holder_type`, `holder` of the open holding, or `holder_civ`) is in A | that actor |
| 6 | lies at | its location's site or settlement is a place of the matter of role 1, 3, 6, 7 or 8 | (9, site) or (4, settlement) |
| 7 | prize of | a class-2 key | (24, the great structure) |
| 8 | near | none of the above | 0, 0 |

Rulings and readings now the rule: reason 6 is read as written: the item's site equals the site of a place of role 1, 3, 6, 7 or 8, else its settlement equals the settlement of any such place row, whatever the place's form (L-E15, T-18; I-11 is withdrawn in that part). Reason 5 for an item without a holding reads its `holder_civ` (I-12).

The steps of 09b 10.2 change so that a key with a reason is preferred to one without:

- **Bound items** gain: artifacts that are a participant of an event of X; lesser items whose `civ` or `figure` is in A; findables and copies whose location satisfies reason 6. `keys_bound_max` is 4 † (was 3).
- **Step 2** (great keys) takes a structure tied by tie 3 (near) only while the keys number fewer than `keys_floor`; structures tied by 4 or 5 as before. Within a structure the key minimised is (w, q, −`worth`, type, ref) with w = 0 when the item has a reason 1 to 6, else 1.
- **Step 3** (floor keys) minimises (w, ur, −`worth`, type, ref), w as above.

### 12.3 Hooks

09b 12 with tie 2 widened (7.2). No hook is added.

### 12.4 Links between matters (intersecting lines)

Table `matter_link`: for each pair of matters a < b, one row per shared thing:

| `tie` | Shared | (`type`, `ref`) |
| --- | --- | --- |
| 1 | an entity that is an actor (any role) or the subject of both | the entity |
| 2 | a site or settlement that is a place of both (`site` ≠ 0: (9, site); else `settlement` ≠ 0: (4, settlement)) | it |
| 3 | an artifact that is the subject or a key of one and the subject, a key or the `toward` of an actor of the other | (10, it) |
| 4 | a hook linked to both by `matter_hook` | (0, hook id) |
| 5 | a side lead of one that has stance 1 to 5 toward a side lead of the other, by the tests of 8 with X the union of both event sets | the first lead's entity |

A thing that satisfies tie 1 is not repeated under tie 3. Rows ascend (`a`, `b`, `tie`, `type`, `ref`). The choice of lesser matters is not changed to force a link (26, D-9); the share that cross is measured (MS9).

### 12.5 Rumours: where a matter and its sides are heard of (Q-P6-09e-6)

Paul: no stored informant, "maybe with some rumors to be heard in an inn or pub to point the player towards the right direction." The stage stores **where** talk can be heard and **what it points at**; the runtime chooses who in the inn says it, the words, and how far it travels beyond these settlements (design 5, "Rumours carry the hooks").

**What earlier stages store.** No table of an earlier stage holds a rumour (28 item 9). The one stored fact is P6-09b's approach town, `matter_place` role 2, "where talk of it is loudest". It is not copied: a rumour row at a settlement that a place row of the same matter holds links to that row through `place`.

Table `matter_rumour`, for every matter (great and lesser). Rows are built in this order, `seq` from 1; a settlement must stand at E; within one `side` value a settlement is stored once (the earlier source keeps it).

1. **The matter itself**, `side` 0: one row, `source` 3, at the approach town; it points at the heart entity. None when the matter has no approach place.
2. **Each side** in `seq` order, at most `rumours_per_side` rows, from these sources in order. c is the side's realm: the opener realm; for an order opener o, S(o) when live, else o.`civ` when live; for a figure opener, its `civ` when live; for a cult, none.

| `source` | Word | Settlement | Points at (`point_type`, `point_ref`) |
| --- | --- | --- | --- |
| 1 | seat | the settlement of the side's court (12.1) when it stands; else N(the court's cell, 0); no court: none | the opener (`open_type`, `open_ref`) |
| 2 | border | the standing settlement with `owner_civ` c, or for a cult the standing settlement of its `hidden_in` rows in force, minimising (d² to the heart cell, id) | the side's want object (`want_type`, `want_ref`) |
| 3 | approach | only when sources 1 and 2 gave no row: the approach town | the opener |

A side with no opener (`open_type` 0: a god, a monster, a race) gets no row: there is nobody to be sent to. The dark side is a side like the others, so its cult's town or its realm's seat is where the dark line is first heard.

`place` = the smallest `seq` of a `matter_place` row of the same matter of form 2 with that settlement, else of form 1 whose site's `settlement` is it; 0 none.

Reading of the pointer: at a side's seat the talk is of the realm, order, faith or person to seek out; in its town nearest the heart the talk is of the thing the side wants; at the approach town the talk is of the heart. A pointer always resolves to an opener, a want object or the heart entity of the same matter (GM10).

**Guarantee.** Every side with an opener has at least one row when the matter has a court for it or an approach place; with the ranges of 14.2 that fails only in a world where no settlement stands (invariant 22). Measured: MS16.

## 13. Titles

- **`last_refuge`** (R9, GM13's miss): `forms` become `The Last Days of {heart}` · `The Twilight of {realm}` · `The Last Hearth of {heart}`. `{realm}` is the heir c (the first realm in actor order). No form holds only a race's name.
- **`realm_besieged`**: label `A realm besieged`; `The Long Defeat of {subject}` · `{subject} at Bay` · `The Narrowing of {heart}`.
- **`old_enmity`**: label `An old enmity`; `The Old Hatred of {realm} and {realm2}` · `The Feud of {realm} and {realm2}` · `The Marches of {heart}`.
- **`hidden_faith`** form 2 becomes `The Silence of {subject}` (F8: "… in the Dark" after an order's name).
- **Stacked genitives** (F8): on the walk of 09b 10.4 a form whose substituted text holds more than two occurrences of the bytes ` of ` is skipped; when the walk then finds none, it is repeated without this rule. The numeral and the frequency of "The Terror of …" are left (29).

## 14. Data and tuning

### 14.1 Data kind `matter`

Two new files, `game/data/matters/realm_besieged.toml` (number 14, `base` 420 †) and `old_enmity.toml` (number 15, `base` 400 †), with the labels and forms of 13; the changed forms of `last_refuge` and `hidden_faith`. Fields and checks as 09b 13.1; a rule is still code, so data cannot add a kind. Stances, wants, side rules and ending outcomes are compiled codes with their words in `matter_index.hpp`, as roles, states and ties are in P6-09b: they are read by rules, and a word changed in data would not change a rule. The content hash moves (its pins: `p3-01-data.txt`, `history_alliances_data_test.cpp`, the three `*-worlds.txt`, the copies in every test data root with `matters/`).

**Calibrated bases (L-E20; these are the shipped values, and the † of this spec's two starting bases is spent).** Round 2 changes none of them unless 23.2 says so.

| Kind | `base` | | Kind | `base` |
| --- | --- | --- | --- | --- |
| `horror_awake` | 700 | | `long_war` | 940 |
| `horror_sealed` | 720 | | `dominion` | 720 |
| `dark_relic` | 680 | | `hidden_faith` | 880 |
| `hoard_regalia` | 720 | | `blighted_land` | 1120 |
| `scourge` | 500 | | `realm_besieged` | 540 |
| `last_refuge` | 680 | | `old_enmity` | 100 |
| `fallen_realm` | 420 | | | |

### 14.2 Tuning `derive.matter`

The 31 fields of 09b 13.2 keep their order and shipped values but `keys_bound_max` 4 †. Sixteen are appended, in this order (47 fields); an absent field gives the shipped value, and `MatterTuning{}` equals the shipped file. Load check: `endings_max` ≥ `sides_max`, else the loader's own form of the message, `check 'matter_endings' failed for 'derive.matter': endings_max below sides_max` (L-E16). Every value marked † below stood through calibration (L-E20): no field of `derive/matter.toml` changed, and round 2 adds no field.

| Field | Type | Shipped | Meaning |
| --- | --- | --- | --- |
| `deaths_div` | int(1, 100000) | 20 † | 5 |
| `deaths_cap` | int(0, 5000) | 200 † | 5 |
| `recent_window_years` | int(1, 12000) | 600 † | 5 |
| `recent_cap` | int(0, 5000) | 150 † | 5 |
| `sides_margin` | int(0, 10000) | 400 † | 6.2; at 0 a two-sided candidate of equal score still passes a one-sided leader, so 0 is not a switch back to the choice of 0.62.0 (L-E8) |
| `besieged_window_years` | int(1, 12000) | 150 | K14 |
| `besieged_min_lost` | int(1, 1000) | 3 † | K14 |
| `besieged_permille` | int(1, 1000) | 500 | K14 |
| `enmity_min_wars` | int(1, 100) | 4 | K15 |
| `blight_after_years` | int(0, 12000) | 50 | 4.3 |
| `orders_max` | int(0, 16) | 3 | 7.2 |
| `keepers_max` | int(0, 16) | 4 | 7.2 |
| `sides_max` | int(2, 8) | 4 | 9.2 |
| `endings_max` | int(2, 8) | 4 | 10.2 |
| `dark_reach_cells` | int(0, 4096) | 96 † | 9.6 step 4; 0 turns the step off |
| `rumours_per_side` | int(0, 3) | 2 | 12.5; 0 stores the matter's own row only |

The relaxed thresholds, the bonus weights, `MATTER_OPPOSED` and the tables of 9.2, 9.6, 10.2, 11.2 and 12.5 are compiled.

## 15. Schema 38

### 15.1 DDL (hard rule 7)

Every table of schema 37 unchanged but `matter_actor` and `matter_key`, which gain columns at the end; four tables are created last, after `matter_hook`, in this order:

```sql
CREATE TABLE matter_actor (matter INTEGER NOT NULL, seq INTEGER NOT NULL, role INTEGER NOT NULL, type INTEGER NOT NULL, ref INTEGER NOT NULL, event INTEGER NOT NULL, side INTEGER NOT NULL, stance INTEGER NOT NULL, toward_type INTEGER NOT NULL, toward INTEGER NOT NULL, want INTEGER NOT NULL, want_type INTEGER NOT NULL, want_ref INTEGER NOT NULL, ending INTEGER NOT NULL, PRIMARY KEY (matter, seq)) STRICT, WITHOUT ROWID
CREATE TABLE matter_key (matter INTEGER NOT NULL, seq INTEGER NOT NULL, type INTEGER NOT NULL, ref INTEGER NOT NULL, class INTEGER NOT NULL, place INTEGER NOT NULL, holder_civ INTEGER NOT NULL, reason INTEGER NOT NULL, reason_type INTEGER NOT NULL, reason_ref INTEGER NOT NULL, PRIMARY KEY (matter, seq)) STRICT, WITHOUT ROWID
CREATE TABLE matter_side (matter INTEGER NOT NULL, seq INTEGER NOT NULL, rule INTEGER NOT NULL, lead INTEGER NOT NULL, want INTEGER NOT NULL, want_type INTEGER NOT NULL, want_ref INTEGER NOT NULL, ending INTEGER NOT NULL, voice INTEGER NOT NULL, open_type INTEGER NOT NULL, open_ref INTEGER NOT NULL, service INTEGER NOT NULL, service_type INTEGER NOT NULL, service_ref INTEGER NOT NULL, service_hook INTEGER NOT NULL, place INTEGER NOT NULL, PRIMARY KEY (matter, seq)) STRICT, WITHOUT ROWID
CREATE TABLE matter_ending (matter INTEGER NOT NULL, seq INTEGER NOT NULL, outcome INTEGER NOT NULL, object_type INTEGER NOT NULL, object INTEGER NOT NULL, gainer_type INTEGER NOT NULL, gainer INTEGER NOT NULL, loser_type INTEGER NOT NULL, loser INTEGER NOT NULL, seal INTEGER NOT NULL, side INTEGER NOT NULL, PRIMARY KEY (matter, seq)) STRICT, WITHOUT ROWID
CREATE TABLE matter_link (a INTEGER NOT NULL, b INTEGER NOT NULL, tie INTEGER NOT NULL, type INTEGER NOT NULL, ref INTEGER NOT NULL, PRIMARY KEY (a, b, tie, type, ref)) STRICT, WITHOUT ROWID
CREATE TABLE matter_rumour (matter INTEGER NOT NULL, seq INTEGER NOT NULL, side INTEGER NOT NULL, source INTEGER NOT NULL, settlement INTEGER NOT NULL, point_type INTEGER NOT NULL, point_ref INTEGER NOT NULL, place INTEGER NOT NULL, PRIMARY KEY (matter, seq)) STRICT, WITHOUT ROWID
```

`SCHEMA_VERSION`, `PRAGMA user_version` and `meta.schema_version` 38 (r2 adds `matter_rumour` to the same bump: no world of schema 38 was written under r1); readers refuse 37. The world file has 88 tables; the empty world grows by four root pages (validation pins the count). `matter_kind` keeps its DDL and has fifteen rows. Proposals entry: 28.

### 15.2 Rows and codes

- `matter_kind`: fifteen rows; `floor_only` 1 for ids 12 and 13 only.
- `matter`: `kind` 1 to 15; `subject_type` as before (K14: 3; K15: 20).
- `matter_actor`: order of 7.2; `role` 1 to 14; `side` 0 or a `seq` of `matter_side`; `stance` 0 to 10; `want` 0 to 12; `ending` 0 or a `seq` of `matter_ending`.
- `matter_place`: `role` 1 to 8.
- `matter_key`: `reason` 1 to 8.
- `matter_side`: ascending (`matter`, `seq`), seq from 1 in the order of 9.2, then 9.6, then 9.3; `rule` 1 to 11 (1 the kind's first party, 2 its named opponent, 3 the faithful of a god, 4 a shielded realm, 5 a claimant, 6 the holder of the heart, 7 the keeper of the seal, 8 an enemy or expeller, 9 a successor, 10 the fallback, 11 the dark party); at most one row of rule 11 per matter; `lead` an actor `seq`; `want` 1 to 10 or 12, 12 only with rule 11; `ending` a `seq` of `matter_ending`; `voice` an actor `seq` or 0; `open_type` 0, 3, 6 or 7; `service` 0 to 7; `service_hook` a hook id or 0; `place` a place `seq` or 0.
- `matter_ending`: ascending (`matter`, `seq`), seq from 1 in the order of 10.2; `outcome` 1 to 12; `seal` 0 to 2; `side` 0 or a side `seq`; an ending of outcome 12 has `side` ≠ 0 and `seal` 2.
- `matter_link`: ascending primary key; `a` < `b`; `tie` 1 to 5; `type` 0 only with tie 4.
- `matter_rumour`: ascending (`matter`, `seq`), seq from 1 in the order of 12.5 (the matter's own row, then the sides in `seq` order, each by ascending `source`); `side` 0 or a side `seq`; `source` 1 to 3, with `side` 0 only 3; `settlement` a standing settlement; `point_type` 1, 3, 4, 5, 6, 7, 8, 9 or 10; `place` 0 or a place `seq`.

### 15.3 Meta keys

The 47 tuning fields `matter.<field>`; the 15 counts of 09b 14.3; and ten new counts: `matter.dark` (0 or 1: matter 1 has a side of rule 11), `matter.endings`, `matter.links` (rows of `matter_link` with `a` 1), `matter.rumour_towns` (distinct settlements of the rumour rows of matter 1), `matter.rumours` (rumour rows of matter 1), `matter.side_pass` (6.2), `matter.sideless` (9.3), `matter.sides`, `matter.two_sided` (0 or 1, 6.1), `matter.voices` (sides of matter 1 with `voice` ≠ 0). All ten are of matter 1. 72 `matter.*` keys; none shares a name with a field.

### 15.4 `hash --detail` lines that move against 0.62.0

`file`, `schema`, `table meta`, the eight lines `table matter_kind` … `table matter_hook`, and four new lines `table matter_side`, `table matter_ending`, `table matter_link`, `table matter_rumour`. Every other line is equal (21).

## 16. Reader checks

`MatterIndex::load`, as 09b 15. GM0 covers the twelve tables. GM1 covers the 72 keys. GM2: fifteen rows. GM3 and GM4 cover the new tables and columns (key order, contiguous `seq`, codes in range; every `lead`, `voice`, `place`, `side`, `ending` a row of its matter; every (type, id) pair resolving to a row of its type; `service_hook` a hook; `settlement` a settlement). GM5 tests K14 and K15 as the others. GM6 recomputes 6.2 and 6.3. GM7 covers the twelve tables (the dark side by 9.6 and the rumour rows by 12.5 from the `meta` keys `matter.dark_reach_cells` and `matter.rumours_per_side`). GM8 covers the 25 counts. New, run after GM4 and before GM5, GM9 then GM10:

| # | Check | Message |
| --- | --- | --- |
| GM9 | every matter has at least two endings; every side's `ending` has `side` = that side or an earlier one with the same outcome, object and gainer; an actor's `toward` is the subject, an actor, a key or the heart entity of its matter; a voice (role 10) is alive and is the `voice` of exactly one side; no two sides of a matter share a lead; `matter_link` names two stored matters with `a` < `b` | `<table>: m<id> breaks the sides` (`matter_link: m<a> breaks the sides`) |
| GM10 | every rumour row's settlement stands at E; no two rows of a matter share (`side`, `settlement`); a row of `side` 0 has `source` 3; a side has at most `rumours_per_side` rows and none when its `open_type` is 0; the pointer is the side's opener (sources 1 and 3 with `side` ≠ 0), the side's want object (source 2) or the heart entity (`side` 0); `place` is 0 or a place row of the matter that holds that settlement; a matter has at most one side of rule 11, its kind is 1, 2, 3 or 5, its lead is a cult of an evil god or an evil realm, and a want or outcome 12 occurs only on that side, its actors and its ending | `matter_rumour: m<id> breaks the rumours`; `matter_side: m<id> breaks the dark side` |

A world of schema 37 is refused by the schema check before any of these.

As built and as ruled:

- GM3 checks only that a side's want code is in range; a want 12 off the dark side is GM10's error, `matter_side: m<id> breaks the dark side` (L-E17). GM3 refuses a `matter_link` row whose `type` is 0 without tie 4, or the reverse; `a` < `b` and both stored is GM9's (I-17).
- GM5 and GM6 name the floor kinds 12 and 13 explicitly (they tested `kind >= 12`, which would have taken K14 and K15 for floor kinds; L-E18).
- GM9's clause that a side's ending names that side does not apply to a side of rule 10 (L-E6).
- **GM9 gains a clause (r3)**: no actor row with `side` s ≠ 0, other than the lead and the voice of s, is the `loser` of the ending of s; message `matter_actor: m<id> breaks the sides`. It is the part of bar B1 that the stored rows show without history. The whole of 9.2.1, 9.2.2, 9.5.1, 10.3, 11.1.1 and 4.3.1 is proved by GM7, which recomputes the twelve tables. No check is added and no message changes.

## 17. Public API

`worldgen/derive/matter.hpp`: `MATTER_KIND_COUNT` 15; `MATTER_ROLE_VOICE` … `MATTER_ROLE_ORDER` (10 to 14); `MATTER_PLACE_COURT` 8; `MATTER_STANCE_*` (0 to 10), `MATTER_WANT_*` (0 to 12), `MATTER_SIDE_RULE_*` (1 to 11), `MATTER_REASON_*` (1 to 8), `MATTER_SERVICE_*` (0 to 7), `MATTER_LINK_*` (1 to 5), `MATTER_RUMOUR_*` (1 to 3); `matter_opposed(want_a, want_b)`; `MatterResult` gains `sides`, `endings`, `links`, `rumours`; `matter_candidates` returns for each candidate also `two_sided` when asked to compose (a test seam for 6.2). In `db`: the four row types with `write_*` and `read_*`; `MatterActorRow` and `MatterKeyRow` gain the columns.

`worldgen/inspect/matter_index.hpp`: `MatterActor` gains `side, stance, toward_type, toward, want, want_type, want_ref, ending`; `MatterKey` gains `reason, reason_type, reason_ref`; new `MatterSide`, `MatterEnding`, `MatterRumour` (fields as the columns), held by `MatterEntry` as `sides`, `endings` and `rumours`; `const MatterSide* dark_side(const MatterEntry&)` (the side of rule 11 or null); `MatterIndex::heard_in(int settlement)` (the rumour rows naming a settlement, ascending (`matter`, `seq`), for the game's inns); `MatterLink {a, b, tie, type; ref}` with `MatterIndex::links()` (ascending) and `links_of(int matter)`; `bool two_sided(const MatterEntry&)`; words `matter_stance_word`, `matter_want_word`, `matter_reason_word`, `matter_service_word`, `matter_side_rule_word`, `matter_link_word`, `matter_rumour_word` ("", "seat", "border", "approach"); `matter_actor_word` and `matter_place_word` gain the new roles. `from_rows` gains the links. Words the build chose (I-16): side rules `first party` … `dark party`; links `shares`, `meets at`, `turns on`, `shares the hook`, `is bound to`.

r3: `MatterSide` gains `std::vector<int> co_leads`, the actor `seq` of each co-lead in the order merged (9.2.2). It is not a stored column: `MatterIndex::load` fills it from the recomputation of GM7, and `from_rows` leaves it empty. `matter_state_text(const MatterEntry&, …)` and `matter_object_phrase(…)` hold the wording of 18.1, one implementation for the dossier and the viewer. No other signature changes.

## 18. Reports and command line

**World report v23** (`REPORT_HEADER_V23`): the block `[great_matter]` of 09b 17, with `actors_by_role` of fourteen parts, `places_by_role` of eight, and these lines appended after `widened`:

```
sides = <matter.sides>
sides_by_rule = <1>/…/<11>
two_sided = <matter.two_sided>
side_pass = <matter.side_pass>
dark = <matter.dark>
endings = <matter.endings>
endings_by_outcome = <1>/…/<12>
voices = <matter.voices>
openers = <sides with open_type 3>/<7>/<6>/<0>
services = <0>/<1>/…/<7>
stances = <0>/<1>/…/<10>                     (actor rows of matter 1)
uncommitted = <actor rows of matter 1 with side 0, of types 3 and 7>
keys_by_reason = <1>/…/<8>
links = <matter.links>
lesser_full = <lesser matters with at least three events>
rumours = <matter.rumours>
rumour_towns = <matter.rumour_towns>
rumours_by_source = <1>/<2>/<3>              (rumour rows of matter 1)
```

**`report --matter`** (the dossier; file kind `matter.txt` of `world-hashes.sh`). Per matter, after the label line, a block `sides:` and after it a block `rumours:`; after `events:` a block `endings:`; the actor and key lines gain tails; after `hooks:` a block `crosses:` (matter 1: its links, one line each). A side of rule 11 ends its line with `; the dark party`. Forms:

```
sides:
  <n>. <lead name> wants to <want word> <object name>; voice: <figure display name | none>; opens by standing with <opener name> (<service word>[: <object name | hook title>]) | by winning over <figure> | cannot be joined; court: <place name | none>[; the dark party]
rumours:
  <settlement name>: <of the matter | of side <n>>, <source word>; points at <name>
actors:
  <name> (<role word>)[, <stance word> <toward name>][; side <n> | ; uncommitted][; wants to <want word> <object name>]
endings:
  <n>. <outcome word> <object name>[; to <gainer name>][; <loser name> loses][; sealed | ; loosed]; favoured by <actor names, actor order | no one>
keys:
  … ; <reason word>[ <name>]
crosses:
  <lesser matter title>: <link word> <name>
```

Names resolve as the dossier resolves them (L-B19 included). The exact form of each line is in the header comment of `matter_report.cpp`. As built (I-15): actor and key lines keep their 0.62.0 heads (`<role word>: <entity>`) and gain the tails; `; uncommitted` is written for realms and factions only; the service is printed in parentheses for a figure opener too; a link of tie 4 prints the hook's template title.

### 18.1 Dossier wording (r3; print only, no stored byte moves)

The same rules bind the viewer's lines (19). Each is a function of stored rows.

| # | Fault at round 1 | Rule |
| --- | --- | --- |
| W1 | "wants to keep The Gnork Mob", said of itself (seed 56) | A want or outcome `keep` whose object is (3, c) with c the lead of the side (or the ending's gainer) prints no object name. Kind K9: `keep its vassals`. Any other kind: `keep what it holds`. On an ending line: `<realm> keeps its vassals` / `<realm> keeps what it holds` |
| W2 | "restore Human" (seed 87) | An object of type 1 (a race) in a K6 matter prints the name of the heir realm (the first realm in actor order, as `{realm}` of 13); when the matter has none, the heart's name. The race's name alone is never printed as an object or as a rumour's pointer. With want `keep` the phrase is `leave <realm> as it is` |
| W3 | "sealed" on a `keep` of a region (14, 34, 63, 125) | The tail of an ending line is printed by `seal` and the object's type: `seal` 1 with type 8, 9, 10 or 24: `; sealed`; `seal` 1 with type 7: `; hidden`; `seal` 2 with type 8, 9, 10 or 24: `; loosed`; `seal` 2 with type 7: `; exposed`; any other type (a realm, a settlement, a region, a race, an event): no tail. The stored `seal` is unchanged |
| W4 | "held by …; held by …" (92, 183, 187) | A key line whose head already carries `held by <name>` omits the tail of reason 5 when it names the same holder; when the two differ the tail reads `in the keeping of <name>` |
| W5 | "At large" beside a want `wake` (72, 127, 133) | In a matter of kind K1 or K5 whose subject monster is asleep at E (`monster.status` 2), the state word of state 1 is printed `asleep`; states 2 and 3 print as before. The stored `state` is unchanged, and the world report's counts by state read the code |
| W6 | L-E9, L-E10 (as built) | A lead whose stance is 1 toward a lead of a side opposed to its own prints `, opposed in this matter` after the stance. In kind K5 want and outcome 12 print as `wake` ("would wake it"); in the other kinds as `unleash` |
| W7 | merged sides (9.2.2) | A side with co-leads prints `<lead name> with <co-lead names, comma separated>` in place of the lead name |

An unfavoured ending still prints `favoured by no one`; an advocate is printed among the favouring actors like any other.

`render --markers --matter` is unchanged (courts are places and get a ring; a rumour settlement that is no place of the matter gets no mark).

## 19. Viewer (viewer engineer; `gdext/` only)

- **Hooks tab block**: after the `actors:` line a `sides:` group, one line per side: `<n>. <lead> — <want word> <object>; voice <figure>; <opener phrase>`, the lead, the voice and the court as links; and an `endings:` group, one line per ending with its favouring actors as links. An actor in the `actors:` line reads `<name> (<role word>, <stance word> <toward>)`. A key reads `<name> (<reason word>)`. A lesser matter's expanded block shows its sides and endings too, and a line `crosses: <words>` when it has a link with matter 1. After the `sides:` group a `heard in:` group, one line per rumour row: `<settlement> — <of the matter | side <n>>, <source word>; points at <name>`, the settlement and the pointer as links. A side of rule 11 carries the words `the dark party`. By Paul's standing rule the 2D viewer shows all of it; hiding is the game's job.
- **Settlement entries**: a settlement named by a rumour row gains the tail line `heard here: <title> (<of the matter | side <n>: lead name>)`, one per row, through `MatterIndex::heard_in`.
- **Entity entries**: the tail line of an actor becomes `great matter: <role word> in <title>; <stance word> <toward>; wants to <want word> <object>`.
- **Headless checks** (`viewer_check_matter.*`): **GM-V4** the block lists exactly the stored sides of matter 1, each lead and voice link resolving, the want word equal to the stored code's word; **GM-V5** it lists exactly the stored endings with every favouring actor; **GM-V6** each `--expect-sides <n>` is at most the side count of matter 1, and `--expect-two-sided` holds; **GM-V7** the `heard in:` group lists exactly the stored rumour rows of matter 1, each settlement link resolving to a standing settlement and each such settlement's entry carrying its `heard here:` line; GM-V3 accepts the two new kind keys. Scan witnesses `matter_realm_besieged`, `matter_old_enmity`, `lesser_realm_besieged`, `lesser_old_enmity`, `matter_two_sided`, `matter_one_sided`, `side_person` (an opener of type 6), `side_faithful` (rule 3), `side_shielded` (rule 4), `side_claimant` (rule 5), `side_dark` (rule 11), `ending_unleash` (outcome 12), `matter_link`.
- **Check worlds**: the set as it stands; each passes `--expect-matter` for the kind it now has (kinds may have moved; the viewer notes list them). No world is re-picked for this stage; missing witnesses go to P6-10 (09b 29 item 13).
- T143 does not move (no pad moves). The 3D track is told that `MatterIndex` grew.
- **Round 2 (r3)**: the viewer prints through the wording functions of 17, so W1 to W7 of 18.1 hold in the block, the settlement entries and the entity entries; a side line shows its co-leads as links. GM-V4 to GM-V7 are unchanged in what they check; the check worlds are run again and kinds or side counts that moved are listed in the viewer notes.

## 20. Invariants (every seed; shipped tuning unless stated)

Invariants 1 to 11 of 09b 19 hold, with 1 read as 21, 4 as amended below, and 9 counting the actors of steps 1 to 8 (no voices, no advocates; 6.2). New:

12. **Order with sides** (replaces 4): with `floor` 0 the great matter is in P or is the widened first eligible candidate; when `matter.side_pass` is 0 it is p₀; when 1 it is two-sided, p₀ is not, S ≥ S(p₀) − `sides_margin`, and no two-sided candidate of P between p₀ and it meets that bound.
13. **Endings** (hard): every matter has 2 to `endings_max` endings; no two share (`outcome`, object, gainer).
14. **Sides**: at most `sides_max` (the dark side included) plus the fallback; leads are distinct; every side's want is 1 to 10 or 12 and has an ending; `matter.sideless` is 0 in every default world.
15. **Voices**: every voice is an alive figure; it is the ruler at E of its realm lead or M(o) of its order lead or the alive founder of its cult lead, or (r3) a borrowed voice of 11.1.1: the voice by 11.1 of a co-lead, or the ruler at E of the realm that rows 2 to 4 name; a side whose lead is a live realm always has a voice or the realm has no ruler at E (counted, expected none); no figure is the voice of two sides; a side with an opener of type 7 and no voice has no candidate of 11.1.1 left.
16. **Stance and want are true at E**: every stored stance satisfies its test of 8 and no earlier test for an earlier target (a voice has stance 9 and a co-lead the stance of 8's co-lead rule); every actor of `side` ≠ 0 has its side's want; every actor of `side` 0 has the want of 10.1 or, where that is 0, the want 10.3 gave it; every `ending` of an actor is an ending with its want and object.
17. **Two-sided** is as stored: `matter.two_sided` is 1 exactly when 6.1 holds for matter 1.
18. **Keys**: every key has a reason 1 to 8, and it is the first that holds.
19. **Links**: `matter_link` holds exactly the rows of 12.4.
20. **Full lesser matters**: reported; a lesser matter with fewer than three events is stored and not counted.
21. **The dark side** (hard): a matter of kind 1, 2, 3 or 5 has a side of rule 11 exactly when DARK (9.6) gives a lead, and no other matter has one; its lead is a cult, not ended, of a god with `camp` 2, or a live realm of a race with `camp` 2 that is not in V; its want is `unleash` exactly when D is contained at E; a matter has an ending of outcome 12 exactly when it has a side that wants it; that ending has `seal` 2 and its gainer is the dark lead; the dark side has an opener (`open_type` 3 or 7).
22. **Rumours** (hard): `matter_rumour` holds exactly the rows of 12.5; every settlement named stands at E; every side with an opener has 1 to `rumours_per_side` rows whenever the matter has a court for it or an approach place (with `rumours_per_side` ≥ 1); a side without an opener has none; `matter.rumour_towns` ≥ 1 in every default world with a standing settlement.

New in r3, each checked by an independent scan of the stored rows and history, not through the stage's own helpers:

23. **No actor stands against the record** (hard; F1). For every matter and every actor row with `side` s ≠ 0 that is not a lead, co-lead, voice or god: (a) the `loser` of s's ending is neither the actor nor (3, R(actor)); (b) no `war` or `enmity` row in force at E joins R(actor) and a realm of RL(s); (c) no `sacked` or `settlement_captured` of X has a realm of RL(s) as `attacker` and R(actor) as `defender`, unless a newer `alliance` or `vassal` row in force joins them; (d) when s profits by the dark thing, R(actor) is not in V⁺; (e) R(actor) is parted from no realm of RL(s); (f) bar B4 does not hold. And the side stored is the first candidate of the actor's route that passes (a) to (f); 0 exactly when none does.
24. **The caster-out** (hard; F10): where K(a) ≠ 0 for a matter's subject artifact a, no side led or co-led by K(a) wants `recover`, `possess`, `keep` or `unleash` with object (10, a); an actor row of K(a) favours a `destroy` (10, a) ending or none.
25. **Merged sides** (hard; F2a): no two stored sides of a matter have the same want, equal objects and allied leads, unless one has `rule` 11, or test 3's holder clause forbids, or removing the later one would leave a two-sided matter one-sided; every co-lead is an actor of its side; `matter.two_sided` is never 0 in a matter that is two-sided with the merge undone.
26. **Advocates** (hard; F2b): an ending of `side` 0 and outcome `reconcile` or `destroy` has no favouring actor only when no candidate of 10.3 qualifies; an advocate row has `side` 0; no ending has two advocates added by 10.3; the rows of step 10 follow every other actor row.
27. **K6 events** (hard; F5): a K6 matter with a foe stores the latest `war_declared` of W and the first peace, truce, conquest or `war_won` after it whenever W holds them and `events_max` ≥ 5; its score equals the score computed from the X of 09b 5 alone.
28. **Nothing else moved** (round 2 against round 1, same data): for every seed the score, kind, subject, state, heart and defining event of every candidate are equal; the matter chosen differs only where 6.1 or the floor test changed its result for some candidate (listed by seed, MS22).

## 21. Identity: what must not move

Against 0.62.0, every seed, every data root: every layer and every table of schema 37 **except `meta` and the eight matter tables** is byte-identical; both history reports are identical but for the generator and schema versions; the world report is identical but for its header, `generator_version`, `schema_version`, `content_hash`, the table counts, the `matter.*` meta keys and the block `[great_matter]`; every `world-hashes.sh` file kind but `matter.txt` is identical but for those lines. The eight matter tables **may differ in every row**: the kinds, the choice, the actors and the keys all change. The four new tables (`matter_side`, `matter_ending`, `matter_link`, `matter_rumour`) have no line at 0.62.0 and so none in the identity golden; r2 changes nothing in what the golden holds. Identity golden `worldgen/tests/golden/p6-09e-identity.txt`, recorded from 0.62.0 before the engineer's branch changes anything: every `hash --detail` line but the excepted ones, seeds 0, 1 and 42 at 512 and 0 and 7 at 1024. `p6-09b-identity.txt` records 0.61.0 and is not re-recorded.

With `sides_margin` 0, `deaths_cap` 0, `recent_cap` 0 and both new kinds `enabled` 0, the kind, subject and rank of every matter equal 0.62.0's except where 4.3 or 6.3 moves a score or the step-2 order, or where a two-sided candidate of equal score passes a one-sided leader (L-E8: margin 0 does not switch 6.2 off). This is a control the reference reports, not an invariant, and nothing in this section relies on it. The dark side and the rumours do not enter a score; the dark side enters the choice only through 6.1.

Round 2 (r3) changes nothing in this section: the identity golden records 0.62.0 and is not re-recorded; the rules of round 2 move rows of the matter tables and the `matter.*` counts only.

## 22. Determinism notes

- Integers only; no draw. New products: `recent_cap` × `recent_window_years` ≤ 5000 × 12000; `besieged_permille` × (lost + held) ≤ 1000 × 2 × 10⁶; 1000 × lost; `n_d` < 2⁵² (5); k.`radius`² ≤ 4096²; every d² of 9.6 and 12.5 ≤ 2 × 4096² and `dark_reach_cells`² ≤ 4096², compared as int64 with no root taken. `div` only on non-negative operands with a divisor ≥ 1 by the ranges of 14.2 (A4).
- Every scan ascends its table's key; every "most … then the smaller id" is a strict comparison over an ascending scan; pairs of K15 are keyed (smaller id, larger id) in an ordered map.
- Sides, endings, targets, links and rumours are vectors built in the stated order; "first side opposed" reads sides in `seq` order.
- V (9.6) is an ordered set of realm ids; the steps of DARK scan `faction` and `civilization` in ascending id, and every minimum of 12.5 is over (d², id) with a strict comparison, so equal distances fall to the smaller id.
- Stances are evaluated for all leads before any other actor, so no result depends on the order of non-lead actors.
- The null tests of A2 are added in `matter_kinds.cpp` with `fail(...)`; every new helper that returns a row pointer is tested before it is read.
- The reader and the stage call one implementation; text reaching the database is unchanged in kind (titles, labels, forms).
- Round 2 (r3): no draw, no product and no division is added. Parted, K(a) and the host of a cult take "the latest event" as the largest id over an ascending scan of `event`. V⁺ and RL(s) are ordered sets of realm ids. Routes are vectors in `seq` order; the merge scans t ascending and s ascending and tests the guard on the current vector; pass 2 of the voices and the advocates walk sides and endings in `seq` order. Every "descending, then the smaller id" is a strict comparison over an ascending scan. `co_leads` is a vector in merge order. The wording of 18.1 reaches no stored byte.

## 23. Targets and calibration

1024 defaults at 0.61.0 histories, seeds 0 to 199 (A 0 to 99, B 100 to 199), pooled unless stated. Every target of 09b 22 is measured again; GM1, GM2, GM5 to GM9 and GM12 bind as set there (GM6 counting actors other than voices). GM3, GM10, GM11 and GM13 are replaced by MS5, MS9, MS10 and MS11.

| # | Target | Bound | Floor for the poorest world |
| --- | --- | --- | --- |
| MS1 | **two sides with opposed wants** (`matter.two_sided`) | at least 95% of worlds (the critic's bar is every world; up to 5% allowed, Q-P6-09e-2 decided); `side_pass` 1 reported, expected under 25%; the worlds two-sided only through the dark side (two-sided with the side of rule 11, one-sided without it) reported | every one-sided world listed by seed, title and kind; at most 10 of 200 |
| MS2 | endings of matter 1 | median at least 3 | **at least 2 in every world** (hard, invariant 13) |
| MS3 | voices | each of the first two sides has a voice in at least 90% of worlds | **at least one side with an opener in every world** (hard: `matter.sideless` 0); worlds with no voice listed |
| MS4 | stances | witness rows with stance 0 at most 25% of witness rows; at least one uncommitted realm or order (side 0) in at least 50% of worlds | reported |
| MS5 | kinds | no kind first in more than 30%; at least 10 of the 13 regular kinds each in at least 2%; `realm_besieged` and `old_enmity` each in at least 2%; `blighted_land` the great matter in at least one world, else named; `scourge`, `horror_awake` and `horror_sealed` together reported, with how many of them are two-sided | — |
| MS6 | recency | the newest stored event of matter 1 older than E − 500 in at most 10% of worlds (18.5% at 0.62.0) | the oldest, by seed |
| MS7 | deaths | scourge great matters with under 500 dead: at most 5 of 200; `n_d` of matter 1 median reported | the fewest dead, by seed |
| MS8 | keys | worlds in which no key has a reason 1 to 5: at most 10% (14% at 0.62.0 by the critic's count); keys of reason 8 at most 15% of keys. **The second bound is an accepted miss (L-E21): 20% measured, 23.1** | reported |
| MS9 | lesser matters | **full** ones: median at least 2; at least one in at least 90% of worlds; of the worlds with one, at least 80% have a link to matter 1 | worlds with no full lesser matter and a one-sided great matter: none (listed) |
| MS10 | state | at large, contained and unredressed each at least 15% (K15 at peace is contained) | — |
| MS11 | titles | the same title in two of 200 worlds: none; `title_fallback` 0 | — |
| MS12 | **the poorest world** | side richness = sides + endings + voices + actors with a stance, of matter 1; median reported | at least 2 endings and 1 opener (hard); validation reports the world of the least side richness and the world of the least richness of GM12, each by seed and title with its kind, state, sides, wants, voices and endings, for the lead and Paul to judge |
| MS13 | the critic's evidence | reported, no bound: what the great matter of seeds 124, 13, 34, 160, 14, 125 and 123 now is, with score, sides and the kind it replaced | — |
| MS14 | other sets | as GM14; invariants 13, 14, 21 and 22 hard in all | — |
| MS15 | **the dark line** (Q-P6-09e-8) | **reported, no bound and no floor**: worlds whose great matter is of kind 1, 2, 3 or 5; of those the share with a dark side, by step of DARK (1 to 4) and by lead (cult, evil realm); worlds with an `unleash` ending in matter 1, and in any matter; the dark sides with a voice. Expectation before any measurement, to be replaced by the census: a dark side in 40 to 70% of the great matters of those four kinds, and an `unleash` ending in matter 1 in 5 to 15% of all worlds (it needs a contained thing: K2, K3 in state 2, K5 asleep) | the witness seeds for `side_dark` and `ending_unleash` named; when 200 worlds hold no `unleash` ending in a great matter, that is reported to the lead before the merge |
| MS16 | **rumours** (Q-P6-09e-6) | every side of matter 1 with an opener has at least one rumour settlement standing at E: every world; `matter.rumour_towns` ≥ 2 in at least 99% of worlds (the great matter can be heard of in at least two settlements); median of `matter.rumour_towns` reported, expected 4 or more; share of rumour rows by source reported | **hard**: invariant 22. A world with `rumour_towns` 1 is listed by seed and title with its standing settlements; at most 2 of 200, and none that has three or more standing settlements |

**Cost and size.** `generate` at 1024, seed 42: at most +0.2 s against 0.62.0 (every eligible candidate may now be composed); `MatterIndex::load` at most 80 ms beyond its indexes; the world file at most +20 KB at the median.

**Calibration.** One census with the starting values, then **at most three sweeps**, over the knobs in this order; a miss after the third is reported, not looped on:

1. `base` of `realm_besieged` and `old_enmity` (MS5).
2. `deaths_cap`, `deaths_div`, `recent_cap`, `recent_window_years` (MS6, MS7).
3. `sides_margin` (MS1).
4. The thirteen older `base` values (the 30% bound), then `worthy_score`.
5. `besieged_min_lost`, `enmity_min_wars`, `keys_bound_max`.
6. `dark_reach_cells` only when the census shows step 4 giving more than half of the dark sides (the nearby cult is then crowding out the parties with a grievance) or MS15 holding no `unleash` ending; `rumours_per_side` is not swept.

The sweeps run the Python reference on stored worlds, as 09b's did; the final values are confirmed with the engine on all 200.

### 23.1 Measured after round 1 (calibration report; L-E20 to L-E25, L-E29)

Seeds 0 to 199 at 1024, the calibrated bases of 14.1, engine and reference agreeing row for row on all 200. Three sweeps were used. These figures are **before round 2**; validation states them again after it.

| # | After round 1 | Verdict |
| --- | --- | --- |
| MS1 | two-sided 200 of 200; `side_pass` 1 in 12 worlds (6%); two-sided through the dark side alone: 4 by `matter_side.rule` (70, 92, 119, 187; the calibration wrote 5, L-E29) | met |
| MS2 | endings median 3, min 2, max 4 (two endings in 54 worlds) | met |
| MS3 | both first sides voiced in 182 worlds (91%); 86% on the holdout seeds 200 to 299 | met narrowly, accepted as measured (L-E22) |
| MS4 | witness rows with stance 0: 7%; an uncommitted realm or order in 106 worlds (53%); 48% on the holdout | met narrowly, accepted as measured (L-E22) |
| MS5 | largest share 24% (`old_enmity`, 48 worlds); ten kinds in at least 4 worlds; `realm_besieged` 25, `blighted_land` 2; 118 worlds change kind against 0.62.0 | met |
| MS6 | newest event older than E − 500 in 10 worlds (5%); oldest seed 105 | met |
| MS7 | thin scourges 5; `n_d` median 4238 | met, at the bound |
| MS8 | no world without a key of reason 1 to 5; reason 8 on 172 of 821 keys (20%) | **accepted miss (L-E21)**: a value reaches 15% only with twelve keys a matter; the rule of 12.2 with 09b 10.2 steps 2 and 3 stands in the way (29) |
| MS9 | full lesser matters median 3; at least one in 188 worlds (94%), all 188 linked; none in 12 worlds, the same twelve as at 0.62.0 (L-E27) | met |
| MS10 | at large 32.5%, contained 32%, unredressed 35.5% | met |
| MS11 | no repeated title; `title_fallback` 0 | met |
| MS12 | side richness median 16; poorest seed 42 (10). Poorest by GM12: seed 87 (16), then 60 and 152 | met |
| MS14 | invariants 2 to 22 hold in 200 worlds | met |
| MS15 | great matters of kind 1, 2, 3 or 5: 43; with a dark side 25 (DARK step 1/2/3/4: 3/6/15/1); `unleash` an ending of the great matter in 21 worlds and of some matter in 103 (L-E24: no change; the critic judged it not too frequent) | reported |
| MS16 | `rumour_towns` ≥ 2 in 200 worlds, median 4 | met |
| — | the fallback side: in no matter of 300 worlds (L-E23) | fixtures only |

The world critic's counts of the same worlds, which round 2 answers: an actor favours the ending in which it or its realm loses in the great matter of 9 worlds and some matter of 28; two endings of one outcome and object in 30 great matters; 88 endings of great matters favoured by no one (`reconcile` in 60 of 65, `destroy` in 28); the first side without a voice in 13 great matters; last refuges that store 3 or 4 events (seeds 16, 60: 3; 48, 75, 87: 4).

### 23.2 Targets of round 2 (r3)

Same worlds and data. Every bound marked † is a starting bound: the reference's census after round 2 is reported against it, and a bound that the stored history cannot meet is restated as measured with the reason, not forced.

| # | Target | Bound | Floor, and what is reported |
| --- | --- | --- | --- |
| MS17 | **no actor against the record** (F1, F10) | invariants 23 and 24 hold in every matter of every world: **0 worlds** with an actor that favours an ending naming it or its realm the loser; 0 with a realm of V⁺ on a side that profits by the dark thing; 0 with a parted pair on one side; 0 with a caster-out on a side that would hold or loose the relic | hard. Reported: actors the bars moved, by bar, and how many went to another side or became uncommitted; for seeds 15, 22, 56, 70, 119, 187 the actor the critic named and what it now is; the nine worlds 0, 4, 15, 45, 47, 89, 109, 151, 195 |
| MS18 | **duplicate endings** (F2a) | great matters with two endings of the same outcome and equal object whose gainers are allied (0): at most 2 of 200 †, each one kept by the guard or by test 1 of 9.2.2 and listed by seed. All duplicates, rival claimants included: reported, expected at most 20 † (30 after round 1) | seeds 183 and 21: the sides and co-leads stored |
| MS19 | **endings with an advocate** (F2b) | of the great matters' endings: `reconcile` favoured by no one in at most 50% † of them (92% after round 1); `destroy` favoured by no one in at most 15 great matters † (28); all outcomes together at most 45 † (88) | every unfavoured `reconcile` or `destroy` ending is one for which no candidate of 10.3 qualifies (hard, invariant 26); seed 14: its advocates by name |
| MS20 | **a first side to meet** (F6) | the first side has no voice in at most 6 great matters † (13). MS3 is measured again, expected at least 93% | the worlds left, by seed, with the lead and why no candidate of 11.1.1 held; seed 42: the voice stored |
| MS21 | **last refuges gathered** (F5) | great matters of kind `last_refuge` with fewer than 6 stored events: at most 3 †; their median at least 8 † | seeds 60 and 87 store at least 6 events each, and the war declaration and its end are among them (invariant 27); where a last refuge has no foe or W is empty, said by seed |
| MS22 | **nothing else moved** | invariant 28. The great matter's kind differs from round 1 in at most 10 worlds †, each listed with the candidate whose two-sidedness or floor result changed | — |

**Measured again**, because rows they read move: MS1 (the 95% bound binds; a world that turns one-sided is reported to the lead before pins), MS2, MS3, MS4 (uncommitted actors rise), MS5, MS9 (links through new actors), MS12, MS15 with the count of L-E29, MS16 (courts of borrowed voices), GM5, GM6, GM9 and GM12 of 09b. MS6, MS7, MS8, MS10 and MS11 are measured too and expected equal, but for the worlds of MS22 and, in MS6, the last refuges (their newest stored event may be newer).

**The poorest world.** As MS12, and besides: the calibration reports seeds **87, 60, 133, 122 and 160** each by title with kind, sides and co-leads, voices, endings with who favours each, stored events and uncommitted actors, before and after. Seeds 133, 122 and 160 are expected to gain little: what they lack is a kind (Q-P6-09e-9).

**Calibration of round 2.** One census with the reference. No value is expected to move, since no score moves. Only if MS1, MS3 or MS5 fails: at most two sweeps, over `sides_margin` first and then the `base` values; a miss after the second is reported, not looped on. The engine confirms the final rows on all 200 (`check-world --cli`, 0 differences).

## 24. Tests, reference and golden values

**Reference.** `worldgen/tests/reference/p6_09b_matter_reference.py` is **extended in place** to the stage at 0.63.0 (one stage, one reference), written from this spec alone: K14, K15, 4.3, 5, 6, 7 to 12 (9.6 and 12.5 included). Its commands gain `sides` (the sides, endings, stances and rumours of every matter of a world, the dark side with its DARK step) and the census rows of 23 (MS15 and MS16 among them). Gate: `check-world --cli` with 0 differences on 30 worlds at 1024 and 10 at 512 before any shipped-world line is recorded.

**Hand fixtures.** `worldgen/tests/data/matter/grids.txt` keeps its grids; its grid `base` also sets `sides_margin=0 deaths_cap=0 recent_cap=0` and both new kinds `enabled=0`, so every hand-worked `expect` line on score and choice stands; `expect` lines on rows that 7 or 12 change (actors, keys, places) are worked again by hand and listed in the tests notes. New file `grids-sides.txt`, each grid worked by hand before the reference runs:

- `k14-besieged` (eligible; lost one short; the share one short; a retaken town not counted; a secession counted; a monster foe), `k15-enmity` (four wars; three; excluded by an eligible K8; at peace is state 2);
- `score-deaths`, `score-recent` (each at its cap, at zero, one year inside and outside the window);
- `choice-sides` (p₀ two-sided; a two-sided candidate inside the margin; one just outside; none; a two-sided candidate that fails the floor is never taken), `ladder-2-years`;
- `x-wider` (one grid per line of 4.3; a blight that passes the floor and is taken);
- `actors-new` (each of steps 4 to 9; each cap; a keeper that does not change the keys);
- `stance-<n>` for the tests 1 to 8, each with one actor that holds and one that fails by one row; the priority of two tests on one pair; a vassal aggrieved by each of the three clauses;
- `sides-k01` … `sides-k15` (each line of 9.2, each sub-rule of 9.1 with its tie-break, a skipped lead, `sides_max`, the fallback, `sideless`);
- `dark-k01`, `dark-k02`, `dark-k03`, `dark-k05` (each step of DARK alone and the earlier step winning over the later; each tie-break; a contained thing gives `unleash` and one at large `keep` or `possess`: a sealed horror, an awake one, a relic in state 1 and in state 2, a scourge awake and asleep; no evil party: no side of rule 11 and no ending of outcome 12; a realm of camp 0 or 1 at enmity with a victim is not taken; an evil realm that is itself in V is not taken; an ended cult and a cult of a good god are not taken; a cult one cell inside and one outside `dark_reach_cells`, and the step off at 0; the slot kept at `sides_max`; a FAITHFUL or SHIELD line that would name the dark lead; a kind outside the four never has a dark side; the dark side making a matter two-sided; the loser of `unleash` by each clause);
- `rumours` (each source; a ruined seat falling to the nearest standing town; a region court; the border town with an equal-distance tie; a cult's hidden town; a settlement shared by two sources stored once per side and once more for another side; `rumours_per_side` 0, 1 and 3; a side with no opener; the approach as a side's only row; a matter with no approach; `place` linked and 0; the pointer of each source; a lesser matter's rows; `matter.rumours` and `matter.rumour_towns`);
- `opposed` (every pair of the table, the four `unleash` pairs among them, and one pair outside it; `unleash` against `reopen` and `keep` not opposed; equivalent and unequal objects);
- `endings` (each outcome's gainer, loser and seal; a ★ extra; extras only below two; `endings_max`; an actor of side 0 favouring an ending);
- `voices` (ruler, master by 136 and by 140, a dead master, a cult founder, a figure lead, a god), `service-<n>` for 0 to 7;
- `keys-reason` (each reason; the first of two; a near great key refused above the floor), `links` (each tie; tie 1 hiding tie 3), `titles-sides` (the new forms; the genitive rule and its second walk).

**Golden files.** `p6-09b-matter.txt` is re-recorded from the reference (its lines move with the rules; L-M1 does not apply to it). New `worldgen/tests/golden/p6-09e-sides.txt` (from the reference: the fifteen kinds' data, the 47 fields, `MATTER_OPPOSED`, every grid of `grids-sides.txt`, the reader cases, and for shipped seeds 0 to 4 at 512 and 0, 1, 7 and 42 at 1024 the hash of each of the twelve tables, of the block and of the dossier skeleton). New `p6-09e-identity.txt` (21). The pins and data-root copies move as 14.1.

**CTest entries** (new, each with its own `SHARD` line; the six entries of 09b 23 keep their names and move with the goldens):

| Entry | File | Holds |
| --- | --- | --- |
| `worldgen-tests-matter-sides` | `derive_matter_p609e_test.cpp` | data and tuning of 14 (the `endings_max` load check); schema 38, the tables and codes; GM9, GM10 and the widened GM0 to GM8 by corruption (for GM10: a ruined rumour settlement, a repeated (`side`, `settlement`), a row for a side without opener, a wrong pointer, a wrong `place`, a second side of rule 11, a dark lead of a good god, a want 12 on another side); report v23 lines and the dossier blocks on fixtures |
| `-matter-dark-rumours-unit` | `derive_matter_p609e_dark_unit_test.cpp` | the grids `dark-*` and `rumours` of `grids-sides.txt`; `dark_side` and `heard_in` of the index |
| `-matter-sides-unit` | `derive_matter_p609e_unit_test.cpp` | the other grids of `grids-sides.txt` through `derive_matters` and `matter_candidates` |
| `-matter-sides-golden` | `derive_matter_p609e_golden_test.cpp` | `p6-09e-sides.txt` |
| `-matter-sides-property` | `derive_matter_p609e_property_test.cpp` | invariants 12 to 22 by an independent scan, shipped seeds 0 to 9 at 512, threads 1 and 4; identity (21) on seeds 0, 1 and 42 at 512 |
| `worldgen-tests-slow-matter-sides` | the `*-slow` suites | identity and invariants at 1024, seeds 0 and 7; one witness world for each new kind, for a side of rules 3, 4, 5 and 11, for an `unleash` ending, and for a one-sided world, as far as seeds 0 to 199 hold one |
| `worldgen-cli-tests-matter-sides` | `cli_matter_p609e_test.cpp` | `report` v23, the dossier's new blocks (`rumours:` and the dark party's tail among them), the four new `hash --detail` lines |

New tests read the real `game/data` (`chrono_test::shipped_061()`).

**Hash case**: `p6-sides-1024`: a default seed whose great matter is two-sided with at least three sides, a voice for each of the first two, a side of rule 3, 4 or 5, an uncommitted actor, a link, a key of reason 1 to 3 and rumour rows of sources 1 and 2; when no seed holds all, the one holding the most, the rest named by validation. A second case **`p6-dark-1024`**: a default seed whose great matter has a side of rule 11 that wants `unleash`; when seeds 0 to 199 hold none, one with a dark side at large, or with `unleash` in a lesser matter, and validation says which. `p6-matter-1024` stays.

**Work split.** Engineer: 3 to 18 but the reference. Test writer: the reference, `grids-sides.txt`, goldens, entries. Validation: the identity golden, the census and calibration of 23, the two hash cases, the pins. Viewer engineer: 19. Determinism auditor: 22 and A2. World critic: the dossiers of the seven evidence seeds and thirteen more, at least three of them with a dark side, answering: is the matter the one a reader would name; are the sides real parties with wants a reader finds in the history; is any side or ending false to the record; is the dark party one a reader would believe wants the thing loosed (step 4 above all); do the rumour settlements point a traveller the right way; can a line of more than fetch steps be written from each dossier.

**Order of implementation.** 1 identity golden and the starting census (validation, test writer). 2 schema 38, data, tuning, empty new tables; gate: identity. 3 K14, K15, 4.3, 5; gate: reference agreement on candidates, 30 worlds. 4 actors, stances, sides with the dark side, endings, voices (7 to 11). 5 the choice (6). 6 keys, links, rumours, titles (12, 13). 7 reader, reports, CLI. 8 calibration, goldens, hash case, viewer, audit, critic.

### 24.1 Round 2 (r3)

**As built after round 1.** The reference and the engine agree on 200 of 200 worlds at the calibrated bases. Witness seeds for the tests are the calibration's (L-E25; 23.1 and its section 5.1): per kind the great matters taken as first candidate by the widest margin (`hoard_regalia` 164 and 19, `blighted_land` 10 and 152 have two each); the ladder world 123; a dark side on the great matter 21 and 137; DARK step 4 alone 133; `side_pass` 1 seed 95. Validation's hash cases take seeds 123, 38 and 21 into account (L-E28).

**Reference.** `p6_09b_matter_reference.py` is extended in place, from this revision alone, with 0 (the five new words), 4.3.1, 7.2 step 10, 8 (the amendments), 9.2.1, 9.2.2, 9.5 and 9.5.1, 10.1, 10.3, 11.1.1 and the court of 12.1. Its `sides` command prints per side its co-leads and whether its voice is borrowed (and by which row); per actor its route, the bar that moved it (B1 to B4) and whether 10.3 made it an advocate; per K6 matter the step of 4.3.1 that took each stored event. Its census gains MS17 to MS22 and the five seeds of 23.2. Gate as before: `check-world --cli` with 0 differences on 30 worlds at 1024 and 10 at 512 before a shipped-world line is recorded, then on all 200.

**Hand fixtures**, new grids in `grids-sides.txt`, each worked by hand before the reference runs; each rule has one case that holds and one that fails by one row:

- `bar-loser` (B1): the holder of the heart on a `possess` side becomes uncommitted and wants `keep`; a figure and an order whose realm is the loser; an enemy with two opposed sides, barred from the first, goes to the second; barred from both: side 0; a lead, a voice and a god are not barred.
- `bar-wronged` (B2): a `war` row and an `enmity` row in force with the lead; with a co-lead; a sack of X by the lead's realm; the same sack outside X (no bar); the sack set aside by a newer alliance and by a newer vassal bond, and not by an older one; a past `war_declared` alone (no bar); a realm of V on the dark side, on a `keep` (8, m) side, on a side of rule 3; a realm in V⁺ only through a 25, a 22 and a 120; a kind outside the four (clause b never holds).
- `bar-parted` (B3 and test 5): a vassal freed by a 126; a 125 with the bond ended; a 125 with the bond still in force (not parted, aggrieved); a newer alliance (not parted); an older alliance (parted); the 128 clause of test 5 void for the pair in both directions; the freed realm wants `throw off` (10.1 row 2) and favours that ending when one is stored.
- `cast-out` (9.2.1, B4): a.`civ` = K(a) leads `destroy`, no `recover` side and no `recover` ending; a.`civ` ≠ K(a): both sides; a later 115 or 112 by k, and k holding it again: K(a) = 0 and the lines of r2; k not live; K(a) as a non-lead actor kept off `recover`, `possess`, `keep` and `unleash` and wanting `destroy`.
- `merge` (9.2.2): two allied leads with one want and object become one side with a co-lead, one ending, renumbered `seq`; allied by an `alliance` row, by a vassal bond, by an order and its realm, by an event of X; equivalent but unequal objects (no merge); different wants; at enmity; parted; the dark side as s and as t (no merge); the holder clause of test 3; the guard (two allied `possess` leads that are the only two sides stay two); three sides of which the last two merge and the matter stays two-sided; three allied leads into one side; an actor allied with the co-lead only is on the merged side; the co-lead's stance by each of tests 1, 2, 5 and the default.
- `advocate` (10.3, 10.1 rows 5 and 7): a realm that refused, already an actor (10.1 row 7); one that is no actor, added at step 10; two candidates and the order between them; one at enmity with a party (passed over); the trade-with-both candidate; a hunting order and a hunting realm for `destroy` (8, m); K(a) for `destroy` (10, a); a candidate whose stance gives it a side (passed over); an ending already favoured (nothing added); one advocate not taken for two endings; the floor test not counting step 10.
- `voice-host` (11.1.1): an order with a dead master takes the ruler of S(o); of o.`civ` when S(o) is 0; a co-lead's ruler before the host's; a ruler that is already the voice of its own realm's side is passed over (pass 1 before pass 2); a cult taken in by a 107; turned on by a later 108 (no voice); a hidden cult no realm took in; a god lead (no voice); the court at the host's seat and the rumour of source 1 there; stance 9 for a borrowed voice that was already an actor.
- `k06-wars` (4.3.1): a foe with two wars: the last war's declaration, end and takings by the order of step 1; battles taken when takings are fewer than two; the cap of four events of step 2; the rest by salience; `events_max` reached inside step 1; no foe and an empty W; the score equal with and without W; an actor's `event` read from W.
- `stance-7-route`: a hunter with a `destroy` side; with a `recover` side only (uncommitted, wants `destroy`).
- `wording` (18.1, in `derive_matter_p609e_test.cpp` and the CLI test, on fixtures): one line for each of W1 to W7, with the K9 and the other form of W1, both tails of W3 for each object type, both forms of W4, a sleeping and a waking monster for W5.

`expect` lines of the grids of round 1 that the rules above change (routes of stance 7, sides that merge, K3 with a 119) are worked again by hand and listed in the tests notes; a grid that is to keep its round 1 rows says why.

**Property tests.** Invariants 23 to 28 join `derive_matter_p609e_property_test.cpp` by an independent scan (invariant 23 is the rule-1 invariant: it reads `matter_actor`, `matter_side`, `matter_ending`, `relation` and `event`, and does not call the stage's bar code). Invariant 28 is checked by the reference's census, not by a C++ test (it compares two builds).

**Witness worlds of round 2** (slow suite, 1024; each asserts the named fact, not a row hash):

| Rule | Seeds | Asserts |
| --- | --- | --- |
| F1, B1 | 15 | the home realm of the heart region is on neither side and favours no ending that names it the loser |
| F1, B2 | 22, 70, 187, 119 | the realm the critic named is not on the bearer's or the dark side |
| F1, B3 | 56 | the freed realm is not on the overlord's side |
| F10 | 70 | the caster-out leads or favours `destroy`; no `recover` side is led by it |
| F2a | 183, 21 | no two stored sides with the same want, equal object and allied leads; a side with a co-lead exists |
| F2b | 14 | the `reconcile` ending has a favouring actor that is a realm of an `ally_refused` |
| F6 | 42 | side 1 has a voice, the ruler at E of the order's host |
| F5 | 60, 87 | at least 6 stored events; a `war_declared` and a peace, truce or `war_won` among them |

A witness seed whose great matter is no longer the kind the critic read is reported and replaced by validation with a seed that shows the same rule.

**Goldens.** `p6-09b-matter.txt` and `p6-09e-sides.txt` are re-recorded from the extended reference after the gate; the grids above join `p6-09e-sides.txt`. `p6-09e-identity.txt` is not touched. No pin of the content hash moves unless 23.2's calibration changes a value.

**CTest entries.** No new entry: the new grids run in `worldgen-tests-matter-sides-unit`, the wording in `worldgen-tests-matter-sides` and `worldgen-cli-tests-matter-sides`, the invariants in `-matter-sides-property`, the witness worlds in `worldgen-tests-slow-matter-sides`. If `-matter-sides-unit` passes 600 s on `linux-clang-asan`, the grids `bar-*`, `merge` and `advocate` get their own file and `SHARD` line, `-matter-round2-unit`.

**Work split and order of round 2.** 1 test writer: the reference and the grids, the census of 23.2 on the 200 stored worlds, reported before the engine changes. 2 engineer: the rules, from this revision alone; gate: reference agreement on 40 worlds. 3 calibration check (23.2), at most two sweeps. 4 goldens. 5 determinism audit of the change. 6 the world critic reads again the worlds it named (15, 22, 56, 70, 119, 187; 183, 21; 14; 42; 60, 87; and 133, 122, 160 for the floor). 7 validation.

## 25. What the runtime may assume (amends 09b 25)

- Every matter has at least two endings; an ending says, in codes, what is done to what, who would hold it, who loses and whether something is sealed or loosed. The record does not say which ending is good, and it does not say that an ending can be reached only through its side.
- A side has a lead and a want that are facts derived from the stored history at E. Its voice is a living figure the player can meet. `open_type` 3 or 7 means the side opens by standing with that realm or order, earned as design 9 earns it; 6 means one person must be won over; 0 means the side cannot be joined (a monster, a god with no faithful).
- `service` is a hint of what that realm or order would value first. It is not a quest and may be ignored.
- An actor of side 0 is uncommitted: its stance says how it stands, and no stored fact puts it on a side.
- (r3) No actor stands on a side whose ending names it or its realm the loser, on the side of a realm it is at war or enmity with, or on the side of an overlord it broke free of. An uncommitted actor with an `ending` favours that ending without a side: where the ending has `side` 0 it is the ending's advocate, and the runtime may let its ruler speak for it (no voice is stored for it). A side may have co-leads (`MatterSide::co_leads`); they stand with the lead and share its ending. A side's voice may be the ruler of the realm that hosts its order or took in its faith; the opener is still the order or the faith.
- **Rumours.** `matter_rumour` lists the settlements where talk of a matter or of one side can be heard, all standing at E, and what each points at: the realm, order, faith or person to seek out, the thing the side wants, or the heart. Every side that can be joined has at least one. Who in the inn or pub says it, in what words, at what price and how garbled is the runtime's; it may also let the talk spread further, and it may still never announce the matter. No informant is stored.
- **The dark side.** A side of `rule` 11 is a cult of an evil god or a realm of an evil people that would have the matter's horror or relic loosed or kept loose. It opens, speaks and is heard of as any side. Its ending `unleash` has `seal` 2 and names who gains and who loses. An `unleash` ending exists only where history holds such a party; the record still does not mark an ending good or evil.
- The record still scripts no step, reward or deadline (09b 25), and the game still never announces the matter.

## 26. Decisions taken

- D-1 The stage is not split: `matter` is amended (3).
- D-2 Stances, wants, outcomes and rules are compiled codes; data holds per kind what P6-09b held (14.1).
- D-3 Two stances beyond the critic's eight: `speaks for` and `patron of`; one want beyond its ten: `reconcile`, for wars and enmities.
- D-4 A want has an object; "opposed" needs equivalent objects, the subject and the heart counting as one prize (0, 9.4).
- D-5 `witness` stays a role and is split by stance; a witness with no stance is kept and measured, not dropped (8).
- D-6 The preference for two sides is an ordering rule within a score margin, applied after the floor test, never a reason to widen or to enter the ladder (6.2; L-B3 kept).
- D-7 The floor counts actors other than voices (6.2).
- D-8 K15 gives way to an eligible K8 of the same pair; K8 gathers the pair's earlier wars (4.2, 4.3).
- D-9 The choice of lesser matters is not changed to force links; a full lesser matter needs three events (6.4, 12.4).
- D-10 Keepers are added after the keys and do not change them (7.2).
- D-11 R6's second half is taken as an order within ladder step 2 (6.3).
- D-12 K11 may be the great matter once 4.3 gives it events (L-B14 lifted).
- D-13 The service table puts work unrelated to the matter first (11.2).
- D-14 F8 is taken in part: one form changed and the genitive rule (13).
- D-15 The reference is extended in place; `p6-09b-matter.txt` is re-recorded from it (24).
- D-16 Great-dungeon ties and strongholds do not read the new roles; the hook tie 2 does (7.2).
- D-17 (r2) Rumours are a table of their own, `matter_rumour`, not columns of `matter_side`: a side has up to three and the matter has one of its own. The approach town is linked through `place`, not copied (12.5).
- D-18 (r2) A side with no opener gets no rumour row; a rumour points at somebody to seek or something to find (12.5).
- D-19 (r2) `unleash` is a new want and outcome code (12) used only for a thing contained at E; a dark party of a thing already loose takes the existing `keep` (monster) or `possess` (relic). `reopen` was not reused: its object is the heart and its holders are the hold's own people (9.6).
- D-20 (r2) The dark side has one rule code (11) whatever step of DARK found it; the step is recomputed by the reader and reported by the reference, not stored (9.6).
- D-21 (r2) A dark side exists only in kinds 1, 2, 3 and 5. K6's foe that would finish a people, K10's hidden evil faith and K4's hoard keep their r1 lines; K12 with a living inhabitant is left (29).
- D-22 (r2) "Evil" is `camp` 2 of the god or of the realm's race and nothing else; a cult near the heart with no grievance counts (step 4), bounded by `dark_reach_cells` (9.6).
- D-23 (r2) The dark side keeps a slot under `sides_max` and `endings_max` ≥ `sides_max` is checked at load, so neither cap can drop it (9.2, 10.2, 14.2).
- D-24 (r3) The bars are tests on a placement, not new stances: a barred actor keeps its stored stance and loses the side. No stance code is added (9.5.1).
- D-25 (r3) A past war alone bars nobody; a war or enmity in force, a sack within the matter's events, a broken vassal bond and a casting out do. A newer alliance or bond in force outweighs an older sack or parting (0, 9.5.1).
- D-26 (r3) The caster-out leads `destroy` in place of `recover`; nobody inherits the `recover` line (9.2.1).
- D-27 (r3) Merged sides keep the earlier side's row; the co-lead is an actor and is not marked in a stored column. The merge runs after the cap and never costs a matter its second side (9.2.2).
- D-28 (r3) An advocate is an uncommitted actor with the ending's want, in the columns as built; at most one is added per ending; advocates do not count toward the floor (10.3, 6.2).
- D-29 (r3) A borrowed voice changes who speaks, not what opens the side (11.1.1).
- D-30 (r3) K6's gathered wars do not enter its score, so the calibrated spread of kinds stands and the worlds the critic read keep their matter (4.3.1).
- D-31 (r3) The wording faults are fixed in print only; `seal` and `state` are stored as at round 1 (18.1).

## 27. Questions for Paul

All eight were decided by Paul on 2026-12-27, each as recommended; the body of the spec is that decision. The questions and recommendations stand below for the record.

- **Q-P6-09e-1 How strongly should the choice prefer a matter with two sides?** As specified a two-sided candidate is taken ahead of a one-sided leader when its score is within 400 of it; calibration may widen that. The other way is strict: any worthy two-sided matter beats any one-sided one, however large the one-sided story. *Recommendation:* the margin; strict preference would put a small feud above a dragon that emptied a realm. **Decided (Paul, 2026-12-27): the margin. "I agree, variety is good."** (6.2)
- **Q-P6-09e-2 May a world's great matter stay one-sided when its history holds no second side?** The target is two sides in at least 95% of worlds, every exception named by seed. The critic's bar is every world. *Recommendation:* allow up to 5%; the generator never invents a party that history does not hold, and such a world still has two endings and a side to join. **Decided (2026-12-27): agreed; up to 5%, each named by seed.** (MS1)
- **Q-P6-09e-3 The hold that sealed a horror is stored as wanting its delvings reopened,** against the order or ally that keeps the gate, when the seal took a mine with it. *Recommendation:* yes; it is the critic's reading of seed 125 and gives a sealed horror something to decide. The other way stores the hold as a keeper of the seal and leaves most sealed horrors one-sided. **Decided (2026-12-27): agreed; the hold wants its delvings reopened.** (9.2 K2)
- **Q-P6-09e-4 A "shielded" realm.** A realm the monster never struck, at war or in enmity with those it did, is stored as wanting the monster kept. History records the wars, not the wish. *Recommendation:* store it, with its rule code, so a quest writer can present it as a temptation the realm may take or refuse, not as declared policy. **Decided (2026-12-27): agreed; stored with rule 4.** (9.1 SHIELD)
- **Q-P6-09e-5 A god's side.** Gods do not act in the present (design 9), so the side of a god that loosed a monster is led by its living cult; with no cult the side is stored but cannot be joined and does not count as a second side. *Recommendation:* as specified. **Decided (2026-12-27): agreed.** (9.1 FAITHFUL, 11.1)
- **Q-P6-09e-6 Who first tells the player.** The stage stores, per side, the realm or order whose standing opens it, its ruler or master as voice, and a service it would value; it stores no person at the approach town. *Recommendation:* store no informant; rumours start at the approach town as before, and the runtime picks who talks there. The gate "do some work first" is the side's service. **Decided (2026-12-27): "Agreed, maybe with some rumors to be heard in an inn or pub to point the player towards the right direction."** No informant is stored; r2 stores the rumour settlements of the matter and of each side and what each points at (12.5, `matter_rumour`, MS16).
- **Q-P6-09e-7 Peace as an ending.** An open war and an old enmity store an ending in which the two realms are reconciled, favoured by realms allied or trading with both. *Recommendation:* yes; it is the one ending in which no realm loses, and it gives a line of persuasion with no fetch step. **Decided (2026-12-27): agreed.** (10.2)
- **Q-P6-09e-8 Dark endings.** Stored endings include ones in which the dark side gains: a seal broken to loose a horror on an enemy, a cult taking its god's relic, a people finished off. *Recommendation:* store them; design 9 lets the player break what is contained by choice, and competing choices need a real other side. The record does not mark an ending good or evil. **Decided (2026-12-27): "Agreed and the goal of an evil version of the great matter might be to unleash it, maybe given by an evil god cult or goblins."** r2 adds the dark side: where a horror or relic is contained or could be, the cult of an evil god or a realm of an evil people at enmity with the victims is a side of its own with opener, voice, service and rumour settlements, and its ending is `unleash` when the thing is contained (9.6, MS15).

Points r2 left to the lead's judgement were ruled: step 4 of DARK stands (L-E3; it alone makes the second side in one world of 200, seed 133); the dark side counts toward two-sidedness (L-E2).

**Open (r3):**

- **Q-P6-09e-9 A kind "a realm divided"?** (L-E27; the critic's F4, R6.) Twelve worlds have no lesser matter, the same twelve as at 0.62.0 (34, 41, 43, 53, 72, 108, 122, 123, 133, 160, 178, 197). Three of the dullest (133, 122, 160) hold a realm split by a disputed succession within about 150 years (`succession_disputed` with a `new_realm`, `civ_seceded`), which no kind covers. A fourteenth regular kind would make the two halves its sides, each with a ruler, a claim and a seat. It is a design change (design 5 lists the kinds by example) and moves the choice in every world. *Recommendation:* add it in P6-10 with its own spec section, calibration and a target that every world has a lesser matter; not in this stage. The row goes into `docs/questions-for-paul.md`.

## 28. Not found stored, and points for the lead

**Facts this spec could not find stored** (each with the reading taken):

1. **Who fought a blight.** No event names a realm or figure acting against a blight; 4.3 gathers what it took and the caster's life only.
2. **A realm's wish about a monster.** Nothing records that a realm profits by a monster; SHIELD infers it from wars (Q-P6-09e-4).
3. **The settlements of a secession.** `civ_seceded` stores a count (`settlements`), not the settlements; K14 adds the count.
4. **The master of an order at E.** No relation row holds it; M(o) is read from the events 136 and 140 and `figure.status`. The engineer confirms it equals `OrdersSubsystem::master_of` at E on 30 worlds.
5. **Standing.** No stored value says what service a realm rewards; 11.2 is a hint from hooks and grievances.
6. **The giver types of `quest_hook`.** This spec did not read P6-07 5.3 in full; the engineer confirms that the four cases of "a hook of the opener" (11.2) are the giver types that occur and reports any other.
7. **The unit of `land_mark.radius`** is taken as cells (4.3); the engineer confirms in `marks.cpp`.
8. **`ally_refused` and `ally_withdrew` roles** are read as `ally` (who refused) and `partner` (who called); `alliance_spurned` (76) is not used because the catalogue does not say who spurned whom by role alone.
9. **Rumours.** No table of an earlier stage stores where anything is rumoured: the specs of P5-07, P5-08, P6-07b and P6-09b use the word only for what the runtime does (design 5, "Rumours carry the hooks"), and `quest_hook` has a `settlement` for the hook's place, not for where it is heard. The one stored fact is the approach town (`matter_place` role 2), which 12.5 links to and does not copy.
10. **"Evil".** The stored fields are `god.camp` and `race.camp` (0 good, 1 neutral, 2 evil; P3-03, P5-08). No realm, faction, monster or figure has an alignment of its own, and `race_relation.disposition` is between two peoples, not a moral standing. Reading: a god is evil by `god.camp` 2, a realm by the `camp` of its race, a cult by its god; a realm of a good or neutral people is never a dark party, whatever its wars (it may still be a shielded realm, rule 4).
11. **A monster asleep.** `monster_block` prints `awake` or `asleep` (P6-09a 18); this spec did not read which `monster.status` code that is, nor whether a K5 monster can be asleep at E in a default world. The engineer confirms the code and reports the count; when no scourge is ever asleep at E, K5's dark side always wants `keep` and the row of 9.6 stays for the fixture.
12. **A wish to loose a horror.** No event records a cult or realm seeking to free a monster or a relic. DARK infers it from the god's camp, a grievance, an enmity or nearness, as SHIELD infers a realm's profit (item 2).
13. **The form of a `matter_place` row.** `place` of a rumour row is defined by the place's form and settlement (12.5); the engineer maps that to the columns of 09b 9.2 and reports if a form-1 place does not carry its site's settlement.

**Confirmed by the build** (implementation notes 3; L-E4): item 4, M(o) reads the same events as `OrdersSubsystem::master_of`; item 6, the giver types of `quest_hook` that occur are 3, 4, 6 and 7; item 7, `land_mark.radius` is in cells; item 8, kinds 69 and 70 carry the roles `ally`, `partner`, `enemy`; item 11, `monster.status` 2 is asleep (1 awake), and most scourges are asleep at E; item 13, every form-1 place row carries its site's settlement; `god.camp` and `race.camp` 2 is evil.

**Readings of r3** (facts the rules of round 2 need; each is the nearest stored fact, and each is for the lead to confirm or overrule):

- **R3-1 "Sacked, slaughtered or warred on".** No event kind is named a slaughter. Read as: `sacked` (25) and `settlement_captured` (26) of the matter's X for a lead's realm; a `war` or `enmity` row in force at E; and for the dark thing V⁺, which adds to V the defenders and losers of the sieges, sacks, captures and battles of X and the realm of a `tyranny` (120). This spec did not read which event of seed 70 holds the 1,830 dead of the Court of Osmiell. The engineer confirms that the Court is in V⁺ and, when it is not, reports the event's kind and roles before the rule is built.
- **R3-2 "How recent".** No window in years is added (it would be a tuning field and a `meta` key). The bound is the matter's X, and a newer alliance or vassal bond in force sets an older sack or parting aside.
- **R3-3 A vassal that broke free.** Read as a `vassal_freed` (126) or `vassal_rebelled` (125) naming the pair with no `vassal` row in force between them at E. The value `how` of 126 is not read: however the bond ended, the realm is no longer under that overlord. A 125 whose bond still holds is the aggrieved vassal of r2, not a parted pair.
- **R3-4 The caster-out no longer wants it destroyed** when it took the relic back: read from 112 (`taker`) and 115 (`civilization`) after the 119 and from the open holding. Nothing else stores a change of mind.
- **R3-5 A stored hunter of a relic.** None is stored: an order whose 136 names an artifact is sworn to it and keeps it (K3's third line gives it `keep sealed`). The only advocate of `destroy` (10, a) is the caster-out.
- **R3-6 Who hosts a body without a speaker.** An order: the `serves` row (S(o)), else its `civ`. A cult: no host relation is stored and no present leader (only `founder`); read as the realm whose latest event about the cult is its adoption (107) or its change of faith to it (130, role `faction`). The engineer confirms that `faction` of a 130 is the faith taken up and `former` the one left; if not, row 4 of 11.1.1 uses 107 alone. The critic's R5 "a cult's present leader" cannot be met from stored rows (29).
- **R3-7 Ties to both sides** (the `reconcile` advocate): read as an `alliance` or `trade` row in force at E with both parties, as 10.1 already read it. A dynastic tie between realms is not stored as a relation.
- **R3-8 The wars of a people and its foe.** Read by participants: an event of the listed kinds naming the foe and any realm of the race, ended realms included. A war in which the foe fought only as an ally is therefore gathered when a battle names both; a `war_declared` between two other realms is not.
- **R3-9 A co-lead has no stored mark** (9.2.2). If the lead wants one in the world file, it is a new code in a stored column (a role 15 `co-lead`) and bumps the schema (FA-03a R-g7); this spec does not ask for it.

**Points of r3 for the lead.**

- **Schema 38 as built is unchanged by r3**: no column, table, code, tuning field or `meta` key. New *uses* of existing codes: an actor of `side` 0 with a want `reconcile`, `destroy` or `throw off` and an `ending` (advocates, 10.3); a `matter_side.voice` that is no ruler, master or founder of the lead (11.1.1); a role-5 actor row after the voices (step 10). The proposals entry for schema 38 gains one line on these; no new entry is needed for the schema.
- **Three choices this revision made that the lead may want the other way**: (1) K6's gathered wars stay out of the score (D-30); putting them in is one line of 4.3.1 and costs a recalibration of `last_refuge`. (2) A barred ally (stance 1, 3, 5) becomes uncommitted and is not sent to the opposing side (9.5.1). (3) A hunter (stance 7) no longer joins a `recover` side (9.5).
- **Proposals entries to file** (this agent edits only the spec): "Design 5: no party of a matter stands on the side that works its own loss; an ending that no side leads has an advocate where history stores one (world critic R1, R3)"; "Design 5: a kind for a realm divided by a disputed succession (Q-P6-09e-9; critic R6)"; "Design 5, Rumours: rumours stored far from the sides (critic R7), for P6-10".
- **Questions file**: row Q-P6-09e-9, open.
- **For the 3D track and the viewer engineer**: `MatterSide` gains `co_leads`; the wording functions of 17.

**Points for the lead (r2).**

- Proposals entries to file: "Schema 38: matter sides and endings (P6-09e): `matter_actor` and `matter_key` gain columns; tables `matter_side`, `matter_ending`, `matter_link`, `matter_rumour`; want and outcome code 12, side rule 11"; "Design 5: the great matter stores its sides, their wants, their voices and what opens them, and two to four endings; it prefers a matter with two opposed sides; two more kinds, a realm besieged and an old enmity"; "Design 5, Rumours carry the hooks: the settlements where a matter and each of its sides can be heard of, and what the talk points at, are stored; the speaker and the words are the runtime's (Paul, 2026-12-27)"; "Design 5 and 9: a dark side of the great matter: an evil god's cult or a realm of an evil people that would unleash a contained horror or relic, given to the player as a side (Paul, 2026-12-27)"; "Design 5, Ollie: his town is chosen and stored by the generator (Paul, 2026-12-27), in P6-10"; "Design 9, Audience and Rival realms: a side of the great matter opens by standing with its realm or order, the ruler or master speaking for it; one person to win over is the exception"; "Design 6: the version table needs row 38".
- The questions file gets rows Q-P6-09e-1 to 8 in its decided section (2026-12-27, all as recommended, with Paul's words on 1, 6 and 8), and each decision is recorded in `proposals.md`.
- `matter_candidates` with composition is the calibration's seam; the reference needs the same.
- The stage gate applies; the identity golden proves that nothing outside the matter tables moved. The world critic reads again (the history does not change, the matter does).
- `gdext-terrain-check` reads none of the matter tables; T143 does not move.

## 29. Left for later stages

- **Numbers move by one.** P6-08e (organic mood and mark edges) and P6-09c (outlaw camps) were specified against generator 0.63.0 and 0.64.0 and schema 38. After this stage they are **0.64.0 and 0.65.0**, and any schema change of theirs is **39** or later; their identity goldens are recorded from the version before each.
- **P6-09c**: an outlaw camp may become an actor of a matter (deserters of the open war, the remnant of the fallen realm, cult exiles) or the lead of a side with a person to win over; it then needs a type code for camps and a line in 9.2. If camps add hooks, `matter` still runs after `hooks`, and `matter_hook`, `service_hook` and tie-4 links move.
- **P6-10**: names for dens, prizes and chronicles (09b 29 item 11); the numeral in titles and "The Terror of …" (F8); new viewer check worlds for the witnesses of 19; `sides_margin` and the caps at 2048; the widening still unproven outside fixtures (A1); a seed with `matter.side_pass` 1 in the hash cases if `p6-sides-1024` does not hold one; a dark side for K12 when its dungeon holds a living monster; `dark_reach_cells` at 2048.
- **P6-10, Ollie** (not this stage): the design gives every world one golden doodle, Ollie, living in one town or city chosen at random, with nothing pointing the player to him. By Paul's decision of 2026-12-27 the generator chooses that settlement and stores it. P6-10 specifies the rule (a keyed draw over the standing towns and cities), where it is stored and its reader check; no rumour row and no matter table may name him.
- **P6-09c and rumours**: if an outlaw camp becomes a side's lead, 12.5 needs a seat rule for a camp (the standing town nearest it).
- **The quest stage and the runtime**: the quest lines themselves, held to Paul's direction of 1; how standing is earned and what a service costs; which ending a line allows; whether a lesser matter's sides become a line of their own; history-mode events when an ending is reached.
- **Not taken here**: forcing a link between the great matter and a lesser one; a second lesser matter of one kind (GM10's rule); stances between two non-lead actors (seed 13's two witnesses at war with each other are each stored against the leads only).

**Left by the world critic and the audit (r3; L-E26 to L-E28).** Not in round 2:

| Item | What | Where it goes |
| --- | --- | --- |
| F3, R2 | the prize of an old enmity: one region after four to eight wars, and in 13 of 48 worlds a region neither party holds. After round 2 its holder is uncommitted and wants to keep it (10.1 row 5), but is still no side. Make the holder a side (`keep`), or take a heart that one of the two holds | P6-10 |
| F4, R6 | twelve worlds with no lesser matter; a kind "a realm divided"; a god's gifts of arms stored as a tie for the dark side | **Q-P6-09e-9**, recommended for P6-10 |
| F2, the rest | two endings of which one is `keep` (29 great matters; 18 of 23 last refuges are "restore / keep"); the foe of a last refuge should want something a player can do (`destroy`, or `possess` the last town); `reopen` and `keep sealed` name no loser (29 endings) | P6-10 |
| F7, R7 | rumours that lead, not only locate: rows in towns of uninvolved realms; a pointer at a key, a voice, an uncommitted party or an advocate; a border row never pointing at a race (18.1 W2 fixes the print only) | P6-10 |
| F8, R8 | key reasons beyond ownership: "forged for" split into a lead's and a bystander's; keys tied to the want object; names for the `pz` items; and **MS8's accepted miss** (L-E21): a reason for a key that lies in a great dungeon tied to the matter | P6-10, with the names work |
| F9, R10 | an opener that is itself the choice: "against its foe" as the first service when the foe leads another side (64 sides in 58 great matters) | quest generation |
| R9 | DARK step 3 asking a tie besides enmity (nearness, or the god's cult in that realm) | P6-10 |
| R5, the rest | a cult's present leader (not stored: needs history, so a later version); a voice, court and rumour rows for an advocate; a stored mark for a co-lead (28, R3-9) | P6-10 or quest generation |
| Titles | "The Marches of the Ashes of Gragg-Krazz Pit" (125, 86), "The Terror of the Barrows of the Barrows of Sheaves" (53), 64-character feud titles (15, 49), "The Marches of X" naming no party (24 worlds), "Nond Unbound" for a sleeper (92); unnamed heart and key places ("den (si380)", 57 in 48 worlds) | P6-10 |
| Audit | the advisories of `docs/reviews/p6-09e-matter-sides-audit.md` (L-E28); A7 is settled by CI on MSVC | P6-10 |
| Unproven | the fallback side occurs in no world of 300 (L-E23): it joins the paths no default world reaches | P6-10 |
| Goldens | integration's two hand-made steps (the five `details` lines of `p4-05-browser.txt`, the empty world's 112 pages) and the four older references whose `golden --check` cannot confirm (roads, floor, prizes, hooks) (L-E19) | P6-10 |
| MS3, MS4 | met narrowly and missed on the holdout (L-E22): the kinds that are not a quarrel of realms have leads without living speakers. Round 2's borrowed voices are measured against it; what remains is restated as measured by validation | validation, then P6-10 |

## Revision notes

- r1: first version.
- r2 (Paul's decisions of 2026-12-27, Q-P6-09e-1 to 8, all as recommended): rumours (12.5, table `matter_rumour`, `rumours_per_side`, GM10, invariant 22, MS16); the dark side (9.6, want and outcome 12 `unleash`, rule 11, `dark_reach_cells`, invariant 21, MS15, hash case `p6-dark-1024`); the load check `endings_max` ≥ `sides_max`; counts moved (47 fields, 72 keys, 88 tables, twelve matter tables); "variety is good" in 6.2; section 27 decided; items 9 to 13 of 28; Ollie in 29. Section numbers unchanged.
- r3 (2026-12-27; lead ruling L-E26, a second round before validation, after the world critic's ACCEPT WITH FINDINGS). **Schema 38 as built is unchanged: no column, table, code, tuning field or `meta` key; generator 0.63.0 stays (the stage is not merged).** Rows of the matter tables move in most worlds; no score moves.
  - *Round 2 rules:* bars on where an actor is placed, B1 loser, B2 wronged, B3 parted, B4 cast out, with routes in place of "the first side" (9.5, 9.5.1; F1); test 5 void for a parted pair (8); the caster-out leads `destroy`, not `recover` (9.2.1; F10); allied leads with one want and object merge into one side with co-leads, guarded so that no matter loses its second side (9.2.2; F2a); advocates for `reconcile` and `destroy` endings as uncommitted actors, actor step 10 (10.3, 10.1, 7.2; F2b); a borrowed voice for an order or cult and its court (11.1.1, 12.1; F6); K6 gathers the wars with its foe, outside the score, with a priority for its stored events (4.3.1; F5); a hunter's route (9.5); the dossier's wording W1 to W7 (18.1).
  - *Rulings taken into the text:* L-E6 (9.3, 16), L-E7 and L-E9 (8, 18.1), L-E8 (14.2, 21), L-E10 (18.1), L-E11 (7.2), L-E13 (10.2), L-E14 (8), L-E15 (12.2), L-E16 (14.2), L-E17 and L-E18 (10.1, 16), L-E20 (14.1), L-E21 to L-E25 and L-E29 (23.1, 24.1), L-E27 (27), L-E28 (24.1, 29).
  - *The engineer's readings now the rule:* I-1 and I-8 (3), I-2, I-6 (7.2), I-3, I-4 (9.2), I-5 in its second part (11.1), I-7 (8), I-10 (10.2), I-12 (12.2), I-14 (12.1), I-15 (18), I-16 (17), I-17 (16), I-18 (6.2). Withdrawn: I-5's first part (L-E14), I-9 (L-E6), I-11 in part (L-E15). I-13 and I-19 stand as the notes have them.
  - *New:* subsections 4.3.1, 9.2.1, 9.2.2, 9.5.1, 10.3, 11.1.1, 18.1, 23.1, 23.2, 24.1; invariants 23 to 28; targets MS17 to MS22; decisions D-24 to D-31; readings R3-1 to R3-9; question Q-P6-09e-9. MS8 is an accepted miss. Section numbers unchanged.
