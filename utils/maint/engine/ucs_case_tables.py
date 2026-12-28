# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
"""Writes the case tables that the X11 client converts keysyms with, from UnicodeData.txt and keysymdef.h.

    python3 -I utils/maint/engine/ucs_case_tables.py [--data PATH] [--keysyms PATH] [--out PATH]

The first source is UnicodeData.txt of Unicode 18.0.0. Fields 12 and 13 of each line are the simple uppercase and the
simple lowercase mapping of the code point. The second source is keysymdef.h of xorgproto at the commit below. A
legacy keysym runs from 0x100 to 0xffff. Where its comment is an exact "U+xxxx", it maps one to one to that code
point, as the header's own rules say. A note in angle brackets or in parentheses is no such mapping.

Without --data or --keysyms, the script fetches the file into build/. Each file must have the SHA-256 below, else the
script stops. Thus each run writes the same tables.

Each case table is a list of ranges. A range is a first and a last code point, a step of 1 or 2, and a delta that the
conversion adds. A step of 2 holds the runs of Latin Extended-A and the like, where the upper and the lower letters
alternate.
The keysym tables map each legacy keysym to its code point, and each such code point back to its keysym.

The script stops before it writes anything in four cases:
- the ranges do not expand back to the mappings
- two legacy keysyms of different values map to one code point, which leaves the way back with no single keysym
- a letter of Latin-1 changes case to a code point past Latin-1 that no legacy keysym holds, other than U+00DF
- an entry of keysymdef.h has a value that no line of the form reads
"""

import hashlib
import os
import re
import sys
import urllib.request

VERSION = "18.0.0"
URL = "https://www.unicode.org/Public/" + VERSION + "/ucd/UnicodeData.txt"
SHA256 = "0736451de439ae7baf1425136617da495e09ee5afbe6e394374db7009ea08950"
KEYSYMS_COMMIT = "4c07fe5426193546b3cadbb64ccaf15a148fb745"
KEYSYMS_URL = ("https://gitlab.freedesktop.org/xorg/proto/xorgproto/-/raw/" + KEYSYMS_COMMIT +
               "/include/X11/keysymdef.h")
KEYSYMS_SHA256 = "292e94a8493c78d32d32f9c56c2db803a214189313093e57aebd7506ebf0cc47"
TOP = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
DATA = os.path.join(TOP, "build", "unicode", VERSION, "UnicodeData.txt")
KEYSYMS = os.path.join(TOP, "build", "xorgproto", KEYSYMS_COMMIT, "keysymdef.h")
OUT = os.path.join(TOP, "deps", "window", "includes", "platform", "posix", "linux", "x11_case_tables.h")
# the exact mapping of a keysym, as the first form of the rules at the head of keysymdef.h writes it
EXACT = re.compile(r"^#define XK_([a-zA-Z_0-9]+)\s+0x([0-9a-f]+)\s*/\* U\+([0-9A-F]{4,6}) (.*) \*/\s*$")
DEFINE = re.compile(r"^#define XK_([a-zA-Z_0-9]+)\s+0x([0-9a-f]+)\b")
# the letter of Latin-1 whose uppercase Xlib gives as 0x1001e9e with no simple mapping of Unicode for it
SHARP_S = 0x00DF


def source_read(path, default, url, sha256, name):
    """The bytes of the file at `path`. The script fetches it from `url` first where `path` is `default` and absent."""
    if (path == default) and not os.path.exists(path):
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with urllib.request.urlopen(url) as answer:
            fetched = answer.read()
        with open(path, "wb") as handle:
            handle.write(fetched)
    with open(path, "rb") as handle:
        data = handle.read()
    found = hashlib.sha256(data).hexdigest()
    if found != sha256:
        sys.exit("stopped: %s has SHA-256 %s, and %s has %s" % (path, found, name, sha256))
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


def legacy_keysyms(data):
    """Each legacy keysym of an exact mapping, as a dict of keysym to code point."""
    found = {}
    for line in data.decode("utf-8").splitlines():
        if not line.startswith("#define XK_"):
            continue
        if DEFINE.match(line) is None:
            sys.exit("stopped: a line of keysymdef.h that no form reads: %r" % line[:80])
        exact = EXACT.match(line)
        if exact is None:
            continue
        keysym = int(exact.group(2), 16)
        point = int(exact.group(3), 16)
        if (keysym < 0x100) or (keysym > 0xFFFF):
            continue
        if (keysym in found) and (found[keysym] != point):
            sys.exit("stopped: keysym 0x%04x maps to U+%04X and to U+%04X" % (keysym, found[keysym], point))
        found[keysym] = point
    return found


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
    """The C text of the case table `name` of `ranges`."""
    lines = ["static const X11CaseRange %s[] = {" % name]
    for first, last, step, delta in ranges:
        lines.append("    {0x%06Xu, 0x%06Xu, %d, %du}," % (first, last, delta, step))
    lines.append("};")
    lines.append("#define %s_COUNT %du" % (name, len(ranges)))
    return "\n".join(lines)


def pairs(name, kind, items):
    """The C text of the table `name` of the struct `kind` and the pairs `items`, in their order."""
    lines = ["static const %s %s[] = {" % (kind, name)]
    for first, second in items:
        lines.append("    {0x%06Xu, 0x%06Xu}," % (first, second))
    lines.append("};")
    lines.append("#define %s_COUNT %du" % (name, len(items)))
    return "\n".join(lines)


def main():
    path = DATA
    keysyms_path = KEYSYMS
    out = OUT
    arguments = sys.argv[1:]
    while arguments:
        word = arguments.pop(0)
        if word == "--data" and arguments:
            path = arguments.pop(0)
        elif word == "--keysyms" and arguments:
            keysyms_path = arguments.pop(0)
        elif word == "--out" and arguments:
            out = arguments.pop(0)
        else:
            sys.exit("stopped: no such argument: %s" % word)
    upper, lower = mappings(source_read(path, DATA, URL, SHA256, "Unicode " + VERSION))
    upper_ranges = compressed(upper)
    lower_ranges = compressed(lower)
    for name, mapping, ranges in (("upper", upper, upper_ranges), ("lower", lower, lower_ranges)):
        if expanded(ranges) != mapping:
            sys.exit("stopped: the %s ranges do not hold the %s mapping" % (name, name))
    legacy = legacy_keysyms(source_read(keysyms_path, KEYSYMS, KEYSYMS_URL, KEYSYMS_SHA256,
                                        "keysymdef.h of xorgproto " + KEYSYMS_COMMIT[:9]))
    back = {}
    for keysym, point in sorted(legacy.items()):
        if (point in back) and (back[point] != keysym):
            sys.exit("stopped: U+%04X has the legacy keysyms 0x%04x and 0x%04x" % (point, back[point], keysym))
        back[point] = keysym
    for point in range(0x100):
        for mapping in (upper, lower):
            moved = point + mapping.get(point, 0)
            if (moved >= 0x100) and (moved not in back) and (point != SHARP_S):
                sys.exit("stopped: U+%04X of Latin-1 changes case to U+%04X, which no legacy keysym holds"
                         % (point, moved))
    text = "\n".join([
        "// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>",
        "// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational",
        "// x11_case_tables.h: the simple case mappings of Unicode %s, from UnicodeData.txt with this SHA-256:"
        % VERSION,
        "// %s." % SHA256,
        "// Also the exact mappings of the legacy keysyms, from keysymdef.h of xorgproto %s with this SHA-256:"
        % KEYSYMS_COMMIT[:9],
        "// %s." % KEYSYMS_SHA256,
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
        "// A legacy keysym and the code point that it maps to one to one",
        "typedef struct",
        "{",
        "    embed_u32 keysym;",
        "    embed_u32 point;",
        "} X11KeysymPoint;",
        "",
        "// A code point and the legacy keysym that maps to it one to one",
        "typedef struct",
        "{",
        "    embed_u32 point;",
        "    embed_u32 keysym;",
        "} X11PointKeysym;",
        "",
        "// the code points that have a simple uppercase mapping, in the order of their first code point",
        table("X11_CASE_UPPER", upper_ranges),
        "",
        "// the code points that have a simple lowercase mapping, in the order of their first code point",
        table("X11_CASE_LOWER", lower_ranges),
        "",
        "// each legacy keysym of an exact mapping, in the order of the keysyms",
        pairs("X11_KEYSYM_POINT", "X11KeysymPoint", sorted(legacy.items())),
        "",
        "// each code point of a legacy keysym, in the order of the code points, with its keysym",
        pairs("X11_POINT_KEYSYM", "X11PointKeysym", sorted((point, keysym) for keysym, point in legacy.items())),
        "",
        "#endif",
        "",
    ])
    with open(out, "w", encoding="utf-8", newline="\n") as handle:
        handle.write(text)
    print("wrote %s: %d upper ranges for %d code points, %d lower ranges for %d code points, %d legacy keysyms" % (
        os.path.relpath(out, TOP), len(upper_ranges), len(upper), len(lower_ranges), len(lower), len(legacy)))


main()
