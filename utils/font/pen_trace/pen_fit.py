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
#
# The shared fit holds a font whose glyphs use their parts. The place fit moves and scales each use of a glyph whole.
# The component fit moves the pieces of a component, and a move stays where it lowers the sum of the costs of its
# users. Thus one component fits each glyph that uses it.
from multiprocessing import Pool

import numpy as np
from PIL import Image, ImageDraw

import capture
import font_file
import pen

GRID = 5.0
LOW, HIGH = -100.0, 1100.0
SIDE = int((HIGH - LOW) / GRID)
# The steps of a move in design units, each with the step of a width. A step with no width step moves each piece whole
# at its own width. A piece far from its ink then comes onto it before a width can fall.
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
    # the draw fills each pixel that its edge touches, and thus each radius is three quarters of a pixel less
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


def inner_of(name, lines, pieces):
    # Mark each own piece of the block that a later piece of its stroke follows. The renderer tapers a sweep to nothing
    # at the end of its piece, and a sweep there makes a gap inside the stroke. Thus such a piece ends with a stop, and
    # no move gives it a sweep.
    number = 0
    numbers = {}
    for at, words in enumerate(lines[name]):
        if not words:
            continue
        if words[0] == "use":
            number += len(pen.pieces_of(words[1], lines))
        elif words[0] in pen.COUNT:
            number += 1
            numbers[at] = number
    inside = {n for group in pen.order_of(lines[name]) for n in group[:-1]}
    for piece in pieces:
        if numbers.get(piece["at"]) in inside:
            piece["inner"] = True
            piece["tip"] = "stop"
    return pieces


def words_of(piece):
    words = [piece["kind"]] + ["%d" % round(v) for v in piece["coords"]]
    # A piece with the same width at its two ends gives the width once
    words += ["w", "%d" % round(2.0 * piece["h0"])]
    if piece["kind"] != "dot" and round(2.0 * piece["h1"]) != round(2.0 * piece["h0"]):
        words.append("%d" % round(2.0 * piece["h1"]))
    words += piece["rest"]
    if piece["tip"] != "stop":
        words += ["tip", piece["tip"]]
    return words


def moves(piece, step, wstep):
    # Each change of a piece at one step. They are each point in eight ways and the piece whole in eight ways. Then come
    # each width and both widths up and down, and the other tip. A step with no width step moves the piece whole alone.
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
    if piece["kind"] != "dot" and not piece.get("inner"):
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
    pieces = inner_of(name, lines, own_pieces(lines[name]))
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


def gain_many(count, target, olds, news):
    # The fall in the cost where the drawn pieces `news` take the place of `olds`, counted in the box of all of them
    boxes = [(top, left, top + mask.shape[0], left + mask.shape[1]) for mask, (top, left) in olds + news
             if mask.size]
    if not boxes:
        return 0
    top, left = min(b[0] for b in boxes), min(b[1] for b in boxes)
    bottom, right = max(b[2] for b in boxes), max(b[3] for b in boxes)
    here = count[top:bottom, left:right].copy()
    aim = target[top:bottom, left:right]
    before = np.count_nonzero((here > 0) ^ aim)
    for sign, drawn_pieces in ((-1, olds), (1, news)):
        for mask, (mask_top, mask_left) in drawn_pieces:
            here[mask_top - top:mask_top - top + mask.shape[0], mask_left - left:mask_left - left + mask.shape[1]] += \
                sign * mask
    return before - np.count_nonzero((here > 0) ^ aim)


def at_place(piece, place):
    # A piece of a component as the glyph draws it at the place of a use
    dx, dy, sx, sy = place
    scale = (sx * sy) ** 0.5
    coords = [dx + sx * v if i % 2 == 0 else dy + sy * v for i, v in enumerate(piece["coords"])]
    return {"kind": piece["kind"], "coords": coords, "h0": piece["h0"] * scale, "h1": piece["h1"] * scale,
            "tip": piece["tip"]}


def drawn_of(piece):
    return {"kind": piece["kind"], "coords": piece["coords"], "h0": piece["half"][0], "h1": piece["half"][1],
            "tip": piece["tip"]}


# The steps of a move of a use in design units, each with the step of its scales in percent
PLACE_STEPS = ((96.0, 12.0), (64.0, 8.0), (32.0, 4.0), (16.0, 2.0), (8.0, 1.0), (4.0, 1.0), (2.0, 1.0))
# The most moves of each use at one step
PLACE_MOVES = 24
# The most users of a component that its fit holds it to, taken evenly from each user with a print
MOST_USERS = 48


def place_glyph(job):
    # The places of the uses of the glyph that best hold it to its print. Each use moves and scales whole, with the
    # pieces of the other uses and of the glyph's own in their places.
    folder, name = job
    target = print_of(folder, name)
    lines = LINES
    uses = [(at, words) for at, words in enumerate(lines[name]) if words and words[0] == "use"]
    count = np.zeros((SIDE, SIDE), dtype=np.int16)
    for piece in pen.pieces_of(name, lines):
        put(count, drawn(drawn_of(piece)), 1)
    before = shares(count, target)
    places = {at: pen.place_of(words) for at, words in uses}

    def masks_of(component, place):
        return [drawn(drawn_of(piece)) for piece in pen.pieces_of(component, lines, place)]

    masks = {at: masks_of(words[1], places[at]) for at, words in uses}
    for step, scale_step in PLACE_STEPS:
        for _ in range(PLACE_MOVES):
            better = False
            for at, words in uses:
                dx, dy, sx, sy = places[at]
                cent = scale_step / 100.0
                trials = [(dx + wx * step, dy + wy * step, sx, sy) for wx, wy in WAYS]
                trials += [(dx, dy, sx + a * cent, sy + b * cent) for a, b in WAYS]
                for trial in trials:
                    if min(trial[2], trial[3]) < 0.1:
                        continue
                    new = masks_of(words[1], trial)
                    if gain_many(count, target, masks[at], new) > 0:
                        for mask in masks[at]:
                            put(count, mask, -1)
                        for mask in new:
                            put(count, mask, 1)
                        places[at], masks[at] = trial, new
                        better = True
                        break
            if not better:
                break
    words_out = [list(w) for w in lines[name]]
    for at, words in uses:
        dx, dy, sx, sy = places[at]
        words_out[at] = ["use", words[1], "%d" % round(dx), "%d" % round(dy), "%d" % round(100.0 * sx),
                         "%d" % round(100.0 * sy)]
    return name, words_out, before, shares(count, target)


def fit_component(job):
    # The pieces of the component that best hold each of its users to its print at once. A move of a piece stays
    # where it lowers the sum of the costs of the users.
    component, users = job
    lines = LINES
    pieces = inner_of(component, lines, own_pieces(lines[component]))
    holders = []
    for folder, user in users:
        target = print_of(folder, user)
        count = np.zeros((SIDE, SIDE), dtype=np.int16)
        places = {}
        for piece in pen.pieces_of(user, lines):
            put(count, drawn(drawn_of(piece)), 1)
            if piece["owner"] == component:
                places[piece["place"]] = True
        places = list(places)
        masks = [[drawn(at_place(piece, place)) for piece in pieces] for place in places]
        holders.append({"target": target, "count": count, "places": places, "masks": masks})
    before = sum(np.count_nonzero((h["count"] > 0) ^ h["target"]) for h in holders)
    for step, wstep in STEPS[3:]:
        for _ in range(ROUNDS):
            better = False
            for index in range(len(pieces)):
                for trial in moves(pieces[index], step, wstep):
                    if not lawful(trial):
                        continue
                    news = [[drawn(at_place(trial, place)) for place in h["places"]] for h in holders]
                    total = sum(gain_many(h["count"], h["target"], [m[index] for m in h["masks"]], new)
                                for h, new in zip(holders, news))
                    if total > 0:
                        for h, new in zip(holders, news):
                            for m, mask in zip(h["masks"], new):
                                put(h["count"], m[index], -1)
                                put(h["count"], mask, 1)
                                m[index] = mask
                        pieces[index] = trial
                        better = True
            if not better:
                break
    after = sum(np.count_nonzero((h["count"] > 0) ^ h["target"]) for h in holders)
    words = [list(w) for w in lines[component]]
    for piece in pieces:
        words[piece["at"]] = words_of(piece)
    return component, words, before, after


def score_glyph(job):
    # The shares of the glyph as the font draws it
    folder, name = job
    count = np.zeros((SIDE, SIDE), dtype=np.int16)
    for piece in pen.pieces_of(name, LINES):
        put(count, drawn(drawn_of(piece)), 1)
    return name, shares(count, print_of(folder, name))


def users_of(lines, folder):
    # The users with a print of each component, at any depth
    out = {}
    for name in lines:
        if not capture.has_crop(folder, name):
            continue
        for component in pen.used_by(name, lines):
            out.setdefault(component, []).append(name)
    return out


def written(font, target, fitted):
    # The font with the fitted lines in each fitted glyph. Each item stays in its place, its layers and its inputs
    # with it.
    items = font_file.items_of(font)
    for item in items:
        if item["kind"] == "glyph" and item["name"] in fitted:
            item["lines"] = item["lines"][:1] + [" ".join(words) for words in fitted[item["name"]] if words]
    open(target, "w", encoding="utf-8", newline="\n").write(font_file.text_of(items))


def shared_fit(font, folder, target, procs, rounds):
    # The fit of a font whose glyphs use their parts. Each round fits the places of the uses of each glyph first. Then
    # come the pieces of each component against its users, and last the pieces of each glyph's own. The report gives the
    # shares of each glyph before and after.
    _, blocks = pen.read(font)
    lines = {block["name"]: block["lines"] for block in blocks}
    chosen = [b["name"] for b in blocks if not b["component"] and capture.has_crop(folder, b["name"])]
    start = {}
    report = []
    for turn in range(rounds):
        with Pool(procs, initializer=keep, initargs=(lines, {})) as pool:
            placing = [n for n in chosen if any(w and w[0] == "use" for w in lines[n])]
            for name, words, before, after in pool.imap_unordered(place_glyph, [(folder, n) for n in placing]):
                lines[name] = words
                start.setdefault(name, before)
        users = users_of(lines, folder)
        jobs = []
        for component, names in users.items():
            if not any(w and w[0] in pen.COUNT for w in lines[component]):
                continue
            pick = names if len(names) <= MOST_USERS else [names[i * len(names) // MOST_USERS]
                                                            for i in range(MOST_USERS)]
            jobs.append((component, [(folder, n) for n in pick]))
        jobs.sort(key=lambda job: -len(job[1]))
        fall = 0
        with Pool(procs, initializer=keep, initargs=(lines, {})) as pool:
            for component, words, before, after in pool.imap_unordered(fit_component, jobs):
                lines[component] = words
                fall += before - after
        with Pool(procs, initializer=keep, initargs=(lines, {})) as pool:
            for name, words, before, after, _ in pool.imap_unordered(fit_glyph, [(folder, n) for n in chosen]):
                lines[name] = words
                start.setdefault(name, before)
        print("round %d: %d uses placed, %d components, %d cells of components" % (turn + 1, len(placing),
                                                                                    len(jobs), fall), flush=True)
    with Pool(procs, initializer=keep, initargs=(lines, {})) as pool:
        for name, after in pool.imap_unordered(score_glyph, [(folder, n) for n in chosen]):
            report.append("%s under %.3f on %.3f to under %.3f on %.3f" % (name, start[name][0], start[name][1],
                                                                            after[0], after[1]))
    written(font, target, {name: words for name, words in lines.items()})
    return sorted(report)


def pen_fit(font, folder, target, procs, names=None, seeds=None):
    # Fit each glyph of the font that has a crop in `folder`, or each of `names`, and write the font to `target`. The
    # fit also starts a glyph that the file `seeds` holds from its seed. The report gives each glyph's share of print
    # under the pen and share of pen on the print, before and after. It also gives whether the fit came from the seed.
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
    # The write keeps each item of the font in its place, with its layers and its inputs. It puts the fitted lines in
    # each fitted glyph
    items = font_file.items_of(font)
    for item in items:
        if item["kind"] == "glyph" and item["name"] in fitted:
            item["lines"] = item["lines"][:1] + [" ".join(words) for words in fitted[item["name"]] if words]
    open(target, "w", encoding="utf-8", newline="\n").write(font_file.text_of(items))
    return sorted(report)
