// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// kcr_plane.c: the plane path. It predicts each sample from the samples coded before it. It codes the residual in a
// context of the residuals and the activity around it
#include "kcr_internal.h"

static int kcr_min(int a, int b)
{
    return (a < b) ? a : b;
}

static int kcr_max(int a, int b)
{
    return (a > b) ? a : b;
}

static int kcr_predict(unsigned int predictor, int west, int north, int north_west)
{
    if (predictor == KCR_PREDICT_MED)
    {
        // LOCO-I's median edge detector: the smaller neighbor below an edge, the larger above it, a plane between
        if (north_west >= kcr_max(west, north))
        {
            return kcr_min(west, north);
        }
        if (north_west <= kcr_min(west, north))
        {
            return kcr_max(west, north);
        }
        return west + north - north_west;
    }
    if (predictor == KCR_PREDICT_MEAN)
    {
        return (int)tower_floor_shift((long long)west + (long long)north, 1u);
    }
    if (predictor == KCR_PREDICT_GRADIENT)
    {
        return west + north - north_west;
    }
    return 0;
}

// The activity on an octave scale, eight classes: a flat neighborhood and an edge want different token models even
// where the neighbors' magnitudes agree
static unsigned int kcr_gradient_class(unsigned long long gradient)
{
    const unsigned int length = kcr_bit_length(gradient);
    return (length < 8u) ? length : 7u;
}

// round(numerator / denominator) toward minus infinity at the half, for a positive denominator, in exact integers
static long long kcr_divide_round(long long numerator, long long denominator)
{
    const long long twice = (2LL * numerator) + denominator;
    const long long scale = 2LL * denominator;
    const long long quotient = twice / scale;
    return ((twice % scale) != 0LL && (twice < 0LL)) ? (quotient - 1LL) : quotient;
}

// A weight falls with the square of the subpredictor's recent error. Thus one clean neighborhood outvotes a noisy one
#define KCR_WEIGHT_SCALE (1LL << 30)
#define KCR_ERROR_CAP (1LL << 30)

static int kcr_sub_predict(unsigned int sub, int west, int north, int north_west, int north_east)
{
    if (sub == 4u)
    {
        return west;
    }
    if (sub == 5u)
    {
        return north;
    }
    if (sub == 6u)
    {
        return (int)tower_floor_shift((long long)north + (long long)north_east, 1u);
    }
    return kcr_predict(sub, west, north, north_west);
}

// JPEG XL's self-correcting predictor, as libjxl's weighted::State (context_predict.h) computes it, with its
// lossless16 defaults. Values carry 3 extra bits. Each of 4 subpredictors corrects itself by the signed errors that
// the predictor left at W, N, NW and NE. Each weighs by its own recent errors at W, WW, N, NW and NE
#define KCR_SC_EXTRA 3u
#define KCR_SC_ROUND 3LL

typedef struct
{
    int *error;
    int *sub_error[KCR_SC_PREDICTORS];
    long long prediction[KCR_SC_PREDICTORS];
    long long predicted;
    long long max_error;
    unsigned long long row;
} KcrSelfCorrect;

static const unsigned int KCR_SC_WEIGHT[KCR_SC_PREDICTORS] = {13u, 12u, 12u, 12u};

static unsigned int kcr_floor_log2(unsigned long long value)
{
    return kcr_bit_length(value) - 1u;
}

// (1 << 24) / (i + 1), libjxl's divlookup, which its division stands in for
static long long kcr_sc_divide(unsigned long long i)
{
    return (long long)((1ULL << 24) / (i + 1ULL));
}

static long long kcr_sc_error_weight(unsigned long long summed, unsigned int max_weight)
{
    const int shift = ((int)kcr_floor_log2(summed + 1ULL) - 5 > 0) ? ((int)kcr_floor_log2(summed + 1ULL) - 5) : 0;
    return 4LL + (((long long)max_weight * kcr_sc_divide(summed >> shift)) >> shift);
}

static long long kcr_sc_average(const long long *prediction, long long *weight)
{
    unsigned long long sum_weight = 0ULL;
    for (unsigned int sub = 0u; sub < KCR_SC_PREDICTORS; sub += 1u)
    {
        sum_weight += (unsigned long long)weight[sub];
    }
    const unsigned int log_weight = kcr_floor_log2(sum_weight);
    sum_weight = 0ULL;
    for (unsigned int sub = 0u; sub < KCR_SC_PREDICTORS; sub += 1u)
    {
        weight[sub] >>= (log_weight - 4u);
        sum_weight += (unsigned long long)weight[sub];
    }
    long long sum = (long long)(sum_weight >> 1) - 1LL;
    for (unsigned int sub = 0u; sub < KCR_SC_PREDICTORS; sub += 1u)
    {
        sum += prediction[sub] * weight[sub];
    }
    return tower_floor_shift(sum * kcr_sc_divide(sum_weight - 1ULL), 24u);
}

static long long kcr_sc_max(long long a, long long b)
{
    return (a > b) ? a : b;
}

static long long kcr_sc_min(long long a, long long b)
{
    return (a < b) ? a : b;
}

static long long kcr_sc_abs(long long a)
{
    return (a < 0LL) ? -a : a;
}

// the prediction of the sample at (x, y), as weighted::State::Predict does it, with libjxl's edge rules
static int kcr_sc_predict(KcrSelfCorrect *state, const int *values, unsigned long long x, unsigned long long y,
                          unsigned long long width)
{
    const unsigned long long at = (y * width) + x;
    const unsigned long long cur = ((y & 1ULL) != 0ULL) ? 0ULL : (width + 2ULL);
    const unsigned long long prev = ((y & 1ULL) != 0ULL) ? (width + 2ULL) : 0ULL;
    const unsigned long long pos_n = prev + x;
    const unsigned long long pos_ne = ((x + 1ULL) < width) ? (pos_n + 1ULL) : pos_n;
    const unsigned long long pos_nw = (x > 0ULL) ? (pos_n - 1ULL) : pos_n;
    long long weight[KCR_SC_PREDICTORS];
    for (unsigned int sub = 0u; sub < KCR_SC_PREDICTORS; sub += 1u)
    {
        const unsigned long long summed = (unsigned long long)state->sub_error[sub][pos_n] +
                                          (unsigned long long)state->sub_error[sub][pos_ne] +
                                          (unsigned long long)state->sub_error[sub][pos_nw];
        weight[sub] = kcr_sc_error_weight(summed, KCR_SC_WEIGHT[sub]);
    }
    const long long left = (x > 0ULL) ? values[at - 1ULL] : ((y > 0ULL) ? values[at - width] : 0);
    const long long top = (y > 0ULL) ? values[at - width] : left;
    const long long top_right = (((x + 1ULL) < width) && (y > 0ULL)) ? values[at - width + 1ULL] : top;
    const long long n = top * 8LL;
    const long long w = left * 8LL;
    const long long ne = top_right * 8LL;
    const long long te_w = (x == 0ULL) ? 0LL : state->error[cur + x - 1ULL];
    const long long te_n = state->error[pos_n];
    const long long te_nw = state->error[pos_nw];
    const long long te_ne = state->error[pos_ne];
    const long long sum_wn = te_n + te_w;
    long long largest = te_w;
    largest = (kcr_sc_abs(te_n) > kcr_sc_abs(largest)) ? te_n : largest;
    largest = (kcr_sc_abs(te_nw) > kcr_sc_abs(largest)) ? te_nw : largest;
    largest = (kcr_sc_abs(te_ne) > kcr_sc_abs(largest)) ? te_ne : largest;
    state->max_error = largest;
    state->prediction[0] = w + ne - n;
    state->prediction[1] = n - tower_floor_shift((sum_wn + te_ne) * 16LL, 5u);
    state->prediction[2] = w - tower_floor_shift((sum_wn + te_nw) * 10LL, 5u);
    state->prediction[3] = n - tower_floor_shift((te_nw * 7LL) + (te_n * 7LL) + (te_ne * 7LL), 5u);
    long long predicted = kcr_sc_average(state->prediction, weight);
    // where the three nearest errors share a sign the prediction stands; else it stays between W, N and NE
    if (((te_n ^ te_w) | (te_n ^ te_nw)) <= 0LL)
    {
        const long long most = kcr_sc_max(w, kcr_sc_max(ne, n));
        const long long least = kcr_sc_min(w, kcr_sc_min(ne, n));
        predicted = kcr_sc_max(least, kcr_sc_min(most, predicted));
    }
    state->predicted = predicted;
    state->row = y;
    return (int)tower_floor_shift(predicted + KCR_SC_ROUND, KCR_SC_EXTRA);
}

// the errors of the sample just coded, as weighted::State::UpdateErrors keeps them
static void kcr_sc_update(KcrSelfCorrect *state, int value, unsigned long long x, unsigned long long width)
{
    const unsigned long long cur = ((state->row & 1ULL) != 0ULL) ? 0ULL : (width + 2ULL);
    const unsigned long long prev = ((state->row & 1ULL) != 0ULL) ? (width + 2ULL) : 0ULL;
    const long long scaled = (long long)value * 8LL;
    state->error[cur + x] = (int)(state->predicted - scaled);
    for (unsigned int sub = 0u; sub < KCR_SC_PREDICTORS; sub += 1u)
    {
        const int error = (int)tower_floor_shift(kcr_sc_abs(state->prediction[sub] - scaled) + KCR_SC_ROUND, KCR_SC_EXTRA);
        state->sub_error[sub][cur + x] = error;
        state->sub_error[sub][prev + x + 1ULL] += error;
    }
}

static int kcr_plane_inside(long long value)
{
    return (value < (long long)KCR_PLANE_LIMIT) && (value > -(long long)KCR_PLANE_LIMIT);
}

int kcr_plane_code(const KcrPlane *plane, int *values, KcrModel *model, KcrRange *range)
{
    const unsigned long long width = plane->width;
    const unsigned int subpredictors = ((plane->subpredictors == 0u) || (plane->subpredictors > KCR_SUBPREDICTORS))
                                           ? KCR_SUBPREDICTORS
                                           : plane->subpredictors;
    // the subpredictors that the weighted predictor weighs: the spatial ones asked for, then the temporal ones where the
    // plane has a reference
    unsigned int active[KCR_ALL_SUBPREDICTORS];
    unsigned int active_count = 0u;
    for (unsigned int sub = 0u; sub < subpredictors; sub += 1u)
    {
        active[active_count] = sub;
        active_count += 1u;
    }
    for (unsigned int sub = KCR_SUBPREDICTORS; (plane->reference != 0) && (sub < KCR_ALL_SUBPREDICTORS); sub += 1u)
    {
        active[active_count] = sub;
        active_count += 1u;
    }
    int *residual_rows[2] = {plane->scratch, plane->scratch + width};
    int *error_rows[KCR_ALL_SUBPREDICTORS][2];
    for (unsigned int sub = 0u; sub < KCR_ALL_SUBPREDICTORS; sub += 1u)
    {
        error_rows[sub][0] = plane->scratch + ((2ULL + (2ULL * sub)) * width);
        error_rows[sub][1] = error_rows[sub][0] + width;
    }
    KcrSelfCorrect correct;
    int *tail = plane->scratch + (2ULL * (1ULL + KCR_ALL_SUBPREDICTORS) * width);
    correct.error = tail;
    for (unsigned int sub = 0u; sub < KCR_SC_PREDICTORS; sub += 1u)
    {
        correct.sub_error[sub] = tail + ((1ULL + sub) * 2ULL * (width + 2ULL));
    }
    for (unsigned long long at = 0ULL; at < (2ULL * (1ULL + KCR_SC_PREDICTORS) * (width + 2ULL)); at += 1ULL)
    {
        tail[at] = 0;
    }
    correct.max_error = 0LL;
    for (unsigned long long y = 0ULL; y < plane->height; y += 1ULL)
    {
        const int *residual_above = residual_rows[(y + 1ULL) & 1ULL];
        int *residual_here = residual_rows[y & 1ULL];
        for (unsigned long long x = 0ULL; x < width; x += 1ULL)
        {
            const unsigned long long at = (y * width) + x;
            const int has_west = (x > 0ULL);
            const int has_north = (y > 0ULL);
            const int has_east = ((x + 1ULL) < width);
            const int west = has_west ? values[at - 1ULL] : 0;
            const int west2 = (x > 1ULL) ? values[at - 2ULL] : 0;
            const int north = has_north ? values[at - width] : 0;
            const int north2 = (y > 1ULL) ? values[at - (2ULL * width)] : 0;
            const int north_west = (has_north && has_west) ? values[at - width - 1ULL] : 0;
            const int north_east = (has_north && has_east) ? values[at - width + 1ULL] : 0;
            int sub_predicted[KCR_ALL_SUBPREDICTORS];
            for (unsigned int sub = 0u; sub < KCR_SUBPREDICTORS; sub += 1u)
            {
                sub_predicted[sub] = kcr_sub_predict(sub, west, north, north_west, north_east);
            }
            if (plane->reference != 0)
            {
                // the mean of the reference's 3 x 3 around the sample, clamped at the edges: a ninth of its noise
                const unsigned long long rows = plane->height;
                long long summed = 0LL;
                for (int dy = -1; dy <= 1; dy += 1)
                {
                    const long long ry = (long long)y + dy;
                    const unsigned long long cy = (ry < 0) ? 0ULL : (((unsigned long long)ry >= rows) ? (rows - 1ULL) : (unsigned long long)ry);
                    for (int dx = -1; dx <= 1; dx += 1)
                    {
                        const long long rx = (long long)x + dx;
                        const unsigned long long cx = (rx < 0) ? 0ULL : (((unsigned long long)rx >= width) ? (width - 1ULL) : (unsigned long long)rx);
                        summed += plane->reference[(cy * width) + cx];
                    }
                }
                const int smooth = (int)kcr_divide_round(summed, 9LL);
                const int same = plane->reference[at];
                const long long med = (long long)sub_predicted[KCR_PREDICT_MED];
                sub_predicted[KCR_SUBPREDICTORS] = smooth;
                sub_predicted[KCR_SUBPREDICTORS + 1u] = (int)tower_floor_shift((long long)smooth + med, 1u);
                sub_predicted[KCR_SUBPREDICTORS + 2u] = same;
                sub_predicted[KCR_SUBPREDICTORS + 3u] = (int)tower_floor_shift((long long)same + med, 1u);
            }
            else
            {
                for (unsigned int sub = KCR_SUBPREDICTORS; sub < KCR_ALL_SUBPREDICTORS; sub += 1u)
                {
                    sub_predicted[sub] = 0;
                }
            }
            int predicted = 0;
            long long expected_error = 0LL;
            if (plane->predictor == KCR_PREDICT_WEIGHTED)
            {
                long long numerator = 0LL;
                long long denominator = 0LL;
                long long error_numerator = 0LL;
                long long sub_error[KCR_ALL_SUBPREDICTORS];
                for (unsigned int listed = 0u; listed < active_count; listed += 1u)
                {
                    const unsigned int sub = active[listed];
                    const int *error_above = error_rows[sub][(y + 1ULL) & 1ULL];
                    const int *error_here = error_rows[sub][y & 1ULL];
                    const long long summed = 1LL + (has_west ? error_here[x - 1ULL] : 0) +
                                             (has_north ? error_above[x] : 0) +
                                             ((has_north && has_west) ? error_above[x - 1ULL] : 0) +
                                             ((has_north && has_east) ? error_above[x + 1ULL] : 0);
                    // the cap keeps the square inside 64 bits, and a capped error's weight is 0 as the error's was
                    sub_error[sub] = (summed < KCR_ERROR_CAP) ? summed : KCR_ERROR_CAP;
                    const long long weight = KCR_WEIGHT_SCALE / (sub_error[sub] * sub_error[sub]);
                    numerator += weight * (long long)sub_predicted[sub];
                    denominator += weight;
                    error_numerator += weight * sub_error[sub];
                }
                // Past an error of 2^15 a weight is 0. A plane of wide samples can take every subpredictor past it
                // at once, and the weights then sum to 0. Only then do the subpredictors weigh alike. Thus each other
                // sample predicts as it did before this case had an answer
                if (denominator == 0LL)
                {
                    for (unsigned int listed = 0u; listed < active_count; listed += 1u)
                    {
                        const unsigned int sub = active[listed];
                        numerator += (long long)sub_predicted[sub];
                        denominator += 1LL;
                        error_numerator += sub_error[sub];
                    }
                }
                predicted = (int)kcr_divide_round(numerator, denominator);
                expected_error = (2LL * error_numerator) / denominator;
            }
            else if (plane->predictor == KCR_PREDICT_SELF_CORRECTING)
            {
                predicted = kcr_sc_predict(&correct, values, x, y, width);
            }
            else
            {
                predicted = sub_predicted[(plane->predictor < KCR_SUBPREDICTORS) ? plane->predictor : 0u];
            }
            unsigned long long sum = 0ULL;
            if ((plane->context == KCR_CONTEXT_ERROR) && (plane->predictor == KCR_PREDICT_WEIGHTED))
            {
                sum = (unsigned long long)expected_error;
            }
            else if ((plane->context == KCR_CONTEXT_MAX_ERROR) && (plane->predictor == KCR_PREDICT_SELF_CORRECTING))
            {
                sum = (unsigned long long)kcr_sc_abs(correct.max_error);
            }
            else if (plane->context != KCR_CONTEXT_VALUES)
            {
                const int r_west = has_west ? residual_here[x - 1ULL] : 0;
                const int r_west2 = (x > 1ULL) ? residual_here[x - 2ULL] : 0;
                const int r_north = has_north ? residual_above[x] : 0;
                const int r_north_west = (has_north && has_west) ? residual_above[x - 1ULL] : 0;
                const int r_north_east = (has_north && has_east) ? residual_above[x + 1ULL] : 0;
                sum = (4ULL * (kcr_magnitude(r_west) + kcr_magnitude(r_north))) +
                      (2ULL * (kcr_magnitude(r_north_west) + kcr_magnitude(r_north_east))) +
                      (2ULL * kcr_magnitude(r_west2));
            }
            else
            {
                sum = (4ULL * (kcr_magnitude(west) + kcr_magnitude(north))) +
                      (2ULL * (kcr_magnitude(north_west) + kcr_magnitude(north_east))) + kcr_magnitude(west2) +
                      kcr_magnitude(north2);
            }
            if (plane->previous != 0)
            {
                sum += 3ULL * kcr_magnitude(plane->previous[at]);
            }
            const unsigned long long gradient = kcr_magnitude(west - north_west) + kcr_magnitude(north - north_west) +
                                                kcr_magnitude(north_east - north);
            const unsigned long long value_sum =
                (4ULL * (kcr_magnitude(west) + kcr_magnitude(north))) +
                (2ULL * (kcr_magnitude(north_west) + kcr_magnitude(north_east))) + kcr_magnitude(west2) +
                kcr_magnitude(north2);
            KcrContexts contexts;
            contexts.class_at = kcr_gradient_class(gradient);
            contexts.bucket = kcr_bucket(sum);
            contexts.second = (3u * kcr_bucket(value_sum)) + kcr_sign_of(predicted);
            contexts.third = kcr_lengths_context(has_west ? residual_here[x - 1ULL] : 0,
                                                 has_north ? residual_above[x] : 0);
            contexts.sign = (3u * kcr_sign_of(predicted)) + kcr_sign_of(west);
            // a plane has no floor above it
            contexts.parent = 0u;
            // each sample before this one is inside the limit. Thus the prediction and the residual fit an int
            if ((range->role == KCR_ROLE_ENCODE) && !kcr_plane_inside((long long)values[at]))
            {
                return 0;
            }
            int residual = (range->role == KCR_ROLE_ENCODE) ? (values[at] - predicted) : 0;
            kcr_value_code(range, model, &contexts, &residual);
            if (range->role == KCR_ROLE_DECODE)
            {
                // a damaged stream can give any residual, and the code checks the sum before it becomes a sample
                const long long decoded = (long long)predicted + (long long)residual;
                if (!kcr_plane_inside(decoded))
                {
                    return 0;
                }
                values[at] = (int)decoded;
            }
            residual_here[x] = residual;
            if (plane->residuals != 0)
            {
                plane->residuals[at] = residual;
            }
            if (plane->predictor == KCR_PREDICT_SELF_CORRECTING)
            {
                kcr_sc_update(&correct, values[at], x, width);
            }
            for (unsigned int sub = 0u; sub < KCR_ALL_SUBPREDICTORS; sub += 1u)
            {
                error_rows[sub][y & 1ULL][x] = (int)kcr_magnitude(values[at] - sub_predicted[sub]);
            }
        }
    }
    return 1;
}
