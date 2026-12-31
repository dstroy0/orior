#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# The link of one CUDA Unity suite with the engine. `harness.py cu test` runs this script with seven words. They are the top
# of the tree, the folder of the engine, the program, the source of the suite and its runner. The last two are the object name
# of the wrapped source and the source folder of Unity. The suite compiles with the words that the engine gives each .cu, in
# orior_engine.words. It also takes the folders of the wrappers, the suite and Unity.
set -u
# A build names an object from the path of its source under the top of the tree.
# Git's bash on Windows gives that top as a /d path. Each path here takes that form too.
unix_path() { if command -v cygpath > /dev/null; then cygpath -u "$1"; else printf '%s\n' "$1"; fi; }
TOP="$(unix_path "$1")"; ENGINE="$(unix_path "$2")"; PROGRAM="$(unix_path "$3")"; SUITE="$(unix_path "$4")"
RUNNER="$(unix_path "$5")"; WRAPPED="$6"; UNITY="$(unix_path "$7")"
source "$TOP/utils/tools/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
HOST_FLAGS=()
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
        MSVC_BIN="$(toolchain_folder msvc cl)"
        [ -n "$MSVC_BIN" ] || { echo "  this platform has no host compiler that nvcc accepts."; exit 1; }
        HOST_FLAGS=(-ccbin "$MSVC_BIN" -Xcompiler /Zc:preprocessor)
        ;;
    *) HOST_FLAGS=(-Xcompiler -fPIC) ;;
esac
exact_types_split_devices_read "$ENGINE/orior_engine.devices" || { echo "  the engine wrote no list of device objects"; exit 1; }
OBJECTS=()
while IFS= read -r object; do
    case "$object" in
        "" | */"$WRAPPED".obj | */"$WRAPPED".o) ;;
        *) OBJECTS+=("$object") ;;
    esac
done < "$ENGINE/orior_engine.objects"
WORDS=()
while IFS= read -r word; do
    [ -n "$word" ] && WORDS+=("$word")
done < "$ENGINE/orior_engine.words"
SUITE_FLAGS=(-I "$TOP" -I "$TOP/utils/test/src/cu/unit" -I "$TOP/utils/test/includes/unit" -I "$(dirname "$SUITE")" -I "$UNITY"
             -DUNITY_INCLUDE_DOUBLE)
# A program of Linux has no C library. Unity there takes its output and its jump from export (unity_config.h)
UNITY_CALLS=()
if [ "$(uname -s)" = Linux ]; then
    SUPPORT="$TOP/deps/export/utils/test/support"
    SUITE_FLAGS+=(-I "$SUPPORT" -DUNITY_INCLUDE_CONFIG_H)
    UNITY_CALLS=("$SUPPORT/suite_jump.c")
else
    # each case leaves its line before the next one starts, so that a crash keeps the report up to it
    SUITE_FLAGS+=(-DUNITY_USE_FLUSH_STDOUT)
fi
EXACT_TYPES_EXTRA=("${SUITE_FLAGS[@]}" -DUNITY_NORETURN=_Noreturn)
exact_types_compile "$TOP/deps/export/includes/platform/platform_process.c" "$UNITY/unity.c" "${UNITY_CALLS[@]+"${UNITY_CALLS[@]}"}" \
    "${PLATFORM_LINUX_PROGRAM[@]+"${PLATFORM_LINUX_PROGRAM[@]}"}" || exit 1
PROCESS=("${EXACT_TYPES_OBJECTS[@]}")
EXACT_TYPES_PROGRAM_FLAGS=("${WORDS[@]}" "${SUITE_FLAGS[@]}")
# A suite tests host code and launches no kernel. The device link of the whole engine takes minutes and has no reader
# here. The device objects thus leave the table, and the link below then writes no cubin. A test of a kernel is a
# script of its own, as marginal_paths_test.sh is
SUITE_WORDS=(nvcc "${PLATFORM_LINUX_NVCC_WORDS[@]+"${PLATFORM_LINUX_NVCC_WORDS[@]}"}" "${EXACT_TYPES_PROGRAM_FLAGS[@]}"
             "${EXACT_TYPES_DEVICE_EXTRA[@]+"${EXACT_TYPES_DEVICE_EXTRA[@]}"}" "${EXACT_TYPES_FLAGS[@]}")
exact_types_split_built SUITE_WORDS "$SUITE" "$RUNNER" || exit 1
SUITE_OBJECTS=("${SHARED_OBJECTS[@]}")
EXACT_TYPES_SPLIT_DEVICE_OF=()
rm -f "$PROGRAM"
exact_types_split_link "$PROGRAM" "${SUITE_OBJECTS[@]}" "${OBJECTS[@]}" "${PROCESS[@]}" "${EXACT_TYPES_LIBRARIES[@]}" || exit 1
