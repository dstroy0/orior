# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#
# The fit of a pen to the print. A round has two passes. The first pass fits each glyph with each component fixed:
# the points of its pieces, and the move and two scales of each use. The second pass fits each component: its
# points, against the glyphs that use it, with the rest of each glyph fixed. After the rounds, each component takes
# widths from the printed thickness along its uses, divided by the scale of each use. Each glyph takes widths for
# its own pieces.
#
# The print of a glyph is its crop, read at GRID points across and down its em box through the frame of the crop.
# The cost of a fit is the mean square way between the points of the pen and the printed centerline, in both
# directions. Each piece weighs the same in the way from the pen.
#
# A wide stage moves each stroke whole. A stroke far from its print then comes onto its ink, and no end of a piece
# leaves its stroke for the ink of another stroke. The narrow stages then move each point and each piece.
from math import comb
from multiprocessing import Pool

import numpy as np
from scipy import ndimage
from scipy.spatial import cKDTree
from skimage.morphology import skeletonize

import capture
import pen

GRID = 250
UNIT = 1000.0 / GRID
MOVES = ((1, 0), (-1, 0), (0, 1), (0, -1), (1, 1), (1, -1), (-1, 1), (-1, -1))
# each stage: the step of a point or a move in units, the step of a scale in percent, and the clip of the cost.
# A wide clip lets a stroke far from its printed place feel its pull. The narrow clip then keeps a stroke from the
# pull of a printed stroke that is not its own.
STAGES = ((48, 6, 200.0), (24, 6, 120.0), (12, 3, 60.0), (6, 2, 40.0), (3, 1, 40.0))
# the widest clip of a narrow stage, where the pen must stay on the ink
NARROW = 60.0
# A seed that a hand put on its strokes takes the narrow stages only. A wide stage can pull the end of a piece over
# a gap of white onto the ink of another stroke. The steps of a narrow stage are then too short to bring it back.
PLACED = tuple(stage for stage in STAGES if stage[2] <= NARROW)
REFS = {}


def reference(folder, glyph):
    # The print of a glyph at the points of the grid, in units. It holds the ink, the centerline and the way from
    # each point to the centerline. It also holds the way from each point of ink to the nearest white.
    if (folder, glyph) in REFS:
        return REFS[(folder, glyph)]
    dark = capture.dark_of(folder, glyph)
    frame = capture.frame_of(folder, glyph)
    axis = (np.arange(GRID) + 0.5) * UNIT
    gx, gy = np.meshgrid(axis, axis)
    rows = gy * frame["uy"] + frame["fy"] - 0.5
    cols = gx * frame["ux"] + frame["fx"] - 0.5
    ink = ndimage.map_coordinates(dark, [rows.ravel(), cols.ravel()], order=1, mode="constant", cval=0.0)
    ink = ink.reshape(gx.shape) >= 0.5
    skeleton = skeletonize(ink)
    ys, xs = np.nonzero(skeleton)
    ref = {"ink": ink, "to_skeleton": ndimage.distance_transform_edt(~skeleton) * UNIT,
           "inside": ndimage.distance_transform_edt(ink) * UNIT,
           "skeleton": np.stack([(xs + 0.5) * UNIT, (ys + 0.5) * UNIT], axis=1)}
    REFS[(folder, glyph)] = ref
    return ref


def lookup(field, points):
    across = np.clip((points[:, 0] / UNIT).astype(int), 0, GRID - 1)
    down = np.clip((points[:, 1] / UNIT).astype(int), 0, GRID - 1)
    return field[down, across]


def basis(kind, coords):
    # The Bernstein weights of the samples of a piece, fixed at its first length, as a matrix over its points
    points = [(coords[i], coords[i + 1]) for i in range(0, len(coords), 2)]
    if kind == "dot":
        return np.ones((1, 1))
    span = sum(np.hypot(b[0] - a[0], b[1] - a[1]) for a, b in zip(points, points[1:]))
    t = np.linspace(0.0, 1.0, max(4, int(span / 10.0) + 1))
    degree = len(points) - 1
    return np.stack([comb(degree, k) * (1 - t) ** (degree - k) * t ** k for k in range(degree + 1)], axis=1)


class Shape:
    # The pieces of one glyph's own strokes, with their points tied where two pieces share a point
    def __init__(self, lines):
        self.lines = lines
        self.pieces = []
        self.points = []
        where = {}
        for at, w in enumerate(lines):
            if w and w[0] in pen.COUNT:
                n = pen.COUNT[w[0]]
                coords = [float(v) for v in w[1:1 + n]]
                refs = []
                for i in range(0, n, 2):
                    spot = (coords[i], coords[i + 1])
                    if spot not in where:
                        where[spot] = len(self.points)
                        self.points.append(list(spot))
                    refs.append(where[spot])
                self.pieces.append({"line": at, "kind": w[0], "refs": refs, "rest": list(w[1 + n:]),
                                    "basis": basis(w[0], coords)})
        self.array = np.array(self.points, dtype=float).reshape(-1, 2)
        # the groups of points that move together: each point alone, then the points of each piece
        self.groups = [[point] for point in range(len(self.points))]
        self.groups += [sorted(set(piece["refs"])) for piece in self.pieces if len(set(piece["refs"])) > 1]
        # The groups that a wide stage moves: the points of each stroke of the order, where the block uses no
        # component. A block that uses a component numbers its strokes past its own pieces, and then each piece
        # moves as a whole.
        strokes = [] if any(w and w[0] == "use" for w in lines) else pen.order_of(lines)
        if strokes and all(1 <= number <= len(self.pieces) for group in strokes for number in group):
            self.rigid = [sorted(set(ref for number in group for ref in self.pieces[number - 1]["refs"]))
                          for group in strokes]
        else:
            self.rigid = [sorted(set(piece["refs"])) for piece in self.pieces]

    def samples(self):
        return [piece["basis"] @ self.array[piece["refs"]] for piece in self.pieces]

    def text(self):
        # the lines with the points of each piece where the fit left them, and no edge. A fit moves a piece, and
        # the outline of the old place no longer holds.
        out = [list(w) for w in self.lines]
        for piece in self.pieces:
            coords = [str(int(round(v))) for ref in piece["refs"] for v in self.array[ref]]
            out[piece["line"]] = [piece["kind"]] + coords + piece["rest"]
        return [w for w in out if not w or w[0] != "edge"]


def cost(pieces, ref, clip):
    # The way from the pen to the centerline is a mean over each piece, then over the pieces. A short piece then
    # weighs as much as a long one. In a narrow stage a point of the pen on white paper is at the clip, because a
    # centerline stays inside its printed stroke. A dot or a hook that runs over white then costs its full share.
    every = np.concatenate(pieces)
    owner = np.repeat(np.arange(len(pieces)), [len(points) for points in pieces])
    way = np.minimum(lookup(ref["to_skeleton"], every), clip)
    if clip <= NARROW:
        way = np.where(lookup(ref["ink"], every), way, clip)
    near = np.bincount(owner, weights=way ** 2) / np.bincount(owner)
    back, _ = cKDTree(every).query(ref["skeleton"])
    back = np.minimum(back, clip)
    return float(np.mean(near) + np.mean(back ** 2))


def descend(shape, places, total, rounds, stages):
    # Coordinate descent over the stages. Each group of points of the shape moves in eight ways. Then each move
    # and scale of each place goes up and down. A step stays where it lowers the cost. A wide stage moves each
    # stroke as a whole, and the stroke keeps its shape. A narrow stage also moves each point and each piece.
    for step, scale_step, clip in stages:
        best = total(clip)
        groups = shape.rigid if clip > NARROW else shape.groups + shape.rigid
        for _ in range(rounds):
            moved = False
            for group in groups:
                for mx, my in MOVES:
                    old = shape.array[group].copy()
                    shape.array[group] = np.clip(old + (mx * step, my * step), -100.0, 1100.0)
                    value = total(clip)
                    if value < best - 1e-6:
                        best, moved = value, True
                    else:
                        shape.array[group] = old
            for place in places:
                for slot, size in ((0, step), (1, step), (2, scale_step), (3, scale_step)):
                    for sign in (1, -1):
                        old = place[slot]
                        place[slot] = old + sign * size
                        if slot >= 2 and not 1 <= place[slot] <= 1000:
                            place[slot] = old
                            continue
                        value = total(clip)
                        if value < best - 1e-6:
                            best, moved = value, True
                        else:
                            place[slot] = old
            if not moved:
                break


def placed(samples, place):
    dx, dy, sx, sy = place
    return [np.stack([dx + s[:, 0] * sx / 100.0, dy + s[:, 1] * sy / 100.0], axis=1) for s in samples]


def fit_glyph(job):
    folder, glyph, lines, components, stages = job
    ref = reference(folder, glyph)
    own = Shape(lines)
    uses = pen.uses_of(lines)
    drawn = {name: Shape(components[name]).samples() for _, name, _ in uses}
    places = [list(place) for _, _, place in uses]

    def total(clip):
        points = own.samples()
        for (_, name, _), place in zip(uses, places):
            points += placed(drawn[name], place)
        return cost(points, ref, clip)

    descend(own, places, total, 4, stages)
    out = own.text()
    at_use = [at for at, w in enumerate(out) if w and w[0] == "use"]
    for at, (_, name, _), place in zip(at_use, uses, places):
        out[at] = ["use", name] + [str(int(round(v))) for v in place]
    return glyph, out


def fit_component(job):
    folder, name, lines, instances, components, stages = job
    shape = Shape(lines)
    cases = []
    for glyph, glyph_lines in instances:
        fixed, mine = list(Shape(glyph_lines).samples()), []
        for _, used, place in pen.uses_of(glyph_lines):
            if used == name:
                mine.append(place)
            else:
                fixed += placed(Shape(components[used]).samples(), place)
        cases.append((reference(folder, glyph), fixed, mine))

    def total(clip):
        drawn = shape.samples()
        value = 0.0
        for ref, fixed, mine in cases:
            points = list(fixed)
            for place in mine:
                points += placed(drawn, place)
            value += cost(points, ref, clip)
        return value / len(cases)

    descend(shape, [], total, 3, stages)
    return name, shape.text()


def widths_from(kind, rest, thick):
    # The widths of a piece from the printed thickness along it. A piece with one width takes the median of its
    # middle. A piece whose two widths differ takes the medians near each end, in the same order as before.
    first, second, rest = pen.ramp_of(rest)
    n = len(thick)
    if kind == "dot" or n < 3:
        inner = thick[thick > 0]
        value = str(int(round(float(np.median(inner))))) if inner.size else "60"
        return ["w", value, value] + rest
    low, high = int(n * 0.05), max(int(n * 0.05) + 1, int(n * 0.35))
    head = thick[low:high]
    tail = thick[n - high:n - low] if n - low > n - high else thick[-1:]
    middle = thick[int(n * 0.15):max(int(n * 0.15) + 1, int(n * 0.85))]
    head = float(np.median(head[head > 0])) if (head > 0).any() else 0.0
    tail = float(np.median(tail[tail > 0])) if (tail > 0).any() else 0.0
    body = float(np.median(middle[middle > 0])) if (middle > 0).any() else 60.0
    if first is None or first == second:
        value = max(8, int(round(body)))
        return ["w", str(value), str(value)] + rest
    small, large = sorted((max(8.0, head or body), max(8.0, tail or body)))
    if large - small < 10.0:
        large = small + 10.0
    pair = (small, large) if first < second else (large, small)
    return ["w", str(int(round(pair[0]))), str(int(round(pair[1])))] + rest


def width_component(job):
    folder, name, lines, instances = job
    shape = Shape(lines)
    drawn = shape.samples()
    per_piece = [[] for _ in shape.pieces]
    for glyph, glyph_lines in instances:
        ref = reference(folder, glyph)
        for _, used, place in pen.uses_of(glyph_lines):
            if used != name:
                continue
            shrink = (place[2] * place[3]) ** 0.5 / 100.0
            for index, points in enumerate(placed(drawn, place)):
                per_piece[index].append(2.0 * lookup(ref["inside"], points) / shrink)
    for index, piece in enumerate(shape.pieces):
        if per_piece[index]:
            piece["rest"] = widths_from(piece["kind"], piece["rest"], np.median(np.stack(per_piece[index]), axis=0))
    return name, shape.text()


def width_glyph(job):
    folder, glyph, lines = job
    ref = reference(folder, glyph)
    shape = Shape(lines)
    for piece, points in zip(shape.pieces, shape.samples()):
        piece["rest"] = widths_from(piece["kind"], piece["rest"], 2.0 * lookup(ref["inside"], points))
    return glyph, shape.text()


def fit(seed, folder, target, rounds, procs, placed_seed=False):
    # Fit each glyph of the seed that has a crop, and each component those glyphs use, then write the seed with
    # the fitted lines to `target`. A placed seed takes the narrow stages only.
    stages = PLACED if placed_seed else STAGES
    head, blocks = pen.read(seed)
    components = {b["name"]: b["lines"] for b in blocks if b["component"]}
    glyphs = {b["name"]: b["lines"] for b in blocks if not b["component"] and capture.has_crop(folder, b["name"])}
    if not glyphs:
        raise SystemExit("no glyph of %s has a crop in %s" % (seed, folder))
    users = {}
    for glyph, lines in glyphs.items():
        for _, name, _ in pen.uses_of(lines):
            users.setdefault(name, [])
            if glyph not in users[name]:
                users[name].append(glyph)
    with Pool(max(1, min(procs, len(glyphs)))) as pool:
        for _ in range(rounds):
            glyphs.update(pool.imap_unordered(fit_glyph, [(folder, g, l, components, stages)
                                                          for g, l in glyphs.items()]))
            jobs = [(folder, n, components[n], [(g, glyphs[g]) for g in users[n]], components, stages)
                    for n in users]
            components.update(pool.imap_unordered(fit_component, jobs))
        glyphs.update(pool.imap_unordered(fit_glyph, [(folder, g, l, components, stages) for g, l in glyphs.items()]))
        jobs = [(folder, n, components[n], [(g, glyphs[g]) for g in users[n]]) for n in users]
        components.update(pool.imap_unordered(width_component, jobs))
        glyphs.update(pool.imap_unordered(width_glyph, [(folder, g, l) for g, l in glyphs.items()]))
    lines_of = dict(components)
    lines_of.update(glyphs)
    pen.write(target, head, blocks, lines_of)
    return sorted(glyphs)
