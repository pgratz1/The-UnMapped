# The prop room's check (CTest gdext-prop-room-check; spec
# docs/specs/v3d-11a-prop-room.md 6.2; gdext/README.md, "V3D-11a prop room").
#
#   cmake -DGODOT=<godot editor> -DPROJECT_DIR=<build>/game -DWORK_DIR=<scratch dir> -P prop_room_check.cmake
#
# 1. godot --headless --path PROJECT_DIR --import.
# 2. The room with --vr --check on WORK_DIR/props under the stereo proxy
#    (UNMAPPED_VR_PROXY_TEST=1), headless, --fixed-fps 60: the room writes
#    its three props there itself and runs the script of prop_room_check.cpp;
#    exit 0, UNMAPPED-PROP-ROOM-CHECK: PASS, the broken prop's line and the
#    summary line of 5.4.
# 3. The refusals of 2.6: a missing and an empty prop folder, exit 2.

cmake_minimum_required(VERSION 3.25)

foreach(_v GODOT PROJECT_DIR WORK_DIR)
    if(NOT ${_v})
        message(FATAL_ERROR "prop_room_check.cmake: ${_v} is required")
    endif()
endforeach()

file(REMOVE_RECURSE "${WORK_DIR}")
file(MAKE_DIRECTORY "${WORK_DIR}/empty")

function(run label expect_rc)
    string(TIMESTAMP _t0 "%s" UTC)
    execute_process(COMMAND "${CMAKE_COMMAND}" -E env "XR_RUNTIME_JSON=${WORK_DIR}/none.json" UNMAPPED_VR_PROXY_TEST=1
        "${GODOT}" --headless ${ARGN}
        RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err TIMEOUT 100)
    string(TIMESTAMP _t1 "%s" UTC)
    math(EXPR _secs "${_t1} - ${_t0}")
    message("---- ${label}: exit ${_rc} (${_secs} s)")
    if(NOT _rc EQUAL ${expect_rc})
        message("${_out}\n[stderr]\n${_err}")
        message(FATAL_ERROR "prop room check: ${label} exited ${_rc}, want ${expect_rc}")
    endif()
    set(RUN_TEXT "${_out}\n${_err}" PARENT_SCOPE)
endfunction()

run("editor import" 0 --path "${PROJECT_DIR}" --import)

run("prop room --vr --check (stereo proxy)" 0 --fixed-fps 60 --path "${PROJECT_DIR}" res://terrain/prop_room.tscn --
    "${WORK_DIR}/props" --vr --check)
foreach(_re "UNMAPPED-PROP-ROOM-CHECK: PASS"
            "PropRoom: broken: [^\n]*broken.glb did not load: "
            "PropRoom: 2 props, 0 references, 1 failed"
            "UNMAPPED-PROPS v1 props=2 refs=0 failed=1 grabs=[0-9]+ frames=[0-9]+ fps_avg=[0-9.]+ fps_p1=[0-9.]+ runtime=\"[^\"\n]*\"")
    if(NOT RUN_TEXT MATCHES "${_re}")
        message("${RUN_TEXT}")
        message(FATAL_ERROR "prop room check: no line matching '${_re}'")
    endif()
endforeach()
string(REGEX MATCHALL "PropRoom check: C[0-9]+[^\n]*" _lines "${RUN_TEXT}")
foreach(_l IN LISTS _lines)
    message("${_l}")
endforeach()
if(RUN_TEXT MATCHES "UNMAPPED-PROPS v1[^\n]*")
    message("${CMAKE_MATCH_0}")
endif()

run("refusal: missing folder" 2 --path "${PROJECT_DIR}" res://terrain/prop_room.tscn -- "${WORK_DIR}/nowhere")
if(NOT RUN_TEXT MATCHES "PropRoom: [^\n]*nowhere: no such prop folder")
    message("${RUN_TEXT}")
    message(FATAL_ERROR "prop room check: no refusal line for a missing folder")
endif()
run("refusal: empty folder" 2 --path "${PROJECT_DIR}" res://terrain/prop_room.tscn -- "${WORK_DIR}/empty")
if(NOT RUN_TEXT MATCHES "PropRoom: [^\n]*empty: no props in the folder")
    message("${RUN_TEXT}")
    message(FATAL_ERROR "prop room check: no refusal line for an empty folder")
endif()
message("prop room check: PASS")
