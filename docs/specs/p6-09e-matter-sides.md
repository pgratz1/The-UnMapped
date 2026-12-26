# P6-09e Matter: sides and choice

Stage spec, **r1**. Generator **0.63.0** (P6-09b is 0.62.0), schema **38** (two tables changed, three new, section 15), world report format **v23**, history report format v24 unchanged. **No history byte changes and no derived table other than the matter tables changes** (section 21). **No stream and no draw** (185 streams stay).

This spec **amends** `docs/specs/p6-09b-great-matter.md` (r3, as built). "09b 7.1" is section 7.1 of that spec; plain numbers are this spec's. Everything of P6-09b that this spec does not name stands as built. "L-B<n>" is a lead ruling in `docs/reviews/p6-09b-lead-rulings.md`; "F<n>" and "R<n>" are findings and recommendations of `docs/reviews/p6-09b-world-critic.md`; "A<n>" is an advisory of `docs/reviews/p6-09b-great-matter-audit.md`. Every threshold and base marked † is a starting value for the calibration of 23.

Read: design 5 (The great matter, Quest hooks, Rumours carry the hooks, Outlaws), 9 (Rulers and their realms: Audience, Rival realms; Quests that history sets up; Earned standing), 12 ("Great matters: one or several"); P6-09b r3; its critic, rulings, calibration and audit; P6-07 r3 (terms, hook templates); FA-01 (vassalage), FA-02 (faiths), FA-04 and FA-04a (orders); the event catalogue (`worldgen/src/history/event_catalogue.cpp`); `schema.md`.

## 0. Scope and words

In scope: the stage `matter` of P6-09b, amended. Two new kinds; two new score terms; a choice that prefers a matter with two sides; wider event sets; more actors; per actor a stance and a want; per matter its sides, each with a voice and what opens it; per matter two to four endings; a reason per key; links between matters; new `last_refuge` titles; reader, reports, viewer.

Out of scope, and never stored: quest steps, rewards, dialogue, how standing is earned or counted (runtime, design 9), any text but the title. Any change to a table other than the matter tables. Outlaw camps (P6-09c), organic edges (P6-08e).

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
- Event kinds and roles are named by key and found through the compiled catalogue; numbers in brackets are for the reader only.

## 1. Purpose

P6-09b gave every world a great matter and lesser matters. Its world critic read 200 worlds and found the record one-sided in a third of them (F1), wrongly chosen in most of the doubtful ones (F2), and silent on what any party wants. Paul decided (2026-12-27, Q-P6-09b-7 to 11, all as recommended; L-B20) that this stage fixes that before the phase close.

Paul's direction, which binds this spec:

- Quests that come from the great matter must not be shallow or conventional: one or two fetch steps in a line at most. "Maybe the initial quest giver needs to be convinced to tell the player about it by doing some work for them."
- The model is the main quest of Daggerfall: a detailed set of quest lines that interact and intersect.
- "Since we have different realms that are enemies that the players can align with there could be similar competing choices the player makes."
- On who speaks for a party: "It doesn't always have to be a single actor, I can imagine if it is in the realm's interest the ruler could represent that and it would unlock after service to that realm."
- No boring worlds: every stage states and measures a floor for its poorest world and reports that world by seed.

The generator writes no quest. This stage stores what a later quest generator and the runtime need, each fact derived from stored history and proven by the reader:

1. **Who the sides are** (9): two to four parties per matter, each led by an actor.
2. **What each wants** (8, 10): a stance and a want per actor; an ending per want, with who gains, who loses and what is sealed or loosed.
3. **Who speaks and what opens the side** (11): the living ruler or master as voice; the realm or order whose standing opens it; a hint of the service it would value.
4. **Which lines cross** (12.4): links between the great matter and the lesser ones.

And it corrects the choice (4 to 6) so that the matter chosen is the one a reader of the history would name.

## 2. Inputs

As 09b 2, and besides: `race_relation` (K6's sides), `matter` rows of the same run (links). New `StageContext` accessor `race_relations()` where it is missing. No layer, no seed.

## 3. Place in the pipeline and in the code

- The stage is still **`matter`**, the twentieth and last, after `hooks`. No stage is added: every new row is a function of the rows the stage already reads and of its own composition, and a second stage would need a second reader path over the same tables.
- Files: as 09b 3, with new `worldgen/src/derive/matter_sides.cpp` (7.2 steps 4 to 9, 8 to 11), `matter_links.cpp` (12.4); `matter_kinds.cpp` gains K14, K15 and 4.3; `matter_checks.cpp` gains 16.
- Order of work: candidates of kinds 1 to 11, 14, 15 in number order; scores (5); the choice (6); for each chosen matter in rank order: actors steps 1 to 7 (7.2), places (09b 9 and 12.1), events, keys (rank 1; 12.2), actors steps 8 and 9, stances (8), sides (9), wants and endings (10), voices and openers (11), hooks (12.3), title (13); then links (12.4); sort and write; meta.
- A candidate walked by 6 is composed to the end of step 11 before the tests of 6 are applied.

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

P empty with a non-empty eligible set: 09b 7.1 step 4 (widening) as built. **The floor test is unchanged and is applied first** (L-B3): the sides test never widens a matter, never sends a world to the ladder and never takes a candidate that fails the floor. `matter.margin` is as 09b 14.3, measured against the candidate that follows the matter taken in the total order.

The floor test counts **actors other than voices** (role 10, 7.1), so a realm and its own ruler are not two actors. Places and events are counted as stored.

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
4. **Side leads**: each lead that the rules of 9 name and that is not yet an actor, in side order; role 9.
5. **Orders** (R2): the factions of kind 3, not ended, named as a type-7 participant of an event of X, by the number of such events descending, then id; at most `orders_max`; role 14.
6. **Hosts** (R2): for each actor that is an order o with S(o) ≠ 0 and S(o) ≠ o.`civ`, in actor order: the realm S(o) when live; role 13.
7. **Holder** (R2): the live realm that is the `owner_civ` of the heart's settlement when that settlement stands; else the realm of the `region_control` row of the heart's region with `to_year` NULL, when live; role 11. Then **Witnesses** as 09b 8.2 step 4.
8. **Keepers** (R2; rank 1, after the keys of 12.2): each non-zero `holder_civ` of a key, live, in key order; at most `keepers_max`; role 12. Keepers do not feed back into the bound items of the keys (as L-B6 for the widening).
9. **Voices**: 11.1, in side order; role 10.

`event` of a row is as 09b 8.2; for a voice it is its side lead's `event`.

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

**By type of actor.** A voice: 9, toward its lead. A god: 10, toward the first of (the subject monster it loosed by a 103; the subject artifact whose `god` it is; the first faction actor whose `god` it is); none: 0. A race, a dead figure, an ended realm: 0. A monster or an alive figure that is the holder of the open holding of an artifact that is the subject or a key: 6, toward (10, that artifact). Every other actor p (a live realm, a faction not ended, an alive figure) is tested against the **targets** q in this order: the side leads in side order, then the actors of role 1 in actor order; p itself is never a target. The tests are tried in the order of the table, and within a test the targets in their order; the first hit gives the stance and q.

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

### 9.2 Sides by kind

Sides are built in the order of the table; a line whose lead is none, is not live (a realm), is ended (a faction), is dead (a figure) or is already a lead is skipped; at most `sides_max` sides. `rule` is stored. A want is written `word (object)`; "heart" is the heart entity.

| Kind | Side: lead → want (object) [`rule`] |
| --- | --- |
| K1 | the heir → `recover` (heart) in state 3, `destroy` (8, m) in state 1 [1]. Then K1's second sides: in state 3 CLAIM(L.`region`) → `possess` (heart) [5]; SHIELD(m) → `keep` (8, m) [4] |
| K2 | the smallest order with a `sworn` row in force naming (9, L) or (4, x.`settlement`); else the live `ally` of the earliest `ally_aided_hold` (97) naming m; else the warden → `keep sealed` (8, m) [7]. The first `civilization` h of x, when x names a `site` or is a 99 (its delvings went with the seal) → `reopen` (heart) [2]; else K2's heir → `reopen` (heart) [2]. CLAIM(L.`region`) → `reopen` (heart) [5]. SHIELD(m) → `reopen` (heart) [4] |
| K3 | the bearer: the holder realm (state 1) or the bearing figure (state 2) → `keep` (10, a) [1]. a.`civ` → `recover` (10, a) [2]. The `civilization` of the latest `artifact_cast_out` (119) naming a; else the smallest order with a `sworn` row in force naming (10, a) → `destroy` (10, a) for the realm, `keep sealed` (10, a) for the order [8]. When a.`god` is evil: FAITHFUL(a.`god`) → `possess` (10, a) [3] |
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

### 9.3 The fallback side

When, after 9.2, no side has an opener (11.2): one more side, `rule` 10, led by the `owner_civ` of the approach town (place role 2) when live, else the first live realm in ascending id; its want is the first default ending of 10.2. `matter.sideless` is 1 only when even this gives none (a world with no live realm).

### 9.4 Opposed

Sides s and t are **opposed** when their want objects are equivalent (0) and

- the unordered pair of their wants is one of: destroy–keep, destroy–possess, destroy–recover, destroy–restore, destroy–keep hidden, destroy–keep sealed, keep sealed–reopen, keep sealed–possess, keep sealed–recover, recover–keep, recover–possess, restore–keep, restore–possess, throw off–keep, possess–keep, expose–keep hidden; or
- both want the same of `recover`, `possess` or `restore` (rival claimants).

The table is compiled (`MATTER_OPPOSED`).

### 9.5 The side of an actor

`side` of an actor row: evaluated for the leads first, then in actor order.

| Actor | `side` |
| --- | --- |
| a lead | its side |
| stance 9, 10, 1 or 5 toward q | the side of q (0 when q has none) |
| stance 3 toward q | aggrieved: the first side whose want is `throw off` (3, q), else the first side opposed to q's side, else 0; not aggrieved: the side of q |
| stance 2, 7 or 8 toward q | q has a side: the first side opposed to it; q has none (a monster): the first side whose want is `destroy` or `recover` with an object equivalent to q or to the heart entity; none: 0 |
| stance 4, 6 or 0 | 0 |

**Side 0 is the uncommitted**: an ally that refused, a holder, a keeper, an aggrieved vassal with no rebel side. These are the parties a quest line may have the player win over.

## 10. Wants and endings

### 10.1 Wants

| `want` | Word | | `want` | Word |
| --- | --- | --- | --- | --- |
| 1 | destroy | | 7 | throw off |
| 2 | keep sealed | | 8 | possess |
| 3 | reopen | | 9 | expose |
| 4 | recover | | 10 | keep hidden |
| 5 | restore | | 11 | reconcile |
| 6 | keep | | 0 | none |

Each actor row stores `want`, `want_type`, `want_ref`:

- `side` ≠ 0: its side's want and object.
- `side` 0: stance 3 and aggrieved: `throw off` (its overlord); stance 6: `keep` (what it holds); stance 7 or 8 toward a monster: `destroy` (that monster); in K8 and K15, a live realm with an `alliance` or `trade` row in force with both parties: `reconcile`, object the heart entity; else 0, 0, 0.

### 10.2 Endings

An ending is a want fulfilled, in stored form: `outcome` (a want code), its object, who gains, who loses, and `seal`.

Built in this order, an ending being new when no earlier one has its (`outcome`, object, gainer):

1. For each side in order: (its want, its object, gainer its lead); `side` = that side.
2. The kind's **extra endings**, in the order of the table, gainer 0, `side` 0: those marked ★ whenever fewer than `endings_max` are held and none has that (`outcome`, object); the others only while fewer than two are held.

At most `endings_max`. Every kind has two extras, so every matter has at least two endings.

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
| recover X, possess X | the lead | H(X) when it is not the lead, else Opp | 0 |
| restore X | the lead | Opp | 0 |
| keep X | the lead | Opp | 1 when the matter's state is 2, else 0 |
| throw off X | the lead | X | 0 |
| expose X | the lead | X | 2 |
| keep hidden X | the lead | 0 | 1 |
| reconcile | 0 | 0 | 0 |

`seal`: 0 nothing sealed or hidden is concerned; 1 it stays or becomes contained; 2 it is loosed or brought into the open. Gainer and loser are (type, id) pairs, 0, 0 for none.

**Who favours an ending.** Each actor row stores `ending`: for `side` ≠ 0 the ending of its side; for `side` 0 the first ending with its (`want`, object); none: 0. The actors that favour ending e are the rows with `ending` = e.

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

A voice not yet an actor is added with role 10 (7.2 step 9). `matter_side.voice` is the voice's actor `seq`, 0 for none. The realm case is the rule and the person case the exception (Paul, 1): a figure opens a side only when the lead is itself a figure (an exiled claimant, a relic's bearer, the caster of a blight).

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

## 13. Titles

- **`last_refuge`** (R9, GM13's miss): `forms` become `The Last Days of {heart}` · `The Twilight of {realm}` · `The Last Hearth of {heart}`. `{realm}` is the heir c (the first realm in actor order). No form holds only a race's name.
- **`realm_besieged`**: label `A realm besieged`; `The Long Defeat of {subject}` · `{subject} at Bay` · `The Narrowing of {heart}`.
- **`old_enmity`**: label `An old enmity`; `The Old Hatred of {realm} and {realm2}` · `The Feud of {realm} and {realm2}` · `The Marches of {heart}`.
- **`hidden_faith`** form 2 becomes `The Silence of {subject}` (F8: "… in the Dark" after an order's name).
- **Stacked genitives** (F8): on the walk of 09b 10.4 a form whose substituted text holds more than two occurrences of the bytes ` of ` is skipped; when the walk then finds none, it is repeated without this rule. The numeral and the frequency of "The Terror of …" are left (29).

## 14. Data and tuning

### 14.1 Data kind `matter`

Two new files, `game/data/matters/realm_besieged.toml` (number 14, `base` 420 †) and `old_enmity.toml` (number 15, `base` 400 †), with the labels and forms of 13; the changed forms of `last_refuge` and `hidden_faith`. Fields and checks as 09b 13.1; a rule is still code, so data cannot add a kind. Stances, wants, side rules and ending outcomes are compiled codes with their words in `matter_index.hpp`, as roles, states and ties are in P6-09b: they are read by rules, and a word changed in data would not change a rule. The content hash moves (its pins: `p3-01-data.txt`, `history_alliances_data_test.cpp`, the three `*-worlds.txt`, the copies in every test data root with `matters/`).

### 14.2 Tuning `derive.matter`

The 31 fields of 09b 13.2 keep their order and shipped values but `keys_bound_max` 4 †. Fourteen are appended, in this order (45 fields); an absent field gives the shipped value, and `MatterTuning{}` equals the shipped file.

| Field | Type | Shipped | Meaning |
| --- | --- | --- | --- |
| `deaths_div` | int(1, 100000) | 20 † | 5 |
| `deaths_cap` | int(0, 5000) | 200 † | 5 |
| `recent_window_years` | int(1, 12000) | 600 † | 5 |
| `recent_cap` | int(0, 5000) | 150 † | 5 |
| `sides_margin` | int(0, 10000) | 400 † | 6.2; 0 gives the choice of 0.62.0 |
| `besieged_window_years` | int(1, 12000) | 150 | K14 |
| `besieged_min_lost` | int(1, 1000) | 3 † | K14 |
| `besieged_permille` | int(1, 1000) | 500 | K14 |
| `enmity_min_wars` | int(1, 100) | 4 | K15 |
| `blight_after_years` | int(0, 12000) | 50 | 4.3 |
| `orders_max` | int(0, 16) | 3 | 7.2 |
| `keepers_max` | int(0, 16) | 4 | 7.2 |
| `sides_max` | int(2, 8) | 4 | 9.2 |
| `endings_max` | int(2, 8) | 4 | 10.2 |

The relaxed thresholds, the bonus weights, `MATTER_OPPOSED` and the tables of 9.2, 10.2 and 11.2 are compiled.

## 15. Schema 38

### 15.1 DDL (hard rule 7)

Every table of schema 37 unchanged but `matter_actor` and `matter_key`, which gain columns at the end; three tables are created last, after `matter_hook`:

```sql
CREATE TABLE matter_actor (matter INTEGER NOT NULL, seq INTEGER NOT NULL, role INTEGER NOT NULL, type INTEGER NOT NULL, ref INTEGER NOT NULL, event INTEGER NOT NULL, side INTEGER NOT NULL, stance INTEGER NOT NULL, toward_type INTEGER NOT NULL, toward INTEGER NOT NULL, want INTEGER NOT NULL, want_type INTEGER NOT NULL, want_ref INTEGER NOT NULL, ending INTEGER NOT NULL, PRIMARY KEY (matter, seq)) STRICT, WITHOUT ROWID
CREATE TABLE matter_key (matter INTEGER NOT NULL, seq INTEGER NOT NULL, type INTEGER NOT NULL, ref INTEGER NOT NULL, class INTEGER NOT NULL, place INTEGER NOT NULL, holder_civ INTEGER NOT NULL, reason INTEGER NOT NULL, reason_type INTEGER NOT NULL, reason_ref INTEGER NOT NULL, PRIMARY KEY (matter, seq)) STRICT, WITHOUT ROWID
CREATE TABLE matter_side (matter INTEGER NOT NULL, seq INTEGER NOT NULL, rule INTEGER NOT NULL, lead INTEGER NOT NULL, want INTEGER NOT NULL, want_type INTEGER NOT NULL, want_ref INTEGER NOT NULL, ending INTEGER NOT NULL, voice INTEGER NOT NULL, open_type INTEGER NOT NULL, open_ref INTEGER NOT NULL, service INTEGER NOT NULL, service_type INTEGER NOT NULL, service_ref INTEGER NOT NULL, service_hook INTEGER NOT NULL, place INTEGER NOT NULL, PRIMARY KEY (matter, seq)) STRICT, WITHOUT ROWID
CREATE TABLE matter_ending (matter INTEGER NOT NULL, seq INTEGER NOT NULL, outcome INTEGER NOT NULL, object_type INTEGER NOT NULL, object INTEGER NOT NULL, gainer_type INTEGER NOT NULL, gainer INTEGER NOT NULL, loser_type INTEGER NOT NULL, loser INTEGER NOT NULL, seal INTEGER NOT NULL, side INTEGER NOT NULL, PRIMARY KEY (matter, seq)) STRICT, WITHOUT ROWID
CREATE TABLE matter_link (a INTEGER NOT NULL, b INTEGER NOT NULL, tie INTEGER NOT NULL, type INTEGER NOT NULL, ref INTEGER NOT NULL, PRIMARY KEY (a, b, tie, type, ref)) STRICT, WITHOUT ROWID
```

`SCHEMA_VERSION`, `PRAGMA user_version` and `meta.schema_version` 38; readers refuse 37. The world file has 87 tables; the empty world grows by three root pages (validation pins the count). `matter_kind` keeps its DDL and has fifteen rows. Proposals entry: 28.

### 15.2 Rows and codes

- `matter_kind`: fifteen rows; `floor_only` 1 for ids 12 and 13 only.
- `matter`: `kind` 1 to 15; `subject_type` as before (K14: 3; K15: 20).
- `matter_actor`: order of 7.2; `role` 1 to 14; `side` 0 or a `seq` of `matter_side`; `stance` 0 to 10; `want` 0 to 11; `ending` 0 or a `seq` of `matter_ending`.
- `matter_place`: `role` 1 to 8.
- `matter_key`: `reason` 1 to 8.
- `matter_side`: ascending (`matter`, `seq`), seq from 1 in the order of 9.2 then 9.3; `rule` 1 to 10 (1 the kind's first party, 2 its named opponent, 3 the faithful of a god, 4 a shielded realm, 5 a claimant, 6 the holder of the heart, 7 the keeper of the seal, 8 an enemy or expeller, 9 a successor, 10 the fallback); `lead` an actor `seq`; `want` 1 to 10; `ending` a `seq` of `matter_ending`; `voice` an actor `seq` or 0; `open_type` 0, 3, 6 or 7; `service` 0 to 7; `service_hook` a hook id or 0; `place` a place `seq` or 0.
- `matter_ending`: ascending (`matter`, `seq`), seq from 1 in the order of 10.2; `outcome` 1 to 11; `seal` 0 to 2; `side` 0 or a side `seq`.
- `matter_link`: ascending primary key; `a` < `b`; `tie` 1 to 5; `type` 0 only with tie 4.

### 15.3 Meta keys

The 45 tuning fields `matter.<field>`; the 15 counts of 09b 14.3; and seven new counts: `matter.endings`, `matter.links` (rows of `matter_link` with `a` 1), `matter.side_pass` (6.2), `matter.sideless` (9.3), `matter.sides`, `matter.two_sided` (0 or 1, 6.1), `matter.voices` (sides of matter 1 with `voice` ≠ 0). The five without a rank are of matter 1. 67 `matter.*` keys; none shares a name with a field.

### 15.4 `hash --detail` lines that move against 0.62.0

`file`, `schema`, `table meta`, the eight lines `table matter_kind` … `table matter_hook`, and three new lines `table matter_side`, `table matter_ending`, `table matter_link`. Every other line is equal (21).

## 16. Reader checks

`MatterIndex::load`, as 09b 15. GM0 covers the eleven tables. GM1 covers the 67 keys. GM2: fifteen rows. GM3 and GM4 cover the new tables and columns (key order, contiguous `seq`, codes in range; every `lead`, `voice`, `place`, `side`, `ending` a row of its matter; every (type, id) pair resolving to a row of its type; `service_hook` a hook). GM5 tests K14 and K15 as the others. GM6 recomputes 6.2 and 6.3. GM7 covers the eleven tables. GM8 covers the 22 counts. New, run after GM4 and before GM5:

| # | Check | Message |
| --- | --- | --- |
| GM9 | every matter has at least two endings; every side's `ending` has `side` = that side or an earlier one with the same outcome, object and gainer; an actor's `toward` is the subject, an actor, a key or the heart entity of its matter; a voice (role 10) is alive and is the `voice` of exactly one side; no two sides of a matter share a lead; `matter_link` names two stored matters with `a` < `b` | `<table>: m<id> breaks the sides` (`matter_link: m<a> breaks the sides`) |

A world of schema 37 is refused by the schema check before any of these.

## 17. Public API

`worldgen/derive/matter.hpp`: `MATTER_KIND_COUNT` 15; `MATTER_ROLE_VOICE` … `MATTER_ROLE_ORDER` (10 to 14); `MATTER_PLACE_COURT` 8; `MATTER_STANCE_*` (0 to 10), `MATTER_WANT_*` (0 to 11), `MATTER_SIDE_RULE_*` (1 to 10), `MATTER_REASON_*` (1 to 8), `MATTER_SERVICE_*` (0 to 7), `MATTER_LINK_*` (1 to 5); `matter_opposed(want_a, want_b)`; `MatterResult` gains `sides`, `endings`, `links`; `matter_candidates` returns for each candidate also `two_sided` when asked to compose (a test seam for 6.2). In `db`: the three row types with `write_*` and `read_*`; `MatterActorRow` and `MatterKeyRow` gain the columns.

`worldgen/inspect/matter_index.hpp`: `MatterActor` gains `side, stance, toward_type, toward, want, want_type, want_ref, ending`; `MatterKey` gains `reason, reason_type, reason_ref`; new `MatterSide`, `MatterEnding` (fields as the columns), held by `MatterEntry` as `sides` and `endings`; `MatterLink {a, b, tie, type; ref}` with `MatterIndex::links()` (ascending) and `links_of(int matter)`; `bool two_sided(const MatterEntry&)`; words `matter_stance_word`, `matter_want_word`, `matter_reason_word`, `matter_service_word`, `matter_side_rule_word`, `matter_link_word`; `matter_actor_word` and `matter_place_word` gain the new roles. `from_rows` gains the links.

## 18. Reports and command line

**World report v23** (`REPORT_HEADER_V23`): the block `[great_matter]` of 09b 17, with `actors_by_role` of fourteen parts, `places_by_role` of eight, and these lines appended after `widened`:

```
sides = <matter.sides>
sides_by_rule = <1>/…/<10>
two_sided = <matter.two_sided>
side_pass = <matter.side_pass>
endings = <matter.endings>
endings_by_outcome = <1>/…/<11>
voices = <matter.voices>
openers = <sides with open_type 3>/<7>/<6>/<0>
services = <0>/<1>/…/<7>
stances = <0>/<1>/…/<10>                     (actor rows of matter 1)
uncommitted = <actor rows of matter 1 with side 0, of types 3 and 7>
keys_by_reason = <1>/…/<8>
links = <matter.links>
lesser_full = <lesser matters with at least three events>
```

**`report --matter`** (the dossier; file kind `matter.txt` of `world-hashes.sh`). Per matter, after the label line, a block `sides:` and after `events:` a block `endings:`; the actor and key lines gain tails; after `hooks:` a block `crosses:` (matter 1: its links, one line each). Forms:

```
sides:
  <n>. <lead name> wants to <want word> <object name>; voice: <figure display name | none>; opens by standing with <opener name> (<service word>[: <object name | hook title>]) | by winning over <figure> | cannot be joined; court: <place name | none>
actors:
  <name> (<role word>)[, <stance word> <toward name>][; side <n> | ; uncommitted][; wants to <want word> <object name>]
endings:
  <n>. <outcome word> <object name>[; to <gainer name>][; <loser name> loses][; sealed | ; loosed]; favoured by <actor names, actor order | no one>
keys:
  … ; <reason word>[ <name>]
crosses:
  <lesser matter title>: <link word> <name>
```

Names resolve as the dossier resolves them (L-B19 included). The exact form of each line is in the header comment of `matter_report.cpp`.

`render --markers --matter` is unchanged (courts are places and get a ring).

## 19. Viewer (viewer engineer; `gdext/` only)

- **Hooks tab block**: after the `actors:` line a `sides:` group, one line per side: `<n>. <lead> — <want word> <object>; voice <figure>; <opener phrase>`, the lead, the voice and the court as links; and an `endings:` group, one line per ending with its favouring actors as links. An actor in the `actors:` line reads `<name> (<role word>, <stance word> <toward>)`. A key reads `<name> (<reason word>)`. A lesser matter's expanded block shows its sides and endings too, and a line `crosses: <words>` when it has a link with matter 1.
- **Entity entries**: the tail line of an actor becomes `great matter: <role word> in <title>; <stance word> <toward>; wants to <want word> <object>`.
- **Headless checks** (`viewer_check_matter.*`): **GM-V4** the block lists exactly the stored sides of matter 1, each lead and voice link resolving, the want word equal to the stored code's word; **GM-V5** it lists exactly the stored endings with every favouring actor; **GM-V6** each `--expect-sides <n>` is at most the side count of matter 1, and `--expect-two-sided` holds; GM-V3 accepts the two new kind keys. Scan witnesses `matter_realm_besieged`, `matter_old_enmity`, `lesser_realm_besieged`, `lesser_old_enmity`, `matter_two_sided`, `matter_one_sided`, `side_person` (an opener of type 6), `side_faithful` (rule 3), `side_shielded` (rule 4), `side_claimant` (rule 5), `matter_link`.
- **Check worlds**: the set as it stands; each passes `--expect-matter` for the kind it now has (kinds may have moved; the viewer notes list them). No world is re-picked for this stage; missing witnesses go to P6-10 (09b 29 item 13).
- T143 does not move (no pad moves). The 3D track is told that `MatterIndex` grew.

## 20. Invariants (every seed; shipped tuning unless stated)

Invariants 1 to 11 of 09b 19 hold, with 1 read as 21, 4 as amended below, and 9 counting actors other than voices. New:

12. **Order with sides** (replaces 4): with `floor` 0 the great matter is in P or is the widened first eligible candidate; when `matter.side_pass` is 0 it is p₀; when 1 it is two-sided, p₀ is not, S ≥ S(p₀) − `sides_margin`, and no two-sided candidate of P between p₀ and it meets that bound.
13. **Endings** (hard): every matter has 2 to `endings_max` endings; no two share (`outcome`, object, gainer).
14. **Sides**: at most `sides_max` plus the fallback; leads are distinct; every side's want is 1 to 10 and has an ending; `matter.sideless` is 0 in every default world.
15. **Voices**: every voice is an alive figure; it is the ruler at E of its realm lead or M(o) of its order lead or the alive founder of its cult lead; a side whose lead is a live realm always has a voice or the realm has no ruler at E (counted, expected none).
16. **Stance and want are true at E**: every stored stance satisfies its test of 8 and no earlier test for an earlier target; every actor of `side` ≠ 0 has its side's want; every `ending` of an actor is an ending with its want and object.
17. **Two-sided** is as stored: `matter.two_sided` is 1 exactly when 6.1 holds for matter 1.
18. **Keys**: every key has a reason 1 to 8, and it is the first that holds.
19. **Links**: `matter_link` holds exactly the rows of 12.4.
20. **Full lesser matters**: reported; a lesser matter with fewer than three events is stored and not counted.

## 21. Identity: what must not move

Against 0.62.0, every seed, every data root: every layer and every table of schema 37 **except `meta` and the eight matter tables** is byte-identical; both history reports are identical but for the generator and schema versions; the world report is identical but for its header, `generator_version`, `schema_version`, `content_hash`, the table counts, the `matter.*` meta keys and the block `[great_matter]`; every `world-hashes.sh` file kind but `matter.txt` is identical but for those lines. The eight matter tables **may differ in every row**: the kinds, the choice, the actors and the keys all change. Identity golden `worldgen/tests/golden/p6-09e-identity.txt`, recorded from 0.62.0 before the engineer's branch changes anything: every `hash --detail` line but the excepted ones, seeds 0, 1 and 42 at 512 and 0 and 7 at 1024. `p6-09b-identity.txt` records 0.61.0 and is not re-recorded.

With `sides_margin` 0, `deaths_cap` 0, `recent_cap` 0 and both new kinds `enabled` 0, the kind, subject and rank of every matter equal 0.62.0's except where 4.3 or 6.3 moves a score or the step-2 order (a control the reference reports, not an invariant).

## 22. Determinism notes

- Integers only; no draw. New products: `recent_cap` × `recent_window_years` ≤ 5000 × 12000; `besieged_permille` × (lost + held) ≤ 1000 × 2 × 10⁶; 1000 × lost; `n_d` < 2⁵² (5); k.`radius`² ≤ 4096². `div` only on non-negative operands with a divisor ≥ 1 by the ranges of 14.2 (A4).
- Every scan ascends its table's key; every "most … then the smaller id" is a strict comparison over an ascending scan; pairs of K15 are keyed (smaller id, larger id) in an ordered map.
- Sides, endings, targets and links are vectors built in the stated order; "first side opposed" reads sides in `seq` order.
- Stances are evaluated for all leads before any other actor, so no result depends on the order of non-lead actors.
- The null tests of A2 are added in `matter_kinds.cpp` with `fail(...)`; every new helper that returns a row pointer is tested before it is read.
- The reader and the stage call one implementation; text reaching the database is unchanged in kind (titles, labels, forms).

## 23. Targets and calibration

1024 defaults at 0.61.0 histories, seeds 0 to 199 (A 0 to 99, B 100 to 199), pooled unless stated. Every target of 09b 22 is measured again; GM1, GM2, GM5 to GM9 and GM12 bind as set there (GM6 counting actors other than voices). GM3, GM10, GM11 and GM13 are replaced by MS5, MS9, MS10 and MS11.

| # | Target | Bound | Floor for the poorest world |
| --- | --- | --- | --- |
| MS1 | **two sides with opposed wants** (`matter.two_sided`) | at least 95% of worlds (the critic's bar is every world, Q-P6-09e-2); `side_pass` 1 reported, expected under 25% | every one-sided world listed by seed, title and kind; at most 10 of 200 |
| MS2 | endings of matter 1 | median at least 3 | **at least 2 in every world** (hard, invariant 13) |
| MS3 | voices | each of the first two sides has a voice in at least 90% of worlds | **at least one side with an opener in every world** (hard: `matter.sideless` 0); worlds with no voice listed |
| MS4 | stances | witness rows with stance 0 at most 25% of witness rows; at least one uncommitted realm or order (side 0) in at least 50% of worlds | reported |
| MS5 | kinds | no kind first in more than 30%; at least 10 of the 13 regular kinds each in at least 2%; `realm_besieged` and `old_enmity` each in at least 2%; `blighted_land` the great matter in at least one world, else named; `scourge`, `horror_awake` and `horror_sealed` together reported, with how many of them are two-sided | — |
| MS6 | recency | the newest stored event of matter 1 older than E − 500 in at most 10% of worlds (18.5% at 0.62.0) | the oldest, by seed |
| MS7 | deaths | scourge great matters with under 500 dead: at most 5 of 200; `n_d` of matter 1 median reported | the fewest dead, by seed |
| MS8 | keys | worlds in which no key has a reason 1 to 5: at most 10% (14% at 0.62.0 by the critic's count); keys of reason 8 at most 15% of keys | reported |
| MS9 | lesser matters | **full** ones: median at least 2; at least one in at least 90% of worlds; of the worlds with one, at least 80% have a link to matter 1 | worlds with no full lesser matter and a one-sided great matter: none (listed) |
| MS10 | state | at large, contained and unredressed each at least 15% (K15 at peace is contained) | — |
| MS11 | titles | the same title in two of 200 worlds: none; `title_fallback` 0 | — |
| MS12 | **the poorest world** | side richness = sides + endings + voices + actors with a stance, of matter 1; median reported | at least 2 endings and 1 opener (hard); validation reports the world of the least side richness and the world of the least richness of GM12, each by seed and title with its kind, state, sides, wants, voices and endings, for the lead and Paul to judge |
| MS13 | the critic's evidence | reported, no bound: what the great matter of seeds 124, 13, 34, 160, 14, 125 and 123 now is, with score, sides and the kind it replaced | — |
| MS14 | other sets | as GM14; invariants 13 and 14 hard in all | — |

**Cost and size.** `generate` at 1024, seed 42: at most +0.2 s against 0.62.0 (every eligible candidate may now be composed); `MatterIndex::load` at most 80 ms beyond its indexes; the world file at most +16 KB at the median.

**Calibration.** One census with the starting values, then **at most three sweeps**, over the knobs in this order; a miss after the third is reported, not looped on:

1. `base` of `realm_besieged` and `old_enmity` (MS5).
2. `deaths_cap`, `deaths_div`, `recent_cap`, `recent_window_years` (MS6, MS7).
3. `sides_margin` (MS1).
4. The thirteen older `base` values (the 30% bound), then `worthy_score`.
5. `besieged_min_lost`, `enmity_min_wars`, `keys_bound_max`.

The sweeps run the Python reference on stored worlds, as 09b's did; the final values are confirmed with the engine on all 200.

## 24. Tests, reference and golden values

**Reference.** `worldgen/tests/reference/p6_09b_matter_reference.py` is **extended in place** to the stage at 0.63.0 (one stage, one reference), written from this spec alone: K14, K15, 4.3, 5, 6, 7 to 12. Its commands gain `sides` (the sides, endings and stances of every matter of a world) and the census rows of 23. Gate: `check-world --cli` with 0 differences on 30 worlds at 1024 and 10 at 512 before any shipped-world line is recorded.

**Hand fixtures.** `worldgen/tests/data/matter/grids.txt` keeps its grids; its grid `base` also sets `sides_margin=0 deaths_cap=0 recent_cap=0` and both new kinds `enabled=0`, so every hand-worked `expect` line on score and choice stands; `expect` lines on rows that 7 or 12 change (actors, keys, places) are worked again by hand and listed in the tests notes. New file `grids-sides.txt`, each grid worked by hand before the reference runs:

- `k14-besieged` (eligible; lost one short; the share one short; a retaken town not counted; a secession counted; a monster foe), `k15-enmity` (four wars; three; excluded by an eligible K8; at peace is state 2);
- `score-deaths`, `score-recent` (each at its cap, at zero, one year inside and outside the window);
- `choice-sides` (p₀ two-sided; a two-sided candidate inside the margin; one just outside; none; a two-sided candidate that fails the floor is never taken), `ladder-2-years`;
- `x-wider` (one grid per line of 4.3; a blight that passes the floor and is taken);
- `actors-new` (each of steps 4 to 9; each cap; a keeper that does not change the keys);
- `stance-<n>` for the tests 1 to 8, each with one actor that holds and one that fails by one row; the priority of two tests on one pair; a vassal aggrieved by each of the three clauses;
- `sides-k01` … `sides-k15` (each line of 9.2, each sub-rule of 9.1 with its tie-break, a skipped lead, `sides_max`, the fallback, `sideless`);
- `opposed` (every pair of the table and one pair outside it; equivalent and unequal objects);
- `endings` (each outcome's gainer, loser and seal; a ★ extra; extras only below two; `endings_max`; an actor of side 0 favouring an ending);
- `voices` (ruler, master by 136 and by 140, a dead master, a cult founder, a figure lead, a god), `service-<n>` for 0 to 7;
- `keys-reason` (each reason; the first of two; a near great key refused above the floor), `links` (each tie; tie 1 hiding tie 3), `titles-sides` (the new forms; the genitive rule and its second walk).

**Golden files.** `p6-09b-matter.txt` is re-recorded from the reference (its lines move with the rules; L-M1 does not apply to it). New `worldgen/tests/golden/p6-09e-sides.txt` (from the reference: the fifteen kinds' data, the 45 fields, `MATTER_OPPOSED`, every grid of `grids-sides.txt`, the reader cases, and for shipped seeds 0 to 4 at 512 and 0, 1, 7 and 42 at 1024 the hash of each of the eleven tables, of the block and of the dossier skeleton). New `p6-09e-identity.txt` (21). The pins and data-root copies move as 14.1.

**CTest entries** (new, each with its own `SHARD` line; the six entries of 09b 23 keep their names and move with the goldens):

| Entry | File | Holds |
| --- | --- | --- |
| `worldgen-tests-matter-sides` | `derive_matter_p609e_test.cpp` | data and tuning of 14; schema 38, the tables and codes; GM9 and the widened GM0 to GM8 by corruption; report v23 lines and the dossier blocks on fixtures |
| `-matter-sides-unit` | `derive_matter_p609e_unit_test.cpp` | `grids-sides.txt` through `derive_matters` and `matter_candidates` |
| `-matter-sides-golden` | `derive_matter_p609e_golden_test.cpp` | `p6-09e-sides.txt` |
| `-matter-sides-property` | `derive_matter_p609e_property_test.cpp` | invariants 12 to 20 by an independent scan, shipped seeds 0 to 9 at 512, threads 1 and 4; identity (21) on seeds 0, 1 and 42 at 512 |
| `worldgen-tests-slow-matter-sides` | the `*-slow` suites | identity and invariants at 1024, seeds 0 and 7; one witness world for each new kind, for a side of rules 3, 4 and 5, and for a one-sided world, as far as seeds 0 to 199 hold one |
| `worldgen-cli-tests-matter-sides` | `cli_matter_p609e_test.cpp` | `report` v23, the dossier's new blocks, the three new `hash --detail` lines |

New tests read the real `game/data` (`chrono_test::shipped_061()`).

**Hash case**: `p6-sides-1024`: a default seed whose great matter is two-sided with at least three sides, a voice for each of the first two, a side of rule 3, 4 or 5, an uncommitted actor, a link and a key of reason 1 to 3; when no seed holds all, the one holding the most, the rest named by validation. `p6-matter-1024` stays.

**Work split.** Engineer: 3 to 18 but the reference. Test writer: the reference, `grids-sides.txt`, goldens, entries. Validation: the identity golden, the census and calibration of 23, the hash case, the pins. Viewer engineer: 19. Determinism auditor: 22 and A2. World critic: the dossiers of the seven evidence seeds and thirteen more, answering: is the matter the one a reader would name; are the sides real parties with wants a reader finds in the history; is any side or ending false to the record; can a line of more than fetch steps be written from each dossier.

**Order of implementation.** 1 identity golden and the starting census (validation, test writer). 2 schema 38, data, tuning, empty new tables; gate: identity. 3 K14, K15, 4.3, 5; gate: reference agreement on candidates, 30 worlds. 4 actors, stances, sides, endings, voices (7 to 11). 5 the choice (6). 6 keys, links, titles (12, 13). 7 reader, reports, CLI. 8 calibration, goldens, hash case, viewer, audit, critic.

## 25. What the runtime may assume (amends 09b 25)

- Every matter has at least two endings; an ending says, in codes, what is done to what, who would hold it, who loses and whether something is sealed or loosed. The record does not say which ending is good, and it does not say that an ending can be reached only through its side.
- A side has a lead and a want that are facts derived from the stored history at E. Its voice is a living figure the player can meet. `open_type` 3 or 7 means the side opens by standing with that realm or order, earned as design 9 earns it; 6 means one person must be won over; 0 means the side cannot be joined (a monster, a god with no faithful).
- `service` is a hint of what that realm or order would value first. It is not a quest and may be ignored.
- An actor of side 0 is uncommitted: its stance says how it stands, and no stored fact puts it on a side.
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

## 27. Questions for Paul

Each with a recommendation; the interim reading is the recommendation.

- **Q-P6-09e-1 How strongly should the choice prefer a matter with two sides?** As specified a two-sided candidate is taken ahead of a one-sided leader when its score is within 400 of it; calibration may widen that. The other way is strict: any worthy two-sided matter beats any one-sided one, however large the one-sided story. *Recommendation:* the margin; strict preference would put a small feud above a dragon that emptied a realm.
- **Q-P6-09e-2 May a world's great matter stay one-sided when its history holds no second side?** The target is two sides in at least 95% of worlds, every exception named by seed. The critic's bar is every world. *Recommendation:* allow up to 5%; the generator never invents a party that history does not hold, and such a world still has two endings and a side to join.
- **Q-P6-09e-3 The hold that sealed a horror is stored as wanting its delvings reopened,** against the order or ally that keeps the gate, when the seal took a mine with it. *Recommendation:* yes; it is the critic's reading of seed 125 and gives a sealed horror something to decide. The other way stores the hold as a keeper of the seal and leaves most sealed horrors one-sided.
- **Q-P6-09e-4 A "shielded" realm.** A realm the monster never struck, at war or in enmity with those it did, is stored as wanting the monster kept. History records the wars, not the wish. *Recommendation:* store it, with its rule code, so a quest writer can present it as a temptation the realm may take or refuse, not as declared policy.
- **Q-P6-09e-5 A god's side.** Gods do not act in the present (design 9), so the side of a god that loosed a monster is led by its living cult; with no cult the side is stored but cannot be joined and does not count as a second side. *Recommendation:* as specified.
- **Q-P6-09e-6 Who first tells the player.** The stage stores, per side, the realm or order whose standing opens it, its ruler or master as voice, and a service it would value; it stores no person at the approach town. *Recommendation:* store no informant; rumours start at the approach town as before, and the runtime picks who talks there. The gate "do some work first" is the side's service.
- **Q-P6-09e-7 Peace as an ending.** An open war and an old enmity store an ending in which the two realms are reconciled, favoured by realms allied or trading with both. *Recommendation:* yes; it is the one ending in which no realm loses, and it gives a line of persuasion with no fetch step.
- **Q-P6-09e-8 Dark endings.** Stored endings include ones in which the dark side gains: a seal broken to loose a horror on an enemy, a cult taking its god's relic, a people finished off. *Recommendation:* store them; design 9 lets the player break what is contained by choice, and competing choices need a real other side. The record does not mark an ending good or evil.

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

**Points for the lead.**

- Proposals entries to file: "Schema 38: matter sides and endings (P6-09e): `matter_actor` and `matter_key` gain columns; tables `matter_side`, `matter_ending`, `matter_link`"; "Design 5: the great matter stores its sides, their wants, their voices and what opens them, and two to four endings; it prefers a matter with two opposed sides; two more kinds, a realm besieged and an old enmity"; "Design 9, Audience and Rival realms: a side of the great matter opens by standing with its realm or order, the ruler or master speaking for it; one person to win over is the exception"; "Design 6: the version table needs row 38".
- The questions file gets rows Q-P6-09e-1 to 8.
- `matter_candidates` with composition is the calibration's seam; the reference needs the same.
- The stage gate applies; the identity golden proves that nothing outside the matter tables moved. The world critic reads again (the history does not change, the matter does).
- `gdext-terrain-check` reads none of the matter tables; T143 does not move.

## 29. Left for later stages

- **Numbers move by one.** P6-08e (organic mood and mark edges) and P6-09c (outlaw camps) were specified against generator 0.63.0 and 0.64.0 and schema 38. After this stage they are **0.64.0 and 0.65.0**, and any schema change of theirs is **39** or later; their identity goldens are recorded from the version before each.
- **P6-09c**: an outlaw camp may become an actor of a matter (deserters of the open war, the remnant of the fallen realm, cult exiles) or the lead of a side with a person to win over; it then needs a type code for camps and a line in 9.2. If camps add hooks, `matter` still runs after `hooks`, and `matter_hook`, `service_hook` and tie-4 links move.
- **P6-10**: names for dens, prizes and chronicles (09b 29 item 11); the numeral in titles and "The Terror of …" (F8); new viewer check worlds for the witnesses of 19; `sides_margin` and the caps at 2048; the widening still unproven outside fixtures (A1); a seed with `matter.side_pass` 1 in the hash cases if `p6-sides-1024` does not hold one.
- **The quest stage and the runtime**: the quest lines themselves, held to Paul's direction of 1; how standing is earned and what a service costs; which ending a line allows; whether a lesser matter's sides become a line of their own; history-mode events when an ending is reached.
- **Not taken here**: forcing a link between the great matter and a lesser one; a second lesser matter of one kind (GM10's rule); stances between two non-lead actors (seed 13's two witnesses at war with each other are each stored against the leads only).

## Revision notes

- r1: first version.
