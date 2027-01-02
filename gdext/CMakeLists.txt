# gdext: the Godot GDExtension of The Unmapped (phase P2). Built only with
# -DUNMAPPED_BUILD_GDEXT=ON. It links worldgen; worldgen never links it.
#
# Where Godot finds the library (gdext/README.md, "How the project finds the
# extension"): the build assembles a run copy of the Godot project under the
# build tree, <build>/game/, whose entries are links to the files and
# folders of the repository's game/ and whose bin/ folder is the real output
# directory of this library. Godot is always run on that copy, so its
# .godot/ cache and the library live in the build tree and nothing is
# written into the repository.

set(UNMAPPED_GODOT_PROJECT_DIR "${CMAKE_BINARY_DIR}/game" CACHE INTERNAL
    "Run copy of the Godot project (links to game/ plus bin/)")

# Where the art comes from: the checkout's game/assets/ or the fetched archives
# (cmake/UnmappedArt.cmake sets UNMAPPED_ART_DIR).
include(cmake/UnmappedArt.cmake)

# The plain-C++ parts of the 3D terrain preview (spec V3D-01 6, V3D-02 8, V3D-03 5, 6): no Godot
# types, so the unit tests (gdext-terrain-tests) link them without Godot.
add_library(unmapped_terrain_core STATIC
    src/terrain/terrain_data.cpp
    src/terrain/fly_state.cpp
    src/terrain/flat_walk.cpp
    src/terrain/walk_collide.cpp
    src/terrain/ground.cpp
    src/terrain/vegetation.cpp
    src/terrain/placeholder_meshes.cpp
    src/terrain/near_cells.cpp
    src/terrain/look.cpp
    src/terrain/atmosphere.cpp
    src/terrain/shadow_fit.cpp
    src/terrain/moods.cpp
    src/terrain/motes.cpp
    src/terrain/wind.cpp
    src/terrain/weather.cpp
    src/terrain/markers3d.cpp
    src/terrain/detail.cpp
    src/terrain/rock_relief.cpp
    src/terrain/alpine.cpp
    src/terrain/rock_shader.cpp
    src/terrain/ground_relief.cpp
    src/terrain/steep_shader.cpp
    src/terrain/crags.cpp
    src/terrain/boulders.cpp
    src/terrain/rock_footprint.cpp
    src/terrain/water.cpp
    src/terrain/water_edges.cpp
    src/terrain/texture_set.cpp
    src/terrain/species.cpp
    src/terrain/bog.cpp
    src/terrain/cover.cpp
    src/terrain/pick.cpp
    src/terrain/corruption.cpp
    src/terrain/credits.cpp
    src/terrain/perf.cpp
    src/terrain/stereo_proxy.cpp
    src/terrain/vr_move.cpp
    src/terrain/vr_walk.cpp
    src/props/prop_room_core.cpp
    src/terrain/frame_trace.cpp
    src/terrain/frame_cost.cpp
    src/terrain/lod_study.cpp
)
target_include_directories(unmapped_terrain_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(unmapped_terrain_core PUBLIC worldgen::worldgen PRIVATE unmapped::tomlplusplus)
target_compile_features(unmapped_terrain_core PUBLIC cxx_std_20)
set_target_properties(unmapped_terrain_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
unmapped_project_target(unmapped_terrain_core)

# The frame trace's reader (no Godot): gdext-trace summary <file.trace>
# prints the summary a VR run prints at exit (gdext/README.md, "The frame trace").
add_executable(gdext-trace tools/trace/gdext_trace.cpp)
target_link_libraries(gdext-trace PRIVATE unmapped_terrain_core)
unmapped_project_target(gdext-trace)

add_library(unmapped_gdext SHARED
    src/register_types.cpp
    src/terrain/terrain_preview.cpp
    src/terrain/terrain_check.cpp
    src/terrain/terrain_check_ground.cpp
    src/terrain/terrain_check_crags.cpp
    src/terrain/terrain_check_alpine.cpp
    src/terrain/terrain_check_near.cpp
    src/terrain/terrain_preview_near.cpp
    src/terrain/terrain_preview_markers.cpp
    src/terrain/terrain_check_markers.cpp
    src/terrain/terrain_check_detail.cpp
    src/terrain/terrain_check_relief.cpp
    src/terrain/terrain_check_water.cpp
    src/terrain/terrain_preview_textures.cpp
    src/terrain/terrain_check_textures.cpp
    src/terrain/terrain_preview_models.cpp
    src/terrain/terrain_preview_species.cpp
    src/terrain/terrain_preview_corruption.cpp
    src/terrain/terrain_preview_cover.cpp
    src/terrain/terrain_preview_pick.cpp
    src/terrain/terrain_preview_perf.cpp
    src/terrain/terrain_preview_vr.cpp
    src/terrain/terrain_preview_atmosphere.cpp
    src/terrain/terrain_preview_weather.cpp
    src/terrain/terrain_preview_motes.cpp
    src/terrain/terrain_preview_wind.cpp
    src/terrain/terrain_preview_trace.cpp
    src/terrain/terrain_preview_cost.cpp
    src/terrain/terrain_preview_study.cpp
    src/terrain/terrain_preview_water.cpp
    src/terrain/terrain_preview_crags.cpp
    src/terrain/terrain_preview_foot.cpp
    src/terrain/terrain_preview_walk.cpp
    src/terrain/terrain_check_walk.cpp
    src/terrain/terrain_check_walk_rocks.cpp
    src/terrain/terrain_check_walk_wood.cpp
    src/terrain/stereo_proxy_interface.cpp
    src/terrain/vr_session.cpp
    src/props/prop_room.cpp
    src/props/prop_room_load.cpp
    src/props/prop_room_check.cpp
    src/terrain/terrain_check_perf.cpp
    src/terrain/terrain_check_atmosphere.cpp
    src/terrain/terrain_check_wind.cpp
    src/terrain/terrain_check_models.cpp
    src/terrain/terrain_check_species.cpp
    src/world_file.cpp
    src/world_layer.cpp
    src/viewer/history_state.cpp
    src/viewer/history_state_hooks.cpp
    src/viewer/history_state_matter.cpp
    src/viewer/route_strokes.cpp
    src/viewer/smooth_map.cpp
    src/viewer/browser_state.cpp
    src/viewer/playback_state.cpp
    src/viewer/viewer_model.cpp
    src/viewer/viewer_model_browser.cpp
    src/viewer/viewer_model_playback.cpp
    src/viewer/viewer_model_hooks.cpp
    src/viewer/viewer_model_matter.cpp
    src/viewer/year_marks.cpp
    src/viewer/layer_map_view.cpp
    src/viewer/viewer_screen.cpp
    src/viewer/viewer_screen_browser.cpp
    src/viewer/viewer_screen_playback.cpp
    src/viewer/viewer_check.cpp
    src/viewer/viewer_check_browser.cpp
    src/viewer/viewer_check_playback.cpp
    src/viewer/viewer_check_spellbooks.cpp
    src/viewer/viewer_check_hooks.cpp
    src/viewer/viewer_check_creatures.cpp
    src/viewer/viewer_check_monsters.cpp
    src/viewer/viewer_check_matter.cpp
    src/viewer/viewer_check_rock.cpp
    src/viewer/viewer_check_plans.cpp
    src/viewer/plan_shapes.cpp
    src/viewer/viewer_check_layout.cpp
    src/viewer/viewer_check_zoom.cpp
)
target_include_directories(unmapped_gdext PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(unmapped_gdext PRIVATE unmapped_terrain_core worldgen::worldgen unmapped::godot-cpp)
target_compile_features(unmapped_gdext PRIVATE cxx_std_20)
unmapped_project_target(unmapped_gdext)

# Library file name is the one in game/unmapped.gdextension:
#   Linux   bin/libunmapped_gdext.so
#   Windows bin/unmapped_gdext.dll
set_target_properties(unmapped_gdext PROPERTIES
    OUTPUT_NAME unmapped_gdext
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON
    LIBRARY_OUTPUT_DIRECTORY "${UNMAPPED_GODOT_PROJECT_DIR}/bin"
    RUNTIME_OUTPUT_DIRECTORY "${UNMAPPED_GODOT_PROJECT_DIR}/bin"
    PDB_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/pdb"
)
# One output directory for every configuration (multi-config generators).
foreach(_cfg IN ITEMS DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
    set_target_properties(unmapped_gdext PROPERTIES
        LIBRARY_OUTPUT_DIRECTORY_${_cfg} "${UNMAPPED_GODOT_PROJECT_DIR}/bin"
        RUNTIME_OUTPUT_DIRECTORY_${_cfg} "${UNMAPPED_GODOT_PROJECT_DIR}/bin")
endforeach()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # Export only the GDExtension entry symbol, not worldgen or SQLite.
    target_link_options(unmapped_gdext PRIVATE "LINKER:--exclude-libs,ALL" "LINKER:--no-undefined")
endif()
if(MSVC)
    # No import library is needed: Godot loads the DLL by path.
    set_target_properties(unmapped_gdext PROPERTIES ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/lib")
endif()

# --------------------------------------------------------------------------
# Terrain3D (spec V3D-01 3.3, 3.4): the vendored plug-in is built in
# extern/CMakeLists.txt; here it is placed in the run copy only, as
#   Linux   addons/terrain_3d/bin/libterrain3d.so
#   Windows addons/terrain_3d/bin/terrain3d.dll
# and its .gdextension file is generated into the build tree.
# --------------------------------------------------------------------------
if(UNMAPPED_BUILD_TERRAIN3D)
    set(_t3d_bin "${UNMAPPED_GODOT_PROJECT_DIR}/addons/terrain_3d/bin")
    set_target_properties(unmapped_terrain3d PROPERTIES
        OUTPUT_NAME terrain3d
        LIBRARY_OUTPUT_DIRECTORY "${_t3d_bin}"
        RUNTIME_OUTPUT_DIRECTORY "${_t3d_bin}"
        PDB_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/pdb-terrain3d")
    foreach(_cfg IN ITEMS DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
        set_target_properties(unmapped_terrain3d PROPERTIES
            LIBRARY_OUTPUT_DIRECTORY_${_cfg} "${_t3d_bin}"
            RUNTIME_OUTPUT_DIRECTORY_${_cfg} "${_t3d_bin}")
    endforeach()
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        target_link_options(unmapped_terrain3d PRIVATE "LINKER:--exclude-libs,ALL" "LINKER:--no-undefined")
    endif()
    if(MSVC)
        set_target_properties(unmapped_terrain3d PROPERTIES ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/lib-terrain3d")
    endif()
    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/terrain3d/terrain.gdextension.in"
        "${CMAKE_CURRENT_BINARY_DIR}/terrain3d/terrain.gdextension" @ONLY NEWLINE_STYLE LF)
    # The run copy is assembled after the extension, which needs the plug-in
    # in place for the scene to find the class.
    add_dependencies(unmapped_gdext unmapped_terrain3d)
    set(_unmapped_terrain3d_on ON)
else()
    set(_unmapped_terrain3d_on OFF)
endif()

# In fetched mode the art tree is reassembled first (the manifests may have
# changed), then the run copy links it as assets/.
if(UNMAPPED_ART_SOURCE STREQUAL "fetched")
    add_custom_command(TARGET unmapped_gdext POST_BUILD COMMAND ${UNMAPPED_ART_ASSEMBLE} VERBATIM)
endif()

set(_unmapped_art_link "")
if(UNMAPPED_ART_SOURCE STREQUAL "fetched")
    set(_unmapped_art_link "${UNMAPPED_ART_DIR}")
endif()

# Assemble the run copy of the project after every build of the library, so
# new files in game/ appear without reconfiguring.
add_custom_command(TARGET unmapped_gdext POST_BUILD
    COMMAND "${CMAKE_COMMAND}"
        "-DSOURCE_DIR=${PROJECT_SOURCE_DIR}/game"
        "-DPROJECT_DIR=${UNMAPPED_GODOT_PROJECT_DIR}"
        "-DART_DIR=${_unmapped_art_link}"
        "-DTERRAIN3D=${_unmapped_terrain3d_on}"
        "-DTERRAIN3D_GDEXTENSION=${CMAKE_CURRENT_BINARY_DIR}/terrain3d/terrain.gdextension"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/assemble_project.cmake"
    VERBATIM)

# --------------------------------------------------------------------------
# Headless check (gdext/README.md): registered only when a Godot editor of
# the pinned version is found. The build never downloads it.
# --------------------------------------------------------------------------
set(UNMAPPED_GODOT_VERSION "4.7.2.stable" CACHE INTERNAL "Pinned Godot version (godot --version prefix)")
if(WIN32)
    set(_unmapped_tools_root "$ENV{LOCALAPPDATA}/the-unmapped/tools")
    set(_unmapped_godot_names Godot_v4.7.2-stable_win64_console.exe Godot_v4.7.2-stable_win64.exe)
else()
    set(_unmapped_tools_root "$ENV{HOME}/.cache/the-unmapped/tools")
    set(_unmapped_godot_names Godot_v4.7.2-stable_linux.x86_64 Godot_v4.7.2-stable_linux.arm64)
endif()
# UNMAPPED_GODOT may be set on the command line (-DUNMAPPED_GODOT=/path) or in
# the environment; otherwise the pinned editor is looked for in the tools
# folder under the build root, then on PATH.
if(NOT UNMAPPED_GODOT AND DEFINED ENV{UNMAPPED_GODOT})
    set(UNMAPPED_GODOT "$ENV{UNMAPPED_GODOT}" CACHE FILEPATH "Godot editor of the pinned version")
endif()
find_program(UNMAPPED_GODOT
    NAMES ${_unmapped_godot_names}
    HINTS "${_unmapped_tools_root}/godot-4.7.2-stable"
    DOC "Godot editor of the pinned version, used by the headless check")

if(UNMAPPED_BUILD_TESTS)
    if(NOT UNMAPPED_GODOT)
        message(STATUS "gdext: no Godot ${UNMAPPED_GODOT_VERSION} editor found; the headless check is not registered "
            "(see gdext/README.md to install it under ${_unmapped_tools_root})")
    else()
        execute_process(COMMAND "${UNMAPPED_GODOT}" --version
            OUTPUT_VARIABLE _unmapped_godot_version OUTPUT_STRIP_TRAILING_WHITESPACE
            ERROR_QUIET RESULT_VARIABLE _unmapped_godot_rc TIMEOUT 30)
        if(NOT _unmapped_godot_rc EQUAL 0 OR NOT _unmapped_godot_version MATCHES "^4\\.7\\.2\\.stable")
            message(WARNING "gdext: ${UNMAPPED_GODOT} reports version '${_unmapped_godot_version}', not "
                "${UNMAPPED_GODOT_VERSION}; the headless check is not registered")
        else()
            message(STATUS "gdext: headless check uses ${UNMAPPED_GODOT} (${_unmapped_godot_version})")
            add_test(NAME gdext-headless-check
                COMMAND "${CMAKE_COMMAND}"
                    "-DGODOT=${UNMAPPED_GODOT}"
                    "-DWORLDGEN_CLI=$<TARGET_FILE:worldgen-cli>"
                    "-DDATA_DIR=${PROJECT_SOURCE_DIR}/game/data"
                    "-DFERRY_DATA_DIR=${PROJECT_SOURCE_DIR}/worldgen/tests/data/ferry"
                    "-DPROJECT_DIR=${UNMAPPED_GODOT_PROJECT_DIR}"
                    "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/headless-check"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/headless_check.cmake")
            # Both checks run --import on the same run copy (spec V3D-01 3.4).
            # 600 s since P6-05 (four history worlds): 148 s at load 12 on 6 cores.
            # 1200 s since P6-09a (eight history worlds).
            set_tests_properties(gdext-headless-check PROPERTIES TIMEOUT 1200 RESOURCE_LOCK godot-run-copy)
            # The 3D terrain preview's check (spec V3D-01 9.2), with Terrain3D
            # on or off.
            add_test(NAME gdext-terrain-check
                COMMAND "${CMAKE_COMMAND}"
                    "-DGODOT=${UNMAPPED_GODOT}"
                    "-DWORLDGEN_CLI=$<TARGET_FILE:worldgen-cli>"
                    "-DDATA_DIR=${PROJECT_SOURCE_DIR}/game/data"
                    "-DPROJECT_DIR=${UNMAPPED_GODOT_PROJECT_DIR}"
                    "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/terrain-check"
                    "-DTERRAIN3D=${_unmapped_terrain3d_on}"
                    "-DGDEXT_TRACE=$<TARGET_FILE:gdext-trace>"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/terrain_check.cmake")
            set_tests_properties(gdext-terrain-check PROPERTIES TIMEOUT 1800 RESOURCE_LOCK godot-run-copy)
            # V3D-11a 6.2: the prop room's check (its own scratch props, the
            # stereo proxy, a scripted grab, hold, LOD cycle, release and reset).
            add_test(NAME gdext-prop-room-check
                COMMAND "${CMAKE_COMMAND}"
                    "-DGODOT=${UNMAPPED_GODOT}"
                    "-DPROJECT_DIR=${UNMAPPED_GODOT_PROJECT_DIR}"
                    "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/prop-room-check"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/prop_room_check.cmake")
            set_tests_properties(gdext-prop-room-check PROPERTIES TIMEOUT 120 RESOURCE_LOCK godot-run-copy)
            # V3D-11 T108: gdext/tools/vr_view.sh --dry-run on a fake setup
            # (Linux only; it needs Terrain3D in the run copy; no Godot runs).
            if(CMAKE_HOST_UNIX AND NOT CMAKE_HOST_APPLE AND _unmapped_terrain3d_on)
                add_test(NAME gdext-vr-script-check
                    COMMAND "${CMAKE_COMMAND}"
                        "-DSCRIPT=${CMAKE_CURRENT_SOURCE_DIR}/tools/vr_view.sh"
                        "-DBUILD_DIR=${CMAKE_BINARY_DIR}"
                        "-DGODOT=${UNMAPPED_GODOT}"
                        "-DSOURCE_DIR=${PROJECT_SOURCE_DIR}"
                        "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/vr-script-check"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/vr_view_check.cmake")
                set_tests_properties(gdext-vr-script-check PROPERTIES TIMEOUT 120)
            endif()
        endif()
    endif()
endif()

# --------------------------------------------------------------------------
# Unit tests of the terrain preview's plain-C++ parts (spec V3D-01 9.1): no
# Godot, so they run without the editor.
# --------------------------------------------------------------------------
if(UNMAPPED_BUILD_TESTS)
    add_executable(gdext-terrain-tests
        tests/main.cpp
        tests/terrain_data_test.cpp
        tests/fly_state_test.cpp
        tests/flat_walk_test.cpp
        tests/walk_collide_test.cpp
        tests/walk_r3_test.cpp
        tests/walk_r5_test.cpp
        tests/walk_r6_test.cpp
        tests/walk_r9_test.cpp
        tests/walk_r10_test.cpp
        tests/walk_r11_test.cpp
        tests/ground_test.cpp
        tests/vegetation_test.cpp
        tests/meshes_test.cpp
        tests/near_cells_test.cpp
        tests/look_test.cpp
        tests/markers3d_test.cpp
        tests/detail_test.cpp
        tests/boulders_test.cpp
        tests/rock_footprint_test.cpp
        tests/texture_set_test.cpp
        tests/cover_test.cpp
        tests/species_test.cpp
        tests/pick_test.cpp
        tests/species_v9_test.cpp
        tests/vegetation_lods_test.cpp
        tests/corruption_test.cpp
        tests/credits_test.cpp
        tests/perf_test.cpp
        tests/atmosphere_test.cpp
        tests/motes_test.cpp
        tests/wind_test.cpp
        tests/weather_test.cpp
        tests/shadow_fit_test.cpp
        tests/vr_move_test.cpp
        tests/prop_room_test.cpp
        tests/water_test.cpp
        tests/rock_relief_test.cpp
        tests/rock_kinds_test.cpp
        tests/rock_maps_test.cpp
        tests/alpine_test.cpp
        tests/ground_relief_test.cpp
        tests/steep_shader_test.cpp
        tests/rock_fissures_test.cpp
        tests/crags_test.cpp
        tests/frame_trace_test.cpp
        tests/frame_cost_test.cpp
        tests/lod_study_test.cpp
    )
    target_link_libraries(gdext-terrain-tests PRIVATE unmapped_terrain_core worldgen::worldgen unmapped::doctest)
    # U70, U71 read terrain/ of UNMAPPED_ART_DIR (spec V3D-07 12.1); nothing is written there.
    target_compile_definitions(gdext-terrain-tests PRIVATE "UNMAPPED_SOURCE_DIR=\"${PROJECT_SOURCE_DIR}\""
        "UNMAPPED_ART_DIR=\"${UNMAPPED_ART_DIR}\"")
    unmapped_project_target(gdext-terrain-tests)
    add_test(NAME gdext-terrain-tests COMMAND gdext-terrain-tests)
    set_tests_properties(gdext-terrain-tests PROPERTIES TIMEOUT 300)
endif()
