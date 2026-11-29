# P5-11 tests: notes for integration

Spec: `docs/specs/p5-11-artifacts.md` r1 (generator 0.31.0, schema 15, report v12) with the lead's rulings L-1 to L-11 as recommended. Written by the test writer from the spec alone on `p5/11-tests` (base 5ef9bfa), without reading `p5/11-impl` or `worldgen/src/history/artifacts.cpp`.

## Spec findings (the reference picked a reading; `READINGS` of the reference)

- **S1 (9, 8.1; A-R1)** `artifact.occasion_event` is "that event's first cause", but a deep artifact also cites its forge site's last `delving_deepened`, which is older than the occasion whenever the mine was deepened first (the usual case): the first cause is then the delving. The reference stores the occasion e and checks "a cause, not a `delving_deepened`". 9 should say "the cause that is not a `delving_deepened`" (or list the occasion first).
- **S2 (6.5; A-R2)** The staff row has no "bears none of the class" test, so a caster who makes two staffs would bear two, against 6.2 and invariant 4. Reading: a second staff is kept by c.
- **S3 (6.3, 6.7 M2, 6.9; A-R5)** "visible" read as P3-04 6.2 visibility (as P5-08's `alive_visible`); M2's "hidden" as its negation. 6.9's "its seat when the realm is hidden" suggests a realm lying low, which the spec does not define here.
- **S4 (6.4; A-R19)** `forge(c)` tests `forge_depth(c) >= 1` "(an open mine)", but P5-07 9 gives a mine never deepened the depth 0, so an open, undeepened mine is no forge (and its realm may commission a partner's forge). The reference follows the formula. If "an open mine" is meant, 6.4 must test "has an open mine" and the deep test is unchanged.
- **S5 (13 item 8, 12.2)** Inside one step 6.8 spreads before 6.9 suppresses, so a spread and a suppression of the same cult and realm in the same year are legal when the spread comes first; the invariant must compare event order (the reference and C++ checks do).
- **S6 (13 item 3)** "maker_kind 2 only when the home realm had no open mine" cannot be decided exactly from rows: a mine lost with its town is closed by the alliances' next step with the change's event as `ending_event`, so rows may show it closed before a making that still saw it open. The row checks use "definitely open" for the home realm and "open or closed in the making's year" for the maker realm and the deep test; the replay is exact.
- **S7 (6.2, 6.8; A-R4)** A holding's `from_year` is the year of its opening event (for a quiet move, the trigger's year), so that 9's "event of year `from_year`" holds in quiet steps.
- **S8 (10 item 6; A-R14)** `cult_returns_barred` has no event, so a report of a stored world cannot print it (P5-08's F3 again); the C++ stats leave it out.
- **S9 (10 items 2, 3; A-R12, A-R13)** `held:` entries read as `<from> <state words> <tag><id> <name> e<id>`; "holds ... at its end" as the holdings opened before the ending event and closed at or after it. The summary rule for realm lines ("P5-08 10 item 4's rule") is not restated; H21's expected lines check realm lines at full only.
- **S10 (6.2; A-R3)** A holding lost in a lair has settlement 0 (6.2's "settlement (type 4) or 0"), an enshrined one the site's settlement.
- **S11 (8.1; A-R6, A-R9)** Kind 111's role `site` taken as the maker site; kind 115 names a figure only for `how` 1 by a hero.
- **S12 (6.7 M12; A-R8)** A standing seat owned by c itself or by an ended realm is treated as t = 0.
- **S13 (7.2; A-R10, A-R18)** The declaration's claim cause is added wherever a `war_declared` is written; a holding opened by a quiet move makes the declaration cite the triggering sack or conquest.
- **S14 (11.1; A-R16)** `artifact_at` for a hoard: the lair's region, site and cell; settlement 0.

## What exists

| File | Covers | Waits |
| --- | --- | --- |
| `reference/p5_11_artifacts_reference.py` (new) | `Artifacts` (5, 6.1 to 6.9, 7.1), the formulas, `violations` (13 items 1 to 8 on rows), `reader_problems` (9), `stats_of_tables` (10 item 6), the v12 lines (`artifacts_block`, `realm_line`, `figure_fragments`, `monster_fragments`), the 11.1 reads; `units` 161 checks, `fixtures` 62+ checks (every required path, I0 on stress 0 to 2), `check-world`, `golden`, `readings` | — |
| `reference/p5_11_h21_fixture.py` (new) | `data/history-report/h21-v12.toml` and `h21-v12.expected.txt` (274 lines) | — |
| chain edits (conflict flags `artifacts`, `p511`, on from 0.31.0; `VERSIONS` + 0.31.0 in data, engine, conflict, peoples) | `p3_data_reference` (`KINDS_031`, `history_031`, `culture_031`, `god_031`, `artifact_messages`, `artifact_form_ok`); `p3_engine_reference` (`COMPILED_031`, `RENDER_R31`, form `kind` of type 10, empty `titled`, schema 15); `p3_names_reference` (`hist.names.artifact`); `p3_peoples_reference` (catalogue of 116); `p3_conflict_reference` (install last at T3/T4/T6/Q4, win factor, strain factor, declaration and `battle_led` causes, 12.1, tables); `p5_02` (hunts); `p5_04` (`forge_site`); `p5_06` (role 8, `raise_maker`, `brief`, `caster_site`, smith's place, no epithet); `p5_08` (`force_act`, the return bar, role 8 in its reader check) | — |
| `data/artifacts/spec-r1/` | the spec's listing of 4.1 to 4.5 and 8.2 as TOML (15 kind files, `history/artifacts.toml`, `additions.toml`), read by the 0.31.0 loader only where the root lacks the item (`FALLBACK_031_USED`) | removed or ignored once `game/data` has them |
| `data/artifacts/artifacts-deep.toml` | artifacts-small with certain deepening: deep iron and commissions | — |
| `history/p5_11_api.hpp` | switch `UNMAPPED_P511_API` (off), constants, `artifacts_small()`, `zero()`, the 11.1 names | — |
| `history/p5_11_checks.hpp`, `p5_11_property_common.hpp` | `p511_f` formulas; `p511_check` rows, `violations`, `stats`, `paths_of`, `artifact_at`, `artifacts_held`, `artifacts_placed` | — |
| `history/history_artifacts_unit_test.cpp` (shard `artifacts`) | 16 items 2, 3, 7, 8 by hand | runs now |
| `history/history_artifacts_data_test.cpp` (`artifacts`) | 16 item 1 | all |
| `history/history_artifacts_property_a_test.cpp` (`artifacts-property-a`) | artifacts-small 0 to 9 at 512: invariants, required paths; 11.1 reads against rows (seeds 0 to 2) | all |
| `history/history_artifacts_property_b_test.cpp` (`artifacts-property-b`; slow `artifacts-slow`) | shipped 0 to 9 at 512, determinism (twice, 1 and 4 threads), I0, resume; slow: shipped 0 to 19 at 1024, turbulent 0 to 4 | all |
| `history/history_artifacts_reader_test.cpp` (`artifacts`) | 16 item 9: every table of 9 in both readers (prefixes), schema 14 refused | all |
| `history/history_artifacts_report_test.cpp` (`artifacts`) | 16 items 10, 12 on H21 | all |
| `history/history_artifacts_golden_test.cpp` (`artifacts`, slow) | world lines; the fixture and stress `path` lines (runs now) | world lines |
| `golden/p5-11-artifacts.txt` | 14 fixture cases (artifacts-small stress 0 to 14, artifacts-deep 0, 6, 13) | world lines at integration |

H21 (artifacts-small stress 6, span 2000) shows makers 1, 2 and 4, M1 to M5, M7, M9 to M11, M13, M14; it lacks a caster's staff, deep iron, a claim cited, M6, M8 and M12 (each appears in other fixture cases: the golden `path` lines). A hand fixture is needed for one report holding all.

## What integration must do

1. Define the switch; fix any signature differences of 11.1 (findings, not test edits).
2. `history_report_fixture.hpp` and `data/history-report/README.md` must load schema 15 fixtures (the three tables after `faction`) and `p3_report_reference.py` render v12; H21 and its expected lines are here.
3. Once `game/data` holds the P5-11 data, the reference reads it (no fallback); re-run `units`, `fixtures`, re-write H21 and the golden fixture lines (they depend on the kinds' weights and the culture forms), then `golden --inputs DIR` (DIR: `artifacts-<seed>-512.db` seeds 0 to 9 with artifacts-small, `geo-seed-42-1024.db`) for the world lines; `check-world` on validation worlds. Compare `p511api::artifacts_small()` with the engineer's in-memory content.
4. Existing tests that change with 0.31.0 (do not change before): schema 14 to 15 and "this build reads 14"; generator 0.30.0; streams 120 to 127, kinds 110 to 116; report header v11 to v12 (H20 and the files that pin the header); `history_pantheon_reader_test.cpp` R1 sets `figure.role = 8` expecting a refusal (8 is the smith now); browser `ALL_GROUPS` 0x3FF to 0x7FF; the empty world's page count (52 or 53); P5-08's and P5-06's role tables (8 smith); battle causes with acts (12.1) in conflict goldens.
5. Pre-existing at the base: `p5_07_depths_reference.py units` has 33 stale failures (as at 5ef9bfa).

# P5-11a

Spec: `docs/specs/p5-11a-artifact-followups.md` r1 (generator 0.32.0, schema 15, report v13) with the lead's rulings L-1 to L-10 as recommended. Written by the test writer from the spec alone on `p5/11a-tests` (base 2ec1d73, generator 0.31.0), without reading the engineer's branch or the 0.31.0 corruption code.

## Spec findings (the reference picked a reading; `readings` of `p5_11a_followups_reference.py`, B-R1 to B-R12)

1. **6.3 (B-R1)** The new `artifact_made` template's leading map lists `tower_founded=a tower raised,book_written=a book written` and says the engineer "copies the shipped words" for them, but the shipped 0.31.0 template has no words for these two (shipped) occasions. The reference uses the spec's text literally, which adds `In answer to a tower raised` / `a book written` to staff lines. If the shipped behaviour (no prefix) is meant, drop the two entries from 6.3's template.
2. **5.3 (B-R2)** "the highest land cell of R not taken by a standing settlement or open site" paraphrases P5-02 6.6.1, but the function as built (`MonstersSubsystem::height`, `taken()`) takes every settlement's cell, ruins included, and no mine's. The reference calls the function as built.
3. **5.3 (B-R3)** The seed-cell fallback names "the standing settlement on that cell": the reference takes the smallest id; the site is the smallest-id open site of any kind (mines included). The fallback never occurred in the eleven stress replays (no region without a free cell), so it is exercised only by reading.
4. **6.1 (B-R4)** `figures_epithet_deed_first`'s `<k>` is not defined. Reading: each offending corrupted or cast_out entry is reported with its index in the whole list (an entry is offending when another deed, or a cast_out before a corrupted, precedes it in its role, or its min or substantial is not 1). The C++ data cases look for the message among the errors, not as the first.
5. **8.6 (B-R5)** The order of a figure's deeds `corrupted by` and `cast out` is not given: event id order, after the blight (P5-11's place).
6. **8.6 (B-R6)** The reign tag is specified for `[figures]`; the realm block's rulers list (`reign <n>, <temper>`) is left unchanged.
7. **8.4 (B-R7)** "rank 0 sub-ordered by its events 117 to 119 descending": read as the count of the artifact's events 117, 118 and 119, larger first, then the existing key.
8. **8.3 (B-R8)** A group's sentence is the first event's with its artifact span (found through the linked render's artifact link, then `, ` + kind form, then a following `,`) replaced by the joined names.
9. **13 item 5 (B-R9)** "in force at the sack's step" cannot be timed exactly from rows: the lifting ends each pass (T3, T4, T6, Q4), so a corruption whose kept holding closed earlier in the sack's own year may still be in force. The row checks (Python and C++) require a citation only when the corruption is surely in force (ruled row and holding closed by no event before the sack) and refuse one only when it is surely not (closed in an earlier year, another realm, not warlike, term 0); the replay is exact.
10. **13 item 3 (B-R10)** The replay of stream 130 needs each period year t, which rows of a quiet step do not give: it is the reference's (table for table through the golden lines); rows check items 2 and 3's consequences (one test per pair; at most one 119 per artifact, since a cast-out artifact never moves again).
11. **17 (B-R11)** "p5-11-artifacts.txt gains the hash of the events 119 and the ten stats": the C++ test of that file compares its stat list exactly with P5-11's ten-less list, so the reference writes them to a file of their own, `golden/p5-11a-followups.txt` (`table event_119`, `table event_cause_119`, the ten `stat` lines); `p5-11-artifacts.txt` is re-recorded at 0.32.0 unchanged in form (`golden-p511`).
12. **4 C4, C5 (observation)** No stress replay (eleven seeds, artifacts-small-a) shows a spoils decision citing a corruption: a share is owed only to an ally of a won war, and the principal rarely has a corruption in force then. C6 appears (stress 7, 13, 14), C3 in six of eleven. CI1 may need more than `corrupt_ruler_sack_permille`.
13. **15.1 CO2 (observation)** Chains of 22 to 88 corruptions of one artifact appear in the stress replays: faith exposures (6.13) are never tested (5.1), so a relic in a temple corrupts reign after reign. CO2's "length >= 5 in >= 1" will be met by faith chains alone; the critic may want them counted apart.

## What exists

| File | Covers | Waits |
| --- | --- | --- |
| `reference/p5_11a_followups_reference.py` (new) | formulas of 5.2, 6.3, 8.3, 12.1, 6.1's check; the hooks of 5.5 (`ruler_test`, `bearer_test`, `cast_out_of`, the place of 5.3), C3 to C6 (`sack_term`, `spoils_cause`, `betrayal_cause`); `reader_problems` (11 and the gift), `violations` (13 items 1, 2, 4, 5, 6, I4), `stats_of_tables` (8.7), the v13 lines (`artifacts_block`, `realm_line`, `figure_deeds`, `reign_tag`, `epithet_events`); `units` 68 checks, `fixtures` 65 checks (13 on eleven stress seeds, required paths, I3, I4), `check-world`, `golden`, `golden-p511`, `readings` | — |
| chain edits (version 0.32.0, conflict flag `p511a`) | `p3_data_reference` (`KINDS_032`, `history_032` with the listing `data/artifacts/spec-p511a/additions.toml` while a root lacks the items, `FALLBACK_032_USED`); `p3_engine_reference` (`COMPILED_032`: kind 119, 111's `gift`; `RENDER_R32`: the epithet rule in `render` and `epithet_events_of` in `view_from_rows`); `p3_peoples_reference` (catalogue of 119); `p3_conflict_reference` (C3 in `fall`, invariant 3's extra cause); `p5_04_alliances_reference` (C4 to C6); `p5_06_figures_reference` (`ReignBrief.temper`, `corrupt_temper`, `Brief.skill`, `slew_might`, `reign_permille`, `spoils_permille_drawn`, `cast_out`, the deed); `p5_11_artifacts_reference` (the hooks, `gift`, holdings of 119 left to 11); `p3_report_reference` (V13: header, groups of 8.3, `[artifacts]`, realm lines, reign tag, deeds, stats); `p4_browser_reference` (119 in group 10) | — |
| `reference/p5_11a_h22_fixture.py` (new) | `data/history-report/h22-v13.toml` (artifacts-small-a stress 7, 3553 events: every feature of 16 item 7 but the seat's absence at capital 0, which cannot occur) and `h22-v13.expected.txt` (1087 lines cut from the reference's v13 report) | — |
| `history/p5_11a_api.hpp` | switch `UNMAPPED_P511A_API` (off) and the 0.32.0 guard, constants, `artifacts_small_a()` | — |
| `history/p5_11a_checks.hpp` | `p511a_f` formulas; `p511a_check` reader checks, violations, stats, `epithet_events`, `report_problems` (13 item 7) | — |
| `history_artifacts_p511a_unit_test.cpp` (shard `artifacts-p511a`) | 16 items 1, 2 (chance edges, u = q - 1 / q), 4a (gift), 8.3, 12.1 by hand (run now); data of 9 and 6.1, report entries (guarded) | data cases |
| `history_artifacts_p511a_report_test.cpp` (`artifacts-p511a`) | 16 items 4, 7 on H22, 13 item 7 at both levels, group 10 | all |
| `history_artifacts_p511a_reader_test.cpp` (`artifacts-p511a-property-a`) | 16 item 6: 11 items 1 to 6 and the gift, whole messages, both readers; the allowances | all |
| `history_artifacts_p511a_property_a_test.cpp` (`artifacts-p511a-property-a`) | 13 on artifacts-small-a 0 to 9 at 512, the paths, the timeline's place of a cast-out artifact | all |
| `history_artifacts_p511a_property_b_test.cpp` (`artifacts-p511a-property-b`; slow suite `artifacts-p511a-slow` in `slow-artifacts`) | shipped 0 to 9 at 512, determinism, I3, I4, resume, golden `p5-11a-followups.txt`; slow: shipped 1024 0 to 19, turbulent 0 to 4 | all |

Not covered in C++ (the engine's inside one step; the reference's replay covers them): the test only at a successful draw, once per (a, c, n) with the lift-and-return case, champions and faith exposures never tested, `name_rulers` false, Q4 with and without budget, A1's fatal and A2's draw order (16 items 2 and 5). The epithet rule's viewer linked text is checked in the reference only (linked text equals text).

Edits to existing tests (harmless at 0.31.0): `history/p5_11_checks.hpp` leaves a holding opened by kind 119 to the P5-11a checks; `history/p3_06_conflict_support.hpp` excludes a cited 117 from a fall's cause; `history_artifacts_data_test.cpp` accepts more than 22 artifacts fields.

## What integration must do

1. Define `UNMAPPED_P511A_API` (`history/p5_11a_api.hpp`); the cases also need `GENERATOR_VERSION` 0.32.0.
2. Once `game/data` and both fixture roots hold the P5-11a data, run `p5_11a_followups_reference.py units` and `fixtures` (the `FALLBACK_032_USED` note must be gone) and re-write H22 with `p5_11a_h22_fixture.py` (calibrated values change the replay).
3. Add `"h22-v13"` to `hrtest::fixture_names()` (`history_report_fixture.hpp`; `p3_report_reference.FIXTURE_NAMES_V13` has it).
4. Re-record (inputs as P5-11's notes, 0.32.0 worlds): `p5_11a_followups_reference.py golden --inputs DIR` (DIR: `artifacts-a-<seed>-512.db` seeds 0 to 9 with artifacts-small-a, `geo-seed-42-1024.db`), `p5_11a_followups_reference.py golden-p511 --inputs DIR` (p5-11-artifacts.txt; `artifacts-<seed>-512.db` with artifacts-small), `p3_report_reference.py` golden (v13, H22 added), `p4_browser_reference.py --version 0.32.0` golden; every other history golden through its reference at 0.32.0 (data, engine, peoples, conflict, report and browser accept 0.32.0; `p4_markers_reference.py`, `p5_02` to `p5_08`'s own `VERSION` constants and `p3_chronology_reference`'s version list do not yet).
5. Existing tests that change with 0.32.0 (do not change before): the report header v12 to v13 (H21's report test and every file that pins it); H21's expected lines are v12 (`[artifacts]` count line, summary order, realm and deed lines): re-write them with v13 blocks or drop those expectations in favour of H22; `history_artifacts_data_test.cpp`'s `artifact_made` template text (6.3 replaces it); P5-11 adapter counts (kinds 118 to 119, streams 129 to 130); P5-11's epithet checks hold as they are.
