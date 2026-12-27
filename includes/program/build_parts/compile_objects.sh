# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# compile_objects.sh: sourced by build.sh, by the build of r2d and by the script of the checks, with TOP set. It holds
# the one rule of what compiles again.
#
# A source compiles where it has no object, or where it is newer than its object. Every object of a folder goes where
# the words of the compile changed, or where this file is newer than the stamp of the folder. An object also goes where
# a file that it reads is newer than the stamp, and the call need not name its source. Thus two calls with other
# sources can share a folder.
#
# The compiler writes the files that each object read beside it, as `<object>.d`. They are headers, and the sources that
# a check includes for their static state. One find lists the files that changed, and one grep finds the lists that name
# any of them. It matches a file by its name alone, whichever slash the compiler wrote before it. A name that ends the
# name of another file compiles the readers of that file too, and none less

# The object of the source $2 in the folder $1, under a name from its path, into OBJECT. Windows gives a path with its
# drive as D:/ or as /d/, and no name of a file there holds a colon
object_of() {
    local relative="${2#"$TOP/"}"
    relative="${relative//:/}"
    OBJECT="$1/${relative//\//__}.o"
}

# The object takes the time of the start of its run. A source or a header that changes while it compiles is then newer
object_compiled() {
    local source="$1" object="$2" begun="$3"
    if "${WORDS[@]}" ${FOLDER_WORDS[@]+"${FOLDER_WORDS[@]}"} -MMD -MF "$object.d" -o "$object" "$source" > "$object.log" 2>&1; then
        touch -r "$begun" "$object"
    else
        rm -f "$object"
        : > "$object.failed"
    fi
}

# Each source after the folder $1 compiled there with WORDS and FOLDER_WORDS where its object is not current, JOBS at
# once. The objects go into OBJECTS, in the order of the sources. A source that does not compile leaves its log and the
# mark `<object>.failed`, and the answer is then 1
FOLDER_WORDS=()
compile_objects() {
    local objects="$1" source listed changed words_now
    shift
    local stamp="$objects/compiled.stamp" begun="$objects/compiled.begun.$$"
    words_now="$(printf '%s\n' "${WORDS[@]}" ${FOLDER_WORDS[@]+"${FOLDER_WORDS[@]}"})"
    # a sanitized build also compiles every source where its ignore list is newer, as the words do not change with it
    if [ ! -f "$stamp" ] || [ "${BASH_SOURCE[0]}" -nt "$stamp" ] || [ "$(cat "$stamp")" != "$words_now" ] ||
        { [ -n "${IGNORED:-}" ] && [ "$IGNORED" -nt "$stamp" ]; }; then
        rm -rf "${objects:?}"
    fi
    mkdir -p "$objects"
    printf '%s\n' "$words_now" > "$begun"
    if [ -f "$stamp" ]; then
        # Each name without its folders; sed, since the find of macOS has no -printf. A folder of a build, of Lean or of
        # git holds no source of the tree
        changed="$(find "$TOP/ui" "$TOP/includes" "$TOP/utils/test/src" \( -name build -o -name .lake -o -name .git \) -prune -o \
            \( -name '*.h' -o -name '*.c' \) -newer "$stamp" -print 2>/dev/null | sed 's|.*/||')"
        if [ -n "$changed" ]; then
            printf '%s\n' "$changed" > "$objects/changed"
            while IFS= read -r listed; do
                rm -f "${listed%.d}"
            done < <(grep -r -l -F --include='*.d' -f "$objects/changed" "$objects" 2>/dev/null)
        fi
    fi
    rm -f "$objects"/*.failed
    # The copy keeps the time of the start. A header that changes while a run compiles its readers is then newer than the
    # stamp, and the next run compiles them again
    cp -p "$begun" "$stamp"
    OBJECTS=()
    local running=() answer=0 OBJECT
    for source in "$@"; do
        object_of "$objects" "$source"
        OBJECTS+=("$OBJECT")
        if [ ! -f "$OBJECT" ] || [ "$source" -nt "$OBJECT" ]; then
            if [ "${#running[@]}" -ge "$JOBS" ]; then
                wait "${running[0]}"
                running=(${running[@]+"${running[@]:1}"})
            fi
            object_compiled "$source" "$OBJECT" "$begun" &
            running+=("$!")
        fi
    done
    wait
    rm -f "$begun"
    for source in "$@"; do
        object_of "$objects" "$source"
        if [ -f "$OBJECT.failed" ]; then
            echo "  build failed: ${source#"$TOP/"} did not compile"
            tail -20 "$OBJECT.log"
            answer=1
        fi
    done
    return "$answer"
}
