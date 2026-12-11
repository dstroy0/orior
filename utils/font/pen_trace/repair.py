# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#
# The repairs of a pen font, in place.
#
# The cut takes each spur that the audit finds out of the block that holds it, with its edges. Each order that
# counts through that block then takes the new numbers of its pieces: the glyphs, the components, the layer orders
# and the forms.
#
# The swap puts two strokes of the base order of a glyph in the place of each other.
#
# The replace puts each glyph block of a file of blocks in the place of the block of the same name. A block with no
# match goes in at the end. Then each component goes in before the first block that uses it.
import audit
import font_file
import pen


def renumbered(words, keep):
    # The words of an order with each piece at its new number. A piece that leaves drops out of its stroke.
    tail = words.index("source") if "source" in words else len(words)
    groups = []
    for group in words[:tail]:
        numbers = [str(keep[int(number) - 1]) for number in group.split("+") if keep[int(number) - 1]]
        groups.append("+".join(numbers))
    return groups + words[tail:]


def kept(name, lines, cut):
    # The new number of each piece of the glyph `name`, or 0 where the piece leaves
    keep, count = [], 0
    for piece in pen.pieces_of(name, lines):
        if (piece["owner"], piece["index"]) in cut:
            keep.append(0)
        else:
            count += 1
            keep.append(count)
    return keep


def cut(path):
    items = font_file.items_of(path)
    glyphs = {item["name"]: item for item in items if item["kind"] == "glyph"}
    lines = {name: [line.split() for line in item["lines"]] for name, item in glyphs.items()}
    gone = {(owner, index) for _, _, _, owner, index in audit.spur_pieces(lines)}
    if not gone:
        return 0
    keep_of = {name: kept(name, lines, gone) for name in glyphs}
    for name, item in glyphs.items():
        out, index, dropping = [], 0, False
        for line in item["lines"]:
            words = line.split()
            if words and words[0] in pen.COUNT:
                dropping = (name, index) in gone
                index += 1
            elif not words or words[0] != "edge":
                dropping = False
            if dropping:
                continue
            if words and words[0] == "order":
                line = " ".join(["order"] + renumbered(words[1:], keep_of[name]))
            out.append(line)
        item["lines"] = out
    for layer in (item for item in items if item["kind"] == "layer"):
        for inner in layer["items"]:
            words = inner["lines"][0].split()
            if inner["kind"] == "text" and words and words[0] == "order" and words[1] in keep_of:
                inner["lines"] = [" ".join(["order", words[1]] + renumbered(words[2:], keep_of[words[1]]))]
            elif inner["kind"] == "form":
                form_lines = dict(lines)
                form_lines[" form"] = [line.split() for line in inner["lines"]]
                keep = kept(" form", form_lines, gone)
                inner["lines"] = [" ".join(["order"] + renumbered(line.split()[1:], keep))
                                  if line.split()[:1] == ["order"] else line for line in inner["lines"]]
    open(path, "w", encoding="utf-8", newline="\n").write(font_file.text_of(items))
    return len(gone)


def swap(path, jobs):
    # Each job is a glyph and the numbers of two strokes of its base order. The answer is the new order lines.
    items = font_file.items_of(path)
    jobs = dict((name, (first, second)) for name, first, second in jobs)
    changed = []
    for item in items:
        if item["kind"] != "glyph" or item["name"] not in jobs:
            continue
        first, second = jobs.pop(item["name"])
        for at, line in enumerate(item["lines"]):
            words = line.split()
            if words[:1] == ["order"]:
                tail = words.index("source") if "source" in words else len(words)
                groups = words[1:tail]
                groups[first - 1], groups[second - 1] = groups[second - 1], groups[first - 1]
                item["lines"][at] = " ".join(["order"] + groups + words[tail:])
                changed.append("%s %s" % (item["name"], item["lines"][at]))
                break
    if jobs:
        raise SystemExit("no glyph with an order: " + " ".join(sorted(jobs)))
    open(path, "w", encoding="utf-8", newline="\n").write(font_file.text_of(items))
    return changed


def replace(target, blocks):
    items = font_file.items_of(target)
    new = [item for item in font_file.items_of(blocks) if item["kind"] == "glyph"]
    place = {item["name"]: at for at, item in enumerate(items) if item["kind"] == "glyph"}
    added = 0
    for block in new:
        if block["name"] in place:
            items[place[block["name"]]] = block
        else:
            items.append(block)
            added += 1
    font_file.used_first(items)
    open(target, "w", encoding="utf-8", newline="\n").write(font_file.text_of(items))
    return len(new) - added, added
