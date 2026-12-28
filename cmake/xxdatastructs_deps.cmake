# Copyright (c) 2026 hors<horsicq@gmail.com>. SPDX-License-Identifier: MIT
# Adds the full-profile xxfclib that xxdatastructs needs (the scripts run in
# its JS engine and call its readers), unless a parent already did. A parent
# that adds xxfclib itself must keep XXFC_ENABLE_STREAM_DATASTRUCTS ON and the
# full profile.
if(TARGET xxfclib::xxfclib OR TARGET ${XXDATASTRUCTS_XXFCLIB_TARGET})
    return()
endif()

get_filename_component(_xxds_default_xxfclib "${CMAKE_CURRENT_LIST_DIR}/../../xxfclib" ABSOLUTE)
set(XXDATASTRUCTS_XXFCLIB_SOURCE_DIR "${_xxds_default_xxfclib}" CACHE PATH "xxfclib source checkout used by xxdatastructs")
unset(_xxds_default_xxfclib)
if(NOT EXISTS "${XXDATASTRUCTS_XXFCLIB_SOURCE_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "xxdatastructs: xxfclib not found; set XXDATASTRUCTS_XXFCLIB_SOURCE_DIR")
endif()

function(_xxds_add_xxfclib)
    # xxfclib annotates an existing profile cache entry with its own choices.
    # Keep the host's choices. Clearing an initially unset STRINGS property
    # preserves its empty value, although CMake then reports its SET flag true.
    set(_xxds_had_profile_cache FALSE)
    if(DEFINED CACHE{XXFC_BUILD_PROFILE})
        set(_xxds_had_profile_cache TRUE)
        get_property(_xxds_profile_strings_set CACHE XXFC_BUILD_PROFILE PROPERTY STRINGS SET)
        get_property(_xxds_profile_strings CACHE XXFC_BUILD_PROFILE PROPERTY STRINGS)
    endif()

    set(XXFC_ENABLE_STREAM_DATASTRUCTS ON)
    set(XXFC_ENABLE_STREAM_IMPORT OFF)
    set(XXFC_ENABLE_STREAM_EXPORT OFF)
    set(XXFC_ENABLE_STREAM_RESOURCES OFF)
    set(XXFC_ENABLE_STREAM_METADATA OFF)
    set(XXFC_ENABLE_STREAM_SYMBOLS OFF)
    set(FETCHCONTENT_FULLY_DISCONNECTED ON)
    set(BUILD_SHARED_LIBS OFF)
    set(XXFC_BUILD_BOTH OFF)
    set(XXFC_BUILD_PROFILE full)
    set(XXFC_BUILD_DIE_ENGINE OFF)
    set(XXFC_BUILD_NFD_ENGINE OFF)
    set(XXFC_STATIC_NO_CRT OFF)
    set(XXFC_SHARED_NO_CRT OFF)
    set(XXFC_BUILD_TESTS OFF)
    set(XXFC_BUILD_DISASM_TESTS OFF)
    set(XXFC_BUILD_SCAN_TESTS OFF)
    set(XXFC_BUILD_SAMPLES OFF)
    add_subdirectory("${XXDATASTRUCTS_XXFCLIB_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/deps/xxfclib" EXCLUDE_FROM_ALL)

    if(_xxds_had_profile_cache)
        if(_xxds_profile_strings_set)
            set_property(CACHE XXFC_BUILD_PROFILE PROPERTY STRINGS "${_xxds_profile_strings}")
        else()
            set_property(CACHE XXFC_BUILD_PROFILE PROPERTY STRINGS)
        endif()
    endif()
endfunction()
_xxds_add_xxfclib()
if(NOT TARGET xxfclib::xxfclib)
    message(FATAL_ERROR "xxdatastructs requires xxfclib::xxfclib")
endif()
