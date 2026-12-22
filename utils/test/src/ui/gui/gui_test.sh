#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# gui_test.sh: the window's C checked, and one check alone opens a window of its own. ui/cli/build.sh builds the
# command line's library for this machine. The script compiles the view's modules, the window's, its system body and
# the checks' cli_check.c once, on all processors. It compiles each *_test.c here and links it against them and the
# library, several at once. Then each check runs from build/gui_test, one at a time, and the script says its exit as
# the harness reads it. The checks named after it run alone where any are, and a program of its own here, the frame
# bench, by its name. The compiler is CC where the caller sets it, else clang.
set -u
# The checks are guests of the machine: they run niced, below the window and the host's own work.
if [ -z "${ORIOR_GUEST:-}" ]; then
    ORIOR_GUEST=1 exec nice -n 9 "$0" "$@"
fi

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../.." && pwd)"
# The folder of the checks, and the folder under build/ that they run in. A caller such as reddo2d_test.sh sets
# ORIOR_CHECKS and ORIOR_CHECKS_RUN, and the script runs the checks of that folder in place of its own
CHECKS="${ORIOR_CHECKS:-$HERE}"
CHECKS_RUN="${ORIOR_CHECKS_RUN:-gui_test}"
CLI_CHECKS="$TOP/utils/test/src/ui/cli"
WINDOW="$TOP/ui/gui/src"
VIEW=("$TOP/includes/arith" "$TOP/includes/utf8" "$TOP/includes/coverage" "$TOP/includes/font" "$TOP/includes/raster" "$TOP/includes/frame_buffer" "$TOP/includes/glass" "$TOP/includes/window" "$TOP/includes/compositor" "$TOP/includes/vector" "$TOP/includes/reddo/physics" "$TOP/includes/reddo/audio" "$TOP/includes/reddo/reddo2d")
CC="${CC:-clang}"

# the system's body for this machine joins the modules, with the libraries it links. The checks test the body too
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*) HOST="x86_64-pc-windows-msvc"; SUFFIX=".exe"; BODY="$TOP/includes/platform/windows/windows_window.c"
                          BODY_PADS="$TOP/includes/platform/windows/windows_pad.c"
                          BODY_AUDIO="$TOP/includes/platform/windows/windows_audio.c"
                          LIBRARIES=(-lws2_32 -lsynchronization -lsecur32 -lcrypt32 -lshell32 -ladvapi32 -luser32 -lole32 -luuid -lgdi32 -ldwmapi -ld3d12 -ldxgi -ldxguid -lhid) ;;
    # The body of macOS reaches AppKit through the runtime of Objective-C, and links the frameworks it calls
    Darwin) HOST="$(uname -m)-apple-darwin"; SUFFIX=""; BODY="$TOP/includes/platform/posix/macos/macos_window.c"
            BODY_PADS="$TOP/includes/platform/posix/macos/macos_pad.c"
            BODY_AUDIO="$TOP/includes/platform/posix/macos/macos_audio.c"
            LIBRARIES=(-lpthread -lm -lobjc -framework AppKit -framework QuartzCore -framework CoreGraphics -framework CoreFoundation
                       -framework CoreServices -framework IOKit -framework AudioToolbox) ;;
    # The body of Linux speaks the X protocol through its own client, x11_wire.c and x11_wire_requests.c, and links no
    # library of X. A check of Linux links no C library, as ui/cli/build.sh links the program: linux_runtime.c gives its
    # entry, and the check defines program_main
    *) HOST="$(uname -m)-unknown-linux-gnu"; SUFFIX=""; BODY="$TOP/includes/platform/posix/linux/x11_window.c"
       BODY_CLIENT="$TOP/includes/platform/posix/linux/x11_wire.c"
       BODY_REQUESTS="$TOP/includes/platform/posix/linux/x11_wire_requests.c"
       BODY_PADS="$TOP/includes/platform/posix/linux/linux_pad.c"
       BODY_AUDIO="$TOP/includes/platform/posix/linux/linux_audio.c"; LIBRARIES=(-nostdlib -static) ;;
esac
if [ "$(uname -s)" = "Linux" ] && ldd --version 2>&1 | grep -qi musl; then
    HOST="$(uname -m)-alpine-linux-musl"
fi
# The words that a program with no C library compiles with, as words_of and atomic_words_of in ui/cli/build.sh give
# them. No math call sets errno, and the atomics of AArch64 are inline
LIBRARY_WORDS=()
case "$HOST" in
    aarch64*linux*) LIBRARY_WORDS=(-fno-math-errno -mno-outline-atomics) ;;
    *linux*) LIBRARY_WORDS=(-fno-math-errno) ;;
    *) ;;
esac

# MMgr's two include roots, embedded_types' headers, and the capabilities that ui/cli/build.sh gives MMgr. A check
# that includes a CLI header then sees the module layouts that the library has
MMGR="$TOP/includes/mmgr"
MMGR_WORDS=(-I "$MMGR/include" -I "$MMGR/src" -I "$TOP/includes/embedded_types/include" -DMMGR_ENABLE_DMA=0
    -DMMGR_ENABLE_EXTRAM=0 -DMMGR_ALIGN_BYTES=32 -DMMGR_ENABLE_HW_MEM_CAPACITY_CB=1
    -DMMGR_CARCER_OWNERS=1024u
    -DMMGR_CARCER_REGIONS=16u -DMMGR_CARCER_REGION_BYTES=4194304u -DMMGR_CARCER_LARGE_REGION_BYTES=68157440u)
# the window block's parts of the program's own, as ui/cli/build.sh gives them. A check sees the block that the
# library has
WINDOW_WORDS=('-DBLOCK_PARTS_OWN(part_)=part_(TAB_BEADS,2u)part_(THEME_IMAGE,1u)')

source "$HERE/../sanitized.sh"
source "$TOP/ui/cli/lto_words.sh"
# ORIOR_COVERAGE=1 builds the checks for the scan, as ui/cli/build.sh builds its own objects for it. Each module
# compiles with the counters of gcov, into build/gui_test-coverage. Each check links the library that build.sh
# builds for coverage, which holds the runtime of the counters, linux_gcov.c, on Linux. No object is bitcode, as gcov
# reads the objects as the compiler made them. A check that ends adds the counts of its modules to their .gcda
COVERAGE_SUFFIX=""
COVERAGE_WORDS=()
if [ -n "${ORIOR_COVERAGE:-}" ]; then
    COVERAGE_SUFFIX="-coverage"
    COVERAGE_WORDS=(--coverage -fprofile-update=atomic)
    LTO_WORDS=()
    LINK_WORDS=(--coverage)
fi

bash "$TOP/ui/cli/build.sh" library "$HOST" || { echo "test exit 1"; exit 1; }
# the program too, from the same objects: the sessions check starts it as a session's far end
bash "$TOP/ui/cli/build.sh" "$HOST" || { echo "test exit 1"; exit 1; }
CLI_NAME="$(awk -F'\t' '$1 == "cli" { print $2 }' "$TOP/bin_names.tsv")"
LIBRARY="$TOP/build/cli/$HOST$SANITIZE_SUFFIX$COVERAGE_SUFFIX/lib$CLI_NAME.a"
export ORIOR_IMP="$TOP/build/cli/$HOST$SANITIZE_SUFFIX$COVERAGE_SUFFIX/$CLI_NAME$SUFFIX"
RUN="$TOP/build/$CHECKS_RUN$SANITIZE_SUFFIX$COVERAGE_SUFFIX"
mkdir -p "$RUN"
# A program with a catalog of its own, as r2d, links what comes with it ahead of the library, as its build.sh links
# it. The bundler that ui/cli/build.sh built writes it once: the catalog of the program, and the messages of the
# library joined with the program's own
PROGRAM_BUNDLE=()
BUNDLED_PROGRAM="$TOP/ui/${ORIOR_CHECKS_PROGRAM:-}"
if [ -n "${ORIOR_CHECKS_PROGRAM:-}" ] && [ -f "$BUNDLED_PROGRAM/commands.json" ]; then
    BUNDLE_NAME="$(awk -F'\t' '$1 == "plugins_bundle" { print $2 }' "$TOP/bin_names.tsv")"
    CLI="$TOP/ui/cli"
    "$TOP/build/cli/$HOST$SANITIZE_SUFFIX$COVERAGE_SUFFIX/bundle/$BUNDLE_NAME$SUFFIX" "$TOP/ui/plugins" \
        "$CLI/toolchains.json" "$BUNDLED_PROGRAM/commands.json" "$CLI/src/scripts/host.js" "$CLI/release_notes.md" \
        "$CLI/messages" "$BUNDLED_PROGRAM/messages" "$RUN/${ORIOR_CHECKS_PROGRAM}_bundled.c" ||
        { echo "  build failed: the bundler did not write ${ORIOR_CHECKS_PROGRAM}_bundled.c"; echo "test exit 1"; exit 1; }
    PROGRAM_BUNDLE=("$RUN/${ORIOR_CHECKS_PROGRAM}_bundled.c")
fi
sanitized_checks_begin
# Each check saves its state in a new folder of its own. No check reads or writes the reader's state, and no check
# reads what another saved
export ORIOR_HOME="$RUN/home"
# Each git that a check starts signs no commit, whatever the reader's own git sets. A commit of a check is in a tree of
# the check, and a key of the reader has no part in it
export GIT_CONFIG_COUNT=1 GIT_CONFIG_KEY_0=commit.gpgsign GIT_CONFIG_VALUE_0=false
# the checks run the tree's language server, which reads the database under build/, and a tree new to this machine has none
if [ ! -f "$TOP/build/compile_commands.json" ]; then
    "$(command -v python3 || command -v python)" "$TOP/utils/maint/engine/clangd_database.py" > /dev/null || exit 1
fi

# The modules a check can call, compiled here with the check's clock. They are every source of the view and the
# window, without the program's own. They also take the body of this system from the folders of the platform
MODULES=()
[ -n "$BODY" ] && MODULES+=("$BODY")
[ -n "${BODY_CLIENT:-}" ] && MODULES+=("$BODY_CLIENT")
[ -n "${BODY_REQUESTS:-}" ] && MODULES+=("$BODY_REQUESTS")
[ -n "${BODY_PADS:-}" ] && MODULES+=("$BODY_PADS")
[ -n "${BODY_AUDIO:-}" ] && MODULES+=("$BODY_AUDIO")
while IFS= read -r source; do
    case "$source" in
        */main.c) ;;
        */reddo2d/game_compositor/*) ;;
        *) MODULES+=("$source") ;;
    esac
done < <(find "$WINDOW" "${VIEW[@]}" -name '*.c' | sort)

# a name is a check, `<name>_test.c`, or a program of its own here, `<name>.c`, as the frame bench is
TESTS=()
for named in "$@"; do
    if [ -f "$CHECKS/$named.c" ]; then
        TESTS+=("$CHECKS/$named.c")
    else
        TESTS+=("$CHECKS/${named}_test.c")
    fi
done
[ "${#TESTS[@]}" -gt 0 ] || TESTS=("$CHECKS"/*_test.c)

# A check takes -O1, which builds fast. A program of its own here, the bench, takes the window's own -O2. A coverage
# build keeps them. The checks of the window wait on the clock, and at -O0 they answer too slowly for their waits
optimized_of() {
    case "$1" in
        *_test.c) echo -O1 ;;
        *) echo -O2 ;;
    esac
}
COMPILE_WORDS=("--target=$HOST" -std=c11 -g ${LTO_WORDS[@]+"${LTO_WORDS[@]}"} ${SANITIZE_WORDS[@]+"${SANITIZE_WORDS[@]}"} "${MMGR_WORDS[@]}" "${WINDOW_WORDS[@]}"
    ${LIBRARY_WORDS[@]+"${LIBRARY_WORDS[@]}"} ${COVERAGE_WORDS[@]+"${COVERAGE_WORDS[@]}"} -Dclock_milliseconds=test_clock_milliseconds)

# The jobs that run at once: a compile for each processor, and fewer links, as each link optimizes the whole program on
# all processors itself
PROCESSORS="$(nproc 2>/dev/null || echo 4)"
LINKS=$(( PROCESSORS / 4 ))
[ "$LINKS" -ge 2 ] || LINKS=2

# "$@" run in the background after a job ends, where $LIMIT jobs run already. A bash before 4.3 has no wait for the
# next job, as the bash 3.2 of macOS, and looks again after a tenth of a second
WAIT_NEXT=0
if [ "${BASH_VERSINFO[0]}" -gt 4 ] || { [ "${BASH_VERSINFO[0]}" -eq 4 ] && [ "${BASH_VERSINFO[1]}" -ge 3 ]; }; then
    WAIT_NEXT=1
fi
pool_run() {
    while [ "$(jobs -rp | wc -l)" -ge "$LIMIT" ]; do
        if [ "$WAIT_NEXT" -eq 1 ]; then
            wait -n
        else
            sleep 0.1
        fi
    done
    "$@" &
}

# The modules, the checks' support and the check clock are the same in each check. The script compiles them once at
# each optimization that a check takes, each object under a name from its path. Each check links them
OBJECTS="$RUN/objects"
SHARED=("${MODULES[@]}" "$CLI_CHECKS/cli_check.c" "$HERE/test_clock.c")
# the sources of the program in `folder`, in each of its folders, without its main.c
program_sources() {
    local folder="$1" source
    while IFS= read -r source; do
        case "$source" in
            "$folder/main.c") ;;
            *) echo "$source" ;;
        esac
    done < <(find "$folder" -name '*.c' | sort)
}
# Where the caller names the program, each check links it, and its sources compile once with the modules
if [ -n "${ORIOR_CHECKS_PROGRAM:-}" ]; then
    while IFS= read -r source; do
        SHARED+=("$source")
    done < <(program_sources "$BUNDLED_PROGRAM")
fi
compile_one() {
    local optimized="$1" source="$2" object="$3"
    "$CC" "${COMPILE_WORDS[@]}" "$optimized" -I "$TOP/ui/cli/src" -I "$TOP/includes" -c -o "$object" "$source" > "$object.log" 2>&1 || : > "$object.failed"
}
# The optimizations whose objects the script compiled, each between spaces. The bash 3.2 of macOS has no reference to
# a list by its name, and thus each folder's objects come again from the shared sources
COMPILED=" "
LIMIT="$PROCESSORS"
for test in "${TESTS[@]}"; do
    optimized="$(optimized_of "$test")"
    case "$COMPILED" in
        *" $optimized "*) continue ;;
        *) ;;
    esac
    COMPILED="$COMPILED$optimized "
    folder="$OBJECTS/${optimized#-}"
    rm -rf "$folder"
    mkdir -p "$folder"
    for source in "${SHARED[@]}"; do
        relative="${source#"$TOP"/}"
        pool_run compile_one "$optimized" "$source" "$folder/${relative//\//_}.o"
    done
done
wait
SHARED_FAILED=0
for failed in "$OBJECTS"/*/*.failed; do
    [ -f "$failed" ] || continue
    echo "  build failed: ${failed%.o.failed} did not compile"
    tail -20 "${failed%.failed}.log"
    SHARED_FAILED=1
done
if [ "$SHARED_FAILED" -ne 0 ]; then
    echo "test exit 1"
    exit 1
fi

# Each check compiled and linked against the shared objects, the links at once to $LINKS. A check that does not build
# leaves its log and a mark.
#
# A check can be of a program of its own in ui/<program>. That is ORIOR_CHECKS_PROGRAM where the caller sets it, as
# r2d_test.sh sets it for each check of r2d, and its objects are among the shared ones. Else it is the program that the
# name of a check `<program>_test.c` gives. That check compiles every source of the program with it. The check holds
# the state that main.c defines
link_one() {
    local test="$1" name="$2" optimized="$3" source relative program
    local objects=()
    for source in "${SHARED[@]}"; do
        relative="${source#"$TOP"/}"
        objects+=("$OBJECTS/${optimized#-}/${relative//\//_}.o")
    done
    program="$TOP/ui/${name%_test}"
    if [ -z "${ORIOR_CHECKS_PROGRAM:-}" ] && [ -f "$program/build.sh" ] && [ -f "$program/main.c" ]; then
        while IFS= read -r source; do
            objects+=("$source")
        done < <(program_sources "$program")
    fi
    # The objects go to the compiler in a file of words, one quoted path to a line. The list of a program passes the
    # length of a command line of Windows. A path in that file is not a word of the shell, and the shell of Windows
    # does not change it. Thus cygpath writes each path in the form of Windows there
    local words="$RUN/$name.words"
    if command -v cygpath > /dev/null 2>&1; then
        cygpath -m "${objects[@]}" | sed 's/.*/"&"/' > "$words"
    else
        printf '"%s"\n' "${objects[@]}" > "$words"
    fi
    "$CC" "${COMPILE_WORDS[@]}" "$optimized" ${LINK_WORDS[@]+"${LINK_WORDS[@]}"} -o "$RUN/$name$SUFFIX" "$test" "@$words" \
        ${PROGRAM_BUNDLE[@]+"${PROGRAM_BUNDLE[@]}"} -I "$TOP/ui/cli/src" -I "$TOP/includes" \
        "$LIBRARY" "${LIBRARIES[@]}" > "$RUN/$name.log" 2>&1 || : > "$RUN/$name.failed"
}
LIMIT="$LINKS"
for test in "${TESTS[@]}"; do
    name="$(basename "$test" .c)"
    rm -f "$RUN/$name.failed"
    pool_run link_one "$test" "$name" "$(optimized_of "$test")"
done
wait

# The checks run one at a time, in their order, as a check can open a window of its own
for test in "${TESTS[@]}"; do
    name="$(basename "$test" .c)"
    echo "== $name"
    if [ -f "$RUN/$name.failed" ]; then
        echo "  build failed: $name did not compile"
        tail -20 "$RUN/$name.log"
        echo "test exit 1"
        continue
    fi
    rm -rf "$ORIOR_HOME"
    mkdir -p "$ORIOR_HOME"
    (cd "$RUN" && "./$name$SUFFIX")
    sanitized_exit "$name" "$RUN" "$?"
    echo "test exit $?"
done
