// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "marginal.h"
#include "../../../../../includes/base/exact_types/integers/exact_integer.h"
#include "../../../../../includes/platform/platform.h"
#include "memoria_operor/memoria_operor.h"

_Static_assert(MARGINAL_LIMBS <= ORIOR_EXACT_LIMBS, "marginal: the host's exact integer must represent every sum");

long marginal_arrangements(const MarginalRequest *request, const MarginalQuestion *one)
{
    if ((one->sources == 0u) || (one->sources > MARGINAL_SOURCES_MAX) || (one->source_first > request->source_count) ||
        (one->sources > (request->source_count - one->source_first)))
    {
        return MARGINAL_ERROR;
    }
    unsigned long long arrangements = 1ULL;
    for (unsigned int local = 0u; local < one->sources; local += 1u)
    {
        const MarginalSource *const source = &request->sources[one->source_first + local];
        if ((source->option_first > request->option_count) ||
            (source->options > (request->option_count - source->option_first)))
        {
            return MARGINAL_ERROR;
        }
        for (unsigned int option = 0u; option < source->options; option += 1u)
        {
            if (request->options[source->option_first + option].target >= MARGINAL_TARGETS_MAX)
            {
                return MARGINAL_ERROR;
            }
        }
        arrangements *= (unsigned long long)source->options + 1ULL;
        if (arrangements > MARGINAL_ARRANGEMENTS_MAX)
        {
            return MARGINAL_ERROR;
        }
    }
    return (long)arrangements;
}

static void marginal_host_word(OriorExactInteger *value, unsigned int word)
{
    orior_exact_zero(value);
    value->limb[0] = word;
    value->sign = (word != 0u) ? 1 : 0;
}

static int marginal_host_put(const OriorExactInteger *value, unsigned int *limbs)
{
    for (unsigned int limb = MARGINAL_LIMBS; limb < ORIOR_EXACT_LIMBS; limb += 1u)
    {
        if (value->limb[limb] != 0u)
        {
            return 0;
        }
    }
    for (unsigned int limb = 0u; limb < MARGINAL_LIMBS; limb += 1u)
    {
        limbs[limb] = value->limb[limb];
    }
    return 1;
}

static int marginal_host_question(const MarginalRequest *request, unsigned int question)
{
    const MarginalQuestion *const one = &request->questions[question];
    const MarginalSource *const sources = &request->sources[one->source_first];
    OriorExactInteger *const totals = (OriorExactInteger *)platform_cell_taken(
        (unsigned long long)(((embed_word)sources[0].options + MARGINAL_SUMS) * EMBED_SIZEOF(OriorExactInteger)),
        (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    if (totals == EMBED_NULL)
    {
        return 0;
    }
    for (unsigned int outcome = 0u; outcome < (sources[0].options + MARGINAL_SUMS); outcome += 1u)
    {
        orior_exact_zero(&totals[outcome]);
    }
    OriorExactInteger product[MARGINAL_SOURCES_MAX + 1u];
    unsigned long long taken[MARGINAL_SOURCES_MAX + 1u];
    unsigned int choice[MARGINAL_SOURCES_MAX + 1u];
    marginal_host_word(&product[0], 1u);
    taken[0] = 0ULL;
    choice[0] = 0u;
    unsigned int depth = 0u;
    int ok = 1;
    while (ok)
    {
        if (depth == one->sources)
        {
            OriorExactInteger sum;
            const unsigned int outcome = (choice[0] == 0u) ? MARGINAL_ABSENT : (MARGINAL_SUMS + choice[0] - 1u);
            ok = (orior_exact_add(&totals[MARGINAL_TOTAL], &product[depth], &sum) == ORIOR_EXACT_OK);
            totals[MARGINAL_TOTAL] = sum;
            ok = ok && (orior_exact_add(&totals[outcome], &product[depth], &sum) == ORIOR_EXACT_OK);
            totals[outcome] = sum;
            depth -= 1u;
            choice[depth] += 1u;
            continue;
        }
        const MarginalSource *const source = &sources[depth];
        if (choice[depth] > source->options)
        {
            if (depth == 0u)
            {
                break;
            }
            depth -= 1u;
            choice[depth] += 1u;
            continue;
        }
        unsigned int weight = source->absent;
        unsigned long long mark = 0ULL;
        if (choice[depth] != 0u)
        {
            const MarginalOption *const option = &request->options[source->option_first + choice[depth] - 1u];
            weight = option->weight;
            mark = 1ULL << option->target;
        }
        if ((taken[depth] & mark) != 0ULL)
        {
            choice[depth] += 1u;
            continue;
        }
        OriorExactInteger factor;
        marginal_host_word(&factor, weight);
        ok = (orior_exact_multiply(&product[depth], &factor, &product[depth + 1u]) == ORIOR_EXACT_OK);
        taken[depth + 1u] = taken[depth] | mark;
        depth += 1u;
        choice[depth] = 0u;
    }
    unsigned int *const sums = &request->question_sums[(embed_word)question * MARGINAL_SUMS * MARGINAL_LIMBS];
    ok = ok && marginal_host_put(&totals[MARGINAL_TOTAL], &sums[MARGINAL_TOTAL * MARGINAL_LIMBS]) &&
         marginal_host_put(&totals[MARGINAL_ABSENT], &sums[MARGINAL_ABSENT * MARGINAL_LIMBS]);
    for (unsigned int option = 0u; ok && (option < sources[0].options); option += 1u)
    {
        ok = marginal_host_put(&totals[MARGINAL_SUMS + option],
                               &request->option_sums[(embed_word)(sources[0].option_first + option) * MARGINAL_LIMBS]);
    }
    platform_cell_released(totals, (unsigned int)platform_place_g_engine_owner);
    return ok;
}

long marginal_run_host(const MarginalRequest *request)
{
    if ((request == EMBED_NULL) || (request->questions == EMBED_NULL) || (request->sources == EMBED_NULL) ||
        (request->options == EMBED_NULL) || (request->question_sums == EMBED_NULL) ||
        (request->option_sums == EMBED_NULL))
    {
        return MARGINAL_ERROR;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = request->option_sums,
               .bytes = (embed_word)request->option_count * MARGINAL_LIMBS * EMBED_SIZEOF(unsigned int), .val = 0);
    for (unsigned int question = 0u; question < request->question_count; question += 1u)
    {
        if ((marginal_arrangements(request, &request->questions[question]) == MARGINAL_ERROR) ||
            (marginal_host_question(request, question) == 0))
        {
            return MARGINAL_ERROR;
        }
    }
    return (long)request->question_count;
}
