# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
"""metrics.py: the measures of the math font's glyphs written as a C table, for the LaTeX preview's layout. Each row
is a character, its advance, and how far its ink goes above and below the baseline, in the font's units. The rows go
in the order of their characters, for a search by halves."""

HEADER = """// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// latex_metrics.h: the measures of each character of the math face, ui/fonts/orior_math.ttf. They come from the same
// run of utils/font/math_ttf that writes the face, and the face and the table change together (latex_metrics.c)
#ifndef CLI_LATEX_METRICS_H
#define CLI_LATEX_METRICS_H

// the units of the face's em, the rows of the table, and the face's x-height, math axis and the thickness of its rule
#define CLI_LATEX_EM %du
#define CLI_LATEX_METRICS %du
#define CLI_LATEX_X_HEIGHT %d
#define CLI_LATEX_AXIS %d
#define CLI_LATEX_RULE %d

// One character of the face: its code, its advance, and the top and the foot of its ink from the baseline, up positive.
// All are in the face's units
typedef struct
{
    unsigned int code;
    int advance;
    int top;
    int foot;
} CliLatexMetric;

// the characters in the order of their codes, for a search by halves
extern const CliLatexMetric g_cli_latex_metrics[CLI_LATEX_METRICS];

#endif
"""

SOURCE_HEAD = """// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// latex_metrics.c: the table of latex_metrics.h
#include "latex_metrics.h"

const CliLatexMetric g_cli_latex_metrics[CLI_LATEX_METRICS] = {
"""


def written(header_path, source_path, glyphs, em, x_height, axis, rule):
    """The table of the glyphs that have a character, written to the two files with LF ends."""
    rows = []
    for glyph in glyphs:
        ys = [y for contour in glyph.contours for _, y, _ in contour]
        top = int(round(max(ys))) if ys else 0
        foot = int(round(min(ys))) if ys else 0
        for code in glyph.codes:
            rows.append((code, glyph.advance, top, foot))
    rows.sort()
    with open(header_path, "w", encoding="utf-8", newline="\n") as out:
        out.write(HEADER % (em, len(rows), x_height, axis, rule))
    with open(source_path, "w", encoding="utf-8", newline="\n") as out:
        out.write(SOURCE_HEAD)
        for code, advance, top, foot in rows:
            out.write("    {0x%04Xu, %d, %d, %d},\n" % (code, advance, top, foot))
        out.write("};\n")
