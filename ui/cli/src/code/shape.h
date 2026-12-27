// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// shape.h: structural search and replace: code found by its shape, and each match written again from a template.
//
// A pattern is code of the file's language with placeholders in it. The form `$x$` stands for an expression, `$x:name$`
// for one name, and `$x:stmt$` for one statement or more. The call reads the pattern and the code each as tokens, the
// leaves that the language's grammar reads them into, past spaces and comments. Thus a match does not hang on the
// layout of the code.
//
// A statement ends where the grammar names a statement's end, and at a region's closing bracket. In a language whose
// plugin says so, it also ends at a line's end outside brackets. An expression is a run of tokens whose brackets close
// inside it, and that ends no statement. It takes as few tokens as let the rest of the pattern match, and last in the
// pattern, the rest of its statement. Statements take as few as let the rest match, and one where they end the pattern.
//
// A placeholder named twice matches the same code both times. Matches do not overlap, and the call takes the first
// found in the text first.
//
// A template is text with the same placeholders, each written as the code its placeholder took (shape.c,
// shape_match.c, shape_search.c)
#ifndef SHAPE_H
#define SHAPE_H
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/text/edits.h"
#include "embed_dispatch_layout.h"

typedef struct CliShapeLanguagesCfg CliShapeLanguagesCfg;
typedef struct CliShapeCfg CliShapeCfg;

// A match: its span, and its first line as the file has it, with its whitespace at its end taken off. Also what the
// template writes in its place, where the caller gives one
typedef struct
{
    TextPosition from;
    TextPosition to;
    const char *line;
    unsigned long long line_size;
    const char *with;
    unsigned long long with_size;
    int has_with;
} CliShapeFound;

typedef struct
{
    void *context;
    const CliShapeFound *found;
} CliShapeEachCfg;

// A match found, passed on with its texts retained while the call lasts
typedef void (*CliShapeEach)(const CliShapeEachCfg *args);

// Every match of `pattern` in `size` bytes of `src`, a file of `language`, both read by `languages`. The call passes
// each to `each`, with what `template_text` writes in its place where it is not EMBED_NULL. The call passes on without
// it a match whose written text does not fit 1 MiB. A language that none of `languages` reads has no match. Each call
// holds its own work state, and calls on more than one thread at a time share none of it
void cli_shape_search(const CliShapeLanguagesCfg *args);

struct CliShapeLanguagesCfg
{
    const char *language;
    const char *src;
    unsigned long long size;
    const char *pattern;
    const char *template_text;
    CliShapeEach each;
    void *context;
};

struct CliShapeCfg
{
    const char *path;
    const CliShapeFound *found;
    VerbaLinea *out;
};

typedef struct
{
    void (*search)(const CliShapeLanguagesCfg *args);
} CliShapeLanguagesNs;
EMBED_TABLE_LAYOUT(CliShapeLanguagesNs, search);
EMBED_TABLE_STORAGE CliShapeLanguagesNs cli_shape_languages EMBED_UNUSED = {
    .search = cli_shape_search,
};

#endif
