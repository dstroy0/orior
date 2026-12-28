#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds the interface (compiler/interface), its PTX probe and its SASS probe, then runs the SASS probe.
#
# The PTX probe assembles the kernel of each membership question into a cubin. That kernel comes from ptx.krs.
# nvdisasm lists each cubin, which gives the machine code of each form. The probe turns over each of the 128 bits of
# each operation one at a time and decodes it, which gives its fields.
#
# The SASS probe runs in one query run, query<n>-<datetime>.qry in the qry folder of the build (qry_run.sh). Its
# writer writes each machine file that it learns in its place.
set -u

TEST="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TEST_CU="$TEST"
TOP="$(cd "$TEST/../../../../../.." && pwd)"
source "$TOP/ui/cli/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
INTERFACE="$TOP/src/cu/transpiler/lstar/interface"
CODEGEN="$TOP/src/cu/transpiler/rmc"
CODEGEN_CU="$TOP/src/cu/transpiler/rmc"
CODEGEN_CU_2="$TOP/deps/base/includes/text/parsers"
CUBIN="$TOP/src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding"
source "$TOP/utils/maint/engine/build_stamp.sh"
build_stamp interface_sass_test

type -P nvdisasm > /dev/null || { echo "  no nvdisasm on the PATH: the CUDA toolkit's disassembler is the oracle"; exit 1; }
type -P cuobjdump > /dev/null || { echo "  no cuobjdump on the PATH: the CUDA toolkit reads the cubin's ELF"; exit 1; }

HOST_FLAGS=()
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
        BINARY="$OUT/interface_sass_probe.exe"
        PROBE="$OUT/interface_ptx_probe.exe"
        EXTENSION=obj
        MSVC_BIN="$(toolchain_folder msvc cl)"
        if [ -z "$MSVC_BIN" ]; then
            echo "  no host compiler nvcc accepts on this platform was found."
            exit 1
        fi
        HOST_FLAGS=(-ccbin "$MSVC_BIN" -Xcompiler /Zc:preprocessor)
        ;;
    *)
        BINARY="$OUT/interface_sass_probe"
        PROBE="$OUT/interface_ptx_probe"
        EXTENSION=o
        HOST_FLAGS=(-Xcompiler -fPIC)
        ;;
esac

ARCHES="${*:-}"
if [ -z "$ARCHES" ]; then
    CAP="$(nvidia-smi --query-gpu=compute_cap --format=csv,noheader 2>/dev/null | head -1 | tr -d ' .')"
    ARCHES="sm_${CAP:-86}"
fi
GENCODE=()
for one in $ARCHES; do
    GENCODE+=(-gencode "arch=compute_${one#sm_},code=${one}")
done

INCLUDES=(-I "$TOP/src/cu/engine" -I "$INTERFACE" -I "$CUBIN" "${FILE_DEFS_MMGR_FLAGS[@]}")
rm -f "$BINARY" "$PROBE"
OBJECTS=()
# the formats' objects, which the PTX probe links too: its ruleset reader reads a ruleset's .ksc as the run stores it
# (qry_member.h). The probe is a program of the platform, and links MMgr's line with the platform
# (exact_types_platform_link)
source "$TOP/includes/build_sources.sh"
exact_types_device_platform_link || exit 1
declare -A FORMAT_SOURCE=()
for source in "${FILE_DEFS_FORMATS[@]}"; do
    FORMAT_SOURCE["$source"]=1
done
FORMAT_OBJECTS=()
for source in "$INTERFACE/lstar_interface.c" "${PLATFORM_PROBE[@]}" "$INTERFACE/interface_names.c" "$TOP"/src/cu/transpiler/vendor_bin_layouts/nvidia/sass_machine/*.c "${FILE_DEFS_FORMATS[@]}" \
              "$TOP"/src/cu/transpiler/vendor_bin_layouts/nvidia/sass_assemble/*.c "$TOP/src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_write.c" "$TOP/src/cu/transpiler/vendor_bin_layouts/container_write.c" "$TOP/src/cu/transpiler/vendor_bin_layouts/container_pattern.c" "$TOP/src/cu/transpiler/vendor_bin_layouts/container_layout.c" "$TOP"/src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_safe/*.c "$TOP/src/cu/transpiler/vendor_bin_layouts/nvidia/tables/nvidia_read.c" "$TOP/src/cu/transpiler/vendor_bin_layouts/nvidia/tables/choices.c" "$TEST/interface_sass_probe_main.c" "$TEST/interface_sass_probe_machine.c" \
              "$TEST"/interface_sass_probe_query/*.c "$TEST/interface_sass_probe_class.c" "$TEST/interface_sass_probe_cubin.c" \
              "$TEST/interface_sass_probe_read.c" "$TEST/interface_sass_probe_check.c" \
              "$TOP"/src/cu/transpiler/lstar/protocol/teacher/run_channel/*.c "$TOP"/src/cu/transpiler/lstar/protocol/overseer/*.c \
              "$TOP/src/cu/transpiler/vendor_bin_layouts/nvidia/tables/nvidia_print.c"; do
    object="$OUT/$(printf '%s' "${source#"$TOP"/}" | tr '/' '_')"
    object="${object%.c}.$EXTENSION"
    rm -f "$object"
    case "$(uname -s)" in
        MINGW*|MSYS*|CYGWIN*)
            nvcc "${PLATFORM_LINUX_NVCC_WORDS[@]+"${PLATFORM_LINUX_NVCC_WORDS[@]}"}" "${HOST_FLAGS[@]}" "${FILE_DEFS_LTO_NVCC[@]}" -Xcompiler "/std:c11 /O2 /experimental:c11atomics" "${INCLUDES[@]}" -c "$source" -o "$object" ;;
        *)
            cc "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -std=c11 -O2 "${INCLUDES[@]}" -c "$source" -o "$object" ;;
    esac
    [ -f "$object" ] || { echo "  build failed: $(basename "$source") did not compile"; exit 1; }
    OBJECTS+=("$object")
    [ -n "${FORMAT_SOURCE[$source]:-}" ] && FORMAT_OBJECTS+=("$object")
done
# the SASS probe is a program of the platform too, and takes MMgr's line with the platform from PLATFORM_LINK
EXACT_TYPES_PROGRAM_FLAGS=()
exact_types_split_link "$BINARY" "${OBJECTS[@]}" "${PLATFORM_LINK[@]}"
[ -f "$BINARY" ] || { echo "  build failed: the interface's SASS probe did not link"; exit 1; }
# The probe reads rulesets and writes forms. The record machine runs the code generator's assembly printer
# (asm_printer_*.cu) and the code generator on the device (codegen*.cu). The probe does not link the record machine
CODEGEN_SOURCES=()
for source in "$CODEGEN_CU"/*.cu "$CODEGEN_CU_2"/../../file_defs/krs/ruleset_flat/*.cu; do
    case "$(basename "$source")" in
        asm_printer_*.cu|codegen*.cu) ;;
        *) CODEGEN_SOURCES+=("$source") ;;
    esac
done
EXACT_TYPES_PROGRAM_FLAGS=(-I "$TOP/src/cu/engine" -I "$TOP/src/cu/engine" "${FILE_DEFS_MMGR_FLAGS[@]}")
exact_types_split_link "$PROBE" "$TEST_CU"/interface_ptx_probe_{questions,runs,main}.cu "$TEST_CU/ptx_target.cu" "${CODEGEN_SOURCES[@]}" "${FORMAT_OBJECTS[@]}" "${PLATFORM_LINK[@]}"
[ -f "$PROBE" ] || { echo "  build failed: the PTX probe did not build"; exit 1; }

# The carrier of the run channel and the cross of its airlock, from the sources that includes/develop/tools/tools.c names for
# them. The carrier is a program of the device. The cross is a program of the host, and the vendor reads through it each
# code before the part gets it
NVIDIA="$TOP/src/cu/transpiler/vendor_bin_layouts/nvidia"
LAYOUTS="$TOP/src/cu/transpiler/vendor_bin_layouts"
TESSERA="$TOP/deps/tessera/includes/compute/tessera"
EXACT_TYPES_PROGRAM_FLAGS=("${FILE_DEFS_MMGR_FLAGS[@]}")
exact_types_device_program "$OUT/orior_cubin_run" "$NVIDIA/cubin_run.c" "$NVIDIA"/cubin_run/*.c \
    "$TOP/includes/platform/windows/windows_mmio_read.c" "$TOP/includes/platform/windows/windows_driver_events.c" \
    "$TOP/includes/platform/posix/posix_driver_events.c" "$NVIDIA"/cubin_safe/*.c "$NVIDIA/tables/nvidia_read.c" \
    "$NVIDIA/tables/choices.c" "$NVIDIA/cubin_write.c" "$LAYOUTS/container_write.c" "$LAYOUTS/container_pattern.c" \
    "$LAYOUTS/container_layout.c" "$NVIDIA"/sass_assemble/*.c "$NVIDIA"/sass_machine/*.c "${FILE_DEFS_FORMATS[@]}" \
    "$TESSERA"/tessera_client_{socket,jobs}.c "$TESSERA"/tessera_{paths,frame,self}.c "${PLATFORM_TESSERA_LINK[@]}" \
    "${PLATFORM_PROGRAMS[@]}" "$TOP/deps/base/includes/codecs/obsignatio/obsignatio_hash.cu" "$TOP/deps/tessera/includes/compute/tessera/obsignatio_seal.cu" ||
    { echo "  build failed: the carrier did not build"; exit 1; }
cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -Wall -Wextra -pthread \
    -I "$TOP/src/cu/engine" "${FILE_DEFS_MMGR_FLAGS[@]}" -o "$OUT/orior_measuring_stick_query" \
    "$NVIDIA/measuring_stick_query.c" "$NVIDIA"/measuring_stick_query/*.c "$NVIDIA/tables/nvidia_read.c" \
    "$NVIDIA/tables/choices.c" "$NVIDIA/tables/nvidia_print.c" "$INTERFACE/lstar_interface.c" "${PLATFORM_PROBE[@]}" \
    "$INTERFACE/interface_names.c" "${FILE_DEFS_FORMATS[@]}" "${FILE_DEFS_LINEA[@]}" "${EXACT_TYPES_PLATFORM[@]}" \
    "${EXACT_TYPES_CARCER[@]}" "${EXACT_TYPES_LIBRARIES[@]}" ||
    { echo "  build failed: the cross did not build"; exit 1; }
CARRIER="$OUT/orior_cubin_run"
CROSS="$OUT/orior_measuring_stick_query"
[ -f "$CARRIER.exe" ] && CARRIER="$CARRIER.exe"
[ -f "$CROSS.exe" ] && CROSS="$CROSS.exe"
TABLE="$TOP/src/cu/transpiler/lstar/protocol/table"
FIRST="${ARCHES%% *}"
# the words of the carrier, of its pop and of its cross, as includes/compute/learn/pairs.c puts them (query_pairs_words_add)
CARRIED=(--carrier "$CARRIER" --faulted "$TABLE/$FIRST.faulted.txt" --gated gated.txt "$TABLE/$FIRST.khw"
    "$NVIDIA/elf64_nvidia.tsv"
    --pop "$CARRIER" --dry --diff-output-against-vendor --faulted "$TABLE/$FIRST.faulted.txt" "$TABLE/$FIRST.khw"
    "$NVIDIA/elf64_nvidia.tsv"
    --cross "$CROSS" "$(type -P nvdisasm)" "SM${FIRST#sm_}" airlock.md gated.txt)
source "$TOP/src/cu/transpiler/lstar/protocol/qry_run.sh"
qry_writer_built "$OUT"
# With harness.py run interface_sass --build-only, the script stops here, before it starts a program
if [ -n "${HARNESS_BUILD_ONLY:-}" ]; then
    echo "  not run: the programs are built, and the run asked for the build alone"
    exit 0
fi
run_started "$OUT/qry"

# SASS_PATTERN names the sass folder of an earlier run. The probe asks the part how it loops against those cubins and
# the machine file that the tree holds for the first architecture. The probe learns nothing again
if [ -n "${SASS_PATTERN:-}" ]; then
    [ -f "$SASS_PATTERN/form_0.cubin" ] || { echo "  no form_0.cubin in $SASS_PATTERN"; exit 1; }
    "$BINARY" "$PROBE" "$SASS_PATTERN" loop "$TOP/src/cu/transpiler/lstar/protocol/table/$FIRST.khw" "${CARRIED[@]}"
    STATUS=$?
    echo "  interface sass loop exit $STATUS"
    exit "$STATUS"
fi
mkdir -p "$OUT/sass"
# With SASS_LEARN set, the probe learns the machine again through the disassembler, bit by bit, past half an hour.
# With it unset, the probe puts the queries against the machine file that the tree holds for the first architecture
if [ -z "${SASS_LEARN:-}" ]; then
    "$BINARY" "$PROBE" "$OUT/sass" queries "$TOP/src/cu/transpiler/lstar/protocol/table/$FIRST.khw" "${CARRIED[@]}"
    STATUS=$?
    echo "  interface sass queries exit $STATUS"
    exit "$STATUS"
fi
"$BINARY" "$PROBE" "$OUT/sass" "$TOP/src/cu/transpiler/lstar/protocol/table" "${CARRIED[@]}"
STATUS=$?
echo "  interface sass test exit $STATUS"
exit "$STATUS"
