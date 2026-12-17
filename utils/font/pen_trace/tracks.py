# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#
# A seed from the tracks of the strokes of a glyph. A file of tracks holds blocks of `glyph <name> [U+XXXX]`, then
# one `track x y x y ...` line for each stroke in its order, then `end`. The points of a track are in any frame with
# y down.
#
# The tracks first move under the affine map that brings them nearest to the printed centerline, both ways at once.
# Each track then takes the path of the centerline between the cells nearest its two ends. A cell of the path costs
# more as it lies farther from the track. The path thus follows its own stroke over a cross of two strokes.
#
# The path breaks at each turn of more than TURN degrees. Each run between two breaks is a line where it is straight
# and a quad or a cubic where it bends. Each piece takes its widths from the printed thickness at its two ends. The
# seed has no component and no edge, and its order holds one stroke for each track.
from math import comb
from multiprocessing import Pool

import numpy as np
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components, dijkstra
from scipy.spatial import cKDTree

import fit

# the rounds of the affine map from the tracks to the centerline
ROUNDS = 16
# the most way in units from a point of a track to the centerline that moves the track alone
LOCAL = 60.0
# the way in units from its track where the cost of a cell of the centerline doubles
SPREAD = 24.0
# the weight of the turn of a step of a path from the way of its track. A step at a right angle to the track costs
# 1 + BEND times a step along it.
BEND = 2.0
# the units from an end of a track to the cells that may start or stop its path
REACH = 40.0
# the points of a track after the resample
DENSE = 64
# the units that a run of the path may lie from its chord and stay a line
TOLERANCE = 8.0
# the least turn in degrees between two chords that breaks a path into two pieces
TURN = 50.0
# the units along the path from a point to each end of the two chords of its turn
WINDOW = 24.0
# the steps of the centerline on each side of a point of a path that its mean takes in
SMOOTH = 3
# the most units that a quad or a cubic may lie from its run
NEAR = 8.0
# the percent of the points of a run that a line or a curve must hold within its bound. A bend of the centerline
# at a join takes the rest.
SHARE = 85.0


def tracks_of(path):
    # The blocks of a file of tracks: the name, the head and the tracks of each glyph, in the order of the file
    out, current = [], None
    for raw in open(path, encoding="utf-8"):
        words = raw.split()
        if not words:
            continue
        if words[0] == "glyph":
            current = {"name": words[1], "head": raw.strip(), "tracks": []}
        elif words[0] == "track" and current is not None:
            values = np.array([float(v) for v in words[1:]]).reshape(-1, 2)
            current["tracks"].append(values if len(values) > 1 else np.vstack([values, values]))
        elif words[0] == "end" and current is not None:
            out.append(current)
            current = None
    return out


def resample(points, count=DENSE):
    steps = np.hypot(*np.diff(points, axis=0).T)
    along = np.concatenate([[0.0], np.cumsum(steps)])
    if along[-1] <= 0:
        return np.repeat(points[:1], count, axis=0)
    at = np.linspace(0.0, along[-1], count)
    return np.stack([np.interp(at, along, points[:, 0]), np.interp(at, along, points[:, 1])], axis=1)


def mapped(every, start, skeleton):
    # The points under the affine map that brings them nearest to the centerline. The map starts from the points
    # `start`. Also the mean way from the points to the centerline after the map.
    tree = cKDTree(skeleton)
    moved = start
    for _ in range(ROUNDS):
        _, to_skeleton = tree.query(moved)
        _, to_track = cKDTree(moved).query(skeleton)
        source = np.vstack([every, every[to_track]])
        target = np.vstack([skeleton[to_skeleton], skeleton])
        ones = np.hstack([source, np.ones((len(source), 1))])
        matrix = np.linalg.lstsq(ones, target, rcond=None)[0]
        moved = np.hstack([every, np.ones((len(every), 1))]) @ matrix
    return moved, float(tree.query(moved)[0].mean())


def shifted(track, tree, skeleton):
    # The track moved by the median way from its points to the centerline near them, until it stops
    for _ in range(ROUNDS):
        way, near = tree.query(track)
        close = way < LOCAL
        if close.sum() < 3:
            break
        step = np.median(skeleton[near[close]] - track[close], axis=0)
        track = track + step
        if np.hypot(*step) < 1.0:
            break
    return track


def registered(tracks, skeleton):
    # The tracks under the affine map that brings them nearest to the centerline. The map starts once from the
    # points as they are and once from the box of the tracks on the box of the centerline. The nearer end wins. Each
    # track then moves alone onto the centerline near it.
    tracks = [resample(track) for track in tracks]
    every = np.vstack(tracks)
    low, high = every.min(axis=0), every.max(axis=0)
    slow, shigh = skeleton.min(axis=0), skeleton.max(axis=0)
    boxed = slow + (every - low) * (shigh - slow) / np.maximum(high - low, 1e-6)
    moved = min((mapped(every, start, skeleton) for start in (every, boxed)), key=lambda found: found[1])[0]
    tree = cKDTree(skeleton)
    out, at = [], 0
    for track in tracks:
        out.append(shifted(moved[at:at + len(track)], tree, skeleton))
        at += len(track)
    return out


def graph_of(skeleton):
    # The cells of the centerline as a graph. Two cells join where they touch, at the way between them. The parts
    # give the number of the joined part of each cell.
    tree = cKDTree(skeleton)
    pairs = np.array(sorted(tree.query_pairs(fit.UNIT * 1.5)))
    if not len(pairs):
        return np.zeros((0, 2), dtype=int), np.zeros(0), np.arange(len(skeleton))
    ways = np.hypot(*(skeleton[pairs[:, 0]] - skeleton[pairs[:, 1]]).T)
    links = coo_matrix((ways, (pairs[:, 0], pairs[:, 1])), shape=(len(skeleton), len(skeleton)))
    return pairs, ways, connected_components(links, directed=False)[1]


def ends_of(point, skeleton, inside):
    # The cells of one part of the centerline that may start or stop a path at the point. These are the cells of the
    # part within REACH of it, or else the nearest cell of the part.
    way = np.hypot(*(skeleton[inside] - point).T)
    close = inside[way <= REACH]
    return close if len(close) else inside[[int(way.argmin())]]


def chamfer(path, dense):
    # The mean way from the points of the track to the path, and from the path to the track
    return float(cKDTree(path).query(dense)[0].mean() + cKDTree(dense).query(path)[0].mean())


def path_of(track, skeleton, pairs, ways, parts):
    # The cells of the centerline from a cell near the start of the track to a cell near its end. A step costs its
    # way, more where it lies far from the track and more where it runs against the way of the track. A cell within
    # REACH of an end of the track may start or stop the path at a cost of its way to that end. Each part of the
    # centerline gives one path, and the path nearest the track both ways wins. A track can start near one part and
    # run on another. Where no part gives a path of two cells, the track itself is the path.
    dense = resample(track)
    off, near = cKDTree(dense).query(skeleton)
    weight = 1.0 + (off / SPREAD) ** 2
    tangent = np.gradient(dense, axis=0)
    tangent = tangent / np.maximum(np.hypot(*tangent.T), 1e-9)[:, None]
    forward = (skeleton[pairs[:, 1]] - skeleton[pairs[:, 0]]) / np.maximum(ways, 1e-9)[:, None]
    way_of = tangent[near[pairs[:, 0]]] + tangent[near[pairs[:, 1]]]
    along = 0.5 * (forward * way_of).sum(axis=1)
    base = ways * 0.5 * (weight[pairs[:, 0]] + weight[pairs[:, 1]])
    size = len(skeleton)
    source, sink = size, size + 1
    steps = np.concatenate([base * (1.0 + BEND * (1.0 - along)), base * (1.0 + BEND * (1.0 + along))])
    best, score = dense, np.inf
    for part in np.unique(parts):
        inside = np.flatnonzero(parts == part)
        if len(inside) < 2:
            continue
        heads, tails = ends_of(dense[0], skeleton, inside), ends_of(dense[-1], skeleton, inside)
        rows = np.concatenate([pairs[:, 0], pairs[:, 1], np.full(len(heads), source), tails])
        cols = np.concatenate([pairs[:, 1], pairs[:, 0], heads, np.full(len(tails), sink)])
        cost = np.concatenate([steps, np.hypot(*(skeleton[heads] - dense[0]).T) + 1e-6,
                               np.hypot(*(skeleton[tails] - dense[-1]).T) + 1e-6])
        matrix = coo_matrix((cost, (rows, cols)), shape=(size + 2, size + 2)).tocsr()
        _, before = dijkstra(matrix, indices=source, return_predecessors=True)
        if before[sink] < 0:
            continue
        cells = [int(before[sink])]
        while before[cells[-1]] != source:
            cells.append(int(before[cells[-1]]))
        if len(cells) < 2:
            continue
        path = skeleton[cells[::-1]]
        found = chamfer(path, dense)
        if found < score:
            best, score = path, found
    return best


def runs_of(points):
    # The runs of a path between its turns of more than TURN degrees. The turn at a point is the angle between the
    # chords to the points WINDOW units before and after it along the path. A break stands at the most turn of each
    # stretch of turns past TURN, and never within WINDOW units of an end.
    steps = np.hypot(*np.diff(points, axis=0).T)
    along = np.concatenate([[0.0], np.cumsum(steps)])
    if along[-1] < 2 * WINDOW:
        return [points]
    turns = np.zeros(len(points))
    for at in range(len(points)):
        if WINDOW <= along[at] <= along[-1] - WINDOW:
            before = points[int(np.searchsorted(along, along[at] - WINDOW))]
            after = points[min(len(points) - 1, int(np.searchsorted(along, along[at] + WINDOW)))]
            first, second = points[at] - before, after - points[at]
            cosine = float(first @ second) / max(float(np.hypot(*first) * np.hypot(*second)), 1e-9)
            turns[at] = np.degrees(np.arccos(np.clip(cosine, -1.0, 1.0)))
    breaks, at = [0], 0
    while at < len(points):
        if turns[at] > TURN:
            end = at
            while end + 1 < len(points) and turns[end + 1] > TURN:
                end += 1
            breaks.append(at + int(turns[at:end + 1].argmax()))
            at = end + 1
        else:
            at += 1
    breaks.append(len(points) - 1)
    return [points[a:b + 1] for a, b in zip(breaks, breaks[1:]) if b > a]


def bezier(controls, t):
    points = [controls[i] for i in range(len(controls))]
    while len(points) > 1:
        points = [(1 - t)[:, None] * a + t[:, None] * b for a, b in zip(points, points[1:])]
    return points[0]


def curve_of(run, degree):
    # The controls of a curve of the degree through the ends of the run, nearest the run by least squares. Also the
    # way from the run to the curve that SHARE of the run lies within.
    steps = np.hypot(*np.diff(run, axis=0).T)
    t = np.concatenate([[0.0], np.cumsum(steps)]) / max(float(steps.sum()), 1e-9)
    basis = np.stack([comb(degree, k) * t ** k * (1 - t) ** (degree - k) for k in range(degree + 1)], axis=1)
    fixed = basis[:, [0, degree]] @ np.vstack([run[0], run[-1]])
    inner = np.linalg.lstsq(basis[:, 1:degree], run - fixed, rcond=None)[0]
    controls = np.vstack([run[0], inner, run[-1]])
    dense = bezier(list(controls), np.linspace(0.0, 1.0, 64))
    way = float(np.percentile(cKDTree(dense).query(run)[0], SHARE))
    return controls, way


def pieces_of(run):
    # The pieces of one run: a line, a quad or a cubic, or two halves of the run where no curve lies near it
    chord = run[-1] - run[0]
    norm = max(float(np.hypot(*chord)), 1e-9)
    off = np.abs(chord[0] * (run[:, 1] - run[0, 1]) - chord[1] * (run[:, 0] - run[0, 0])) / norm
    if np.percentile(off, SHARE) <= TOLERANCE or len(run) < 4:
        return [("line", np.vstack([run[0], run[-1]]))]
    for degree, kind in ((2, "quad"), (3, "cubic")):
        controls, way = curve_of(run, degree)
        if way <= NEAR:
            return [(kind, controls)]
    middle = len(run) // 2
    return pieces_of(run[:middle + 1]) + pieces_of(run[middle:])


def smoothed(path):
    # The path with each inner point at the mean of the points within SMOOTH steps of it. The two ends stay. The
    # mean takes out the bend of the centerline toward a stroke that joins it.
    if len(path) <= 2 * SMOOTH + 1:
        return path
    out = path.copy()
    for at in range(1, len(path) - 1):
        reach = min(SMOOTH, at, len(path) - 1 - at)
        out[at] = path[at - reach:at + reach + 1].mean(axis=0)
    return out


def seed_glyph(job):
    block, folder = job
    ref = fit.reference(folder, block["name"])
    skeleton = ref["skeleton"]
    pairs, ways, parts = graph_of(skeleton)
    lines, order = [block["head"]], []
    for track in registered(block["tracks"], skeleton):
        numbers = []
        path = smoothed(path_of(track, skeleton, pairs, ways, parts) if len(pairs) else resample(track))
        for kind, controls in [piece for run in runs_of(path) for piece in pieces_of(run)]:
            thick = fit.lookup(ref["inside"], controls[[0, -1]])
            width = [str(max(4, int(round(2 * v)))) for v in thick]
            coords = [str(int(round(v))) for v in controls.ravel()]
            lines.append(" ".join([kind] + coords + ["w"] + width))
            numbers.append(str(sum(1 for w in lines if w.split()[0] in ("line", "quad", "cubic"))))
        order.append("+".join(numbers))
    return lines, order


def seed(tracks_path, folder, target, procs):
    blocks = tracks_of(tracks_path)
    with Pool(procs) as pool:
        made = pool.map(seed_glyph, [(block, folder) for block in blocks])
    out = []
    for lines, order in made:
        out += lines
        out.append("order %s" % " ".join(order))
        out.append("end")
    open(target, "w", encoding="utf-8", newline="\n").write("\n".join(out) + "\n")
    return len(made)
