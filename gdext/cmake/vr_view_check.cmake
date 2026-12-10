# V3D-11 T108 (CTest gdext-vr-script-check, Linux only): gdext/tools/vr_view.sh
# --dry-run on a fake setup. No Godot is started.
#
#   cmake -DSCRIPT=<repo>/gdext/tools/vr_view.sh -DBUILD_DIR=<build tree>
#         -DGODOT=<editor> -DSOURCE_DIR=<repo> -DWORK_DIR=<scratch> -P vr_view_check.cmake
#
# Cases: a missing world (exit 2 and the message); the runtime file absent
# (skipped when /etc/xdg/openxr/1/active_runtime.json exists on the machine),
# pointing at another runtime, and pointing at a fake
# SteamVR/steamxr_linux64.json (only the last passes); the printed command
# holds --xr-mode on, --vr and, when nvidia-smi exists, the NVIDIA
# variables; the source tree's git status is the same before and after.

cmake_minimum_required(VERSION 3.25)

foreach(_v SCRIPT BUILD_DIR GODOT SOURCE_DIR WORK_DIR)
    if(NOT ${_v})
        message(FATAL_ERROR "vr_view_check.cmake: ${_v} is required")
    endif()
endforeach()

file(REMOVE_RECURSE "${WORK_DIR}")
file(MAKE_DIRECTORY "${WORK_DIR}/cfg" "${WORK_DIR}/other" "${WORK_DIR}/SteamVR")
file(WRITE "${WORK_DIR}/world.db" "not a world; the dry run only checks that it exists\n")
file(WRITE "${WORK_DIR}/other/monado.json" "{\"file_format_version\": \"1.0.0\", \"runtime\": {\"name\": \"Monado\", \"library_path\": \"x.so\"}}\n")
file(WRITE "${WORK_DIR}/SteamVR/steamxr_linux64.json"
    "{\"file_format_version\": \"1.0.0\", \"runtime\": {\"name\": \"SteamVR\", \"library_path\": \"vrclient.so\"}}\n")
file(CREATE_LINK "${WORK_DIR}/SteamVR/steamxr_linux64.json" "${WORK_DIR}/active_runtime.json" SYMBOLIC)

find_program(_git git)
set(_status_before "")
if(_git)
    execute_process(COMMAND "${_git}" -C "${SOURCE_DIR}" status --porcelain OUTPUT_VARIABLE _status_before ERROR_QUIET)
endif()

# Every run: its own XDG_CONFIG_HOME (empty) and the given editor; LD_PRELOAD
# and LD_LIBRARY_PATH as the caller has them.
function(dry_run label expect_rc)
    execute_process(COMMAND "${CMAKE_COMMAND}" -E env "XDG_CONFIG_HOME=${WORK_DIR}/cfg" "GODOT=${GODOT}" ${ARGN}
        RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err TIMEOUT 60)
    message("---- T108 ${label}: exit ${_rc}\n${_out}${_err}")
    if(NOT _rc EQUAL expect_rc)
        message(FATAL_ERROR "T108 ${label}: exit ${_rc}, expected ${expect_rc}")
    endif()
    set(RUN_TEXT "${_out}${_err}" PARENT_SCOPE)
endfunction()

dry_run("missing world" 2 --unset=XR_RUNTIME_JSON "${SCRIPT}" --build-dir "${BUILD_DIR}" --dry-run "${WORK_DIR}/nothing.db")
string(FIND "${RUN_TEXT}" "vr_view.sh: ${WORK_DIR}/nothing.db: no such world file" _at)
if(_at LESS 0)
    message(FATAL_ERROR "T108 missing world: no 'no such world file' message")
endif()

if(EXISTS "/etc/xdg/openxr/1/active_runtime.json")
    message("---- T108 runtime absent: skipped (/etc/xdg/openxr/1/active_runtime.json exists on this machine)")
else()
    dry_run("runtime absent" 2 --unset=XR_RUNTIME_JSON "${SCRIPT}" --build-dir "${BUILD_DIR}" --dry-run "${WORK_DIR}/world.db")
    string(FIND "${RUN_TEXT}" "the active OpenXR runtime is not set, not SteamVR." _at)
    if(_at LESS 0)
        message(FATAL_ERROR "T108 runtime absent: no 'not set, not SteamVR' message")
    endif()
endif()

dry_run("runtime elsewhere" 2 "XR_RUNTIME_JSON=${WORK_DIR}/other/monado.json" "${SCRIPT}" --build-dir "${BUILD_DIR}" --dry-run
    "${WORK_DIR}/world.db")
string(FIND "${RUN_TEXT}" "not SteamVR.\nFix: SteamVR > Settings > OpenXR" _at)
if(_at LESS 0)
    message(FATAL_ERROR "T108 runtime elsewhere: no fix message")
endif()

dry_run("runtime SteamVR" 0 "XR_RUNTIME_JSON=${WORK_DIR}/active_runtime.json" "${SCRIPT}" --build-dir "${BUILD_DIR}" --dry-run
    "${WORK_DIR}/world.db" --at-forest --vr-move hand)
set(_cmd "")
if(RUN_TEXT MATCHES "vr_view.sh: command:([^\n]*)")
    set(_cmd "${CMAKE_MATCH_1}")
endif()
foreach(_part " --xr-mode on " " --resolution 960x540 " " -- ${WORK_DIR}/world.db --vr " " --at-forest --vr-move hand")
    string(FIND "${_cmd}" "${_part}" _at)
    if(_at LESS 0)
        message(FATAL_ERROR "T108 the command '${_cmd}' lacks '${_part}'")
    endif()
endforeach()
# T126 (V3D-12 headset feedback 3, finding 9; P1-07): the script adds no
# --relief (the viewer's default --relief 1 is the true surface); a --relief
# given is passed on once, unchanged.
string(FIND "${_cmd}" "--relief" _at)
if(NOT _at LESS 0)
    message(FATAL_ERROR "T126 the command '${_cmd}' adds a --relief (the default is the viewer's own since P1-07)")
endif()
dry_run("relief given" 0 "XR_RUNTIME_JSON=${WORK_DIR}/active_runtime.json" "${SCRIPT}" --build-dir "${BUILD_DIR}" --dry-run
    "${WORK_DIR}/world.db" --relief 1.5)
set(_cmd2 "")
if(RUN_TEXT MATCHES "vr_view.sh: command:([^\n]*)")
    set(_cmd2 "${CMAKE_MATCH_1}")
endif()
string(FIND "${_cmd2}" "--relief 1.5" _at)
string(FIND "${_cmd2}" "--relief" _first)
string(FIND "${_cmd2}" "--relief" _last REVERSE)
if(_at LESS 0 OR NOT _first EQUAL _last)
    message(FATAL_ERROR "T126 a --relief given must be passed on once: '${_cmd2}'")
endif()
# The frame trace: on by default, beside the log (out/vr/<stamp>.trace, the
# log's stem), after the caller's options; --no-trace leaves it out.
if(NOT _cmd MATCHES " --vr-move hand --trace [^ ]*/out/vr/[0-9][0-9][0-9][0-9][0-9][0-9][0-9][0-9]-[0-9][0-9][0-9][0-9][0-9][0-9]\\.trace$")
    message(FATAL_ERROR "trace: the command '${_cmd}' lacks --trace <root>/out/vr/<stamp>.trace at its end")
endif()
dry_run("no trace" 0 "XR_RUNTIME_JSON=${WORK_DIR}/active_runtime.json" "${SCRIPT}" --build-dir "${BUILD_DIR}" --dry-run --no-trace
    "${WORK_DIR}/world.db")
if(NOT RUN_TEXT MATCHES "vr_view.sh: command:[^\n]* --vr " OR RUN_TEXT MATCHES " --trace ")
    message(FATAL_ERROR "trace: --no-trace must leave --trace out: ${RUN_TEXT}")
endif()
find_program(_smi nvidia-smi)
string(FIND "${_cmd}" "__NV_PRIME_RENDER_OFFLOAD=1 __GLX_VENDOR_LIBRARY_NAME=nvidia __VK_LAYER_NV_optimus=NVIDIA_only" _nv)
if(_smi AND _nv LESS 0)
    message(FATAL_ERROR "T108 nvidia-smi exists but the command lacks the NVIDIA variables")
elseif(NOT _smi AND NOT _nv LESS 0)
    message(FATAL_ERROR "T108 no nvidia-smi but the command has the NVIDIA variables")
endif()

if(_git)
    execute_process(COMMAND "${_git}" -C "${SOURCE_DIR}" status --porcelain OUTPUT_VARIABLE _status_after ERROR_QUIET)
    if(NOT _status_before STREQUAL _status_after)
        message(FATAL_ERROR "T108 the source tree changed:\nbefore:\n${_status_before}\nafter:\n${_status_after}")
    endif()
endif()
message("vr script check: all cases passed")
