# Terrain check of the 3D preview (CTest gdext-terrain-check; spec V3D-01
# 9.2 and V3D-02 11.2; gdext/README.md, "Terrain preview").
#
#   cmake -DGODOT=<godot editor> -DWORLDGEN_CLI=<worldgen-cli>
#         -DDATA_DIR=<repo>/game/data -DPROJECT_DIR=<build>/game
#         -DWORK_DIR=<scratch dir> -DTERRAIN3D=ON|OFF -P terrain_check.cmake
#
# 1. --seed 49 --map-size 512 with every stage (V3D-05 12.2: a history, so
#    markers; its layers are the bytes of the --until regions world, W25)
#    into WORK_DIR/w512/ and the geography-only --seed 1 --map-size 1024
#    --until regions into WORK_DIR/w1024/ (no history: no markers), each
#    with `render --layer biome` as biome.png and `render --composite map`
#    as map.png.
# 2. --seed 49 --map-size 512 --until elevation into WORK_DIR/elev/ (no
#    biome layer) and --seed 42 --test-pattern into WORK_DIR/pattern/ (no
#    elevation layer).
# 3. godot --headless --path PROJECT_DIR --import.
# 4. For each world, the preview scene with --check <dir> --expect-terrain3d
#    present (TERRAIN3D on) or absent (off): the 512 world in the default
#    mode, with --flat-colours --no-trees (V3D-01's look) and with
#    --no-terrain3d --expect-terrain3d absent; the 1024 world with
#    --instance-cap 50000 (V3D-03: a split far tier, so trees are in the
#    near tier); the 512 world with --instance-cap 50000 --veg-threads 0
#    (81,687 trees, so also split; retune 2026-11-28, was the 1024 world); with
#    --veg-whole-map and with --veg-radius 0; the elevation-only and
#    test-pattern worlds. Runs with vegetation in a Terrain3D node also fly
#    the camera path of V3D-03 11.2 over frames. Each run must exit 0 and
#    print UNMAPPED-TERRAIN-CHECK: PASS. V3D-04 10.2: the 512 world also
#    with --look-v3d03 all (V3D-03's look in every item).
# 5. V3D-04 T29: the refusals of 9.1 (exit 1 and the text on stderr).
# 6. V3D-04 T30: --bench headless on the 512 world prints the look line,
#    equal to the line the default-mode check computed from its own counts.
# 7. V3D-05 12.2: the 512 world with --no-markers (every check of V3D-01 to
#    V3D-04 and T39), --year 3000, --at-marker rank:1, --at-marker
#    settlement:<the largest settlement, printed by the default run> and
#    --at-marker nowhere (markers only); T40's refusals.
# V3D-06 15.2: every run above gains --ground-detail off --no-boulders.
# 8. The ground-detail runs (T41 to T53): the 512 world at 4 m, with
#    --detail-threads 0 (the same hashes, T52; --no-trees), --ground-detail 8
#    and 2, --no-markers (--no-trees) and --ground-detail off with boulders; the 1024 world at
#    4 m; two refusals; a headless bench with the detail lines. The 2 m and
#    1024 runs use --no-trees (no near path) to keep the debug check short.
# V3D-07 12.2: every run above gains --textures generated --look-v3d06 all
# (V3D-06's preview). 9. The real-texture runs on the 512 world (T54 to
# T62): a the default (real, 2048, bc3, every V3D-07 item; no Terrain3D
# texture error on stderr), b and c together: --texture-size 1024
# --texture-compress none --look-v3d06 all --no-trees, d --texture-root <a folder with
# the manifest alone> --no-trees (the fallback); the refusals of 10.1. The
# ground-detail bench of 8 runs with real textures and also checks the
# texture and rock lines.

cmake_minimum_required(VERSION 3.25)

foreach(_v GODOT WORLDGEN_CLI DATA_DIR PROJECT_DIR WORK_DIR)
    if(NOT ${_v})
        message(FATAL_ERROR "terrain_check.cmake: ${_v} is required")
    endif()
endforeach()

file(REMOVE_RECURSE "${WORK_DIR}")
file(MAKE_DIRECTORY "${WORK_DIR}/w512" "${WORK_DIR}/w1024" "${WORK_DIR}/elev" "${WORK_DIR}/pattern")

function(run_step name)
    string(TIMESTAMP _t0 "%s" UTC)
    execute_process(COMMAND ${ARGN}
        RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err TIMEOUT 120)
    string(TIMESTAMP _t1 "%s" UTC)
    math(EXPR _secs "${_t1} - ${_t0}")
    string(STRIP "${_out}" _out)
    string(STRIP "${_err}" _err)
    set(STEP_ERROR "${_err}" PARENT_SCOPE)
    message("---- ${name}: exit ${_rc} (${_secs} s)")
    if(_out)
        message("${_out}")
    endif()
    if(_err)
        message("[stderr]\n${_err}")
    endif()
    if(NOT _rc EQUAL 0)
        message(FATAL_ERROR "terrain check: step '${name}' failed (exit ${_rc})")
    endif()
    set(STEP_OUTPUT "${_out}" PARENT_SCOPE)
endfunction()

# --- 1, 2. Worlds ---------------------------------------------------------------
run_step("generate seed 49, 512, every stage" "${WORLDGEN_CLI}" generate --seed 49 --map-size 512
    --data "${DATA_DIR}" --out "${WORK_DIR}/w512/world.db")
run_step("render biome, 512" "${WORLDGEN_CLI}" render --db "${WORK_DIR}/w512/world.db" --layer biome
    --out "${WORK_DIR}/w512/biome.png")
run_step("render map, 512" "${WORLDGEN_CLI}" render --db "${WORK_DIR}/w512/world.db" --composite map
    --out "${WORK_DIR}/w512/map.png")
run_step("generate seed 1, 1024, until regions" "${WORLDGEN_CLI}" generate --seed 1 --map-size 1024
    --until regions --data "${DATA_DIR}" --out "${WORK_DIR}/w1024/world.db")
run_step("render biome, 1024" "${WORLDGEN_CLI}" render --db "${WORK_DIR}/w1024/world.db" --layer biome
    --out "${WORK_DIR}/w1024/biome.png")
run_step("render map, 1024" "${WORLDGEN_CLI}" render --db "${WORK_DIR}/w1024/world.db" --composite map
    --out "${WORK_DIR}/w1024/map.png")
run_step("generate seed 49, 512, until elevation" "${WORLDGEN_CLI}" generate --seed 49 --map-size 512
    --until elevation --data "${DATA_DIR}" --out "${WORK_DIR}/elev/world.db")
run_step("generate test pattern" "${WORLDGEN_CLI}" generate --seed 42 --test-pattern
    --out "${WORK_DIR}/pattern/world.db")

# --- 3. Import ----------------------------------------------------------------------
run_step("editor import" "${GODOT}" --headless --path "${PROJECT_DIR}" --import)

# --- 4. Preview checks --------------------------------------------------------------
if(TERRAIN3D)
    set(_expect present)
else()
    set(_expect absent)
endif()
# V3D-06 15.2: every run of V3D-01 to V3D-05 shows V3D-05's ground; V3D-07
# 12.2: and every run of V3D-01 to V3D-06 V3D-06's textures and light.
set(_old --textures generated --look-v3d06 all)
set(_off --ground-detail off --no-boulders ${_old})
function(detail_check label dir expect)
    run_step("terrain check, ${label}" "${GODOT}" --headless --path "${PROJECT_DIR}" res://viewer3d/terrain_preview.tscn
        -- "${WORK_DIR}/${dir}/world.db" --check "${WORK_DIR}/${dir}" --expect-terrain3d ${expect} ${ARGN})
    if(NOT STEP_OUTPUT MATCHES "UNMAPPED-TERRAIN-CHECK: PASS")
        message(FATAL_ERROR "terrain check: the preview did not report UNMAPPED-TERRAIN-CHECK: PASS for the ${label}")
    endif()
    set(STEP_OUTPUT "${STEP_OUTPUT}" PARENT_SCOPE)
    set(STEP_ERROR "${STEP_ERROR}" PARENT_SCOPE)
endfunction()
function(terrain_check label dir expect)
    detail_check("${label}" ${dir} ${expect} ${_off} ${ARGN})
    set(STEP_OUTPUT "${STEP_OUTPUT}" PARENT_SCOPE)
endfunction()
terrain_check("512 world" w512 ${_expect})
set(_look_line "")
if(STEP_OUTPUT MATCHES "UNMAPPED-TERRAIN-CHECK: look line ([^\n]*)")
    set(_look_line "${CMAKE_MATCH_1}")
endif()
set(_largest "")
if(STEP_OUTPUT MATCHES "UNMAPPED-TERRAIN-CHECK: largest settlement ([0-9]+)")
    set(_largest "${CMAKE_MATCH_1}")
endif()
terrain_check("512 world, --look-v3d03 all" w512 ${_expect} --look-v3d03 all)
terrain_check("512 world, --flat-colours --no-trees" w512 ${_expect} --flat-colours --no-trees)
terrain_check("512 world, --no-terrain3d" w512 absent --no-terrain3d)
terrain_check("1024 world, --instance-cap 50000" w1024 ${_expect} --instance-cap 50000)
# V3D-03 11.2: the near tier on the main thread, V3D-02's whole-map
# placement and the far tier alone.
# (Retune 2026-11-28: on the 512 world, which checks the same main-thread
# path in a third of the debug time.)
terrain_check("512 world, --instance-cap 50000 --veg-threads 0" w512 ${_expect} --instance-cap 50000 --veg-threads 0)
terrain_check("512 world, --veg-whole-map" w512 ${_expect} --veg-whole-map)
terrain_check("512 world, --veg-radius 0" w512 ${_expect} --veg-radius 0)
terrain_check("elevation-only world" elev ${_expect})
terrain_check("test-pattern world" pattern ${_expect})

# --- 5. Refusals (V3D-04 T29) ----------------------------------------------------------
function(terrain_refusal label text)
    execute_process(COMMAND "${GODOT}" --headless --path "${PROJECT_DIR}" res://viewer3d/terrain_preview.tscn
        -- "${WORK_DIR}/w512/world.db" --check "${WORK_DIR}/w512" --expect-terrain3d ${_expect} ${_off} ${ARGN}
        RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err TIMEOUT 120)
    message("---- refusal, ${label}: exit ${_rc}")
    string(FIND "${_err}${_out}" "${text}" _at)
    if(_rc EQUAL 0 OR _at LESS 0)
        message("${_out}\n[stderr]\n${_err}")
        message(FATAL_ERROR "terrain check: ${label} was not refused with '${text}' (exit ${_rc})")
    endif()
endfunction()
terrain_refusal("--look-v3d03 trees" "--look-v3d03 trees: all, or a comma list of rock, light, snow, shrubs, sea"
    --look-v3d03 trees)
terrain_refusal("--look-v3d03 rock," "--look-v3d03 rock,: all, or a comma list of rock, light, snow, shrubs, sea"
    --look-v3d03 rock,)
terrain_refusal("--at-peak --at-forest" "--at-peak cannot be combined with --at or --at-forest" --at-peak --at-forest)
terrain_refusal("--at-peak --at" "--at-peak cannot be combined with --at or --at-forest" --at-peak --at 10 10)

# --- 6. Bench look line (V3D-04 T30) -----------------------------------------------------
if(TERRAIN3D)
    if(_look_line STREQUAL "")
        message(FATAL_ERROR "terrain check: the 512 world's check printed no look line")
    endif()
    run_step("bench, 512 world" "${GODOT}" --headless --path "${PROJECT_DIR}" res://viewer3d/terrain_preview.tscn
        -- "${WORK_DIR}/w512/world.db" --bench ${_off})
    string(FIND "${STEP_OUTPUT}" "UNMAPPED-TERRAIN-BENCH: ${_look_line}" _at)
    if(_at LESS 0)
        message(FATAL_ERROR "terrain check: the bench did not print 'UNMAPPED-TERRAIN-BENCH: ${_look_line}'")
    endif()
    message("---- T30 bench look line equals the check's own: ${_look_line}")
endif()
# --- 7. Markers (V3D-05 12.2) ---------------------------------------------------------------
if(_largest STREQUAL "")
    message(FATAL_ERROR "terrain check: the 512 world's check printed no largest settlement")
endif()
terrain_check("512 world, --no-markers" w512 ${_expect} --no-markers)
terrain_check("512 world, --year 3000" w512 ${_expect} --year 3000)
terrain_check("512 world, --at-marker rank:1" w512 ${_expect} --at-marker rank:1)
terrain_check("512 world, --at-marker settlement:${_largest}" w512 ${_expect} --at-marker settlement:${_largest})
terrain_check("512 world, --at-marker nowhere" w512 ${_expect} --at-marker nowhere)
terrain_refusal("--year -1" "--year -1: a whole number from 0" --year -1)
terrain_refusal("--year x" "--year x: a whole number from 0" --year x)
set(_at_refusal "--at-marker cannot be combined with --at, --at-forest, --at-peak or --no-markers")
terrain_refusal("--at-marker --at" "${_at_refusal}" --at-marker rank:1 --at 10 10)
terrain_refusal("--at-marker --at-forest" "${_at_refusal}" --at-marker rank:1 --at-forest)
terrain_refusal("--at-marker --at-peak" "${_at_refusal}" --at-marker rank:1 --at-peak)
terrain_refusal("--at-marker --no-markers" "${_at_refusal}" --at-marker rank:1 --no-markers)

# --- 8. Ground detail (V3D-06 15.2, T41 to T53) ----------------------------------------------
detail_check("512 world, ground detail 4" w512 ${_expect} ${_old})
set(_hash "")
if(STEP_OUTPUT MATCHES "UNMAPPED-TERRAIN-CHECK: detail hashes ([0-9a-f ]+)")
    set(_hash "${CMAKE_MATCH_1}")
endif()
# --no-trees: T52 compares the field, control and colour, which the near
# path does not touch (the default run above checks the near path).
detail_check("512 world, --detail-threads 0 --no-trees" w512 ${_expect} --detail-threads 0 --no-trees ${_old})
if(TERRAIN3D OR NOT _hash STREQUAL "")
    if(NOT STEP_OUTPUT MATCHES "UNMAPPED-TERRAIN-CHECK: detail hashes ${_hash}")
        message(FATAL_ERROR "terrain check: T52 --detail-threads 0 gave other field, control or colour hashes than '${_hash}'")
    endif()
    message("---- T52 --detail-threads 0: the same hashes ${_hash}")
endif()
detail_check("512 world, --ground-detail 8" w512 ${_expect} --ground-detail 8 ${_old})
detail_check("512 world, --ground-detail 2 --no-trees" w512 ${_expect} --ground-detail 2 --no-trees ${_old})
detail_check("512 world, ground detail, --no-markers --no-trees" w512 ${_expect} --no-markers --no-trees ${_old})
detail_check("512 world, --ground-detail off, boulders" w512 ${_expect} --ground-detail off ${_old})
detail_check("1024 world, ground detail 4, --no-trees" w1024 ${_expect} --no-trees ${_old})
terrain_refusal("--ground-detail 16" "--ground-detail 16: off, 8, 4 or 2" --ground-detail 16)
terrain_refusal("--detail-threads 17" "--detail-threads 17: a whole number from 0 to 16" --detail-threads 17)
if(TERRAIN3D)
    run_step("bench, 512 world, ground detail" "${GODOT}" --headless --path "${PROJECT_DIR}" res://viewer3d/terrain_preview.tscn
        -- "${WORK_DIR}/w512/world.db" --bench)
    foreach(_line "UNMAPPED-TERRAIN-BENCH: ground detail: 4 m, 2048^2 vertices" "UNMAPPED-TERRAIN-BENCH: ground detail stats: "
                  "UNMAPPED-TERRAIN-BENCH: textures: real 15 at 2048 BC3; files " "UNMAPPED-TERRAIN-BENCH: rock patches: 11 ")
        string(FIND "${STEP_OUTPUT}" "${_line}" _at)
        if(_at LESS 0)
            message(FATAL_ERROR "terrain check: T51 / T61 the bench printed no '${_line}'")
        endif()
    endforeach()
    message("---- T51 bench detail lines and T61 texture and rock lines present")
endif()

# --- 9. Real textures and light (V3D-07 12.2, T54 to T62) ----------------------------------
detail_check("512 world, V3D-07 default (a)" w512 ${_expect})
if(STEP_ERROR MATCHES "Texture ID [0-9]+ (albedo|normal)")
    message(FATAL_ERROR "terrain check: T54 Terrain3D reported a texture error:\n${STEP_ERROR}")
endif()
# b and c of the spec in one run: the packing compared byte for byte (T55)
# with real textures drawn in V3D-06's light, colour map and material (T58,
# T59).
detail_check("512 world, --texture-size 1024 --texture-compress none --look-v3d06 all --no-trees (b, c)" w512 ${_expect}
    --texture-size 1024 --texture-compress none --look-v3d06 all --no-trees)
file(MAKE_DIRECTORY "${WORK_DIR}/empty")
file(COPY_FILE "${PROJECT_DIR}/assets/terrain/manifest.toml" "${WORK_DIR}/empty/manifest.toml")
detail_check("512 world, --texture-root with the manifest alone --no-trees (d)" w512 ${_expect}
    --texture-root "${WORK_DIR}/empty" --no-trees)
terrain_refusal("--textures x" "--textures x: real or generated" --textures x)
terrain_refusal("--texture-size 512" "--texture-size 512: 2048 or 1024" --texture-size 512)
terrain_refusal("--texture-compress dxt" "--texture-compress dxt: bc3, bc7 or none" --texture-compress dxt)
terrain_refusal("--look-v3d06 trees" "--look-v3d06 trees: all, or a comma list of light, shadows, ao, macro, projection"
    --look-v3d06 trees)
message("terrain check: all runs passed")
