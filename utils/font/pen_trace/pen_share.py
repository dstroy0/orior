# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#
# The share step. It makes each glyph use its parts, so that the font holds a part once.
#
# A draft gives the parts of a glyph. A draft line `part <code> x0 y0 x1 y1` puts the strokes of the glyph <code>
# from the full cell into the box. The words `<first> <last>` after the box take only those strokes, counted from 1.
# The lines `stroke`, `kou` and `ri` give strokes of the glyph's own. A draft glyph has its pieces in the order of
# its draft, each part in the order of the strokes of its source.
#
# A part has a role from its box: whole, left, right, top, bottom or inside. A part in one role has one form in each
# glyph, and the form can differ from the form of the source alone. Thus each part becomes a `use` of one component
# for its source, its strokes and its role:
#
# - A whole part in the whole cell uses its source.
# - A range of strokes that one use of the source holds uses the component of that use.
# - A component `part_<code>_<role>` or `part_<code>_<first>_<last>` of the font with the same kinds of pieces holds
#   the part.
# - Else the step makes the component `part_<code>_<role>` or `part_<code>_<first>_<last>_<role>`. Each point and
#   each width of its pieces is the median over the glyphs that use it, each taken back to the frame of the component.
#
# The place of a use takes the pieces of the component onto the pieces of the glyph that the use takes the place of,
# in least squares. Thus the use stays where the fit put the glyph. Where those pieces are far from the component,
# the place comes from the box of the draft, and the glyph gives no median.
#
# A `use` puts the pieces of its component in the order of the component's file, and not in the order of its strokes.
# Thus the step numbers the pieces of the glyph again, and it changes the glyph's order and each order of a layer for
# the glyph to the new numbers. A glyph with uses before the step stays as it is.
#
# Before the parts, the step joins each copy of a component into the component. A copy is a component `<name>_<n>`
# with the same kinds of pieces and the same order as the component `<name>`, near to a place of the component. Each
# use of a copy becomes a use of the component at that place, and the copy goes out of the font.
import re
from collections import Counter

import numpy as np

import font_file
import pen

SHAPES = {"kou": 4, "ri": 5}
MIN_SCALE, MAX_SCALE = 0.2, 2.0
# The mean distance in design units past which the pieces of a glyph are too far from a component to give its place.
# The place then comes from the box of the draft.
FAR = 60.0
# The mean distance in design units up to which a copy joins its component
NEAR = 30.0
# The share of the cell from which a box is whole along an axis
FULL = 0.8
# The share of the cell from which a box is tall or wide
LONG = 0.7
# The passes of the medians of a new component
PASSES = 3


def drafts_of(paths):
    # The parts of each draft glyph by its name. A part is ("part", code, box, first, last) or ("own", pieces), where
    # first and last are 0 for the whole glyph.
    out = {}
    name, parts = None, []
    for path in paths:
        for raw in open(path, encoding="utf-8"):
            words = raw.split()
            if not words or words[0].startswith("#"):
                continue
            if words[0] == "char":
                code = int(words[1], 16)
                name = ("uni%04X" % code) if code <= 0xFFFF else ("u%X" % code)
                parts = []
            elif words[0] == "part":
                code = int(words[1], 16)
                source = ("uni%04X" % code) if code <= 0xFFFF else ("u%X" % code)
                box = [float(v) for v in words[2:6]]
                first, last = (int(words[6]), int(words[7])) if len(words) > 7 else (0, 0)
                parts.append(("part", source, box, first, last))
            elif words[0] in SHAPES:
                parts.append(("own", SHAPES[words[0]]))
            elif words[0] == "stroke":
                parts.append(("own", len(" ".join(words[1:]).split(";"))))
            elif words[0] == "end" and name is not None:
                out[name] = parts
                name = None
    return out


def role_of(box):
    # The role of a part from its box
    x0, y0, x1, y1 = box
    wide, tall = (x1 - x0) / 1000.0, (y1 - y0) / 1000.0
    if wide >= FULL and tall >= FULL:
        return "whole"
    if tall >= LONG and wide < tall:
        return "left" if x0 + x1 < 1000.0 else "right"
    if wide >= LONG:
        return "top" if y0 + y1 < 1000.0 else "bottom"
    return "inside"


def units_of(name, lines):
    # The units of a block in the order of its file. A unit is a use with its component, its place and the count of
    # its pieces, or one piece of the block's own. Each unit holds the numbers of its pieces, from 1.
    units = []
    at = 1
    for words in lines[name]:
        if not words:
            continue
        if words[0] == "use":
            count = len(pen.pieces_of(words[1], lines))
            units.append({"use": words[1], "place": pen.place_of(words), "words": words,
                          "numbers": list(range(at, at + count))})
            at += count
        elif words[0] in pen.COUNT:
            units.append({"use": None, "words": words, "numbers": [at]})
            at += 1
    return units


def strokes_of(name, lines):
    # The strokes of a block as lists of piece numbers, from its order, else one stroke to each piece
    order = pen.order_of(lines[name])
    if order:
        return order
    return [[number] for number in range(1, len(pen.pieces_of(name, lines)) + 1)]


def place_fit(ours, theirs):
    # The place (dx, dy, sx, sy) that takes the points `ours` nearest to the points `theirs` in least squares, and
    # the mean distance that stays. A scale along an axis where the points do not spread stays at the scale of the
    # other axis.
    ours = np.array(ours, dtype=float).reshape(-1, 2)
    theirs = np.array(theirs, dtype=float).reshape(-1, 2)
    scales = []
    for axis in (0, 1):
        spread = np.var(ours[:, axis])
        scales.append(np.cov(ours[:, axis], theirs[:, axis], bias=True)[0, 1] / spread if spread > 400.0 else None)
    known = [s for s in scales if s is not None]
    fallback = known[0] if known else 1.0
    scales = [min(max(fallback if s is None else s, MIN_SCALE), MAX_SCALE) for s in scales]
    moves = [np.mean(theirs[:, axis] - scales[axis] * ours[:, axis]) for axis in (0, 1)]
    left = ours * np.array(scales) + np.array(moves) - theirs
    return (moves[0], moves[1], scales[0], scales[1]), float(np.mean(np.hypot(left[:, 0], left[:, 1])))


def points_of(pieces):
    # The two ends of each piece, as the kinds of two pieces in the same place can differ
    return [v for piece in pieces for v in list(piece[:2]) + list(piece[-2:])]


def piece_of(words):
    # The kind, the points, the two widths and the tip of the words of a piece
    n = pen.COUNT[words[0]]
    first, second, rest = pen.ramp_of(words[1 + n:])
    first = 60.0 if first is None else first
    second = first if second is None else second
    tip = rest[rest.index("tip") + 1] if "tip" in rest else "stop"
    return {"kind": words[0], "coords": [float(v) for v in words[1:1 + n]], "widths": (first, second), "tip": tip}


def piece_words(piece):
    # A piece with the same width at its two ends gives the width once
    words = [piece["kind"]] + ["%d" % round(v) for v in piece["coords"]] + ["w", "%d" % round(piece["widths"][0])]
    if piece["kind"] != "dot" and round(piece["widths"][1]) != round(piece["widths"][0]):
        words.append("%d" % round(piece["widths"][1]))
    if piece["tip"] != "stop":
        words += ["tip", piece["tip"]]
    return words


def use_words(component, place):
    dx, dy, sx, sy = place
    return ["use", component, "%d" % round(dx), "%d" % round(dy), "%d" % round(100.0 * sx), "%d" % round(100.0 * sy)]


def order_words(groups, new_of):
    return ["+".join("%d" % new_of[number] for number in group) for group in groups]


def renumber(items, name, new_of):
    # Give the order of the glyph `name` and each order of a layer for it the new numbers of its pieces
    for item in items:
        if item["kind"] == "glyph" and item["name"] == name:
            for at, line in enumerate(item["lines"]):
                words = line.split()
                if words and words[0] == "order":
                    item["lines"][at] = " ".join(["order"] + order_words(pen.groups_of(words[1:]), new_of))
        elif item["kind"] == "layer":
            for inner in item["items"]:
                if inner["kind"] != "text":
                    continue
                words = inner["lines"][0].split()
                if len(words) > 2 and words[0] == "order" and words[1] == name:
                    inner["lines"][0] = " ".join(["order", name] + order_words(pen.groups_of(words[2:]), new_of))


class Share:
    def __init__(self, font):
        self.items = font_file.items_of(font)
        self.glyphs = {item["name"]: item for item in self.items if item["kind"] == "glyph"}
        self.lines = {name: [line.split() for line in item["lines"][1:-1]] for name, item in self.glyphs.items()}
        self.plans = {}
        self.made = {}
        self.counts = {"glyphs": 0, "uses": 0, "far": 0, "kept": 0, "made": 0, "joined": 0, "skipped": 0}

    def put_lines(self, name, lines):
        self.lines[name] = lines
        item = self.glyphs[name]
        item["lines"] = item["lines"][:1] + [" ".join(words) for words in lines] + ["end"]

    def unit_of(self, source, sequence):
        # The use of the source that holds exactly the pieces `sequence`, or None
        for unit in units_of(source, self.lines):
            if unit["use"] and sorted(unit["numbers"]) == sorted(sequence):
                return unit
        return None

    def plan(self, name, parts):
        # The segments of the flat glyph `name` from its draft, or None where the draft does not fit the glyph. Each
        # new component that a segment names gains the pieces of the segment as a sample.
        lines = self.lines[name]
        if any(words and words[0] == "use" for words in lines):
            return None
        flat = [words for words in lines if words and words[0] in pen.COUNT]
        segments = []
        at = 0
        for part in parts:
            if part[0] == "own":
                segments.append({"kind": "own", "pieces": flat[at:at + part[1]]})
                at += part[1]
                continue
            _, source, box, first, last = part
            if source not in self.lines or source == name:
                return None
            strokes = strokes_of(source, self.lines)
            whole = first == 0 or (first == 1 and last == len(strokes))
            sequence = [number for group in (strokes if whole else strokes[first - 1:last]) for number in group]
            if at + len(sequence) > len(flat):
                return None
            pieces = flat[at:at + len(sequence)]
            at += len(sequence)
            frame = (box[0], box[1], (box[2] - box[0]) / 1000.0, (box[3] - box[1]) / 1000.0)
            role = role_of(box)
            segment = {"kind": "use", "pieces": pieces, "frame": frame, "inner": (0.0, 0.0, 1.0, 1.0)}
            unit = None if whole else self.unit_of(source, sequence)
            code = source[3:] if source.startswith("uni") else source[1:]
            if whole and role == "whole":
                segment.update(component=source, source=True)
            elif unit is not None:
                low = min(unit["numbers"])
                segment.update(component=unit["use"], inner=unit["place"], offsets=[n - low for n in sequence])
            else:
                kinds = [pen.pieces_of(source, self.lines)[n - 1]["kind"] for n in sequence]
                known = "part_%s_%s" % (code, role) if whole else "part_%s_%d_%d" % (code, first, last)
                if known in self.lines and known not in self.made and \
                        [p["kind"] for p in pen.pieces_of(known, self.lines)] == kinds:
                    segment.update(component=known, offsets=list(range(len(sequence))))
                else:
                    made = "part_%s_%s" % (code, role) if whole else "part_%s_%d_%d_%s" % (code, first, last, role)
                    while made in self.lines and made not in self.made:
                        made += "_s"
                    if made not in self.made:
                        self.made[made] = {"source": source, "sequence": sequence, "samples": [],
                                           "groups": strokes if whole else strokes[first - 1:last]}
                    self.made[made]["samples"].append(pieces)
                    segment.update(component=made, offsets=list(range(len(sequence))))
            segments.append(segment)
        if at != len(flat):
            return None
        return segments

    def make(self, name):
        # The new component `name`: the pieces of its source, then each point and width the median of its samples
        made = self.made[name]
        source = pen.pieces_of(made["source"], self.lines)
        pieces = []
        for number in made["sequence"]:
            piece = source[number - 1]
            pieces.append({"kind": piece["kind"], "coords": list(piece["coords"]),
                           "widths": (2.0 * piece["half"][0], 2.0 * piece["half"][1]), "tip": piece["tip"]})
        for _ in range(PASSES):
            taken = [[] for _ in pieces]
            for sample in made["samples"]:
                theirs = [piece_of(words) for words in sample]
                place, left = place_fit(points_of(p["coords"] for p in pieces), points_of(p["coords"] for p in theirs))
                if left > FAR:
                    continue
                dx, dy, sx, sy = place
                scale = (sx * sy) ** 0.5
                for index, (ours, other) in enumerate(zip(pieces, theirs)):
                    if ours["kind"] != other["kind"]:
                        continue
                    back = [(v - dx) / sx if i % 2 == 0 else (v - dy) / sy for i, v in enumerate(other["coords"])]
                    taken[index].append((back, [w / scale for w in other["widths"]], other["tip"]))
            for piece, samples in zip(pieces, taken):
                if not samples:
                    continue
                piece["coords"] = list(np.median(np.array([s[0] for s in samples]), axis=0))
                piece["widths"] = tuple(np.median(np.array([s[1] for s in samples]), axis=0))
                piece["tip"] = Counter(s[2] for s in samples).most_common(1)[0][0]
        new_of = {number: at + 1 for at, number in enumerate(made["sequence"])}
        lines = [piece_words(piece) for piece in pieces] + [["order"] + order_words(made["groups"], new_of)]
        item = {"kind": "glyph", "name": name, "lines": ["glyph %s" % name] + [" ".join(w) for w in lines] + ["end"]}
        self.items.insert(self.items.index(self.glyphs[made["source"]]), item)
        self.glyphs[name] = item
        self.lines[name] = lines
        self.counts["made"] += 1

    def emit(self, name, segments):
        # The glyph `name` as uses of its components and pieces of its own, with its orders given the new numbers
        lines = self.lines[name]
        flat_count = sum(len(segment["pieces"]) for segment in segments)
        rest = [words for words in lines if words and words[0] not in pen.COUNT and words[0] != "order"]
        new_lines = []
        new_of = {}
        old = 1
        new = 1
        for segment in segments:
            if segment["kind"] == "own":
                for words in segment["pieces"]:
                    new_lines.append(words)
                    new_of[old] = new
                    old += 1
                    new += 1
                continue
            component = segment["component"]
            if segment.get("source"):
                offsets = [n - 1 for group in strokes_of(component, self.lines) for n in group]
            else:
                offsets = segment["offsets"]
            # The place takes the pieces of the component onto the pieces of the glyph that it takes the place of
            theirs = pen.pieces_of(component, self.lines)
            place, left = place_fit(points_of(theirs[offset]["coords"] for offset in offsets),
                                    points_of(piece_of(words)["coords"] for words in segment["pieces"]))
            if left > FAR:
                place = pen.joined(segment["frame"], segment["inner"])
                self.counts["far"] += 1
            new_lines.append(use_words(component, place))
            for offset in offsets:
                new_of[old] = new + offset
                old += 1
            new += len(theirs)
            self.counts["uses"] += 1
        order = pen.order_of(lines) or [[n] for n in range(1, flat_count + 1)]
        new_lines += rest + [["order"] + order_words(order, new_of)]
        self.put_lines(name, new_lines)
        renumber([item for item in self.items if item["kind"] == "layer"], name, new_of)
        self.counts["glyphs"] += 1

    def join(self):
        # Join each copy of a component into the component
        copies = {}
        for name in self.glyphs:
            match = re.fullmatch(r"(part_.+)_(\d+)", name)
            if not match or match.group(1) not in self.lines:
                continue
            base = match.group(1)
            if self.shape(base) != self.shape(name):
                continue
            # The place that takes the component onto the copy. A copy far from each place of the component stays.
            place, left = place_fit(points_of(p["coords"] for p in pen.pieces_of(base, self.lines)),
                                    points_of(p["coords"] for p in pen.pieces_of(name, self.lines)))
            if left <= NEAR:
                copies[name] = (base, place)
        # A copy of a copy joins the first component of its chain
        for name in copies:
            while copies[name][0] in copies:
                base, place = copies[copies[name][0]]
                copies[name] = (base, pen.joined(copies[name][1], place))
        self.counts["joined"] = len(copies)

        def joined_words(words):
            base, place = copies[words[1]]
            return use_words(base, pen.joined(pen.place_of(words), place))

        for name in self.glyphs:
            changed = False
            lines = []
            for words in self.lines[name]:
                if words and words[0] == "use" and words[1] in copies:
                    words = joined_words(words)
                    changed = True
                lines.append(words)
            if changed:
                self.put_lines(name, lines)
        for layer in [item for item in self.items if item["kind"] == "layer"]:
            for form in [inner for inner in layer["items"] if inner["kind"] == "form"]:
                for at, line in enumerate(form["lines"]):
                    words = line.split()
                    if words and words[0] == "use" and words[1] in copies:
                        form["lines"][at] = " ".join(joined_words(words))
        for name in copies:
            self.items.remove(self.glyphs.pop(name))
            del self.lines[name]

    def shape(self, name):
        kinds = [words[0] if words[0] != "use" else "use " + words[1] for words in self.lines[name]
                 if words and (words[0] in pen.COUNT or words[0] == "use")]
        return kinds, pen.order_of(self.lines[name])


def share(font, draft_paths, target):
    # Join each copy of a component, make each draft glyph of the font use its parts, and write the font to target
    work = Share(font)
    work.join()
    drafts = drafts_of(draft_paths)
    names = [item["name"] for item in work.items if item["kind"] == "glyph" and item["name"] in drafts]
    for name in names:
        segments = work.plan(name, drafts[name])
        if segments is None:
            work.counts["skipped"] += 1
        else:
            work.plans[name] = segments
    for name in list(work.made):
        work.make(name)
    done = set()

    def visit(name):
        # A source goes before each glyph that uses it, as a source can change the order of its pieces
        if name in done or name not in work.plans:
            return
        done.add(name)
        for segment in work.plans[name]:
            if segment.get("source"):
                visit(segment["component"])
        work.emit(name, work.plans[name])

    for name in names:
        visit(name)
    font_file.used_first(work.items)
    open(target, "w", encoding="utf-8", newline="\n").write(font_file.text_of(work.items))
    return work.counts
