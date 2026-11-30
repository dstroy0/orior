# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
"""Writes the case tables of the Unicode code points that the X11 client converts, from UnicodeData.txt.

    python3 -I utils/maint/engine/ucs_case_tables.py [--data PATH] [--out PATH]

The data is UnicodeData.txt of Unicode 18.0.0. Fields 12 and 13 of each line are the simple uppercase and the simple
lowercase mapping of the code point. Without --data, the script fetches the file into build/unicode/18.0.0. The file
must have the SHA-256 below, else the script stops. Thus each run writes the same tables.

Each table is a list of ranges: a first and a last code point, a step of 1 or 2, and a delta that the conversion
adds. A step of 2 holds the runs of Latin Extended-A and the like, where the upper and the lower letters alternate.
The script expands the ranges again and compares them with the mappings. A difference stops the script before it
writes anything.
"""

import hashlib
import os
import sys
import urllib.request

VERSION = "18.0.0"
URL = "https://www.unicode.org/Public/" + VERSION + "/ucd/UnicodeData.txt"
SHA256 = "0736451de439ae7baf1425136617da495e09ee5afbe6e394374db7009ea08950"
TOP = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
DATA = os.path.join(TOP, "build", "unicode", VERSION, "UnicodeData.txt")
OUT = os.path.join(TOP, "includes", "platform", "posix", "linux", "x11_case_tables.h")


def data_read(path):
    """The bytes of the data file at `path`. The script fetches it first where `path` is the default and absent."""
    if (path == DATA) and not os.path.exists(path):
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with urllib.request.urlopen(URL) as answer:
            fetched = answer.read()
        with open(path, "wb") as handle:
            handle.write(fetched)
    with open(path, "rb") as handle:
        data = handle.read()
    found = hashlib.sha256(data).hexdigest()
    if found != SHA256:
        sys.exit("stopped: %s has SHA-256 %s, and Unicode %s has %s" % (path, found, VERSION, SHA256))
    return data


def mappings(data):
    """The deltas of the simple uppercase and the simple lowercase mappings, each a dict of code point to delta."""
    upper = {}
    lower = {}
    for line in data.decode("utf-8").splitlines():
        parts = line.split(";")
        if len(parts) != 15:
            sys.exit("stopped: a line of %d fields, and UnicodeData.txt has 15: %r" % (len(parts), line[:80]))
        point = int(parts[0], 16)
        if parts[12]:
            upper[point] = int(parts[12], 16) - point
        if parts[13]:
            lower[point] = int(parts[13], 16) - point
    return upper, lower


def compressed(mapping):
    """The ranges of `mapping` in the order of their code points: (first, last, step, delta) for each."""
    items = sorted(mapping.items())
    ranges = []
    at = 0
    while at < len(items):
        first, delta = items[at]
        last = first
        # a run of neighbors with one delta
        while (at + 1 < len(items)) and (items[at + 1] == (last + 1, delta)):
            last += 1
            at += 1
        if last > first:
            ranges.append((first, last, 1, delta))
            at += 1
            continue
        # a run of every second code point with one delta
        while (at + 1 < len(items)) and (items[at + 1] == (last + 2, delta)):
            last += 2
            at += 1
        ranges.append((first, last, 2, delta))
        at += 1
    return ranges


def expanded(ranges):
    """The mapping that `ranges` hold, as a dict of code point to delta."""
    mapping = {}
    for first, last, step, delta in ranges:
        for point in range(first, last + 1, step):
            mapping[point] = delta
    return mapping


def table(name, ranges):
    """The C text of the table `name` of `ranges`."""
    lines = ["static const X11CaseRange %s[] = {" % name]
    for first, last, step, delta in ranges:
        lines.append("    {0x%06Xu, 0x%06Xu, %d, %du}," % (first, last, delta, step))
    lines.append("};")
    lines.append("#define %s_COUNT %du" % (name, len(ranges)))
    return "\n".join(lines)


def main():
    path = DATA
    out = OUT
    arguments = sys.argv[1:]
    while arguments:
        word = arguments.pop(0)
        if word == "--data" and arguments:
            path = arguments.pop(0)
        elif word == "--out" and arguments:
            out = arguments.pop(0)
        else:
            sys.exit("stopped: no such argument: %s" % word)
    upper, lower = mappings(data_read(path))
    upper_ranges = compressed(upper)
    lower_ranges = compressed(lower)
    for name, mapping, ranges in (("upper", upper, upper_ranges), ("lower", lower, lower_ranges)):
        if expanded(ranges) != mapping:
            sys.exit("stopped: the %s ranges do not hold the %s mapping" % (name, name))
    text = "\n".join([
        "// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>",
        "// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational",
        "// x11_case_tables.h: the simple case mappings of Unicode %s, from UnicodeData.txt with this SHA-256:" % VERSION,
        "// %s" % SHA256,
        "// utils/maint/engine/ucs_case_tables.py writes this file. Do not edit it by hand",
        "#ifndef X11_CASE_TABLES_H",
        "#define X11_CASE_TABLES_H",
        "",
        "#include \"embed_types.h\"",
        "",
        "// A range of code points that one case conversion moves by the same delta: every `step`th code point from",
        "// `first` to `last`, each plus `delta`",
        "typedef struct",
        "{",
        "    embed_u32 first;",
        "    embed_u32 last;",
        "    embed_i32 delta;",
        "    embed_u32 step;",
        "} X11CaseRange;",
        "",
        "// the code points that have a simple uppercase mapping, in the order of their first code point",
        table("X11_CASE_UPPER", upper_ranges),
        "",
        "// the code points that have a simple lowercase mapping, in the order of their first code point",
        table("X11_CASE_LOWER", lower_ranges),
        "",
        "#endif",
        "",
    ])
    with open(out, "w", encoding="utf-8", newline="\n") as handle:
        handle.write(text)
    print("wrote %s: %d upper ranges for %d code points, %d lower ranges for %d code points" % (
        os.path.relpath(out, TOP), len(upper_ranges), len(upper), len(lower_ranges), len(lower)))


main()
