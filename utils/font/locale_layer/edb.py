# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#
# The stroke order pages of the Education Bureau of Hong Kong. The search of the lexical list gives the id of a
# character. The script of that id draws the character in CreateJS. A layer of the script with a timeline shows a
# stroke or a part of a stroke. Its shapes grow from the head of the stroke, and the frame where the first shape shows
# gives the order. A stroke starts each 24 frames, and a layer that starts between two of these continues a stroke.
#
# The track of a stroke is the line of points down the middle of its last shape. It starts at the end of the middle
# nearest the first shape, in the frame of the stage with y down. The codes are the ideographs of the base that
# Big5-HKSCS encodes.
import math
import os
import re
import time
import urllib.parse
import urllib.request

import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import dijkstra
from skimage.morphology import skeletonize

SITE = "https://www.edbchinese.hk"
SEARCH = SITE + "/lexlist_ch/result.jsp"
SCRIPT = SITE + "/EmbziciwebRes/stkdemo_js/%s/%s.js"
ENCODING = "big5hkscs"
# the note of an entry that the list shows for another character, before the character of the search
VARIANT = "轉自「"
# the seconds between two fetches
PAUSE = 1.0
# the digits of the CreateJS path code, by value
DIGITS = {c: i for i, c in enumerate("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/")}
# the numbers that each command of the path code takes: move, line, quad, cubic, close
COUNTS = (2, 2, 4, 6, 0)
# the lines of each quad or cubic of a path
STEPS = 8
# the pixels of the raster of a stroke to each unit of the stage
SCALE = 0.5
# the least frames from the start of a stroke to the start of the next stroke. The step is 23 or 24 frames, and a
# layer that continues a stroke starts at most 12 frames after it.
GAP = 20


def page_of(pages, code):
    # The path of the script of the code, or None where the folder has no script for it
    page = os.path.join(pages, code + ".js")
    return page if os.path.exists(page) and os.path.getsize(page) > 0 else None


def fetch(codes, pages):
    # Get the script of each code that the folder does not hold, and give the count of scripts. A code with no entry
    # in the list gets an empty file of the suffix `none`, so that the next fetch does not ask again. A code that the
    # list sends to the entry of another character gets an empty file of the suffix `variant`. Its script draws that
    # other character.
    os.makedirs(pages, exist_ok=True)
    for code in codes:
        if page_of(pages, code) or any(os.path.exists(os.path.join(pages, code + suffix))
                                       for suffix in (".none", ".variant")):
            continue
        query = urllib.parse.urlencode({"searchMethod": "direct", "searchCriteria": chr(int(code, 16)),
                                        "jpC": "lshk", "sortBy": "stroke"}).encode("ascii")
        try:
            with urllib.request.urlopen(urllib.request.Request(SEARCH, data=query), timeout=60) as reply:
                text = reply.read().decode("utf-8", "replace")
            time.sleep(PAUSE)
            found = re.search(r"stkdemo_js/(\d{4}-\d{4})/(\d{4})\.html", text)
            if not found:
                open(os.path.join(pages, code + ".none"), "wb").close()
                continue
            if VARIANT + chr(int(code, 16)) + "」" in re.sub(r"<[^>]+>", "", text[found.start():]):
                open(os.path.join(pages, code + ".variant"), "wb").close()
                continue
            with urllib.request.urlopen(SCRIPT % found.groups(), timeout=60) as reply:
                open(os.path.join(pages, code + ".js"), "wb").write(reply.read())
        except OSError as failure:
            print(code, failure)
        time.sleep(PAUSE)
    return sum(1 for code in codes if page_of(pages, code))


def decoded(text):
    # The subpaths of a path code, each a list of points with its curves cut into STEPS lines
    paths, current = [], []
    at, x, y = 0, 0.0, 0.0
    while at < len(text):
        head = DIGITS[text[at]]
        kind = head >> 3
        if kind > 4 or head & 3:
            raise ValueError("the path code has a bad command at %d" % at)
        width = ((head >> 2) & 1) + 2
        if kind == 0:
            x = y = 0.0
        at += 1
        values = []
        for index in range(COUNTS[kind]):
            number = DIGITS[text[at]]
            sign = -1.0 if number >> 5 else 1.0
            number = ((number & 31) << 6) | DIGITS[text[at + 1]]
            if width == 3:
                number = (number << 6) | DIGITS[text[at + 2]]
            if index % 2:
                y += sign * number / 10.0
                values.append(y)
            else:
                x += sign * number / 10.0
                values.append(x)
            at += width
        points = list(zip(values[0::2], values[1::2]))
        if kind == 0:
            if len(current) > 2:
                paths.append(current)
            current = points
        elif kind == 4:
            if len(current) > 2:
                paths.append(current)
            current = []
        elif kind == 1:
            current.append(points[0])
        else:
            controls = [current[-1]] + points
            for step in range(1, STEPS + 1):
                t = step / STEPS
                level = controls
                while len(level) > 1:
                    level = [((1 - t) * a[0] + t * b[0], (1 - t) * a[1] + t * b[1]) for a, b in zip(level, level[1:])]
                current.append(level[0])
    if len(current) > 2:
        paths.append(current)
    return paths


def matrix_of(values):
    # The affine map of a CreateJS transform: x, y, scale x, scale y, turn, skew x, skew y, register x, register y
    x, y, scale_x, scale_y, turn, skew_x, skew_y, reg_x, reg_y = (list(values) + [0, 0, 1, 1, 0, 0, 0, 0, 0][
        len(values):])[:9]
    cos, sin = (math.cos(math.radians(turn)), math.sin(math.radians(turn))) if turn % 360 else (1.0, 0.0)
    scaled = np.array([[cos * scale_x, -sin * scale_y], [sin * scale_x, cos * scale_y]])
    if skew_x or skew_y:
        skew = np.array([[math.cos(math.radians(skew_y)), -math.sin(math.radians(skew_x))],
                         [math.sin(math.radians(skew_y)), math.cos(math.radians(skew_x))]])
        scaled = skew @ scaled
    shift = np.array([x, y]) - scaled @ np.array([reg_x, reg_y])
    return scaled, shift


def stage_of(text):
    # The block of the stage content of a script. A symbol of the library can hold a copy of the strokes with the
    # same names of shapes. The reader takes the stage alone.
    start = text.find("// stage content:")
    if start < 0:
        return text
    stop = text.find("}).prototype", start)
    return text[start:stop if stop > 0 else len(text)]


def layers_of(text):
    # The strokes of a script in their order. Each stroke is the subpaths of its first state and of its last state.
    text = stage_of(text)
    shapes = {}
    for found in re.finditer(r"this\.(shape(?:_\d+)?)\.graphics\..*?\.p\(\"([^\"]*)\"\)", text):
        shapes[found.group(1)] = {"code": found.group(2), "map": matrix_of([])}
    for found in re.finditer(r"this\.(shape(?:_\d+)?)\.setTransform\(([^)]*)\)", text):
        if found.group(1) in shapes:
            shapes[found.group(1)]["map"] = matrix_of([float(v) for v in found.group(2).split(",")])

    def placed(names):
        out = []
        for name in names:
            scaled, shift = shapes[name]["map"]
            out += [np.asarray(path) @ scaled.T + shift for path in decoded(shapes[name]["code"])]
        return out

    strokes = []
    for chain in re.findall(r"cjs\.Tween\.get\(\{\}\)(.*?);\n", text):
        # A layer of a stroke starts with no shape. A layer with a shape at its start is the gray character.
        if not chain.startswith(".to({state:[]})"):
            continue
        at, states, start = 0, [], None
        for state, wait in re.findall(r"\.to\(\{state:\[(.*?)\]\}(?:,(\d+))?\)", chain):
            at += int(wait or 0)
            members = [name for name in re.findall(r"t:this\.(shape(?:_\d+)?)", state) if name in shapes]
            if members:
                start = at if start is None else start
                states.append(members)
        if states:
            strokes.append((start, states[0], states[-1]))
    strokes.sort(key=lambda stroke: stroke[0])
    # A layer that starts less than GAP frames after the start of the stroke before it is a part of that stroke
    groups = []
    for start, first, last in strokes:
        if groups and start - groups[-1][0] < GAP:
            groups[-1][2].extend(last)
        else:
            groups.append((start, list(first), list(last)))
    return [(placed(first), placed(last)) for _, first, last in groups]


def raster(paths, low, size):
    # The cells inside the paths, at SCALE pixels to the unit from the corner `low`
    image = Image.new("L", (int(size[0]), int(size[1])), 0)
    draw = ImageDraw.Draw(image)
    for path in paths:
        draw.polygon([tuple(point) for point in (path - low) * SCALE], fill=255)
    return np.asarray(image) >= 128


def middle_of(first, last):
    # The line down the middle of the last shape, in the frame of the stage. It starts at the end of the middle that
    # lies in the first shape and far from the ink that the later shapes add. Where no later shape adds ink, or where
    # the first shape is not on the stroke, it starts at the top end.
    every = np.vstack(last)
    low = every.min(axis=0) - 4.0
    size = np.ceil((every.max(axis=0) - low + 4.0) * SCALE).astype(int) + 1
    whole = raster(last, low, size)
    # A shape can hold specks apart from the stroke. The stroke is the largest part of the raster.
    parts, count = ndimage.label(whole)
    if count > 1:
        whole = parts == np.bincount(parts.ravel())[1:].argmax() + 1
    head = raster(first, low, size) & whole
    added = whole & ~head
    cells = np.argwhere(skeletonize(whole))[:, ::-1]
    if len(cells) < 2:
        return np.array([np.vstack(first).mean(axis=0), every.mean(axis=0)])
    index = {tuple(cell): number for number, cell in enumerate(cells)}
    rows, cols, ways = [], [], []
    for number, (cx, cy) in enumerate(cells):
        for dx, dy in ((1, 0), (0, 1), (1, 1), (1, -1)):
            other = index.get((cx + dx, cy + dy))
            if other is not None:
                rows.append(number)
                cols.append(other)
                ways.append(math.hypot(dx, dy))
    graph = coo_matrix((ways, (rows, cols)), shape=(len(cells), len(cells))).tocsr()
    points = cells / SCALE + low
    degree = np.bincount(rows + cols, minlength=len(cells))
    ends = np.flatnonzero(degree <= 1)
    ends = ends if len(ends) else np.arange(len(cells))
    if added.any() and head.any():
        to_head = ndimage.distance_transform_edt(~head)[cells[ends, 1], cells[ends, 0]]
        to_added = ndimage.distance_transform_edt(~added)[cells[ends, 1], cells[ends, 0]]
        start = int(ends[(to_head - to_added).argmin()])
    else:
        start = int(ends[np.lexsort((points[ends, 0], points[ends, 1]))[0]])
    way, before = dijkstra(graph, directed=False, indices=start, return_predecessors=True)
    stop = int(np.where(np.isfinite(way), way, -1.0).argmax())
    path = [stop]
    while path[-1] != start and before[path[-1]] >= 0:
        path.append(int(before[path[-1]]))
    return points[path[::-1]] if len(path) > 1 else np.array([points[start], points[start]])


def tracks_of(page):
    # The track of each stroke of the script in its order, or None where the script has no strokes. The number layer
    # of a script can stop short of the last stroke. The count of strokes comes from the stroke layers alone.
    strokes = layers_of(open(page, encoding="utf-8", errors="replace").read())
    return [middle_of(first, last) for first, last in strokes] or None
