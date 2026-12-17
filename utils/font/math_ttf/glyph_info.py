# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
"""glyph_info.py: the measures of a glyph that the MATH table's MathGlyphInfo holds, each from the glyph's ink. They
are its italic correction, the place across where an accent over it centers, and the kerns at its four corners.
Each is in font units."""

# the clearance that a script keeps from the ink of the glyph beside it
CLEAR = 28


def _points(glyph):
    return [(x, y) for contour in glyph.contours for x, y, _ in contour]


def italic(glyph, slanted):
    """The italic correction of a glyph: how far its ink goes past its advance, and the clearance. A glyph that does
    not lean has none."""
    points = _points(glyph)
    if not slanted or not points:
        return 0
    right = max(x for x, _ in points)
    return right - glyph.advance + CLEAR if right > glyph.advance else 0


def accent(glyph):
    """The place across where an accent over the glyph centers: the middle of its ink. The ink of a glyph that leans
    has its middle taken upright, then moved along the lean to the glyph's top. A glyph with no ink takes the middle of
    its advance."""
    points = _points(glyph)
    if not points:
        return glyph.advance // 2
    lean = glyph.lean
    upright = [x - lean * y for x, y in points]
    top = max(y for _, y in points)
    return int(round(0.5 * (min(upright) + max(upright)) + lean * top))


def kerns(glyph, ic):
    """The kerns at the corners of a glyph that leans: top right, top left, bottom right and bottom left, as the MATH
    table orders them. Each corner holds two heights, a third and two thirds of the way up its ink, and a kern for
    each of the three bands that they part. A script beside a corner moves by the kern of the band of its own edge:
    in toward the ink where the ink leaves room, with the clearance kept."""
    points = _points(glyph)
    foot = min(y for _, y in points)
    top = max(y for _, y in points)
    heights = [int(round(foot + (top - foot) / 3.0)), int(round(foot + 2.0 * (top - foot) / 3.0))]
    bands = [(None, heights[0]), (heights[0], heights[1]), (heights[1], None)]
    edge = glyph.advance + ic

    def above(low):
        return [p for p in points if low is None or p[1] >= low]

    def below(high):
        return [p for p in points if high is None or p[1] <= high]

    top_right = [min(0, max(x for x, _ in above(low)) + CLEAR - edge) for low, _ in bands]
    top_left = [min(0, CLEAR - min(x for x, _ in above(low))) for low, _ in bands]
    bottom_right = [min(0, max(x for x, _ in below(high)) + CLEAR - glyph.advance) for _, high in bands]
    bottom_left = [min(0, CLEAR - min(x for x, _ in below(high))) for _, high in bands]
    return [(heights, top_right), (heights, top_left), (heights, bottom_right), (heights, bottom_left)]
