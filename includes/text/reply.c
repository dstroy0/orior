// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// reply.c: a JSON reply read off its bytes in one pass with no tree made, as reply.h describes
#include "reply.h"
#include "../base/pool/pool.h"
#include "../formats/cfg_json/cfg_json.h"
#include "text.h"

int text_reply_read(const ReplyPathCfg *args)
{
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = args->path,
                                                  .size_pointer = &size, .owner = g_text_owner);
    args->reply_out->text = (const char *)bytes;
    args->reply_out->size = size;
    return bytes != EMBED_NULL;
}

void reply_let_go(const ReplyPathCfg *args)
{
    g_platform_guard->buf_release((void *)(embed_word)((const unsigned char *)args->reply_out->text), g_text_owner);
    args->reply_out->text = EMBED_NULL;
    args->reply_out->size = 0ULL;
}

typedef struct
{
    const Reply *reply;
    unsigned long long at;
} ReplyCtx;
// the first byte at or after `at` that is no JSON white space: its place, the size where none is
EMBED_INLINE unsigned long long reply_dark(const ReplyCtx *args)
{
    unsigned long long at = args->at;
    at = EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = args->reply->text, .at = at,
                    .size = args->reply->size, .set = " \t\n\r");
    return at;
}

// the closing quote of the string whose opening quote is at `at`: its place, the size where it has none. Each quote
// found is the end unless an odd run of backslashes is before it
EMBED_INLINE unsigned long long reply_string_end(const ReplyCtx *args)
{
    unsigned long long at = args->at;
    unsigned long long from = at + 1ULL;
    while (from < args->reply->size)
    {
        const char *const quote = memor.chr(&(MemoriaCfg){
            .src = args->reply->text + from, .val = '"', .bytes = (embed_word)(args->reply->size - from)});
        if (quote == EMBED_NULL)
        {
            return args->reply->size;
        }
        const unsigned long long place = (unsigned long long)(quote - args->reply->text);
        unsigned long long backslashes = 0ULL;
        backslashes = (place - (at + 1ULL)) - EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg,
                                                         .text = args->reply->text + at + 1ULL,
                                                         .at = place - (at + 1ULL), .set = "\\");
        if ((backslashes % 2ULL) == 0ULL)
        {
            return place;
        }
        from = place + 1ULL;
    }
    return args->reply->size;
}

unsigned long long reply_value_end(const ReplyAtCfg *args)
{
    unsigned long long at = args->at;
    if (at >= args->reply->size)
    {
        return args->reply->size;
    }
    const char first = args->reply->text[at];
    if (first == '"')
    {
        const unsigned long long end = EMBED_CALL(reply_string_end, ReplyCtx, .reply = args->reply, .at = at);
        return (end < args->reply->size) ? end + 1ULL : args->reply->size;
    }
    if ((first == '{') || (first == '['))
    {
        // the brackets and quotes found a word at a time, the bytes between them no part of the depth
        unsigned long long depth = 1ULL;
        at = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = args->reply->text, .at = at + 1ULL,
                        .size = args->reply->size, .set = "{}[]\"");
        while (at < args->reply->size)
        {
            const char character = args->reply->text[at];
            const int closes = (character == '}') || (character == ']');
            depth += ((character == '{') || (character == '[')) ? 1ULL : 0ULL;
            depth -= closes ? 1ULL : 0ULL;
            if (closes && (depth == 0ULL))
            {
                return at + 1ULL;
            }
            if (character == '"')
            {
                at = EMBED_CALL(reply_string_end, ReplyCtx, .reply = args->reply, .at = at);
            }
            at = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = args->reply->text,
                            .at = at + 1ULL, .size = args->reply->size, .set = "{}[]\"");
        }
        return args->reply->size;
    }
    at = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = args->reply->text, .at = at,
                    .size = args->reply->size, .set = ",}] \t\n\r");
    return at;
}

unsigned long long reply_root(const ReplyCfg *args)
{
    const unsigned long long at = EMBED_CALL(reply_dark, ReplyCtx, .reply = args->reply, .at = 0ULL);
    return (at < args->reply->size) ? at : REPLY_NONE;
}

unsigned long long reply_member(const ReplyObjectCfg *args)
{
    if ((args->object == REPLY_NONE) || (args->object >= args->reply->size) || (args->reply->text[args->object] != '{'))
    {
        return REPLY_NONE;
    }
    const unsigned long long key_size = cellul.len(&(CatenaFinitaCfg){.src = args->key, .cap = POOL_BYTES});
    unsigned long long at = EMBED_CALL(reply_dark, ReplyCtx, .reply = args->reply, .at = args->object + 1ULL);
    while ((at < args->reply->size) && (args->reply->text[at] == '"'))
    {
        const unsigned long long end = EMBED_CALL(reply_string_end, ReplyCtx, .reply = args->reply, .at = at);
        if (end >= args->reply->size)
        {
            return REPLY_NONE;
        }
        const int same =
            ((end - at - 1ULL) == key_size) &&
            (memor.cmp(&(MemoriaCfg){.src = args->reply->text + at + 1ULL, .other = args->key, .bytes = key_size}) ==
             0);
        at = EMBED_CALL(reply_dark, ReplyCtx, .reply = args->reply, .at = end + 1ULL);
        if ((at >= args->reply->size) || (args->reply->text[at] != ':'))
        {
            return REPLY_NONE;
        }
        at = EMBED_CALL(reply_dark, ReplyCtx, .reply = args->reply, .at = at + 1ULL);
        if (same)
        {
            return (at < args->reply->size) ? at : REPLY_NONE;
        }
        at = EMBED_CALL(reply_dark, ReplyCtx, .reply = args->reply,
                        .at = EMBED_CALL(reply_at.value_end, ReplyAtCfg, .reply = args->reply, .at = at));
        if ((at < args->reply->size) && (args->reply->text[at] == ','))
        {
            at = EMBED_CALL(reply_dark, ReplyCtx, .reply = args->reply, .at = at + 1ULL);
        }
    }
    return REPLY_NONE;
}

unsigned long long reply_first(const ReplyArrayCfg *args)
{
    if ((args->array == REPLY_NONE) || (args->array >= args->reply->size) || (args->reply->text[args->array] != '['))
    {
        return REPLY_NONE;
    }
    const unsigned long long at = EMBED_CALL(reply_dark, ReplyCtx, .reply = args->reply, .at = args->array + 1ULL);
    return ((at < args->reply->size) && (args->reply->text[at] != ']')) ? at : REPLY_NONE;
}

unsigned long long reply_next(const ReplyCfg *args)
{
    if (args->item == REPLY_NONE)
    {
        return REPLY_NONE;
    }
    unsigned long long at =
        EMBED_CALL(reply_dark, ReplyCtx, .reply = args->reply,
                   .at = EMBED_CALL(reply_at.value_end, ReplyAtCfg, .reply = args->reply, .at = args->item));
    if ((at >= args->reply->size) || (args->reply->text[at] != ','))
    {
        return REPLY_NONE;
    }
    at = EMBED_CALL(reply_dark, ReplyCtx, .reply = args->reply, .at = at + 1ULL);
    return ((at < args->reply->size) && (args->reply->text[at] != ']')) ? at : REPLY_NONE;
}

unsigned long long reply_item(const ReplyArrayCfg *args)
{
    unsigned long long index = args->index;
    unsigned long long at = reply_array.first(args);
    while ((at != REPLY_NONE) && (index > 0ULL))
    {
        at = EMBED_CALL(executables_reply.next, ReplyCfg, .reply = args->reply, .item = at);
        index -= 1ULL;
    }
    return at;
}

unsigned long long reply_string_span(const ReplyAtCfg *args)
{
    if ((args->at == REPLY_NONE) || (args->at >= args->reply->size) || (args->reply->text[args->at] != '"'))
    {
        return 0ULL;
    }
    const unsigned long long end = EMBED_CALL(reply_string_end, ReplyCtx, .reply = args->reply, .at = args->at);
    return (end < args->reply->size) ? (end - args->at - 1ULL) : 0ULL;
}

int reply_string(const ReplyAtOutCfg *args)
{
    if ((args->at == REPLY_NONE) || (args->at >= args->reply->size) || (args->reply->text[args->at] != '"'))
    {
        return 0;
    }
    const unsigned long long end = EMBED_CALL(reply_string_end, ReplyCtx, .reply = args->reply, .at = args->at);
    if (end >= args->reply->size)
    {
        return 0;
    }
    const CfgJsonToken token = {CFG_JSON_STRING, (embed_word)(args->at + 1ULL), (embed_word)end, 0u, 0u};
    return cfg_json_string(args->reply->text, &token, args->out, (embed_word)args->capacity);
}

unsigned long long reply_integer(const ReplyAtCfg *args)
{
    if ((args->at == REPLY_NONE) || (args->at >= args->reply->size) || (args->reply->text[args->at] < '0') ||
        (args->reply->text[args->at] > '9'))
    {
        return ~0ULL;
    }
    // the call reads a number whose digits but the last fit 32 bits, and no longer one
    const unsigned long long value = EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = args->reply->text,
                                                .at = args->at, .size = args->reply->size, .end = EMBED_NULL);
    return (value > ((0xffffffffULL * 10ULL) + 9ULL)) ? ~0ULL : value;
}

int text_reply_true(const ReplyAtCfg *args)
{
    return (args->at != REPLY_NONE) && (args->at + 4ULL <= args->reply->size) &&
           (memor.cmp(&(MemoriaCfg){.src = args->reply->text + args->at, .other = "true", .bytes = 4u}) == 0);
}

int reply_string_is(const ReplyAtCfg *args)
{
    char text[NAME_MAX_LEN];
    return EMBED_CALL(reply_at_out.string, ReplyAtOutCfg, .reply = args->reply, .at = args->at, .out = text,
                      .capacity = EMBED_SIZEOF(text)) &&
           (cellul.eq(&(CatenaFinitaCfg){.src = text, .other = args->word_text, .cap = POOL_BYTES}));
}
