# FA-01 vassalage: implementation notes

Generator engineer, 2026-12-01. Spec `docs/specs/fa-01-vassalage.md` r2, parts A, B and C of section 22. Generator 0.34.0, schema 16, history report v15.

## What was built where

- `worldgen/include/worldgen/history/vassalage.hpp`, `worldgen/src/history/vassalage.cpp` (new): `VassalageSubsystem` (`Subsystem`, `VassalView`, `VassalTerms`), `VassalageTuning`, `vassalage_tuning_from`, `factor_chain`, `VassalageStats`. Run order peoples, conflict, renaming, monsters, relations, alliances, vassalage, figures, pantheon, artifacts (`stages/history.cpp`).
- `worldgen/src/history/vassalage_checks.cpp` (new): `vassal_tables_problem` (15.2 V1 to V12 and the value ranges of kinds 121 to 128), called after the artifact checks by `HistoryView::load` and `read_history_tables`. V13 replaces P5-11b check 8.6 in place in `artifact_checks.cpp`.
- `conflict.hpp/.cpp`, `conflict_war.cpp`: `VassalView`, `VassalTerms`, `bloc_members`; `ConflictWar::independence`; the seams of 2.3; bound pairs in claims, declarations, tension, deed targets; deterrence with vassals; fear through `bloc_members`; `end_war`'s submission, quiet budget map and `rebellion_ended`; `cede` returns its event; `cede_settlements`.
- `alliances.hpp/.cpp`: `set_vassals`; bloc and bloc test through `bloc_members`; no formation with a vassal; no origin alliance and no call on a bound pair.
- `artifacts.hpp`, `artifacts.cpp`, `artifacts_deed.cpp`, `artifacts_moves.cpp`: `set_alliance_seams`, `set_vassalage`, the two fatal checks of 12 in `prepare`, deed 1's vassal answer; kind 127 moves kept artifacts as a conquest.
- `figures.cpp`: 8.5's ruler naming; F3 in `die`; kind 127 ends the vassal's figures; 9.2's `strength`.
- `pantheon.cpp`: kind 127 in `read_log` and `finish`. `renaming.cpp/.hpp`: `renaming_rule_code`, kind 43's `rule`, the stage-check message.
- `event_catalogue.cpp`: kinds 121 to 128, values 43 `rule` and 92 `strength`; joined `war` rows opened by 123 and 128 accepted by P5-04's relation check.
- Data: `game/data/history/vassalage.toml` (13.2 start values), `figures.toml` (13.3), `report.toml` (14.2, F1, F5 a), copied to both fixture roots; schema `history_vassalage_schema` with `vassalage_disposition`, `vassalage_force`; `figures_blight`.
- `core/streams.hpp` (139 streams), `db/schema.hpp` (16), `version.hpp` (0.34.0), `docs/specs/schema.md` (version line, section 5 row 16, section 6 rows 43, 62, 82, 92, 117, 119 to 128, the `vassal` relation kind).
- Report v15 (`history_report.cpp`, `digest.cpp/.hpp`): `[vassalage]`, the realm lines `overlord:` / `vassals:` (tagged segments, so the browser block links them), the renaming rule key, the stats of 16.1 and `blights_by_strength`, blocs with vassals, the companions of 14.2 and F2, F7 (b) (`SUMMARY_BUTCHER_SALIENCE`), F5 (b); `rebellion_outcomes`. Timeline: `VassalBond`, `overlord_at`, `vassals_of`, `vassal_bonds_at`, `bloc_at`. Browser: kinds 121 to 128 in their groups.

## Readings (spec silent or ambiguous)

- **V-R1** (2.3). Conflict gains public reads beyond 2.3's table, used by vassalage: `has_vassals`, `foothold_region`, `defiant_town`, `claim_pairs`, `open_principal_wars`, `at_war_except`, `seen_population`, `last_refuge`.
- **V-R2** (3.1 A1, 3.2 B1). "Neither is a vassal" also excludes a realm whose bond waits for its quiet-step freeing (6.1).
- **V-R3** (3.3, 5.3, Q4). `end_war` sums the budget per civilization: the winner 1 (truce: the smaller id 1), the loser 1 for a cost, `submit_budget` (V 1, plus 1 when 3.4 writes, each freed vassal 1), and the rebel 1 when its win or truce frees it.
- **V-R4** (5.3). A bond that ends during its own independence war (weakness, release, shedding: the spec does not bar them) is left alone by `rebellion_ended`.
- **V-R5** (5.2). An independence war ended by `search_abandoned` calls no `rebellion_ended`: the bond stays, unbarred. The report and stats count it lost.
- **V-R6** (5.1 R2). Also: the vassal is not at war with its overlord, so the rebellion's war row can open.
- **V-R7** (15.2 V5). An event falls in a bond when since <= year <= until (inclusive), since a rebellion whose war frees the vassal in the same year, or a forfeit before a release in that T2, is legitimate.
- **V-R8** (6.1). When the vassal or the overlord ended after conflict's housekeeping in the step (monsters run between), vassalage closes the open row itself with that ending event.
- **V-R9** (4.2 f1). Weariness needs a last war end (event not 0), as P5-04a's f1.
- **V-R10** (6.2). `weak_since` is -1 for none internally (year 0 is a year).
- **V-R11** (6.4). "At war with no one" is `open_wars_of(V) = 0` (principal and joined).
- **V-R12** (6.4, relations). An absorption writes no disposition memory; the subjects rule applies through the owner change (owner event 127). `relations.cpp` is unchanged.
- **V-R13** (8.1). Bound pairs are skipped in the tension report too (the flare-up pair comes from it).
- **V-R14** (9.1). The message is `history: renaming rule '<key>' has no rule code` (the stage check's `history:` prefix).
- **V-R15** (16.1). Full realm lines `    c<id> <name>: <from>-<to|E>, <ending word>` use `standing` for an open bond; the `vassals:` line is written only for a realm that had vassals.
- **V-R16** (16.1). A bond line counts tribute with forfeit 0 only; joined, refused and rebelled by event id between the bond's 121 and its ending event.
- **V-R17** (16.1). A row closed by the overlord's ending event takes the word of the pair's 126 citing it (`overlord fell`, or `won` for a conquest by the vassal); a row closed by the vassal's end is `ended`.
- **V-R18** (16.1 stats). `vassal_tribute_events` and `_people` count forfeit 0, `vassal_forfeits` forfeit 1; rebellions won: the rebel's peace or war_won or the overlord's end; lost: the overlord's win, the rebel's end, a search_abandoned.
- **V-R19** (16.1). `bloc_any` is true with any alliance or vassal row; a vassal heads no bloc; `largest bloc:` lists the other members.
- **V-R20** (16.1). `blights_by_strength` is a text statistic (`HistoryDigest::blights_by_strength`), printed last at full.
- **V-R21** (12). `set_alliances(const AllianceView*)` keeps its name, so a caller passing an `AlliancesSubsystem*` now gets the view-only overload and, with deed weights `war` or `betray` above 0, the new fatal (as intended; the test harness `p3_06_conflict_support.hpp` line 1941 does so).
- **V-R22** (10 F3, 15.2 V13). F3 applies to every role. V13 is checked where P5-11b's 8.6 was (`artifact_checks.cpp`), so the first error of a corrupt world is unchanged in order.
- **V-R23** (14.2). A forfeit 122 is a summary candidate, but its base salience 10 is below the summary minimum (20), so it never enters alone.
- **V-R24** (7.1, P5-04 6.7). Alliances' shedding reads 7.1's bloc literally: a vassal's own allies are shed when its overlord's bloc is above 700.
- **V-R25** (P5-04 10.4). The digest's `principal_war` and the report's open wars leave out rows opened by 123 and 128, as by 68.
- **V-R26** (3.4, 4.4). Both surrenders add the region to `wronged(V, O)`.

## For the determinism auditor

- Streams 133 to 139 through `stream_key(seed, name)` computed per call (`VassalageSubsystem::key`). 133 is drawn with the free `draw` at the war's declaration year (`ctx.event_year(war)`), possibly before the step; the rest with `ctx.draw` at Y.
- Loops: bonds by vassal over a key copy taken before the loop; claims from `claim_pairs()` re-checked with `has_claim`; vassal lists copied before calls. `bonds_` is a `std::map`, `answered_` a `std::set`; no reference is held across an append (a `Bond&` in `refusal` and `protection` lives in a map node and no erase happens while it is used).
- Factor chain: `checked_mul`, floor division, bound 10^6; `f_hate` can reach 5000 (the spec's [0, 4000] bound is exceeded by the formula itself; the product stays far below 2^63).
- `bloc_members` sorts and dedups; the bloc sums in conflict and alliances now run over that sorted list (sum unchanged without vassals).
- `end_war`'s budget check iterates a `std::map` by civilization id.

## Existing tests expected to fail

`ctest -LE slow` on `linux-gcc-release`: 42 of 76 entries fail, every failure of one of these kinds (grouped from the log, no other message seen):

- Golden and version values: world, table, report and timeline hashes, `[stats]` lines, `meta` (generator 0.34.0, schema 16), the catalogue size (128 kinds), the report header (`v15`) and its block list (`[vassalage]`), the stream count.
- Test data roots other than `geo` and `geo-small` lack the new required definition `history.vassalage` (`history: error: missing definition 'history.vassalage'`): the test writer adds it to them.
- The hand-made report fixtures H17 to H23 hold a `figure_died` citing the deed that named its figure, which V13 (F3) now refuses (`figure_died cites a deed of its life`): they are rebuilt from the new rule.
- P5-04a's property check `allied_battle e<id>: c<id> has no open joined row`: a vassal (123) or protecting overlord (128) now fights as a joined ally with no alliance joined row; the test-side invariant reads only 68.

Entries: worldgen-tests-climate, -biomes, -resources, -regions, -chronology-property, -engine-worlds, -engine, -engine-r12, -peoples, -conflict, -conflict-worlds, -balance, -history-report, -timeline, -renaming, -monsters, -markers, -browser, -relations-golden, -relations, -alliances-p504a-a, -alliances-p504a-b, -alliances-property, -alliances, -figures, -depths-golden, -depths, -pantheon, -artifacts-property-a, -artifacts, -artifacts-reader, -artifacts-golden, -other; worldgen-cli-tests-passes-climate, -biomes, -resources-generate, -regions, -history-settings, -chronology, -engine, -conflict, -other. The test harness `p3_06_conflict_support.hpp` passes an `AlliancesSubsystem*` to `set_alliances` (V-R21) and installs no vassalage.

## Smoke run (seeds 0 to 19, 1024, defaults, `linux-gcc-release`)

No generate or report failure (both levels). `vassal_submitted` in 13 of 20 worlds, a rebellion in 3, a kind 40 in 3; `war_declared` median 25.5 (0.33.0 on the same seeds: 25). Seeds 12 and 19 rise from 54 and 49 wars to 90 and 64 (more late secessions after an absorption; not traced further, for calibration).
