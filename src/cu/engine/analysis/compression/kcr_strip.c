// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// kcr_strip.c: the host's part of the strip coder. It lays out the strips of a floor and starts each strip's model.
// The decisions are in kcr_strip.h, which the device compiles too
#include "kcr_strip.h"
#include "memoria_operor/memoria_operor.h"

unsigned int kcr_strips_of_level(const KcrBand *bands, unsigned int band_count, unsigned int level,
                                 KcrStrip *strips, unsigned int capacity, unsigned long long *steps)
{
    unsigned int count = 0u;
    unsigned long long most = 0ULL;
    for (unsigned int band = 0u; band < band_count; band += 1u)
    {
        const KcrBand *const one = &bands[band];
        if (one->level != level)
        {
            continue;
        }
        const unsigned long long width = one->size[3];
        const unsigned long long rows = one->size[0] * one->size[1] * one->size[2];
        for (unsigned long long column = 0ULL; column < width; column += KCR_STRIP_COLUMNS)
        {
            if (count < capacity)
            {
                KcrStrip *const strip = &strips[count];
                strip->band = band;
                strip->class_at = one->class_at;
                strip->column = column;
                strip->columns = ((column + KCR_STRIP_COLUMNS) < width) ? KCR_STRIP_COLUMNS : (width - column);
                strip->rows = rows;
                strip->start = column;
            }
            // a strip starts one strip row after the one to its left, and it takes a strip row a row of its band
            const unsigned long long end = column + (rows * KCR_STRIP_COLUMNS);
            most = (end > most) ? end : most;
            count += 1u;
        }
    }
    *steps = most;
    return count;
}

// the probabilities of the class `class_at` from the shared model
static void kcr_strip_probs_taken(KcrStripModel *own, const KcrModel *shared, unsigned int class_at)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = own->token, .src = shared->token[class_at], .bytes = sizeof(own->token));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = own->second, .src = shared->second, .bytes = sizeof(own->second));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = own->third, .src = shared->third, .bytes = sizeof(own->third));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = own->mantissa, .src = shared->mantissa[class_at],
               .bytes = sizeof(own->mantissa));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = own->sign, .src = shared->sign[class_at], .bytes = sizeof(own->sign));
}

void kcr_strip_model_begun(KcrStripModel *own, const KcrModel *shared, const KcrApm *head, unsigned int class_at)
{
    kcr_strip_probs_taken(own, shared, class_at);
    for (unsigned int step = 0u; step < KCR_TOKENS; step += 1u)
    {
        for (unsigned int input = 0u; input < KCR_STRIP_INPUTS; input += 1u)
        {
            own->weight[step][input] = ((input + 1u) < KCR_STRIP_INPUTS) ? KCR_STRIP_WEIGHT_START : 0;
        }
        for (unsigned int slot = 0u; slot < 3u; slot += 1u)
        {
            own->mantissa_weight[step][slot][0] = KCR_SMALL_WEIGHT_START;
            own->mantissa_weight[step][slot][1] = 0;
            own->mantissa_weight[step][slot][2] = 0;
        }
    }
    for (unsigned int context = 0u; context < KCR_SIGN_CONTEXTS; context += 1u)
    {
        own->sign_weight[context][0] = KCR_SMALL_WEIGHT_START;
        own->sign_weight[context][1] = 0;
        own->sign_weight[context][2] = 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = own->apm, .src = *head, .bytes = sizeof(own->apm));
}

void kcr_strip_model_taken(KcrStripModel *own, const KcrModel *shared, const KcrStripModel *left,
                           unsigned int class_at)
{
    kcr_strip_probs_taken(own, shared, class_at);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = own->weight, .src = left->weight, .bytes = sizeof(own->weight));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = own->mantissa_weight, .src = left->mantissa_weight,
               .bytes = sizeof(own->mantissa_weight));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = own->sign_weight, .src = left->sign_weight,
               .bytes = sizeof(own->sign_weight));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = own->apm, .src = left->apm, .bytes = sizeof(own->apm));
}
