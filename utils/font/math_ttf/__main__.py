# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#
# The math font of the LaTeX preview, written as a TrueType file. The call is
# `python -I utils/font/math_ttf <out.ttf> [<folder>]`, and a folder named gets the measures of the glyphs as a C table
# (metrics.py). Each glyph is a skeleton of strokes that a nib draws (pen.py), and the
# file holds the contours of those strokes (ttf.py). The Latin letters and the digits are upright with serifs at
# their own characters. The math alphabets of Unicode come from the same skeletons in their styles.
import sys

import fraktur
import glyph_info
import greek
import letters
import metrics
import opentype_math
import script
import symbols
import ttf
import variants
from pen import Drawing, Nib, Style

# the nib of the upright text: its width along a stem and along a hairline
ROMAN = Nib(letters.STEM, letters.HAIR)
# the lean of italic, x per unit of y
LEAN = 0.25
# the advance of a monospace glyph
MONO = 525
# the place of a letter in a math alphabet's run, and the Letterlike Symbols character that stands for it
HOLES = {
    0x1D455: 0x210E, 0x1D49D: 0x212C, 0x1D4A0: 0x2130, 0x1D4A1: 0x2131, 0x1D4A3: 0x210B, 0x1D4A4: 0x2110,
    0x1D4A7: 0x2112, 0x1D4A8: 0x2133, 0x1D4AD: 0x211B, 0x1D4BA: 0x212F, 0x1D4BC: 0x210A, 0x1D4C4: 0x2134,
    0x1D506: 0x212D, 0x1D50B: 0x210C, 0x1D50C: 0x2111, 0x1D515: 0x211C, 0x1D51D: 0x2128, 0x1D53A: 0x2102,
    0x1D53F: 0x210D, 0x1D545: 0x2115, 0x1D547: 0x2119, 0x1D548: 0x211A, 0x1D549: 0x211D, 0x1D551: 0x2124,
}


def contours_of(skeleton, form_kind, nib, style):
    """The contours of a skeleton in a form and a style."""
    drawing = Drawing(style)
    letter = letters.Letter(drawing, letters.Form(form_kind, nib))
    skeleton(letter)
    letter.finish()
    return drawing.contours


def ink_ends(contours):
    """The left end and the right end of the ink of `contours`."""
    xs = [x for contour in contours for x, _, _ in contour]
    return min(xs), max(xs)


def upright_of(style, across, moved):
    """`style` with no lean, its points made `across` times as wide and then moved right by `moved`."""
    return Style(0.0, style.thick, style.thin, style.even, style.scale * across, style.shift * across + moved)


def fitted(advance, skeleton, form_kind, nib, style):
    """`style` with its points moved across so that the ink of the upright glyph keeps half a unit clear of each
    side of `advance`. Ink that is too wide for that room narrows to fit and centers. The ink of a stroke stays as
    wide as its nib, and for that reason the narrow factor comes from two trial draws. The lean of italic then
    applies to the points that fit."""
    clear = 0.5 * letters.UNIT
    room = advance - 2.0 * clear
    contours = contours_of(skeleton, form_kind, nib, upright_of(style, 1.0, 0.0))
    if not contours:
        return style
    left, right = ink_ends(contours)
    across = 1.0
    if right - left > room:
        # The ink is a part that scales and a part of the nib's width that does not. Two widths give both parts
        trial = room / (right - left)
        trial_left, trial_right = ink_ends(contours_of(skeleton, form_kind, nib, upright_of(style, trial, 0.0)))
        scaled = ((right - left) - (trial_right - trial_left)) / (1.0 - trial)
        across = (room - ((right - left) - scaled)) / scaled if scaled > 0.0 else trial
        left, right = ink_ends(contours_of(skeleton, form_kind, nib, upright_of(style, across, 0.0)))
        moved = 0.5 * (advance - (right - left)) - left
    elif left < clear:
        moved = clear - left
    elif right > advance - clear:
        moved = (advance - clear) - right
    else:
        return style
    return Style(style.lean, style.thick, style.thin, style.even, style.scale * across, style.shift * across + moved)


def drawn(name, codes, advance, skeleton, form_kind, nib, style):
    """The glyph of a skeleton in a form and a style, fit across its advance."""
    style = fitted(advance, skeleton, form_kind, nib, style)
    glyph = ttf.Glyph(name, codes, advance, contours_of(skeleton, form_kind, nib, style))
    glyph.lean = style.lean
    return glyph


def alphabet(name, latin, digit, form_kind, nib, style_of, source=letters):
    """The glyphs of one math alphabet: its Latin letters from `latin` and its digits from `digit`, 0 for none.
    `style_of` gives the style of a skeleton of an advance. `source` holds the skeletons of the letters."""
    glyphs = []
    runs = [(source.CAPITALS, latin, "capital"), (source.SMALLS, latin + 26 if latin else 0, "small")]
    runs.append((letters.DIGITS, digit, "digit"))
    for skeletons, first, kind in runs:
        if not first:
            continue
        for at, (advance, skeleton) in enumerate(skeletons):
            code = first + at
            style = style_of(advance)
            width = MONO if style.scale != 1.0 or style.shift != 0.0 else advance
            # the capitals and the digits of italic keep their serifs, and only its small letters take hooks
            kind_drawn = "serif" if (form_kind == "hook" and kind != "small") else form_kind
            glyphs.append(drawn("%s-%s-%d" % (name, kind, at), [code], width, skeleton, kind_drawn, nib, style))
    return glyphs


def greek_run(name, codes, form_kind, nib, style):
    """The glyphs of one Greek run: its capitals, the nabla, its small letters and the letters after them, each at
    its character of `codes`, in the order of a run of the math alphabets."""
    skeletons = greek.CAPITALS + [greek.NABLA] + greek.SMALLS + greek.EXTRAS
    glyphs = []
    for at, ((advance, skeleton), code) in enumerate(zip(skeletons, codes)):
        kind_drawn = "serif" if (form_kind == "hook" and at <= 25) else form_kind
        glyphs.append(drawn("%s-greek-%d" % (name, at), [code], advance, skeleton, kind_drawn, nib, style))
    return glyphs


def mono_style(advance):
    """The style that fits a skeleton of `advance` into a monospace cell, centered, narrowed where it is wide."""
    scale = min(1.0, 0.86 * MONO / advance)
    return Style(scale=scale, shift=0.5 * (MONO - scale * advance), even=True)


def math_info(glyphs):
    """The MATH table of `glyphs` and the rows of its C tables. A glyph that leans, and an integral, has an italic
    correction. A glyph that leans has kerns. A size past a symbol's own and each piece are extended shapes. A size
    that grows up measures its ink's height, and one that grows across its advance. A piece measures likewise, and its
    connectors are at most its length."""
    index = {code: at for at, glyph in enumerate(glyphs) for code in glyph.codes}
    by_code = {code: glyph for glyph in glyphs for code in glyph.codes}
    integrals = {code for row in variants.VERTICAL if row[0] in INTEGRALS for code in row[1]}
    extended = set()
    for rows in (variants.VERTICAL, variants.HORIZONTAL):
        for _, sizes, pieces in rows:
            extended.update(sizes[1:])
            extended.update(piece[0] for piece in pieces)
    italics = {}
    accents = {}
    kerns = {}
    kern_rows = []
    rows = []
    for glyph in glyphs:
        for code in glyph.codes:
            slanted = glyph.lean > 0.0 or code in integrals
            ic = glyph_info.italic(glyph, slanted)
            accent = glyph_info.accent(glyph)
            _, foot, _, top = glyph.box()
            rows.append((code, glyph.advance, top, foot, ic, accent, 1 if code in extended else 0))
            if ic != 0:
                italics[index[code]] = ic
            if glyph.contours and (glyph.lean > 0.0 or abs(accent - glyph.advance // 2) > 2):
                accents[index[code]] = accent
            if glyph.contours and glyph.lean > 0.0:
                corners = glyph_info.kerns(glyph, ic)
                kerns[index[code]] = corners
                kern_rows.append((code, corners))

    def length(code, vertical):
        _, foot, _, top = by_code[code].box()
        return top - foot if vertical else by_code[code].advance

    constructions = []
    tables = ({}, {})
    for vertical, source in ((1, variants.VERTICAL), (0, variants.HORIZONTAL)):
        for code, sizes, pieces in source:
            size_rows = [(size, length(size, vertical)) for size in sizes]
            piece_rows = []
            for piece, start, end, extender in pieces:
                full = length(piece, vertical)
                piece_rows.append((piece, min(start, full), min(end, full), full, extender))
            constructions.append((code, vertical, size_rows, piece_rows))
            tables[vertical][index[code]] = ([(index[size], measure) for size, measure in size_rows],
                                             [(index[piece], start, end, full, extender)
                                              for piece, start, end, full, extender in piece_rows])
    table = opentype_math.table(italics, accents, [index[code] for code in extended], kerns, tables[1], tables[0])
    return {"table": table, "rows": rows, "kerns": kern_rows, "constructions": constructions}


# the integrals, whose scripts stand apart by their italic correction
INTEGRALS = (0x222B, 0x222E)


def main():
    out = sys.argv[1]
    glyphs = [ttf.Glyph("notdef", [], 500, []), ttf.Glyph("space", [0x20], 333, [])]
    upright = Style()
    glyphs += alphabet("upright", 0x41, 0x30, "serif", ROMAN, lambda advance: upright)
    for glyph in glyphs:
        if glyph.name.startswith("upright-small"):
            glyph.codes = [0x61 + int(glyph.name.rsplit("-", 1)[1])]
    sans = Nib(70, 70)
    styles = [
        ("italic", 0x1D434, 0, "hook", ROMAN, Style(lean=LEAN)),
        ("bold", 0x1D400, 0x1D7CE, "serif", ROMAN, Style(thick=1.5, thin=1.4)),
        ("bold-italic", 0x1D468, 0, "hook", ROMAN, Style(lean=LEAN, thick=1.5, thin=1.4)),
        ("double-struck", 0x1D538, 0x1D7D8, "double", Nib(30, 30), Style(even=True)),
        ("sans", 0x1D5A0, 0x1D7E2, "none", sans, Style(even=True)),
        ("sans-bold", 0x1D5D4, 0x1D7EC, "none", sans, Style(thick=1.6, thin=1.6, even=True)),
        ("sans-italic", 0x1D608, 0, "none", sans, Style(lean=0.2, even=True)),
        ("sans-bold-italic", 0x1D63C, 0, "none", sans, Style(lean=0.2, thick=1.6, thin=1.6, even=True)),
    ]
    for name, latin, digit, form_kind, nib, style in styles:
        glyphs += alphabet(name, latin, digit, form_kind, nib, lambda advance, style=style: style)
    glyphs += alphabet("monospace", 0x1D670, 0x1D7F6, "none", Nib(64, 64), mono_style)
    hands = [
        ("script", 0x1D49C, Nib(70, 18), Style(), script),
        ("bold-script", 0x1D4D0, Nib(70, 18), Style(thick=1.5, thin=1.8), script),
        ("fraktur", 0x1D504, Nib(80, 22, "flat"), Style(), fraktur),
        ("bold-fraktur", 0x1D56C, Nib(80, 22, "flat"), Style(thick=1.45, thin=1.6), fraktur),
    ]
    for name, latin, nib, style, source in hands:
        glyphs += alphabet(name, latin, 0, "none", nib, lambda advance, style=style: style, source)
    upright_greek = greek.UPRIGHT_CAPITALS + [0x2207] + greek.UPRIGHT_SMALLS + greek.UPRIGHT_EXTRAS
    glyphs += greek_run("upright", upright_greek, "serif", ROMAN, upright)
    greek_styles = [
        ("italic", 0x1D6E2, "hook", ROMAN, Style(lean=LEAN)),
        ("bold", 0x1D6A8, "serif", ROMAN, Style(thick=1.5, thin=1.4)),
        ("bold-italic", 0x1D71C, "hook", ROMAN, Style(lean=LEAN, thick=1.5, thin=1.4)),
        ("sans-bold", 0x1D756, "none", sans, Style(thick=1.6, thin=1.6, even=True)),
        ("sans-bold-italic", 0x1D790, "none", sans, Style(lean=0.2, thick=1.6, thin=1.6, even=True)),
    ]
    for name, first, form_kind, nib, style in greek_styles:
        glyphs += greek_run(name, [first + at for at in range(58)], form_kind, nib, style)
    # a letter that Unicode keeps in the Letterlike Symbols block is at that character, and its place in the run
    # holds no character
    for glyph in glyphs:
        glyph.codes = [HOLES.get(code, code) for code in glyph.codes]
    taken = {code for glyph in glyphs for code in glyph.codes}
    for code in sorted(symbols.SYMBOLS):
        if code in taken:
            continue
        advance, draw = symbols.SYMBOLS[code]
        drawing = Drawing(upright)
        draw(drawing)
        glyphs.append(ttf.Glyph("symbol-%04X" % code, [code], advance, drawing.contours))
    # the sizes and the pieces of the symbols that grow
    for code, advance, draw in variants.GLYPHS:
        drawing = Drawing(variants.STYLES.get(code, upright))
        draw(drawing)
        glyphs.append(ttf.Glyph("variant-%04X" % code, [code], advance, drawing.contours))
    info = math_info(glyphs)
    ttf.written(out, glyphs, "Orior Math", "Regular", 900, 250, letters.X, letters.CAP, {b"MATH": info["table"]})
    print("%s: %d glyphs" % (out, len(glyphs)))
    if len(sys.argv) > 2:
        folder = sys.argv[2]
        metrics.written(folder + "/latex_metrics.h", folder + "/latex_metrics.c", info["rows"], letters.X,
                        opentype_math.CONSTANTS, variants.MIN_CONNECTOR_OVERLAP, info["kerns"], info["constructions"])
        print("%s: the measures of the glyphs and the MATH table" % folder)


main()
