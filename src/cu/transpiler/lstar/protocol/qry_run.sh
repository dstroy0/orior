# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# qry_run.sh, sourced by a script: the script's query run (qry_member.h). Each process that the script runs is a
# member of the run that QRY names. The .qry of a run holds each record of the run. As the run ends, the writer puts
# each file that a member wrote in its place. Where a member reads a file that the run does not hold, the run reads it
# from the disk.
#
#     `source src/cu/transpiler/lstar/protocol/qry_run.sh`
#
#   - `qry_writer_built <folder>`    the writer built into <folder> where its sources are newer, QRY_WRITER its path.
#   - `run_started <folder>`         where QRY names a .qry whose writer runs, the script joins that run. Else it
#                                    makes query<n>-<datetime>.qry in <folder>, <n> one past the highest it holds.
#                                    It starts its writer. It asks the writer to stop as the script ends, however it
#                                    ends. Where the writer ends with 1, the script says so, and it ends with 1.
#   - `run_filed <file>`             the standard input appended as the file <file>. The writer writes it in its
#                                    place as the run ends.
QRY_SOURCE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
QRY_TOP="$(cd "$QRY_SOURCE/../../../../.." && pwd)"
export QRY_TOP
# the writer and the reader copy and compare through MMgr, whose sources the writer compiles beside them. The writer
# is a program of the platform
source "$QRY_TOP/ui/cli/toolchain_where.sh"
source "$QRY_TOP/includes/build_sources.sh"

qry_writer_built() {
    local folder="$1"
    QRY_WRITER="$folder/orior_qry_writer"
    local binary="$QRY_WRITER" sources=("$QRY_TOP/deps/base/includes/file_defs/qry/qry_writer.c" "$QRY_TOP/deps/base/includes/file_defs/qry/qry_writer_files.c" "$QRY_TOP/deps/base/includes/file_defs/qry/writer"/*.c "${PLATFORM_QRY_RUN[@]}"
        "$QRY_TOP/deps/base/includes/file_defs/qry/qry_read.c" "$QRY_TOP/deps/base/includes/file_defs/ksg/ksg_seal.c"
        "$QRY_TOP/deps/base/includes/file_defs/ksg/ksg_writing.c")
    [ -f "$binary.exe" ] && binary="$binary.exe"
    local stale=0 source
    [ -f "$binary" ] || stale=1
    for source in "${sources[@]}" "$QRY_TOP/deps/base/includes/file_defs/qry/writer"/*.h "$QRY_TOP/deps/base/includes/file_defs/qry/qry.h" \
        "$QRY_TOP/deps/base/includes/file_defs/qry/qry_read.h"; do
        [ "$source" -nt "$binary" ] && stale=1
    done
    if [ "$stale" -eq 1 ]; then
        mkdir -p "$folder"
        cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -Wall -Wextra -o "$QRY_WRITER" "${sources[@]}" "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" ||
            { echo "  build failed: orior_qry_writer did not compile"; exit 1; }
    fi
    # a Windows compile writes the .exe, and the run starts that file and no other of the same name
    [ -f "$QRY_WRITER.exe" ] && QRY_WRITER="$QRY_WRITER.exe"
    return 0
}

run_started() {
    local folder="$1"
    if [ -n "${QRY:-}" ] && [ -f "$QRY" ]; then
        return 0
    fi
    mkdir -p "$folder"
    local highest=0 held number
    for held in "$folder"/query*-*.qry; do
        [ -f "$held" ] || continue
        number="${held##*/query}"
        number="${number%%-*}"
        case "$number" in '' | *[!0-9]*) continue ;; *) ;; esac
        [ "$number" -gt "$highest" ] && highest="$number"
    done
    QRY="$folder/query$((highest + 1))-$(date -u +%Y%m%dT%H%M%S).qry"
    export QRY
    "$QRY_WRITER" "$QRY" "$QRY_TOP" &
    QRY_WRITER_PROCESS=$!
    trap 'run_stopped' EXIT
    local waited=0
    # the writer makes the run's shared memory and then its .qry. Where the .qry exists, the run exists
    until [ -f "$QRY" ]; do
        sleep 0.01
        waited=$((waited + 1))
        [ "$waited" -lt 3000 ] || { echo "  the run's writer did not start"; exit 1; }
    done
}

run_stopped() {
    local code=$? ended=0
    "$QRY_WRITER" --stop "$QRY" || true
    wait "$QRY_WRITER_PROCESS" 2> /dev/null || ended=$?
    # a writer that ends with an exit other than 0 placed no file of the run. A script that ends with 0 ends with 1
    if [ "$ended" -ne 0 ]; then
        echo "  $QRY: the run did not hold all of its records, and its writer placed none of its files"
        [ "$code" -ne 0 ] || exit 1
    fi
}

run_filed() {
    local named="$1"
    "$QRY_WRITER" --filed "$QRY" "$named"
}
