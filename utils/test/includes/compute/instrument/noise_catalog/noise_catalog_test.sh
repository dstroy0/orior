#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds noise_catalog_test, runs its cases, and compares its table with Catalog.lean.
#
#     utils/test/includes/compute/instrument/noise_catalog/noise_catalog_test.sh
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../.." && pwd)"
source "$TOP/ui/cli/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
OUT="$TOP/build/noise_catalog"
mkdir -p "$OUT"

cc "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -std=c11 -O2 -Wall -Wextra "${EXACT_TYPES_FLAGS[@]}" \
    -o "$OUT/noise_catalog_test" "$HERE/noise_catalog_test.c" "$TOP/deps/arto/includes/compute/instrument/noise_catalog/"*.c \
    "$TOP/deps/arto/includes/compute/period/period.c" "$TOP/deps/arto/includes/compute/period/period_host.c" \
    "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" || exit 1

"$OUT/noise_catalog_test" || exit 1
"$OUT/noise_catalog_test" rows > "$OUT/rows.txt" || exit 1
python3 -I "$HERE/noise_catalog_check.py" "$TOP/theory/noise_catalog/NoiseCatalog/Catalog.lean" "$OUT/rows.txt"
