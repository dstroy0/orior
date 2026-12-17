# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#
# The strokes of a region in the pieces of the base. The tracks of the site and the base pieces go into the box of the
# glyph. The tracks then move under the affine map that brings them nearest to the pieces. Where the counts of
# strokes agree, each whole base stroke goes to the track that it lies on. Else each piece goes to the track nearest
# along it, at its place along that track.
#
# A character is `same` where its strokes of the region are its base strokes in their order. It is `order` where only
# the order differs. It is `form` where a stroke has a fault. The track of the stroke has no piece, or a piece lies
# far from the track. Or the pieces do not touch, or the stroke runs against its track. It is `missing` where the
# folder has no page for it.
import numpy as np
from scipy.optimize import linear_sum_assignment

import codes
import pen

# the points of each line of a match
DENSE = 96
# the points of each line that the way of a stroke compares
SAMPLES = 24
# the points of each quad or cubic of a piece
CURVE = 12
# the most mean way in the box from a stroke to its track
NEAR = 0.15
# the least length in the box of a stroke that can run against its track
LONG = 0.12
# the most way in the box between two pieces of one stroke that touch
TOUCH = 0.04


def base_of(font):
    # The base of the font: the words of each block by name, and the name of the glyph of each code
    _, blocks = pen.read(font)
    lines = {block["name"]: block["lines"] for block in blocks}
    by_code = {}
    for block in blocks:
        head = block["head"].split()
        if len(head) > 2 and head[2].startswith("U+"):
            by_code[int(head[2][2:], 16)] = block["name"]
    return {"lines": lines, "by_code": by_code}


def curve(kind, values):
    # The points of a piece: its two ends for a line or a dot, else CURVE points along the curve
    controls = np.array(values, dtype=float).reshape(-1, 2)
    if kind in ("line", "dot"):
        return controls if len(controls) > 1 else np.vstack([controls, controls])
    t = np.linspace(0.0, 1.0, CURVE)[:, None]
    points = list(controls)
    while len(points) > 1:
        points = [(1 - t) * first + t * second for first, second in zip(points, points[1:])]
    return points[0]


def resample(points, count):
    # The line through the points at `count` points of equal way apart
    points = np.asarray(points, dtype=float)
    steps = np.hypot(*np.diff(points, axis=0).T)
    along = np.concatenate([[0.0], np.cumsum(steps)])
    if along[-1] <= 0:
        return np.repeat(points[:1], count, axis=0)
    at = np.linspace(0.0, along[-1], count)
    return np.stack([np.interp(at, along, points[:, 0]), np.interp(at, along, points[:, 1])], axis=1)


def frame_of(strokes):
    # The low corner and the size of the box of the strokes
    every = np.vstack(strokes)
    low, high = every.min(axis=0), every.max(axis=0)
    return low, max(float((high - low).max()), 1e-6)


def nearest(points, others):
    # The index of the nearest of the other points to each point
    way = np.hypot(points[:, None, 0] - others[None, :, 0], points[:, None, 1] - others[None, :, 1])
    return way.argmin(axis=1)


def near_mean(points, others):
    # The mean way from each line to the other, half from each side
    way = np.hypot(points[:, None, 0] - others[None, :, 0], points[:, None, 1] - others[None, :, 1])
    return 0.5 * (float(way.min(axis=1).mean()) + float(way.min(axis=0).mean()))


def length(points):
    return float(np.hypot(*np.diff(points, axis=0).T).sum())


def mean_way(first, second):
    return float(np.mean(np.hypot(*(first - second).T)))


def registered(tracks, base, rounds=12):
    # The tracks under the affine map that brings them nearest to the base points, both ways at once
    every = np.vstack(tracks)
    moved = every
    for _ in range(rounds):
        to_base = nearest(moved, base)
        to_track = nearest(base, moved)
        source = np.vstack([every, every[to_track]])
        target = np.vstack([base[to_base], base])
        ones = np.hstack([source, np.ones((len(source), 1))])
        matrix = np.linalg.lstsq(ones, target, rcond=None)[0]
        moved = np.hstack([every, np.ones((len(every), 1))]) @ matrix
    out, at = [], 0
    for track in tracks:
        out.append(moved[at:at + len(track)])
        at += len(track)
    return out


def whole(groups, piece_points, lines_of):
    # Where the counts agree, the base strokes keep their pieces and take the order of the tracks that they lie on
    strokes = [np.vstack([piece_points[i - 1] for i in group]) for group in groups]
    table = np.array([[near_mean(stroke, track) for stroke in strokes] for track in lines_of])
    rows, cols = linear_sum_assignment(table)
    local = [list(groups[col]) for col in cols]
    far = [int(row) + 1 for row in rows if table[row, cols[row]] > NEAR]
    turned = []
    for row in rows:
        mine, theirs = resample(strokes[cols[row]], SAMPLES), resample(lines_of[row], SAMPLES)
        if length(mine) > LONG and mean_way(mine[::-1], theirs) < 0.5 * mean_way(mine, theirs):
            turned.append(int(row) + 1)
    return local, [], far, [], turned


def split(groups, piece_points, lines_of):
    # Where the counts differ, each piece goes to the track nearest along it, at its place along that track. A short
    # piece goes with its neighbors in its base stroke where they all go to one track and the piece lies near it.
    table = []
    for points in piece_points:
        row = []
        for track in lines_of:
            way = np.hypot(points[:, None, 0] - track[None, :, 0], points[:, None, 1] - track[None, :, 1])
            near = way.argmin(axis=1)
            row.append((float(way.min(axis=1).mean()), float(near.mean()), int(near[-1]) - int(near[0])))
        table.append(row)
    owner = [min(range(len(lines_of)), key=lambda number: row[number][0]) for row in table]
    for group in groups:
        for at, piece in enumerate(group):
            i = piece - 1
            sides = {owner[other - 1] for other in group[max(at - 1, 0):at] + group[at + 1:at + 2]}
            if length(piece_points[i]) < LONG and len(sides) == 1:
                other = sides.pop()
                if other != owner[i] and table[i][other][0] <= NEAR:
                    owner[i] = other
    gap = [table[i][owner[i]][0] for i in range(len(piece_points))]
    place = [table[i][owner[i]][1] for i in range(len(piece_points))]
    runs = [table[i][owner[i]][2] for i in range(len(piece_points))]
    local = []
    for number in range(len(lines_of)):
        mine = sorted([i for i in range(len(piece_points)) if owner[i] == number], key=lambda i: place[i])
        local.append([i + 1 for i in mine])
    empty = [number + 1 for number, group in enumerate(local) if not group]
    far = sorted(set(owner[i] + 1 for i in range(len(piece_points)) if gap[i] > NEAR))
    apart = []
    for number, group in enumerate(local):
        for first, second in zip(group, group[1:]):
            if np.hypot(*(piece_points[first - 1][-1] - piece_points[second - 1][0])) > TOUCH:
                apart.append(number + 1)
                break
    turned = sorted(set(owner[i] + 1 for i in range(len(piece_points))
                        if runs[i] < -DENSE // 8 and length(piece_points[i]) > LONG))
    return local, empty, far, apart, turned


def detail(base, site, pages, code):
    # The match of one character, or None where it has no page or the base has no glyph for it. The match holds the
    # base groups and pieces and the strokes of the region as base pieces. It also holds the strokes that need a form
    # and why, and the tracks in the frame of the base glyph.
    page = site.page_of(pages, code)
    name = base["by_code"].get(int(code, 16))
    found = site.tracks_of(page) if page and name else None
    if not found:
        return None
    lines = base["lines"]
    groups = pen.order_of(lines[name])
    pieces = pen.pieces_of(name, lines)
    strokes = [np.vstack([curve(pieces[i - 1]["kind"], pieces[i - 1]["coords"]) for i in group])
               for group in groups]
    low, size = frame_of(strokes)
    track_low, track_size = frame_of(found)
    piece_points = [resample((curve(piece["kind"], piece["coords"]) - low) / size, DENSE) for piece in pieces]
    lines_of = registered([resample((track - track_low) / track_size, DENSE) for track in found],
                          np.vstack(piece_points))
    lines_of = [resample(track, DENSE) for track in lines_of]
    if len(found) == len(groups):
        local, empty, far, apart, turned = whole(groups, piece_points, lines_of)
    else:
        local, empty, far, apart, turned = split(groups, piece_points, lines_of)
    return {"name": name, "groups": groups, "pieces": pieces, "local": local, "empty": empty, "far": far,
            "apart": apart, "turned": turned, "tracks": [track * size + low for track in lines_of]}


def kind_of(found):
    # The kind of a match and the line that tells it. The line gives the order of the region, then the base order
    # where the two differ. For a form it also gives the strokes that make it a form.
    order = " ".join("+".join(str(i) for i in group) or "?" for group in found["local"])
    groups = " ".join("+".join(str(i) for i in group) for group in found["groups"])
    keys = ("empty", "far", "apart", "turned")
    flags = "empty %s far %s apart %s turned %s" % tuple(found[key] or "-" for key in keys)
    if found["empty"] or found["far"] or found["apart"] or found["turned"]:
        return "form", "%s | base %s | %s" % (order, groups, flags)
    if order == groups:
        return "same", order
    return "order", "%s | base %s" % (order, groups)


def match(font, site, codes_path, pages, out):
    # Write the match of each code to `out`, one line each, and give the count of each kind
    base = base_of(font)
    counts = {}
    with open(out, "w", encoding="utf-8", newline="\n") as sink:
        for code in codes.codes_of(codes_path):
            found = detail(base, site, pages, code)
            kind, note = ("missing", "") if found is None else kind_of(found)
            counts[kind] = counts.get(kind, 0) + 1
            sink.write("%s %s %s\n" % (code, kind, note))
    return counts


def kinds_of(path):
    # The kind and the strokes of the region of each code of a match file. A stroke is a list of piece numbers.
    out = {}
    for raw in open(path, encoding="utf-8"):
        words = raw.split()
        if len(words) < 2:
            continue
        strokes = raw.split(" ", 2)[2].split("|")[0].split() if len(words) > 2 else []
        out[words[0]] = (words[1], strokes)
    return out
