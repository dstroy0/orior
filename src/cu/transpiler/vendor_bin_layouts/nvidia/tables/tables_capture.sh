#!/usr/bin/env sh
# The tables of the vendor, captured from its disassembler, on Linux, for every key container given. The script
# builds the hook, and runs the disassembler over each container with the hook loaded before the C library. It writes
# every copy of it to `<out>/<name>.capture`. Run inside the container that the tables job starts, with the folder of
# the tree mounted.
#
#     tables_capture.sh <nvdisasm> <out> <hook.c> [<build word>...] -- <cubin>...
#
# The build words follow the hook: MMgr's include folders, its settings and the sources of its line. The shell expands
# a source that names a folder's files, as `<folder>/*.c` does.
#
# Exit 0 where the script captured every container. Exit 1 where no `--` comes before the containers, where the hook
# did not build, or where the disassembler failed on one.
set -u
nvdisasm="$1"
out="$2"
shift 2
build=""
while [ $# -gt 0 ] && [ "$1" != "--" ]; do
    build="$build $1"
    shift
done
if [ $# -eq 0 ]; then
    exit 1
fi
shift
mkdir -p "$out"
# shellcheck disable=SC2086
cc -std=c11 -O2 -fPIC -shared -o "$out/tables_intercept.so" $build -ldl || exit 1
code=0
for cubin in "$@"; do
    name=$(basename "$cubin" .cubin)
    LD_PRELOAD="$out/tables_intercept.so" OMP_NUM_THREADS=1 "$nvdisasm" "$cubin" > "$out/$name.capture" 2> "$out/$name.err"
    if [ $? -ne 0 ]; then
        echo "tables: $name: the disassembler did not end clean" >&2
        code=1
    fi
done
exit $code
