// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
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
        return (int)kcr_floor_shift((long long)west + (long long)north, 1u);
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
        return (int)kcr_floor_shift((long long)north + (long long)north_east, 1u);
    }
    return kcr_predict(sub, west, north, north_west);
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
    int *residual_rows[2] = {plane->scratch, plane->scratch + width};
    int *error_rows[KCR_SUBPREDICTORS][2];
    for (unsigned int sub = 0u; sub < KCR_SUBPREDICTORS; sub += 1u)
    {
        error_rows[sub][0] = plane->scratch + ((2ULL + (2ULL * sub)) * width);
        error_rows[sub][1] = error_rows[sub][0] + width;
    }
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
            int sub_predicted[KCR_SUBPREDICTORS];
            for (unsigned int sub = 0u; sub < KCR_SUBPREDICTORS; sub += 1u)
            {
                sub_predicted[sub] = kcr_sub_predict(sub, west, north, north_west, north_east);
            }
            int predicted = 0;
            long long expected_error = 0LL;
            if (plane->predictor == KCR_PREDICT_WEIGHTED)
            {
                long long numerator = 0LL;
                long long denominator = 0LL;
                long long error_numerator = 0LL;
                long long sub_error[KCR_SUBPREDICTORS];
                for (unsigned int sub = 0u; sub < subpredictors; sub += 1u)
                {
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
                    for (unsigned int sub = 0u; sub < subpredictors; sub += 1u)
                    {
                        numerator += (long long)sub_predicted[sub];
                        denominator += 1LL;
                        error_numerator += sub_error[sub];
                    }
                }
                predicted = (int)kcr_divide_round(numerator, denominator);
                expected_error = (2LL * error_numerator) / denominator;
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
            for (unsigned int sub = 0u; sub < KCR_SUBPREDICTORS; sub += 1u)
            {
                error_rows[sub][y & 1ULL][x] = (int)kcr_magnitude(values[at] - sub_predicted[sub]);
            }
        }
    }
    return 1;
}
