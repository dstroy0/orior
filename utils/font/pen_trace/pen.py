# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#
# The blocks of a pen file. A block begins with `glyph` and ends with `end`. A glyph with a character has the
# character after its name. A glyph without one is a component. A piece is a line, a quad, a cubic or a dot, with
# its points, then `w` and its widths, then its other words. An `edge` line after a piece is a part of its outline.

COUNT = {"line": 4, "quad": 6, "cubic": 8, "dot": 2}


def read(path):
    # The head of the file and its glyph blocks. The head is each line before the first glyph. A block holds its
    # first line, its name, whether it is a component, and the words of each line up to and with its `end`. A line
    # between two blocks is not a part of either. A font with layers reads through font_file.
    head, blocks = [], []
    current = None
    for raw in open(path, encoding="utf-8"):
        words = raw.split()
        if words and words[0] == "glyph" and current is None:
            current = {"head": raw.rstrip("\n"), "name": words[1], "component": len(words) < 3, "lines": []}
            blocks.append(current)
            continue
        if current is None:
            if not blocks:
                head.append(raw.rstrip("\n"))
            continue
        current["lines"].append(words)
        if words and words[0] == "end":
            current = None
    return head, blocks


def write(path, head, blocks, lines_of):
    # The head, then each block with the lines that `lines_of` gives for its name, else its own lines
    out = list(head)
    for block in blocks:
        out.append(block["head"])
        out += [" ".join(words) for words in lines_of.get(block["name"], block["lines"]) if words]
    open(path, "w", encoding="utf-8", newline="\n").write("\n".join(out) + "\n")


def is_number(word):
    try:
        float(word)
        return True
    except ValueError:
        return False


def ramp_of(rest):
    # The width at the start, the width at the end and the other words of a piece. A piece with no `w` has no
    # widths, and `w` with one number gives the same width at both ends.
    rest = list(rest)
    if "w" not in rest:
        return None, None, rest
    at = rest.index("w")
    first = float(rest[at + 1])
    if at + 2 < len(rest) and is_number(rest[at + 2]):
        return first, float(rest[at + 2]), rest[:at] + rest[at + 3:]
    return first, first, rest[:at] + rest[at + 2:]


def place_of(words):
    # The place of a `use`: its move across and down, and its two scales as parts of one
    values = [float(v) for v in words[2:]]
    dx, dy = values[0], values[1]
    sx = values[2] / 100.0 if len(values) > 2 else 1.0
    sy = values[3] / 100.0 if len(values) > 3 else sx
    return dx, dy, sx, sy


def joined(outer, inner):
    # The place of a use inside a use, in the frame of the outer glyph
    dx, dy, sx, sy = outer
    ix, iy, ax, ay = inner
    return dx + sx * ix, dy + sy * iy, sx * ax, sy * ay


def uses_of(lines):
    # Each `use` of a glyph: its line, the name of its component, and its move and scales in percent
    return [(at, w[1], [float(v) for v in w[2:6]]) for at, w in enumerate(lines) if w and w[0] == "use"]


def pieces_of(name, lines, place=(0.0, 0.0, 1.0, 1.0)):
    # Each piece of the glyph `name` with its components expanded. A piece holds the glyph that owns it, its index
    # there, its kind and its points in the frame of the top glyph. It also holds its two half widths, its tip, its
    # place, its words and its edges.
    out = []
    index = 0
    current = None
    for w in lines[name]:
        if not w:
            continue
        if w[0] == "use":
            out += pieces_of(w[1], lines, joined(place, place_of(w)))
            current = None
        elif w[0] in COUNT:
            n = COUNT[w[0]]
            dx, dy, sx, sy = place
            coords = [dx + sx * float(w[1 + i]) if i % 2 == 0 else dy + sy * float(w[1 + i]) for i in range(n)]
            first, second, rest = ramp_of(w[1 + n:])
            first = 60.0 if first is None else first
            second = first if second is None else second
            scale = (sx * sy) ** 0.5
            tip = rest[rest.index("tip") + 1] if "tip" in rest else "stop"
            current = {"owner": name, "index": index, "kind": w[0], "coords": coords, "words": w,
                       "half": (first * scale / 2.0, second * scale / 2.0), "tip": tip, "place": place, "edges": []}
            out.append(current)
            index += 1
        elif w[0] == "edge" and current is not None:
            current["edges"].append((w[1], [float(v) for v in w[2:]]))
    return out


def groups_of(words):
    # The strokes of the words of an order, after `order` and before `source`. Each stroke is a list of the numbers
    # of its pieces, and `+` joins two pieces of one stroke.
    groups = []
    for word in words:
        if word == "source":
            break
        groups.append([int(number) for number in word.split("+")])
    return groups


def order_of(lines):
    # The strokes of the first order of a block, or no stroke where the block has no order
    for words in lines:
        if words and words[0] == "order":
            return groups_of(words[1:])
    return []


def used_by(name, lines, found=None):
    # The names of the components that the glyph `name` uses, at any depth
    found = set() if found is None else found
    for w in lines[name]:
        if w and w[0] == "use" and w[1] not in found:
            found.add(w[1])
            used_by(w[1], lines, found)
    return found
