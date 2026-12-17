# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#
# The base order against a file of stroke medians. Each line of the file is a JSON object, in the form of the
# graphics file of Make Me a Hanzi. It holds a character and the median of each of its strokes, in order. A median
# is a list of points on a grid of 1024 to the em, with y up. The read takes a point x, y to x, 900 - y, then scales
# it by 1000 / 1024 into the units of the font.
#
# The medians of a character move and scale on each axis onto the box of the base strokes. Each stroke and each
# median take POINTS points at equal steps along them. The way between a stroke and a median is the mean distance
# of those points.
#
# The step finds the one to one match of strokes to medians with the least sum of ways. A glyph
# gets the finding "moved" where that match differs from the base order. Its sum must also be less than GAIN of the
# sum of the base order. A stroke gets "back" where its way back to front is less than half its way to its median.
#
# The medians are of a source with its own order, and that order can differ from the base. A finding is a place to
# look, and the print and the order of the base source decide.
import json

import numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy.optimize import linear_sum_assignment

import check
import pen
import view

POINTS = 16
GAIN = 0.8
SIDE = 300


def resample(track):
    track = np.asarray(track, dtype=float)
    steps = np.hypot(*np.diff(track, axis=0).T)
    along = np.concatenate([[0.0], np.cumsum(steps)])
    if along[-1] <= 0:
        return np.repeat(track[:1], POINTS, axis=0)
    at = np.linspace(0.0, along[-1], POINTS)
    return np.column_stack([np.interp(at, along, track[:, 0]), np.interp(at, along, track[:, 1])])


def way(one, two):
    return float(np.mean(np.hypot(*(one - two).T)))


def medians_of(path):
    out = {}
    for raw in open(path, encoding="utf-8"):
        record = json.loads(raw)
        out["uni%04X" % ord(record["character"])] = [
            np.array([(x * 1000.0 / 1024.0, (900.0 - y) * 1000.0 / 1024.0) for x, y in median])
            for median in record["medians"]]
    return out


def strokes_of(name, lines):
    pieces = pen.pieces_of(name, lines)
    return [np.vstack([check.curve_points(pieces[number - 1]["kind"], pieces[number - 1]["coords"])
                       for number in group]) for group in pen.order_of(lines[name])]


def compare(strokes, target):
    # The finding of one glyph: "moved" with its pairs, "back" with its strokes, or None
    mine = [resample(stroke) for stroke in strokes]
    theirs = [resample(median) for median in target]
    every, others = np.vstack(mine), np.vstack(theirs)
    low, high = every.min(axis=0), every.max(axis=0)
    other_low, other_high = others.min(axis=0), others.max(axis=0)
    scale = (high - low) / np.maximum(other_high - other_low, 1.0)
    theirs = [low + (median - other_low) * scale for median in theirs]
    cost = np.array([[way(stroke, median) for median in theirs] for stroke in mine])
    rows, cols = linear_sum_assignment(cost)
    here, best = float(np.trace(cost)), float(cost[rows, cols].sum())
    moved = [(int(row) + 1, int(col) + 1) for row, col in zip(rows, cols) if row != col]
    if moved and best < GAIN * here:
        return "moved", " ".join("%d>%d" % pair for pair in moved) + " way %.0f best %.0f" % (here, best)
    back = [at + 1 for at in range(len(mine)) if way(mine[at][::-1], theirs[at]) < 0.5 * way(mine[at], theirs[at])]
    if back:
        return "back", " ".join(map(str, back))
    return None


def panel(strokes, label, font):
    image = Image.new("RGB", (SIDE, SIDE + 22), "white")
    drawing = ImageDraw.Draw(image)
    for number, stroke in enumerate(strokes, 1):
        points = [(10 + x * (SIDE - 20) / 1000.0, 10 + y * (SIDE - 20) / 1000.0) for x, y in stroke]
        color = view.COLORS[(number - 1) % len(view.COLORS)]
        drawing.line(points, fill=color, width=3)
        drawing.ellipse([points[-1][0] - 4, points[-1][1] - 4, points[-1][0] + 4, points[-1][1] + 4], fill=color)
        drawing.text((points[0][0] + 3, points[0][1] - 16), str(number), fill=color, font=font)
    drawing.text((4, SIDE + 2), label, fill="black", font=font)
    return image


def medians(path, medians_path, report, sheet=None):
    # The findings of each base glyph with medians and the same count of strokes. A glyph whose count differs is
    # "strokes". With a sheet, each glyph with a finding draws its strokes beside its medians.
    _, blocks = pen.read(path)
    lines = {block["name"]: block["lines"] for block in blocks}
    reference = medians_of(medians_path)
    found = []
    for name, words_list in lines.items():
        if name not in reference or not pen.order_of(words_list):
            continue
        strokes = strokes_of(name, lines)
        if len(strokes) != len(reference[name]):
            found.append((name, "strokes", "%d, medians %d" % (len(strokes), len(reference[name]))))
            continue
        result = compare(strokes, reference[name])
        if result:
            found.append((name,) + result)
    with open(report, "w", encoding="utf-8", newline="\n") as out:
        for name, kind, detail in found:
            out.write("%s %s %s\n" % (name, kind, detail))
    if sheet and found:
        font = ImageFont.load_default(15)
        image = Image.new("RGB", (2 * (2 * SIDE + 10), ((len(found) + 1) // 2) * (SIDE + 32)), (225, 225, 225))
        for at, (name, kind, _) in enumerate(found):
            x, y = (at % 2) * (2 * SIDE + 10), (at // 2) * (SIDE + 32)
            image.paste(panel(strokes_of(name, lines), "%s base" % name, font), (x, y))
            image.paste(panel(reference[name], "medians, %s" % kind, font), (x + SIDE, y))
        image.save(sheet)
    counts = {}
    for _, kind, _ in found:
        counts[kind] = counts.get(kind, 0) + 1
    return counts
