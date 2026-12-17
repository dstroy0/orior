# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
"""metrics.py: the measures of the math font's glyphs and its MATH table written as C tables, for the LaTeX preview's
layout. Each row of the measures is a character, its advance, and how far its ink goes above and below the baseline.
Then its italic correction, the place across where an accent over it centers, and whether it is an extended shape.
The kerns, the constructions, their sizes and their pieces follow. All are in the font's units. The rows of each
table go in the order of their characters, for a search by halves."""

HEADER = """// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// latex_metrics.h: the measures of each character of the math face, ui/fonts/orior_math.ttf, and its MATH table. They
// come from the same run of utils/font/math_ttf that writes the face, and the face and the tables change together
// (latex_metrics.c)
#ifndef CLI_LATEX_METRICS_H
#define CLI_LATEX_METRICS_H

// the units of the face's em, the rows of the table of measures, and the face's x-height
#define CLI_LATEX_EM %du
#define CLI_LATEX_METRICS %du
#define CLI_LATEX_X_HEIGHT %d

// The constants of the face's MATH table, in the face's units. The two script sizes and the raise of a radical's
// degree are in percent
%s
// the least overlap of two pieces of a construction
#define CLI_LATEX_MIN_CONNECTOR_OVERLAP %d

// the rows of the kerns, of the constructions, of their sizes and of their pieces
#define CLI_LATEX_KERNS %du
#define CLI_LATEX_CONSTRUCTIONS %du
#define CLI_LATEX_VARIANTS %du
#define CLI_LATEX_PARTS %du

// the corners of a glyph's kerns, in the order of the MATH table
#define CLI_LATEX_TOP_RIGHT 0u
#define CLI_LATEX_TOP_LEFT 1u
#define CLI_LATEX_BOTTOM_RIGHT 2u
#define CLI_LATEX_BOTTOM_LEFT 3u

// One character of the face: its code, its advance, and the top and the foot of its ink from the baseline, up
// positive. Then its italic correction, the place across from its origin where an accent over it centers, and 1 where
// it is an extended shape, a size or a piece of a symbol that grows
typedef struct
{
    unsigned int code;
    int advance;
    int top;
    int foot;
    int italic;
    int accent;
    unsigned int extended;
} CliLatexMetric;

// The kerns of a character at its four corners. Each corner has two heights and a kern for each of the three bands
// that they part, from the lowest up
typedef struct
{
    unsigned int code;
    int height[4][2];
    int kern[4][3];
} CliLatexKern;

// The construction of a symbol that grows: its character, and 1 where it grows up and 0 where it grows across. Then
// its first size in g_cli_latex_variants and how many, its own first. Then its first piece in g_cli_latex_parts and
// how many, 0 where it has none
typedef struct
{
    unsigned int code;
    unsigned int vertical;
    unsigned int variant;
    unsigned int variants;
    unsigned int part;
    unsigned int parts;
} CliLatexConstruction;

// One size of a symbol: its character, and its height where it grows up or its advance where it grows across
typedef struct
{
    unsigned int code;
    int measure;
} CliLatexVariant;

// One piece of a construction, from the bottom up or from the left: its character, the length of its connector at
// its start and at its end, its full length, and 1 where it repeats
typedef struct
{
    unsigned int code;
    int start;
    int end;
    int full;
    unsigned int extender;
} CliLatexPart;

// the characters in the order of their codes, the kerns and the constructions likewise, then the sizes and the
// pieces that the constructions name
extern const CliLatexMetric g_cli_latex_metrics[CLI_LATEX_METRICS];
extern const CliLatexKern g_cli_latex_kerns[CLI_LATEX_KERNS];
extern const CliLatexConstruction g_cli_latex_constructions[CLI_LATEX_CONSTRUCTIONS];
extern const CliLatexVariant g_cli_latex_variants[CLI_LATEX_VARIANTS];
extern const CliLatexPart g_cli_latex_parts[CLI_LATEX_PARTS];

#endif
"""

SOURCE_HEAD = """// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// latex_metrics.c: the tables of latex_metrics.h
#include "latex_metrics.h"

"""


def macro(name):
    """The C name of a MATH constant: its words in capitals, parted by underscores."""
    out = ""
    for at, letter in enumerate(name):
        if letter.isupper() and at > 0:
            out += "_"
        out += letter.upper()
    return "CLI_LATEX_" + out


def written(header_path, source_path, rows, x_height, constants, overlap, kerns, constructions):
    """The tables written to the two files with LF ends. `rows` holds each character's measures, `kerns` each kerned
    character's corners, and `constructions` each construction: its character, whether it grows up, its sizes and
    its pieces."""
    rows = sorted(rows)
    kerns = sorted(kerns)
    constructions = sorted(constructions)
    defines = "".join("#define %s %d\n" % (macro(name), value) for name, value in constants)
    variant_rows = []
    part_rows = []
    construction_rows = []
    for code, vertical, sizes, pieces in constructions:
        construction_rows.append((code, vertical, len(variant_rows), len(sizes), len(part_rows), len(pieces)))
        variant_rows.extend(sizes)
        part_rows.extend(pieces)
    with open(header_path, "w", encoding="utf-8", newline="\n") as out:
        out.write(HEADER % (1000, len(rows), x_height, defines, overlap, len(kerns), len(construction_rows),
                            len(variant_rows), len(part_rows)))
    with open(source_path, "w", encoding="utf-8", newline="\n") as out:
        out.write(SOURCE_HEAD)
        out.write("const CliLatexMetric g_cli_latex_metrics[CLI_LATEX_METRICS] = {\n")
        for code, advance, top, foot, italic, accent, extended in rows:
            out.write("    {0x%04Xu, %d, %d, %d, %d, %d, %du},\n" % (code, advance, top, foot, italic, accent, extended))
        out.write("};\n\nconst CliLatexKern g_cli_latex_kerns[CLI_LATEX_KERNS] = {\n")
        for code, corners in kerns:
            heights = ", ".join("{%d, %d}" % tuple(h) for h, _ in corners)
            values = ", ".join("{%d, %d, %d}" % tuple(k) for _, k in corners)
            out.write("    {0x%04Xu, {%s}, {%s}},\n" % (code, heights, values))
        out.write("};\n\nconst CliLatexConstruction g_cli_latex_constructions[CLI_LATEX_CONSTRUCTIONS] = {\n")
        for code, vertical, variant, variants, part, parts in construction_rows:
            out.write("    {0x%04Xu, %du, %du, %du, %du, %du},\n" % (code, vertical, variant, variants, part, parts))
        out.write("};\n\nconst CliLatexVariant g_cli_latex_variants[CLI_LATEX_VARIANTS] = {\n")
        for code, measure in variant_rows:
            out.write("    {0x%04Xu, %d},\n" % (code, measure))
        out.write("};\n\nconst CliLatexPart g_cli_latex_parts[CLI_LATEX_PARTS] = {\n")
        for code, start, end, full, extender in part_rows:
            out.write("    {0x%04Xu, %d, %d, %d, %du},\n" % (code, start, end, full, 1 if extender else 0))
        out.write("};\n")
