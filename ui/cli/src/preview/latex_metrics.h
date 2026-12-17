// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// latex_metrics.h: the measures of each character of the math face, ui/fonts/orior_math.ttf. They come from the same
// run of utils/font/math_ttf that writes the face, and the face and the table change together (latex_metrics.c)
#ifndef CLI_LATEX_METRICS_H
#define CLI_LATEX_METRICS_H

// the units of the face's em, the rows of the table, and the face's x-height, math axis and the thickness of its rule
#define CLI_LATEX_EM 1000u
#define CLI_LATEX_METRICS 1338u
#define CLI_LATEX_X_HEIGHT 430
#define CLI_LATEX_AXIS 250
#define CLI_LATEX_RULE 40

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
