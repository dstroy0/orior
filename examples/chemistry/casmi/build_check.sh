#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# lane_check (src/check): a parquet file's double columns read as their stored lanes, through the tower and
# compression and back, and a record program run on the lowered lanes on the device against the host reference. One
# job on the device's tessera daemon, built beside it. Arguments past the file are architectures, sm_86 and the like
set -u

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$ROOT/../../.." && pwd)"
source "$TOP/utils/maint/engine/build_stamp.sh"
source "$TOP/utils/maint/engine/tessera_build.sh"
build_stamp casmi_check

SOURCE="$TOP/src/cu"
CYCLE="$SOURCE/../../src/cu/engine/analysis/cycle"
CODEGEN="$SOURCE/../../src/cu/transpiler/rmc"
PARSER="$TOP/deps/base/includes/text/parsers"
KEYMATH="$SOURCE/../../src/cu/engine/analysis/keymath"
KEY_SCHEDULE="$SOURCE/../../src/cu/engine/analysis/key_schedule"
TOWER="$SOURCE/engine/analysis/tower"
COMPRESSION="$TOP/deps/base/includes/codecs/kcr"
source "$TOP/utils/tools/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
INTEGERS_EXPORT="$TOP/deps/export/includes/base/exact_types/integers"
INTEGERS="$TOP/deps/base/includes/base/exact_types/integers"
SNAPPY="$TOP/deps/base/includes/codecs/snappy"
ZSTD_EXPORT="$TOP/deps/export/includes/codecs/zstd"
ZSTD="$TOP/deps/base/includes/codecs/zstd"

HOST_FLAGS=()
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
        BINARY="$OUT/lane_check.exe"
        MSVC_BIN="$(toolchain_folder msvc cl)"
        if [ -z "$MSVC_BIN" ]; then
            echo "  no host compiler nvcc accepts on this platform was found."
            exit 1
        fi
        HOST_FLAGS=(-ccbin "$MSVC_BIN" -Xcompiler /Zc:preprocessor)
        ;;
    *)
        BINARY="$OUT/lane_check"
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

INCLUDES=(-I "$SOURCE/engine" -I "$TOP/src/sims/cu" -I "$CYCLE" -I "$KEYMATH" -I "$KEY_SCHEDULE" -I "$TOWER"
          -I "$COMPRESSION" -I "$INTEGERS_EXPORT" -I "$INTEGERS" "${FILE_DEFS_MMGR_FLAGS[@]}" -I "$SNAPPY" -I "$ZSTD_EXPORT" -I "$ZSTD" -I "$ROOT/src"
          "${TESSERA_INCLUDES[@]}")
rm -f "$BINARY"
# The sources that the program links, each compiled one time for these words (shared_objects.sh). The line of
# MMgr, the cellblock and the device hooks compile as CUDA (exact_types_device_line), and the tessera daemon
# links them too
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
        SHARED_WORDS=(nvcc "${PLATFORM_LINUX_NVCC_WORDS[@]+"${PLATFORM_LINUX_NVCC_WORDS[@]}"}" "${HOST_FLAGS[@]}" "${FILE_DEFS_LTO_NVCC[@]}" -Xcompiler "/std:c11 /O2 /experimental:c11atomics" "${INCLUDES[@]}") ;;
    *)
        SHARED_WORDS=(cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -fPIC "${INCLUDES[@]}") ;;
esac
exact_types_device_line || exit 1
LINEA_OBJECTS=("${EXACT_TYPES_DEVICE_LINE[@]}")
# the formats with the line: the ruleset reader reads a ruleset's .ksc as the run stores it (qry_member.h)
shared_objects_built SHARED_WORDS "${FILE_DEFS_FORMATS[@]}" "${EXACT_TYPES_INTEGERS[@]}" "${EXACT_TYPES_PLATFORM[@]}" \
    "$INTEGERS/exact_record/exact_record.c" "$TOP/deps/base/includes/base/exact_types/integerfloats/edouble/edouble_record.c" "$CYCLE/cycle.c" "$SNAPPY"/*.c "$ZSTD_EXPORT"/*.c "$ZSTD"/*.c \
    "$ROOT/src/parquet/parquet.c" "$TOP/deps/base/includes/codecs/tower/tower_host.c" "$COMPRESSION/compression_context.c" "$COMPRESSION"/kcr_*.c \
    "$TOP/deps/export/includes/codecs/deflate/deflate_tokens.c" || exit 1
OBJECTS=("${LINEA_OBJECTS[@]}" "${SHARED_OBJECTS[@]}")
tessera_build "${LINEA_OBJECTS[@]}" || exit 1

EXACT_TYPES_PROGRAM_FLAGS=("${INCLUDES[@]}")
exact_types_split_link "$BINARY" "$ROOT/src/check/lane_check.cu" "$TOP/src/sims/cu/sim_job.cu" "$CYCLE"/cycle*.cu "$CODEGEN"/*.cu "$TOP/deps/base/includes/file_defs/krs/ruleset_flat"/*.cu "$KEYMATH/keymath.cu" "$KEY_SCHEDULE/key_schedule.cu" "$TOWER"/tower*.cu "${OBJECTS[@]}" "${TESSERA_OBJECTS[@]}" "${TESSERA_SEAL[@]}" "${PLATFORM_LINUX_LINK[@]+"${PLATFORM_LINUX_LINK[@]}"}"
[ -f "$BINARY" ] || { echo "  build failed: nvcc could not build lane_check"; exit 1; }
echo "  built $BINARY"
case "$(uname -s)" in MINGW*|MSYS*|CYGWIN*) DAEMON="$OUT/tessera_daemon.exe" ;; *) DAEMON="$OUT/tessera_daemon" ;; esac
build_publish "$DAEMON" || exit 1
build_publish "$BINARY" || exit 1
