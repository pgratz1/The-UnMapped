# worldgen: the world generator library. No engine dependencies: it must
# never link or include Godot.

add_library(worldgen STATIC
    src/version.cpp
    # Deterministic core, spec P0-01.
    src/core/checked.cpp
    src/core/decimal.cpp
    src/core/error.cpp
    src/core/fx.cpp
    src/core/hash.cpp
    src/core/math.cpp
    src/core/noise.cpp
    src/core/rng.cpp
    src/core/roman.cpp
    src/core/sha256.cpp
    src/core/wide.cpp
    # World database layer, spec P0-02.
    src/db/file_header.cpp
    src/db/layer_blob.cpp
    src/db/output_file.cpp
    src/db/reader.cpp
    src/db/result.cpp
    src/db/rows.cpp
    src/db/schema.cpp
    src/db/sqlite_util.cpp
    src/db/testing.cpp
    src/db/utf8_path.cpp
    src/db/writer.cpp
    # TOML loader, spec P0-03. toml_document.cpp is the only file that
    # includes toml++.
    src/data/common.cpp
    src/data/content.cpp
    src/data/encoding.cpp
    src/data/kinds.cpp
    src/data/kinds_guilds.cpp
    src/data/kinds_history.cpp
    src/data/kinds_orders.cpp
    src/data/kinds_roads.cpp
    src/data/kinds_hooks.cpp
    src/data/kinds_matter.cpp
    src/data/kinds_rock.cpp
    src/data/kinds_sky.cpp
    src/data/kinds_structures.cpp
    src/data/kinds_plans.cpp
    src/data/kinds_names.cpp
    src/data/load_error.cpp
    src/data/schema.cpp
    src/data/settings.cpp
    src/data/text.cpp
    src/data/toml_document.cpp
    src/data/value.cpp
    # worldgen-cli support, spec P0-04: generation pipeline, the P0
    # test-pattern stage, and render / report / hash.
    src/generate.cpp
    src/stages/test_pattern.cpp
    src/inspect/hashes.cpp
    src/inspect/layer_catalogue.cpp
    src/inspect/markers.cpp
    src/inspect/render.cpp
    src/inspect/report.cpp
    # P1 foundation (P1-00): parallel blocks (P0-01 4.2 as amended), the
    # stage pipeline (P1-00 3, 5.1, 10.1), the data root (P0-03 7.6) and the
    # shared geography algorithms (P1-00 7, P1-01 4.1).
    src/core/parallel.cpp
    src/stages/stage.cpp
    src/data/data_root.cpp
    src/geo/components.cpp
    src/geo/flow.cpp
    src/geo/grid.cpp
    src/geo/noise.cpp
    src/geo/noise_schema.cpp
    src/geo/select.cpp
    src/geo/terrain.cpp
    # Geography stages (P1-01 onward).
    src/stages/elevation.cpp
    src/stages/elevation_passes.cpp
    src/stages/hydrology.cpp
    src/stages/biomes.cpp
    src/stages/regions.cpp
    src/stages/resources.cpp
    src/stages/climate.cpp
    # History (P3-02 onward): keyed draws and the name generator.
    src/history/draw.cpp
    src/history/names.cpp
    # P3-03: the history settings, the data checks across kinds and the
    # chronology stage with its report section.
    src/history/data_checks.cpp
    src/history/digest.cpp
    src/history/digest_tables.cpp
    src/history/params.cpp
    src/stages/chronology.cpp
    src/inspect/chronology.cpp
    # P3-04: the history stage as an engine with stub subsystems, the event
    # catalogue and its renderer, and the [history] report section.
    src/history/figures.cpp
    src/history/pantheon.cpp
    src/history/pantheon_cults.cpp
    src/history/pantheon_faiths.cpp
    src/history/artifacts.cpp
    src/history/artifacts_moves.cpp
    src/history/artifacts_corrupt.cpp
    src/history/artifacts_deed.cpp
    src/history/artifact_checks.cpp
    src/history/guild_checks.cpp
    src/history/guilds.cpp
    src/history/guilds_names.cpp
    src/history/order_checks.cpp
    src/history/orders.cpp
    src/history/orders_names.cpp
    src/history/road_checks.cpp
    src/history/roads.cpp
    src/history/roads_sea.cpp
    src/history/vassalage.cpp
    src/history/vassalage_checks.cpp
    src/history/faith_checks.cpp
    src/history/engine.cpp
    src/history/event_catalogue.cpp
    src/history/inputs.cpp
    src/history/conflict.cpp
    src/history/conflict_war.cpp
    src/history/monsters.cpp
    src/history/monsters_deep.cpp
    src/history/monsters_myth.cpp
    src/history/relations.cpp
    src/history/alliances.cpp
    src/history/renaming.cpp
    src/history/peoples.cpp
    src/history/peoples_geo.cpp
    src/history/schedule.cpp
    src/history/stubs.cpp
    src/stages/history.cpp
    src/inspect/history.cpp
    src/inspect/history_browser.cpp
    src/inspect/history_report.cpp
    # P4-01: the timeline, the civilization colours and the territory image.
    src/history/timeline.cpp
    src/inspect/territory.cpp
    # P6-05b: river shapes for the viewer's lines (no world byte).
    src/inspect/map_lines.cpp
    # P6-03: the road network (stage routes), its reader, report and drawing.
    src/derive/routes.cpp
    src/derive/routes_trace.cpp
    src/derive/routes_smooth.cpp
    src/derive/routes_trails.cpp
    src/derive/routes_points.cpp
    src/derive/route_checks.cpp
    src/inspect/route_index.cpp
    src/inspect/routes_report.cpp
    src/inspect/routes_draw.cpp
    # P6-04: sites and dungeon records (stage sites), its reader, report and drawing.
    src/derive/sites.cpp
    src/derive/sites_place.cpp
    src/derive/sites_dungeon.cpp
    src/derive/sites_prizes.cpp
    src/derive/site_checks.cpp
    src/inspect/site_index.cpp
    src/inspect/sites_report.cpp
    src/inspect/sites_draw.cpp
    # P6-05: land marks (stage marks), its reader, report and drawing.
    src/derive/marks.cpp
    src/derive/places.cpp
    src/derive/spellbook_checks.cpp
    src/derive/spellbooks.cpp
    src/derive/chronicles.cpp
    src/derive/hook_checks.cpp
    src/derive/hooks.cpp
    src/derive/hooks_templates.cpp
    src/derive/mark_checks.cpp
    src/inspect/land_mark_index.cpp
    src/inspect/marks_report.cpp
    src/inspect/spellbook_index.cpp
    src/inspect/spellbooks_report.cpp
    src/inspect/hook_index.cpp
    src/inspect/hooks_report.cpp
    src/derive/matter.cpp
    src/derive/matter_kinds.cpp
    src/derive/matter_compose.cpp
    src/derive/matter_title.cpp
    src/derive/matter_checks.cpp
    src/derive/matter_sides.cpp
    src/derive/matter_links.cpp
    src/derive/matter_rumours.cpp
    src/inspect/matter_index.cpp
    src/inspect/matter_report.cpp
    src/derive/rock.cpp
    src/derive/rock_checks.cpp
    src/derive/rock_draw.cpp
    src/inspect/rock_index.cpp
    src/inspect/rock_report.cpp
    src/derive/sky.cpp
    src/derive/sky_stars.cpp
    src/derive/sky_checks.cpp
    src/inspect/sky_index.cpp
    src/inspect/sky_report.cpp
    src/inspect/sky_draw.cpp
    src/inspect/marks_draw.cpp
    src/derive/plans.cpp
    src/derive/plans_ground.cpp
    src/derive/plans_frame.cpp
    src/derive/plans_parts.cpp
    src/derive/plans_access.cpp
    src/derive/plans_character.cpp
    src/derive/plan_checks.cpp
    src/inspect/plan_index.cpp
    src/inspect/plans_report.cpp
    src/inspect/plans_draw.cpp
    src/data/kinds_creatures.cpp
    src/derive/moods.cpp
    src/derive/mood_checks.cpp
    src/derive/creatures.cpp
    src/derive/creatures_anchor.cpp
    src/derive/creature_checks.cpp
    src/inspect/derived_world.cpp
    src/inspect/land_mood_index.cpp
    src/inspect/creature_index.cpp
    src/inspect/creatures_report.cpp
    src/inspect/creatures_draw.cpp
    src/derive/structures.cpp
    src/derive/structures_ground.cpp
    src/derive/structures_grow.cpp
    src/derive/structures_built.cpp
    src/derive/structures_mine.cpp
    src/derive/structures_crypt.cpp
    src/derive/structures_hold.cpp
    src/derive/structures_hold_rich.cpp
    src/derive/structures_items.cpp
    src/derive/structures_wear.cpp
    src/derive/structures_dug.cpp
    src/derive/structures_stage.cpp
    src/derive/structure_checks.cpp
    src/inspect/structure_index.cpp
    src/inspect/structures_report.cpp
    src/inspect/structures_draw.cpp
)
add_library(worldgen::worldgen ALIAS worldgen)
target_include_directories(worldgen
    PUBLIC  "${CMAKE_CURRENT_SOURCE_DIR}/include"
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src"
)
target_compile_features(worldgen PUBLIC cxx_std_20)
# toml++ stays out of the public headers (P0-03); PRIVATE so the parser is
# an implementation detail of worldgen.
target_link_libraries(worldgen PRIVATE unmapped::tomlplusplus)
unmapped_project_target(worldgen)
# SQLite is used by src/db/ only; no public header includes sqlite3.h.
target_link_libraries(worldgen PRIVATE unmapped::sqlite3)

# Inspection additions of P1 (spec P1-00 10.3): the [geography] statistics
# of report v2. Kept in its own target_sources call so that branches adding
# other sources merge cleanly.
target_sources(worldgen PRIVATE
    src/inspect/geography.cpp
)

# Parallel blocks (src/core/parallel.cpp) use std::thread.
find_package(Threads REQUIRED)
target_link_libraries(worldgen PUBLIC Threads::Threads)

# The default data root of P0-03 7.6: game/data/ in the source tree, recorded
# at configure time into a header in the build tree (never the source tree).
# Only src/data/data_root.cpp includes it; the path locates data files and
# never reaches a world file or a hash.
cmake_path(SET UNMAPPED_CONFIGURED_DATA_ROOT NORMALIZE "${CMAKE_CURRENT_SOURCE_DIR}/../game/data")
configure_file(src/data/data_root_config.hpp.in
               "${CMAKE_CURRENT_BINARY_DIR}/generated/data_root_config.hpp" @ONLY)
target_include_directories(worldgen PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")

if(UNMAPPED_BUILD_TESTS)
    add_subdirectory(tests)
endif()
