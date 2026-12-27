// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// round_related.c: the relations that a carried round answered, and the candidates that go again (round_related.h)
#include "round_related.h"
#include "../../../../../../includes/platform/platform.h"
#include "frame_read.h"
#include "memoria_operor/memoria_operor.h"
#include "stage_read.h"

// The call reads a frame candidate for its frame relation, and every other candidate against the register relations. A
// candidate can leave the second word as it was on every case, as a form that writes a predicate does. A copy of the
// second word answers the same. Such a candidate goes again
unsigned int khw_round_plain_read(const KhwRoundCfg *args, KhwAnswered *related, KhwAgain *again)
{
    unsigned int found = 0u;
    again->count = 0u;
    again->none = 0u;
    again->turned_count = 0u;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        KhwAnswered form;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &form, .bytes = EMBED_SIZEOF(form), .val = 0);
        form.low = args->lows[at];
        form.high = args->highs[at];
        const int framed = (args->frame != EMBED_NULL) && (args->frame[at] != 0);
        const int answered = framed ? khw_frame_of(&args->pool[at], &form) : khw_relation_of(&args->pool[at], &form, 0);
        if (answered)
        {
            related[found] = form;
            found += 1u;
        }
        if (!framed && khw_second_word_located(&args->pool[at]))
        {
            const unsigned int place = again->count;
            again->plain_place[place] = answered ? (found - 1u) : args->count;
            again->low[place] = args->lows[at];
            again->high[place] = args->highs[at];
            (void)khw_predicates_kept(KHW_TURN_FIRST, &again->low[place], &again->high[place],
                                      &again->not_place[place]);
            again->writes_predicate[place] = khw_answer_predicate_kept(args->lows[at]) ? 1u : 0u;
            again->count += 1u;
            again->none += answered ? 0u : 1u;
        }
    }
    return found;
}

unsigned int khw_round_guarded_read(const RunQuestion *pool, KhwAgain *again, unsigned int count, KhwAnswered *related,
                                    unsigned int *found)
{
    unsigned int predicates = 0u;
    for (unsigned int at = 0u; at < again->count; at += 1u)
    {
        const int guarded_answered =
            khw_guarded_settled(&pool[at], again->low[at], again->high[at], again->plain_place[at], count,
                                again->writes_predicate[at] != 0u, related, found);
        predicates += guarded_answered ? 1u : 0u;
        // a guarded read that answers none goes again with the not bit of its form turned
        if (!guarded_answered && khw_not_turned(again->not_place[at], &again->low[at], &again->high[at]))
        {
            again->turned[again->turned_count] = at;
            again->turned_count += 1u;
        }
    }
    return predicates;
}

unsigned int khw_round_turned_read(const RunQuestion *pool, const KhwAgain *again, unsigned int count,
                                   KhwAnswered *related, unsigned int *found)
{
    unsigned int turned_answered = 0u;
    for (unsigned int place = 0u; place < again->turned_count; place += 1u)
    {
        const unsigned int at = again->turned[place];
        turned_answered += khw_guarded_settled(&pool[place], again->low[at], again->high[at], again->plain_place[at],
                                               count, again->writes_predicate[at] != 0u, related, found)
                               ? 1u
                               : 0u;
    }
    return turned_answered;
}

unsigned int khw_related_free_held(const KhwAnswered *related, unsigned int count, unsigned int *places)
{
    unsigned int held = 0u;
    for (unsigned int at = 0u; (at < count) && (held < SCHEDULER_ROUND_MAX); at += 1u)
    {
        if (khw_form_free_held(&related[at]))
        {
            places[held] = at;
            held += 1u;
        }
    }
    return held;
}

unsigned int khw_related_freed(const RunQuestion *pool, KhwAnswered *related, const unsigned int *places,
                               unsigned int count)
{
    unsigned int apart = 0u;
    for (unsigned int place = 0u; place < count; place += 1u)
    {
        KhwAnswered *const form = &related[places[place]];
        if (khw_free_apart(&pool[place], form))
        {
            form->anchor = (unsigned int)LADDER_ANCHOR_COUNT;
            apart += 1u;
        }
    }
    return apart;
}

// A copy that no guarded read replaced, of a key that writes a predicate, keeps no relation. A form whose answer comes
// from the free register keeps none either. Each leaves the related forms, and the forms after it keep their order
unsigned int khw_related_kept(KhwAnswered *related, unsigned int found)
{
    unsigned int settled = 0u;
    for (unsigned int at = 0u; at < found; at += 1u)
    {
        if ((related[at].anchor != (unsigned int)LADDER_ANCHOR_COUNT) ||
            (related[at].frame != (unsigned int)FRAME_RELATION_COUNT))
        {
            related[settled] = related[at];
            settled += 1u;
        }
    }
    return settled;
}

unsigned int khw_probe_place_read(const RunQuestion *pool, unsigned int first, unsigned int pooled,
                                  const unsigned int *place_of, unsigned int second_word, unsigned int none)
{
    for (unsigned int at = first; at < pooled; at += 1u)
    {
        if ((pool[at].outcome == RUN_ANSWERED) && (pool[at].answered[0] == (unsigned long long)second_word))
        {
            return place_of[at];
        }
    }
    return none;
}
