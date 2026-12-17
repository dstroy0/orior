# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#
# The outline of each piece from its printed ink. Each glyph splits its printed ink between its pieces. A piece
# takes each point of ink within its half width of its path, and each point of ink where it is the nearest piece.
# A piece also takes the points within MARGIN of that. Two pieces that touch then overlap and leave no gap.
#
# The ink of a piece of a component goes back through the place of each use into the frame of the component. The
# mean of the ink over the uses is the ink of the piece, and the line at half of it is the outline.
#
# The outline splits at its corners. Each part between two corners is a line, or cubics within TOLERANCE of the
# outline. The corner then moves to the point where the two tangents beside it cross, and the corner stays sharp. A
# piece with more than EDGES edges takes a wider tolerance. A wider tolerance does not remove a corner, so the
# tolerance stops at WIDEST. At WIDEST, each part between two corners is one line. A piece that still has more than
# EDGES edges then keeps fewer corners, the sharpest first, until its edges fit in EDGES.
from math import comb
from multiprocessing import Pool

import numpy as np
from scipy import ndimage
from scipy.spatial import cKDTree
from skimage import measure

import capture
import pen

UNIT = 2.0
LOW, HIGH = -200.0, 1200.0
SIDE = int((HIGH - LOW) / UNIT)
MARGIN = 6.0
TOLERANCE = 2.0
EDGES = 32
WIDEST = 2.0 * (HIGH - LOW)
CORNER = 38.0
REACH = 7.0
INK = 0.04
AGREE = 0.99


def spine(piece):
    # The points of the path of a piece at about one unit apart, with the half width at each
    coords = piece["coords"]
    points = np.array([(coords[i], coords[i + 1]) for i in range(0, len(coords), 2)])
    if piece["kind"] == "dot":
        return points, np.array([piece["half"][0]])
    span = float(np.sum(np.hypot(*np.diff(points, axis=0).T)))
    t = np.linspace(0.0, 1.0, max(8, int(span) + 1))
    degree = len(points) - 1
    weights = np.stack([comb(degree, k) * (1 - t) ** (degree - k) * t ** k for k in range(degree + 1)], axis=1)
    half = piece["half"][0] + (piece["half"][1] - piece["half"][0]) * t
    if piece["tip"] == "sweep":
        half = half * np.clip((1.0 - t) / 0.25, 0.0, 1.0)
    return weights @ points, half


def grid_points():
    axis = LOW + (np.arange(SIDE) + 0.5) * UNIT
    return np.meshgrid(axis, axis)


def use_ink(job):
    # The ink of each piece of the component `name` in one glyph, in the frame of the component, on the grid
    folder, name, glyph, use_place, flat = job
    dark = capture.dark_of(folder, glyph)
    frame = capture.frame_of(folder, glyph)
    height, width = dark.shape
    gx, gy = grid_points()
    dx, dy, sx, sy = use_place
    cx = dx + gx * sx
    cy = dy + gy * sy
    rows = cy * frame["uy"] + frame["fy"] - 0.5
    cols = cx * frame["ux"] + frame["fx"] - 0.5
    ink = ndimage.map_coordinates(dark, [rows.ravel(), cols.ravel()], order=1, mode="constant", cval=0.0)
    ink = ink.reshape(gx.shape)
    where = np.nonzero(ink > INK)
    spots = np.stack([cx[where], cy[where]], axis=1)
    # the printed half width at each point of the crop, in units
    inside = ndimage.distance_transform_edt(dark >= 0.5, sampling=(1.0 / frame["uy"], 1.0 / frame["ux"]))
    excess = np.empty((len(flat), len(spots)))
    for at, piece in enumerate(flat):
        points, half = spine(piece)
        # a piece takes the median printed half width along the middle of its path where that is wider
        n = len(points)
        middle = points[int(n * 0.15):max(int(n * 0.15) + 1, int(n * 0.85))]
        printed = inside[np.clip((middle[:, 1] * frame["uy"] + frame["fy"]).astype(int), 0, height - 1),
                         np.clip((middle[:, 0] * frame["ux"] + frame["fx"]).astype(int), 0, width - 1)]
        printed = printed[printed > 0]
        if printed.size and np.median(half) > 0:
            half = half * min(2.0, max(1.0, float(np.median(printed)) / float(np.median(half))))
        distance, nearest = cKDTree(points).query(spots)
        excess[at] = distance - half[nearest]
    # a point within the width of a piece goes to that piece. A point outside every width goes to the nearest
    # pieces, within MARGIN of the nearest.
    least = excess.min(axis=0)
    claims = (excess <= 0.0) | ((least[None, :] > 0.0) & (excess <= least[None, :] + MARGIN))
    out = {}
    for at, piece in enumerate(flat):
        if piece["owner"] != name or piece["place"] != use_place:
            continue
        layer = np.zeros(gx.shape)
        layer[where[0][claims[at]], where[1][claims[at]]] = ink[where][claims[at]]
        out[piece["index"]] = layer
    return out


def line_fit(points):
    # The line of least squares through the points: a point on it and its way
    middle = points.mean(axis=0)
    _, _, vt = np.linalg.svd(points - middle)
    return middle, vt[0]


def meet(first, second):
    (p, u), (q, v) = first, second
    cross = u[0] * v[1] - u[1] * v[0]
    if abs(cross) < 0.2:
        return None
    t = ((q[0] - p[0]) * v[1] - (q[1] - p[1]) * v[0]) / cross
    return p + t * u


def chord_params(points):
    lengths = np.concatenate([[0.0], np.cumsum(np.hypot(*np.diff(points, axis=0).T))])
    return lengths / lengths[-1] if lengths[-1] > 0 else np.linspace(0.0, 1.0, len(points))


def bezier(controls, t):
    t = t[:, None]
    return ((1 - t) ** 3 * controls[0] + 3 * (1 - t) ** 2 * t * controls[1] + 3 * (1 - t) * t ** 2 * controls[2]
            + t ** 3 * controls[3])


def cubic_fit(points, start, end):
    # A cubic from `start` to `end` near the points. Least squares give its two inner controls, and the parameters
    # then move to the nearest points of the curve, three times.
    t = chord_params(points)
    controls = None
    for _ in range(4):
        b1 = 3 * (1 - t) ** 2 * t
        b2 = 3 * (1 - t) * t ** 2
        rest = points - np.outer((1 - t) ** 3, start) - np.outer(t ** 3, end)
        solved, *_ = np.linalg.lstsq(np.stack([b1, b2], axis=1), rest, rcond=None)
        controls = np.array([start, solved[0], solved[1], end])
        dense = np.linspace(0.0, 1.0, 200)
        _, nearest = cKDTree(bezier(controls, dense)).query(points)
        t = dense[nearest]
        t[0], t[-1] = 0.0, 1.0
    curve = bezier(controls, np.linspace(0.0, 1.0, 200))
    error, _ = cKDTree(curve).query(points)
    back, _ = cKDTree(points).query(curve)
    return controls, max(float(error.max()), float(back.max()))


def segment_edges(points, start, end, tolerance, depth=0):
    # The edges from `start` to `end` along the points. The edges are a line where each point is within the
    # tolerance of it. Else they are one cubic, else two parts split at the point of the most error.
    chord = end - start
    length = float(np.hypot(*chord))
    if length > 0:
        normal = np.array([-chord[1], chord[0]]) / length
        off = np.abs((points - start) @ normal)
    else:
        off = np.hypot(*(points - start).T)
    if len(points) < 4 or float(off.max()) <= tolerance:
        return [("line", [start, end])]
    controls, error = cubic_fit(points, start, end)
    if error <= tolerance or depth >= 4 or len(points) < 12:
        return [("cubic", list(controls))]
    split = int(np.argmax(off[3:-3])) + 3
    middle = points[split]
    return (segment_edges(points[:split + 1], start, middle, tolerance, depth + 1)
            + segment_edges(points[split:], middle, end, tolerance, depth + 1))


def turns(points):
    # The angle in degrees by which the outline turns at each point, over REACH units on each side
    n = len(points)
    lengths = np.concatenate([[0.0], np.cumsum(np.hypot(*np.diff(np.vstack([points, points[:1]]), axis=0).T))])
    total = lengths[-1]
    at = lengths[:-1]
    angles = np.zeros(n)
    for i in range(n):
        back = np.searchsorted(lengths, (at[i] - REACH) % total) % n
        ahead = np.searchsorted(lengths, (at[i] + REACH) % total) % n
        u = points[i] - points[back]
        v = points[ahead] - points[i]
        nu, nv = np.hypot(*u), np.hypot(*v)
        if nu == 0 or nv == 0:
            continue
        angles[i] = np.degrees(np.arccos(np.clip((u @ v) / (nu * nv), -1.0, 1.0)))
    return angles


def corners_of(points):
    angles = turns(points)
    n = len(points)
    picked = []
    for i in range(n):
        if angles[i] < CORNER:
            continue
        window = [(i + k) % n for k in range(-4, 5)]
        if angles[i] >= max(angles[j] for j in window) and all(abs(i - p) > 3 for p in picked):
            picked.append(i)
    return sorted(picked), angles


def loop_edges(points, tolerance, keep=None):
    # The edges of one closed outline, its corners sharp. Where keep is a number, the outline keeps that many of its
    # sharpest corners at most.
    if len(points) > 1 and np.allclose(points[0], points[-1]):
        points = points[:-1]
    corners, angles = corners_of(points)
    if keep is not None and len(corners) > keep:
        corners = sorted(sorted(corners, key=lambda c: angles[c])[-keep:])
    if not corners:
        corners = [int(np.argmax(angles))]
    n = len(points)
    parts = []
    for k, c in enumerate(corners):
        span = (corners[(k + 1) % len(corners)] - c) % n or n
        parts.append(np.array([points[(c + j) % n] for j in range(span + 1)]))
    # each corner moves to the point where the tangent lines of the parts beside it cross
    spots = []
    for k, c in enumerate(corners):
        before, after = parts[k - 1], parts[k]
        tail = before[-max(3, min(len(before) // 3, int(REACH))):]
        head = after[:max(3, min(len(after) // 3, int(REACH)))]
        spot = points[c]
        if len(tail) >= 3 and len(head) >= 3:
            crossing = meet(line_fit(tail), line_fit(head))
            if crossing is not None and np.hypot(*(crossing - spot)) <= REACH:
                spot = crossing
        spots.append(spot)
    edges = []
    for k, part in enumerate(parts):
        edges += segment_edges(part, spots[k], spots[(k + 1) % len(spots)], tolerance)
    return edges


def outline(layer, tolerance):
    # The edges of each outline of the mean ink of a piece, in design units. An outline of less than one square
    # of 6 units is noise and stays out.
    loops = []
    for contour in measure.find_contours(np.pad(layer, 1), 0.5):
        rows, cols = contour[:, 0] - 1.0, contour[:, 1] - 1.0
        points = np.stack([LOW + (cols + 0.5) * UNIT, LOW + (rows + 0.5) * UNIT], axis=1)
        area = 0.5 * float(np.sum(points[:-1, 0] * points[1:, 1] - points[1:, 0] * points[:-1, 1]))
        if abs(area) < 36.0 or len(points) < 8:
            continue
        loops.append(points)
    while True:
        edges = []
        for points in loops:
            edges += loop_edges(points, tolerance)
        if len(edges) <= EDGES or tolerance > WIDEST:
            break
        tolerance *= 1.4
    keep = EDGES
    while len(edges) > EDGES and keep > 1:
        keep -= 1
        edges = []
        for points in loops:
            edges += loop_edges(points, tolerance, keep)
    return edges


def edge_words(edge):
    kind, controls = edge
    words = ["edge", kind]
    for spot in controls:
        words += [str(int(round(spot[0]))), str(int(round(spot[1])))]
    return words


def moved(layer, old, new, factor=1.0):
    # The layer of a use at the place `old`, as the use at the place `new` sees it. A layer of each second point of
    # the grid has a factor of 2.
    unit = UNIT * factor
    low = LOW + 0.5 * UNIT - 0.5 * unit
    matrix, offset = [], []
    for slot in (1, 0):
        a = new[2 + slot] / old[2 + slot]
        b = (new[slot] - old[slot]) / old[2 + slot]
        matrix.append(a)
        offset.append(a * (low / unit + 0.5) + b / unit - low / unit - 0.5)
    return ndimage.affine_transform(layer, matrix, offset=offset, order=1, mode="constant", cval=0.0)


def agreement(first, second):
    return float(np.minimum(first, second).sum() / max(1e-9, np.maximum(first, second).sum()))


def registered(union, seed, old):
    # The place of whole units and whole percents that brings the use's ink nearest the seed's ink. The steps of 4
    # units and more compare the ink at half the grid.
    place = [float(round(old[0])), float(round(old[1])), round(old[2] * 100.0) / 100.0, round(old[3] * 100.0) / 100.0]
    half_union, half_seed = union[::2, ::2], seed[::2, ::2]

    def value(trial, fine):
        if fine:
            return agreement(moved(union, old, trial), seed)
        return agreement(moved(half_union, old, trial, 2.0), half_seed)

    for step, scale in ((16, 0.04), (8, 0.02), (4, 0.01), (2, 0.01), (1, 0.01)):
        fine = step < 4
        best = value(place, fine)
        while True:
            better = False
            for slot, size in ((0, step), (1, step), (2, scale), (3, scale)):
                for sign in (1, -1):
                    trial = list(place)
                    trial[slot] = round(trial[slot] + sign * size, 2)
                    if slot >= 2 and not 0.01 <= trial[slot] <= 10.0:
                        continue
                    score = value(trial, fine)
                    if score > best + 1e-6:
                        best, place, better = score, trial, True
            if not better:
                break
    return tuple(place)


def reach_of(case):
    # One pixel of the crop in grid points of the component: the units of a pixel in the glyph, over the scale of
    # the use
    frame = capture.frame_of(case["folder"], case["glyph"])
    _, _, sx, sy = case["new"]
    unit = (frame["ux"] * frame["uy"]) ** 0.5
    return (1.0 / unit) / (sx * sy) ** 0.5 / UNIT


def within_pixel(first, second):
    # The lesser of two shares: the ink of the first within one pixel of the ink of the second, and the reverse
    reach = min(first["reach"], second["reach"])
    one = float((second["to"][first["mask"]] <= reach).mean()) if first["mask"].any() else 0.0
    two = float((first["to"][second["mask"]] <= reach).mean()) if second["mask"].any() else 0.0
    return min(one, two)


def trace_component(job):
    # The outlines of one glyph or component from its uses. Each use moves to the place that brings its ink nearest
    # the ink of the first use. Then the first use left is a seed, and each use left whose ink is within one pixel
    # of the seed's ink joins its group. Each group is one glyph, and the mean ink of its uses gives the outline of
    # each piece.
    folder, name, instances = job
    cases = []
    for glyph, use_place, flat in instances:
        layers = use_ink((folder, name, glyph, use_place, flat))
        union = np.max(np.stack(list(layers.values())), axis=0) if layers else np.zeros((SIDE, SIDE))
        cases.append({"folder": folder, "glyph": glyph, "place": use_place, "layers": layers, "union": union})
    for case in cases:
        case["new"] = registered(case["union"], cases[0]["union"], case["place"])
        case["mask"] = moved(case["union"], case["place"], case["new"]) >= 0.5
        case["to"] = ndimage.distance_transform_edt(~case["mask"])
        case["reach"] = reach_of(case)
    groups = []
    left = cases
    while left:
        seed = left[0]
        seed["agree"] = 1.0
        members, rest = [seed], []
        for case in left[1:]:
            case["agree"] = within_pixel(case, seed)
            (members if case["agree"] >= AGREE else rest).append(case)
        groups.append(members)
        left = rest
    out = []
    for number, members in enumerate(groups):
        total = {}
        for case in members:
            for index, layer in case["layers"].items():
                total[index] = total.get(index, 0.0) + moved(layer, case["place"], case["new"])
        edges = {index: [edge_words(e) for e in outline(layer / len(members), TOLERANCE)]
                 for index, layer in total.items()}
        label = name if number == 0 else "%s_%d" % (name, number + 1)
        out.append({"name": label, "edges": edges,
                    "members": [(c["glyph"], c["place"], c["new"], c["agree"]) for c in members]})
    return name, out


def piece_lines(lines, edges):
    # The lines of a block with no old edge, and the edges of each piece after it
    out, index = [], 0
    for w in lines:
        if not w or w[0] == "edge" or w[0] == "end":
            continue
        out.append(list(w))
        if w[0] in pen.COUNT:
            out += edges.get(index, [])
            index += 1
    return out


def trace(source, folder, target, procs):
    # The outlines of each glyph of `source` that has a crop and of each component those glyphs use. A component
    # whose uses differ by more than a pixel splits into one component for each group of uses. The groups go to
    # `target`.groups.
    head, blocks = pen.read(source)
    lines = {b["name"]: b["lines"] for b in blocks}
    glyphs = [b["name"] for b in blocks if not b["component"] and capture.has_crop(folder, b["name"])]
    instances = {}
    for glyph in glyphs:
        flat = pen.pieces_of(glyph, lines)
        for place in sorted(set(p["place"] for p in flat)):
            for owner in sorted(set(p["owner"] for p in flat if p["place"] == place)):
                instances.setdefault(owner, []).append((glyph, place, flat))
    jobs = [(folder, name, cases) for name, cases in instances.items()]
    with Pool(max(1, min(procs, len(jobs)))) as pool:
        traced = dict(pool.imap_unordered(trace_component, jobs, chunksize=1))
    renamed = {}
    for name, groups in traced.items():
        for group in groups:
            for glyph, old, new, _ in group["members"]:
                renamed[(glyph, name, old)] = (group["name"], new)
    out = list(head)
    for block in blocks:
        name = block["name"]
        groups = traced.get(name, [])
        if block["component"]:
            for number, group in enumerate(groups or [{"name": name, "edges": {}}]):
                out.append(block["head"] if number == 0 else "glyph %s" % group["name"])
                out += [" ".join(w) for w in piece_lines(block["lines"], group["edges"])]
                out.append("end")
            continue
        out.append(block["head"])
        edges = groups[0]["edges"] if groups else {}
        for w in piece_lines(block["lines"], edges):
            if w[0] == "use":
                key = (name, w[1], pen.place_of(w))
                if key in renamed:
                    label, new = renamed[key]
                    w = ["use", label, str(int(round(new[0]))), str(int(round(new[1]))),
                         str(int(round(new[2] * 100))), str(int(round(new[3] * 100)))]
            out.append(" ".join(w))
        out.append("end")
    open(target, "w", encoding="utf-8", newline="\n").write("\n".join(out) + "\n")
    with open(target + ".groups", "w", encoding="utf-8", newline="\n") as handle:
        for name in sorted(traced):
            for group in traced[name]:
                for glyph, _, _, agree in group["members"]:
                    handle.write("%s %s %s %.3f\n" % (name, group["name"], glyph, agree))
    return sum(len(g) for g in traced.values())
