# Compile only chosen detectors:  cmake .. -DDETECTORS=LISA,FRS
#
# The default, ALL, leaves every source list and LinkDef untouched.
#
# A source file belongs to the detector whose folder it is in (c4data/<x>Data,
# c4source/<x>, analysis/online/<x>, analysis/nearline/<x>). What it needs from
# other detectors is read from its #include lines, so there is no list to keep
# up to date when a file is added.

set(DETECTORS "ALL" CACHE STRING
    "Detectors to compile, separated by commas (for example LISA,FRS), or ALL")

set(KNOWN_DETECTORS
    aida bb7 beammonitor bgo bplast degas fatima fimp frs germanium lisa mcp stefan)

# Detector that owns a file, or "" for shared code.
function(detector_of_file FILE OUT)
    set(${OUT} "" PARENT_SCOPE)
    foreach(_det IN LISTS KNOWN_DETECTORS)
        if("${FILE}" MATCHES "(c4data/${_det}Data|c4source/${_det}|analysis/(online|nearline)/${_det})/")
            set(${OUT} "${_det}" PARENT_SCOPE)
            return()
        endif()
    endforeach()
endfunction()

# Detectors that a .cxx file and its header use, following includes between
# correlation classes.
function(detectors_needed_by_file FILE OUT)
    string(REGEX REPLACE "\\.cxx$" "" _stem "${FILE}")
    set(_todo "${_stem}")
    set(_done "")
    set(_needs "")
    while(_todo)
        list(GET _todo 0 _stem)
        list(REMOVE_AT _todo 0)
        list(APPEND _done "${_stem}")
        detector_of_file("${_stem}" _own)
        list(APPEND _needs ${_own})
        foreach(_f "${_stem}.cxx" "${_stem}.h")
            if(NOT EXISTS "${_f}")
                continue()
            endif()
            file(STRINGS "${_f}" _lines REGEX "^[ \t]*#[ \t]*include[ \t]*[\"<]")
            foreach(_line IN LISTS _lines)
                string(REGEX REPLACE ".*[\"</]([^\"</>]+)[\">].*" "\\1" _name "${_line}")
                get_property(_path GLOBAL PROPERTY "DETECTOR_HEADER_${_name}")
                if(NOT _path)
                    continue()
                endif()
                detector_of_file("${_path}" _det)
                list(APPEND _needs ${_det})
                if("${_path}" MATCHES "/correlations/")
                    string(REGEX REPLACE "\\.h$" "" _next "${_path}")
                    if(NOT _next IN_LIST _done)
                        list(APPEND _todo "${_next}")
                    endif()
                endif()
            endforeach()
        endforeach()
    endwhile()
    if(_needs)
        list(REMOVE_DUPLICATES _needs)
    endif()
    set(${OUT} "${_needs}" PARENT_SCOPE)
endfunction()

string(TOLOWER "${DETECTORS}" _wanted_detectors)
string(REGEX REPLACE "[ ,;]+" ";" _wanted_detectors "${_wanted_detectors}")

if("${_wanted_detectors}" STREQUAL "all")
    set(SELECTED_DETECTORS "${KNOWN_DETECTORS}")
else()
    foreach(_det IN LISTS _wanted_detectors)
        if(NOT _det IN_LIST KNOWN_DETECTORS)
            string(TOUPPER "${KNOWN_DETECTORS}" _names)
            string(REPLACE ";" ", " _names "${_names}")
            message(FATAL_ERROR "DETECTORS: unknown detector \"${_det}\". Choose from: ${_names}, or ALL.")
        endif()
    endforeach()

    file(GLOB_RECURSE _headers
        "${CMAKE_SOURCE_DIR}/c4data/*.h" "${CMAKE_SOURCE_DIR}/c4source/*.h" "${CMAKE_SOURCE_DIR}/analysis/*.h")
    foreach(_h IN LISTS _headers)
        get_filename_component(_name "${_h}" NAME)
        set_property(GLOBAL PROPERTY "DETECTOR_HEADER_${_name}" "${_h}")
    endforeach()

    # Add whatever the chosen detectors themselves need.
    set(SELECTED_DETECTORS "")
    set(_todo ${_wanted_detectors})
    while(_todo)
        list(GET _todo 0 _det)
        list(REMOVE_AT _todo 0)
        if(_det IN_LIST SELECTED_DETECTORS)
            continue()
        endif()
        list(APPEND SELECTED_DETECTORS "${_det}")
        file(GLOB _files
            "${CMAKE_SOURCE_DIR}/c4data/${_det}Data/*.cxx" "${CMAKE_SOURCE_DIR}/c4source/${_det}/*.cxx"
            "${CMAKE_SOURCE_DIR}/analysis/online/${_det}/*.cxx" "${CMAKE_SOURCE_DIR}/analysis/nearline/${_det}/*.cxx")
        # LisaCal2Hit combines LISA with the FRS. LISA alone works without it.
        list(FILTER _files EXCLUDE REGEX "/LisaCal2Hit\\.cxx$")
        foreach(_f IN LISTS _files)
            detectors_needed_by_file("${_f}" _needs)
            foreach(_n IN LISTS _needs)
                if(NOT _n IN_LIST SELECTED_DETECTORS AND NOT _n IN_LIST _todo)
                    message(STATUS "DETECTORS: ${_det} also needs ${_n}")
                    list(APPEND _todo "${_n}")
                endif()
            endforeach()
        endforeach()
    endwhile()
    string(TOUPPER "${SELECTED_DETECTORS}" _names)
    string(REPLACE ";" ", " _names "${_names}")
    message(STATUS "Compiling only: ${_names}, and the correlations between them")
endif()

# Remove the sources of detectors that were not chosen from a list.
macro(select_sources LIST_NAME)
    if(NOT "${_wanted_detectors}" STREQUAL "all")
        set(_kept "")
        foreach(_src IN LISTS ${LIST_NAME})
            get_filename_component(_abs "${_src}" ABSOLUTE)
            if("${_abs}" MATCHES "\\.h$")
                detector_of_file("${_abs}" _needs)
            else()
                detectors_needed_by_file("${_abs}" _needs)
            endif()
            set(_keep TRUE)
            foreach(_n IN LISTS _needs)
                if(NOT _n IN_LIST SELECTED_DETECTORS)
                    set(_keep FALSE)
                endif()
            endforeach()
            if(_keep)
                list(APPEND _kept "${_src}")
            endif()
        endforeach()
        set(${LIST_NAME} "${_kept}")
    endif()
endmacro()

# Some headers (FrsRaw2Cal.h) use FairTask without including it, and only work
# in a full build because another detector's header comes first. For a partial
# build, put FairTask.h first in the list given to the ROOT dictionary.
macro(select_first_header LIST_NAME)
    if(NOT "${_wanted_detectors}" STREQUAL "all")
        if(NOT EXISTS "${CMAKE_BINARY_DIR}/PartialBuild.h")
            file(WRITE "${CMAKE_BINARY_DIR}/PartialBuild.h" "#pragma once\n#include \"FairTask.h\"\n")
        endif()
        list(INSERT ${LIST_NAME} 0 "${CMAKE_BINARY_DIR}/PartialBuild.h")
    endif()
endmacro()

# The ROOT dictionaries list the classes of the chosen detectors, but a change of
# that list alone doesn't make them out of date. Delete them when the choice
# differs from the last one in this build folder, so that they are made again.
set(_selection "${SELECTED_DETECTORS}")
list(SORT _selection)
if("${_wanted_detectors}" STREQUAL "all")
    set(_selection "all")
endif()
set(_last_selection "${LAST_SELECTED_DETECTORS}")
if(NOT _last_selection)
    # Folder last configured before the choice was recorded, or a new one.
    if(EXISTS "${CMAKE_BINARY_DIR}/PartialBuild.h")
        set(_last_selection "unknown")
    else()
        set(_last_selection "all")
    endif()
endif()
if(NOT "${_selection}" STREQUAL "${_last_selection}")
    file(GLOB _dictionaries
        "${CMAKE_BINARY_DIR}/c4data/G__*Dict.cxx" "${CMAKE_BINARY_DIR}/c4source/G__*Dict.cxx"
        "${CMAKE_BINARY_DIR}/analysis/G__*Dict.cxx")
    if(_dictionaries)
        message(STATUS "DETECTORS changed: the ROOT dictionaries will be generated again")
        file(REMOVE ${_dictionaries})
    endif()
endif()
set(LAST_SELECTED_DETECTORS "${_selection}" CACHE INTERNAL "Detectors chosen last time")
