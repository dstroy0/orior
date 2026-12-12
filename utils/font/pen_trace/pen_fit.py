# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#
# The pen fit. It holds each glyph to its print as the pen draws it, with no outline. The pen goes along the path of
# each piece. Its half width goes from the half width at the start to the half width at the end. A sweep takes the
# width down to nothing over the last quarter of the path. Thus the draw is the draw of font_bake.c.
#
# The fit draws the glyph on a grid of GRID units to a cell. The print goes on the same grid through the frame of
# its crop. The cost is the count of cells where the pen and the print do not agree. Coordinate descent then moves
# each point of each piece, moves each piece whole, and changes each width and each tip. A move stays where it
# lowers the cost.
#
# The pieces of a component stay where they are, and they draw as a part of the glyph. A move of a piece onto the
# ink of another piece lowers no cost, because that ink is already under the pen. Thus a piece stays on its stroke.
from multiprocessing import Pool

import numpy as np
from PIL import Image, ImageDraw

import capture
import font_file
import pen

GRID = 5.0
LOW, HIGH = -100.0, 1100.0
SIDE = int((HIGH - LOW) / GRID)
# The steps of a move in design units, each with the step of a width. A step with no width step moves each piece
# whole at its own width, so that a piece far from its ink comes onto it before a width can fall.
STEPS = ((96.0, 0.0), (64.0, 0.0), (48.0, 0.0), (32.0, 16.0), (16.0, 8.0), (8.0, 4.0), (4.0, 2.0))
ROUNDS = 2
WAYS = ((1, 0), (-1, 0), (0, 1), (0, -1), (1, 1), (1, -1), (-1, 1), (-1, -1))
WIDEST = 240.0
NARROWEST = 6.0
CENTERS = LOW + GRID * (np.arange(SIDE) + 0.5)
FINE = 4
LINES = {}
SEEDS = {}


def path_of(kind, coords):
    # The points along the path of a piece, about one to each two cells, and the share of the path at each
    controls = np.array(coords, dtype=float).reshape(-1, 2)
    if kind == "dot" or len(controls) == 1:
        return controls[:1], np.zeros(1)
    rough = np.sum(np.hypot(*np.diff(controls, axis=0).T))
    t = np.linspace(0.0, 1.0, max(4, int(rough / (GRID * 2.0)) + 2))
    points = list(controls)
    while len(points) > 1:
        points = [(1 - t[:, None]) * a + t[:, None] * b for a, b in zip(points, points[1:])]
    return points[0], t


def drawn(piece):
    # The cells under the pen for one piece, as a box of cells and its corner on the grid
    path, t = path_of(piece["kind"], piece["coords"])
    halves = piece["h0"] + (piece["h1"] - piece["h0"]) * t
    if piece["tip"] == "sweep" and piece["kind"] != "dot":
        halves = np.where(t > 0.75, halves * (1.0 - t) / 0.25, halves)
    reach = float(np.max(halves)) + GRID
    left = max(0, int((path[:, 0].min() - reach - LOW) / GRID))
    right = min(SIDE, int((path[:, 0].max() + reach - LOW) / GRID) + 1)
    top = max(0, int((path[:, 1].min() - reach - LOW) / GRID))
    bottom = min(SIDE, int((path[:, 1].max() + reach - LOW) / GRID) + 1)
    if left >= right or top >= bottom:
        return np.zeros((0, 0), dtype=bool), (0, 0)
    # The draw puts a disc at each point and a four-sided piece between each two points, each as wide as the pen
    # there. It draws FINE pixels to a cell. A cell is under the pen where the pixel at its center is in the draw.
    image = Image.new("1", ((right - left) * FINE, (bottom - top) * FINE), 0)
    drawing = ImageDraw.Draw(image)
    xs = ((path[:, 0] - LOW) / GRID - left) * FINE
    ys = ((path[:, 1] - LOW) / GRID - top) * FINE
    # the draw fills each pixel that its edge touches, so each radius is three quarters of a pixel less
    radii = np.maximum(halves / GRID * FINE - 0.75, 0.0)
    for x, y, radius in zip(xs, ys, radii):
        if radius > 0.0:
            drawing.ellipse([x - radius, y - radius, x + radius, y + radius], fill=1)
    if len(xs) > 1:
        way = np.gradient(np.column_stack([xs, ys]), axis=0)
        way /= np.maximum(np.hypot(way[:, 0], way[:, 1]), 1e-9)[:, None]
        across = np.column_stack([-way[:, 1], way[:, 0]]) * radii[:, None]
        for at in range(len(xs) - 1):
            drawing.polygon([(xs[at] + across[at, 0], ys[at] + across[at, 1]),
                             (xs[at + 1] + across[at + 1, 0], ys[at + 1] + across[at + 1, 1]),
                             (xs[at + 1] - across[at + 1, 0], ys[at + 1] - across[at + 1, 1]),
                             (xs[at] - across[at, 0], ys[at] - across[at, 1])], fill=1)
    return np.asarray(image, dtype=bool)[FINE // 2::FINE, FINE // 2::FINE], (top, left)


def placed(mask, corner):
    out = np.zeros((SIDE, SIDE), dtype=np.int16)
    top, left = corner
    out[top:top + mask.shape[0], left:left + mask.shape[1]] += mask
    return out


def put(count, drawn_piece, sign):
    # Add the cells of a drawn piece to the count of pens over each cell, or take them away
    mask, (top, left) = drawn_piece
    count[top:top + mask.shape[0], left:left + mask.shape[1]] += sign * mask


def gain(count, target, old, new):
    # The fall in the cost where the drawn piece `new` takes the place of `old`, counted in the box of the two only
    (old_mask, (old_top, old_left)), (new_mask, (new_top, new_left)) = old, new
    top, left = min(old_top, new_top), min(old_left, new_left)
    bottom = max(old_top + old_mask.shape[0], new_top + new_mask.shape[0])
    right = max(old_left + old_mask.shape[1], new_left + new_mask.shape[1])
    if bottom <= top or right <= left:
        return 0
    here = count[top:bottom, left:right].copy()
    aim = target[top:bottom, left:right]
    before = np.count_nonzero((here > 0) ^ aim)
    here[old_top - top:old_top - top + old_mask.shape[0], old_left - left:old_left - left + old_mask.shape[1]] -= \
        old_mask
    here[new_top - top:new_top - top + new_mask.shape[0], new_left - left:new_left - left + new_mask.shape[1]] += \
        new_mask
    return before - np.count_nonzero((here > 0) ^ aim)


def print_of(folder, name):
    # The print on the grid: 1 where the crop is dark at the center of a cell
    dark = capture.dark_of(folder, name) >= 0.5
    frame = capture.frame_of(folder, name)
    cols = np.round(CENTERS * frame["ux"] + frame["fx"] - 0.5).astype(int)
    rows = np.round(CENTERS * frame["uy"] + frame["fy"] - 0.5).astype(int)
    good_cols = (cols >= 0) & (cols < dark.shape[1])
    good_rows = (rows >= 0) & (rows < dark.shape[0])
    out = np.zeros((SIDE, SIDE), dtype=bool)
    out[np.ix_(good_rows, good_cols)] = dark[np.ix_(rows[good_rows], cols[good_cols])]
    return out


def own_pieces(words_of):
    # The pieces of a block, each with its line number, its points, its half widths, its tip and its other words
    out = []
    for at, words in enumerate(words_of):
        if not words or words[0] not in pen.COUNT:
            continue
        n = pen.COUNT[words[0]]
        first, second, rest = pen.ramp_of(words[1 + n:])
        first = 60.0 if first is None else first
        second = first if second is None else second
        tip = rest[rest.index("tip") + 1] if "tip" in rest else "stop"
        if "tip" in rest:
            rest = rest[:rest.index("tip")] + rest[rest.index("tip") + 2:]
        out.append({"at": at, "kind": words[0], "coords": [float(v) for v in words[1:1 + n]],
                    "h0": first / 2.0, "h1": second / 2.0, "tip": tip, "rest": rest})
    return out


def words_of(piece):
    words = [piece["kind"]] + ["%d" % round(v) for v in piece["coords"]]
    words += ["w", "%d" % round(2.0 * piece["h0"])]
    if piece["kind"] != "dot":
        words.append("%d" % round(2.0 * piece["h1"]))
    words += piece["rest"]
    if piece["tip"] != "stop":
        words += ["tip", piece["tip"]]
    return words


def moves(piece, step, wstep):
    # Each change of a piece at one step: each point in eight ways, the piece whole in eight ways, each width and
    # both widths up and down, and the other tip. A step with no width step moves the piece whole and nothing else.
    coords = piece["coords"]
    if wstep == 0.0:
        for wx, wy in WAYS:
            yield dict(piece, coords=[v + (wx if i % 2 == 0 else wy) * step for i, v in enumerate(coords)])
        return
    for point in range(0, len(coords), 2):
        for wx, wy in WAYS:
            moved = list(coords)
            moved[point] += wx * step
            moved[point + 1] += wy * step
            yield dict(piece, coords=moved)
    if len(coords) > 2:
        for wx, wy in WAYS:
            yield dict(piece, coords=[v + (wx if i % 2 == 0 else wy) * step for i, v in enumerate(coords)])
    half = wstep / 2.0
    for sign in (1.0, -1.0):
        yield dict(piece, h0=piece["h0"] + sign * half)
        if piece["kind"] != "dot":
            yield dict(piece, h1=piece["h1"] + sign * half)
            yield dict(piece, h0=piece["h0"] + sign * half, h1=piece["h1"] + sign * half)
    if piece["kind"] != "dot":
        yield dict(piece, tip="stop" if piece["tip"] == "sweep" else "sweep")


def lawful(piece):
    return (NARROWEST / 2.0 <= piece["h0"] <= WIDEST / 2.0 and NARROWEST / 2.0 <= piece["h1"] <= WIDEST / 2.0
            and all(LOW <= v <= HIGH for v in piece["coords"]))


def shares(count, target):
    under = count > 0
    both = np.count_nonzero(under & target)
    return both / max(1, np.count_nonzero(target)), both / max(1, np.count_nonzero(under))


def keep(lines, seeds):
    # The blocks of the font and of the seeds in each process, given once
    LINES.update(lines)
    SEEDS.update(seeds)


def fit_glyph(job):
    # The glyph fitted from the font and, where the seeds hold it, from its seed. The fit with the lower cost stays.
    folder, name = job
    target = print_of(folder, name)
    words, before, after, cost = fit_block(name, LINES, target)
    source = "font"
    if name in SEEDS:
        lines = dict(LINES)
        lines[name] = SEEDS[name]
        seed_words, _, seed_after, seed_cost = fit_block(name, lines, target)
        if seed_cost < cost:
            words, after, source = seed_words, seed_after, "seed"
    return name, words, before, after, source


def fit_block(name, lines, target):
    # The fit of the block `name` of `lines`: its lines, its shares before, its shares after and its cost after
    fixed = np.zeros((SIDE, SIDE), dtype=np.int16)
    for piece in pen.pieces_of(name, lines):
        if piece["owner"] != name:
            mine = {"kind": piece["kind"], "coords": piece["coords"], "h0": piece["half"][0],
                    "h1": piece["half"][1], "tip": piece["tip"]}
            fixed += placed(*drawn(mine))
    pieces = own_pieces(lines[name])
    masks = [drawn(piece) for piece in pieces]
    count = fixed.copy()
    for mask in masks:
        put(count, mask, 1)
    before = shares(count, target)
    for step, wstep in STEPS:
        for _ in range(ROUNDS):
            better = False
            for index in range(len(pieces)):
                for trial in moves(pieces[index], step, wstep):
                    if not lawful(trial):
                        continue
                    mask = drawn(trial)
                    if gain(count, target, masks[index], mask) > 0:
                        put(count, masks[index], -1)
                        put(count, mask, 1)
                        pieces[index], masks[index] = trial, mask
                        better = True
            if not better:
                break
    after = shares(count, target)
    words = [list(w) for w in lines[name]]
    for piece in pieces:
        words[piece["at"]] = words_of(piece)
    return words, before, after, np.count_nonzero((count > 0) ^ target)


def pen_fit(font, folder, target, procs, names=None, seeds=None):
    # Fit each glyph of the font that has a crop in `folder`, or each of `names`, and write the font to `target`. A
    # glyph that the file `seeds` holds is also fitted from its seed. The report gives each glyph's share of print
    # under the pen and share of pen on the print, before and after, and whether the fit came from the seed.
    _, blocks = pen.read(font)
    lines = {block["name"]: block["lines"] for block in blocks}
    seed_lines = {}
    if seeds:
        seed_lines = {block["name"]: block["lines"] for block in pen.read(seeds)[1] if block["name"] in lines}
    chosen = [b["name"] for b in blocks if not b["component"] and capture.has_crop(folder, b["name"])
              and (names is None or b["name"] in names)]
    report = []
    fitted = {}
    with Pool(max(1, min(procs, len(chosen))), initializer=keep, initargs=(lines, seed_lines)) as pool:
        for name, words, before, after, source in pool.imap_unordered(fit_glyph, [(folder, n) for n in chosen]):
            fitted[name] = words
            report.append("%s under %.3f on %.3f to under %.3f on %.3f from %s" % (name, before[0], before[1],
                                                                                     after[0], after[1], source))
    # The write keeps each item of the font in its place, its layers and its inputs with them, and puts the fitted
    # lines in each fitted glyph
    items = font_file.items_of(font)
    for item in items:
        if item["kind"] == "glyph" and item["name"] in fitted:
            item["lines"] = item["lines"][:1] + [" ".join(words) for words in fitted[item["name"]] if words]
    open(target, "w", encoding="utf-8", newline="\n").write(font_file.text_of(items))
    return sorted(report)
