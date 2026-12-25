# Terrain check of the 3D preview (CTest gdext-terrain-check; spec V3D-01
# 9.2 and V3D-02 11.2; gdext/README.md, "Terrain preview").
#
#   cmake -DGODOT=<godot editor> -DWORLDGEN_CLI=<worldgen-cli>
#         -DDATA_DIR=<repo>/game/data -DPROJECT_DIR=<build>/game
#         -DWORK_DIR=<scratch dir> -DTERRAIN3D=ON|OFF -P terrain_check.cmake
#
# 1. --seed 43 --map-size 512 with every stage (V3D-05 12.2: a history, so
#    markers; its layers are the bytes of the --until regions world, W25)
#    into WORK_DIR/w512/ and the geography-only --seed 1 --map-size 1024
#    --until regions into WORK_DIR/w1024/ (no history: no markers), each
#    with `render --layer biome` as biome.png and `render --composite map`
#    as map.png.
# 2. --seed 43 --map-size 512 --until elevation into WORK_DIR/elev/ (no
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

# A step ends after 120 s; a step that needs longer sets STEP_TIMEOUT before
# the call and unsets it after (T292: 83 s locally, over 120 s on a CI runner).
function(run_step name)
    if(NOT DEFINED STEP_TIMEOUT)
        set(STEP_TIMEOUT 120)
    endif()
    string(TIMESTAMP _t0 "%s" UTC)
    execute_process(COMMAND ${ARGN}
        RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err TIMEOUT ${STEP_TIMEOUT})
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
# The four worlds are generated at the same time (V3D-08 tuning round: about
# 12 s less in a debug build). execute_process starts its COMMANDs together
# as one pipeline; each is a small cmake -P script that runs one generate
# with its output captured into <world>/generate.log and prints nothing, so
# no stage of the pipe writes into a closed pipe (SIGPIPE).
file(WRITE "${WORK_DIR}/generate_one.cmake" [=[
string(REPLACE "|" ";" _args "${GEN_ARGS}")
execute_process(COMMAND "${WORLDGEN_CLI}" ${_args} RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err TIMEOUT 120)
file(WRITE "${GEN_LOG}" "exit ${_rc}\n${_out}\n[stderr]\n${_err}\n")
if(NOT _rc EQUAL 0)
    message(FATAL_ERROR "generate failed (exit ${_rc}), see ${GEN_LOG}")
endif()
]=])
function(gen_command out world)
    string(JOIN "|" _a ${ARGN})
    set(${out} COMMAND "${CMAKE_COMMAND}" "-DWORLDGEN_CLI=${WORLDGEN_CLI}" "-DGEN_ARGS=${_a}"
        "-DGEN_LOG=${WORK_DIR}/${world}/generate.log" -P "${WORK_DIR}/generate_one.cmake" PARENT_SCOPE)
endfunction()
gen_command(_c1 w512 generate --seed 43 --map-size 512 --data "${DATA_DIR}" --out "${WORK_DIR}/w512/world.db")
gen_command(_c2 w1024 generate --seed 1 --map-size 1024 --until regions --data "${DATA_DIR}" --out "${WORK_DIR}/w1024/world.db")
gen_command(_c3 elev generate --seed 43 --map-size 512 --until elevation --data "${DATA_DIR}" --out "${WORK_DIR}/elev/world.db")
gen_command(_c4 pattern generate --seed 42 --test-pattern --out "${WORK_DIR}/pattern/world.db")
# V3D-15 r9 (16.8): the place where Paul fell into rocks (seed 42 at 1024,
# cells 519 and 520, 501; geography only: its rocks are those of his world).
file(MAKE_DIRECTORY "${WORK_DIR}/w42")
gen_command(_c5 w42 generate --seed 42 --map-size 1024 --until regions --data "${DATA_DIR}" --out "${WORK_DIR}/w42/world.db")
# T70 (2026-12-20): seed 42 at 512 with every stage, the world on which the
# T70 hash of runs a and b once differed (section 10).
file(MAKE_DIRECTORY "${WORK_DIR}/w42s")
gen_command(_c6 w42s generate --seed 42 --map-size 512 --data "${DATA_DIR}" --out "${WORK_DIR}/w42s/world.db")
string(TIMESTAMP _g0 "%s" UTC)
execute_process(${_c1} ${_c2} ${_c3} ${_c4} ${_c5} ${_c6}
    RESULTS_VARIABLE _gen_rc OUTPUT_VARIABLE _gen_out ERROR_VARIABLE _gen_err TIMEOUT 150)
string(TIMESTAMP _g1 "%s" UTC)
math(EXPR _gsecs "${_g1} - ${_g0}")
message("---- generate seed 43 512 every stage, seed 1 1024 until regions, seed 43 512 until elevation, test pattern: exit ${_gen_rc} (${_gsecs} s)")
foreach(_w w512 w1024 elev pattern w42 w42s)
    if(EXISTS "${WORK_DIR}/${_w}/generate.log")
        file(READ "${WORK_DIR}/${_w}/generate.log" _log)
        message("[${_w}] ${_log}")
    endif()
endforeach()
if(_gen_err)
    message("[stderr]\n${_gen_err}")
endif()
foreach(_rc IN LISTS _gen_rc)
    if(NOT _rc EQUAL 0)
        message(FATAL_ERROR "terrain check: generating the worlds failed (exit codes ${_gen_rc})")
    endif()
endforeach()
foreach(_w w512 w1024 elev pattern w42 w42s)
    if(NOT EXISTS "${WORK_DIR}/${_w}/world.db")
        message(FATAL_ERROR "terrain check: ${_w}/world.db was not written")
    endif()
endforeach()
run_step("render biome, 512" "${WORLDGEN_CLI}" render --db "${WORK_DIR}/w512/world.db" --layer biome
    --out "${WORK_DIR}/w512/biome.png")
run_step("render map, 512" "${WORLDGEN_CLI}" render --db "${WORK_DIR}/w512/world.db" --composite map
    --out "${WORK_DIR}/w512/map.png")
run_step("render biome, 1024" "${WORLDGEN_CLI}" render --db "${WORK_DIR}/w1024/world.db" --layer biome
    --out "${WORK_DIR}/w1024/biome.png")
run_step("render map, 1024" "${WORLDGEN_CLI}" render --db "${WORK_DIR}/w1024/world.db" --composite map
    --out "${WORK_DIR}/w1024/map.png")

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
# V3D-12 (part 1): every run of V3D-01 to V3D-11 shows V3D-11's water
# (--look-v3d11 water: the coarse heights with lake depths, the painted water
# and no carving, filter or floors), so its items stand as written; the water
# checks of V3D-12 come with part 2.
# V3D-13 (13a): and V3D-12's mountains (--look-v3d12 mountains: no rock
# relief), so the field items of V3D-06 to V3D-11 stand as written; the
# water runs below draw the rock relief.
function(detail_check label dir expect)
    run_step("terrain check, ${label}" "${GODOT}" --headless --path "${PROJECT_DIR}" res://viewer3d/terrain_preview.tscn
        -- "${WORK_DIR}/${dir}/world.db" --check "${WORK_DIR}/${dir}" --expect-terrain3d ${expect} --look-v3d11 water --look-v3d12 mountains
        --weather clear --precip off ${ARGN})  # V3D-14 r17: earlier checks at clear weather; a run's own --weather wins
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
# V3D-09 trim: --no-markers (V3D-05) rides with --veg-radius 0; their checks
# are independent.
terrain_check("512 world, --veg-radius 0 --no-markers" w512 ${_expect} --veg-radius 0 --no-markers)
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
        -- "${WORK_DIR}/w512/world.db" --bench --look-v3d12 mountains ${_off})  # V3D-13 4.10: as the check's run (snow line not lowered)
    string(FIND "${STEP_OUTPUT}" "UNMAPPED-TERRAIN-BENCH: ${_look_line}" _at)
    if(_at LESS 0)
        message(FATAL_ERROR "terrain check: the bench did not print 'UNMAPPED-TERRAIN-BENCH: ${_look_line}'")
    endif()
    message("---- T30 bench look line equals the check's own: ${_look_line}")
    # V3D-14 T194 is checked by hand under Xvfb: the headless bench ends
    # before the view phases, where the atmosphere line is measured.
endif()

# --- V3D-14 part 1 (12.2): T179, T180, T181, T195 and the refusals of 10.1 ------------------
# The 1024 world without trees, boulders or ground detail (the light, sky
# and fog only); T182 and T183 measure pictures (engineer's Xvfb runs).
detail_check("1024 world, --time night (V3D-14 T180, T181, T195)" w1024 ${_expect} --ground-detail off --no-boulders --no-trees --time night)
foreach(_t "ok    T180 sun, moon" "ok    T181 the sky shader holds" "ok    T181 the sky material's parameters" "ok    T195 " "ok    T180 status: atmosphere: time 23:00")
    string(FIND "${STEP_OUTPUT}" "${_t}" _at)
    if(_at LESS 0)
        message(FATAL_ERROR "terrain check: V3D-14 no '${_t}'")
    endif()
endforeach()
if(NOT STEP_OUTPUT MATCHES "TerrainPreview: atmosphere: time 23:00 \\(night, sun 342/-32\\), weather clear, wind [0-9.]+ toward [A-Z]+ to 30 m, mist [a-z0-9. ()]+; moods corrupt [0-9.]+, mist [0-9.]+, moor [0-9.]+, steppe [0-9.]+, canopy [0-9.]+, high [0-9.]+, fairy \\(stand-in\\) none; fog depth to [0-9]+ m")
    message(FATAL_ERROR "terrain check: V3D-14 R8 no atmosphere status line at open")
endif()
# V3D-14 part 2 on the same run (the geography-only world: no corruption grid, no faeries).
foreach(_t "ok    T184 the viewer's mood weights" "ok    T186 at the fen cell" "ok    T186 --moods mist (off) restores the base" "ok    T187 no faerie land"
           "ok    T190 wind toward" "ok    T260 shaders without the sway block" "ok    T262 fen cell" "ok    T264 across the fen edge" "ok    T266 40 cells")
    string(FIND "${STEP_OUTPUT}" "${_t}" _at)
    if(_at LESS 0)
        message(FATAL_ERROR "terrain check: V3D-14 part 2 no '${_t}'")
    endif()
endforeach()
# V3D-14 part 2 (T184, T185, T187) on the 512 world with a history: the
# corruption grid and faerie land (seed 43 at 512 has faerie realms at the
# end year).
detail_check("512 world, --time noon (V3D-14 T184, T185, T187)" w512 ${_expect} --ground-detail off --no-boulders --no-trees --time noon)
foreach(_t "ok    T184 the viewer's mood weights" "ok    T185 fog end at the corruption peak" "ok    T187 fairy stand-in" "ok    T220 fairy motes")
    string(FIND "${STEP_OUTPUT}" "${_t}" _at)
    if(_at LESS 0)
        message(FATAL_ERROR "terrain check: V3D-14 part 2 no '${_t}'")
    endif()
endforeach()
# V3D-14 part 4 (r17): T191 and T192 (the run names --lightning: check_weather runs).
detail_check("1024 world, weather (V3D-14 T191, T192)" w1024 ${_expect} --ground-detail off --no-boulders --no-trees --time noon
    --weather auto --precip on --lightning off)
foreach(_t "ok    T192 auto: weather " "ok    T192 the six weathers" "ok    T191 rain: node under the preview" "ok    T191 snow: the snow node alone")
    string(FIND "${STEP_OUTPUT}" "${_t}" _at)
    if(_at LESS 0)
        message(FATAL_ERROR "terrain check: V3D-14 part 4 no '${_t}'")
    endif()
endforeach()
detail_check("1024 world, --look-v3d13 all (V3D-14 T179)" w1024 ${_expect} --ground-detail off --no-boulders --no-trees --look-v3d13 all)
string(FIND "${STEP_OUTPUT}" "ok    T179 no Moon light" _at)
if(_at LESS 0)
    message(FATAL_ERROR "terrain check: V3D-14 T179 did not run")
endif()
execute_process(COMMAND "${GODOT}" --headless --path "${PROJECT_DIR}" res://viewer3d/terrain_preview.tscn
    -- "${WORK_DIR}/w512/world.db" --check "${WORK_DIR}/w512" --expect-terrain3d ${_expect} ${_off}
    --time 24:00 --look-v3d13 sky,trees --stars yes --clouds x --moods fog --mood-radius 600 --fog-mode exp --fairy-motes x --wind-time 4000
    --wind x --wind-strength 1001 --wind-radius 61 --wind-shadows x --mist x --weather x --precip x --lightning x
    RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err TIMEOUT 120)
foreach(_text "--time 24:00: HH:MM (00:00 to 23:59) or dawn, morning, noon, afternoon, dusk, twilight, night"
              "--look-v3d13 sky,trees: all, or a comma list of sky, time, moods, wind, mist, weather" "--stars yes: on or off" "--clouds x: on or off"
              "--moods fog: on, off, or a comma list of corrupt, mist, moor, steppe, canopy, high, fairy_standin" "--mood-radius 600: 64 to 512"
              "--fog-mode exp: depth or volumetric" "--fairy-motes x: on or off" "--wind-time 4000: 0 to 3600"
              "--wind x: on or off" "--wind-strength 1001: auto or 0 to 1000" "--wind-radius 61: 0 to 60" "--wind-shadows x: on or off" "--mist x: on or off"
              "--weather x: auto, clear, light-clouds, overcast, rain, storm, snow" "--precip x: on or off" "--lightning x: on or off")
    string(FIND "${_err}${_out}" "${_text}" _at)
    if(_rc EQUAL 0 OR _at LESS 0)
        message("${_out}\n[stderr]\n${_err}")
        message(FATAL_ERROR "terrain check: V3D-14 10.1 no refusal '${_text}' (exit ${_rc})")
    endif()
endforeach()
message("---- V3D-14 10.1 the refusals of --time, --look-v3d13, --stars, --clouds, --moods, --mood-radius, --fog-mode, --fairy-motes, --wind-time, --wind, --wind-strength, --wind-radius, --wind-shadows and --mist")
# --- 7. Markers (V3D-05 12.2) ---------------------------------------------------------------
if(_largest STREQUAL "")
    message(FATAL_ERROR "terrain check: the 512 world's check printed no largest settlement")
endif()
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
# V3D-11 headset feedback 1, T110: the relief preview at --relief 1.5 (k 0.6
# of the relief reading, which --relief 0.6 was before P1-07); the same
# options as the ground-detail run above, so control and colour (snow,
# rock, forest ground) must hash as there.
detail_check("512 world, --relief 1.5 (T110)" w512 ${_expect} ${_old} --relief 1.5)
if(NOT STEP_OUTPUT MATCHES "UNMAPPED-TERRAIN-CHECK: relief hashes ([0-9a-f]+) ([0-9a-f]+)")
    message(FATAL_ERROR "terrain check: T110 no relief hashes line")
endif()
set(_rh "${CMAKE_MATCH_1} ${CMAKE_MATCH_2}")
if(_hash)
    # (REGEX REPLACE would strip every leading word in turn.)
    string(REGEX MATCH "[0-9a-f]+ [0-9a-f]+ *$" _cc "${_hash}")
    string(STRIP "${_cc}" _cc)
    if(NOT _rh STREQUAL _cc)
        message(FATAL_ERROR "terrain check: T110 --relief 1.5 changed control or colour: '${_rh}' against '${_cc}'")
    endif()
endif()
message("---- T110 --relief 1.5: ground, rig, tree and lake on the mapped heights; control and colour as at 1 (${_rh})")
terrain_refusal("--relief 3" "--relief 3: a number from 0.75 to 2.5" --relief 3)
terrain_refusal("--relief 0.4" "--relief 0.4: a number from 0.75 to 2.5" --relief 0.4)

# V3D-12 part 2: the water checks T115 to T118 and T121 to T123 on this
# stage's water (no --look-v3d11 water), and at --relief 1.5 (T117, T122);
# T120 rides in every run above (all with --look-v3d11 water). T119 (the
# spec's T118, the stereo proxy's two eyes) needs a drawn frame: see
# gdext/README.md, "V3D-12 water".
function(water_check label dir expect)
    run_step("terrain check, ${label}" "${GODOT}" --headless --path "${PROJECT_DIR}" res://viewer3d/terrain_preview.tscn
        -- "${WORK_DIR}/${dir}/world.db" --check "${WORK_DIR}/${dir}" --expect-terrain3d ${expect} ${ARGN})
    if(NOT STEP_OUTPUT MATCHES "UNMAPPED-TERRAIN-CHECK: PASS")
        message(FATAL_ERROR "terrain check: the preview did not report UNMAPPED-TERRAIN-CHECK: PASS for the ${label}")
    endif()
    set(STEP_OUTPUT "${STEP_OUTPUT}" PARENT_SCOPE)
    set(STEP_ERROR "${STEP_ERROR}" PARENT_SCOPE)
endfunction()
water_check("512 world, V3D-12 water, --at-water stream" w512 ${_expect} --at-water stream --textures generated)
if(NOT STEP_OUTPUT MATCHES "TerrainPreview: at-water stream: cell \\([0-9]+, [0-9]+\\), heading [0-9]+")
    message(FATAL_ERROR "terrain check: T121 --at-water stream printed no start cell")
endif()
water_check("512 world, V3D-12 water, --relief 1.5" w512 ${_expect} --relief 1.5 --no-trees --textures generated)
string(REGEX MATCH "UNMAPPED-TERRAIN-CHECK: crag list hash ([0-9a-f]+)" _m "${STEP_OUTPUT}")
set(_crags_06 "${CMAKE_MATCH_1}")
terrain_refusal("--look-v3d11 sea" "--look-v3d11 sea: water" --look-v3d11 sea)
# V3D-13 13a: the rock relief (spec docs/specs/v3d-13-mountains.md 8.2). The
# water runs above draw it (T114 to T137 with rock on; T138, T142, T143 and
# T144 ride in them). At the target, the default --relief 1 (the true
# surface since P1-07; --relief 0.4 before it): T138, T142, T144 checked;
# then the same run with --look-v3d12 mountains, whose water bytes must
# equal the rock run's (T139) and whose field, control and colour hashes
# must be V3D-12's (T143; recorded with the build before V3D-13 on this
# world and these options, 2026-12-07; re-recorded 2026-12-09 at generator
# 0.42.0, whose history moved the settlement pads of seed 43 while every
# layer stayed byte-identical: the hash the pre-P1-07 viewer gave at
# --relief 0.4 on that world, which the default must equal).
water_check("512 world, V3D-13 rock relief, --relief 1 (T138, T139, T142 to T144)" w512 ${_expect} --no-trees --textures generated)
foreach(_item "water hash" "field hashes")
    if(NOT STEP_OUTPUT MATCHES "UNMAPPED-TERRAIN-CHECK: ${_item} ([0-9a-f ]+)\n")
        message(FATAL_ERROR "terrain check: T139 the rock run printed no ${_item} line")
    endif()
endforeach()
string(REGEX MATCH "UNMAPPED-TERRAIN-CHECK: water hash ([0-9a-f]+)" _m "${STEP_OUTPUT}")
set(_rock_water "${CMAKE_MATCH_1}")
# V3D-13 13b, T142: the crag list (XZ, prototype, width, depth) is the same at --relief 1 and 1.5.
string(REGEX MATCH "UNMAPPED-TERRAIN-CHECK: crag list hash ([0-9a-f]+)" _m "${STEP_OUTPUT}")
if(NOT CMAKE_MATCH_1 STREQUAL _crags_06 OR _crags_06 STREQUAL "")
    message(FATAL_ERROR "terrain check: T142 the crag list differs at --relief 1 ('${CMAKE_MATCH_1}') and 1.5 ('${_crags_06}')")
endif()
message("---- T142 the crag list is the same at --relief 1 and 1.5 (${_crags_06})")
# V3D-13 13b round 2 (spec 5.0a): the water's bytes are the same with placed rock on and off (--no-crags).
water_check("512 world, rock relief without placed rock (T139, --no-crags)" w512 ${_expect} --no-trees --textures generated
    --no-crags)
string(REGEX MATCH "UNMAPPED-TERRAIN-CHECK: water hash ([0-9a-f]+)" _m "${STEP_OUTPUT}")
if(NOT CMAKE_MATCH_1 STREQUAL _rock_water OR _rock_water STREQUAL "")
    message(FATAL_ERROR "terrain check: T139 the water's bytes differ with placed rock on ('${_rock_water}') and off ('${CMAKE_MATCH_1}')")
endif()
message("---- T139 the water's meshes, sea texture and stones are byte-identical with placed rock on and off (${_rock_water})")
water_check("512 world, --look-v3d12 mountains (T139, T143)" w512 ${_expect} --no-trees --textures generated
    --look-v3d12 mountains)
string(REGEX MATCH "UNMAPPED-TERRAIN-CHECK: water hash ([0-9a-f]+)" _m "${STEP_OUTPUT}")
if(NOT CMAKE_MATCH_1 STREQUAL _rock_water OR _rock_water STREQUAL "")
    message(FATAL_ERROR "terrain check: T139 the water's bytes differ with the rock relief on ('${_rock_water}') and off ('${CMAKE_MATCH_1}')")
endif()
message("---- T139 the water's meshes, sea texture and stones are byte-identical with the rock relief on and off (${_rock_water})")
# V3D-12 r19: the canyon floors narrow to their stream at the ends of a run,
# which changes the carved field (was e6dbc445e5d72a83 2d80c5bbe40af829 a7bee2455000baf5).
# V3D-12 r20: streams on the drawn valley's low line (moved centres, valley
# floors) change it again (was 848e7b135edf26fa 121e71c4d00ed1db b5b395484c12717d).
# V3D-12 r21: wide fast streams lie in a carved bed, which changes the carved
# field and with it control and colour (was 75fe7274d8ff7ab1 248c18b882ace287 d6e6bd9c0a3c7e2e).
# Generator 0.44.0 (P6-02): every layer of the check world is byte-identical
# to 0.42.0's, but its history places settlements and sites elsewhere, which
# moves the terraced pads and so the carved field, control and colour (was
# 4a2190be05783a29 ed71a08ca9a74ac7 0f7105fa2a6604e5; with --no-markers, no
# pads, both worlds give ad400be1797cbe2e 3fd913a72244716a 4582e385a9900ff2).
# Generator 0.61.0 (P6-09a): the history of every world changed (four new
# monster kinds), which moves the pads again (was c9e9fe7441b56092
# ed607f02ca3d1ca8 53691a8b72529a59; with --no-markers the world still gives
# ad400be1797cbe2e 3fd913a72244716a 4582e385a9900ff2, the layers being
# byte-identical).
set(_v3d12_fields "2e5f49469241b5d0 0dec45899d6fae57 8adc8ca5fadcb727")
if(NOT STEP_OUTPUT MATCHES "UNMAPPED-TERRAIN-CHECK: field hashes ${_v3d12_fields}\n")
    string(REGEX MATCH "UNMAPPED-TERRAIN-CHECK: field hashes [^\n]*" _m "${STEP_OUTPUT}")
    message(FATAL_ERROR "terrain check: T143 --look-v3d12 mountains did not give V3D-12's field, control and colour ('${_m}', want '${_v3d12_fields}')")
endif()
message("---- T143 --look-v3d12 mountains: V3D-12's field, control and colour (${_v3d12_fields})")
# V3D-13 r6: the ground kinds need the real textures; T145 and T146 (no lone
# texture spots on the rock layer) in a run with them.
water_check("512 world, V3D-13 ground kinds, real textures (T145, T146)" w512 ${_expect} --no-trees)
if(NOT STEP_OUTPUT MATCHES "ok    T146 lone texture spots")
    message(FATAL_ERROR "terrain check: T146 the ground kinds run printed no passing lone-spot line")
endif()
if(STEP_ERROR MATCHES "SHADER ERROR")
    message(FATAL_ERROR "terrain check: the rock and ground relief shader override did not compile:\n${STEP_ERROR}")
endif()
string(REGEX MATCH "UNMAPPED-TERRAIN-CHECK: water hash ([0-9a-f]+)" _m "${STEP_OUTPUT}")
set(_fis_water "${CMAKE_MATCH_1}")
# V3D-13 r11 (4.8): the same run with the fissures off (T145 checks the status
# without them); the water's bytes must not change.
water_check("512 world, V3D-13 ground kinds, real textures, --rock-fissures off (T139, T145)" w512 ${_expect} --no-trees
    --rock-fissures off)
string(REGEX MATCH "UNMAPPED-TERRAIN-CHECK: water hash ([0-9a-f]+)" _m "${STEP_OUTPUT}")
if(NOT CMAKE_MATCH_1 STREQUAL _fis_water OR _fis_water STREQUAL "")
    message(FATAL_ERROR "terrain check: T139 the water's bytes differ with the fissures on ('${_fis_water}') and off ('${CMAKE_MATCH_1}')")
endif()
message("---- T139 the water's bytes are the same with the fissures on and off (${_fis_water})")
# V3D-13 r13 (4.9): the ground relief off; the water's bytes and the field,
# control and colour hashes must not change (rendering only). Then the relief
# alone in the override (--rock-shading off; T145 counts the marks).
string(REGEX MATCH "UNMAPPED-TERRAIN-CHECK: field hashes ([^\n]*)" _m "${STEP_OUTPUT}")
set(_gr_fields "${CMAKE_MATCH_1}")
water_check("512 world, V3D-13 ground kinds, real textures, --ground-relief off (T139, T145)" w512 ${_expect} --no-trees
    --ground-relief off)
string(REGEX MATCH "UNMAPPED-TERRAIN-CHECK: water hash ([0-9a-f]+)" _m "${STEP_OUTPUT}")
if(NOT CMAKE_MATCH_1 STREQUAL _fis_water)
    message(FATAL_ERROR "terrain check: T139 the water's bytes differ with the ground relief on ('${_fis_water}') and off ('${CMAKE_MATCH_1}')")
endif()
string(REGEX MATCH "UNMAPPED-TERRAIN-CHECK: field hashes ([^\n]*)" _m "${STEP_OUTPUT}")
if(NOT CMAKE_MATCH_1 STREQUAL _gr_fields OR _gr_fields STREQUAL "")
    message(FATAL_ERROR "terrain check: the field, control and colour hashes differ with the ground relief on ('${_gr_fields}') and off ('${CMAKE_MATCH_1}')")
endif()
message("---- T139 the water's bytes and the field, control and colour hashes are the same with the ground relief on and off (${_fis_water})")
water_check("512 world, V3D-13 ground relief without the rock shading, --rock-shading off (T145)" w512 ${_expect} --no-trees
    --rock-shading off)
if(STEP_ERROR MATCHES "SHADER ERROR")
    message(FATAL_ERROR "terrain check: the relief-only shader override did not compile:\n${STEP_ERROR}")
endif()
if(NOT STEP_OUTPUT MATCHES "ok    T145 rock shading off: no rock insertion, ground relief on")
    message(FATAL_ERROR "terrain check: T145 the relief-only run printed no passing T145 line")
endif()
# V3D-13 r14 (4.10): trees up the mountains to a tree line and the lowered
# snow line; with trees, T160 (trees per height quarter); then the same run
# with --tree-line off, whose water bytes must be the same (T139).
water_check("512 world, V3D-13 trees on mountains (T160)" w512 ${_expect} --textures generated)
if(NOT STEP_OUTPUT MATCHES "ok    T160 the forest thins with height")
    message(FATAL_ERROR "terrain check: T160 the trees-on-mountains run printed no passing T160 line")
endif()
string(REGEX MATCH "UNMAPPED-TERRAIN-CHECK: water hash ([0-9a-f]+)" _m "${STEP_OUTPUT}")
set(_tl_water "${CMAKE_MATCH_1}")
water_check("512 world, V3D-13 trees on mountains off, --tree-line off (T139, T160)" w512 ${_expect} --textures generated
    --tree-line off)
string(REGEX MATCH "UNMAPPED-TERRAIN-CHECK: water hash ([0-9a-f]+)" _m "${STEP_OUTPUT}")
if(NOT CMAKE_MATCH_1 STREQUAL _tl_water OR _tl_water STREQUAL "")
    message(FATAL_ERROR "terrain check: T139 the water's bytes differ with the tree line on ('${_tl_water}') and off ('${CMAKE_MATCH_1}')")
endif()
message("---- T139 the water's bytes are the same with the tree line on and off (${_tl_water})")
terrain_refusal("--tree-line maybe" "--tree-line maybe: on or off" --tree-line maybe)
terrain_refusal("--ground-relief maybe" "--ground-relief maybe: on or off" --ground-relief maybe)
terrain_refusal("--rock-fissures maybe" "--rock-fissures maybe: on or off" --rock-fissures maybe)
terrain_refusal("--rock-relief maybe" "--rock-relief maybe: on or off" --rock-relief maybe)
terrain_refusal("--crag-density 2001" "--crag-density 2001: a whole number from 0 to 2000" --crag-density 2001)
terrain_refusal("--crag-far-end 800" "--crag-far-end 800: a whole number from 1200 to 6000" --crag-far-end 800)
terrain_refusal("--look-v3d12 water" "--look-v3d12 water: mountains" --look-v3d12 water)
terrain_refusal("--at-water pond" "--at-water pond: beach, river, lake, mouth, stream or join" --at-water pond)
terrain_refusal("--water-time 4000" "--water-time 4000: 0 to 3600" --water-time 4000)
terrain_refusal("--water-fade 100" "--water-fade 100: 300 to 3000" --water-fade 100)
terrain_refusal("--water-glint dull" "--water-glint dull: sharp or soft" --water-glint dull)
terrain_refusal("--at-water beach --at" "--at-water cannot be combined with --at, --at-forest, --at-peak, --at-marker, --at-wood or --at-corruption"
    --at-water beach --at 10 10)
message("---- T121 the refusals of V3D-12 8.1")
detail_check("512 world, --ground-detail 8" w512 ${_expect} --ground-detail 8 ${_old})
# V3D-09 trim: the detail run without markers (no pads) rides with 2 m.
detail_check("512 world, --ground-detail 2 --no-markers --no-trees" w512 ${_expect} --ground-detail 2 --no-markers --no-trees ${_old})
detail_check("512 world, --ground-detail off, boulders" w512 ${_expect} --ground-detail off ${_old})
detail_check("1024 world, ground detail 4, --no-trees" w1024 ${_expect} --no-trees ${_old})
terrain_refusal("--ground-detail 16" "--ground-detail 16: off, 8, 4 or 2" --ground-detail 16)
terrain_refusal("--detail-threads 17" "--detail-threads 17: a whole number from 0 to 16" --detail-threads 17)
if(TERRAIN3D)
    run_step("bench, 512 world, ground detail" "${GODOT}" --headless --path "${PROJECT_DIR}" res://viewer3d/terrain_preview.tscn
        -- "${WORK_DIR}/w512/world.db" --bench --look-v3d07 all)
    foreach(_line "UNMAPPED-TERRAIN-BENCH: ground detail: 4 m, 2048^2 vertices" "UNMAPPED-TERRAIN-BENCH: ground detail stats: "
                  "UNMAPPED-TERRAIN-BENCH: textures: real 16 at 2048 BC3; files " "UNMAPPED-TERRAIN-BENCH: rock patches: 11 "
                  "UNMAPPED-TERRAIN-BENCH: water: pieces ")
        string(FIND "${STEP_OUTPUT}" "${_line}" _at)
        if(_at LESS 0)
            message(FATAL_ERROR "terrain check: T51 / T61 the bench printed no '${_line}'")
        endif()
    endforeach()
    message("---- T51 bench detail lines and T61 texture and rock lines present")
endif()

# --- 9. Real textures and light (V3D-07 12.2, T54 to T62) ----------------------------------
detail_check("512 world, V3D-07 default (a)" w512 ${_expect} --look-v3d07 all)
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
    --texture-root "${WORK_DIR}/empty" --no-trees --look-v3d07 all)
terrain_refusal("--textures x" "--textures x: real or generated" --textures x)
terrain_refusal("--texture-size 512" "--texture-size 512: 2048 or 1024" --texture-size 512)
terrain_refusal("--texture-compress dxt" "--texture-compress dxt: bc3, bc7 or none" --texture-compress dxt)
terrain_refusal("--look-v3d06 trees" "--look-v3d06 trees: all, or a comma list of light, shadows, ao, macro, projection"
    --look-v3d06 trees)

# --- 10. Real models and ground cover (V3D-08 12.2, as built: T63 to T75) -----------------
# Every run above shows V3D-07's preview (--look-v3d07 all, or --look-v3d06
# all, which implies it). a: the default; b: cover with placeholder models on
# the main thread (T70: the same cover placement as a); c: --model-root with
# the manifest alone (T75: placeholders, the fallback line).
if(TERRAIN3D)
    detail_check("512 world, V3D-08 default at the forest, 2 m up (a)" w512 ${_expect} --at-forest --above 2)
    if(STEP_ERROR MATCHES "SHADER ERROR|glTF|Failed loading")
        message(FATAL_ERROR "terrain check: T63/T72 an import or shader error:\n${STEP_ERROR}")
    endif()
    string(FIND "${STEP_OUTPUT}" "ok    T188 sway block on" _at)
    if(_at LESS 0)
        message(FATAL_ERROR "terrain check: V3D-14 T188 (the materials that sway) did not pass")
    endif()
    set(_cover_a "")
    if(STEP_OUTPUT MATCHES "UNMAPPED-TERRAIN-CHECK: cover hash ([0-9a-f]+)")
        set(_cover_a "${CMAKE_MATCH_1}")
    endif()
    # b and c with generated textures (tuning round, to keep the check under
    # 240 s in debug): T54 to T62 are run a's and the earlier runs' part, and
    # neither T70's placement nor T75's fallback reads the textures (b keeps
    # its markers: without them the pads, and so the cover, differ).
    # V3D-09: b is the old look of V3D-08 (--look-v3d08 all, T97: V3D-08's
    # far ids, near sets and cover buffers, its checks T63 to T68) with
    # real models (V3D-09 trim: no longer on the main thread, which the run
    # --instance-cap 50000 --veg-threads 0 covers); a checks V3D-09's T86 to T94.
    detail_check("512 world, --look-v3d08 all --look-v3d09 all (b)" w512 ${_expect} --at-forest --above 2 --look-v3d08 all --look-v3d09 all
        --textures generated --no-boulders)
    message("---- T97 --look-v3d08 all: V3D-08's far ids, near sets and cover buffers (T63 to T68 of run b)")
    if(NOT STEP_OUTPUT MATCHES "UNMAPPED-TERRAIN-CHECK: cover hash ${_cover_a}" OR _cover_a STREQUAL "")
        message(FATAL_ERROR "terrain check: T70 the cover placement of run b differs from run a")
    endif()
    message("---- T70 cover placement of a and b equal: ${_cover_a}")
    # T70 (2026-12-20): the same pair on seed 42 at 512, whose run a's own
    # cover lists (V3D-09's, with corruption's bare patches) leave kinds empty
    # that V3D-08's placement fills; the hash once skipped those kinds, so a
    # and b differed there. Both without boulders: T172 fails on this world's
    # rock models, a matter of its own.
    detail_check("512 world seed 42, V3D-08 default at the forest, 2 m up, --no-boulders (a42)" w42s ${_expect}
        --at-forest --above 2 --no-boulders --textures generated)
    set(_cover_a42 "")
    if(STEP_OUTPUT MATCHES "UNMAPPED-TERRAIN-CHECK: cover hash ([0-9a-f]+)")
        set(_cover_a42 "${CMAKE_MATCH_1}")
    endif()
    detail_check("512 world seed 42, --look-v3d08 all --look-v3d09 all (b42)" w42s ${_expect} --at-forest --above 2 --look-v3d08 all --look-v3d09 all
        --textures generated --no-boulders)
    if(NOT STEP_OUTPUT MATCHES "UNMAPPED-TERRAIN-CHECK: cover hash ${_cover_a42}" OR _cover_a42 STREQUAL "")
        message(FATAL_ERROR "terrain check: T70 the cover placement of run b42 differs from run a42")
    endif()
    message("---- T70 cover placement of a42 and b42 equal: ${_cover_a42}")
    file(MAKE_DIRECTORY "${WORK_DIR}/emptyveg")
    file(COPY_FILE "${PROJECT_DIR}/assets/vegetation/manifest.toml" "${WORK_DIR}/emptyveg/manifest.toml")
    detail_check("512 world, --model-root with the manifest alone (c)" w512 ${_expect}
        --model-root "${WORK_DIR}/emptyveg" --textures generated --ground-detail 8 --no-boulders)
    if(NOT STEP_OUTPUT MATCHES "real models not used" AND NOT STEP_ERROR MATCHES "real models not used")
        message(FATAL_ERROR "terrain check: T75 no fallback reported for run c")
    endif()
    message("---- T75 run c fell back to placeholders")
    if(NOT STEP_OUTPUT MATCHES "UNMAPPED-TERRAIN-CHECK: corruption: [0-9]+ sources at year")
        message(FATAL_ERROR "terrain check: T95 run c computed no corruption")
    endif()
    message("---- T95 run c: placeholders, the fallback line, corruption still computed (and T92, key X)")
endif()
terrain_refusal("--models x" "--models x: real or placeholder" --models x)
terrain_refusal("--ground-cover x" "--ground-cover x: on or off" --ground-cover x)
terrain_refusal("--cover-radius 100" "--cover-radius 100: a multiple of 8 from 64 to 256" --cover-radius 100)
terrain_refusal("--cover-density 3000" "--cover-density 3000: a whole number from 0 to 2000" --cover-density 3000)
terrain_refusal("--veg-shadows x" "--veg-shadows x: on, cards or off" --veg-shadows x)
terrain_refusal("--look-v3d07 trees" "--look-v3d07 trees: all, or a comma list of models, cover, veg-shadows" --look-v3d07 trees)
# V3D-09 9 (T96, spec T87).
terrain_refusal("--corruption x" "--corruption x: on or off" --corruption x)
terrain_refusal("--look-v3d08 trees" "--look-v3d08 trees: all, or a comma list of species, cover, corruption, far" --look-v3d08 trees)
terrain_refusal("--at-wood Q" "--at-wood Q: one of W, A, C, M, H, L, X" --at-wood Q)
terrain_refusal("--at-wood L --at-corruption" "--at-wood cannot be combined with --at-corruption" --at-wood L --at-corruption)
terrain_refusal("--at-corruption --at" "--at-corruption cannot be combined with --at, --at-forest or --at-marker" --at-corruption --at 10 10)
message("terrain check: all runs passed")

# --- 11. V3D-10 (13.2): T103 and T105; T99 to T102 ride in runs a and b ----------------------
# T103: a headless --perf walk of 30 frames prints the line of 6.3 with
# every field (times not checked), on the elevation-only world (quick).
run_step("V3D-10 T103 --perf walk headless, 30 frames" "${GODOT}" --headless --path "${PROJECT_DIR}" res://viewer3d/terrain_preview.tscn
    -- "${WORK_DIR}/elev/world.db" --perf walk --perf-frames 30 --perf-display virtual ${_off})
set(_perf_re "UNMAPPED-PERF v1: walk map 512 quality flat view [0-9]+x[0-9]+ display virtual gpu \"[^\"]*\" driver \"[^\"]*\" refresh [0-9]+: frames 30; frame median [0-9.]+, p95 [0-9.]+, p99 [0-9.]+, max [0-9.]+ ms, over 11.1 [0-9]+, over 13.9 [0-9]+, over 22.2 [0-9]+ \\(excused [0-9]+\\); gpu median [0-9.]+, p95 [0-9.]+ ms; render cpu median [0-9.]+, p95 [0-9.]+ ms; main median [0-9.]+, p95 [0-9.]+ ms; calls max [0-9]+, triangles max [0-9]+, objects max [0-9]+; memory static [0-9.]+ MB; cells late [0-9]+, attach max [0-9]+ us; cell \\([0-9]+, [0-9]+\\)")
if(NOT STEP_OUTPUT MATCHES "${_perf_re}")
    message(FATAL_ERROR "terrain check: T103 no complete UNMAPPED-PERF line for the walk")
endif()
if(NOT STEP_OUTPUT MATCHES "UNMAPPED-PERF v1: summary flat [0-9]+x[0-9]+: walk p95 [0-9.]+, rough p95 -, mountain p95 -, far p95 -, fly max -, over 22.2 - \\(excused -\\); verdict ")
    message(FATAL_ERROR "terrain check: T103 no summary line")
endif()
message("---- T103 the perf line and the summary line carry every field")
# T105: the refusals of 6.1, 7.1 and 8.1 in one process (the second --perf,
# --quality and --look-v3d09 carry the bad values; --check is the run's own).
execute_process(COMMAND "${GODOT}" --headless --path "${PROJECT_DIR}" res://viewer3d/terrain_preview.tscn
    -- "${WORK_DIR}/w512/world.db" --check "${WORK_DIR}/w512" --expect-terrain3d ${_expect} ${_off}
    --perf walk --perf swim --quality vr --quality high --look-v3d09 all --look-v3d09 x --stereo-proxy 100x100
    --shadow-distance 100 --shadow-splits 3 --ssao x --far-end 9 --lod-scale 5 --render-scale 2000 --alpha-edge a2c
    RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err TIMEOUT 120)
message("---- T105 refusals of V3D-10: exit ${_rc}")
foreach(_text
        "--perf swim: all, water, or a comma list of walk, rough, mountain, far, fly, shore, river, stream"
        "--perf cannot be combined with --check"
        "--quality high: flat or vr"
        "--look-v3d09 x: all"
        "--look-v3d09 all cannot be combined with --quality vr"
        "--stereo-proxy 100x100: <w>x<h>, each 512 to 4096"
        "--shadow-distance 100: a whole number from 200 to 3000"
        "--shadow-splits 3: 1, 2 or 4"
        "--ssao x: on or off"
        "--far-end 9: a whole number from 1000 to 6000"
        "--lod-scale 5: a whole number from 100 to 2000"
        "--render-scale 2000: a whole number from 500 to 1000"
        "--alpha-edge a2c: scissor (a2c is not built yet: V3D-10 step 2)")
    string(FIND "${_err}${_out}" "${_text}" _at)
    if(_rc EQUAL 0 OR _at LESS 0)
        message("${_out}\n[stderr]\n${_err}")
        message(FATAL_ERROR "terrain check: T105 not refused with '${_text}' (exit ${_rc})")
    endif()
endforeach()

# --- 12. V3D-11 (11.2): T106 and T107 ---------------------------------------------------------
# Own processes, headless (CI has no display and no runtime), on the
# elevation-only world (quick). --vr-test-frames <n> is the check's quit: after
# n frames the preview prints its UNMAPPED-VR-CHECK line and the summary line
# and quits as Escape does.
# T106 a: --xr-mode on with a runtime file that does not exist: the fallback
# line of 3.4, quality vr, HUD off, no stereo proxy interface, no dialog (the
# run ends in time).
function(vr_run label)
    execute_process(COMMAND "${CMAKE_COMMAND}" -E env "XR_RUNTIME_JSON=${WORK_DIR}/none.json"
        "${GODOT}" --headless ${ARGN}
        RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err TIMEOUT 120)
    message("---- ${label}: exit ${_rc}")
    if(NOT _rc EQUAL 0)
        message("${_out}\n[stderr]\n${_err}")
        message(FATAL_ERROR "terrain check: ${label} exited ${_rc}")
    endif()
    set(VR_TEXT "${_out}\n${_err}" PARENT_SCOPE)
endfunction()
set(_vr_world -- "${WORK_DIR}/elev/world.db" --ground-detail off --no-boulders --textures generated)
vr_run("V3D-11 T106 --vr, --xr-mode on, no runtime" --xr-mode on --path "${PROJECT_DIR}" res://viewer3d/terrain_preview.tscn
    ${_vr_world} --vr --vr-test-frames 5)
foreach(_re "TerrainPreview: vr: [^\n]*; falling back to the flat window"
            "UNMAPPED-VR-CHECK: mode fallback; quality vr; hud off; stereo proxy absent; interfaces [^\n]*; camera Camera"
            "UNMAPPED-VR v1: map 512 quality vr eye [0-9]+x[0-9]+ refresh [0-9]+ gpu \"[^\"]*\" runtime \"none\": frames [0-9]+, seconds [0-9.]+; interval median [0-9.]+, p95 [0-9.]+, p99 [0-9.]+, max [0-9.]+ ms; own median [0-9.]+, p95 [0-9.]+, p99 [0-9.]+ ms; gpu median [0-9.]+, p95 [0-9.]+ ms; main median [0-9.]+, p95 [0-9.]+ ms; render cpu median [0-9.]+, p95 [0-9.]+ ms; own over 11.1 [0-9]+; interval over 16.7 [0-9]+, over 22.2 [0-9]+ \\(excused [0-9]+\\)")
    if(NOT VR_TEXT MATCHES "${_re}")
        message("${VR_TEXT}")
        message(FATAL_ERROR "terrain check: T106 no line matching '${_re}'")
    endif()
endforeach()
if(VR_TEXT MATCHES "TerrainPreview: vr: ([^\n]*); falling back")
    message("---- T106 with --xr-mode on: ${CMAKE_MATCH_1}")
endif()
# T106 b: without --xr-mode on.
vr_run("V3D-11 T106 --vr without --xr-mode on" --path "${PROJECT_DIR}" res://viewer3d/terrain_preview.tscn ${_vr_world} --vr --vr-test-frames 3)
# W66 as found: Godot 4.7.2 registers its OpenXR interface even without
# --xr-mode on, and the preview cannot see that option, so the reason is the
# initialisation's (spec: "no OpenXR interface").
string(FIND "${VR_TEXT}" "TerrainPreview: vr: OpenXR did not initialise (no runtime or no headset, or Godot started without --xr-mode on; see vr_view.sh); falling back to the flat window" _at)
if(_at LESS 0)
    message("${VR_TEXT}")
    message(FATAL_ERROR "terrain check: T106 without --xr-mode on: no fallback line")
endif()
message("---- T106 the fallback lines, quality vr, HUD off, no stereo proxy, ended in time")
# T107: every refusal of 6.2 and the value errors in one process; it still
# runs (without the refused options) and ends by --vr-test-frames.
vr_run("V3D-11 T107 refusals" --path "${PROJECT_DIR}" res://viewer3d/terrain_preview.tscn ${_vr_world} --vr --vr-test-frames 3
    --stereo-proxy --perf walk --perf-frames 3 --screenshot "${WORK_DIR}/vr.png" --shot-sequence 2 1 --bench --check "${WORK_DIR}/elev"
    --gpu-view x --picture-diff a.png b.png --pitch 10 --hud on --vr-move x --vr-lift 3 --vr-eye 3)
foreach(_opt --stereo-proxy --perf --perf-frames --screenshot --shot-sequence --bench --check --gpu-view --picture-diff --pitch "--hud on")
    string(FIND "${VR_TEXT}" "TerrainPreview: ${_opt} cannot be combined with --vr" _at)
    if(_at LESS 0)
        message("${VR_TEXT}")
        message(FATAL_ERROR "terrain check: T107 no '${_opt} cannot be combined with --vr'")
    endif()
endforeach()
foreach(_text "--vr-move x: head or hand" "--vr-lift 3: 0 to 2" "--vr-eye 3: 1.0 to 2.2" "UNMAPPED-VR-CHECK: mode fallback; quality vr; hud off")
    string(FIND "${VR_TEXT}" "${_text}" _at)
    if(_at LESS 0)
        message("${VR_TEXT}")
        message(FATAL_ERROR "terrain check: T107 no '${_text}'")
    endif()
endforeach()
if(EXISTS "${WORK_DIR}/vr.png")
    message(FATAL_ERROR "terrain check: T107 the refused --screenshot wrote ${WORK_DIR}/vr.png")
endif()
# --quality flat wins and says so; --vr-move without --vr (a flat check run).
vr_run("V3D-11 T107 --quality flat" --path "${PROJECT_DIR}" res://viewer3d/terrain_preview.tscn ${_vr_world} --vr --vr-test-frames 3
    --quality flat)
foreach(_text "TerrainPreview: vr: quality flat by option" "UNMAPPED-VR-CHECK: mode fallback; quality flat; hud off")
    string(FIND "${VR_TEXT}" "${_text}" _at)
    if(_at LESS 0)
        message("${VR_TEXT}")
        message(FATAL_ERROR "terrain check: T107 no '${_text}'")
    endif()
endforeach()
vr_run("V3D-11 T107 --vr-move without --vr" --path "${PROJECT_DIR}" res://viewer3d/terrain_preview.tscn ${_vr_world}
    --check "${WORK_DIR}/elev" --expect-terrain3d ${_expect} --look-v3d06 all --vr-move head)
foreach(_text "TerrainPreview: --vr-move needs --vr" "UNMAPPED-TERRAIN-CHECK: PASS")
    string(FIND "${VR_TEXT}" "${_text}" _at)
    if(_at LESS 0)
        message("${VR_TEXT}")
        message(FATAL_ERROR "terrain check: T107 no '${_text}'")
    endif()
endforeach()
message("---- T107 the refusals and value errors of 6.2")
# V3D-14 T193 (part 1's options): --vr fallback with --time night is accepted,
# prints its atmosphere line and keeps quality vr.
vr_run("V3D-14 T193 --vr --time night" --path "${PROJECT_DIR}" res://viewer3d/terrain_preview.tscn ${_vr_world} --vr --vr-test-frames 3 --time night)
foreach(_text "TerrainPreview: atmosphere: time 23:00 (night, sun 342/-32)" "UNMAPPED-VR-CHECK: mode fallback; quality vr; hud off")
    string(FIND "${VR_TEXT}" "${_text}" _at)
    if(_at LESS 0)
        message("${VR_TEXT}")
        message(FATAL_ERROR "terrain check: T193 no '${_text}'")
    endif()
endforeach()
message("---- T193 --vr with --time night: accepted, its status line, quality vr")
# T112 (headset feedback 2): the VR watchdog. The stereo proxy stands in for
# OpenXR (UNMAPPED_VR_PROXY_TEST) and UNMAPPED_VR_TEST_STALL blocks the main
# thread for good after 20 frames, as SteamVR's crashed compositor did: the
# watchdog prints its line and the summary and ends the process with exit 4
# within the 10 s and a second.
execute_process(COMMAND "${CMAKE_COMMAND}" -E env "XR_RUNTIME_JSON=${WORK_DIR}/none.json" UNMAPPED_VR_PROXY_TEST=1 UNMAPPED_VR_TEST_STALL=20
    "${GODOT}" --headless --path "${PROJECT_DIR}" res://viewer3d/terrain_preview.tscn ${_vr_world} --vr
    RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err TIMEOUT 60)
foreach(_re "TerrainPreview: vr: the OpenXR runtime stopped answering \\(no frame for 10 s\\); quitting\nUNMAPPED-VR v1: map 512 quality vr ")
    if(NOT _rc EQUAL 4 OR NOT _out MATCHES "${_re}")
        message("exit ${_rc}\n${_out}\n[stderr]\n${_err}")
        message(FATAL_ERROR "terrain check: T112 the VR watchdog did not end the stalled run with its lines and exit 4")
    endif()
endforeach()
message("---- T112 the VR watchdog ended a stalled --vr run: exit 4, its line and the summary")
# T124 (headset feedback 4, R): a refused option ends an interactive run at
# once with its line and status 1 (it used to leave Godot running, under
# --xr-mode on with no XR viewport): --at without its cells, once with --vr
# through the stereo proxy test path and once flat. Neither run is scripted
# (no --vr-test-frames, --check or --screenshot).
foreach(_case "vr;UNMAPPED_VR_PROXY_TEST=1;--vr" "flat;UNMAPPED_VR_TEST_NONE=1")
    list(POP_FRONT _case _label _env)
    string(TIMESTAMP _t0 "%s" UTC)
    execute_process(COMMAND "${CMAKE_COMMAND}" -E env "XR_RUNTIME_JSON=${WORK_DIR}/none.json" ${_env}
        "${GODOT}" --headless --path "${PROJECT_DIR}" res://viewer3d/terrain_preview.tscn ${_vr_world} ${_case} --at
        RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err TIMEOUT 60)
    string(TIMESTAMP _t1 "%s" UTC)
    math(EXPR _secs "${_t1} - ${_t0}")
    if(NOT _rc EQUAL 1 OR NOT "${_out}\n${_err}" MATCHES "--at needs two cells" OR _secs GREATER 15)
        message("exit ${_rc} after ${_secs} s\n${_out}\n[stderr]\n${_err}")
        message(FATAL_ERROR "terrain check: T124 (${_label}) a refused option did not end the run with its line and status 1 within 15 s")
    endif()
    message("---- T124 (${_label}) a refused option ended the run: status 1 after ${_secs} s")
endforeach()
# T125 (the tour): --tour with a two-place file through the stereo proxy test
# path; UNMAPPED_VR_TEST_TOUR presses the right B in frames 5 and 10 (each a
# short press: next at the release). Two tour lines, the head at the second
# place (its cell and heading as placed), the summary line as before. Then a
# malformed file is refused at the start with its line number and status 1.
file(WRITE "${WORK_DIR}/tour.txt" "# T125\n\nFirst: --at 100 100\nSecond place: --at 300 200 --heading 90 --above 50\n")
# V3D-14 10.3: UNMAPPED_VR_TEST_TIME presses the left X in frames 7 and 12:
# the time steps afternoon -> dusk -> twilight, the tour's B unchanged.
execute_process(COMMAND "${CMAKE_COMMAND}" -E env "XR_RUNTIME_JSON=${WORK_DIR}/none.json" UNMAPPED_VR_PROXY_TEST=1 UNMAPPED_VR_TEST_TOUR=5,10
    UNMAPPED_VR_TEST_TIME=7,12
    "${GODOT}" --headless --path "${PROJECT_DIR}" res://viewer3d/terrain_preview.tscn ${_vr_world} --vr --vr-test-frames 20
    --tour "${WORK_DIR}/tour.txt"
    RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err TIMEOUT 60)
foreach(_re "TerrainPreview: tour of 2 places from "
            "TerrainPreview: vr: tour 1/2 First: cell 100 100, heading 0\n"
            "TerrainPreview: vr: tour 2/2 Second place: cell 300 200, heading 90\n"
            "\nUNMAPPED-VR v1: map 512 quality vr [^\n]*; shots 0\n"
            "TerrainPreview: atmosphere: time 18:00 \\(dusk, sun [0-9]+/4\\)"
            "TerrainPreview: atmosphere: time 18:50 \\(twilight, sun [0-9]+/-4\\)")
    if(NOT _rc EQUAL 0 OR NOT _out MATCHES "${_re}")
        message("exit ${_rc}\n${_out}\n[stderr]\n${_err}")
        message(FATAL_ERROR "terrain check: T125 the tour did not step to both places: no '${_re}'")
    endif()
endforeach()
string(REGEX MATCHALL "TerrainPreview: vr: tour [0-9]" _tours "${_out}")
list(LENGTH _tours _ntours)
if(NOT _ntours EQUAL 2 OR _out MATCHES "back to the start")
    message("${_out}")
    message(FATAL_ERROR "terrain check: T125 expected exactly two tour moves and no 'back to the start'")
endif()
# V3D-16 r12: a tour jump turns the origin so that the head faces the place's
# heading. UNMAPPED_VR_TEST_HEAD_YAW turns the head 195 deg in the room: the
# lines still give the places' headings (before r12: 195 and 285).
execute_process(COMMAND "${CMAKE_COMMAND}" -E env "XR_RUNTIME_JSON=${WORK_DIR}/none.json" UNMAPPED_VR_PROXY_TEST=1 UNMAPPED_VR_TEST_TOUR=5,10
    UNMAPPED_VR_TEST_HEAD_YAW=195
    "${GODOT}" --headless --path "${PROJECT_DIR}" res://viewer3d/terrain_preview.tscn ${_vr_world} --vr --vr-test-frames 20
    --tour "${WORK_DIR}/tour.txt"
    RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err TIMEOUT 60)
foreach(_re "TerrainPreview: vr: \\[test: the head turned 195 deg in the room\\]"
            "TerrainPreview: vr: tour 1/2 First: cell 100 100, heading 0\n"
            "TerrainPreview: vr: tour 2/2 Second place: cell 300 200, heading 90\n")
    if(NOT _rc EQUAL 0 OR NOT _out MATCHES "${_re}")
        message("exit ${_rc}\n${_out}\n[stderr]\n${_err}")
        message(FATAL_ERROR "terrain check: T311 a tour jump with the head turned does not face the place's heading: no '${_re}'")
    endif()
endforeach()
message("---- T311 a tour jump faces the head along the place's heading (the head turned 195 deg in the room)")
# V3D-16 r13 (part 7): T312. UNMAPPED_VR_TEST_VRLEAN pulls the right trigger
# in frames 5 and 12: --vr-lean goes off and on while running (the scales,
# the small plants' shadow range, the shadow distance with the first split
# still at 20 m), each with its state line in the trace. r17: the set is
# the start of quality vr in the headset and under the stereo proxy, so the
# first pull switches it off; --vr-lean off starts with the level's values
# and the first pull switches it on. Started with --vr-lean and an option
# after it, the first pull switches it off. A bad --small-plant-shadows is
# refused.
execute_process(COMMAND "${CMAKE_COMMAND}" -E env "XR_RUNTIME_JSON=${WORK_DIR}/none.json" UNMAPPED_VR_PROXY_TEST=1 UNMAPPED_VR_TEST_VRLEAN=5,12
    "${GODOT}" --headless --path "${PROJECT_DIR}" res://viewer3d/terrain_preview.tscn ${_vr_world} --vr --vr-test-frames 20
    --trace "${WORK_DIR}/t312.trace"
    RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err TIMEOUT 60)
foreach(_re "state 0 at frame 0 \\(start\\): quality vr \\(lod scale 0.35, impostor scale 0.60, [^\n]*shadows 250 m, 2 splits, first 80 per mille"
            "TerrainPreview: vr: lean off: lod scale 500, impostor scale 800, small plant shadows 0 m, shadows to 400 m \\(first split 20 m\\); [0-9]+ near nodes, [0-9]+ us\n"
            "UNMAPPED-VR-TRACE: state 1 at frame 5 \\(lean off\\): lod scale 0.50, impostor scale 0.80, shadows 400 m, first 50 per mille\n"
            "TerrainPreview: vr: lean on: lod scale 350, impostor scale 600, small plant shadows 20 m, shadows to 250 m \\(first split 20 m\\); [0-9]+ near nodes, [0-9]+ us\n"
            "UNMAPPED-VR-TRACE: state 2 at frame 12 \\(lean on\\): lod scale 0.35, impostor scale 0.60, shadows 250 m, first 80 per mille\n")
    if(NOT _rc EQUAL 0 OR NOT _out MATCHES "${_re}")
        message("exit ${_rc}\n${_out}\n[stderr]\n${_err}")
        message(FATAL_ERROR "terrain check: T312 the right trigger did not switch --vr-lean on and off: no '${_re}'")
    endif()
endforeach()
string(REGEX MATCHALL "TerrainPreview: vr: lean o" _leans "${_out}")
list(LENGTH _leans _nleans)
if(NOT _nleans EQUAL 2)
    message("${_out}")
    message(FATAL_ERROR "terrain check: T312 expected exactly two lean switches, got ${_nleans}")
endif()
execute_process(COMMAND "${CMAKE_COMMAND}" -E env "XR_RUNTIME_JSON=${WORK_DIR}/none.json" UNMAPPED_VR_PROXY_TEST=1 UNMAPPED_VR_TEST_VRLEAN=5
    "${GODOT}" --headless --path "${PROJECT_DIR}" res://viewer3d/terrain_preview.tscn ${_vr_world} --vr --vr-test-frames 10
    --vr-lean --lod-scale 400 --trace "${WORK_DIR}/t312b.trace"
    RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err TIMEOUT 60)
if(NOT _rc EQUAL 0
   OR NOT _out MATCHES "state 0 at frame 0 \\(start\\): quality vr \\(lod scale 0.40, impostor scale 0.60, [^\n]*shadows 250 m, 2 splits, first 80 per mille"
   OR NOT _out MATCHES "TerrainPreview: vr: lean off: lod scale 500, impostor scale 800, small plant shadows 0 m, shadows to 400 m \\(first split 20 m\\)"
   OR _out MATCHES "vr: lean on")
    message("exit ${_rc}\n${_out}\n[stderr]\n${_err}")
    message(FATAL_ERROR "terrain check: T312 --vr-lean --lod-scale 400 did not start lean with its overrides and switch off at the pull")
endif()
# r17: --vr-lean off starts with the level's own values; the pull switches the set on.
execute_process(COMMAND "${CMAKE_COMMAND}" -E env "XR_RUNTIME_JSON=${WORK_DIR}/none.json" UNMAPPED_VR_PROXY_TEST=1 UNMAPPED_VR_TEST_VRLEAN=5
    "${GODOT}" --headless --path "${PROJECT_DIR}" res://viewer3d/terrain_preview.tscn ${_vr_world} --vr --vr-test-frames 10
    --vr-lean off --trace "${WORK_DIR}/t312c.trace"
    RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err TIMEOUT 60)
if(NOT _rc EQUAL 0
   OR NOT _out MATCHES "state 0 at frame 0 \\(start\\): quality vr \\(lod scale 0.50, impostor scale 0.80, [^\n]*shadows 400 m, 2 splits, first 50 per mille"
   OR NOT _out MATCHES "TerrainPreview: vr: lean on: lod scale 350, impostor scale 600, small plant shadows 20 m, shadows to 250 m \\(first split 20 m\\)"
   OR _out MATCHES "vr: lean off")
    message("exit ${_rc}\n${_out}\n[stderr]\n${_err}")
    message(FATAL_ERROR "terrain check: T312 --vr-lean off did not start with the level's values and switch on at the pull")
endif()
execute_process(COMMAND "${GODOT}" --headless --path "${PROJECT_DIR}" res://viewer3d/terrain_preview.tscn ${_vr_world} --small-plant-shadows 501
    RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err TIMEOUT 60)
if(NOT _rc EQUAL 1 OR NOT "${_out}\n${_err}" MATCHES "--small-plant-shadows 501: a whole number of metres from 0 to 500")
    message("exit ${_rc}\n${_out}\n[stderr]\n${_err}")
    message(FATAL_ERROR "terrain check: T312 --small-plant-shadows 501 was not refused")
endif()
message("---- T312 the set is the start of quality vr; the right trigger switches it off and on (state lines in the trace); --vr-lean off; --vr-lean with an option after it; a bad range refused")
file(WRITE "${WORK_DIR}/tour-bad.txt" "Good: --at 1 1\n\nBad: --at 1\n")
execute_process(COMMAND "${CMAKE_COMMAND}" -E env "XR_RUNTIME_JSON=${WORK_DIR}/none.json" UNMAPPED_VR_PROXY_TEST=1
    "${GODOT}" --headless --path "${PROJECT_DIR}" res://viewer3d/terrain_preview.tscn ${_vr_world} --vr --tour "${WORK_DIR}/tour-bad.txt"
    RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err TIMEOUT 60)
if(NOT _rc EQUAL 1 OR NOT "${_out}\n${_err}" MATCHES "--tour [^\n]*tour-bad.txt: line 3: --at needs two cells")
    message("exit ${_rc}\n${_out}\n[stderr]\n${_err}")
    message(FATAL_ERROR "terrain check: T125 a malformed tour file was not refused with its line and status 1")
endif()
message("---- T125 the tour: two B presses through the stereo proxy test path, the head at each place; a malformed file refused")

# The frame trace: a stereo proxy run (the view swinging +-60 deg at 90 deg/s
# by UNMAPPED_VR_TEST_LOOK) with --trace writes one record a frame (headless:
# a process frame), every record written; gdext-trace reads the same count
# back without Godot; then --replay of it with --replay-speed frames visits
# every record's pose (within 1 cm and 0.1 deg) and exits 0.
set(_trace "${WORK_DIR}/vr.trace")
file(REMOVE "${_trace}")
execute_process(COMMAND "${CMAKE_COMMAND}" -E env "XR_RUNTIME_JSON=${WORK_DIR}/none.json" UNMAPPED_VR_PROXY_TEST=1 UNMAPPED_VR_TEST_LOOK=60,90
    "${GODOT}" --headless --path "${PROJECT_DIR}" res://viewer3d/terrain_preview.tscn ${_vr_world} --vr --vr-test-frames 40 --vr-eye 1.7
    --trace "${_trace}"
    RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err TIMEOUT 60)
if(NOT _rc EQUAL 0 OR NOT _out MATCHES "\nUNMAPPED-VR v1: [^\n]*\nUNMAPPED-VR-TRACE: file [^\n]*vr.trace: records ([0-9]+) of ([0-9]+) frames, dropped 0; recording cost mean [0-9.]+ us a frame, max [0-9.]+ us\n")
    message("exit ${_rc}\n${_out}\n[stderr]\n${_err}")
    message(FATAL_ERROR "terrain check: trace: no 'records N of N frames, dropped 0' line after the summary line")
endif()
set(_records "${CMAKE_MATCH_1}")
if(NOT _records EQUAL CMAKE_MATCH_2 OR _records LESS 30 OR NOT EXISTS "${_trace}")
    message("${_out}")
    message(FATAL_ERROR "terrain check: trace: ${_records} records of ${CMAKE_MATCH_2} frames (expected all, at least 30)")
endif()
foreach(_re "UNMAPPED-VR-TRACE: records ${_records}, counted [0-9]+, " "UNMAPPED-VR-TRACE: by turn rate \\(deg/s\\): 0-15 late "
            "UNMAPPED-VR-TRACE: by speed \\(m/s\\): ")
    if(NOT _out MATCHES "${_re}")
        message("${_out}")
        message(FATAL_ERROR "terrain check: trace: the run's summary lacks '${_re}'")
    endif()
endforeach()
if(GDEXT_TRACE)
    execute_process(COMMAND "${GDEXT_TRACE}" summary "${_trace}" RESULT_VARIABLE _rc OUTPUT_VARIABLE _tout ERROR_VARIABLE _terr TIMEOUT 60)
    if(NOT _rc EQUAL 0 OR NOT _tout MATCHES "UNMAPPED-VR-TRACE: records ${_records}, ")
        message("exit ${_rc}\n${_tout}\n${_terr}")
        message(FATAL_ERROR "terrain check: trace: gdext-trace summary does not read ${_records} records")
    endif()
endif()
execute_process(COMMAND "${CMAKE_COMMAND}" -E env "XR_RUNTIME_JSON=${WORK_DIR}/none.json"
    "${GODOT}" --headless --path "${PROJECT_DIR}" res://viewer3d/terrain_preview.tscn ${_vr_world} --quality vr --hud off
    --replay "${_trace}" --replay-speed frames
    RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err TIMEOUT 120)
if(NOT _rc EQUAL 0 OR NOT _out MATCHES "UNMAPPED-REPLAY: [^\n]*vr.trace: window [^\n]*; records ${_records}, frames [0-9]+; poses visited ${_records} of ${_records}; max pose error 0\\.00[0-9] m, heading 0\\.0[0-9] deg, pitch 0\\.0[0-9] deg; ")
    message("exit ${_rc}\n${_out}\n[stderr]\n${_err}")
    message(FATAL_ERROR "terrain check: trace: --replay did not visit all ${_records} poses within 1 cm and 0.1 deg, or did not exit 0")
endif()
message("---- the frame trace: ${_records} records of ${_records} frames, read back by gdext-trace; --replay visited every pose")

# --- V3D-15 the flat walk (spec docs/specs/v3d-15-flat-walk.md 11.2) -----------------
# T250 to T253 in one check run with the check-only option --walk-check (a
# --walk run refuses --check, spec 7): the scene's real walk driven at dt
# 1/60 from the forest start, eight headings with W held (T250), the stem
# circles against the drawn trees (T251), placements and tour stops (T252)
# and the query's cost, enforced in release builds (T253); r3 (T280 to T284):
# the near plane and the body's radius, the eye's clearance from the drawn
# trees and rocks, jumps onto rocks within reach and not beyond, the eye over
# deep water and the tour text with the texts hidden.
detail_check("1024 world, V3D-15 the walk (T250 to T253, T280 to T284)" w1024 ${_expect} --walk-check --at-forest)
foreach(_t T250 T251 T252 T253 T280 T281 T282 T283 T284 T287 T288 T289 T291)
    string(REGEX MATCHALL "[^\n]*${_t} [^\n]*" _lines "${STEP_OUTPUT}")
    foreach(_l IN LISTS _lines)
        message("---- ${_l}")
    endforeach()
endforeach()
# T255: --walk and its options are refused with --vr, by name, and the run
# goes on as before (the fallback's check line). V3D-15 r5 (16.3):
# --no-collide is no longer refused with --vr (it turns VR collision off).
vr_run("V3D-15 T255 --walk with --vr" --path "${PROJECT_DIR}" res://viewer3d/terrain_preview.tscn ${_vr_world} --vr --vr-test-frames 3
    --walk --fullscreen --shot-dir "${WORK_DIR}/shots" --no-collide)
foreach(_text "TerrainPreview: --walk cannot be combined with --vr" "TerrainPreview: --fullscreen cannot be combined with --vr"
              "TerrainPreview: --shot-dir cannot be combined with --vr"
              "UNMAPPED-VR-CHECK: mode fallback; quality vr; hud off")
    string(FIND "${VR_TEXT}" "${_text}" _at)
    if(_at LESS 0)
        message("${VR_TEXT}")
        message(FATAL_ERROR "terrain check: T255 no '${_text}'")
    endif()
endforeach()
string(FIND "${VR_TEXT}" "--no-collide cannot be combined" _at)
if(NOT _at LESS 0)
    message("${VR_TEXT}")
    message(FATAL_ERROR "terrain check: T255 --no-collide was refused with --vr (r5: it is kept)")
endif()
message("---- T255 the walk options refused with --vr by name; the VR run unchanged")

# T290 (V3D-15 r5, 16.3): collision in VR through the stereo proxy test path
# on the 1024 world (the walk check's looks), the left stick scripted by
# UNMAPPED_VR_TEST_STICK. (a) Into a 0.73 m stump 3 m north (above the
# 0.6 m step), then north-east: blocked, then slid round it (moved on), the
# head never inside a solid; no
# cell built on the main thread while moving; the cost a frame well under
# 0.1 ms. (b) Onto a 0.37 m stump 3 m north: the view lifted onto it. (c)
# --no-collide: collision off.
set(_vr1024 -- "${WORK_DIR}/w1024/world.db" --expect-terrain3d ${_expect} --look-v3d11 water --look-v3d12 mountains --vr --vr-eye 1.7)
# r6 (16.5): (d) the same stump, walked to with the stick, then a lean of
# 0.8 m north in the room: the rig pushed back, the head never inside; (e) a
# jump on the right stick next to the 0.37 m stump: one jump, landed.
foreach(_case "high;3645.4;6133.6;20,300,0,1|300,420,1,1;;UNMAPPED_VR_TEST_NONE=1" "stump;3652.8;6254.5;20,300,0,1;;UNMAPPED_VR_TEST_NONE=1"
              "off;3646.9;6144.5;20,300,0,1;--no-collide;UNMAPPED_VR_TEST_NONE=1" "lean;3645.4;6133.6;20,250,0,1;;UNMAPPED_VR_TEST_LEAN=300,340,0,-0.8"
              "jump;3652.8;6254.5;400,401,0,0;;UNMAPPED_VR_TEST_RIGHT=100,140,0,1")
    list(GET _case 0 _name)
    list(GET _case 1 _x)
    list(GET _case 2 _z)
    list(GET _case 3 _stick)
    list(GET _case 4 _extra)
    list(GET _case 5 _env2)
    string(REPLACE "|" ";" _stick "${_stick}")  # several ranges
    execute_process(COMMAND "${CMAKE_COMMAND}" -E env "XR_RUNTIME_JSON=${WORK_DIR}/none.json" UNMAPPED_VR_PROXY_TEST=1 "UNMAPPED_VR_TEST_STICK=${_stick}" "${_env2}"
        "${GODOT}" --headless --path "${PROJECT_DIR}" res://viewer3d/terrain_preview.tscn ${_vr1024} --vr-test-frames 440 --at-m ${_x} ${_z} --heading 0 ${_extra}
        RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err TIMEOUT 120)
    if(_name STREQUAL "off")
        if(NOT _rc EQUAL 0 OR NOT _out MATCHES "TerrainPreview: vr: collision: off \\(--no-collide\\)")
            message("exit ${_rc}\n${_out}\n[stderr]\n${_err}")
            message(FATAL_ERROR "terrain check: T290 --no-collide with --vr: no 'vr: collision: off (--no-collide)'")
        endif()
        continue()
    endif()
    if(NOT _rc EQUAL 0 OR NOT _out MATCHES "TerrainPreview: (vr: collision: [0-9]+ frames, moved ([0-9.]+) m, lift at most ([0-9.]+) m, blocked ([0-9]+) frames, held [0-9]+, the head inside a solid at a move's start ([0-9]+) frames \\(test: after the step ([0-9]+) frames[^)]*\\); cells [0-9]+ built \\(main thread [0-9]+ at placements, ([0-9]+) while moving\\), per frame mean ([0-9.]+) ms, max ([0-9.]+) ms; the head pushed back [0-9]+ frames \\(at most [0-9.]+ m a frame\\), jumps [0-9]+ \\(landed [0-9]+\\), the feet's largest rise in one frame on foot [0-9.]+ m)")
        message("exit ${_rc}\n${_out}\n[stderr]\n${_err}")
        message(FATAL_ERROR "terrain check: T290 (${_name}) no 'vr: collision:' summary line")
    endif()
    set(_line "${CMAKE_MATCH_1}")
    set(_moved "${CMAKE_MATCH_2}")
    set(_lift "${CMAKE_MATCH_3}")
    set(_blocked "${CMAKE_MATCH_4}")
    set(_in0 "${CMAKE_MATCH_5}")
    set(_in1 "${CMAKE_MATCH_6}")
    set(_main "${CMAKE_MATCH_7}")
    set(_mean "${CMAKE_MATCH_8}")
    # CMake keeps at most nine groups: r6's fields from a second match.
    string(REGEX MATCH "pushed back ([0-9]+) frames .*, jumps ([0-9]+) \\(landed ([0-9]+)\\)" _r6 "${_line}")
    set(_pushed "${CMAKE_MATCH_1}")
    set(_jumps "${CMAKE_MATCH_2}")
    set(_landed "${CMAKE_MATCH_3}")
    set(_ok TRUE)
    if(NOT _in0 EQUAL 0 OR NOT _in1 EQUAL 0 OR NOT _main EQUAL 0 OR _mean GREATER 0.1)
        set(_ok FALSE)
    endif()
    if(_name STREQUAL "high" AND (_blocked LESS 1 OR _moved LESS 2.0))
        set(_ok FALSE)
    endif()
    if(_name STREQUAL "stump" AND _lift LESS 0.2)
        set(_ok FALSE)
    endif()
    if(_name STREQUAL "lean" AND (_pushed LESS 1 OR _blocked LESS 1))
        set(_ok FALSE)
    endif()
    if(_name STREQUAL "jump" AND (NOT _jumps EQUAL 1 OR NOT _landed EQUAL 1))
        set(_ok FALSE)
    endif()
    if(NOT _ok)
        message("${_out}")
        message(FATAL_ERROR "terrain check: T290 (${_name}) ${_line}")
    endif()
    message("---- T290 VR collision (${_name}): ${_line}")
endforeach()

# T292 (V3D-15 r9, 16.8): the rocks where Paul fell in (seed 42 at 1024,
# cells 519 and 520, 501), at the default looks (as he saw them). (a) The
# check run: every rock within 24 m of 116 -176 approached from 8 sides,
# walking with a jump every 40 frames, by the flat walk and by the VR walk's
# step (vr_walk_step with the scene's collision world, the head bobbing):
# the feet never more than 0.10 m inside a drawn rock. (b) Through the
# stereo proxy: placed at 128.34 -183.01 (inside a large crag's drawn rim),
# the stick toward the rocks with a jump every 50 frames: the feet never more
# than 0.10 m under a drawn rock (the run's own measure).
set(STEP_TIMEOUT 600)
run_step("terrain check, T292 the rocks at 520 501" "${GODOT}" --headless --path "${PROJECT_DIR}" res://viewer3d/terrain_preview.tscn
    -- "${WORK_DIR}/w42/world.db" --check "${WORK_DIR}/w42" --expect-terrain3d ${_expect} --weather clear --precip off
    --walk-check --walk-check-jump --walk-probe 116 -176 --at 520 501)
unset(STEP_TIMEOUT)
if(NOT STEP_OUTPUT MATCHES "UNMAPPED-TERRAIN-CHECK: PASS")
    message(FATAL_ERROR "terrain check: T292 did not pass")
endif()
string(REGEX MATCHALL "[^\n]*T292 [^\n]*" _lines "${STEP_OUTPUT}")
foreach(_l IN LISTS _lines)
    message("---- ${_l}")
endforeach()
execute_process(COMMAND "${CMAKE_COMMAND}" -E env "XR_RUNTIME_JSON=${WORK_DIR}/none.json" UNMAPPED_VR_PROXY_TEST=1 "UNMAPPED_VR_TEST_STICK=20,420,0,1"
    "UNMAPPED_VR_TEST_RIGHT=100,103,0,1;150,153,0,1;200,203,0,1;250,253,0,1;300,303,0,1;350,353,0,1"
    "${GODOT}" --headless --path "${PROJECT_DIR}" res://viewer3d/terrain_preview.tscn -- "${WORK_DIR}/w42/world.db" --expect-terrain3d ${_expect}
    --weather clear --precip off --vr --vr-eye 1.7 --vr-test-frames 440 --at-m 128.34 -183.01 --heading 305
    RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err TIMEOUT 120)
if(NOT _rc EQUAL 0 OR NOT _out MATCHES "TerrainPreview: (vr: collision: [^\n]*the feet under a drawn rock ([0-9]+) frames, at most ([0-9.]+) m[^\n]*)")
    message("exit ${_rc}\n${_out}\n[stderr]\n${_err}")
    message(FATAL_ERROR "terrain check: T292 (proxy) no 'vr: collision:' line with the feet's measure")
endif()
set(_line "${CMAKE_MATCH_1}")
if(CMAKE_MATCH_3 GREATER 0.10)
    message("${_out}")
    message(FATAL_ERROR "terrain check: T292 (proxy) the feet under a drawn rock: ${_line}")
endif()
message("---- T292 VR collision through the proxy at 128.34 -183.01: ${_line}")

# --- V3D-16 part 0 (spec docs/specs/v3d-16-frame-cost.md 8.2): T301, T302, T303, T308 --------
# T301: --tour-run of a three-place check tour (pitch, fly and weather step
# given) headless on the 1024 world: one UNMAPPED-FLAT v1 line with every
# field, three stops lines, a version 3 trace that gdext-trace reads (summary
# and stops). T303: --attribute with --perf-frames 5 at the forest start: one
# line per class in the table's order and the closing line. T302 (the counts;
# its pictures are the engineer's Xvfb runs, gdext/README.md "V3D-16"): in
# that run each class's census when hidden is 0 and every other class's is
# unchanged; a second run with --hide near,water starts with those two at 0
# and makes and frees the same nodes before the first step as the run
# without. T308: the stereo proxy test path with --tour and --trace writes a
# version 3 trace whose summary has the added fields and the stops lines,
# and still the state lines of V3D-14 10.5.
if(TERRAIN3D AND GDEXT_TRACE)
    set(_v16_world -- "${WORK_DIR}/w1024/world.db" --ground-detail off --no-boulders --textures generated)
    file(WRITE "${WORK_DIR}/check-tour.txt" "# V3D-16 T301 check tour\nOne: --at 512 512 --heading 90 --above 1.7\nTwo: --at 300 600 --heading 0 --above 5\nThree: --at 700 300 --heading 200 --above 20\n")
    set(_v16_trace "${WORK_DIR}/tour-run.trace")
    file(REMOVE "${_v16_trace}")
    run_step("V3D-16 T301 --tour-run" "${GODOT}" --headless --path "${PROJECT_DIR}" res://viewer3d/terrain_preview.tscn ${_v16_world}
        --tour-run "${WORK_DIR}/check-tour.txt" --perf-frames 60 --tour-pitch 2 -20 --tour-fly 3 90 40 1 --tour-step 3 storm
        --trace "${_v16_trace}" --time noon --weather clear)
    set(_num "[0-9]+")
    set(_ms "[0-9]+\\.[0-9]")
    if(NOT STEP_OUTPUT MATCHES "UNMAPPED-FLAT v1: map 1024 quality flat view ${_num}x${_num} refresh ${_num} vsync on gpu \"[^\"]*\" display real: frames ${_num}, seconds ${_ms}; interval median ${_ms}, p95 ${_ms}, p99 ${_ms}, max ${_ms} ms; own median ${_ms}, p95 ${_ms}, p99 ${_ms} ms; gpu median ${_ms}, p95 ${_ms} ms; main median ${_ms}, p95 ${_ms} ms; render cpu median ${_ms}, p95 ${_ms} ms; own over 16.6 ${_num}; interval over 25.0 ${_num}, over 33.3 ${_num} \\(excused ${_num}\\)\n")
        message(FATAL_ERROR "terrain check: T301 no UNMAPPED-FLAT v1 line with every field")
    endif()
    string(REGEX MATCHALL "UNMAPPED-VR-TRACE: stop [0-9]+: frames" _stops "${STEP_OUTPUT}")
    list(LENGTH _stops _nstops)
    if(NOT _nstops EQUAL 3 OR NOT STEP_OUTPUT MATCHES "tour run: place 3 step to storm" OR NOT EXISTS "${_v16_trace}")
        message(FATAL_ERROR "terrain check: T301 expected three stops lines (got ${_nstops}), the weather step and the trace file")
    endif()
    execute_process(COMMAND "${GDEXT_TRACE}" summary "${_v16_trace}" RESULT_VARIABLE _rc OUTPUT_VARIABLE _tout ERROR_VARIABLE _terr TIMEOUT 60)
    if(NOT _rc EQUAL 0 OR NOT _tout MATCHES "format 3" OR NOT _tout MATCHES "; pipelines [0-9]+, nodes [0-9]+, main cells [0-9]+, spans [a-z-]+ [0-9]+, [a-z-]+ [0-9]+")
        message("exit ${_rc}\n${_tout}\n${_terr}")
        message(FATAL_ERROR "terrain check: T301 gdext-trace summary does not read a version 3 trace with the added fields")
    endif()
    execute_process(COMMAND "${GDEXT_TRACE}" stops "${_v16_trace}" RESULT_VARIABLE _rc OUTPUT_VARIABLE _tout ERROR_VARIABLE _terr TIMEOUT 60)
    string(REGEX MATCHALL "UNMAPPED-VR-TRACE: stop [0-9]+: frames" _stops "${_tout}")
    list(LENGTH _stops _nstops)
    if(NOT _rc EQUAL 0 OR NOT _nstops EQUAL 3)
        message("exit ${_rc}\n${_tout}\n${_terr}")
        message(FATAL_ERROR "terrain check: T301 gdext-trace stops printed ${_nstops} lines (expected 3)")
    endif()
    message("---- T301 the tour run: the UNMAPPED-FLAT line, three stops, a version 3 trace read by gdext-trace")

    run_step("V3D-16 T302 and T303 --attribute" "${GODOT}" --headless --path "${PROJECT_DIR}" res://viewer3d/terrain_preview.tscn ${_v16_world}
        --at-forest --attribute check --perf-frames 5)
    set(_attrib_out "${STEP_OUTPUT}")
    set(_classes terrain water whitewater rocks near cover bog impostors markers casters-near casters-rocks casters-terrain shadows lowfog sky precip motes sway)
    set(_re "")
    foreach(_c IN LISTS _classes)
        string(APPEND _re "UNMAPPED-ATTRIB v1: check class ${_c}: gpu base [0-9.]+, without [0-9.]+, saves -?[0-9.]+ ms \\(p10, median of 4 rounds; means [0-9.]+, [0-9.]+\\); calls [0-9]+ -> [0-9]+, primitives [0-9.]+ -> [0-9.]+ M; passes opaque [0-9.]+ -> [0-9.]+, transparent [0-9.]+ -> [0-9.]+, shadow [0-9.]+ -> [0-9.]+ ms\n")
        if(NOT _attrib_out MATCHES "UNMAPPED-ATTRIB v1: check census class ${_c}: [^\n]* -> nodes 0, [^\n]*; other classes unchanged yes")
            message(FATAL_ERROR "terrain check: T302 class ${_c}: hidden, its census is not 0 or another class changed")
        endif()
    endforeach()
    string(APPEND _re "UNMAPPED-ATTRIB v1: check total: base [0-9.]+ ms \\(median of every base measure\\), sum of savings -?[0-9.]+ ms over 18 classes \\(classes overlap\\)")
    if(NOT _attrib_out MATCHES "${_re}")
        message(FATAL_ERROR "terrain check: T303 the class lines and the closing line are not all there, in order")
    endif()
    if(NOT _attrib_out MATCHES "UNMAPPED-ATTRIB v1: check settled: nodes made ([0-9]+), freed ([0-9]+);")
        message(FATAL_ERROR "terrain check: T302 no settled line")
    endif()
    set(_made "${CMAKE_MATCH_1}")
    set(_freed "${CMAKE_MATCH_2}")
    run_step("V3D-16 T302 --hide near,water" "${GODOT}" --headless --path "${PROJECT_DIR}" res://viewer3d/terrain_preview.tscn ${_v16_world}
        --at-forest --attribute check --perf-frames 1 --hide near,water)
    if(NOT STEP_OUTPUT MATCHES "UNMAPPED-ATTRIB v1: check settled: nodes made ${_made}, freed ${_freed};"
       OR NOT STEP_OUTPUT MATCHES "census at the start: class near: nodes 0,"
       OR NOT STEP_OUTPUT MATCHES "census at the start: class water: nodes 0,"
       OR STEP_OUTPUT MATCHES "check class near:")
        message(FATAL_ERROR "terrain check: T302 --hide near,water: not the same nodes made (${_made}) and freed (${_freed}), or near and water drawn, or near measured")
    endif()
    message("---- T302 and T303: each class hidden alone draws nothing of it and leaves the others; --hide keeps the node work; 18 class lines and the total")

    set(_v16_vr_trace "${WORK_DIR}/v16-vr.trace")
    file(REMOVE "${_v16_vr_trace}")
    execute_process(COMMAND "${CMAKE_COMMAND}" -E env "XR_RUNTIME_JSON=${WORK_DIR}/none.json" UNMAPPED_VR_PROXY_TEST=1 UNMAPPED_VR_TEST_TOUR=5,30
        "${GODOT}" --headless --path "${PROJECT_DIR}" res://viewer3d/terrain_preview.tscn ${_vr_world} --vr --vr-test-frames 60
        --tour "${WORK_DIR}/tour.txt" --trace "${_v16_vr_trace}"
        RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err TIMEOUT 120)
    foreach(_re "UNMAPPED-VR-TRACE: state 0: " "TerrainPreview: vr: tour 2/2 "
                "UNMAPPED-VR-TRACE: worst own 1 [^\n]*; pipelines [0-9]+, nodes [0-9]+, main cells [0-9]+, spans [a-z-]+ [0-9]+, [a-z-]+ [0-9]+\n"
                "UNMAPPED-VR-TRACE: stop 1: frames [0-9]+; " "UNMAPPED-VR-TRACE: stop 2: frames [0-9]+; ")
        if(NOT _rc EQUAL 0 OR NOT _out MATCHES "${_re}")
            message("exit ${_rc}\n${_out}\n[stderr]\n${_err}")
            message(FATAL_ERROR "terrain check: T308 no '${_re}'")
        endif()
    endforeach()
    execute_process(COMMAND "${GDEXT_TRACE}" summary "${_v16_vr_trace}" RESULT_VARIABLE _rc OUTPUT_VARIABLE _tout ERROR_VARIABLE _terr TIMEOUT 60)
    if(NOT _rc EQUAL 0 OR NOT _tout MATCHES "format 3")
        message("exit ${_rc}\n${_tout}\n${_terr}")
        message(FATAL_ERROR "terrain check: T308 the VR trace is not version 3")
    endif()
    message("---- T308 the VR trace: version 3, the added fields, stops lines and the state lines")
endif()
