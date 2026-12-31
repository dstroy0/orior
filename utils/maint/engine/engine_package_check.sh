#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Uses the engine of an archive as its user does, on a machine with no GPU:
#
#     engine_package_check.sh ARCHIVE FOLDER
#
# FOLDER is a new folder outside the tree. The script unpacks the archive there. It compiles a program with the headers
# and the words of the archive alone, links it with the library, and runs it. The program calls functions of engine.h
# that need no GPU. It checks each answer, and it must exit 0.
set -eu

ARCHIVE="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"
mkdir -p "$2"
cd "$2"
[ -z "$(ls -A)" ] || { echo "  package check failed: $2 is not empty"; exit 1; }
case "$ARCHIVE" in
*.zip) 7z x -bso0 "$ARCHIVE" ;;
*) tar -xzf "$ARCHIVE" ;;
esac
cd orior-engine-*

printf '%s\n' \
    '#include "engine.h"' \
    'int main()' \
    '{' \
    '    // the pool of the host, which each program opens before its first call' \
    '    if (platform_open(1ULL << 24u) == 0)' \
    '    {' \
    '        return 2;' \
    '    }' \
    '    unsigned long long percent = 0ULL;' \
    '    unsigned long long tenth = 0ULL;' \
    '    engine_percent_of(1ULL, 8ULL, &percent, &tenth);' \
    '    unsigned long long keys[5] = {7ULL, 3ULL, 7ULL, 1ULL, 3ULL};' \
    '    const unsigned int unique = engine_sort_unique(keys, 5u);' \
    '    const int right = (percent == 12ULL) && (tenth == 5ULL) && (unique == 3u) && (keys[0] == 1ULL) &&' \
    '                      (keys[1] == 3ULL) && (keys[2] == 7ULL);' \
    '    engine_resident_release();' \
    '    platform_close();' \
    '    return right ? 0 : 1;' \
    '}' > package_check.cpp

FLAGS=()
while IFS= read -r word; do FLAGS+=("${word%$'\r'}"); done < orior_engine.flags
if [ -f orior_engine.dll ]; then
    LIBRARY=(orior_engine.dll)
else
    LIBRARY=(-L. -lorior_engine "-Wl,-rpath,$PWD")
fi
g++ -std=c++20 -O2 "${FLAGS[@]}" package_check.cpp -o package_check "${LIBRARY[@]}" ||
    { echo "  package check failed: the program does not link with the library"; exit 1; }
CODE=0
./package_check || CODE=$?
[ "$CODE" -eq 0 ] || { echo "  package check failed: the program exited $CODE"; exit 1; }
echo "  package check: the program links with the library and gets the right answers"
