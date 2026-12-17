#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# window_host_probe.sh reads a Linux host for the window's checks. The command harness.py window check --on runs it
# through the host's own login shell. Thus the host's own PATH resolves each program. It writes one line a fact, with
# a tab between the fields:
#
# - system <tab> uname -s <tab> uname -m
# - manager <tab> apt|dnf|pacman|apk|zypper|brew|winget|none
# - program <tab> name <tab> path or - <tab> the first line of its version, or -
# - header <tab> name <tab> yes or no
# - home <tab> the home folder
#
# The programs read are the words after the script's name. A word with the end .h names a header. The host's cc
# must find it on its own include path, as a build finds it. The script ui/cli/build_needs.sh also runs this script
# on the machine that builds. On macOS and Windows, the manager is brew or winget.
set -u
echo "system	$(uname -s)	$(uname -m)"
manager=none
for one in apt-get dnf pacman apk zypper brew winget; do
    if command -v "$one" > /dev/null 2>&1; then
        manager="$one"
        break
    fi
done
case "$manager" in
    apt-get) manager=apt ;;
esac
echo "manager	$manager"
for asked in "$@"; do
    case "$asked" in
        *.h)
            found=no
            if printf '#include <%s>\n' "$asked" | cc -E -x c - > /dev/null 2>&1; then
                found=yes
            fi
            echo "header	$asked	$found"
            continue
            ;;
        *) ;;
    esac
    program="$asked"
    path="$(command -v "$program" 2> /dev/null || true)"
    # a Linux host names its Python python3 alone
    if [ -z "$path" ] && [ "$asked" = python ]; then
        program=python3
        path="$(command -v "$program" 2> /dev/null || true)"
    fi
    version=-
    if [ -n "$path" ]; then
        version="$("$program" --version 2>&1 < /dev/null | head -1 || true)"
        [ -n "$version" ] || version="$("$program" -v 2>&1 < /dev/null | head -1 || true)"
        [ -n "$version" ] || version=-
    fi
    echo "program	$asked	${path:--}	$version"
done
echo "home	$HOME"
