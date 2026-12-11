# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#
# A whole font file: its statements, its glyph blocks and its layers. A `category` and a `glyph` begin a block that
# ends with `end`. A `layer` begins a block that holds `order` lines and `form` blocks, and its own `end` closes it.
# A seed takes glyphs out of a font for a fit. A merge puts traced glyphs into a font.
import pen


def items_of(path):
    # The font as a list of items. An item is a line of text, a glyph with its name and lines, or a layer. A layer
    # holds its first line, its tag and its items. A layer item is a line of text or a form with its name and lines.
    items = []
    lines = open(path, encoding="utf-8").read().split("\n")
    if lines and lines[-1] == "":
        lines.pop()
    at = 0
    while at < len(lines):
        words = lines[at].split()
        if words and words[0] in ("glyph", "category"):
            close = lines.index("end", at + 1)
            kind = "glyph" if words[0] == "glyph" else "block"
            items.append({"kind": kind, "name": words[1], "lines": lines[at:close + 1]})
            at = close + 1
        elif words and words[0] == "layer":
            layer = {"kind": "layer", "tag": words[1], "head": lines[at], "items": []}
            at += 1
            while lines[at] != "end":
                inner = lines[at].split()
                if inner and inner[0] == "form":
                    close = lines.index("end", at + 1)
                    layer["items"].append({"kind": "form", "name": inner[1], "lines": lines[at:close + 1]})
                    at = close + 1
                else:
                    layer["items"].append({"kind": "text", "lines": [lines[at]]})
                    at += 1
            items.append(layer)
            at += 1
        else:
            items.append({"kind": "text", "lines": [lines[at]]})
            at += 1
    return items


def text_of(items):
    out = []
    for item in items:
        if item["kind"] == "layer":
            out.append(item["head"])
            for inner in item["items"]:
                out += inner["lines"]
            out.append("end")
        else:
            out += item["lines"]
    return "\n".join(out) + "\n"


def blocks_of(path):
    # The blocks of a traced pen file. Each holds its name, whether it is a component, its first line, and its
    # lines between the first line and `end`.
    _, blocks = pen.read(path)
    return [{"name": b["name"], "component": b["component"], "head": b["head"],
             "lines": [" ".join(w) for w in b["lines"] if w and w[0] != "end"]} for b in blocks]


def put(items, item, before):
    # Put the item in the place of the item of the same kind and name, else before the item at `before`
    for at, old in enumerate(items):
        if old["kind"] == item["kind"] and old.get("name") == item["name"]:
            items[at] = item
            return
    items.insert(before, item)


def merge(font, traced, tag, source):
    # Each component of the traced file goes into the base. Each glyph goes into the base, or into the layer `tag`
    # as a form. A new block goes before the first layer, and a new form goes last in its layer. A block of the same
    # name takes the place of the old one. A new layer goes last in the font, with `source` where the merge has one.
    items = items_of(font)
    first_layer = next((at for at, item in enumerate(items) if item["kind"] == "layer"), len(items))
    layer = None
    if tag is not None:
        layer = next((item for item in items if item["kind"] == "layer" and item["tag"] == tag), None)
        if layer is None:
            head = "layer %s" % tag + (' source "%s"' % source if source else "")
            layer = {"kind": "layer", "tag": tag, "head": head, "items": []}
            items.append(layer)
    counts = {"component": 0, "glyph": 0, "form": 0}
    for block in blocks_of(traced):
        if block["component"] or layer is None:
            put(items, {"kind": "glyph", "name": block["name"], "lines": [block["head"]] + block["lines"] + ["end"]},
                first_layer)
            first_layer = next((at for at, item in enumerate(items) if item["kind"] == "layer"), len(items))
            counts["component" if block["component"] else "glyph"] += 1
        else:
            put(layer["items"], {"kind": "form", "name": block["name"],
                                 "lines": ["form %s" % block["name"]] + block["lines"] + ["end"]}, len(layer["items"]))
            counts["form"] += 1
    used_first(items)
    open(font, "w", encoding="utf-8", newline="\n").write(text_of(items))
    return counts


def used_first(items):
    # Move each component before the first block that uses it, as the font must define a name before its use. A
    # component that a component uses moves before that component in the same way.
    moved = True
    while moved:
        moved = False
        place = {item["name"]: at for at, item in enumerate(items) if item["kind"] == "glyph"}
        for at, item in enumerate(items):
            if item["kind"] != "glyph":
                continue
            for line in item["lines"]:
                words = line.split()
                if words and words[0] == "use" and place.get(words[1], -1) > at:
                    items.insert(at, items.pop(place[words[1]]))
                    moved = True
                    break
            if moved:
                break


def seed(font, target, glyphs, suffix):
    # The named glyphs of the font's base and each component they use, with no edge, after the font's statements.
    # A suffix goes on the name of each component and each use of it. A merge then leaves the base's own
    # components as they are.
    items = items_of(font)
    head = []
    for item in items:
        if item["kind"] != "text":
            break
        head += item["lines"]
    head += [line for item in items if item["kind"] == "block" for line in item["lines"]]
    lines = {item["name"]: [line.split() for line in item["lines"][1:-1]] for item in items if item["kind"] == "glyph"}
    first = {item["name"]: item["lines"][0] for item in items if item["kind"] == "glyph"}
    for glyph in glyphs:
        if glyph not in lines:
            raise SystemExit("the font has no glyph %s" % glyph)
    components = set()
    for glyph in glyphs:
        components |= pen.used_by(glyph, lines)

    def named(name):
        return name + suffix if name in components else name

    out = list(head)
    for name in sorted(components) + list(glyphs):
        out.append("glyph %s" % named(name) if name in components else first[name])
        for w in lines[name]:
            if not w or w[0] == "edge":
                continue
            if w[0] == "use":
                w = ["use", named(w[1])] + w[2:]
            out.append(" ".join(w))
        out.append("end")
    open(target, "w", encoding="utf-8", newline="\n").write("\n".join(out) + "\n")
    return len(components)
