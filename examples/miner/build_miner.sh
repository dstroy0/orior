#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#
# Builds the stratum client with the device arm compiled in, into build/miner. It builds and runs nothing else.
#
#     bash examples/miner/build_miner.sh [v1|v2|harness|kat|bench|keyhole]
#
# v1 builds btc_miner.exe, and v2 builds btc_miner2.exe. The two share the sources host/miner_*.cpp and
# device/cuda_miner_*.cu. The word harness builds harness.exe, the CPU harness on a real header. The word kat builds
# kat_validation.exe, the known answer tests. Neither of these has a device arm. The words bench and keyhole build
# bench_cuda.exe and bench_keyhole.exe of utils/bench into build/bench, with the device arm.
#
# The client is a program of the platform. It defines program_main, writes its text through the line of
# MMgr and searches its bytes through MMgr. It links the platform with its device calls
# (exact_types_device_platform_link), and ws2_32 for the stratum socket.
#
# The client serves sm_86, an RTX 3070. A different card needs its own arch. The arch stays explicit, and the script
# does not take it from the device present. The AVX2 flag still matters. Worker zero drives the device, and every
# other worker runs the eight-lane arm. Both engines then run in one binary.
set -u
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../.." && pwd)"
VERSION="${1:-v1}"
# the folder under build that the program goes to
PLACE=miner
case "$VERSION" in
v1)
    HOST_SOURCES=("$HERE/host/host_btc_miner.cpp" "$HERE/host"/miner_*.cpp)
    NAME=btc_miner
    ;;
v2)
    HOST_SOURCES=("$HERE/host/v2/v2_btc_miner.cpp" "$HERE/host"/miner_*.cpp)
    NAME=btc_miner2
    ;;
harness)
    HOST_SOURCES=("$HERE/host/harness.cpp")
    NAME=harness
    ;;
kat)
    HOST_SOURCES=("$HERE/test/kat_validation.cpp")
    NAME=kat_validation
    ;;
bench)
    HOST_SOURCES=("$TOP/utils/bench/bench_cuda.cpp")
    NAME=bench_cuda
    PLACE=bench
    ;;
keyhole)
    HOST_SOURCES=("$TOP/utils/bench/bench_keyhole.cpp")
    NAME=bench_keyhole
    PLACE=bench
    ;;
*)
    echo "  unknown version '$VERSION'. Use v1, v2, harness, kat, bench or keyhole."
    exit 1
    ;;
esac
DEVICE="$HERE/device"
source "$TOP/utils/tools/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
source "$TOP/utils/maint/engine/build_stamp.sh"
GENCODE=(-gencode "arch=compute_86,code=sm_86")
build_stamp "miner_$VERSION"

HOST_FLAGS=()
SUFFIX=
case "$(uname -s)" in
MINGW* | MSYS* | CYGWIN*)
    SUFFIX=.exe
    MSVC_BIN="$(toolchain_folder msvc cl)"
    if [ -z "$MSVC_BIN" ]; then
        echo "  no host compiler nvcc accepts on this platform was found."
        exit 1
    fi
    HOST_FLAGS=(-ccbin "$MSVC_BIN" -Xcompiler /Zc:preprocessor)
    HOST_WORDS=(-Xcompiler "/std:c++20 /Zc:__cplusplus /EHsc /O2 /arch:AVX2")
    OBJECT=.obj
    CORE_FLAGS=(-Xcompiler /arch:AVX2)
    SOCKET=(-lws2_32)
    ;;
*)
    HOST_FLAGS=(-Xcompiler -fPIC)
    HOST_WORDS=(-std=c++20 -O2 -Xcompiler -mavx2)
    OBJECT=.o
    CORE_FLAGS=(-mavx2)
    SOCKET=()
    ;;
esac

# the eight-lane arm, a C11 source, compiled as the platform's sources are, with the vector flag of its arm
EXACT_TYPES_EXTRA=("${CORE_FLAGS[@]}" -I "$HERE/core")
exact_types_compile "$HERE/core/sha256_core.c" || exit 1
CORE_OBJECTS=("${EXACT_TYPES_OBJECTS[@]}")
EXACT_TYPES_EXTRA=()
# the arithmetic of the share target, and for a client the calls of the platform that set the level of the program
PLAIN_SOURCES=("$TOP/deps/export/includes/base/arith/arith.c")
{ [ "$VERSION" = v1 ] || [ "$VERSION" = v2 ]; } && PLAIN_SOURCES+=("${PLATFORM_PROGRAMS[@]}")
exact_types_compile "${PLAIN_SOURCES[@]}" || exit 1
CORE_OBJECTS+=("${EXACT_TYPES_OBJECTS[@]}")
# The harness and the known answer tests run on the CPU alone. They link no device arm, and the platform with no device
DEVICE_SOURCES=()
case "$VERSION" in
harness | kat) exact_types_platform_link || exit 1 ;;
*)
    DEVICE_SOURCES=("$DEVICE"/cuda_miner_*.cu)
    exact_types_device_platform_link || exit 1
    ;;
esac
BINARY="$OUT/$NAME$SUFFIX"
rm -f "$BINARY"
INCLUDES=(-I "$HERE/core" -I "$DEVICE" -I "$HERE/format")
# The split link compiles each .cu, and it gives a .cpp no include path. Each .cpp thus compiles here into an object
HOST_OBJECTS=()
for source in "${HOST_SOURCES[@]}"; do
    object="$OUT/$(basename "$source" .cpp)$OBJECT"
    nvcc "${PLATFORM_LINUX_NVCC_WORDS[@]+"${PLATFORM_LINUX_NVCC_WORDS[@]}"}" "${HOST_FLAGS[@]}" -x c++ "${HOST_WORDS[@]}" \
        "${INCLUDES[@]}" "${EXACT_TYPES_FLAGS[@]}" -c "$source" -o "$object" || { echo "  build failed: $source did not compile"; exit 1; }
    HOST_OBJECTS+=("$object")
done
EXACT_TYPES_PROGRAM_FLAGS=("${INCLUDES[@]}")
exact_types_split_link "$BINARY" "${HOST_OBJECTS[@]}" "${DEVICE_SOURCES[@]}" "${CORE_OBJECTS[@]}" "${PLATFORM_LINK[@]}" "${SOCKET[@]}"
[ -f "$BINARY" ] || { echo "  build failed: nvcc could not build $NAME"; exit 1; }
mkdir -p "$TOP/build/$PLACE"
cp "$BINARY" "$TOP/build/$PLACE/$NAME$SUFFIX" || exit 1
# the platform loads the device code of the program from the cubin beside it
for cubin in "$OUT/$NAME".sm_*.cubin; do
    [ ! -f "$cubin" ] || cp "$cubin" "$TOP/build/$PLACE/" || exit 1
done
echo "  built $TOP/build/$PLACE/$NAME$SUFFIX"
