#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds proof_twiddle_group_in_field on the renderer of the engine and on the PNG writer of export, into
# build/proof_twiddle_group_in_field, then runs it. The compiler is CC where CC has a value, else cc.
#
# Run evidence/proofs/posits/proof_twiddle_group_in_field/proof_twiddle_group_in_field.sh with no arguments. The
# renderer is its host part alone, and no device runs.
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../.." && pwd)"
RENDER="$TOP/src/cu/engine/render"
EXPORT="$TOP/deps/export/includes"
source "$TOP/utils/tools/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
# One folder for each platform. A Linux shell and a Windows shell can share this tree, and neither runs the binary of
# the other
OUT="$TOP/build/proof_twiddle_group_in_field/$(uname -s | tr "[:upper:]" "[:lower:]")"
mkdir -p "$OUT"

"${CC:-cc}" "${FILE_DEFS_LTO_CC[@]}" -std=c11 -O2 -Wall -Wextra "${EXACT_TYPES_FLAGS[@]}" -I "$RENDER" \
    -o "$OUT/proof_twiddle_group_in_field" "$HERE/proof_twiddle_group_in_field.c" \
    "$RENDER/orior_raster.c" "$RENDER/orior_raster_output.c" "$TOP/deps/base/includes/file_defs/qry/writer"/*.c \
    "$TOP/deps/base/includes/file_defs/ksg/ksg_seal.c" "$TOP/deps/base/includes/file_defs/qry/qry_read.c" \
    "$EXPORT/base/whole_file/whole_file.c" "$EXPORT/formats/png/png_write.c" "$EXPORT"/codecs/deflate/deflate_*.c \
    "$EXPORT/codecs/zip/zip_crc.c" "${PLATFORM_QRY_RUN[@]}" "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" || exit 1
# the picture goes under the top of the tree
cd "$TOP" || exit 1
"$OUT/proof_twiddle_group_in_field"
STATUS=$?
echo "  proof_twiddle_group_in_field test exit $STATUS"
exit "$STATUS"
