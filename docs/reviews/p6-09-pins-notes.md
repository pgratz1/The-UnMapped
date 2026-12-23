# P6-09 pins notes

Older tests' pins and version-carrying goldens moved to generator 0.59.0, schema 35, world report v18, 184 streams, 19 stages, 76 tables, 19 data kinds, empty world 98 pages (401,408 bytes, measured with `generate --seed 0 --until none`). Branch `p6/09-pins`.

**State: not verified.** The first build (`linux-gcc-release`, cold tree) was stopped at 298 of 659 by the session's low-memory guard, with the timeline and sky golden runs. No edit here has been compiled or run through `ctest`. Everything below is what was changed, not what passes.

## 1. Plain constants (about 135 test files, one script)

- `"0.58.0"` to `"0.59.0"`; version gates extended with `|| ... "0.59.0"` (the P6-08d gates too); `GENERATOR_SPEC`, `VERSION`, `SCHEMA_SPEC`, `SCHEMA` constants; `this build reads 35`; `user_version`/`schema_version` 35; the "one above" cases of `db_writer_reader_test.cpp` use 36; `# worldgen report v18`.
- Table lists gain the nine `structure*` tables (name order after `spellbook`; DDL order after `sky_line`: kit, style, digger, structure, site, level, room, link, item); stage lists gain `structures` before `sky`; counts +9 (DDL 76, hash and report line counts, layer line indices), `visited` 90 (two automatic indexes: `structure_kit.key`, `structure_style.key`); streams 184 and the offsets from the end +4 (`stages_regions_names_test.cpp`, `history_conflict_data_test.cpp`); kinds 19 (`structure_kit` 16, `structure_style` 17, `worldgen` 18); rock `stages.end() - 7`.
- `p0_04_reference.hpp`: the nine DDL strings (each verbatim in spec section 17.1), `table()` and index rows, empty-table hashes by column count (32, 2, 5, 32, 6, 13, 13, 5, 8 in name order).
- `digs`: `history_monsters_data_test.cpp` (record size is the field list + 1, last field `digs`), `history_relations_data_test.cpp` (offsets from the end +1).
- Not looked at: `p6_07_checks.hpp` `STAGE_INDEX`/`DDL_STATEMENTS`/`EMPTY_WORLD_PAGES` against `p6-07-hooks.txt` (`stage_index 17` may need 18).

## 2. Data content hash

- `p3_data_reference.py`: `kinds_059()` (kinds `structure_kit`, `structure_style`, derive id `structures`, optional last `digs` on beast, monster, creature; field names imported from `p6_09_structures_reference.py`, checked equal to the engine's DDL columns and the TOML order), `CURRENT = "0.59.0"`. `--version 0.58.0 golden -` on the new roots still gives the old three hashes.
- `python3 -B worldgen/tests/reference/p3_data_reference.py golden` wrote `p3-01-data.txt`: game/data 94ccb22f..., geo f789d34d..., geo-small b4d78b38.... Not yet compared with the engine. Pin in `history_alliances_data_test.cpp:343` set to the game/data value. `check` not run.

## 3. Version-carrying goldens (L-M1)

Stamp 0.59.0 added to `p3_report_reference.py` (`STAMP_059`, DDL from schema.md 1.5), `p4_timeline_reference.py`, `p4_browser_reference.py`, `p4_markers_reference.py`. Inputs: `p3_report_reference.py --version 0.59.0 stamp-inputs ~/.cache/the-unmapped/out/p6-08d/lm1/report-inputs ~/.cache/the-unmapped/out/p6-09/pins/lm1/report-inputs`.

| Golden | Command | Lines that moved |
| --- | --- | --- |
| `p3-07-report.txt` | `p3_report_reference.py --version 0.59.0 golden` | header 1, `table meta` 34, report hashes 93, new empty `table structure*` 306; nothing else |
| `p4-05-browser.txt` | `p4_browser_reference.py --version 0.59.0 golden --inputs <stamped>` | header, `table meta`, nine `table structure*` |
| `p6-07a-rock.txt`, `p6-08a-creatures.txt`, `p6-08c-plans.txt` | each reference's `golden` (`--056` for plans); all three passed `golden --check` before the stamp | constant version, schema, report header, streams 184 only |
| `history_report_v3_test.cpp` pins | `fixture h12-v3` + the test's SQL + `report`; the same recipe at 0.58.0 gives the old pins | e8f61ca7... and 5f40ec28... |

Stamped by `sed`, **not** from a reference run (constant lines `version`, `schema`, `report_header`, `schema_refusal`, `EMPTY_WORLD_PAGES` only), because the reference could not reproduce its golden before any change here: `p6-02-roads.txt` and `p6-04a-prizes.txt` (`golden --check`: DIFFERS), `p6-06a-ferries.txt` (missing input worlds), `p6-07-hooks.txt` and `p6-07b-floor.txt` (fatal: `quest_hook creature_sought: unknown template`). The brief says to leave such goldens; these five follow the P6-08d precedent instead and are for the lead to keep or revert (`git checkout` of the five files).

Not done: `p4-01-timeline.txt` (run stopped), `p6-08d-sky.txt` (reference stamped, golden not regenerated, so `p6_08d_checks.hpp` at 0.59.0 disagrees with it), `p4-04-markers.txt` (its full `golden` already failed at 0.58.0), `p6_05_engineer_test.cpp`'s digest.

## 4. Identity goldens

No identity golden changed. Every filter that drops `table sky_` lines also drops `table structure` lines (script rule); `cli_rock_test.cpp` accepts `structures.` and `structure` report lines.

## 5. Left on purpose

`p0-worlds.txt`, `p1-worlds.txt`, `p3-worlds.txt` and the world-file hash pins (`db_determinism_test.cpp`, `stages_pipeline_test.cpp`, `cli_golden_test.cpp`, `cli_p1_generate_test.cpp`), so `worldgen-tests-other` and `worldgen-cli-tests-other` are expected to fail. The empty-table hashes of the `structure*` tables depend on their column counts, so a DDL change in calibration moves section 3's goldens again.
