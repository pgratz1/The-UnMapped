# P1-07 Mountain height: test writer's notes

Spec `docs/specs/p1-07-mountain-height.md` r1, mechanism (b) (lead: the open questions are closed; sections 2.1 and 15 do not apply). Branch `p1/07-tests`, from FA-04 at 0.39.0. Written from the spec, before the implementation; the tests do not compile until the implementation is merged.

## What was written

| File | What |
| --- | --- |
| `worldgen/tests/golden/p1-07-identity.txt` | T1's golden, recorded from 0.39.0 (below) |
| `tools/worldgen-cli/tests/cli_p1_07_identity_test.cpp` | T1: generates `geo-seed-42-512` and `hist-span-2000-512` with the arguments of `world-hashes.sh` and compares every `hash --detail` line but `file` and `table meta` with the golden; meta holds 0.40.0, 20 and the shipped content hash. Group `worldgen-cli-tests-other` |
| `worldgen/tests/p1_07_mountain_height_test.cpp` | T2 (`height_mm`, `water_depth_mm`, `height_text`), T3 (units, descriptions, value texts, the context overload equal to the two-argument form for every other layer, legend labels), T4 (header, the 9216 tangent vector through a report, the property over seeds 0 to 9 at 512 with `--until elevation`), T5 (schema 20, meta of a generated world). Group `worldgen-tests-other` |
| `worldgen/tests/p1_00_geography_reference.hpp` | the three reference sections at v3; `ref_height_text`, `ref_tan4(s2, version)`, `ref_ratio4`, `ref_s2` and `eight_keys(e, w, h, cols, version)`, the v2 and v3 texts of the eight keys for the property |
| `inspect_geography_test.cpp`, `inspect_geography_slope_test.cpp` | v3 values (heights as `height_text`, labels `20:` to `800:`, `15.6:` and `21.8:`, key `slope_p50_above_200m`, true tangents); the spec's worked example of section 7 line by line; the p50 cases read the key from the section (no library function name assumed) |
| `inspect_report_test.cpp`, `p0_04_reference.hpp`, the CLI report tests | header v3, 0.40.0, schema 20 |
| `inspect_layer_catalogue_test.cpp` | section 8's texts |
| `stages_elevation_passes_test.cpp`, `p1_01_passes_support.hpp` | `pass_col_m` as `height_text` |
| `db_writer_reader_test.cpp` | user_version 21 refused, and a new case: a schema-19 file is refused with the existing message |
| version and schema constants | every C++ test and adapter that stated 0.39.0 or schema 19 (GENERATOR_SPEC, SCHEMA_SPEC, `engine_is_034`/`_037` gates gain 0.40.0) |
| `reference/p1_elevation_reference.py` | `height_text`, `report_pass_lines(..., version=3)` (v2 kept with `version=2`), self-check strings at v3 plus the v2 ones |
| `reference/p0_world_check.py` | schema 20, generator 0.40.0, header v3 (the checker is otherwise stale since schema 5: its DDL list is P1-06's) |

## How the golden was made

`~/.cache/the-unmapped/build/fa-04/linux-gcc-release/tools/worldgen-cli/worldgen-cli` (`worldgen-cli 0.39.0 schema 19`), `--data <worktree>/game/data`: `generate --seed 42 --map-size 512` and `generate --seed 7 --map-size 512 --history-span 2000`, then `hash --db <world> --detail`; the lines `file` and `table meta` dropped (the `schema` line hashes the DDL, which P1-07 does not change, so it stays); each line prefixed with the case name. 62 detail lines per world, 60 kept.

## API names assumed (spec 3.2, 7)

- `HEIGHT_LAND_MM`, `HEIGHT_SEA_MM`, `height_mm`, `water_depth_mm(d, std::uint8_t w)`, constexpr, in `worldgen/stages/elevation.hpp`. The spec says namespace `worldgen`; the header's namespace is `worldgen::stages`. The test opens both and calls them unqualified, so either works.
- `worldgen::inspect::height_text(std::int64_t)` and `format_layer_value(std::string_view, std::int64_t, std::uint8_t)` in `worldgen/inspect/layer_catalogue.hpp`.
- `worldgen::inspect::REPORT_HEADER_V3` in `worldgen/inspect/report.hpp`.
- Kept as they are: `tan4` (the relief formula: 7 says "tan4 elsewhere is unchanged"), `slope_over`, `lowland_flat_share`, `slope_stats`, the `SLOPE_*` constants. The function `slope_p50_above_500m` is no longer called; the tests read the key from the section.

All new and edited C++ files were checked with `g++ -fsyntax-only` and the project's warning flags against the FA-04 headers plus a stub of these names.

## Readings and ambiguities of the spec

1. **History reports and four per-stage goldens are not byte-identical (spec 5 and 10.1 say they are).** The history report's `[settings]` prints `generator_version`, so every history report text changes at 0.40.0: the world-case and fixture hashes of `p3-07-report.txt`, `world-hashes.sh`'s `history.*.txt`, and the C++ whole-report hashes (`history_report_v3_test.cpp`, `history_report_fixtures_test.cpp`, `browser_report_test.cpp`, `history_guilds_fa03a_test.cpp`, ...). The fixture worlds the tests write carry the current generator and schema versions in `meta`, so the `table meta` lines of `p3-07-report.txt`, `p4-01-timeline.txt`, `p4-04-markers.txt` and `p4-05-browser.txt` change too. Changing the schema constant of the history references (`p3_report_reference.py` and `p4_timeline_reference.py` write it into fixture meta) would alter those goldens, so by the brief's rule they were **not** changed; this needs the lead's ruling (likely: the history references gain a 0.40.0 version switch and those goldens are re-recorded, which amends 10.1). The C++ literals `generator_version = 0.40.0` in fixture `[settings]` were updated, since the fixture takes the current version.
2. `height_text(0)`: 3.2 makes it `"0.0"` (e <= 0: one decimal), but 8.2 lists the hypsometric 0 stop as `"0.00 m"`. The tests accept either for the 0 stop and do not assert `height_text(0)` itself; `format_layer_value("elevation", 0)` is expected as `"0.0 m"` and a zero `max_step_m` as `"0.0"`, both by 3.2.
3. `format_layer_value("elevation", v)` for |v| above 2^61: `4 v` overflows; the spec does not say what the text is. P4-02's "never throws for any int64" case stays; the literal I64_MAX row was dropped.
4. `LayerSpec::scale` (10) and `display_unit` ("m") of `elevation` and `water_depth`: section 8 changes only the unit and description texts; the tests keep scale 10 and "m".
5. The tangent vector S2 = 50205 cannot come from any grid (50205 is not a sum of two squares), so it is checked on the reference only; S2 = 9216 is checked through a report.
6. `p1_climate_reference.py`: section 10.2 says to change its report lines; it prints only the climate keys (temperatures in tenths of a degree, rainfall), which v3 does not change, so it was left as it is.
7. `water_depth` with water code 0 or 1 and d != 0 ("otherwise tenths(v)"): read as sea units, `"1.5 m deep"` for 15.
8. T1 runs in `worldgen-cli-tests-other` (it generates two 512 worlds, one with history); the property of T4 runs ten elevation-only 512 worlds in `worldgen-tests-other`. If either entry grows too long they can take a `SHARD` line.

## What was run

- `p1_elevation_reference.py check`: 13,335 checks, 0 failures (260 s), with the v3 and v2 pass lines. `golden` does not call `report_pass_lines`, so `p1-01-elevation.txt` is unchanged; no other P1 reference was edited.
- `fa_04_orders_reference.py self-test`: 66 checks, 0 failures. `p3_names_reference.py check`: 5 failures (15.1 sizes: the name filter's `words` list holds 392 entries against the 391 it expects), present on the FA-04 base as well, since neither the script nor the data was touched here; for the validation specialist.
- No C++ test was run: the tests need the implementation.
