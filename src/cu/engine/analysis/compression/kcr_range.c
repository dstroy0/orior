// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// kcr_range.c: the range coder, its adaptive probabilities, the mixer of the token models, and the code of one value
#include "kcr_internal.h"
#include "memoria_operor/memoria_operor.h"

void kcr_range_start(KcrRange *range, unsigned int role, unsigned char *bytes, unsigned long long capacity)
{
    range->role = role;
    range->low = 0ULL;
    range->range = 0xFFFFFFFFu;
    range->code = 0u;
    range->cache = 0u;
    range->cache_size = 1ULL;
    range->bytes = bytes;
    range->capacity = capacity;
    range->at = 0ULL;
    range->overflow = 0;
    range->lead = (role == KCR_ROLE_ENCODE) ? 1 : 0;
    if (role == KCR_ROLE_DECODE)
    {
        // the code's first byte is the 0 that the stream does not hold
        for (unsigned int count = 0u; count < 4u; count += 1u)
        {
            range->code = (range->code << 8) | kcr_range_take(range);
        }
    }
}

unsigned long long kcr_range_finish(KcrRange *range)
{
    if (range->role == KCR_ROLE_ENCODE)
    {
        kcr_range_close(range);
        if ((range->overflow == 0) && (range->at != 0ULL))
        {
            range->at -= EMBED_CALL(memor.run_last, MemoriaCfg, .src = range->bytes, .bytes = (size_t)range->at,
                                    .val = 0u);
        }
    }
    return range->at;
}

// The stretch, the squash's inverse, as a table over the 4,096 probabilities
static void kcr_stretch_fill(short *stretch)
{
    unsigned int filled = 0u;
    for (int x = -2047; x <= 2047; x += 1)
    {
        const unsigned int reached = (unsigned int)kcr_squash(x);
        while ((filled <= reached) && (filled < KCR_STRETCH_SIZE))
        {
            stretch[filled] = (short)x;
            filled += 1u;
        }
    }
    while (filled < KCR_STRETCH_SIZE)
    {
        stretch[filled] = 2047;
        filled += 1u;
    }
}

// The mixer's weights are in 1/65536. A weight of 65536 passes its input as it is
#define KCR_MIX_ONE 65536
#define KCR_MIX_START 22000
#define KCR_MIX_LEARN_SHIFT 14

// One token decision's mix: the three models' stretched probabilities, the squashed sum and the chance of a 0
typedef struct
{
    int first;
    int second;
    int third;
    int one;
    unsigned int zero;
} KcrMix;

#define KCR_MIX_BIAS 256

// The mix of three models in the logistic domain: the weighted sum of their stretched probabilities and a bias,
// squashed. It reads the models and changes none of them.
//
// The four inputs stay in registers. The compiler stored them as four words and read them back as one vector.
// The core cannot forward four narrow stores into one wide load. Thus the read stalled at each decision
EMBED_INLINE void kcr_mix_predict(const KcrModel *model, const KcrProb *token, const KcrProb *second,
                                  const KcrProb *third, const int *weights, KcrMix *mix)
{
    mix->first = model->stretch[kcr_one_4096(token)];
    mix->second = model->stretch[kcr_one_4096(second)];
    mix->third = model->stretch[kcr_one_4096(third)];
    const long long dot = ((long long)weights[0] * (long long)mix->first) +
                          ((long long)weights[1] * (long long)mix->second) +
                          ((long long)weights[2] * (long long)mix->third) +
                          ((long long)weights[3] * (long long)KCR_MIX_BIAS);
    const long long scaled = dot >> 16;
    mix->one = kcr_squash((scaled > 2047LL) ? 2047 : ((scaled < -2047LL) ? -2047 : (int)scaled));
    const unsigned int zero = (unsigned int)(4096 - mix->one) << 4;
    mix->zero = (zero < KCR_PROB_MIN) ? KCR_PROB_MIN : ((zero > KCR_PROB_MAX) ? KCR_PROB_MAX : zero);
}

// After the decision, each model and the weights learn from it
EMBED_INLINE void kcr_mix_learn(const KcrMix *mix, KcrProb *token, KcrProb *second, KcrProb *third, int *weights,
                                unsigned int coded)
{
    const int error = ((int)coded << 12) - mix->one;
    weights[0] += (mix->first * error) >> KCR_MIX_LEARN_SHIFT;
    weights[1] += (mix->second * error) >> KCR_MIX_LEARN_SHIFT;
    weights[2] += (mix->third * error) >> KCR_MIX_LEARN_SHIFT;
    weights[3] += (KCR_MIX_BIAS * error) >> KCR_MIX_LEARN_SHIFT;
    kcr_prob_update(token, coded);
    kcr_prob_update(second, coded);
    kcr_prob_update(third, coded);
}

static void kcr_prob_reset(KcrProb *probs, unsigned long long count)
{
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        probs[at].fast = (unsigned short)KCR_PROB_HALF;
        probs[at].slow = (unsigned short)KCR_PROB_HALF;
        probs[at].seen = 0u;
    }
}

void kcr_model_reset(KcrModel *model, unsigned int mix)
{
    kcr_prob_reset(&model->token[0][0][0], (unsigned long long)KCR_CLASSES * KCR_BUCKETS * KCR_TOKENS);
    kcr_prob_reset(&model->second[0][0], (unsigned long long)KCR_SECOND_CONTEXTS * KCR_TOKENS);
    kcr_prob_reset(&model->third[0][0], (unsigned long long)KCR_THIRD_CONTEXTS * KCR_TOKENS);
    kcr_prob_reset(&model->mantissa[0][0][0], (unsigned long long)KCR_CLASSES * KCR_TOKENS * 3ULL);
    kcr_prob_reset(&model->sign[0][0], (unsigned long long)KCR_CLASSES * KCR_SIGN_CONTEXTS);
    // each model starts at a third of the say, near a plain average, and the bias at none
    for (unsigned int class_at = 0u; class_at < KCR_CLASSES; class_at += 1u)
    {
        for (unsigned int step = 0u; step < KCR_TOKENS; step += 1u)
        {
            for (unsigned int input = 0u; input < 3u; input += 1u)
            {
                model->weight[class_at][step][input] = KCR_MIX_START;
            }
            model->weight[class_at][step][3] = 0;
        }
    }
    kcr_stretch_fill(model->stretch);
    model->mix = mix;
}

void kcr_probs_reset(KcrProb *probs, unsigned long long count)
{
    kcr_prob_reset(probs, count);
}

unsigned int kcr_range_bit(KcrRange *range, KcrProb *prob, unsigned int bit)
{
    return (range->role == KCR_ROLE_ENCODE) ? kcr_bit(range, prob, bit, KCR_ROLE_ENCODE)
                                            : kcr_bit(range, prob, bit, KCR_ROLE_DECODE);
}

unsigned int kcr_range_even(KcrRange *range, unsigned int bit)
{
    return (range->role == KCR_ROLE_ENCODE) ? kcr_bit_even(range, bit, KCR_ROLE_ENCODE)
                                            : kcr_bit_even(range, bit, KCR_ROLE_DECODE);
}

void kcr_model_class_taken(KcrModel *into, const KcrModel *from, unsigned int class_at)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = into->token[class_at], .src = from->token[class_at],
               .bytes = sizeof(into->token[class_at]));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = into->weight[class_at], .src = from->weight[class_at],
               .bytes = sizeof(into->weight[class_at]));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = into->mantissa[class_at], .src = from->mantissa[class_at],
               .bytes = sizeof(into->mantissa[class_at]));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = into->sign[class_at], .src = from->sign[class_at],
               .bytes = sizeof(into->sign[class_at]));
}

void kcr_model_shared_taken(KcrModel *into, const KcrModel *from)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = into->second, .src = from->second, .bytes = sizeof(into->second));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = into->third, .src = from->third, .bytes = sizeof(into->third));
}

// One value in one role. Its bit length goes in unary, each step a decision of its own. The two mantissa bits under
// the leading one take models, and the rest go at even odds. The sign goes last
EMBED_INLINE void kcr_value_code_as(KcrRange *range, KcrModel *model, const KcrContexts *contexts, int *value,
                                    unsigned int role)
{
    const unsigned int class_at = contexts->class_at;
    const unsigned long long magnitude = (role == KCR_ROLE_ENCODE) ? kcr_magnitude(*value) : 0ULL;
    const unsigned int length_in = kcr_bit_length(magnitude);
    // Each model's row of steps for this value, taken once. The loop then indexes each row by the step alone. A full
    // index of each table at each step took a fifth of the coder's instructions
    KcrProb *const token_row = model->token[class_at][contexts->bucket];
    KcrProb *const second_row = model->second[contexts->second];
    KcrProb *const third_row = model->third[contexts->third];
    int(*const weight_row)[KCR_MIX_INPUTS] = model->weight[class_at];
    unsigned int length = 0u;
    if (model->mix != 0u)
    {
        // The mix of step k + 1 goes before the decision of step k. It reads its own rows and weights, and the
        // update of step k leaves them alone. Thus it is the mix that step k + 1 would take after it. A missed
        // prediction of the decision then waits on the range alone, where it waited on the whole mix again
        KcrMix next;
        kcr_mix_predict(model, &token_row[0], &second_row[0], &third_row[0], weight_row[0], &next);
        while (length < 32u)
        {
            const unsigned int step = (length < (KCR_TOKENS - 1u)) ? length : (KCR_TOKENS - 1u);
            const unsigned int bit = (length_in > length) ? 1u : 0u;
            const KcrMix current = next;
            if ((step + 1u) < 32u)
            {
                kcr_mix_predict(model, &token_row[step + 1u], &second_row[step + 1u], &third_row[step + 1u],
                                weight_row[step + 1u], &next);
            }
            const unsigned int more = kcr_code(range, current.zero, bit, role);
            kcr_mix_learn(&current, &token_row[step], &second_row[step], &third_row[step], weight_row[step], more);
            if (more == 0u)
            {
                break;
            }
            length += 1u;
        }
    }
    else
    {
        while (length < 32u)
        {
            const unsigned int step = (length < (KCR_TOKENS - 1u)) ? length : (KCR_TOKENS - 1u);
            const unsigned int bit = (length_in > length) ? 1u : 0u;
            if (kcr_bit(range, &token_row[step], bit, role) == 0u)
            {
                break;
            }
            length += 1u;
        }
    }
    if (length == 0u)
    {
        *value = 0;
        return;
    }
    unsigned long long decoded = 1ULL;
    for (unsigned int position = length - 1u; position > 0u; position -= 1u)
    {
        const unsigned int bit_in = (unsigned int)((magnitude >> (position - 1u)) & 1ULL);
        unsigned int bit = 0u;
        if (position == (length - 1u))
        {
            bit = kcr_bit(range, &model->mantissa[class_at][length][0], bit_in, role);
        }
        else if (position == (length - 2u))
        {
            bit = kcr_bit(range, &model->mantissa[class_at][length][1u + (unsigned int)(decoded & 1ULL)], bit_in, role);
        }
        else
        {
            bit = kcr_bit_even(range, bit_in, role);
        }
        decoded = (decoded << 1) | bit;
    }
    const unsigned int negative = kcr_bit(range, &model->sign[class_at][contexts->sign],
                                          (role == KCR_ROLE_ENCODE) ? ((*value < 0) ? 1u : 0u) : 0u, role);
    // the sign goes on in 64 bits: INT_MIN's magnitude, 2^31, is no int, and C defines no negation of it as an int
    *value = (int)((negative != 0u) ? -(long long)decoded : (long long)decoded);
}

// The role is a constant in each copy of the value's code. Thus the encoder and the decoder each compile without the
// other's branches, where a test of the role at each decision cost both
void kcr_value_code(KcrRange *range, KcrModel *model, const KcrContexts *contexts, int *value)
{
    if (range->role == KCR_ROLE_ENCODE)
    {
        kcr_value_code_as(range, model, contexts, value, KCR_ROLE_ENCODE);
    }
    else
    {
        kcr_value_code_as(range, model, contexts, value, KCR_ROLE_DECODE);
    }
}
