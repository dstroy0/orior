// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edits.c: edits written as the page reads them, and written over a text. One walk of the text's lines finds each place
// as a byte. The call takes its places in the order of their lines, then writes the spans in the order of their bytes.
// It writes those of one span in the order that the caller gave them
#include "../../../../includes/text/edits.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/base/sort/sort.h"
#include "../../../../includes/text/json_tree/json_tree.h"

// One place of an edit in the order that the call takes them in. It holds its place among the places, and the keys
// that the sorts compare. Those are its line, and the bytes of its edit's from and to
typedef struct
{
    unsigned int at;
    unsigned int line;
    unsigned long long from;
    unsigned long long to;
} EditsOrdered;

void text_text_position_write(const EditsPositionCfg *args)
{
    mmgr_line_put(args->out, "{\"line\":");
    mmgr_line_decimal(args->out, args->place.line, 1u);
    mmgr_line_put(args->out, ",\"col\":");
    mmgr_line_decimal(args->out, args->place.col, 1u);
    mmgr_line_ch(args->out, '}');
}

void text_text_edit_write(const EditsCfg *args)
{
    mmgr_line_put(args->out, "{\"from\":");
    EMBED_CALL(edits_position.text_position_write, EditsPositionCfg, .place = args->edit->from, .out = args->out);
    mmgr_line_put(args->out, ",\"to\":");
    EMBED_CALL(edits_position.text_position_write, EditsPositionCfg, .place = args->edit->to, .out = args->out);
    mmgr_line_put(args->out, ",\"text\":");
    EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = args->out, .text = args->edit->text,
               .length = args->edit->size);
    mmgr_line_ch(args->out, '}');
}

unsigned long long text_text_byte_get(const EditsLineCfg *args)
{
    unsigned long long units = 0ULL;
    for (unsigned long long at = 0ULL; at < args->size;)
    {
        if (units >= args->col)
        {
            return at;
        }
        const unsigned char lead = (unsigned char)args->line[at];
        unsigned long long character;
        if (lead < 0xc0u)
        {
            character = 1u;
        }
        else if (lead < 0xe0u)
        {
            character = 2u;
        }
        else if (lead < 0xf0u)
        {
            character = 3u;
        }
        else
        {
            character = 4u;
        }
        units += (character == 4u) ? 2u : 1u;
        at += character;
    }
    return args->size;
}

// two places in the order of their lines
static int edits_by_line(const void *one, const void *other)
{
    // Explicit casts read each record as a place in the order
    const unsigned int left = ((const EditsOrdered *)one)->line;
    const unsigned int right = ((const EditsOrdered *)other)->line;
    if (left < right)
    {
        return -1;
    }
    if (left > right)
    {
        return 1;
    }
    return 0;
}

// two edits in the order of their spans' bytes, then of their places among the edits
static int edits_by_span(const void *one, const void *other)
{
    // Explicit casts read each record as an edit in the order
    const EditsOrdered *const left = (const EditsOrdered *)one;
    const EditsOrdered *const right = (const EditsOrdered *)other;
    if (left->from != right->from)
    {
        return (left->from < right->from) ? -1 : 1;
    }
    if (left->to != right->to)
    {
        return (left->to < right->to) ? -1 : 1;
    }
    if (left->at != right->at)
    {
        return (left->at < right->at) ? -1 : 1;
    }
    return 0;
}

typedef struct
{
    const char *text;
    unsigned long long size;
    unsigned int count;
    const TextPosition *position;
    unsigned long long *byte;
    EditsOrdered *order;
} EditsCtx;
// each place's byte in `size` bytes of `text`, `count` places
EMBED_INLINE void edits_bytes(const EditsCtx *args)
{
    unsigned long long size = args->size;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        args->order[at] = (EditsOrdered){at, args->position[at].line, 0ULL, 0ULL};
    }
    EMBED_CALL(sort_records, SortRecordsCfg, .base = args->order, .count = args->count,
               .size = EMBED_SIZEOF(args->order[0]), .order = edits_by_line);
    unsigned int line = 0u;
    unsigned long long start = 0ULL;
    int beyond = 0;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const TextPosition place = args->position[args->order[at].at];
        while (!beyond && (line < place.line))
        {
            const char *const newline =
                (start < size) ? memor.chr(&(MemoriaCfg){
                                     .src = args->text + start, .val = '\n', .bytes = (embed_word)(size - start)})
                               : EMBED_NULL;
            beyond = (newline == EMBED_NULL);
            start = beyond ? size : (unsigned long long)(newline - args->text) + 1u;
            line += 1u;
        }
        if (beyond)
        {
            args->byte[args->order[at].at] = size;
            continue;
        }
        const char *const newline =
            (start < size)
                ? memor.chr(&(MemoriaCfg){.src = args->text + start, .val = '\n', .bytes = (embed_word)(size - start)})
                : EMBED_NULL;
        unsigned long long end = (newline != EMBED_NULL) ? (unsigned long long)(newline - args->text) : size;
        if ((end > start) && (args->text[end - 1u] == '\r'))
        {
            end -= 1u;
        }
        args->byte[args->order[at].at] =
            start + EMBED_CALL(edits_line.text_byte_get, EditsLineCfg, .line = args->text + start, .size = end - start,
                               .col = place.col);
    }
}

int text_text_apply(const EditsOutCfg *args)
{
    if (args->count > TEXT_EDITS)
    {
        return 0;
    }
    // the bytes first on the cell's boundary, then the order, then the places
    const unsigned long long positions = 2ULL * args->count;
    char *const cell = g_platform_guard->temporary_buf_alloc(
        (positions + 1ULL) *
            (EMBED_SIZEOF(unsigned long long) + EMBED_SIZEOF(EditsOrdered) + EMBED_SIZEOF(TextPosition)),
        g_text_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    // Explicit casts read the cell's parts as the bytes, the order and the places
    unsigned long long *const byte = (unsigned long long *)(void *)cell;
    EditsOrdered *const order = (EditsOrdered *)(void *)(byte + positions + 1ULL);
    TextPosition *const position = (TextPosition *)(void *)(order + positions + 1ULL);
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        position[2u * at] = args->edits[at].from;
        position[(2u * at) + 1u] = args->edits[at].to;
    }
    EMBED_CALL(edits_bytes, EditsCtx, .text = args->text, .size = args->size, .count = 2u * args->count,
               .position = position, .byte = byte, .order = order);
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        order[at] = (EditsOrdered){at, 0u, byte[2u * at], byte[(2u * at) + 1u]};
    }
    EMBED_CALL(sort_records, SortRecordsCfg, .base = order, .count = args->count, .size = EMBED_SIZEOF(order[0]),
               .order = edits_by_span);
    unsigned long long cursor = 0ULL;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const unsigned int edit = order[at].at;
        const unsigned long long from = (order[at].from > cursor) ? order[at].from : cursor;
        const unsigned long long to = order[at].to;
        mmgr_line_put_n(args->out, args->text + cursor, from - cursor);
        mmgr_line_put_n(args->out, args->edits[edit].text, args->edits[edit].size);
        cursor = (to > from) ? to : from;
    }
    mmgr_line_put_n(args->out, args->text + cursor, args->size - cursor);
    g_platform_guard->buf_release(cell, g_text_owner);
    return 1;
}
