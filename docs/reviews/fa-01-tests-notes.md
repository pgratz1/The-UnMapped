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
- **T-R11** (18 inv 6) Rows cannot show waiting dues: the rows check is the bound `since + K x tribute_years <= Y` of each 122, with Y its end_year, or its phase's end year when the phase is quiet (kind 2; amended at the replay: a quiet step's dues run to the step's last year).
- **T-R12** `wars_ended_in_submission_permille`'s denominator: peace and war_won of wars whose declaration does not cite (through its claim) a 125.
- **T-R13** (9.2) With the code defaults (both fields 0) every blight has strength 3.
- **T-R14** (20.3) Replaced: the replay is written (see "The replay" below).
- **T-R15** (15.2 V5, V6) "In force in a year" includes the row's closing year (T2 tribute and calls come before 6.3's release).
- **T-R16** (5.1 step 4, 8.1) O's other vassals are called to defend O against a rebel although the two vassals are a bound pair; 4.2's conditions have no bound test, so the call is made (tests expect it). 8.1's ally-call rule applies to P5-04 calls only.
- **T-R17** (12) The fatal of `set_vassalage` applies only when the alliance seams are set (the first fatal wins otherwise).
- **T-R18** (20.4) The p5-03 items (invariant 4's same-year colony and `settlement_mixed`, the reader error text) and the p5-02 items (invariants 5 and 11) were already fixed by P5-03a 12 items 1 to 4; checked, not changed.
- **T-R19** (5.2) The rebel's claim cites the claim loop's own cause (the holder's `owner_event` of G, else the founding of O's largest settlement seen in G) and the 125, as P5-11b's deed claim does (P11b-R3, the engine's).
- **T-R20** (7.2, P5-04 6.3) The formation's bloc test with vassals: sum of s over members(x) plus the sum over members(y) <= `bloc_share_max` (6.3's two unclamped sums are each bs(x) + bs(y)), on the step's cached shares.
- **T-R21** (P5-04 6.7 item 2) The blocs-too-great pass reads 7.1's bs literally, so a vassal with allies whose overlord's bloc is above `bloc_lapse_share` sheds its own allies (not in that bloc). Not seen in the fixture worlds.
- **T-R22** (6.4) An absorption credits no conquest memory (relations' owner-change rule alone); conflict closes V's civilization relations only (figure rows close with the figures' realm end, as at a conquest); figures name the overlord by it and end V's figures; artifacts move as M11; the pantheon ends V.
- **T-R23** (6.1) A bond with an ended side is seen by no view or rule; its 126 (or its drop) waits until conflict's housekeeping has closed the row (a side ended after conflict's housekeeping in the same step).
- **T-R24** (3.1) `submits` is asked before the ending's writes (war open, grudge not yet added), the state the Q4 budget check reads; "outside war w" excludes w's principals and joined records.
- **T-R25** (5.3) An independence war ended by `search_abandoned` leaves its bond as it is (no 126, no bar); V9 names only a peace, war_won or truce.
- **T-R26** (5.3) An independence war whose bond ended during it (weakness, release, the overlord's submission) ends as any war (a rebel winner still takes no cost) and writes no 126.
- **T-R27** (4.4) The defiant town passes as 3.4 passes, `wronged(V, O)` gaining its region.
- **T-R28** (5.1) Motive 1 cites the largest `war_declared` among O's open principal wars; when O fights only as a joined party, no war is cited for it.
- **T-R29** (rows, a defect of the first draft) A war and its ending are joined by the principal `war` row (since_event the declaration, until_event the ending), since an ending cites the war's last event, not its declaration. V9, invariant 8, `rebellions_lost` and `wars_ended_in_submission_permille` now read it, in the Python reference and in `fa_01_checks.hpp`; invariant 8 counts only the pair's 126 (a 126 `how` 4 of another bond may cite the same ending as its overlord's last war end) and skips a bond that ended during the war (T-R26).
- **T-R30** (8.1 with P3-06 5.4) The tension skips a stale claim of a bound pair (raised before the pair became bound, e.g. before the overlord allied with the claimant's foe); 7.2's candidates skip it too.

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

## The replay (second test-writer task)

- `fa_01_vassalage_reference.Vassalage` runs sections 2 to 8 inside the 0.33.0 chain, served at 0.34.0 by `use()` (conflict flags `fa01` for 9, 10 F3 and the catalogue, `vassalage` for the subsystem; `p3_engine_reference.COMPILED_034`; 0.34.0 is not added to the chain's `VERSIONS`, so every served version keeps both flags off). Its seams are marked `FA-01` in `p3_conflict_reference.py` (claims, declarations and the tension of 8.1; deterrence and fear of 8.3; path A in `end_war_025`; `rebellion_ended` in `end_war`; the Q4 budget in `c_q4`), `p5_04_alliances_reference.py` (7.1's bs, 7.2's formation test, 8.1's calls, 8.2), `p5_06_figures_reference.py` (8.5's deeds, F3, 9.2's strength), `p5_12_renaming_reference.py` (9.1's rule), `p5_08_pantheon_reference.py` and `p5_11_artifacts_reference.py` (kind 127 as a realm's end and M11) and `p5_11b_dark_deed_reference.py` (8.1's deed targets, 12's answer).
- With the flags off every earlier reference is unchanged: the 0.33.0 replays of seeds 0 to 2 at 512 equal the 0.33.0 C++ worlds table for table, and `p5_11b_dark_deed_reference.py golden -` reproduces `p5-11b-dark-deed.txt`.
- `check-world DB --replay [--tuning NAME]` replays a world's history from its geography and requires the file's history tables to equal the replay's (first difference per table), and checks invariants 4, 6, 7 and 11 on the replay's decisions (`replay_problems`: the draws and chances of 3.1 and 3.2 recomputed from the stream keys, the periods and people of each 122, a call decision for each vassal of a principal at each declaration, the defiant town, the bloc of each 121 and `alliance_formed`); `--i0` checks 14 on the world's geography (the zero tuning against the build without the subsystem; streams 133 to 139 never drawn). `replay DB...` prints a replay's stats and problems.
- The golden world cases are written by replay (`golden --geo DIR`, DIR holding `geo-<seed>-<size>.db`, any world file of that seed and size with the default parameters; the geography is unchanged since P1): `vassalage-small` seeds 0 to 9, `vassalage-forced` seed 0 and `zero` seed 0, all at 512, 105 s in all on one core (4 to 18 s a case). Over the eleven fixture cases: 38 submissions (17 under threat), 221 tributes, 11 forfeits, 5 joins, 17 refusals, 3 protections, 47 rebellions (7 won, 7 truces, 23 lost), 3 freed by weakness, 2 released, 1 freed by the overlord's submission, 7 absorptions, 10 defiant towns, one blight of strength 2.
- `shipped-42-1024` stays PENDING: the shipped `history/vassalage.toml` is calibrated in part E. Once the root holds it, validation runs (about a minute; any 0.33.0 or 0.34.0 world file of seed 42 at 1024 as geography): `python3 -B worldgen/tests/reference/fa_01_vassalage_reference.py golden --geo DIR` with `DIR/geo-42-1024.db` and the fixture geographies `DIR/geo-<s>-512.db`, s = 0 to 9.
- Data root: `--data ROOT` (default `game/data`). A 0.34.0 root (one holding `history/vassalage.toml`) is read by the 0.33.0 data reader from a copy in the system temp directory without the 0.34.0 items (`vassalage.toml`, the two blight fields, the report rows of 121 to 128), which are then taken from the root itself (`data_of_root`); a 0.33.0 root gives 13.3's starts (200, 1000) for the blight fields. The fixture cases read the root's blight fields, so if calibration moves them the `blights_by_strength` lines change and the golden is written again with the same command.
- C++ (`fa_01_checks.hpp`, test code of the first task): T-R29's mapping of a war to its ending (V9, invariant 8 with the pair filter, the two stats) and T-R11's quiet-phase bound, so that the C++ rows checks and stats agree with the reference on real worlds; the three vassalage test files that include it pass `-fsyntax-only` with the `linux-gcc-release` flags.

## Not done

- Invariant 7's second half is checked against the replay's own decision (a candidate town existed), not recomputed from rows. Paths not reached by the fixture cases: a 126 `how` 2 (overlord fell) or 6 (let go by the bloc rule), a foothold surrender (kind 40 citing a 121), T-R21's shedding of a vassal's allies; H24 and the C++ scene tests cover them by hand.
- The report v15 of `p3_report_reference.py` (16.1's blocks are in `fa_01_vassalage_reference.py` and H24's expected lines; the full report text of a replayed world is not produced), the timeline (16.2) and the viewer (16.4).
