# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
"""Writes the class tables of includes/compute/instrument/unicode_class from the Unicode data of the Python library.

    python -I utils/maint/engine/unicode_class_tables.py [--out PATH]

The data is version 16.0.0, and the script stops at any other version. Thus each run writes the same tables.

A run is a first code point with a script and a type, and it lasts to the first code point of the next run. The script
of a code point is the word that its Unicode name starts with. The type is a letter, a mark of category Mn, another
mark, a number, or none of these.

The script stops before it writes anything where the runs do not expand back to the classes."""

import os
import sys
import unicodedata

VERSION = "16.0.0"
TOP = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
OUT = os.path.join(TOP, "includes", "compute", "instrument", "unicode_class", "unicode_class_tables.h")
POINTS = 0x110000
# the one capital whose lower case is two code points, which unicode_class.c holds itself
DOTTED_CAPITAL = 0x0130
# the order of the scripts in unicode_class.h, past the 0 of no script
SCRIPTS = ("ARABIC", "ARMENIAN", "BENGALI", "CJK", "CYRILLIC", "DEVANAGARI", "ETHIOPIC", "GEORGIAN", "GREEK",
           "GUJARATI", "GURMUKHI", "HANGUL", "HEBREW", "HIRAGANA", "KANNADA", "KATAKANA", "KHMER", "LAO", "LATIN",
           "MALAYALAM", "MYANMAR", "ORIYA", "SINHALA", "TAMIL", "TELUGU", "THAANA", "THAI")
LOWER_TYPE = [
    "// a run of code points, each `step`th from `first` to `last`, whose lower case is `delta` away",
    "typedef struct",
    "{",
    "    unsigned int first;",
    "    unsigned int last;",
    "    unsigned int step;",
    "    int delta;",
    "} UnicodeLowerRun;",
    "",
]


def class_of(point):
    """The script and the type of a code point, as their numbers in unicode_class.h."""
    symbol = chr(point)
    name = unicodedata.name(symbol, "")
    script = next((at + 1 for at, one in enumerate(SCRIPTS) if name.startswith(one)), 0)
    category = unicodedata.category(symbol)
    sort = 1 if category[0] == "L" else (2 if category == "Mn" else (3 if category[0] == "M" else 0))
    sort = 4 if sort == 0 and symbol.isalnum() else sort
    if (sort == 1) != symbol.isalpha():
        sys.exit("stopped: U+%04X is a letter by one rule alone" % point)
    return script, sort


def lower_runs():
    """The runs of the code points whose lower case is one other code point: (first, last, step, delta) for each."""
    runs = []
    for point in range(POINTS):
        lower = chr(point).lower()
        if len(lower) != 1:
            if point != DOTTED_CAPITAL:
                sys.exit("stopped: the lower case of U+%04X is %d code points" % (point, len(lower)))
            continue
        delta = ord(lower) - point
        if delta == 0:
            continue
        run = runs[-1] if runs else None
        gap = point - run[1] if run else 0
        if run and run[3] == delta and gap in (1, 2) and (run[0] == run[1] or run[2] == gap):
            run[1], run[2] = point, gap
        else:
            runs.append([point, point, 1, delta])
    held = {point: delta for first, last, step, delta in runs for point in range(first, last + 1, step)}
    if any(held.get(point, 0) != ord(chr(point).lower()) - point for point in range(POINTS) if point != DOTTED_CAPITAL):
        sys.exit("stopped: the runs do not hold the lower case")
    return runs


def hidden_runs():
    """(first, last) for each run of code points that show nothing. The first one starts at 0."""
    runs = []
    for point in range(POINTS):
        if chr(point).isprintable():
            continue
        if runs and runs[-1][1] == point - 1:
            runs[-1][1] = point
        else:
            runs.append([point, point])
    return runs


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
    lower = lower_runs()
    lines += ["};", ""] + LOWER_TYPE
    lines += ["#define UNICODE_LOWER_RUNS %du" % len(lower),
              "static const UnicodeLowerRun s_unicode_lower_runs[UNICODE_LOWER_RUNS] = {"]
    lines += ["    {0x%06Xu, 0x%06Xu, %du, %d}," % tuple(run) for run in lower]
    hidden = hidden_runs()
    lines += ["};", "", "// the code points from `first` to `last`, which show nothing", "typedef struct", "{",
              "    unsigned int first;", "    unsigned int last;", "} UnicodeHiddenRun;", "",
              "#define UNICODE_HIDDEN_RUNS %du" % len(hidden),
              "static const UnicodeHiddenRun s_unicode_hidden_runs[UNICODE_HIDDEN_RUNS] = {"]
    lines += ["    {0x%06Xu, 0x%06Xu}," % tuple(run) for run in hidden]
    lines += ["};", "", "#endif", ""]
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, "w", encoding="utf-8", newline="\n") as handle:
        handle.write("\n".join(lines))
    print("  %d runs of Unicode %s in %s" % (len(runs), VERSION, out))
    return 0


if __name__ == "__main__":
    sys.exit(main())
