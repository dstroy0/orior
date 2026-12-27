// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// word_web_corpus.c: the word web of a corpus. One sort lays out the forms, and each form takes its place as its name.
// Every membership of a form in a group is a record, and one sort lays the groups out. Each group then gives its pairs,
// and a last sort counts the pairs that more than one group gives.
//
// The temporary cells go back last first, the order that the temporary tier of the pool keeps
#include "word_web_corpus.h"
#include "../../../platform/platform.h"
#include "../../../text/utf8/utf8.h"
#include "memoria_operor/memoria_operor.h"

// a row's form and its place, which a sort by the bytes lays out
typedef struct
{
    const unsigned char *text;
    unsigned int length;
    unsigned int row;
} WordWebRef;

// A form in a group. The group is the type and the key, and for a shape also its run. The key of a shape is its side, 0
// for a leading run and 1 for a trailing run. A leading run and a trailing run of the same bytes are two groups
typedef struct
{
    const unsigned char *run;
    unsigned int run_length;
    unsigned int type;
    unsigned int key;
    unsigned int form;
} WordWebMember;

// The order of two runs of bytes: the first byte that differs, then the shorter first. For UTF-8 it is the order of the
// code points, the order of the forms of the first web
static int word_web_bytes_order(const unsigned char *left, unsigned int left_length, const unsigned char *right,
                                unsigned int right_length)
{
    const unsigned int shared = (left_length < right_length) ? left_length : right_length;
    if (shared != 0u)
    {
        const embed_iword differ =
            EMBED_CALL(memor.cmp, MemoriaCfg, .src = left, .other = right, .bytes = (embed_word)shared);
        if (differ != 0)
        {
            return (differ < 0) ? -1 : 1;
        }
    }
    if (left_length == right_length)
    {
        return 0;
    }
    return (left_length < right_length) ? -1 : 1;
}

static int word_web_unsigned_order(unsigned int left, unsigned int right)
{
    if (left == right)
    {
        return 0;
    }
    return (left < right) ? -1 : 1;
}

static int word_web_ref_order(const void *left, const void *right)
{
    const WordWebRef *const one = (const WordWebRef *)left;
    const WordWebRef *const other = (const WordWebRef *)right;
    return word_web_bytes_order(one->text, one->length, other->text, other->length);
}

// the order of the groups, with no regard to the form
static int word_web_group_order(const WordWebMember *one, const WordWebMember *other)
{
    int order = word_web_unsigned_order(one->type, other->type);
    order = (order != 0) ? order : word_web_unsigned_order(one->key, other->key);
    return (order != 0) ? order : word_web_bytes_order(one->run, one->run_length, other->run, other->run_length);
}

static int word_web_member_order(const void *left, const void *right)
{
    const WordWebMember *const one = (const WordWebMember *)left;
    const WordWebMember *const other = (const WordWebMember *)right;
    const int order = word_web_group_order(one, other);
    return (order != 0) ? order : word_web_unsigned_order(one->form, other->form);
}

static int word_web_edge_order(const void *left, const void *right)
{
    const WordWebEdge *const one = (const WordWebEdge *)left;
    const WordWebEdge *const other = (const WordWebEdge *)right;
    int order = word_web_unsigned_order(one->first, other->first);
    order = (order != 0) ? order : word_web_unsigned_order(one->second, other->second);
    return (order != 0) ? order : word_web_unsigned_order(one->type, other->type);
}

// The bytes of the first `units` units of a form, and of its last `units`, into `lead` and `trail`. The answer is 1
// where the form holds more than `units` units, the bound under which a form has no shape
static int word_web_runs(const unsigned char *form, unsigned int length, unsigned int unit, unsigned int units,
                         unsigned int *lead, unsigned int *trail)
{
    if (unit == WORD_WEB_UNIT_BYTE)
    {
        *lead = units;
        *trail = units;
        return length > units;
    }
    unsigned long long at = 0ULL;
    unsigned int counted = 0u;
    while ((at < length) && (counted <= units))
    {
        unsigned long long taken = 0ULL;
        (void)utf8_character(&(Utf8AtCfg){.text = (const char *)form, .at = at, .size = length, .length = &taken});
        at += taken;
        counted += 1u;
        if (counted == units)
        {
            *lead = (unsigned int)at;
        }
    }
    if (counted <= units)
    {
        return 0;
    }
    unsigned long long end = length;
    for (unsigned int back = 0u; back < units; back += 1u)
    {
        unsigned long long taken = 0ULL;
        (void)utf8_character_before(&(Utf8EndCfg){.text = (const char *)form, .end = end, .length = &taken});
        end -= taken;
    }
    *trail = (unsigned int)(length - end);
    return 1;
}

static int word_web_sorted(void *records, unsigned long long count, unsigned long long size, unsigned int place,
                           int (*order)(const void *left, const void *right))
{
    if (count < 2ULL)
    {
        return 1;
    }
    void *const spare = platform_cell_taken(count * size, place, PLATFORM_TIER_TEMPORARY);
    if (spare == EMBED_NULL)
    {
        return 0;
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = records, .bytes = (embed_word)size, .scratch = spare,
                     .count = (embed_word)count, .order = order);
    platform_cell_released(spare, place);
    return 1;
}

// The forms of the rows, distinct and in order, into the web, and the place of each row's form into `row_form`
static int word_web_forms(const WordWebCfg *args, unsigned int *row_form)
{
    WordWeb *const web = args->web;
    WordWebRef *const refs = (WordWebRef *)platform_cell_taken(
        (unsigned long long)args->row_count * EMBED_SIZEOF(WordWebRef), args->place, PLATFORM_TIER_TEMPORARY);
    if (refs == EMBED_NULL)
    {
        return 0;
    }
    for (unsigned int row = 0u; row < args->row_count; row += 1u)
    {
        refs[row] = (WordWebRef){.text = args->rows[row].form, .length = args->rows[row].length, .row = row};
    }
    int ok = word_web_sorted(refs, args->row_count, EMBED_SIZEOF(WordWebRef), args->place, word_web_ref_order);
    unsigned int distinct = 0u;
    for (unsigned int at = 0u; ok && (at < args->row_count); at += 1u)
    {
        distinct += ((at == 0u) || (word_web_ref_order(&refs[at - 1u], &refs[at]) != 0)) ? 1u : 0u;
    }
    // The forms last as long as the web, past this call: the persistent tier
    web->forms = ok ? (WordWebForm *)platform_cell_cleared(distinct, EMBED_SIZEOF(WordWebForm), args->place,
                                                           PLATFORM_TIER_PERSISTENT)
                    : EMBED_NULL;
    ok = ok && (web->forms != EMBED_NULL);
    unsigned int named = 0u;
    for (unsigned int at = 0u; ok && (at < args->row_count); at += 1u)
    {
        if ((at == 0u) || (word_web_ref_order(&refs[at - 1u], &refs[at]) != 0))
        {
            web->forms[named] = (WordWebForm){.text = refs[at].text, .length = refs[at].length};
            named += 1u;
        }
        row_form[refs[at].row] = named - 1u;
    }
    web->form_count = ok ? distinct : 0u;
    platform_cell_released(refs, args->place);
    return ok;
}

// Every membership of a form in a group, sorted, with a form named twice in one group kept once. The count kept
static unsigned long long word_web_members(const WordWebCfg *args, const unsigned int *row_form, WordWebMember *members)
{
    unsigned long long put = 0ULL;
    for (unsigned int row = 0u; row < args->row_count; row += 1u)
    {
        const WordWebRow *const one = &args->rows[row];
        const unsigned int form = row_form[row];
        for (unsigned int concept = 0u; concept < one->concept_count; concept += 1u)
        {
            members[put] = (WordWebMember){.run = EMBED_NULL,
                                           .run_length = 0u,
                                           .type = WORD_WEB_CONCEPT,
                                           .key = args->concepts[one->concept_at + concept],
                                           .form = form};
            put += 1ULL;
        }
        members[put] = (WordWebMember){
            .run = EMBED_NULL, .run_length = 0u, .type = WORD_WEB_CONTEXT, .key = one->context, .form = form};
        put += 1ULL;
        unsigned int lead = 0u;
        unsigned int trail = 0u;
        if (word_web_runs(one->form, one->length, args->unit, WORD_WEB_SHAPE_RUN, &lead, &trail))
        {
            members[put] =
                (WordWebMember){.run = one->form, .run_length = lead, .type = WORD_WEB_SHAPE, .key = 0u, .form = form};
            members[put + 1ULL] = (WordWebMember){.run = one->form + (one->length - trail),
                                                  .run_length = trail,
                                                  .type = WORD_WEB_SHAPE,
                                                  .key = 1u,
                                                  .form = form};
            put += 2ULL;
        }
    }
    return put;
}

// the pairs of the group of `count` forms, none for a group of context past WORD_WEB_CONTEXT_MOST
static unsigned long long word_web_group_pairs(unsigned int type, unsigned long long count)
{
    if ((type == WORD_WEB_CONTEXT) && (count > WORD_WEB_CONTEXT_MOST))
    {
        return 0ULL;
    }
    return (count * (count - 1ULL)) / 2ULL;
}

// The pairs of every group into the web's edges, then sorted and counted. A pair that k groups give is one edge of k
static int word_web_edges(const WordWebCfg *args, const WordWebMember *members, unsigned long long kept)
{
    WordWeb *const web = args->web;
    unsigned long long pairs = 0ULL;
    for (unsigned long long start = 0ULL, end = 0ULL; start < kept; start = end)
    {
        end = start + 1ULL;
        while ((end < kept) && (word_web_group_order(&members[start], &members[end]) == 0))
        {
            end += 1ULL;
        }
        pairs += word_web_group_pairs(members[start].type, end - start);
    }
    if (pairs == 0ULL)
    {
        return 1;
    }
    // The edges last as long as the web, past this call: the persistent tier
    web->edges =
        (WordWebEdge *)platform_cell_cleared(pairs, EMBED_SIZEOF(WordWebEdge), args->place, PLATFORM_TIER_PERSISTENT);
    if (web->edges == EMBED_NULL)
    {
        return 0;
    }
    unsigned long long put = 0ULL;
    for (unsigned long long start = 0ULL, end = 0ULL; start < kept; start = end)
    {
        end = start + 1ULL;
        while ((end < kept) && (word_web_group_order(&members[start], &members[end]) == 0))
        {
            end += 1ULL;
        }
        if (word_web_group_pairs(members[start].type, end - start) == 0ULL)
        {
            continue;
        }
        // the members of a group are in the order of their forms, and so the first of a pair is below the second
        for (unsigned long long one = start; one < end; one += 1ULL)
        {
            for (unsigned long long other = one + 1ULL; other < end; other += 1ULL)
            {
                web->edges[put] = (WordWebEdge){
                    .first = members[one].form, .second = members[other].form, .type = members[one].type, .seen = 1u};
                put += 1ULL;
            }
        }
    }
    if (!word_web_sorted(web->edges, pairs, EMBED_SIZEOF(WordWebEdge), args->place, word_web_edge_order))
    {
        return 0;
    }
    unsigned long long counted = 0ULL;
    for (unsigned long long at = 0ULL; at < pairs; at += 1ULL)
    {
        web->seen[web->edges[at].type] += 1ULL;
        if ((counted != 0ULL) && (word_web_edge_order(&web->edges[counted - 1ULL], &web->edges[at]) == 0))
        {
            web->edges[counted - 1ULL].seen += 1u;
            continue;
        }
        web->edges[counted] = web->edges[at];
        counted += 1ULL;
    }
    web->edge_count = counted;
    return 1;
}

void word_web_released(WordWeb *web)
{
    if (web == EMBED_NULL)
    {
        return;
    }
    platform_cell_released(web->edges, web->place);
    platform_cell_released(web->forms, web->place);
    const unsigned int place = web->place;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = web, .bytes = EMBED_SIZEOF(*web), .val = 0u);
    web->place = place;
}

int word_web_joined(const WordWebCfg *args)
{
    if ((args == EMBED_NULL) || (args->web == EMBED_NULL) || (args->rows == EMBED_NULL) ||
        ((args->unit != WORD_WEB_UNIT_BYTE) && (args->unit != WORD_WEB_UNIT_UTF8)))
    {
        return 0;
    }
    WordWeb *const web = args->web;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = web, .bytes = EMBED_SIZEOF(*web), .val = 0u);
    web->place = args->place;
    unsigned long long members_most = 0ULL;
    for (unsigned int row = 0u; row < args->row_count; row += 1u)
    {
        if ((args->rows[row].form == EMBED_NULL) || (args->rows[row].length == 0u) ||
            ((args->rows[row].concept_count != 0u) && (args->concepts == EMBED_NULL)))
        {
            return 0;
        }
        // a concept for each key, a context, and a leading and a trailing run
        members_most += (unsigned long long)args->rows[row].concept_count + 3ULL;
    }
    if (args->row_count == 0u)
    {
        return 1;
    }
    unsigned int *const row_form = (unsigned int *)platform_cell_taken(
        (unsigned long long)args->row_count * EMBED_SIZEOF(unsigned int), args->place, PLATFORM_TIER_TEMPORARY);
    int ok = (row_form != EMBED_NULL) && word_web_forms(args, row_form);
    WordWebMember *const members = ok ? (WordWebMember *)platform_cell_taken(members_most * EMBED_SIZEOF(WordWebMember),
                                                                             args->place, PLATFORM_TIER_TEMPORARY)
                                      : EMBED_NULL;
    ok = ok && (members != EMBED_NULL);
    unsigned long long kept = 0ULL;
    if (ok)
    {
        const unsigned long long put = word_web_members(args, row_form, members);
        ok = word_web_sorted(members, put, EMBED_SIZEOF(WordWebMember), args->place, word_web_member_order);
        for (unsigned long long at = 0ULL; ok && (at < put); at += 1ULL)
        {
            if ((kept == 0ULL) || (word_web_member_order(&members[kept - 1ULL], &members[at]) != 0))
            {
                members[kept] = members[at];
                kept += 1ULL;
            }
        }
    }
    ok = ok && word_web_edges(args, members, kept);
    platform_cell_released(members, args->place);
    platform_cell_released(row_form, args->place);
    if (!ok)
    {
        word_web_released(web);
    }
    return ok;
}
