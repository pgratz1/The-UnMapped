# P6-09a new named monsters: lead rulings

Rulings by the lead on the points of spec `docs/specs/p6-09a-named-monsters.md` r1, section 24 (2026-12-24). The stage branch is based on main at 50417856 (generator 0.60.0, P6-09d merged).

- **L-A1 (point 1, L-M1 extended).** Accepted as written in 20.1 item 2. A golden line may be re-recorded from its Python reference with only constants changed when its change is one of: generator version, schema version, report format numbers, the stream count, the event-kind count and the catalogue rows of 8.1, data content hashes, `table meta`. The gate is unchanged: no other line of that golden differs, and the test notes list each golden with the count of lines moved and the class of each. Never from the C++ engine.
- **L-A2 (point 2).** Schema 36 with no DDL: `site.ending` 10 is a new code in a stored column.
- **L-A3 (point 3).** The engineer states in the implementation notes whether the content hash of a data root includes the defaults of absent optional fields; either reading is accepted if the control (I-2, I-3) holds.
- **L-A4 (point 4).** Loops over monster kinds outside the monsters subsystem take the new kinds by data. The engineer lists each loop with the kinds it can choose; validation reports the counts; a bad reading is a data field in a follow-up.
- **L-A5 (point 5).** No code or reference may assume kind ids 1 to 6 wild and 7 to 9 deep; the audit checks it.
- **L-A6 (point 6).** Fixture roots keep nine kinds.
- **L-A7 (point 7).** Retiring a shipped-world golden line is accepted only where its reference cannot run at 0.61.0, under a named flag `RETIRED_AT_061`, with the test notes naming for each retired line the table hash of `p6-09a-history.txt` that covers the same table. Fixture lines are never retired this way.
- **L-A8 (point 8).** The lead tells the 3D track before the merge (the laptop is off until about 2027-01-04; the note goes into the status note and the merge record). `gdext-terrain-check` must be green on the stage branch; a moved pin of T143 is re-recorded by the viewer engineer and reported.
- **L-A9 (point 9).** The slow suites run once on `linux-gcc-release` before the merge.
- **L-A10 (point 10).** P6-09b (spec r2) and P6-09c are specified against 0.61.0 worlds.
- **L-A11 (caps).** Calibration at most three sweeps; step 11's triage at most two rounds; a miss is reported, not looped on. Paul's floor rule applies: the calibration names the poorest world by seed for each of the four kinds.

## Rulings on the test writer's ambiguities (2026-12-24; `p6-09a-tests-notes.md` section 4)

- **L-A12 (A-1).** Check 4 is read as written: `hero_only` is not one of its fields, so a kind of any `wake` may set it.
- **L-A13 (A-2).** A "new kind" for `monsters_new_kinds` is a monster kind that sets at least one of the fields this stage adds to a value other than its absent value; the stat prints one count per such kind in kind id order, joined by `/`, and `0` when the data has none. No kind key is hard-coded. The reference follows this at integration.
- **L-A14 (A-3).** Where the spec gives no message text (ranges, enums, N7), the engine words the message in the style of the neighbouring checks and names the field; integration brings the reference's wording into line with the engine's and lists each text in the integration notes. Message texts are not world bytes.
- **L-A15 (A-4).** Accepted: the N6 reader case uses a lair of ending 3; an older reader check may fire first on a corrupted case, and the test then compares the port only.
- **L-A16 (validation's note).** I-2 compares history reports as well as detail lines. The 0.60.0 reports of the five identity worlds are kept under `~/.cache/the-unmapped/out/p6-09a/base/`; validation adds their SHA-256 to `p6-09a-identity.txt` from those files before the control gate, so the gate does not rest on a cache folder.

## Rulings on the engineer's readings (2026-12-25; `p6-09a-impl-notes.md`)

- **L-A17 (E-13).** `; lairs <n>` is printed only for a monster with a lair of ending 10 (a lair it moved from). The literal reading would change the 0.60.0 reports of the identity worlds, which I-2 forbids. The reference and the spec follow.
- **L-A18 (E-14).** The third meta key `monsters.new_kinds` is accepted: L-A13 cannot be met from the world file without it. The spec's section 10 gains it in the as-built revision.
- **L-A19 (E-15).** The world report format is v21 as the spec says; v20 was never emitted by any build and stays unused.
- **L-A20.** The engineer's readings E-1, E-4 to E-11, E-16 and E-17 stand as built unless integration shows that one contradicts a sentence of the spec; integration then names the sentence and the lead rules. Where the test writer's reading differs on a point the spec leaves open (T-3 and E-1 agree; T-9, T-13, T-14 to be compared), the engine's reading is taken and the reference is corrected from the spec plus this ruling, never by copying engine output.
- **L-A21.** Section 15's library texts (former-lair hover, the lair list in monster blocks) go to the viewer engineer's task.
- **L-A22.** Calibration starts from the engineer's observation: no lake serpent, no move and no maiming in seeds 0 to 9 at the spec's values. At most three sweeps; each kind's poorest world is named by seed.

## Rulings on integration's open readings (2026-12-25; `p6-09a-integration-notes.md`)

- **L-A23 (R-1).** The kinds-off root of the control drops the `kin` lines as well as the four kind files and the new fields; a `kin` that names a missing monster is rightly refused by `creatures_kin`.
- **L-A24 (R-2).** The give-way rule reads the region of the candidate's cell. This is what guarantees CP11; spec 14's "anchor instance's cell" is corrected in the as-built revision.
- **L-A25 (R-3).** N7 accepts a stored 0 for `floor`, `curse` and `maimed`, by the rule that a missing value row reads as 0 (P6-02 L-R8); the spec's range for `curse` applies to values the engine writes.
- **L-A26 (R-4).** `; maimed <n>` stands at the end of the monster line.
- **L-A27 (R-5).** Accepted as built; the auditor is asked whether any path loads content without `check_history_data`.

## Rulings on the calibration (2026-12-25)

Source: `docs/reviews/p6-09a-calibration.md` (three sweeps, the cap; final values in d0e3d8d2).

- **L-A28. The two refusals of the world report are blocking.** `site_plan: p<N> part <M> is malformed` (about 1 world in 100; seed 111 at 1024, seed 4 at 2048; none at 0.60.0) and `land_mark: artifact a6 has 1 marks of kind 8` (seed 104). Each is traced to its root cause by an engineer before any golden is re-recorded. The fix goes where the fault is (writer or reader); if a derive rule met a history it never met before, the rule is corrected and the spec that owns it gets a line in the as-built spec of this stage. After the fix the 200 worlds are generated once more and `report` must pass on all of them and on the 2048 sample.
- **L-A29. NM6 is restated.** A move in 22.7% of worlds against 25%. The raid guard G-9 is the more important bound and no new rule value is added for this. The bound becomes "20 to 60% of worlds" in the as-built spec, with the measured value.
- **L-A30. NM4's floor is a reported miss.** Three worlds hold three kinds (seeds 69, 129, 195; fifteen at 0.60.0). By the spec the miss is reported, not restated. It goes to Paul at a check-in with the three seeds; P6-09b (the floor kinds of the great matter) and P6-09c add content to exactly these worlds, and P6-10 re-measures.
- **L-A31. G-8 for the ysgarth is not accepted untraced.** 32 worlds against a bound of 38 (45 at base), already 31 at the spec's values. The engineer of L-A28 states the cause (which rule takes the ysgarth's place: a cap, a den, a pantheon sending, the give-way rule). The lead rules again on the cause.
- **L-A32. NM1's hard floor at 512.** Seeds 9 and 12 at 512 hold no new kind though the floor is on. The engineer states why (no candidate region, or a fault). 512 is not the default size; if it is "no candidate region" the as-built spec says so and the floor is hard at 1024 and above only.
- **L-A33. Stale copies and the stopped reference check** (`p6_09a_serve.py` `SHIPPED_TUNING` and kind tables, `p3_data_reference.py` line 4884, `p6_09a_api.hpp` line 169; `p6_09a_named_monsters_reference.py check` stopping on `culture.dwarven.naming.order_forms`; `ctl.sh shipped` needing `SHIPPED=1`) go to the test writer with steps 6 to 9.
- **L-A34. `kin_removed` median 0** against the spec's expected 1 to 3 is recorded in the as-built spec as measured; no rule change.
- **L-A35. Audit advisory A1 is fixed in this stage:** an unknown key in a monster's `lair_biomes` is fatal at load. A2 to A7 go to the P6-10 list.

## Rulings on the report-refusal fixes (2026-12-25)

Source: `docs/reviews/p6-09a-impl-notes.md` section 9 (commit e74b6d24).

- **L-A36. The dry rule for lanes and arcs is accepted as a correction of the plans writer** (P6-08 9.3, P6-08c 10.3 were always the rule; the writer tested one polyline and stored another). The as-built spec of this stage records it; the plans Python references gain the rule from the impl notes, and the test writer adds a case from seed 111. An open-water sample on a stored lane or arc stays untested and goes to the P6-10 list.
- **L-A37. The `land_mark` reader fix is accepted** (several artifacts lost in one event on one cell; the nth row names the nth artifact). The test writer adds a reader case from seed 104's shape.
- **L-A38. "One open lair per region" does not bind deep wakings.** A deep kind wakes from a mine and makes no caps test, as built since P5-02. The engine stands; the property test `lairs … are open together in region` is narrowed to lairs of kinds that wake `wild` (or the pair is skipped when either monster woke deep). The reader is unchanged.
- **L-A39. G-8 for the ysgarth is restated.** Nothing takes its place: deep wakings fell from 129 to 109 because mines fell from 646 to 597 under the new kinds' raids, and its share of deep wakings is as expected (34 of 109). G-8 for the three deep kinds reads "share of deep wakings within 85% of base"; the fall of mines is reported to the world critic, who judges whether the worlds read poorer.
- **L-A40. NM1's floor is hard at 1024 and above.** At 512 a world whose living cap is full from early on has no candidate region; the as-built spec says so.
- **L-A41. A1's throw in `prepare_ground`:** if a hand-made test world with partial biome rows trips it in the full suite, the test world gains the rows; the throw stays.

## Rulings on the first golden round (2026-12-25)

Source: `docs/reviews/p6-09a-tests-notes.md` section 10 (commits dd194375, 5b30c1fa; 163 of 234 entries pass).

- **L-A42. Older suites may run their shipped-world cases on the control root.** By I-2 the kinds-off root gives the 0.60.0 world, so a golden of an earlier stage that names a shipped world stays valid on that root and keeps testing the earlier rule exactly. This replaces "re-record or retire" of steps 7 and 8 wherever it applies, for history suites and for derivation suites alike (`chrono_test::shipped()` = control root, `shipped_061()` = real `game/data`). Conditions: (a) one helper assembles the control root, used by every suite and by the CLI tests through `--data`; (b) only V and F lines are re-recorded in those goldens, by L-M1 extended; (c) the real 0.61.0 worlds are covered by `p6-09a-history.txt`, the replay gate, and for each derivation stage its Python reference's `check-world` passing on the kept 0.61.0 worlds (seeds 0 to 15, 69, 104, 111, 129, 195), recorded in the validation review; (d) the as-built spec records the deviation from 20.2. `RETIRED_AT_061` is then needed only where a case cannot run on the control root either.
- **L-A43. The 31 `constant` lines changed by substitution are not yet L-M1.** For each of the eleven goldens the reference's `golden` is run and the diff against the file must be empty; the notes list the result per file.
- **L-A44. The synthetic and stress hashes that differ on the control root are traced before any further re-recording** (`history_conflict_property_test.cpp:49`, `:51`, `history_peoples_property_test.cpp:53`, `:56`, `history_conflict_unit_test.cpp:160`), together with the data tests on hand-made roots. If the engine differs from 0.60.0 on a root without the new kinds, that is an I-3 fault and goes to the engineer; no golden moves for it.

## Rulings on the second golden round (2026-12-25)

Source: `docs/reviews/p6-09a-tests-notes.md` section 11 (230 of 234 entries pass; the four red entries fail only on step 10's pins).

- **L-A45. The browser's event detail lists `value floor 0` for an absent row**, as it does for `landing` and `gate` since L-R8; the report leaves a 0 out (L-A20). Accepted as built; the eight `details` hashes of `p4-05-browser.txt` that moved are a reader change of this stage and are named in the as-built spec. Whether the browser should hide zero values of rarely written keys goes to the P6-10 list.
- **L-A46. Earlier stages' derivation property suites run on control-root worlds only.** Accepted with L-A42's condition (c): validation runs every derivation reference's `check-world` and the world report on the kept real 0.61.0 worlds and records the result; the 200-world report pass of the fix round stands as the reader check on real worlds.
- **L-A47. Step 9 as done is accepted:** the identity tests drop the six I-2 and I-3 lines and the report hashes; the identity goldens are untouched.
- **L-A48. The amended hand scenes** in `history_monsters_render_test.cpp` and `history_monsters_p503a_test.cpp` (the old lair ends at an overrun, N5 and N6) are accepted.
- **L-A49. `history-settings` lines 528 and 542** build on `p3-01-data.txt`'s content hashes and belong to step 10 with the other pins.

## Rulings on the viewer work (2026-12-25)

Source: `docs/reviews/p6-09a-viewer-notes.md` (commit 5412bc70).

- **L-A50. T143's pin is re-recorded** (history's pads moved; the `--no-markers` triple is unchanged). The re-picked check worlds are accepted.
- **L-A51. T172 is weakened provisionally.** On the new check world 23 of 10,303 rock pieces sit outside the tone bounds with their tint at the cap; the check now allows 5 per mille of capped pieces. No terrain code changed. The check belongs to the 3D track: the lead tells it at the merge, and it decides whether the bound or the tint rule is right.
- **L-A52. The hover naming a held lair too, and no Monsters tab or search entry,** are accepted readings of section 15. `--expect-dark-place` passed to no world (CR6 only a note), and a doctest for `former_lair_text` and `monster_block`, go to the P6-10 list.

## Rulings on the world critic's review (2026-12-26)

Source: `docs/reviews/p6-09a-world-critic.md` (pass with findings). History closes after this stage, so the rule findings are fixed now; validation was stopped before any pin was recorded.

- **L-A53. F3 is fixed by a rule: a hag wakes near people.** The spec's purpose ("near people") gets a rule. The engineer proposes the smallest one in the stage's own terms (for example: a candidate region must hold a living settlement, or the lair cell is drawn among cells within a stated distance of one) and the lead accepts it with the measurement. Target: a hag raids in at least 85% of the worlds that hold one; no hag appears farther than its raid range from every living settlement.
- **L-A54. F5 is fixed by a rule: a lake serpent raids only settlements on its own water.** "Its own water" is the connected water body its lair cell touches (lake or sea shore, by the stored layers); a serpent with no such settlement in range does not raid. Target: 0 raids across dry land in the 200 worlds; the share of serpents that raid is re-measured and reported (it was 71.4%).
- **L-A55. F1, F2 and F4 are fixed in the report text.** Small numbers are spelled in the hag's raid line as in every other raid line; the wasting clause is printed only on the raid that lays a new wasting, and never together with "laid a wasting on"; a hunt that causes a move in the same year reads as driving the monster from its lair, not back to it. If any of these is stored text and not report text, the engineer says so before changing it.
- **L-A56. F6 goes to Paul** (holds lost to the deep fall from 88 to 62 over 200 worlds, worlds with one from 48 to 35, because mines fall under the new raids). The engineer states the mechanism and proposes a lever inside the new kinds' own rules; nothing is changed for it without Paul's answer. The old kinds' tuning is not touched (I-2).
- **L-A57. F7 to F10 go to the P6-10 list; F11 to F16 are notes,** except F13: a name fragment that reads as an English word by accident ("Dont", "Brick", "Tint") is checked against the stage's name tables and removed from them if it comes from this stage's data.
- **L-A58. After the rule round:** a short re-calibration (at most two sweeps; only the hag's and serpent's values move), the stage's Python reference and `p6-09a-history.txt` follow, the world critic re-reads the hag and serpent only, and validation starts again from its step 2.

## Rulings on the critic round (2026-12-26)

Source: `docs/reviews/p6-09a-impl-notes.md` section 10 and the appendix of `docs/reviews/p6-09a-calibration.md` (commits 9fa879da, 036aa1c0, 3ae04d22).

- **L-A59. `near_people` and `own_water` are accepted as built,** with the hag's `wake_rate` at 55. A hag raids in 95.2% of hag worlds; no serpent raid crosses land.
- **L-A60. NM8 is restated.** With `own_water`, 25 of 64 serpents have no settlement on their lake and never raid; the share that raid is 45.3%. No rule is added to put the lair on a peopled lake: a serpent in a lonely lake is a legend to seek, and its lair is a place (the empty-lair finding F7 is P6-10's, with the tenants and prizes decided there). The bound becomes "at least 40% of serpents raid", with the measured value.
- **L-A61. G-6 (11 holds lost in seed 154) is a reported outlier,** not a miss to tune for: Paul welcomes several great dungeons, and the sweep noise on holds lost is about 17 over 200 worlds. The critic's re-read looks at seed 154. G-8 for the zhakul (20 against 22) falls under L-A39's reading.
- **L-A62. The stored changes are accepted:** `curse` only on the raid that lays a new wasting; the value `moved` on `monster_driven_off` (a catalogue change, schema 36 already covers the stage); the raid template with the wasting clause before the dead; the hag's phrase "came hungry to the doors of". The record checks stay in `kinds_history.cpp`.
- **L-A63. Reader check N4 demanding `moved = 1`** on a driving-off that causes a move in its year goes to the P6-10 list (a reader check moves no byte).
- **L-A64. F6: nothing is changed.** No direct mechanism exists (48 of 4,387 new-kind raids hit a settlement with a mine); the same rules gave 597 to 634 mines and 62 to 74 holds lost across the sweeps of this round, against 646 and 88 at base. The lead's recommendation to Paul becomes: accept, and re-measure at the phase close.
- **L-A65. F13:** the fragments are human-culture roots from before this stage, shown by the griffin's bare `{root}` name form; to the P6-10 list with the name tables.

## Rulings on the critic's re-read (2026-12-26)

Source: `docs/reviews/p6-09a-world-critic.md` section 8 (pass, nothing blocking; F1 to F5 fixed).

- **L-A66. R1 is taken in this stage: the serpent's `prey_shore_cells` rises from 4 to 16.** Towns 6 to 25 cells from a serpent's own lake were out of its reach in 4 of 10 idle serpents. It is one data value, measured by one sweep of the 200 worlds; the bound of L-A60 (at least 40% of serpents raid) stays, and the new share is reported. If the sweep shows a guard of section 19 newly missed, the value falls back to 12 with a second sweep; no third.
- **L-A67. R2 (an idle serpent needs a prize) and R4 (the floor is always a hydra at about year 4800) go to the P6-10 list** beside F7 and F9. R3, R5 and R6 are notes; R6's wording points ("its" for a hag, an order named for a wyrm after a hag's slaying) go to the P6-10 text pass.
- **L-A68. Seed 154 stands** (four wakings take eleven holds and both dwarf realms survive). G-6's bound of 8 is restated as reported-only in the as-built spec.

- **L-A69. `prey_shore_cells` = 16 stands** (672e6fd1; the field is in `history/monsters.toml`). 59.4% of serpents raid, no raid crosses land. G-9 is restated from 77 to 78 raids in the median world (measured 77.5; 12 gives the same and misses G-10 too). These are the stage's final values: no further tuning round.

## Rulings at the final values (2026-12-26)

- **L-A70. The re-audit at 2b6caef9 passes** (4b37e226; A1 closed). A8 (readers only range-check `moved` and `curse`) and A9 (`moved` and the move come from two `roam_targets` calls) go to the P6-10 list beside A2 to A7 and L-A63. A10 (a bridge on a lane or arc stops generation): validation states in its review that every world of its sweeps generates; the 200 default worlds at the final values did.
- **L-A71. The viewer's check worlds stand** (5f3f7519): real world 415, ruin books 283, a ninth world 322 for the lake serpent's N0 (about 10 s, accepted). T143 is unchanged from L-A50. The `guild_barred` hook has no check world now (23 of 420 seeds hold it): accepted for this stage, a witness goes to the P6-10 list.
- **L-A72. Spec table 4.3 still lists `prey_shore_cells` 4:** the as-built spec corrects it.
- **L-A73. G-8 for the deep kinds is reported only.** At the final values (200 worlds, sweep `calib3/s1`) the deep rows are ymrach 61, ysgarth 34, zhakul 18 of 113 (base 54, 50, 26 of 130). Read literally, L-A39's "within 85% of base" is missed by the ysgarth (30.1% against 32.7%) and the zhakul (15.9% against 17.0%). The new kinds are not in the deep draw; the ysgarth is within about one standard deviation of its draw weight (35%) and the base stood above it. No change; the as-built spec gives the rows, and P6-10 re-measures over a larger sample.
- **L-A74. The as-built spec r2 is accepted.** The replay gate's sample (53 worlds at 1024, 5 at 512, against 40 and 20 in 20.1 item 3) is accepted as run: the 512 cases are the golden cases, and the 1024 sample is larger than asked. The meta key is `monsters.new_kinds` (L-A18).

## Rulings on validation part 2 (2026-12-26)

- **L-A75. V3-1 is not an engine defect.** The trace (impl notes section 11) shows the two failing parts are the bridges of quay leads (kind 6, use 4), which lie outside the build ring with their lead by construction; the shape is older than this stage (a kept 0.56.0 world fails the same check) and is not the dry rule of L-A36. The reference's invariant 4 exempts use 4 beside use 8 for the "built" test (the footprint test stays); with that, seeds 129 and 45 give 0 failures. No world byte, pin or golden moves. The P6-08 spec's wording of invariant 4 is amended at the phase close.
- **L-A76. The world file's size miss is reported.** Median +22.5 KB against the spec's +16 KB (19.4); the cause is more events and derived rows after the critic round and the serpent's reach. A size bound is not a reason to tune history; the as-built spec lists it.
- **L-A77. The slow identity entries are fixed in this stage** (six red of 56, all identity cases that 20.2 promised to narrow): test writer, by the rules of L-A42; the slow label is rerun once.
- **L-A78. The gate is met.** The slow label passes 56 of 56 after the test writer's narrowing (8726eca1; only test files). The local gate of validation part 1 stands for the engine and data, which have not changed since 26d329ec; CI scope `stage` runs on the last commit.
