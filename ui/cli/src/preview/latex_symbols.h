// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// latex_symbols.h: the math symbols of the LaTeX2e reference manual, each with its character and its class. Also the
// math alphabets of Unicode, each with the first character of its Latin, Greek and digit runs (latex_symbols.c)
#ifndef CLI_LATEX_SYMBOLS_H
#define CLI_LATEX_SYMBOLS_H

// the classes of a math atom, as TeX sets the space between two atoms: ordinary, large operator, binary, relation,
// opening, closing and punctuation
#define CLI_LATEX_ORD 0u
#define CLI_LATEX_OP 1u
#define CLI_LATEX_BIN 2u
#define CLI_LATEX_REL 3u
#define CLI_LATEX_OPEN 4u
#define CLI_LATEX_CLOSE 5u
#define CLI_LATEX_PUNCT 6u

// the bytes of a symbol's name with its end, and the count of symbols
#define CLI_LATEX_SYMBOL_NAME 19u
#define CLI_LATEX_SYMBOLS 216u

// One symbol: its command's name without the backslash, its character, and its class
typedef struct
{
    char name[CLI_LATEX_SYMBOL_NAME];
    unsigned int code;
    unsigned int kind;
} CliLatexSymbol;

// the symbols in the order of their names, for a search by halves
extern const CliLatexSymbol g_cli_latex_symbols[CLI_LATEX_SYMBOLS];

// the math alphabets: upright, italic, bold, bold italic, script, bold script, fraktur, bold fraktur, double struck,
// sans, sans bold, sans italic, sans bold italic and monospace
#define CLI_LATEX_ALPHABETS 14u

// the bytes of an alphabet's name with its end, and the count of characters that Unicode puts outside an alphabet's
// run
#define CLI_LATEX_ALPHABET_NAME 24u
#define CLI_LATEX_HOLES 24u

// One math alphabet: its name, and the first character of its capital Latin run, its capital Greek run and its digit
// run. Its small Latin run starts 26 after the capital, and its small Greek run 26 after the capital. A run of 0 is
// none
typedef struct
{
    char name[CLI_LATEX_ALPHABET_NAME];
    unsigned int latin;
    unsigned int greek;
    unsigned int digit;
} CliLatexAlphabet;

// One character that Unicode keeps out of an alphabet's run: its place in the run, and the character that stands in
// for it
typedef struct
{
    unsigned int place;
    unsigned int code;
} CliLatexHole;

extern const CliLatexAlphabet g_cli_latex_alphabets[CLI_LATEX_ALPHABETS];
extern const CliLatexHole g_cli_latex_holes[CLI_LATEX_HOLES];

#endif
