// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_curve.c: the curves of a key, as the JSON of Spine 4 gives them. A key has a curve for each value that
// changes from key to key. A color has a curve for each channel, from 0 to 1. A deform key has one curve, which goes
// from 0 at the key to 1 at the next key. The statement of a key can end with a curve of its own. The states of its
// handles, `automatic` and `separate`, come last
#include "memoria_operor/memoria_operor.h"
#include "skeleton_internal.h"

// The count of the curves of each timeline, in the order of their codes. A mix takes the count of its constraint
#define SKELETON_CURVE_MIX 0xFFu
static const unsigned char s_curve_counts[REDDO2D_TIMELINE_EVENT] = {
    1u, 2u, 1u, 1u, 2u, 1u, 1u, 2u, 1u, 1u, 0u, 0u, 4u, 3u, 1u, 7u, 6u, 0u, SKELETON_CURVE_MIX,
    1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 0u, 1u};

// The curves of the mixes of each kind of constraint. The bend, the compress and the stretch of an ik go in steps.
// Thus an ik has two curves
static const unsigned char s_curve_mixes[] = {2u, 6u, 3u, 1u};

// The `count` channels of the color `packed` into `values`, each from 0 to 1. A dark color sits in the low 24 bits
static void skeleton_channels(double packed, unsigned int count, float *values)
{
    // a color is 32 bits, which the read holds
    const unsigned int shift = (count == 3u) ? 8u : 0u;
    const unsigned int color = (unsigned int)packed << shift;
    for (unsigned int channel = 0u; channel < count; channel += 1u)
    {
        values[channel] = (float)((color >> (24u - (8u * channel))) & 0xffu) / 255.0f;
    }
}

unsigned int reddo2d_skeleton_curves(const Reddo2dSkeletonCfg *args)
{
    const Reddo2dKey *const key = args->key_read;
    if (key->timeline >= REDDO2D_TIMELINE_EVENT)
    {
        return 0u;
    }
    const unsigned int line = key->timeline;
    const unsigned int kind = (line == REDDO2D_TIMELINE_MIX)
                                  ? args->skeleton_read->constraints[REDDO2D_SKELETON_INDEX(key->target)].kind
                                  : 0u;
    const unsigned int count = (line == REDDO2D_TIMELINE_MIX) ? s_curve_mixes[kind] : s_curve_counts[line];
    float values[REDDO2D_CURVES] = {0.0f};
    // the seventh curve is a channel of a dark color, which the channels below give
    for (unsigned int at = 0u; (at < count) && (at < REDDO2D_KEY_VALUES); at += 1u)
    {
        // a value of a key that a curve goes through is far inside the range of a float
        values[at] = (float)key->value[at];
    }
    const int color = (line == REDDO2D_TIMELINE_RGBA) || (line == REDDO2D_TIMELINE_RGB) ||
                      (line == REDDO2D_TIMELINE_RGBA2) || (line == REDDO2D_TIMELINE_RGB2);
    if (color)
    {
        const unsigned int light = ((line == REDDO2D_TIMELINE_RGBA) || (line == REDDO2D_TIMELINE_RGBA2)) ? 4u : 3u;
        skeleton_channels(key->value[0], light, values);
        if (count > light)
        {
            skeleton_channels(key->value[1], 3u, values + light);
        }
    }
    // a deform key goes from 0 at its time to 1 at the time of the next key
    values[0] = (line == REDDO2D_TIMELINE_DEFORM) ? (args->end ? 1.0f : 0.0f) : values[0];
    if (args->values_out != NULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->values_out, .src = values, .bytes = sizeof(values));
    }
    return count;
}

// The curve of its own of `key`, with `curves` curves, from the `count` words at `words`, which start with `curve`.
// The count of the words that it takes goes into `taken`. The answer is REDDO2D_READ, or a refusal
static unsigned int skeleton_own_read(const StatementWord *words, unsigned int count, unsigned int curves,
                                      unsigned int *taken, Reddo2dKey *key)
{
    unsigned int curve = REDDO2D_CURVE_LINEAR;
    if (count < 2u)
    {
        return REDDO2D_WORD_COUNT;
    }
    const unsigned int answer = statement_code(words[1], &g_skeleton_words[SKELETON_WORDS_CURVE], &curve);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    const unsigned int handles = (curve == REDDO2D_CURVE_BEZIER) ? (4u * curves) : 0u;
    if (count < (2u + handles))
    {
        return REDDO2D_WORD_COUNT;
    }
    for (unsigned int at = 0u; at < handles; at += 1u)
    {
        double number = 0.0;
        if (statement_number(words[2u + at], &number) != REDDO2D_READ)
        {
            return REDDO2D_NUMBER;
        }
        // a handle is a time or a value of a key, far inside the range of a float
        key->handles[at / 4u][at % 4u] = (float)number;
    }
    key->owned = 1u;
    key->own = curve;
    *taken = 2u + handles;
    return REDDO2D_READ;
}

unsigned int skeleton_curve_read(const SkeletonRead *read, Reddo2dKey *key, const StatementWord *words,
                                 unsigned int count)
{
    const unsigned int curves =
        EMBED_CALL(reddo2d_skeleton.curves, Reddo2dSkeletonCfg, .skeleton_read = read->skeleton, .key_read = key);
    if (curves == 0u)
    {
        return REDDO2D_WORD_COUNT;
    }
    unsigned int at = 0u;
    const unsigned int answer =
        statement_word_is(words[0], "curve") ? skeleton_own_read(words, count, curves, &at, key) : REDDO2D_READ;
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    // the states of the handles of the key, as Spine names them, each once and in this order
    static const char *const s_states[2] = {"automatic", "separate"};
    unsigned int *const states[2] = {&key->automatic, &key->separate};
    for (unsigned int state = 0u; (state < 2u) && (at < count); state += 1u)
    {
        const int named = statement_word_is(words[at], s_states[state]);
        *states[state] = (unsigned int)named;
        at += (unsigned int)named;
    }
    return (at == count) ? REDDO2D_READ : ((at == 0u) ? REDDO2D_UNKNOWN : REDDO2D_WORD_COUNT);
}
