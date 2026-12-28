# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
"""Writes the class tables of includes/compute/instrument/unicode_class from the Unicode data of the Python library.

    python -I utils/maint/engine/unicode_class_tables.py [--out PATH]

The data is version 16.0.0, and the script stops at any other version. Thus each run writes the same tables.

A run is a first code point with a script and a type, and it lasts to the first code point of the next run. The script
of a code point is the word that its Unicode name starts with. The type is a letter, a mark of category Mn, another
mark, or none of these.

The script stops before it writes anything where the runs do not expand back to the classes."""

import os
import sys
import unicodedata

VERSION = "16.0.0"
TOP = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
OUT = os.path.join(TOP, "includes", "compute", "instrument", "unicode_class", "unicode_class_tables.h")
POINTS = 0x110000
# the order of the scripts in unicode_class.h, past the 0 of no script
SCRIPTS = ("ARABIC", "ARMENIAN", "BENGALI", "CJK", "CYRILLIC", "DEVANAGARI", "ETHIOPIC", "GEORGIAN", "GREEK",
           "GUJARATI", "GURMUKHI", "HANGUL", "HEBREW", "HIRAGANA", "KANNADA", "KATAKANA", "KHMER", "LAO", "LATIN",
           "MALAYALAM", "MYANMAR", "ORIYA", "SINHALA", "TAMIL", "TELUGU", "THAANA", "THAI")


def class_of(point):
    """The script and the type of a code point, as their numbers in unicode_class.h."""
    symbol = chr(point)
    name = unicodedata.name(symbol, "")
    script = next((at + 1 for at, one in enumerate(SCRIPTS) if name.startswith(one)), 0)
    category = unicodedata.category(symbol)
    sort = 1 if category[0] == "L" else (2 if category == "Mn" else (3 if category[0] == "M" else 0))
    if (sort == 1) != symbol.isalpha():
        sys.exit("stopped: U+%04X is a letter by one rule alone" % point)
    return script, sort


def main():
    out = OUT
    if len(sys.argv) == 3 and sys.argv[1] == "--out":
        out = sys.argv[2]
    elif len(sys.argv) != 1:
        sys.exit("stopped: no such arguments: %s" % " ".join(sys.argv[1:]))
    if unicodedata.unidata_version != VERSION:
        sys.exit("stopped: this Python holds Unicode %s, and the tables are of %s"
                 % (unicodedata.unidata_version, VERSION))
    classes = [class_of(point) for point in range(POINTS)]
    runs = [(point,) + classes[point] for point in range(POINTS)
            if point == 0 or classes[point] != classes[point - 1]]
    ends = [run[0] for run in runs[1:]] + [POINTS]
    if any(classes[point] != run[1:] for run, end in zip(runs, ends) for point in range(run[0], end)):
        sys.exit("stopped: the runs do not hold the classes")
    lines = [
        "// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>",
        "// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational",
        "// unicode_class_tables.h: the runs of the script and the type of each code point of Unicode %s." % VERSION,
        "// utils/maint/engine/unicode_class_tables.py writes this file. Do not edit it by hand",
        "#ifndef UNICODE_CLASS_TABLES_H",
        "#define UNICODE_CLASS_TABLES_H",
        "",
        "// a run from `first` to the first code point of the next run",
        "typedef struct",
        "{",
        "    unsigned int first;",
        "    unsigned char script;",
        "    unsigned char type;",
        "} UnicodeClassRun;",
        "",
        "#define UNICODE_CLASS_RUNS %du" % len(runs),
        "static const UnicodeClassRun s_unicode_class_runs[UNICODE_CLASS_RUNS] = {",
    ]
    lines += ["    {0x%06Xu, %du, %du}," % run for run in runs]
    lines += ["};", "", "#endif", ""]
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, "w", encoding="utf-8", newline="\n") as handle:
        handle.write("\n".join(lines))
    print("  %d runs of Unicode %s in %s" % (len(runs), VERSION, out))
    return 0


if __name__ == "__main__":
    sys.exit(main())
