# FA-01a vassalage follow-ups: implementation notes

Generator engineer, 2026-12-02. Spec `docs/specs/fa-01a-vassalage-followups.md` r1. Generator 0.35.0, schema 16, history report v16.

## What was built where

- `worldgen/src/history/vassalage.cpp`, `vassalage.hpp`: abandonment as 1.1 (`abandoned()`: the skipped war open or `Y <= abandoned_until`; cleared by any 128 of the pair and by a lost rebellion); R2b (`conflict_.serving(o, v)`); `f_defy` after `f_aband`; the rebellion motive of 1.2 (codes 1, 2, 3 only with a recorded hatred, 4, 7 only with a counted refusal) and its causes (motive 1 from `open_war_events`, 7 the bond's last counted refusal); refusal motive 5 (1.4, counted); release reasons and the run order of 1.3 (releases before tribute in T2 and Q4); the bond fields `refusals`, `last_refusal`, `last_service` (1.7) and `last_defended` (R-2); absorption counts visible kin only (A2). Tuning: the three optional fields of 3.1.
- `conflict.hpp/.cpp`: `open_war_events(c)` (A5). `conflict_war.cpp`: the freed rebel's budget only while the bond is open (A1).
- Data: `kinds_history.cpp` (three optional fields, absent = 0); `game/data/history/vassalage.toml` and both fixture roots (new fields, `abandoned_years` 50, `tribute_years` 100, `tribute_permille` 40, `release_permille` 3); `zero.toml` and `vassalage-small.toml` gain the fields; the templates of kinds 40, 122, 124, 125, 126 in `report.toml` and both fixture copies.
- Reader checks (`vassalage_checks.cpp`, both readers): ranges 124 motive 0-5, 125 motive 0-7; V9 `how` 5; V14 after V4 to V11 in event id order.
- Report v16 (`digest.cpp/.hpp`, `history_report.cpp/.hpp`): the pinned vassal events P (`SUMMARY_VASSAL_PINNED` 6) in the floor after G; the units (peace or war_won brings its 121, a 121 its kind 40); the own roles of 121, 125, 126, 127; the notes of 4.2 in `history_note`; ` (lost)` on bond lines (`RebellionOutcomes::lost_events`); `vassals:` names as tagged segments; stats `rebellion_motives`, `refusal_motives`, `vassal_summary_pinned` after `blights_by_strength` (full).
- `HistoryView::relation_rows()` (`event_catalogue.hpp/.cpp`), read by the crushed note.
- `docs/specs/schema.md` section 6 (version line, code lists); `GENERATOR_VERSION` 0.35.0; header `HISTORY_REPORT_HEADER_V16`.

## Readings

- **R-1** (1.7, resume). No separate rebuild code: a resume re-runs the history from chronology (P3-04 16.3 Y2), so `refusals`, `last_refusal` and `last_service` are rebuilt by the run itself.
- **R-2** (1.1 against V14 and F1-0). 1.1 counts a defence "written after the skipped war's call", V14 any 128 with an id between w and the 125. They differ when the log answers an earlier war with a 128 and then skips the call of a later war w declared before that 128. The bond keeps `last_defended` (its last 128); a skipped call whose war is older than it sets no grievance, so V14 and F1-0 always hold. Such a call still counts in `VassalageStats::protection_refused` (calibration counter only).
- **R-3** (4.1, S(b)). "Its closing event" of a row closed by the overlord's ending event (until_event a `civ_conquered` or other ending) is the 126 of the pair citing that ending, as `vassal_bond_end` reads it; read literally a `how` 2 would never be pinned.
- **R-4** (4.1 units). Literal: a `peace` or `war_won` (not a truce) brings the 121 citing it; a 121 brings the kind 40 citing it; units are not chained further.
- **R-5** (4.2). The crushed note finds the ending's war through the `war` row whose `until_event` is the ending and whose `since_event` is a `war_declared`; HistoryView gains `relation_rows()` for it.
- **R-6** (4.5). The three new stats print at full unconditionally (all zeros when the catalogue lacks the kinds).

## Not done

Tests, goldens, references, calibration, viewer (out of scope). Existing tests fail on goldens, v16 text and the changed templates.

## Smoke run (seeds 0 to 19, 1024, defaults, `linux-gcc-release`)

Generate and both report levels without error. F1-0 0, F2-0 0, F3-0 0 (14 worlds with a bond, 1 release). 125 by motive 6/0/2/0/6/0/0/0; 124 by motive 1/1/0/5/11/1. Summary lines median 688.
