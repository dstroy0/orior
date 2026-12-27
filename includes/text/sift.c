// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// sift.c: every offset that a needle is at in a text. Each start is one that the library's byte find gives for the
// needle's first byte, proven by the library's bounded compare. Thus a zero byte in the text is a byte like any other
#include "sift.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// one byte the search anchors on, and the next start that holds it, retained until the walk passes it
typedef struct
{
    unsigned char val;
    const unsigned char *next;
    int none;
} SiftAnchor;

typedef struct
{
    const SiftLengthCfg *cfg;
    const unsigned char *text;
    unsigned long long starts;
    SiftAnchor *anchor;
    unsigned long long from;
} SiftCtx;

// the next start at or after `from` that holds the anchor's byte, EMBED_NULL where none stays before the last start
EMBED_INLINE const unsigned char *sift_anchor_next(const SiftCtx *args)
{
    SiftAnchor *const anchor = args->anchor;
    if (anchor->none)
    {
        return EMBED_NULL;
    }
    if ((anchor->next != EMBED_NULL) && (anchor->next >= args->text + args->from))
    {
        return anchor->next;
    }
    anchor->next = (const unsigned char *)memor.chr(
        &(MemoriaCfg){.src = args->text + args->from, .val = anchor->val, .bytes = args->starts - args->from});
    anchor->none = (anchor->next == EMBED_NULL);
    return anchor->next;
}

// the first byte's other case where the needle's first byte is an ASCII character and the search folds case, else the
// byte itself
EMBED_INLINE unsigned char sift_first_other_case(const SiftLengthCfg *args)
{
    const unsigned char first = args->needle[0];
    const unsigned char lower = (unsigned char)(first | 0x20u);
    if (!args->fold || !ascii.in(&(AsciiCfg){.type = MMGR_ASCII_LOWER, .byte = lower}))
    {
        return first;
    }
    return (unsigned char)(first ^ 0x20u);
}

unsigned long long sift_find_all(const SiftLengthCfg *args)
{
    const unsigned char *const text = args->text;
    const unsigned long long needle_length = args->needle_length;
    if ((needle_length == 0ULL) || (needle_length > args->length))
    {
        return 0ULL;
    }
    // a start is any offset the whole needle fits at; the anchors stop at the last one
    const unsigned long long starts = args->length - needle_length + 1ULL;
    SiftAnchor one = {.val = args->needle[0]};
    SiftAnchor two = {.val = sift_first_other_case(args)};
    const int cased = two.val != one.val;
    unsigned long long count = 0ULL;
    unsigned long long at = 0ULL;
    while (at < starts)
    {
        const unsigned char *const first =
            EMBED_CALL(sift_anchor_next, SiftCtx, .text = text, .starts = starts, .anchor = &one, .from = at);
        const unsigned char *const other =
            cased ? EMBED_CALL(sift_anchor_next, SiftCtx, .text = text, .starts = starts, .anchor = &two, .from = at)
                  : EMBED_NULL;
        const unsigned char *const hit =
            (first == EMBED_NULL) ? other : (((other == EMBED_NULL) || (first < other)) ? first : other);
        if (hit == EMBED_NULL)
        {
            break;
        }
        // a hit is inside the text. Thus its distance from the start is not negative
        at = (unsigned long long)(hit - text);
        if (cellul.diff(&(CatenaFinitaCfg){.src = (const char *)text + at,
                                           .other = (const char *)args->needle,
                                           .cap = needle_length,
                                           .ci = args->fold ? EMBED_TRUE : EMBED_FALSE}) == needle_length)
        {
            EMBED_CALL(args->found, EachAtCfg, .context = args->context, .at = at);
            count += 1ULL;
        }
        at += 1ULL;
    }
    return count;
}
