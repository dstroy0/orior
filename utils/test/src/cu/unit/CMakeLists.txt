# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#
# Every source's thin wrapper built by nvcc, one object library a wrapper named wrap_<source>. Each takes the include path and
# settings src/build_engine.sh uses for the engine's sources. `harness.py cu build` configures and builds this.

cmake_minimum_required(VERSION 3.18)

get_filename_component(ORIOR_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../../.." ABSOLUTE)
set(ORIOR_CU "${ORIOR_ROOT}/src/cu")
# the second tree of sources, the includes at the top of the tree, and the folder its wrappers and suites are in
set(ORIOR_INCLUDES "${ORIOR_ROOT}/includes")
set(ORIOR_DEPS "${ORIOR_ROOT}/deps")
set(ORIOR_INCLUDES_UNIT "${ORIOR_ROOT}/utils/test/includes/unit")

# nvcc's host compiler on Windows is MSVC's cl.exe, which harness.py names, and nvcc finds its headers and libraries from it
if(ORIOR_CU_HOST)
    set(CMAKE_CUDA_HOST_COMPILER "${ORIOR_CU_HOST}")
    set(CMAKE_C_COMPILER "${ORIOR_CU_HOST}")
    set(CMAKE_CXX_COMPILER "${ORIOR_CU_HOST}")
endif()
# nvcc is CMAKE_CUDA_COMPILER, which harness.py passes as this tree's imp finds it
project(orior_cu_unit LANGUAGES C CXX CUDA)

# C++17, as the sources build, and on Windows C++20. The MSVC front end of nvcc accepts the designated initializers of MMgr's
# headers from C++20, where GCC accepts them as an extension
if(WIN32)
    set(CMAKE_CUDA_STANDARD 20)
else()
    set(CMAKE_CUDA_STANDARD 17)
endif()
set(CMAKE_CUDA_STANDARD_REQUIRED ON)
if(NOT DEFINED CMAKE_CUDA_ARCHITECTURES)
    set(CMAKE_CUDA_ARCHITECTURES native)
endif()

# Every folder under src/cu and includes with a header. A source reaches MMgr and embedded_types, under deps, from their
# include and src folders. Then the top of the tree, which a wrapper names its source from
file(GLOB_RECURSE ORIOR_CU_HEADERS "${ORIOR_CU}/*.h" "${ORIOR_CU}/*.cuh" "${ORIOR_CU}/*.hpp"
     "${ORIOR_INCLUDES}/*.h" "${ORIOR_INCLUDES}/*.cuh" "${ORIOR_INCLUDES}/*.hpp")
set(ORIOR_CU_INCLUDES "${ORIOR_ROOT}" "${ORIOR_CU}" "${ORIOR_INCLUDES}")
# the headers of each dep, by their path under its includes and by their name alone
foreach(dep base window arto tessera)
    file(GLOB_RECURSE ORIOR_DEP_HEADERS "${ORIOR_DEPS}/${dep}/includes/*.h" "${ORIOR_DEPS}/${dep}/includes/*.cuh")
    list(APPEND ORIOR_CU_INCLUDES "${ORIOR_DEPS}/${dep}/includes")
    list(APPEND ORIOR_CU_HEADERS ${ORIOR_DEP_HEADERS})
endforeach()
foreach(header ${ORIOR_CU_HEADERS})
    get_filename_component(folder "${header}" DIRECTORY)
    list(APPEND ORIOR_CU_INCLUDES "${folder}")
endforeach()
list(REMOVE_DUPLICATES ORIOR_CU_INCLUDES)
list(APPEND ORIOR_CU_INCLUDES "${ORIOR_DEPS}/mmgr/include" "${ORIOR_DEPS}/mmgr/src" "${ORIOR_DEPS}/embedded_types/include")

set(ORIOR_CU_DEFINES BODY_OVERLAP_BUILD_DLL=1 HEAVIEST_MATCHING_BUILD_DLL=1 SHIFT_AGREEMENT_BUILD_DLL=1
    MMGR_ENABLE_DMA=0 MMGR_ENABLE_EXTRAM=0 MMGR_ALIGN_BYTES=32
    MMGR_CARCER_REGIONS=16u MMGR_CARCER_REGION_BYTES=4194304u MMGR_CARCER_LARGE_REGION_BYTES=68157440u)
set(ORIOR_CU_OPTIONS -fmad=false)
# MMgr's tables are in device memory in the device pass, and each table holds the address of a function of another unit.
# Separable compilation keeps that address for the device link, as -rdc=true does in src/build_engine.sh
# the CUDA toolkit's headers refuse MSVC's traditional preprocessor
if(MSVC)
    list(APPEND ORIOR_CU_OPTIONS "SHELL:-Xcompiler /Zc:preprocessor")
endif()

file(GLOB_RECURSE ORIOR_CU_WRAPPERS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*_wrap.cu" "${ORIOR_INCLUDES_UNIT}/*_wrap.cu")
foreach(wrapper ${ORIOR_CU_WRAPPERS})
    get_filename_component(name "${wrapper}" NAME)
    string(REGEX REPLACE "_wrap\\.cu$" "" name "${name}")
    add_library(wrap_${name} OBJECT "${wrapper}")
    target_include_directories(wrap_${name} PRIVATE ${ORIOR_CU_INCLUDES})
    target_compile_definitions(wrap_${name} PRIVATE ${ORIOR_CU_DEFINES})
    target_compile_options(wrap_${name} PRIVATE ${ORIOR_CU_OPTIONS})
    set_target_properties(wrap_${name} PROPERTIES CUDA_SEPARABLE_COMPILATION ON)
endforeach()

# Unity from the clone harness.py makes under build/unity, built as C with C11's noreturn. A suite compiled as C++ uses the
# noreturn form Unity's header chooses for C++
set(ORIOR_UNITY "${ORIOR_ROOT}/build/unity/src")
add_library(cu_unity STATIC "${ORIOR_UNITY}/unity.c")
target_include_directories(cu_unity PUBLIC "${ORIOR_UNITY}")
target_compile_definitions(cu_unity PUBLIC UNITY_INCLUDE_DOUBLE)
target_compile_definitions(cu_unity PRIVATE UNITY_NORETURN=_Noreturn)
set_property(TARGET cu_unity PROPERTY C_STANDARD 11)

# MMgr's modules, which a source reaches through their tables, from MMgr's own build in deps/mmgr. That build matches
# what src/cu configures, with the suites' settings of MMgr. Each device module compiles in both passes of nvcc. It thus gives
# the same functions to the host link and to the device link
set(MMGR_BUILD_TESTS OFF)
set(MMGR_LTO OFF)
set(MMGR_DEVICE ON)
set(FETCHCONTENT_SOURCE_DIR_EMBEDDED_TYPES "${ORIOR_DEPS}/embedded_types")
set(ORIOR_CU_MMGR_DEFINES ${ORIOR_CU_DEFINES})
list(FILTER ORIOR_CU_MMGR_DEFINES INCLUDE REGEX "^MMGR_")
add_compile_definitions(${ORIOR_CU_MMGR_DEFINES})
add_subdirectory("${ORIOR_DEPS}/mmgr" deps/mmgr EXCLUDE_FROM_ALL)
get_property(ORIOR_CU_MMGR_MODULES GLOBAL PROPERTY MMGR_TARGETS_device)

# A suite is a folder test_<source> that holds test_<source>.cu, which includes the source's wrapper, and the generated unity_runner.cu
file(GLOB_RECURSE ORIOR_CU_SUITES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/test_*.cu" "${ORIOR_INCLUDES_UNIT}/test_*.cu")
foreach(suite ${ORIOR_CU_SUITES})
    get_filename_component(name "${suite}" NAME_WE)
    get_filename_component(folder "${suite}" DIRECTORY)
    # suite_device_hooks.cu gives the device pass its hooks. MMgr's host_wait.c gives the host pass its hooks, as each device
    # suite of MMgr links it
    add_executable(${name} "${suite}" "${folder}/unity_runner.cu" "${CMAKE_CURRENT_SOURCE_DIR}/suite_device_hooks.cu"
                   "${ORIOR_DEPS}/mmgr/test/support/host_wait.c")
    target_include_directories(${name} PRIVATE ${ORIOR_CU_INCLUDES} "${CMAKE_CURRENT_SOURCE_DIR}" "${ORIOR_INCLUDES_UNIT}"
                               "${ORIOR_DEPS}/mmgr/test/support")
    target_compile_definitions(${name} PRIVATE ${ORIOR_CU_DEFINES})
    target_compile_options(${name} PRIVATE "$<$<COMPILE_LANGUAGE:CUDA>:${ORIOR_CU_OPTIONS}>")
    target_link_libraries(${name} PRIVATE cu_unity ${ORIOR_CU_MMGR_MODULES})
    # the address wait of host_wait.c on Windows
    if(WIN32)
        target_link_libraries(${name} PRIVATE synchronization)
    endif()
    set_target_properties(${name} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/suites"
                          CUDA_SEPARABLE_COMPILATION ON CUDA_RESOLVE_DEVICE_SYMBOLS ON)
endforeach()
