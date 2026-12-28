# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
"""opentype_math.py: the MATH table of the math font, version 1.0 of the OpenType specification. It holds the
MathConstants. It holds the MathGlyphInfo with its italic corrections, its accent places, its extended shapes and its
kerns. It holds the MathVariants with the sizes and the pieces of the symbols that grow. CONSTANTS holds the constants
in the order of the table, each its name and its value. A value is in font units, or in percent for the first two and
the last.

The constants follow the measures of Computer Modern that the symbols take, by the names of the TeXbook's Appendix G.
The shifts of a fraction's parts are num1, num2, num3, denom1 and denom2. The shifts of the scripts are sup2, sup3 and
sub1, and their drops sup_drop and sub_drop. The gaps of the limits are big_op_spacing1 to big_op_spacing4. The gaps of
the rules are a multiple of the rule's thickness. The scripts take the sizes of the math face that LaTeX reads, 80 and
60 percent."""

import struct

import letters
import symbols
import variants

RULE = int(symbols.RULE.thick)
X = letters.X

CONSTANTS = [
    ("ScriptPercentScaleDown", 80),
    ("ScriptScriptPercentScaleDown", 60),
    ("DelimitedSubFormulaMinHeight", 1300),
    ("DisplayOperatorMinHeight", 1400),
    ("MathLeading", 150),
    ("AxisHeight", symbols.AXIS),
    ("AccentBaseHeight", X),
    ("FlattenedAccentBaseHeight", letters.CAP),
    ("SubscriptShiftDown", 150),
    ("SubscriptTopMax", (4 * X) // 5),
    ("SubscriptBaselineDropMin", 50),
    ("SuperscriptShiftUp", 363),
    ("SuperscriptShiftUpCramped", 289),
    ("SuperscriptBottomMin", (X + 2) // 4),
    ("SuperscriptBaselineDropMax", 386),
    ("SubSuperscriptGapMin", 4 * RULE),
    ("SuperscriptBottomMaxWithSubscript", (4 * X) // 5),
    ("SpaceAfterScript", 50),
    ("UpperLimitGapMin", 111),
    ("UpperLimitBaselineRiseMin", 200),
    ("LowerLimitGapMin", 167),
    ("LowerLimitBaselineDropMin", 600),
    ("StackTopShiftUp", 444),
    ("StackTopDisplayStyleShiftUp", 677),
    ("StackBottomShiftDown", 345),
    ("StackBottomDisplayStyleShiftDown", 686),
    ("StackGapMin", 3 * RULE),
    ("StackDisplayStyleGapMin", 7 * RULE),
    ("StretchStackTopShiftUp", 200),
    ("StretchStackBottomShiftDown", 600),
    ("StretchStackGapAboveMin", 111),
    ("StretchStackGapBelowMin", 167),
    ("FractionNumeratorShiftUp", 394),
    ("FractionNumeratorDisplayStyleShiftUp", 677),
    ("FractionDenominatorShiftDown", 345),
    ("FractionDenominatorDisplayStyleShiftDown", 686),
    ("FractionNumeratorGapMin", RULE),
    ("FractionNumDisplayStyleGapMin", 3 * RULE),
    ("FractionRuleThickness", RULE),
    ("FractionDenominatorGapMin", RULE),
    ("FractionDenomDisplayStyleGapMin", 3 * RULE),
    ("SkewedFractionHorizontalGap", 350),
    ("SkewedFractionVerticalGap", 96),
    ("OverbarVerticalGap", 3 * RULE),
    ("OverbarRuleThickness", RULE),
    ("OverbarExtraAscender", RULE),
    ("UnderbarVerticalGap", 3 * RULE),
    ("UnderbarRuleThickness", RULE),
    ("UnderbarExtraDescender", RULE),
    ("RadicalVerticalGap", RULE + RULE // 4),
    ("RadicalDisplayStyleVerticalGap", RULE + (X + 2) // 4),
    ("RadicalRuleThickness", RULE),
    ("RadicalExtraAscender", RULE),
    ("RadicalKernBeforeDegree", 278),
    ("RadicalKernAfterDegree", -556),
    ("RadicalDegreeBottomRaisePercent", 60),
]

# the flag of a piece that repeats
EXTENDER = 0x0001


def _value(value):
    """A MathValueRecord: the value and no device table."""
    return struct.pack(">hH", int(value), 0)


def _coverage(glyphs):
    """A Coverage table of format 1 for `glyphs`, sorted."""
    return struct.pack(">HH", 1, len(glyphs)) + struct.pack(">%dH" % len(glyphs), *glyphs)


def _checked(offset):
    if offset > 0xFFFF:
        raise ValueError("a MATH offset of %d passes 16 bits" % offset)
    return offset


def _constants():
    out = b""
    for at, (_, value) in enumerate(CONSTANTS):
        if at < 2 or at == len(CONSTANTS) - 1:
            out += struct.pack(">h", value)
        elif at < 4:
            out += struct.pack(">H", value)
        else:
            out += _value(value)
    return out


def _values_by_glyph(values):
    """A subtable of a coverage and a value for each glyph of it, as the italic corrections and the accent places are.
    Its coverage comes after its values."""
    glyphs = sorted(values)
    head_length = 4 + 4 * len(glyphs)
    return struct.pack(">HH", head_length, len(glyphs)) + b"".join(_value(values[g]) for g in glyphs) + _coverage(glyphs)


def _kern(heights, kerns):
    return struct.pack(">H", len(heights)) + b"".join(_value(h) for h in heights) + b"".join(_value(k) for k in kerns)


def _kern_info(kerns):
    """The MathKernInfo: its coverage, a record of four offsets for each glyph, then each MathKern once."""
    glyphs = sorted(kerns)
    head_length = 4 + 8 * len(glyphs)
    coverage = _coverage(glyphs)
    tables = b""
    seen = {}
    records = b""
    for glyph in glyphs:
        offsets = []
        for heights, values in kerns[glyph]:
            made = _kern(heights, values)
            if made not in seen:
                seen[made] = head_length + len(coverage) + len(tables)
                tables += made
            offsets.append(_checked(seen[made]))
        records += struct.pack(">4H", *offsets)
    return struct.pack(">HH", head_length, len(glyphs)) + records + coverage + tables


def _glyph_info(italics, accents, extended, kerns):
    parts = [_values_by_glyph(italics), _values_by_glyph(accents), _coverage(sorted(extended)), _kern_info(kerns)]
    offset = 8
    offsets = []
    for part in parts:
        offsets.append(_checked(offset))
        offset += len(part)
    return struct.pack(">4H", *offsets) + b"".join(parts)


def _construction(sizes, pieces):
    """A MathGlyphConstruction: its sizes, each its glyph and its measure, and its GlyphAssembly where it has pieces.
    The assembly follows the sizes."""
    head = 4 + 4 * len(sizes)
    out = b"".join(struct.pack(">HH", glyph, measure) for glyph, measure in sizes)
    assembly = b""
    if pieces:
        assembly = _value(0) + struct.pack(">H", len(pieces))
        for glyph, start, end, full, extender in pieces:
            assembly += struct.pack(">HHHHH", glyph, start, end, full, EXTENDER if extender else 0)
    return struct.pack(">HH", head if pieces else 0, len(sizes)) + out + assembly


def _variants(vertical, horizontal):
    """The MathVariants. The least overlap of two pieces comes first. Then come the coverages and the constructions of
    the symbols that grow up, and of those that grow across. Each construction is in the order of its coverage."""
    vertical_glyphs = sorted(vertical)
    horizontal_glyphs = sorted(horizontal)
    head = 10 + 2 * (len(vertical_glyphs) + len(horizontal_glyphs))
    body = b""
    vertical_coverage = head
    body += _coverage(vertical_glyphs)
    horizontal_coverage = head + len(body)
    body += _coverage(horizontal_glyphs)
    offsets = []
    for table, glyphs in ((vertical, vertical_glyphs), (horizontal, horizontal_glyphs)):
        for glyph in glyphs:
            offsets.append(_checked(head + len(body)))
            body += _construction(*table[glyph])
    out = struct.pack(">HHHHH", variants.MIN_CONNECTOR_OVERLAP, vertical_coverage, horizontal_coverage, len(vertical_glyphs),
                      len(horizontal_glyphs))
    return out + struct.pack(">%dH" % len(offsets), *offsets) + body


def table(italics, accents, extended, kerns, vertical, horizontal):
    """The MATH table. `italics` and `accents` map a glyph to its value, and `extended` is the glyphs of extended
    shape. `kerns` maps a glyph to its four corners, each its heights and its kerns. `vertical` and `horizontal` map a
    glyph to its construction, which is its sizes and its pieces. A size is its glyph and its measure. A piece is its
    glyph, its connectors at its start and its end, its full length and whether it repeats."""
    constants = _constants()
    glyph_info = _glyph_info(italics, accents, extended, kerns)
    variant_table = _variants(vertical, horizontal)
    first = 10
    return (struct.pack(">HHHHH", 1, 0, first, _checked(first + len(constants)),
                        _checked(first + len(constants) + len(glyph_info))) + constants + glyph_info + variant_table)
