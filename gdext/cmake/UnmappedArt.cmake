# Where the art comes from (docs/handoff-art-archives.md, gdext/README.md,
# "Art archives"). Included by gdext/CMakeLists.txt.
#
#   UNMAPPED_ART_SOURCE  fetched (default; the art has left the repository):
#                        checkout: game/assets/ of the checkout (holds only the
#                          manifests now; for a branch that still has the art).
#                        fetched: the archives of tools/ci/art-archives.pin,
#                          installed by tools/ci/fetch-art.sh under
#                          UNMAPPED_ART_ROOT; the manifests, licence texts and
#                          CREDITS.txt still come from game/assets/.
#   UNMAPPED_ART_ROOT    folder the fetch script installs into (default
#                          ~/.cache/the-unmapped/assets, %LOCALAPPDATA%\...).
#
# Sets UNMAPPED_ART_DIR: the folder whose terrain/, vegetation/, rock/ and
# CREDITS.txt the tests read and the run copy links as assets/. In fetched
# mode it is <build>/art, a tree of real files and links assembled by
# assemble_art.cmake (now, and after every build of the extension). The build
# never downloads anything: a missing archive stops configure with the command
# to run.

set(UNMAPPED_ART_SOURCE "fetched" CACHE STRING
    "Where the art comes from: checkout (game/assets/) or fetched (tools/ci/fetch-art.sh)")
set_property(CACHE UNMAPPED_ART_SOURCE PROPERTY STRINGS fetched checkout)

if(WIN32)
    set(_art_root_default "$ENV{LOCALAPPDATA}/the-unmapped/assets")
else()
    set(_art_root_default "$ENV{HOME}/.cache/the-unmapped/assets")
endif()
set(UNMAPPED_ART_ROOT "${_art_root_default}" CACHE PATH "Folder tools/ci/fetch-art.sh installs the art archives into")

set(UNMAPPED_ART_PIN "${PROJECT_SOURCE_DIR}/tools/ci/art-archives.pin")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${UNMAPPED_ART_PIN}")

if(UNMAPPED_ART_SOURCE STREQUAL "checkout")
    set(UNMAPPED_ART_DIR "${PROJECT_SOURCE_DIR}/game/assets")
    set(UNMAPPED_ART_ARCHIVES "")
elseif(UNMAPPED_ART_SOURCE STREQUAL "fetched")
    file(STRINGS "${UNMAPPED_ART_PIN}" _art_lines REGEX "^[a-z]")
    set(UNMAPPED_ART_ARCHIVES "")
    set(_art_missing "")
    foreach(_line IN LISTS _art_lines)
        string(REGEX REPLACE "[ \t\r]+" ";" _f "${_line}")
        list(GET _f 0 _set)
        list(GET _f 1 _ver)
        set(_dir "${UNMAPPED_ART_ROOT}/${_set}-v${_ver}")
        if(NOT EXISTS "${_dir}/SHA512SUMS")
            string(APPEND _art_missing "  ${_set} v${_ver}: ${_dir}\n")
        endif()
        list(APPEND UNMAPPED_ART_ARCHIVES "${_set}=${_dir}")
    endforeach()
    if(_art_missing)
        message(FATAL_ERROR
            "UNMAPPED_ART_SOURCE=fetched, but these art archives are not installed:\n${_art_missing}"
            "Install them with tools/ci/fetch-art.sh (add --art-dir <dir> and -DUNMAPPED_ART_ROOT=<dir> for another "
            "folder; --from <folder> to use archive files you already have), or configure with "
            "-DUNMAPPED_ART_SOURCE=checkout to use game/assets/. The build itself never downloads.")
    endif()
    set(UNMAPPED_ART_DIR "${CMAKE_BINARY_DIR}/art")
    # "|" separates the pairs: a ";" would be split again when the command line is expanded.
    string(REPLACE ";" "|" _art_arg "${UNMAPPED_ART_ARCHIVES}")
    set(UNMAPPED_ART_ASSEMBLE
        "${CMAKE_COMMAND}" "-DASSETS_SRC=${PROJECT_SOURCE_DIR}/game/assets" "-DART_DIR=${UNMAPPED_ART_DIR}"
        "-DARCHIVES=${_art_arg}" -P "${CMAKE_CURRENT_LIST_DIR}/assemble_art.cmake")
    execute_process(COMMAND ${UNMAPPED_ART_ASSEMBLE} RESULT_VARIABLE _art_rc ERROR_VARIABLE _art_err)
    if(NOT _art_rc EQUAL 0)
        message(FATAL_ERROR "assembling the art tree failed: ${_art_err}")
    endif()
else()
    message(FATAL_ERROR "UNMAPPED_ART_SOURCE must be checkout or fetched, not '${UNMAPPED_ART_SOURCE}'")
endif()
message(STATUS "gdext: art from ${UNMAPPED_ART_SOURCE}: ${UNMAPPED_ART_DIR}")
