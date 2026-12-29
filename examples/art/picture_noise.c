// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// picture_noise.c: the draws of the noises, the period of a stack against its null, and the removal of the means
#include "picture_noise.h"

#include "base/arith/arith.h"

#define PICTURE_PLACE platform_place_g_program_owner
#define PICTURE_TURN 6.283185307179586
// what puts the draws of a pattern apart from those of its scene
#define PICTURE_PATTERN_SEED 0x5A5Au

static int picture_between(ZetaTwister *twister, int low, int high)
{
    // Explicit casts of a range of a few hundred values
    return low + (int)twister_below(twister, (unsigned int)(high - low) + 1u);
}

void picture_pattern(unsigned int frame, unsigned int amplitude, embed_u32 seed, int *pattern)
{
    ZetaTwister twister;
    int sum = 0;
    // Explicit casts of a frame and an amplitude below 2 to the 16
    const int size = (int)frame;
    twister_seed(&twister, seed ^ PICTURE_PATTERN_SEED);
    for (unsigned int at = 0u; at < frame; at += 1u)
    {
        pattern[at] = picture_between(&twister, -(int)amplitude, (int)amplitude);
        sum += pattern[at];
    }
    const int shift = ((sum % size) < 0) ? ((sum / size) - 1) : (sum / size);
    for (unsigned int at = 0u; at < frame; at += 1u)
    {
        pattern[at] -= shift;
    }
}

void picture_stacked(const int *scene, unsigned int count, const int *pattern, unsigned int frame, int *stack)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        stack[at] = scene[at] + pattern[at % frame];
    }
}

void picture_impulses(int *stack, unsigned int count, unsigned int hits, int low, int high, embed_u32 seed)
{
    ZetaTwister twister;
    twister_seed(&twister, seed);
    for (unsigned int hit = 0u; hit < hits; hit += 1u)
    {
        // the value is the first draw, and the place is the second
        const int value = picture_between(&twister, low, high);
        stack[twister_below(&twister, count)] = value;
    }
}

void picture_normal(const int *stack, unsigned int count, double sigma, embed_u32 seed, int *noisy)
{
    ZetaTwister twister;
    double next = 0.0;
    twister_seed(&twister, seed);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        double normal = next;
        if ((at % 2u) == 0u)
        {
            // two draws give two normal values, one from the cosine and one from the sine
            const double angle = twister_random(&twister) * PICTURE_TURN;
            const double radius = arith_root(-2.0 * arith_log(1.0 - twister_random(&twister)));
            normal = arith_cos(angle) * radius;
            next = arith_sin(angle) * radius;
        }
        // Explicit cast of a value of a few hundred
        noisy[at] = stack[at] + (int)arith_round_even(normal * sigma);
    }
}

void picture_bytes(const int *values, unsigned int count, int *bytes)
{
    int low = values[0];
    int high = values[0];
    for (unsigned int at = 1u; at < count; at += 1u)
    {
        low = (values[at] < low) ? values[at] : low;
        high = (values[at] > high) ? values[at] : high;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        bytes[at] = (high == low) ? 0 : (((values[at] - low) * 255) / (high - low));
    }
}

void picture_detected(const int *bytes, unsigned int count, unsigned int frame, int *room, PictureDetection *detection)
{
    phase_energy_period(bytes, count, frame, &detection->live);
    phase_energy_band(bytes, count, frame, PICTURE_DRAWS, PICTURE_NULL_SEED, drawn_scene_shuffled, room,
                      &detection->band);
    detection->present = detection->live.found && (detection->band.drawn != 0u) &&
                         (exact_rational_order(&detection->live.ratio, &detection->band.high) > 0);
}

// a cell with a mean for each phase, `sets` times over
static ExactRational *picture_means_taken(unsigned int period, unsigned int sets)
{
    return (ExactRational *)platform_cell_taken((unsigned long long)period * sets * EMBED_SIZEOF(ExactRational),
                                                PICTURE_PLACE, PLATFORM_TIER_TEMPORARY);
}

int picture_removed(const int *stack, const int *clean, unsigned int count, unsigned int period,
                    PictureRemoval *removal)
{
    ExactRational *const means = picture_means_taken(period, 1u);
    PhaseRemoval energy;
    int ok = (means != EMBED_NULL) && phase_means(stack, count, period, means);
    phase_removal_begun(&energy);
    removal->exact = 1;
    for (unsigned int at = 0u; ok && (at < count); at += 1u)
    {
        const ExactRational target = exact_rational(clean[at], 1LL);
        ExactRational rest = exact_rational(stack[at], 1LL);
        ok = exact_rational_difference(&rest, &means[at % period], &rest);
        removal->exact = removal->exact && (exact_rational_order(&rest, &target) == 0);
        phase_removal_put(&energy, stack[at], &rest, clean[at]);
    }
    removal->share = phase_removal_share(&energy);
    platform_cell_released(means, PICTURE_PLACE);
    return ok && energy.ok;
}

int picture_routes(const int *stack, unsigned int count, unsigned int frame, int *agree, int *splits)
{
    ExactRational *const means = picture_means_taken(frame, 2u);
    int ok = (means != EMBED_NULL) && phase_means(stack, count, frame, means) &&
             phase_means_stepped(stack, count, frame, &means[frame]);
    *agree = 1;
    *splits = 0;
    for (unsigned int at = 0u; ok && (at < frame); at += 1u)
    {
        const long long frames = (long long)(count / frame);
        const ExactRational less = exact_rational(frames, frames + 1LL);
        ExactRational broken;
        ok = exact_rational_product(&means[at], &less, &broken);
        *agree = *agree && (exact_rational_order(&means[at], &means[frame + at]) == 0);
        *splits = *splits || (exact_rational_order(&means[at], &broken) != 0);
    }
    *splits = *splits && *agree;
    platform_cell_released(means, PICTURE_PLACE);
    return ok;
}

void picture_value_put(VerbaLinea *line, const ExactRational *value, double scale, unsigned int decimals)
{
    ExactRational size = *value;
    size.part.sign = (value->part.sign < 0) ? 1 : value->part.sign;
    const double number = exact_rational_value(&size) * scale;
    mmgr_line_fixed(line, (value->part.sign < 0) ? -number : number, decimals, 0u, EMBED_FALSE);
}

void picture_ratio_put(VerbaLinea *line, int found, const ExactRational *ratio, unsigned int decimals)
{
    if (found)
    {
        picture_value_put(line, ratio, 1.0, decimals);
    }
    else
    {
        mmgr_line_put(line, "nan");
    }
}
