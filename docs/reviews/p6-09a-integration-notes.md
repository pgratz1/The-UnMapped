# P6-09a new named monsters: integration notes

Integration agent, 2026-12-24. Branch `p6/09a-named-monsters`; the engineer's engine (generator 0.61.0, schema 36) merged with `p6/09a-tests` (merge commit f047f558). Preset `linux-gcc-release` only. Rulings: `docs/reviews/p6-09a-lead-rulings.md` L-A12 to L-A22.

## 1. State

| Step | Result |
| --- | --- |
| Merge of `p6/09a-tests` | clean, no conflict |
| Build, all targets, `linux-gcc-release` | passes, 0 warnings |
| The seven new CTest entries | all pass (four fix rounds; the slow entry 210 s, `-property-a` 129 s) |
| `p6-09a-history.txt` | regenerated from the reference; `check` says current; the twelve shipped-world lines stay `pending` |
| Replay gate (spec 20.1 item 3) | **0 differences on 65 worlds** on the first run, no reference change needed for it |
| Creatures `check-world --061` on 10 worlds | 0 problems after one reference correction (D-13) |

Not run, by the brief: the rest of the suite (expected red at 0.61.0), other presets, the lint, CI. No old golden or pin was touched.

## 2. Engine changes

**None.** No file under `worldgen/src`, `worldgen/include`, `tools/worldgen-cli` (other than its test) or `game/data` changed. No difference found was classed as an engine fault.

## 3. Differences found

Class: T a fault of the tests, R a fault of a reference, O an open reading (the engine's reading is taken meanwhile, L-A20), W a message wording settled under L-A14.

| # | What | Class | Fix |
| --- | --- | --- | --- |
| D-1 | `p3_04_engine_golden_support.hpp`: the structured binding of `HistoryInputs` had 21 names, the struct has 22 (`biome_layer`) | T | the binding and the comparison gained `biome_layer` |
| D-2 | Compile faults of the uncompiled tests: `I64`, `GCase` and `split` ambiguous against `peoples_test` in the golden file; a `MemoryEntry` built from bytes; a `const std::string&` loop over string literals; an unused `has_line` | T | renamed or qualified; no case changed |
| D-3 | The shipped `derive/creatures.toml` writes `kin` over several lines, the tests assumed one line (assumption 2) | T | helper `p609aapi::replace_kin` |
| D-4 | The kinds-off root keeps `kin`, whose pairs name the removed kinds; the CLI refuses that root (`kin[0]: 'hag' is not a monster`). The in-memory loader of the tests does not run that half of the check, so the library tests passed either way | O (section 5, R-1) | the kinds-off helpers of the adapter, the CLI test and `p6_09a_serve.py` also drop `kin` (the engineer's E-4) |
| D-5 | `[stats]` is "full only" (spec 12); the CLI and property tests looked for the five lines in the summary too | T | they now require that the summary has none |
| D-6 | `monsters_new_kinds`: the reference and the port named the four shipped keys and printed `0/0/0/0` with no new kind | R (L-A13, L-A18) | `new_kind_ids` in `p5_02_monsters_reference.py` (a kind that sets one of the eleven fields off its absent value, no key named); a replay carries the ids in its rows, a world file gives them through meta `monsters.new_kinds`, H33 through `[meta] monster_new_kinds`; `0` when none. The C++ port follows the same rule |
| D-7 | `; lairs <n>` for every monster with two lairs | R (L-A17) | only for a monster with a lair of ending 10 |
| D-8 | `; maimed <n>` before the artifact fragment of P5-11 (T-9) | O settled by L-A20 (E-13) | the reference prints it at the end of the line, as the engine; the spec names no place |
| D-9 | The report's value list printed `floor=0`, `curse=0`, `maimed=0` on every 44, 48 and 51 | R (E-9; I-2 forbids it) | the three are left out when 0; `landing` and `gate` are listed as before |
| D-10 | H33's `monster_kind` rows carried `lifespan_years` in the `might` column (row 12: might 0, refused by both readers) | R | `p6_09a_h33_fixture.py` writes `might`; the fixture is regenerated (`h33-v24.expected.txt` did not move) |
| D-11 | The synthetic seam of the fixture cases has no `biome` layer; the engine refuses a missing layer (spec 2 names it as an input), the reference read "no layer" as "no cell of any biome" (T-6) | T | the golden test hands the engine a layer of zeros, the same statement; all five `named-syn` cases then match the reference in every table |
| D-12 | The golden test counted event kinds in column 2 (`end_year`) | T | column 3 |
| D-13 | Give way: the reference compared the region of the instance's own cell (T-8), the engine the region of the candidate's cell (E-16). Places agreed in all ten worlds; `creatures.kin_removed` differed in three (stored 1, 5, 4 against 0, 2, 0) | O (section 5, R-2) | the reference reads the candidate's cell; 0 problems on the ten worlds |
| D-14 | Reader case `n1-ending-11` on the open lair 113: the older check `end columns disagree` fires first | T | the edit is made on the ended lair 111; N1 then fires in both readers |
| D-15 | Reader cases `n4-lair-of-another-monster` and `n6-overlap`: an older check fires first (`lair_site 112 is not a lair of this monster`; `ending_event 253 is not an event of year 4115`) | L-A15 | the test reports it and compares the port only. N4 is still reached by `n4-cause`; **N6 is reached by no engine case** (section 6) |
| D-16 | Reader case `n7-curse-0`: the engine accepts a stored 0 (E-10) | O (section 5, R-3) | the case is dropped; the reference's N7 accepts 0 to the top |
| D-17 | `CAPTURE(c.name)` of a `const char*` printed `1` | T | a string is captured |
| D-18 | `p6_09a_serve.py self-test` compared the kinds-off root with the checkout's monster files, which now hold thirteen | T | compared with the nine old files; a new line checks that `kin` is gone |
| D-19 | The references read `game/data` by a relative path: run them from the repository root | note | none |

T-13 (a quiet step's first year) agrees with E-7. T-14 and E-6 differ only for a rising, where no kind can set `lair_ground` (check 4 wants `wake = "wild"`), so no world shows it; the replay confirms.

## 4. Message texts settled under L-A14

The engine's wording, now also the reference's and the golden file's (`check` and `reader` lines):

| Where | Text |
| --- | --- |
| integer range of a monster field | `'monster.<id>.<field>' is <v>; expected an integer from <lo> to <hi>` |
| integer range of a tuning field | `'history.monsters.<field>' is <v>; expected an integer from <lo> to <hi>` |
| `lair_ground`, `prey` | `'monster.<id>.lair_ground' is "<v>"; expected one of "any", "high", "biome", "lake_shore"`; `... .prey' is "<v>"; expected one of "any", "shore"` |
| more than 16 `kin` rows | `'derive.creatures.kin' has <n> elements; expected an array of 0 to 16 elements` (the loader's bound; `creatures_kin` does not run) |
| more than 8 `lair_biomes` | `'monster.<id>.lair_biomes' has <n> elements; expected an array of 0 to 8 elements` (by the same loader rule; not run against the engine) |
| N1 | `corrupt table 'site': row <s>: ending <v> outside 0 to 10` |
| N7 | `corrupt table 'event': row <e>: value <floor\|curse\|maimed> <v> outside 0 to <1\|1000>` |

The texts the spec gives (checks 1 to 5 of 4.1, `creatures_kin`'s three, N2 to N6, N8, CP11) are equal in engine and reference as written. `creatures_kin` reports its first failing entry only (creature, then monster, then repeat); the reference had listed every entry.

## 5. Readings open for the lead

- **R-1 (E-4, spec 0 against 4.3).** Spec 0: the kinds-off root is the shipped root with the four monster files removed and `floor_after_permille` 0, "every other file as shipped at 0.61.0". Spec 4.3: `creatures_kin` requires that "each `monster` [names] a `monster` definition". The two cannot both hold: the root of spec 0 is refused. As built and as tested the kinds-off root also drops `kin`. Either spec 0 gains "and without `kin`", or the check tolerates a missing monster kind.
- **R-2 (E-16 against T-8, spec 14).** Spec 14: "an anchor instance whose cell's `region` layer value is ρ, c is removed from the candidate list when a `monster` row of kind k ... has its `lair_site` in region ρ". The engine tests the region of the cell the kind's rule would place at, not the instance's own cell. CP11 tests `creature_place.region`, the placed cell, so the engine's reading is the one under which the rule guarantees CP11; with the spec's literal cell a place could land in its named kin's region. Taken: the engine's. It moves only `creatures.kin_removed` in the worlds compared. The spec's sentence should name the candidate's cell.
- **R-3 (E-10, spec 11 N7).** Spec: "value ranges: `floor` 1 on a 44, `maimed` 1 on a 51, `curse` 1 to 1000 on a 48". The engine accepts a stored 0 for all three, since its view fills missing rows with 0 before the check. The generator never writes such a row (8.1), so this is a reader's leniency towards a hand-made file. Taken: the engine's.
- **R-4 (E-13, spec 12).** `; maimed <n>` stands at the end of the monster line, after the hoard's artifact fragment. The spec names no place; for the as-built revision.
- **R-5 (the kin check's reach).** `creatures_kin`'s tests on other kinds run in `history::check_history_data` (E-3), which the CLI runs and `load_content_from_memory` does not. A library caller that loads content in memory and generates is not stopped by a bad `kin`. Whether that matters is the lead's or the auditor's call.

## 6. Coverage notes

- N6 is not reached in the engine by any reader case: every edit tried trips an older site check first. The port and the reference hold it, and the replay gate's 65 worlds pass both readers.
- Replay witnesses: `monster_moved` in 4 of the 40 default 1024 worlds, 1 of the 20 at 512 and 3 of the 5 special worlds; a maimed hydra in 4 and 2 default worlds (none in the special five); a wasting in 10 default 1024 worlds and 4 special; a lake serpent in 4, 2 and 4; the floor in 10 and 18.
- For calibration (L-A22): **the floor acted in 18 of the 20 worlds at 512** and in 10 of 40 at 1024; no hag wasting at 512.

## 7. Replay and check counts

- `p6_09a_serve.py replay <db> --root <root>`, every history table of `REPLAY_TABLES`: 40 shipped worlds at 1024 (seeds 0 to 39), 20 at 512 (seeds 0 to 19), 3 worlds of `worldgen/tests/data/named-monsters` at 512 (seeds 0 to 2), 2 worlds of the engineer's probe root at 1024 (seeds 3 and 4): **65 of 65 with 0 differences**.
- `p6_08a_creatures_reference.py check-world --061` on shipped seeds 0 to 5 at 1024, 0 and 1 at 512 and the two probe worlds (`kin_removed` 5 and 4): **0 problems on 10** (after D-13).
- Self-checks after the changes: `p6_09a_serve.py self-test` 0 failures; `p6_09a_named_monsters_reference.py check` current; `p6_09a_h33_fixture.py --check` 0 problems; `p6_08a_creatures_reference.py selfcheck` 0 failures; `p6_09a_golden_inventory.py --self-test` 0 failures.
- Worlds, logs and the script (`replay.sh`) are under `~/.cache/the-unmapped/out/p6-09a/int/`.
