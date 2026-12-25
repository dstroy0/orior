#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds mount_check and holds the mount of a tree through FUSE to its rules (includes/platform/posix/linux/linux_mount.c,
# mount_check.c). The checks:
#
#   - `tree`      the folder lists the three files under their folders, at their sizes.
#   - `bytes`     each file reads back as the tree holds it, b.bin across many reads.
#   - `waits`     a read of later.bin waits for the worker and then gives its bytes.
#   - `read only` a write, a new file and a new folder are each refused.
#   - `unmount`   fusermount3 -u ends the server, which exits 0.
#   - `killed`    a server killed with SIGKILL leaves no mount: fusermount3 unmounts the folder.
#   - `refused`   a mount on a folder that is not there fails with exit 1.
#   - `names`     a name of 255 bytes mounts and reads. The tree refuses a name of 256 bytes, ".", "..", and an
#                 empty part.
#
# Linux alone, with /dev/fuse and fusermount3.
#
#     utils/test/includes/platform/posix/linux/mount_check.sh
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../../.." && pwd)"
OUT="$TOP/build/mount_check"
MOUNTED="$OUT/mounted"
mkdir -p "$OUT/expect"
source "$TOP/ui/cli/toolchain_where.sh"
source "$TOP/includes/base/exact_types/exact_types.sh"
cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -Wall -Wextra \
    "${EXACT_TYPES_FLAGS[@]}" -o "$OUT/mount_check" "$HERE/mount_check.c" "${PLATFORM_MOUNT[@]}" \
    "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" ||
    { echo "  build failed: mount_check did not compile"; exit 2; }

checks=0
failed=0
check_that() {
    checks=$((checks + 1))
    if [ "$1" -ne 0 ]; then
        failed=$((failed + 1))
        echo "  FAILED: $2"
    fi
}

# 0 where the folder $1 is a mount of orior: field 5 of a line of mountinfo is its folder, and the type follows the
# word "-"
is_mount() {
    awk -v folder="$1" '$5 == folder { for (at = 6; at < NF; at += 1) if ($at == "-") { found = ($(at + 1) == "fuse.orior"); break } } END { exit !found }' /proc/self/mountinfo
}

# 0 once the folder is a mount and answers, within 10 s. fusermount3 mounts the folder before it hands the server its
# descriptor. A server killed between the two leaves a mount that no one unmounts
mounted() {
    local waited=0
    until is_mount "$1" && stat "$1/small.txt" > /dev/null 2>&1; do
        sleep 0.05
        waited=$((waited + 1))
        [ "$waited" -lt 200 ] || return 1
    done
}

# 0 once the folder is no mount, within 10 s
unmounted() {
    local waited=0
    while is_mount "$1"; do
        sleep 0.05
        waited=$((waited + 1))
        [ "$waited" -lt 200 ] || return 1
    done
}

is_mount "$MOUNTED" && fusermount3 -u "$MOUNTED"
mkdir -p "$MOUNTED"
"$OUT/mount_check" serve "$MOUNTED" &
server=$!
mounted "$MOUNTED"
check_that $? "tree: the folder is mounted"

listed="$(cd "$MOUNTED" && find . -type f -printf '%p %s\n' | sort)"
expected="$(printf './deep/a/b.bin 300000\n./later.bin 100000\n./small.txt 1000\n')"
[ "$listed" = "$expected" ]
check_that $? "tree: the files and their sizes, got: $listed"
[ "$(stat -c %F "$MOUNTED/deep/a")" = "directory" ]
check_that $? "tree: deep/a is a folder"

index=0
for name in small.txt deep/a/b.bin later.bin; do
    "$OUT/mount_check" expect "$index" "$OUT/expect/$index.bin"
    cmp -s "$MOUNTED/$name" "$OUT/expect/$index.bin"
    check_that $? "bytes: $name reads back as the tree holds it"
    index=$((index + 1))
done
# the read above gave later.bin once its worker made it all. A new read of its end comes from the cache or the tree
[ "$(tail -c 4 "$MOUNTED/later.bin" | od -An -tu1 | tr -s ' ')" = "$(tail -c 4 "$OUT/expect/2.bin" | od -An -tu1 | tr -s ' ')" ]
check_that $? "waits: the end of later.bin reads after the worker made it"

(printf 'x' > "$MOUNTED/small.txt") 2> /dev/null
[ $? -ne 0 ]
check_that $? "read only: a write to a file is refused"
(: > "$MOUNTED/new.txt") 2> /dev/null
[ $? -ne 0 ]
check_that $? "read only: a new file is refused"
mkdir "$MOUNTED/new" 2> /dev/null
[ $? -ne 0 ]
check_that $? "read only: a new folder is refused"

fusermount3 -u "$MOUNTED"
wait "$server"
check_that $? "unmount: the server exits 0 after fusermount3 -u"
unmounted "$MOUNTED"
check_that $? "unmount: the folder is no mount"

"$OUT/mount_check" serve "$MOUNTED" &
server=$!
mounted "$MOUNTED"
check_that $? "killed: the folder is mounted again"
kill -9 "$server"
wait "$server" 2> /dev/null
unmounted "$MOUNTED"
check_that $? "killed: the folder is no mount after the server is killed"

"$OUT/mount_check" serve "$OUT/not_there" > "$OUT/refused.txt" 2>&1
[ $? -eq 1 ]
check_that $? "refused: a mount on a folder that is not there exits 1"

for kind in 256 dot dotdot empty; do
    "$OUT/mount_check" named "$kind" "$MOUNTED" > "$OUT/named_$kind.txt" 2>&1
    [ $? -eq 1 ] && ! is_mount "$MOUNTED"
    check_that $? "names: a tree whose path is $kind is refused, and nothing mounts"
done
"$OUT/mount_check" named 255 "$MOUNTED" > "$OUT/named_255.txt" 2>&1 &
server=$!
long="$(printf 'x%.0s' $(seq 1 255))"
waited=0
until [ -f "$MOUNTED/$long" ] || [ "$waited" -ge 200 ]; do
    sleep 0.05
    waited=$((waited + 1))
done
[ "$(head -c 10 "$MOUNTED/$long" | wc -c)" -eq 10 ]
check_that $? "names: a name of 255 bytes mounts, and its file reads"
fusermount3 -u "$MOUNTED"
wait "$server"
check_that $? "names: the server of the 255-byte name exits 0 after fusermount3 -u"

echo "mount_check: $checks checks, $failed failed"
[ "$failed" -eq 0 ]
