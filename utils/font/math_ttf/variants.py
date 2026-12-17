# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
"""variants.py: the larger sizes of the math symbols and the pieces that build a symbol at any size, as the MATH
table's MathVariants holds them. A delimiter comes in four sizes after its own, each as tall as one of TeX's \\big,
\\Big, \\bigg and \\Bigg, about the math axis. A large operator comes in one size for display style. A wide accent
comes in four widths after its own. A construction past its largest size is built of its pieces, bottom to top or
left to right, where each extender repeats as many times as the size needs.

A size or a piece that Unicode has no character for takes one in the Private Use Area, from FIRST on. GLYPHS holds
each new glyph: its character, its advance and its draw. VERTICAL and HORIZONTAL hold the constructions: the
character of the symbol, its sizes from its own up, and its pieces. Each piece is its character, the length of its
connector at its start and at its end, and whether it is an extender. The tool measures each size and each piece from
its ink."""

from pen import Style

import symbols
from symbols import AXIS, PAREN, RULE

# the first character of the Private Use Area that a size or a piece takes
FIRST = 0xF0000
# the heights of the four larger sizes of a delimiter, as TeX's \big, \Big, \bigg and \Bigg ask for them
SIZES = (1200, 1800, 2400, 3000)
# the least overlap of two pieces of a construction
MIN_CONNECTOR_OVERLAP = 20

GLYPHS = []
VERTICAL = []
HORIZONTAL = []
# the style of each new glyph whose draw scales the points of a symbol, by its character
STYLES = {}
_next = [FIRST]


def _glyph(advance, draw, code=None, style=None):
    """A new glyph of `advance` drawn by `draw`: its character, the next of the Private Use Area where `code` is
    None. A glyph with `style` draws in that style, else upright."""
    if code is None:
        code = _next[0]
        _next[0] += 1
    GLYPHS.append((code, int(round(advance)), draw))
    if style is not None:
        STYLES[code] = style
    return code


def _span(height):
    """The top and the bottom of a delimiter `height` tall about the axis."""
    return AXIS + 0.5 * height, AXIS - 0.5 * height


# ---- delimiters ----


def _paren_sizes(left):
    codes = [0x28 if left else 0x29]
    for height, advance in zip(SIZES, (458, 597, 736, 792)):
        top, bottom = _span(height)
        tip = advance - 69 if left else 69
        middle = 90 + 0.35 * (advance - 389)
        middle = middle if left else advance - middle
        codes.append(_glyph(advance, lambda d, t=tip, m=middle, a=top, b=bottom: symbols._paren(d, t, m, a, b)))
    return codes


def _paren_pieces(left):
    """The hook at the top, the extender and the hook at the foot of a parenthesis, at U+239B to U+23A0."""
    advance = 875
    tip = advance - 100 if left else 100
    middle = 220 if left else advance - 220
    reach = tip - middle
    first = 0x239B if left else 0x239E

    def top(d):
        d.curve(tip, 1000, middle + 0.3 * reach, 750, middle, 400, middle, 0, PAREN)

    def extender(d):
        d.line(middle, 0, middle, 500, PAREN)

    def foot(d):
        d.curve(middle, 1000, middle, 600, middle + 0.3 * reach, 250, tip, 0, PAREN)

    _glyph(advance, top, first)
    _glyph(advance, extender, first + 1)
    _glyph(advance, foot, first + 2)
    return [(first + 2, 0, 300, False), (first + 1, 500, 500, True), (first, 300, 0, False)]


def _bracket_sizes(left):
    codes = [0x5B if left else 0x5D]
    for height, advance in zip(SIZES, (417, 472, 528, 583)):
        top, bottom = _span(height)
        stem = 0.32 * advance if left else advance - 0.32 * advance
        end = advance - 38 if left else 38
        codes.append(_glyph(advance, lambda d, s=stem, e=end, a=top, b=bottom: symbols._bracket(d, s, e, left, a, b)))
    return codes


def _bracket_pieces(left):
    """The corner at the top, the extender and the corner at the foot of a bracket, at U+23A1 to U+23A6. A ceiling
    and a floor take the same pieces."""
    advance = 583
    stem = 0.32 * advance if left else advance - 0.32 * advance
    end = advance - 38 if left else 38
    first = 0x23A1 if left else 0x23A4

    def top(d):
        d.line(end, 600, stem, 600, RULE)
        d.line(stem, 600, stem, 0, RULE)

    def extender(d):
        d.line(stem, 0, stem, 500, RULE)

    def foot(d):
        d.line(stem, 600, stem, 0, RULE)
        d.line(stem, 0, end, 0, RULE)

    _glyph(advance, top, first)
    _glyph(advance, extender, first + 1)
    _glyph(advance, foot, first + 2)
    return first


def _brace_sizes(left):
    codes = [0x7B if left else 0x7D]
    for height, advance in zip(SIZES, (583, 667, 750, 806)):
        top, bottom = _span(height)
        stem = 0.46 * advance if left else advance - 0.46 * advance
        point = 80 if left else advance - 80
        sign = 1 if left else -1
        codes.append(_glyph(advance, lambda d, p=point, s=stem, g=sign, a=top, b=bottom: symbols._brace(d, p, s, g, a, b)))
    return codes


def _brace_pieces(left):
    """The hook at the top, the middle and the hook at the foot of a brace, at U+23A7 to U+23A9 and U+23AB to U+23AD.
    The two braces share their extender, U+23AA, as their stems stand at the middle of the same advance."""
    advance = 889
    stem = 0.5 * advance
    sign = 1 if left else -1
    point = stem - sign * 170
    first = 0x23A7 if left else 0x23AB

    def top(d):
        d.curve(stem + sign * 120, 600, stem + sign * 20, 600, stem, 550, stem, 450, RULE)
        d.line(stem, 450, stem, 0, RULE)

    def middle(d):
        d.line(stem, 0, stem, 380, RULE)
        d.curve(stem, 380, stem, 470, point + sign * 40, 500, point, 500, RULE)
        d.curve(point, 500, point + sign * 40, 500, stem, 530, stem, 620, RULE)
        d.line(stem, 620, stem, 1000, RULE)

    def foot(d):
        d.line(stem, 600, stem, 150, RULE)
        d.curve(stem, 150, stem, 50, stem + sign * 20, 0, stem + sign * 120, 0, RULE)

    _glyph(advance, top, first)
    _glyph(advance, middle, first + 1)
    _glyph(advance, foot, first + 2)
    return [(first + 2, 0, 400, False), (0x23AA, 500, 500, True), (first + 1, 350, 350, False),
            (0x23AA, 500, 500, True), (first, 400, 0, False)]


def _brace_extender():
    stem = 0.5 * 889
    _glyph(889, lambda d: d.line(stem, 0, stem, 500, RULE), 0x23AA)


def _line_sizes(code, xs, advance):
    """The sizes of a delimiter of upright lines at each of `xs`."""
    codes = [code]
    for height in SIZES:
        top, bottom = _span(height)
        codes.append(_glyph(advance, lambda d, a=top, b=bottom: [d.line(x, a, x, b, RULE) for x in xs]))
    return codes


def _line_extender(xs, advance, code=None):
    return _glyph(advance, lambda d: [d.line(x, 0, x, 500, RULE) for x in xs], code)


def _angle_sizes(left):
    codes = [0x27E8 if left else 0x27E9]
    for height, advance in zip(SIZES, (472, 528, 611, 694)):
        top, bottom = _span(height)
        tip = 90 if left else advance - 90
        end = advance - 69 if left else 69
        codes.append(_glyph(advance, lambda d, t=tip, e=end, a=top, b=bottom: symbols._angle(d, t, e, a, b)))
    return codes


def _corner_sizes(code, left, at_top):
    codes = [code]
    for height, advance in zip(SIZES, (472, 528, 583, 639)):
        top, bottom = _span(height)
        stem = 0.36 * advance if left else advance - 0.36 * advance
        end = advance - 44 if left else 44
        codes.append(_glyph(advance, lambda d, s=stem, e=end, a=top, b=bottom: symbols._ceil_floor(d, s, e, at_top, a, b)))
    return codes


def _slash_sizes(code, rising):
    codes = [code]
    for height, advance in zip(SIZES, (578, 810, 1041, 1273)):
        top, bottom = _span(height)
        x_top, x_bottom = (advance - 50, 50) if rising else (50, advance - 50)
        codes.append(_glyph(advance, lambda d, p=x_top, q=x_bottom, a=top, b=bottom: d.line(p, a, q, b, RULE)))
    return codes


# ---- the radical ----

def _radical_sizes():
    codes = [0x221A]
    for height in SIZES:
        bottom = 300 - 0.5 * height
        codes.append(_glyph(1000, lambda d, a=bottom + height, b=bottom: symbols.radical(d, 1000, a, b)))
    return codes


def _radical_pieces():
    """The foot of a radical at U+23B7, its extender, and its top, where the rule over the radicand starts."""
    stem = 400
    advance = 460

    def foot(d):
        d.line(80, symbols.RADICAL_DESCENT - 60, 170, symbols.RADICAL_DESCENT, RULE)
        d.line(170, symbols.RADICAL_DESCENT, stem, 0, symbols.DESCENT)
        d.line(stem, 0, stem, 700, RULE)

    def top(d):
        d.line(stem, 0, stem, 580, RULE)
        d.line(stem, 580, advance, 580, RULE)

    _glyph(advance, foot, 0x23B7)
    extender = _line_extender([stem], advance)
    head = _glyph(advance, top)
    return [(0x23B7, 0, 600, False), (extender, 500, 500, True), (head, 500, 0, False)]


# ---- large operators ----


def _display(code, across, up):
    """The display size of the large operator `code`: its points `across` times as wide and `up` times as tall about
    the axis, its strokes as they were."""
    advance, draw = symbols.SYMBOLS[code]
    style = Style(scale=across, rise=up, center=AXIS)
    return [code, _glyph(advance * across, draw, None, style)]


def _integral_display(code, contour):
    advance = 500
    return [code, _glyph(advance, lambda d: symbols._integral(d, 300, contour, 1130, -630, 112, 160))]


def _integral_pieces():
    """The top of an integral at U+2320, its extender at U+23AE, and its foot at U+2321."""
    stem = 250
    advance = 500

    def top(d):
        d.curve(stem + 100, 560, stem + 70, 600, stem + 20, 590, stem, 520, RULE)
        d.line(stem, 520, stem, 0, RULE)
        d.dot(stem + 95, 545, 35)

    def foot(d):
        d.line(stem, 600, stem, 80, RULE)
        d.curve(stem, 80, stem - 20, 10, stem - 70, 0, stem - 100, 40, RULE)
        d.dot(stem - 95, 55, 35)

    _glyph(advance, top, 0x2320)
    _line_extender([stem], advance, 0x23AE)
    _glyph(advance, foot, 0x2321)
    return [(0x2321, 0, 500, False), (0x23AE, 500, 500, True), (0x2320, 500, 0, False)]


# ---- vertical arrows ----


def _arrow_pieces(code, double):
    """The pieces of a vertical arrow: a head that points down, the shaft, and a head that points up."""
    x = 306 if double else 250
    advance = 611 if double else 500
    gap = 75

    def shaft(d):
        for at in ((x - gap, x + gap) if double else (x,)):
            d.line(at, 0, at, 500, RULE)

    def head(up):
        def draw(d):
            if double:
                symbols._double_vertical(d, x, 0, 400, (False, True)) if up else symbols._double_vertical(d, x, 400, 0, (False, True))
            else:
                symbols._vertical_arrow(d, x, 0, 400) if up else symbols._vertical_arrow(d, x, 400, 0)
        return draw

    extender = _glyph(advance, shaft)
    up = _glyph(advance, head(True))
    down = _glyph(advance, head(False))
    rise, fall, both = code
    VERTICAL.append((rise, [rise], [(extender, 500, 500, True), (up, 250, 0, False)]))
    VERTICAL.append((fall, [fall], [(down, 0, 250, False), (extender, 500, 500, True)]))
    VERTICAL.append((both, [both], [(down, 0, 250, False), (extender, 500, 500, True), (up, 250, 0, False)]))


# ---- wide accents and braces ----

# the widths of the four wider sizes of an accent
WIDTHS = (1000, 1444, 1889, 2333)


def _hat_sizes():
    codes = [0x2C6]
    for advance in WIDTHS:
        rise = 110 + 0.05 * (advance - 500)
        codes.append(_glyph(advance, lambda d, a=advance, r=rise: (d.line(40, symbols.ACCENT, 0.5 * a, symbols.ACCENT + r, RULE),
                                                                   d.line(0.5 * a, symbols.ACCENT + r, a - 40, symbols.ACCENT, RULE))))
    return codes


def _tilde_sizes():
    codes = [0x2DC]
    for advance in WIDTHS:
        wave = 35 + 0.03 * (advance - 500)
        codes.append(_glyph(advance, lambda d, a=advance, w=wave: symbols._tilde(d, 0.5 * a, symbols.ACCENT + 50, 0.5 * a - 50, w)))
    return codes


def horizontal_brace(d, left, right, over):
    """A brace from `left` to `right` across, its point up where `over` is 1 and down where it is 0. Its curls keep
    their size at each width."""
    sign = 1 if over else -1
    stem = 120 if over else 170
    point = stem + sign * 150
    middle = 0.5 * (left + right)
    d.curve(left, stem - sign * 120, left, stem - sign * 20, left + 50, stem, left + 150, stem, RULE)
    d.line(left + 150, stem, middle - 120, stem, RULE)
    d.curve(middle - 120, stem, middle - 30, stem, middle, point - sign * 40, middle, point, RULE)
    d.curve(middle, point, middle, point - sign * 40, middle + 30, stem, middle + 120, stem, RULE)
    d.line(middle + 120, stem, right - 150, stem, RULE)
    d.curve(right - 150, stem, right - 50, stem, right, stem - sign * 20, right, stem - sign * 120, RULE)


def _brace_across(code, over):
    """A brace over or under a formula at `code`, and its pieces: the left curl, the extender, the middle and the
    right curl."""
    sign = 1 if over else -1
    stem = 120 if over else 170
    point = stem + sign * 150
    _glyph(1000, lambda d: horizontal_brace(d, 40, 960, over), code)

    def left(d):
        d.curve(40, stem - sign * 120, 40, stem - sign * 20, 90, stem, 190, stem, RULE)
        d.line(190, stem, 400, stem, RULE)

    def middle(d):
        d.line(0, stem, 180, stem, RULE)
        d.curve(180, stem, 270, stem, 300, point - sign * 40, 300, point, RULE)
        d.curve(300, point, 300, point - sign * 40, 330, stem, 420, stem, RULE)
        d.line(420, stem, 600, stem, RULE)

    def right(d):
        d.line(0, stem, 210, stem, RULE)
        d.curve(210, stem, 310, stem, 360, stem - sign * 20, 360, stem - sign * 120, RULE)

    first = _glyph(440, left)
    extender = _glyph(500, lambda d: d.line(0, stem, 500, stem, RULE))
    centre = _glyph(600, middle)
    last = _glyph(400, right)
    HORIZONTAL.append((code, [code], [(first, 0, 250, False), (extender, 500, 500, True), (centre, 180, 180, False),
                                      (extender, 500, 500, True), (last, 250, 0, False)]))


# ---- horizontal arrows ----


def _arrows_across():
    """The arrows that stretch across, each with its long form as its larger size. A single arrow takes U+23AF as its
    extender."""
    _glyph(500, lambda d: d.line(0, AXIS, 500, AXIS, RULE), 0x23AF)
    double = _glyph(500, lambda d: (d.line(0, AXIS + 75, 500, AXIS + 75, RULE), d.line(0, AXIS - 75, 500, AXIS - 75, RULE)))
    right = _glyph(470, lambda d: symbols._arrow(d, 0, AXIS, 450, AXIS))
    left = _glyph(470, lambda d: symbols._arrow(d, 470, AXIS, 20, AXIS))
    right_double = _glyph(470, lambda d: symbols._double_arrow(d, 0, 450, AXIS))
    left_double = _glyph(470, lambda d: symbols._double_arrow(d, 20, 470, AXIS, (True, False)))
    single = (0x23AF, 500, 500, True)
    twin = (double, 500, 500, True)
    HORIZONTAL.append((0x2190, [0x2190, 0x27F5], [(left, 0, 250, False), single]))
    HORIZONTAL.append((0x2192, [0x2192, 0x27F6], [single, (right, 250, 0, False)]))
    HORIZONTAL.append((0x2194, [0x2194, 0x27F7], [(left, 0, 250, False), single, (right, 250, 0, False)]))
    HORIZONTAL.append((0x21D0, [0x21D0, 0x27F8], [(left_double, 0, 250, False), twin]))
    HORIZONTAL.append((0x21D2, [0x21D2, 0x27F9], [twin, (right_double, 250, 0, False)]))
    HORIZONTAL.append((0x21D4, [0x21D4, 0x27FA], [(left_double, 0, 250, False), twin, (right_double, 250, 0, False)]))


def _built():
    VERTICAL.append((0x28, _paren_sizes(True), _paren_pieces(True)))
    VERTICAL.append((0x29, _paren_sizes(False), _paren_pieces(False)))
    left_bracket = _bracket_pieces(True)
    right_bracket = _bracket_pieces(False)

    def bracket(first):
        return [(first + 2, 0, 500, False), (first + 1, 500, 500, True), (first, 500, 0, False)]

    VERTICAL.append((0x5B, _bracket_sizes(True), bracket(left_bracket)))
    VERTICAL.append((0x5D, _bracket_sizes(False), bracket(right_bracket)))
    # a ceiling has a bracket's top and its extender for a foot, and a floor its foot and its extender for a top
    VERTICAL.append((0x2308, _corner_sizes(0x2308, True, True),
                     [(left_bracket + 1, 0, 500, False), (left_bracket + 1, 500, 500, True), (left_bracket, 500, 0, False)]))
    VERTICAL.append((0x2309, _corner_sizes(0x2309, False, True),
                     [(right_bracket + 1, 0, 500, False), (right_bracket + 1, 500, 500, True), (right_bracket, 500, 0, False)]))
    VERTICAL.append((0x230A, _corner_sizes(0x230A, True, False),
                     [(left_bracket + 2, 0, 500, False), (left_bracket + 1, 500, 500, True), (left_bracket + 1, 500, 0, False)]))
    VERTICAL.append((0x230B, _corner_sizes(0x230B, False, False),
                     [(right_bracket + 2, 0, 500, False), (right_bracket + 1, 500, 500, True), (right_bracket + 1, 500, 0, False)]))
    _brace_extender()
    VERTICAL.append((0x7B, _brace_sizes(True), _brace_pieces(True)))
    VERTICAL.append((0x7D, _brace_sizes(False), _brace_pieces(False)))
    bar = _line_extender([139], 278, 0x23D0)
    VERTICAL.append((0x7C, _line_sizes(0x7C, [139], 278), [(bar, 500, 500, True)]))
    VERTICAL.append((0x2223, _line_sizes(0x2223, [139], 278), [(bar, 500, 500, True)]))
    double_bar = _line_extender([170, 330], 500)
    VERTICAL.append((0x2016, _line_sizes(0x2016, [170, 330], 500), [(double_bar, 500, 500, True)]))
    VERTICAL.append((0x2225, _line_sizes(0x2225, [170, 330], 500), [(double_bar, 500, 500, True)]))
    VERTICAL.append((0x27E8, _angle_sizes(True), []))
    VERTICAL.append((0x27E9, _angle_sizes(False), []))
    VERTICAL.append((0x2F, _slash_sizes(0x2F, True), []))
    VERTICAL.append((0x5C, _slash_sizes(0x5C, False), []))
    VERTICAL.append((0x29F5, _slash_sizes(0x29F5, False), []))
    VERTICAL.append((0x221A, _radical_sizes(), _radical_pieces()))
    for code in (0x2211,):
        VERTICAL.append((code, _display(code, 1444 / 1056, 1.4), []))
    for code in (0x220F, 0x2210):
        VERTICAL.append((code, _display(code, 1278 / 944, 1.4), []))
    for code in (0x22C0, 0x22C1, 0x22C2, 0x22C3, 0x2A04, 0x2A06):
        VERTICAL.append((code, _display(code, 1111 / 833, 1.4), []))
    for code in (0x2A00, 0x2A01, 0x2A02):
        VERTICAL.append((code, _display(code, 1511 / 1111, 1.4), []))
    pieces = _integral_pieces()
    VERTICAL.append((0x222B, _integral_display(0x222B, False), pieces))
    VERTICAL.append((0x222E, _integral_display(0x222E, True), []))
    _arrow_pieces((0x2191, 0x2193, 0x2195), False)
    _arrow_pieces((0x21D1, 0x21D3, 0x21D5), True)
    HORIZONTAL.append((0x2C6, _hat_sizes(), []))
    HORIZONTAL.append((0x2DC, _tilde_sizes(), []))
    _brace_across(0x23DE, True)
    _brace_across(0x23DF, False)
    _arrows_across()
    VERTICAL.sort(key=lambda row: row[0])
    HORIZONTAL.sort(key=lambda row: row[0])


_built()
