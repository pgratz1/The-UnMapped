# P6-09e matter, sides and choice: lead rulings

## On the spec (2026-12-27)

- **L-E1. Spec r2 is approved for build.** Paul decided Q-P6-09b-7 to 11 and Q-P6-09e-1 to 8 on 2026-12-27, all as recommended, with three additions that r2 carries: a ruler may speak for a realm and its side opens after service to that realm; rumours heard in an inn or pub point the player the right way (`matter_rumour`); the evil version of a matter may aim to unleash it, given by an evil god's cult or by goblins (sub-rule DARK, want and outcome `unleash`).
- **L-E2. The dark side counts as a second side** for the two-sides preference and its target. Paul named it as a giver of the matter's evil version, so it is a side the player can join.
- **L-E3. DARK step 4 stands:** the cult of an evil god within `dark_reach_cells` of the heart is a dark side without a stored grievance. A cult of such a god needs no wrong done to it to want a horror loosed. Calibration reports how often step 4 alone makes the second side, and those worlds by seed; if it is the only second side in more than a fifth of two-sided worlds, the lead is told before pins.
- **L-E4. Facts not found stored (spec 28)** are confirmed by the engineer against the code before the rule that uses each is built, and reported with the reading taken: the master of an order at E, the giver types of `quest_hook`, the unit of `land_mark.radius`, the roles of `ally_refused` and `ally_withdrew`, the `monster.status` code for asleep, `god.camp` and `race.camp` 2 as "evil".
- **L-E5. Numbers.** Generator 0.63.0, schema 38, world report v23. P6-08e and P6-09c move to 0.64.0 and 0.65.0 and schema 39 or later; their specs are brought in step when their builds start.

## On the test writer's part 1 (2026-12-28)

Source: `docs/reviews/p6-09e-tests-notes.md` (reference, 100 grids, census of 200 stored worlds at the starting values).

- **L-E6. The fallback side's ending (F-1, T-14, T-22):** the reference's reading stands. A side of rule 10 stores as its `ending` the kind's first extra ending and is exempt from GM9's clause that a side's ending names that side. The as-built spec states it in 10.2 and 16.
- **L-E7. Stance 8 toward a sworn settlement that is no actor (F-2, T-12):** `toward` is the heart entity.
- **L-E8. `sides_margin` 0 (F-6, T-4):** the formula stands, S(p) ≥ S(p₀) − `sides_margin`, so at margin 0 a two-sided candidate of equal score passes a one-sided leader. Margin 0 is not a switch back to the 0.62.0 choice; the spec's text is corrected at the as-built revision and the identity statement does not rely on it.
- **L-E9. A lead that is "ally of" the lead it opposes (F-8, seed 21):** stored as the record has it. The dossier and the viewer print such a stance with the words `, opposed in this matter` after it. Print only.
- **L-E10. Sleeping monsters (F-5, T-29):** a living monster asleep counts as contained, so a dark side wants `unleash` there; the stored code stays 12, and for kind `scourge` the dossier and viewer print the want and outcome as `wake` ("would wake it"), for the other kinds `unleash`. The engineer confirms that asleep is `monster.status` 2 before building the rule. The critic judges whether `unleash` in some matter of about half of all worlds reads as too common.
- **L-E11. Readings T-6 (an alternative that gives no usable lead is passed over), T-9 (the holder) and T-17 (a border rumour settlement equal to the seat is not stored twice and no next-nearest is taken) are accepted.** F-3 and F-4 are noted for the as-built spec.
- **L-E12. Calibration's first task** is the kind shares: at the starting values `old_enmity` is the great matter in 74% of 200 worlds and 173 worlds change kind against 0.62.0. No kind above 30% holds (GM3); the two new kinds' bases and thresholds (wars counted, the share of settlements lost) are the first knobs. Then MS5, MS8, MS10, MS11. The poorest world at the starting values is seed 81.

## After the test writer's part 2 (2026-12-27)

The reference and the engine agree on 28 of 50 worlds; every difference is one of the points below (tests notes 10 to 12).

- **L-E13 (P-1, spec 10.2).** A recover or possess ending whose item has no holder names the opposing side as its loser, as the reference does. An ending with no loser gives the player nothing to weigh. The engine changes.
- **L-E14 (P-2, spec 8).** A figure who is a voice and is already an actor in another role takes stance 9 on the side it speaks for, as the reference does (the test writer's recommendation). The engineer's reading I-5 is withdrawn in that part: one figure still voices one side only. The engine changes.
- **L-E15 (P-3, spec 12.2 reason 6).** "Its location's site or settlement is a place of the matter" is read as written: the item's site equals a place's site, else its settlement equals the settlement of any such place row, whatever the place's form (reading T-18). The engineer's I-11 is withdrawn. The engine changes.
- **L-E16 (P-4, spec 14.2).** The loader's own form of the message stands (`check 'matter_endings' failed for 'derive.matter': endings_max below sides_max`); the as-built spec takes that text.
- **L-E17 (D-1, D-2).** Both are engine defects and are fixed: `matter_want_word(0)` is `none`; GM3 checks only that a want code is in range, so that a want 12 off the dark side is GM10's error (`matter_side: m1 breaks the dark side`).
- **L-E18.** The fix outside the spec's list that the engineer made (reader checks GM5 and GM6 named `kind >= 12` and would have caught K14 and K15) and the copy of the four `matters/` files to the test data roots stand.

## After integration (2026-12-27)

- **L-E19.** Integration's two hand-made golden steps follow the precedent of P6-09b's integration and stand: the five `details` lines of `p4-05-browser.txt` keep their earlier values (the C++ output matches them; the older reference moves them with these inputs), and the empty-world size (112 pages) is taken from the built CLI. Both go on the P6-10 list with the four older references whose `golden --check` cannot confirm (roads, floor, prizes, hooks).

## After calibration (2026-12-27)

Report: `docs/reviews/p6-09e-calibration.md`.

- **L-E20. The calibrated bases stand** (thirteen `base` values under `game/data/matters/`; no value of `derive/matter.toml` changed, `sides_margin` stays 400). No kind is the great matter in more than 24% of worlds, ten kinds reach 4 worlds of 200, every world is two-sided and none is one-sided.
- **L-E21. MS8 is an accepted miss** (keys with reason 8 "near": 20% against a bound of 15%). Tuning reaches it only with twelve keys a matter; the rule of 12.2 stands in the way. Not forced; the as-built spec states the figure, and the P6-10 list takes "a reason for more keys" with the names work.
- **L-E22. MS3 and MS4 are met narrowly** (91% and 53%; 86% and 48% on seeds 200 to 299). Accepted as measured; validation reports both sets, and the as-built spec restates the bounds as measured if the holdout stays under them. The matters without voices are the kinds with no realm in them, which the world critic judges.
- **L-E23. The fallback side occurs in no world of 300.** It stays proved by fixtures only and joins the list of paths no default world reaches (P6-10).
- **L-E24. `unleash`** is an ending of the great matter in 21 worlds of 200 and of some matter in 103. No change before the world critic has judged it (L-E10).
- **L-E25. Witness seeds** for the tests are the calibration's (report section on witnesses); `hoard_regalia` and `blighted_land` have two each.

## After the audit and the world critic (2026-12-27)

Audit: `docs/reviews/p6-09e-matter-sides-audit.md`, PASS, no defect. Critic: `docs/reviews/p6-09e-world-critic.md`, ACCEPT WITH FINDINGS (F1 to F10).

- **L-E26. A second round in this stage, before validation.** The critic's F1 is not a matter of taste: a realm placed on the side that works its own loss, victims on their tormentor's side and a freed vassal on its old overlord's side are wrong against the stored history (some matter of 28 worlds, the great matter of 9). A fix moves world bytes, and a fix after the merge costs a second full gate, so it is made now. Paul's standing word on a critic's findings (P6-09d: fix them in the stage) and his direction on quests apply. The spec writer writes r3 with rules for the items below; the reference and the engine follow; calibration is checked again; the critic re-reads the worlds it named.
  - **In round 2:** F1 (where an uncommitted actor is placed: never on a side whose favoured ending names it the loser; a victim of a side's lead or threat is not that side's ally; a vassal that broke free is not its old overlord's ally); F10 (the realm that cast a relic out favours its destruction, not its recovery); F2 in two parts (allied leads with the same want and object make one side, not two; an ending nobody favours gets its natural advocate where one is stored: a realm that refused a call to war for `reconcile`, the caster-out or a hunter for `destroy`); F6 (a first side without a voice takes the ruler of the realm that hosts or shelters it as its voice); F5 (a last refuge gathers the wars and the peace with its foe, so that it stores more than three to six events); and the dossier's own wording faults (a realm that "wants to keep" itself, "restore Human", "sealed" printed on a `keep` of a region, "held by" twice, "At large" beside a want `wake`).
  - **Not in round 2, for P6-10 or quest generation:** F3 (the prize of an old enmity), F4 (see L-E27), F7 (rumours that lead, not only locate), F8 (key reasons beyond ownership; items by name), F9 (an opener that is itself the choice), titles.
- **L-E27. F4, a question for Paul.** The twelve worlds without a lesser matter are the same twelve as at 0.62.0, and three of the dullest (133, 122, 160) hold a realm split by a disputed succession that no kind covers. A new kind "a realm divided" is a design change (a fourteenth kind): put to Paul as Q-P6-09e-9 with the recommendation to add it in P6-10.
- **L-E28. The audit's advisories** go to the P6-10 list. Validation takes its suggestion for hash cases (seeds 123, 38, 21 reach the ladder and the dark side); A7 is settled by CI on MSVC.
- **L-E29.** The count of worlds that are two-sided through the dark side alone is 4 by `matter_side.rule` (70, 92, 119, 187); the calibration report says 5. Validation states the figure after round 2.

## Spec r3 (2026-12-27)

- **L-E30. Spec r3 is approved for the build of round 2.** Schema 38 as built does not change: no column, table, code, tuning field or `meta` key. On the spec writer's points:
  1. The wars a last refuge gathers stay out of the score; the calibrated bases stand.
  2. A barred ally becomes uncommitted and is not sent to the opposing side.
  3. A hunter no longer joins a `recover` side.
  4. Advocates get no voice, court or rumour row in this stage; whether an advocate can be spoken to is on the P6-10 list with F7.
  5. No stored co-lead mark; `MatterSide::co_leads` is recomputed at load.
  6. The bounds of MS17 to MS22 are starting values; calibration reports the measured figures and the lead restates a bound if needed.
  7. The engineer confirms the readings R3-1 to R3-9 against the code and stored worlds before building on them (which event holds seed 70's 1,830 dead; the role `faction` of event 130) and reports each.

## Round 2 as first built (2026-12-27)

Engine: impl notes "Round 2" (771ccfef). Reference: tests notes Part 4 (352d8674). Both measured the same misses on 200 worlds.

- **L-E31 (F-12, I-22; spec 10.3).** A candidate advocate that is not an actor qualifies with want 0 or with the ending's own want. Both sides read it so; the as-built spec takes the text.
- **L-E32 (F-13, R3-1; spec 9.5.1).** The wronged set V+ also holds (a) the `defender` of a `war_declared` and the target of a claim that an event of X caused, and (b) the `loser_ally` of a battle of X. This closes seed 187 and the Circle of Iathshia in seed 70. Engine and reference both change; seed 187 gets a witness line.
- **L-E33 (F-14; spec 9.5).** A realm allied to the leads of two opposed sides is not placed by target order: it is uncommitted, and is a candidate advocate of `reconcile` (10.3). Engine and reference both change.
- **L-E34 (I-23 against T-33; spec 10.1 rows 2 and 3).** A dead figure gets no want. The engine's reading stands; the reference changes (7 rows).
- **L-E35 (W2; spec 18.1).** A `restore` whose object is the side's own realm prints "wants to be restored", not "wants to restore <itself>". Print only.
- **L-E36. Bounds restated after measurement** (L-E30 item 6), to be measured again after L-E32 and L-E33:
  - MS18: duplicate endings among allied gainers at most 2 (measured 0) stands; all duplicate endings at most 30 (measured 25: rival claimants, a real choice by the critic's reading).
  - MS19: of the 64 `reconcile` endings 34 have no candidate advocate anywhere in the stored history. The bound becomes: every ending with a stored candidate has an advocate (0 exceptions), and the count without one is reported. The same form for `destroy`.
  - MS20: a first side without a voice in at most 12 worlds (measured 11). The cases left are a cult with no host and an order whose realm already speaks for another side; both go to the P6-10 list with the names work.
- **L-E37.** Relation kinds `cult_in` and `faith_of` exist though spec 11.1.1 says no host relation is stored: not used in this round; the as-built spec corrects the sentence and P6-10 decides whether they give a cult its host.
- **L-E38.** Readings T-30 to T-32, T-34, T-35 and I-20, I-21, I-24 to I-26: where reference and engine agree on the 200 worlds they stand as built; a difference found by the comparison comes to the lead with both readings. The fixtures of 24.1 that cannot be built (F-15) are dropped from the spec at the as-built revision.
- **L-E39.** The poorest world after round 2 is seed 152, "The Blight on the Drowsing Reaches" (two sides, two voices, two endings, seven places, four keys, three events); it replaces seed 87 as the floor case.

## Round 2 integrated (2026-12-27)

Engine and reference agree on 200 of 200 worlds (impl notes "Round 2 integration"; tests notes Part 5).

- **L-E40 (I-20 against T-32; spec 4.3.1).** The caps count events taken; the engineer's fix stands and I-20 is withdrawn.
- **L-E41 (T-37, T-38).** L-E32 (a) is read by the cause alone (the caused war or claim need not itself be in X), and L-E33 applies to realms, at test 5. Both as built on both sides.
- **L-E42 (MS19, restating L-E36).** The bound is: every ending of `reconcile` or `destroy` with a candidate that qualifies has an advocate, where a candidate that leads or sits on a side does not qualify, nor does a realm with only a trade tie to one party. Reported, not bounded: endings with no advocate (38 of 64 `reconcile`, 28 `destroy`). Advocates for those are quest generation's matter and the P6-10 list's (the critic's F2).
- **L-E43 (D-1 to D-3).** All three are test-side: the 09b unit test's loop filters the diagnostic `bar` line as it filters the others; the C++ dossier skeleton prints `asleep` under W5; the CLI test expects no `; sealed` tail on a `keep` of a region under W3. The test writer changes them; the reference's skeleton follows if it differs.
- **L-E44. Paul's answer to Q-P6-09e-9 (2026-12-27): "I do like a realm divided as a great matter".** The kind "a realm divided" is added in P6-10 and may be a world's great matter. Recorded in proposals and the questions file at the merge.

## The critic's re-read (2026-12-27)

Review: `docs/reviews/p6-09e-world-critic-round2.md`, ACCEPT WITH FINDINGS, none marked "before merge".

- **L-E45. No third round.** The stage goes to the viewer and validation as it stands. G1 to G7 go to the P6-10 list and G8 to quest generation: a borrowed voice that speaks against his own realm (two lesser matters: 119 m3, 138 m2); eight great matters with one voiced side; uncommitted actors that want nothing (540 of 732), freed victims among them, who could advocate; the foe of a last refuge that "wants to leave it as it is" (23 of 24); six last refuges whose key sets changed with the wider gathering; 27 one-sided lesser matters; 37 voice rows that still "keep" their own realm.

## Before validation (2026-12-27)

- **L-E46. GM9's loser clause excuses co-leads** (audit A10; spec 29 item 26). A co-lead of a merged side is a lead of it: the reader excuses it as it excuses the lead and the voice. The engine's rules do not change and no world byte moves. Since the co-lead list exists only after the recomputation of GM7, the clause for actors that are neither lead nor voice may run where that list is known; the order of the other checks stands. The reference follows, and a fixture pins a co-lead named the loser of its own side's ending (accepted) beside a plain member named so (refused). With it: the dead switch of A9 is removed, and the header says beside `MatterSide::co_leads` when it is empty (A8; the rest of A8 stays on the P6-10 list).

## Validation (2026-12-27)

Report: `docs/reviews/p6-09e-validation.md`, PASS for the local gate.

- **L-E47. MS16's floor clause is an accepted miss of this stage; the fix is a P6-10 item.** Seed 189 (66 standing settlements) and holdout seed 228 (62) have the great matter heard of in one settlement only: every rumour row of the matter and its sides names the same hold, and a co-lead of a merged side has no rumour row. One world in 200 and one in 100. Invariant 22 holds (every side with an opener has a row). A fix moves world bytes after the pins were recorded and compared across five presets; it is not worth a second validation here. P6-10: when every rumour row of the great matter falls on one settlement and others stand, a row is added at the court of a co-lead, else at the nearest other standing settlement; the floor clause is then measured as written. The two worlds are named in the changelog.
- **L-E48. MS3's holdout is restated** (L-E22): 89% on seeds 200 to 299 against 92.5% on the sweep; the bound of 90% is met on the calibrated set and narrowly missed off it. The as-built spec states both figures and calls the bound narrow; P6-10 measures it again after its changes.
- **L-E49. The data reference at 0.63.0, extended by validation, is accepted** as L-B22 accepted it at 0.62.0: the content-hash pins come from `p3_data_reference.py`, and the engine prints the same hash. The dark-side-only count of L-E29 is **5** (seeds 70, 92, 119, 187, 101). Hash cases: `p6-dark-1024` is seed 21 and `p6-sides-1024` is seed 123; seed 38 (`side_pass`) is under no hash case and goes to the P6-10 list. The Godot extension entries were run by the viewer engineer at aae0ba7f and are run again by CI.
