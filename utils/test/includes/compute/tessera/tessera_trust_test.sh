#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#
# The client's check of the daemon (tessera_daemon_trusted), on Linux and macOS. A client sends its job only to a daemon
# whose endpoint's folder is its own, which no other user writes. Root or the client's user alone writes the folder
# above it. The run's daemon admits tessera_run where the two folders are the user's alone. The client refuses the
# daemon where either folder is group-writable, and the daemon admits it again once the two are the user's alone.
#
# The words: tessera_run, the endpoint's folder, and a folder for the records of the jobs
set -u

RUN="$1"
HELD="$2"
RECORDS="$3"
HOLDER="$(dirname "$HELD")"
export TESSERA_RUN_RECORDS="$RECORDS"
mkdir -p "$RECORDS"
CHECKS=0
FAILED=0

checked()
{
    local what="$1" admitted="$2"
    "$RUN" --processors 1 --name trust -- true > "$RECORDS/trust.log" 2>&1
    local code=$?
    CHECKS=$((CHECKS + 1))
    if { [ "$admitted" = 1 ] && [ "$code" -eq 0 ]; } || { [ "$admitted" = 0 ] && [ "$code" -ne 0 ]; }; then
        echo "  ok   $what (exit $code)"
    else
        FAILED=$((FAILED + 1))
        echo "  FAILED: $what (exit $code)"
        cat "$RECORDS/trust.log"
    fi
}

chmod 700 "$HOLDER" "$HELD"
checked "the endpoint's folder and the one above it the user's alone: admitted" 1
chmod 770 "$HELD"
checked "the endpoint's folder group-writable: refused" 0
chmod 700 "$HELD"
chmod 770 "$HOLDER"
checked "the folder above the endpoint's group-writable: refused" 0
chmod 700 "$HOLDER"
checked "the two folders the user's alone again: admitted" 1
echo "  tessera trust test: $CHECKS checks, $FAILED failed"
[ "$FAILED" -eq 0 ]
