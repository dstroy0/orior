#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds ksg_check and holds a file's seal (deps/base/includes/file_defs/ksg) to what ksg.h says it is: its folded root
# against RFC 6962's root of its leaves, pieces of every size, one changed line, no bytes, and a long line. The
# compiler is CC where it is set, else cc.
#
#     utils/test/includes/file_defs/ksg/ksg_check.sh
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../.." && pwd)"
OUT="$TOP/build/ksg"
mkdir -p "$OUT"
source "$TOP/ui/cli/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
# the script would otherwise run a program that an earlier build made under the other name, with or without .exe
rm -f "$OUT/ksg_check" "$OUT/ksg_check.exe" "$OUT/ksg" "$OUT/ksg.exe"

"${CC:-cc}" "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -std=c11 -O2 -Wall -Wextra -o "$OUT/ksg_check" "$HERE/ksg_check.c" \
    "$TOP/deps/base/includes/file_defs/ksg/ksg_seal.c" "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" || exit 1
"$OUT/ksg_check" || exit 1

# the ksg program on the tree's sm_86.gsm: sealed, checked, a relation on line 5 changed and named, and checked once more as
# it was
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*) RANDOMNESS=(-lbcrypt) ;;
    *) RANDOMNESS=() ;;
esac
"${CC:-cc}" "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -std=c11 -O2 -Wall -o "$OUT/ksg" "$TOP/deps/base/includes/file_defs/ksg/ksg.c" \
    "$TOP/deps/base/includes/file_defs/ksg/ksg_approvals.c" "$TOP/deps/base/includes/file_defs/ksg/ksa.c" \
    "$TOP/deps/base/includes/file_defs/ksg/ksg_seal.c" "$TOP/deps/base/includes/codecs/ed25519/ed25519.c" \
    "$TOP/deps/base/includes/codecs/sha512/sha512.c" \
    "${RANDOMNESS[@]}" "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" || exit 1
TRIAL="$OUT/trial"
rm -rf "$TRIAL"
mkdir -p "$TRIAL"
cp "$TOP/src/cu/transpiler/lstar/protocol/table/sm_86.gsm" "$TRIAL/sample.gsm"
failed=0
"$OUT/ksg" seal "$TRIAL/sample.gsm" > "$TRIAL/said.txt" || failed=1
"$OUT/ksg" check "$TRIAL/sample.gsm" > "$TRIAL/said.txt" || failed=1
sed -i '5s/->/->1/' "$TRIAL/sample.gsm"
"$OUT/ksg" check "$TRIAL/sample.gsm" > "$TRIAL/said.txt" && failed=1
grep -q "line 5 differs" "$TRIAL/said.txt" || failed=1
[ "$(grep -c "^  line " "$TRIAL/said.txt")" = 1 ] || failed=1
sed -i '5s/->1/->/' "$TRIAL/sample.gsm"
"$OUT/ksg" check "$TRIAL/sample.gsm" > "$TRIAL/said.txt" || failed=1
if [ "$failed" = 0 ]; then
    echo "  ok   a sealed .gsm holds, its line 5 changed is named alone, and it holds again as it was"
else
    echo "  FAIL a sealed .gsm held, named its changed line alone and held again"
fi

# Its approvals: an approver's keys made, and the seal approved, then checked with the approver asked for. A second
# key that did not approve, asked for and refused. The file changed and sealed again, where its approval does not
# hold. Two approvers that both hold
approved=0
KEYS="$OUT/keys"
rm -rf "$KEYS"
mkdir -p "$KEYS"
"$OUT/ksg" keys ed25519 "$KEYS/approver.ksk" "$KEYS/approver.kpk" > "$TRIAL/said.txt" || approved=1
"$OUT/ksg" keys ed25519 "$KEYS/other.ksk" "$KEYS/other.kpk" > "$TRIAL/said.txt" || approved=1
"$OUT/ksg" keys rsa "$KEYS/no.ksk" "$KEYS/no.kpk" > "$TRIAL/said.txt" && approved=1
"$OUT/ksg" approve "$KEYS/approver.ksk" "$TRIAL/sample.gsm" > "$TRIAL/said.txt" || approved=1
"$OUT/ksg" check --approver "$KEYS/approver.kpk" "$TRIAL/sample.gsm" > "$TRIAL/said.txt" || approved=1
grep -q ": valid" "$TRIAL/said.txt" || approved=1
"$OUT/ksg" check --approver "$KEYS/other.kpk" "$TRIAL/sample.gsm" > "$TRIAL/said.txt" && approved=1
grep -q "no approval is valid by the approver" "$TRIAL/said.txt" || approved=1
cp "$TRIAL/sample.gsm" "$TRIAL/approved.gsm"
sed -i '5s/->/->1/' "$TRIAL/sample.gsm"
"$OUT/ksg" seal "$TRIAL/sample.gsm" > "$TRIAL/said.txt" || approved=1
"$OUT/ksg" check --approver "$KEYS/approver.kpk" "$TRIAL/sample.gsm" > "$TRIAL/said.txt" && approved=1
grep -q ": not valid" "$TRIAL/said.txt" || approved=1
cp "$TRIAL/approved.gsm" "$TRIAL/sample.gsm"
"$OUT/ksg" seal "$TRIAL/sample.gsm" > "$TRIAL/said.txt" || approved=1
"$OUT/ksg" approve "$KEYS/approver.ksk" "$TRIAL/sample.gsm" > "$TRIAL/said.txt" || approved=1
"$OUT/ksg" approve "$KEYS/other.ksk" "$TRIAL/sample.gsm" > "$TRIAL/said.txt" || approved=1
"$OUT/ksg" check --approver "$KEYS/approver.kpk" --approver "$KEYS/other.kpk" "$TRIAL/sample.gsm" \
    > "$TRIAL/said.txt" || approved=1
[ "$(grep -c ": valid" "$TRIAL/said.txt")" = 2 ] || approved=1
if [ "$approved" = 0 ]; then
    echo "  ok   approved, held for its approver, refused for one that did not approve, refused once the file changed" \
         "and was sealed again, and held for two approvers"
else
    echo "  FAIL the approvals held and were refused as they should be"
fi
echo "ksg trial: 2 checks, $((failed + approved)) failed"
[ "$failed" = 0 ] && [ "$approved" = 0 ]
