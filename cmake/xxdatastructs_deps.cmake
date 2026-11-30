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

set(XXFC_ENABLE_STREAM_DATASTRUCTS ON)
set(XXFC_ENABLE_STREAM_IMPORT OFF)
set(XXFC_ENABLE_STREAM_EXPORT OFF)
set(XXFC_ENABLE_STREAM_RESOURCES OFF)
set(XXFC_ENABLE_STREAM_METADATA OFF)
set(XXFC_ENABLE_STREAM_SYMBOLS OFF)

set(FETCHCONTENT_FULLY_DISCONNECTED ON CACHE BOOL "Do not download dependencies" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "Build xxfclib as a static library" FORCE)
set(XXFC_BUILD_BOTH OFF CACHE BOOL "Build only the selected linkage" FORCE)
set(XXFC_BUILD_PROFILE full CACHE STRING "Build the complete xxfclib source profile" FORCE)
set(XXFC_BUILD_DIE_ENGINE OFF CACHE BOOL "Do not build the separate static DIE engine" FORCE)
set(XXFC_BUILD_NFD_ENGINE OFF CACHE BOOL "Do not build the separate NFD engine" FORCE)
set(XXFC_STATIC_NO_CRT OFF CACHE BOOL "Hosted C runtime" FORCE)
set(XXFC_SHARED_NO_CRT OFF CACHE BOOL "Hosted C runtime" FORCE)
set(XXFC_BUILD_TESTS OFF CACHE BOOL "Build xxfclib tests" FORCE)
set(XXFC_BUILD_DISASM_TESTS OFF CACHE BOOL "Build xxfclib disassembly tests" FORCE)
set(XXFC_BUILD_SCAN_TESTS OFF CACHE BOOL "Build xxfclib scan tests" FORCE)
set(XXFC_BUILD_SAMPLES OFF CACHE BOOL "Build xxfclib samples" FORCE)
add_subdirectory("${XXDATASTRUCTS_XXFCLIB_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/deps/xxfclib" EXCLUDE_FROM_ALL)
if(NOT TARGET xxfclib::xxfclib)
    message(FATAL_ERROR "xxdatastructs requires xxfclib::xxfclib")
endif()
