# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#
# The capture of glyphs from a page. A spec names the sources and the areas, one statement to a line. The three
# statements are `source <id> <path> [page <n>] [dpi <d>]`, `area <glyph> <source id> <x> <y> <dx> <dy>` and
# `grid <source id> <x> <y> <dx> <dy> <across> <down> <step x> <step y> <glyph> ...`. A line that begins with `#`
# is a note.
#
# A path is relative to the spec. A source that is a PDF renders one page at its dpi. Its x, y, dx and dy are
# points from the top left of the page. A source that is an image takes its x, y, dx and dy in pixels.
#
# An area is the em box of one glyph: x and y are its top left corner, dx its width and dy its height. The em box
# holds 1000 units across dx and 1000 units down dy. A grid holds `across` areas in a row and `down` rows. The next
# area of a row is `step x` to the right, and the next row is `step y` down. The glyphs of a grid fill the areas
# row by row, and a glyph `-` leaves its area out.
#
# Each area goes to <out>/<glyph>.png at the pixels of its source. The crop starts at a whole pixel, and the em box
# starts at a part of a pixel after it. For each glyph, the file frames.json in <out> holds the pixels of one unit
# across and down. It also holds the part of a pixel at the start of the em box across and down.
import json
import os
import subprocess
from multiprocessing import Pool
from math import ceil, floor

import numpy as np
from PIL import Image, ImageDraw

Image.MAX_IMAGE_PIXELS = None
DPI = 2400


def spec_of(path):
    # The sources and the areas of a spec. An area holds its glyph, its source, and x, y, dx and dy.
    folder = os.path.dirname(os.path.abspath(path))
    sources, areas = {}, []
    for number, raw in enumerate(open(path, encoding="utf-8"), 1):
        words = raw.split()
        if not words or words[0].startswith("#"):
            continue
        if words[0] == "source":
            source = {"path": os.path.join(folder, words[2]), "page": 1, "dpi": DPI}
            for at in range(3, len(words) - 1, 2):
                source[words[at]] = int(words[at + 1])
            source["pdf"] = source["path"].lower().endswith(".pdf")
            sources[words[1]] = source
        elif words[0] == "area":
            areas.append({"glyph": words[1], "source": words[2], "box": [float(v) for v in words[3:7]]})
        elif words[0] == "grid":
            x, y, dx, dy = (float(v) for v in words[2:6])
            across, down = int(words[6]), int(words[7])
            step_x, step_y = float(words[8]), float(words[9])
            glyphs = words[10:]
            if len(glyphs) > across * down:
                raise SystemExit("%s:%d: %d glyphs for %d areas" % (path, number, len(glyphs), across * down))
            for at, glyph in enumerate(glyphs):
                if glyph != "-":
                    box = [x + (at % across) * step_x, y + (at // across) * step_y, dx, dy]
                    areas.append({"glyph": glyph, "source": words[1], "box": box})
        else:
            raise SystemExit("%s:%d: no statement %s" % (path, number, words[0]))
    for area in areas:
        if area["source"] not in sources:
            raise SystemExit("%s: the area %s names no source %s" % (path, area["glyph"], area["source"]))
    return sources, areas


def cut(job):
    # One area: its crop at whole pixels and its frame
    area, source, folder = job
    scale = source["dpi"] / 72.0 if source["pdf"] else 1.0
    x, y, dx, dy = area["box"]
    left, top = x * scale, y * scale
    first, upper = floor(left), floor(top)
    width = ceil(left + dx * scale) - first
    height = ceil(top + dy * scale) - upper
    stem = os.path.join(folder, area["glyph"])
    if source["pdf"]:
        subprocess.run(["pdftoppm", "-r", str(source["dpi"]), "-f", str(source["page"]), "-l", str(source["page"]),
                        "-x", str(first), "-y", str(upper), "-W", str(width), "-H", str(height), "-gray", "-png",
                        "-singlefile", source["path"], stem], check=True)
    else:
        # the parts of the area outside the image stay white
        whole = Image.open(source["path"]).convert("L")
        crop = Image.new("L", (width, height), 255)
        crop.paste(whole.crop((max(0, first), max(0, upper), min(whole.width, first + width),
                               min(whole.height, upper + height))), (max(0, -first), max(0, -upper)))
        crop.save(stem + ".png")
    frame = {"ux": dx * scale / 1000.0, "uy": dy * scale / 1000.0, "fx": left - first, "fy": top - upper}
    return area["glyph"], frame


def grid_of(folder, glyph, frame):
    # A copy of the crop with a line each 100 units, red at 0, 500 and 1000, at a side of 800 pixels
    image = Image.open(os.path.join(folder, glyph + ".png")).convert("RGB")
    pen = ImageDraw.Draw(image)
    for at in range(0, 1001, 100):
        colour = (255, 0, 0) if at % 500 == 0 else (120, 160, 255)
        across = at * frame["ux"] + frame["fx"]
        down = at * frame["uy"] + frame["fy"]
        pen.line([(across, 0), (across, image.height)], fill=colour, width=1)
        pen.line([(0, down), (image.width, down)], fill=colour, width=1)
    side = 800.0 / max(image.size)
    image.resize((int(image.width * side), int(image.height * side)), Image.LANCZOS).save(
        os.path.join(folder, glyph + "_grid.png"))


def capture(spec, folder, procs, grids):
    sources, areas = spec_of(spec)
    os.makedirs(folder, exist_ok=True)
    path = os.path.join(folder, "frames.json")
    frames = json.load(open(path, encoding="utf-8")) if os.path.exists(path) else {}
    with Pool(max(1, min(procs, len(areas)))) as pool:
        for glyph, frame in pool.imap_unordered(cut, [(a, sources[a["source"]], folder) for a in areas]):
            frames[glyph] = frame
    json.dump(frames, open(path, "w", encoding="utf-8"), indent=1, sort_keys=True)
    if grids:
        for area in areas:
            grid_of(folder, area["glyph"], frames[area["glyph"]])
    return [a["glyph"] for a in areas]


FRAMES = {}


def frame_of(folder, glyph):
    # The frame of a glyph's crop, from frames.json of its folder, read once in each process
    if folder not in FRAMES:
        FRAMES[folder] = json.load(open(os.path.join(folder, "frames.json"), encoding="utf-8"))
    return FRAMES[folder].get(glyph)


def dark_of(folder, glyph):
    # The ink of a glyph's crop: 1 where it is black and 0 where it is white
    grey = np.asarray(Image.open(os.path.join(folder, glyph + ".png")).convert("L"), dtype=float)
    return 1.0 - grey / 255.0


def has_crop(folder, glyph):
    return frame_of(folder, glyph) is not None and os.path.exists(os.path.join(folder, glyph + ".png"))
