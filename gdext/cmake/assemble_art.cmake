# Assembles the art tree of UNMAPPED_ART_SOURCE=fetched under the build tree.
#
#   cmake -DASSETS_SRC=<repo>/game/assets -DART_DIR=<build>/art
#         "-DARCHIVES=<set>=<installed folder>|<set>=..." -P assemble_art.cmake
#
# ART_DIR gets, for every set: the files directly in ASSETS_SRC/<set>/
# (manifest.toml, licence texts, .gdignore) copied, and one link per
# sub-folder of the installed archive (<folder>/<set>/*). Files directly in
# ASSETS_SRC (CREDITS.txt) are copied. Links: symbolic links, on Windows
# directory junctions. Nothing is written into the checkout or the install.

cmake_minimum_required(VERSION 3.25)
if(NOT ASSETS_SRC OR NOT ART_DIR OR NOT ARCHIVES)
    message(FATAL_ERROR "assemble_art.cmake: ASSETS_SRC, ART_DIR and ARCHIVES are required")
endif()

file(GLOB _top LIST_DIRECTORIES false RELATIVE "${ASSETS_SRC}" "${ASSETS_SRC}/*")
foreach(_f IN LISTS _top)
    file(MAKE_DIRECTORY "${ART_DIR}")
    file(COPY_FILE "${ASSETS_SRC}/${_f}" "${ART_DIR}/${_f}" ONLY_IF_DIFFERENT)
endforeach()

string(REPLACE "|" ";" ARCHIVES "${ARCHIVES}")
foreach(_pair IN LISTS ARCHIVES)
    string(REGEX MATCH "^([^=]+)=(.*)$" _m "${_pair}")
    set(_set "${CMAKE_MATCH_1}")
    set(_inst "${CMAKE_MATCH_2}/${_set}")
    if(NOT IS_DIRECTORY "${_inst}")
        message(FATAL_ERROR "assemble_art.cmake: ${_inst} is missing; run tools/ci/fetch-art.sh")
    endif()
    file(MAKE_DIRECTORY "${ART_DIR}/${_set}")
    file(GLOB _own LIST_DIRECTORIES false RELATIVE "${ASSETS_SRC}/${_set}" "${ASSETS_SRC}/${_set}/*" "${ASSETS_SRC}/${_set}/.gdignore")
    list(REMOVE_DUPLICATES _own)
    foreach(_f IN LISTS _own)
        file(COPY_FILE "${ASSETS_SRC}/${_set}/${_f}" "${ART_DIR}/${_set}/${_f}" ONLY_IF_DIFFERENT)
    endforeach()
    file(GLOB _subs LIST_DIRECTORIES true RELATIVE "${_inst}" "${_inst}/*")
    foreach(_d IN LISTS _subs)
        set(_dst "${ART_DIR}/${_set}/${_d}")
        set(_src "${_inst}/${_d}")
        if(EXISTS "${_dst}")
            file(REAL_PATH "${_dst}" _real)
            file(REAL_PATH "${_src}" _want)
            if(_real STREQUAL _want)
                continue()
            endif()
        endif()
        if(WIN32 AND IS_DIRECTORY "${_dst}")
            file(TO_NATIVE_PATH "${_dst}" _n)
            execute_process(COMMAND "$ENV{ComSpec}" /c rmdir "${_n}" OUTPUT_QUIET ERROR_QUIET)
        else()
            file(REMOVE "${_dst}")
        endif()
        if(WIN32)
            file(TO_NATIVE_PATH "${_dst}" _nd)
            file(TO_NATIVE_PATH "${_src}" _ns)
            execute_process(COMMAND "$ENV{ComSpec}" /c mklink /J "${_nd}" "${_ns}" OUTPUT_QUIET RESULT_VARIABLE _rc)
            if(NOT _rc EQUAL 0)
                message(FATAL_ERROR "assemble_art.cmake: cannot link ${_dst}")
            endif()
        else()
            file(CREATE_LINK "${_src}" "${_dst}" SYMBOLIC)
        endif()
    endforeach()
endforeach()
