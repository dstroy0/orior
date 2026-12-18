# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
"""Compare the C table of the noise catalog with Catalog.lean, row for row.

    python3 noise_catalog_check.py <Catalog.lean> <rows printed by noise_catalog_test rows>

The Lean is the source of the catalog, and the kernel checks its theorems. A row of the C table that differs from the
Lean would hold a category that no theorem covers. The check reads the Lean's `catalog` and `names` and prints each row
that differs.
"""
import re
import sys

ROW = re.compile(r"⟨(\d+), \.(\w+), \.(\w+), \.(\w+), \.(\w+), \.(\w+), \.(\w+)⟩")


def lean_rows(text):
    catalog = text[text.index("def catalog"):text.index("def names")]
    names_block = text[text.index("def names"):text.index("theorem names_length")]
    rows = [" ".join(found) for found in ROW.findall(catalog)]
    names = re.findall(r'"([^"]*)"', names_block)
    if len(rows) != len(names):
        raise SystemExit(f"the Lean holds {len(rows)} rows and {len(names)} names")
    return [f"{row}\t{name}" for row, name in zip(rows, names)]


def main():
    with open(sys.argv[1], encoding="utf-8") as lean:
        want = lean_rows(lean.read())
    with open(sys.argv[2], encoding="utf-8") as printed:
        got = [line.rstrip("\n") for line in printed if line.strip()]
    differ = 0
    for at in range(max(len(want), len(got))):
        one = want[at] if at < len(want) else "(no row)"
        other = got[at] if at < len(got) else "(no row)"
        if one != other:
            print(f"  row {at}: the Lean {one!r}, the C {other!r}")
            differ += 1
    print(f"  noise catalog: {len(want)} rows of the Lean, {len(got)} of the C, {differ} differ")
    return 1 if differ else 0


if __name__ == "__main__":
    sys.exit(main())
