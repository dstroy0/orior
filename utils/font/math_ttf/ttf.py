# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
"""ttf.py: a TrueType font file written from its glyphs. Each glyph is closed contours of points in font units with y
up, each point on the outline or the control of a quadratic curve. The file holds the tables head, hhea, maxp, OS/2,
hmtx, cmap, loca, glyf, name and post, and any table past those. The cmap has format 4 for the characters below
U+10000 and format 12 for all of them."""

import struct


class Glyph:
    """One glyph: its name, its characters, its advance in font units, its lean, and its contours. Each contour is a
    list of (x, y, on) with integer x and y."""

    def __init__(self, name, codes, advance, contours):
        self.name = name
        self.codes = list(codes)
        self.advance = int(round(advance))
        self.lean = 0.0
        self.contours = [[(int(round(x)), int(round(y)), bool(on)) for x, y, on in contour] for contour in contours]

    def box(self):
        points = [point for contour in self.contours for point in contour]
        if not points:
            return 0, 0, 0, 0
        xs = [point[0] for point in points]
        ys = [point[1] for point in points]
        return min(xs), min(ys), max(xs), max(ys)


def _checksum(data):
    data = data + b"\0" * ((4 - len(data) % 4) % 4)
    return sum(struct.unpack(">%dI" % (len(data) // 4), data)) & 0xFFFFFFFF


def _glyf_entry(glyph):
    if not glyph.contours:
        return b""
    x_min, y_min, x_max, y_max = glyph.box()
    out = struct.pack(">hhhhh", len(glyph.contours), x_min, y_min, x_max, y_max)
    ends = []
    count = 0
    for contour in glyph.contours:
        count += len(contour)
        ends.append(count - 1)
    out += struct.pack(">%dH" % len(ends), *ends)
    out += struct.pack(">H", 0)
    flags = b""
    xs = b""
    ys = b""
    last_x = 0
    last_y = 0
    for contour in glyph.contours:
        for x, y, on in contour:
            flags += bytes([1 if on else 0])
            xs += struct.pack(">h", x - last_x)
            ys += struct.pack(">h", y - last_y)
            last_x = x
            last_y = y
    return out + flags + xs + ys


def _cmap(pairs):
    """The cmap table of `pairs`, a sorted list of (code, glyph index)."""
    groups = []
    for code, index in pairs:
        if groups and code == groups[-1][1] + 1 and index == groups[-1][2] + (code - groups[-1][0]):
            groups[-1][1] = code
        else:
            groups.append([code, code, index])
    format12 = struct.pack(">HHIII", 12, 0, 16 + 12 * len(groups), 0, len(groups))
    for first, last, index in groups:
        format12 += struct.pack(">III", first, last, index)
    segments = [(first, last, index) for first, last, index in groups if last < 0xFFFF]
    segments.append((0xFFFF, 0xFFFF, 0))
    count = len(segments)
    search = 1
    selector = 0
    while search * 2 <= count:
        search *= 2
        selector += 1
    body = struct.pack(">%dH" % count, *[last for _, last, _ in segments])
    body += struct.pack(">H", 0)
    body += struct.pack(">%dH" % count, *[first for first, _, _ in segments])
    body += struct.pack(">%dH" % count, *[((index - first) & 0xFFFF) if first != 0xFFFF else 1 for first, _, index in segments])
    body += struct.pack(">%dH" % count, *([0] * count))
    format4 = struct.pack(">HHHHHHH", 4, 14 + len(body), 0, count * 2, search * 2, selector, count * 2 - search * 2) + body
    head = struct.pack(">HH", 0, 2)
    head += struct.pack(">HHI", 3, 1, 4 + 16)
    head += struct.pack(">HHI", 3, 10, 4 + 16 + len(format4))
    return head + format4 + format12


def _name(family, style):
    records = [(1, family), (2, style), (4, family + " " + style), (6, (family + "-" + style).replace(" ", ""))]
    strings = b""
    entries = b""
    for name_id, text in records:
        encoded = text.encode("utf-16-be")
        entries += struct.pack(">HHHHHH", 3, 1, 0x409, name_id, len(encoded), len(strings))
        strings += encoded
    return struct.pack(">HHH", 0, len(records), 6 + 12 * len(records)) + entries + strings


def written(path, glyphs, family, style, ascent, descent, x_height, cap_height, extra=None):
    """The font file at `path`. `glyphs` starts with the glyph that draws a character that the font lacks. `extra`
    maps the tag of each table past those to its bytes."""
    glyf = b""
    offsets = []
    for glyph in glyphs:
        offsets.append(len(glyf))
        entry = _glyf_entry(glyph)
        glyf += entry + b"\0" * ((4 - len(entry) % 4) % 4)
    offsets.append(len(glyf))
    loca = struct.pack(">%dI" % len(offsets), *offsets)
    boxes = [glyph.box() for glyph in glyphs if glyph.contours]
    x_min = min(box[0] for box in boxes)
    y_min = min(box[1] for box in boxes)
    x_max = max(box[2] for box in boxes)
    y_max = max(box[3] for box in boxes)
    hmtx = b"".join(struct.pack(">Hh", glyph.advance, glyph.box()[0]) for glyph in glyphs)
    pairs = sorted((code, index) for index, glyph in enumerate(glyphs) for code in glyph.codes)
    points = max(sum(len(contour) for contour in glyph.contours) for glyph in glyphs)
    contours = max(len(glyph.contours) for glyph in glyphs)
    head = struct.pack(">IIIIHHqqhhhhHHhhh", 0x00010000, 0x00010000, 0, 0x5F0F3CF5, 0x000B, 1000, 0, 0,
                       x_min, y_min, x_max, y_max, 0, 8, 2, 1, 0)
    hhea = struct.pack(">IhhhHhhhhhhhhhhhH", 0x00010000, ascent, -descent, 0, max(glyph.advance for glyph in glyphs),
                       x_min, 0, x_max, 1, 0, 0, 0, 0, 0, 0, 0, len(glyphs))
    maxp = struct.pack(">IHHHHHHHHHHHHHH", 0x00010000, len(glyphs), points, contours, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0)
    codes = [code for code, _ in pairs]
    os2 = struct.pack(">HhHHHhhhhhhhhhhh", 4, 500, 400, 5, 0, 650, 600, 0, 75, 650, 600, 0, 350, 50, 250, 0)
    os2 += bytes(10)
    os2 += struct.pack(">IIII", 1, 0, 0, 0)
    os2 += b"ORIR"
    os2 += struct.pack(">HHH", 0x40, min(codes), min(max(codes), 0xFFFF))
    os2 += struct.pack(">hhHHH", ascent, -descent, 0, ascent, descent)
    os2 += struct.pack(">II", 1, 0)
    os2 += struct.pack(">hhHHH", x_height, cap_height, 0, 32, 0)
    post = struct.pack(">IIhhIIIII", 0x00030000, 0, -100, 50, 0, 0, 0, 0, 0)
    tables = {
        b"OS/2": os2,
        b"cmap": _cmap(pairs),
        b"glyf": glyf,
        b"head": head,
        b"hhea": hhea,
        b"hmtx": hmtx,
        b"loca": loca,
        b"maxp": maxp,
        b"name": _name(family, style),
        b"post": post,
    }
    tables.update(extra or {})
    tags = sorted(tables)
    count = len(tags)
    search = 1
    selector = 0
    while search * 2 <= count:
        search *= 2
        selector += 1
    directory = struct.pack(">IHHHH", 0x00010000, count, search * 16, selector, count * 16 - search * 16)
    offset = 12 + 16 * count
    body = b""
    for tag in tags:
        data = tables[tag]
        directory += struct.pack(">4sIII", tag, _checksum(data), offset + len(body), len(data))
        body += data + b"\0" * ((4 - len(data) % 4) % 4)
    font = bytearray(directory + body)
    head_at = offset + sum(len(tables[tag]) + ((4 - len(tables[tag]) % 4) % 4) for tag in tags[: tags.index(b"head")])
    adjustment = (0xB1B0AFBA - _checksum(bytes(font))) & 0xFFFFFFFF
    font[head_at + 8 : head_at + 12] = struct.pack(">I", adjustment)
    with open(path, "wb") as out:
        out.write(bytes(font))
