# FA-01 tests: notes for integration

Spec `docs/specs/fa-01-vassalage.md` r2, part D (sections 18 and 20). Written by the test writer from the spec alone, on branch `fa/01-tests` at 0.33.0, without the engineer's branch.

## Readings (the spec was ambiguous; `readings` of `fa_01_vassalage_reference.py`)

- **T-R1** (13.2) A temper record is an inline table `{steady, warlike, peaceable, grasping, just}`, each int(0, 4000), code default all 1000; a missing or extra key is refused like a missing field.
- **T-R2** (6.4) The absorption chance has no stated cap; 6.3's `cap 1000` is used.
- **T-R3** (5.1) `abandoned_until = 0` means none: `f_aband` and motive 6 need it non-zero and `>= Y`.
- **T-R4** (4.2) `f1` needs a `last_war_end(V)`; a realm that never ended a war is not weary.
- **T-R5** (16.1) `vassal_tribute_events`, `vassal_tribute_people` and the bond line's `tribute <k> times, <p> people` count the 122 of `forfeit` 0 only (forfeits have `vassal_forfeits`).
- **T-R6** (16.1) A row closed by the overlord's ending event prints the 126 that cites it (`overlord fell e<126>` or `won e<126>`); a row closed by a side's ending with no such 126 prints `ended e<ending>`.
- **T-R7** (16.1) `rebellions:` won = 126 `how` 0, truce = `how` 1, lost = independence wars ended by a peace or war_won won by the overlord, open = independence wars with no ending (an independence war's `war_declared` cites a claim citing a 125).
- **T-R8** (16.1) `vassals: <n>[; at the end: c<id>, ...]` is printed for every realm (n may be 0), ids only as the spec writes it; the full sub-line of an open bond ends `, standing`.
- **T-R9** (15.2) First error: events in id order with V4 to V13 per row, then the vassal rows in key order with V1 to V3.
- **T-R10** (18 inv 3) "Bound at the declaration's year" is read by events (a row in force at event x: `since_event < x` and `until_event` 0 or `> x`).
- **T-R11** (18 inv 6) Rows cannot show waiting dues: the rows check is the bound `since + K x tribute_years <= end_year` of each 122.
- **T-R12** `wars_ended_in_submission_permille`'s denominator: peace and war_won of wars whose declaration does not cite (through its claim) a 125.
- **T-R13** (9.2) With the code defaults (both fields 0) every blight has strength 3.
- **T-R14** (20.3) The vassalage replay inside `p3_conflict_reference.py` is not written (see "Not done").
- **T-R15** (15.2 V5, V6) "In force in a year" includes the row's closing year (T2 tribute and calls come before 6.3's release).
- **T-R16** (5.1 step 4, 8.1) O's other vassals are called to defend O against a rebel although the two vassals are a bound pair; 4.2's conditions have no bound test, so the call is made (tests expect it). 8.1's ally-call rule applies to P5-04 calls only.
- **T-R17** (12) The fatal of `set_vassalage` applies only when the alliance seams are set (the first fatal wins otherwise).
- **T-R18** (20.4) The p5-03 items (invariant 4's same-year colony and `settlement_mixed`, the reader error text) and the p5-02 items (invariants 5 and 11) were already fixed by P5-03a 12 items 1 to 4; checked, not changed.

## What exists

- `worldgen/tests/reference/fa_01_vassalage_reference.py`: `units` (97 checks), `fixtures` (writes `worldgen/tests/data/vassalage/{vassalage-small,vassalage-forced,zero}.toml`), `check-world DB...` (15.2 and the rows invariants of 18; stats), `golden [--inputs DIR]`, `readings`.
- `worldgen/tests/reference/fa_01_h24_fixture.py`: H24 (`h24-v15.toml`, 2,014 events) and `h24-v15.expected.txt` (108 lines). H24 lacks: a bond ended by the vassal's own end, a foothold surrender (kind 40 citing a 121), an unanswered protection.
- `worldgen/tests/golden/fa-01-vassalage.txt`: ten formula vectors and the streams; thirteen world cases `PENDING`.
- 20.4: `p3_conflict_reference.py check-world` refuses a world newer than its replay instead of naming 0.27.0; `p5_12_renaming_reference.py` reads kind 43's `rule` (no more `max_weight` guess); `p4_browser_reference.py` has the 0.34.0 groups.
- C++ (`worldgen/tests/history/`): `fa_01_api.hpp` (constants, tuning, fixtures, scenes, the integration contract), `fa_01_checks.hpp` (formula port, rows checks, stats), and nine test files. Cases per shard: `-vassalage` 58 (data 6, unit 12, rules 24, carried 5, reader 4, report 7), `-vassalage-golden` 3, `-vassalage-property-a` 2, `-vassalage-property-b` 4, `-slow-vassalage` 2. Before integration only unit (12) and the golden vector and streams cases (2) run; every other case returns at `FA01_REQUIRE_INTEGRATED()`.
- Syntax: all nine files compile with `-fsyntax-only` under the project's GCC flags (`-Wconversion -Wsign-conversion -Werror ...`) and with clang++ `-Wdouble-promotion`.

## What integration must do

1. Write `worldgen/tests/history/fa_01_api_impl.hpp` with the functions listed under "Integration" in `fa_01_api.hpp` (`run`, `end_war`, `submits`, `bound`, `bloc_members`, `bloc_share`, `alliance_may_form`, `fear_share`, `deterrence`, `claim_raised`, `declaration_candidate`, `flare_candidate`, `deed_war_target`, `deed_claim_target`, `ally_call_made`, `artifacts_fatal`, `render`, `world_without_vassalage`, `resumed`, `generated_civs4`), and define `UNMAPPED_FA01_API`. A Scene's `force`, `share`, `temper`, dispositions and `corrupt_event` are what the reads return: the impl overrides those reads (test seams), the rest is built as engine state.
2. Check the field names of `history.vassalage` against the data root (`with_vassalage` requires every field to exist).
3. Run `fa_01_vassalage_reference.py check-world` on the generated worlds and `golden --inputs DIR` with `vassalage-small-<0..9>-512.db`, `vassalage-forced-0-512.db`, `zero-0-512.db`, `shipped-42-1024.db` (validation records the world cases).
4. H24: if a P3 to P5 reader check refuses the hand-written era (claims cite the claimant's founding event; joined `war` rows are not written for vassal joins; census rows only at owner changes), fix the script, not the expected lines' structure, and re-run it.
5. `p511b_prop::check_world` (invariant 15) still holds P5-11b's 0.33.0 checks; F3 changes the death causes of check 8.6, so its rows check must take V13's form.
6. Add `vassal_tables_problem` to the reader-check list of `history_report_fixture.hpp` if H24 is built through the writer API.

Expected run times (estimates from P5-11b's shards, `linux-gcc-release`): `-vassalage` about 60 s (ten small worlds shared by carried and reader, H24 twice), `-vassalage-golden` 40 s, `-vassalage-property-a` 80 s, `-vassalage-property-b` 80 s (I0, threads and resume add six 512 generations), `-slow-vassalage` about 10 minutes (twenty-five 1024 worlds plus five civs4). Debug presets about four times as long.

## Not done

- The replay of vassalage inside `p3_conflict_reference.py` (bound pairs, path A, the independence war), and the extensions of 20.3 to `p5_04_alliances_reference.py` (7.1's bloc, 8.2, 8.3), `p5_06_figures_reference.py` (8.5, F3), `p5_11_artifacts_reference.py` (12's answer) and `p3_report_reference.py` (v15). So invariants 4, 6 (replayed populations), 7 (replayed call conditions), 11 (shares by year) and 14 have no Python check; the C++ side covers 14 (I0) and the scene tests cover 3 to 7 rule by rule. A follow-up test-writer task can add the replay.
- Timeline (16.2) and viewer (16.4) tests: not listed in 20.2.
