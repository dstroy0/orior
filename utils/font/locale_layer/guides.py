# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#
# The guides of the forms are a file of tracks for the tracks step of pen_trace. Each stroke of the region has one
# guide, in the frame of the base glyph. A stroke on good base pieces near its track takes the points of the pieces,
# turned where the stroke runs against its track. Each other stroke takes the track of the site on the base.
import numpy as np

import codes
import match

# the most mean way in units from the base pieces of a stroke to its track for the pieces to guide it
CLOSE = 60.0


def guides(font, site, codes_path, pages, out):
    # Write the guides of each code with a page to `out`, and give the count of glyphs
    base = match.base_of(font)
    lines, count = [], 0
    for code in codes.codes_of(codes_path):
        found = match.detail(base, site, pages, code)
        if found is None:
            continue
        bad = set(found["empty"]) | set(found["far"]) | set(found["apart"])
        lines.append("glyph uni%s U+%s" % (code, code))
        for number, group in enumerate(found["local"], 1):
            guide = None
            if group and number not in bad:
                points = np.vstack([match.curve(found["pieces"][i - 1]["kind"], found["pieces"][i - 1]["coords"])
                                    for i in group])
                if match.near_mean(match.resample(points, match.DENSE), found["tracks"][number - 1]) <= CLOSE:
                    guide = points[::-1] if number in found["turned"] else points
            if guide is None:
                guide = found["tracks"][number - 1]
            lines.append("track " + " ".join("%.1f" % value for value in np.asarray(guide).ravel()))
        lines.append("end")
        count += 1
    open(out, "w", encoding="utf-8", newline="\n").write("\n".join(lines) + "\n")
    return count
