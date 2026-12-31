#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Puts the engine that src/build_engine.sh built into one folder for a caller of the library:
#
#     engine_package.sh BUILT PACKAGE
#
# BUILT is the BUILD_OUT of src/build_engine.sh, and PACKAGE is a new folder. It gets the library, the cubin of each
# architecture beside it, and engine.h with each header that it reaches. A README and the licenses go with them. The
# headers keep their folders of the tree. A caller compiles its sources with the words of the file orior_engine.flags.
# They are each include folder from the top of the package, and the width of the exact integer.
set -eu

TOP="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
BUILT="$(cd "$1" && pwd)"
mkdir -p "$2"
PACKAGE="$(cd "$2" && pwd)"

# the path of $1 from the top of the tree. On Windows the compiler writes D:/a, and cygpath gives it as /d/a
tree_path()
{
    local path="$1"
    command -v cygpath > /dev/null && path="$(cygpath -u "$path")"
    realpath --relative-to="$TOP" "$path"
}

copied=0
for file in "$BUILT"/orior_engine.{dll,lib} "$BUILT"/liborior_engine.so "$BUILT"/*.sm_*.cubin; do
    [ -f "$file" ] || continue
    cp "$file" "$PACKAGE/"
    copied=$((copied + 1))
done
[ "$copied" -ge 2 ] || { echo "  package failed: $BUILT holds no library with its cubin"; exit 1; }

# The include folders and the settings of the engine, from the words that compile each .cu of it. A word -I stands
# alone, and its folder is the next word
WORDS=()
folder=0
while IFS= read -r word; do
    if [ "$folder" = 1 ]; then
        WORDS+=(-I "$word")
        folder=0
        continue
    fi
    case "$word" in
    -I) folder=1 ;;
    -I* | -D*) WORDS+=("$word") ;;
    *) ;;
    esac
done < "$BUILT/orior_engine.words"

# The compiler names each header that engine.h reaches. A backslash at the end of a line continues the rule
HEADERS="$(g++ -MM -std=c++20 "${WORDS[@]}" -x c++ "$TOP/src/cu/engine/engine.h")"
FOLDERS=()
while IFS= read -r header; do
    header="$(tree_path "$header")"
    mkdir -p "$PACKAGE/include/$(dirname "$header")"
    cp "$TOP/$header" "$PACKAGE/include/$header"
done < <(printf '%s\n' "$HEADERS" | sed -e 's/^[^ ]*\.o: *//' -e 's/\\$//' | tr -s ' ' '\n' | grep '\.')

for word in "${WORDS[@]}"; do
    case "$word" in
    -I | -D*) continue ;;
    *) ;;
    esac
    named="$(tree_path "${word#-I}" 2> /dev/null || true)"
    [ -n "$named" ] && [ -d "$PACKAGE/include/$named" ] && FOLDERS+=("-Iinclude/$named")
done
{ printf '%s\n' "${FOLDERS[@]}" | awk '!seen[$0]++'; cat "$BUILT/orior_engine.exact"; } > "$PACKAGE/orior_engine.flags"
cp -r "$TOP/LICENSE" "$TOP/LICENSES" "$PACKAGE/"

ARCHES="$(for file in "$PACKAGE"/*.sm_*.cubin; do file="${file##*.sm_}"; echo "sm_${file%.cubin}"; done | paste -sd' ')"

# What a user of the archive reads first
{
    printf '%s\n' '# The orior engine' '' \
        'Compile a source that includes engine.h with the words of orior_engine.flags, from this folder.' \
        'Compile it with optimization, as -O2 of GCC. With none, the program asks for functions that the library keeps.' \
        'Call platform_open with the bytes of the memory pool before any other call, and platform_close after the last.' \
        'Keep each .cubin file beside the library. The platform loads the one of the architecture of the GPU.' \
        '' '## GPUs' '' "The package has the architectures $ARCHES. A GPU of another architecture does not run the engine."
    if [ -f "$PACKAGE/liborior_engine.so" ]; then
        printf '%s\n' '' '## Limit on Linux' '' \
            'This library does not reach a GPU on Linux. Its platform does not open the driver of CUDA there.' \
            '' '## Threads on Linux' '' \
            'The threads that the library starts hold back every signal. Your program gets its signals on its own threads.' \
            'Do not run your code on a thread of the library where that code has thread storage.'
    fi
} > "$PACKAGE/README.md"

# engine.h compiles from the package alone, with the words that the package gives
printf '#include "engine.h"\n' > "$BUILT/package_check.cpp"
FLAGS=()
while IFS= read -r word; do FLAGS+=("$word"); done < "$PACKAGE/orior_engine.flags"
(cd "$PACKAGE" && g++ -std=c++20 -fsyntax-only "${FLAGS[@]}" "$BUILT/package_check.cpp") ||
    { echo "  package failed: engine.h does not compile from the package"; exit 1; }
echo "  packaged $copied files of the library and $(find "$PACKAGE/include" -name '*.h' | wc -l) headers in $PACKAGE"
