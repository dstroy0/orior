# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
"""symbols.py: the math symbols, each drawn on a drawing in font units with y up and the baseline at 0. A symbol sits
on the math axis, 250 up, where it has one. Its strokes take an even nib as thick as a fraction's rule. The advances
are those of Computer Modern at an em of 1000. SYMBOLS maps each character to its advance and its draw."""

import math

from pen import Nib

AXIS = 250
RULE = Nib(40, 40)
# the nib of a parenthesis: thick where it goes up, thin where it turns across
PAREN = Nib(56, 20)
# the size of a script and of a script of a script, in percent of the text's. They are the face's values of the MATH
# constants ScriptPercentScaleDown and ScriptScriptPercentScaleDown
SCRIPT_PERCENT = 80
SCRIPTSCRIPT_PERCENT = 60
# the reach of a relation and a binary operator to each side of its middle, and the middle of a symbol of 778
REACH = 333
MID = 389
# the top and the bottom of a delimiter of the text size
TOP = 750
BOTTOM = -250


def _barbs(d, x, y, way, size=150, nib=RULE):
    """The two curved barbs of an arrow's head at (x, y) for a shaft that goes `way` in radians."""
    back_x = -math.cos(way)
    back_y = -math.sin(way)
    for side in (1, -1):
        across_x = -back_y * side
        across_y = back_x * side
        end_x = x + back_x * size + across_x * 0.6 * size
        end_y = y + back_y * size + across_y * 0.6 * size
        d.curve(x, y, x + back_x * 0.4 * size, y + back_y * 0.4 * size, end_x - across_x * 0.3 * size,
                end_y - across_y * 0.3 * size, end_x, end_y, nib)


def _arrow(d, x0, y0, x1, y1, heads=(False, True)):
    d.line(x0, y0, x1, y1, RULE)
    way = math.atan2(y1 - y0, x1 - x0)
    if heads[1]:
        _barbs(d, x1, y1, way)
    if heads[0]:
        _barbs(d, x0, y0, way + math.pi)


def _double_arrow(d, x0, x1, y, heads=(False, True)):
    gap = 75
    left = x0 + (90 if heads[0] else 0)
    right = x1 - (90 if heads[1] else 0)
    d.line(left, y + gap, right, y + gap, RULE)
    d.line(left, y - gap, right, y - gap, RULE)
    for end, at, sign in ((heads[1], x1, 1), (heads[0], x0, -1)):
        if end:
            d.curve(at, y, at - sign * 90, y + 40, at - sign * 150, y + 110, at - sign * 200, y + 170, RULE)
            d.curve(at, y, at - sign * 90, y - 40, at - sign * 150, y - 110, at - sign * 200, y - 170, RULE)


def _vertical_arrow(d, x, y0, y1, heads=(False, True)):
    d.line(x, y0, x, y1, RULE)
    if heads[1]:
        _barbs(d, x, y1, math.atan2(y1 - y0, 0.0))
    if heads[0]:
        _barbs(d, x, y0, math.atan2(y0 - y1, 0.0))


def _double_vertical(d, x, y0, y1, heads=(False, True)):
    gap = 75
    way = 1 if y1 > y0 else -1
    d.line(x - gap, y0 + way * (90 if heads[0] else 0), x - gap, y1 - way * (90 if heads[1] else 0), RULE)
    d.line(x + gap, y0 + way * (90 if heads[0] else 0), x + gap, y1 - way * (90 if heads[1] else 0), RULE)
    for end, at, sign in ((heads[1], y1, way), (heads[0], y0, -way)):
        if end:
            d.curve(x, at, x + 40, at - sign * 90, x + 110, at - sign * 150, x + 170, at - sign * 200, RULE)
            d.curve(x, at, x - 40, at - sign * 90, x - 110, at - sign * 150, x - 170, at - sign * 200, RULE)


def _harpoon(d, x0, x1, y, up, head_right):
    d.line(x0, y, x1, y, RULE)
    tip = x1 if head_right else x0
    sign = 1 if head_right else -1
    lift = 1 if up else -1
    d.curve(tip, y, tip - sign * 60, y + lift * 30, tip - sign * 110, y + lift * 80, tip - sign * 150, y + lift * 130, RULE)


def _circle(d, cx, cy, r, nib=RULE):
    d.ellipse(cx, cy, r, r, nib)


def _plus(d, cx=MID, cy=AXIS, r=REACH):
    d.line(cx - r, cy, cx + r, cy, RULE)
    d.line(cx, cy - r, cx, cy + r, RULE)


def _equals(d, y_gap=110):
    d.line(MID - REACH, AXIS + y_gap, MID + REACH, AXIS + y_gap, RULE)
    d.line(MID - REACH, AXIS - y_gap, MID + REACH, AXIS - y_gap, RULE)


def _tilde(d, cx, cy, half=REACH, height=60):
    d.curve(cx - half, cy - 0.3 * height, cx - 0.6 * half, cy + 1.6 * height, cx - 0.2 * half, cy + 0.6 * height, cx, cy, RULE)
    d.curve(cx, cy, cx + 0.2 * half, cy - 0.6 * height, cx + 0.6 * half, cy - 1.6 * height, cx + half, cy + 0.3 * height, RULE)


def _less(d, cx=MID, cy=AXIS, r=REACH, height=240):
    d.line(cx + r, cy + height, cx - r, cy, RULE)
    d.line(cx - r, cy, cx + r, cy - height, RULE)


def _subset(d, cx=MID, cy=AXIS, r=REACH, height=230, under=False, square=False, flip=False):
    sign = -1 if flip else 1
    tip = cx - sign * r
    tail = cx + sign * r
    if square:
        d.line(tail, cy + height, tip, cy + height, RULE)
        d.line(tip, cy + height, tip, cy - height, RULE)
        d.line(tip, cy - height, tail, cy - height, RULE)
    else:
        bend = tip + sign * height
        d.line(tail, cy + height, bend, cy + height, RULE)
        d.curve(bend, cy + height, tip + sign * 0.45 * height, cy + height, tip, cy + 0.55 * height, tip, cy, RULE)
        d.curve(tip, cy, tip, cy - 0.55 * height, tip + sign * 0.45 * height, cy - height, bend, cy - height, RULE)
        d.line(bend, cy - height, tail, cy - height, RULE)
    if under:
        d.line(tip, cy - height - 120, tail, cy - height - 120, RULE)


def _cap(d, cx=MID, bottom=0, top=500, r=280, down=False, square=False):
    """An arch from the bottom on each side over the top, upside down where `down` is 1."""
    y0, y1 = (top, bottom) if down else (bottom, top)
    if square:
        d.line(cx - r, y0, cx - r, y1, RULE)
        d.line(cx - r, y1, cx + r, y1, RULE)
        d.line(cx + r, y1, cx + r, y0, RULE)
        return
    turn = y1 - (r if not down else -r)
    d.line(cx - r, y0, cx - r, turn, RULE)
    d.curve(cx - r, turn, cx - r, y1 + (-0.1 * r if not down else 0.1 * r), cx - 0.55 * r, y1, cx, y1, RULE)
    d.curve(cx, y1, cx + 0.55 * r, y1, cx + r, y1 + (-0.1 * r if not down else 0.1 * r), cx + r, turn, RULE)
    d.line(cx + r, turn, cx + r, y0, RULE)


def _wedge(d, cx=MID, bottom=0, top=560, r=280, down=False):
    tip, foot = (bottom, top) if down else (top, bottom)
    d.line(cx - r, foot, cx, tip, RULE)
    d.line(cx, tip, cx + r, foot, RULE)


def _triangle(d, cx, cy, r, way):
    points = [(cx + r * math.cos(way + 2 * math.pi * at / 3), cy + r * math.sin(way + 2 * math.pi * at / 3)) for at in range(3)]
    for at in range(3):
        d.line(points[at][0], points[at][1], points[(at + 1) % 3][0], points[(at + 1) % 3][1], RULE)


def _diamond(d, cx, cy, r):
    d.line(cx - r, cy, cx, cy + r, RULE)
    d.line(cx, cy + r, cx + r, cy, RULE)
    d.line(cx + r, cy, cx, cy - r, RULE)
    d.line(cx, cy - r, cx - r, cy, RULE)


def _slash(d, cx=MID, cy=AXIS, r=330):
    d.line(cx + 0.45 * r, cy + r, cx - 0.45 * r, cy - r, RULE)


def _integral(d, cx=280, contour=False, top=800, bottom=-300, lean=70, ring=130):
    """An integral from `bottom` to `top`, its stem `lean` to each side of `cx`. Its hooks keep their size at each
    height, and a contour integral has a ring of radius `ring` on the axis."""
    d.curve(cx + lean + 100, top - 40, cx + lean + 70, top, cx + lean + 20, top - 10, cx + lean, top - 80, RULE)
    d.line(cx + lean, top - 80, cx - lean, bottom + 80, RULE)
    d.curve(cx - lean, bottom + 80, cx - lean - 20, bottom + 10, cx - lean - 70, bottom, cx - lean - 100, bottom + 40, RULE)
    d.dot(cx + lean + 95, top - 55, 35)
    d.dot(cx - lean - 95, bottom + 55, 35)
    if contour:
        _circle(d, cx, AXIS, ring)


# the place of the foot of a radical's V, the height of its descent, and the stroke of its descent
RADICAL_V = 380
RADICAL_DESCENT = 560
DESCENT = Nib(70, 70)


def radical(d, advance, top, bottom):
    """A radical from `bottom` to `top`: a tick, a descent to the V, and a rise to the right of `advance` at the top,
    where the rule over the radicand starts. The tick and the descent keep their size at each height."""
    d.line(80, bottom + RADICAL_DESCENT - 60, 170, bottom + RADICAL_DESCENT, RULE)
    d.line(170, bottom + RADICAL_DESCENT, RADICAL_V, bottom, DESCENT)
    d.line(RADICAL_V, bottom, advance, top, RULE)


def _big_sum(d):
    d.line(90, 750, 830, 750, RULE)
    d.line(830, 750, 860, 600, RULE)
    d.line(100, 750, 500, 250, RULE)
    d.line(500, 250, 90, -250, RULE)
    d.line(90, -250, 860, -250, RULE)
    d.line(860, -250, 890, -90, RULE)


def _big_product(d, down=False):
    stem_top, stem_bottom = 750, -250
    bar = stem_bottom if down else stem_top
    d.line(80, bar, 860, bar, RULE)
    d.line(200, stem_top, 200, stem_bottom, Nib(80, 80))
    d.line(740, stem_top, 740, stem_bottom, Nib(80, 80))
    foot = stem_top if down else stem_bottom
    d.line(130, foot, 270, foot, RULE)
    d.line(670, foot, 810, foot, RULE)


def _big_circle_op(d, inner):
    _circle(d, 556, AXIS, 480)
    inner(d)


def _dots(d, xs, ys, r=40):
    for x, y in zip(xs, ys):
        d.dot(x, y, r)


def _bracket(d, x_stem, x_end, left_side, top=TOP, bottom=BOTTOM):
    d.line(x_end, top, x_stem, top, RULE)
    d.line(x_stem, top, x_stem, bottom, RULE)
    d.line(x_stem, bottom, x_end, bottom, RULE)


def _ceil_floor(d, x_stem, x_end, at_top, top=TOP, bottom=BOTTOM):
    y = top if at_top else bottom
    d.line(x_stem, top, x_stem, bottom, RULE)
    d.line(x_stem, y, x_end, y, RULE)


def _brace(d, x_point, x_stem, sign, top=TOP, bottom=BOTTOM):
    """A brace from `bottom` to `top`, its point at the middle. Its curls keep their size at each height."""
    middle = 0.5 * (top + bottom)
    d.curve(x_stem + sign * 120, top, x_stem + sign * 20, top, x_stem, top - 50, x_stem, top - 150, RULE)
    d.line(x_stem, top - 150, x_stem, middle + 120, RULE)
    d.curve(x_stem, middle + 120, x_stem, middle + 30, x_point + sign * 40, middle, x_point, middle, RULE)
    d.curve(x_point, middle, x_point + sign * 40, middle, x_stem, middle - 30, x_stem, middle - 120, RULE)
    d.line(x_stem, middle - 120, x_stem, bottom + 150, RULE)
    d.curve(x_stem, bottom + 150, x_stem, bottom + 50, x_stem + sign * 20, bottom, x_stem + sign * 120, bottom, RULE)


def _paren(d, x_tip, x_mid, top=TOP, bottom=BOTTOM):
    reach = 0.25 * (top - bottom)
    d.curve(x_tip, top, x_mid, top - reach, x_mid, bottom + reach, x_tip, bottom, PAREN)


def _angle(d, x_tip, x_end, top=TOP, bottom=BOTTOM):
    middle = 0.5 * (top + bottom)
    d.line(x_end, top, x_tip, middle, RULE)
    d.line(x_tip, middle, x_end, bottom, RULE)


def _heart(d, cx, cy, r):
    d.curve(cx, cy - r, cx - 0.4 * r, cy - 0.2 * r, cx - r, cy + 0.2 * r, cx - r, cy + 0.6 * r, RULE)
    d.curve(cx - r, cy + 0.6 * r, cx - r, cy + r, cx - 0.2 * r, cy + 1.1 * r, cx, cy + 0.6 * r, RULE)
    d.curve(cx, cy + 0.6 * r, cx + 0.2 * r, cy + 1.1 * r, cx + r, cy + r, cx + r, cy + 0.6 * r, RULE)
    d.curve(cx + r, cy + 0.6 * r, cx + r, cy + 0.2 * r, cx + 0.4 * r, cy - 0.2 * r, cx, cy - r, RULE)


def _filled(d, points):
    d.contours.append([(x, y, True) for x, y in points])


def _spade(d, cx, cy, r):
    outline = []
    for at in range(41):
        t = 2 * math.pi * at / 40
        x = 16 * math.sin(t) ** 3
        y = 13 * math.cos(t) - 5 * math.cos(2 * t) - 2 * math.cos(3 * t) - math.cos(4 * t)
        outline.append((cx + r * x / 17, cy - r * y / 17))
    _filled(d, outline[::-1])
    d.line(cx, cy - 0.3 * r, cx, cy - 1.3 * r, Nib(60, 60))
    d.line(cx - 0.4 * r, cy - 1.3 * r, cx + 0.4 * r, cy - 1.3 * r, RULE)


def _club(d, cx, cy, r):
    for x, y in ((cx, cy + 0.6 * r), (cx - 0.55 * r, cy - 0.1 * r), (cx + 0.55 * r, cy - 0.1 * r)):
        d.dot(x, y, 0.42 * r)
    d.line(cx, cy, cx, cy - 1.1 * r, Nib(60, 60))
    d.line(cx - 0.4 * r, cy - 1.1 * r, cx + 0.4 * r, cy - 1.1 * r, RULE)


def _letter(d, kind):
    """The letterlike symbols: each a short set of strokes."""
    if kind == "hbar":
        d.line(120, 694, 120, 0, Nib(72, 72))
        d.curve(120, 300, 160, 400, 230, 441, 320, 441, RULE)
        d.curve(320, 441, 430, 441, 490, 370, 490, 280, RULE)
        d.line(490, 280, 470, 60, Nib(60, 60))
        d.curve(470, 60, 470, 0, 520, -10, 560, 30, RULE)
        d.line(30, 600, 260, 560, RULE)
    elif kind == "ell":
        d.curve(80, 60, 160, 160, 340, 450, 340, 600, RULE)
        d.curve(340, 600, 340, 670, 310, 705, 270, 705, RULE)
        d.curve(270, 705, 200, 705, 170, 600, 170, 450, RULE)
        d.line(170, 450, 170, 100, RULE)
        d.curve(170, 100, 170, 20, 220, -10, 280, -10, RULE)
        d.curve(280, -10, 330, -10, 360, 20, 380, 60, RULE)
    elif kind == "wp":
        d.curve(120, 380, 80, 260, 100, 80, 160, -100, RULE)
        d.curve(160, -100, 200, -200, 280, -200, 280, -120, RULE)
        d.curve(280, -120, 280, -40, 190, 0, 170, 100, RULE)
        d.curve(170, 100, 160, 300, 300, 440, 450, 440, RULE)
        d.curve(450, 440, 560, 440, 600, 360, 600, 260, RULE)
        d.curve(600, 260, 600, 120, 500, 0, 380, 0, RULE)
        d.curve(380, 0, 300, 0, 250, 50, 230, 120, RULE)
    elif kind == "Re":
        d.curve(80, 560, 120, 660, 200, 690, 300, 690, RULE)
        d.curve(300, 690, 440, 690, 520, 620, 520, 520, RULE)
        d.curve(520, 520, 520, 420, 440, 360, 340, 360, RULE)
        d.line(240, 690, 200, 100, Nib(60, 60))
        d.curve(200, 100, 190, 20, 140, -10, 80, 20, RULE)
        d.curve(340, 360, 480, 300, 500, 150, 540, 60, RULE)
        d.curve(540, 60, 570, 0, 640, 0, 680, 40, RULE)
    elif kind == "Im":
        d.curve(100, 600, 160, 680, 260, 700, 360, 660, RULE)
        d.curve(360, 660, 460, 620, 540, 640, 580, 690, RULE)
        d.curve(340, 660, 300, 450, 300, 250, 320, 100, RULE)
        d.curve(320, 100, 340, 0, 200, -30, 80, 40, RULE)
    elif kind == "aleph":
        d.line(120, 690, 520, 0, Nib(80, 80))
        d.curve(150, 0, 120, 120, 160, 260, 280, 330, RULE)
        d.curve(400, 380, 520, 440, 560, 560, 520, 690, RULE)
        d.line(80, 0, 220, 0, RULE)
    elif kind == "mho":
        d.line(60, 683, 220, 683, RULE)
        d.curve(220, 683, 120, 600, 70, 480, 70, 340, RULE)
        d.curve(70, 340, 70, 120, 200, -11, 361, -11, RULE)
        d.curve(361, -11, 522, -11, 652, 120, 652, 340, RULE)
        d.curve(652, 340, 652, 480, 602, 600, 502, 683, RULE)
        d.line(502, 683, 662, 683, RULE)
    elif kind == "N":
        d.line(110, 0, 110, 683, RULE)
        d.line(170, 0, 170, 683, RULE)
        d.line(110, 683, 640, 0, RULE)
        d.line(640, 0, 640, 683, RULE)
        d.line(580, 0, 580, 683, RULE)


def _section(d, pilcrow):
    if pilcrow:
        d.line(300, 683, 300, -194, Nib(56, 56))
        d.line(420, 683, 420, -194, Nib(56, 56))
        d.line(200, 683, 470, 683, RULE)
        d.curve(300, 683, 140, 683, 80, 600, 80, 520, RULE)
        d.curve(80, 520, 80, 440, 140, 360, 300, 360, RULE)
        return
    d.curve(380, 640, 340, 690, 280, 700, 230, 700, RULE)
    d.curve(230, 700, 140, 700, 100, 640, 100, 590, RULE)
    d.curve(100, 590, 100, 490, 380, 470, 380, 330, RULE)
    d.curve(380, 330, 380, 260, 320, 220, 260, 220, RULE)
    d.curve(150, 420, 100, 380, 90, 330, 90, 300, RULE)
    d.curve(90, 300, 90, 160, 370, 150, 370, 40, RULE)
    d.curve(370, 40, 370, -20, 330, -70, 240, -70, RULE)
    d.curve(240, -70, 180, -70, 130, -30, 110, 20, RULE)


def _note(d, kind):
    if kind == "flat":
        d.line(120, 750, 120, -10, RULE)
        d.curve(120, 200, 200, 300, 330, 320, 330, 220, RULE)
        d.curve(330, 220, 330, 120, 220, 40, 120, -10, RULE)
    elif kind == "natural":
        d.line(120, 700, 120, 80, RULE)
        d.line(310, 420, 310, -200, RULE)
        d.line(120, 280, 310, 320, Nib(70, 70))
        d.line(120, 80, 310, 120, Nib(70, 70))
    else:
        d.line(150, 700, 150, -200, RULE)
        d.line(310, 740, 310, -160, RULE)
        d.line(60, 380, 400, 460, Nib(70, 70))
        d.line(60, 120, 400, 200, Nib(70, 70))


SYMBOLS = {}


def _put(code, advance, draw):
    SYMBOLS[code] = (advance, draw)


# the characters of a formula that a key types
_put(0x2B, 778, lambda d: _plus(d))
_put(0x2212, 778, lambda d: d.line(MID - REACH, AXIS, MID + REACH, AXIS, RULE))
_put(0x2D, 333, lambda d: d.line(60, AXIS, 273, AXIS, RULE))
_put(0x3D, 778, lambda d: _equals(d))
_put(0x3C, 778, lambda d: _less(d))
_put(0x3E, 778, lambda d: _less(d, r=-REACH))
_put(0x28, 389, lambda d: _paren(d, 320, 90))
_put(0x29, 389, lambda d: _paren(d, 69, 299))
_put(0x5B, 278, lambda d: _bracket(d, 90, 240, True))
_put(0x5D, 278, lambda d: _bracket(d, 188, 38, False))
_put(0x7B, 500, lambda d: _brace(d, 80, 230, 1))
_put(0x7D, 500, lambda d: _brace(d, 420, 270, -1))
_put(0x7C, 278, lambda d: d.line(139, TOP, 139, BOTTOM, RULE))
_put(0x2F, 500, lambda d: d.line(450, TOP, 50, BOTTOM, RULE))
_put(0x21, 278, lambda d: (d.line(139, 694, 139, 200, Nib(70, 40)), d.dot(139, 40, 45)))
_put(0x3A, 278, lambda d: _dots(d, [139, 139], [40, 390], 45))
_put(0x3B, 278, lambda d: (_dots(d, [139], [390], 45), d.dot(139, 40, 45), d.curve(170, 40, 170, -60, 140, -120, 100, -160, RULE)))
_put(0x2C, 278, lambda d: (d.dot(139, 40, 45), d.curve(170, 40, 170, -60, 140, -120, 100, -160, RULE)))
_put(0x2E, 278, lambda d: d.dot(139, 40, 45))
_put(0x27, 275, lambda d: d.line(170, 760, 90, 470, Nib(70, 30)))
_put(0x2A, 500, lambda d: [d.line(250 + 150 * math.sin(2 * math.pi * at / 6), 500 + 150 * math.cos(2 * math.pi * at / 6), 250, 500, RULE) for at in range(6)])
_put(0x2032, 275, lambda d: d.line(190, 560, 90, 230, Nib(70, 30)))
# Latin-1
_put(0xA7, 444, lambda d: _section(d, False))
_put(0xB6, 611, lambda d: _section(d, True))
_put(0xAC, 667, lambda d: (d.line(56, 350, 610, 350, RULE), d.line(610, 350, 610, 150, RULE)))
_put(0xB1, 778, lambda d: (_plus(d, cy=AXIS + 80, r=REACH), d.line(MID - REACH, AXIS - 250, MID + REACH, AXIS - 250, RULE)))
_put(0x2213, 778, lambda d: (_plus(d, cy=AXIS - 80, r=REACH), d.line(MID - REACH, AXIS + 250, MID + REACH, AXIS + 250, RULE)))
_put(0xD7, 778, lambda d: (d.line(MID - 240, AXIS - 240, MID + 240, AXIS + 240, RULE), d.line(MID - 240, AXIS + 240, MID + 240, AXIS - 240, RULE)))
_put(0xF7, 778, lambda d: (d.line(MID - REACH, AXIS, MID + REACH, AXIS, RULE), _dots(d, [MID, MID], [AXIS + 170, AXIS - 170], 45)))
# punctuation and letterlike symbols
_put(0x2016, 500, lambda d: (d.line(170, TOP, 170, BOTTOM, RULE), d.line(330, TOP, 330, BOTTOM, RULE)))
_put(0x2020, 444, lambda d: (d.line(222, 700, 222, -200, Nib(60, 30)), d.line(80, 480, 364, 480, RULE)))
_put(0x2021, 444, lambda d: (d.line(222, 700, 222, -200, Nib(60, 30)), d.line(80, 520, 364, 520, RULE), d.line(80, 0, 364, 0, RULE)))
_put(0x2022, 500, lambda d: d.dot(250, AXIS, 120))
_put(0x2026, 1172, lambda d: _dots(d, [195, 586, 977], [40, 40, 40], 45))
_put(0x210F, 576, lambda d: _letter(d, "hbar"))
_put(0x2111, 722, lambda d: _letter(d, "Im"))
_put(0x2113, 417, lambda d: _letter(d, "ell"))
_put(0x2115, 750, lambda d: _letter(d, "N"))
_put(0x2118, 636, lambda d: _letter(d, "wp"))
_put(0x211C, 722, lambda d: _letter(d, "Re"))
_put(0x2127, 722, lambda d: _letter(d, "mho"))
_put(0x2135, 611, lambda d: _letter(d, "aleph"))
# arrows
_put(0x2190, 1000, lambda d: _arrow(d, 944, AXIS, 56, AXIS))
_put(0x2192, 1000, lambda d: _arrow(d, 56, AXIS, 944, AXIS))
_put(0x2194, 1000, lambda d: _arrow(d, 56, AXIS, 944, AXIS, (True, True)))
_put(0x2191, 500, lambda d: _vertical_arrow(d, 250, -194, 694))
_put(0x2193, 500, lambda d: _vertical_arrow(d, 250, 694, -194))
_put(0x2195, 500, lambda d: _vertical_arrow(d, 250, -250, 750, (True, True)))
_put(0x2196, 1000, lambda d: _arrow(d, 850, -100, 150, 600))
_put(0x2197, 1000, lambda d: _arrow(d, 150, -100, 850, 600))
_put(0x2198, 1000, lambda d: _arrow(d, 150, 600, 850, -100))
_put(0x2199, 1000, lambda d: _arrow(d, 850, 600, 150, -100))
_put(0x21A6, 1000, lambda d: (_arrow(d, 56, AXIS, 944, AXIS), d.line(56, AXIS - 150, 56, AXIS + 150, RULE)))
_put(0x21A9, 1111, lambda d: (_arrow(d, 900, AXIS, 56, AXIS), d.curve(900, AXIS, 1000, AXIS, 1055, AXIS + 50, 1055, AXIS + 110, RULE),
                              d.curve(1055, AXIS + 110, 1055, AXIS + 170, 1000, AXIS + 220, 900, AXIS + 220, RULE)))
_put(0x21AA, 1111, lambda d: (_arrow(d, 211, AXIS, 1055, AXIS), d.curve(211, AXIS, 111, AXIS, 56, AXIS + 50, 56, AXIS + 110, RULE),
                              d.curve(56, AXIS + 110, 56, AXIS + 170, 111, AXIS + 220, 211, AXIS + 220, RULE)))
_put(0x21BC, 1000, lambda d: _harpoon(d, 56, 944, AXIS, True, False))
_put(0x21BD, 1000, lambda d: _harpoon(d, 56, 944, AXIS, False, False))
_put(0x21C0, 1000, lambda d: _harpoon(d, 56, 944, AXIS, True, True))
_put(0x21C1, 1000, lambda d: _harpoon(d, 56, 944, AXIS, False, True))
_put(0x21CC, 1000, lambda d: (_harpoon(d, 56, 944, AXIS + 90, True, True), _harpoon(d, 56, 944, AXIS - 90, False, False)))
_put(0x21D0, 1000, lambda d: _double_arrow(d, 56, 944, AXIS, (True, False)))
_put(0x21D2, 1000, lambda d: _double_arrow(d, 56, 944, AXIS))
_put(0x21D4, 1000, lambda d: _double_arrow(d, 56, 944, AXIS, (True, True)))
_put(0x21D1, 611, lambda d: _double_vertical(d, 306, -194, 694))
_put(0x21D3, 611, lambda d: _double_vertical(d, 306, 694, -194))
_put(0x21D5, 611, lambda d: _double_vertical(d, 306, -250, 750, (True, True)))
_put(0x21DD, 1000, lambda d: (_tilde(d, 400, AXIS, 340, 50), _arrow(d, 740, AXIS, 944, AXIS)))
_put(0x27F5, 1611, lambda d: _arrow(d, 1555, AXIS, 56, AXIS))
_put(0x27F6, 1611, lambda d: _arrow(d, 56, AXIS, 1555, AXIS))
_put(0x27F7, 1611, lambda d: _arrow(d, 56, AXIS, 1555, AXIS, (True, True)))
_put(0x27F8, 1611, lambda d: _double_arrow(d, 56, 1555, AXIS, (True, False)))
_put(0x27F9, 1611, lambda d: _double_arrow(d, 56, 1555, AXIS))
_put(0x27FA, 1611, lambda d: _double_arrow(d, 56, 1555, AXIS, (True, True)))
_put(0x27FC, 1611, lambda d: (_arrow(d, 56, AXIS, 1555, AXIS), d.line(56, AXIS - 150, 56, AXIS + 150, RULE)))
# logic and sets
_put(0x2200, 556, lambda d: (d.line(40, 694, 278, -11, RULE), d.line(278, -11, 516, 694, RULE), d.line(130, 420, 426, 420, RULE)))
_put(0x2203, 556, lambda d: (d.line(80, 694, 476, 694, RULE), d.line(476, 694, 476, 0, RULE), d.line(80, 0, 476, 0, RULE), d.line(140, 347, 476, 347, RULE)))
_put(0x2205, 500, lambda d: (_circle(d, 250, 330, 200), d.line(400, 750, 100, -90, RULE)))
_put(0x2208, 667, lambda d: (_subset(d, 333, AXIS, 250, 250), d.line(83, AXIS, 583, AXIS, RULE)))
_put(0x2209, 667, lambda d: (_subset(d, 333, AXIS, 250, 250), d.line(83, AXIS, 583, AXIS, RULE), _slash(d, 333, AXIS, 360)))
_put(0x220B, 667, lambda d: (_subset(d, 333, AXIS, 250, 250, flip=True), d.line(83, AXIS, 583, AXIS, RULE)))
_put(0x2217, 500, lambda d: [d.line(250 + 170 * math.sin(2 * math.pi * at / 6), AXIS + 170 * math.cos(2 * math.pi * at / 6), 250, AXIS, RULE) for at in range(6)])
_put(0x2218, 500, lambda d: _circle(d, 250, AXIS, 110))
_put(0x221A, 833, lambda d: radical(d, 833, 800, -200))
_put(0x221D, 778, lambda d: (d.curve(722, 400, 600, 400, 500, 300, 389, 200, RULE), d.curve(389, 200, 300, 100, 200, 100, 150, 150, RULE),
                             d.curve(150, 150, 70, 230, 150, 360, 260, 330, RULE), d.curve(260, 330, 330, 300, 450, 150, 520, 120, RULE),
                             d.curve(520, 120, 600, 90, 680, 100, 722, 100, RULE)))
_put(0x221E, 1000, lambda d: (d.curve(500, AXIS, 400, 400, 300, 420, 200, 380, RULE), d.curve(200, 380, 90, 330, 90, 170, 200, 120, RULE),
                              d.curve(200, 120, 300, 80, 400, 100, 500, AXIS, RULE), d.curve(500, AXIS, 600, 400, 700, 420, 800, 380, RULE),
                              d.curve(800, 380, 910, 330, 910, 170, 800, 120, RULE), d.curve(800, 120, 700, 80, 600, 100, 500, AXIS, RULE)))
_put(0x2220, 722, lambda d: (d.line(600, 694, 80, 0, RULE), d.line(80, 0, 640, 0, RULE)))
_put(0x2223, 278, lambda d: d.line(139, TOP, 139, BOTTOM, RULE))
_put(0x2225, 500, lambda d: (d.line(170, TOP, 170, BOTTOM, RULE), d.line(330, TOP, 330, BOTTOM, RULE)))
_put(0x2227, 667, lambda d: _wedge(d, 333, 0, 560, 250))
_put(0x2228, 667, lambda d: _wedge(d, 333, 0, 560, 250, True))
_put(0x2229, 667, lambda d: _cap(d, 333, 0, 560, 250))
_put(0x222A, 667, lambda d: _cap(d, 333, 0, 560, 250, True))
_put(0x222B, 417, lambda d: _integral(d, 250))
_put(0x222E, 417, lambda d: _integral(d, 250, contour=True))
_put(0x223C, 778, lambda d: _tilde(d, MID, AXIS))
_put(0x2240, 278, lambda d: (d.curve(139, 650, 60, 550, 60, 450, 139, 350, RULE), d.curve(139, 350, 218, 250, 218, 150, 139, 50, RULE)))
_put(0x2243, 778, lambda d: (_tilde(d, MID, AXIS + 110), d.line(MID - REACH, AXIS - 110, MID + REACH, AXIS - 110, RULE)))
_put(0x2245, 778, lambda d: (_tilde(d, MID, AXIS + 200), _equals(d, 70)))
_put(0x2248, 778, lambda d: (_tilde(d, MID, AXIS + 100), _tilde(d, MID, AXIS - 100)))
_put(0x224D, 778, lambda d: (d.curve(MID - REACH, AXIS + 180, MID - 150, AXIS + 60, MID + 150, AXIS + 60, MID + REACH, AXIS + 180, RULE),
                             d.curve(MID - REACH, AXIS - 180, MID - 150, AXIS - 60, MID + 150, AXIS - 60, MID + REACH, AXIS - 180, RULE)))
_put(0x2250, 778, lambda d: (_equals(d), d.dot(MID, AXIS + 290, 45)))
_put(0x2260, 778, lambda d: (_equals(d), _slash(d)))
_put(0x2261, 778, lambda d: (_equals(d, 180), d.line(MID - REACH, AXIS, MID + REACH, AXIS, RULE)))
_put(0x2264, 778, lambda d: (_less(d, cy=AXIS + 80, height=220), d.line(MID - REACH, AXIS - 230, MID + REACH, AXIS - 230, RULE)))
_put(0x2265, 778, lambda d: (_less(d, cy=AXIS + 80, r=-REACH, height=220), d.line(MID - REACH, AXIS - 230, MID + REACH, AXIS - 230, RULE)))
_put(0x226A, 1000, lambda d: (_less(d, 380, AXIS, 280), _less(d, 620, AXIS, 280)))
_put(0x226B, 1000, lambda d: (_less(d, 380, AXIS, -280), _less(d, 620, AXIS, -280)))
_put(0x227A, 778, lambda d: (d.curve(MID + REACH, AXIS + 250, MID + 50, AXIS + 230, MID - 200, AXIS + 100, MID - REACH, AXIS, RULE),
                             d.curve(MID - REACH, AXIS, MID - 200, AXIS - 100, MID + 50, AXIS - 230, MID + REACH, AXIS - 250, RULE)))
_put(0x227B, 778, lambda d: (d.curve(MID - REACH, AXIS + 250, MID - 50, AXIS + 230, MID + 200, AXIS + 100, MID + REACH, AXIS, RULE),
                             d.curve(MID + REACH, AXIS, MID + 200, AXIS - 100, MID - 50, AXIS - 230, MID - REACH, AXIS - 250, RULE)))
_put(0x2AAF, 778, lambda d: (d.curve(MID + REACH, AXIS + 330, MID + 50, AXIS + 310, MID - 200, AXIS + 180, MID - REACH, AXIS + 80, RULE),
                             d.curve(MID - REACH, AXIS + 80, MID - 200, AXIS - 20, MID + 50, AXIS - 150, MID + REACH, AXIS - 170, RULE),
                             d.line(MID - REACH, AXIS - 270, MID + REACH, AXIS - 270, RULE)))
_put(0x2AB0, 778, lambda d: (d.curve(MID - REACH, AXIS + 330, MID - 50, AXIS + 310, MID + 200, AXIS + 180, MID + REACH, AXIS + 80, RULE),
                             d.curve(MID + REACH, AXIS + 80, MID + 200, AXIS - 20, MID - 50, AXIS - 150, MID - REACH, AXIS - 170, RULE),
                             d.line(MID - REACH, AXIS - 270, MID + REACH, AXIS - 270, RULE)))
_put(0x2282, 778, lambda d: _subset(d))
_put(0x2283, 778, lambda d: _subset(d, flip=True))
_put(0x2286, 778, lambda d: _subset(d, cy=AXIS + 70, height=200, under=True))
_put(0x2287, 778, lambda d: _subset(d, cy=AXIS + 70, height=200, under=True, flip=True))
_put(0x2291, 778, lambda d: _subset(d, cy=AXIS + 70, height=200, under=True, square=True))
_put(0x2292, 778, lambda d: _subset(d, cy=AXIS + 70, height=200, under=True, square=True, flip=True))
_put(0x2293, 667, lambda d: _cap(d, 333, 0, 560, 250, square=True))
_put(0x2294, 667, lambda d: _cap(d, 333, 0, 560, 250, True, True))
_put(0x228E, 667, lambda d: (_cap(d, 333, 0, 560, 250, True), _plus(d, 333, 300, 110)))
_put(0x2295, 778, lambda d: (_circle(d, MID, AXIS, 300), _plus(d, MID, AXIS, 300)))
_put(0x2296, 778, lambda d: (_circle(d, MID, AXIS, 300), d.line(MID - 300, AXIS, MID + 300, AXIS, RULE)))
_put(0x2297, 778, lambda d: (_circle(d, MID, AXIS, 300), d.line(MID - 212, AXIS - 212, MID + 212, AXIS + 212, RULE), d.line(MID - 212, AXIS + 212, MID + 212, AXIS - 212, RULE)))
_put(0x2298, 778, lambda d: (_circle(d, MID, AXIS, 300), d.line(MID - 212, AXIS - 212, MID + 212, AXIS + 212, RULE)))
_put(0x2299, 778, lambda d: (_circle(d, MID, AXIS, 300), d.dot(MID, AXIS, 50)))
_put(0x22A2, 611, lambda d: (d.line(80, 694, 80, 0, RULE), d.line(80, 347, 530, 347, RULE)))
_put(0x22A3, 611, lambda d: (d.line(530, 694, 530, 0, RULE), d.line(80, 347, 530, 347, RULE)))
_put(0x22A4, 778, lambda d: (d.line(MID, 0, MID, 668, RULE), d.line(MID - 300, 668, MID + 300, 668, RULE)))
_put(0x27C2, 778, lambda d: (d.line(MID, 0, MID, 668, RULE), d.line(MID - 300, 0, MID + 300, 0, RULE)))
_put(0x22A8, 611, lambda d: (d.line(80, 694, 80, 0, RULE), d.line(80, 440, 530, 440, RULE), d.line(80, 254, 530, 254, RULE)))
_put(0x22B4, 778, lambda d: (_triangle(d, MID + 80, AXIS + 70, 230, math.pi), d.line(MID - REACH, AXIS - 230, MID + REACH, AXIS - 230, RULE)))
_put(0x22B5, 778, lambda d: (_triangle(d, MID - 80, AXIS + 70, 230, 0), d.line(MID - REACH, AXIS - 230, MID + REACH, AXIS - 230, RULE)))
_put(0x22C4, 500, lambda d: _diamond(d, 250, AXIS, 140))
_put(0x22C5, 278, lambda d: d.dot(139, AXIS, 45))
_put(0x22C6, 500, lambda d: [d.line(250 + 170 * math.sin(4 * math.pi * at / 5), AXIS + 170 * math.cos(4 * math.pi * at / 5),
                                    250 + 170 * math.sin(4 * math.pi * (at + 1) / 5), AXIS + 170 * math.cos(4 * math.pi * (at + 1) / 5), RULE) for at in range(5)])
_put(0x22C8, 900, lambda d: (_triangle(d, 300, AXIS, 200, 0), _triangle(d, 600, AXIS, 200, math.pi)))
_put(0x2A1D, 900, lambda d: (_triangle(d, 300, AXIS, 200, 0), _triangle(d, 600, AXIS, 200, math.pi), d.line(100, AXIS, 800, AXIS, RULE)))
_put(0x2A3F, 667, lambda d: (d.line(150, 0, 150, 560, RULE), d.line(517, 0, 517, 560, RULE), d.line(60, 560, 607, 560, RULE), d.line(60, 0, 240, 0, RULE), d.line(427, 0, 607, 0, RULE)))
_put(0x22EE, 278, lambda d: _dots(d, [139, 139, 139], [40, 330, 620], 45))
_put(0x22EF, 1172, lambda d: _dots(d, [195, 586, 977], [AXIS, AXIS, AXIS], 45))
_put(0x22F1, 1282, lambda d: _dots(d, [195, 640, 1085], [620, 330, 40], 45))
_put(0x29F5, 500, lambda d: d.line(50, TOP, 450, BOTTOM, RULE))
# large operators at the text size
_put(0x2211, 1056, _big_sum)
_put(0x220F, 944, _big_product)
_put(0x2210, 944, lambda d: _big_product(d, True))
_put(0x22C0, 833, lambda d: _wedge(d, 417, -250, 750, 340))
_put(0x22C1, 833, lambda d: _wedge(d, 417, -250, 750, 340, True))
_put(0x22C2, 833, lambda d: _cap(d, 417, -250, 750, 330))
_put(0x22C3, 833, lambda d: _cap(d, 417, -250, 750, 330, True))
_put(0x2A06, 833, lambda d: _cap(d, 417, -250, 750, 330, True, True))
_put(0x2A04, 833, lambda d: (_cap(d, 417, -250, 750, 330, True), _plus(d, 417, 330, 160)))
_put(0x2A00, 1111, lambda d: _big_circle_op(d, lambda dd: dd.dot(556, AXIS, 70)))
_put(0x2A01, 1111, lambda d: _big_circle_op(d, lambda dd: _plus(dd, 556, AXIS, 480)))
_put(0x2A02, 1111, lambda d: _big_circle_op(d, lambda dd: (dd.line(217, AXIS - 339, 895, AXIS + 339, RULE), dd.line(217, AXIS + 339, 895, AXIS - 339, RULE))))
# delimiters
_put(0x2308, 444, lambda d: _ceil_floor(d, 160, 400, True))
_put(0x2309, 444, lambda d: _ceil_floor(d, 284, 44, True))
_put(0x230A, 444, lambda d: _ceil_floor(d, 160, 400, False))
_put(0x230B, 444, lambda d: _ceil_floor(d, 284, 44, False))
_put(0x27E8, 389, lambda d: _angle(d, 90, 320))
_put(0x27E9, 389, lambda d: _angle(d, 299, 69))
_put(0x2322, 1000, lambda d: d.curve(80, 150, 250, 400, 750, 400, 920, 150, RULE))
_put(0x2323, 1000, lambda d: d.curve(80, 350, 250, 100, 750, 100, 920, 350, RULE))
# shapes, suits and notes
_put(0x25A1, 778, lambda d: _cap(d, MID, 0, 668, 300, square=True) or d.line(MID - 300, 0, MID + 300, 0, RULE))
_put(0x25B3, 889, lambda d: _triangle(d, 444, 300, 360, math.pi / 2))
_put(0x25BD, 889, lambda d: _triangle(d, 444, 200, 360, -math.pi / 2))
_put(0x25B7, 778, lambda d: _triangle(d, MID - 40, AXIS, 280, 0))
_put(0x25C1, 778, lambda d: _triangle(d, MID + 40, AXIS, 280, math.pi))
_put(0x25C7, 778, lambda d: _diamond(d, MID, AXIS, 330))
_put(0x26AA, 1000, lambda d: _circle(d, 500, AXIS, 440))
_put(0x2660, 778, lambda d: _spade(d, MID, 360, 300))
_put(0x2661, 778, lambda d: _heart(d, MID, 360, 300))
_put(0x2662, 778, lambda d: _diamond(d, MID, 330, 340))
_put(0x2663, 778, lambda d: _club(d, MID, 330, 300))
_put(0x266D, 389, lambda d: _note(d, "flat"))
_put(0x266E, 389, lambda d: _note(d, "natural"))
_put(0x266F, 444, lambda d: _note(d, "sharp"))


def _tick(d, x, top, turned=False):
    """A quote mark's tick: a dot at the top that tails down, or at the bottom that tails up where `turned`."""
    if turned:
        d.dot(x, top - 170, 42)
        d.curve(x - 30, top - 170, x - 30, top - 90, x - 10, top - 40, x + 20, top, RULE)
    else:
        d.dot(x, top - 40, 42)
        d.curve(x + 30, top - 40, x + 30, top - 120, x + 10, top - 170, x - 20, top - 210, RULE)


def _question(d):
    d.curve(90, 560, 110, 650, 180, 700, 250, 700, RULE)
    d.curve(250, 700, 340, 700, 400, 640, 400, 560, RULE)
    d.curve(400, 560, 400, 450, 250, 420, 250, 300, RULE)
    d.line(250, 300, 250, 200, RULE)
    d.dot(250, 40, 45)


def _ampersand(d):
    d.curve(700, 0, 500, 150, 220, 380, 220, 560, RULE)
    d.curve(220, 560, 220, 650, 280, 705, 350, 705, RULE)
    d.curve(350, 705, 420, 705, 460, 650, 460, 590, RULE)
    d.curve(460, 590, 460, 480, 300, 420, 200, 330, RULE)
    d.curve(200, 330, 100, 240, 80, 180, 80, 140, RULE)
    d.curve(80, 140, 80, 50, 160, -11, 280, -11, RULE)
    d.curve(280, -11, 450, -11, 560, 120, 620, 300, RULE)
    d.line(560, 300, 720, 300, RULE)


def _at(d):
    _circle(d, 389, 250, 330)
    _circle(d, 389, 250, 120)
    d.curve(509, 370, 509, 200, 530, 140, 600, 140, RULE)
    d.curve(600, 140, 680, 140, 719, 200, 719, 260, RULE)


# text punctuation that LaTeX sets in its body
_put(0x3F, 472, _question)
_put(0x22, 500, lambda d: (d.line(170, 700, 170, 480, RULE), d.line(330, 700, 330, 480, RULE)))
_put(0x23, 833, lambda d: (d.line(330, 700, 260, -194, RULE), d.line(590, 700, 520, -194, RULE),
                           d.line(120, 380, 740, 380, RULE), d.line(90, 120, 710, 120, RULE)))
_put(0x24, 500, lambda d: (d.line(250, 750, 250, -56, RULE),
                           d.curve(420, 580, 380, 660, 320, 694, 250, 694, RULE),
                           d.curve(250, 694, 150, 694, 80, 630, 80, 540, RULE),
                           d.curve(80, 540, 80, 300, 430, 400, 430, 160, RULE),
                           d.curve(430, 160, 430, 60, 350, 0, 250, 0, RULE),
                           d.curve(250, 0, 160, 0, 90, 50, 70, 130, RULE)))
_put(0x25, 833, lambda d: (_circle(d, 230, 540, 120), _circle(d, 600, 150, 120), d.line(700, 740, 130, -56, RULE)))
_put(0x26, 778, _ampersand)
_put(0x40, 778, _at)
_put(0x5C, 500, lambda d: d.line(50, TOP, 450, BOTTOM, RULE))
_put(0x5E, 500, lambda d: (d.line(120, 560, 250, 700, RULE), d.line(250, 700, 380, 560, RULE)))
_put(0x5F, 500, lambda d: d.line(0, -120, 500, -120, RULE))
_put(0x60, 278, lambda d: _tick(d, 150, 700, True))
_put(0x7E, 500, lambda d: _tilde(d, 250, 600, 190, 40))
_put(0x2018, 278, lambda d: _tick(d, 150, 700, True))
_put(0x2019, 278, lambda d: _tick(d, 130, 700))
_put(0x201C, 500, lambda d: (_tick(d, 150, 700, True), _tick(d, 330, 700, True)))
_put(0x201D, 500, lambda d: (_tick(d, 170, 700), _tick(d, 350, 700)))
_put(0x2013, 500, lambda d: d.line(0, 270, 500, 270, RULE))
_put(0x2014, 1000, lambda d: d.line(0, 270, 1000, 270, RULE))
# the accents of math, each over a letter of the x-height. The layout lifts one over a taller letter
ACCENT = 520
_put(0x2C6, 500, lambda d: (d.line(150, ACCENT, 250, ACCENT + 110, RULE), d.line(250, ACCENT + 110, 350, ACCENT, RULE)))
_put(0x2DC, 500, lambda d: _tilde(d, 250, ACCENT + 50, 150, 35))
_put(0xAF, 500, lambda d: d.line(120, ACCENT + 60, 380, ACCENT + 60, RULE))
_put(0x2D9, 500, lambda d: d.dot(250, ACCENT + 60, 45))
_put(0xA8, 500, lambda d: (d.dot(170, ACCENT + 60, 42), d.dot(330, ACCENT + 60, 42)))
_put(0x2D8, 500, lambda d: d.curve(140, ACCENT + 120, 150, ACCENT + 20, 350, ACCENT + 20, 360, ACCENT + 120, RULE))
_put(0x2C7, 500, lambda d: (d.line(150, ACCENT + 110, 250, ACCENT, RULE), d.line(250, ACCENT, 350, ACCENT + 110, RULE)))
_put(0xB4, 500, lambda d: d.line(220, ACCENT, 330, ACCENT + 130, RULE))
_put(0x2CB, 500, lambda d: d.line(280, ACCENT, 170, ACCENT + 130, RULE))
_put(0x20D7, 500, lambda d: (d.line(100, ACCENT + 60, 400, ACCENT + 60, RULE), _barbs(d, 400, ACCENT + 60, 0.0, 90)))
