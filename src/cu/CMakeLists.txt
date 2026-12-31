# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#
# The C implementation of the engine. It needs a C11 compiler: no ESP-IDF, no
# device toolchain, no Python, and nothing from the vendored library.

cmake_minimum_required(VERSION 3.16)
project(orior-engine C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

set(SIFT_WARNINGS $<$<C_COMPILER_ID:GNU,Clang>:-O2 -Wall -Wextra>)

# the repository's root, two above this file: utils/bench/, utils/test/engine/ and LICENSES/ lie there
if(NOT DEFINED ORIOR_ROOT)
    get_filename_component(ORIOR_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
endif()

# MMgr, built as orior builds it. Its suites run in its own runs, and embedded_types comes from the checkout of the tree.
# Its link time optimization is off.
# The owner queue has room for every owner that orior registers, the same room in MMgr's objects and
# orior's
set(MMGR_BUILD_TESTS OFF)
set(MMGR_LTO OFF)
add_compile_definitions(MMGR_CARCER_OWNERS=1024u MMGR_CARCER_REGIONS=16u MMGR_CARCER_REGION_BYTES=4194304u MMGR_CARCER_LARGE_REGION_BYTES=68157440u)
set(FETCHCONTENT_SOURCE_DIR_EMBEDDED_TYPES "${ORIOR_ROOT}/deps/embedded_types")
add_subdirectory("${ORIOR_ROOT}/deps/mmgr" deps/mmgr)

# An include names a header of orior or of a dep by its path under the folder includes
include_directories(${ORIOR_ROOT}/includes ${ORIOR_ROOT}/deps/export/includes ${ORIOR_ROOT}/deps/base/includes ${ORIOR_ROOT}/src/cu
    ${ORIOR_ROOT}/deps/arto/includes ${ORIOR_ROOT}/deps/tessera/includes)

# The platform of a program holds the pool, the owners and the calls into the system. The exact types and the engine
# take their cells from that pool. The lists here are the lists of deps/base/includes/platform/platform.sh. The target
# orior_platform_library is that platform with no main, for a library. The target orior_platform adds main and the process
# stage. Every executable links it and defines program_main
set(ORIOR_PLATFORM_EXPORT ${ORIOR_ROOT}/deps/export/includes/platform)
set(ORIOR_PLATFORM_BASE ${ORIOR_ROOT}/deps/base/includes/platform)
set(ORIOR_PLATFORM_LIBRARY_SOURCES ${ORIOR_PLATFORM_EXPORT}/platform_pool.c ${ORIOR_PLATFORM_EXPORT}/platform_file.c
    ${ORIOR_PLATFORM_EXPORT}/windows/platform_windows.c ${ORIOR_PLATFORM_EXPORT}/posix/platform_posix.c
    ${ORIOR_PLATFORM_EXPORT}/posix/linux/platform_linux.c ${ORIOR_PLATFORM_EXPORT}/posix/macos/platform_macos.c
    ${ORIOR_PLATFORM_EXPORT}/platform_shared.c
    ${ORIOR_PLATFORM_EXPORT}/posix/linux/linux_calls.c ${ORIOR_PLATFORM_EXPORT}/posix/linux/linux_process_calls.c
    ${ORIOR_PLATFORM_EXPORT}/posix/linux/linux_socket_calls.c ${ORIOR_PLATFORM_EXPORT}/posix/linux/linux_terminal_calls.c
    ${ORIOR_PLATFORM_EXPORT}/posix/macos/macos_calls.c
    ${ORIOR_PLATFORM_EXPORT}/posix/posix_kernel_shared.c ${ORIOR_PLATFORM_EXPORT}/posix/posix_zone.c
    ${ORIOR_PLATFORM_EXPORT}/posix/posix_resolver.c)
# The process stage is a set of objects, and the linker thus takes each of them. On Linux it adds the start of a program
# with no C library, and the four calls of memory that a compiler emits
set(ORIOR_PLATFORM_SOURCES ${ORIOR_PLATFORM_EXPORT}/platform_process.c)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    list(APPEND ORIOR_PLATFORM_SOURCES ${ORIOR_PLATFORM_EXPORT}/posix/linux/linux_runtime.c
        ${ORIOR_ROOT}/deps/mmgr/src/config/mmgr_string_shim.c)
    add_compile_options(-fno-math-errno -fno-stack-protector)
    if(CMAKE_SYSTEM_PROCESSOR STREQUAL "aarch64")
        add_compile_options(-mno-outline-atomics)
    endif()
endif()
add_library(orior_platform_library STATIC ${ORIOR_PLATFORM_LIBRARY_SOURCES})
target_include_directories(orior_platform_library PUBLIC ${ORIOR_PLATFORM_EXPORT} ${ORIOR_PLATFORM_BASE})
target_link_libraries(orior_platform_library PUBLIC mmgr_locus_carcerum_host mmgr_memoria_operor_host
    mmgr_cellularum_laboro_host mmgr_verba_scribo_host)
add_library(orior_platform OBJECT ${ORIOR_PLATFORM_SOURCES})
target_link_libraries(orior_platform PUBLIC orior_platform_library)
if(WIN32)
    target_link_libraries(orior_platform_library PUBLIC synchronization)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_options(orior_platform INTERFACE -nostdlib -static)
else()
    find_package(Threads REQUIRED)
    target_link_libraries(orior_platform_library PUBLIC Threads::Threads ${CMAKE_DL_LIBS})
endif()

# The member of a run (deps/base/includes/file_defs/qry/writer/qry_member.h). A target compiles it where it writes a file through
# the run's writer. It holds the calls, the run's shared memory and file for each system, and the reader of a query
# file
set(ORIOR_QRY_MEMBER_SOURCES ${ORIOR_ROOT}/deps/base/includes/file_defs/qry/writer/qry_member.c ${ORIOR_ROOT}/deps/base/includes/file_defs/qry/writer/qry_member_latest.c ${ORIOR_ROOT}/deps/base/includes/file_defs/qry/writer/qry_member_files.c
    ${ORIOR_ROOT}/deps/base/includes/file_defs/ksg/ksg_seal.c ${ORIOR_ROOT}/deps/export/includes/base/whole_file/whole_file.c
    ${ORIOR_PLATFORM_BASE}/windows/windows_qry_run.c ${ORIOR_PLATFORM_BASE}/posix/posix_qry_run.c
    ${ORIOR_ROOT}/deps/base/includes/file_defs/qry/qry_read.c)

set(ORIOR_EXACT_PORTABLE_SOURCES ${ORIOR_ROOT}/deps/export/includes/base/exact_types/integers/exact_integer_add.c
    ${ORIOR_ROOT}/deps/export/includes/base/exact_types/integers/exact_integer_limbs.c ${ORIOR_ROOT}/deps/export/includes/base/exact_types/integers/exact_integer_multiply.c
    ${ORIOR_ROOT}/deps/export/includes/base/exact_types/integers/exact_integer_divide.c ${ORIOR_ROOT}/deps/export/includes/base/exact_types/integers/exact_integer_gcd.c
    ${ORIOR_ROOT}/deps/base/includes/base/exact_types/integers/exact_integer_decimal.c ${ORIOR_ROOT}/deps/base/includes/base/exact_types/integers/exact_integer_hash.c
    ${ORIOR_ROOT}/deps/base/includes/base/exact_types/integers/exact_integer_line.c ${ORIOR_ROOT}/deps/base/includes/base/exact_types/integers/arm.c)
add_library(orior_exact_portable STATIC ${ORIOR_EXACT_PORTABLE_SOURCES})
target_include_directories(orior_exact_portable PUBLIC ${ORIOR_ROOT}/deps/export/includes/base/exact_types/integers ${ORIOR_ROOT}/deps/base/includes/base/exact_types/integers)
target_link_libraries(orior_exact_portable PUBLIC orior_platform_library)
target_compile_options(orior_exact_portable PRIVATE ${SIFT_WARNINGS})


set(ORIOR_EXACT_LIMBS "" CACHE STRING "Limbs per exact integer, a power of two from 1 to 32768")
set(ORIOR_EXACT_DIGITS "" CACHE STRING "Decimal digit floor the exact width must hold")
if(ORIOR_EXACT_LIMBS)
    target_compile_definitions(orior_exact_portable PUBLIC ORIOR_EXACT_LIMBS=${ORIOR_EXACT_LIMBS}u)
endif()
if(ORIOR_EXACT_DIGITS)
    target_compile_definitions(orior_exact_portable PUBLIC ORIOR_EXACT_DIGITS=${ORIOR_EXACT_DIGITS}u)
endif()

set(ORIOR_SOURCES ${ORIOR_ROOT}/includes/compute/instrument/orior/orior_core.c ${ORIOR_ROOT}/includes/compute/instrument/orior/orior_steer.c
    ${ORIOR_ROOT}/includes/compute/instrument/orior/orior_field.c ${ORIOR_ROOT}/includes/compute/instrument/orior/orior_steer_plan.c
    ${ORIOR_ROOT}/includes/compute/instrument/orior/orior_steer_count.c ${ORIOR_ROOT}/includes/compute/instrument/orior/scan.c)
set(ORIOR_DEFINES "")


include(CheckCCompilerFlag)
if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|i[3-6]86)$")
    list(APPEND ORIOR_SOURCES ${ORIOR_ROOT}/includes/compute/instrument/orior/scan_avx2.c)
    list(APPEND ORIOR_DEFINES ORIOR_STEER_HAVE_AVX2=1)
    if(MSVC)
        set_source_files_properties(${ORIOR_ROOT}/includes/compute/instrument/orior/scan_avx2.c PROPERTIES COMPILE_OPTIONS "/arch:AVX2")
    else()
        set_source_files_properties(${ORIOR_ROOT}/includes/compute/instrument/orior/scan_avx2.c PROPERTIES COMPILE_OPTIONS "-mavx2")
    endif()

    # AVX-512 on the GCC and Clang builds that accept the flags. MSVC's AVX-512 handling differs and
    # no machine here runs the arm. Its gate takes the same compilers as the gate of the exact avx512 arm
    # to and confirmed by utils/maint/engine/verify_arm_asm.sh.
    if(NOT MSVC)
        check_c_compiler_flag("-mavx512f -mavx512bw" ORIOR_STEER_CC_TAKES_AVX512)
        if(ORIOR_STEER_CC_TAKES_AVX512)
            list(APPEND ORIOR_SOURCES ${ORIOR_ROOT}/includes/compute/instrument/orior/scan_avx512.c)
            list(APPEND ORIOR_DEFINES ORIOR_STEER_HAVE_AVX512=1)
            set_source_files_properties(${ORIOR_ROOT}/includes/compute/instrument/orior/scan_avx512.c
                PROPERTIES COMPILE_OPTIONS "-mavx512f;-mavx512bw")
        endif()
    endif()
elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64|ARM64|armv[78].*)$")
    list(APPEND ORIOR_SOURCES ${ORIOR_ROOT}/includes/compute/instrument/orior/scan_neon.c)
    list(APPEND ORIOR_DEFINES ORIOR_STEER_HAVE_NEON=1)
    # NEON is part of the base aarch64 architecture and needs no flag there. A 32 bit ARM build does
    # need one, and asks for the softfp ABI's NEON.
    if(NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64|ARM64)$")
        set_source_files_properties(${ORIOR_ROOT}/includes/compute/instrument/orior/scan_neon.c PROPERTIES COMPILE_OPTIONS "-mfpu=neon")
    endif()

    # SVE on the aarch64 compilers that accept it. No part here has SVE. This is an unrun arm the
    # emission check reads, the same as the exact sve arm.
    if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64|ARM64)$")
        check_c_compiler_flag("-march=armv8.2-a+sve" ORIOR_STEER_CC_TAKES_SVE)
        if(ORIOR_STEER_CC_TAKES_SVE)
            list(APPEND ORIOR_SOURCES ${ORIOR_ROOT}/includes/compute/instrument/orior/scan_sve.c)
            list(APPEND ORIOR_DEFINES ORIOR_STEER_HAVE_SVE=1)
            set_source_files_properties(${ORIOR_ROOT}/includes/compute/instrument/orior/scan_sve.c
                PROPERTIES COMPILE_OPTIONS "-march=armv8.2-a+sve")
        endif()
    endif()
endif()


add_library(orior_kernel STATIC ${ORIOR_SOURCES})
target_include_directories(orior_kernel PUBLIC ${ORIOR_ROOT}/includes/compute/instrument/orior ${ORIOR_ROOT}/deps/export/includes/base/exact_types/integers ${ORIOR_ROOT}/deps/base/includes/base/exact_types/integers)
target_compile_definitions(orior_kernel PUBLIC ${ORIOR_DEFINES})
target_link_libraries(orior_kernel PUBLIC orior_exact_portable)
target_compile_options(orior_kernel PRIVATE $<$<COMPILE_LANGUAGE:C>:${SIFT_WARNINGS}>)

add_library(orior_kernel_counted STATIC ${ORIOR_SOURCES})
target_include_directories(orior_kernel_counted PUBLIC ${ORIOR_ROOT}/includes/compute/instrument/orior ${ORIOR_ROOT}/deps/export/includes/base/exact_types/integers ${ORIOR_ROOT}/deps/base/includes/base/exact_types/integers)
target_compile_definitions(orior_kernel_counted PUBLIC ${ORIOR_DEFINES}
    ORIOR_COUNT_READS=1)
target_link_libraries(orior_kernel_counted PUBLIC orior_exact_portable)
target_compile_options(orior_kernel_counted PRIVATE $<$<COMPILE_LANGUAGE:C>:${SIFT_WARNINGS}>)

# The shared libraries. The library orior_host holds the host arms of the kernel with the read counters, the exact
# integer sources and the platform with no main. The process that loads it runs the process stage. No static library has to be
# position independent. On Windows utils/test/includes/compute/instrument/orior/orior_probe.def names its exports.
# shift_agreement_host is shift_agreement.c alone.
add_library(orior_host SHARED ${ORIOR_SOURCES} ${ORIOR_EXACT_PORTABLE_SOURCES})
target_include_directories(orior_host PRIVATE ${ORIOR_ROOT}/includes/compute/instrument/orior ${ORIOR_ROOT}/deps/export/includes/base/exact_types/integers ${ORIOR_ROOT}/deps/base/includes/base/exact_types/integers)
target_link_libraries(orior_host PRIVATE orior_platform_library)
target_compile_definitions(orior_host PRIVATE ${ORIOR_DEFINES} ORIOR_COUNT_READS=1)
if(ORIOR_EXACT_LIMBS)
    target_compile_definitions(orior_host PRIVATE ORIOR_EXACT_LIMBS=${ORIOR_EXACT_LIMBS}u)
endif()
if(ORIOR_EXACT_DIGITS)
    target_compile_definitions(orior_host PRIVATE ORIOR_EXACT_DIGITS=${ORIOR_EXACT_DIGITS}u)
endif()
target_compile_options(orior_host PRIVATE $<$<COMPILE_LANGUAGE:C>:${SIFT_WARNINGS}>)
if(WIN32)
    target_sources(orior_host PRIVATE ${ORIOR_ROOT}/utils/test/includes/compute/instrument/orior/orior_probe.def)
endif()

add_library(shift_agreement_host SHARED engine/analysis/shift_agreement/shift_agreement.c)
target_include_directories(shift_agreement_host PRIVATE engine/analysis/shift_agreement ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(shift_agreement_host PRIVATE orior_platform_library)
target_compile_definitions(shift_agreement_host PRIVATE SHIFT_AGREEMENT_BUILD_DLL=1)
target_compile_options(shift_agreement_host PRIVATE $<$<COMPILE_LANGUAGE:C>:${SIFT_WARNINGS}>)

option(ORIOR_SKIP_CUDA "Do not look for a CUDA toolchain" OFF)

include(CheckLanguage)
if(NOT ORIOR_SKIP_CUDA)
    check_language(CUDA)
endif()

# check_language reads nvcc off the PATH, where the build scripts put the folder of the one that toolchain_where finds

set(ORIOR_RASTER_SOURCES engine/render/orior_raster.c engine/render/orior_raster_output.c ${ORIOR_QRY_MEMBER_SOURCES})
set(ORIOR_RASTER_DEFINES "")
if(CMAKE_CUDA_COMPILER)
    # The architecture of the first GPU of this machine, and 86 on a machine with no GPU, as src/build_engine.sh has it.
    # The word native gives an architecture there that platform_device.h does not know
    if(NOT DEFINED CMAKE_CUDA_ARCHITECTURES)
        execute_process(COMMAND nvidia-smi --query-gpu=compute_cap --format=csv,noheader
                        OUTPUT_VARIABLE ORIOR_COMPUTE_CAPS ERROR_QUIET)
        if(ORIOR_COMPUTE_CAPS MATCHES "^([0-9]+)[.]([0-9]+)")
            set(CMAKE_CUDA_ARCHITECTURES ${CMAKE_MATCH_1}${CMAKE_MATCH_2})
        else()
            set(CMAKE_CUDA_ARCHITECTURES 86)
        endif()
    endif()
    enable_language(CUDA)
    # C++17, and on Windows C++20: nvcc's MSVC front end accepts the designated initializers of MMgr's calls from C++20,
    # where GCC accepts them as an extension
    if(WIN32)
        set(CMAKE_CUDA_STANDARD 20)
    else()
        set(CMAKE_CUDA_STANDARD 17)
    endif()
    set(CMAKE_CUDA_STANDARD_REQUIRED ON)
    list(APPEND ORIOR_RASTER_SOURCES engine/render/raster.cu engine/render/raster_entry.cu)
    list(APPEND ORIOR_RASTER_DEFINES ORIOR_RASTER_HAVE_CUDA=1)
    message(STATUS "orior_raster: device arm compiled in, architectures ${CMAKE_CUDA_ARCHITECTURES}")
else()
    message(STATUS "orior_raster: no CUDA toolchain, host arm only")
endif()

add_library(orior_raster STATIC ${ORIOR_RASTER_SOURCES})
target_include_directories(orior_raster PUBLIC engine/render)
# The seal of a run's files (deps/base/includes/file_defs/ksg) writes its words through MMgr's endian module
target_link_libraries(orior_raster PUBLIC orior_platform_library mmgr_endian_host)
target_compile_definitions(orior_raster PUBLIC ${ORIOR_RASTER_DEFINES})
target_compile_options(orior_raster PRIVATE $<$<COMPILE_LANGUAGE:C>:${SIFT_WARNINGS}>)

add_library(orior_render SHARED ${ORIOR_RASTER_SOURCES})
target_include_directories(orior_render PUBLIC engine/render)
target_link_libraries(orior_render PRIVATE orior_platform_library mmgr_endian_host)
target_compile_definitions(orior_render PUBLIC ${ORIOR_RASTER_DEFINES})
target_compile_options(orior_render PRIVATE $<$<COMPILE_LANGUAGE:C>:${SIFT_WARNINGS}>)
set_target_properties(orior_render PROPERTIES WINDOWS_EXPORT_ALL_SYMBOLS ON)

if(CMAKE_CUDA_COMPILER)
    foreach(kernel orior_kernel orior_kernel_counted)
        target_sources(${kernel} PRIVATE ${ORIOR_ROOT}/includes/compute/instrument/orior/orior_scan.cu)
        target_compile_definitions(${kernel} PUBLIC ORIOR_STEER_HAVE_CUDA=1)
    endforeach()
endif()

set(ORIOR_ARM_SOURCES "")
set(ORIOR_ARM_DEFINES "")
set(ORIOR_ARM_OPTIONS "")
set(ORIOR_ARM_INCLUDES "")

if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|i[3-6]86)$")
    # One AVX2 arm for every x86 build. It carries both detection paths, MSVC's cpuid and the
    # builtin GCC and Clang share. There is no per operating system copy to disagree with it.
    list(APPEND ORIOR_ARM_SOURCES ${ORIOR_ROOT}/deps/base/includes/base/exact_types/integers/arm_avx2.c)
    list(APPEND ORIOR_ARM_DEFINES ORIOR_EXACT_HAVE_AVX2=1)
    # -mavx2 permits the intrinsics in this translation unit. It does not permit the compiler to
    # assume AVX2 anywhere else, because the build gives the flag to no other translation unit.
    if(NOT MSVC)
        list(APPEND ORIOR_ARM_OPTIONS -mavx2)
    else()
        list(APPEND ORIOR_ARM_OPTIONS /arch:AVX2)
    endif()
elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64|ARM64|armv[78].*)$")
    list(APPEND ORIOR_ARM_SOURCES ${ORIOR_ROOT}/deps/base/includes/base/exact_types/integers/arm_neon.c)
    list(APPEND ORIOR_ARM_DEFINES ORIOR_EXACT_HAVE_NEON=1)
    # NEON is part of the base aarch64 architecture and needs no flag there. A 32 bit ARM build
    # does need one, and asks for the softfp ABI's NEON.
    if(NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64|ARM64)$")
        list(APPEND ORIOR_ARM_OPTIONS -mfpu=neon)
    endif()
endif()


include(CheckCCompilerFlag)
if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64)$" AND NOT MSVC)
    check_c_compiler_flag("-mavx512f -mavx512bw -mavx512vl" ORIOR_CC_TAKES_AVX512)
    if(ORIOR_CC_TAKES_AVX512)
        add_library(orior_exact_avx512 STATIC ${ORIOR_ROOT}/deps/base/includes/base/exact_types/integers/arm_avx512.c)
        target_link_libraries(orior_exact_avx512 PUBLIC orior_exact_portable)
        target_compile_definitions(orior_exact_avx512 PUBLIC ORIOR_EXACT_HAVE_AVX512=1)
        target_compile_options(orior_exact_avx512
            PRIVATE ${SIFT_WARNINGS} -mavx512f -mavx512bw -mavx512vl)
        list(APPEND ORIOR_EXTRA_ARMS orior_exact_avx512)
    endif()
elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64|ARM64)$")
    check_c_compiler_flag("-march=armv8.2-a+sve" ORIOR_CC_TAKES_SVE)
    if(ORIOR_CC_TAKES_SVE)
        add_library(orior_exact_sve STATIC ${ORIOR_ROOT}/deps/base/includes/base/exact_types/integers/arm_sve.c)
        target_link_libraries(orior_exact_sve PUBLIC orior_exact_portable)
        target_compile_definitions(orior_exact_sve PUBLIC ORIOR_EXACT_HAVE_SVE=1)
        target_compile_options(orior_exact_sve PRIVATE ${SIFT_WARNINGS} -march=armv8.2-a+sve)
        list(APPEND ORIOR_EXTRA_ARMS orior_exact_sve)
    endif()
endif()

if(CMAKE_CUDA_COMPILER)
    list(APPEND ORIOR_ARM_SOURCES ${ORIOR_ROOT}/deps/base/includes/base/exact_types/integers/arm.cu)
    list(APPEND ORIOR_ARM_DEFINES ORIOR_EXACT_HAVE_CUDA=1)
endif()

if(ORIOR_ARM_SOURCES)
    add_library(orior_exact_arms STATIC ${ORIOR_ARM_SOURCES})
    target_link_libraries(orior_exact_arms PUBLIC orior_exact_portable ${ORIOR_EXTRA_ARMS})
    target_include_directories(orior_exact_arms PUBLIC ${ORIOR_ARM_INCLUDES})
    target_compile_definitions(orior_exact_arms PUBLIC ${ORIOR_ARM_DEFINES})
    target_compile_options(orior_exact_arms PRIVATE $<$<COMPILE_LANGUAGE:C>:${SIFT_WARNINGS} ${ORIOR_ARM_OPTIONS}>)
else()
    # No vectorized arm for this processor. The library still exists so the driver links the same
    # way everywhere, and it carries only the portable arm.
    add_library(orior_exact_arms INTERFACE)
    target_link_libraries(orior_exact_arms INTERFACE orior_exact_portable)
endif()

add_executable(bench_exact_arms ${ORIOR_ROOT}/deps/base/utils/bench/bench_exact_arms.c)
target_link_libraries(bench_exact_arms PRIVATE orior_exact_arms orior_exact_portable)
target_compile_options(bench_exact_arms PRIVATE ${SIFT_WARNINGS})

add_executable(bench_exact ${ORIOR_ROOT}/deps/base/utils/bench/bench_exact.c)
target_link_libraries(bench_exact PRIVATE orior_exact_portable)
target_compile_options(bench_exact PRIVATE ${SIFT_WARNINGS})

add_library(bench_corpora STATIC ${ORIOR_ROOT}/utils/bench/bench_corpora.c)
target_include_directories(bench_corpora PUBLIC ${ORIOR_ROOT}/utils/bench)
target_compile_options(bench_corpora PRIVATE ${SIFT_WARNINGS})
# the corpora fill their texts through MMgr's memor.set
target_link_libraries(bench_corpora PUBLIC mmgr_memoria_operor_host)

# Reads, which travel between machines, and which an asymptotic claim consists of.
add_executable(bench_scaling_reads ${ORIOR_ROOT}/utils/bench/bench_scaling.c)
target_link_libraries(bench_scaling_reads PRIVATE orior_kernel_counted bench_corpora)
target_compile_options(bench_scaling_reads PRIVATE ${SIFT_WARNINGS})

# Cycles, which belong to the machine that produced them and are for the dispatch decision alone.
add_executable(bench_scaling_cycles ${ORIOR_ROOT}/utils/bench/bench_scaling.c)
target_link_libraries(bench_scaling_cycles PRIVATE orior_kernel bench_corpora)
target_compile_options(bench_scaling_cycles PRIVATE ${SIFT_WARNINGS})

add_executable(bench_dispatch ${ORIOR_ROOT}/utils/bench/bench_dispatch.c)
target_link_libraries(bench_dispatch PRIVATE orior_kernel bench_corpora)
target_compile_options(bench_dispatch PRIVATE ${SIFT_WARNINGS})

# The tests of the engine lie in utils/test, and a tree without them builds without them.
set(ORIOR_TESTS "${ORIOR_ROOT}/utils/test/includes/compute/instrument/orior")
if(EXISTS "${ORIOR_TESTS}/test_steer_checks.c")
    add_executable(test_steer ${ORIOR_TESTS}/test_steer_checks.c ${ORIOR_TESTS}/test_steer_grading.c
        ${ORIOR_TESTS}/test_steer_projection.c)
    target_link_libraries(test_steer PRIVATE orior_kernel bench_corpora)
    target_compile_definitions(test_steer PRIVATE ORIOR_SOURCE_ROOT="${ORIOR_ROOT}")
    add_executable(test_adversarial ${ORIOR_TESTS}/test_adversarial_cases.c
        ${ORIOR_TESTS}/test_adversarial_plans.c ${ORIOR_TESTS}/test_adversarial_joint.c
        ${ORIOR_TESTS}/test_adversarial_projection.c)
    target_link_libraries(test_adversarial PRIVATE orior_kernel)
endif()

add_executable(bench_raster ${ORIOR_ROOT}/utils/bench/bench_raster.c)
target_link_libraries(bench_raster PRIVATE orior_raster orior_kernel)
target_compile_options(bench_raster PRIVATE ${SIFT_WARNINGS})

add_executable(bench_steer_arms ${ORIOR_ROOT}/utils/bench/bench_steer_arms.c)
target_link_libraries(bench_steer_arms PRIVATE orior_kernel)
target_compile_options(bench_steer_arms PRIVATE ${SIFT_WARNINGS})


add_executable(bench_sigma ${ORIOR_ROOT}/utils/bench/bench_sigma.c)
target_link_libraries(bench_sigma PRIVATE orior_kernel)
target_compile_options(bench_sigma PRIVATE ${SIFT_WARNINGS})

add_executable(bench_coherence ${ORIOR_ROOT}/utils/bench/bench_coherence.c)
target_link_libraries(bench_coherence PRIVATE orior_kernel_counted bench_corpora)
target_compile_options(bench_coherence PRIVATE ${SIFT_WARNINGS})

if(EXISTS "${ORIOR_ROOT}/utils/test/src/cu/types/integers/test_arm_agreement.c")
    add_executable(test_arm_agreement "${ORIOR_ROOT}/utils/test/src/cu/types/integers/test_arm_agreement.c")
    target_link_libraries(test_arm_agreement PRIVATE orior_kernel)
    target_compile_options(test_arm_agreement PRIVATE ${SIFT_WARNINGS})
    add_executable(test_o2_spawn "${ORIOR_ROOT}/utils/test/includes/compute/instrument/orior/test_o2_spawn.c")
    target_link_libraries(test_o2_spawn PRIVATE orior_kernel)
    target_compile_options(test_o2_spawn PRIVATE ${SIFT_WARNINGS})
endif()


include(CheckCSourceCompiles)
check_c_source_compiles("#include <complex.h>
int main(void) { double _Complex held = 1.0 + (2.0 * I); return (int)creal(held * held) + 3; }"
    ORIOR_CC_HAS_COMPLEX)
set(ORIOR_UNTIMED_BENCHES bench_scaling_reads bench_scaling_cycles)
if(ORIOR_CC_HAS_COMPLEX)
    add_executable(bench_lattice ${ORIOR_ROOT}/utils/bench/bench_lattice.c)
    target_compile_options(bench_lattice PRIVATE ${SIFT_WARNINGS})
    if(NOT WIN32)
        target_link_libraries(bench_lattice PRIVATE m)
    endif()
    list(APPEND ORIOR_UNTIMED_BENCHES bench_lattice)
else()
    message(STATUS "bench_lattice: this C compiler has no C99 _Complex, not built")
endif()

foreach(one ${ORIOR_UNTIMED_BENCHES})
    set_target_properties(${one} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
        INTERPROCEDURAL_OPTIMIZATION FALSE)
endforeach()


# every executable above runs on the platform, which owns main, and defines program_main
foreach(one bench_exact_arms bench_exact bench_scaling_reads bench_scaling_cycles bench_dispatch test_steer test_adversarial
            bench_raster bench_steer_arms bench_sigma bench_coherence test_arm_agreement test_o2_spawn bench_lattice)
    if(TARGET ${one})
        target_link_libraries(${one} PRIVATE orior_platform)
    endif()
endforeach()
