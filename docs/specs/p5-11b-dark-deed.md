# P5-11b The dark deed and artifact wording follow-ups

Status: **r2, as built (2026-12-01)**. r1 (2026-11-30) was approved by the lead with readings L-B1 to L-B9 and built at generator 0.33.0; r2 records the build: the lead's rulings L-B10 to L-B14 (`docs/design/proposals.md`), the engineer's readings R11b-1 to R11b-16 as ruled by L-B11 (`docs/reviews/p5-11-impl-notes.md`), the integration readings P11b-R2 to P11b-R4 and E1 (`docs/reviews/p5-11b-integration-notes.md`), the shipped deed weights, and the audit's A1 (`docs/reviews/p5-11b-dark-deed-audit.md`). See "Revision notes" at the end. Phase P5 History depth, change stage 11b. It covers the corrupted ruler's dark deed (Paul, 2026-11-29: `docs/design/proposals.md`, "A corrupted ruler's dark deed: a stage of its own after P5-11a"), the world critic's notes on P5-11a (`docs/reviews/p5-11a-artifact-followups-world-critic.md` F1, F2, F4 to F7; F3 and Q-P5-11a-8 stay with P6), the recommendations of Q-P5-11a-5 and Q-P5-11a-6, and the as-built corrections that P5-11a's spec still lacks ("P5-11a merged: what the reviews left open", lead rulings L-11 to L-15). **Base: P5-11a as built and merged.** That is generator 0.32.0, schema 15 (40 tables), history report format v13, event kinds 1 to 119, 130 streams and browser groups 0 to 10.

**Amended 2026-12-08 by FA-04a r2** (`docs/specs/fa-04a-orders-in-battle.md` 4, generator 0.41.0). 4.1 S: `deed_suppress` (deed 5) first applies the pantheon's pending realm ends (`apply_realm_ends`), so a realm that fell in conflict's T6 of the previous year is out of its cult before the suppression is judged; the deed choice itself is unchanged (FA-04a audit A3).

This stage gives generator **0.33.0**. The **schema stays 15**. The history report format becomes **v14**. It adds event kind **120** (`tyranny`, a catalogue row) and brings the streams to **132** (`hist.artifacts.deed`, `hist.artifacts.deed_act`).

**No schema version change.** No table or column is added or changed:

- Kind 120 is a catalogue row of `event_kind`, `event_kind_role` and `event_kind_value`, as kind 119 was in P5-11a.
- Three existing kinds gain one value each, appended as `event_kind_value` rows, as P5-04a and P5-11a did: 117 `deed`, 82 `driven` and 62 `turned`.
- One existing value gains a code: kind 67's `motive` gains 4. The range is a reader check, not DDL.
- The new tuning fields are data.

If any part of this spec proves to need a column (see Q-P5-11b-5, the earlier epithet), that part is dropped. It is not built with a schema bump inside this stage.

The form is that of P5-11a. Figures marked *measured* come from the critic's 16 worlds or from the lead's records at the P5-11a merge. Every other figure is for calibration.

## 1. Items

| # | Item (source) | In short | Section | Changes worlds |
| --- | --- | --- | --- | --- |
| 1 | The dark deed (Paul, 2026-11-29) | At every ruler corruption the realm commits one act, chosen by keyed weighted draw among the acts its situation allows: war on a claimed neighbour, a new claim, betraying an ally, driving out a people, putting down a cult, exiling its general or hero, or (always possible) a tyranny inside the realm. Each act cites the corruption | 3, 4 | yes |
| 2 | A Butcher says so (critic F1; Q-P5-11a-6) | A battle or sack that cites a Butcher's `bearer_corrupted` says `and gave no quarter` or `and took no prisoners`. No new kind and no new numbers | 5.1 | report only |
| 3 | Uncited spoils and betrayals (critic F2) | Diagnosis, plus one citation rule (C7). Deed betrayals cite by construction | 5.2 | yes |
| 4 | Summary ranking (critic F4) | `[artifacts]` at summary ranks hoarded, lost and buried relics above kept ones, and reserves two lines for them | 10.4 | report only |
| 5 | Rising sight (critic F5; Q-P5-11a-5) | The casting-out chance rises by a data step for each earlier corruption by the same relic | 5.3 | yes |
| 6 | Epithets at the turn (critic F6, F7 last point) | A corruption event names its figure without the epithet that event earns. A casting-out event names its figure with the resisting epithet even when a later fall replaced it | 5.4 | report only |
| 7 | Deaths and casting out (critic F7) | A ruler named by its casting-out does not die "of" it | 5.5 | yes |
| 8 | Wording (critic F7) | `saw the evil in X` in place of `saw X for what it was` | 6.2 | report only |
| 9 | As-built corrections of P5-11a | 6.3's cause words, audit A1 and A2, L-11 to L-15 | 9 | no |

## 2. Inputs, streams, draws

**Read.** The deed reads views the artifacts subsystem does not hold today. `history.cpp` gains `artifacts.set_conflict(&conflict)`, `artifacts.set_relations(&relations)` and `artifacts.set_pantheon(&pantheon)` (mutable pointers, for the seams of 4.4 only). The existing `set_figures` and `set_alliances` are used for their new seams.

**Streams**, appended to `core/streams.hpp` after `hist.artifacts.cast_out` (the 130th):

| # | Stream | Key (a, b, k) at year t | Drawn |
| --- | --- | --- | --- |
| 131 | `hist.artifacts.deed` | (artifact a, civilization c, jkey) | once per event 117 when deeds are on for τ' (3.3) |
| 132 | `hist.artifacts.deed_act` | (artifact a, civilization c, jkey) | once per deed 7 (`tyranny`) |

jkey is the corruption draw's own third word: j for a kept exposure, `FAITH_KEY_OFFSET` + j for a faith exposure (P5-11 r4 6.13). t is the period year of that draw. Every draw is `D_at(stream; t; a, c, jkey)`, made through the keyed `draw` as the corruption draws are (`artifacts_corrupt.cpp`). A deferred evaluation in Q4 therefore draws the same value. Streams 1 to 130 keep their keys. All arithmetic is int64 with checked multiplication, and `div` is floor division of non-negative values. Y is the step's year.

# Part 1. Rules

## 3. The dark deed: who, when, which

### 3.1 Who

| Corruption | Deed |
| --- | --- |
| a ruler, by a kept artifact (event 117, P5-11 6.11) | **yes** |
| a ruler, by faith (event 117 with a `cult_adopted` cause, P5-11 r4 6.13) | **yes** |
| a general or hero (event 118) | **no** |

Reading (**L-B1**): a bearer's corruption already has an act a reader can follow. A general becomes `the Butcher`: his won battles kill more and now say so (5.1), and his sacks are more likely (L-11, C2). A hero becomes `the Forsworn`: he leaves the realm for the wilds, and his later story is P6's quest hook (Paul, 2026-11-29). The lead's measurements also show that the gap lies with rulers: about 60% of corruptions, "seldom declare a war in what is left of their reign" (L-15). This reading is put to Paul as Q-P5-11b-2.

**One deed per corruption.** Each event 117 has exactly one deed when deeds are on for its temper (3.3). A corruption that is lifted and later renewed (a new event 117) has a new deed. A casting-out (event 119) replaces the corruption, so it has no deed.

### 3.2 When (order within the step)

The deed is committed in the corruption pass (P5-11a 5.5), **immediately after** `FiguresSubsystem::corrupt_reign` has turned the reign. That is before c's next exposure and before the next civilization's draws. The pass keeps its place (the end of the artifacts step, the last subsystem, in T3 and Q4) and its order (civilizations ascending, exposures in ascending artifact id, periods ascending). Later draws of the same pass see the state the deed left (a war, a closed alliance).

The deed is **chosen before** the event 117 is appended, because the 117 records it (value `deed`, 6.1). The choice reads only state that the 117 and `corrupt_reign` do not change. The 117's region, settlement, participants and causes stay as P5-11 8.4.

```
corrupt(ctx, c, a, τ', faith_event, t, jkey):       // P5-11 8.4, called from the period loops
    d   = choose_deed(ctx, c, a, τ', t, jkey)       // 3.3; 0 when deeds are off for τ'
    act = d = 7 ? choose_act(τ', t, a, c, jkey) : 0
    e   = append artifact_corrupted (values temper τ', deed d; causes as P5-11 8.4)
    artifact(a).last_corruption = e
    figures.corrupt_reign(ctx, c, a, τ', e)          // names an unnamed reign (rule 3)
    if d ≠ 0: commit(ctx, d, c, a, τ', e, act)       // 4; fatal if the act cannot be written
```

**Q4 budget.** The deed writes one event charged to c (every deed kind's first `civilization` role is c, 4.2). In a quiet step a successful corruption therefore needs a budget of 2. P5-11's period loops change in one place. After the draw u, and only when u < p, the step is Q4, deeds are on for the τ' that u selects, and `quiet_events_left(c)` < 2, the period is **left unevaluated** (`periods` is not set to j). No casting-out test is made and c's periods wait for the next pass. This check comes **before** the sight test, so `cast_tested_` never records a test that is then retried. The keyed draws (u, the temper, stream 131's draw and stream 132's act) are keyed at t and give the same values in a later pass. What the waiting period is judged against is the state of the pass that evaluates it (as built, audit A1): the possible set of 4.1, and so the deed chosen from the same draw, and the reign in place for the sight test (its key word n and q, P5-11a r2 5.2). A deed war becomes possible when that later pass is a T3. The wait is not stored in the world; the subsystem's in-memory counter `deed_waits` (R11b-15) counts each pass that leaves a period waiting. The P5-11 check before the draw (`quiet_events_left(c)` ≤ 0) is unchanged.

### 3.3 Which deed (integers)

The deeds, in code order:

| d | Deed | Possible when (all read live at the choice) | Steps |
| --- | --- | --- | --- |
| 1 | `war` | 4.1 W: c may declare on a claimed neighbour | T3 only |
| 2 | `claim` | 4.1 C: c may lay a new claim on a neighbour | T3, Q4 |
| 3 | `betray` | c has an open alliance with no spurning pending (4.1 B) | T3, Q4 |
| 4 | `expel` | c owns a standing settlement with a non-ruling people it may drive out (4.1 X) | T3, Q4 |
| 5 | `suppress` | a visible cult of a non-evil god is open in c and is not c's faith (4.1 S) | T3, Q4 |
| 6 | `exile` | c has a living general, or a living hero who is not an outlaw (4.1 E) | T3, Q4 |
| 7 | `tyranny` | always | T3, Q4 |

```
w[1..7] = deed_weight_warlike if τ' = 1, deed_weight_grasping if τ' = 3
if Σ w = 0: return 0                                   // deeds off for τ': no draw (I5)
cand = [d in 1..7 ascending : w[d] > 0 and possible(d)]   // 7 is always in cand (data check, 7)
W = Σ_{d in cand} w[d]
u = pick(D_at(hist.artifacts.deed; t; a, c, jkey), W)
return the first d in cand with Σ_{d' in cand, d' ≤ d} w[d'] > u

choose_act(τ', t, a, c, jkey):
    base = (τ' = 1 ? 1 : 3)
    return base + pick(D_at(hist.artifacts.deed_act; t; a, c, jkey), 2)
                                    // warlike 1 or 2, grasping 3 or 4 (6.1, kind 120)
```

Weights (starting values of r1, and the values shipped after calibration, 13.2):

| τ' | | war | claim | betray | expel | suppress | exile | tyranny |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| warlike (1) | start | 500 | 250 | 100 | 100 | 0 | 100 | 50 |
| warlike (1) | **shipped** | 400 | 300 | 10 | 150 | 100 | 1000 | 30 |
| grasping (3) | start | 0 | 100 | 300 | 200 | 200 | 150 | 50 |
| grasping (3) | **shipped** | 0 | 100 | 20 | 250 | 600 | 1000 | 30 |

The exile weight is at its cap and the deed stays rare (L-B10): it is possible only when the realm has a living general or hero at the corruption.

Reading (**L-B2**): this is a weighted choice among the possible acts, not "the first possible act on an ordered list". The acts a temper favours lead it in most worlds, the fallback stays rare wherever anything else is possible, and calibration has one knob per act. The weights express the temper: a warlike heart turns outward, mostly to war, and a grasping heart turns on its oaths, its subjects and its gods.

## 4. The deeds

### 4.1 Possible, target (deterministic; no draw)

All ids ascend. "Ties" means the smallest id wins. Each target function is const and is the same function the commit uses, so a deed found possible always commits.

- **W (war).** Candidates are the b with a claim (c, b) for which every condition of P3-06 7.2 that `declarations` tests holds, except `declare_min` and the declaration draw, which the deed replaces. These are: c not `attacking` and not `lying_low`; b `alive_visible`; (c, b) in contact; not `at_war(c, b)`; `truce_over(c, b)`; Y ≥ b's `founded_year` + `shelter_years`; not `quarrel_held_back(c, b)`; `odds_of(c, b)` ≥ c's race's `odds_min`. One more condition: `allowed_goals(ctx, b, live_front(c, b))` is not empty, so `declare` cannot drop the claim. The target is the candidate with the largest `strain(c, b)`, ties smallest b. The deed is possible only in T3: there is no war in a quiet step (P3-06 7.8).
- **C (claim).** Candidates are the b in contact with c, `alive_visible`, with no claim (c, b), not at war with c, `truce_over(c, b)`, and with `allowed_goals(ctx, b, front(c, b))` not empty, where c is not `lying_low`. The target is the largest `strain(c, b)`, ties smallest b. The goal is the region P3-06's claim loop would choose, through the same key (wronged land, wanted land, `target_key_value`, region). It is extracted as one helper `claim_goal(ctx, c, b, front)` that both callers use.
- **W and C, as built (R11b-5).** The claimant c must itself be alive and visible (conflict's `alive_civs` rule), as every declarer and claimant is. Contact is conflict's `contact_` of the last strain update (T2 of the tick, or Q4), and the front is `live_front(c, b)`.
- **B (betray).** Candidates are the b with an open alliance (c, b) whose `pending_event` is 0. Origin alliances are included. As built (R11b-8, P11b-R4): an alliance whose relation row is already closed, or whose other side b has ended, is not a candidate (alliances' own map can lag `drop_closed` until its next run). The target is the smallest disposition `d(c, b)`, ties smallest b.
- **X (expel).** At least `expel_gap_years` have passed since c's last expulsion (`last_expulsion_`). As built (R11b-6, P11b-R4): c need only not have ended; no visibility or lying-low test is made of c. Candidates are the entries (s, g) of the standing settlements s (thriving or declining, `visible`) owned by c, where "owned" means both relations' own record of the owner and the state's `owner_civ` (in T3 the relations' record can lag a change since its last T6). For each, g ≠ the place's ruling race, `standing` ≤ 1, `share` ≤ `expel_share_max`, and people = ⌊pop(s) × share div 1000⌋ ≥ `migrate_min`. The target is the largest people, ties smallest s, then smallest g. Two conditions of P5-03 are **not** required: the hatred band and P5-04a 8's long-settled rule. The corruption stands in for both.
- **S (suppress).** Candidates are the factions k with an open `cult_in` (k, c) whose cult was founded in an earlier step (`visible`). The god of k must not be of camp 2, and k must not be c's faith (`DivineView::faith(c).faction`). The target is the smallest k. As built (R11b-7): the cult's status is 1 (present), and "founded in an earlier step" reads in Q4 as `k <= settled_cults_` (the pantheon ran before in the same step) and in T3 as every cult, since the pantheon runs only in T4 and Q4.
- **E (exile).** The first that exists of: the living generals of c (role 3, `civ` c, status alive) that serve an open war (`serving` ≠ 0), smallest id; then any other living general of c, smallest id; then c's hero (`hero_[c]`) when it is alive and not an outlaw. Champions (role 6) are never taken. As built (R11b-9): "living" is status 1; `serving` ≠ 0 is read as serving an open war (standing down clears it); an outlawed hero is never `hero_[c]`, and a corrupted hero is refused as well (in every generated world such a hero is already an outlaw of status 2, so the extra test never decides).

### 4.2 Commit

Every deed event cites e (the 117). Causes are ascending and distinct. The first `civilization` role of each event is c, so Q4 charges it to c.

| d | Event(s) | Causes | Effects (existing code paths, called through the seams of 4.4) |
| --- | --- | --- | --- |
| 1 | `war_declared` (21) as `declare(ctx, c, b)`, which may first append a fresh claim on a new goal (P3-06 r22 24.1) | as `declare`: the cited claim, last peace, treasure holding, and e by C1. As built (L-B14): the corruption cited is e, the one the deed follows in that year; an older corruption of c still in force is not cited as well | then, in this order: `AlliancesSubsystem::answer_declaration(ctx, w, true)` (betrayal of b if b is an ally, with **motive 4**; `trade_broken` of the pair; the calls), then `FiguresSubsystem::answer_declaration(ctx, w)` (`on_war_declared` with T3's general appointments) |
| 2 | `claim` (20) of c on b over the goal; as built (R11b-3) `claim_settlements` (39) when b does not hold the goal, as the claim loop writes | {the claim loop's own cause, e}: as built (L-B13, P11b-R3) `claim_event` writes the loop's cause (the holder's owner event of the goal, or the founding of b's largest seen settlement there) with e added | `claims_[(c, b)]`; `strain(c, b)` = max(strain(c, b), `claim_strain` × 1000) |
| 3 | `alliance_betrayed` (67), betrayer c, betrayed b, **motive 4**, years = Y − `formed_year` | {renew_event, e} | as `betrayal`: close the alliance, `betrayed_`, relations credit −`betray_memory`; plus `conflict.add_grudge_seam(b, c, deed_betray_grudge)` |
| 4 | `people_expelled` (62) at s, race g, values people, standing, years (as P5-03a 5.3), **turned 1** | {the entry's `since_event`, e} | the body of relations' expulsion after its draw: `last_expulsion_`, the population, `note_reduction`, the entry removed, `fill_with`, `displaced` (processed in relations' next run, as today) |
| 5 | `cult_suppressed` (108) of k in c | {`latest_[(k, c)]`, e} | the body of pantheon's suppression after its chance draw, with its hide draw unchanged (stream `hist.pantheon.hide`, sanctum, `suppressed_`, temples ended with code 8) |
| 6 | `exiled` (82), figure f, civilization c, host as P5-06's exile host rule (the friendliest realm in reach `exile_hops`, not at war with c), **driven** = f's role (3 or 4) | {e, f's `start_event`} | status 2 (in exile), `exiled`, host and host region as `on_crisis` step 3. If f serves a war, its side's general becomes 0 with `vacant` set, and its `served` relation closes with the event. If f is c's hero, `hero_[c]` = 0. What f bears stays borne by f, as for an outlawed hero (P5-11 6.12). As built: with no host the exile's region is the 117's region (R11b-10); the `served` relation is closed only when open (R11b-10); a figure exiled by a deed is no longer tested for a bearer's corruption (`bearer_periods` needs status 1, R11b-4, L-B11); an exiled general is never appointed again (the appointment pool takes status 1 only; T11b-15, L-B14) |
| 7 | `tyranny` (120), civilization c, ruler (when the reign is named), artifact a, **act** | {e} | none |

**Region and settlement.** Deeds 1 to 6 place their events by their kind's existing rule. Deed 7 is placed at seat(c) and its region when the seat is not 0, else at c's home region with settlement 0.

**The war's answer** (deed 1; amends P3-06 7.8 "declarations are T2 only", P5-04 6.5, P5-06 6.6). A deed's war is declared in T3 and fought in the same year's T6, as a T2 war is. So that its allies, betrayal, trade and generals come in the same step and not a year late, the two log readers that act on `war_declared` are called directly:

- `AlliancesSubsystem::answer_declaration(ctx, w, deed)` runs `read_log`'s per-declaration body for w: push to `declarations_`, `betrayal`, `trade_broken`, `calls`. It inserts w into an ordered set `answered_`. With `deed` true, the betrayal's motive is 4 (5.2).
- `FiguresSubsystem::answer_declaration(ctx, w)` runs `on_war_declared(ctx, w)` with appointments (the step is T3). It inserts w into its own `answered_`.

Each `read_log`, meeting an id in its `answered_`, skips it entirely and erases it. Every other event the answers append (`alliance_betrayed`, `trade_broken`, `ally_joined_war`, `ally_refused`, `general_appointed`) is read by the other subsystems' logs in the usual way.

**Fatal.** `commit` is fatal when the seam finds the deed impossible: `history: artifacts: deed <d> of c<c> at e<e> cannot be committed`. This cannot happen when the target functions are shared (4.1).

### 4.3 Guards kept

- No settlement or civilization is founded. `displaced` queues and does not found (relations' next run processes it), and a sanctum is a site.
- No loop over a live list. The pass loops over ids up to counts taken first. Every member is re-read by index after each append (lint rules `history-live-iteration`, `history-member-held-reference`).
- A deed's war obeys every eligibility rule of declarations except strain and chance (4.1 W). The war then runs as any other: fronts, battles, sacks with C3, ends, spoils.
- The pair rule of P5-04 (ruling A9: no alliance reopens in the year it closed) holds through `close_alliance`.
- The cult rule of P5-08 holds: a cult founded in a step is not suppressed in it (4.1 S). So does the return bar (`cult_return_years`).
- Relics in temples that a deed's suppression ends move by M14 when the artifacts subsystem reads the `cult_suppressed` in its next step. The corruption pass itself still moves an artifact only by `cast_out_of` (P5-11a 5.5).

### 4.4 Seams (amends P3-06, P5-03, P5-04, P5-06, P5-08)

| Subsystem | New members (const where marked) |
| --- | --- |
| `ConflictSubsystem` | `deed_war_target(ctx, c) const → b or 0`; `deed_claim_target(ctx, c) const → (b, goal) or none`; `deed_declare(ctx, c, b) → war event`; `deed_claim(ctx, c, b, goal, cause) → claim event`; the helper `claim_goal` |
| `AlliancesSubsystem` | `answer_declaration(ctx, w, deed)`; `deed_betray_target(ctx, c) const`; `deed_betray(ctx, c, b, cause, grudge) → event`; `answered_` |
| `FiguresSubsystem` | `answer_declaration(ctx, w)`; `exile_target(c) const`; `deed_exile(ctx, c, f, cause) → event`; `answered_` |
| `RelationsSubsystem` | `expel_target(ctx, c) const → (s, g) or none`; `deed_expel(ctx, s, g, cause) → event` |
| `PantheonSubsystem` | `suppress_target(ctx, c) const → k or 0`; `deed_suppress(ctx, k, c, cause) → event` |

Each mutating seam reuses the body that the subsystem's own rule runs after its draw. No body is copied.

## 5. The critic's notes

### 5.1 A Butcher says so (F1; Q-P5-11a-6, recommendation: say it, leave the numbers)

No rule changes and no value is added. The template text changes (data, `history.report`):

- `battle_led`: `… {pass?in|at the pass into|at the pass into} {@region}{@causes:bearer_corrupted=gave no quarter| and |}; {loser_dead?…`
- `sacked`: `{attacker} sacked {@settlement} of {defender}{@causes:bearer_corrupted=and took no prisoners| |}; {dead} died and {survivors} fled.`

A battle cites a general's `bearer_corrupted` exactly when L-11 raised its dead. A sack cites one exactly when C2's term applied. The clause therefore appears exactly when the rule acted.

Reading (**L-B3**): the brief suggested a value on the battle kind. A value `quarter` would repeat what the cause already records, add an `event_value` row to every `battle_led` in every world, and need a reader check to tie the two together. Rendering from the cause gives the same sentence with no new row. If the lead prefers the value, it is `quarter` (0–1) appended to kind 85, set iff the cause is present, with the template reading `{quarter?| and gave no quarter}`.

### 5.2 Uncited spoils and betrayals (F2)

**Diagnosis** (code at 0.32.0):

- **C5** (`spoils_shared`) is true only when the corruption raised the share. With the shipped `temper_spoils_permille` that happens only when a ruler drawn grasping is turned warlike (s = +400). That is about one ruler corruption in ten, and the ruler must then win a joined war with spoils while the corruption is in force. Zero in 16 worlds is expected. **No change.** The rule cites where it is true. No target counts C5.
- **C6** (`alliance_betrayed`, motive 0) needs a T2 declaration on an ally while a grasping corruption is in force. A grasping temper leaves strain at 1000, so such declarations are rare.

**Rules:**

- **Motive 4** `turned` (new code of kind 67's `motive`, range 0–4). It is used for every betrayal made by a deed: deed 3, and deed 1 against an ally. Such a betrayal cites e by construction.
- **C7** (new, after C6). An `alliance_betrayed` of motive 0 to 3 whose `war_declared` cites an event 117 also cites that event. Reading: the same as C1. The declaration already cites the corruption because strain cannot be split between causes, and the betrayal is that declaration's consequence.

Template (data): `{motive?Grasping for more|Its friendship long cooled|Seeing its ally weak|Coveting its ally's land|Its heart turned by a dark gift}, {betrayer}{betrayer:under} broke an alliance of {years} {years?year|years} with {betrayed}.`

### 5.3 Rising sight (F5; Q-P5-11a-5, recommendation: the chance rises)

P5-11a 5.2 gains one term, for every role, before the clamp:

```
n = number of events 117 and 118 of artifact a appended before this test (its whole line, any realm, any figure)
q += min(n × cast_repeat_permille, cast_repeat_max_permille)
q = clamp(q, 0, cast_max_permille)                      // as P5-11a
```

n is kept as `corruptions_of_[a]` (an ordered map, or a field of the artifact) and is rebuilt by the replay on resume. Starting values are 100 and 300 (data, 7). With these, a relic that has turned three figures is seen through about 30 points (per hundred) more often. A line of five then has a probability of about 0.72 × 0.62 × 0.52 × 0.42 ≈ 10% once it has started, against 19%: still possible, now rarer.

Reading (**L-B4**): the count is the relic's own line, not per realm. Q-P5-11a-5 asks about "the same relic", and a line that passes from realm to realm is the same doom.

### 5.4 Epithets at the turn (F6; F7 last point; amends P5-11a 6.2)

The rule of 6.2 is extended. A figure f's display name inside the sentence of event e omits the epithet when:

- e < `epithet_event(f)` (as P5-11a); **or**
- e = `epithet_event(f)` and e is of kind 117 or 118 (the corruption that earns the epithet is told before the name changes).

Example: `turned the heart of Kirkgnitch of …` becomes `Kirkgnitch the Butcher` from the next event on.

**The casting-out line.** Template 119 names its figure with a new form, **`{figure:bare}`** (a figure role only: the name with its regnal number, never the epithet), followed by the resisting epithet chosen from the event's `role` value: `{figure:bare}{role?| the Wise|| the Unbowed| the Steadfast}` (as built, R11b-2: five words, so role 1 gives ` the Wise`, 3 ` the Unbowed` and 4 ` the Steadfast`; r1's six-word form was a defect). A figure who cast out one relic and later fell to another (s34's Aendthend) therefore reads `Aendthend the Wise` on her casting-out line and `the Dark` from her corruption on. Between the two events her other lines show the bare name, as at 0.32.0, because the world stores one epithet per figure.

The `[figures]` line of such a figure (an event 119 and a corruption) gains ` (the Wise before e<117 or 118 id>)` after its name, at both levels. The text comes from the same role choice. As built (P11b-R2, R11b-12): the note is printed only when the figure's epithet event is a 117 or 118 and its first 119 comes before that event; `e<id>` is the epithet event (its first corruption). The words are fixed in the report code by the 119's role (ruler `the Wise`, general `the Unbowed`, hero `the Steadfast`), the same words as template 119 and `figures.toml`.

Reading (**L-B5**): showing `the Wise` on every line between the two events needs the earlier epithet in the world file (a column), which this stage does not add (Q-P5-11b-5).

### 5.5 Deaths and casting out (F7)

P5-06 6.9: a `figure_died` cites the figure's `start_event`. A ruler whose reign was named by its casting-out has `start_event` = that event 119. For such a figure, and only for it, the death cites **c's `founding_event`** in place of the 119. Generals and heroes keep citing `general_appointed` or `hero_rose`. A ruler named by a corruption keeps citing the 117 (a reign the relic consumed). Reader check: a `figure_died` never cites an event 119 (8.6).

Reading (**L-B6**): a reign named by a deed has no event of its own start. The realm's founding is the one event that is always there and that reads as context rather than cause.

## 6. Catalogue and text

### 6.1 Kinds and values

| Kind | Change | Range | Set |
| --- | --- | --- | --- |
| 117 `artifact_corrupted` | value **`deed`**, appended after `temper` | 0–7 | the d of 3.3 (0: deeds off for τ') |
| 82 `exiled` | value **`driven`**, appended after `hosted` | 0, 3, 4 | 0 for P5-06's claimant exiles; 3 or 4 for deed 6 (the figure's role) |
| 62 `people_expelled` | value **`turned`**, appended after `years` | 0–1 | 1 for deed 4 |
| 67 `alliance_betrayed` | `motive` code **4** `turned` | 0–4 | 5.2 |
| **120 `tyranny`** (new) | caused 1, region 1, settlement 2; roles 1 `civilization` civ (1–1), 2 `ruler` figure (0–1), 3 `artifact` artifact (1–1); value **`act`** (1–4) | | deed 7 |

Kind 120's `ruler` is `reign_brief(c).figure` after `corrupt_reign`, present when `name_rulers` is true. Charged civilization (Q4): c. Browser: group `artifacts` (10), added beside kind 119 in `history_browser.cpp`; `ALL_GROUPS` is unchanged and `event_symbol` is plain. No marker glyph.

### 6.2 Templates and salience (data, `history.report`)

| Kind | Sal. | Template (new or changed part) |
| --- | --- | --- |
| 120 `tyranny` | 45 | `{@causes:artifact_corrupted=its heart turned dark\|With \|, }{civilization}{civilization:under} {act?\|put the elders of its seat to the sword\|filled its dungeons with its own folk\|taxed its people to hunger\|seized the treasures of its lords and temples}.` |
| 21 `war_declared` | 70 | `{attacker}{attacker:under} declared war on {defender} over {@region}{@causes:artifact_corrupted=goaded by a dark gift\|, \|}.` (every declaration that cites an event 117, C1 included) |
| 20 `claim` | 35 | `{@causes:artifact_corrupted=a dark gift\|Goaded by \|, }{claimant} laid claim to {@region}, held by {holder}.` |
| 39 `claim_settlements` | | the same leading clause `Goaded by a dark gift, ` (as built, R11b-3; rest unchanged) |
| 62 `people_expelled` | 40 | `{turned?Turned against\|Hating} the {race:plural}, {civilization}{civilization:under} drove them out of {settlement}, …` (rest unchanged) |
| 108 `cult_suppressed` | 50 | `{@causes:artifact_corrupted=a dark gift\|Its heart turned by \|, }{civilization}{civilization:under} put down {faction}…` (rest unchanged) |
| 82 `exiled` | 25 | `{figure}, {driven?who had claimed the throne of\|\|\|the general of\|the hero of} {civilization}, {driven?\|\|\|was driven out by its ruler and \|was driven out by its ruler and }{hosted?went into exile with \|fled into the wilds}{host:all}.` |
| 67, 85, 25 | | 5.1, 5.2 |
| 119 `artifact_cast_out` | 50 | `{@causes:…as built…\|Mindful of \|, }{figure:bare}{role?\| the Wise\|\| the Unbowed\| the Steadfast} of {civilization} saw the evil in {artifact}, {artifact:kind} of {god:titled}, and cast it out into the wilds of {@region}.` |

The words are taste and may be polished by the critic without a rule change. The structure is not: which token, which value and which cause map. A template with a `\|` above is a literal `|` in the TOML. `as the price of its favour` stays as Paul approved it (Q-P5-11a-2).

Sample deed pair (illustrative names):
`1530 e1530 artifact_corrupted/50: Inse, an idol of Slakkugg the Plague-Bringer, turned the heart of the Court of Cooglie under Kruboz to war.`
`1530 e1531 claim/35: Goaded by a dark gift, the Court of Cooglie laid claim to the Greyfells, held by the House of Finen.`

# Part 2. Data, readers

## 7. Data and tuning

`history.artifacts` (`game/data/history/artifacts.toml` and both fixture roots) appends the following fields, all required, in this order:

| Field | Type | Start | Code default | Meaning |
| --- | --- | --- | --- | --- |
| `deed_weight_warlike` | record {`war`, `claim`, `betray`, `expel`, `suppress`, `exile`, `tyranny`} int(0, 1000) | 3.3 | all 0 | weights for τ' = 1 |
| `deed_weight_grasping` | the same | 3.3 | all 0 | weights for τ' = 3 |
| `deed_betray_grudge` | int(0, 10000) | 150 | 0 | b's grudge on c after deed 3 |
| `cast_repeat_permille` | int(0, 1000) | 100 | 0 | 5.3 |
| `cast_repeat_max_permille` | int(0, 1000) | 300 | 0 | 5.3 |

New data check **`artifacts_deed_fallback`**: in each weight record, either all seven are 0 or `tyranny` ≥ 1. Message: `deed_weight_<temper>: tyranny must be at least 1 when any deed weight is set`. Fixtures: `artifacts-small` sets every weight of both records to 1000, so that each deed occurs. `zero` keeps the shipped values.

## 8. Reader checks (both readers, P5-11's one function, after P5-11a's; `corrupt table 'event': row <k>: <reason>`)

1. 117 `deed` is in 0–7. When d ≠ 0, there is an event x > e of the same year, of d's kind (1: `war_declared` with attacker c; 2: `claim` or `claim_settlements` with claimant c (R11b-3); 3: `alliance_betrayed` with betrayer c and motive 4; 4: `people_expelled` with civilization c and turned 1; 5: `cult_suppressed` with civilization c; 6: `exiled` with civilization c and driven ≠ 0; 7: `tyranny` with civilization c), that cites e. Message: `artifact_corrupted deed <d> has no deed event`. As built (E1): this is the check's one message, also for a deed above 7 (it has no deed kind and so no deed event).
2. Every `tyranny` cites exactly one event 117. That event is of its civilization and year, has deed 7, and its artifact equals the `artifact` participant. `act` is 1 or 2 when the 117's temper is 1, and 3 or 4 when it is 3. `ruler`, when present, is the ruler of c at the event. Message: `tyranny does not follow its corruption`.
3. `alliance_betrayed` motive 4 cites an event 117 of the betrayer of the same year whose deed is 1 or 3. Motive 0 to 3 cites no 117 unless its `war_declared` cause cites it (C6, C7). Message: `alliance_betrayed motive <m> and its corruption disagree`.
4. `exiled` `driven` ∈ {0, 3, 4}. For 3 or 4 it equals the figure's role and the event cites an event 117 of c with deed 6. For 0 it cites a `succession_disputed`. Message: `exiled driven <v> and its causes disagree`. P5-06's `served` check accepts `until_event` = an `exiled` naming the figure. Its figure-status check accepts status 2 for a figure named by an `exiled` of driven 3 or 4.
5. `people_expelled` `turned` 1 cites an event 117 of c with deed 4. Message: `people_expelled turned and its causes disagree`.
6. No `figure_died` cites an event 119. Message: `figure_died cites a casting out`.

As built: check 3 reads C6's motive-0 cause as always cited by its declaration too (C1), so it is "every 117 a motive 0 to 3 betrayal cites is cited by its `war_declared`" (R11b-11). Checks 4 and 5 do not require the 117 to be of the same year (R11b-11). A world or fixture whose stored catalogue lacks the values `deed`, `driven` or `turned` reads them as 0 in these checks, so worlds before 0.33.0 still load (R11b-16, L-B11). Kind 67's motive range 0 to 4, the `served` relation ended by an `exiled` naming the figure, and status 2 for a figure named by an `exiled` of driven 3 or 4 are checked in `event_catalogue.cpp`; checks 1 to 6 in `artifact_checks.cpp`.

## 9. As-built corrections of P5-11a (text only; P5-11a goes to r2 with these)

| Where | Correction |
| --- | --- |
| 6.3 template | The leading map is the nine words as shipped (`war_declared`, `sacked`, `civ_conquered`, `succession_disputed`, `hero_rose`, `settlement_overrun`, `deep_woken`, `divine_champion`, `cult_founded`). `tower_founded=a tower raised` and `book_written=a book written` are not in the data and are deleted from the spec, together with the sentence about copying them |
| 5.2, 5.5 (audit A2) | The sight test reads **the reign in place when the pass runs**: n = `reign_brief(c).number`, the drawn temper and `reign_permille(c, t)` against that reign's start. For a period deferred past a succession (Q4), this is the later reign, which is also the reign P5-11 r4 corrupts. The key word n is that reign's number |
| 12.1 (audit A1) | `spoils_permille_drawn` returns 0 when c has no reign (`number` = 0). The code returns the steady temper's term and is fixed in this stage. No world byte changes, since C4 and C5 need a corruption in force and so a reign |
| 4 (L-11) | Add the Butcher's battle rule: `corrupt_battle_permille` (start 250, range 0–1000, 0 off) raises the defeated side's dead when a general with a `bearer_corrupted` wins, never above the defeated force, and the battle cites it. Add it to 9's table and to invariant 5 |
| 15.1 (L-12 to L-15) | CI2's floor dropped (the sack term at 1000); corrupted heroes at least 5 per 100 worlds; T16 pooled over seeds 0–199; CI1 at least 15% pooled for that stage |
| 5.1 (L-15) | Note that no generated world has shown a faith corruption, and that a forced fixture shows one enshrined relic corrupting 88 rulers in turn (faith exposures are never tested for casting out) |

# Part 3. History report v14 (amends P3-07; new section 37)

## 10. Report text

### 10.1 Version

The header is **`# worldgen history v14`** at both levels. The growth rule holds.

### 10.2 Chronicle

Section 5.4's epithet rule and the templates of 6.2 apply at both levels. Deed events are listed by their salience (the summary set rule is unchanged). Kind 120 is a summary candidate.

### 10.3 `[figures]`

- A ruler's deed `corrupted by ar<id> <name>` gains `, then <word> e<id>` for the deed of that 117. The words, by d: `war`, `claim`, `betrayal`, `expulsion`, `suppression`, `exile`, `tyranny`.
- 5.4's ` (the Wise before e<id>)` for a figure with both an event 119 and a corruption, printed only when the first 119 precedes the epithet event (P11b-R2).

### 10.4 `[artifacts]` summary order (F4; amends P5-11a 8.4)

```
S(a): hoarded 0, lost but not cast out 1, buried 2, cast out 3, enshrined 4, borne 5, kept 6
key(a) = (evil ? 0 : 1, S(a), −(a's events 117 to 119), −holdings, id)
L = artifacts sorted by key ascending; shown = the first SUMMARY_ARTIFACTS_MAX (8) of L
r = |{a in shown : S(a) ≤ 2}|
if r < 2: take the first (2 − r) artifacts of L not shown with S ≤ 2, and let them replace,
          from the end of shown, the same number of artifacts with S ≥ 3; print shown in L order
then `  and <n> more` as before
```

Full stays in id order (L-8). The count line appends `, dark deeds <k>` after `cast out <k>`.

As built (R11b-13): "cast out" (S = 3) is an artifact of status lost whose open holding was opened by an event 119. The reservation swaps, from the end of the shown eight, lines of S ≥ 3 for the next artifacts of L with S ≤ 2, until two are shown or none is left; the eight are then printed in L order.

### 10.5 `[stats]` (full; appended after P5-11a's, in this order)

| Stat | Definition |
| --- | --- |
| `dark_deeds` | events 117 with deed ≠ 0 |
| `deeds_war`, `deeds_claim`, `deeds_betray`, `deeds_expel`, `deeds_suppress`, `deeds_exile`, `deeds_tyranny` | events 117 by deed 1 to 7 |
| `corruptions_aftermath` | events 117 and 118 cited by at least one event of a kind other than 117, 118 and 119 |
| `corruptions_beyond_deed` | events 117 cited by at least one such event other than the 117's own deed event |
| `deed_wars_fought` | deed 1 wars with at least one battle or siege citing their `war_declared` |
| `deed_claims_pursued` | deed 2 claims cited by a later `war_declared` |

P5-11a's `corruptions_cited` keeps its definition, so that 0.32.0 and 0.33.0 can be compared.

As built (R11b-3, R11b-14): the deed event of a 117 is found by `deed_event_of` (kind 20 or 39 for deed 2). `corruptions_beyond_deed` excludes only that event, so a deed war's motive-4 betrayal counts as beyond the deed. `deed_wars_fought` counts the battle kinds and `siege`.

### 10.6 Length

Each ruler corruption adds one chronicle event (salience 25 to 70). Corrupted rulers number at most about 11 a world (*measured* at 0.31.0), so the summary gains 0 to about 8 lines. Bound **T18 kept**: default median ≤ 750, `civs4` median ≤ 1,100.

# Part 4. Invariants, determinism, targets, tests

## 11. Invariants (every seed; property tests and `check-world`)

1. With deeds on for τ' (shipped), every event 117 of temper τ' has deed ≠ 0 and passes check 8.1. Its deed event is the first event citing it of d's kind, in the same year.
2. **Replay.** At each event 117 the reference recomputes the possible set of 4.1 from the replayed state, the weights and stream 131 at (t; a, c, jkey), and finds the recorded deed. For deed 7 it finds the recorded act from stream 132.
3. A deed war is declared in a T3 step (its year is a tick year). Its betrayal, trade break, calls and general appointments carry the same year and ids between the `war_declared` and the next corruption or deed event of the pass. No later `read_log` writes a second betrayal, trade break or call for it.
4. Deed 4's people and deed 5's suppression follow P5-03 and P5-08 except for the conditions 4.1 lifts. Expulsions of one realm stay at least `expel_gap_years` apart.
5. An exiled general's war side has general 0 and is vacant from the exile. The figure's later death is `how` 2 (in exile), as P5-06.
6. With `cast_repeat_permille` > 0, a replayed sight test uses 5.3's q with n counted from the replayed events.
7. No `figure_died` cites an event 119. No chronicle sentence of an event 117 or 118 shows the epithet it earns.
8. Every invariant of P5-11 and P5-11a holds as amended (P5-11a invariant 2 now admits the deed event after the 117).

## 12. Determinism notes (for the auditor)

- Two new keyed streams (131, 132), keyed by ids and the period word at the period year t. They are drawn after the corruption draw and before the 117 is appended, so the keys and order of streams 128 to 130 are unchanged.
- Candidate sets are built in ascending ids from ordered containers. `answered_` (two of them) are `std::set<std::int64_t>`. Weights are summed in int64.
- The Q4 budget rule moves when a corruption is evaluated. The draws do not move (u, the temper and streams 131 and 132 are keyed at t); the possible set of 4.1, and so the deed, and the reign of the sight test are those of the pass that evaluates it (audit A1; r1 said "never what it is", which overstated it). This is integer state in a fixed order, identical on every platform.
- **I5** (proof obligation): with every deed weight 0 and `cast_repeat_permille` 0, every history table equals the same build with the deed code removed. The exceptions are the catalogue rows of kind 120 and of the three new values, the 117 value `deed` (0), 82's `driven` (0) and 62's `turned` (0), C7's causes, 5.5's death causes, and the content hash of `history.artifacts`. Streams 131 and 132 are never drawn.
- Report changes (5.1, 5.4, 6.2, 10) are text only, integer and ordered, and part of the cross-platform contract.

## 13. Targets and calibration

### 13.1 Targets (1024 defaults; A = seeds 0–99, B = 100–199; measured from `[stats]` and the reference's `check-world` scripts)

| Target | Definition | Bound |
| --- | --- | --- |
| **CI1** (Paul's question) | `corruptions_aftermath` ÷ (events 117 + 118) | **≥ 60% pooled**, ≥ 50% on each sample (expected about 70%: 117s about 100%, 118s about 25%) |
| **DD1** | deeds that are not tyranny | ≥ 70% of `dark_deeds` pooled |
| **DD2** | variety | each of deeds 1 to 6 in ≥ 3 worlds of A ∪ B; tyranny ≤ 30% on each sample |
| **DD3** | follow-through (reported, no bound) | `corruptions_beyond_deed`, `deed_wars_fought`, `deed_claims_pursued` |
| **DD4** | deed wars | `deeds_war` ≤ 12% of all `war_declared` pooled |
| **G-W** (guard) | wars median | 23 to 28 on each sample |
| **T16** (guard) | repeated battles | ≤ 2 per thousand pooled over A ∪ B (L-14) |
| **G-S** (guard) | standing settlements median | ≥ 81 |
| **G-B** (guard) | betrayals | ≤ 18% of ended alliances pooled (P5-04a's restated bound). A miss is reported; restating it is the lead's call |
| **G-X** (guard) | expulsions | median ≤ 3 (P5-03a) |
| **G-C** (guard) | cults | suppression in 55 to 75 worlds of each sample (P5-08: 61, 60); cults median 3 |
| **AR8** (guard) | figures a world | max ≤ 320 (an exiled general can bring a new appointment) |
| **CO1, CO2, CO5** (guards) | casting out | CO1 20% to 40% with 5.3; a line of length ≥ 5 in ≥ 1 artifact of A ∪ B (now rarer); CO5 as P5-11a |
| **CR1, CB1, CB2, AR1, AR3, AR4, M4a/b, PN, CU, T18** (guards) | as P5-11a 15.1 and L-12 to L-15 | unchanged |
| **timing** | `generate` seed 0 1024 release | ≤ +0.1 s over 0.32.0 |

Measured at the merge (0.33.0, default seeds 0 to 99 and 100 to 199): CI1 76.9% and 67.4% (71.5% pooled); DD1 87.7% pooled; DD2, worlds with each deed in 200: claim 60, expel 26, suppress 24, betray 19, war 9, exile 5 (war and exile accepted as rare, L-B10); DD4 0.2% of declarations; G-B 17.9% and 16.3%; corruptions ending in a casting out 29.9% and 26.7%; G-W median 25.5 and 25; T16 1.52 pooled; G-S 85 and 86.5. G-C missed (a suppression in 34 and 46 worlds, 30 and 39 without deeds): L-B12 rules that validation measures G-B and G-C with the earlier stages' own definitions, and the drop, which came with P5-11 or P5-11a, is left open to be traced.

### 13.2 Calibration (data only, a separate agent; history replayed on cached geography, checked equal to `generate`)

1. DD1 and DD2 by the weights (tyranny last), then CI1 (which follows from 117s always having a deed, unless Q4 waits move too many corruptions past the end).
2. DD4 and G-W by `war` and `claim`; G-B by `betray` and `deed_betray_grudge`; G-X by `expel`; G-C by `suppress`.
3. CO1 and CO2 by `cast_repeat_permille` and `cast_repeat_max_permille`.
4. After every step, check every guard. A step that breaks one is undone and reported. At most **6 sweeps** on seeds 0–49, then A and B once. A miss is reported, not looped on.

## 14. Tests required

New tests go to `worldgen-tests-artifacts` (unit, data, reader) and to a new shard `-artifacts-property-c` (the deed property file, with its own `SHARD` line, so that `-a` and `-b` do not grow on `windows-msvc-debug`). Report tests go to `-history-report`. Nothing is added to `-figures-property` or `-figures-p504a`.

As built: the P5-11b tests are their own CTest entries `worldgen-tests-artifacts-p511b` (unit and report files), `-artifacts-p511b-reader`, `-artifacts-p511b-property-a`, `-b` and `-c`, with the slow suite `artifacts-p511b-slow` in `-slow-artifacts`; the adapter `p5_11b_api.hpp` and the helpers `p5_11b_checks.hpp` and `p5_11b_property_common.hpp`. The fixture `artifacts-small` (and so `artifacts-small-a` of P5-11a) sets every deed weight of both records to 1000. The reference is `p5_11b_dark_deed_reference.py` (golden `p5-11b-dark-deed.txt`; H23 from `p5_11b_h23_fixture.py`).

1. **Data**: the five fields (bounds, absence), `artifacts_deed_fallback` (each failure and its message), the reordered template rows and the form `bare` (refused on a non-figure role).
2. **Choice, unit** (fixtures with a hand-placed kept evil artifact): the weighted pick at u = cumulative − 1 and at u = cumulative; a zero weight excluded; each deed's possibility edges (W: each of the ten conditions false in turn, and Q4; C: an existing claim, no contact, an empty goal list; B: `pending_event` set; X: the gap, `migrate_min` − 1, standing 2, share above the maximum; S: a cult founded in the same step, an evil god, the realm's faith; E: a serving general before an idle one, a hero, an outlaw hero, a champion); tyranny alone when nothing else is possible; the act by temper.
3. **Commit, unit**: each deed's events, causes, values and effects as 4.2; the war's answer (an ally betrayed with motive 4, the trade broken, a call joined, generals appointed in T3, and no second answer at T4 or at the next T2); the exiled general's vacancy and `served` closure; a deed in Q4 with budget 2, and a wait at budget 1 that gives the same outcome in the next pass; one deed per 117, and a new deed after a lift and a renewal; faith corruptions with a deed; deeds off (no draw).
4. **Notes**: 5.1's clauses with and without the cause; C7; 5.3's q at n = 0, 1 and at the cap; 5.4's epithet at e = `epithet_event` for kinds 117, 118 and 119, and the `bare` form; 5.5's death cause, with a corruption-named ruler unchanged.
5. **Reader**: every check of section 8 on corrupt fixtures.
6. **Report v14** on fixture **H23** (`h23-v14.toml`, from H22): a deed of every kind, the `[figures]` words and the earlier-epithet note, the summary order with a reservation that replaces two kept lines, the new stats, both levels.
7. **Property** (seeds 0–9 at 512 with `artifacts-small` and shipped; slow: 0–19 at 1024 shipped and 0–4 turbulent): invariants 1 to 8, I5, and resume (P3-04 16.3) with a deed war before the resume point.

**Reference** (test writer):

- `p5_11_artifacts_reference.py` gains the deed choice and the act (streams 131 and 132, 4.1's possibility from the replayed state), 5.3, and `check-world` for section 11.
- `p3_conflict_reference.py` gains deed wars and claims.
- `p5_04_alliances_reference.py` gains motive 4, C7 and the answered set.
- `p5_06_figures_reference.py` gains deed exiles and 5.5.
- `p5_03_relations_reference.py` gains deed expulsions. Its stale invariant 4 is corrected in the same pass (CLAUDE.md, P5-03a's open list).
- `p5_08_pantheon_reference.py` gains deed suppressions.
- `p3_report_reference.py` gains v14.
- `p4_browser_reference.py` gains kind 120 in group 10.

**Viewer** (viewer engineer, a few lines): the headless check B17's expectation for group `artifacts` includes kind 120 when the check world has one. There is no new check world unless seed 51 has no deed, in which case the viewer engineer names the nearest seed that has one. As built: B17 expects kinds 111 to 120; the new check B19 (option `--expect-deed`, on the main world, seed 51 at 512) follows a ruler's corruption to its deed; the cast-out world moves to seed 43 at 512 (seed 42 has no casting out at 0.33.0).

## 15. Golden values and CI

Every world file and history golden is re-recorded once, after the cross-preset comparison (generator 0.33.0, schema 15, report v14). `p5-11-artifacts.txt` gains the hash of the deed events and the new stats. These must not move: `core_vectors.txt`, `p1-0*`, `p3-02-names.txt` and `p3-03-chronology.txt`. `world-hashes.sh` keeps its sixteen cases, and validation reports which of them hold a deed of each kind.

## 16. Work split

| Part | Kind | Agent | Sections |
| --- | --- | --- | --- |
| A | the deed, its seams, the notes' rules (C7, 5.3, 5.5), A1, data, catalogue, readers | one generator engineer | 2 to 5, 6.1, 7, 8, 9 |
| B | report v14, `bare`, the epithet rule, templates | the same engineer, after A | 5.1, 5.4, 6.2, 10 |
| C | tests and references | test writer, from this spec | 11, 14 |
| D | calibration (data only) | separate agent | 13.2 |
| E | goldens | validation | 15 |
| F | world critic | after E: the deed lines, betrayals, the summary order | |
| G | viewer | viewer engineer | 14 (viewer) |

Part A touches `artifacts_corrupt.cpp`, `artifacts.hpp`, `history.cpp` (setters), `conflict.cpp`, `alliances.cpp`, `figures.cpp`, `relations.cpp`, `pantheon_cults.cpp`, `event_catalogue.cpp`, `artifact_checks.cpp`, `kinds_history.cpp`, `core/streams.hpp` and the data roots. P5-11a's `windows-msvc-debug` shard notes apply.

## 17. Amendments

| Spec | Section | What |
| --- | --- | --- |
| P5-11 | 8.4 (the 117's value `deed`, the deed after `corrupt_reign`), 3 (streams), 4.3 (fields), 6.10 item 6 (the pass also commits deeds, through the seams of 4.4) | 3, 4, 7 |
| P5-11a | 5.2 (5.3's term), 6.2 (5.4), 8.4 (10.4), 10.2 (template 119), r2 corrections | 5, 9, 10 |
| P3-06 | 7.2 (the deed's declaration), 7.8 (a declaration in T3 by a deed), claim loop (`claim_goal`) | 4 |
| P5-04 / P5-04a | 6.5 (`answer_declaration`), 6.6 (motive 4, C7) | 4.2, 5.2 |
| P5-06 | 6.6 (`answer_declaration`), exile (`driven`, deed 6), 6.9 (5.5), the `served` and status checks | 4, 5.5, 8 |
| P5-03 | 6.x expulsion (deed 4, value `turned`) | 4 |
| P5-08 | suppression (deed 5) | 4 |
| P3-07 | new 37 (v14) | 10 |

## 18. Deferred, with reasons

| Item | Why |
| --- | --- |
| Critic F3, Q-P5-11a-8 (the cast-out place named more closely, its aftermath) | P6 site plans and quest hooks (brief) |
| A deed of its own for generals and heroes | L-B1, Q-P5-11b-2 |
| A different sentence for the third corruption of one realm by one relic (critic F5 second point) | each 117 is now followed by a different act, which breaks up the run of identical lines. To be revisited after the critic's review |
| `the Wise` on every line between a casting-out and a later fall | needs a column (Q-P5-11b-5) |
| Rewording `as the price of its favour` | Paul approved it (Q-P5-11a-2) |
| A tyranny that costs lives | Q-P5-11b-3 |
| Q-P5-11a-7 (elves and goblins casting out at different rates) | open with Paul; nothing here depends on it |

## 19. Readings for the lead to confirm

- **L-B1** (3.1): only ruler corruptions bring a deed. A bearer's corruption is its own act.
- **L-B2** (3.3): a keyed weighted choice among the possible deeds, with tyranny always possible, and the deed recorded on the 117.
- **L-B3** (5.1): the Butcher's clause renders from the cause, with no value. The value form is given if the lead prefers it.
- **L-B4** (5.3): the rising sight counts the relic's whole line.
- **L-B5** (5.4): the resisting epithet is shown on the casting-out line only, with no column.
- **L-B6** (5.5): a ruler named by its casting-out dies citing the realm's founding.
- **L-B7** (4.1 X, S): a dark heart drives out a people without hatred and puts down a good or neutral cult, never its own faith.
- **L-B8** (3.2): in Q4 a successful corruption waits for a budget of 2, so that its deed is never dropped.
- **L-B9** (4.2): a deed's war is answered by alliances and figures in the same step through `answer_declaration`, not read a year late.

Confirmed by the lead (`proposals.md`, 2026-11-30). Rulings after calibration and integration, written into this revision:

- **L-B10** (3.3, 13.1): the exile and war deeds stay rare as built; both follow from their conditions. A wider exile condition is for a later stage.
- **L-B11**: R11b-1 to R11b-4 and R11b-16 stand as built (the two template corrections of 5.4 and 6.2, a deed claim may be kind 39, a figure exiled by a deed is skipped by the bearer pass, missing values read as 0); an exiled general is not appointed again.
- **L-B12** (13.1): G-B and G-C are measured by validation with the earlier stages' own definitions.
- **L-B13** (4.2): a deed claim cites the corruption and the claim's ordinary cause.
- **L-B14** (4.2): a deed war cites the corruption it follows in that year and need not cite an older corruption of the same realm still in force. The integration readings P11b-R2 to P11b-R4 stand.

## 20. Questions for Paul

The ids are Q-P5-11b-1 to 5. The lead adds the rows to `docs/questions-for-paul.md` and moves Q-P5-11a-5 and Q-P5-11a-6 to "decided by build" or keeps them open, as Paul prefers.

- **Q-P5-11b-1. Should every ruler corruption bring a dark deed?** The spec says yes. The realm turns on a neighbour (war or claim), an ally, a people, a cult or its own general, or, when it can do none of these, commits a cruelty inside the realm. **Recommendation:** always. It is what makes a corruption readable, and the choice is weighted so that the cruelty stays rare.
- **Q-P5-11b-2. Generals and heroes.** A corrupted general already butchers (and now says so), and a corrupted hero becomes an outlaw. Should they also commit a deed at the moment of corruption? **Recommendation:** no. Their corruption is the deed.
- **Q-P5-11b-3. Should the fallback cruelty cost lives?** As specified it is a chronicle act with no effect on numbers. **Recommendation:** words only for now. A death toll can be added later as one data value.
- **Q-P5-11b-4. How far may a dark ruler go?** The spec lets it drive out a people it does not hate, and put down a cult of a good or neutral god (never its own faith). **Recommendation:** yes, both.
- **Q-P5-11b-5. The earlier epithet.** A figure who cast out one relic and later fell to another shows `the Wise` only on its casting-out line, and `the Dark` from its fall on. Showing `the Wise` on every line in between needs a new column in the world file (schema 16). **Recommendation:** no column. The casting-out line and the figure line's `(the Wise before e…)` tell it.
- This stage also builds the recommendations of **Q-P5-11a-5** (the sight chance rises with each corruption by the same relic) and **Q-P5-11a-6** (the Butcher's sentence says it, and the numbers stay). Both are data or text and can be turned off.

## 21. Text for the lead (`proposals.md`)

"History: P5-11b the dark deed (readings)". Record readings L-B1 to L-B9, and that there is no schema change: kind 120 is a catalogue row, values are appended to kinds 117, 82 and 62, and kind 67 gains motive 4. For the design conversation: a ruler's dark deed is a natural hook for townspeople's talk and for quests that set a wrong right (the people driven out, the cult put down, the exiled general), all with places and ids in the world file.

## Revision notes

- r1 (2026-11-30): first text, from Paul's decision of 2026-11-29, the critic's P5-11a review, Q-P5-11a-5 and Q-P5-11a-6, and the open notes recorded at the P5-11a merge.
- r2, as built, 2026-12-01 (text only; no rule changed, no world byte): 3.2 and 12, a waiting corruption is judged against the state of the pass that evaluates it (audit A1); 3.3 the shipped weights beside the starting ones (L-B10); 4.1 W and C claimant alive and visible (R11b-5), B closed rows and ended allies excluded (R11b-8, P11b-R4), X ownership in both records and no visibility test of c (R11b-6, P11b-R4), S the step test (R11b-7), E "living" and the corrupted hero (R11b-9); 4.2 deed 1 cites only the corruption it follows (L-B14), deed 2 may be kind 39 and also cites the claim loop's own cause (R11b-3, L-B13), deed 6 region, `served`, bearer pass and no reappointment (R11b-4, R11b-10, T11b-15); 5.4 and 6.2 template 119 with five words (R11b-2), 6.2 kind 62 word order (R11b-1) and kind 39's clause; 8 E1's one message, R11b-11 and R11b-16; 10.3 the earlier-epithet note only when the 119 comes first (P11b-R2, R11b-12); 10.4 R11b-13; 10.5 R11b-14; 13.1 the merge's measurements and L-B12; 14 the CTest entries, the adapter files and the viewer's B19 as built; 19 L-B10 to L-B14.
