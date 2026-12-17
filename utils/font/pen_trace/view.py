# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#
# The view of glyphs for a review, COLUMNS to a row. Each glyph fills its outline in a light tint of the color of
# each stroke. On the fill, each piece is a line in the color of its stroke, with a dot at its end. The middle of the
# piece shows the number of the piece and the number of its stroke. The head of each glyph gives its name, its count
# of strokes and its order. With a folder of crops, the print of each glyph is gray, and it shows through the fill.
#
# With the grid, a blue line marks each GRID units of the frame of the glyph, with its value at the edge.
#
# The plain view shows each glyph as the pen draws it: black ink on white, PLAIN_SIDE pixels, PLAIN_COLUMNS to a row.
# It has no print, no tint, no piece line and no text.
import numpy as np
from PIL import Image, ImageDraw, ImageFont

import capture
import check
import pen
import pen_fit

SIDE = 560
COLUMNS = 3
PLAIN_SIDE = 160
PLAIN_COLUMNS = 10
PLAIN_FINE = 4
# the step in units between two lines of the grid
GRID = 100
COLORS = ((200, 0, 0), (0, 130, 0), (0, 0, 220), (200, 120, 0), (150, 0, 150), (0, 140, 140), (100, 100, 0),
          (230, 60, 140), (60, 60, 60), (120, 70, 20), (0, 90, 200), (160, 60, 0), (90, 0, 160))


def tint(color):
    return tuple(int(255 - 0.45 * (255 - value)) for value in color)


def plain_tile_of(name, lines):
    # The draw of pen_fit and font_bake.c: a disc at each point of the path and a four-sided piece between each two
    # points, each as wide as the pen there. The draw is PLAIN_FINE times the size of the tile, and then it shrinks.
    big = PLAIN_SIDE * PLAIN_FINE
    image = Image.new("L", (big, big), 255)
    drawing = ImageDraw.Draw(image)
    unit = big / 1000.0
    for piece in pen.pieces_of(name, lines):
        path, t = pen_fit.path_of(piece["kind"], piece["coords"])
        halves = piece["half"][0] + (piece["half"][1] - piece["half"][0]) * t
        if piece["tip"] == "sweep" and piece["kind"] != "dot":
            halves = np.where(t > 0.75, halves * (1.0 - t) / 0.25, halves)
        xs, ys, radii = path[:, 0] * unit, path[:, 1] * unit, halves * unit
        for x, y, radius in zip(xs, ys, radii):
            drawing.ellipse([x - radius, y - radius, x + radius, y + radius], fill=0)
        if len(xs) > 1:
            way = np.gradient(np.column_stack([xs, ys]), axis=0)
            way /= np.maximum(np.hypot(way[:, 0], way[:, 1]), 1e-9)[:, None]
            across = np.column_stack([-way[:, 1], way[:, 0]]) * radii[:, None]
            for at in range(len(xs) - 1):
                drawing.polygon([(xs[at] + across[at, 0], ys[at] + across[at, 1]),
                                 (xs[at + 1] + across[at + 1, 0], ys[at + 1] + across[at + 1, 1]),
                                 (xs[at + 1] - across[at + 1, 0], ys[at + 1] - across[at + 1, 1]),
                                 (xs[at] - across[at, 0], ys[at] - across[at, 1])], fill=0)
    return image.resize((PLAIN_SIDE, PLAIN_SIDE), Image.LANCZOS).convert("RGB")


def tile_of(name, lines, folder, font, grid):
    if folder and capture.has_crop(folder, name):
        dark = capture.dark_of(folder, name)
        frame = capture.frame_of(folder, name)
        image = Image.fromarray((255 - 110 * (dark >= 0.5)).astype(np.uint8)).convert("RGB")
        scale = SIDE / float(max(image.size))
        image = image.resize((int(image.size[0] * scale), int(image.size[1] * scale)))
    else:
        frame = {"ux": SIDE / 1000.0, "fx": 0.0, "uy": SIDE / 1000.0, "fy": 0.0}
        image, scale = Image.new("RGB", (SIDE, SIDE), "white"), 1.0

    def at(points):
        return [((x * frame["ux"] + frame["fx"]) * scale, (y * frame["uy"] + frame["fy"]) * scale) for x, y in points]

    pieces = pen.pieces_of(name, lines)
    groups = pen.order_of(lines[name])
    stroke_of = {number: stroke for stroke, group in enumerate(groups, 1) for number in group}
    fill = Image.new("RGB", image.size, "white")
    filling = ImageDraw.Draw(fill)
    for number, piece in enumerate(pieces, 1):
        dx, dy, sx, sy = piece["place"]
        color = tint(COLORS[(stroke_of.get(number, 1) - 1) % len(COLORS)])
        for loop in check.loops_of(piece["edges"]):
            if len(loop) > 2:
                filling.polygon(at(np.column_stack([dx + sx * loop[:, 0], dy + sy * loop[:, 1]])), fill=color)
    # The fill multiplies the print, so that the gray of the print shows through the tint
    image = Image.fromarray((np.asarray(image, dtype=np.uint16) * np.asarray(fill) // 255).astype(np.uint8))
    drawing = ImageDraw.Draw(image)
    if grid:
        for value in range(-100, 1101, GRID):
            (x, _), = at([(value, 0)])
            (_, y), = at([(0, value)])
            drawing.line([(x, 0), (x, image.size[1])], fill=(170, 200, 255), width=1)
            drawing.line([(0, y), (image.size[0], y)], fill=(170, 200, 255), width=1)
            drawing.text((x + 2, image.size[1] - 14), str(value), fill=(60, 90, 200), font=font)
            drawing.text((image.size[0] - 34, y + 1), str(value), fill=(60, 90, 200), font=font)
    for number, piece in enumerate(pieces, 1):
        points = at(check.curve_points(piece["kind"], piece["coords"]))
        color = COLORS[(stroke_of.get(number, 1) - 1) % len(COLORS)]
        if len(points) > 1:
            drawing.line(points, fill=color, width=3)
        drawing.ellipse([points[-1][0] - 4, points[-1][1] - 4, points[-1][0] + 4, points[-1][1] + 4], fill=color)
        middle = points[len(points) // 2]
        drawing.text((middle[0] + 4, middle[1] - 8), "%d/%d" % (number, stroke_of.get(number, 0)), fill=color,
                     font=font)
    order = " ".join("+".join(map(str, group)) for group in groups)
    drawing.text((4, 4), "%s, %d strokes: %s" % (name, len(groups), order), fill="black", font=font)
    return image


def view(path, sheet, names, folder=None, grid=False, plain=False):
    _, blocks = pen.read(path)
    lines = {block["name"]: block["lines"] for block in blocks}
    missing = [name for name in names if name not in lines]
    if missing:
        raise SystemExit("no such glyph: " + " ".join(missing))
    font = ImageFont.load_default(15)
    if plain:
        tiles = [plain_tile_of(name, lines) for name in names]
    else:
        tiles = [tile_of(name, lines, folder, font, grid) for name in names]
    width = max(tile.size[0] for tile in tiles)
    height = max(tile.size[1] for tile in tiles)
    columns = min(PLAIN_COLUMNS if plain else COLUMNS, len(tiles))
    rows = (len(tiles) + columns - 1) // columns
    image = Image.new("RGB", (columns * (width + 8), rows * (height + 8)), (225, 225, 225))
    for at, tile in enumerate(tiles):
        image.paste(tile, ((at % columns) * (width + 8), (at // columns) * (height + 8)))
    image.save(sheet)
    return len(tiles)
