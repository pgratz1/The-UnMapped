# FA-01a Vassalage follow-ups

Status: **r2 (2026-12-03), as built**: the calibrated values (3.1), the bond field `last_defended` (1.1, 1.7), the agreed readings of the engineer and the test writer (L-A1 to L-A6, P2-3), the split property entry (7.1), the measured targets and the lead's rulings (8.1), and the deferred items of the audit, validation and world critic (9). **r1a (2026-12-03): L-A6** (4.1, Units: a pinned rebellion brings its ended war's ending; report text only). **r1 (2026-12-02)**, approved by the lead on 2026-12-02 (the interim choices of section 11 stand; Paul confirmed the four on 2026-12-02: "Those four are fine, go ahead"). Written by the spec writer on `fa/01a` from the world critic's review of FA-01 (`docs/reviews/fa-01-vassalage-world-critic.md`, F1 to F10), the audit (`docs/reviews/fa-01-vassalage-audit.md`, A1 to A7), the validation (`docs/reviews/fa-01-vassalage-validation.md`, F1 to F8) and the integration notes (`docs/reviews/fa-01-integration-notes.md`, rulings L-V1 to L-V16, which stand except where 4.4 revises L-V4 and L-V11). Paul decided on 2026-12-02 to fix the critic's findings now, before FA-02 (Q-FA-01-10). **Base: FA-01 Vassalage as built** (`docs/specs/fa-01-vassalage.md` r2): generator 0.34.0, schema 16, history report v15, event kinds 1 to 128, 139 streams. Generator **0.35.0**; **schema stays 16**; history report format **v16**.

**No schema version change.** No table, column, event kind, event value or stream is added. The change:
- changes rules of `VassalageSubsystem` (abandonment, rebellion and refusal motives, releases and their order) and two small reads and one budget line in `ConflictSubsystem` (2.3);
- widens two value ranges (124 `motive` 0 to 5, 125 `motive` 0 to 7): catalogue ranges and `schema.md` section 6's code lists, no DDL (as P5-04a's new `reason` code);
- appends three optional fields to `history.vassalage` and changes five shipped values (3.1);
- rewrites the templates of kinds 40, 122, 124, 125 and 126 (data) and parts of the history report (format v16).

Normative text is here; FA-01 gets a pointer (section 10). Section numbers like "FA-01 5.1" refer to FA-01 r2.

**Amended 2026-12-09 by FA-05 r2** (`docs/specs/fa-05-stage-close.md` 6 items 5 and 6, 13). 4.2: the crushed note also covers a rebellion war ended by a truce (28) or `search_abandoned` (35), reading `The rebellion came to nothing; <V> remained a vassal of <O>.` 4.3: the bond line reads `tribute 1 time` and `1 person` in the singular. V14: with a 0.42.0 catalogue (kind 22 holds `ordered`, lead ruling L-C3), a motive-3 rebellion must cite a turn into hatred (`change` 0) between the two realms' races; with an older catalogue this spec's V14 stands.

## 0. Items

| # | Source | In short | Section | Changes worlds |
| --- | --- | --- | --- | --- |
| 1 | critic F1 (MUST) | Abandonment ends when the overlord defends; it lasts only while the skipped war is open or recent; no rebellion while the overlord fights for the vassal; a note names the skipped war | 1.1, 1.2, 4.2 | yes |
| 2 | critic F2 (MUST) | Vassal stories pinned to the summary floor (at most 6 events); vassal events are the realm's own milestones; a submission is a companion of the war it ended | 4.1 | report |
| 3 | critic F3, F9 | A release needs a reason (service, or a war of the overlord's own) and says it; release runs before tribute; "old hatred" only with a recorded hatred | 1.3, 1.5 | yes |
| 4 | critic F8 | A threat submission's note names the claim | 4.2 | report |
| 5 | critic F6 | Tribute every 100 years at twice the rate; "N souls", not "carried off" | 1.6, 3.3 | yes |
| 6 | critic F5 | A crushed rebellion's ending says so; the bond line marks lost rebellions | 4.2, 4.3 | report |
| 7 | critic F7 | `vassals:` names its vassals (revises L-V4, L-V11) | 4.4 | report |
| 8 | critic F4, F10 | Refusal motive "still bitter at its submission" for a young bond; repeated refusals feed rebellion (motive 7); a defiant town's line says why | 1.4, 1.2, 3.3 | yes |
| 9 | audit A1, A2, A5 | Budget of a freed rebel only while bound; absorption counts visible realms; motive 1 cites a joined war | 2.3 | yes (rarely) |
| 10 | audit A3, A4 | FA-01 text: the waiting ending; the factor bound | 10 | no |
| 11 | validation F4, F5, F6 | Reference check-world invariants 7 and 8; stale `units` checks | 7.4 | no |

Deferred, with reasons: section 9.

## 1. Rules

Terms, tempers, the factor chain, draws and I are as FA-01 1. "Bond" fields are FA-01 2.3's, with four added (1.7).

### 1.1 Abandonment (F1; replaces FA-01 4.3 "Not joined" and the f_aband line of 5.1)

A bond is **abandoned at year Y** when all hold:

```
abandoned(Y) = abandoned_war ≠ 0 and (war_open(abandoned_war) or Y ≤ abandoned_until)
```

with `abandoned_until` = (the protection call's year) + `abandoned_years`, set as now when a protection call is made and not joined (FA-01 4.3).

It is **cleared** (abandoned_war = 0, abandoned_until = 0) when:
1. the overlord joins any protection call of this vassal (a 128 is written for the pair), at the 128's write, whatever war it is for;
2. a rebellion of the bond is lost (FA-01 5.3, as now).

So the defence counted is any `overlord_defended` (128) of the pair written after the skipped war's call; it clears the grievance at once and for good. A later skipped call sets a new abandoned_war.

**Last defence (as built, reading R-2, lead ruling L-A1).** The bond keeps `last_defended`, the id of its last 128 (1.7). A skipped call for a war w with w < `last_defended` sets no grievance: abandoned_war and abandoned_until are left as they are. This makes the rule agree with V14 and F1-0 ("no 128 of the pair with an id between w and the 125"). The case arises when the log answers an earlier war with a 128 and then skips the call of a war declared before that 128. Such a call still counts in `VassalageStats::protection_refused` (a calibration counter only).

In 5.1, `f_aband = abandoned(Y) ? rebel_abandoned_permille : 1000`, and motive 6 holds exactly when abandoned(Y). The rebellion cites abandoned_war (as now), which is now open or at most `abandoned_years` old.

### 1.2 Rebellions (amends FA-01 5.1)

**Eligibility** gains R2b: `serving(O, V)` is false (the overlord is not now fighting, by a joined record, in an open war in which V is a principal on its side). Read live after the log of the step (FA-01 2.1), so a 128 written in this T2 blocks a rebellion in the same T2.

Example (critic F1, s19, 5042): e1534 `overlord_defended` (the Zeegeetch Mob for the Warrens of Gitch against the Bogib Mob) is written in the log; then the Warrens are not eligible (R2b), and even after that war the e1389 grievance is cleared (1.1 rule 1). Before: `Abandoned in its hour of need, the Warrens of Gitch under Gnitskeeg threw off the yoke of the Zeegeetch Mob. [causes e388, e1389]`. After: no 125 in 5042.

**New factor** (defiance kept in memory, critic F4 (b)):

```
f_defy = 1000 + rebel_defiant_permille × min(3, refusals)          // refusals: 1.7
p      = chain(rebel_permille × I div 1000; f_str, f_busy, f_hate, f_aband, f_defy,
               rebel_temper[τ(V)], rebel_overlord_temper[τ(O)])    // cap rebel_max_permille
```

f_defy is inserted after f_aband; the order of the other factors is unchanged. With `rebel_defiant_permille` ≤ 1000, f_defy ≤ 4000.

**Motive** (first that holds):
1. 5 a dark heart, when `reign_brief(V).corrupt_event` ≠ 0;
2. 6 abandoned, when abandoned(Y);
3. else the code with the largest factor among the candidates below, counting only factors above 1000, the smaller code at a tie; 0 when none:

| Code | Factor | Candidate only when |
| --- | --- | --- |
| 1 | f_busy | always |
| 2 | f_str | always |
| 3 | f_hate | h = `DispositionView::hatred_event(r_V, r_O)` ≠ 0 (F3, F9: "old hatred" needs a recorded hatred) |
| 4 | rebel_temper[τ(V)] | always |
| 7 | f_defy | refusals ≥ 1 |

**Causes** (ascending, without repeats): the bond event; by motive, 1 the largest id of `open_war_events(O)` (2.3, audit A5), 3 h, 5 the corruption event, 6 abandoned_war, 7 the bond's last_refusal (1.7).

### 1.3 Release (F3; amends FA-01 6.3)

Eligibility gains a **reason**, taken in this order (the first that exists):

| Reason | Holds when | Cause |
| --- | --- | --- |
| service | the bond's last_service ≠ 0 and its year ≥ Y − `release_reason_years` | last_service (a 123 of the pair) |
| its own wars | `open_principal_wars(O)` is not empty | its largest id |

No reason: no release and no draw. The chance and stream are unchanged (stream 138, key (V, O, 0)). On yes: `vassal_freed` `how` 5, causes the bond event and the reason's event, ascending; the rest as FA-01 6.3. When both reasons hold, only the first (service) is cited (as built; V9 asks for exactly one). Replayed from rows (reading T-7, L-A5): the last 123 of the pair after the 121 and before the 126 when within `release_reason_years`, else the largest `war_declared` with O a principal whose principal war row is in force at the 126.

**Order** (F3, critic s14: tribute and release in one year): in T2 and Q4, releases run **before** tribute dues. FA-01 2.1's table becomes:

| Step | In this order |
| --- | --- |
| T2 | housekeeping; the log (4.2, 4.3); rebellions; **releases**; tribute dues; weak overlords; absorptions; threat submissions; bloc shedding |
| T6 | housekeeping |
| Q4 | housekeeping; **releases**; tribute dues; weak overlords; absorptions; bloc shedding |

### 1.4 Refusals (F4 (a), F10; amends FA-01 4.2)

The refusal motive is computed as now (smallest f_k below 1000, the smaller code at a tie, codes 0 to 4). Then: when the result is 4 (cold) and Y − since < `call_resent_years`, the motive is **5** (still bitter at its submission). Motive 5 is counted (`counted` 1), with the forfeit, grudge, credit and defiance of a counted refusal. Causes as for motive 4.

Example (critic F10, s12 e563, two years after its submission e559): before `Grown cold toward its overlord, ...`; after `Still bitter at its submission, ...` (with the shipped 100 years).

### 1.5 Wording of a release and a defiant town (F3, F4 (c))

Template changes in 3.3. No rule change.

### 1.6 Tribute (F6)

No rule change. Shipped `tribute_years` 50 → 100 and `tribute_permille` 20 → 40 (3.1): half the lines, the same people per century. A 122 is written only when n > 0 (FA-01 4.1); a vassal whose seen population P satisfies P × `tribute_permille` div 1000 × temper div 1000 = 0 pays no line while its dues still advance. That is the reading of the critic's s13 gap (549 years without a line): not traced further; validation reports the longest gap between a bond's 121 and its first 122 (8.1).

### 1.7 Bond state (FA-01 2.3, appended)

| Field | Set | Reset |
| --- | --- | --- |
| `refusals` | += 1 at each counted refusal (124 `counted` 1) of the bond | 0 at a lost rebellion (FA-01 5.3) |
| `last_refusal` | the id of that 124 | 0 at a lost rebellion |
| `last_service` | the id of each 123 written for the bond | never |
| `last_defended` | the id of each 128 written for the bond (as built, R-2) | never |

Unlike `defiance`, `refusals` is not reset by a defiant town. A re-opened bond starts with every field 0. Resume (as built, reading R-1): the library resumes only from chronology (P3-04 16.3 Y2), so the run itself rebuilds the four fields; there is no separate rebuild code. Read from the log, refusals = the counted 124 of the pair with id greater than the bond's last lost rebellion's ending (else its 121), last_refusal the largest of them, last_service the largest 123 of the pair since the 121.

**FA-01's `defiance` count on rows (as built, reading T-9, lead ruling L-A2).** The count that brings a defiant town (FA-01 4.2) is reset by the 121, by the refusal of a defiant town, by the end of a lost rebellion, and at `defiance_max` whether or not a town was ceded. The last reset leaves no row, so a check on rows counts counted refusals of the pair from the last reset the rows show and accepts a cession at any multiple of `defiance_max`.

### 1.8 What stays

Every other rule of FA-01 sections 3 to 8, with L-V1 to L-V16. Streams 133 to 139 keep their keys and years. No new stream.

## 2. Seams, code and determinism

### 2.1 `VassalageSubsystem`

Rules 1.1 to 1.4 and 1.7 in `vassalage.cpp`. The 128 write (4.3 join) clears abandonment and sets last_defended; the 123 write sets last_service; the counted refusal sets refusals and last_refusal; 5.3's lost outcome resets them.

### 2.2 Determinism notes (for the auditor)

- No new stream and no new draw. Every new condition (R2b, abandoned(Y), the release reason, motive 5, motive 3's candidacy) is tested before the draw it gates, from ids and years only; a draw that no longer happens leaves no trace, since every draw is keyed (FA-01 19).
- Integer only: f_defy ≤ 1000 + 1000 × 3 = 4000, inside the chain's factor range; `min(3, refusals)` on int64.
- Order: bonds ascending by vassal as now; the new T2 and Q4 order of 1.3 is fixed. `open_war_events` is built from `wars_` (declaration order) and returned ascending. The bond fields are plain ints in the existing `std::map` node; no reference is held across `rebuild()` (lint `history-member-held-reference`).
- `war_open(abandoned_war)` is read live; abandoned_war is always a war id written by conflict, so the read never throws.
- Report: 4.1's ranking uses (s, length, id), all integers, with `stable_sort`; P is a vector of ids, ascending; notes and lines are text built from stored rows. Part of the cross-platform contract.
- MSVC `/W4`: every `size_t` to `int64` conversion explicit, as FA-01 19.

### 2.3 Conflict (audit A1, A2, A5)

- **A5** New const read `open_war_events(c) → std::vector<std::int64_t>`: the `war_declared` ids of the open wars counted by `open_wars_of(c)` (c a principal, or c with an open joined record), ascending. Motive 1 cites its back() (1.2). `f_busy` is unchanged.
- **A1** In `end_war`'s Q4 budget (FA-01 3.3, 5.3), the freed rebel's extra 1 is asked only when the bond is still open: `vassals_->overlord(rebel) == overlord`.
- **A2** Absorption's "V is not the only alive civilization of its race" (FA-01 6.4) counts only civilizations c with `ctx.visible(c)`.

## 3. Data and catalogue

### 3.1 `history.vassalage` (appended fields, in this order; changed values)

| Field | Type | Shipped | Default | Rule |
| --- | --- | --- | --- | --- |
| `rebel_defiant_permille` | int(0, 1000) | 700 | 0 | 1.2 f_defy |
| `call_resent_years` | int(0, 1000) | 100 | 0 | 1.4 (0 off) |
| `release_reason_years` | int(0, 1000) | 100 | 0 | 1.3 |

The three fields are optional: an absent field loads with its default (as built, lead ruling L-A4).

Changed shipped values (data only; calibrated, `docs/reviews/fa-01a-calibration.md`): `abandoned_years` 150 → **100**; `rebel_abandoned_permille` 3000 → **4000** (the validator's cap); `tribute_years` 50 → **100**; `tribute_permille` 20 → **40**; `release_permille` 2 → **5** (the reason halves the eligible bonds). Both fixture roots (`geo`, `geo-small`) copy the file (L-V13). The `zero`, `vassalage-small` and `vassalage-forced` fixture tunings gain the three fields (0 in `zero`; `vassalage-small` and `vassalage-forced` 1000, 200, 300; T-10). No new data check.

### 3.2 Catalogue (no kind, role or value added)

| Kind | Value | Range before | After |
| --- | --- | --- | --- |
| 124 `vassal_refused` | `motive` | 0–4 | 0–5 (5 still bitter at its submission) |
| 125 `vassal_rebelled` | `motive` | 0–6 | 0–7 (7 long defiant) |

`schema.md` section 6: the two code lists, and a version line note "0.35.0 (FA-01a): codes 124 motive 5, 125 motive 7; no DDL, schema 16".

### 3.3 Templates (data, `history.report`; salience unchanged)

| Kind | Before | After |
| --- | --- | --- |
| 40 | `{from} gave up {settlement:all} in {@region} to {to}.` | `{@causes:vassal_refused=For refusing the summons,vassal_submitted=In bowing\|\|, }{from} gave up {settlement:all} in {@region} to {to}.` |
| 122 | `{payer} {telling?paid tribute to\|sent its due to\|rendered tribute to} {payee}{forfeit? as a forfeit for its refusal\|}; {people} {people?was\|were} carried off.` | `{payer} {telling?paid tribute to\|sent its due to\|rendered tribute to} {payee} in {people} {people?soul\|souls}{forfeit?, a forfeit for its refusal\|}.` |
| 124 | five words, `...\|Grown cold toward its overlord}` | six words: append `\|Still bitter at its submission` |
| 125 | seven words, `...\|Abandoned in its hour of need}` | eight words: append `\|Long defiant of its overlord's summons` |
| 126 | `... {overlord}{how?\|\|\| when it bowed to another\|\|\| as its realm grew too great}.` | `... {overlord}{how?\|\|\| when it bowed to another\|\|\| as its realm grew too great}{@causes:vassal_joined_war=in reward for its service,war_declared=which had wars enough of its own\|, \|}.` |

Only a 126 with `how` 5 cites a 123 or a `war_declared` (FA-01 15.2 V9 and 5.1 here), so the clause shows on releases only. Kind 34 `tribute` keeps "carried off" (war tribute).

Examples from the critic's worlds:
- 40, s12 e1377. Before: `The House of Rethglo gave up Sneegrurk Hole in the Drowsing Rises to the Warrens of Geeb-Kreek.` After: `For refusing the summons, the House of Rethglo gave up Sneegrurk Hole in the Drowsing Rises to the Warrens of Geeb-Kreek.`
- 122 forfeit, s12 e1376. Before: `The House of Rethglo paid tribute to the Warrens of Geeb-Kreek as a forfeit for its refusal; 167 were carried off.` After: `The House of Rethglo paid tribute to the Warrens of Geeb-Kreek in 167 souls, a forfeit for its refusal.`
- 122, telling 1. Before: `X sent its due to Y; 127 were carried off.` After: `X sent its due to Y in 127 souls.`
- 126 `how` 5, s2 e774 (illustrative reason). Before: `The Krok Horde was released from its oath by the Snoskrag Mob.` After: `The Krok Horde was released from its oath by the Snoskrag Mob, which had wars enough of its own.` or `..., in reward for its service.`

## 4. Report v16 (amends FA-01 16.1, P3-07)

Header `# worldgen history v16` at both levels; the growth rule holds.

### 4.1 Vassal stories in the summary (F2)

**Floor.** After the floor gains the units of the major calamities (P5-06 25.2 rule 1) and before the per-age fill, it gains the **pinned vassal events** P, each with its unit (P3-07 24.3, as the deep's events, P5-08 12.1):

1. Each `vassal` row b (key order) has its **story** S(b): its opening 121; every 125 of the pair (rebel = b.a, overlord = b.b) with since ≤ year ≤ (until or E); its closing event when that is a 127, or a 126 with `how` 0, 1, 2 or 5. Ascending id. For a row closed by a side's ending (its `until_event` a `civ_conquered` or another ending), the closing event is the pair's 126 that cites that ending, as `vassal_bond_end` reads it, so a 126 `how` 2 enters S(b) (as built, readings R-3 and T-4, L-A5).
2. Rank of b: s(b) = 3 when S(b) holds a 125 or a 127; else 2 when it holds a 126 (`how` 2 or 5); else 1 when b is open at E; else 0. Order by s descending, then length ((until or E) − since) descending, then the 121's id ascending.
3. Walk the bonds in that order: when |P| + |S(b)| ≤ `SUMMARY_VASSAL_PINNED` (6, `digest.hpp`), P gains S(b); else b is skipped and the walk goes on.

The budget B is unchanged; the floor counts toward it (P5-02 12.9), so pinning raises the threshold for the rest and the event count stays within B.

**Units.** A `peace` or `war_won` brings the 121 that cites it (the submission replaced the war's cost, FA-01 3.1), as it brings its cessions and tributes. A 121 brings the kind 40 that cites it (its footholds). Units are not chained further (reading R-4). A truce brings no 121. **A war's frame** (P3-07 24.2) brings the same: after the ending's cessions and tributes, each 121 citing the ending and the kind 40 citing that 121 (as built, reading T-3 and integration finding P2-3: an ending that enters the floor through its war's frame is skipped by the age walk, so the frame must carry its submission). A pinned 125 whose rebellion war (the declaration citing the claim that cites the 125, FA-01 14.2) has ended at E also brings that war's ending (its row's `until_event`, whatever its kind: `peace`, `war_won`, `truce` or the conquest that ended it, as L-V12 reads the outcome) with the ending's own unit; these are unit members and do not count against `SUMMARY_VASSAL_PINNED`, and a rebellion whose war is open at E brings nothing more (lead ruling L-A6). The ruling names `peace`, `war_won` and the conquest; a truce is brought too, since L-V12 counts it as an ending (as built). A 125 that enters by the age walk or the threshold is unchanged. Units only; no stat changes.

**Milestones.** `own(civ, e)` (P3-07 24.5, P5-04a 12.2) also holds for: 121 with civ as `vassal` or `overlord`; 125 as `rebel`; 126 as `vassal`; 127 as `overlord`. This feeds the realm's milestone count, its top three (summary) and the full milestone fill.

Expected effect (critic's s19, s12, s5): each world with a bond shows its longest rebellion story or, without one, its longest bond's submission; s19's 1,744-year bond and its rebellion e1535 and freedom e1603 are in its summary.

### 4.2 Notes (`history_note`; both levels, report and browser)

| Event | When | Note text |
| --- | --- | --- |
| 121 (F8) | `how` 1; c = its cause of kind 20 or 39, smallest id | kind 20: `The claim of <claimant> to <region>, laid in <year>, was not contested.`; kind 39: `The claim of <claimant> to <settlements> in <region>, laid in <year>, was not contested.` `laid the same year` when c's year equals the 121's |
| 125 (F1) | `motive` 6; w = its cause of kind `war_declared` | `No help had come from <overlord> when <attacker of w> made war on <rebel> in <year of w>.` |
| `peace`, `war_won` (F5) | its war's declaration d cites a claim that cites a 125 of (V, O); the ending's `winner` is O; the `vassal` row (V, O) is in force after the ending's year | `The rebellion was crushed; <V> remained a vassal of <O>.` |

Names as `flare_note` writes them (mid-sentence form; region by `region_name_at_event(region, note event)`; settlements as `append_settlements`). As built (readings T-5, T-6, R-5): the threat note's year is the claim's own year, its region named at the 121; "in force after the ending's year" means a row of the pair with since ≤ that year and open or until > it; the crushed note finds the ending's war through the `war` row whose `until_event` is the ending and whose `since_event` is a `war_declared` (`HistoryView::relation_rows()`). Example, s6 e1107: `Fearing war, the Kingdom of Deshus under Bild II bowed to the Warband of Shu'thoz ... and became its vassal. (The claim of the Warband of Shu'thoz to the Fallen Wood, laid in 5824, was not contested.)` Example, s13 e470 (the peace that ended rebellion e464): its sentence, then `(The rebellion was crushed; the Thon Throne remained a vassal of the Gagg Horde.)`

### 4.3 `[vassalage]` bond lines (F5)

`[; rebelled e<id>[, e<id>…]]` becomes `[; rebelled e<id>[ (lost)][, e<id>[ (lost)]…]]`: ` (lost)` after each rebellion counted lost by L-V12. Before (s13): `rebelled e464, e652; truce e673`. After: `rebelled e464 (lost), e652; truce e673`.

### 4.4 `vassals:` (F7; revises L-V4 and L-V11)

At both levels the end list names each vassal as a tagged segment (`tagged_ref(3, id, name)`, P5-07 kind 6), as `allies:` does (P5-04a 12.3). Printed only for a realm that had vassals (V-R15 stands). Before (s19): `  vassals: 2; at the end: c7, c13`. After: `  vassals: 2; at the end: c7 Clan Mairk, c13 The Warrens of Dreenk`. The browser's `civilization_block` uses the same lines.

### 4.5 `[stats]` (full; appended after `blights_by_strength`, in this order)

`rebellion_motives` (`<m0>/<m1>/…/<m7>`: count of 125 by motive), `refusal_motives` (`<r0>/…/<r5>`: count of 124 by motive), `vassal_summary_pinned` (|P| of 4.1, in events). None at summary. As built (R-6, T-11): the three print at full always, every code of the 0.35.0 ranges, all zeros when the catalogue lacks the kinds.

### 4.6 Length

The summary's event count stays within B. Bound for this stage: default summary median at most **720** lines on each sample (FA-01: 684.5 and 692).

## 5. Reader checks (amend FA-01 15.2; both readers, same first error)

| # | Check | Reason text |
| --- | --- | --- |
| V9 (amended) | `how` 5 cites the bond's 121 and exactly one other event: a 123 of the pair (vassal V, overlord O) or a `war_declared` with O as `attacker` or `defender` | `vassal_freed how 5 and its cause disagree` (V9's form) |
| V14 (new) | a 125 with `motive` 3 cites a `disposition_turned` (58); with `motive` 6 cites a `war_declared` w with the rebel as `defender` and the overlord not a principal, and no 128 naming the overlord as `overlord` and the rebel as `vassal` has an id between w and the 125; with `motive` 7 cites a 124 of the pair with `counted` 1 | `vassal_rebelled motive <m> and its cause disagree` |

V14 runs after V13, in event id order. The new code ranges are checked by the generic value check (P5-03 16.4). As built, V14 for motive 3 accepts any `disposition_turned` among the causes; it does not test the races or the direction of the turn (audit A1, deferred, 9).

## 6. Invariants (every seed; property tests and `check-world`)

FA-01 18 holds as amended, plus:

1. No 125 in a year in which a 128 of the pair is written at or before it in the same step, nor while the overlord has an open joined record in an open war with the vassal as principal (R2b, replayed).
2. Every 125 with `motive` 6: its war w is open at the 125's year or year(w) ≥ year − `abandoned_years`; no 128 of the pair between w and it (also V14).
3. Every 126 `how` 5 has its reason by 1.3's order, replayed (service within `release_reason_years`, else an open principal war of O).
4. No 122 of a pair in the year of a 126 `how` 5 of that pair after it (release before tribute).
5. Motives of 124 and 125 replay 1.2 and 1.4 exactly. On rows (as built, readings T-1, T-2, T-8, L-A5): "a 128 at or before it in the same step" is a 128 of the pair with a smaller id in the 125's year; "an open joined record" is the war row opened by such a 128, in force at the 125, with its war's principal row also in force; "w open" means w's principal war row is in force at the 125; motive 1's war is the largest of the wars O fights at the 125 by the war rows in force (principal rows, and the war cited by the 68, 123 or 128 that opened O's joined row). The full replay is the reference's `check-world --replay`.
6. Every event of P (4.1) is in the summary set; |P| ≤ 6; a world with a `vassal` row has |P| ≥ 1.
7. I0: with the `zero` tuning (new fields 0) the history equals the build without vassalage, as FA-01 18.14.

## 7. Tests

### 7.1 Shards

New files with their own `SHARD` lines (not added to `-vassalage`, which is the longest entry on `linux-gcc-debug`): `worldgen-tests-vassalage-fa01a` (`history_vassalage_fa01a_test.cpp`: data, templates, notes, reader, report) and the property file `history_vassalage_fa01a_property_test.cpp`, split in two entries for the Windows debug timeout (as built: `worldgen-tests-vassalage-fa01a-property` and `-vassalage-fa01a-property-b`; the single entry took 903 s on `linux-gcc-debug`, validation F6); slow cases in `-slow-vassalage`. Adapter `worldgen/tests/history/fa_01a_api.hpp`. No scene seam (L-V6): rules are tested on generated worlds and by the reference's replay.

### 7.2 Required tests

1. **Data**: the three fields (bounds, absence, defaults), the changed shipped values.
2. **Templates**: each changed template rendered on events appended by SQL to a generated 0.35.0 world (the integration's `render` method): 40 with a 124, a 121 and a `peace` cause; 122 with `people` 1 and 2 and `forfeit` 0 and 1; 124 motive 5; 125 motive 7; 126 `how` 5 with each reason and `how` 0 (no clause).
3. **Notes**: the three notes of 4.2 with exact text, including `laid the same year` and a kind 39 claim; no crushed note for a rebellion won, a truce, or a non-independence war.
4. **Report v16** on fixture **H25** (`worldgen/tests/data/history-report/h25-v16.toml`, from `fa_01a_h25_fixture.py`, built from H24): a release of each reason, a lost and a won rebellion, motives 3, 6 and 7, a refusal motive 5, a threat submission, a defiant town, more than 6 pinned candidates (the walk skips a bond that does not fit), the milestones, `vassals:` names, the new stats; both levels. H24 at v16 is a new fixture `h24-v16` beside `h24-v15` (as built, reading T-13, lead ruling L-A3): three of H24's events do not pass the 0.35.0 readers (a release citing only its bond, V9; a motive 3 rebellion with no hatred, V14; a cold refusal 90 years into a bond, which is motive 5), so `h24-v16` fixes them; `h24-v15` stays for the 0.34.0 references only. H25 is built on H24's base (H23 and its builder) with an era of its own among c2, c3, c5 and c9 from 6000 (T-14).
5. **Reader**: V9 `how` 5 and V14 (each motive) on corrupt fixtures, exact messages, both readers the same first error.
6. **Property** (seeds 0–9 at 512 with `vassalage-small` and with the shipped tuning; slow: seeds 0–19 at 1024 shipped): invariants 6.1 to 6.7 and FA-01 18.
7. **Resume**: the P3-04 16.3 resume rebuilds refusals, last_refusal and last_service (a world resumed from chronology equals the generated one).

### 7.3 Reference and goldens

`fa_01_vassalage_reference.py` gains the 0.35.0 rules (flag set by `use_035()`; `check-world --replay` covers 1.1 to 1.7 and 6.1 to 6.6). `p3_report_reference.py` v16 (4.1 to 4.5), `p4_browser_reference.py` (notes and `vassals:` segments), `p3_data_reference.py` (0.35.0 fields; default version 0.35.0), `p3_conflict_reference.py` gains `--version 0.35.0`. Re-recorded by their references, never from C++ output: `fa-01-vassalage.txt`, `p3-01-data.txt`, `p3-04` to `p3-07`, `p4-01`, `p4-04`, `p4-05`, `p5-*` goldens, H24 and H25, the world hashes (`p0`, `p1`, `p3-worlds.txt`). Must not move: `core_vectors.txt`, `p3-02-names.txt`, `p3-03-chronology.txt`; `p1-0*` move only where they carry `game/data`'s content hash (as at FA-01).

### 7.4 Reference fixes (validation F4 to F6)

- `fa_01_vassalage_reference.py check-world` invariant 7: the defiance counter resets after each cession (as FA-01 4.2), so a kind 40 cites the counted refusal that brings the count since the last reset to `defiance_max` (as built: the reset at a lost rebellion counts too, and a cession is correct at any multiple of `defiance_max`; 1.7, T-9, L-A2). Only refusals naming the pair (V, O) are counted.
- Invariant 8: the `freed` list holds only 126 with `how` 0 or 1.
- `units` self-checks: `p5_04_alliances_reference.py` reads `spoils_grant_permille` from the shipped data (350), not P5-04's 450; `p5_08_pantheon_reference.py` and `p5_11_artifacts_reference.py` read the data through `p3_data_reference` at the current version.

## 8. Targets and calibration

### 8.1 Targets (1024 defaults; A = seeds 0–99, B = 100–199)

Held from FA-01 (validation's measures and definitions). "Measured" is the 0.35.0 sweep of `docs/reviews/fa-01a-vassalage-followups-validation.md` (A, B; pooled where the bound is pooled):

| Target | FA-01 (A, B) | Bound | Measured (A, B) |
| --- | --- | --- | --- |
| Wars, median | 25, 24.5 | 22 to 28 each | 25.5, 26 |
| Standing settlements, median | 83, 83 | at least 81 | 84, 84.5 |
| Worlds with a bond at E | 52, 52 | 25% to 70% each | 53, 54 |
| Worlds with a rebellion | 40, 39 | 20% to 60% each | 40, 37 |
| Vassal calls joined | 49.8% pooled | at least 45% pooled (L-V7) | 54.7%, 48.8% (51.9% pooled) |
| Largest bloc, max | 600, 605 | at most 620 (L-V9, soft); `bloc_over_800_years` 0 in every world (hard) | 567, **640**; `bloc_over_800_years` 0 |
| T16 | 1.32 pooled | at most 2 pooled | 2.81, 1.10 (1.99 pooled) |
| Betrayals of ended alliances | 19.0% pooled | at most 20% (L-V8) | 19.3%, 17.9% (18.6% pooled) |
| VS1, VS2, VS3 | 70/68; 61.9; 20.6% | as FA-01 17.1 (re-measured first: validation F3) | 70/68; 60.9/66.4; 24.4% pooled |
| Summary lines, median | 684.5, 692 | at most 720 each | 683, 694 |

New:

| Target | Definition | Bound | Measured (A, B) |
| --- | --- | --- | --- |
| F1-0 | a 125 `motive` 6 with a 128 of the pair in its year or between its war and it | 0 (hard) | 0, 0 |
| F1-1 | `abandoned_rebellion` (125 `motive` 6) | 2% to 20% of worlds | 8%, 9% |
| F2-0 | worlds with a bond whose summary holds no 121, 125, 126 or 127 | 0 (hard) | 0, 0 |
| F3-0 | releases without a reason cause | 0 (hard, V9) | 0, 0 |
| F3-1 | `vassal_released` | 3% pooled (lead, as built) | 4, 2 (3.0% pooled) |
| F3-2 | motive 3 of all 125 | at most 35% pooled (FA-01 sample: 50%) | 4.6%, 9.1% (6.9% pooled) |
| F4-1 | refusal motive 4 of all 124 | at most 75% pooled (critic: 11 of 12) | 50.6%, 74.1% (62.7% pooled) |
| F4-2 | worlds with a 125 `motive` 7 | reported; at least 1 in 200 | 10, 8 |
| F6-1 | 122 with `forfeit` 0 per world, max | at most 40 (critic: 69); reported | 38, **85** |
| F6-2 | the longest gap from a bond's 121 to its first 122 | reported | 691, 581 |

Lead's rulings on the measured values:
- **F3-1** is restated as 3% of worlds pooled over A and B (was 3% to 30% on each sample); measured 3.0% (6 of 200), at the bound. A higher `release_permille` (8) lifted it but pushed the largest bloc to 614 on seeds 0 to 49.
- **Largest bloc**: 640 on B is accepted for this stage (the bound of 620 is soft; the hard bound, `bloc_over_800_years` 0, holds in every world). The calibration found 640 with the old values too. Carried to the FA-05 census.
- **F6-1** is reported, not failed: 85 on B (84 with the old values; the tribute fields are outside this stage's tuned values). The world critic judged tribute acceptable as is, without grouping (critic F3).

### 8.2 Calibration (data only; separate Sonnet agent)

Order: `release_permille` (F3-1), `abandoned_years` in 30 to 100 and `rebel_abandoned_permille` (F1-1, rebellion worlds), `rebel_defiant_permille` (rebellion worlds, F4-2). After each step every held target of 8.1 is checked; a step that breaks one is undone. **At most 4 sweeps** on seeds 0–49, then A and B once. A miss is reported, not looped on.

As built: three sweeps, counted from r1's interim values (3.1 counts from the values shipped at 0.34.0); `release_permille` 3 → 5, `abandoned_years` 50 → 100, `rebel_abandoned_permille` 3000 → 4000, `rebel_defiant_permille` 300 → 700 (`docs/reviews/fa-01a-calibration.md`).

## 9. Deferred

| Item | Why | To |
| --- | --- | --- |
| Vassals freed by an overlord's fall (L-V10) | Paul, 2026-12-02 | FA-05 census |
| A quiet event for a protection call not answered (critic F1 option) | 1.1 bounds the grievance and V14 checks it from the log; a new kind is not needed | none |
| "Grown cold" tied to a recorded event and printed grievance (F4 (a) in full) | needs a cause search in relations; motive 5 covers the young-bond case | FA-05 |
| Submission openers ("After its defeat" 19 of 23, F9) | the renderer has no nested choice; taste only | FA-05 critic |
| Bonds through marriage, plague or gift; threat path in early ages (F9) | new paths; VS3 already near its floor on B | FA-05 census |
| A former overlord now a fellow vassal (F10) | a note with no rule; rare | FA-05 |
| A release reason "a new ruler" | needs the reign's start event in `FigureView` | FA-05 |
| Audit A6 (test seam for conflict) | L-V6 retired the scenes; the replay covers the rules | FA-05 |
| Audit A7 (`vassals()` span) | the lint rule covers the use; changing `VassalView`'s return type touches conflict and alliances | FA-05 |
| Integration "Left": H21 to H23 scripts of their own | reference housekeeping with no effect on output | FA-05 |
| Audit A1 (FA-01a): V14 motive 3 accepts any `disposition_turned`, not checking its races or direction | no effect on output; a check to tighten | FA-05 |
| Validation F1: `check-world --replay` ignores `--monster-pressure` (the reference's replay parameters) | test reference only; replay passes on default, 512 and turbulent worlds | FA-05 |
| Critic F1: "Long chafing" (motive 0) is boilerplate; make it depend on the bond's age or tribute paid, or give it a cause | wording and a rule; motives 1, 3 and 5 did not fire in 20 worlds | FA-05 |
| Critic F2: the crushed note only after `peace` or `war_won`; extend to `search_abandoned`, `truce`, `settlements_ceded` or any ending that leaves the bond in force | report text | FA-05 |
| Critic F3: tribute acceptable as is; print `tribute 1 time`, not `1 times` | report text | FA-05 |
| Critic F4: refusal motives narrow; a grievance clause for "Grown cold" when a hatred or a recent war is on file | needs a cause search (as F4 (a) above) | FA-05 |
| Critic F5: an absorption after a long bond does not say why then | wording and a cause | FA-05 |
| Critic F6: releases few, the "own wars" reason never seen | fine as is; watch in the census | FA-05 |
| Critic F7: small things (a vassal that won alone counted abandoned; an "hour of need" 49 years on, consider `abandoned_years` toward 40; a world whose oath never breaks) | taste and calibration | FA-05 |

## 10. Amendments and readings

| Spec | Section | What |
| --- | --- | --- |
| FA-01 | 1 | every factor in [0, 5000] (audit A4: f_hate reaches 5000); the 10^6 bound holds (10^6 × 5000 < 2^63) |
| FA-01 | 2.1 | run order of 1.3 |
| FA-01 | 4.2, 4.3, 5.1, 6.3, 6.4 | 1.1 to 1.4, 2.3 |
| FA-01 | 13.2, 14.1, 14.2 | 3.1 to 3.3 |
| FA-01 | 15.2 | V9 amended, V14 |
| FA-01 | 16.1 | 4.1 to 4.5 |
| FA-01 | 19 (audit A3) | "the draw of 133 is the same; the conditions are read when the ending is written" replaces "never what" |
| P3-07 | 24.3, 24.5 | 4.1's floor, units and own roles |
| `schema.md` | 6 | 3.2 |

Readings for `proposals.md` ("Factions: FA-01a vassalage follow-ups"):
- **R-a1** An abandonment lasts while the skipped war is open or for `abandoned_years` after the call, and any later defence of the vassal ends it.
- **R-a2** A vassal does not rebel while its overlord fights for it.
- **R-a3** "Old hatred" needs a recorded turn into hatred between the peoples; without one the motive is another.
- **R-a4** A release needs a reason in the world (recent service, or wars of the overlord's own) and runs before tribute.
- **R-a5** Tribute is due every 100 years at 40 per mille (the same people per century as FA-01).
- **R-a6** Counted refusals are remembered for the bond and raise the chance of rebellion (motive 7); a cold refusal in the first century of a bond is "still bitter".
- **R-a7** At most six vassal events are pinned to the summary floor, by bond rank; vassal events are their realms' own milestones.
- **R-a8** `vassals:` lists names, as `allies:` does (revises L-V4, L-V11).

## 11. Questions for Paul

None. Interim choices, open to the lead: the release reasons (1.3), the tribute period (1.6), motive 7 (1.2), the pinned count 6 (4.1).

## Revision notes

- r2 (2026-12-03), as built: 3.1's calibrated values (`release_permille` 5, `abandoned_years` 100, `rebel_abandoned_permille` 4000, `rebel_defiant_permille` 700; audit A2) and the optional fields (L-A4); the bond field `last_defended` and its rule (R-2, L-A1); the defiance count's resets (T-9, L-A2); `h24-v16` beside `h24-v15` (T-13, L-A3); the readings of 4.1, 1.3 and 6.5 (L-A5, with R-1, R-3 to R-6, T-1 to T-14); a truce counted as an ending under L-A6; a war's frame brings its submission (P2-3); the split property entry (7.1); the measured targets and the lead's rulings on F3-1, the largest bloc and F6-1 (8.1); audit A1, validation F1 and the critic's F1 to F7 deferred to FA-05 (9).
- r1a (2026-12-03): lead ruling L-A6 (4.1 units).
- r1 (2026-12-02): first text, from the FA-01 critic's F1 to F10, the audit's A1 to A7, the validation's F1 to F8 and the integration notes; FA-01 r2 and the code at 0.34.0.
