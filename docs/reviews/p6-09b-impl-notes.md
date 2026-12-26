# P6-09b the great matter: implementation notes

Engineer's notes for spec `docs/specs/p6-09b-great-matter.md` r2. Generator 0.62.0, schema 37, world report v22. Built and checked on `linux-gcc-release` only.

## 1. Confirmed before coding (26 items 1 and 6)

- `marks.cpp` writes a mark of source M11 with `event` = the id of the `blight` event: confirmed.
- Kind keys confirmed in the compiled catalogue: `deep_woken` 94, `deep_sealed` 95, `hold_lost` 96, `warren_sealed` 99, `artifact_corrupted` 117, `bearer_corrupted` 118, `monster_raid` 48, `hero_slain` 89, `monster_driven_off` 51, `people_expelled` 62, `war_declared` 21, `vassal_rebelled` 125, `cult_suppressed` 108, `cult_hidden` 129, `cult_uncovered` 131, `blight` 92, `divine_monster` 103.

## 2. Spec corrections (the catalogue differs from the spec's text)

| # | Spec | Catalogue | Reading taken |
| --- | --- | --- | --- |
| C1 | K8: the first `civilization` of a `war_declared` | roles are `attacker` and `defender` | the first participant of type 3 by seq |
| C2 | K5: the patron is the `god` of `divine_monster` | the god's role is `actor` | role `actor` |
| C3 | K3: the `figure` of an `artifact_corrupted` | 117 has no `figure` role (artifact, civilization, god) | fallen figures come from `bearer_corrupted` (118) only |
| C4 | K9: bearer "when a 117 names that figure" | impossible by C3 | a 117 that names the overlord as `civilization` with an id above the `since_event` of its open `ruled` row |
| C5 | section 2's input list | lacks `event_site` (K12 needs it) and the meta key `structures.great` | accessor `event_sites()` and `StageContext::stage_meta(key)` added |

## 3. Readings for the lead to rule on

1. **A thin great matter off the ladder.** The floor test of 7.2 applies to ladder candidates only. A regular choice (7.1, `floor` 0) can fail invariant 9: seed 13 at 1024 ("Mossback Sluz, Scourge of the House of Vaglaenn", 4 places in 1 region) has `matter.thin` 1, which GM12 forbids in a default world. The code follows the spec; the fix is the spec's (for example the floor test in 7.1's walk too). Not changed here.
2. K3 "fallen": the three latest corruption events whose figure is dead.
3. `matter.skipped` counts the build of 7.1 step 1 only (not the relaxed build).
4. "At most two patrons", "at most `witness_max` witnesses", "at most `seats_max` seats", `scars_max`: counted as rows added by that step (an entity or place already present does not use the cap).
5. Great-dungeon ties, keys and the record are computed before the widening of step 4 and not recomputed after it.
6. Hook parameter types are taken from the compiled template catalogue (`hook_template(n)->params`), not from `quest_template_param`; the two are equal by P6-07's reader check.
7. loc of a state-1 actor realm: `cap(k)` when it stands, else the home region's place, as written.
8. The owner site of a structure is `owner_id` when `owner_type` is 9, else none.
9. The marker ring of `render --markers --matter` is the square ring of cells at Chebyshev distance 2 (heart) or 1 (other places); the heart is drawn last.
10. `[great_matter]` sits immediately after `[quest_hooks]` (before `[rock]`). In a world without the stage the report still runs GM0.
11. The "The " to "the " rule of titles is restated in `matter_title.cpp`; the history renderer's helper is private to `history/digest.cpp`.
12. The dossier's line formats are defined in the header comment of `worldgen/src/inspect/matter_report.cpp` (the spec fixes the blocks, not every line). Derived sites print as `<kind word> (si<id>)`.
13. `MatterIndex::load` returns `corrupt_layer` "matter: the tables cannot be checked without the history" when the stage ran and an index is null.
14. `render --markers --matter` on a world without the stage fails with `history_missing`, as the dossier.
15. The kind `matter` is registered required for every root (as `structure_kit`), which is how "required where the kind `derive` is" is met today.

## 4. Files

- New: `worldgen/include/worldgen/derive/matter.hpp`, `stages/matter.hpp`, `inspect/matter_index.hpp`; `worldgen/src/derive/matter.cpp`, `matter_kinds.cpp`, `matter_compose.cpp`, `matter_title.cpp`, `matter_checks.cpp`, `matter_internal.hpp`; `worldgen/src/data/kinds_matter.cpp`; `worldgen/src/inspect/matter_index.cpp`, `matter_report.cpp`; `game/data/matters/*.toml` (13), `game/data/derive/matter.toml`, and copies of both in the 49 test data roots that have `derive/`.
- Changed: `db/schema.hpp` (schema 37, eight DDL strings, 84 statements), `db/writer.hpp`, `writer.cpp`, `writer_state.hpp`, `rows.cpp`, `db/reader.hpp`; `stages/stage.hpp`, `stage.cpp`, `pipeline.hpp` (stage 20 `matter`; committed rows of `region_name`, `event_site`, `structure`, `structure_site`, `chronicle`, `quest_hook`, `quest_hook_param` now kept for later stages); `data/schema.hpp`, `data/kinds.cpp`; `inspect/report.hpp`, `report.cpp`; `version.hpp`; `worldgen/CMakeLists.txt`; `tools/worldgen-cli/cli.cpp` (`report --matter`, `render --markers --matter`, usage); `tools/ci/world-hashes.sh` (file kind `matter.txt`).
- Test support, two lines only: `worldgen/tests/p3_01_history_fixture.hpp` and `p3_01_history_support.hpp` name the new required directory `matters`, as they name `structure_kits`. Without them 10 more entries fail on "the directory of required kind 'matter' is missing".
- Not touched: `tools/lint/determinism_lint.py`. `DERIVE_DIRS` should gain `worldgen/include/worldgen/stages/matter` (the auditor's file). The lint is clean (0 findings).

## 5. Checks run (linux-gcc-release)

- Build without warnings. Lint: 0 findings.
- **Identity** against the 0.61.0 binary with the data of commit 5560520e, seeds 0, 1, 42 at 512 and 0, 7 at 1024: `hash --detail` goes from 98 to 106 lines; the only lines that differ are `file`, `schema` and `table meta`, plus the eight new `table matter*` lines. Both history reports differ in `generator_version` only. The world report differs in its header, versions, `stages`, `content_hash`, table counts, the `matter.*` keys and the new block.
- **20 default worlds** (seeds 1 to 20, 1024): every world generates and passes `report` and `report --matter` (so GM0 to GM8, the reader's recomputation). A separate SQL check of invariants 2, 5, 6, 7 and 9: no violation except invariant 9 on seed 13 (3.1 above). Every world is `floor` 0; none widened.
- Kind shares of the great matter: scourge 9, last_refuge 5, fallen_realm 3, dark_relic 2, hoard_regalia 1. The scourge at 45% is over GM3's 30%: uncalibrated. Lesser matters: 2 in 9 worlds, 1 in 8, none in 3.
- Poorest world by score: seed 14, "Krunk Stonehide, Scourge of the Derd League", score 525 (4 places in 2 regions, 3 actors, 2 keys, 6 events, no lesser matter). Poorest by richness: seed 13 (above).
- Determinism: seeds 3 and 9 give the same file with `--threads 1`. `--until hooks` leaves no block, and `report --matter` exits 3 there.
- The 24 hash cases generate; 16 have a `matter.txt`.

## 6. The default suite (run once, then the failed entries once more after the support lines)

198 of 234 entries pass. The 36 red entries fail on recorded versions, counts and pins that this stage moves (schema 36 in messages and `user_version`, 76 tables in `hash --detail`, the stage list, `content_hash`, world file and report hashes, the report header v21 where a golden holds the whole report, version-keyed switches such as `engine_is_038`):

`worldgen-tests-`: biomes, biomes-inspect, resources, regions, chronology, chronology-property, engine-worlds-resume, engine, history-report, timeline, markers, browser, relations, alliances, engineer-a, figures, depths, pantheon, artifacts-reader, guilds-golden, sites-golden, prizes-golden, hooks-golden, creatures-property-a, creatures-property-b, other.
`worldgen-cli-tests-`: passes-climate, biomes, resources-generate, regions, history-settings, chronology, engine, conflict, territory, other.

No pin or golden was re-recorded. The failures were classified from the failing check lines, not case by case.

## 7. For the determinism auditor

- `matter_kinds.cpp` and `matter_compose.cpp`: every choice is a minimum over an integer tuple; `std::map` and `std::set` keyed by ids only; no draw, no stream.
- The score's products stay in int64 (caps of 13.2).
- `stage.cpp`: seven existing `write_*` now also keep their rows for later stages; no byte of an earlier table moves (identity above).
- `matter_title.cpp`: the UTF-8 cut of the fallback title.
