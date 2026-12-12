# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#
# The stroke order pages of the Ministry of Education of Taiwan. Each page of a character holds the strokes of the
# character in their order, as XML in a string of its script. The track of a stroke is the line of points that the
# brush follows, in the frame of the page with y down. The codes are the ideographs of the base that Big5 encodes.
# Big5 holds each character of the site.
import json
import os
import re
import time
import urllib.parse
import urllib.request
import xml.etree.ElementTree as ElementTree

import numpy as np

PAGE = "https://stroke-order.learningweb.moe.edu.tw/searchW.jsp?WORD="
# the seconds between two fetches of a page
PAUSE = 1.0


def codes(font, out):
    # Write to `out` the hex code of each ideograph of the base that Big5 encodes, one to a line, and give the count
    found = []
    for raw in open(font, encoding="utf-8"):
        words = raw.split()
        if not words or words[0] != "glyph" or len(words) < 3 or not words[2].startswith("U+"):
            continue
        code = int(words[2][2:], 16)
        if not (0x3400 <= code <= 0x9FFF or 0x20000 <= code <= 0x3FFFF):
            continue
        try:
            chr(code).encode("cp950")
        except UnicodeEncodeError:
            continue
        found.append("%04X" % code)
    open(out, "w", encoding="ascii", newline="\n").write("\n".join(found) + "\n")
    return len(found)


def codes_of(path):
    # The hex codes of a file of codes, the first word of each line
    return [raw.split()[0] for raw in open(path, encoding="ascii") if raw.strip()]


def page_of(pages, code):
    # The path of the page of the code, or None where the folder has no page for it
    page = os.path.join(pages, code + ".html")
    return page if os.path.exists(page) and os.path.getsize(page) > 0 else None


def fetch(codes_path, pages):
    # Get the page of each code that the folder does not hold, one each PAUSE seconds, and give the count of pages
    os.makedirs(pages, exist_ok=True)
    for code in codes_of(codes_path):
        if page_of(pages, code):
            continue
        word = urllib.parse.quote(chr(int(code, 16)).encode("utf-8"))
        try:
            with urllib.request.urlopen(PAGE + word, timeout=60) as reply:
                open(os.path.join(pages, code + ".html"), "wb").write(reply.read())
        except OSError as failure:
            print(code, failure)
        time.sleep(PAUSE)
    return sum(1 for code in codes_of(codes_path) if page_of(pages, code))


def xml_of(page):
    # The stroke XML of a page, or None where the page has none
    text = open(page, encoding="utf-8", errors="replace").read()
    found = re.search(r'xml\[\d+\]=("(?:[^"\\]|\\.)*")', text)
    return json.loads(found.group(1)) if found else None


def tracks_of(page):
    # The track of each stroke of the page in its order, or None where the page has no strokes. A track of one point
    # takes the point twice.
    text = xml_of(page)
    if text is None:
        return None
    root = ElementTree.fromstring(text.encode("utf-8"))
    tracks = []
    for stroke in root.iter("Stroke"):
        points = [(float(move.get("x")), float(move.get("y"))) for move in stroke.find("Track").iter("MoveTo")]
        if len(points) == 1:
            points.append(points[0])
        tracks.append(np.array(points))
    return tracks or None
