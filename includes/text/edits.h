// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edits.h: a span of a text and what goes over it, and the completion items. The language servers, the build files' and
// the schemas' readers, and the fills give them. A place is its line from 0 and its column in UTF-16 units from 0, as
// the protocol counts them.
//
// The call writes edits over a text, each placed against the text as it was before any, the first in the text first. A
// line ends at its "\n", and a "\r" before that stays the line's end (edits.c, completions.c).
#ifndef EDITS_H
#define EDITS_H
#include "../program/command_line/command_line_base.h"
#include "edits/edits_calls.h"
#include "embed_dispatch_layout.h"

typedef struct EditsItemsCfg EditsItemsCfg;
typedef struct EditsOutCfg EditsOutCfg;
typedef struct EditsOutItemsCfg EditsOutItemsCfg;
typedef struct EditsLineCfg EditsLineCfg;
typedef struct EditsCfg EditsCfg;
typedef struct EditsPositionCfg EditsPositionCfg;

// the max edits written over a text at once
#define TEXT_EDITS 65536u

// A place in a text: its line and its column in UTF-16 units, each from 0
typedef struct
{
    unsigned int line;
    unsigned int col;
} TextPosition;

// One span of a text, and what goes over it, `size` bytes
typedef struct
{
    TextPosition from;
    TextPosition to;
    const char *text;
    unsigned long long size;
} TextEdit;

// a place written as `{"line", "col"}`, and an edit as `{"from", "to", "text"}`
void text_text_position_write(const EditsPositionCfg *args);
void text_text_edit_write(const EditsCfg *args);

// the byte where the UTF-16 column `col` of `size` bytes of a line falls, the line's end where it is past it
unsigned long long text_text_byte_get(const EditsLineCfg *args);

// `size` bytes of `text` with `edits`, `count` of them, written over it into `out`. 1, or 0 where there are more than
// TEXT_EDITS of them, or the cellblock cannot meet the places where the call finds them
int text_text_apply(const EditsOutCfg *args);

// the max completion items one request gives, and the bytes their texts take
#define COMPLETIONS_MAX 4096u
#define COMPLETIONS_TEXT (1u << 20u)

// A completion item: what it shows, its type, what it tells of itself and what it inserts, each a text of its items'.
// Also whether what it inserts is a snippet, with its stops written `$1` and `${1:name}`
typedef struct
{
    unsigned int label_at;
    unsigned int label_size;
    const char *type;
    unsigned int detail_at;
    unsigned int detail_size;
    unsigned int insert_at;
    unsigned int insert_size;
    int snippet;
} Completion;

// Completion items and the texts they take, with 1 in `full` where one did not fit
typedef struct
{
    Completion item[COMPLETIONS_MAX];
    unsigned int count;
    char text[COMPLETIONS_TEXT];
    unsigned int used;
    int full;
} Completions;

// items made empty (completions.c)
void text_completions_begin(const EditsItemsCfg *args);
// an item put after the others. 1, or 0 where it does not fit
int text_completion_append(const EditsItemsCfg *args);
// the items made unique by what they show, with the first of each kept
void text_completions_unique(const EditsItemsCfg *args);

struct EditsItemsCfg
{
    Completions *items;
    const char *label;
    unsigned long long label_size;
    const char *type;
    const char *detail;
    unsigned long long detail_size;
    const char *insert;
    unsigned long long insert_size;
    int snippet;
};

struct EditsOutCfg
{
    VerbaLinea *out;
    unsigned long long size;
    const char *text;
    const TextEdit *edits;
    unsigned int count;
};

struct EditsOutItemsCfg
{
    VerbaLinea *out;
    const Completions *items_read;
    unsigned int at;
};

struct EditsLineCfg
{
    const char *line;
    unsigned long long size;
    unsigned int col;
};

struct EditsCfg
{
    VerbaLinea *out;
    const TextEdit *edit;
};

struct EditsPositionCfg
{
    TextPosition place;
    VerbaLinea *out;
};

typedef struct
{
    void (*text_position_write)(const EditsPositionCfg *args);
} EditsPositionNs;
EMBED_TABLE_LAYOUT(EditsPositionNs, text_position_write);
EMBED_TABLE_STORAGE EditsPositionNs edits_position EMBED_UNUSED = {
    .text_position_write = text_text_position_write,
};

typedef struct
{
    void (*text_edit_write)(const EditsCfg *args);
} EditsNs;
EMBED_TABLE_LAYOUT(EditsNs, text_edit_write);
EMBED_TABLE_STORAGE EditsNs text_edits EMBED_UNUSED = {
    .text_edit_write = text_text_edit_write,
};

typedef struct
{
    unsigned long long (*text_byte_get)(const EditsLineCfg *args);
} EditsLineNs;
EMBED_TABLE_LAYOUT(EditsLineNs, text_byte_get);
EMBED_TABLE_STORAGE EditsLineNs edits_line EMBED_UNUSED = {
    .text_byte_get = text_text_byte_get,
};

typedef struct
{
    int (*text_apply)(const EditsOutCfg *args);
} EditsOutNs;
EMBED_TABLE_LAYOUT(EditsOutNs, text_apply);
EMBED_TABLE_STORAGE EditsOutNs edits_out EMBED_UNUSED = {
    .text_apply = text_text_apply,
};

typedef struct
{
    void (*completions_begin)(const EditsItemsCfg *args);
    int (*completion_append)(const EditsItemsCfg *args);
    void (*completions_unique)(const EditsItemsCfg *args);
} EditsItemsNs;
EMBED_TABLE_LAYOUT(EditsItemsNs, completions_begin, completion_append, completions_unique);
EMBED_TABLE_STORAGE EditsItemsNs edits_items EMBED_UNUSED = {
    .completions_begin = text_completions_begin,
    .completion_append = text_completion_append,
    .completions_unique = text_completions_unique,
};

#endif
