# Integration tests for worldgen-cli (spec P0-04 section 12), written by the
# test writer from the spec. A doctest executable that runs worldgen-cli and
# worldgen-cli-test-hooks as child processes, each with UNMAPPED_BUILD_ROOT
# and the current directory set to fresh directories under the build tree.

add_executable(worldgen-cli-tests
    main.cpp
    process.cpp
    cli_conventions_test.cpp
    cli_generate_test.cpp
    cli_render_test.cpp
    cli_report_test.cpp
    cli_hash_test.cpp
    cli_golden_test.cpp
)
target_link_libraries(worldgen-cli-tests PRIVATE worldgen::worldgen unmapped::doctest)
unmapped_project_target(worldgen-cli-tests)
# p0_04_reference.hpp: reference values shared with the library tests.
target_include_directories(worldgen-cli-tests PRIVATE "${PROJECT_SOURCE_DIR}/worldgen/tests")

# The binaries under test are built first and found by their exact paths.
add_dependencies(worldgen-cli-tests worldgen-cli worldgen-cli-test-hooks)
target_compile_definitions(worldgen-cli-tests PRIVATE
    WORLDGEN_CLI_PATH="$<TARGET_FILE:worldgen-cli>"
    WORLDGEN_CLI_TEST_HOOKS_PATH="$<TARGET_FILE:worldgen-cli-test-hooks>"
    # Scratch directories go under the build tree, never the source tree.
    UNMAPPED_CLI_TEST_TMP_ROOT="${CMAKE_CURRENT_BINARY_DIR}/cli-test-tmp"
    # Golden world hashes (P0-04 section 9), read in place, never written.
    UNMAPPED_P0_WORLDS_GOLDEN_PATH="${PROJECT_SOURCE_DIR}/worldgen/tests/golden/p0-worlds.txt"
    # P3-01: the history data directories that data roots built by the
    # tests copy (p3_01_history_fixture.hpp), read in place.
    UNMAPPED_HISTORY_FIXTURE_DIR="${PROJECT_SOURCE_DIR}/worldgen/tests/data/geo"
)


# Behaviour fixed after the P0-04 determinism audit: stdout write errors,
# dangling symbolic links at --out, the render size limit, UTF-16 input.
target_sources(worldgen-cli-tests PRIVATE cli_audit_test.cpp)

# render palettes and --composite map, report v2 [geography] (P1-00 10.2,
# 10.3 with appendix C; P0-04 amendment 16), on fixture worlds.
target_sources(worldgen-cli-tests PRIVATE cli_geography_test.cpp)
# P1 foundation: generate --until and --threads (spec P1-00 section 10.1,
# P0-04 amendment 16 (a)); the P0 worlds unchanged.
target_sources(worldgen-cli-tests PRIVATE cli_p1_generate_test.cpp)
# report with the step, slope and edge-run statistics (P1-00 10.3, keys of
# 2026-11-15); generate --data "" (P0-03 7.6); the composite size limit.
target_sources(worldgen-cli-tests PRIVATE cli_slope_report_test.cpp)
# generate --until elevation (P1-00 14 X1, X3 for the elevation stage; P1-01).
target_sources(worldgen-cli-tests PRIVATE cli_elevation_test.cpp)
# generate --until hydrology, report and render with the hydrology layers
# (P1-02 H9; P1-00 10.1 to 10.3, 14 X1 to X3), checked against the hydrology
# golden vectors. Slow checks in the doctest suite "hydrology-slow".
target_sources(worldgen-cli-tests PRIVATE cli_hydrology_test.cpp)
target_compile_definitions(worldgen-cli-tests PRIVATE
    UNMAPPED_P1_02_GOLDEN_PATH="${PROJECT_SOURCE_DIR}/worldgen/tests/golden/p1-02-hydrology.txt"
)
# The elevation revision "natural passes and final talus" (P1-01 fourth
# version): schema 2, table `pass`, the report pass keys.
target_sources(worldgen-cli-tests PRIVATE cli_passes_test.cpp)
target_compile_definitions(worldgen-cli-tests PRIVATE
    UNMAPPED_P1_01_GOLDEN_PATH="${PROJECT_SOURCE_DIR}/worldgen/tests/golden/p1-01-elevation.txt"
)
# generate --until climate, report keys and render palettes of the climate
# layers (P1-03 3 and 9; P1-00 10.1 to 10.3, 14 X1 to X3), checked against
# values recomputed from the layers and the climate golden vectors. Slow
# checks in the doctest suite "climate-slow".
target_sources(worldgen-cli-tests PRIVATE cli_climate_test.cpp)
target_compile_definitions(worldgen-cli-tests PRIVATE
    UNMAPPED_P1_03_GOLDEN_PATH="${PROJECT_SOURCE_DIR}/worldgen/tests/golden/p1-03-climate.txt"
)
# generate --until biomes, schema 3 (tables biome and climate), report keys,
# corrupt climate rows, render --layer biome, --composite biomes and the
# render help (P1-04 3 and 9; P1-03 9; P1-00 10.1 to 10.3), against the
# biome golden vectors and pixels decoded from the PNG (png_decode.hpp).
# Slow checks in the doctest suite "biomes-slow".
target_sources(worldgen-cli-tests PRIVATE cli_biomes_test.cpp)
target_compile_definitions(worldgen-cli-tests PRIVATE
    UNMAPPED_P1_04_GOLDEN_PATH="${PROJECT_SOURCE_DIR}/worldgen/tests/golden/p1-04-biomes.txt"
)
# generate --until resources, report keys, corrupt resources layers, render
# with the `score` palette and the render help (P1-05 3 and 9; P1-00 10.1 to
# 10.3), against the resources golden vectors and pixels decoded from the
# PNG. Slow checks in the doctest suite "resources-slow".
target_sources(worldgen-cli-tests PRIVATE cli_resources_test.cpp)
target_compile_definitions(worldgen-cli-tests PRIVATE
    UNMAPPED_P1_05_GOLDEN_PATH="${PROJECT_SOURCE_DIR}/worldgen/tests/golden/p1-05-resources.txt"
)
# The default run with the regions stage (ids 1 to 19), hash --detail and
# report with the three region tables, the region keys, render of the layer
# region (`ids`) and the composite `regions`, the schema 5 refusal of
# version 4 worlds and the loader's messages for bad regions tuning (P1-06
# 3, 4 and 9; P0-02 amendment 17; P0-03 amendment 17; P0-04 amendment 18),
# against the regions golden vectors and pixels decoded from the PNG. Slow
# checks in the doctest suite "regions-slow".
target_sources(worldgen-cli-tests PRIVATE cli_regions_test.cpp)
target_compile_definitions(worldgen-cli-tests PRIVATE
    UNMAPPED_P1_06_GOLDEN_PATH="${PROJECT_SOURCE_DIR}/worldgen/tests/golden/p1-06-regions.txt"
)

# generate with the world-creation settings of P3-01 6 (flags and settings
# keys, their usage and input errors) and the --until none worlds of the
# three data roots against the content hashes of p3-01-data.txt (P3-01 8.2,
# 8.3). Shares p3_01_history_*.hpp with the library tests.
target_sources(worldgen-cli-tests PRIVATE cli_history_settings_test.cpp)
target_compile_definitions(worldgen-cli-tests PRIVATE
    UNMAPPED_P3_01_GOLDEN_PATH="${PROJECT_SOURCE_DIR}/worldgen/tests/golden/p3-01-data.txt"
    UNMAPPED_TEST_SOURCE_ROOT="${PROJECT_SOURCE_DIR}"
)

# generate with the chronology stage (P3-03): --until chronology and
# history, the unknown-stage message, [chronology] and hash --detail against
# p3-03-chronology.txt, the data checks as input errors, the history flags
# in meta (test pattern, every value, flag over file), the corrupt cases of
# report, and the hist-* cases of world-hashes.sh. Slow checks in the
# doctest suite "chronology-slow".
target_sources(worldgen-cli-tests PRIVATE cli_chronology_test.cpp)
target_compile_definitions(worldgen-cli-tests PRIVATE
    UNMAPPED_P3_03_GOLDEN_PATH="${PROJECT_SOURCE_DIR}/worldgen/tests/golden/p3-03-chronology.txt"
)

# generate with the history stage (P3-04): the default run and --until
# history, --until chronology, [history] and hash --detail against
# p3-04-engine.txt, the corrupt cases of report, and the case list of
# world-hashes.sh. Slow checks in the doctest suite "history-slow".
target_sources(worldgen-cli-tests PRIVATE cli_history_test.cpp)
# report --history (spec P3-07 4, 14.2): both levels against the golden report
# hashes, --out and --force, the usage errors, worlds without history, a
# schema 6 file, no CR, TZ and LANG.
target_sources(worldgen-cli-tests PRIVATE cli_history_report_test.cpp)
target_compile_definitions(worldgen-cli-tests PRIVATE
    UNMAPPED_P3_07_GOLDEN_PATH="${PROJECT_SOURCE_DIR}/worldgen/tests/golden/p3-07-report.txt"
)
target_compile_definitions(worldgen-cli-tests PRIVATE
    UNMAPPED_P3_04_GOLDEN_PATH="${PROJECT_SOURCE_DIR}/worldgen/tests/golden/p3-04-engine.txt"
)

# generate with peoples and conflict (P3-06, generator 0.16.0; replaces the
# P3-05 file, whose golden worlds are the peoples-only configuration checked
# through the library): a golden world's [history] and hash --detail against
# p3-06-conflict.txt, --threads 5, --event-intensity and --civs-per-race,
# --until chronology. Slow checks in "history-slow".
target_sources(worldgen-cli-tests PRIVATE cli_history_conflict_test.cpp)
target_compile_definitions(worldgen-cli-tests PRIVATE
    UNMAPPED_P3_06_GOLDEN_PATH="${PROJECT_SOURCE_DIR}/worldgen/tests/golden/p3-06-conflict.txt"
)

# CTest entries, as for worldgen-tests (cmake/UnmappedTestShards.cmake):
# groups of source files run in parallel, worldgen-cli-tests-other for every
# file not named here, and worldgen-cli-tests-partition. Each test case uses
# its own Sandbox (counter and process id), so the groups never share a
# scratch path. Costs are seconds under linux-gcc-release (generator 0.10.0);
# timeout 3600 s per entry on every preset.
# render --composite territory and --year (P4-01 7 and 13.6; P0-04
# amendment 23): the default name, the usage errors and the year range, the
# worlds without layers or history, the help text, and the PNG's pixels
# against the library's render_territory.
target_sources(worldgen-cli-tests PRIVATE cli_territory_test.cpp)
# render --markers and --faded (P4-04 7 and 10.5; P0-04 amendment 24), with
# the PNG's pixels against the library's draw_markers.
target_sources(worldgen-cli-tests PRIVATE cli_markers_test.cpp)
# P1-07 10.2 T1 (mountain height, mechanism (b)): two world-hashes.sh cases
# generated at 0.40.0 equal the 0.39.0 golden but for meta.
target_sources(worldgen-cli-tests PRIVATE cli_p1_07_identity_test.cpp)
# P6-03 road network (docs/specs/p6-03-road-network.md r1): --until history and routes, report v4, render --markers
# with routes; every case returns with a MESSAGE before integration (UNMAPPED_P603_API, generator 0.45.0).
target_sources(worldgen-cli-tests PRIVATE cli_routes_test.cpp)
# P6-04 sites and dungeon records (docs/specs/p6-04-sites-dungeon-records.md r2): --until routes and sites, report v5,
# render --markers with derived sites; every case returns with a MESSAGE before integration (UNMAPPED_P604_API, 0.46.0).
target_sources(worldgen-cli-tests PRIVATE cli_sites_test.cpp)
target_sources(worldgen-cli-tests PRIVATE cli_marks_test.cpp)
target_sources(worldgen-cli-tests PRIVATE cli_prizes_test.cpp)
target_sources(worldgen-cli-tests PRIVATE cli_spellbooks_test.cpp)
target_sources(worldgen-cli-tests PRIVATE cli_ferries_test.cpp)
target_sources(worldgen-cli-tests PRIVATE cli_hooks_test.cpp)
target_sources(worldgen-cli-tests PRIVATE cli_floor_test.cpp)
target_sources(worldgen-cli-tests PRIVATE cli_rock_test.cpp)
target_sources(worldgen-cli-tests PRIVATE cli_plans_test.cpp)
target_sources(worldgen-cli-tests PRIVATE cli_plans_p608b_test.cpp)
target_sources(worldgen-cli-tests PRIVATE cli_plans_p608c_test.cpp)
target_sources(worldgen-cli-tests PRIVATE cli_creatures_p608a_test.cpp)
target_sources(worldgen-cli-tests PRIVATE cli_sky_p608d_test.cpp)
target_sources(worldgen-cli-tests PRIVATE cli_structures_p609_test.cpp)
target_sources(worldgen-cli-tests PRIVATE cli_structures_p609d_test.cpp)
target_sources(worldgen-cli-tests PRIVATE cli_monsters_p609a_test.cpp)
target_sources(worldgen-cli-tests PRIVATE cli_matter_p609b_test.cpp)
target_sources(worldgen-cli-tests PRIVATE cli_matter_p609e_test.cpp)
# P6-09f audit fixes (docs/specs/p6-09f-audit-fixes.md 12.3): the output is never the input, temporary files, faults
# of the replacement (T9 to T14); the mode table of render, the great matter in the final year only (T15 to T18).
target_sources(worldgen-cli-tests PRIVATE cli_output_safety_p609f_test.cpp cli_render_options_p609f_test.cpp)
# cli_plans_p608c_test.cpp edits a world copy by SQL (P6-08c 17)
target_link_libraries(worldgen-cli-tests PRIVATE unmapped::sqlite3)
target_compile_definitions(worldgen-cli-tests PRIVATE
    UNMAPPED_P1_07_IDENTITY_GOLDEN_PATH="${PROJECT_SOURCE_DIR}/worldgen/tests/golden/p1-07-identity.txt"
)

unmapped_add_doctest_shards(worldgen-cli-tests
    TIMEOUT 3600
    SHARD hydrology-elevation 13 "*cli_hydrology_test.cpp,*cli_elevation_test.cpp"
    SHARD passes-climate 12 "*cli_passes_test.cpp,*cli_climate_test.cpp"
    SHARD biomes 9 "*cli_biomes_test.cpp"
    SHARD resources-generate 10 "*cli_resources_test.cpp,*cli_generate_test.cpp"
    SHARD regions 12 "*cli_regions_test.cpp"
    SHARD history-settings 6 "*cli_history_settings_test.cpp"
    SHARD chronology 20 "*cli_chronology_test.cpp"
    SHARD engine 15 "*cli_history_test.cpp"
    SHARD conflict 27 "*cli_history_conflict_test.cpp"
    SHARD territory 20 "*cli_territory_test.cpp,*cli_markers_test.cpp"
    SHARD routes 20 "*cli_routes_test.cpp"
    SHARD sites 20 "*cli_sites_test.cpp"
    SHARD marks 20 "*cli_marks_test.cpp"
    SHARD prizes 20 "*cli_prizes_test.cpp"
    SHARD spellbooks 20 "*cli_spellbooks_test.cpp"
    SHARD ferries 20 "*cli_ferries_test.cpp"
    SHARD hooks 20 "*cli_hooks_test.cpp"
    SHARD floor 20 "*cli_floor_test.cpp"
    SHARD rock 20 "*cli_rock_test.cpp"
    SHARD plans 20 "*cli_plans_test.cpp"
    SHARD plans-p608b 20 "*cli_plans_p608b_test.cpp"
    SHARD plans-p608c 20 "*cli_plans_p608c_test.cpp"
    SHARD creatures 20 "*cli_creatures_p608a_test.cpp"
    SHARD sky 20 "*cli_sky_p608d_test.cpp"
    SHARD structures 20 "*cli_structures_p609_test.cpp"
    SHARD structures-p609d 20 "*cli_structures_p609d_test.cpp"
    SHARD named-monsters 20 "*cli_monsters_p609a_test.cpp"
    SHARD matter 20 "*cli_matter_p609b_test.cpp"
    SHARD matter-sides 20 "*cli_matter_p609e_test.cpp"
    SHARD output-safety 5 "*cli_output_safety_p609f_test.cpp"
    SHARD render-options 20 "*cli_render_options_p609f_test.cpp"
    REST other 10
    # The *-slow suites (label slow), as for worldgen-tests; costs measured
    # 2026-11-21 at 0.18.0.
    SLOW slow-history-regions 210 "*-slow" "*cli_history_conflict_test.cpp,*cli_chronology_test.cpp,*cli_regions_test.cpp"
    SLOW slow-geography 210 "*-slow" "*cli_resources_test.cpp,*cli_hydrology_test.cpp,*cli_climate_test.cpp,*cli_biomes_test.cpp"
    SLOW_REST slow-other 10 "*-slow"
)
