#!/usr/bin/env bash
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# who_table.sh: the who table, who.tsv beside this script, given every source the tree holds that it does not
# (who_table.py). The new table is whole under build/ before it takes the place of the old one.
#
#     utils/maint/who/who_table.sh
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../.." && pwd)"
mkdir -p "$TOP/build"
python "$HERE/who_table.py" "$TOP" "$HERE/who.tsv" > "$TOP/build/who.tsv" || exit 1
mv "$TOP/build/who.tsv" "$HERE/who.tsv"
