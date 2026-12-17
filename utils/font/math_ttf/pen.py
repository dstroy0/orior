# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
"""pen.py: the strokes of a glyph made into closed contours. A stroke is a path of lines and cubic curves in font
units with y up. A nib moves along it. The nib is broad: its width across the path is `thick` where the path goes
straight up or down, and `thin` where it goes straight across, with the share between them by the sine of the path's
angle. An even nib has `thick` equal to `thin`. Each end of a stroke is round or flat. A glyph's style moves the
points of its paths before the nib draws them: a lean for italic, and a scale."""

import math

# the font units between two points along a path, which sets how smooth a contour is
STEP = 8.0


class Nib:
    """A nib: its width along a path that goes up, its width along a path that goes across, and its ends."""

    def __init__(self, thick, thin, ends="round"):
        self.thick = float(thick)
        self.thin = float(thin)
        self.ends = ends

    def scaled(self, factor_thick, factor_thin=None):
        return Nib(self.thick * factor_thick, self.thin * (factor_thin if factor_thin is not None else factor_thick), self.ends)

    def even(self):
        return Nib(self.thick, self.thick, self.ends)

    def flat(self):
        return Nib(self.thick, self.thin, "flat")

    def half(self, way_x, way_y):
        """The half width of the nib across a path that goes the way (way_x, way_y), a unit vector."""
        return 0.5 * (self.thin + (self.thick - self.thin) * abs(way_y))


def _cubic(p0, p1, p2, p3, t):
    u = 1.0 - t
    return (
        u * u * u * p0[0] + 3 * u * u * t * p1[0] + 3 * u * t * t * p2[0] + t * t * t * p3[0],
        u * u * u * p0[1] + 3 * u * u * t * p1[1] + 3 * u * t * t * p2[1] + t * t * t * p3[1],
    )


def sampled(segments):
    """The points along a path of `segments`, each a line of two points or a cubic of four, one after the other."""
    points = []
    for segment in segments:
        if len(segment) == 2:
            (x0, y0), (x1, y1) = segment
            length = math.hypot(x1 - x0, y1 - y0)
            count = max(1, int(math.ceil(length / STEP)))
            steps = [(x0 + (x1 - x0) * at / count, y0 + (y1 - y0) * at / count) for at in range(count + 1)]
        else:
            rough = sum(math.hypot(segment[at + 1][0] - segment[at][0], segment[at + 1][1] - segment[at][1]) for at in range(3))
            count = max(2, int(math.ceil(rough / STEP)))
            steps = [_cubic(segment[0], segment[1], segment[2], segment[3], at / count) for at in range(count + 1)]
        if points and math.hypot(points[-1][0] - steps[0][0], points[-1][1] - steps[0][1]) < 1e-6:
            steps = steps[1:]
        points.extend(steps)
    return points


def _area(contour):
    return 0.5 * sum(contour[at][0] * contour[(at + 1) % len(contour)][1] - contour[(at + 1) % len(contour)][0] * contour[at][1] for at in range(len(contour)))


def stroked(points, nib, closed=False):
    """The closed contour of a nib along `points`, clockwise, every point on the outline. A closed path gives two
    contours, the outer one clockwise and the inner one against it."""
    if len(points) < 2:
        x, y = points[0]
        radius = 0.5 * nib.thick
        return [[(x + radius * math.cos(-2 * math.pi * at / 24), y + radius * math.sin(-2 * math.pi * at / 24)) for at in range(24)]]
    if closed and math.hypot(points[0][0] - points[-1][0], points[0][1] - points[-1][1]) < 1e-6:
        points = points[:-1]
    left = []
    right = []
    count = len(points)
    for at in range(count):
        if closed:
            before = points[(at - 1) % count]
            after = points[(at + 1) % count]
        else:
            before = points[max(at - 1, 0)]
            after = points[min(at + 1, count - 1)]
        way_x = after[0] - before[0]
        way_y = after[1] - before[1]
        length = math.hypot(way_x, way_y) or 1.0
        way_x /= length
        way_y /= length
        half = nib.half(way_x, way_y)
        left.append((points[at][0] - way_y * half, points[at][1] + way_x * half))
        right.append((points[at][0] + way_y * half, points[at][1] - way_x * half))
    if closed:
        outer, inner = (left, right) if abs(_area(left)) > abs(_area(right)) else (right, left)
        if _area(outer) > 0:
            outer = outer[::-1]
        if _area(inner) < 0:
            inner = inner[::-1]
        return [outer, inner]
    contour = list(left)
    contour.extend(_end(points[-1], points[-2], nib))
    contour.extend(reversed(right))
    contour.extend(_end(points[0], points[1], nib))
    if _area(contour) > 0:
        contour = contour[::-1]
    return [contour]


def _end(point, before, nib):
    """The points of a round end at `point`, from the left side to the right side, for a path that came from
    `before`. A flat end has no points between the two sides."""
    if nib.ends == "flat":
        return []
    way_x = point[0] - before[0]
    way_y = point[1] - before[1]
    length = math.hypot(way_x, way_y) or 1.0
    way_x /= length
    way_y /= length
    half = nib.half(way_x, way_y)
    start = math.atan2(way_x, -way_y)
    return [(point[0] + half * math.cos(start - math.pi * at / 12), point[1] + half * math.sin(start - math.pi * at / 12)) for at in range(1, 12)]


class Style:
    """A style: the lean of italic as the share of x per unit of y, a scale across and a move right, and the nib's
    factors. Then a scale up about the height `center`. A scale changes where the points go and not the nib, so a
    larger glyph keeps the weight of its strokes."""

    def __init__(self, lean=0.0, thick=1.0, thin=1.0, even=False, scale=1.0, shift=0.0, rise=1.0, center=0.0):
        self.lean = lean
        self.thick = thick
        self.thin = thin
        self.even = even
        self.scale = scale
        self.shift = shift
        self.rise = rise
        self.center = center

    def moved(self, points):
        return [(self.scale * x + self.shift + self.lean * y, self.center + self.rise * (y - self.center)) for x, y in points]

    def nib(self, nib):
        made = nib.scaled(self.thick, self.thin)
        return made.even() if self.even else made


class Drawing:
    """The strokes of one glyph as it draws in a style, each made into contours at once."""

    def __init__(self, style):
        self.style = style
        self.contours = []

    def path(self, segments, nib, closed=False):
        points = self.style.moved(sampled(segments))
        for contour in stroked(points, self.style.nib(nib), closed):
            self.contours.append([(x, y, True) for x, y in contour])

    def line(self, x0, y0, x1, y1, nib):
        self.path([((x0, y0), (x1, y1))], nib)

    def curve(self, x0, y0, x1, y1, x2, y2, x3, y3, nib):
        self.path([((x0, y0), (x1, y1), (x2, y2), (x3, y3))], nib)

    def dot(self, x, y, radius):
        x, y = self.style.moved([(x, y)])[0]
        self.contours.append([(x + radius * math.cos(-2 * math.pi * at / 24), y + radius * math.sin(-2 * math.pi * at / 24), True) for at in range(24)])

    def ellipse(self, cx, cy, rx, ry, nib):
        """A closed ellipse path around (cx, cy), four cubics from its right point."""
        k = 0.5523
        self.path(
            [
                ((cx + rx, cy), (cx + rx, cy + k * ry), (cx + k * rx, cy + ry), (cx, cy + ry)),
                ((cx, cy + ry), (cx - k * rx, cy + ry), (cx - rx, cy + k * ry), (cx - rx, cy)),
                ((cx - rx, cy), (cx - rx, cy - k * ry), (cx - k * rx, cy - ry), (cx, cy - ry)),
                ((cx, cy - ry), (cx + k * rx, cy - ry), (cx + rx, cy - k * ry), (cx + rx, cy)),
            ],
            nib,
            closed=True,
        )
