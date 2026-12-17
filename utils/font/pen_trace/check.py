# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#
# The check of traced outlines against the print. Each piece fills by the nonzero rule on its own. The glyph is the
# union of its pieces, at SUPER points to a pixel of the crop through the frame of the crop.
#
# For each glyph, the report gives the share of printed ink under the outlines and the share of the outlines on
# printed ink. It also gives the move with the least error, in points of that grid and at most SHIFT points. A move
# far from zero shows a shift between the outlines and the print.
#
# The sheet draws each glyph, COLUMNS to a row. It draws the print in gray and the outlines on the print in dark
# gray. It draws the outlines off the print in red and the print outside the outlines in blue.
from multiprocessing import Pool

import numpy as np
from PIL import Image
from skimage import draw

import capture
import pen

SUPER = 4
SHIFT = 4
SIDE = 400
COLUMNS = 16
LINES = {}


def curve_points(kind, values):
    controls = np.array(values).reshape(-1, 2)
    if kind == "line":
        return controls
    t = np.linspace(0.0, 1.0, 24)[:, None]
    points = list(controls)
    while len(points) > 1:
        points = [(1 - t) * a + t * b for a, b in zip(points, points[1:])]
    return points[0]


def loops_of(edges):
    loops, current = [], []
    for kind, values in edges:
        points = curve_points(kind, values)
        if current and np.hypot(*(current[-1] - points[0])) > 0.5:
            loops.append(np.array(current))
            current = []
        current += list(points) if not current else list(points[1:])
    if current:
        loops.append(np.array(current))
    return loops


def union_of(glyph, lines, frame, shape):
    # The union of the pieces at SUPER points to a pixel, with a border of SHIFT points on each side. A move of one
    # quarter pixel is one point of this grid, and a slice of the grid gives each move.
    big = (shape[0] * SUPER + 2 * SHIFT, shape[1] * SUPER + 2 * SHIFT)
    union = np.zeros(big, dtype=bool)
    for piece in pen.pieces_of(glyph, lines):
        dx, dy, sx, sy = piece["place"]
        winding = np.zeros(big, dtype=np.int16)
        for loop in loops_of(piece["edges"]):
            xs = ((dx + sx * loop[:, 0]) * frame["ux"] + frame["fx"]) * SUPER + SHIFT
            ys = ((dy + sy * loop[:, 1]) * frame["uy"] + frame["fy"]) * SUPER + SHIFT
            area = 0.5 * float(np.sum(xs[:-1] * ys[1:] - xs[1:] * ys[:-1]))
            rr, cc = draw.polygon(ys - 0.5, xs - 0.5, big)
            winding[rr, cc] += 1 if area > 0 else -1
        union |= winding != 0
    return union


def cover_of(union, shape, across=0, down=0):
    # The share of each pixel of `shape` that the outlines fill, after a move of `across` and `down` quarter pixels
    part = union[SHIFT - down:SHIFT - down + shape[0] * SUPER, SHIFT - across:SHIFT - across + shape[1] * SUPER]
    return part.reshape(shape[0], SUPER, shape[1], SUPER).mean(axis=(1, 3))


def keep_lines(lines):
    # Each worker takes the lines of the font once, when it starts, and not with each glyph
    LINES.update(lines)


def check_glyph(job):
    folder, glyph = job
    dark = capture.dark_of(folder, glyph)
    union = union_of(glyph, LINES, capture.frame_of(folder, glyph), dark.shape)
    cover = cover_of(union, dark.shape)
    ink, mine = dark >= 0.5, cover >= 0.5
    under = float((ink & mine).sum() / max(1, ink.sum()))
    on = float((ink & mine).sum() / max(1, mine.sum()))
    zero = float(np.abs(cover - dark).sum())
    best = (zero, 0.0, 0.0)
    for down in range(-SHIFT, SHIFT + 1):
        for across in range(-SHIFT, SHIFT + 1):
            if across or down:
                error = float(np.abs(cover_of(union, dark.shape, across, down) - dark).sum())
                if error < best[0]:
                    best = (error, across / float(SUPER), down / float(SUPER))
    tile = np.full(dark.shape + (3,), 255, dtype=np.uint8)
    tile[ink] = (150, 150, 150)
    tile[mine & ~ink] = (230, 0, 0)
    tile[ink & ~mine] = (0, 0, 230)
    tile[ink & mine] = (60, 60, 60)
    return glyph, (under, on, zero, best), tile


def check(source, folder, sheet, procs):
    _, blocks = pen.read(source)
    lines = {b["name"]: b["lines"] for b in blocks}
    glyphs = [b["name"] for b in blocks if not b["component"] and capture.has_crop(folder, b["name"])]
    with Pool(max(1, min(procs, len(glyphs))), keep_lines, (lines,)) as pool:
        results = {g: (r, t) for g, r, t in pool.imap_unordered(check_glyph, [(folder, g) for g in glyphs])}
    columns = min(len(glyphs), COLUMNS)
    rows = (len(glyphs) + columns - 1) // columns
    image = Image.new("RGB", (columns * (SIDE + 10), rows * (SIDE + 10)), "white")
    report = []
    for at, glyph in enumerate(glyphs):
        (under, on, zero, best), tile = results[glyph]
        report.append("%s under %.3f on %.3f error %.0f least %.0f at %+.2f %+.2f"
                      % (glyph, under, on, zero, best[0], best[1], best[2]))
        tile = Image.fromarray(tile)
        side = float(SIDE) / max(tile.size)
        image.paste(tile.resize((int(tile.width * side), int(tile.height * side)), Image.NEAREST),
                    ((at % columns) * (SIDE + 10), (at // columns) * (SIDE + 10)))
    image.save(sheet)
    return report
