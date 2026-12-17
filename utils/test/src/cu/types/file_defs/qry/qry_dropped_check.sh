#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# qry_dropped_check.sh: a run that drops a record places none of its files (qry_writer.c), checked on a run of its
# own (chain_check.sh). The writer starts with the least region, 1 MB of records. A small file goes into the run, and
# then a file of 2 MB that has no room. The run then stops. The writer ends with 1, and the small file is not in its
# place.
#
#     utils/test/src/cu/types/file_defs/qry/qry_dropped_check.sh <writer> <folder under the top> <top of the tree>
set -u

WRITER="$1"
FOLDER="$2"
TOP="$3"
checks=0
failed=0

check_that()
{
    checks=$((checks + 1))
    if [ "$1" -ne 0 ]; then
        failed=$((failed + 1))
        echo "  FAILED: $2"
    fi
}

mkdir -p "$FOLDER"
rm -f "$FOLDER"/query*.qry "$FOLDER/kept.txt" "$FOLDER/large.bin" "$FOLDER"/script/query*.qry
QRY="$FOLDER/query1-dropped.qry"
# a region of 1 byte asked: the writer gives its least, 1 MB of records
"$WRITER" "$QRY" "$TOP" 1 &
process=$!
waited=0
until [ -f "$QRY" ]; do
    sleep 0.01
    waited=$((waited + 1))
    [ "$waited" -lt 3000 ] || { echo "  the run's writer did not start"; exit 1; }
done
printf 'kept\n' | "$WRITER" --filed "$QRY" "$FOLDER/kept.txt"
check_that $? "dropped: a small file goes into the run"
head -c 2097152 /dev/zero | "$WRITER" --filed "$QRY" "$FOLDER/large.bin"
check_that $? "dropped: the run takes a file of 2 MB from its member"
"$WRITER" --stop "$QRY"
wait "$process"
ended=$?
[ "$ended" -eq 1 ]
check_that $? "dropped: the writer ends with 1, because the run did not hold a record"
[ ! -f "$FOLDER/kept.txt" ]
check_that $? "dropped: the small file is not in its place"
[ ! -f "$FOLDER/large.bin" ]
check_that $? "dropped: the file that had no room is not in its place"

# The stop of a script's run (qry_run.sh). A function stands in for the writer: it makes the .qry, and it ends with 1.
# The script ends with 0. The stop makes it end with 1, and the stop says why
said="$(bash -c 'source "$1/src/cu/transpiler/lstar/protocol/qry_run.sh"
ends_with_1() { [ "$1" = --stop ] && return 0; : > "$1"; sleep 0.2; return 1; }
QRY_WRITER=ends_with_1
unset QRY
run_started "$2"
exit 0' dropped "$TOP" "$FOLDER/script")"
ended=$?
[ "$ended" -eq 1 ]
check_that $? "dropped: a script whose writer ends with 1 ends with 1"
case "$said" in *"did not hold all of its records"*) held=0 ;; *) held=1 ;; esac
check_that "$held" "dropped: the stop of the script says that the run did not hold all of its records"

echo "qry_dropped_check: $checks checks, $failed failed"
[ "$failed" -eq 0 ]
