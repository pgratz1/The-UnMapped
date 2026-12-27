# P6-09e matter, sides and choice: tests notes (part 1)

Test writer, 2026-12-26, from spec `docs/specs/p6-09e-matter-sides.md` r2 and `docs/reviews/p6-09e-lead-rulings.md` (L-E1 to L-E5) alone, on branch `p6/09e-matter-sides`. No engine code under `worldgen/src/derive/matter*` was read. **Part 1 is Python only: no C++ was compiled or run and `ctest` was not run** (another agent held the build slot). Every C++ file listed below is marked `NOT COMPILED` in its head.

## 1. Files

| File | What it is |
| --- | --- |
| `worldgen/tests/reference/p6_09b_matter_reference.py` | The independent reference, extended in place to the stage at 0.63.0 (spec 24, D-15): K14, K15, the wider event sets, the two score terms, the choice with its margin and the ladder's step-2 order, actors of roles 10 to 14, stances, sides with the dark side, wants, endings, voices, openers, services, courts, key reasons, links, rumours, titles, the twelve tables and 72 meta keys, reader checks GM0 to GM10, report v23 block, dossier skeleton, invariants 12 to 22, census rows MS1 to MS16. Commands: `golden`, `check-world`, `candidates [--compose]`, `sides`, `census`, `dump`, `grids`, `selfcheck` |
| `worldgen/tests/data/matter/grids.txt` | The 55 grids of 09b. Grid `base` now sets `sides_margin=0 deaths_cap=0 recent_cap=0` and both new kinds `enabled=0` (spec 24). the `expect` lines of section 4 were worked again by hand; 252 lines now |
| `worldgen/tests/data/matter/grids-sides.txt` | New: 45 grids, 156 `expect` lines, each worked by hand before the reference ran (the working is in the comments) |
| `worldgen/tests/data/matter/derive/matter.toml`, `matters/*.toml` | The fixture overlay at the spec's shipped values: 47 fields, 15 kinds (`realm_besieged.toml`, `old_enmity.toml` new; `last_refuge.toml`, `hidden_faith.toml` with the forms of 13) |
| `worldgen/tests/golden/p6-09b-matter.txt` | Re-recorded from the reference (2501 lines) |
| `worldgen/tests/golden/p6-09e-sides.txt` | New, from the reference only (2491 lines): the constants, 15 kinds, 47 fields, 72 meta keys, `MATTER_OPPOSED`, the word lists, every result line of the 45 grids, 42 reader cases, and for the nine shipped worlds the hash of each of the twelve tables, of the block and of the dossier skeleton, the ten new counts and the sides of every matter |
| `worldgen/tests/golden/p6-09e-identity.txt` | Placeholder (comments only): validation records it from 0.62.0 |
| `worldgen/tests/derive/p6_09e_checks.hpp` | C++, not compiled: constants, golden and grid access, a world's twelve tables, `stored_problems` (invariants 13 to 18, 21, 22 and the shape of 19 by an independent scan), the report lines of 18, the dossier's block headers |
| `worldgen/tests/derive/p6_09e_api.hpp` | C++, not compiled: the seam. Switch `UNMAPPED_P609E_API` is **off**; stubs; `P609E_REQUIRE_INTEGRATED()`. Part 2 writes `p6_09e_api_impl.hpp` |
| `worldgen/tests/derive/p6_09e_grid_checks.hpp` | C++, not compiled: the grid comparison and the score recomputed from a candidate's printed terms, shared by the two unit suites |
| `worldgen/tests/derive/derive_matter_p609e_test.cpp`, `_dark_unit_test.cpp`, `_unit_test.cpp`, `_golden_test.cpp`, `_property_test.cpp` | C++, not compiled: the five entries of spec 24 (suites `matter-sides`, `matter-dark-rumours-unit`, `matter-sides-unit`, `matter-sides-golden`, `matter-sides-property`, slow `matter-sides-slow`) |
| `tools/worldgen-cli/tests/cli_matter_p609e_test.cpp` | C++, not compiled: report v23, the dossier's new blocks, the `hash --detail` lines |
| `worldgen/tests/CMakeLists.txt`, `tools/worldgen-cli/tests/CMakeLists.txt` | The six sources, `SHARD` lines `matter-sides` 60, `matter-dark-rumours-unit` 20, `matter-sides-unit` 20, `matter-sides-golden` 40, `matter-sides-property` 80, `SLOW slow-matter-sides`, CLI `matter-sides` 20 |

## 2. What was run

- `grids`: 100 grids, 408 `expect` lines, 0 failures; every grid's result passes the reference's own invariants 2 to 22 and its own reader GM0 to GM10.
- The first run of `grids-sides.txt` against the reference: the hand-worked lines matched but one; the miss was a fault of the fixture (a `*` used for a title, which holds spaces), not of either reading.
- `golden --check`: both files identical on a second run. All 42 + 34 reader cases give their message on the reader base `shipped-0-512` through the reference's own reader.
- `census` on the 200 stored worlds (section 3): 0 worlds with an invariant failure (2 to 22).
- `check-world` on stored worlds 0 to 39 (reader cases on a stamped copy, invariants): see section 3, last line.
- A Python copy of the score recomputation that `p6_09e_grid_checks.hpp` does in C++: 45 candidates, 0 differences.
- The determinism lint: clean.

The stored worlds are 0.62.0 worlds of schema 37; the reference reads their history and earlier derived tables and ignores their matter tables, so its "0 differences" is against itself. The gate of spec 24 (`check-world --cli` with 0 differences against the engine on 30 worlds at 1024 and 10 at 512) is part 2's.

## 3. Census, 200 stored worlds at 1024, the spec's starting values

`python3 -B worldgen/tests/reference/p6_09b_matter_reference.py census` (output kept in `~/.cache/the-unmapped/out/p6-09e/tests/census1.txt`).

**Kinds of the great matter** (new; at 0.62.0 as stored):

| Kind | 0.63.0 start | 0.62.0 | | Kind | 0.63.0 start | 0.62.0 |
| --- | --- | --- | --- | --- | --- | --- |
| old_enmity | 148 (74%) | — | | horror_sealed | 6 | 4 |
| realm_besieged | 13 (6.5%) | — | | long_war | 5 | 7 |
| scourge | 11 | 50 | | dominion | 4 | 15 |
| last_refuge | 7 | 45 | | horror_awake | 3 | 12 |
| dark_relic | 2 | 25 | | fallen_realm | 1 | 33 |
| hoard_regalia | 0 | 4 | | hidden_faith | 0 | 5 |
| blighted_land | 0 | 0 | | | | |

173 of 200 worlds change kind. `old_enmity` has a candidate in 159 worlds and wins in 148: at base 400 it breaks MS5's 30% bound by a wide margin, and only 7 of 13 regular kinds reach 2%. This is the first knob of the calibration (base of K15), not a rule fault.

| Row | Measured | Bound | |
| --- | --- | --- | --- |
| MS1 two-sided | 200 of 200; `side_pass` 1 in 5 (2.5%); two-sided only through the dark side: 1 | 95% | met |
| MS2 endings | median 3, min 2, max 4 (2: 20 worlds, 3: 165, 4: 15) | median 3, min 2 | met |
| MS3 voices | first two sides each with a voice: 194 (97%); no voice: 0; sideless: 0 | 90% | met |
| MS4 stances | witness rows with stance 0: 51 of 668 (7%); an uncommitted realm or order: 145 (72%) | 25%, 50% | met |
| MS5 kinds | see above | | **missed** |
| MS6 recency | newest stored event older than E − 500: 7 (3.5%); oldest: seed 32 | 10% | met |
| MS7 deaths | median `n_d` 13952; scourges under 500 dead: 5; fewest: 0 (seed 21) | 5 | met, at the bound |
| MS8 keys | no key of reason 1 to 5: 0 worlds; reason 8: 171 of 830 keys (20%); by reason 561/4/0/26/27/10/31/171 | 10%, 15% | **missed** (reason 8) |
| MS9 lesser | full ones: median 2; at least one: 188 (94%); linked to matter 1: 188 of 188 | 2, 90%, 80% | met |
| MS10 state | at large 18 (9%), contained 151 (75%), unredressed 31 (15%) | each 15% | **missed** (follows from K15 at peace) |
| MS11 titles | three titles repeated ("The Marches of the Fallen Downs", "… the Forsaken Wood", "… the Grim Wood"); `title_fallback` 0 | none | **missed** (K15's third form names only a region, and region names repeat across worlds) |
| MS12 poorest | side richness median 17; poorest 10: seed 81 "Clan Kraal at Bay" (realm_besieged, unredressed; 2 sides restore/possess, 2 voices, 2 endings, 4 actors with a stance). GM12 richness poorest 16: seed 122 "Esmi the Black, Scourge of the Warrens of Nitch" (scourge, unredressed; 5 places, 7 actors, 2 keys, 5 events) | 2 endings, 1 opener | met |
| MS15 dark | great matters of kind 1, 2, 3, 5: 22; with a dark side: 13 (59%); by DARK step 1/2/3/4: 2/4/6/1; lead a cult 7, an evil realm 6; **resting on step 4 alone (L-E3): 1 (seed 133)**; with a voice 6; `unleash` in matter 1: 13 worlds (6.5%); in any matter: 106 (53%); a dark side in any matter: 130 (65%); lesser matters' dark sides by step: 22/20/107/3 | none | reported |
| MS16 rumours | no side with an opener lacks a rumour settlement; `rumour_towns` ≥ 2 in 200; median 4, min 2 (seed 5); rows per side: one 118, two 310; by source 426/310/202 | 99% | met |

Ladder: one world (seed 123, step 2, "The War for Sprayholt"). No world thin, widened or sideless. Score: median 1587, lowest 609 (seed 41). Places median 10 (min 5), actors median 8 (min 3), keys median 4 (min 2, max 6). No great dungeon tied in seeds 122, 132, 157, 160; no hook linked in seed 60.

MS13, the critic's evidence seeds: 124 "The Narrowing of Zuugh" (realm_besieged, 1362); 13 "The Old Hatred of the Keeg Mob and Clan Thrairn" (old_enmity, 1448, both sides possess); 34 "The Marches of Giant's Step" (old_enmity); 160 "The Narrowing of Ghul Camp" (realm_besieged); 14 and 125 old_enmity; 123 "The War for Sprayholt" (long_war).

`check-world` on stored worlds 0 to 39: 0 differences in all 40 (the invariants, and every reader case of both sets that fits the world gives its message through the reference's own reader on a stamped copy).

## 4. Hand expects of `grids.txt` worked again

| Grid | Line | Why (spec) |
| --- | --- | --- |
| `k06-last-refuge`, `ladder-2` | title "The Last Hearth of Cragfast" (was "The Last Days …") | 13: the forms of `last_refuge` changed; i₀ = (2 + 31·3) mod 3 = 2 |
| `lesser`, `choice-floor-next`, `choice-floor-blight` | title "The Silence of the Ashen Hand" (3 lines) | 13: form 2 of `hidden_faith` |
| `choice-floor-next`, `choice-floor-blight` | `counts … margin 30` (was 90) | 4.3: X of the K2 candidate 8:8 gains an event at its lair: n 2/2/0/100, 470 → 530 |
| `ladder-1` | `actor m1 2 role 9 3:2 e14` (was role 5) | 7.2 step 4: the lead of side 1 (VICTIM) joins before the witnesses |
| `ladder-floor-actors` | the leader is taken (was the next candidate); new lines for its fallback lead and side | 9.3: finding F-3 |
| `ladder-floor-next` | K5, floor 1 (was K13, floor 4) | the same |
| `keys` | key 4 is the bound 10:4, the great key is key 5 | 14.2: `keys_bound_max` 4 |

Spec 24 says the three settings of grid `base` make "every hand-worked `expect` line on score and choice" stand. Two lines on the margin did not, because 4.3 widens the event set of a K2 candidate whatever the tuning (F-4).

## 5. Findings

| # | Finding | Kind |
| --- | --- | --- |
| F-1 | **The fallback side's ending.** 10.2 says the fallback side "adds no ending of its own", while GM9 asks that every side's `ending` has `side` = that side (or an earlier one with the same outcome, object and gainer) and the gainer column of 10.2 gives the lead. The reference stores the side's `ending` as the kind's first extra ending (its want; `side` 0, gainer 0) and exempts a side of rule 10 from that GM9 clause (T-14). The engine will differ if it reads either sentence the other way. | spec fault, lead to rule |
| F-2 | **Stance 8 of an order sworn to the heart's settlement** when the heart is a site: the sworn object is no actor, key, subject or heart entity, so GM9's `toward` clause would fail. The reference stores `toward` as the heart entity (T-12). | spec fault, minor |
| F-3 | **The actors term of the floor test can no longer fail in a world with a live realm**: rule 10 gives every matter without an opener a live realm as lead, which is an actor. Two grids of 09b lost their premise (section 4); step 4 of the ladder stays covered by `ladder-floor-delve` and `ladder-4`. | consequence, for the record |
| F-4 | Spec 24's claim about grid `base` (section 4) is not exact: 4.3 moves two margin lines. | spec text |
| F-5 | **`monster.status` 2 (asleep) is the usual state of a living monster at E** (spec 28 item 11 asked): the status codes are read as 1 awake, 2 asleep, 3 slain, 4 died from the order of the words in P6-09a 18 (T-29); the 200 worlds store 91 monsters of status 1 and 749 of status 2. So a K5 dark side wants `unleash` in 9 of 9 great matters of kind `scourge` that have one, also where the matter's state is "at large" or "unredressed"; `keep` for an awake scourge is the rare case, the reverse of what 28.11 expects. `unleash` is in some matter of 53% of worlds. | fact, lead and critic to judge |
| F-6 | **`sides_margin` 0 does not give the 0.62.0 choice on a score tie**: 6.2's S(p) ≥ S(p₀) − 0 lets a two-sided candidate of equal score pass a one-sided p₀. The reference follows the formula (T-4). | spec text, minor |
| F-7 | Calibration misses at the starting values: MS5, MS8, MS10, MS11 (section 3). | validation |
| F-8 | **A lead can be the "ally of" the lead it opposes.** Stance (8) and side (9.2) are computed apart for a lead: seed 21, "The Shut Gate of Nammdou's Delving": realm 5 leads the side that would reopen and its stance is `ally of` realm 1, which leads the side that would keep the seal. True to the record on both counts, but the dossier line reads oddly. | for the lead and the critic |
| F-9 | GM9 and GM10 run before GM5, so a corruption meant for GM5 that changes the subject or the kind is reported by GM9 (`toward`) or GM10 (kind of a dark side) in a world with such rows. The reader case `GM5-live-realm` fits the reader base; elsewhere it is skipped by its `needs` query. | test note |
| F-10 | The reader case `GM2-row` of 09b deleted kind 13; with fifteen rows the first row out of place is then k14 and the message is not determined by the spec (the missing id or the found one). The case now deletes kind 15. | test note |
| F-11 | The DARK step is not stored (L-E3 asks for the step-4 count): the grids' `dark m<id> step …` lines can be compared with the engine only if the candidate seam exposes the step; otherwise only the reference's census can count step 4. | for the engineer |

**Facts not stored as the spec says:** none that blocks a rule; every rule of 4 to 13 was computable from the stored tables of a 0.62.0 world. Spec 28 item 6: the giver types of `quest_hook` stored in the 200 worlds are 3 (1425 hooks), 4 (3343), 6 (47) and 7 (724). Item 11: see F-5. The DARK step is not stored (F-11). Item 13: a form-1 place is matched to a rumour settlement through its site's `settlement`.

## 6. Readings

Where the spec is open the reference takes these; **bold** ones change stored rows in default worlds and want the lead's ruling.

| # | Section | Reading |
| --- | --- | --- |
| T-1 | 4.1 | A loss event counts for X, the defining event and the threat even when its town was retaken; only U filters by the town's state at E |
| T-3 | 4.2 | K15 is excluded by a K8 candidate built under the thresholds in use (shipped or relaxed), and only when kind 8 is enabled |
| T-2 | 6.2 | P is the eligible candidates that pass the floor test, in the total order; a two-sided candidate that fails the floor test is never taken; with no candidate passing, the first eligible one is widened (L-B3) and `side_pass` is 0 |
| T-4 | 6.2 | The margin test is S(p) ≥ S(p₀) − `sides_margin`, also at margin 0 (F-6) |
| T-5 | 6.3 | On ladder step 2 the candidates with events of two distinct years come first, each group in the total order |
| **T-6** | 9.1, 9.2 | "X; else Y" in a line of 9.2 and "the first of" in SUCCESSOR and CLAIM: an alternative that gives no usable lead (none, not live, ended, dead, already a lead, in Z) is passed over and the next is tried. (K2 line 2: the realm that sealed is already the keeper's lead, so K2's heir is tried.) |
| T-7 | 9.2 | K1: "in state 3" binds CLAIM only, SHIELD runs in both states. K5 with a hold and no live heir: the line is skipped (no fall to VICTIM) |
| T-8 | 9.1 | SUCCESSOR's third alternative needs at least one standing settlement owned |
| **T-9** | 7.2 step 7 | The holder is the live owner of the heart's standing settlement, else the live realm of the open control row of the heart's region. When it is a side lead it has role 9 (step 4 comes first); stance test 8 still sees it as the holder |
| T-10 | 9.5 | The side of q for stances 9, 10, 1 and 5 is q's side as evaluated so far (leads first, then actor order); 0 when q has none yet |
| T-11 | 8 | Targets are the side leads in side order, then the role-1 actors; the tests run 1 to 7 in table order, each over all targets, then test 8 |
| T-12 | 8 | Stance 8 of an order sworn to the heart's settlement or site: `toward` is the heart entity (F-2) |
| T-13 | 11.1 | The voice of a figure lead is the lead's own actor row (no stance 9 toward itself); an existing actor that is the voice of another lead gets stance 9; a figure that already speaks for an earlier side is not a voice again |
| **T-14** | 9.3, 10.2 | The fallback side's `ending` is the kind's first extra ending (F-1) |
| T-15 | 10.2 | recover and possess: the loser is H(X) when it is non-zero and not the lead, else Opp |
| T-16 | 10.2 | `unleash` with no opposed side: the loser is the first live realm of V in ascending id, else none |
| **T-17** | 12.5 | A source-2 (border) settlement equal to the side's source-1 settlement is not stored a second time and no next-nearest is taken; so 118 of 428 sides have one row |
| T-18 | 12.2 | Key reason 2: the latest `artifact_taken` whose `from` is an actor of steps 1 to 7. Reason 6: the item's site equals the site of a place of a listed role, else its settlement equals such a place's settlement |
| T-19 | 12.2 | A great key near the heart (tie 3) is taken only while the keys are below `keys_floor`; among a structure's items those with a reason 1 to 6 come first |
| T-20 | 9.3, 7 | Widened actors (09b 7.2) get stance 0, side 0, want 0; sides, endings and rumours are those computed before the widening |
| T-21 | 12.4 | Tie 3 is not stored for an artifact that tie 1 already links; tie 5 names the lead of the earlier side whose pair test (1 to 5) holds |
| T-22 | 16 | GM9 and GM10 report the first failing clause in the order of the spec's sentence, each clause over all rows; a side of rule 10 is exempt from the ending clause (F-1) |
| T-23 | 17 | Want 0 reads "none", stance 0 reads "" |
| T-28 | 17 | The words of side rules and link ties are not fixed by the spec; the reference prints codes and the golden holds no word list for them |
| T-25 | 18 | Every block header of the dossier is printed, also with no row (`crosses:` for matter 1 with no link) |
| T-26 | 13 | The genitive rule counts the occurrences of " of " in the filled text; the second walk drops only that rule |
| T-27 | 9.4 | `matter_opposed(a, b)` is the table of twenty pairs plus recover, restore and possess each against itself; objects are compared by the equivalence of 0 |
| **T-29** | 0, 9.6 | Asleep is `monster.status` 2 (F-5); the engineer confirms the code |
| T-24 | 12.5 | The court of a figure lead is the seat of its realm when live; a cult's court is its open seat, else its hidden town of the largest population |

## 7. What waits for part 2 (compile and run)

1. Compile the eight new C++ files; write `p6_09e_api_impl.hpp` against the real API; define `UNMAPPED_P609E_API` in `p6_09e_api.hpp` and in `cli_matter_p609e_test.cpp`.
2. **The 09b tests need their pass.** `p6_09b_checks.hpp` still holds 0.62.0's constants (13 kinds, 31 fields, 8 tables, 15 counts, version, schema, report header) and its grid parser does not know the new tuning fields that `grids.txt`'s `base` now sets, nor the new result lines (`candx`, `stance`, `reason`, `side`, `ending`, `rumour`, `counts2`) and world lines of the re-recorded `p6-09b-matter.txt` (11 witnesses become 10 great + 1 ladder + 3 lesser). **Until that pass the six 09b entries fail on this branch**; the branch must not be merged into a tree that builds before part 2.
3. A reader case may hold several SQL statements separated by `"; "` (`copy_of` in `derive_matter_p609e_test.cpp` splits them): check against `execute_on_file`.
4. The gate of spec 24: `check-world --cli` with 0 differences on 30 worlds at 1024 and 10 at 512, then `golden --check`.
5. After calibration, validation re-derives the witness seeds with `census`, re-records both goldens with `golden`, adds the `sides_witness <what> <seed>` lines the slow case reads, and records `p6-09e-identity.txt`.

## 8. Not covered

- Fixture families of spec 24 not written: `ladder-2-years`, `x-wider` per line of 4.3 (K2 is covered through `grids.txt`, K8 through `k15-k8`), `actors-new` caps, stances 2 (sheltering) and the three clauses of an aggrieved vassal apart (one clause is in `sides-k09`), `sides-k03`, `-k04`, `-k06`, `-k07`, `-k10` to `-k13` as grids of their own (their lines run in the old grids and in 200 worlds but have no hand-worked expect), `sideless`, `sides_max`, `dark-k05` awake and asleep, the tie-breaks of DARK, the loser of `unleash` by its second clause, a region court, a ruined seat, `endings_max`, `keys-reason` 2 to 7, link ties 3 to 5, voices of a figure lead and of a god. The `opposed` table is checked as a whole in the golden and in `derive_matter_p609e_test.cpp`, not by grids.
- Invariants 12, 19 and 20 in full are the reference's `check-world` and the reader's GM6 and GM7, not the C++ scan.
- MS13 and MS14 beyond the lines above, the cost bounds of 23 and the two hash cases are validation's.

---

# Part 2: compile, run and the comparison with the engine

Test writer, 2026-12-27, on the engine of commits e8b28324 and d87b7468 (generator 0.63.0, schema 38), preset `linux-gcc-release` only. Logs in `~/.cache/the-unmapped/out/p6-09e/tests2/`. No engine code, shipped data or world pin was changed; no golden was recorded from the engine.

## 9. What was done

| File | Change |
| --- | --- |
| `worldgen/tests/derive/p6_09e_api_impl.hpp` | New: the seam of `p6_09e_api.hpp` against the API as built. The grid world of `grids-sides.txt` is built by the 09b builder (one `MatterInput` builder for both grid files); `tables` is counted from `DDL_STATEMENTS`; the DARK step is not exposed by the stage, so the `dark` lines are left out of the comparison (F-11) |
| `p6_09e_api.hpp`, `cli_matter_p609e_test.cpp` | `UNMAPPED_P609E_API` switched on |
| `p6_09b_checks.hpp` | Brought to 0.63.0: version, schema 38 and its refusal, report v23, 15 kinds with the forms of 13, 47 fields, 25 counts (`count_names_09b`, `count_names_09e`), 72 meta keys, 12 tables with their columns, the words of roles 10 to 14 and place 8, the 45-line block of 18, the dossier's new headers, the code ranges, the floor test counting actors other than voices, `parse_grids(path)` |
| `p6_09b_api.hpp`, `p6_09b_api_impl.hpp` | Version 0.63.0; the 47 fields; the added grid record fields (`founding_event`, `status`, `founder`, `occasion`, `civ`, `figure`, `radius`, `racerel`); `grid_lines_of` prints the lines in the reference's order (`candx`, `stance`, `reason`, `side`, `ending`, `link`, `rumour`, `counts2`); the index lines carry every column of `matter_actor` and `matter_key` |
| The four `derive_matter_p609b_*_test.cpp`, `cli_matter_p609b_test.cpp` | The numbers of 0.63.0; the score recomputed with the two new terms from the `candx` lines; the witnesses of the re-recorded golden (ten great, one ladder, three lesser); role sets as subsets; `dark` lines not compared |
| `derive_matter_p609e_test.cpp` | The load-check case holds the definition and the text, not the spec's prefix (P-4) |
| `derive_sky_p608d_property_test.cpp`, `p6_04_property_common.hpp` | The only two older identity filters that list the matter tables by name instead of the prefix `table matter`: the four new tables added. Every other older filter uses the prefix and needs nothing |
| `p6_09b_matter_reference.py` | `RECORDED_DOSSIER` emptied (the nine hashes of 0.62.0 are stale); `golden --check`: both files identical to the committed ones; `grids`: 100 grids, 408 expect lines, 0 failures |

No `CMakeLists.txt` change was needed: part 1's `SHARD` lines stand and both partition checks pass. The part-1 C++ compiled without a change to its logic (`-Werror`, GCC 15).

**Not done, outside the brief:** the older suites that pin the whole schema or the report header and so are red at 0.63.0 whatever this stage's tests say (`p0_04_reference.hpp` DDL and empty-table hashes, `inspect_hashes_test.cpp`, `db_writer_reader_test.cpp`, `stages_biomes_golden_test.cpp` table list, `history_chronology_schema_test.cpp`, the `# worldgen report v22` strings of the inspect tests, the pins of `stages_pipeline_test.cpp` and `db_determinism_test.cpp`, the world pins). The engineer's commits touched no test. They were not run here (the brief forbids the full suite); someone must bring them to schema 38 by L-M1 before the gate.

## 10. `check-world --cli`, reference against engine

50 worlds of the built CLI: seeds 0 to 39 at 1024 and seeds 0 to 9 at 512.

| | 1024 (40) | 512 (10) |
| --- | --- | --- |
| 0 differences | 23 | 5 |
| differ only by P-1 (loser of recover or possess) | 14 | 3 |
| differ only by P-2 (stance of a voice that already was an actor) | 3 (seeds 5, 16, 37) | 1 (seed 8) |
| differ only by P-3 (key reason 6) | 0 | 1 (seed 2) |

Every difference line in the 50 worlds is one of those three; no other table, row, meta key, report line or dossier header differs (the `reader:` line and the report block line of a world follow from its row). So the engineer's readings I-2, I-4, I-6 to I-8 and I-11 to I-14 give the reference's rows in these worlds; I-9 and I-10 were not exercised (no side of rule 10 in 40 worlds).

**The dark sides agree.** Part 1's "13 of 22 great matters of kinds 1, 2, 3, 5 have a dark side" and the engineer's "`dark` 0 in 20 worlds" do not conflict: in seeds 0 to 19 no great matter is of kind 1, 2, 3 or 5 (old_enmity 16, long_war 2, realm_besieged 2). In seeds 20 to 39 two are: seed 21 (horror_sealed) has `dark` 1 and four sides, seed 31 (horror_awake) has `dark` 0 and three sides, both as the reference computes. The 40 worlds store 38 sides of rule 11 over all matters, row for row the reference's. Kinds of the great matter in the 40: old_enmity 30, realm_besieged 3, last_refuge 2, long_war 2, horror_awake 1, horror_sealed 1, dominion 1.

## 11. Points for the lead (the spec allows both readings; reference and engine differ)

| # | Section | Reference | Engine | What each gives |
| --- | --- | --- | --- | --- |
| P-1 | 10.2, loser of `recover X` and `possess X`: "H(X) when it is not the lead, else Opp" | T-15: H(X) when it is non-zero and not the lead, else Opp | `matter_sides.cpp` `compose_endings`: H(X) when it differs from the lead, also when H(X) is 0 | When nobody holds X (a region with no open control row, an artifact whose holding is of state 4 to 6, and always when X is a realm, as in K14's `possess (3, c)`) the reference names the opposed lead as loser, the engine stores no loser. 28 ending rows in 14 of 40 worlds; 13 grids; one hand-worked `expect` line (`k14-besieged`). With the engine's reading K14's "possess the realm" never has a loser |
| P-2 | 8, "A voice: 9, toward its lead" for a figure that is already an actor in another role (a bearer who rules the lead realm) | T-13: the defined term of 0 ("the living figure who speaks for a lead"): stance 9, and by 9.5 its lead's side, want and ending | I-5: only rows of role 10 get stance 9; the figure runs the pair tests, finds none and is stored with stance 0, side 0, want 0 | Seed 5 at 1024, matter 2: figure 135, bearer and ruler of realm 3, which leads side 1: reference `side 1, speaks for (3, 3), keep (10, 7)`; engine all 0, while `matter_side.voice` of side 1 names that same row. 4 of 50 worlds, 8 grids. My recommendation: the reference's reading, since the row is the side's stored voice |
| P-3 | 12.2 reason 6, "its location's site or settlement is a place of the matter of role 1, 3, 6, 7 or 8" | T-18: the item's site equals a place's site, else its settlement equals the `settlement` of any such place row | I-11: a form-1 place is matched by site only, a form-2 place by settlement | Seed 2 at 512, key 3 (prize 7 at site 26 of settlement 23; place 5 is the scar site 74 of settlement 23): reference reason 6 → (4, 23), engine reason 8. 1 of 50 worlds |
| P-4 | 14.2, the message `data: derive.matter: endings_max below sides_max` | the spec's text | `check 'matter_endings' failed for 'derive.matter': endings_max below sides_max` (the loader's form for every check; the CLI prints it after `derive/matter.toml:1:1: error: `) | Spec text to correct at the as-built revision; the test holds the definition and the text only |

The goldens were left as the reference writes them. Once P-1 to P-3 are ruled, either the reference changes (one line each: `ending_row`, `actor_stance`, `key_reason`) and both goldens are re-derived with `golden`, or the engine changes; the red entries of section 13 then turn green with no other work that these runs show.

## 12. Defects of the engine (not changed)

| # | Where | Expected (spec) | Observed |
| --- | --- | --- | --- |
| D-1 | `matter_want_word(0)` (`inspect/matter_index.cpp`) | 10.1's table: want 0 reads `none` (golden `words want`) | `""` |
| D-2 | Reader, corrupt copy of seed 0 at 512: `UPDATE matter_side SET want = 12` on the first side of matter 1 whose rule is not 11 (case `GM10-want-12`) | 16: GM3 checks codes in range (12 is a want code, invariant 14: "1 to 10 or 12"); "a want or outcome 12 occurs only on that side" is GM10's: `matter_side: m1 breaks the dark side` | `matter_side: m1 is out of place`: GM3 (`matter_checks.cpp` line 153) ties want 12 to rule 11, so GM10's clause on a side's want can never be the first error |

## 13. CTest entries (`ctest -R 'matter|partition' -LE slow`, `linux-gcc-release`)

Build round 2 of 6 (`linux-gcc-release`, `ctest -R 'matter|partition' -LE slow -j 3`), 13 entries, 7 green and 6 red. No golden was changed to reach this.

| CTest entry | Result | What is red and why |
|---|---|---|
| `worldgen-tests-matter` | green (31.8 s) | |
| `worldgen-tests-matter-property` | green (118.9 s) | |
| `worldgen-tests-matter-sides-property` | green (111.2 s) | |
| `worldgen-cli-tests-matter` | green (25.0 s) | |
| `worldgen-cli-tests-matter-sides` | green (21.8 s) | |
| `worldgen-tests-partition` | green | |
| `worldgen-cli-tests-partition` | green | |
| `worldgen-tests-matter-sides` | red | two cases: the want words (D-1) and the reader case GM10-want-12 (D-2) |
| `worldgen-tests-matter-unit` | red | 11 grids, ending and stance lines only: `k03-dark-relic`, `k08-long-war`, `k09-bearer-117`, `k09-bearer-118`, `keys`, `keys-floor`, `keys-short`, `titles-all`, `titles-fallback`, `titles-skip`, `titles-wrap` (P-1, P-2) |
| `worldgen-tests-matter-sides-unit` | red | 6 grids: `k14-besieged`, `k14-short`, `k14-share`, `k14-secession` (P-1), `stance-ally`, `stance-refused` (P-2) |
| `worldgen-tests-matter-dark-rumours-unit` | red | 3 grids: `dark-k03` (P-2), `rumours-0`, `rumours-1` (P-1) |
| `worldgen-tests-matter-golden` | red | shipped seed 1 at 512: `matter_ending` (P-1); seed 2 at 512: `matter_key` and the report block (P-3) |
| `worldgen-tests-matter-sides-golden` | red | the same two worlds for the same reasons |

Every red line is one of P-1, P-2, P-3, D-1 or D-2; an offline comparison of all grid lines of the engine and the two goldens shows no other class of difference. The six entries turn green when the lead rules on P-1 to P-3 (the side that loses a ruling is changed: the reference and its goldens by the test writer, the engine by the engineer) and D-1 and D-2 are fixed in the engine. Four build rounds were left unused.

Slow suites, the other presets, MSVC and the full suite were not run (the brief). The 09b identity case against 0.61.0 and the 09e determinism case (threads 1 and 4, second run) are in the green property entries. `p6-09e-identity.txt` is still a placeholder, so the 09e identity case reports and compares nothing until validation records it.

# Part 3: after calibration

Test writer, 2026-12-27, on head 93672dad (calibration 49fdac7d, lead rulings L-E20 to L-E25), preset `linux-gcc-release` only. Logs in `~/.cache/the-unmapped/out/p6-09e/tests3/`. No engine code, shipped data, world pin or dossier hash was changed; no golden was recorded from the engine.

## 14. What was done

| File | Change |
| --- | --- |
| `worldgen/tests/reference/p6_09b_matter_reference.py` | `KINDS` holds the thirteen calibrated bases (the reference's copy of the shipped values; nothing else in it held one). `SWEEP` is the calibration's 200 worlds (`p6-09e/calib/final`). `WITNESS_SEEDS` is one seed per regular kind in kind order (L-E25, the widest margin); `LESSER_WITNESSES` is empty; new `SIDES_WITNESSES` with `sides_witness_ok` and `sides_witness_lines`. `golden` now stops if a listed witness is not what it is listed as (kind, floor, not thin, not widened, and each `sides_witness` claim) |
| `worldgen/tests/golden/p6-09b-matter.txt`, `p6-09e-sides.txt` | Re-derived with `golden` (2501 and 2508 lines). Moved: the `kind` lines, the base inside the seven `data` lines, the `witness` lines, the `world` lines of the nine shipped worlds; `witness_lesser` lines gone; twelve `sides_witness` lines new. **No `grid`, `reader`, `field`, `ddl`, `words` or `constant` line moved.** `golden --check`: both identical |
| `worldgen/tests/data/matter/grids.txt`, `grids-sides.txt` | Grid `base` and grid `sb` set every base to the value the hand arithmetic was worked with (ten and thirteen `kind key=... base=...` lines; the precedent of 09b's calibration). `grids`: 100 grids, 408 expect lines, 0 failures, and no result line changed |
| `worldgen/tests/data/matter/matters/*.toml` | The thirteen bases follow the shipped values (see 15) |
| `derive/p6_09b_checks.hpp` | `kinds()`: the thirteen bases |
| `derive/derive_matter_p609e_test.cpp` | The two `kind` prefixes of K14 and K15 carry bases 540 and 100 |
| `derive/derive_matter_p609b_golden_test.cpp` | The witness list is the thirteen seeds and 123; the great witnesses are the regular kinds, in kind order; the last is the ladder world (`long_war`, floor 2); no lesser witness |
| `derive/derive_matter_p609b_property_test.cpp` | Fourteen witness worlds; the lesser-witness loop stays, with no line to run on |
| `derive/derive_matter_p609e_property_test.cpp` | Slow suite: a new case on the golden's witness list, and the witness case rewritten (17) |

## 15. The fixture root's kind files

`worldgen/tests/data/matter/matters/*.toml` follow the shipped values (as after 09b's calibration). Their only reader is the case "the fixture overlay holds the fifteen kinds and the forty-seven fields with the spec's values", which compares them with `kinds()`, the test writer's copy of the shipped data; no grid reads them. The values the hand arithmetic needs are kept where it is used, in the two base grids. A fixture root at the starting values would have pinned nothing that the grids do not already pin.

## 16. Witness seeds (reference values on the calibration's worlds; the engine gives every line)

| Kind | Seed | Score | Title |
| --- | --- | --- | --- |
| `horror_awake` | 31 | 1594 | The Loss of the Coils of Khuliki |
| `horror_sealed` | 165 | 1349 | The Shut Gate of Gird's Delving |
| `dark_relic` | 22 | 1630 | The Curse on the Realm of Ollithiell |
| `hoard_regalia` | 164 | 1521 | The Hoard of Ash'shul's Wallow |
| `scourge` | 137 | 1173 | Liendmo the Black, Scourge of the Kingdom of Huldsord |
| `last_refuge` | 51 | 1662 | The Twilight of the Realm of Ithimas |
| `fallen_realm` | 168 | 1469 | The Ashes of Greeg Hole |
| `long_war` | 110 | 1756 | The Long War of the Aakh'krol Horde and the Realm of Aennitha |
| `dominion` | 56 | 1910 | The Dominion of Slakreegg Hole |
| `hidden_faith` | 167 | 1476 | The Silence of the Starward Circle of Ag'shaakh |
| `blighted_land` | 10 | 1461 | The Blight on the Forsaken Wood |
| `realm_besieged` | 55 | 1770 | The Gnunk Mob at Bay |
| `old_enmity` | 14 | 1403 | The Old Hatred of the Grotch Mob and the House of Notholl |
| ladder, step 2 | 123 | 1703 | The War for Sprayholt (`long_war`) |

No lesser-matter witness is left: every regular kind is a great matter now, and the lesser `blighted_land` of seed 19 stores five events at 0.63.0, so the old L-B14 line (a lesser blight with fewer than three events) has no world among the witnesses. The general check behind it (a stored matter with fewer than three events is a lesser matter) still runs on every world of `-matter-property` and every witness.

## 17. The `sides_witness` lines (`p6-09e-sides.txt`) and their case

`sides_witness <what> <seed> kind <key> floor side_pass sides endings voices dark rumours rumour_towns places keys events score title`. The case generates each world, runs the default-world checks (invariants 13 to 22, the reader, the hard floors), compares every value of the line with the stored rows and meta keys, and checks the line's own claim.

| What | Seed | Claim checked on the engine's world |
| --- | --- | --- |
| `realm_besieged`, `old_enmity` | 55, 14 | the kind of the great matter |
| `rule_3`, `rule_4`, `rule_5` | 22, 137, 10 | a side of that rule on the great matter (seeds shared with the kind witnesses) |
| `rule_11`, `unleash` | 21 | a dark side on the great matter (`horror_sealed`, four sides, four voices), `matter.dark` 1, an `unleash` ending |
| `dark_step_4` | 133 | a dark side and `side_pass` 1 (the DARK step itself is the reference's; the engine does not expose it, F-11) |
| `side_pass` | 95 | `matter.side_pass` 1, two-sided |
| `rumour_rich` | 104 | nine settlements hear of the great matter (at least 8 required), nine rows |
| `ladder` | 123 | floor 2 |
| `poorest` | 87 | the floor case: "The Twilight of the Dald League", 2 sides, 2 voices, 2 endings, 7 places, 2 keys, 4 events (sum 19); not thin, not widened, two-sided, each side with a voice and an opener, 4 rumour settlements |

Not witnessed, because no world of the 200 holds one: a one-sided great matter, and a side of rule 10 (L-E23; grids only). The case asserts that the golden has no line for either, so a later calibration that produces one must add it.

## 18. Runs

- `golden --check`: both files identical. `grids`: 0 failures. `selfcheck`: 0 failures.
- `check-world --cli` on the 19 witness worlds of `calib/final` (31, 165, 22, 164, 137, 51, 168, 110, 56, 167, 10, 55, 14, 123, 21, 133, 95, 104, 87): **0 differences in 19 of 19**.
- One build round of four. `ctest -R 'matter|partition' -j 3`: **15 of 15 passed**, the two slow entries among them (`worldgen-tests-slow-matter` 500 s for 18 worlds at 1024, `worldgen-tests-slow-matter-sides` 415 s; limit 1800 s each).

## 19. Left open

- The nine `dossier` lines stay `PENDING-VALIDATION`; the world pins, `p3-01-data.txt` and `p6-09e-identity.txt` are validation's.
- Other presets, MSVC and the rest of the suite were not run (the brief).
- The slow entries grew by about two minutes each; on `windows-msvc-debug` they should be watched at the phase close.

# Part 4: round 2 (spec r3)

Test writer, 2026-12-27, from spec `docs/specs/p6-09e-matter-sides.md` r3 (head c8b8d73c), `docs/reviews/p6-09e-lead-rulings.md` L-E26 to L-E30 and the critic's review alone. Python and test sources only: **no C++ was compiled and no test was run**; the engine's r3 code was not read. Generator 0.63.0, schema 38: neither changes.

## 20. Files

| File | What changed |
| --- | --- |
| `worldgen/tests/reference/p6_09b_matter_reference.py` | r3 in place: R(p), parted, K(a), allied, co-leads (0); W of a last refuge (4.3.1); caster-out (9.2.1); merge and guard (9.2.2); routes and bars (9.5, 9.5.1); wants as nine rows (10.1); advocates (10.3, step 10); borrowed voice and its court (11.1.1, 12.1); GM9's loser clause; W5 in the dossier skeleton; `invariants_r3` (23 to 27, a second implementation of R, parted, K and the clauses); census rows MS17 to MS22 and invariant 28 (`census --old <round 1 reference>`); `r3_witness` lines; reader case `GM9-loser` |
| `worldgen/tests/data/matter/grids-sides.txt` | 75 new grids under the head "Round 2", each with hand-worked comments; one line of `dark-k01` worked again |
| `worldgen/tests/golden/p6-09e-sides.txt`, `p6-09b-matter.txt` | re-derived by `golden`; `golden --check` identical |
| `worldgen/tests/derive/derive_matter_p609e_r3_unit_test.cpp` | new, suite `matter-sides-r3-unit`: the round 2 grids (engine against golden), and seven cases that need no stage and hold the reference's `bar`, `colead`, `guard`, `advocate`, `borrow`, `k6step` lines against the stored lines of the same grid |
| `worldgen/tests/derive/derive_matter_p609e_r3_property_test.cpp` | new, suites `matter-sides-r3-property` (seeds 0 to 9 at 512: invariants 23 to 27, `co_leads`, invariant 9 without step 10, the witness list) and `matter-sides-r3-slow` (the twelve witness worlds at 1024) |
| `worldgen/tests/derive/p6_09e_r3_checks.hpp` | new: the independent scan (reads `event`, `event_participant`, `event_kind_role`, `relation`, `civilization`, `figure`, `faction`, `artifact_holding` and the stored matter rows; no stage code) |
| `p6_09e_grid_checks.hpp`, `p6_09e_api.hpp`, `p6_09e_api_impl.hpp`, `derive_matter_p609e_unit_test.cpp`, `derive_matter_p609e_property_test.cpp` | `is_r3`, `r3_diagnostic` (the six diagnostic prefixes are left out of the engine comparison, as `dark` is); `p609eapi::co_leads(path)` from `MatterSide::co_leads`; the round 1 unit loop skips the round 2 grids; the `poorest` witness |
| `worldgen/tests/CMakeLists.txt` | two sources; `SHARD matter-sides-r3-unit`, `SHARD matter-sides-r3-property`, `SLOW slow-matter-sides-r3` |

## 21. Readings of r3 (the spec's own R3-1 to R3-9 first)

Checked on the stored worlds (seed 70 and 40 sampled worlds):

- **R3-1 holds.** Seed 70's 1,830 dead are `loser_dead` of event 1149, `battle_led` (85), year 5090: winner realm 7 (the Dreetgnazz Horde), loser realm 1 (the Court of Osmiell), `loser_allies` realms 5 and 8. It is an event of X, so the Court is in V+ as `loser`. Not in V+: the `loser_allies`; realm 8 still stands on the dark side.
- **R3-6 holds.** Kind 130 `faith_changed` has roles civilization, faction, god, former, former_god, site; in 9 events of 40 worlds the `faction`'s god is the `god` role. Kind 107 has faction, god, civilization, site. For the lead: relation kinds `cult_in` and `faith_of` (faction to realm) are stored (48 rows in seed 70), while 11.1.1 says no host relation is stored for a cult; row 4 was written from the events as the spec says.
- R3-3, R3-4, R3-5, R3-7, R3-8: the role names are those of the stored catalogue (125 rebel/overlord, 126 vassal/overlord, 112 artifact/taker/from, 115 artifact/civilization, 119 artifact/civilization, 120 civilization/ruler/artifact, 136 with artifact and monster, 28 `parties`). R3-2 and R3-9 need no check.

New readings (the numbering continues part 3):

- **T-30.** 4.3.1 says the score reads X alone and "every other rule" X u W. The order of candidates in the ladder's step 2 (6.3) is read on X too, like the score, so that no world changes its matter through W (D-30). The floor test reads X u W (seed 86, section 24).
- **T-31.** The `matter` row's origin event is the smallest event of X u W.
- **T-32.** In 4.3.1 a cap ("at most two", "at most four") counts events taken; an event already held is passed over and does not count.
- **T-33.** 10.1 rows 2 and 3 use R(p) as written, so a dead figure of the freed or caster-out realm gets a want (seed 70: the fallen bearer 6:86 of realm 7 "wants destroy"). 7 rows in 200 worlds. If a dead figure should want nothing, row 2 and 3 need "a realm, or an order" in place of R(p).
- **T-34.** Row 4 of 11.1.1 names one realm (the latest event about the cult decides); when its ruler is dead or already a voice no other realm is tried.
- **T-35.** A co-lead that is also the stored voice of its side has the voice's stance (9): the voice rule of 8 comes first.
- **T-36.** See F-12.

## 22. Spec faults and points for the lead

- **F-12 (10.3, blocks the rule as written).** "p is no actor, and evaluated as an actor ... it has side 0 and want 0" cannot hold for the candidates the table lists: 10.1 row 7 gives the refused realm `reconcile`, row 8 the realm trading with both, row 6 the hunter `destroy`, row 3 the caster-out `destroy`. Read literally step 10 adds no row in any world or fixture. **Reading T-36:** a non-actor qualifies when its side is 0 and its want by 10.1 is 0 or is the ending's outcome and object. The engine may have read it literally: compare `adv-added`, `adv-trade`, `adv-hunt-order`, `adv-hunt-realm`, `adv-cast-out` first.
- **F-13 (9.5.1, seed 187).** The witness table of 24.1 wants "the realm the critic named is not on the bearer's or the dark side" in seed 187. Under 9.5.1 as written nobody in that matter is barred: realms 3 and 9 (enemies of the bearer realm 4) stay on the cult's `unleash` side. X holds a `claim` on realm 3 and a `war_declared` on realm 9, both caused by the corruption, and V+ counts only defenders of 24/25/26 and losers of 22/23/71/85. No `r3_witness` line for 187. To bar them V+ would need the `defender` of a 21 and the `holder` of a 31 of X.
- **F-14 (10.3 with 8).** A realm with an alliance row to both parties (list 2) gets "ally of" the first party by target order, so it sits on side 1 and is never an advocate. 9 such candidates in 5 worlds (40, 95, 98, 150, 166).
- **F-15 (24.1, fixtures that cannot be built as the spec lists them).** A figure barred by B1 (a figure never has a routed stance); "allied by an order and its realm" and "a co-lead's ruler before the host's" (no two lines of 9.2 give an order and a realm one want and equal object); the dark side "as s" of a merge (it is always the last side); the holder clause of merge test 3 (no pair of lines found that reaches it with allied leads); "one advocate not taken for two endings" (no kind has two unfavoured `reconcile` or `destroy` endings with one candidate); equivalent but unequal objects. B4 alone decides only for `recover`: where the side would keep, possess or loose the relic, B2b holds first (grid `cast-out-barred-keep`).
- **Leads and voices are exempt by rule, and 12 rows in 12 worlds show it** (seeds 2, 6, 19, 22, 32, 78, 81, 90, 107, 144, 164, 196): a lead whose own realm is the loser of its side's ending, for instance the bearer Vilo keeping the axe his realm would recover (22), or an order of realm 3 restoring what realm 3 holds (2).
- **Seed 56** is put right by test 5, not by a bar: the rebel realm 5 is now "victim of" the overlord on the `throw off` side.
- `p6_09b_checks.hpp` counts the rows of step 10 in invariant 9 (it cannot tell them from witnesses when the matter has no voice row). No world of the census is thin, so nothing fails; a thin world with an advocate would.

## 23. Fixtures (spec 24.1)

`grids`: **175 grids, 634 expect lines, 0 failures**; no invariant (2 to 27) and no reader failure on any grid. 75 grids are new, each beside the grid one fact short of it: `bar-loser*`, `bar-route*` (B1 and routes); `bar-war*`, `bar-enmity-both`, `bar-sack*` (B2a: rows, sacks of X, outside X, a newer alliance or vassal bond, an older one); `bar-dark*` (B2b: V, a shielding side, rule 3, V+ by a sack, a battle, a tyranny, and a famine that is none); `parted-*` (B3 and test 5, kinds 125, 126, 128, K9's `throw off`); `cast-out*` (9.2.1, K(a) undone by a 115, a 112 or holding again, B4); `merge*` (alliance, vassal either way, an event of X, enmity, parted, another want, three leads, an actor allied to the co-lead, B2a against a co-lead, the guard, the dark side); `adv-*` (10.3: an actor already, added, order by count, enmity, a side, an ending already favoured, trade, hunters, the caster-out); `voice-*` (11.1.1 rows 2, 3, 4, pass 1 before pass 2, a 108 after the 107, a hidden cult; the court and the rumour of source 1 at the host's seat); `k6`, `k6-wars*` (4.3.1: steps 1 and 2, the caps, `events_max`, the score equal with and without W); `hunter-destroy`.

**Round 1 lines that moved**, each worked by hand:

| Grid | Round 1 | Round 2 | Why |
| --- | --- | --- | --- |
| `dark-k01` (an `expect` line) | `stance m1 * side 1 stance 7 toward 8:1 want 4 9:100 ending 1` | `... side 0 stance 7 toward 8:1 want 1 8:1 ending 3` | 9.5: a hunter's route holds only sides that would destroy the thing; 10.1 row 6 |
| `grids.txt`: `k08-long-war`, `titles-skip`, `titles-wrap`, `titles-fallback` (golden lines, no `expect`) | `stance m1 3 side 2 stance 2 toward 3:3 want 8 5:3 ending 2` | `stance m1 3 side 0 stance 2 toward 3:3 want 0 0:0 ending 0` | realm 1 is at war with both parties (rows w2, w3 in force): enemy of 3:3, route side 2, B2a bars it |

No other result line of a round 1 grid differs but for the added diagnostic lines.

## 24. Census, 200 stored worlds at 1024 (`calib/final`), reference of round 2

Output: `~/.cache/the-unmapped/out/p6-09e/tests-r3/census-final.txt`. **Invariants 2 to 27: 0 worlds with a failure. Invariant 28: 0 worlds differ** (every candidate's score, kind, subject, state, heart and defining event against the round 1 reference, which is `round1_reference.py` there).

| # | Bound | Measured | |
| --- | --- | --- | --- |
| MS17 | 0 worlds | **0** (round 1: the great matter of 11 worlds, some matter of 39). Bars moved 199 actors: B1 30 (10 in great matters), B2 165 (57), B3 4 (2); 16 went to another side, 183 became uncommitted; B4 none (K(a) in 11 K3 matters, one of them great, seed 70; no K4 subject was cast out) | met |
| MS18 | allied duplicates at most 2; all duplicates at most 20 | allied **0**; all duplicates **25** (rival claimants of an old enmity, 30 at round 1). Merged sides in 5 great matters (21, 29, 180, 183, 189) and 14 matters in all; the guard decided in none | allied met; **all duplicates 25 > 20** |
| MS19 | `reconcile` unfavoured at most 50%; `destroy` at most 15 matters; all at most 45 | `reconcile` **44 of 64 (69%)**; `destroy` **28**; all **72** (88 at round 1). One advocate by 10.3 in the great matters, one row added | **missed, all three** |
| MS20 | at most 6; MS3 at least 93% | first side without a voice in **11** (13); borrowed voices by row 1/2/3/4: 0/2/0/2; MS3 **185 (92%)** | **missed** |
| MS21 | fewer than 6 events in at most 3; median at least 8 | 24 last refuges; fewer than 6: **0**; median **12**; W empty in seeds 35 and 100 (a foe, no war event with it) | met |
| MS22 | at most 10 worlds | **1**: seed 86, `old_enmity` to `last_refuge` (same scores, 1272 against 1264; the refuge stored 2 events and failed the floor test at round 1, with W it stores 12) | met |

Why MS19 misses: of the 44 unfavoured `reconcile` endings 34 have no candidate in the history at all, and the rest have candidates that sit on a side (F-14) or already want something else; of the 28 `destroy`, 14 monsters and 4 relics have no candidate, and the others' hunters stand on a side that would recover the hold. Why MS20 misses: in 6 of the 11 the host's ruler already speaks for another side (2, 65, 149, 165, 189, 194), in 3 no realm took the cult in (29, 167, 183), in 2 the order's realm is dead and it serves none (105, 169).

Measured again: MS1 two-sided **200 of 200** (through the dark side alone: 5); MS2 endings 2/3/4 in 59/112/29 worlds; MS4 an uncommitted realm or order in 129 worlds (64%); MS5 kinds: `last_refuge` 24 (23), `old_enmity` 47 (48), all others equal; MS9 188 worlds with a full lesser matter, all linked; MS15 a dark side in 25 of 43; MS16 `rumour_towns` at least 2 in **199** (seed 189 has 1 after its merge: a co-lead has no rumour row; the bound of 99% holds), median 4; GM12 no thin world. `targets missed` of the round 1 rows: MS8 as before.

The critic's worlds: 15 the Warrens of Zatchgreeg, home of the heart, uncommitted (B1), wants to keep it; 22 the Warrens of Nubab uncommitted (B2); 70 the Court of Osmiell uncommitted (B2), the Dreetgnazz Horde leads `destroy`, no `recover` side; 119 the Bat-Grub Mob uncommitted (B2); 56 realm 5 on the `throw off` side; 187 unchanged (F-13); the nine old enmities 0, 4, 15, 45, 47, 89, 109, 151, 195 each have the holder of the heart uncommitted by B1 and wanting to keep it; 183 "Clan Dorndark with the Flaeiash Ring" (3 sides to 2), 21 "the Hold of Dandgra with the Warrens of Sneezz" (4 to 3); 14 the `reconcile` ending is favoured by realm 8, which refused the call; 42 side 1 has the voice Fenlie (row 2); 60 and 87 store 12 events each (3 and 4 at round 1).

**The poorest world** by sides + voices + endings + places + keys + events is now **seed 152, "The Blight on the Drowsing Reaches"** (`blighted_land`): 2 sides, 2 voices, 2 endings, 7 places, 4 keys, 3 events, sum 20, 3 rumour settlements. Then 122 "Esmi the Black, Scourge of the Warrens of Nitch" (22), 50, 160 and 187 (25). Seed 87 went from 19 to 27. Seeds 133, 122 and 160 gained nothing but one voice in 133, as the spec expected. The `poorest` line of `sides_witness` is seed 152.

## 25. Goldens and witnesses

`golden` then `golden --check`: both files identical; `selfcheck`: 0 failures. `p6-09e-sides.txt` has 5,661 lines (the round 2 grids, reader case `GM9-loser`, twelve `r3_witness` lines); `p6-09b-matter.txt` moved in 86 lines (the four grids of section 23 and worlds whose rows moved). The nine `dossier` lines stay `PENDING-VALIDATION`.

`r3_witness <what> <seed> kind <key> actor <t>:<id> side stance want ending x y`: `bar_loser` 15; `bar_wronged` 22, 70, 119; `parted` 56; `cast_out` 70; `merged` 183, 21; `advocate` 14; `voice` 42; `k6_wars` 60, 87. The head of the slow case says what x and y are for each.

## 26. For the agent that compiles

1. Build `worldgen-tests`; expect compile errors in the three new files first (never compiled): `derive_matter_p609e_r3_unit_test.cpp`, `derive_matter_p609e_r3_property_test.cpp`, `p6_09e_r3_checks.hpp`. `p609eapi::co_leads` needs `MatterSide::co_leads` (17).
2. New CTest entries: `worldgen-tests-matter-sides-r3-unit`, `-matter-sides-r3-property`, `worldgen-tests-slow-matter-sides-r3`; the two partition entries must still pass.
3. The grid builder must accept the event kinds the new grids use (`truce` with two `parties`, `tyranny`, `cult_adopted`, `artifact_recovered`, `war_won`, `peace`, `order_seat_lost`, `ally_aided_hold`); it reads the compiled catalogue, so none should be missing.
4. Compare reference and engine on the round 2 grids before any world. A difference in `adv-*` is F-12; in `k6-wars*` T-31 or T-32; in `voice-cult*` T-34.
5. `check-world --cli` on the witness worlds, then the slow entry. Reader case `GM9-loser` runs with the others in `derive_matter_p609e_test.cpp`.
6. The C++ scan covers invariants 23 to 27 only as far as stored rows show them: clause (c) and (d) of 23 over the stored events, 25 for leads allied by a row, 26 for matters with a voice row that were not widened, 27 with the foe read as the lead of the rule 2 side. The whole is the reference's `check-world`.

Not covered: the items of F-15; W3, W4 and W6 of 18.1 (W1, W2, W5 and W7 have a slow case on the critic's worlds; the dossier skeleton covers W5); invariant 28 in C++ (the census, by the spec).

# Part 5: rulings L-E31 to L-E39

Reference, fixtures, goldens and census after the lead rulings on round 2 as first built (`p6-09e-lead-rulings.md`). Python and test sources only; nothing was compiled or run in C++, and no engine file was read.

## 27. What changed

| File | Change |
| --- | --- |
| `worldgen/tests/reference/p6_09b_matter_reference.py` | L-E32 in `victims_plus`; L-E33 as `allied_to_both`, read by `place_on_route`; L-E34 at the head of `want_of`; `invariants_r3` holds both again (the route of an ally, a dead figure's want); witness `bar_wronged 187`; census rows for L-E32, L-E33 and MS19 as L-E36 restated it |
| `worldgen/tests/data/matter/grids-sides.txt` | 11 grids under the head "Lead rulings L-E32, L-E33, L-E34" |
| `worldgen/tests/golden/p6-09e-sides.txt`, `p6-09b-matter.txt` | re-derived by `golden`; `golden --check` identical |
| `p6_09e_r3_checks.hpp` | reads `event_cause`; clause (d) of 23 with the `loser_ally` and with the war or claim a stored event caused; L-E33 for alliance rows; L-E34 |
| `p6_09e_grid_checks.hpp`, `derive_matter_p609e_r3_unit_test.cpp` | `is_r3` and the fixture list know the 11 grids (at least 86) |
| `derive_matter_p609e_r3_property_test.cpp` | the witness list ends with `bar_wronged 187`; W2 on seed 87 expects "wants to be restored" (L-E35) |

L-E31 was the reference's reading already. L-E35 is print only: the dossier skeleton carries no wording, so the reference does not change; the slow case of 18.1 holds it.

## 28. Readings

- **T-37 (L-E32 a).** "A `war_declared` and a claim that an event of X caused" is read by the cause alone: an event of kind `war_declared` (21) or `claim` (20) that cites an event of X in `event_cause`, whether or not it is itself in X. Roles: `defender`, `holder`. `claim_settlements` (39) and `claim_dropped` (41) do not count. On 200 worlds the reading "the caused event is itself in X" gives the same V+ in every matter; counting `claim_settlements` changes one lesser matter (164:m3). Grid `vplus-war-outside` is the one fixture that tells the two readings apart.
- **T-38 (L-E33).** A realm (type 3) whose stance is "ally of" a lead or co-lead q, and for which test 5 of section 8 also holds toward a lead or co-lead of a side opposed (9.4) to q's side. It gets side 0, its stance is stored unchanged, and no `bar` line is written (it is no bar of 9.5.1). An order is not covered. No list was added to 10.3: with an alliance row to both parties it is in list 2 already and 10.1 row 8 gives it `reconcile`.
- **T-39 (L-E34).** No row of 10.1 is tried for a dead figure of side 0. A dead figure on a side (none exists: stance 0 has no route) would keep its side's want.

## 29. Fixtures

`grids`: **186 grids, 658 expect lines, 0 failures**; `selfcheck` 0 failures. New, each beside the case one fact short:

- L-E32: `vplus-war` (a war the corruption caused: the defender is barred from the god's side, B2), `vplus-war-not` (no cause), `vplus-war-outside` (T-37), `vplus-claim` and `vplus-claimant`, `vplus-loser-ally` and `vplus-winner-ally`.
- L-E33: `both-allied` (side 0, `reconcile` by row 8, no bar line), `both-allied-one` (one alliance: side 1), `both-allied-added` (no actor: added by step 10 as the advocate).
- L-E34: `dead-want` (a fallen bearer of the caster-out realm: want 0). The case with the bearer alive cannot be built: a living corrupted bearer is no actor.

No result line of an older grid moved. `p6-09e-sides.txt` has 6,059 lines; besides the new grids and the witness, the lines that differ from part 4 are those of the commit's diff (2 removed lines); `p6-09b-matter.txt` moved in 1 line.

Witness: `r3_witness bar_wronged 187 kind dark_relic actor 3:3 side 0 stance 2 want 0 ending 0 x 2 y 0` (the last line, so the twelve of part 4 keep their order). The floor case stays seed 152 (L-E39); `POOREST` holds.

## 30. Census, 200 stored worlds at 1024 (`calib/final`)

Output: `~/.cache/the-unmapped/out/p6-09e/tests-r3b/census-final.txt` (script `run_all.sh`, checks in `checks.txt`). **Invariants 2 to 27: 0 worlds with a failure. Invariant 28: 0 worlds differ.**

| # | Bound (L-E36) | Measured | |
| --- | --- | --- | --- |
| MS17 | 0 worlds | **0**. Bars moved 218 actors (B1 30, B2 184, B3 4; 15 to another side, 203 uncommitted). L-E32 widened V+ in 27 matters (4 great) and moved 20 actors, 4 of them in great matters (70 the Circle of Iathshia; 101 the Skrizgrub Horde; 187 the Warrens of Gnuzdrink and the Glialia Ring). Dead figures with a want: 0 (7) | met |
| MS18 | allied at most 2; all at most 30 | allied **0**; all **25**; merged sides in 5 great matters (21, 29, 180, 183, 189), 14 in all | met |
| MS19 | every `reconcile` or `destroy` ending with a stored candidate has an advocate (0) | `reconcile`: unfavoured 38 of 64 (44 at part 4); **with a stored candidate 4** (49, 106, 150, 166), with none 34. `destroy`: unfavoured 28; **with a stored candidate 10** (13, 19, 31, 41, 53, 108, 138, 140, 158, 164), with none 18. All outcomes 66 of 570 (72). Advocates 3, all rows added | **not 0: see 31** |
| MS20 | at most 12 | **11**; MS3 185 (92%) | met |
| MS21 | fewer than 6 in at most 3; median at least 8 | 24 last refuges, **0**, median **12** | met |
| MS22 | at most 10 | **1** (seed 86) | met |

L-E33: 34 realms in 200 worlds are allied to the leads of two opposed sides and are now uncommitted, 12 of them in great matters (seed 5 twice, 14, 21, 74, 76, 78, 98, 133, 139, 164, 197); every one in a K8 or K15 matter has a row to both parties.

Kind shares: `old_enmity` 47 (23%), `realm_besieged` 25 (12%), `last_refuge` 24, scourge and the two horrors 37 (18%), `blighted_land` 2; 10 of 13 regular kinds at 2% or more. Two-sided: **200 of 200** (through the dark side alone 5). Endings 2/3/4 in 59/112/29 worlds. An uncommitted realm or order in 134 worlds (67%; 129 at part 4). MS9 188 with a full lesser matter, all linked. MS15 a dark side in 25 of 43. MS16 `rumour_towns` at least 2 in 199. `targets missed`: MS8 as before.

**The poorest world** is still seed 152, "The Blight on the Drowsing Reaches": 2 sides, 2 voices, 2 endings, 7 places, 4 keys, 3 events, sum 20, 3 rumour settlements. Then 122 (22), 50, 160 and 187 (25).

The twelve critic seeds, in the reference's rows:

| Seed | Fault | Now |
| --- | --- | --- |
| 15 | home realm on the side of its own loss | gone: the Warrens of Zatchgreeg uncommitted (B1), wants to keep the heart |
| 22 | victim with its tormentor | gone: the Warrens of Nubab uncommitted (B2) |
| 56 | freed vassal upholds the yoke | gone: Clan Hurndra leads `throw off`; nobody barred |
| 70 | victims with the dark side | gone: the Court of Osmiell and, by L-E32 (b), the Circle of Iathshia uncommitted (B2) |
| 187 | victims with the cult | gone by L-E32 (a): the Warrens of Gnuzdrink and the Glialia Ring uncommitted (B2); both want nothing |
| 119 | victim with the cult | gone: the Bat-Grub Mob uncommitted (B2) |
| 183 | duplicate sides | gone: Clan Dorndark with the Flaeiash Ring, 3 sides to 2 |
| 21 | duplicate sides | gone: the Hold of Dandgra with the Warrens of Sneezz, 4 to 3 |
| 14 | `reconcile` favoured by no one | gone: favoured by 2 (Clan Kurin too, by L-E33) |
| 42 | first side without a voice | gone: Fenlie speaks for side 1 |
| 60 | 3 stored events | gone: 12 |
| 87 | 4 stored events | gone: 12 |

## 31. Points for the lead

1. **MS19 in the form of L-E36 is not 0.** A candidate of 10.3 that leads a side, sits on one, or wants something else does not qualify, so "a stored candidate" and "an advocate" are not the same thing. `destroy`: in all 10 worlds the hunter realm leads a side (it would recover or keep the hold). `reconcile`: seeds 49 and 106 (the candidates sit on a side by another stance, or hold the heart and want to keep it); seeds 150 and 166 (a realm with an alliance to one party and only trade with the other: "ally of", side 1, and L-E33 as written does not reach it). Either the bound reads "every ending with a candidate that qualifies" (then 0 holds, invariant 26), or L-E33 is widened to "an alliance or trade row with both parties" (2 more endings), which the lead decides.
2. **T-37**, the reading of L-E32 (a): no world of 200 tells the two readings apart; grid `vplus-war-outside` does. If the engine reads "of X", that grid is the difference.
3. **T-38**: test 5 (rows and its event clauses) and realms only. If the engine reads "an alliance row" the 200 worlds may still agree; the comparison shows it.
4. Seed 187's two realms are uncommitted with want 0 and its `destroy` ending has no candidate: the world stays among the poorest five (sum 25, one voice).
5. The C++ sources of this part were not compiled: `p6_09e_r3_checks.hpp` now reads table `event_cause` (columns event, cause).

# Part 6: the test-side faults of round 2 (L-E43)

Test writer, 2026-12-27, on head 42b03cea. Test sources only; no engine file, no reference file and no golden changed. Preset `linux-gcc-release`; scripts and logs in `~/.cache/the-unmapped/out/p6-09e/tests-r3c/` (`run1.sh`, `status1.txt`, `status2.txt`).

| Fault | File | Change |
| --- | --- | --- |
| D-1 | `worldgen/tests/derive/derive_matter_p609b_unit_test.cpp` | `check_grid` leaves out every diagnostic line of the golden (`dark`, `colead`, `borrow`, `guard`, `bar`, `advocate`, `k6step` and their `no` forms), in the comparison and in the `expect` lines, as `r3_diagnostic` of `p6_09e_grid_checks.hpp` does |
| D-2 | `worldgen/tests/derive/p6_09b_checks.hpp` | `World` reads `monster.status`; `dossier_skeleton` prints `asleep` for state 1 of a matter of kind 1 or 5 whose subject monster has status 2 (18.1 W5). The reference's skeleton said so already; it is unchanged |
| D-3 | `tools/worldgen-cli/tests/cli_matter_p609e_test.cpp` | the tail of an ending line is expected by `seal` and the object's type (18.1 W3): `; sealed` and `; loosed` for types 8, 9, 10, 24, `; hidden` and `; exposed` for type 7, none for any other type |

The slow entry `worldgen-tests-slow-matter-sides-r3` had never run and was red on its first run, in three places, all on the tests' side (`derive_matter_p609e_r3_property_test.cpp`):

- the witness case required 12 lines; part 5 added seed 187, the golden holds 13;
- W7 expected `Clan Dorndark with The Flaeiash Ring`; the dossier prints every name with its id (`Clan Dorndark (c6) with The Flaeiash Ring (c7) wants to …`; seed 21 likewise);
- W1 forbade the bare text `keep The Gnork Mob` in seed 56; the dossier says `The Gnork Mob (c2) wants to keep its vassals` for the realm itself, and a vassal and a warden of its side still "want to keep The Gnork Mob (c2)". The case now forbids only the realm keeping itself.

**T-40 (18.1 W1), for the lead.** The row reads "a want `keep` whose object is (3, c) with c the lead of the side … prints no object name". Read by the letter, another actor of that side (seed 56: The Bukigg Horde, The Long Bow Sworn) would print "wants to keep its vassals", which is false of a vassal. The engine prints the phrase only where the actor is c itself, as L-E35 reads `restore`. The test takes that reading; the spec's row should say "said of c itself".

Result, round 2 of 2: `ctest -R 'matter|partition' -j 3` 18 of 18 green (the three slow matter entries and both partition checks among them). `golden --check`: both files identical.
