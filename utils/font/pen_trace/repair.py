# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#
# The repairs of a pen font, in place.
#
# The cut takes each spur that the audit finds out of the block that holds it, with its edges. Each order that
# counts through that block then takes the new numbers of its pieces: the glyphs, the components, the layer orders
# and the forms.
#
# The sweeps step ends each piece inside a stroke with a stop in place of a sweep.
#
# The gaps step finds each join of two pieces in a stroke where the first piece does not end at the start of the
# second.
#
# The trim cuts each end of a stroke that runs onto another part of the ink of the print back to its own part.
#
# The swap puts two strokes of the base order of a glyph in the place of each other.
#
# The replace puts each glyph block of a file of blocks in the place of the block of the same name. A block with no
# match goes in at the end. A component that the old block used and that nothing uses now goes out of the font.
# Then each component goes in before the first block that uses it.
#
# The edit gives pieces new kinds and points in the frame of their glyph, and glyphs new base orders. A component
# of one use that an edit takes past the frame of the fit then takes a place that holds each of its points.
from multiprocessing import Pool

import numpy as np
from scipy import ndimage
from scipy.spatial import cKDTree

import audit
import capture
import font_file
import pen

# the units past the half width of a piece of another stroke where a point of a stroke is still on that piece
NEAR = 8.0
# the bounds in its own frame that the fit keeps each point of a component in
FRAME = (-100.0, 1100.0)


def renumbered(words, keep):
    # The words of an order with each piece at its new number. A piece that leaves drops out of its stroke.
    groups = []
    for group in words:
        numbers = [str(keep[int(number) - 1]) for number in group.split("+") if keep[int(number) - 1]]
        groups.append("+".join(numbers))
    return groups


def kept(name, lines, cut):
    # The new number of each piece of the glyph `name`, or 0 where the piece leaves
    keep, count = [], 0
    for piece in pen.pieces_of(name, lines):
        if (piece["owner"], piece["index"]) in cut:
            keep.append(0)
        else:
            count += 1
            keep.append(count)
    return keep


def cut(path):
    items = font_file.items_of(path)
    lines = {item["name"]: [line.split() for line in item["lines"]] for item in items if item["kind"] == "glyph"}
    gone = {(owner, index) for _, _, _, owner, index in audit.spur_pieces(lines)}
    if gone:
        rewrite(path, items, lines, gone, {})
    return len(gone)


def strokes_of(items):
    # The lines of each glyph and form, and its strokes. The strokes come from the order of each glyph, each order of
    # a layer for it, and the order of each form. A form has the key " form <tag> <name>".
    blocks = {item["name"]: [line.split() for line in item["lines"][1:-1]] for item in items
              if item["kind"] == "glyph"}
    groups = {name: pen.order_of(blocks[name]) for name in blocks}
    for layer in (item for item in items if item["kind"] == "layer"):
        for inner in layer["items"]:
            words = inner["lines"][0].split()
            if inner["kind"] == "text" and len(words) > 2 and words[0] == "order" and words[1] in groups:
                groups[words[1]] = groups[words[1]] + pen.groups_of(words[2:])
            elif inner["kind"] == "form":
                key = " form %s %s" % (layer["tag"], inner["name"])
                blocks[key] = [line.split() for line in inner["lines"][1:-1]]
                groups[key] = pen.order_of(blocks[key])
    return blocks, groups


def gaps(path):
    # Each join of two pieces in a stroke where the end of the first piece is not the start of the second. The
    # renderer draws a stroke as one path, so a gap there bends the stroke. The answer is the report, one join to a
    # line, with the two points in the frame of the glyph.
    blocks, groups = strokes_of(font_file.items_of(path))
    report = set()
    for name, strokes in groups.items():
        pieces = pen.pieces_of(name, blocks)
        for group in strokes:
            for first, second in zip(group, group[1:]):
                if not (0 < first <= len(pieces) and 0 < second <= len(pieces)):
                    continue
                end = pieces[first - 1]["coords"][-2:]
                start = pieces[second - 1]["coords"][:2]
                if max(abs(end[0] - start[0]), abs(end[1] - start[1])) > 0.5:
                    report.add("%s %d+%d %.0f %.0f to %.0f %.0f" % (name.strip(), first, second, end[0], end[1],
                                                                   start[0], start[1]))
    return sorted(report)


def sweeps(path):
    # Each piece with a sweep that a later piece of its stroke follows ends with a stop. The renderer tapers a sweep
    # to nothing at the end of its piece, so a sweep there makes a gap inside the stroke. A piece of a component that
    # is inside a stroke of one user ends with a stop in each user.
    items = font_file.items_of(path)
    blocks, groups = strokes_of(items)
    stops = set()
    for name, strokes in groups.items():
        pieces = pen.pieces_of(name, blocks)
        for group in strokes:
            for number in group[:-1]:
                if 0 < number <= len(pieces) and pieces[number - 1]["tip"] == "sweep":
                    stops.add((pieces[number - 1]["owner"], pieces[number - 1]["index"]))

    def stopped(name, block_lines):
        out, index = [], 0
        for line in block_lines:
            words = line.split()
            if words and words[0] in pen.COUNT:
                if (name, index) in stops and "tip" in words:
                    at = words.index("tip")
                    words = words[:at] + words[at + 2:]
                    line = " ".join(words)
                index += 1
            out.append(line)
        return out

    for item in items:
        if item["kind"] == "glyph":
            item["lines"] = stopped(item["name"], item["lines"])
        elif item["kind"] == "layer":
            for inner in item["items"]:
                if inner["kind"] == "form":
                    inner["lines"] = stopped(" form %s %s" % (item["tag"], inner["name"]), inner["lines"])
    open(path, "w", encoding="utf-8", newline="\n").write(font_file.text_of(items))
    return len(stops)


def rewrite(path, items, lines, gone, changed):
    # The font with each piece of `gone` taken out with its edges, and each piece of `changed` on its new line. The
    # orders of the glyphs, the components, the layers and the forms take the new numbers of their pieces.
    glyphs = {item["name"]: item for item in items if item["kind"] == "glyph"}
    keep_of = {name: kept(name, lines, gone) for name in glyphs}
    for name, item in glyphs.items():
        out, index, dropping = [], 0, False
        for line in item["lines"]:
            words = line.split()
            if words and words[0] in pen.COUNT:
                dropping = (name, index) in gone
                line = " ".join(changed.get((name, index), words))
                index += 1
            elif not words or words[0] != "edge":
                dropping = False
            if dropping:
                continue
            if words and words[0] == "order":
                line = " ".join(["order"] + renumbered(words[1:], keep_of[name]))
            out.append(line)
        item["lines"] = out
    for layer in (item for item in items if item["kind"] == "layer"):
        for inner in layer["items"]:
            words = inner["lines"][0].split()
            if inner["kind"] == "text" and words and words[0] == "order" and words[1] in keep_of:
                inner["lines"] = [" ".join(["order", words[1]] + renumbered(words[2:], keep_of[words[1]]))]
            elif inner["kind"] == "form":
                form_lines = dict(lines)
                form_lines[" form"] = [line.split() for line in inner["lines"]]
                keep = kept(" form", form_lines, gone)
                inner["lines"] = [" ".join(["order"] + renumbered(line.split()[1:], keep))
                                  if line.split()[:1] == ["order"] else line for line in inner["lines"]]
    open(path, "w", encoding="utf-8", newline="\n").write(font_file.text_of(items))


def stroke_ends(job):
    # For each end of each stroke of a glyph, the piece at that end and the share of it to cut. A point is the
    # stroke's own where it is more than NEAR units past the half width of each piece of other strokes. A stroke
    # has a main part of the ink: the part with the most of its own points. From each end, the step goes in to the
    # first point on the main part. The cut takes the points before it where one of them lies on another part. An end
    # piece with no point on the main part gets None: its stroke holds the wrong pieces.
    folder, name = job
    dark = capture.dark_of(folder, name)
    frame = capture.frame_of(folder, name)
    parts, _ = ndimage.label(dark >= 0.5)
    pieces = pen.pieces_of(name, audit.LINES)
    groups = pen.order_of(audit.LINES[name])
    samples = [audit.sampled(piece) for piece in pieces]
    hits = []
    for points in samples:
        cols = np.clip(np.round(points[:, 0] * frame["ux"] + frame["fx"] - 0.5).astype(int), 0, dark.shape[1] - 1)
        rows = np.clip(np.round(points[:, 1] * frame["uy"] + frame["fy"] - 0.5).astype(int), 0, dark.shape[0] - 1)
        hits.append(parts[rows, cols])
    found = []
    for at, group in enumerate(groups):
        mine = np.vstack([samples[number - 1] for number in group])
        shared = np.zeros(len(mine), dtype=bool)
        for other, rest in enumerate(groups):
            if other == at:
                continue
            for number in rest:
                reach = max(pieces[number - 1]["half"]) + NEAR
                shared |= cKDTree(samples[number - 1]).query(mine)[0] <= reach
        every = np.concatenate([hits[number - 1] for number in group])
        own = every[(every > 0) & ~shared]
        on = own if len(own) else every[every > 0]
        if len(on) == 0:
            continue
        main = int(np.bincount(on).argmax())
        for end, number in (("start", group[0]), ("end", group[-1])):
            piece = pieces[number - 1]
            hit = hits[number - 1] if end == "start" else hits[number - 1][::-1]
            inside = np.nonzero(hit == main)[0]
            key = (piece["owner"], piece["index"], end)
            if len(inside) == 0:
                found.append((key, name, None if len(group) > 1 and piece["kind"] != "dot" else 0.0))
                continue
            head = hit[:inside[0]]
            other = bool(((head > 0) & (head != main)).any())
            found.append((key, name, inside[0] / float(audit.SAMPLES - 1) if other else 0.0))
    return found


def split(points, t):
    # The control points of the part of a curve before `t` and of the part after it
    left, right = [points[0]], [points[-1]]
    while len(points) > 1:
        points = [((1 - t) * a[0] + t * b[0], (1 - t) * a[1] + t * b[1]) for a, b in zip(points, points[1:])]
        left.append(points[0])
        right.append(points[-1])
    return left, right[::-1]


def trimmed(words, start, end):
    # The line of a piece that keeps its curve from `start` to `end`, with its widths at those places. Each number is
    # a whole unit of the grid of the font, as the fit writes it.
    count = pen.COUNT[words[0]]
    values = [float(v) for v in words[1:1 + count]]
    points = list(zip(values[0::2], values[1::2]))
    first, second, rest = pen.ramp_of(words[1 + count:])
    if end < 1.0:
        points = split(points, end)[0]
    if start > 0.0:
        points = split(points, start / end)[1]
    out = [words[0]] + [str(int(round(v))) for point in points for v in point]
    if first is not None:
        # A piece with the same width at its two ends gives the width once
        widths = [str(int(round(first + (second - first) * at))) for at in (start, end)]
        out += ["w"] + (widths[:1] if widths[0] == widths[1] else widths)
    return out + rest


def trim(path, folder, procs):
    # Each end of a stroke that runs onto another part of the ink goes back to its own part. A piece changes only
    # where each of its uses in the glyphs asks for a cut at that end, and no form uses it. Then it takes the least of
    # those cuts. The trace must follow, since the edges of a cut piece stay as they were. An end piece with no point
    # on the part of its stroke stays, and the report names it, since the order groups it wrong. The answer is the
    # report, one change or one such piece to a line.
    items = font_file.items_of(path)
    lines = {item["name"]: [line.split() for line in item["lines"]] for item in items if item["kind"] == "glyph"}
    names = [name for name in lines if name.startswith("uni") and capture.has_crop(folder, name)]
    with Pool(max(1, min(procs, len(names))), audit.keep_lines, (lines,)) as pool:
        found = [one for many in pool.imap(stroke_ends, [(folder, name) for name in names], chunksize=8)
                 for one in many]
    asks = {}
    for key, name, share in found:
        asks.setdefault(key, []).append((name, share))
    uses = {}
    for name in lines:
        if name.startswith("uni"):
            for piece in pen.pieces_of(name, lines):
                uses[(piece["owner"], piece["index"])] = uses.get((piece["owner"], piece["index"]), 0) + 1
    in_forms = set()
    for layer in (item for item in items if item["kind"] == "layer"):
        for inner in (inner for inner in layer["items"] if inner["kind"] == "form"):
            for words in (line.split() for line in inner["lines"]):
                if words and words[0] == "use":
                    in_forms |= pen.used_by(words[1], lines) | {words[1]}
    report = ["%s piece %d of %s lies off the part of its stroke at its %s" % (name, index + 1, owner, end)
              for (owner, index, end), wanted in sorted(asks.items()) for name, share in wanted if share is None]
    ends = {}
    for (owner, index, end), wanted in asks.items():
        cuts = [share for _, share in wanted if share is not None]
        if not cuts or 0.0 in cuts or len(wanted) < uses[(owner, index)] or owner in in_forms:
            continue
        ends.setdefault((owner, index), {})[end] = min(cuts)
    changed = {}
    for (owner, index), cut_at in ends.items():
        words = [w for w in lines[owner] if w and w[0] in pen.COUNT][index]
        users = sorted({name for (key_owner, key_index, _), wanted in asks.items()
                        if (key_owner, key_index) == (owner, index) for name, _ in wanted})
        start = cut_at.get("start", 0.0)
        end = 1.0 - cut_at.get("end", 0.0)
        if end - start < 0.2:
            report.append("%s piece %d kept: the cut leaves %.2f of it (%s)" % (owner, index + 1, end - start,
                                                                                 " ".join(users)))
            continue
        changed[(owner, index)] = trimmed(words, start, end)
        report.append("%s piece %d %.2f to %.2f (%s)" % (owner, index + 1, start, end, " ".join(users)))
    if changed:
        rewrite(path, items, lines, set(), changed)
    return report


def swap(path, jobs):
    # Each job is a glyph and the numbers of two strokes of its base order. The answer is the new order lines.
    items = font_file.items_of(path)
    jobs = dict((name, (first, second)) for name, first, second in jobs)
    changed = []
    for item in items:
        if item["kind"] != "glyph" or item["name"] not in jobs:
            continue
        first, second = jobs.pop(item["name"])
        for at, line in enumerate(item["lines"]):
            words = line.split()
            if words[:1] == ["order"]:
                groups = words[1:]
                groups[first - 1], groups[second - 1] = groups[second - 1], groups[first - 1]
                item["lines"][at] = " ".join(["order"] + groups)
                changed.append("%s %s" % (item["name"], item["lines"][at]))
                break
    if jobs:
        raise SystemExit("no glyph with an order: " + " ".join(sorted(jobs)))
    open(path, "w", encoding="utf-8", newline="\n").write(font_file.text_of(items))
    return changed


def moved(values, old, new):
    # The points of a piece or an edge in the frame of the place `old`, given in the frame of the place `new`
    out = []
    for at, value in enumerate(values):
        axis = at % 2
        out.append(str(int(round((old[axis] + old[2 + axis] * value - new[axis]) / new[2 + axis]))))
    return out


def widths(rest, ratio):
    # The words after the points of a piece, with its two widths times `ratio`
    out = list(rest)
    if "w" in out:
        at = out.index("w") + 1
        while at < len(out) and at <= out.index("w") + 2 and pen.is_number(out[at]):
            out[at] = str(max(1, int(round(float(out[at]) * ratio))))
            at += 1
    return out


def placed_again(name, comp, lines):
    # The component `comp` of the glyph `name` takes the place that maps the box of its points onto 0 to 1000 of its
    # own frame. Its points, edges and widths keep their places in the glyph.
    uses = [w for block in lines.values() for w in block if w and w[0] == "use" and w[1] == comp]
    at = next((at for at, w in enumerate(lines[name]) if w and w[0] == "use" and w[1] == comp), None)
    if len(uses) != 1 or at is None:
        raise SystemExit("%s: %s passes its frame, and only a component of one use in the glyph moves" % (name, comp))
    old = pen.place_of(lines[name][at])
    points = [v for piece in pen.pieces_of(name, lines) if piece["owner"] == comp for v in piece["coords"]]
    xs, ys = points[0::2], points[1::2]
    dx, dy = int(np.floor(min(xs))), int(np.floor(min(ys)))
    sx = max(1, int(np.ceil((max(xs) - dx) / 10.0)))
    sy = max(1, int(np.ceil((max(ys) - dy) / 10.0)))
    new = (dx, dy, sx / 100.0, sy / 100.0)
    ratio = ((old[2] * old[3]) / (new[2] * new[3])) ** 0.5
    for line_at, words in enumerate(lines[comp]):
        if words and words[0] in pen.COUNT:
            n = pen.COUNT[words[0]]
            lines[comp][line_at] = [words[0]] + moved([float(v) for v in words[1:1 + n]], old, new) + widths(
                words[1 + n:], ratio)
        elif words and words[0] == "edge":
            lines[comp][line_at] = words[:2] + moved([float(v) for v in words[2:]], old, new)
    lines[name][at] = ["use", comp, str(dx), str(dy), str(sx), str(sy)]
    return "%s %s placed at %s" % (name, comp, " ".join(lines[name][at][2:]))


def edit(path, edits):
    # Each edit is a piece, an add, a drop or an order of one glyph. A piece edit gives a glyph, the number of a piece
    # there, a kind and the points in the frame of the glyph. The piece takes the kind and the points in the frame of
    # the block that owns it. Its widths and its tip stay. An order edit gives a glyph and the strokes of its base
    # order.
    #
    # An add gives a glyph and a whole piece line. The piece goes into the block of the glyph as its last piece. A
    # drop gives a glyph and the number of a piece of its own block. The piece and its edges go, and each later piece
    # takes the number before its own. At the end, the order of each changed glyph must hold each of its pieces
    # once. A component with a point past FRAME then takes a new place.
    #
    # The file holds only glyph blocks, as a seeded file does. A file with a locale layer is a refusal, because the
    # write keeps only the head and the blocks.
    head, blocks = pen.read(path)
    kept = len([line for line in head if line.strip()])
    kept += sum(1 + len([words for words in block["lines"] if words]) for block in blocks)
    if kept != len([raw for raw in open(path, encoding="utf-8") if raw.strip()]):
        raise SystemExit("%s has lines outside its glyph blocks. Edit a seeded file, then merge it with replace."
                         % path)
    lines = {block["name"]: block["lines"] for block in blocks}

    def piece_of(name, number):
        # The piece of that number in the glyph, or a refusal where the glyph has no such piece
        pieces = pen.pieces_of(name, lines)
        if not 1 <= number <= len(pieces):
            raise SystemExit("%s has %d pieces, and no piece %d" % (name, len(pieces), number))
        return pieces[number - 1]

    report = []
    past = []
    counted = set()
    for words in edits:
        if words[0] == "order":
            name, groups = words[1], words[2:]
            at = next((at for at, w in enumerate(lines[name]) if w and w[0] == "order"), None)
            if at is None:
                raise SystemExit("%s has no order" % name)
            lines[name][at] = ["order"] + groups
            counted.add(name)
            report.append(" ".join(lines[name][at]))
        elif words[0] == "add":
            name, kind = words[1], words[2]
            if kind not in pen.COUNT or len(words) < 3 + pen.COUNT[kind]:
                raise SystemExit("%s: an added %s takes %d numbers" % (name, kind, pen.COUNT.get(kind, 0)))
            at = next((at for at, w in enumerate(lines[name]) if w and w[0] in ("order", "end")), len(lines[name]))
            lines[name].insert(at, words[2:])
            counted.add(name)
            report.append("%s %d %s" % (name, len(pen.pieces_of(name, lines)), " ".join(words[2:])))
        elif words[0] == "drop":
            name, number = words[1], int(words[2])
            piece = piece_of(name, number)
            if piece["owner"] != name:
                raise SystemExit("%s %d lies in the component %s" % (name, number, piece["owner"]))
            index = -1
            for at, line in enumerate(lines[name]):
                if line and line[0] in pen.COUNT:
                    index += 1
                    if index == piece["index"]:
                        end = at + 1
                        while end < len(lines[name]) and lines[name][end][:1] == ["edge"]:
                            end += 1
                        del lines[name][at:end]
                        break
            counted.add(name)
            report.append("%s %d dropped" % (name, number))
        elif words[0] == "piece":
            name, number, kind = words[1], int(words[2]), words[3]
            values = [float(v) for v in words[4:]]
            if kind not in pen.COUNT or len(values) != pen.COUNT[kind]:
                raise SystemExit("%s %d: a %s takes %d numbers" % (name, number, kind, pen.COUNT.get(kind, 0)))
            piece = piece_of(name, number)
            local = moved(values, (0.0, 0.0, 1.0, 1.0), piece["place"])
            owner = lines[piece["owner"]]
            index = -1
            for at, line in enumerate(owner):
                if line and line[0] in pen.COUNT:
                    index += 1
                    if index == piece["index"]:
                        owner[at] = [kind] + local + line[1 + pen.COUNT[line[0]]:]
                        break
            report.append("%s %d %s" % (name, number, " ".join(owner[at])))
            if piece["owner"] != name and any(not FRAME[0] <= float(v) <= FRAME[1] for v in local):
                past.append((name, piece["owner"]))
        else:
            raise SystemExit("an edit is a piece, an add, a drop or an order: " + " ".join(words))
    for name in sorted(counted):
        held = sorted(n for group in pen.order_of(lines[name]) for n in group)
        if held != list(range(1, len(pen.pieces_of(name, lines)) + 1)):
            raise SystemExit("%s: the order does not hold each piece of the glyph once" % name)
    for name, comp in sorted(set(past)):
        report.append(placed_again(name, comp, lines))
    pen.write(path, head, blocks, lines)
    return report


def uses_of(item):
    return {line.split()[1] for line in item["lines"] if line.split()[:1] == ["use"]}


def unused_dropped(items, names):
    # Take out each of the named components that no glyph, component or form uses. A component that only a dropped
    # component used is then dropped too.
    dropped = 0
    while names:
        used = set()
        for item in items:
            inner = item["items"] if item["kind"] == "layer" else [item]
            for one in inner:
                if one["kind"] in ("glyph", "form"):
                    used |= uses_of(one)
        gone = [at for at, item in enumerate(items) if item["kind"] == "glyph" and item["name"] in names
                and item["name"] not in used and len(item["lines"][0].split()) == 2]
        names = set()
        for at in reversed(gone):
            names |= uses_of(items[at])
            del items[at]
            dropped += 1
    return dropped


def unfit_orders(items, names):
    # Each order of a layer for one of the named glyphs that does not hold each piece of the glyph once, with the tag
    # of its layer
    blocks = {item["name"]: [line.split() for line in item["lines"][1:-1]] for item in items
              if item["kind"] == "glyph"}
    out = []
    for layer in (item for item in items if item["kind"] == "layer"):
        for inner in (inner for inner in layer["items"] if inner["kind"] == "text"):
            words = inner["lines"][0].split()
            if len(words) > 2 and words[0] == "order" and words[1] in names and words[1] in blocks:
                held = sorted(number for group in pen.groups_of(words[2:]) for number in group)
                if held != list(range(1, len(pen.pieces_of(words[1], blocks)) + 1)):
                    out.append("%s %s" % (layer["tag"], " ".join(words)))
    return out


def replace(target, blocks):
    # The answer is the counts of the blocks replaced, the blocks added and the components dropped, then each order
    # of a layer for a new block that no longer holds each piece of its glyph once. That order needs an edit by hand,
    # since the new pieces can split or join the strokes of the old ones.
    items = font_file.items_of(target)
    new = [item for item in font_file.items_of(blocks) if item["kind"] == "glyph"]
    place = {item["name"]: at for at, item in enumerate(items) if item["kind"] == "glyph"}
    added = 0
    left = set()
    for block in new:
        if block["name"] in place:
            left |= uses_of(items[place[block["name"]]])
            items[place[block["name"]]] = block
        else:
            items.append(block)
            added += 1
    dropped = unused_dropped(items, left)
    font_file.used_first(items)
    open(target, "w", encoding="utf-8", newline="\n").write(font_file.text_of(items))
    return len(new) - added, added, dropped, unfit_orders(items, {block["name"] for block in new})
