// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// latex_metrics.h: the measures of each character of the math face, ui/fonts/orior_math.ttf, and its MATH table. They
// come from the same run of utils/font/math_ttf that writes the face, and the face and the tables change together
// (latex_metrics.c)
#ifndef CLI_LATEX_METRICS_H
#define CLI_LATEX_METRICS_H

// the units of the face's em, the rows of the table of measures, and the face's x-height
#define CLI_LATEX_EM 1000u
#define CLI_LATEX_METRICS 1489u
#define CLI_LATEX_X_HEIGHT 430

// The constants of the face's MATH table, in the face's units. The two script sizes and the raise of a radical's
// degree are in percent
#define CLI_LATEX_SCRIPT_PERCENT_SCALE_DOWN 80
#define CLI_LATEX_SCRIPT_SCRIPT_PERCENT_SCALE_DOWN 60
#define CLI_LATEX_DELIMITED_SUB_FORMULA_MIN_HEIGHT 1300
#define CLI_LATEX_DISPLAY_OPERATOR_MIN_HEIGHT 1400
#define CLI_LATEX_MATH_LEADING 150
#define CLI_LATEX_AXIS_HEIGHT 250
#define CLI_LATEX_ACCENT_BASE_HEIGHT 430
#define CLI_LATEX_FLATTENED_ACCENT_BASE_HEIGHT 683
#define CLI_LATEX_SUBSCRIPT_SHIFT_DOWN 150
#define CLI_LATEX_SUBSCRIPT_TOP_MAX 344
#define CLI_LATEX_SUBSCRIPT_BASELINE_DROP_MIN 50
#define CLI_LATEX_SUPERSCRIPT_SHIFT_UP 363
#define CLI_LATEX_SUPERSCRIPT_SHIFT_UP_CRAMPED 289
#define CLI_LATEX_SUPERSCRIPT_BOTTOM_MIN 108
#define CLI_LATEX_SUPERSCRIPT_BASELINE_DROP_MAX 386
#define CLI_LATEX_SUB_SUPERSCRIPT_GAP_MIN 160
#define CLI_LATEX_SUPERSCRIPT_BOTTOM_MAX_WITH_SUBSCRIPT 344
#define CLI_LATEX_SPACE_AFTER_SCRIPT 50
#define CLI_LATEX_UPPER_LIMIT_GAP_MIN 111
#define CLI_LATEX_UPPER_LIMIT_BASELINE_RISE_MIN 200
#define CLI_LATEX_LOWER_LIMIT_GAP_MIN 167
#define CLI_LATEX_LOWER_LIMIT_BASELINE_DROP_MIN 600
#define CLI_LATEX_STACK_TOP_SHIFT_UP 444
#define CLI_LATEX_STACK_TOP_DISPLAY_STYLE_SHIFT_UP 677
#define CLI_LATEX_STACK_BOTTOM_SHIFT_DOWN 345
#define CLI_LATEX_STACK_BOTTOM_DISPLAY_STYLE_SHIFT_DOWN 686
#define CLI_LATEX_STACK_GAP_MIN 120
#define CLI_LATEX_STACK_DISPLAY_STYLE_GAP_MIN 280
#define CLI_LATEX_STRETCH_STACK_TOP_SHIFT_UP 200
#define CLI_LATEX_STRETCH_STACK_BOTTOM_SHIFT_DOWN 600
#define CLI_LATEX_STRETCH_STACK_GAP_ABOVE_MIN 111
#define CLI_LATEX_STRETCH_STACK_GAP_BELOW_MIN 167
#define CLI_LATEX_FRACTION_NUMERATOR_SHIFT_UP 394
#define CLI_LATEX_FRACTION_NUMERATOR_DISPLAY_STYLE_SHIFT_UP 677
#define CLI_LATEX_FRACTION_DENOMINATOR_SHIFT_DOWN 345
#define CLI_LATEX_FRACTION_DENOMINATOR_DISPLAY_STYLE_SHIFT_DOWN 686
#define CLI_LATEX_FRACTION_NUMERATOR_GAP_MIN 40
#define CLI_LATEX_FRACTION_NUM_DISPLAY_STYLE_GAP_MIN 120
#define CLI_LATEX_FRACTION_RULE_THICKNESS 40
#define CLI_LATEX_FRACTION_DENOMINATOR_GAP_MIN 40
#define CLI_LATEX_FRACTION_DENOM_DISPLAY_STYLE_GAP_MIN 120
#define CLI_LATEX_SKEWED_FRACTION_HORIZONTAL_GAP 350
#define CLI_LATEX_SKEWED_FRACTION_VERTICAL_GAP 96
#define CLI_LATEX_OVERBAR_VERTICAL_GAP 120
#define CLI_LATEX_OVERBAR_RULE_THICKNESS 40
#define CLI_LATEX_OVERBAR_EXTRA_ASCENDER 40
#define CLI_LATEX_UNDERBAR_VERTICAL_GAP 120
#define CLI_LATEX_UNDERBAR_RULE_THICKNESS 40
#define CLI_LATEX_UNDERBAR_EXTRA_DESCENDER 40
#define CLI_LATEX_RADICAL_VERTICAL_GAP 50
#define CLI_LATEX_RADICAL_DISPLAY_STYLE_VERTICAL_GAP 148
#define CLI_LATEX_RADICAL_RULE_THICKNESS 40
#define CLI_LATEX_RADICAL_EXTRA_ASCENDER 40
#define CLI_LATEX_RADICAL_KERN_BEFORE_DEGREE 278
#define CLI_LATEX_RADICAL_KERN_AFTER_DEGREE -556
#define CLI_LATEX_RADICAL_DEGREE_BOTTOM_RAISE_PERCENT 60

// the least overlap of two pieces of a construction
#define CLI_LATEX_MIN_CONNECTOR_OVERLAP 20

// the rows of the kerns, of the constructions, of their sizes and of their pieces
#define CLI_LATEX_KERNS 382u
#define CLI_LATEX_CONSTRUCTIONS 50u
#define CLI_LATEX_VARIANTS 158u
#define CLI_LATEX_PARTS 82u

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
