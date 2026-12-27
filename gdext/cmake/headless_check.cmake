# Headless check of the viewer (CTest gdext-headless-check; gdext/README.md).
#
#   cmake -DGODOT=<godot editor> -DWORLDGEN_CLI=<worldgen-cli>
#         -DDATA_DIR=<repo>/game/data
#         -DPROJECT_DIR=<build>/game -DWORK_DIR=<scratch dir>
#         -P headless_check.cmake
#
# 1. Test pattern: worldgen-cli generate --seed 42 --test-pattern into
#    WORK_DIR/pattern/, and render each layer to <layer>.png with the default
#    palette (auto) and scale (1).
# 2. Real world: worldgen-cli generate --seed 93 --map-size 512 into
#    WORK_DIR/real/; its layers are listed from `worldgen-cli report`
#    ([layers]), the layers biome, elevation, rainfall and region must be
#    among them,
#    and every layer is rendered to <layer>.png and the composites map,
#    biomes and regions to composite.<name>.png.
#    With history (spec P4-03 10.1): `report --history --level full` into
#    history.txt; from it the end year E, the age start years and the year F
#    of the first region_ceded event; the world must have a ceded region, a
#    war, a ruined settlement and an ended civilization; the territory image
#    is rendered at E (composite.territory.png) and at each year of
#    L = {0, every age start, F - 1, F, floor(E / 2), E - 1, E} into
#    territory-<Y>.png.
# 2b. Geography-only world: the same seed and size with --until regions into
#    WORK_DIR/geo/, layers and composites rendered as for the real world.
# 3. godot --headless --path PROJECT_DIR --import: the editor loads the
#    project and the extension and scans the project, as on a first open.
# 4. For each world: godot --headless --path PROJECT_DIR -- <world> --check
#    <dir> --expect-layers <n> --expect-composites <m> --expect-history
#    <none|loaded|library> [...]: the viewer scene opens the world, shows each layer
#    and composite and compares its pixels with the PNGs, and checks the
#    year bar and the territory view (gdext/src/viewer/viewer_check.hpp),
#    and the markers (P4-04 9: markers-<Y>.png, markers-faded-<Y>.png and
#    elevation-markers-<R0>.png rendered by worldgen-cli render --markers;
#    P5-04 11.3: the world must have a mine_opened event, check M10),
#    and the browser (P4-05 8: history-summary.txt from report --history
#    --level summary; checks B0 to B12).
# 4b. Library world (P5-04a 21.7 item 4): --seed 61 --map-size 512, the
#    smallest seed >= 42 at 512 whose full history report has a `library`
#    line in [sites] (51 at 0.28.0, 61 at 0.29.0); the viewer gets
#    --expect-history library --expect-library <site id> (check M12 only).
# 4c. Depths world (P5-07 11.2): --seed 45 --map-size 512, the smallest
#    seed >= 42 at 512 (at 0.29.0) with a mine delved to depth 3, a sealed
#    mine and a delved goblin warren; the viewer gets --expect-history
#    library --expect-depths (checks M13 and M14 only).
# 4d. Pantheon world (P5-08 11.2): --seed 50 (44 until 0.30.0) --map-size 512, the smallest
#    seed >= 42 at 512 (at 0.30.0) with a shrine, a temple, a hidden sanctum
#    and a temple abandoned or suppressed, run with --expect-history library
#    --expect-pantheon (checks M16 to M18 and B16 only).
#    At 0.31.0 seed 44 has no sanctum; seed 50 is the smallest seed >= 42 at
#    512 with all four and a realm with a faith (48 has none).
#    At 0.36.0 (FA-02) seed 50 has no temple; seed 99 is the smallest seed
#    >= 42 at 512 with the four, a hidden cult at the present and a
#    faith_changed (42 has the four but neither; 57 no faith_changed; 60 no
#    hidden cult); its run adds --expect-hidden-cult --expect-faith-change
#    (checks G0 and G1). The depths world, seed 45, has two refuges and adds
#    --expect-refuge (check G2).
# The real world also serves as the artifacts world (P5-11 11.2): at 0.31.0
# seed 51 has artifacts kept, borne, buried and enshrined at E; the script
# asserts a kept, a borne and a placed one in [artifacts], and the viewer
# gets --expect-artifacts (checks M19 to M21 and B17).
# It is also the dark-deed world (P5-11b 14): at 0.33.0 seed 51 has a ruler
# corruption whose deed is a suppression (seeds 42 and 45 have a claim); the
# script asserts a deed other than tyranny in [figures] and the viewer gets
# --expect-deed (check B19).
# FA-03 (generator 0.37.0) re-picks the worlds, fewest first (each adds about
# ten seconds), from seeds 42 to 120 at 512:
# - the real world is seed 85, the smallest with every feature above (47 has
#   no dark deed other than tyranny; 50 and 59 have them but no
#   guild_driven_out) and also a guild_driven_out and a guild_house_moved
#   (checks K0 to K2, M22, B20: --expect-guilds --expect-guild-driven-out
#   --expect-house-move), a cast-out artifact (B18, --expect-cast-out; so the
#   separate cast-out world, seed 43, is gone) and a refuge (G2,
#   --expect-refuge);
#   after the FA-03 recalibration (0.37.0 as merged) seed 85 has no borne
#   artifact, casting out, refuge or guild driven out, and seed 93 is the
#   smallest seed >= 42 with all of them (43: no borne artifact or refuge;
#   59: no pass);
# - the library world stays seed 61;
# - the depths and pantheon world is seed 46, the smallest with a deepened
#   and a sealed mine, a delved warren, a shrine, a temple, a sanctum, an
#   ended temple and a hidden cult at the present (45 lost its refuge and
#   bond, 99 its sanctum, ended temple, hidden cult and faith change): checks
#   M13, M14, M16 to M18, B16 and G0; after the recalibration seed 46 has
#   no temple, sanctum or hidden cult, and seed 90 is the smallest with all
#   of them (64: no warren or sanctum; 88: no sanctum or ended temple);
# - the vassal world is seed 53, the smallest with a bond at the present and
#   a faith_changed (checks V0, V1 and G1); after the recalibration seed 53
#   has neither, and seed 54 is the smallest with both.
# FA-03a (generator 0.38.0) re-picks again from seeds 42 to 120 at 512:
# - the real world is seed 119, the only seed of that range with every
#   feature above (93 has no refuge and no ended civilization); it also has
#   a guild's return, a chapter_opened with how 5 after a guild_driven_out
#   (check K3, --expect-guild-return; [stats] guild_returns above 0), and a
#   library, so the separate library world (seed 61) is gone: the real run
#   adds --expect-library <site id> (M12);
# - the depths and pantheon world stays seed 90;
# - the vassal world is seed 59 (54 has no bond at the present and no
#   faith_changed; 59 is the only seed of the range with both).
# Fails unless every step exits 0 and each step 4 prints UNMAPPED-CHECK: PASS.

cmake_minimum_required(VERSION 3.25)

foreach(_v GODOT WORLDGEN_CLI DATA_DIR FERRY_DATA_DIR PROJECT_DIR WORK_DIR)
    if(NOT ${_v})
        message(FATAL_ERROR "headless_check.cmake: ${_v} is required")
    endif()
endforeach()

file(REMOVE_RECURSE "${WORK_DIR}")
file(MAKE_DIRECTORY "${WORK_DIR}/pattern" "${WORK_DIR}/real" "${WORK_DIR}/geo")

# Each step normally takes a few seconds. If the extension fails to load,
# the viewer scene cannot be instantiated and Godot idles instead of
# quitting; the timeout turns that into a failure. QUIET keeps a step's
# output out of the log (the report of the real world is long).
function(run_step name)
    cmake_parse_arguments(PARSE_ARGV 1 _step "QUIET" "TIMEOUT" "")
    if(NOT _step_TIMEOUT)
        set(_step_TIMEOUT 120)
    endif()
    execute_process(COMMAND ${_step_UNPARSED_ARGUMENTS}
        RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err TIMEOUT ${_step_TIMEOUT})
    string(STRIP "${_out}" _out)
    string(STRIP "${_err}" _err)
    message("---- ${name}: exit ${_rc}")
    if(_out AND NOT _step_QUIET)
        message("${_out}")
    endif()
    if(_err)
        message("[stderr]\n${_err}")
    endif()
    if(NOT _rc EQUAL 0)
        if(_out AND _step_QUIET)
            message("${_out}")
        endif()
        message(FATAL_ERROR "headless check: step '${name}' failed (exit ${_rc})")
    endif()
    set(STEP_OUTPUT "${_out}" PARENT_SCOPE)
endfunction()

# --- 1. Test-pattern world -----------------------------------------------------
set(_pattern_dir "${WORK_DIR}/pattern")
set(_pattern_world "${_pattern_dir}/world.db")
set(_pattern_layers test.ramp test.hash test.noise)
run_step("generate test pattern" "${WORLDGEN_CLI}" generate --seed 42 --test-pattern --out "${_pattern_world}")
foreach(_layer IN LISTS _pattern_layers)
    run_step("render ${_layer}" "${WORLDGEN_CLI}" render --db "${_pattern_world}" --layer "${_layer}"
        --out "${_pattern_dir}/${_layer}.png")
endforeach()
list(LENGTH _pattern_layers _pattern_count)

# --- 2. Real world -------------------------------------------------------------
# The layers of a world from `worldgen-cli report` ([layers] lines "<name>
# <type> <w>x<h> codec=... bytes=... ..." up to the next section header), each
# rendered to <dir>/<layer>.png, and the composites map, biomes and regions
# to <dir>/composite.<name>.png. Sets <prefix>_layers and <prefix>_count.
function(render_world label world dir prefix)
    run_step("report (layer list), ${label}" "${WORLDGEN_CLI}" report --db "${world}" QUIET)
    string(REPLACE ";" "\\;" _report "${STEP_OUTPUT}")
    string(REPLACE "\n" ";" _report_lines "${_report}")
    set(_layers "")
    set(_in_layers FALSE)
    foreach(_line IN LISTS _report_lines)
        if(_line STREQUAL "[layers]")
            set(_in_layers TRUE)
        elseif(_line MATCHES "^\\[")
            set(_in_layers FALSE)
        elseif(_in_layers AND _line MATCHES "^([^ ]+) [ui][0-9]+ [0-9]+x[0-9]+ ")
            list(APPEND _layers "${CMAKE_MATCH_1}")
        endif()
    endforeach()
    list(LENGTH _layers _count)
    message("${label} layers (${_count}): ${_layers}")
    foreach(_required biome elevation rainfall region)
        if(NOT _required IN_LIST _layers)
            message(FATAL_ERROR "headless check: the ${label} has no layer '${_required}' (layers: ${_layers})")
        endif()
    endforeach()
    foreach(_layer IN LISTS _layers)
        run_step("render ${_layer}, ${label}" "${WORLDGEN_CLI}" render --db "${world}" --layer "${_layer}"
            --out "${dir}/${_layer}.png")
    endforeach()
    set(_composites map biomes regions)
    if("rock_district" IN_LIST _layers)  # P6-07a 14.2
        list(APPEND _composites rock rock_type)
    endif()
    foreach(_composite IN LISTS _composites)
        run_step("render composite ${_composite}, ${label}" "${WORLDGEN_CLI}" render --db "${world}"
            --composite "${_composite}" --out "${dir}/composite.${_composite}.png")
    endforeach()
    set(${prefix}_layers "${_layers}" PARENT_SCOPE)
    set(${prefix}_count ${_count} PARENT_SCOPE)
endfunction()

# The real world's seed: 42 until 0.27.0; at 0.28.0 seed 42 at 512 has no
# ended civilization; seed 49 is the smallest seed above 42 with every
# feature the checks below need (an ended civilization, a pass, a mine, towers).
# No seed from 42 to 69 at 512 with those has an ended tower. At 0.30.0
# seed 49 has no region_ceded event; seed 45 is the smallest seed >= 42
# with every feature (P5-08). At 0.31.0 (P5-11) every region of the seed
# 45 world is held at E (no free cell for H6); seed 51 is the smallest seed
# >= 42 at 512 with every feature, a free region, a pass and a kept, a borne
# and a placed artifact (50 has no pass). At 0.35.0 (FA-01a) seed 51 has no
# borne artifact and seed 42 is the smallest seed >= 42 at 512 with every
# feature again (a ruler's dark deed, a claim, for B19). At 0.36.0 (FA-02)
# seed 42 has no dark deed other than tyranny; seed 47 is the smallest seed
# >= 42 at 512 with every feature the script asserts (55, 71 and 80 also
# qualify in 42 to 101). Seed 93 at 0.37.0 (FA-03); at 0.38.0 (FA-03a)
# seed 119, which also holds the library (M12) and a guild's return (K3).
# FA-04 (0.39.0): seed 119 has no guild driven out or return; seed 270 is
# the only seed of 42 to 420 at 512 with every feature asserted here (57 and
# 132 have no pass or no ended civilization); it has orders and seats lost
# (O0, O3) but no library (now the library world's, 2f) and no refuge (now
# the pantheon world's).
# FA-04a (0.41.0): seed 270 has no seat lost and fails the script's other
# requirements; seed 81 is the smallest of 0 to 420 at 512 with every
# feature asserted here (246 the only other), and it also holds the library
# (M12, so the library world 2f is gone), an order keeping watch (O2, from
# the depths world), a battle citing an order and a decisive order_fought
# (O5, FA-04a 14.4).
# FA-05 (0.42.0): seed 81 keeps every feature asserted here but the cast-out
# artifact, which moved to the pantheon world (B18, 2e); it also holds a
# battle naming an order (O6) and an ended tower (M24). No seed of 0 to 399
# at 512 holds every feature (247 the only one with the scan's MAIN, but no
# library or order keeping watch).
# P6-02 (0.44.0): history bytes changed; the scan of seeds 0 to 199 at 512
# (gdext/scripts/scan_check_worlds.sh) finds seed 90 the only one with every
# requirement above, and it also holds a sealed horror and a delved warren
# (M13 to M15), the pantheon's sites and a hidden cult at the present (M16
# to M18, B16, G0), a cast-out artifact (B18), an order's chapter (O4), a
# land road open at the present (R0) and a pass_improved (R2); 81 has no
# order keeping watch.
# P6-09a (0.61.0): every history changed. The scan of seeds 0 to 419 at 512
# finds three seeds with the scan's MAIN (178, 376, 415) and none of them
# with a library, a sealed horror or the pantheon's sites, so those checks
# (M12 to M18, B16, the S3 horror) move to the library, depths and pantheon
# world (2c, seed 90, the real world until now, which no longer has an ended
# civilization, an order keeping watch or a den). Seed 178, the smallest of
# the three, holds everything else asserted here and a hag (N0).
# P6-09a at its final tuning (rule round r9, prey_shore_cells 16): seed 178
# has no guild driven out, no guild's return and no order_chapter. Of the
# scan (seeds 0 to 419) 376 and 415 hold MAIN; 415 also holds the order
# keeping watch, the den, the grave and both lesser goals (376 has no watch
# and no goal item), and a hydra (N0). It has no hidden cult at the present,
# no order_chapter and no group of seven sites, so G0 and O4 move to the
# library, depths and pantheon world (seed 90) and S5 stays with the vassal
# and sea world (seed 388).
set(_real_seed 415)
set(_real_dir "${WORK_DIR}/real")
set(_real_world "${_real_dir}/world.db")
run_step("generate seed ${_real_seed}, map size 512" "${WORLDGEN_CLI}" generate --seed ${_real_seed} --map-size 512 --data "${DATA_DIR}"
    --out "${_real_world}")
render_world("512 world" "${_real_world}" "${_real_dir}" _real)
set(_real_composite_count 6)  # territory, map, biomes, regions, rock, rock_type (P6-07a)

# The history (P4-03 10.1): report, E, age starts, F, content asserts, L.
set(_history_report "${_real_dir}/history.txt")
run_step("report --history" "${WORLDGEN_CLI}" report --db "${_real_world}" --history --level full
    --out "${_history_report}" QUIET)
# P4-05 8.1: the summary report too.
set(_history_summary "${_real_dir}/history-summary.txt")
run_step("report --history --level summary" "${WORLDGEN_CLI}" report --db "${_real_world}" --history --level summary
    --out "${_history_summary}" QUIET)
# P5-11 11.2: the artifacts the checks M19 to M21 and B17 need.
foreach(_what "kept by" "borne by" "(in the hoard of|lost in|buried with|at si[0-9]+)")
    file(STRINGS "${_history_report}" _artifact_lines REGEX "^  ar[0-9]+ .*; ${_what} ")
    if(NOT _artifact_lines)
        message(FATAL_ERROR "headless check: the seed ${_real_seed} world has no artifact '${_what}' at E in "
            "[artifacts]; choose a world with a kept, a borne and a placed artifact (P5-11 11.2) and record it "
            "here and in gdext/README.md")
    endif()
endforeach()
# P5-11b 14: a ruler's dark deed other than tyranny, for check B19.
file(STRINGS "${_history_report}" _deed_lines REGEX ", then (war|claim|betrayal|expulsion|suppression|exile) e[0-9]+")
if(NOT _deed_lines)
    message(FATAL_ERROR "headless check: the seed ${_real_seed} world has no ruler's dark deed other than tyranny "
        "(P5-11b 14); choose a world with one and record it here and in gdext/README.md")
endif()
# FA-03 13.4: a cast-out artifact (B18), a refuge (G2), a guild driven out
# (K1) and a house moved (K2) in the real world.
function(require_line regex what)
    file(STRINGS "${_history_report}" _lines REGEX "${regex}")
    if(NOT _lines)
        message(FATAL_ERROR "headless check: the seed ${_real_seed} world has no ${what}; choose another seed and "
            "record it here and in gdext/README.md")
    endif()
endfunction()
require_line("^orders_at_end = [1-9][0-9]*/" "order serving at the present (O0)")
require_line("^order_seats_lost = " "order_seats_lost stat")
require_line("^orders_at_end = [0-9]+/[0-9]+/[1-9][0-9]*/[0-9]+$" "order keeping watch at the present (O2)")
require_line("^battles_citing_orders = [1-9][0-9]*$" "battle citing an order (O5)")
# FA-05 16.5: a battle naming an order (O6) and an ended tower (M24).
require_line("^[0-9]+(-[0-9]+)? e[0-9]+ (battle|battle_at_pass|allied_battle|battle_led)/.*[{ ]order=fa[0-9]"
    "battle with an order participant (O6)")
require_line("^  si[0-9]+ [^:]*: (tower|library) in .*; ended " "ended tower in [sites] (M24)")
# P6-02: the checks that moved here from the depths and pantheon worlds, and
# the roads' R0 and R2.
require_line("cast out by f[0-9]+ " "cast-out artifact in [artifacts] (B18)")
require_line("^  e[0-9]+ [0-9]+ road s[0-9]+ .*; open(;|$)" "land road open at the present in [roads] (R0)")
require_line("^[0-9]+(-[0-9]+)? e[0-9]+(, e[0-9]+)* pass_improved/" "pass_improved (R2)")
require_line("^guilds_driven_out = [1-9][0-9]*$" "guild_driven_out (K1)")
require_line("^guild_houses_moved = [1-9][0-9]*$" "guild_house_moved (K2)")
# FA-03a 7.2 item 12: a guild's return (K3).
require_line("^guild_returns = [1-9][0-9]*$" "guild's return, chapter_opened how 5 (K3)")
file(READ "${_history_report}" _history_text)
string(REPLACE ";" "\\;" _history_text "${_history_text}")
string(REPLACE "\n" ";" _history_lines "${_history_text}")
set(_section "")
set(_end_year "")
set(_age_starts "")
set(_first_ceded "")
set(_first_ruin "")     # R0: the smallest `ruined <year>` of the [present] settlement lines (P4-04 9.1)
set(_ruined_years "")   # P5-06 25.1 (e): the `ruined <year>` of every [present] settlement line
set(_faded_lines 0)     # P5-06 25.1: no ruin fades, so no ruin_faded chronicle line
set(_towers_founded 0)  # P5-06 11.4: the tower_founded chronicle lines (check M11)
set(_figure_lines 0)    # P5-06 11.3: the figure lines of [figures] (check B14)
set(_mines_opened 0)    # P5-04 11.3: the mine_opened chronicle lines
foreach(_line IN LISTS _history_lines)
    if(_line MATCHES "^\\[([a-z]+)\\]$")
        set(_section "${CMAKE_MATCH_1}")
    elseif(_section STREQUAL "stats" AND _line MATCHES "^end_year = ([0-9]+)$")
        set(_end_year "${CMAKE_MATCH_1}")
    elseif(_section STREQUAL "stats" AND _line MATCHES "^(events_region_ceded|wars|settlements_ruined|civilizations_ended) = ([0-9]+)$")
        set(_stat_${CMAKE_MATCH_1} "${CMAKE_MATCH_2}")
    elseif(_section STREQUAL "ages" AND _line MATCHES "^a[0-9]+ [^:]+: ([0-9]+)-[0-9]+")
        list(APPEND _age_starts "${CMAKE_MATCH_1}")
    elseif(_section STREQUAL "chronicle" AND _first_ceded STREQUAL "" AND
           _line MATCHES "^([0-9]+)(-[0-9]+)? e[0-9]+ region_ceded/")
        set(_first_ceded "${CMAKE_MATCH_1}")
    elseif(_section STREQUAL "chronicle" AND _line MATCHES "^[0-9]+(-[0-9]+)? e[0-9]+ ruin_faded/")
        math(EXPR _faded_lines "${_faded_lines} + 1")
    elseif(_section STREQUAL "chronicle" AND _line MATCHES "^[0-9]+(-[0-9]+)? e[0-9]+ tower_founded/")
        math(EXPR _towers_founded "${_towers_founded} + 1")
    elseif(_section STREQUAL "figures" AND _line MATCHES "^ *f[0-9]+ ")
        math(EXPR _figure_lines "${_figure_lines} + 1")
    elseif(_section STREQUAL "chronicle" AND _line MATCHES "^[0-9]+(-[0-9]+)? e[0-9]+ mine_opened/")
        math(EXPR _mines_opened "${_mines_opened} + 1")
    elseif(_section STREQUAL "present" AND _line MATCHES "^  s[0-9]+ .*, ruined ([0-9]+)")
        list(APPEND _ruined_years "${CMAKE_MATCH_1}")
        if(_first_ruin STREQUAL "" OR CMAKE_MATCH_1 LESS _first_ruin)
            set(_first_ruin "${CMAKE_MATCH_1}")
        endif()
    endif()
endforeach()
foreach(_feature events_region_ceded wars settlements_ruined civilizations_ended)
    if(NOT DEFINED _stat_${_feature} OR _stat_${_feature} LESS 1)
        message(FATAL_ERROR "headless check: the 512 world has no ${_feature} ([stats] of ${_history_report}); "
            "choose another seed and record it in gdext/README.md")
    endif()
endforeach()
if(_end_year STREQUAL "" OR _first_ceded STREQUAL "" OR NOT _age_starts)
    message(FATAL_ERROR "headless check: cannot read the end year, the ages or the first region_ceded event "
        "from ${_history_report}")
endif()
# D0 (P5-06 25.1 (e)): R1 + OLD_RUIN_YEARS (1500), R1 the smallest ruined
# year of [present] with R1 + 1500 <= E.
set(_first_faded "")
foreach(_r IN LISTS _ruined_years)
    math(EXPR _old "${_r} + 1500")
    if(NOT _old GREATER _end_year AND (_first_faded STREQUAL "" OR _old LESS _first_faded))
        set(_first_faded "${_old}")
    endif()
endforeach()
if(_faded_lines GREATER 0)
    message(FATAL_ERROR "headless check: the chronicle of ${_history_report} has ${_faded_lines} ruin_faded lines; "
        "no ruin fades at 0.27.0 (P5-06 25.1)")
endif()
if(_towers_founded LESS 1 OR _figure_lines LESS 1)
    message(FATAL_ERROR "headless check: the 512 world needs a tower_founded event and a figure (P5-06, checks M11 "
        "and B14; towers ${_towers_founded}, [figures] lines ${_figure_lines}); choose another seed and record it in "
        "gdext/README.md")
endif()
math(EXPR _ceded_before "${_first_ceded} - 1")
math(EXPR _half "${_end_year} / 2")
math(EXPR _end_before "${_end_year} - 1")
set(_years 0 ${_age_starts} ${_ceded_before} ${_first_ceded} ${_half} ${_end_before} ${_end_year})
list(REMOVE_DUPLICATES _years)
list(SORT _years COMPARE NATURAL)
list(JOIN _years "," _years_arg)
message("history: E = ${_end_year}, first region_ceded in ${_first_ceded}, years ${_years_arg}")
run_step("render composite territory" "${WORLDGEN_CLI}" render --db "${_real_world}" --composite territory
    --out "${_real_dir}/composite.territory.png")
foreach(_year IN LISTS _years)
    run_step("render territory ${_year}" "${WORLDGEN_CLI}" render --db "${_real_world}" --composite territory
        --year ${_year} --out "${_real_dir}/territory-${_year}.png")
endforeach()

# The markers (P4-04 9.1): R0, D0, the passes of `report --db`, the marker
# years LM = {0, D0 - 1, D0, R0 - 1, R0, F, floor(E / 2), E} and their
# images.
run_step("report (passes)" "${WORLDGEN_CLI}" report --db "${_real_world}" QUIET)
set(_passes "")
if(STEP_OUTPUT MATCHES "\npasses = ([0-9]+)\n")
    set(_passes "${CMAKE_MATCH_1}")
endif()
if(_first_ruin STREQUAL "" OR _first_faded STREQUAL "" OR _passes STREQUAL "" OR _passes LESS 1)
    message(FATAL_ERROR "headless check: the 512 world needs a ruined settlement in [present], a ruin at least 1500 "
        "years old at the end and a pass (R0 '${_first_ruin}', D0 '${_first_faded}', passes '${_passes}'); choose "
        "another seed and record it in gdext/README.md")
endif()
# P6-04 17: the derived sites of the real world, from the world report's
# [derived_sites]: a battlefield (S0), a burial ground of two or more tombs
# (S1, r3), and dungeons with an inhabitant of type 1 and of type 2 or 3 (S3;
# the other worlds add none). dungeon_inhabitants has eight counts since
# P6-04a (world report v7), and a den is required for S7 and M29.
foreach(_derived "\nbattlefields = [1-9][0-9]*\n" "\ntombs = [0-9]+/[1-9][0-9]*/[0-9]+\n"
        "\nburial_grounds = [1-9][0-9]*/([2-9]|[1-9][0-9]+)\n"
        "\ndungeon_inhabitants = [0-9]+/[1-9][0-9]*/[0-9]+/[0-9]+/[0-9]+/[0-9]+/[0-9]+/[0-9]+\n"
        "\ndens = [1-9][0-9]*/[0-9]+\n")
    if(NOT STEP_OUTPUT MATCHES "${_derived}")
        message(FATAL_ERROR "headless check: the seed ${_real_seed} world's [derived_sites] lacks '${_derived}' "
            "(P6-04 S0, S1, S3); choose another seed (gdext/scripts/scan_check_worlds.sh) and record it here and in "
            "gdext/README.md")
    endif()
endforeach()
# P6-05 16: the real world holds land marks of all eight kinds at 0.47.0,
# and L0 needs a battlefield mark (L0, M28); its largest group of battlefields, barrows
# and graves (S5) and a burial ground within BURIAL_CLEAR of its town (S6)
# are asserted by the viewer itself (--expect-site-group,
# --expect-burial-offset), since the world report counts neither.
if(NOT STEP_OUTPUT MATCHES "\n\\[land_marks\\]\nmarks = [1-9][0-9]*\nby_kind = [1-9][0-9]*/")
    message(FATAL_ERROR "headless check: the seed ${_real_seed} world has no battlefield mark in [land_marks] "
        "(P6-05 L0); choose another seed (gdext/scripts/scan_check_worlds.sh) and record it here and in "
        "gdext/README.md")
endif()
if(_mines_opened LESS 1)
    message(FATAL_ERROR "headless check: the 512 world has no mine_opened event (P5-04 11.3, check M10); choose "
        "another seed and record it in gdext/README.md")
endif()
math(EXPR _faded_before "${_first_faded} - 1")
math(EXPR _ruin_before "${_first_ruin} - 1")
set(_marker_years 0 ${_faded_before} ${_first_faded} ${_ruin_before} ${_first_ruin} ${_first_ceded} ${_half}
    ${_end_year})
list(REMOVE_DUPLICATES _marker_years)
list(SORT _marker_years COMPARE NATURAL)
list(JOIN _marker_years "," _marker_years_arg)
message("markers: R0 = ${_first_ruin}, D0 = ${_first_faded}, passes ${_passes}, mines opened ${_mines_opened}, "
    "towers founded ${_towers_founded}, figures ${_figure_lines}, "
    "years ${_marker_years_arg}")
foreach(_year IN LISTS _marker_years)
    run_step("render markers ${_year}" "${WORLDGEN_CLI}" render --db "${_real_world}" --composite territory
        --year ${_year} --markers --out "${_real_dir}/markers-${_year}.png")
endforeach()
foreach(_year ${_end_year} ${_first_faded})
    run_step("render markers --faded ${_year}" "${WORLDGEN_CLI}" render --db "${_real_world}" --composite territory
        --year ${_year} --markers --faded --out "${_real_dir}/markers-faded-${_year}.png")
endforeach()
run_step("render elevation markers ${_first_ruin}" "${WORLDGEN_CLI}" render --db "${_real_world}" --layer elevation
    --year ${_first_ruin} --markers --out "${_real_dir}/elevation-markers-${_first_ruin}.png")

# --- 2b. Geography-only world --------------------------------------------------
set(_geo_dir "${WORK_DIR}/geo")
set(_geo_world "${_geo_dir}/world.db")
run_step("generate seed ${_real_seed}, map size 512, until regions" "${WORLDGEN_CLI}" generate --seed ${_real_seed} --map-size 512
    --data "${DATA_DIR}" --until regions --out "${_geo_world}")
render_world("geography-only world" "${_geo_world}" "${_geo_dir}" _geo)

# --- 2c. Library, depths and pantheon world --------------------------------------
# P6-09a (0.61.0): seed 90, the only one of the scan of seeds 0 to 419 at 512
# with a library (M12), a sealed horror and a delved warren (M13 to M15), the
# pantheon's sites (M16 to M18, B16) and a dungeon with a horror (S3). It
# also holds a hydra (N0).
set(_library_seed 90)
set(_library_dir "${WORK_DIR}/library")
file(MAKE_DIRECTORY "${_library_dir}")
set(_library_world "${_library_dir}/world.db")
run_step("generate seed ${_library_seed}, map size 512" "${WORLDGEN_CLI}" generate --seed ${_library_seed} --map-size 512
    --data "${DATA_DIR}" --out "${_library_world}")
run_step("report --history, library, depths and pantheon world" "${WORLDGEN_CLI}" report --db "${_library_world}"
    --history --level full --out "${_library_dir}/history.txt" QUIET)
function(require_library regex what)
    file(STRINGS "${_library_dir}/history.txt" _lines REGEX "${regex}")
    if(NOT _lines)
        message(FATAL_ERROR "headless check: the seed ${_library_seed} world has no ${what}; choose another seed (the "
            "scan script of gdext/README.md) and record it here and in gdext/README.md")
    endif()
endfunction()
require_library("^  si[0-9]+ .*: library in " "library line in [sites] (M12)")
require_library("^deep_sealed = [1-9][0-9]*$" "sealed horror (M14)")
require_library("^hidden_presences_at_end = [1-9][0-9]*$" "hidden cult at the present (G0)")
require_library("^order_chapters_opened = [1-9][0-9]*$" "order_chapter (O4)")
require_library("^warrens_delved = [1-9][0-9]*$" "delved warren (M15)")
foreach(_what "shrine in" "temple of" "sanctum of the hidden cult")
    require_library("^  si[0-9]+ [^:]*: ${_what} " "'${_what}' line in [sites] (M16 to M18)")
endforeach()
require_library("^  si[0-9]+ [^:]*: temple of .*(abandoned|suppressed)" "temple abandoned or suppressed (M18)")
file(STRINGS "${_library_dir}/history.txt" _library_lines REGEX "^  si[0-9]+ .*: library in ")
list(GET _library_lines 0 _library_line)
string(REGEX MATCH "^  si([0-9]+) " _m "${_library_line}")
set(_library_site "${CMAKE_MATCH_1}")
message("library: ${_library_line}")
run_step("report, library, depths and pantheon world" "${WORLDGEN_CLI}" report --db "${_library_world}" QUIET)
if(NOT STEP_OUTPUT MATCHES "\ndungeon_inhabitants = [0-9]+/[0-9]+/([1-9][0-9]*/[0-9]+|[0-9]+/[1-9][0-9]*)/[0-9]+/[0-9]+/[0-9]+/[0-9]+\n")
    message(FATAL_ERROR "headless check: the seed ${_library_seed} world has no dungeon with a horror (P6-04 S3); "
        "choose another seed (gdext/scripts/scan_check_worlds.sh) and record it here and in gdext/README.md")
endif()

# --- 2c'. (the library world of P5-04a 21.7 item 4) ------------------------------
# Since 0.38.0 (FA-03a) the real world holds the library (seed 61 until 0.37.0),
# but for FA-04 (0.39.0 and 0.40.0: seed 402, 2f); again since FA-04a (0.41.0).
# --- 2d. Vassal and sea world ---------------------------------------------------
# P6-02 validation (0.44.0 after the engineer rounds): seed 272, the only one of the scan of seeds
# 0 to 499 at 512 with all four of the following and a landfall whose harbour is open in the landfall's year
# (R1 needs that; spec 7.3 allows a landfall citing a harbour closed long before: seed 110). Seed 128, picked
# before the rounds, lost its faith_changed. It was the smallest of the scan at the first 0.44.0 head
# with a vassal bond at the present (V0, V1), a faith_changed (G1), a
# landfall (R1) and a harbour open at the present (M25; its markers-<E>.png
# is rendered here). The depths checks (M13 to M15) and the order's chapter
# (O4) moved to the real world (2). Until 0.42.0 the depths and vassal world
# was seed 20 (85 at 0.41.0, 368 at 0.39.0; the depths world seed 90 and the
# vassal world seed 59 at 0.38.0).
# P6-09a (0.61.0): seed 388, the only one of the scan of seeds 0 to 419 with a
# vassal bond at the present, a faith_changed, a landfall and a harbour open
# at the present; it has no grave, restless dead or plundered copy (those
# are asserted on the refuge world and the blight world) and holds a
# successor (CR1) and a hydra (N0).
set(_depths_seed 388)
set(_depths_dir "${WORK_DIR}/depths")
file(MAKE_DIRECTORY "${_depths_dir}")
set(_depths_world "${_depths_dir}/world.db")
run_step("generate seed ${_depths_seed}, map size 512" "${WORLDGEN_CLI}" generate --seed ${_depths_seed} --map-size 512
    --data "${DATA_DIR}" --out "${_depths_world}")
run_step("report --history, vassal and sea world" "${WORLDGEN_CLI}" report --db "${_depths_world}" --history
    --level full --out "${_depths_dir}/history.txt" QUIET)
function(require_in file seed regex what)
    file(STRINGS "${file}" _lines REGEX "${regex}")
    if(NOT _lines)
        message(FATAL_ERROR "headless check: the seed ${seed} world has no ${what}; choose another seed (the scan "
            "script of gdext/README.md) and record it here and in gdext/README.md")
    endif()
endfunction()
require_in("${_depths_dir}/history.txt" ${_depths_seed} "^vassal_bonds_at_end = [1-9][0-9]*$" "vassal bond at the present (V0)")
require_in("${_depths_dir}/history.txt" ${_depths_seed} "^faiths_changed = [1-9][0-9]*$" "faith_changed (G1)")
require_in("${_depths_dir}/history.txt" ${_depths_seed} "^[0-9]+(-[0-9]+)? e[0-9]+(, e[0-9]+)* landfall/" "landfall (R1)")
require_in("${_depths_dir}/history.txt" ${_depths_seed} "^  si[0-9]+ [^:]*: harbour of c[0-9]+ .*\\(open\\)"
    "harbour open at the present in [roads] (M25)")
file(STRINGS "${_depths_dir}/history.txt" _sea_end REGEX "^end_year = [0-9]+$")
string(REGEX REPLACE "^end_year = " "" _sea_end "${_sea_end}")
run_step("render composite territory, vassal and sea world" "${WORLDGEN_CLI}" render --db "${_depths_world}"
    --composite territory --out "${_depths_dir}/composite.territory.png")
run_step("render markers ${_sea_end}, vassal and sea world" "${WORLDGEN_CLI}" render --db "${_depths_world}"
    --composite territory --year ${_sea_end} --markers --out "${_depths_dir}/markers-${_sea_end}.png")

# --- 2e. Refuge, exile and sea-route world --------------------------------------
# P6-03 (0.45.0): seed 161, the smallest of the scan of seeds 0 to 299 at 512
# with a refuge (G2), an order gone into exile (O1) and a sea route (R4,
# --expect-sea-route: [routes] sea_routes above 0); seed 55 has no sea route.
# P6-02 (0.44.0): seed 55, the smallest of the scan with a refuge (G2) and an
# order gone into exile (O1); the pantheon checks (M16 to M18, B16, G0) and
# the cast-out artifact (B18) moved to the real world (2). Seed 282 from
# FA-04 to FA-05 (the pantheon world).
# P6-09a (0.61.0): seed 401, the only one of the scan of seeds 0 to 419 with
# all of those, a region mark and a refuge mark (L2, L3), a carried artifact
# (S8), both lesser goals (S9), a grave (S2) and the restless dead (S4); it
# holds a griffin (N0).
set(_pantheon_seed 401)
set(_pantheon_dir "${WORK_DIR}/pantheon")
file(MAKE_DIRECTORY "${_pantheon_dir}")
set(_pantheon_world "${_pantheon_dir}/world.db")
run_step("generate seed ${_pantheon_seed}, map size 512" "${WORLDGEN_CLI}" generate --seed ${_pantheon_seed} --map-size 512
    --data "${DATA_DIR}" --out "${_pantheon_world}")
run_step("report --history, refuge and exile world" "${WORLDGEN_CLI}" report --db "${_pantheon_world}" --history
    --level full --out "${_pantheon_dir}/history.txt" QUIET)
require_in("${_pantheon_dir}/history.txt" ${_pantheon_seed} "^  si[0-9]+ [^:]*: refuge of the faithful of " "refuge (G2)")
require_in("${_pantheon_dir}/history.txt" ${_pantheon_seed} "^order_fates = [0-9]+/[1-9][0-9]*/[0-9]+$"
    "order gone into exile (O1)")
# P6-05 (0.47.0): seed 161 also holds a region mark (L2, --expect-region-mark:
# [land_marks] region_marks of kind 6 or 8 above 0) and a refuge mark (L3,
# --expect-refuge-mark: by_kind 7 above 0).
run_step("report, refuge and exile world" "${WORLDGEN_CLI}" report --db "${_pantheon_world}" QUIET)
if(NOT STEP_OUTPUT MATCHES "\ngraves = [1-9][0-9]*\n")
    message(FATAL_ERROR "headless check: the seed ${_pantheon_seed} world has no grave (P6-04 S2); choose another seed "
        "and record it here and in gdext/README.md")
endif()
if(NOT STEP_OUTPUT MATCHES "\nby_kind = [0-9]+/[0-9]+/[0-9]+/[0-9]+/[0-9]+/[0-9]+/[1-9][0-9]*/[0-9]+\n"
        OR NOT STEP_OUTPUT MATCHES "\nregion_marks = [0-9]+/([1-9][0-9]*/[0-9]+|[0-9]+/[1-9][0-9]*)\n")
    message(FATAL_ERROR "headless check: the seed ${_pantheon_seed} world has no refuge mark or no region mark in "
        "[land_marks] (P6-05 L2, L3); choose another seed (gdext/scripts/scan_check_worlds.sh) and record it here "
        "and in gdext/README.md")
endif()

# --- 2g. Blight world (P6-05 16, L1) ---------------------------------------------
# P6-05 (0.47.0): seed 3, the smallest of the scan of seeds 0 to 249 at 512
# with a blight's corrupted wood ([land_marks] blights_marked above 0, source
# M11). None of the three history worlds above has one, and no seed of the
# scan holds a blight with every requirement of the refuge, exile and
# sea-route world (seed 120 has no order in exile and no region mark; seed 55
# no sea route), so this is a fourth history world, run for L1 alone.
# P6-06 (0.49.0): seed 39 replaces seed 3. The scan of seeds 0 to 149 at 512
# found a sanctum copy (spellbook place 5) in 13 seeds and in none of the
# other check worlds; seed 39 holds a blight's mark, a sanctum copy, a
# lore-temple copy, a guild copy, a tomb copy and a plundered copy (C0 to C3,
# --expect-plundered). No seed of the scan holds a remnant (place 6).
# P6-09a (0.61.0): seed 53, the only one of the scan of seeds 0 to 419 with a
# blight's mark, a sanctum copy, a plundered copy and a blight's core (MD2).
set(_blight_seed 53)
set(_blight_dir "${WORK_DIR}/blight")
file(MAKE_DIRECTORY "${_blight_dir}")
set(_blight_world "${_blight_dir}/world.db")
run_step("generate seed ${_blight_seed}, map size 512" "${WORLDGEN_CLI}" generate --seed ${_blight_seed} --map-size 512
    --data "${DATA_DIR}" --out "${_blight_world}")
run_step("report, blight world" "${WORLDGEN_CLI}" report --db "${_blight_world}" QUIET)
if(NOT STEP_OUTPUT MATCHES "\nblights_marked = [1-9][0-9]*/")
    message(FATAL_ERROR "headless check: the seed ${_blight_seed} world has no blight's mark (P6-05 L1); choose "
        "another seed (gdext/scripts/scan_check_worlds.sh: mark_blight) and record it here and in gdext/README.md")
endif()
# P6-06: a sanctum copy (the fifth count of copies_by_place) and a plundered
# copy (the third count of copies_by_state).
if(NOT STEP_OUTPUT MATCHES "\ncopies_by_place = [0-9]+/[0-9]+/[0-9]+/[0-9]+/[1-9][0-9]*/[0-9]+\n"
        OR NOT STEP_OUTPUT MATCHES "\ncopies_by_state = [0-9]+/[0-9]+/[1-9][0-9]*/[0-9]+\n")
    message(FATAL_ERROR "headless check: the seed ${_blight_seed} world has no sanctum copy or no plundered copy "
        "in [spellbooks] (P6-06 12); choose another seed (gdext/scripts/scan_check_worlds.sh: mark_blight, "
        "book_sanctum, book_plundered) and record it here and in gdext/README.md")
endif()

# --- 2h. Ferry world (P6-06a 2.9, R6) -------------------------------------------
# With the shipped data no world has a ferry road (every two-body road bridges
# within bridge_cells), so the ferry world uses the test data root
# worldgen/tests/data/ferry (bridge_cells 0, ferry_permille 4000): FERRY_SEED
# at FERRY_SIZE, picked by the scan of gdext/README.md (witness `ferry`), run
# for R6 alone. P6-06a (0.50.0): seed 251 at 512, the smallest of the scan of
# seeds 0 to 499 at 512 with that root holding a ferry road (only 251 and 321
# do), so the fallback of spec 2.9 (seed 57 at 1024) is not needed.
set(_ferry_seed 251)
set(_ferry_size 512)
set(_ferry_dir "${WORK_DIR}/ferry")
file(MAKE_DIRECTORY "${_ferry_dir}")
set(_ferry_world "${_ferry_dir}/world.db")
run_step("generate seed ${_ferry_seed}, map size ${_ferry_size}, ferry data" "${WORLDGEN_CLI}" generate --seed ${_ferry_seed}
    --map-size ${_ferry_size} --data "${FERRY_DATA_DIR}" --out "${_ferry_world}" TIMEOUT 300)
run_step("report, ferry world" "${WORLDGEN_CLI}" report --db "${_ferry_world}" QUIET)
if(NOT STEP_OUTPUT MATCHES "\nferries = [1-9][0-9]*\n")
    message(FATAL_ERROR "headless check: the seed ${_ferry_seed} world with the ferry data has no ferry road "
        "([routes] ferries, P6-06a R6); choose another seed (gdext/scripts/scan_check_worlds.sh: ferry) and record it "
        "here and in gdext/README.md")
endif()

# --- 2i. Ruin-books world (P6-06a 4.1, C4) ---------------------------------------
# No check world above holds a copy left (spellbook state 2) at a site of a
# ruined settlement, and no seed of the scan of seeds 0 to 499 at 512
# (witness book_left_ruin: 87, 137, 199, 279, 281, 373, 469) also holds every
# witness of one of them (39 needs mark_blight with book_sanctum and
# book_plundered, 272 book_plundered, 161 exile, 90 MAIN). Seed 87 at 512, the
# smallest (six copies at the ruin Raerco), is run for the spellbook checks
# with --expect-ruin-books, so that C4 fails when it finds none.
# P6-09a (0.61.0): of the scan of seeds 0 to 419 the witness book_left_ruin
# is in 87, 137, 279, 283, 285, 322, 364, 373; seed 322 also holds a lake
# serpent (N0), which no other check world has.
# At the final tuning seed 322 has no copy left at a ruin (the witness is in
# 0, 87, 137, 279, 283, 285, 364, 373, none of them with a lake serpent).
# Seed 283 is the ruin-books world: it alone of them holds the heir_in_exile
# hook, which the real world lost. Seed 322 stays as the lake-serpent world
# (2k), since no other check world has that kind.
set(_ruin_books_seed 283)
set(_ruin_books_dir "${WORK_DIR}/ruin-books")
file(MAKE_DIRECTORY "${_ruin_books_dir}")
set(_ruin_books_world "${_ruin_books_dir}/world.db")
run_step("generate seed ${_ruin_books_seed}, map size 512" "${WORLDGEN_CLI}" generate --seed ${_ruin_books_seed}
    --map-size 512 --data "${DATA_DIR}" --out "${_ruin_books_world}" TIMEOUT 300)

# --- 2k. Lake-serpent world (P6-09a 15, N0) ---------------------------------------
set(_serpent_seed 322)
set(_serpent_dir "${WORK_DIR}/serpent")
file(MAKE_DIRECTORY "${_serpent_dir}")
set(_serpent_world "${_serpent_dir}/world.db")
run_step("generate seed ${_serpent_seed}, map size 512" "${WORLDGEN_CLI}" generate --seed ${_serpent_seed}
    --map-size 512 --data "${DATA_DIR}" --out "${_serpent_world}" TIMEOUT 300)

# --- 2j. Moved-monster world (P6-09a 15, N1, N2) ---------------------------------
# Seed 213 at 512, the only one of the scan of seeds 0 to 419 with a
# monster_moved (26 seeds) and a raid that laid a wasting (37 seeds); it
# holds a griffin and a hag (N0).
set(_moved_seed 213)
set(_moved_dir "${WORK_DIR}/moved")
file(MAKE_DIRECTORY "${_moved_dir}")
set(_moved_world "${_moved_dir}/world.db")
run_step("generate seed ${_moved_seed}, map size 512" "${WORLDGEN_CLI}" generate --seed ${_moved_seed}
    --map-size 512 --data "${DATA_DIR}" --out "${_moved_world}" TIMEOUT 300)
run_step("report --history, moved-monster world" "${WORLDGEN_CLI}" report --db "${_moved_world}" --history
    --level full --out "${_moved_dir}/history.txt" QUIET)
file(STRINGS "${_moved_dir}/history.txt" _moved_lines REGEX "^[0-9]+(-[0-9]+)? e[0-9]+(, e[0-9]+)* monster_moved/")
file(STRINGS "${_moved_dir}/history.txt" _wasting_lines REGEX "^wastings_laid = [1-9][0-9]*$")
if(NOT _moved_lines OR NOT _wasting_lines)
    message(FATAL_ERROR "headless check: the seed ${_moved_seed} world has no monster_moved or no wasting (P6-09a "
        "N1, N2); choose another seed (gdext/scripts/scan_check_worlds.sh: moved, wasting) and record it here and "
        "in gdext/README.md")
endif()

# --- 2l. Sides worlds (P6-09e 19, GM-V4 to GM-V8) ---------------------------------
# Five worlds at the reference size 1024 (about 12 s each to generate), the
# witnesses the calibration of P6-09e named: seed 21 a dark party and a merged
# side on a great matter of three sides, 183 a merged side, 42 a borrowed
# voice (an order in exile voiced by its host's ruler), 14 an advocate (two
# realms for the reconciling no side leads), 87 a last refuge (W2: "wants to
# be restored", "leave <realm> as it is").
set(_sides_seeds 21 183 42 14 87)
foreach(_s IN LISTS _sides_seeds)
    file(MAKE_DIRECTORY "${WORK_DIR}/sides-${_s}")
    run_step("generate seed ${_s}, map size 1024" "${WORLDGEN_CLI}" generate --seed ${_s}
        --map-size 1024 --data "${DATA_DIR}" --out "${WORK_DIR}/sides-${_s}/world.db" TIMEOUT 300)
endforeach()

# --- 2f. Library world ------------------------------------------------------
# Seed 402 for FA-04 (0.39.0 and 0.40.0); since FA-04a (0.41.0) the real world
# holds the library again (2a).

# P6-08c 20 (0.56.0): seed 90 holds every plan witness of U8 to U16 (a veiled
# faerie plan, dwarf lots below, a great building, a governed town with guild
# halls and shops, hill and mountain holds; scan words veiled, below_lots,
# great_building, governing_house, guild_hall, shop_row, hill_hold,
# mountain_hold), so its run adds --expect-veil --expect-below-lots
# --expect-great --expect-governed --expect-dwarf-forms; no check world was added.
# P6-08c r5 (0.56.0, the sliver rule): seed 90 holds two moved plans with a
# link (scan word link), so its run adds --expect-link (U17); seed 272 holds
# the steep plans U17 notes.

# --- 3. Import, 4. viewer checks ----------------------------------------------
# 4e. Cast-out world (P5-11a 10.1): seed 43 until 0.36.0; from FA-03 to FA-04a
#    the real world held the cast-out artifact; since FA-05 the pantheon world
#    (seed 282) does, and its run adds --expect-cast-out (B18 alone).
# 4f. Vassal world (FA-01 16.4): seed 59 until 0.38.0 (53, 45, 53, 54 before);
#    since FA-04 the depths world (seed 368; 85 since FA-04a; 20 since FA-05) holds the vassal bond (V0, V1).

run_step("editor import" "${GODOT}" --headless --path "${PROJECT_DIR}" --import)

# P6-07 14: the quest-hook templates each check world holds (check Q4,
# --expect-hook <key> per template; the scan script's hook_<key> words). At
# 0.51.0 no check world has regalia_held, dark_blade_rest or heir_in_exile.
# Since 0.52.0 seed 90 has no hidden_cult_sanctum (its cult reaches faction_cap,
# P6-07b 6.4); seed 272 still holds it.
function(hook_args out_var)
    set(_a "")
    foreach(_k IN LISTS ARGN)
        list(APPEND _a --expect-hook ${_k})
    endforeach()
    set(${out_var} ${_a} PARENT_SCOPE)
endfunction()
# P6-09a (0.61.0): the lists of the re-picked worlds, from the scan's hook words.
# Final tuning: seed 415's list; heir_in_exile is on seed 283; no check world holds guild_barred.
hook_args(_hooks_415 relic_lost relic_hoarded regalia_held sealed_horror order_watch lair_near_town claim_unpressed road_given_up chronicle_sought book_sought restless_dead prize_talk creature_sought)
hook_args(_hooks_283 heir_in_exile)
hook_args(_hooks_90 relic_lost corrupt_court forsworn_hero sealed_horror hidden_cult_town hidden_cult_sanctum dark_deed_wrong order_disbanded lair_near_town claim_unpressed road_given_up chronicle_sought book_sought restless_dead prize_talk creature_sought)
hook_args(_hooks_388 hidden_cult_town lair_near_town claim_unpressed vassal_grievance road_given_up chronicle_sought book_sought prize_talk creature_sought)
hook_args(_hooks_401 relic_lost corrupt_court dark_deed_wrong order_exile lair_near_town claim_unpressed road_given_up restless_dead prize_talk creature_sought)
hook_args(_hooks_53 sealed_horror hidden_cult_town cult_exiles lair_near_town claim_unpressed road_given_up book_sought prize_talk creature_sought)
# P6-08a 19: the four history worlds hold every mood and creature witness
# (scan at 0.57.0): seed 90 a fae wood with foci, a crossing and gentle
# creatures (MD1, CR2, CR3), seed 272 a successor (CR1), seed 39 a blight's
# core (MD2); MD0 and CR0 run on all four. r2: every world has one or two
# friendly places (CR5, glyph 37) and a creature_sought hook (T26; Q5 with
# --expect-hook creature_sought); seeds 272 and 39 a creature place on
# corrupted ground (CR6, --expect-dark-place; seeds 90 and 161 have none).
# P6-09b 18 (0.62.0, schema 37): GM-V0 to GM-V2 run on every history world;
# each passes --expect-matter for the kind of its great matter and
# --expect-lesser-matter for each kind among its lesser matters (GM-V3; the
# spec's --expect-lesser was S9's flag already). Great matters held: last_refuge
# (415, 401, the ferry world), dark_relic (90), fallen_realm (388), scourge
# (53, 322, 213), horror_awake (283). No check world's great matter is a
# dominion, long_war, hidden_faith, horror_sealed or hoard_regalia, none stands
# on the floor (great_delve, elder_seat), and none has a blighted_land (lesser
# only, L-B14), long_war, dominion, horror_awake or hoard_regalia lesser matter.
# P6-09e 19 (0.63.0, schema 38): the kinds moved with the two new kinds and
# the new scores, and no world was re-picked: fallen_realm (415), horror_sealed
# (90), old_enmity (388, 53, 322), last_refuge (401, the ferry world),
# horror_awake (283), scourge (213). GM-V4 to GM-V8 run on every history world
# and on the five sides worlds of 2l, which add horror_sealed with a dark
# party and a merged side (21), hidden_faith (183), fallen_realm with a
# borrowed voice (42), old_enmity with an advocate (14) and last_refuge (87).
# P6-09a: a world whose run fails does not stop the others, so one run of the
# check names every failing world; the script fails after the last of them.
set_property(GLOBAL PROPERTY UNMAPPED_FAILED_WORLDS "")
function(viewer_check label world dir layers composites)
    # 240 s: the 512 world's run passed 120 s once on a machine at load 16
    # (P6-05); it takes well under a minute on a quiet one.
    execute_process(COMMAND "${GODOT}" --headless --path "${PROJECT_DIR}" --
        "${world}" --check "${dir}" --expect-layers ${layers} --expect-composites ${composites} ${ARGN}
        RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err TIMEOUT 240)
    string(STRIP "${_out}" _out)
    string(STRIP "${_err}" _err)
    message("---- viewer check, ${label}: exit ${_rc}")
    if(_out)
        message("${_out}")
    endif()
    if(_err)
        message("[stderr]\n${_err}")
    endif()
    if(NOT _rc EQUAL 0 OR NOT _out MATCHES "UNMAPPED-CHECK: PASS")
        message("headless check: the viewer did not report UNMAPPED-CHECK: PASS for the ${label} (exit ${_rc})")
        set_property(GLOBAL APPEND PROPERTY UNMAPPED_FAILED_WORLDS "${label}")
    endif()
endfunction()
viewer_check("test-pattern world" "${_pattern_world}" "${_pattern_dir}" ${_pattern_count} 0 --expect-history none)
viewer_check("geography-only world" "${_geo_world}" "${_geo_dir}" ${_geo_count} 3 --expect-history none)
viewer_check("512 world" "${_real_world}" "${_real_dir}" ${_real_count} ${_real_composite_count}
    --expect-history loaded --expect-end-year ${_end_year} --expect-years ${_years_arg}
    --history-report "${_history_report}" --history-summary "${_history_summary}"
    --expect-marker-years ${_marker_years_arg} --expect-passes ${_passes} --expect-mines ${_mines_opened}
    --expect-artifacts --expect-deed --expect-guilds --expect-guild-driven-out
    --expect-house-move --expect-guild-return --expect-orders --expect-seat-lost --expect-order-watch
    --expect-order-battle --expect-battle-order --expect-ended-tower
    --expect-cast-out
    --expect-roads --expect-pass-improved --expect-trail --expect-old-road
    --expect-sites --expect-tomb --expect-grave --expect-dungeon --expect-restless
    --expect-land-marks --expect-burial-offset
    --expect-den --expect-lesser --expect-rock --expect-plans --expect-lots
    --expect-veil --expect-below-lots --expect-great --expect-governed --expect-dwarf-forms --expect-link
    --expect-moods --expect-fae-wood --expect-creatures --expect-crossing --expect-gentle
    --expect-monster-kind hydra ${_hooks_415}
    --expect-matter fallen_realm --expect-lesser-matter last_refuge --expect-lesser-matter old_enmity
    --expect-lesser-matter scourge)
viewer_check("library, depths and pantheon world" "${_library_world}" "${_library_dir}" -1 -1 --expect-history library
    --expect-library ${_library_site} --expect-depths --expect-pantheon --expect-dungeon
    --expect-hidden-cult --expect-order-chapter
    --expect-moods --expect-creatures --expect-monster-kind hydra ${_hooks_90}
    --expect-matter horror_sealed --expect-lesser-matter old_enmity --expect-lesser-matter dark_relic
    --expect-lesser-matter scourge)
viewer_check("vassal and sea world" "${_depths_world}" "${_depths_dir}" -1 -1 --expect-history library
    --expect-vassal --expect-faith-change --expect-landfall --expect-sites --expect-dungeon
    --expect-land-marks --expect-site-group --expect-moods --expect-creatures --expect-successor
    --expect-monster-kind hydra ${_hooks_388}
    --expect-matter old_enmity --expect-lesser-matter scourge)
viewer_check("refuge, exile and sea-route world" "${_pantheon_world}" "${_pantheon_dir}" -1 -1 --expect-history library
    --expect-refuge --expect-order-exile --expect-sea-route --expect-sites --expect-grave --expect-dungeon --expect-restless
    --expect-land-marks --expect-region-mark --expect-refuge-mark
    --expect-carried --expect-lesser --expect-moods --expect-creatures --expect-monster-kind griffin ${_hooks_401}
    --expect-matter last_refuge --expect-lesser-matter old_enmity --expect-lesser-matter fallen_realm
    --expect-lesser-matter scourge)
viewer_check("blight and spellbooks world" "${_blight_world}" "${_blight_dir}" -1 -1 --expect-history library
    --expect-blight-mark --expect-plundered --expect-moods --expect-blight-core ${_hooks_53}
    --expect-matter old_enmity --expect-lesser-matter horror_sealed --expect-lesser-matter scourge)
viewer_check("ferry world" "${_ferry_world}" "${_ferry_dir}" -1 -1 --expect-history library --expect-ferry
    --expect-matter last_refuge --expect-lesser-matter hidden_faith --expect-lesser-matter old_enmity
    --expect-lesser-matter scourge)
viewer_check("ruin-books world" "${_ruin_books_world}" "${_ruin_books_dir}" -1 -1 --expect-history library
    --expect-ruin-books ${_hooks_283}
    --expect-matter horror_awake --expect-lesser-matter last_refuge --expect-lesser-matter scourge)
viewer_check("lake-serpent world" "${_serpent_world}" "${_serpent_dir}" -1 -1 --expect-history library
    --expect-monster-kind lake_serpent
    --expect-matter old_enmity --expect-lesser-matter realm_besieged --expect-lesser-matter hidden_faith
    --expect-lesser-matter scourge)
viewer_check("moved-monster world" "${_moved_world}" "${_moved_dir}" -1 -1 --expect-history library
    --expect-monster-moved --expect-wasting --expect-monster-kind griffin --expect-monster-kind hag
    --expect-matter scourge)
# P6-09e 19: the sides worlds (2l).
set(_sides_args_21 --expect-matter horror_sealed --expect-lesser-matter hidden_faith --expect-lesser-matter scourge
    --expect-sides 3 --expect-two-sided --expect-dark-side --expect-merged-side)
set(_sides_args_183 --expect-matter hidden_faith --expect-lesser-matter fallen_realm --expect-lesser-matter old_enmity
    --expect-lesser-matter scourge --expect-sides 2 --expect-merged-side)
set(_sides_args_42 --expect-matter fallen_realm --expect-lesser-matter old_enmity --expect-lesser-matter hidden_faith
    --expect-lesser-matter scourge --expect-sides 2 --expect-borrowed-voice)
set(_sides_args_14 --expect-matter old_enmity --expect-lesser-matter scourge --expect-sides 2 --expect-advocate)
set(_sides_args_87 --expect-matter last_refuge --expect-lesser-matter fallen_realm --expect-lesser-matter scourge
    --expect-lesser-matter horror_sealed --expect-sides 2)
foreach(_s IN LISTS _sides_seeds)
    viewer_check("sides world, seed ${_s}" "${WORK_DIR}/sides-${_s}/world.db" "${WORK_DIR}/sides-${_s}" -1 -1
        --expect-history library ${_sides_args_${_s}})
endforeach()

get_property(_failed_worlds GLOBAL PROPERTY UNMAPPED_FAILED_WORLDS)
if(_failed_worlds)
    message(FATAL_ERROR "headless check: the viewer checks failed for: ${_failed_worlds}")
endif()

# --- 5. Playback runs (P4-06 11.1) ---------------------------------------------
# R1: a short movie with --play-log at a fixed frame step: the year lines
# ascend from 0 and the last line is "finished at 200 after <n> frames".
# R2: the same command again gives the same lines byte for byte. R3: a span
# past the end is refused with exit status 1 and the exact text of 9.2.
function(play_log_lines out_var text)
    string(REPLACE ";" "\\;" _t "${text}")
    string(REPLACE "\n" ";" _t "${_t}")
    set(_lines "")
    foreach(_l IN LISTS _t)
        string(STRIP "${_l}" _l)
        if(_l MATCHES "^UNMAPPED-PLAY: ")
            list(APPEND _lines "${_l}")
        endif()
    endforeach()
    set(${out_var} "${_lines}" PARENT_SCOPE)
endfunction()
set(_play_args "${GODOT}" --headless --fixed-fps 30 --path "${PROJECT_DIR}" -- "${_real_world}"
    --play 0 200 --speed 100 --quit-at-end --play-log)
run_step("playback R1" ${_play_args} QUIET)
play_log_lines(_r1 "${STEP_OUTPUT}")
list(LENGTH _r1 _r1_count)
if(_r1_count LESS 2)
    message(FATAL_ERROR "headless check: R1 printed ${_r1_count} UNMAPPED-PLAY lines:\n${STEP_OUTPUT}")
endif()
list(GET _r1 0 _r1_first)
list(GET _r1 -1 _r1_last)
if(NOT _r1_first MATCHES "^UNMAPPED-PLAY: 0 0$" OR NOT _r1_last MATCHES "^UNMAPPED-PLAY: finished at 200 after [0-9]+ frames$")
    message(FATAL_ERROR "headless check: R1: first line '${_r1_first}', last line '${_r1_last}'")
endif()
set(_previous_year -1)
set(_previous_frame -1)
math(EXPR _r1_years "${_r1_count} - 2")
foreach(_l IN LISTS _r1)
    if(_l MATCHES "^UNMAPPED-PLAY: ([0-9]+) ([0-9]+)$")
        if(NOT CMAKE_MATCH_2 GREATER _previous_year OR NOT CMAKE_MATCH_1 GREATER _previous_frame)
            message(FATAL_ERROR "headless check: R1: the year lines do not ascend at '${_l}'")
        endif()
        set(_previous_year ${CMAKE_MATCH_2})
        set(_previous_frame ${CMAKE_MATCH_1})
    endif()
endforeach()
message("R1: ${_r1_years} year changes, ${_r1_last}")
run_step("playback R2" ${_play_args} QUIET)
play_log_lines(_r2 "${STEP_OUTPUT}")
if(NOT _r1 STREQUAL _r2)
    message(FATAL_ERROR "headless check: R2's UNMAPPED-PLAY lines differ from R1's:\nR1: ${_r1}\nR2: ${_r2}")
endif()
message("R2: the same ${_r1_count} lines as R1")
math(EXPR _past_end "${_end_year} + 1")
execute_process(COMMAND "${GODOT}" --headless --fixed-fps 30 --path "${PROJECT_DIR}" -- "${_real_world}"
    --play 0 ${_past_end} --quit-at-end
    RESULT_VARIABLE _r3_rc OUTPUT_VARIABLE _r3_out ERROR_VARIABLE _r3_err TIMEOUT 120)
set(_r3_want "--play 0 ${_past_end}: not a span of this world (0 to ${_end_year})")
string(FIND "${_r3_out}${_r3_err}" "${_r3_want}" _r3_at)
message("---- playback R3: exit ${_r3_rc}")
if(NOT _r3_rc EQUAL 1 OR _r3_at LESS 0)
    message(FATAL_ERROR "headless check: R3: exit ${_r3_rc}, want 1 and '${_r3_want}' in:\n${_r3_out}\n${_r3_err}")
endif()
message("R3: refused with '${_r3_want}'")
message("headless check: PASS")
