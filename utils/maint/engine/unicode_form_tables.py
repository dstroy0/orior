# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
"""Writes the tables of includes/compute/instrument/unicode_form from the Unicode data of the Python library.

    python -I utils/maint/engine/unicode_form_tables.py [--out PATH]

The data is version 16.0.0, and the script stops at any other version. Thus each run writes the same tables.

A part is a code point with the one or two code points that it decomposes to. Only the first of the two decomposes
again. A pair is two code points with the one that they compose to. A run is a first and a last code point whose
marks have one class. The syllables of Hangul follow a rule, and unicode_form.c holds it.

The script stops before it writes anything where the tables do not give the forms that the library gives."""

import os
import sys
import unicodedata

VERSION = "16.0.0"
TOP = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
OUT = os.path.join(TOP, "includes", "compute", "instrument", "unicode_form", "unicode_form_tables.h")
POINTS = 0x110000
HANGUL = range(0xAC00, 0xD7A4)
# the most code points that one decomposes to
PARTS = 4


def parts_of():
    """(point, first, second) for each code point that decomposes, with a second of 0 where it goes to one."""
    rows = []
    for point in range(POINTS):
        words = unicodedata.decomposition(chr(point)).split()
        if point in HANGUL or not words or words[0].startswith("<"):
            continue
        if len(words) > 2:
            sys.exit("stopped: U+%04X decomposes to %d code points" % (point, len(words)))
        rows.append((point, int(words[0], 16), int(words[1], 16) if len(words) == 2 else 0))
    held = {row[0]: row[1:] for row in rows}
    for point in range(POINTS):
        if point in HANGUL:
            continue
        walk, tail = point, []
        while walk in held:
            walk, second = held[walk]
            if second:
                tail.insert(0, second)
        found = [walk] + tail
        if len(found) > PARTS or found != [ord(one) for one in unicodedata.normalize("NFD", chr(point))]:
            sys.exit("stopped: the parts of U+%04X are not its decomposition" % point)
    return rows


def pairs_of(parts):
    """(first, second, point) for each two code points that compose, in the order of the first two."""
    return sorted((first, second, point) for point, first, second in parts
                  if second and unicodedata.normalize("NFC", chr(first) + chr(second)) == chr(point))


def runs_of():
    """(first, last, class) for each run of marks with one class that is not 0."""
    runs = []
    for point in range(POINTS):
        order = unicodedata.combining(chr(point))
        if order == 0:
            continue
        if runs and runs[-1][1] == point - 1 and runs[-1][2] == order:
            runs[-1][1] = point
        else:
            runs.append([point, point, order])
    return runs


def table(kind, name, count, rows, line):
    return ["#define %s %du" % (count, len(rows)), "static const %s %s[%s] = {" % (kind, name, count)] + [
        "    " + line % tuple(row) for row in rows] + ["};", ""]


def main():
    out = OUT
    if len(sys.argv) == 3 and sys.argv[1] == "--out":
        out = sys.argv[2]
    elif len(sys.argv) != 1:
        sys.exit("stopped: no such arguments: %s" % " ".join(sys.argv[1:]))
    if unicodedata.unidata_version != VERSION:
        sys.exit("stopped: this Python holds Unicode %s, and the tables are of %s"
                 % (unicodedata.unidata_version, VERSION))
    parts = parts_of()
    pairs = pairs_of(parts)
    runs = runs_of()
    lines = [
        "// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>",
        "// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational",
        "// unicode_form_tables.h: the parts, the pairs and the classes of marks of Unicode %s." % VERSION,
        "// utils/maint/engine/unicode_form_tables.py writes this file. Do not edit it by hand",
        "#ifndef UNICODE_FORM_TABLES_H",
        "#define UNICODE_FORM_TABLES_H",
        "",
        "// a code point and what it decomposes to. `second` is 0 where that is one code point",
        "typedef struct",
        "{",
        "    unsigned int point;",
        "    unsigned int first;",
        "    unsigned int second;",
        "} UnicodeFormPart;",
        "",
        "// two code points and the one that they compose to",
        "typedef struct",
        "{",
        "    unsigned int first;",
        "    unsigned int second;",
        "    unsigned int point;",
        "} UnicodeFormPair;",
        "",
        "// the code points from `first` to `last`, marks of the class `order`",
        "typedef struct",
        "{",
        "    unsigned int first;",
        "    unsigned int last;",
        "    unsigned int order;",
        "} UnicodeFormRun;",
        "",
    ]
    lines += table("UnicodeFormPart", "s_unicode_form_parts", "UNICODE_FORM_PART_COUNT", parts,
                   "{0x%06Xu, 0x%06Xu, 0x%06Xu},")
    lines += table("UnicodeFormPair", "s_unicode_form_pairs", "UNICODE_FORM_PAIR_COUNT", pairs,
                   "{0x%06Xu, 0x%06Xu, 0x%06Xu},")
    lines += table("UnicodeFormRun", "s_unicode_form_runs", "UNICODE_FORM_RUN_COUNT", runs,
                   "{0x%06Xu, 0x%06Xu, %du},")
    lines += ["#endif", ""]
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, "w", encoding="utf-8", newline="\n") as handle:
        handle.write("\n".join(lines))
    print("  %d parts, %d pairs and %d runs of Unicode %s in %s" % (len(parts), len(pairs), len(runs), VERSION, out))
    return 0


if __name__ == "__main__":
    sys.exit(main())
