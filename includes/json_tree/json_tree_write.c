// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// json_tree_write.c: a JSON tree written as serde_json writes it. That is on one line, or a member or item to a line
// with a number of spaces to each level. Every object's keys go in order where the caller requests it
#include "../../../includes/utf8/utf8.h"
#include "json_tree.h"
#include "../text/text.h"

typedef struct
{
    VerbaLinea *out;
    unsigned char character;
    const unsigned char *text;
    unsigned long long length;
    unsigned long long at;
    unsigned long long from;
    unsigned long long to;
    unsigned int indent;
    unsigned int level;
    const Json *json;
    unsigned int parent;
    unsigned int after;
    unsigned int node;
    int sorted;
} JsonTreeWriteCtx;

// a byte JSON writes escaped, a quote, a backslash, a control, written so: 1, or 0 where the byte is as it is
EMBED_INLINE int json_character_escape(const JsonTreeWriteCtx *args)
{
    static const char s_hex[17] = "0123456789abcdef";
    const char *escape;
    switch (args->character)
    {
    case '"': {
        escape = "\\\"";
        break;
    }
    case '\\': {
        escape = "\\\\";
        break;
    }
    case '\n': {
        escape = "\\n";
        break;
    }
    case '\r': {
        escape = "\\r";
        break;
    }
    case '\t': {
        escape = "\\t";
        break;
    }
    case 0x08u: {
        escape = "\\b";
        break;
    }
    case 0x0cu: {
        escape = "\\f";
        break;
    }
    default: {
        escape = NULL;
        break;
    }
    }
    if (escape != NULL)
    {
        mmgr_line_put(args->out, escape);
        return 1;
    }
    if (args->character < 0x20u)
    {
        mmgr_line_put(args->out, "\\u00");
        mmgr_line_ch(args->out, s_hex[args->character >> 4u]);
        mmgr_line_ch(args->out, s_hex[args->character & 0x0fu]);
        return 1;
    }
    return 0;
}

void json_tree_json_quote(const JsonTreeTextLengthCfg *args)
{
    mmgr_line_ch(args->out, '"');
    // the call writes each run of bytes that stay as they are in one piece. It escapes the quote, the backslash and the
    // controls, and the class scan finds each a word at a time
    unsigned long long run = 0ULL;
    unsigned long long at = EMBED_CALL(text_at_size_classes.to_class, TextAtSizeClassesCfg, .text = args->text,
                                       .at = 0ULL, .size = args->length, .classes = TEXT_CONTROLS, .set = "\"\\");
    while (at < args->length)
    {
        mmgr_line_put_n(args->out, args->text + run, at - run);
        (void)EMBED_CALL(json_character_escape, JsonTreeWriteCtx, .out = args->out,
                         .character = (unsigned char)args->text[at]);
        run = at + 1ULL;
        at = EMBED_CALL(text_at_size_classes.to_class, TextAtSizeClassesCfg, .text = args->text, .at = run,
                        .size = args->length, .classes = TEXT_CONTROLS, .set = "\"\\");
    }
    mmgr_line_put_n(args->out, args->text + run, args->length - run);
    mmgr_line_ch(args->out, '"');
}

// the bytes of the UTF-8 sequence that starts at `at`, or 0 where none whole and in its shortest form starts there
EMBED_INLINE unsigned long long json_tree_sequence(const JsonTreeWriteCtx *args)
{
    // Explicit cast reads the bytes as the characters of the text that utf8_whole takes, each the same byte
    return EMBED_CALL(utf8_at.whole, Utf8AtCfg, .text = (const char *)args->text, .at = args->at, .size = args->length);
}

unsigned long long json_tree_lossy_character(const JsonTreeLengthCfg *args)
{
    unsigned int *character = args->character;
    const unsigned long long bytes = EMBED_CALL(json_tree_sequence, JsonTreeWriteCtx, .text = args->text_bytes,
                                                .length = args->length, .at = args->at);
    if (bytes == 0ULL)
    {
        *character = 0xfffdu;
        return 1ULL;
    }
    static const unsigned int s_prefix_bits[5] = {0u, 0x7fu, 0x1fu, 0x0fu, 0x07u};
    unsigned int value = args->text_bytes[args->at] & s_prefix_bits[bytes];
    for (unsigned long long step = 1ULL; step < bytes; step += 1ULL)
    {
        value = (value << 6u) | (args->text_bytes[args->at + step] & 0x3fu);
    }
    *character = value;
    return bytes;
}

// the whole characters of `text` from `from` to before `to`, put on `out` together where they fit or the line passes
// its bytes on. Else as many whole characters as fit, with the line filled, as a character at a time leaves it
EMBED_INLINE void lossy_run_append(const JsonTreeWriteCtx *args)
{
    // the call saves a byte of the line for the terminator
    const unsigned long long capacity =
        (args->out->at < args->out->capacity) ? (args->out->capacity - args->out->at - 1ULL) : 0ULL;
    unsigned long long fits = args->to;
    if ((args->out->flush == NULL) && ((args->to - args->from) > capacity))
    {
        // the characters that fit end where the next begins: a byte that continues a character begins none
        fits = args->from + capacity;
        while ((fits > args->from) && ((args->text[fits] & 0xc0u) == 0x80u))
        {
            fits -= 1ULL;
        }
    }
    mmgr_line_put_n(args->out, (const char *)(args->text + args->from), fits - args->from);
    if (fits < args->to)
    {
        // the line is full, and its text ends on the last whole character: the call writes no part of the next
        if (args->out->at < args->out->capacity)
        {
            args->out->out[args->out->at] = '\0';
        }
        args->out->at = args->out->capacity;
    }
}

void json_tree_lossy(const JsonTreeLengthOutCfg *args)
{
    // the characters from `run` on put together once a byte that starts none, written as U+FFFD, or the end comes
    unsigned long long run = 0ULL;
    unsigned long long at = 0ULL;
    while (at < args->length)
    {
        // the ASCII bytes passed over a word at a time, to the first byte past ASCII
        at = EMBED_CALL(text_at_size_classes.to_class, TextAtSizeClassesCfg,
                        .text = (const char *)args->text_bytes, .at = at, .size = args->length,
                        .classes = TEXT_END_ASCII, .set = "");
        if (at >= args->length)
        {
            break;
        }
        const unsigned long long bytes = EMBED_CALL(json_tree_sequence, JsonTreeWriteCtx, .text = args->text_bytes,
                                                    .length = args->length, .at = at);
        if (bytes == 0ULL)
        {
            EMBED_CALL(lossy_run_append, JsonTreeWriteCtx, .out = args->out, .text = args->text_bytes, .from = run,
                       .to = at);
            EMBED_CALL(lossy_run_append, JsonTreeWriteCtx, .out = args->out,
                       .text = (const unsigned char *)"\xef\xbf\xbd", .from = 0ULL, .to = 3ULL);
            at += 1ULL;
            run = at;
            continue;
        }
        at += bytes;
    }
    EMBED_CALL(lossy_run_append, JsonTreeWriteCtx, .out = args->out, .text = args->text_bytes, .from = run,
               .to = args->length);
}

void json_tree_json_quoted_lossy(const JsonTreeLengthOutCfg *args)
{
    mmgr_line_ch(args->out, '"');
    json_tree_length_out.json_escaped_lossy(args);
    mmgr_line_ch(args->out, '"');
}

void json_tree_json_escaped_lossy(const JsonTreeLengthOutCfg *args)
{
    unsigned long long at = 0ULL;
    while (at < args->length)
    {
        const unsigned long long bytes = EMBED_CALL(json_tree_sequence, JsonTreeWriteCtx, .text = args->text_bytes,
                                                    .length = args->length, .at = at);
        if (bytes == 0ULL)
        {
            // a byte that starts no character read as U+FFFD, as from_utf8_lossy reads it
            mmgr_line_put(args->out, "\xef\xbf\xbd");
            at += 1ULL;
            continue;
        }
        if (!EMBED_CALL(json_character_escape, JsonTreeWriteCtx, .out = args->out, .character = args->text_bytes[at]))
        {
            mmgr_line_put_n(args->out, (const char *)args->text_bytes + at, bytes);
        }
        at += bytes;
    }
}

// a line ended and the next begun `level` levels in, `indent` spaces to a level
EMBED_INLINE void line_begin(const JsonTreeWriteCtx *args)
{
    mmgr_line_ch(args->out, '\n');
    for (unsigned long long space = 0ULL; space < ((unsigned long long)args->indent * args->level); space += 1ULL)
    {
        mmgr_line_ch(args->out, ' ');
    }
}

// the child of `parent` whose key comes next after `after`'s in order, the first where `after` is none:
// JSON_NONE where none does
EMBED_INLINE unsigned int next_sort(const JsonTreeWriteCtx *args)
{
    unsigned int found = JSON_NONE;
    for (unsigned int child = args->json->node[args->parent].first; child != JSON_NONE;
         child = args->json->node[child].next)
    {
        const char *const key = args->json->text + args->json->node[child].key;
        const int end = (args->after == JSON_NONE) ||
                        (EMBED_CALL(text_size_one.order, TextSizeOneCfg, .one = key,
                                    .other_pointer = args->json->text + args->json->node[args->after].key) > 0);
        if (end && ((found == JSON_NONE) ||
                    (EMBED_CALL(text_size_one.order, TextSizeOneCfg, .one = key,
                                .other_pointer = args->json->text + args->json->node[found].key) < 0)))
        {
            found = child;
        }
    }
    return found;
}

static void json_tree_write(const JsonTreeWriteCtx *args)
{
    VerbaLinea *out = args->out;
    const JsonTreeJsonNode *const at = &args->json->node[args->node];
    switch (at->type)
    {
    case CFG_JSON_STRING:
        EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = out,
                   .text = args->json->text + at->text, .length = at->length);
        return;
    case CFG_JSON_NUMBER:
        mmgr_line_put_n(out, args->json->text + at->text, at->length);
        return;
    case CFG_JSON_TRUE:
        mmgr_line_put(out, "true");
        return;
    case CFG_JSON_FALSE:
        mmgr_line_put(out, "false");
        return;
    case CFG_JSON_NULL:
        mmgr_line_put(out, "null");
        return;
    default:
        break;
    }
    const int object = at->type == CFG_JSON_OBJECT;
    mmgr_line_ch(out, object ? '{' : '[');
    if (at->first == JSON_NONE)
    {
        mmgr_line_ch(out, object ? '}' : ']');
        return;
    }
    const int ordered = object && args->sorted;
    unsigned int child = ordered ? EMBED_CALL(next_sort, JsonTreeWriteCtx, .json = args->json, .parent = args->node,
                                              .after = JSON_NONE)
                                 : at->first;
    int first = 1;
    while (child != JSON_NONE)
    {
        if (!first)
        {
            mmgr_line_ch(out, ',');
        }
        first = 0;
        if (args->indent != 0u)
        {
            EMBED_CALL(line_begin, JsonTreeWriteCtx, .out = out, .indent = args->indent, .level = args->level + 1u);
        }
        if (object)
        {
            const char *const key = args->json->text + args->json->node[child].key;
            EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = out, .text = key,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = key, .cap = POOL_BYTES}));
            mmgr_line_put(out, (args->indent != 0u) ? ": " : ":");
        }
        EMBED_CALL(json_tree_write, JsonTreeWriteCtx, .json = args->json, .node = child, .out = out,
                   .indent = args->indent, .sorted = args->sorted, .level = args->level + 1u);
        child = ordered ? EMBED_CALL(next_sort, JsonTreeWriteCtx, .json = args->json, .parent = args->node,
                                     .after = child)
                        : args->json->node[child].next;
    }
    if (args->indent != 0u)
    {
        EMBED_CALL(line_begin, JsonTreeWriteCtx, .out = out, .indent = args->indent, .level = args->level);
    }
    mmgr_line_ch(out, object ? '}' : ']');
}

void json_tree_json_write(const JsonTreeNodeOutCfg *args)
{
    if (args->node != JSON_NONE)
    {
        EMBED_CALL(json_tree_write, JsonTreeWriteCtx, .json = args->json_read, .node = args->node, .out = args->out,
                   .indent = args->indent, .sorted = args->sorted, .level = 0u);
    }
}

// the deepest level a pretty writing's capacity counts
#define JSON_PRETTY_DEPTH 16ULL

unsigned long long json_tree_json_write_capacity(const JsonTreeNodeOutCfg *args)
{
    // the call escapes a text's byte to at max 6. A node adds at max its quotes, its key's colon, its comma and a
    // literal
    return (args->json_read->used * 6ULL) + ((unsigned long long)args->json_read->nodes * 16ULL) + 16ULL;
}

unsigned long long json_tree_json_pretty_capacity(const JsonTreeNodeOutCfg *args)
{
    // a node adds its line's end, its key's space and its level's spaces
    return json_tree_node_out.json_write_capacity(args) +
           ((unsigned long long)args->json_read->nodes *
            (((unsigned long long)args->indent * JSON_PRETTY_DEPTH) + 2ULL));
}
