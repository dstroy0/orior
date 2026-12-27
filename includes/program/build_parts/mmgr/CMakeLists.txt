# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#
# MMgr's modules of the host, for the programs that library.sh builds. MMGR_FOLDER and EMBEDDED_TYPES_FOLDER name the
# checkouts of the program. The owner queue has room for every owner that a program registers. The link time optimization
# takes the flags that library.sh passes, which the whole link of the program reads.

cmake_minimum_required(VERSION 3.16)
project(mmgr-host C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(MMGR_BUILD_TESTS OFF)
set(MMGR_LTO OFF)
add_compile_definitions(MMGR_CARCER_OWNERS=1024u MMGR_CARCER_REGIONS=16u MMGR_CARCER_REGION_BYTES=4194304u MMGR_CARCER_LARGE_REGION_BYTES=68157440u)
set(FETCHCONTENT_SOURCE_DIR_EMBEDDED_TYPES "${EMBEDDED_TYPES_FOLDER}")
add_subdirectory("${MMGR_FOLDER}" deps/mmgr)
get_property(MMGR_HOST_MODULES GLOBAL PROPERTY MMGR_TARGETS_host)
add_custom_target(mmgr_host_modules)
foreach(module ${MMGR_HOST_MODULES})
    get_target_property(kind ${module} TYPE)
    if(NOT kind STREQUAL "INTERFACE_LIBRARY")
        add_dependencies(mmgr_host_modules ${module})
    endif()
endforeach()
