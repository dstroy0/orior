// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// latex_internal.h: the parts that the files of the LaTeX preview share. That is the run of one layout, with its
// expanded text, its placed glyphs and rules, and its labels. Also the reads of the text that each file makes, the
// measures of a character, and the calls of the expansion and of the math
#ifndef CLI_LATEX_INTERNAL_H
#define CLI_LATEX_INTERNAL_H
#include "latex_faces.h"
#include "latex_metrics.h"
#include "latex_symbols.h"
#include "preview_latex.h"

#include "../../../includes/utf8/utf8.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"

// the byte that the expansion writes before the newline that a comment ends. The layout counts the line and sets no
// space for it
#define LATEX_JOIN '\x1f'

// An item's places and sizes are in tenths of a TeX point, the unit of the page. The layout's places are in thousandths
// of that unit. LATEX_BODY is ten points in that unit, the length that the layout reads a point, an inch or a
// millimetre against
#define LATEX_MILLI 1000
#define LATEX_BODY 100u

// the bounds of the tables: the glyphs and rules placed on a line at once, the bytes of a name and of a label's number,
// the labels, the macros, how deep an expansion or a formula goes, and the arguments of a macro
#define LATEX_PLACED 8192u
#define LATEX_NAME 48u
#define LATEX_NUMBER 24u
#define LATEX_LABELS 1024u
#define LATEX_MACROS 512u
#define LATEX_DEPTH 32u
#define LATEX_ARGS 9u
// the bytes of a needle of \begin{name} or \end{name}. A search reads its needle a word at a time, so the array holds
// eight bytes past the bytes it gives the search
#define LATEX_NEEDLE (LATEX_NAME + 24u)
// no place, and no character
#define LATEX_NONE 0xffffffffu

// the styles of math, as TeX names them: display, text, script and scriptscript
#define LATEX_DISPLAY 0u
#define LATEX_TEXT 1u
#define LATEX_SCRIPT 2u
#define LATEX_SCRIPTSCRIPT 3u

// the alphabets, each its row of g_cli_latex_alphabets
#define LATEX_UPRIGHT 0u
#define LATEX_ITALIC 1u
#define LATEX_BOLD 2u
#define LATEX_BOLD_ITALIC 3u
#define LATEX_SCRIPT_LETTERS 4u
#define LATEX_BOLD_SCRIPT 5u
#define LATEX_FRAKTUR 6u
#define LATEX_BOLD_FRAKTUR 7u
#define LATEX_DOUBLE_STRUCK 8u
#define LATEX_SANS 9u
#define LATEX_SANS_BOLD 10u
#define LATEX_SANS_ITALIC 11u
#define LATEX_SANS_BOLD_ITALIC 12u
#define LATEX_MONOSPACE 13u
// the alphabet that math takes for its letters by default: Latin and small Greek italic, capital Greek upright
#define LATEX_MATH_DEFAULT 14u

// One glyph or rule placed in a box: its character, 0 for a rule, and the glyph's em in pixels. Then its left, and
// the baseline of a glyph or the foot of a rule, from the box's left and baseline, up positive. Then a glyph's advance
// or a rule's width, and a rule's height. Then its color role, and the address of the link it is in. Last, the face of
// the window that draws a glyph of the text, LATEX_FACE_SANS or LATEX_FACE_CODE, and its CLI_PREVIEW_BOLD and
// CLI_PREVIEW_ITALIC flags. A glyph with face 0 is in the math face. All places are in thousandths of a pixel
typedef struct
{
    unsigned int code;
    unsigned int size;
    int x;
    int y;
    int width;
    int height;
    unsigned int role;
    unsigned int link;
    unsigned int link_length;
    unsigned int face;
    unsigned int flags;
} LatexPlaced;

// the faces of the window that set the text: the interface's text faces and the code faces
#define LATEX_FACE_MATH 0u
#define LATEX_FACE_SANS 1u
#define LATEX_FACE_CODE 2u

// A box: its width, and how far it goes above and below its baseline, in thousandths of a pixel
typedef struct
{
    int width;
    int height;
    int depth;
} LatexBox;

// One label: its key, and the number that a \ref of it sets
typedef struct
{
    char key[LATEX_NAME];
    char value[LATEX_NUMBER];
} LatexLabel;

// The run of one layout. It holds the expanded text and its bytes, and the pass: whether it writes, and whether it
// reads the labels. Then the glyphs and rules placed on the line now and how many. Then the labels and how many, sorted
// once the first pass ends. Last, the number that a \label takes now
typedef struct
{
    const char *text;
    unsigned int length;
    int writing;
    int recording;
    LatexPlaced placed[LATEX_PLACED];
    unsigned int placed_count;
    LatexLabel label[LATEX_LABELS];
    unsigned int labels;
    char number[LATEX_NUMBER];
} LatexRun;

extern LatexRun g_cli_latex;

// The reads of the expanded text and the calls the files share (preview_latex.c):
//   - the measures of the character `code`, NULL where the face has none. A search by halves finds it.
//   - the advance of `code` at an em of `size` pixels, in thousandths of a pixel. A character the face lacks takes
//     half an em.
//   - the character of the ASCII letter or digit, or the Greek letter, `code` in the alphabet `alphabet`.
//   - the place past a command's name that starts at `at`: past its letters, or past its one other byte.
//   - the place of the brace that closes the group whose brace opens at `at`, `to` where none closes it.
//   - the place of the bracket that closes the option whose bracket opens at `at`, `to` where none closes it.
//   - the place past the spaces, tabs, joins and one newline from `at`.
//   - the glyph or rule `placed` put after the placed ones: 1, or 0 where the table is full.
//   - the label `key` of `length` bytes read with the number now, in the first pass alone.
//   - the number of the label `key`, NULL where the first pass read none.
//   - the character and the class of the symbol named `name` of `length` bytes, 0 where none is.
const CliLatexMetric *latex_metric(unsigned int code);
int latex_advance(unsigned int code, unsigned int size);
unsigned int latex_letter_code(unsigned int code, unsigned int alphabet);
unsigned int latex_name_end(unsigned int at, unsigned int to);
unsigned int latex_group_end(unsigned int at, unsigned int to);
unsigned int latex_bracket_end(unsigned int at, unsigned int to);
unsigned int latex_blank_end(unsigned int at, unsigned int to);
int latex_placed_put(const LatexPlaced *placed);
void latex_label_put(const char *key, unsigned int length);
const char *latex_label_value(const char *key, unsigned int length);
unsigned int latex_symbol(const char *name, unsigned int length, unsigned int *kind);

// The macros of `length` bytes of `text`, each \newcommand, \renewcommand, \providecommand, \def, \let,
// \DeclareMathOperator and \newenvironment read once and sorted by name. Then the text with each of those macros
// expanded into `out`, NULL to count alone, and its definitions taken out. Each newline of the text stays where it
// was, and a comment ends in LATEX_JOIN and its newline. Returns the bytes of the expanded text (latex_expand.c)
void latex_definitions_read(const char *text, unsigned int length);
unsigned long long latex_expanded(const char *text, unsigned int length, char *out);
// The body of the macro named by `length` bytes of `name`, as the source text writes it, with its bytes into
// `length_out`. NULL where the text defines no such macro (latex_expand.c)
const char *latex_macro_body(const char *name, unsigned int length, unsigned int *length_out);

// how a display reads its formula: one formula, rows split at \\ each centered, or rows split at \\ with their cells
// split at & and set in pairs, right then left
#define LATEX_ROWS_NONE 0u
#define LATEX_ROWS_GATHER 1u
#define LATEX_ROWS_ALIGN 2u

// A place where a line may break inside a formula, after a relation or a binary atom at its top level: the end of the
// atom, the start of the atom after it, and TeX's penalty for the break. Places are as the placed glyphs hold them
typedef struct
{
    int end;
    int next;
    int penalty;
} LatexBreak;

// The formula of the expanded text from `from` to before `to`, set in the style `style` at an em of `size` pixels and
// read as `rows_kind` names. Its glyphs and rules go after the placed ones, from `x` on, in the role `role`. Its box
// goes into `box_out`. For rows, the baseline of each row from the first's goes into `baselines_out`, at max
// `baselines_capacity` of them, and how many into `rows_out`. For one formula, the places where a line may break go
// into `breaks_out`, at max `breaks_capacity` of them, and how many into `breaks_count_out`. 1, or 0 where the placed
// table fills (latex_math.c)
typedef struct
{
    unsigned int from;
    unsigned int to;
    unsigned int style;
    unsigned int size;
    int x;
    unsigned int role;
    unsigned int rows_kind;
    LatexBox *box_out;
    int *baselines_out;
    unsigned int baselines_capacity;
    unsigned int *rows_out;
    LatexBreak *breaks_out;
    unsigned int breaks_capacity;
    unsigned int *breaks_count_out;
} LatexMathCfg;
int latex_math_set(const LatexMathCfg *args);

// The rows of the text from `from` to before `to` split at each \\ outside a group and an environment, or its cells
// split at each & where `cells` is 1. Each range goes into `ranges_out`, at max `capacity` of them. Returns how many
// (latex_math.c)
unsigned int latex_rows(unsigned int from, unsigned int to, unsigned int (*ranges_out)[2], unsigned int capacity,
                        int cells);

#endif
