# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#
# The audit of a pen font. Each check gives findings, and a finding is a glyph, the name of the check and its
# detail. The report holds one finding to a line.
#
# The order check holds each order to its glyph: an order uses each piece of the glyph once. It looks at the orders
# of the glyphs, the components, the layers and the forms. With a file of classes, the count of strokes of each base
# order must equal the length of the class sequence of its character.
#
# The spur check finds a stroke whose first piece runs back against the next piece. A brush does not write that
# piece. The direction check finds a long piece inside a stroke that runs against the way a brush writes it.
#
# The ink check holds each centerline to the print of its crop. A piece is off where more than OFF of it lies on
# white. The ink is bare where more than BARE of its skeleton lies more than COVER units from every piece. A stroke
# lies on the ink of other strokes where more than SHARE of it is within TWIN units of them. Its pieces are then off.
#
# The bounds check holds each glyph to the bounds of the format. A glyph has PIECES pieces at most, and a piece has
# EDGES edges at most. A font that passes them does not load.
#
# A brush writes a stroke without a lift. Thus the ink of a stroke is one connected part of the print. The parts check
# finds a stroke whose centerline lies on two parts. The second part holds more than PARTS of its points on ink.
import math
from multiprocessing import Pool

import numpy as np
from scipy import ndimage
from scipy.spatial import cKDTree
from skimage.morphology import skeletonize

import capture
import font_file
import pen

# A spur turns TURN degrees or more into the next piece. It is shorter than SHORT units and than half the next piece.
TURN = 140.0
SHORT = 200.0
# a piece of LONG units or more that lies within FLAT of flat or upright has a way that a brush writes it
LONG = 120.0
FLAT = 0.25
OFF = 0.15
COVER = 45.0
BARE = 0.04
TWIN = 14.0
SHARE = 0.6
PARTS = 0.08
SAMPLES = 40
PIECES = 64
EDGES = 32
LINES = {}


def blocks_of(path):
    # The words of the lines of each glyph block of the font, by name
    return {item["name"]: [line.split() for line in item["lines"]]
            for item in font_file.items_of(path) if item["kind"] == "glyph"}


def classes_of(path):
    # The class sequence of each character of a file of classes. Each line holds a character in hex and its
    # sequence, one digit to a stroke. A line that does not start with a hex code holds no character.
    out = {}
    for raw in open(path, encoding="utf-8"):
        words = raw.split()
        if len(words) >= 2:
            try:
                out["uni%04X" % int(words[0], 16)] = words[1]
            except ValueError:
                continue
    return out


def numbers_wrong(groups, count):
    # The detail of an order that does not use each of `count` pieces once, else None
    numbers = sorted(number for group in groups for number in group)
    if numbers == list(range(1, count + 1)):
        return None
    return "pieces %s of %d" % (" ".join(map(str, numbers)), count)


def orders(path, classes=None):
    items = font_file.items_of(path)
    lines = {item["name"]: [line.split() for line in item["lines"]] for item in items if item["kind"] == "glyph"}
    found = []
    for name, words_list in lines.items():
        groups = pen.order_of(words_list)
        if not groups:
            continue
        wrong = numbers_wrong(groups, len(pen.pieces_of(name, lines)))
        if wrong:
            found.append((name, "order", wrong))
        if classes and name in classes and len(classes[name]) != len(groups):
            found.append((name, "strokes", "%d, classes %d" % (len(groups), len(classes[name]))))
    for layer in (item for item in items if item["kind"] == "layer"):
        for inner in layer["items"]:
            words = inner["lines"][0].split()
            if inner["kind"] == "text" and words and words[0] == "order":
                if words[1] not in lines:
                    found.append((words[1], "order", "layer %s: no such glyph" % layer["tag"]))
                    continue
                wrong = numbers_wrong(pen.groups_of(words[2:]), len(pen.pieces_of(words[1], lines)))
                if wrong:
                    found.append((words[1], "order", "layer %s: %s" % (layer["tag"], wrong)))
            elif inner["kind"] == "form":
                form_lines = dict(lines)
                form_lines[" form"] = [line.split() for line in inner["lines"]]
                wrong = numbers_wrong(pen.order_of(form_lines[" form"]), len(pen.pieces_of(" form", form_lines)))
                if wrong:
                    found.append((inner["name"], "order", "form %s: %s" % (layer["tag"], wrong)))
    return found


def ends(piece):
    # The first point, the last point, the way out of the first point and the way into the last point of a piece
    values = piece["coords"]
    points = [(values[at], values[at + 1]) for at in range(0, len(values), 2)]
    if len(points) == 1:
        return points[0], points[0], None, None
    first = (points[1][0] - points[0][0], points[1][1] - points[0][1])
    last = (points[-1][0] - points[-2][0], points[-1][1] - points[-2][1])
    return points[0], points[-1], first, last


def turn(first, second):
    # The angle in degrees from the way into the end of `first` to the way out of the start of `second`
    _, _, _, way_in = ends(first)
    _, _, way_out, _ = ends(second)
    if way_in is None or way_out is None:
        return 0.0
    size = math.hypot(*way_in) * math.hypot(*way_out)
    if size == 0:
        return 0.0
    cos = (way_in[0] * way_out[0] + way_in[1] * way_out[1]) / size
    return math.degrees(math.acos(max(-1.0, min(1.0, cos))))


def length(piece):
    start, end, _, _ = ends(piece)
    return math.hypot(end[0] - start[0], end[1] - start[1])


def spur_pieces(lines):
    # Each spur of the base: the glyph, the stroke, the piece, and the block and the index there that hold the piece
    found = []
    for name, words_list in lines.items():
        if not name.startswith("uni"):
            continue
        groups = pen.order_of(words_list)
        if not groups:
            continue
        pieces = pen.pieces_of(name, lines)
        for stroke, group in enumerate(groups, 1):
            if len(group) < 2:
                continue
            first, second = pieces[group[0] - 1], pieces[group[1] - 1]
            if turn(first, second) >= TURN and length(first) < min(SHORT, 0.5 * length(second)):
                found.append((name, stroke, group[0], first["owner"], first["index"]))
    return found


def spurs(lines):
    return [(name, "spur", "stroke %d piece %d" % (stroke, number))
            for name, stroke, number, _, _ in spur_pieces(lines)]


def way_of(piece):
    # The move from the start of a piece to its end, where the piece is LONG units or more, else None
    start, end, _, _ = ends(piece)
    dx, dy = end[0] - start[0], end[1] - start[1]
    return (dx, dy) if math.hypot(dx, dy) >= LONG else None


def flat(way):
    return way is not None and abs(way[1]) <= FLAT * abs(way[0])


def upright(way):
    return way is not None and abs(way[0]) <= FLAT * abs(way[1])


def directions(lines):
    # A flat piece runs to the right, and an upright piece runs down. The end of a hook runs up or to the left. Thus a
    # piece may run that way where no later piece of its stroke runs down or to the right. A stroke of one piece may
    # run to the left, as a flat 丿 does. It may also run up to the right, as the third stroke of 氵 does.
    found = []
    for name, words_list in lines.items():
        if not name.startswith("uni"):
            continue
        pieces = pen.pieces_of(name, lines)
        for stroke, group in enumerate(pen.order_of(words_list), 1):
            ways = [way_of(pieces[number - 1]) for number in group]
            for place, number in enumerate(group):
                way = ways[place]
                later = any((flat(other) and other[0] > 0) or (upright(other) and other[1] > 0)
                            for other in ways[place + 1:])
                if flat(way) and way[0] < 0 and later:
                    found.append((name, "direction", "stroke %d piece %d left" % (stroke, number)))
                if upright(way) and way[1] < 0 and (later or (len(group) == 1 and way[0] <= 0)):
                    found.append((name, "direction", "stroke %d piece %d up" % (stroke, number)))
    return found


def bounds(lines):
    # Each glyph of more than PIECES pieces, and each piece of more than EDGES edges after it
    found = []
    for name, words_list in lines.items():
        pieces = 0
        run = 0
        for words in words_list:
            if not words:
                continue
            if words[0] == "edge":
                run += 1
                if run == EDGES + 1:
                    found.append((name, "edges", "piece %d" % pieces))
                continue
            run = 0
            if words[0] in pen.COUNT:
                pieces += 1
        if pieces > PIECES:
            found.append((name, "pieces", "%d" % pieces))
    return found


def sampled(piece):
    # SAMPLES points of a piece at equal steps of its parameter
    controls = np.array(piece["coords"]).reshape(-1, 2)
    t = np.linspace(0.0, 1.0, SAMPLES)[:, None]
    points = list(controls)
    while len(points) > 1:
        points = [(1 - t) * a + t * b for a, b in zip(points, points[1:])]
    return np.repeat(points[0][None, :], SAMPLES, axis=0) if points[0].ndim == 1 else points[0]


def keep_lines(lines):
    # Each worker takes the lines of the font once, when it starts
    LINES.update(lines)


def ink_of(job):
    folder, name = job
    dark = capture.dark_of(folder, name)
    frame = capture.frame_of(folder, name)
    parts, _ = ndimage.label(dark >= 0.5)
    every, part_of, off = [], [], {}
    for number, piece in enumerate(pen.pieces_of(name, LINES), 1):
        points = sampled(piece)
        every.append(points)
        cols = np.clip(np.round(points[:, 0] * frame["ux"] + frame["fx"] - 0.5).astype(int), 0, dark.shape[1] - 1)
        rows = np.clip(np.round(points[:, 1] * frame["uy"] + frame["fy"] - 0.5).astype(int), 0, dark.shape[0] - 1)
        part_of.append(parts[rows, cols])
        share = float((dark[rows, cols] < 0.5).mean())
        if share > OFF:
            off[number] = share
    groups = pen.order_of(LINES[name])
    found = []
    for at, group in enumerate(groups):
        hit = np.concatenate([part_of[number - 1] for number in group])
        hit = hit[hit > 0]
        counts = np.sort(np.bincount(hit)[1:])[::-1] if len(hit) else []
        if len(counts) > 1 and counts[1] > PARTS * len(hit):
            found.append((name, "parts", "stroke %d %.2f" % (at + 1, counts[1] / len(hit))))
        others = [every[number - 1] for other, rest in enumerate(groups) if other != at for number in rest]
        if not others:
            continue
        mine = np.vstack([every[number - 1] for number in group])
        if (cKDTree(np.vstack(others)).query(mine)[0] < TWIN).mean() > SHARE:
            for number in group:
                off.setdefault(number, OFF + 0.01)
    found += [(name, "off", "piece %d %.2f" % (number, share)) for number, share in sorted(off.items())]
    rows, cols = np.nonzero(skeletonize(dark >= 0.5))
    if len(rows) and every:
        skeleton = np.stack([(cols + 0.5 - frame["fx"]) / frame["ux"], (rows + 0.5 - frame["fy"]) / frame["uy"]], 1)
        bare = float((cKDTree(np.vstack(every)).query(skeleton)[0] > COVER).mean())
        if bare > BARE:
            found.append((name, "bare", "%.3f" % bare))
    return found


def ink(lines, folder, procs):
    names = [name for name in lines if name.startswith("uni") and capture.has_crop(folder, name)]
    if not names:
        return []
    with Pool(max(1, min(procs, len(names))), keep_lines, (lines,)) as pool:
        return [finding for found in pool.imap(ink_of, [(folder, name) for name in names], chunksize=8)
                for finding in found]


def audit(path, report, folder=None, classes_path=None, procs=1):
    # Each check on the font at `path`. The ink check runs where the call has a folder of crops. The report goes to
    # `report`, and the answer is the count of findings of each check.
    lines = blocks_of(path)
    found = orders(path, classes_of(classes_path) if classes_path else None)
    found += bounds(lines) + spurs(lines) + directions(lines)
    if folder:
        found += ink(lines, folder, procs)
    with open(report, "w", encoding="utf-8", newline="\n") as out:
        for name, kind, detail in found:
            out.write("%s %s %s\n" % (name, kind, detail))
    counts = {}
    for _, kind, _ in found:
        counts[kind] = counts.get(kind, 0) + 1
    return counts
