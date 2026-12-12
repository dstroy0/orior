# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#
# The layer of a region in the font. Each glyph of the forms file goes into the layer as a form. Each character that
# the match gives as an order and that has no form takes an order line. The order lines stand before the forms of
# the layer, by code. A line or a form for a glyph takes the place of the old one.
import font_file
import match
import pen


def write(font, match_path, forms, tag, source):
    # Put the forms and the order lines into the layer `tag` of the font, and give the counts
    formed = set()
    if forms:
        _, blocks = pen.read(forms)
        formed = {block["name"] for block in blocks if not block["component"]}
        font_file.merge(font, forms, tag, source)
    orders = {}
    for code, (kind, strokes) in match.kinds_of(match_path).items():
        name = "uni" + code
        if kind == "order" and name not in formed:
            orders[name] = 'order %s %s source "%s"' % (name, " ".join(strokes), source)
    items = font_file.items_of(font)
    layer = next((item for item in items if item["kind"] == "layer" and item["tag"] == tag), None)
    if layer is None:
        layer = {"kind": "layer", "tag": tag, "head": 'layer %s source "%s"' % (tag, source), "items": []}
        items.append(layer)
    kept = []
    for item in layer["items"]:
        words = item["lines"][0].split() if item["kind"] == "text" else []
        if words and words[0] == "order" and (words[1] in orders or words[1] in formed):
            continue
        kept.append(item)
    lines = [{"kind": "text", "lines": [orders[name]]} for name in sorted(orders, key=lambda name: int(name[3:], 16))]
    first_form = next((at for at, item in enumerate(kept) if item["kind"] == "form"), len(kept))
    layer["items"] = kept[:first_form] + lines + kept[first_form:]
    open(font, "w", encoding="utf-8", newline="\n").write(font_file.text_of(items))
    return {"orders": len(orders), "forms": len(formed)}
