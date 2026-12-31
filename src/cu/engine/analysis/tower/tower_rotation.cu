// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// tower_rotation.cu: a turn of two orthogonal axes as three lifting steps of the tower
#include "tower_internal.h"

// The integer nearest to `part` / `whole` for a whole above 0, and the greater one at a half. The bounds of the caller
// keep twice the part and the whole inside 63 bits
static long long tower_rotation_nearest(long long part, long long whole)
{
    const long long doubled = (2LL * part) + whole;
    const long long quotient = doubled / (2LL * whole);
    // The division rounds toward 0. A quotient below 0 with a rest is 1 above its floor
    return quotient - (((doubled % (2LL * whole)) < 0LL) ? 1LL : 0LL);
}

// One shear: the band `target` moves by `sign` times the other band times `weight` / 2^shift, to the nearest integer
static void tower_rotation_shear(unsigned int target, int sign, long long weight, unsigned int shift,
                                 TowerLiftingStep *step)
{
    *step = TowerLiftingStep{};
    step->target = target;
    step->sign = sign;
    step->taps = 1u;
    // Explicit cast: the magnitude of a weight is at most 2^shift, and TOWER_RULE_SHIFT_MAX is 30
    step->weight[0] = (int)weight;
    step->rounding = 1u << (shift - 1u);
    step->shift = shift;
}

extern "C" long tower_rotation(const TowerRotationRequest *request)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL))
    {
        return TOWER_ERROR;
    }
    const long long part = request->part;
    const long long whole = request->whole;
    if (!TOWER_CHECK((request->rules != EMBED_NULL) && (whole >= 1LL) && (whole <= TOWER_ROTATION_WHOLE_MAX) &&
                         (part >= -whole) && (part <= whole) && (request->shift >= 1u) &&
                         (request->shift <= TOWER_RULE_SHIFT_MAX),
                     request, request->error, ENGINE_ERROR_REQUEST))
    {
        return TOWER_ERROR;
    }
    // The tangent of half the angle is part / whole. The sine of the angle is then 2 part whole / (part^2 + whole^2).
    // Both are at most 1. The part of the sine is at most 2^31, and thus 2^shift times it is at most 2^61
    const long long one = 1LL << request->shift;
    const long long tangent = tower_rotation_nearest(part * one, whole);
    const long long sine = tower_rotation_nearest(2LL * part * whole * one, (part * part) + (whole * whole));
    if (!TOWER_CHECK((tangent != 0LL) && (sine != 0LL), request, request->error, ENGINE_ERROR_REQUEST))
    {
        return TOWER_ERROR;
    }
    tower_rotation_shear(TOWER_BAND_LOW, -1, tangent, request->shift, &request->rules[0]);
    tower_rotation_shear(TOWER_BAND_HIGH, 1, sine, request->shift, &request->rules[1]);
    tower_rotation_shear(TOWER_BAND_LOW, -1, tangent, request->shift, &request->rules[2]);
    return 0L;
}
