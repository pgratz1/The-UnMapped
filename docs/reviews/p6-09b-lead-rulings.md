# P6-09b the great matter: lead rulings

Rulings of the lead on readings and disagreements of the stage. The as-built spec takes them in.

## On the engineer's and the test writer's first reports (2026-12-27)

Sources: `docs/reviews/p6-09b-impl-notes.md` sections 2 and 3 (C1 to C5, readings 1 to 15), `docs/reviews/p6-09b-tests-notes.md` (T-1 to T-25, F-1 to F-4).

- **L-B1. The catalogue's names stand; the spec is corrected.** C1 (K8's party is the first type-3 participant of the `war_declared`, the attacker), C2 (K5's patron is the god in role `actor` of the `divine_monster`), C3 (K3's fallen figures come from `bearer_corrupted` (118) only; 117 names no figure) and C5 (`event_site` and the meta key `structures.great` are inputs) are accepted. Both sides read them alike (T-7, T-8, T-13).
- **L-B2. K9's bearer.** The spec's rule cannot occur as written. The bearer of a dominion is the overlord's ruler at E when either a `bearer_corrupted` (118) names that figure, or an `artifact_corrupted` (117) names the overlord as `civilization` with an id above the `since_event` of that ruler's open `ruled` row (the court was corrupted in this ruler's time). The engineer's C4 is the second half; the first half is added. The reference follows.
- **L-B3. No thin great matter off the ladder either.** Paul's rule ("no boring worlds") binds the regular choice as it binds the ladder. 7.1 step 3 becomes: walk the eligible set in the total order and take the first candidate that passes the floor test of 7.2; `matter.floor` 0. When the set is not empty and none passes, take its first candidate and widen it by the three widening rules of 7.2 (`matter.widened` 1, `matter.floor` 0). The ladder is entered only when the eligible set is empty, as before. Invariant 9 and GM12 then hold in every world that has the rows the widening needs. Seeds 13 and 81 are the witnesses.
- **L-B4. K8 `long_war` cannot occur at `war_min_years` 150** (no open war in 53 worlds is older than 36 years). This is a threshold, and calibration sets it from the measured ages of open wars so that the kind is eligible in some worlds without becoming common; the spec's value was a guess.
- **L-B5. Scourge above 30%** (35% of 53, 45% of 20; GM3) is calibration's first task (spec 26 item 5).
- **L-B6. Readings accepted as taken:** the engineer's 2 to 15 and the test writer's T-1 to T-25, where they agree. Where the two differ, integration reports the difference with the spec's text and the lead rules; neither side is the authority. In particular: K3 fallen is "the corruptions whose figure is dead, then the three latest of those" (T-6); caps count rows added (T-11, T-12; engineer 4); keys, ties and record are not recomputed after a widening (T-17; engineer 5); `matter.widened` is 1 whenever the widening ran (T-16).
- **L-B7. Support lines.** `matters` in `p3_01_history_fixture.hpp` and `p3_01_history_support.hpp` is accepted (as `structure_kits`). The lint's `DERIVE_DIRS` gains `stages/matter`: the determinism auditor's file, changed at the audit.
- **L-B8. Goldens.** The identity golden and the dossier lines marked `PENDING-VALIDATION` are recorded by validation. Rulings that change the reference (L-B2, L-B3) are applied to the reference at integration, each edit listed in the integration notes, and the golden is recorded again from the reference only.

## On integration (2026-12-27)

Source: `docs/reviews/p6-09b-integration-notes.md` (seven differences, six decided from the spec's text).

- **L-B9. GM4 on `matter_dungeon` keeps the spec's single form,** `m<matter> names a missing structure` (spec 15), as the engine has it; the reference's `x<structure>` form (T-18) is dropped. The test writer's point that a missing row has no matter is met by `m0`.
- **L-B10. Widening a regular matter (L-B3) whose subject is not a realm:** as built. Rule 1 excludes no realm, and rule 3 skips the race step and takes events in ascending id. The as-built spec states it.
- **L-B11. Witnesses.** After L-B3 seed 81 is a scourge, so `blighted_land` has no witness among the worlds run so far, and `long_war` and `hidden_faith` have none either. Calibration reports, over 200 worlds, the worlds of every kind by seed, and names a witness world for each kind that occurs; a kind that occurs in no world of 200 after calibration is reported to the lead before any pin is recorded.
- **L-B12. The six differences decided at integration from the spec's text are accepted** (hook parameter types from `quest_template_param`; an `enabled` 0 world passes its own reader; an empty report value has no trailing space; the tests read `game/data`; the shim keeps `structures.great`).

## On calibration (2026-12-27)

Source: `docs/reviews/p6-09b-calibration.md` (200 worlds, three sweeps).

- **L-B13. The calibrated values stand:** scourge base 180, long_war base 550, hidden_faith base 520, `worthy_score` 300, `war_min_years` 15 (the open wars of 200 worlds have quartiles 4, 9 and 13 years and a longest of 36, so the starting 150 could never be met; L-B4). GM3 is met: the largest kind is the scourge at 25% of 200 worlds. No world is thin or widened. The as-built spec carries the values in 13.1 and 13.2.
- **L-B14. `blighted_land` is a lesser matter only at this version** (10 worlds of 200, the great matter in none): its candidates store one or two events and so fail the floor test whatever the base. Reported under L-B11 and accepted; ten of the eleven kinds have a witness (seeds 0, 6, 2, 4, 25, 9, 3, 21, 125, 19). Giving a blight three stored events (its spread, what it took, who fought it) is a rule change to K11 and goes to the P6-10 list.
- **L-B15. Misses reported and not forced:** the contained state at 10% (GM11), lesser matters with a median of one and none in 14.5% of worlds (GM10), repeated `last_refuge` titles (GM13). The world critic reads these; what it finds dull goes to the P6-10 list or back to the engineer by its finding.
- **L-B16. Paul's direction of 2026-12-26** (quests from the great matter must not be shallow; enemy realms the player can side with should give competing choices): measured here as 20 worlds of 200 whose matter names one realm or order only (15 scourge, 4 horror_awake, 1 dark_relic), and one scourge (seed 124) with under 500 dead at one settlement that no knob moves. Both are reported in the validation report and read by the critic; whether a matter must name two parties with opposed stakes becomes a question for Paul with the critic's evidence.
- **L-B17. Test side after calibration:** grid `base` of `grids.txt` pins the five starting values so the hand-worked expects stand (accepted); `WITNESS_SEEDS` is brought to the witness list of L-B14 by the test writer before validation. Seed 123's great matter (a `long_war` at ladder step 2 on a war two years old) is read by the critic for its title and wording.
