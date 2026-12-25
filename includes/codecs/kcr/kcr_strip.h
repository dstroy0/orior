// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// kcr_strip.h: the strip coder of one large floor, which the host and the device both compile.
//
// A floor's band goes in strips of KCR_STRIP_COLUMNS columns. Each strip codes its rows down the band, one row a
// round, and each row across its columns. Strip k of a band starts one round after strip k - 1. Thus the west and the
// north-west neighbors of a value are in a round before its own. The north-east neighbor is in the same round, in the
// strip to the right.
//
// A thread that codes the strips of a round from right to left reads each neighbor coded. A device that codes the
// strips of a round at once codes their columns in step.
//
// The strips of a floor share one model. Each strip reads the slow estimates of the shared model. It also keeps a model
// of its own. That model has its own probabilities, a mixer of seven inputs, an APM, and a small mixer for each
// mantissa and sign bit.
// After each round, each shared cell learns the round's decisions as counts of 0s and 1s. The order of the decisions
// changes nothing, and the device merges the cells at once
#ifndef KCR_STRIP_H
#define KCR_STRIP_H

#include "../../base/error_frame/error_frame.h"
#include "kcr_core.h"

// the columns of one strip
#define KCR_STRIP_COLUMNS 64u

// The points of an APM: 33 points 128 apart over the logistic domain. Each point is a chance of a 1 in 1/65536
#define KCR_APM_POINTS 33u
typedef int KcrApm[KCR_TOKENS][KCR_BUCKETS][KCR_APM_POINTS];

// A strip's mixer: its own three models, the shared model's three slow estimates, and the bias
#define KCR_STRIP_INPUTS 7u
#define KCR_STRIP_WEIGHT_START 11000

// A strip's small mixer of one mantissa or sign bit: its own probability, the shared slow estimate, and the bias
#define KCR_SMALL_INPUTS 3u
#define KCR_SMALL_WEIGHT_START 65536

#define KCR_STRIP_BIAS 256
#define KCR_STRIP_LEARN_SHIFT 14

// The model of one strip. A strip codes one band, and so one class. It holds the cells of that class alone
typedef struct
{
    KcrProb token[KCR_BUCKETS][KCR_TOKENS];
    KcrProb second[KCR_SECOND_CONTEXTS][KCR_TOKENS];
    KcrProb third[KCR_THIRD_CONTEXTS][KCR_TOKENS];
    KcrProb mantissa[KCR_TOKENS][3];
    KcrProb sign[KCR_SIGN_CONTEXTS];
    int weight[KCR_TOKENS][KCR_STRIP_INPUTS];
    int mantissa_weight[KCR_TOKENS][3][KCR_SMALL_INPUTS];
    int sign_weight[KCR_SIGN_CONTEXTS][KCR_SMALL_INPUTS];
    KcrApm apm;
} KcrStripModel;

// One strip: its band, its first column and its count of columns, the rows of its band, and the step it starts at.
// Its round is that step over KCR_STRIP_COLUMNS
typedef struct
{
    unsigned int band;
    unsigned int class_at;
    unsigned long long column;
    unsigned long long columns;
    unsigned long long rows;
    unsigned long long start;
} KcrStrip;

// A strip's mixers at their start. Each mixer weighs its six models alike and the bias at none. Each small mixer takes
// the strip's own estimate alone
KCR_CORE void kcr_strip_mixers_begun(KcrStripModel *own)
{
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
}

// Each point of an APM at its start: the squash of its place
KCR_CORE void kcr_apm_reset(int *points, unsigned long long count)
{
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        points[at] = kcr_squash(((int)(at % KCR_APM_POINTS) - 16) * 128) * 16;
    }
}

// The APM's chance of a 1 in 1/4096 at the logistic `logit`, blended with the mixer's `one`: a quarter the mixer and
// three quarters the APM. `low` and `within` take the point below and the place between the two points
KCR_CORE int kcr_apm_refined(const int *points, int logit, int one, unsigned int *low, int *within)
{
    const int place = logit + 2048;
    *low = (unsigned int)(place >> 7);
    *within = place & 127;
    const int refined = ((points[*low] * (128 - *within)) + (points[*low + 1u] * *within)) >> 11;
    const int final_one = (one + (3 * refined)) >> 2;
    return (final_one < 1) ? 1 : ((final_one > 4095) ? 4095 : final_one);
}

// the two points around the decision learn it, each by its share of the place between them
KCR_CORE void kcr_apm_learn(int *points, unsigned int low, int within, unsigned int coded)
{
    const int target = (int)coded << 16;
    points[low] += ((target - points[low]) * (128 - within)) >> 14;
    points[low + 1u] += ((target - points[low + 1u]) * within) >> 14;
}

// One value of the head in one role: today's mix of three models, refined by the plane's APM
KCR_CORE void kcr_head_value(KcrRange *range, KcrModel *model, KcrApm *apm, const KcrContexts *contexts, int *value,
                             unsigned int role)
{
    const unsigned int class_at = contexts->class_at;
    const unsigned long long magnitude = (role == KCR_ROLE_ENCODE) ? kcr_magnitude(*value) : 0ULL;
    const unsigned int length_in = kcr_bit_length(magnitude);
    KcrProb *const token_row = model->token[class_at][contexts->bucket];
    KcrProb *const second_row = model->second[contexts->second];
    KcrProb *const third_row = model->third[contexts->third];
    unsigned int length = 0u;
    while (length < 32u)
    {
        const unsigned int step = (length < (KCR_TOKENS - 1u)) ? length : (KCR_TOKENS - 1u);
        const unsigned int bit = (length_in > length) ? 1u : 0u;
        int *const weights = model->weight[class_at][step];
        const int in[4] = {model->stretch[kcr_one_4096(&token_row[step])],
                           model->stretch[kcr_one_4096(&second_row[step])],
                           model->stretch[kcr_one_4096(&third_row[step])], KCR_STRIP_BIAS};
        long long dot = 0LL;
        for (unsigned int input = 0u; input < 4u; input += 1u)
        {
            dot += (long long)weights[input] * (long long)in[input];
        }
        const int logit = kcr_logit_clamped(dot);
        const int one = kcr_squash(logit);
        int *const points = (*apm)[step][contexts->bucket];
        unsigned int low = 0u;
        int within = 0;
        const int final_one = kcr_apm_refined(points, logit, one, &low, &within);
        const unsigned int more = kcr_code(range, kcr_zero_of(final_one), bit, role);
        kcr_apm_learn(points, low, within, more);
        const int error = ((int)more << 12) - one;
        for (unsigned int input = 0u; input < 4u; input += 1u)
        {
            weights[input] += (in[input] * error) >> KCR_STRIP_LEARN_SHIFT;
        }
        kcr_prob_update(&token_row[step], more);
        kcr_prob_update(&second_row[step], more);
        kcr_prob_update(&third_row[step], more);
        if (more == 0u)
        {
            break;
        }
        length += 1u;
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
    *value = (int)((negative != 0u) ? -(long long)decoded : (long long)decoded);
}

// The mix of a mantissa or sign bit: the small mixer's inputs and its chance of a 1
typedef struct
{
    int in[KCR_SMALL_INPUTS];
    int one;
} KcrSmallMix;

// The small mix of a bit: its own probability, the shared slow estimate and the bias. It changes no model
KCR_CORE void kcr_small_predicted(const KcrModel *shared, const KcrProb *own, const KcrProb *slow, const int *weights,
                                  KcrSmallMix *mix)
{
    mix->in[0] = shared->stretch[kcr_one_4096(own)];
    mix->in[1] = shared->stretch[kcr_slow_one_4096(slow)];
    mix->in[2] = KCR_STRIP_BIAS;
    const long long dot = ((long long)weights[0] * mix->in[0]) + ((long long)weights[1] * mix->in[1]) +
                          ((long long)weights[2] * mix->in[2]);
    mix->one = kcr_squash(kcr_logit_clamped(dot));
}

// the small mixer and its own probability learn the coded bit of the mix
KCR_CORE void kcr_small_learned(KcrProb *own, int *weights, const KcrSmallMix *mix, unsigned int coded)
{
    const int error = ((int)coded << 12) - mix->one;
    for (unsigned int input = 0u; input < KCR_SMALL_INPUTS; input += 1u)
    {
        weights[input] += (mix->in[input] * error) >> KCR_STRIP_LEARN_SHIFT;
    }
    kcr_prob_update(own, coded);
}

// One mantissa or sign bit of a strip through its small mixer. The mixer and its own probability learn the bit
KCR_CORE unsigned int kcr_small_bit(KcrRange *range, const KcrModel *shared, KcrProb *own, const KcrProb *slow,
                                    int *weights, unsigned int bit, unsigned int role)
{
    KcrSmallMix mix;
    kcr_small_predicted(shared, own, slow, weights, &mix);
    const unsigned int coded = kcr_code(range, kcr_zero_of(mix.one), bit, role);
    kcr_small_learned(own, weights, &mix, coded);
    return coded;
}

// One token decision's mix in a strip: the seven inputs, the mixer's chance of a 1, and the APM's place and its
// refined chance
typedef struct
{
    int in[KCR_STRIP_INPUTS];
    int one;
    int final_one;
    unsigned int low;
    int within;
} KcrStripMix;

// The mix of step `step`. It reads the strip's model and the shared model, and it changes neither
KCR_CORE void kcr_strip_mix_predicted(const KcrStripModel *own, const KcrModel *shared, KcrProb *const own_rows[3],
                                      const KcrProb *const shared_rows[3], unsigned int bucket, unsigned int step,
                                      KcrStripMix *mix)
{
    const int *const weights = own->weight[step];
    for (unsigned int model = 0u; model < 3u; model += 1u)
    {
        mix->in[model] = shared->stretch[kcr_one_4096(&own_rows[model][step])];
        mix->in[3u + model] = shared->stretch[kcr_slow_one_4096(&shared_rows[model][step])];
    }
    mix->in[6] = KCR_STRIP_BIAS;
    long long dot = 0LL;
    for (unsigned int input = 0u; input < KCR_STRIP_INPUTS; input += 1u)
    {
        dot += (long long)weights[input] * (long long)mix->in[input];
    }
    const int logit = kcr_logit_clamped(dot);
    mix->one = kcr_squash(logit);
    mix->final_one = kcr_apm_refined(own->apm[step][bucket], logit, mix->one, &mix->low, &mix->within);
}

// The cells of step `step` learn its decision `more`: the APM's two points, the mixer's weights and the three own
// probabilities. No other step reads or writes these cells
KCR_CORE void kcr_strip_step_learned(KcrStripModel *own, KcrProb *const own_rows[3], unsigned int bucket,
                                     unsigned int step, const KcrStripMix *mix, unsigned int more)
{
    kcr_apm_learn(own->apm[step][bucket], mix->low, mix->within, more);
    const int error = ((int)more << 12) - mix->one;
    int *const weights = own->weight[step];
    for (unsigned int input = 0u; input < KCR_STRIP_INPUTS; input += 1u)
    {
        weights[input] += (mix->in[input] * error) >> KCR_STRIP_LEARN_SHIFT;
    }
    for (unsigned int model = 0u; model < 3u; model += 1u)
    {
        kcr_prob_update(&own_rows[model][step], more);
    }
}

// One value of a strip in one role, from the strip's own model and the shared model's slow estimates. The shared
// model does not change here. It learns the round's decisions after the round, through kcr_prob_merged
KCR_CORE void kcr_strip_value(KcrRange *range, KcrStripModel *own, const KcrModel *shared, const KcrContexts *contexts,
                              int *value, unsigned int role)
{
    const unsigned int class_at = contexts->class_at;
    const unsigned long long magnitude = (role == KCR_ROLE_ENCODE) ? kcr_magnitude(*value) : 0ULL;
    const unsigned int length_in = kcr_bit_length(magnitude);
    KcrProb *const own_rows[3] = {own->token[contexts->bucket], own->second[contexts->second],
                                  own->third[contexts->third]};
    const KcrProb *const shared_rows[3] = {shared->token[class_at][contexts->bucket], shared->second[contexts->second],
                                           shared->third[contexts->third]};
    // The mix of step k + 1 goes before the decision of step k, as in kcr_value_code. It reads its own rows, weights and
    // points, and the learning of step k leaves them alone
    KcrStripMix next;
    kcr_strip_mix_predicted(own, shared, own_rows, shared_rows, contexts->bucket, 0u, &next);
    unsigned int length = 0u;
    while (length < 32u)
    {
        const unsigned int bit = (length_in > length) ? 1u : 0u;
        const KcrStripMix current = next;
        if ((length + 1u) < 32u)
        {
            kcr_strip_mix_predicted(own, shared, own_rows, shared_rows, contexts->bucket, length + 1u, &next);
        }
        const unsigned int more = kcr_code(range, kcr_zero_of(current.final_one), bit, role);
        kcr_strip_step_learned(own, own_rows, contexts->bucket, length, &current, more);
        if (more == 0u)
        {
            break;
        }
        length += 1u;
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
        unsigned int slot = 3u;
        if (position == (length - 1u))
        {
            slot = 0u;
        }
        else if (position == (length - 2u))
        {
            slot = 1u + (unsigned int)(decoded & 1ULL);
        }
        const unsigned int bit =
            (slot < 3u) ? kcr_small_bit(range, shared, &own->mantissa[length][slot],
                                        &shared->mantissa[class_at][length][slot], own->mantissa_weight[length][slot],
                                        bit_in, role)
                        : kcr_bit_even(range, bit_in, role);
        decoded = (decoded << 1) | bit;
    }
    const unsigned int negative =
        kcr_small_bit(range, shared, &own->sign[contexts->sign], &shared->sign[class_at][contexts->sign],
                      own->sign_weight[contexts->sign], (role == KCR_ROLE_ENCODE) ? ((*value < 0) ? 1u : 0u) : 0u,
                      role);
    *value = (int)((negative != 0u) ? -(long long)decoded : (long long)decoded);
}

#if defined(__CUDACC__)
// One value of a strip in one role by the 32 threads of a warp. Each thread calls it with the same arguments, and
// `range` is the thread's own copy. The bytes are those of kcr_strip_value.
//
// The mix of a step reads the cells of that step alone, and the decision of a step changes them alone. Thus each
// thread first mixes the step of its lane. Then each thread codes the decisions alike, with each step's chance from
// its lane. Then each thread learns the step of its lane. The mantissa and the sign go the same way: the first four
// lanes mix the three slots and the sign
__device__ static inline void kcr_strip_value_warp(KcrRange *range, KcrStripModel *own, const KcrModel *shared,
                                                   const KcrContexts *contexts, int *value, unsigned int role)
{
    const unsigned int lane = threadIdx.x & 31u;
    const unsigned int class_at = contexts->class_at;
    const unsigned int bucket = contexts->bucket;
    const unsigned long long magnitude = (role == KCR_ROLE_ENCODE) ? kcr_magnitude(*value) : 0ULL;
    const unsigned int length_in = kcr_bit_length(magnitude);
    KcrProb *const own_rows[3] = {own->token[bucket], own->second[contexts->second], own->third[contexts->third]};
    const KcrProb *const shared_rows[3] = {shared->token[class_at][bucket], shared->second[contexts->second],
                                           shared->third[contexts->third]};
    KcrStripMix mix;
    kcr_strip_mix_predicted(own, shared, own_rows, shared_rows, bucket, lane, &mix);
    unsigned int length = 0u;
    while (length < 32u)
    {
        const int final_one = __shfl_sync(0xFFFFFFFFu, mix.final_one, (int)length);
        const unsigned int more = kcr_code(range, kcr_zero_of(final_one), (length_in > length) ? 1u : 0u, role);
        if (more == 0u)
        {
            break;
        }
        length += 1u;
    }
    // the steps of the decisions are 0 to the length, and 31 at most
    if (lane <= length)
    {
        kcr_strip_step_learned(own, own_rows, bucket, lane, &mix, (lane < length) ? 1u : 0u);
    }
    if (length == 0u)
    {
        *value = 0;
        __syncwarp();
        return;
    }
    // lanes 0 to 2 mix the mantissa's three slots, and lane 3 the sign
    const unsigned int sign = contexts->sign;
    const unsigned int slot = (lane < 3u) ? lane : 0u;
    KcrProb *const small_own = (lane == 3u) ? &own->sign[sign] : &own->mantissa[length][slot];
    const KcrProb *const small_slow =
        (lane == 3u) ? &shared->sign[class_at][sign] : &shared->mantissa[class_at][length][slot];
    int *const small_weights = (lane == 3u) ? own->sign_weight[sign] : own->mantissa_weight[length][slot];
    KcrSmallMix small;
    kcr_small_predicted(shared, small_own, small_slow, small_weights, &small);
    unsigned long long decoded = 1ULL;
    unsigned int slot_coded[3] = {2u, 2u, 2u};
    for (unsigned int position = length - 1u; position > 0u; position -= 1u)
    {
        const unsigned int bit_in = (unsigned int)((magnitude >> (position - 1u)) & 1ULL);
        unsigned int used = 3u;
        if (position == (length - 1u))
        {
            used = 0u;
        }
        else if (position == (length - 2u))
        {
            used = 1u + (unsigned int)(decoded & 1ULL);
        }
        const int one = __shfl_sync(0xFFFFFFFFu, small.one, (int)((used < 3u) ? used : 0u));
        const unsigned int bit = kcr_code(range, (used < 3u) ? kcr_zero_of(one) : KCR_PROB_HALF, bit_in, role);
        slot_coded[(used < 3u) ? used : 0u] = (used < 3u) ? bit : slot_coded[0];
        decoded = (decoded << 1) | bit;
    }
    const int sign_one = __shfl_sync(0xFFFFFFFFu, small.one, 3);
    const unsigned int negative =
        kcr_code(range, kcr_zero_of(sign_one), (role == KCR_ROLE_ENCODE) ? ((*value < 0) ? 1u : 0u) : 0u, role);
    if ((lane < 3u) && (slot_coded[lane] < 2u))
    {
        kcr_small_learned(small_own, small_weights, &small, slot_coded[lane]);
    }
    if (lane == 3u)
    {
        kcr_small_learned(small_own, small_weights, &small, negative);
    }
    *value = (int)((negative != 0u) ? -(long long)decoded : (long long)decoded);
    __syncwarp();
}
#endif

// The shared model's probabilities as one list of cells. The token cells come first, then the second, third, mantissa
// and sign cells, each in the order of its array
#define KCR_CELLS_TOKEN (KCR_CLASSES * KCR_BUCKETS * KCR_TOKENS)
#define KCR_CELLS_SECOND (KCR_SECOND_CONTEXTS * KCR_TOKENS)
#define KCR_CELLS_THIRD (KCR_THIRD_CONTEXTS * KCR_TOKENS)
#define KCR_CELLS_MANTISSA (KCR_CLASSES * KCR_TOKENS * 3u)
#define KCR_CELLS_SIGN (KCR_CLASSES * KCR_SIGN_CONTEXTS)
#define KCR_CELLS (KCR_CELLS_TOKEN + KCR_CELLS_SECOND + KCR_CELLS_THIRD + KCR_CELLS_MANTISSA + KCR_CELLS_SIGN)

// the decisions of one value at most: 32 token steps of 3 models, 2 mantissa bits and the sign
#define KCR_VALUE_DECISIONS ((32u * 3u) + 3u)

// the probability of cell `cell` in `model`
KCR_CORE KcrProb *kcr_cell_prob(KcrModel *model, unsigned int cell)
{
    if (cell < KCR_CELLS_TOKEN)
    {
        return &model->token[0][0][0] + cell;
    }
    cell -= KCR_CELLS_TOKEN;
    if (cell < KCR_CELLS_SECOND)
    {
        return &model->second[0][0] + cell;
    }
    cell -= KCR_CELLS_SECOND;
    if (cell < KCR_CELLS_THIRD)
    {
        return &model->third[0][0] + cell;
    }
    cell -= KCR_CELLS_THIRD;
    if (cell < KCR_CELLS_MANTISSA)
    {
        return &model->mantissa[0][0][0] + cell;
    }
    return &model->sign[0][0] + (cell - KCR_CELLS_MANTISSA);
}

// The cells and the bits of each decision that kcr_strip_value took for `value`, into `cells` and `bits`, which hold
// KCR_VALUE_DECISIONS. The answer is their count
KCR_CORE unsigned int kcr_strip_decisions(const KcrContexts *contexts, int value, unsigned int *cells, unsigned char *bits)
{
    const unsigned int class_at = contexts->class_at;
    const unsigned long long magnitude = kcr_magnitude(value);
    const unsigned int length_in = kcr_bit_length(magnitude);
    const unsigned int token = ((class_at * KCR_BUCKETS) + contexts->bucket) * KCR_TOKENS;
    const unsigned int second = KCR_CELLS_TOKEN + (contexts->second * KCR_TOKENS);
    const unsigned int third = KCR_CELLS_TOKEN + KCR_CELLS_SECOND + (contexts->third * KCR_TOKENS);
    const unsigned int mantissa = KCR_CELLS_TOKEN + KCR_CELLS_SECOND + KCR_CELLS_THIRD;
    const unsigned int sign = mantissa + KCR_CELLS_MANTISSA;
    unsigned int count = 0u;
    unsigned int length = 0u;
    while (length < 32u)
    {
        const unsigned char bit = (length_in > length) ? 1u : 0u;
        cells[count] = token + length;
        cells[count + 1u] = second + length;
        cells[count + 2u] = third + length;
        bits[count] = bit;
        bits[count + 1u] = bit;
        bits[count + 2u] = bit;
        count += 3u;
        if (bit == 0u)
        {
            break;
        }
        length += 1u;
    }
    if (length == 0u)
    {
        return count;
    }
    unsigned long long decoded = 1ULL;
    for (unsigned int position = length - 1u; position > 0u; position -= 1u)
    {
        const unsigned char bit = (unsigned char)((magnitude >> (position - 1u)) & 1ULL);
        const unsigned int row = mantissa + (((class_at * KCR_TOKENS) + length) * 3u);
        if (position == (length - 1u))
        {
            cells[count] = row;
            bits[count] = bit;
            count += 1u;
        }
        else if (position == (length - 2u))
        {
            cells[count] = row + 1u + (unsigned int)(decoded & 1ULL);
            bits[count] = bit;
            count += 1u;
        }
        decoded = (decoded << 1) | bit;
    }
    cells[count] = sign + (class_at * KCR_SIGN_CONTEXTS) + contexts->sign;
    bits[count] = (value < 0) ? 1u : 0u;
    return count + 1u;
}

// (1 - 2^-rate)^count in 1/2^31, each product's floor. Every step is an integer. Thus the host and the device agree
KCR_CORE unsigned long long kcr_decay(unsigned int rate, unsigned long long count)
{
    const unsigned long long one = 1ULL << 31;
    unsigned long long base = one - (one >> rate);
    unsigned long long result = one;
    while ((count != 0ULL) && (result != 0ULL))
    {
        if ((count & 1ULL) != 0ULL)
        {
            result = (result * base) >> 31;
        }
        base = (base * base) >> 31;
        count >>= 1;
    }
    return result;
}

// One estimate after `count` steps at its fixed rate toward `target`: target + (estimate - target) times the decay, the
// product's floor, kept from 1 to 65535
KCR_CORE unsigned short kcr_estimate_decayed(unsigned int estimate, unsigned int target, unsigned int rate,
                                             unsigned long long count)
{
    const long long gap = (long long)estimate - (long long)target;
    const long long moved = (long long)target + ((gap * (long long)kcr_decay(rate, count)) >> 31);
    return (unsigned short)((moved < 1LL) ? 1LL : ((moved > 65535LL) ? 65535LL : moved));
}

// A shared probability learns a round's decisions as counts: `zeros` 0s and `ones` 1s. Each step moves it toward the
// mean of the round, the chance of a 0 in 1/65536. The steps while its count is young go one at a time, as
// kcr_prob_update steps. The rest go at once. Thus the order of the round's decisions changes nothing
KCR_CORE void kcr_prob_merged(KcrProb *prob, unsigned int zeros, unsigned int ones)
{
    unsigned long long count = (unsigned long long)zeros + (unsigned long long)ones;
    if (count == 0ULL)
    {
        return;
    }
    const unsigned int target = (unsigned int)(((unsigned long long)zeros * KCR_PROB_ONE) / count);
    while ((count != 0ULL) && (prob->seen < KCR_SEEN_CAP))
    {
        prob->fast = (unsigned short)kcr_prob_step(prob->fast, target, prob->seen, KCR_RATE_FAST);
        prob->slow = (unsigned short)kcr_prob_step(prob->slow, target, prob->seen, KCR_RATE_SLOW);
        prob->seen = (unsigned char)(prob->seen + 1u);
        count -= 1ULL;
    }
    if (count != 0ULL)
    {
        prob->fast = kcr_estimate_decayed(prob->fast, target, KCR_RATE_FAST, count);
        prob->slow = kcr_estimate_decayed(prob->slow, target, KCR_RATE_SLOW, count);
    }
}

// One row of a band: its place on the axes t and y and the index of its column 0 in the lattice. It also holds the
// index of its parent's row on the floor above
typedef struct
{
    unsigned long long t;
    unsigned long long y;
    unsigned long long start;
    unsigned long long parent_row;
} KcrStripRow;

// The row `row` of `band`. A strip finds each row once, and its columns read it
KCR_CORE void kcr_strip_row_found(const unsigned long long stride[4], const KcrBand *band, unsigned long long row,
                                  KcrStripRow *found)
{
    const unsigned long long y = row % band->size[2];
    const unsigned long long z = (row / band->size[2]) % band->size[1];
    const unsigned long long t = row / (band->size[2] * band->size[1]);
    found->t = t;
    found->y = y;
    found->start = ((band->origin[0] + t) * stride[0]) + ((band->origin[1] + z) * stride[1]) +
                   ((band->origin[2] + y) * stride[2]) + (band->origin[3] * stride[3]);
    found->parent_row = (band->parent_ok != 0) ? kcr_parent_row(stride, band, t, z, y) : 0ULL;
}

// The index in the lattice and the contexts of the value at column `x` of the row `found` of `band`. The coder codes
// each neighbor that they read before this value. `previous`, where not 0, is the lattice that the coder coded before
// this one
KCR_CORE unsigned long long kcr_strip_contexts(const unsigned long long stride[4], const KcrBand *band, const int *values,
                                               const int *previous, const KcrStripRow *found, unsigned long long x,
                                               KcrContexts *contexts)
{
    const unsigned long long y = found->y;
    const unsigned long long t = found->t;
    const unsigned long long at = found->start + x;
    const unsigned long long width = band->size[3];
    KcrNeighbors near;
    near.west = (x > 0ULL) ? values[at - 1ULL] : 0;
    near.west2 = (x > 1ULL) ? values[at - 2ULL] : 0;
    near.north = (y > 0ULL) ? values[at - stride[2]] : 0;
    near.north_west = ((y > 0ULL) && (x > 0ULL)) ? values[at - stride[2] - 1ULL] : 0;
    near.north_east = ((y > 0ULL) && ((x + 1ULL) < width)) ? values[at - stride[2] + 1ULL] : 0;
    near.north2 = (y > 1ULL) ? values[at - (2ULL * stride[2])] : 0;
    near.before = (t > 0ULL) ? values[at - stride[0]] : 0;
    near.parent_ok = band->parent_ok;
    near.parent = (band->parent_ok != 0)
                      ? kcr_magnitude(values[found->parent_row + kcr_parent_column(band, x)])
                      : 0ULL;
    near.previous = (previous != 0) ? kcr_magnitude(previous[at]) : 0ULL;
    kcr_contexts_formed(&near, band->class_at, contexts);
    return at;
}

#ifdef __cplusplus
extern "C"
{
#endif
    // One plane's large floors in one role on a device: the floors from `cut` down to 1, as the host codes them. The
    // strips of floor l are `strips` from level_first[l], level_count[l] of them, in level_steps[l] steps. `shared` and
    // `head` are the plane's model and its head's APM after the head. Segment k of `bytes` holds strip k from
    // segment_at[k], with segment_room[k] bytes: its room in an encode and its length in a decode. An encode gives
    // each strip's length and overflow back, and a decode gives the floors' values back into `values`
    typedef struct KcrFloorsJobRequest
    {
        unsigned int role;
        unsigned long long plane[4];
        const KcrBand *bands;
        unsigned int band_count;
        const KcrStrip *strips;
        unsigned int strip_count;
        unsigned int strips_most;
        unsigned int cut;
        const unsigned int *level_first;
        const unsigned int *level_count;
        const unsigned long long *level_steps;
        int *values;
        const int *previous;
        const KcrModel *shared;
        const KcrApm *head;
        unsigned char *bytes;
        unsigned long long bytes_count;
        const unsigned long long *segment_at;
        const unsigned long long *segment_room;
        unsigned long long *segment_length;
        int *segment_overflow;
        EngineError *error;
    } KcrFloorsJobRequest;

    // The strips of the bands of floor `level` in their order, each band's strips from its first column, into
    // `strips`, at most `capacity`. The answer is the count of them all. `*steps` takes the steps of the floor
    unsigned int kcr_strips_of_level(const KcrBand *bands, unsigned int band_count, unsigned int level,
                                     KcrStrip *strips, unsigned int capacity, unsigned long long *steps);

    // A strip's model at the start of its floor. It takes its probabilities from the shared model and its APM from the
    // plane's head. Its mixers take their start values
    void kcr_strip_model_begun(KcrStripModel *own, const KcrModel *shared, const KcrApm *head, unsigned int class_at);

    // A strip's model as it starts after the floor's first step. It takes its probabilities from the shared model, and
    // its mixers and its APM from the strip to its left
    void kcr_strip_model_taken(KcrStripModel *own, const KcrModel *shared, const KcrStripModel *left,
                               unsigned int class_at);
#ifdef __cplusplus
}
#endif

#endif
