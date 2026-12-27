// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// typed.c: the bytes typed into a box, in one movable cell taken once at the box's max. The call writes the bytes and
// their end in place as they change
#include "../../../../includes/text/typed.h"

#include "../../../../includes/text/text.h"

// the max bytes a character takes, which an erase reads back over
#define TYPED_CHARACTER_MAX 4ULL

void typed_put(const TypedCfg *args)
{
    Typed *const typed = args->typed;
    // a control character typed, a tab or a return, is no part of the text. The call puts the bytes before the first
    const unsigned long long size = EMBED_CALL(text_at_size_classes.to_class, TextAtSizeClassesCfg, .text = args->text,
                                               .at = 0ULL, .size = args->size, .classes = TEXT_CONTROLS, .set = "");
    const unsigned long long length = typed->length;
    if ((size == 0ULL) || (length + size + 1ULL > args->max))
    {
        return;
    }
    if (typed->cell == EMBED_NULL)
    {
        typed->cell = g_platform_guard->movable_buf_alloc(args->max, args->owner);
        if (typed->cell == EMBED_NULL)
        {
            return;
        }
    }
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = typed->cell, .offset = length, .src = args->text, .bytes = size});
    const char end = '\0';
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = typed->cell, .offset = length + size, .src = &end, .bytes = 1ULL});
    typed->length = length + size;
}

void typed_erase(const TypedCfg *args)
{
    Typed *const typed = args->typed;
    unsigned long long length = typed->length;
    if ((typed->cell == EMBED_NULL) || (length == 0ULL))
    {
        return;
    }
    // the last character's bytes read back: a continuation byte each until its lead byte
    const unsigned long long from = (length > TYPED_CHARACTER_MAX) ? length - TYPED_CHARACTER_MAX : 0ULL;
    unsigned char tail[TYPED_CHARACTER_MAX];
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = typed->cell, .offset = from, .dst = tail, .bytes = length - from});
    while (length > from)
    {
        length -= 1ULL;
        if ((tail[length - from] & 0xC0u) != 0x80u)
        {
            break;
        }
    }
    const char end = '\0';
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = typed->cell, .offset = length, .src = &end, .bytes = 1ULL});
    typed->length = length;
}

void typed_release(const TypedCfg *args)
{
    Typed *const typed = args->typed;
    (void)g_platform_guard->movable_buf_release(typed->cell, args->owner);
    typed->cell = EMBED_NULL;
    typed->length = 0ULL;
}

unsigned long long typed_copy(const TypedCfg *args)
{
    const Typed *const typed = (args->typed_read != EMBED_NULL) ? args->typed_read : args->typed;
    if ((typed == EMBED_NULL) || (args->dst == EMBED_NULL) || (args->capacity == 0ULL))
    {
        return 0ULL;
    }
    const unsigned long long room = args->capacity - 1ULL;
    const unsigned long long copied = ((typed->cell != EMBED_NULL) && (typed->length < room)) ? typed->length
                                      : (typed->cell != EMBED_NULL)                           ? room
                                                                                              : 0ULL;
    if (copied != 0ULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = typed->cell, .dst = args->dst, .bytes = copied});
    }
    args->dst[copied] = '\0';
    return copied;
}
