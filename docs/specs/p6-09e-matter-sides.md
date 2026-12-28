# P6-09e Matter: sides and choice

Stage spec, **r5, as built and validated** (revision notes at the end). Generator **0.63.0** (P6-09b is 0.62.0), schema **38** (two tables changed, four new, section 15), world report format **v23**, history report format v24 unchanged. **No history byte changes and no derived table other than the matter tables changes** (section 21). **No stream and no draw** (185 streams stay).

**r4 states what the code does** after two rounds of building, the calibration, both rounds of the determinism audit and both reads of the world critic. Where a lead ruling or a standing reading differed from r3, this revision states the ruling. Engine and reference agree row for row on seeds 0 to 199 at 1024.

**r5 fills in what validation measured** (`docs/reviews/p6-09e-validation.md`, PASS for the local gate, 2026-12-27; lead rulings L-E46 to L-E49). Where r4 wrote "validation report" the figure now stands, marked "validation". **No rule, table, code, tuning field, `meta` key or value changes against r4.**

| Section | Changed in r5 |
| --- | --- |
| 23.1, 23.3 | the figures of validation for MS1, MS3, MS4, MS6 to MS8, MS10 to MS12, MS14, MS16; the holdout seeds 200 to 299; the other sets. L-E29's count is **5** (L-E49). MS16's floor clause is an **accepted miss** (seeds 189 and 228; L-E47). MS3 is 92.5% on the sweep and 89% on the holdout: the bound is narrow (L-E48) |
| 23.4, 23.5, 23.6 | lesser kinds after round 2; the worlds of the least side richness and of the least richness of GM12; `unleash` after round 2 and the holdout |
| 23.7, 24, 24.1 | the suites on five presets; pins and goldens recorded; hash cases `p6-dark-1024` = seed 21 and `p6-sides-1024` = seed 123 (L-E49) |
| 29 | item 26 struck (L-E46, already in r4's text); item 28 restated; **new** items 35 (MS16's floor clause, L-E47) and 36 (seed 38, `side_pass`, under no hash case, L-E49); the closing "Validation" paragraph: done |

**Lead rulings** (`docs/reviews/p6-09e-lead-rulings.md`), each taken into the text at the section named:

- L-E1 (r2 approved), L-E2 (the dark side counts as a side; 6.1, 9.6), L-E3 (DARK step 4 stands; 9.6, 23.6), L-E4 (facts confirmed; 28), L-E5 (numbers; 29).
- L-E6 (the fallback side's ending; 9.3, 16), L-E7 (stance 8 toward a sworn settlement; 8), L-E8 (`sides_margin` 0; 14.2, 21), L-E9 and L-E10 (print of an opposed ally and of `wake`; 18.1), L-E11 (readings T-6, T-9, T-17; 7.2, 12.5), L-E12 (calibration's first task; 23).
- L-E13 (loser of recover and possess; 10.2), L-E14 (a voice of any role; 8), L-E15 (reason 6; 12.2), L-E16 (the loader's message; 14.2), L-E17 and L-E18 (want word 0, GM3, GM5, GM6; 10.1, 16), L-E19 (hand-kept golden lines; 29).
- L-E20 (calibrated bases; 14.1), L-E21 (MS8 an accepted miss; 23), L-E22 (MS3 and MS4 narrow; 23.3), L-E23 (the fallback side unreached; 23.7), L-E24 (`unleash` left; 23.6), L-E25 (witness seeds; 23.4, 24.1).
- L-E26 (a second round), L-E27 and L-E44 (Q-P6-09e-9; 27), L-E28 (the audit's advisories; 29), L-E29 (two-sided through the dark side alone; 23.3), L-E30 (r3 approved, seven points; 4.3.1, 9.5, 9.5.1, 10.3, 17, 28).
- L-E31 (an advocate that is no actor; 10.3), L-E32 and L-E41 (the wronged set V⁺ widened; 9.5.1), L-E33 and L-E41 (a realm allied to both sides; 9.5), L-E34 (a dead figure wants nothing; 10.1), L-E35 ("wants to be restored"; 18.1), L-E36 and L-E42 (MS18 to MS20 restated; 23.3), L-E37 (`cult_in`, `faith_of`; 11.1.1, 28, 29), L-E38 (fixtures dropped; 24.1), L-E39 (the poorest world; 23.5), L-E40 (the caps of 4.3.1), L-E43 (test-side faults; 18.1, 24.1), L-E45 (no third round; 29).
- L-E46 (GM9's loser clause excuses co-leads; 29 item 26), L-E47 (MS16's floor clause an accepted miss; 23.3, 29 item 35), L-E48 (MS3 restated; 23.3, 29 item 28), L-E49 (the data reference at 0.63.0; L-E29's count 5; the hash cases; 23.3, 24.1, 29 item 36).

**Changed in r4**, by section. **No column, table, code, tuning field or `meta` key changes against r3; schema 38 as built stands.**

| Section | Change |
| --- | --- |
| 0 | asleep is `monster.status` 2 (confirmed) |
| 3 | advocates and a widening (I-25) |
| 4.3.1 | the caps count events taken (L-E40); the step-2 order reads X alone (T-30) |
| 5, 22 | `n_d` sums three values per event: below 2⁵⁴, not 2⁵²; the null tests of 09b's A2 were not written (audit A2, A4) |
| 8 | a co-lead that is the side's voice (T-35); the parted amendment binds every reader of test 5 (I-21) |
| 9.5 | a realm allied to the leads of two opposed sides is uncommitted (L-E33, L-E41) |
| 9.5.1 | V⁺ gains the defender of a caused war, the holder of a caused claim and the `loser_ally` of a battle (L-E32, L-E41); B4 alone decides only for `recover` |
| 10.1 | a dead figure gets no want (L-E34) |
| 10.3 | a candidate that is no actor qualifies with want 0 or the ending's own want (L-E31); who does not qualify (L-E42) |
| 11.1.1, 28 | the sentence on host relations corrected (L-E37); row 4 names one realm (T-34) |
| 12.5 | a border town equal to the seat (T-17) |
| 14.1, 14.2 | the values as shipped; the † marks explained |
| 16, 17 | GM9's loser clause and co-leads (audit A10); the API as built (I-26, audit A8) |
| 18.1 | W1 is said of the realm itself only (T-40); W2 with "wants to be restored" (L-E35) |
| 20 | invariants 16, 23 and 26 read with L-E31 to L-E34 |
| 23 | **new** 23.3 measured after round 2, 23.4 kinds and witnesses, 23.5 the poorest and the dullest worlds, 23.6 the dark line, 23.7 paths no default world reaches |
| 24, 24.1 | fixtures, entries and witnesses as built; fixtures that cannot be built dropped (L-E38) |
| 26 | D-32 to D-35 |
| 27 | Q-P6-09e-9 decided (L-E44) |
| 28 | readings confirmed at round 2; which engineer's and test writer's readings stand |
| 29 | rewritten as numbered items, each with its source |

**Changed in r3** (kept for the record; lead ruling L-E26: a second round before validation; the world critic's F1, F2, F5, F6, F10 and the dossier's wording). **No column, no table and no code of schema 38 as built changes; no tuning field and no `meta` key is added.** Rows of the matter tables move. Read only these:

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

This spec **amends** `docs/specs/p6-09b-great-matter.md` (r3, as built). "09b 7.1" is section 7.1 of that spec; plain numbers are this spec's. Everything of P6-09b that this spec does not name stands as built. "L-B<n>" is a lead ruling in `docs/reviews/p6-09b-lead-rulings.md`; "F<n>" and "R<n>" are findings and recommendations of `docs/reviews/p6-09b-world-critic.md`; "A<n>" is an advisory of `docs/reviews/p6-09b-great-matter-audit.md`. A † marks a value or bound that began as a starting value; 14.1, 14.2 and 23.3 say what each became. "I-n" is a reading of `docs/reviews/p6-09e-impl-notes.md`, "T-n" and "F-n" (with a hyphen) a reading and a spec fault of `docs/reviews/p6-09e-tests-notes.md`; "F1" to "F10" and "G1" to "G8" from section 4.3.1 on are findings of this stage's world critic (`docs/reviews/p6-09e-world-critic.md`, `-round2.md`).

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
- **Asleep**: a living monster with `monster.status` 2 (1 awake, 3 slain, 4 died; confirmed by the build, 28 item 11). It is the usual state of a living monster at E: 749 of 840 in 200 worlds (tests notes F-5).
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
- **Order as built, with round 2 (r3; reading I-1 is the rule).** The sides are a function of the candidate and of history, not of the actor rows, and are built first. Per matter: (a) sides: the dark lead (9.6), the lines of 9.2 with 9.2.1, the dark side, the merge of 9.2.2, the fallback of 9.3 (its approach town computed directly as N(heart cell, the heart's settlement)); (b) endings (10.2), which read the sides only; (c) voices and openers (11.1, 11.1.1); (d) actors steps 1 to 7; (e) places with the courts, events (09b 10.1; 4.3.1 for K6), keys (rank 1), actors step 8; (f) stances (8), then the side of each actor (9.5, 9.5.1), then wants (10.1); (g) actors step 9 (voices), then step 10 (advocates, 10.3); (h) the `ending` of each actor; (i) services, hooks, rumours, title. After a widening (09b 7.1 step 4) steps (f) to (h) are run again; keys, hooks, services and rumours are not (I-8). The advocates of the first pass are dropped before the widening adds rows and are found again after it, so the rows of step 10 follow every other row (I-25, invariant 26).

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
- **The caps count events taken** (L-E40; reading I-20 is withdrawn): "at most three", "fewer than two" and "at most four" count events newly held by that step. An event already held is passed over and does not count.
- **What reads X alone, besides the score** (T-30): the order of candidates in ladder step 2 (6.3). The floor test counts the events as stored, so it reads X ∪ W; that is the one way W can change a world's matter (seed 86, MS22). The `matter` row's origin event is the smallest event of X ∪ W (T-31).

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

All int64. `n_d` sums three stored values per event (`dead`, `winner_dead`, `loser_dead`; 0), each clamped at 0 from below and below 2³¹, over at most 2 × 10⁶ events: below 2⁵⁴ (audit A4; r3 wrote 2⁵²). No value is clamped from above (29). The products are bounded by the ranges of 14.2 (A4 restated in 22). "Won on base alone" (GM4) now means every term but the base together below 100.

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
- **The parted amendment is part of test 5 itself** (I-21), so it also binds the co-lead rule above, allied (0) and tie 5 of `matter_link` (12.4).
- **A co-lead that is also the stored voice of its side** has the voice's stance, 9: the voice rule comes first (T-35).
- **A dead figure, a race, an ended realm** have stance 0 and so no route (9.5).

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

**A realm allied to both** (L-E33, L-E41; tests notes F-14, T-38). A realm (type 3) whose stance is 1 `ally of` a lead or co-lead q, and for which test 5 of section 8 (its rows and its event clauses) also holds toward a lead or co-lead of a side opposed (9.4) to q's side, is not placed by target order: its side is 0. Its stance is stored unchanged. It is no bar of 9.5.1 and the reference writes no `bar` line for it. An order is not covered. Its want is 10.1's: in K8 and K15, row 8 gives `reconcile`, and list 2 of 10.3 holds it as a candidate advocate. A realm with an alliance to one party and only a trade tie to the other is not reached by this rule and stays on its ally's side (seeds 150, 166; L-E42).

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
- **V⁺**, an ordered set of realms: V of 9.6 (computed whether or not the matter has a dark side); the `defender` of every event of X of kind 24, 25 or 26 and the `loser` of every event of X of kind 22, 23, 71 or 85 (for a relic, X holds the events its corruptions caused, so these are the realms its bearers struck); and, for a relic a, the `civilization` of every `tyranny` (120) naming a. And (L-E32, read as L-E41 has it): (a) for every event x of X, the `defender` of each `war_declared` (21) and the `holder` of each `claim` (20) that cites x in `event_cause`, whether or not the caused event is itself in X; `claim_settlements` (39) and `claim_dropped` (41) are not counted; (b) every `loser_ally` realm of an event of X of kind 22, 23, 71 or 85. V itself is not changed: DARK (9.6) reads V as before. V⁺ is a set, so the order of these scans does not matter.
- **What a barred actor becomes.** The next candidate of its route from which it is not barred: another side that the same stance supports. When the route is exhausted it is uncommitted, side 0, with the want of 10.1. An actor on the one-candidate route of stance 1, 5 or 3 (not aggrieved) is uncommitted at once: an ally kept off its ally's side is not sent to that ally's opponents.
- The stance of a barred actor is stored unchanged: it is a fact of the record. The dossier prints `uncommitted` beside it.
- Leads, co-leads, voices and gods are never barred: a lead's side is the rule of 9.2, a voice follows its lead (GM9), a god follows what it is patron of. So a lead may be of the realm that its own side's ending names the loser: 12 rows in 12 default worlds (seed 22: the bearer Vilo keeps the axe his realm would recover).
- The order of the tests as the reference reports it is B1, B2 (a), B2 (b), B3, B4. B4 alone decides only on a `recover` side: where the side would keep, possess or loose the relic, B2 (b) holds first. In 200 default worlds B4 is the reported bar of no actor (23.3).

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

**A dead figure gets no want** (L-E34; I-23 stands, T-33 withdrawn): no row of the table is tried for a dead figure of side 0. Only rows 2 and 3 could have held for one, through R(p).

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
- p is no actor, and evaluated as an actor (stance by 8, side by 9.5 and 9.5.1, want by 10.1) it has side 0 and its want is 0 **or is e's outcome with e's object** (L-E31; I-22, T-36). r3 asked for want 0 only, which no listed candidate can have: 10.1 already gives the refuser `reconcile` and the hunter `destroy`.

A qualifying actor gets e's want and object. A qualifying non-actor is added as an actor (7.2 step 10, role 5) with its stance of 8, side 0 and e's want and object. One advocate per ending; an advocate taken for one ending is not a candidate for a later one. No candidate qualifies: the ending stays without an advocate (reported, MS19).

| Outcome | Candidates, in this order |
| --- | --- |
| `reconcile` (K8, K15) | 1. the live realms that are the `ally` of an `ally_refused` (69) or `ally_withdrew` (70) of X whose `partner` is one of the two parties, and that have no `war` or `enmity` row in force at E with either party: by the number of such events descending, then the smaller id. 2. the live realms with an `alliance` or `trade` row in force at E with both parties: ascending id |
| `destroy` (10, a) | K(a) when ≠ 0 |
| `destroy` (8, m) | 1. the orders, not ended, whose `order_founded` (136) names m as `monster`: ascending id. 2. the live realms named as `civilization` by a `monster_driven_off` (51) or `hero_rose` (87) naming m, or by a 136 naming m as `monster`: by the id of the latest such event descending, then the smaller id |

- Refused realms and hunters that are already actors get their want from 10.1 rows 6 and 7 (and, for hunters, from the route of stance 7), so this rule mostly adds the ones that `witness_max` and `orders_max` left out.
- An actor that sits on a side is never moved to make an advocate.
- **Who does not qualify** (L-E42): a candidate that leads a side, sits on a side or wants something else; a realm with an alliance to one party and only a trade tie to the other (it is "ally of" that party and sits on its side). So "a stored candidate" and "an advocate" are not the same thing: in 14 great matters of 200 a listed candidate exists and none qualifies (23.3, MS19).
- A realm allied to both parties (9.5, L-E33) is in list 2 and already wants `reconcile` by 10.1 row 8; no list was added for it.
- As measured, step 10 adds 3 actor rows in 200 default worlds; most advocates are actors already and get their want from 10.1. No widened matter has an advocate (23.7).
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
- **Host relations of a cult** (L-E37; this corrects r3, which said none is stored). The relation kinds `cult_in` and `faith_of` (a faction to a realm) are stored by history. This rule does not read them: row 4 reads the events 107, 108, 130 and 131 as written above. Whether they give a cult its host is decided in P6-10 (29).
- Row 4 names one realm. When its ruler is dead or is already a voice, no other realm is tried (T-34).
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

- **Bound items** gain: artifacts that are a participant of an event of X; lesser items whose `civ` or `figure` is in A; findables and copies whose location satisfies reason 6. `keys_bound_max` is 4 (was 3; it stood through calibration).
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

Table `matter_rumour`, for every matter (great and lesser). Rows are built in this order, `seq` from 1; a settlement must stand at E; within one `side` value a settlement is stored once (the earlier source keeps it). A border settlement (source 2) equal to the side's seat settlement (source 1) is therefore not stored again, and no next-nearest town is taken in its place (T-17, I-14, L-E11): about a third of the sides with an opener have one row.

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

Two new files, `game/data/matters/realm_besieged.toml` (number 14, `base` 540 as shipped; 420 was the starting value) and `old_enmity.toml` (number 15, `base` 100 as shipped; 400 was the starting value), with the labels and forms of 13; the changed forms of `last_refuge` and `hidden_faith`. Fields and checks as 09b 13.1; a rule is still code, so data cannot add a kind. Stances, wants, side rules and ending outcomes are compiled codes with their words in `matter_index.hpp`, as roles, states and ties are in P6-09b: they are read by rules, and a word changed in data would not change a rule. The content hash moves (its pins: `p3-01-data.txt`, `history_alliances_data_test.cpp`, the three `*-worlds.txt`, the copies in every test data root with `matters/`).

**Calibrated bases (L-E20; these are the shipped values).** Thirteen bases moved in calibration, after three sweeps; the starting value of each and the reason are in `docs/reviews/p6-09e-calibration.md` section 1. Round 2 changed none. The floor kinds K12 and K13 keep the bases of P6-09b. The four `matters/` files of this stage and the thirteen bases are copied to the 49 test data roots that follow the shipped kind files (L-E18); the fixture root `worldgen/tests/data/matter/matters/` follows the shipped bases too, and the two base grids set the bases their hand arithmetic was worked with (tests notes 15).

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

The 31 fields of 09b 13.2 keep their order and shipped values but `keys_bound_max`, which is 4. Sixteen are appended, in this order (47 fields); an absent field gives the shipped value, and `MatterTuning{}` equals the shipped file. Load check `matter_endings`: `endings_max` ≥ `sides_max`, else the loader's own form of the message (L-E16; r2 gave another text):

```
check 'matter_endings' failed for 'derive.matter': endings_max below sides_max
```

The command line prints it after `derive/matter.toml:1:1: error: `. A † in the table marks a value that was a starting value; **every one stood through calibration** (L-E20): no field of `derive/matter.toml` changed its value, `sides_margin` is 400, and round 2 added no field. What the sweeps showed: `sides_margin` decides 12 worlds; at 0 twelve great matters are one-sided, at 200 three, at 400 and at 800 none. `deaths_cap` 300 puts `old_enmity` back at 35%. `enmity_min_wars` 5 or 6 gives no better spread and fewer lesser matters. `keys_bound_max` 8 and 12 reach 16% and 14% of reason 8 only with two and three times the keys (MS8).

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
- **The loser clause and bar B1 are not the same rule** (audit A10). The clause excuses the lead and the voice of s. The stage also never bars a co-lead or a god, and the merge keeps a co-lead from being the loser only for `recover` and `possess` (9.2.2 test 3). A co-lead that an ending of another outcome names the loser would be written by the stage and refused by its own reader: a loud failure, the same on every platform. None in 200 default worlds. Open at r4 (29 item 26).
- The reader takes the tuning from `meta` and the kind bases from the stored `matter_kind` rows, never from the shipped files. GM9 and GM10 run before GM5, so a corruption of the subject or the kind may be reported by GM9 or GM10 first (tests notes F-9).

## 17. Public API

`worldgen/derive/matter.hpp`: `MATTER_KIND_COUNT` 15; `MATTER_ROLE_VOICE` … `MATTER_ROLE_ORDER` (10 to 14); `MATTER_PLACE_COURT` 8; `MATTER_STANCE_*` (0 to 10), `MATTER_WANT_*` (0 to 12), `MATTER_SIDE_RULE_*` (1 to 11), `MATTER_REASON_*` (1 to 8), `MATTER_SERVICE_*` (0 to 7), `MATTER_LINK_*` (1 to 5), `MATTER_RUMOUR_*` (1 to 3); `matter_opposed(want_a, want_b)`; `MatterResult` gains `sides`, `endings`, `links`, `rumours`; `matter_candidates` returns for each candidate also `two_sided` when asked to compose (a test seam for 6.2). In `db`: the four row types with `write_*` and `read_*`; `MatterActorRow` and `MatterKeyRow` gain the columns.

`worldgen/inspect/matter_index.hpp`: `MatterActor` gains `side, stance, toward_type, toward, want, want_type, want_ref, ending`; `MatterKey` gains `reason, reason_type, reason_ref`; new `MatterSide`, `MatterEnding`, `MatterRumour` (fields as the columns), held by `MatterEntry` as `sides`, `endings` and `rumours`; `const MatterSide* dark_side(const MatterEntry&)` (the side of rule 11 or null); `MatterIndex::heard_in(int settlement)` (the rumour rows naming a settlement, ascending (`matter`, `seq`), for the game's inns); `MatterLink {a, b, tie, type; ref}` with `MatterIndex::links()` (ascending) and `links_of(int matter)`; `bool two_sided(const MatterEntry&)`; words `matter_stance_word`, `matter_want_word`, `matter_reason_word`, `matter_service_word`, `matter_side_rule_word`, `matter_link_word`, `matter_rumour_word` ("", "seat", "border", "approach"); `matter_actor_word` and `matter_place_word` gain the new roles. `from_rows` gains the links. Words the build chose (I-16): side rules `first party` … `dark party`; links `shares`, `meets at`, `turns on`, `shares the hook`, `is bound to`.

r3: `MatterSide` gains `std::vector<int> co_leads`, the actor `seq` of each co-lead in the order merged (9.2.2). It is not a stored column: `MatterIndex::load` fills it from the recomputation of GM7, and `from_rows` leaves it empty. The wording of 18.1 is held by `matter_state_text`, `matter_want_text`, `matter_object_entity`, `matter_object_phrase` and `matter_seal_text`, one implementation for the dossier and the viewer; `matter_object_phrase` takes the party the phrase is said of and a naming function (I-26).

As built beyond r3's list (I-26): `MatterResult` gains `co_leads` (rows `MatterCoLead {rank, side, seq}`, in (matter, side, merge) order); `matter_tables_problem` has a fifth, defaulted out-parameter that returns the co-leads of the recomputation; `from_rows` has a third, defaulted parameter (the links). A positional `MatterSide{...}` with fifteen values no longer compiles under `-Werror=missing-field-initializers`.

**`co_leads` is filled only when the index is loaded with `history`, `sites` and `hooks`** (audit A8): without all three GM7 does not run and every side reads as having no co-lead, with no error. The dossier always passes all three; the viewer passes sites and hooks when it has them (29 item 24).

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
| W1 | "wants to keep The Gnork Mob", said of itself (seed 56) | A want `keep` whose object is (3, c), **said of c itself** (the side line of c, the actor row of c), prints no object name (T-40, I-24). Kind K9: `keep its vassals`. Any other kind: `keep what it holds`. Another actor of that side (a vassal, a warden, the voice) still prints `keep <realm>`: "keeps its vassals" would be false of a vassal. On an ending line whose gainer is c: `<realm> keeps its vassals` / `<realm> keeps what it holds`, with its `; to <gainer>` kept |
| W2 | "restore Human" (seed 87) | An object of type 1 (a race) in a K6 matter prints the name of the heir realm (the first realm in actor order, as `{realm}` of 13); when the matter has none, the heart's name. The race's name alone is never printed as an object or as a rumour's pointer. With want `keep` the phrase is `leave <realm> as it is`. A want `restore` whose printed object is the realm it is said of prints `be restored` ("The Dald League wants to be restored", L-E35); an ending line and another actor of that side are unchanged (`restore The Dald League; to The Dald League`) |
| W3 | "sealed" on a `keep` of a region (14, 34, 63, 125) | The tail of an ending line is printed by `seal` and the object's type: `seal` 1 with type 8, 9, 10 or 24: `; sealed`; `seal` 1 with type 7: `; hidden`; `seal` 2 with type 8, 9, 10 or 24: `; loosed`; `seal` 2 with type 7: `; exposed`; any other type (a realm, a settlement, a region, a race, an event): no tail. The stored `seal` is unchanged |
| W4 | "held by …; held by …" (92, 183, 187) | A key line whose head already carries `held by <name>` omits the tail of reason 5 when it names the same holder; when the two differ the tail reads `in the keeping of <name>` |
| W5 | "At large" beside a want `wake` (72, 127, 133) | In a matter of kind K1 or K5 whose subject monster is asleep at E (`monster.status` 2), the state word of state 1 is printed `asleep`; states 2 and 3 print as before. The stored `state` is unchanged, and the world report's counts by state read the code |
| W6 | L-E9, L-E10 (as built) | A lead whose stance is 1 toward a lead of a side opposed to its own prints `, opposed in this matter` after the stance. In kind K5 want and outcome 12 print as `wake` ("would wake it"); in the other kinds as `unleash` |
| W7 | merged sides (9.2.2) | A side with co-leads prints `<lead name> with <co-lead names, comma separated>` in place of the lead name |

An unfavoured ending still prints `favoured by no one`; an advocate is printed among the favouring actors like any other. Every name is printed with its id as the dossier resolves it (W7: `Clan Dorndark (c6) with The Flaeiash Ring (c7) wants to …`).

After round 2 the critic found none of W2 to W5 left in 200 dossiers. Still printed, and left (29 items 13 and 14): 37 voice rows that "want to keep" the realm they speak for (by the rule of W1 as built); "wants to keep hidden" a faith, said of the faith itself (seed 183); `destroy` with `; loosed` on a relic in state 2 (seed 70; the stored `seal` is 2 by 10.2); "throw off" of an overlord the realm is already free of (seed 56).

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

As ruled after r3, the invariants read so:

- **16**: a dead figure of side 0 has want 0 (L-E34); a realm allied to the leads of two opposed sides has side 0 and the want of 10.1 (L-E33).
- **23**: V⁺ is the set of 9.5.1 with L-E32; besides (a) to (f), a realm for which the rule "allied to both" of 9.5 holds has side 0.
- **26**: "qualifies" is as 10.3 with L-E31 and L-E42.
- **Measured**: invariants 2 to 27 hold in every matter of 200 default worlds, and invariant 28 in all 200 (the reference's census, tests notes 30). The C++ scan covers 23 to 27 as far as stored rows show them (tests notes 26 item 6); the whole is the reference's `check-world`, with 0 differences in 200 worlds.

## 21. Identity: what must not move

Against 0.62.0, every seed, every data root: every layer and every table of schema 37 **except `meta` and the eight matter tables** is byte-identical; both history reports are identical but for the generator and schema versions; the world report is identical but for its header, `generator_version`, `schema_version`, `content_hash`, the table counts, the `matter.*` meta keys and the block `[great_matter]`; every `world-hashes.sh` file kind but `matter.txt` is identical but for those lines. The eight matter tables **may differ in every row**: the kinds, the choice, the actors and the keys all change. The four new tables (`matter_side`, `matter_ending`, `matter_link`, `matter_rumour`) have no line at 0.62.0 and so none in the identity golden; r2 changes nothing in what the golden holds. Identity golden `worldgen/tests/golden/p6-09e-identity.txt`, recorded from 0.62.0 before the engineer's branch changes anything: every `hash --detail` line but the excepted ones, seeds 0, 1 and 42 at 512 and 0 and 7 at 1024. `p6-09b-identity.txt` records 0.61.0 and is not re-recorded.

With `sides_margin` 0, `deaths_cap` 0, `recent_cap` 0 and both new kinds `enabled` 0, the kind, subject and rank of every matter equal 0.62.0's except where 4.3 or 6.3 moves a score or the step-2 order, or where a two-sided candidate of equal score passes a one-sided leader (L-E8: margin 0 does not switch 6.2 off). This is a control the reference reports, not an invariant, and nothing in this section relies on it. The dark side and the rumours do not enter a score; the dark side enters the choice only through 6.1.

Round 2 (r3) changes nothing in this section: the identity golden records 0.62.0 and is not re-recorded; the rules of round 2 move rows of the matter tables and the `matter.*` counts only.

## 22. Determinism notes

- Integers only; no draw. New products: `recent_cap` × `recent_window_years` ≤ 5000 × 12000; `besieged_permille` × (lost + held) ≤ 1000 × 2 × 10⁶; 1000 × lost; `n_d` < 2⁵⁴ (5: three values per event; audit A4); K14's `sec` is a sum of stored `settlements` values, bounded by history and not by this code; k.`radius`² ≤ 4096²; every d² of 9.6 and 12.5 ≤ 2 × 4096² and `dark_reach_cells`² ≤ 4096², compared as int64 with no root taken. `div` only on non-negative operands with a divisor ≥ 1 by the ranges of 14.2 (A4).
- Every scan ascends its table's key; every "most … then the smaller id" is a strict comparison over an ascending scan; pairs of K15 are keyed (smaller id, larger id) in an ordered map.
- Sides, endings, targets, links and rumours are vectors built in the stated order; "first side opposed" reads sides in `seq` order.
- V (9.6) is an ordered set of realm ids; the steps of DARK scan `faction` and `civilization` in ascending id, and every minimum of 12.5 is over (d², id) with a strict comparison, so equal distances fall to the smaller id.
- Stances are evaluated for all leads before any other actor, so no result depends on the order of non-lead actors.
- **The null tests of 09b's A2 were not written** (audit A2, both rounds; r3 claimed them). `matter_kinds.cpp` has no `fail` call and still dereferences pointers on invariants held by helpers elsewhere (at the first audit: lines 255, 311, 434, 451). Safe today; left for P6-10 (29 item 19). Every helper new in this stage tests its row pointers before reading them.
- Every sort is `std::stable_sort` over a total key; there is no `std::sort`, `min_element` or `max_element` in the stage. `race_relation` reaches the stage as written rows and the reader as the table, both in key order (audit A3).
- The relation lookups use sets and maps of one key type; no heterogeneous comparison is left (audit A7, fixed in round 2). Clang and MSVC are confirmed by CI scope `stage`, not by the audit's reading.
- The reader and the stage call one implementation; text reaching the database is unchanged in kind (titles, labels, forms).
- Round 2 (r3): no draw, no product and no division is added. Parted, K(a) and the host of a cult take "the latest event" as the largest id over an ascending scan of `event`. V⁺ and RL(s) are ordered sets of realm ids. Routes are vectors in `seq` order; the merge scans t ascending and s ascending and tests the guard on the current vector; pass 2 of the voices and the advocates walk sides and endings in `seq` order. Every "descending, then the smaller id" is a strict comparison over an ascending scan. `co_leads` is a vector in merge order. The wording of 18.1 reaches no stored byte. The union of X and W is of two sorted, distinct lists and stays sorted. The lists of 4.3.1 are ordered by (−dead(x), id) and by descending declaration id; the candidates of 10.3 by (−count, id) and (−latest event id, id): all total.
- Both rounds of the audit: PASS, no defect, lint unchanged with 0 findings. Nothing was built by the audit; the cross-compiler comparison is validation's.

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

Seeds 0 to 199 at 1024, the calibrated bases of 14.1, engine and reference agreeing row for row on all 200. Three sweeps were used. These figures are **before round 2**; 23.3 states them after it.

| # | After round 1 | Verdict |
| --- | --- | --- |
| MS1 | two-sided 200 of 200; `side_pass` 1 in 12 worlds (6%); two-sided through the dark side alone: 4 by `matter_side.rule` (70, 92, 119, 187; the calibration wrote 5, L-E29; validation confirms 5, with seed 101, 23.3) | met |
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

Same worlds and data. Every bound marked † is a starting bound: the reference's census after round 2 is reported against it, and a bound that the stored history cannot meet is restated as measured with the reason, not forced. **The table below is as r3 set it. MS18, MS19 and MS20 were restated by L-E36 and L-E42; the bounds that bind and the measured figures are in 23.3.**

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

### 23.3 Measured after round 2 (r4)

Seeds 0 to 199 at 1024, shipped values. Engine and reference agree row for row on 200 of 200 worlds (`check-world --cli`, 0 differences). No value moved in round 2 and no sweep was run. Sources: impl notes "Round 2 integration"; tests notes Part 5 (the reference's census); the critic's re-read (marked "critic"); the validation report `docs/reviews/p6-09e-validation.md` (marked "validation"; r5), which measured the sweep again and a holdout of seeds 200 to 299.

| # | Bound that binds | Measured after round 2 | Verdict |
| --- | --- | --- | --- |
| MS1 | two-sided in at least 95%; at most 10 one-sided | two-sided **200 of 200**; one-sided none; `side_pass` 1 in 12 worlds (6%). The twelve: 38, 53, 66, 94, 95, 96, 122, 133, 151, 161, 163, 178. Two-sided through the dark side alone: **5** (70, 92, 119, 187 and 101; validation, L-E49). The count of 4 took worlds with two side rows; seed 101 stores three, and its second (rule 3) has no opener, so without the dark side it is one-sided. Holdout (validation): two-sided 98 of 100, one-sided seeds 233 and 272; `side_pass` 1 in 3 (200, 231, 256); through the dark side alone 2 (213, 288) | met |
| MS2 | median at least 3; at least 2 in every world | 2, 3 and 4 endings in 59, 112 and 29 worlds: median 3, least 2. 570 endings and 478 sides in the 200 great matters (576 and 483 at round 1) | met |
| MS3 | each of the first two sides voiced in at least 90% | **185 worlds (92.5%)**, from 182. The 93% that r3 expected was not reached. Holdout seeds 200 to 299 (86% at round 1): **89 worlds (89%)** (validation). Other sets go lower (MS14 in detail) | met on seeds 0 to 199, **narrowly missed on the holdout**; accepted as measured (L-E22). Restated by L-E48: the bound of 90% is narrow, met at 92.5% on the calibrated set and at 89% off it; P6-10 measures it again after its changes (29 item 28) |
| MS4 | witness rows of stance 0 at most 25%; an uncommitted realm or order in at least 50% | an uncommitted realm or order in **134 worlds (67%)**, from 106. Witness rows with stance 0: 39 of 504 (7.7%; 7% at round 1). Holdout (48% at round 1): 21 of 247 (8.5%) and 58 worlds (58%) (validation) | met on both sets; no longer narrow |
| MS5 | no kind above 30%; 10 of 13 regular kinds at 2% or more | largest `old_enmity`, 47 worlds (23.5%); 10 of 13 at 2% or more; all thirteen occur (23.4) | met |
| MS6, MS7 | 10%; 5 | MS6: 10 worlds (5%), as at round 1; the oldest is seed 105, year 4449; holdout 7 (7%). MS7: 5 scourges under 500 dead, as at round 1; median `n_d` 4,180, fewest 0 (seed 18); holdout 0 (validation) | met; MS7 at the bound |
| MS8 | reason 8 at most 15% of keys | reason 8 on 20% of keys (172 of 821 at round 1; "as before" by the census; six last refuges changed their key sets, 29 item 15). The exact count: **171 of 820 keys (20.9%)**; keys by reason 1 to 8: 524/9/0/49/33/11/23/171. Holdout: 87 of 412 (21.1%), and no world without a key of reason 1 to 5 (validation) | **accepted miss (L-E21)**; no world lacks a key of reason 1 to 5 |
| MS9 | full lesser matters: at least one in 90%; 80% of those linked | at least one in 188 worlds (94%), all 188 linked. None in twelve worlds, the same twelve as at 0.62.0 and at round 1. 452 lesser matters, 27 of them one-sided (critic) | met |
| MS10, MS11 | each state 15%; no repeated title | states 65 / 63 / 72 worlds (32.5%, 31.5%, 36%; 32.5%, 32%, 35.5% at round 1; seed 86 alone changed); holdout 30 / 24 / 46. No repeated title; the fallback title in 0 worlds (validation) | met |
| MS12 | at least 2 endings and 1 opener | holds in every world; the poorest world is in 23.5. Side richness: median 16, least 10 (seed 70); holdout median 16, least 9 (seed 233) (validation) | met |
| MS14 | invariants hard | invariants 2 to 27: no world fails; invariant 28: no world differs. Holdout and the seven other sets (120 worlds): no failing world; `check-world --cli` 0 differences in all 120 and in 60 of 60 of the sweep and holdout (validation; MS14 in detail) | met |
| MS15 | reported | 23.6 | — |
| MS16 | `rumour_towns` ≥ 2 in at least 99%; at most 2 worlds with 1, none of them with three or more standing settlements | ≥ 2 in **199 worlds**; median 4. Seed 189, "The Sleeper of the Nest of Thairnbomm", has 1 after its merge (a co-lead has no rumour row). **Seed 189 has 66 standing settlements**, which the floor clause forbids: its three rumour rows (the matter's approach, the seats of sides 1 and 2) all name Nairnti Hold (s23). Holdout: ≥ 2 in 99 of 100; seed 228, "The Sleeper of the Coils of Tairndourk", has 1 with 62 standing settlements, the same shape. Both are sealed horrors with an oath-guard; invariant 22 holds (validation) | bound met; **the floor clause is missed** for seed 189 (and holdout seed 228): **accepted miss (L-E47)**, the fix a P6-10 item (29 item 35) |
| MS17 | 0 | **0** in every matter of every world: no actor on a side whose ending names it or its realm the loser, none at odds with a lead's realm, no parted pair on one side, no caster-out on a holding side. The bars moved 218 actors over all matters: B1 30, B2 184, B3 4, B4 none; 15 went to another side and 203 became uncommitted. L-E32 widened V⁺ in 27 matters (4 great) and moved 20 actors. L-E33 left 34 realms uncommitted, 12 of them in great matters. Dead figures with a want: none | met |
| MS18 | as restated by L-E36: duplicate endings among allied gainers at most 2; all duplicates at most 30 | allied **0**; all **25** (rival claimants, mostly of an old enmity; 30 at round 1). Sides merged in 5 great matters (21, 29, 180, 183, 189) and 14 matters in all; no matter fell to one side; the guard decided in none | met |
| MS19 | as restated by L-E42: every `reconcile` or `destroy` ending with a candidate that **qualifies** (10.3) has an advocate | **0 exceptions** (invariant 26). Reported, not bounded: `reconcile` favoured by no one in 38 of 64 endings (60 of 65 at round 1); `destroy` in 28 great matters (28); all outcomes 66 of 570 (88 of 576). Step 10 added 3 actor rows | met as restated; r3's bounds (50%, 15, 45) were missed and are withdrawn |
| MS20 | as restated by L-E36: the first side without a voice in at most 12 great matters | **11** (13 at round 1): seeds 2, 29, 65, 105, 149, 165, 167, 169, 183, 189, 194. Borrowed voices in great matters by row 1/2/3/4 of 11.1.1: 0/2/0/2; 27 over all matters (critic) | met as restated; r3's bound of 6 was missed |
| MS21 | fewer than 6 events in at most 3 last refuges; median at least 8 | 24 last refuges store 9 to 12 events, median 12 (20 of them 12; critic), none below 6. W is empty in seeds 35 and 100 (a foe, no war event with it). Seeds 60 and 87 store 12 each | met |
| MS22 | at most 10 worlds change kind | **1**: seed 86, `old_enmity` to `last_refuge`, "The Twilight of the Warband of Azaak" (critic). The last refuge scored 1272 against 1264 at round 1 and failed the floor test with 2 stored events; with W it stores 12 | met |

**MS14 in detail** (validation; r5). Other sets at the shipped values; invariants hold in every world.

| Set | Worlds | Two-sided | Both first sides voiced | Side richness median, least | Notes |
| --- | --- | --- | --- | --- | --- |
| 512 | 20 | 20 | 20 | 17, 10 | |
| `civs4` | 20 | 20 | 19 | 17, 11 | |
| `turbulent` | 20 | 20 | 17 | 17, 12 | |
| monster pressure low | 20 | 19 | 15 | 17, 7 (seed 11) | seed 11 one-sided |
| monster pressure high | 20 | 20 | 18 | 17, 10 | two rest on the dark side |
| single race | 10 | 5 | 5 | 10, 6 (seed 0) | ladder step 4 in seed 5; `rumour_towns` median 2 |
| 2048 | 10 | 10 | 9 | 15, 12 | `side_pass` in one |

**MS19 in detail.** Of the 38 unfavoured `reconcile` endings, 34 have no listed candidate in the matter's history and 4 have one that does not qualify (seeds 49, 106, 150, 166: it sits on a side, holds the heart and wants to keep it, or has an alliance with one party and only trade with the other). The engineer's scan of the whole history in place of X counts 8 with a candidate (adding 47, 109, 157, 190, whose refusals lie outside X); the rule reads X, so the reference's 4 is the figure of the rule. Of the 28 unfavoured `destroy` endings, 18 have no listed candidate (14 monsters with no 51, 87 or 136, and 4 relics with no caster-out) and 10 have a hunter that leads a side (seeds 13, 19, 31, 41, 53, 108, 138, 140, 158, 164). Endings with no advocate are left to P6-10 and quest generation (29 item 11).

**MS20 in detail.** Of the eleven: in six the ruler of the order's realm or host already speaks for another side (2, 65, 149, 165, 189, 194); in three no realm took the cult in (29, 167, 183); in two the order's realm is dead and it serves none (105, 169). Eight great matters have one voiced side only (29, 70, 105, 119, 167, 183, 187, 189; critic), 7 at round 1.

**The critic's counts, round 1 to round 2** (critic; all 652 matters unless "great"): endings favoured by no one 347 to 281 (great: 88 to 66); uncommitted actors 477 to 732 (great: 177 to 267), of which with a want 41 to 192 (77 `reconcile`, 69 `keep`, 42 `throw off`, 4 `destroy`) and 540 with none; great matters with two endings of which one is `keep` 29 to 10; great matters with fewer than 12 events 40 to 24; stored events of great matters 2,218 to 2,322.

**The worlds the critic named**, as stored after round 2:

| Seed | Fault at round 1 | Now |
| --- | --- | --- |
| 15 | the home realm of the heart on the side of its own loss | the Warrens of Zatchgreeg are uncommitted (B1) and want to keep Warlord's Drop; the realm still loses in both endings (29 item 13) |
| 22 | a victim with its tormentor | the Warrens of Nubab are uncommitted (B2) |
| 56 | a freed vassal upholds the yoke | put right by test 5, not by a bar: the freed realm is "victim of" the overlord and on the `throw off` side |
| 70 | victims with the dark side; the caster-out leads `recover` | the Court of Osmiell (B2) and, by L-E32 (b), the Circle of Iathshia are uncommitted; the Dreetgnazz Horde leads `destroy` and no `recover` side is stored. Two endings, one voice |
| 119 | a victim with the cult | the Bat-Grub Mob is uncommitted (B2); the Bugrork Mob stays with the cult as an enemy of the lead, by the rule |
| 187 | victims with the cult | by L-E32 (a) the Warrens of Gnuzdrink and the Glialia Ring are uncommitted (B2); both want nothing, and `destroy` has no advocate |
| 0, 4, 15, 45, 47, 89, 109, 151, 195 | old enmities: a realm favours the ending it loses | the holder of the heart is uncommitted by B1 and wants to keep it |
| 183, 21 | duplicate sides of allies | Clan Dorndark with the Flaeiash Ring, 3 sides to 2, the cult's side still without a voice; the Hold of Dandgra with the Warrens of Sneezz, 4 sides to 3 |
| 14 | `reconcile` favoured by no one | favoured by Clan Kurin (L-E33) and the Derd League (10.3) |
| 42 | the first side without a voice | Fenlie, ruler of the House of Finen, speaks for side 1; court Iennmie |
| 60, 87 | 3 and 4 stored events | 12 each, with the declarations and the peace |

### 23.4 Kinds of the great matter, with witnesses (r4)

Great matters after round 2. The lesser column and the column for 0.62.0 are the calibration's, after round 1; the lesser kinds after round 2 (validation) equal that column but for `old_enmity` 107 (+1) and `last_refuge` 14 (−1); the count of lesser matters, 452, and the twelve worlds without one did not move.

| Kind | Great, of 200 | At 0.62.0 | As a lesser matter (round 1) | Witness seed (great; tests notes 16) |
| --- | --- | --- | --- | --- |
| `old_enmity` | 47 (23.5%) | — | 106 | 14 |
| `dominion` | 30 (15.0%) | 15 | 7 | 56 |
| `realm_besieged` | 25 (12.5%) | — | 18 | 55 |
| `last_refuge` | 24 (12.0%) | 45 | 15 | 51 |
| `scourge` | 20 (10.0%) | 50 | 130 | 137 |
| `long_war` | 17 (8.5%) | 7 | 1 | 110 |
| `horror_sealed` | 11 (5.5%) | 4 | 48 | 165 |
| `fallen_realm` | 7 (3.5%) | 33 | 38 | 168 |
| `dark_relic` | 6 (3.0%) | 25 | 34 | 22 |
| `horror_awake` | 6 (3.0%) | 12 | 16 | 31 |
| `hidden_faith` | 3 (1.5%) | 5 | 29 | 167 |
| `hoard_regalia` | 2 (1.0%) | 4 | 2 | 164 (also 19) |
| `blighted_land` | 2 (1.0%) | 0 | 8 | 10 (also 152) |
| `great_delve`, `elder_seat` | 0 | 0 | never | none |

- With the starting values `old_enmity` was the great matter of 148 worlds (74%) and 173 worlds changed kind against 0.62.0 (L-E12). With the shipped bases 118 changed at round 1; round 2 changed one more world (seed 86).
- `old_enmity` and `scourge` are each present, great or lesser, in about three worlds of four. `long_war` is the great matter in 17 of the 18 worlds that have a candidate.
- `fallen_realm`, `dark_relic` and `scourge` fell against 0.62.0 to the two new kinds, `dominion` and `long_war`; they stay common as lesser matters. The kinds that are not a quarrel of realms are the kinds whose leads often have no living speaker, so the spread of kinds and MS3 pull against each other (calibration 3 and 6).
- Lesser matters per world, 0/1/2/3: 12/27/58/103 worlds. No lesser-matter witness is kept by the tests: every regular kind is now a great matter somewhere.
- Other witnesses (tests notes 17, calibration 5.1): the ladder world, seed 123, "The War for Sprayholt", step 2; a dark side with `unleash` on the great matter, seed 21 (`horror_sealed`); a great matter resting on DARK step 4, seed 133; `side_pass` 1, seed 95; sides of rules 3, 4 and 5 on the great matter, seeds 22, 137 and 10; a rumour-rich world, seed 104 (nine settlements).
- The fit: thirteen bases were fitted to 200 worlds. On the holdout seeds 200 to 299, at round 1, the largest kind was 15% and 98 of 100 worlds were two-sided (calibration 6). K15's third form "The Marches of {heart}" will repeat a region's name on other seeds now and then.

### 23.5 The poorest world and the dullest worlds (r4)

- **The poorest world** by sides + voices + endings + places + keys + events (L-E39): **seed 152, "The Blight on the Drowsing Reaches"**, `blighted_land`, unredressed, score 1563: 2 sides, 2 voices, 2 endings, 7 places, 4 keys, 3 events, sum 20; 3 rumour settlements. It is two-sided, not thin and not widened. Round 2 did not change it: three events of 5930 to 5978 and two parties (critic). It replaces seed 87 as the floor case and is the `poorest` witness of the tests.
- **The least side richness** (MS12; validation): **seed 70, "The Bane of the Weathered Tangle"**, `dark_relic`, contained: 2 sides (`destroy`, and the dark side's `unleash`), 1 voice, 2 endings, 5 actors with a stance; sum 10. **The least richness of GM12** (validation): **seed 122, "Esmi the Black, Scourge of the Warrens of Nitch"**, `scourge`, unredressed, richness 16 (places 5, actors 7, keys 2, events 5): 3 sides (`recover`, `keep`, `possess`), 3 voices, 4 endings. On the holdout the least side richness is 9 (seed 233, one-sided).
- **Next**: seed 122, "Esmi the Black, Scourge of the Warrens of Nitch" (22); then seeds 50, 160 and 187 (25 each). Seed 87, "The Twilight of the Dald League", the poorest at round 1 with 19, now has 27.
- **Lowest score**, unchanged by round 2 (invariant 28): 929, seed 41, "Gik, Scourge of the Circle of Shyia"; then seeds 53 (961) and 133 (964).
- **One side only**: no world of 200. No world is thin, widened or sideless.
- **The dullest eight by the critic's reading** after round 2: 160 (two parties, no third, no lesser matter); 122 (a dragon asleep since 5729, five events, both keys annals); 178 (a dragon asleep since 5111, two sides, no lesser matter); 53 (the dead asleep since 5984; the cult cannot be spoken to; no lesser matter); 152 (the floor case); 187 (two sides, one voice; the wronged want nothing); 87 (two actors and one want); 133 (a griffin with 95 dead; its cult now has a voice; still alone in its world).
- Seeds 133, 122 and 160 hold a realm split by a disputed succession that no kind covers. They gained little in round 2, as r3 expected; the answer is the kind of Q-P6-09e-9 (27, 29 item 1).

### 23.6 The dark line (MS15; L-E3, L-E10, L-E24)

Round 2 changed no rule of 9.6, and the one world that changed kind (seed 86) is of neither a dark kind before nor after. The figures below are the calibration's unless marked; validation measured them again after round 2 and found them equal (43 great matters of a dark kind, 25 with a dark side, steps 3/6/15/1, `unleash` in 21, 103 and 128 worlds), but for the voiced dark sides, 16. Holdout (validation): 25 great matters of a dark kind, 12 with a dark side, steps 4/0/8/0; `unleash` in the great matter of 6 worlds and in some matter of 53; a dark side in some matter of 67.

- Great matters of kind 1, 2, 3 or 5: 43 (21.5%). With a dark side: **25**, before and after round 2 (seeds 13, 21, 22, 41, 43, 53, 70, 72, 92, 94, 96, 101, 104, 108, 119, 127, 128, 133, 137, 142, 149, 165, 175, 187, 194). By DARK step 1/2/3/4: 3/6/15/1. The lead is a cult in 10 and an evil realm in 15; 15 had a voice at round 1.
- **Step 4 alone** makes the second side in one world, seed 133, far under the one in five of L-E3. After round 2 that cult has a voice, the ruler of the clan whose faith it is (critic).
- **`unleash`** is an ending of the great matter in 21 worlds (10.5%) and of some matter in 103 (51.5%); a dark side is in some matter of 128 worlds (64%). The lesser matters are mostly scourges and sealed horrors, and a sleeping monster counts as contained (L-E10), so a scourge's dark side nearly always wants to wake it. Not changed (L-E24).
- **The critic's judgement**: as an ending of the great matter `unleash` is not too frequent, and the cult cases have reasons (137, 43). It is cheap where an evil realm at enmity with any victim suffices (DARK step 3; 29 item 27). At round 1 ten of 118 dark endings carried allies that were its victims; the bars removed those (MS17).

### 23.7 Paths no default world reaches (r4)

None of these occurs in seeds 0 to 199 at the shipped values. Each is proved by fixtures only where one is named, is deterministic by the audit's reading, and is under no cross-compiler hash case. They join the project's list of paths unproven outside fixtures (29 item 18).

| Path | Section | Proved by |
| --- | --- | --- |
| the fallback side, rule 10, and its ending | 9.3 | grids; none in 300 worlds (L-E23) |
| `matter.sideless` 1 | 9.3 | — |
| a one-sided great matter | 6.1 | grids; the tests assert the golden has no witness line for it |
| the widening, and the stances assigned again after it | 6.2, 3 | grids of 09b |
| a widened matter with an advocate; the cut and find-again of advocates | 10.3, 3 (I-25) | — |
| K7's extra ending without a conqueror | 10.2 (I-10) | — |
| a figure that leads one side and would be the voice of another | 11.1 | — |
| the guard of the merge deciding; the holder clause of merge test 3 | 9.2.2 | the guard by grid; the holder clause by none (24.1) |
| bar B4 as the reported bar; a K4 subject that was cast out | 9.5.1, 9.2.1 | grids for B4; none for K4 |
| a co-lead named the loser by its side's ending | 16 (audit A10) | — |

Reached by few seeds: ladder step 2 (seed 123 only), `side_pass` 1 (12 seeds), merged sides on a great matter (5 seeds), a borrowed voice on a great matter (4), an advocate row added by step 10 (3 rows in 200 worlds). Validation took seeds 123, 38 and 21 into account for the hash cases (L-E28): seeds 123 and 21 are cases (24.1); seed 38 is not, and none of the 27 cases is one of the twelve `side_pass` seeds, so that path is under no cross-compiler hash (L-E49; 29 item 36).

## 24. Tests, reference and golden values

**Reference.** `worldgen/tests/reference/p6_09b_matter_reference.py` is **extended in place** to the stage at 0.63.0 (one stage, one reference), written from this spec alone: K14, K15, 4.3, 5, 6, 7 to 12 (9.6 and 12.5 included). Its commands gain `sides` (the sides, endings, stances and rumours of every matter of a world, the dark side with its DARK step) and the census rows of 23 (MS15 and MS16 among them). Gate: `check-world --cli` with 0 differences on 30 worlds at 1024 and 10 at 512 before any shipped-world line is recorded.

**Hand fixtures.** `worldgen/tests/data/matter/grids.txt` keeps its grids; its grid `base` also sets `sides_margin=0 deaths_cap=0 recent_cap=0` and both new kinds `enabled=0`, so every hand-worked `expect` line on score and choice stands but two margin lines, which 4.3 moves whatever the tuning (tests notes F-4); since calibration the two base grids also set every `base` to the value the hand arithmetic was worked with; `expect` lines on rows that 7 or 12 change (actors, keys, places) are worked again by hand and listed in the tests notes. New file `grids-sides.txt`, each grid worked by hand before the reference runs:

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

**As built** (tests notes Parts 1 to 6):

- Three more entries came with round 2: `worldgen-tests-matter-sides-r3-unit` (`derive_matter_p609e_r3_unit_test.cpp`: the round 2 grids, and the reference's diagnostic lines `bar`, `colead`, `guard`, `advocate`, `borrow`, `k6step`), `worldgen-tests-matter-sides-r3-property` (`derive_matter_p609e_r3_property_test.cpp`: invariants 23 to 27 on seeds 0 to 9 at 512, `co_leads`, the witness list) and `worldgen-tests-slow-matter-sides-r3` (the witness worlds of round 2 at 1024, 24.1). The stage has **18 matter and partition entries, all green** on `linux-gcc-release`, the three slow ones among them. At validation: the full default suite 248 of 248 on `linux-gcc-release` and on `linux-clang-asan`; the matter, golden and partition entries 49 of 49 on each of `linux-clang-release`, `linux-gcc-debug` and `linux-clang-debug`; the three slow matter entries 3 of 3 on `linux-gcc-release`; lint 0 findings. MSVC: not measured at validation (CI scope `stage`, the lead's).
- `grids-sides.txt` holds 131 grids (45 of round 1, 75 of round 2, 11 for L-E32 to L-E34); with `grids.txt` 186 grids and 658 hand-worked `expect` lines, 0 failures. `p6-09e-sides.txt` has 6,059 lines.
- **Fixture families of the list above that were not written** (tests notes 8): `ladder-2-years`; `x-wider` per line of 4.3 (K2 and K8 are covered through other grids); the caps of `actors-new`; stance 2 and the three clauses of an aggrieved vassal apart; `sides-k03`, `-k04`, `-k06`, `-k07`, `-k10` to `-k13` as grids of their own (their lines run in the older grids and in 200 worlds); `sideless`; `sides_max`; `dark-k05` awake and asleep; the tie-breaks of DARK; the loser of `unleash` by its second clause; a region court; a ruined seat; `endings_max`; `keys-reason` 2 to 7; link ties 3 to 5; the voice of a figure lead and of a god. `opposed` is checked as a whole table in the golden, not by grids. They go to P6-10 (29 item 31).
- The DARK step is not exposed by the stage (tests notes F-11): the reference's `dark` lines and the six diagnostic prefixes of round 2 are left out of the comparison with the engine. The count by step is the reference's.
- Reader cases: `GM2-row` deletes kind 15; a case meant for GM5 may be reported by GM9 or GM10 first (16). 42 cases of this stage and 34 of 09b, and `GM9-loser` from round 2.
- Witnesses: one great-matter witness per regular kind (23.4) and the ladder world 123; no lesser-matter witness. The `sides_witness` lines of `p6-09e-sides.txt` hold the kinds 14 and 15, rules 3, 4, 5 and 11, `unleash`, `dark_step_4`, `side_pass`, `rumour_rich`, `ladder` and `poorest` (seed 152 since round 2). The golden holds no line for a one-sided world or a side of rule 10, and the case asserts that.
- The nine `dossier` lines of the golden, the world pins, `p3-01-data.txt` and `p6-09e-identity.txt` are validation's, **recorded at commit 7f6547d8** (r5): the 27 world pins after the five Linux presets agreed; the nine dossier hashes from the engine's text, the same on GCC and Clang (they prove stability, not correctness, as at 09b); the content hashes from `p3_data_reference.py`, extended by validation to 0.63.0 and accepted by L-E49, the engine printing the same; `p6-09e-identity.txt` (530 lines, five worlds) from the 0.62.0 binary, never re-recorded. The slow entry of the list above also has no one-sided witness: no world holds one.

**Hash case**: `p6-sides-1024`: a default seed whose great matter is two-sided with at least three sides, a voice for each of the first two, a side of rule 3, 4 or 5, an uncommitted actor, a link, a key of reason 1 to 3 and rumour rows of sources 1 and 2; when no seed holds all, the one holding the most, the rest named by validation. A second case **`p6-dark-1024`**: a default seed whose great matter has a side of rule 11 that wants `unleash`; when seeds 0 to 199 hold none, one with a dark side at large, or with `unleash` in a lesser matter, and validation says which. `p6-matter-1024` stays.

**As recorded** (validation; L-E49): **`p6-sides-1024` is seed 123**, "The War for Sprayholt", the one world chosen on ladder step 2: two sides and a `reconcile` ending whose advocate is an uncommitted realm (role 5, side 0). **`p6-dark-1024` is seed 21**, "The Shut Gate of Nammdou's Delving", a sealed horror: a dark side (rule 11) whose ending is `unleash`, and a merged side with a co-lead; four endings, two lesser matters, 25 links. All 27 cases are identical across the five Linux presets. Seed 38 (`side_pass` 1) is not a case (29 item 36).

**Work split.** Engineer: 3 to 18 but the reference. Test writer: the reference, `grids-sides.txt`, goldens, entries. Validation: the identity golden, the census and calibration of 23, the two hash cases, the pins. Viewer engineer: 19. Determinism auditor: 22 and A2. World critic: the dossiers of the seven evidence seeds and thirteen more, at least three of them with a dark side, answering: is the matter the one a reader would name; are the sides real parties with wants a reader finds in the history; is any side or ending false to the record; is the dark party one a reader would believe wants the thing loosed (step 4 above all); do the rumour settlements point a traveller the right way; can a line of more than fetch steps be written from each dossier.

**Order of implementation.** 1 identity golden and the starting census (validation, test writer). 2 schema 38, data, tuning, empty new tables; gate: identity. 3 K14, K15, 4.3, 5; gate: reference agreement on candidates, 30 worlds. 4 actors, stances, sides with the dark side, endings, voices (7 to 11). 5 the choice (6). 6 keys, links, rumours, titles (12, 13). 7 reader, reports, CLI. 8 calibration, goldens, hash case, viewer, audit, critic.

### 24.1 Round 2 (r3)

**As built after round 1.** The reference and the engine agree on 200 of 200 worlds at the calibrated bases. Witness seeds for the tests are the calibration's (L-E25; 23.1 and its section 5.1): per kind the great matters taken as first candidate by the widest margin (`hoard_regalia` 164 and 19, `blighted_land` 10 and 152 have two each); the ladder world 123; a dark side on the great matter 21 and 137; DARK step 4 alone 133; `side_pass` 1 seed 95. Validation's hash cases take seeds 123, 38 and 21 into account (L-E28).

**Reference.** `p6_09b_matter_reference.py` is extended in place, from this revision alone, with 0 (the five new words), 4.3.1, 7.2 step 10, 8 (the amendments), 9.2.1, 9.2.2, 9.5 and 9.5.1, 10.1, 10.3, 11.1.1 and the court of 12.1. Its `sides` command prints per side its co-leads and whether its voice is borrowed (and by which row); per actor its route, the bar that moved it (B1 to B4) and whether 10.3 made it an advocate; per K6 matter the step of 4.3.1 that took each stored event. Its census gains MS17 to MS22 and the five seeds of 23.2. Gate as before: `check-world --cli` with 0 differences on 30 worlds at 1024 and 10 at 512 before a shipped-world line is recorded, then on all 200.

**Hand fixtures**, new grids in `grids-sides.txt`, each worked by hand before the reference runs; each rule has one case that holds and one that fails by one row:

- `bar-loser` (B1): the holder of the heart on a `possess` side becomes uncommitted and wants `keep`; an order whose realm is the loser; an enemy with two opposed sides, barred from the first, goes to the second; barred from both: side 0; a lead, a voice and a god are not barred.
- `bar-wronged` (B2): a `war` row and an `enmity` row in force with the lead; with a co-lead; a sack of X by the lead's realm; the same sack outside X (no bar); the sack set aside by a newer alliance and by a newer vassal bond, and not by an older one; a past `war_declared` alone (no bar); a realm of V on the dark side, on a `keep` (8, m) side, on a side of rule 3; a realm in V⁺ only through a 25, a 22 and a 120; a kind outside the four (clause b never holds).
- `bar-parted` (B3 and test 5): a vassal freed by a 126; a 125 with the bond ended; a 125 with the bond still in force (not parted, aggrieved); a newer alliance (not parted); an older alliance (parted); the 128 clause of test 5 void for the pair in both directions; the freed realm wants `throw off` (10.1 row 2) and favours that ending when one is stored.
- `cast-out` (9.2.1, B4): a.`civ` = K(a) leads `destroy`, no `recover` side and no `recover` ending; a.`civ` ≠ K(a): both sides; a later 115 or 112 by k, and k holding it again: K(a) = 0 and the lines of r2; k not live; K(a) as a non-lead actor kept off `recover`, `possess`, `keep` and `unleash` and wanting `destroy`.
- `merge` (9.2.2): two allied leads with one want and object become one side with a co-lead, one ending, renumbered `seq`; allied by an `alliance` row, by a vassal bond either way, by an event of X; different wants; at enmity; parted; the dark side as t (no merge); B2 (a) against a co-lead; the guard (two allied `possess` leads that are the only two sides stay two); three sides of which the last two merge and the matter stays two-sided; three allied leads into one side; an actor allied with the co-lead only is on the merged side; the co-lead's stance by each of tests 1, 2, 5 and the default.
- `advocate` (10.3, 10.1 rows 5 and 7): a realm that refused, already an actor (10.1 row 7); one that is no actor, added at step 10; two candidates and the order between them; one at enmity with a party (passed over); the trade-with-both candidate; a hunting order and a hunting realm for `destroy` (8, m); K(a) for `destroy` (10, a); a candidate whose stance gives it a side (passed over); an ending already favoured (nothing added); the floor test not counting step 10.
- `voice-host` (11.1.1): an order with a dead master takes the ruler of S(o); of o.`civ` when S(o) is 0; a ruler that is already the voice of its own realm's side is passed over (pass 1 before pass 2); a cult taken in by a 107; turned on by a later 108 (no voice); a hidden cult no realm took in; a god lead (no voice); the court at the host's seat and the rumour of source 1 there; stance 9 for a borrowed voice that was already an actor.
- `k06-wars` (4.3.1): a foe with two wars: the last war's declaration, end and takings by the order of step 1; battles taken when takings are fewer than two; the cap of four events of step 2; the rest by salience; `events_max` reached inside step 1; no foe and an empty W; the score equal with and without W; an actor's `event` read from W.
- `stance-7-route`: a hunter with a `destroy` side; with a `recover` side only (uncommitted, wants `destroy`).
- `wording` (18.1, in `derive_matter_p609e_test.cpp` and the CLI test, on fixtures): one line for each of W1 to W7, with the K9 and the other form of W1, both tails of W3 for each object type, both forms of W4, a sleeping and a waking monster for W5.

- After the rulings on round 2 (tests notes 29): `vplus-war`, `vplus-war-not`, `vplus-war-outside` (the one fixture that tells the two readings of L-E32 (a) apart, L-E41), `vplus-claim`, `vplus-claimant`, `vplus-loser-ally`, `vplus-winner-ally`; `both-allied`, `both-allied-one`, `both-allied-added` (L-E33); `dead-want` (L-E34).

**As built.** The grids carry these names: `bar-loser*`, `bar-route*`, `bar-war*`, `bar-enmity-both`, `bar-sack*`, `bar-dark*`, `parted-*`, `cast-out*`, `merge*`, `adv-*`, `voice-*`, `k6`, `k6-wars*`, `hunter-destroy`, and those of the last bullet. **Dropped from the list of r3 because they cannot be built (tests notes F-15; L-E38):** a figure barred by B1 (a figure never has a routed stance); leads allied "by an order and its realm" and "a co-lead's ruler before the host's" (no two lines of 9.2 give an order and a realm one want and an equal object); the dark side "as s" of a merge (it is always the last side); the holder clause of merge test 3 (no pair of lines reaches it with allied leads); "one advocate not taken for two endings" (no kind has two such endings with one candidate); equivalent but unequal objects. The case of L-E34 with the bearer alive cannot be built either: a living corrupted bearer is no actor. In `cast-out`, B4 alone decides only for `recover` (grid `cast-out-barred-keep`: B2 (b) holds first). Of `wording`: W1, W2, W5 and W7 have a slow case on the critic's worlds and W3 the CLI test (L-E43); W4 and W6 have no test (29 item 31).

Two `expect` lines of round 1 moved and were worked again by hand (tests notes 23): the hunter of `dark-k01` (side 0, wants `destroy`), and the realm at war with both parties in `k08-long-war` and the three `titles-*` grids (barred by B2 (a), side 0, want 0). No other result line of a round 1 grid differs but for the diagnostic lines.

**Property tests.** Invariants 23 to 28 join `derive_matter_p609e_property_test.cpp` by an independent scan (invariant 23 is the rule-1 invariant: it reads `matter_actor`, `matter_side`, `matter_ending`, `relation` and `event`, and does not call the stage's bar code). Invariant 28 is checked by the reference's census, not by a C++ test (it compares two builds).

**Witness worlds of round 2** (slow suite, 1024; each asserts the named fact, not a row hash):

| Rule | Seeds | Asserts |
| --- | --- | --- |
| F1, B1 | 15 | the home realm of the heart region is on neither side and favours no ending that names it the loser |
| F1, B2 | 22, 70, 119, and 187 by L-E32 | the realm the critic named is not on the bearer's or the dark side |
| F1, test 5 | 56 | the freed realm is not on the overlord's side (by the parted amendment of test 5; nobody is barred) |
| F10 | 70 | the caster-out leads or favours `destroy`; no `recover` side is led by it |
| F2a | 183, 21 | no two stored sides with the same want, equal object and allied leads; a side with a co-lead exists |
| F2b | 14 | the `reconcile` ending has a favouring actor that is a realm of an `ally_refused` |
| F6 | 42 | side 1 has a voice, the ruler at E of the order's host |
| F5 | 60, 87 | at least 6 stored events; a `war_declared` and a peace, truce or `war_won` among them |

A witness seed whose great matter is no longer the kind the critic read is reported and replaced by validation with a seed that shows the same rule. As built the golden holds thirteen `r3_witness` lines: `bar_loser` 15; `bar_wronged` 22, 70, 119, 187; `parted` 56; `cast_out` 70; `merged` 183, 21; `advocate` 14; `voice` 42; `k6_wars` 60, 87. The slow case also holds W1, W2, W5 and W7 on those worlds (seed 87: "wants to be restored"; seed 56: only the realm itself "keeps its vassals").

**Goldens.** `p6-09b-matter.txt` and `p6-09e-sides.txt` are re-recorded from the extended reference after the gate; the grids above join `p6-09e-sides.txt`. `p6-09e-identity.txt` is not touched. No pin of the content hash moves unless 23.2's calibration changes a value.

**CTest entries.** As built, round 2 has three entries of its own, each with a `SHARD` or `SLOW` line (24, "As built"): `worldgen-tests-matter-sides-r3-unit`, `-matter-sides-r3-property` and `worldgen-tests-slow-matter-sides-r3`. r3 had planned none. The round 1 unit loops skip the round 2 grids and leave the diagnostic lines out of the comparison (L-E43, D-1). Reader case `GM9-loser` runs with the others in `worldgen-tests-matter-sides`. Invariant 28 has no C++ test; it is the reference's census.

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
- D-32 (r4; L-E32, L-E41) The wronged set reaches the realms a relic's corruption turned a war or a claim on, read by the cause alone, and the allies that lost a battle of the matter (9.5.1).
- D-33 (r4; L-E33) A realm allied to the leads of two opposed sides takes neither; it is uncommitted and, in a war or an enmity, a voice for peace (9.5).
- D-34 (r4; L-E34, L-E31) The dead want nothing. A party that history names for an ending may be added as its advocate although 10.1 already gives it that want (10.1, 10.3).
- D-35 (r4; L-E36, L-E42, L-E45) Bounds that the stored history cannot meet are restated as measured, not forced: an ending gets an advocate only where a candidate qualifies, and a side a voice only where a living ruler stands with it. No third round; what is left is in 29.

## 27. Questions for Paul

All nine are decided. Q-P6-09e-1 to 8 were decided by Paul on 2026-12-27, each as recommended; the body of the spec is that decision. Q-P6-09e-9 was raised in r3 and decided by Paul on 2026-12-27; it is built in P6-10. The questions and recommendations stand below for the record. None is open.

- **Q-P6-09e-1 How strongly should the choice prefer a matter with two sides?** As specified a two-sided candidate is taken ahead of a one-sided leader when its score is within 400 of it; calibration may widen that. The other way is strict: any worthy two-sided matter beats any one-sided one, however large the one-sided story. *Recommendation:* the margin; strict preference would put a small feud above a dragon that emptied a realm. **Decided (Paul, 2026-12-27): the margin. "I agree, variety is good."** (6.2)
- **Q-P6-09e-2 May a world's great matter stay one-sided when its history holds no second side?** The target is two sides in at least 95% of worlds, every exception named by seed. The critic's bar is every world. *Recommendation:* allow up to 5%; the generator never invents a party that history does not hold, and such a world still has two endings and a side to join. **Decided (2026-12-27): agreed; up to 5%, each named by seed.** (MS1)
- **Q-P6-09e-3 The hold that sealed a horror is stored as wanting its delvings reopened,** against the order or ally that keeps the gate, when the seal took a mine with it. *Recommendation:* yes; it is the critic's reading of seed 125 and gives a sealed horror something to decide. The other way stores the hold as a keeper of the seal and leaves most sealed horrors one-sided. **Decided (2026-12-27): agreed; the hold wants its delvings reopened.** (9.2 K2)
- **Q-P6-09e-4 A "shielded" realm.** A realm the monster never struck, at war or in enmity with those it did, is stored as wanting the monster kept. History records the wars, not the wish. *Recommendation:* store it, with its rule code, so a quest writer can present it as a temptation the realm may take or refuse, not as declared policy. **Decided (2026-12-27): agreed; stored with rule 4.** (9.1 SHIELD)
- **Q-P6-09e-5 A god's side.** Gods do not act in the present (design 9), so the side of a god that loosed a monster is led by its living cult; with no cult the side is stored but cannot be joined and does not count as a second side. *Recommendation:* as specified. **Decided (2026-12-27): agreed.** (9.1 FAITHFUL, 11.1)
- **Q-P6-09e-6 Who first tells the player.** The stage stores, per side, the realm or order whose standing opens it, its ruler or master as voice, and a service it would value; it stores no person at the approach town. *Recommendation:* store no informant; rumours start at the approach town as before, and the runtime picks who talks there. The gate "do some work first" is the side's service. **Decided (2026-12-27): "Agreed, maybe with some rumors to be heard in an inn or pub to point the player towards the right direction."** No informant is stored; r2 stores the rumour settlements of the matter and of each side and what each points at (12.5, `matter_rumour`, MS16).
- **Q-P6-09e-7 Peace as an ending.** An open war and an old enmity store an ending in which the two realms are reconciled, favoured by realms allied or trading with both. *Recommendation:* yes; it is the one ending in which no realm loses, and it gives a line of persuasion with no fetch step. **Decided (2026-12-27): agreed.** (10.2)
- **Q-P6-09e-8 Dark endings.** Stored endings include ones in which the dark side gains: a seal broken to loose a horror on an enemy, a cult taking its god's relic, a people finished off. *Recommendation:* store them; design 9 lets the player break what is contained by choice, and competing choices need a real other side. The record does not mark an ending good or evil. **Decided (2026-12-27): "Agreed and the goal of an evil version of the great matter might be to unleash it, maybe given by an evil god cult or goblins."** r2 adds the dark side: where a horror or relic is contained or could be, the cult of an evil god or a realm of an evil people at enmity with the victims is a side of its own with opener, voice, service and rumour settlements, and its ending is `unleash` when the thing is contained (9.6, MS15).

Points r2 left to the lead's judgement were ruled: step 4 of DARK stands (L-E3; it alone makes the second side in one world of 200, seed 133); the dark side counts toward two-sidedness (L-E2).

**Raised in r3, decided:**

- **Q-P6-09e-9 A kind "a realm divided"?** (L-E27; the critic's F4, R6.) Twelve worlds have no lesser matter, the same twelve as at 0.62.0 (34, 41, 43, 53, 72, 108, 122, 123, 133, 160, 178, 197). Three of the dullest (133, 122, 160) hold a realm split by a disputed succession within about 150 years (`succession_disputed` with a `new_realm`, `civ_seceded`), which no kind covers. A fourteenth regular kind would make the two halves its sides, each with a ruler, a claim and a seat. It is a design change (design 5 lists the kinds by example) and moves the choice in every world. *Recommendation:* add it in P6-10 with its own spec section, calibration and a target that every world has a lesser matter; not in this stage. **Decided (Paul, 2026-12-27; L-E44): "I do like a realm divided as a great matter".** The kind "a realm divided" is added in P6-10 and may be a world's great matter, not only a lesser one. Nothing of it is built in this stage (29 item 1). The lead records the decision in `docs/design/proposals.md` and in the decided section of `docs/questions-for-paul.md` at the merge.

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
- **R3-6 Who hosts a body without a speaker.** An order: the `serves` row (S(o)), else its `civ`. A cult: no present leader is stored (only `founder`). r3 also said that no host relation is stored; that was wrong: the relation kinds `cult_in` and `faith_of` exist (48 rows in seed 70; L-E37) and are not read in this stage (29 item 9). The host is read as the realm whose latest event about the cult is its adoption (107) or its change of faith to it (130, role `faction`). The engineer confirms that `faction` of a 130 is the faith taken up and `former` the one left; if not, row 4 of 11.1.1 uses 107 alone. The critic's R5 "a cult's present leader" cannot be met from stored rows (29).
- **R3-7 Ties to both sides** (the `reconcile` advocate): read as an `alliance` or `trade` row in force at E with both parties, as 10.1 already read it. A dynastic tie between realms is not stored as a relation.
- **R3-8 The wars of a people and its foe.** Read by participants: an event of the listed kinds naming the foe and any realm of the race, ended realms included. A war in which the foe fought only as an ally is therefore gathered when a battle names both; a `war_declared` between two other realms is not.
- **R3-9 A co-lead has no stored mark** (9.2.2). If the lead wants one in the world file, it is a new code in a stored column (a role 15 `co-lead`) and bumps the schema (FA-03a R-g7); this spec does not ask for it.

**Confirmed at round 2** (impl notes "Round 2"; tests notes 21; L-E30 item 7):

- R3-1: seed 70's 1,830 dead are `loser_dead` of event 1149, `battle_led` (85), year 5090, an event of X, with the Court of Osmiell as `loser`: the Court is in V⁺. The definition was short for the `loser_ally` of that battle and for seed 187, where the corruption caused a claim and a war; L-E32 widened V⁺ (9.5.1).
- R3-2, R3-3, R3-4, R3-7, R3-8, R3-9: built as read. Roles confirmed in the catalogue: 125 `rebel`, `overlord`; 126 `vassal`, `overlord`; 112 `taker`, `from`; 115 and 119 `civilization`; 120 `civilization`, `ruler`, `artifact`.
- R3-5: no K4 subject in 200 worlds has a 119.
- R3-6: role `faction` of a 130 is the faith taken up (with `god`), `former` the one left.

**Which readings stand at r4.**

- Engineer (impl notes): I-1 to I-4, I-6 to I-8, I-10, I-12 to I-19, I-21 to I-26 stand and are in the text. Withdrawn: I-5 in its first part (L-E14), I-9 (L-E6), I-11 in part (L-E15), I-20 (L-E40).
- Test writer (tests notes): T-1 to T-32 and T-34 to T-40 stand as far as the comparison proves them: reference and engine agree on 200 default worlds and on every grid. T-33 is withdrawn (L-E34). T-20 and I-8 word the widening differently (T-20: widened actors get stance 0 and the sides are those of before; I-8: stances, sides, wants and endings are computed again); they agree on every grid, and no default world is widened, so the difference in wording is not settled by a world (29 item 18). Spec faults F-1 to F-15 are each corrected at the section they name: F-1 (9.3, 16), F-2 (8), F-3 (the actors term of the floor test cannot fail in a world with a live realm, since rule 10 gives a lead: a consequence, for the record), F-4 (24), F-5 (0, 23.6), F-6 (14.2), F-7 (23), F-8 (8, 18.1), F-9 and F-10 (16, 24), F-11 (24), F-12 (10.3), F-13 (9.5.1), F-14 (9.5), F-15 (24.1).
- Defects found by the comparison and fixed: the engine's D-1 and D-2 of round 1 (L-E17); the test-side D-1 to D-3 of round 2 (L-E43). No point is left where engine and reference differ.

**Points of r3 for the lead.**

- **Schema 38 as built is unchanged by r3**: no column, table, code, tuning field or `meta` key. New *uses* of existing codes: an actor of `side` 0 with a want `reconcile`, `destroy` or `throw off` and an `ending` (advocates, 10.3); a `matter_side.voice` that is no ruler, master or founder of the lead (11.1.1); a role-5 actor row after the voices (step 10). The proposals entry for schema 38 gains one line on these; no new entry is needed for the schema.
- **Three choices this revision made that the lead may want the other way**: (1) K6's gathered wars stay out of the score (D-30); putting them in is one line of 4.3.1 and costs a recalibration of `last_refuge`. (2) A barred ally (stance 1, 3, 5) becomes uncommitted and is not sent to the opposing side (9.5.1). (3) A hunter (stance 7) no longer joins a `recover` side (9.5). **All three stand as written (L-E30 items 1 to 3).**
- **Proposals entries to file** (this agent edits only the spec): "Design 5: no party of a matter stands on the side that works its own loss; an ending that no side leads has an advocate where history stores one (world critic R1, R3)"; "Design 5: a kind for a realm divided by a disputed succession (Q-P6-09e-9; critic R6)"; "Design 5, Rumours: rumours stored far from the sides (critic R7), for P6-10".
- **Questions file**: row Q-P6-09e-9, decided 2026-12-27 (27).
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

**Left by the build, the audit and the reviews (r4).** The bullets above are r2's list and stand. The numbered items below replace r3's table. Each names its source: "critic" is `docs/reviews/p6-09e-world-critic.md` (F, R) and `-round2.md` (G); "audit" is `docs/reviews/p6-09e-matter-sides-audit.md` (A); L-E is a lead ruling. No third round was made (L-E45).

**For P6-10, the phase close.**

1. **The kind "a realm divided"** (Q-P6-09e-9, decided by Paul 2026-12-27: "I do like a realm divided as a great matter"; L-E27, L-E44; critic F4, R6). A regular kind for a realm split by a disputed succession (`succession_disputed` with a `new_realm`, `civ_seceded`) within about 150 years; the two halves are its sides, each with a ruler, a claim and a seat. It may be a world's great matter. It needs its own spec section, data file, title forms, a calibration of all bases (the choice moves in every world), a schema bump for the new kind code, and a target that every world has a lesser matter. Seeds 133, 122 and 160 are its evidence.
2. **The prize of an old enmity** (critic F3, R2): one region after four to eight wars; in 13 of 48 worlds a region neither party holds. After round 2 the holder is uncommitted and wants to keep it (10.1 row 5) but is still no side, and loses in every ending (seed 15). Make the holder a side (`keep`), or take a heart that one of the two holds.
3. **Twelve worlds with no lesser matter** (critic F4; MS9): seeds 34, 41, 43, 53, 72, 108, 122, 123, 133, 160, 178, 197, the same twelve as at 0.62.0. Answered by item 1 as far as their histories hold a divided realm; measured again there. Also from R6: a god's gifts of arms to the actors, stored as a tie for the dark side (seed 133).
4. **Rumours that lead, not only locate** (critic F7, R7): rows in towns of uninvolved realms; a pointer at a key, a named voice, an uncommitted party or an advocate; a border row never pointing at a race (18.1 W2 fixes the print only). Nothing stored says where far talk should point.
5. **Key reasons beyond ownership** (critic F8, R8): "forged for" (522 of 821 keys) split into a lead's and a bystander's; keys tied to the want object; "taken from" 8 and "buried with" 0; names for the `pz` items, with the names work of 09b 29 item 11.
6. **Titles** (critic 5(h), F8 of 09b): "The Marches of the Ashes of Gragg-Krazz Pit" (125), "The Terror of the Barrows of the Barrows of Sheaves" (53), 64-character feud titles (15, 49), "The Marches of X" naming no party (24 worlds) and repeating region names on other seeds (calibration 6), "Nond Unbound" for a sleeper (92), the numeral, "The Terror of …"; unnamed heart and key places ("den (si380)", 57 in 48 worlds).
7. **A last refuge's foe wants nothing a player can do** (critic F2, G4, R3): in 23 of 24 last refuges the foe "wants to leave" the heir "as it is"; let it `possess` the last town or `destroy`. Of the same finding: 10 great matters still have two endings of which one is `keep` (29 at round 1); `reopen` and `keep sealed` name no loser (29 endings at round 1).
8. **A borrowed voice against his own realm** (critic G1, R1): seed 119 lesser matter 3 (Meva, ruler of Othind, speaks for the cult's "unleash" while Othind favours "keep sealed"); seed 138 lesser matter 2. Do not borrow a host's ruler when the host realm leads, sits on or favours another side of that matter; print the faith as the tie (seed 133 is the good form).
9. **One voiced side; cults without a host** (critic G2, F6; L-E36, L-E37; MS20): eight great matters have one side a player can speak to (29, 70, 105, 119, 167, 183, 187, 189), and in eleven the first side has no voice. The cases left: a cult that no realm took in; an order whose realm's ruler already speaks for another side; an order whose realm is dead. P6-10 decides whether the stored relation kinds `cult_in` and `faith_of` give a cult its host (11.1.1 does not read them). A cult's present leader is not stored and would need history.
10. **Uncommitted actors that want nothing** (critic G3, R2): 540 of 732. A victim taken off its tormentor's side prints like any bystander and favours no ending (seeds 70, 187, 22). An actor barred as wronged is a natural advocate of `destroy`, `restore` or `throw off` against the one that wronged it; print "wronged by".
11. **Endings with no advocate** (L-E42; critic F2, 4(f); MS19): 38 of 64 `reconcile` endings and 28 `destroy` endings of great matters, 66 of 570 over all outcomes. In 14 a listed candidate exists but leads or sits on a side. Outcomes `keep sealed`, `possess`, `restore` and `keep` have no rule for an advocate. Shared with quest generation.
12. **Advocates with no voice** (L-E30 item 4): an advocate has no voice, court or rumour row; whether it can be spoken to goes with item 4.
13. **Wording, G7** (critic G7): 37 voice rows "want to keep" the realm they speak for (W1 as built is said of the realm itself only); "throw off" of a realm already free (56); one tie printed where two exist (14: Clan Kurin); a holder that loses in every ending (15).
14. **Other print faults left** (critic 4(e); impl notes): "wants to keep hidden" a faith, said of itself (183); `destroy` with `; loosed` on a relic (70); "den (si380)" and "item (pzN)" (item 6, item 5).
15. **Last refuges whose key sets changed** (critic G5, R4): six (37, 51, 59, 60, 173, 180). Seed 60 lost the Helm of Nodinnin, buried with the general of its lost battles, for bystanders' heirlooms. Witnesses added by the gathered wars should not displace keys tied to the events.
16. **One-sided lesser matters** (critic G6): 27, as before; "restore" favoured by no one while enemies of the holder stand uncommitted (22, 104).
17. **MS8, the accepted miss** (L-E21; calibration 5.2): keys of reason 8 "near" are 20% against 15%. A value reaches it only with twelve keys a matter. The rule in the way is 12.2 with 09b 10.2 steps 2 and 3; one way is a reason for a key that lies in a great dungeon tied to the matter. With item 5.
18. **Paths no default world reaches** (audit A1; L-E23): the list of 23.7, the widening and the wording of T-20 against I-8 among them (28). They join the paths unproven outside fixtures. The widening still leaves hooks, services and rumours of the first pass in place.
19. **Null tests in `matter_kinds.cpp`** (audit A2; 09b 29 item 16): not written; r3's claim is struck (22).
20. **`race_relation` has two sources** (audit A3): the stage reads the written rows, the reader the table. No action while the reader runs on every hash case.
21. **Sums of stored values** (audit A4): `n_d` and K14's `sec` are bounded by history, not by this code; a hand-made world with huge values would overflow in the reader as in the stage. Consider a clamp from above or `checked_add`.
22. **Carried from 09b's audit, unchanged** (audit, "the advisories of the P6-09b audit"): `events()[e.event − 1]` in the dossier (A5); two open wars on one declaration, which now also decides K15's exclusion and the end of a war in 4.3.1 (A6).
23. **Compilers** (audit A7): the lookup is fixed; only GCC has built round 2. CI scope `stage` settles Clang and MSVC; nothing is left if it is green.
24. **`MatterSide::co_leads` is empty when the index is loaded without history, sites and hooks** (audit A8): no error is given. Say so in the header; consider a flag "co-leads known" or a stored mark (28, R3-9; a new code in a stored column bumps the schema). The viewer and the 3D track are told.
25. **A dead switch in `side_by_route`** (audit A9): `bool bars = true` is never changed. Remove it or make it a parameter.
26. ~~**GM9's loser clause and co-leads** (audit A10).~~ Fixed before the merge (lead ruling L-E46, commit b82bbf7c): the clause excuses a co-lead; fixture `derive_matter_p609e_loser_test.cpp`.
27. **DARK step 3 asks no tie besides enmity** (critic 5(d), R9): an evil realm at enmity with any victim suffices (the great matter of 165; lesser matters of 14 and 124). Ask nearness within `dark_reach_cells`, or the god's cult in that realm.
28. **MS3 and MS4** (L-E22; calibration 6): met on seeds 0 to 199 and under their bounds on the holdout at round 1. The kinds that are not a quarrel of realms have leads without living speakers. After round 2 (validation): MS4 is met on both sets (67% and 58%). MS3 is 92.5% on seeds 0 to 199 and **89% on the holdout**, lower in other sets (75% at low monster pressure, 50% with a single race). Restated by L-E48: the bound of 90% is narrow, met on the calibrated set and narrowly missed off it; P6-10 measures it again after its changes.
29. **Golden lines kept by hand, and references that cannot confirm** (L-E19): the five `details` lines of `p4-05-browser.txt` keep their earlier values (the C++ output matches them; the older reference moves them); the empty world's 112 pages are taken from the built command line; `golden --check` cannot confirm the four older references for roads, floor, prizes and hooks (it failed the same way at 0.62.0 and before).
30. **The slow matter entries on `windows-msvc-debug`** (tests notes 19): `worldgen-tests-slow-matter` and `-slow-matter-sides` grew by about two minutes each (500 s and 415 s on `linux-gcc-release`), and `-slow-matter-sides-r3` is new. Watch them at the phase close, where the debug presets and CI scope `full` first run.
31. **Tests not written** (tests notes 8, 22, 26): the fixture families listed in 24; W4 and W6 of 18.1; invariant 28 in C++; `p6_09b_checks.hpp` counts the rows of step 10 in invariant 9, so a thin world with an advocate would fail it (no default world is thin); the DARK step is not exposed to the tests (F-11).
32. **What 09b's section 29 left that this stage did not take.** Its items 1 to 10 were this stage's: taken, but for the numeral and "The Terror of …" of item 9 (item 6 here) and, of item 8, the sealed horrors whose stored events are arms sales and forgings (critic 5(i): all 11 sealed-horror great matters). Its items 11 to 22 stand for P6-10 as written there: names for dens, prizes and chronicles (11); text faults of the history report (12); viewer check worlds for kinds none holds, now also the two new kinds and the witnesses of 19 (13); viewer, other (14); the widening unproven (15; item 18 here); null tests (16; item 19); two sources for four inputs (17; item 20 adds a fifth); products bounded by ranges (18; item 21); `events()[id − 1]` (19; item 22); tests of `render --markers --matter` and of range messages (21); stage order with P6-09c (22). Of 09b 28: the tab bar; reader cases from generated worlds per kind; `MatterIndex` load time and the scores at 2048; kinds for the P6-09a monsters.

**For quest generation and the runtime.**

33. **An opener that is itself the choice** (critic F9, R10, G8): "against its foe" is the first service of 64 sides in 58 great matters, the foe being another side's lead; the first service then commits the player before the line opens. Seed 86 opens against a foe outside the matter. Keep that service for the step that commits.
34. **Advocates, the uncommitted and the endings nobody favours** (items 10 to 12; Paul's direction of 1): a quest line may have the player win over an uncommitted party; 192 of them have a want now.

**Added at validation, for P6-10 (r5).**

35. **MS16's floor clause** (L-E47; validation, defect report 1): seed 189 (66 standing settlements) and holdout seed 228 (62) have the great matter heard of in one settlement only: every rumour row of the matter and its sides names the same hold, and a co-lead of a merged side has no rumour row. An accepted miss of this stage, since a fix moves world bytes after the pins. P6-10: when every rumour row of the great matter falls on one settlement and others stand, a row is added at the court of a co-lead, else at the nearest other standing settlement; the floor clause is then measured as written. The two worlds are named in the changelog.
36. **Seed 38 (`side_pass`) under no hash case** (L-E49; validation): none of the 27 cases is one of the twelve `side_pass` seeds (38, 53, 66, 94, 95, 96, 122, 133, 151, 161, 163, 178), so that path is under no cross-compiler hash. A third case with one of them covers it.

**Validation** (not a later stage): **done**, 2026-12-27, PASS for the local gate; the report is `docs/reviews/p6-09e-validation.md`, the rulings on it L-E47 to L-E49. Its figures are in 23.3 to 23.7 and 24: the count of worlds two-sided through the dark side alone is 5 (L-E49); MS16's floor clause is missed for seed 189 (L-E47; item 35); the holdout is measured (MS3 at 89%, L-E48; item 28); the pins, the identity golden and the nine `dossier` lines are recorded (commit 7f6547d8); the hash cases are seeds 21 and 123, and seed 38 is none (item 36). Identity against 0.62.0: of the 106 `hash --detail` lines of five worlds only `file`, `schema`, `table meta` and the matter tables change. Cost and size, five seeds at 1024: no measurable cost (26.50 to 27.48 s of processor time against 26.51 to 27.52 s at 0.62.0; bound +0.2 s), and 16,384 bytes more per world (four pages; bound 20 KB at the median). Not measured at validation: CI scope `stage` (MSVC), the Godot extension entries, `MatterIndex::load` time (bound 80 ms), MS22 against the round-1 reference and MS13 beyond the census lines.

## Revision notes

- r1: first version.
- r2 (Paul's decisions of 2026-12-27, Q-P6-09e-1 to 8, all as recommended): rumours (12.5, table `matter_rumour`, `rumours_per_side`, GM10, invariant 22, MS16); the dark side (9.6, want and outcome 12 `unleash`, rule 11, `dark_reach_cells`, invariant 21, MS15, hash case `p6-dark-1024`); the load check `endings_max` ≥ `sides_max`; counts moved (47 fields, 72 keys, 88 tables, twelve matter tables); "variety is good" in 6.2; section 27 decided; items 9 to 13 of 28; Ollie in 29. Section numbers unchanged.
- r3 (2026-12-27; lead ruling L-E26, a second round before validation, after the world critic's ACCEPT WITH FINDINGS). **Schema 38 as built is unchanged: no column, table, code, tuning field or `meta` key; generator 0.63.0 stays (the stage is not merged).** Rows of the matter tables move in most worlds; no score moves.
  - *Round 2 rules:* bars on where an actor is placed, B1 loser, B2 wronged, B3 parted, B4 cast out, with routes in place of "the first side" (9.5, 9.5.1; F1); test 5 void for a parted pair (8); the caster-out leads `destroy`, not `recover` (9.2.1; F10); allied leads with one want and object merge into one side with co-leads, guarded so that no matter loses its second side (9.2.2; F2a); advocates for `reconcile` and `destroy` endings as uncommitted actors, actor step 10 (10.3, 10.1, 7.2; F2b); a borrowed voice for an order or cult and its court (11.1.1, 12.1; F6); K6 gathers the wars with its foe, outside the score, with a priority for its stored events (4.3.1; F5); a hunter's route (9.5); the dossier's wording W1 to W7 (18.1).
  - *Rulings taken into the text:* L-E6 (9.3, 16), L-E7 and L-E9 (8, 18.1), L-E8 (14.2, 21), L-E10 (18.1), L-E11 (7.2), L-E13 (10.2), L-E14 (8), L-E15 (12.2), L-E16 (14.2), L-E17 and L-E18 (10.1, 16), L-E20 (14.1), L-E21 to L-E25 and L-E29 (23.1, 24.1), L-E27 (27), L-E28 (24.1, 29).
  - *The engineer's readings now the rule:* I-1 and I-8 (3), I-2, I-6 (7.2), I-3, I-4 (9.2), I-5 in its second part (11.1), I-7 (8), I-10 (10.2), I-12 (12.2), I-14 (12.1), I-15 (18), I-16 (17), I-17 (16), I-18 (6.2). Withdrawn: I-5's first part (L-E14), I-9 (L-E6), I-11 in part (L-E15). I-13 and I-19 stand as the notes have them.
  - *New:* subsections 4.3.1, 9.2.1, 9.2.2, 9.5.1, 10.3, 11.1.1, 18.1, 23.1, 23.2, 24.1; invariants 23 to 28; targets MS17 to MS22; decisions D-24 to D-31; readings R3-1 to R3-9; question Q-P6-09e-9. MS8 is an accepted miss. Section numbers unchanged.
- r4, **as built** at generator 0.63.0, schema 38, world report v23 (2026-12-27), after round 2, its integration, the second audit and the critic's re-read; before validation. **No column, table, code, tuning field or `meta` key changes against r3.**
  - *Rulings taken into the text:* L-E30 to L-E45, at the sections the head lists; the earlier ones as r3 had them.
  - *Rules that differ from r3:* V⁺ widened (9.5.1; L-E32, L-E41); a realm allied to the leads of two opposed sides is uncommitted (9.5; L-E33); a dead figure gets no want (10.1; L-E34); an advocate that is no actor qualifies with the ending's own want (10.3; L-E31) and who does not qualify (L-E42); the caps of 4.3.1 count events taken (L-E40); W1 said of the realm itself only and "wants to be restored" (18.1; T-40, L-E35).
  - *Corrections:* `n_d` is below 2⁵⁴, not 2⁵², and the null tests of 09b's A2 were not written (5, 22; audit A2, A4); host relations of a cult are stored (11.1.1, 28; L-E37); asleep is `monster.status` 2 (0); the loader's message and the values as shipped, `sides_margin` 400 and thirteen bases (14); fixtures that cannot be built dropped (24.1; L-E38).
  - *Measured:* new subsections 23.3 to 23.7. MS8 is an accepted miss; MS3 and MS4 met and accepted as measured; MS18 to MS20 met as restated; MS17, MS21 and MS22 met; the poorest world is seed 152.
  - *Decided:* Q-P6-09e-9, a kind "a realm divided", for P6-10 (27).
  - *Left:* section 29 rewritten as numbered items. New decisions D-32 to D-35. Section numbers unchanged.
- r5, **as built and validated** (2026-12-27; `docs/reviews/p6-09e-validation.md`; lead rulings L-E46 to L-E49). **No rule, table, code, tuning field, `meta` key or value changes against r4.**
  - *Figures filled in:* every "validation report" of r4 in 23.3 to 23.7, 24 and 24.1, with the holdout seeds 200 to 299 and the other sets ("MS14 in detail").
  - *Verdicts that moved:* MS16's floor clause is missed for seed 189 and holdout seed 228, an accepted miss (L-E47); MS3 is 92.5% on the sweep and 89% on the holdout, the bound narrow (L-E48); L-E29's count is 5, with seed 101 (L-E49).
  - *Recorded:* the pins and goldens (commit 7f6547d8); hash cases `p6-dark-1024` = seed 21 and `p6-sides-1024` = seed 123.
  - *Section 29:* item 26 struck (L-E46; already in the text); item 28 restated; new items 35 and 36; the "Validation" paragraph says done. Section numbers unchanged.
