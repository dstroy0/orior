# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#
# The codes of a layer are the ideographs of the base that the encoding of the region holds. A file of codes holds
# one hex code to a line.


def codes(font, out, encoding):
    # Write to `out` the code of each ideograph of the base that the encoding holds, and give the count
    found = []
    for raw in open(font, encoding="utf-8"):
        words = raw.split()
        if not words or words[0] != "glyph" or len(words) < 3 or not words[2].startswith("U+"):
            continue
        code = int(words[2][2:], 16)
        if not (0x3400 <= code <= 0x9FFF or 0x20000 <= code <= 0x3FFFF):
            continue
        try:
            chr(code).encode(encoding)
        except UnicodeEncodeError:
            continue
        found.append("%04X" % code)
    open(out, "w", encoding="ascii", newline="\n").write("\n".join(found) + "\n")
    return len(found)


def codes_of(path):
    # The hex codes of a file of codes, the first word of each line
    return [raw.split()[0] for raw in open(path, encoding="ascii") if raw.strip()]
