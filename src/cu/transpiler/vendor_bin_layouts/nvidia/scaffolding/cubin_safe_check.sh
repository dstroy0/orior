#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds cubin_safe_check and holds cubin_safe to one case a rule against the part's machine file, then reads every
# cubin named on the host. Nothing goes to a device.
#
#     src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding/cubin_safe_check.sh [<cubin>...]
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../../.." && pwd)"
source "$TOP/ui/cli/toolchain_where.sh"
source "$TOP/includes/file_defs/file_defs.sh"
source "$TOP/includes/base/exact_types/exact_types.sh"
CUB="$TOP/src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding"
KRS="$TOP/includes/text/parsers"
OUT="$TOP/build/cubin_safe"
mkdir -p "$OUT"

cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -Wall -Wextra -o "$OUT/cubin_safe_check" "$HERE/cubin_safe_check.c" "$HERE/cubin_safe_check_launch.c" "$HERE/cubin_safe_check_constant.c" "$TOP"/src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_safe/*.c \
    "$TOP/src/cu/transpiler/vendor_bin_layouts/nvidia/tables/nvidia_read.c" "$TOP/src/cu/transpiler/vendor_bin_layouts/nvidia/tables/choices.c" \
    "$TOP/src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_write.c" "$TOP/src/cu/transpiler/vendor_bin_layouts/container_write.c" "$TOP/src/cu/transpiler/vendor_bin_layouts/container_pattern.c" "$TOP/src/cu/transpiler/vendor_bin_layouts/container_layout.c" "$TOP"/src/cu/transpiler/vendor_bin_layouts/nvidia/sass_assemble/*.c "$TOP"/src/cu/transpiler/vendor_bin_layouts/nvidia/sass_machine/*.c "${FILE_DEFS_FORMATS[@]}" "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" || exit 1
"$OUT/cubin_safe_check" "$TOP/src/cu/transpiler/lstar/protocol/table/sm_86.khw" "$@"
STATUS=$?
echo "  cubin safe check exit $STATUS"
exit "$STATUS"
