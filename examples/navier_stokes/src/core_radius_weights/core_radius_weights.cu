// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// core_radius_weights.cu: the orders, their rule and the carry on the device (core_radius_weights.h)
#include "platform/platform_device.h"
#include "core_radius_weights.h"
#include "embed_types.h"

#include "platform/platform.h"

SimRational core_radius_number(long long numerator, long long denominator)
{
    return sim_rational(numerator, denominator);
}

SimRational core_radius_times(const SimRational &left, const SimRational &right)
{
    return sim_rational_product(left, right);
}

SimRational core_radius_plus(const SimRational &left, const SimRational &right)
{
    return sim_rational_sum(left, right);
}

SimRational core_radius_over(const SimRational &left, const SimRational &right)
{
    return sim_rational_product(left, sim_rational_reciprocal(right));
}

SimRational core_radius_max(const SimRational &left, const SimRational &right)
{
    return (sim_rational_sign(sim_rational_difference(left, right)) >= 0) ? left : right;
}

// 1 where the pool could not meet a cell of a sequence, or a write passed a sequence's room
static int s_core_radius_unmet;

int core_radius_unmet(void)
{
    return s_core_radius_unmet;
}

void core_radius_taken(CoreRadiusWeights *weights, unsigned int room, int ephemeral)
{
    weights->count = 0u;
    weights->room = 0u;
    weights->value = EMBED_NULL;
    if (room == 0u)
    {
        return;
    }
    weights->value = (SimRational *)platform_cell_taken((unsigned long long)room * EMBED_SIZEOF(SimRational),
                                                        platform_place_g_program_owner, ephemeral);
    s_core_radius_unmet |= (weights->value == EMBED_NULL) ? 1 : 0;
    weights->room = (weights->value != EMBED_NULL) ? room : 0u;
}

void core_radius_released(CoreRadiusWeights *weights)
{
    platform_cell_released(weights->value, platform_place_g_program_owner);
    weights->value = EMBED_NULL;
    weights->count = 0u;
    weights->room = 0u;
}

void core_radius_copy(const CoreRadiusWeights *from, CoreRadiusWeights *to)
{
    core_radius_taken(to, from->count, 0);
    for (unsigned int m = 0u; m < to->room; m += 1u)
    {
        to->value[m] = from->value[m];
    }
    to->count = to->room;
}

void core_radius_pushed(CoreRadiusWeights *weights, const SimRational &value)
{
    if (weights->count >= weights->room)
    {
        s_core_radius_unmet = 1;
        return;
    }
    weights->value[weights->count] = value;
    weights->count += 1u;
}

void core_radius_replaced(CoreRadiusWeights *into, CoreRadiusWeights *made)
{
    core_radius_released(into);
    *into = *made;
    made->value = EMBED_NULL;
    made->count = 0u;
    made->room = 0u;
}

// `add` summed into `into`, and the cell of `add` given back
static void core_radius_sum_into(CoreRadiusWeights *into, CoreRadiusWeights *add)
{
    CoreRadiusWeights made;
    core_radius_sum(into, add, &made);
    core_radius_replaced(into, &made);
    core_radius_released(add);
}

SimRational core_radius_norm(const CoreRadiusWeights *weights, const SimRational &rho)
{
    SimRational sum = core_radius_number(0LL, 1LL);
    SimRational power = core_radius_number(1LL, 1LL);
    for (unsigned int m = 0u; m < weights->count; m += 1u)
    {
        sum = core_radius_plus(sum, core_radius_times(sim_rational_absolute(weights->value[m]), power));
        power = core_radius_times(power, rho);
    }
    return sum;
}

void core_radius_add(CoreRadiusWeights *into, unsigned int m, const SimRational &value)
{
    if (m >= into->room)
    {
        s_core_radius_unmet = 1;
        return;
    }
    while (into->count <= m)
    {
        into->value[into->count] = core_radius_number(0LL, 1LL);
        into->count += 1u;
    }
    into->value[m] = core_radius_plus(into->value[m], value);
}

void core_radius_sum(const CoreRadiusWeights *left, const CoreRadiusWeights *right, CoreRadiusWeights *out)
{
    core_radius_taken(out, (left->count > right->count) ? left->count : right->count, 1);
    for (unsigned int m = 0u; (m < left->count) && (m < out->room); m += 1u)
    {
        out->value[m] = left->value[m];
    }
    out->count = (left->count < out->room) ? left->count : out->room;
    for (unsigned int m = 0u; m < right->count; m += 1u)
    {
        core_radius_add(out, m, right->value[m]);
    }
}

void core_radius_scaled(const CoreRadiusWeights *weights, const SimRational &factor, CoreRadiusWeights *out)
{
    core_radius_taken(out, weights->count, 1);
    for (unsigned int m = 0u; m < out->room; m += 1u)
    {
        out->value[m] = core_radius_times(weights->value[m], factor);
    }
    out->count = out->room;
}

void core_radius_eta(const CoreRadiusWeights *weights, CoreRadiusWeights *out)
{
    const SimRational half = core_radius_number(1LL, 2LL);
    core_radius_taken(out, (weights->count != 0u) ? (weights->count + 1u) : 0u, 1);
    for (unsigned int m = 0u; m < weights->count; m += 1u)
    {
        if (m == 0u)
        {
            core_radius_add(out, 1u, weights->value[0]);
        }
        else
        {
            core_radius_add(out, m + 1u, core_radius_times(half, weights->value[m]));
            core_radius_add(out, m - 1u, core_radius_times(half, weights->value[m]));
        }
    }
}

void core_radius_second(const CoreRadiusWeights *weights, CoreRadiusWeights *out)
{
    const SimRational half = core_radius_number(1LL, 2LL);
    core_radius_taken(out, (weights->count != 0u) ? (weights->count + 2u) : 0u, 1);
    for (unsigned int m = 0u; m < weights->count; m += 1u)
    {
        core_radius_add(out, m + 2u, core_radius_times(half, weights->value[m]));
        core_radius_add(out, (m >= 2u) ? m - 2u : 2u - m, core_radius_times(half, weights->value[m]));
    }
}

SimRational core_radius_half_square(const CoreRadiusScale *scale)
{
    return core_radius_times(core_radius_times(scale->cut, scale->cut), core_radius_number(1LL, 2LL));
}

// `weights` times `constant` and its second times `second_factor`, summed: the shape of L and d
static void core_radius_two_terms(const CoreRadiusWeights *weights, const SimRational &constant,
                                  const SimRational &second_factor, CoreRadiusWeights *out)
{
    CoreRadiusWeights plain;
    CoreRadiusWeights second;
    CoreRadiusWeights second_scaled;
    core_radius_scaled(weights, constant, &plain);
    core_radius_second(weights, &second);
    core_radius_scaled(&second, second_factor, &second_scaled);
    core_radius_sum(&plain, &second_scaled, out);
    core_radius_released(&plain);
    core_radius_released(&second);
    core_radius_released(&second_scaled);
}

void core_radius_l(const CoreRadiusWeights *weights, const CoreRadiusScale *scale, const SimRational &s,
                   CoreRadiusWeights *out)
{
    const SimRational h_square = core_radius_times(core_radius_times(scale->h, scale->cut), scale->cut);
    core_radius_two_terms(weights, sim_rational_difference(core_radius_number(1LL, 1LL), h_square),
                          core_radius_times(s, h_square), out);
}

void core_radius_d(const CoreRadiusWeights *weights, const CoreRadiusScale *scale, const SimRational &s,
                   CoreRadiusWeights *out)
{
    const SimRational half_square = core_radius_half_square(scale);
    core_radius_two_terms(weights, sim_rational_difference(core_radius_number(1LL, 1LL), half_square),
                          core_radius_times(s, half_square), out);
}

void core_radius_eta_square(const CoreRadiusWeights *weights, const CoreRadiusScale *scale, CoreRadiusWeights *out)
{
    CoreRadiusWeights second;
    CoreRadiusWeights sum;
    core_radius_second(weights, &second);
    core_radius_sum(weights, &second, &sum);
    core_radius_scaled(&sum, core_radius_half_square(scale), out);
    core_radius_released(&second);
    core_radius_released(&sum);
}

void core_radius_slope(const CoreRadiusWeights *weights, CoreRadiusWeights *out)
{
    core_radius_taken(out, (weights->count >= 2u) ? (weights->count - 1u) : 0u, 1);
    if (out->room == 0u)
    {
        return;
    }
    for (unsigned int j = 0u; j < out->room; j += 1u)
    {
        out->value[j] = core_radius_number(0LL, 1LL);
    }
    out->count = out->room;
    SimRational running[2] = {core_radius_number(0LL, 1LL), core_radius_number(0LL, 1LL)};
    for (unsigned int m = weights->count - 1u; m >= 1u; m -= 1u)
    {
        running[m & 1u] = core_radius_plus(
            running[m & 1u], core_radius_times(core_radius_number(2LL * (long long)m, 1LL), weights->value[m]));
        const unsigned int j = m - 1u;
        out->value[j] = (j == 0u) ? core_radius_times(core_radius_number(1LL, 2LL), running[m & 1u]) : running[m & 1u];
    }
}

void core_radius_feet_slope(const CoreRadiusWeights *weights, const SimRational &s, CoreRadiusWeights *out)
{
    core_radius_taken(out, (weights->count >= 2u) ? (weights->count + 1u) : 0u, 1);
    for (unsigned int m = 1u; m < weights->count; m += 1u)
    {
        const SimRational half = core_radius_times(core_radius_number((long long)m, 2LL), weights->value[m]);
        core_radius_add(out, m - 1u, half);
        core_radius_add(out, m + 1u, core_radius_times(s, half));
    }
}

void core_radius_product(const CoreRadiusWeights *left, const CoreRadiusWeights *right, CoreRadiusWeights *out)
{
    const SimRational half = core_radius_number(1LL, 2LL);
    core_radius_taken(out, ((left->count != 0u) && (right->count != 0u)) ? (left->count + right->count - 1u) : 0u, 1);
    for (unsigned int m = 0u; m < left->count; m += 1u)
    {
        if (sim_rational_sign(left->value[m]) == 0)
        {
            continue;
        }
        for (unsigned int n = 0u; n < right->count; n += 1u)
        {
            const SimRational part = core_radius_times(half, core_radius_times(left->value[m], right->value[n]));
            core_radius_add(out, m + n, part);
            core_radius_add(out, (m >= n) ? m - n : n - m, part);
        }
    }
}

void core_radius_d_slope(const CoreRadiusWeights *weights, const CoreRadiusScale *scale, const SimRational &s,
                         CoreRadiusWeights *out)
{
    CoreRadiusWeights slope;
    core_radius_feet_slope(weights, s, &slope);
    const SimRational rest =
        sim_rational_difference(core_radius_number(1LL, 1LL), core_radius_times(scale->cut, scale->cut));
    if (sim_rational_sign(rest) != 0)
    {
        CoreRadiusWeights plain;
        CoreRadiusWeights second;
        CoreRadiusWeights both;
        CoreRadiusWeights rest_part;
        core_radius_slope(weights, &plain);
        core_radius_second(&plain, &second);
        core_radius_sum(&plain, &second, &both);
        core_radius_scaled(&both, core_radius_times(rest, core_radius_number(1LL, 2LL)), &rest_part);
        core_radius_sum_into(&slope, &rest_part);
        core_radius_released(&plain);
        core_radius_released(&second);
        core_radius_released(&both);
    }
    core_radius_scaled(&slope, sim_rational_reciprocal(scale->cut), out);
    core_radius_released(&slope);
}

void core_radius_cut_weights(const CoreRadiusWeights *weights, const SimRational &cut, CoreRadiusWeights *out)
{
    *out = CoreRadiusWeights{EMBED_NULL, 0u, 0u};
    CoreRadiusWeights before = {EMBED_NULL, 0u, 0u};
    CoreRadiusWeights current;
    core_radius_taken(&current, 1u, 1);
    core_radius_pushed(&current, core_radius_number(1LL, 1LL));
    const SimRational twice = core_radius_times(core_radius_number(2LL, 1LL), cut);
    for (unsigned int m = 0u; m < weights->count; m += 1u)
    {
        CoreRadiusWeights term;
        core_radius_scaled(&current, weights->value[m], &term);
        core_radius_sum_into(out, &term);
        CoreRadiusWeights eta;
        CoreRadiusWeights next;
        core_radius_eta(&current, &eta);
        if (m == 0u)
        {
            core_radius_scaled(&eta, cut, &next);
        }
        else
        {
            CoreRadiusWeights eta_twice;
            CoreRadiusWeights before_turned;
            core_radius_scaled(&eta, twice, &eta_twice);
            core_radius_scaled(&before, core_radius_number(-1LL, 1LL), &before_turned);
            core_radius_sum(&eta_twice, &before_turned, &next);
            core_radius_released(&eta_twice);
            core_radius_released(&before_turned);
        }
        core_radius_released(&eta);
        core_radius_replaced(&before, &current);
        current = next;
    }
    core_radius_released(&before);
    core_radius_released(&current);
}

void core_radius_turned_weights(const CoreRadiusWeights *g, const SimRational &c, unsigned int j,
                                const CoreRadiusScale *scale, const SimRational &s, CoreRadiusWeights *out)
{
    const SimRational order_j = core_radius_number((long long)j, 1LL);
    const SimRational eta_turn =
        core_radius_times(s, core_radius_plus(c, core_radius_times(core_radius_number(2LL, 1LL), order_j)));
    CoreRadiusWeights l;
    CoreRadiusWeights l_eta;
    core_radius_l(g, scale, s, &l);
    core_radius_eta(&l, &l_eta);
    core_radius_scaled(&l_eta, core_radius_times(eta_turn, scale->cut), out);
    core_radius_released(&l);
    core_radius_released(&l_eta);
    CoreRadiusWeights d_slope;
    CoreRadiusWeights l_d_slope;
    core_radius_d_slope(g, scale, s, &d_slope);
    core_radius_l(&d_slope, scale, s, &l_d_slope);
    core_radius_sum_into(out, &l_d_slope);
    core_radius_released(&d_slope);
    const SimRational eight_h_j = core_radius_times(core_radius_times(core_radius_number(8LL, 1LL), scale->h), order_j);
    CoreRadiusWeights d;
    CoreRadiusWeights d_eta;
    CoreRadiusWeights d_part;
    core_radius_d(g, scale, s, &d);
    core_radius_eta(&d, &d_eta);
    core_radius_scaled(&d_eta, core_radius_times(eight_h_j, scale->cut), &d_part);
    core_radius_sum_into(out, &d_part);
    core_radius_released(&d);
    core_radius_released(&d_eta);
}

void core_radius_orders_taken(CoreRadiusOrders *orders, unsigned int room)
{
    CoreRadiusWeights **const fields[4] = {&orders->f, &orders->g, &orders->q, &orders->inflow};
    for (unsigned int field = 0u; field < 4u; field += 1u)
    {
        // The orders last past this call until core_radius_orders_released. No call below the caller holds that
        // life: the persistent tier
        *fields[field] = (CoreRadiusWeights *)platform_cell_cleared(
            room, EMBED_SIZEOF(CoreRadiusWeights), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
        s_core_radius_unmet |= (*fields[field] == EMBED_NULL) ? 1 : 0;
    }
    const int whole = (orders->f != EMBED_NULL) && (orders->g != EMBED_NULL) && (orders->q != EMBED_NULL) &&
                      (orders->inflow != EMBED_NULL);
    orders->count = 0u;
    orders->inflow_count = 0u;
    orders->room = whole ? room : 0u;
}

void core_radius_orders_released(CoreRadiusOrders *orders)
{
    CoreRadiusWeights **const fields[4] = {&orders->f, &orders->g, &orders->q, &orders->inflow};
    for (unsigned int field = 0u; field < 4u; field += 1u)
    {
        for (unsigned int k = 0u; (*fields[field] != EMBED_NULL) && (k < orders->room); k += 1u)
        {
            core_radius_released(&(*fields[field])[k]);
        }
        platform_cell_released(*fields[field], platform_place_g_program_owner);
        *fields[field] = EMBED_NULL;
    }
    orders->count = 0u;
    orders->inflow_count = 0u;
    orders->room = 0u;
}

SimRational core_radius_up(const SimRational &value, const OriorExactInteger *unit)
{
    OriorExactInteger scaled;
    OriorExactInteger quotient;
    OriorExactInteger remainder;
    OriorExactInteger zero;
    OriorExactInteger one;
    sim_exact_unsigned(&zero, 0ULL);
    sim_exact_unsigned(&one, 1ULL);
    sim_rational_status_check(
        (orior_exact_multiply(&value.numerator, unit, &scaled) == ORIOR_EXACT_OK) &&
        (orior_exact_divide(&scaled, &value.denominator, &quotient, &remainder) == ORIOR_EXACT_OK));
    if (orior_exact_compare(&remainder, &zero) != 0)
    {
        sim_rational_status_check(orior_exact_add(&quotient, &one, &quotient) == ORIOR_EXACT_OK);
    }
    SimRational up;
    up.numerator = quotient;
    up.denominator = *unit;
    sim_rational_settle(&up);
    return up;
}

SimRational core_radius_down(const SimRational &value, const OriorExactInteger *unit)
{
    OriorExactInteger scaled;
    OriorExactInteger quotient;
    OriorExactInteger remainder;
    sim_rational_status_check(
        (orior_exact_multiply(&value.numerator, unit, &scaled) == ORIOR_EXACT_OK) &&
        (orior_exact_divide(&scaled, &value.denominator, &quotient, &remainder) == ORIOR_EXACT_OK));
    SimRational down;
    down.numerator = quotient;
    down.denominator = *unit;
    sim_rational_settle(&down);
    return down;
}

void core_radius_round_up(CoreRadiusWeights *weights, const OriorExactInteger *unit)
{
    for (unsigned int m = 0u; m < weights->count; m += 1u)
    {
        weights->value[m] = core_radius_up(weights->value[m], unit);
    }
}

// [x y]_n modulo p for x of length x_length and y of length y_length
#if defined(__CUDACC__)
__device__ static unsigned long long core_radius_device_pair(const embed_u32 *x, unsigned int x_length,
                                                             const embed_u32 *y, unsigned int y_length, unsigned int n,
                                                             unsigned long long p)
{
    unsigned long long total = 0ULL;
    if ((x_length == 0u) || (y_length == 0u))
    {
        return total;
    }
    // m + q = n
    const unsigned int low = (n + 1u > y_length) ? n + 1u - y_length : 0u;
    const unsigned int high = (n < x_length - 1u) ? n : x_length - 1u;
    for (unsigned int m = low; m <= high; m += 1u)
    {
        total = (total + (unsigned long long)x[m] * y[n - m]) % p;
    }
    if (n == 0u)
    {
        const unsigned int both = (x_length < y_length) ? x_length : y_length;
        for (unsigned int m = 0u; m < both; m += 1u)
        {
            total = (total + (unsigned long long)x[m] * y[m]) % p;
        }
        return total;
    }
    // q = m - n
    for (unsigned int m = n; (m < x_length) && (m - n < y_length); m += 1u)
    {
        total = (total + (unsigned long long)x[m] * y[m - n]) % p;
    }
    // q = m + n
    for (unsigned int m = 0u; (m < x_length) && (m + n < y_length); m += 1u)
    {
        total = (total + (unsigned long long)x[m] * y[m + n]) % p;
    }
    return total;
}
#endif

// one thread to the mode n, the prime blockIdx.y and the sum blockIdx.z of order k's sums
PLATFORM_DEVICE_KERNEL(core_radius_device_kernel, const embed_u32 *residues, const embed_u32 *lengths,
                       const embed_u32 *primes, unsigned int primes_count, unsigned int orders, unsigned int modes,
                       unsigned int k, embed_u32 *sums)
#if defined(__CUDACC__)
{
    const unsigned int n = blockIdx.x * blockDim.x + threadIdx.x;
    const unsigned int t = blockIdx.y;
    const unsigned int sum = blockIdx.z;
    if (n >= modes)
    {
        return;
    }
    const unsigned long long p = primes[t];
    unsigned long long total = 0ULL;
    for (unsigned int i = 0u; i <= k; i += 1u)
    {
        const unsigned int j = k - i;
        unsigned int left_type[2] = {CORE_RADIUS_SPIN_WEIGHTS, CORE_RADIUS_SPIN_WEIGHTS};
        unsigned int right_type[2] = {CORE_RADIUS_SPIN_WEIGHTS, CORE_RADIUS_SPIN_WEIGHTS};
        unsigned long long weight[2] = {1ULL, 0ULL};
        if (sum == 0u)
        {
            left_type[0] = CORE_RADIUS_INFLOW_WEIGHTS;
            right_type[0] = CORE_RADIUS_SPIN_WEIGHTS;
            weight[0] = (unsigned long long)j + 1ULL;
            left_type[1] = CORE_RADIUS_ALONG_WEIGHTS;
            right_type[1] = CORE_RADIUS_ANGULAR_TURNED;
            weight[1] = 1ULL;
        }
        else if (sum == 1u)
        {
            left_type[0] = CORE_RADIUS_INFLOW_WEIGHTS;
            right_type[0] = CORE_RADIUS_ALONG_WEIGHTS;
            weight[0] = (unsigned long long)j;
            left_type[1] = CORE_RADIUS_ALONG_WEIGHTS;
            right_type[1] = CORE_RADIUS_ALONG_TURNED;
            weight[1] = 1ULL;
        }
        for (unsigned int part = 0u; part < 2u; part += 1u)
        {
            if (weight[part] == 0ULL)
            {
                continue;
            }
            const unsigned int left = left_type[part] * orders + i;
            const unsigned int right = right_type[part] * orders + j;
            const embed_u32 *const x = residues + ((embed_word)left * primes_count + t) * modes;
            const embed_u32 *const y = residues + ((embed_word)right * primes_count + t) * modes;
            const unsigned long long pair = core_radius_device_pair(x, lengths[left], y, lengths[right], n, p);
            total = (total + (weight[part] % p) * pair) % p;
        }
    }
    sums[((embed_word)sum * primes_count + t) * modes + n] = (embed_u32)total;
}
#endif

static unsigned long long core_radius_power_mod(unsigned long long base, unsigned long long power, unsigned long long p)
{
    unsigned long long result = 1ULL;
    base %= p;
    while (power > 0ULL)
    {
        if ((power & 1ULL) != 0ULL)
        {
            result = (result * base) % p;
        }
        base = (base * base) % p;
        power >>= 1u;
    }
    return result;
}

// the bits of a magnitude, 0 for 0
static unsigned int core_radius_bits(const OriorExactInteger *value)
{
    const unsigned long long used = sim_exact_limbs_used(value);
    if (used == 0ULL)
    {
        return 0u;
    }
    unsigned int top = 0u;
    embed_u32 limb = value->limb[used - 1ULL];
    while (limb != 0u)
    {
        top += 1u;
        limb >>= 1u;
    }
    return (unsigned int)(32ULL * (used - 1ULL)) + top;
}

void core_radius_device_open(CoreRadiusDevice *device, unsigned int orders, unsigned int modes,
                             unsigned int primes_count)
{
    device->primes_count = primes_count;
    device->orders = orders;
    device->modes = modes;
    device->widest = 0u;
    device->residues = EMBED_NULL;
    device->lengths_device = EMBED_NULL;
    device->primes_device = EMBED_NULL;
    device->sums = EMBED_NULL;
    // the host's lengths, primes and inverses, each a cell sized at its count, the lengths and the inverses all 0
    const unsigned long long lengths_count = (unsigned long long)CORE_RADIUS_TYPES * orders;
    // They last past this call until core_radius_device_close. No call below the caller holds that life: the
    // persistent tier
    device->lengths = (embed_u32 *)platform_cell_cleared(lengths_count, EMBED_SIZEOF(embed_u32),
                                                         platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    device->primes = (embed_u32 *)platform_cell_cleared(primes_count, EMBED_SIZEOF(embed_u32),
                                                        platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    device->inverse =
        (embed_u32 *)platform_cell_cleared((unsigned long long)primes_count * primes_count, EMBED_SIZEOF(embed_u32),
                                           platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    const int host =
        (device->lengths != EMBED_NULL) && (device->primes != EMBED_NULL) && (device->inverse != EMBED_NULL);
    s_core_radius_unmet |= host ? 0 : 1;
    // the largest primes below 2^31, each tested by trial division
    unsigned int found = 0u;
    for (embed_u32 candidate = 0x7FFFFFFFu; host && (found < primes_count); candidate -= 2u)
    {
        int prime = 1;
        for (embed_u32 divisor = 3u; (unsigned long long)divisor * divisor <= candidate; divisor += 2u)
        {
            if (candidate % divisor == 0u)
            {
                prime = 0;
                break;
            }
        }
        if (prime)
        {
            device->primes[found] = candidate;
            found += 1u;
        }
    }
    for (unsigned int t = 0u; host && (t < primes_count); t += 1u)
    {
        for (unsigned int s = 0u; s < t; s += 1u)
        {
            // Fermat: p_s^(p_t - 2) mod p_t
            device->inverse[(embed_word)t * primes_count + s] = (embed_u32)core_radius_power_mod(
                device->primes[s], (unsigned long long)device->primes[t] - 2ULL, device->primes[t]);
        }
    }
    int count = 0;
    const embed_word residue_bytes =
        (embed_word)CORE_RADIUS_TYPES * orders * primes_count * modes * EMBED_SIZEOF(embed_u32);
    const embed_word sum_bytes = (embed_word)CORE_RADIUS_SUMS * primes_count * modes * EMBED_SIZEOF(embed_u32);
    const embed_word lengths_bytes = (embed_word)lengths_count * EMBED_SIZEOF(embed_u32);
    device->available =
        host && (platform_device_counted(&count)) && (count > 0) &&
        (platform_device_room_taken(residue_bytes, platform_place_g_program_owner, 1, (void **)&device->residues)) &&
        (platform_device_filled(device->residues, (unsigned char)(0), residue_bytes)) &&
        (platform_device_room_taken(lengths_bytes, platform_place_g_program_owner, 1,
                                    (void **)&device->lengths_device)) &&
        (platform_device_filled(device->lengths_device, (unsigned char)(0), lengths_bytes)) &&
        (platform_device_room_taken(primes_count * EMBED_SIZEOF(embed_u32), platform_place_g_program_owner, 1,
                                    (void **)&device->primes_device)) &&
        (platform_device_crossed_into(device->primes_device, device->primes, primes_count * EMBED_SIZEOF(embed_u32))) &&
        (platform_device_room_taken(sum_bytes, platform_place_g_program_owner, 1, (void **)&device->sums));
}

void core_radius_device_close(CoreRadiusDevice *device)
{
    platform_device_given(device->residues, platform_place_g_program_owner);
    platform_device_given(device->lengths_device, platform_place_g_program_owner);
    platform_device_given(device->primes_device, platform_place_g_program_owner);
    platform_device_given(device->sums, platform_place_g_program_owner);
    platform_cell_released(device->lengths, platform_place_g_program_owner);
    platform_cell_released(device->primes, platform_place_g_program_owner);
    platform_cell_released(device->inverse, platform_place_g_program_owner);
    device->lengths = EMBED_NULL;
    device->primes = EMBED_NULL;
    device->inverse = EMBED_NULL;
}

void core_radius_device_put(CoreRadiusDevice *device, unsigned int type, unsigned int k,
                            const CoreRadiusWeights *weights, const OriorExactInteger *unit)
{
    if (!device->available)
    {
        return;
    }
    if ((k >= device->orders) || (weights->count > device->modes))
    {
        device->available = 0;
        return;
    }
    // the residues of one order, every prime's modes, in a cell of the temporary tier that the call gives back
    const unsigned long long residues_count = (unsigned long long)device->primes_count * device->modes;
    embed_u32 *const residues = (embed_u32 *)platform_cell_cleared(
        residues_count, EMBED_SIZEOF(embed_u32), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (residues == EMBED_NULL)
    {
        s_core_radius_unmet = 1;
        device->available = 0;
        return;
    }
    for (unsigned int m = 0u; m < weights->count; m += 1u)
    {
        OriorExactInteger scaled;
        OriorExactInteger whole;
        OriorExactInteger remainder;
        OriorExactInteger zero;
        sim_exact_unsigned(&zero, 0ULL);
        // c 2^bits, whole where c is a multiple of 2^-bits and at least 0
        const int read =
            (orior_exact_multiply(&weights->value[m].numerator, unit, &scaled) == ORIOR_EXACT_OK) &&
            (orior_exact_divide(&scaled, &weights->value[m].denominator, &whole, &remainder) == ORIOR_EXACT_OK) &&
            (orior_exact_compare(&remainder, &zero) == 0) && (sim_rational_sign(weights->value[m]) >= 0);
        if (!read)
        {
            device->available = 0;
            platform_cell_released(residues, platform_place_g_program_owner);
            return;
        }
        const unsigned int bits = core_radius_bits(&whole);
        device->widest = (bits > device->widest) ? bits : device->widest;
        const unsigned long long used = sim_exact_limbs_used(&whole);
        for (unsigned int t = 0u; t < device->primes_count; t += 1u)
        {
            const unsigned long long p = device->primes[t];
            unsigned long long residue = 0ULL;
            for (unsigned long long index = used; index > 0ULL; index -= 1ULL)
            {
                residue = ((residue << 32u) | whole.limb[index - 1ULL]) % p;
            }
            // a residue modulo a prime below 2^31 fits a limb
            residues[(embed_word)t * device->modes + m] = (embed_u32)residue;
        }
    }
    const embed_word at = (embed_word)type * device->orders + k;
    // a length is at max the device's modes, which fit 32 bits
    device->lengths[at] = (embed_u32)weights->count;
    device->available =
        (platform_device_crossed_into(device->residues + at * device->primes_count * device->modes, residues,
                                      (embed_word)residues_count * EMBED_SIZEOF(embed_u32))) &&
        (platform_device_crossed_into(device->lengths_device + at, &device->lengths[at], EMBED_SIZEOF(embed_u32)));
    platform_cell_released(residues, platform_place_g_program_owner);
}

void core_radius_device_sums(CoreRadiusDevice *device, unsigned int k, const OriorExactInteger *unit,
                             CoreRadiusWeights sums[CORE_RADIUS_SUMS])
{
    for (unsigned int sum = 0u; sum < CORE_RADIUS_SUMS; sum += 1u)
    {
        sums[sum] = CoreRadiusWeights{EMBED_NULL, 0u, 0u};
    }
    if (!device->available)
    {
        return;
    }
    // every sum is at max (k + 2) times the count of its products times 2^(2 widest); the lengths bound the count
    unsigned long long count = 0ULL;
    unsigned int modes = 0u;
    const unsigned int pairs[CORE_RADIUS_SUMS][2][2] = {
        {{CORE_RADIUS_INFLOW_WEIGHTS, CORE_RADIUS_SPIN_WEIGHTS},
         {CORE_RADIUS_ALONG_WEIGHTS, CORE_RADIUS_ANGULAR_TURNED}},
        {{CORE_RADIUS_INFLOW_WEIGHTS, CORE_RADIUS_ALONG_WEIGHTS},
         {CORE_RADIUS_ALONG_WEIGHTS, CORE_RADIUS_ALONG_TURNED}},
        {{CORE_RADIUS_SPIN_WEIGHTS, CORE_RADIUS_SPIN_WEIGHTS}, {CORE_RADIUS_SPIN_WEIGHTS, CORE_RADIUS_SPIN_WEIGHTS}}};
    for (unsigned int sum = 0u; sum < CORE_RADIUS_SUMS; sum += 1u)
    {
        for (unsigned int part = 0u; part < ((sum == 2u) ? 1u : 2u); part += 1u)
        {
            for (unsigned int i = 0u; i <= k; i += 1u)
            {
                const unsigned int left = device->lengths[(embed_word)pairs[sum][part][0] * device->orders + i];
                const unsigned int right = device->lengths[(embed_word)pairs[sum][part][1] * device->orders + (k - i)];
                count += 2ULL * left * right;
                if ((left > 0u) && (right > 0u))
                {
                    modes = (left + right - 1u > modes) ? (left + right - 1u) : modes;
                }
            }
        }
    }
    unsigned int count_bits = 0u;
    for (unsigned long long scale = count * ((unsigned long long)k + 2ULL); scale != 0ULL; scale >>= 1u)
    {
        count_bits += 1u;
    }
    if ((2u * device->widest + count_bits >= 30u * device->primes_count) || (modes > device->modes))
    {
        device->available = 0;
        return;
    }
    const PlatformDeviceDims grid = {(modes + CORE_RADIUS_THREADS - 1u) / CORE_RADIUS_THREADS, device->primes_count,
                                     CORE_RADIUS_SUMS};
    PLATFORM_DEVICE_LAUNCH(core_radius_device_kernel, grid, CORE_RADIUS_THREADS, 0u, device->residues,
                           device->lengths_device, device->primes_device, device->primes_count, device->orders,
                           device->modes, k, device->sums);
    // the sums' residues and one sum's mixed radix digits, in cells of the temporary tier that the call gives back
    const unsigned long long residues_count =
        (unsigned long long)CORE_RADIUS_SUMS * device->primes_count * device->modes;
    embed_u32 *const residues = (embed_u32 *)platform_cell_taken(
        residues_count * EMBED_SIZEOF(embed_u32), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned long long *const digits = (unsigned long long *)platform_cell_taken(
        (unsigned long long)device->primes_count * EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner,
        PLATFORM_TIER_TEMPORARY);
    s_core_radius_unmet |= ((residues == EMBED_NULL) || (digits == EMBED_NULL)) ? 1 : 0;
    device->available =
        (residues != EMBED_NULL) && (digits != EMBED_NULL) && (platform_device_waited()) &&
        (platform_device_crossed_out(residues, device->sums, (embed_word)residues_count * EMBED_SIZEOF(embed_u32)));
    if (!device->available)
    {
        platform_cell_released(residues, platform_place_g_program_owner);
        platform_cell_released(digits, platform_place_g_program_owner);
        return;
    }
    // 2^(2 bits + 1)
    OriorExactInteger square;
    OriorExactInteger scale;
    sim_rational_status_check((orior_exact_multiply(unit, unit, &square) == ORIOR_EXACT_OK) &&
                              sim_exact_scaled(&square, 2ULL, &scale));
    for (unsigned int sum = 0u; sum < CORE_RADIUS_SUMS; sum += 1u)
    {
        core_radius_taken(&sums[sum], modes, 1);
        for (unsigned int n = 0u; n < modes; n += 1u)
        {
            // Garner: x = d_0 + p_0 (d_1 + p_1 (d_2 + ...)), d_t below p_t
            for (unsigned int t = 0u; t < device->primes_count; t += 1u)
            {
                const unsigned long long p = device->primes[t];
                unsigned long long digit = residues[((embed_word)sum * device->primes_count + t) * device->modes + n];
                for (unsigned int s = 0u; s < t; s += 1u)
                {
                    digit = ((digit + p - (digits[s] % p)) % p) *
                            device->inverse[(embed_word)t * device->primes_count + s] % p;
                }
                digits[t] = digit;
            }
            OriorExactInteger whole;
            sim_exact_unsigned(&whole, digits[device->primes_count - 1u]);
            for (unsigned int t = device->primes_count - 1u; t > 0u; t -= 1u)
            {
                OriorExactInteger digit;
                OriorExactInteger raised;
                sim_exact_unsigned(&digit, digits[t - 1u]);
                sim_rational_status_check(sim_exact_scaled(&whole, device->primes[t - 1u], &raised) &&
                                          sim_exact_sum(&raised, &digit, &whole));
            }
            SimRational value;
            value.numerator = whole;
            value.denominator = scale;
            sim_rational_settle(&value);
            core_radius_pushed(&sums[sum], value);
        }
        while ((sums[sum].count != 0u) && (sim_rational_sign(sums[sum].value[sums[sum].count - 1u]) == 0))
        {
            sums[sum].count -= 1u;
        }
    }
    platform_cell_released(residues, platform_place_g_program_owner);
    platform_cell_released(digits, platform_place_g_program_owner);
}

// `weights` given a copy on the persistent tier in `retained`, its own cell given back
static void core_radius_persistent_from(CoreRadiusWeights *weights, CoreRadiusWeights *retained)
{
    core_radius_copy(weights, retained);
    core_radius_released(weights);
}

// the plain part of the spin and the along of an order. It is `weights` times L, its slope's eta times L times d, and
// its eta^2 times 8 h k D. `first` is the factor of `weights` times L
static void core_radius_plain_part(const CoreRadiusWeights *weights, const SimRational &first,
                                   const SimRational &d_eight, const CoreRadiusScale *scale, const SimRational &s,
                                   CoreRadiusWeights *out)
{
    CoreRadiusWeights l;
    core_radius_l(weights, scale, s, &l);
    core_radius_scaled(&l, first, out);
    core_radius_released(&l);
    CoreRadiusWeights slope;
    CoreRadiusWeights slope_l;
    CoreRadiusWeights slope_eta;
    CoreRadiusWeights slope_part;
    core_radius_slope(weights, &slope);
    core_radius_l(&slope, scale, s, &slope_l);
    core_radius_eta(&slope_l, &slope_eta);
    core_radius_scaled(&slope_eta, scale->d, &slope_part);
    core_radius_sum_into(out, &slope_part);
    core_radius_released(&slope);
    core_radius_released(&slope_l);
    core_radius_released(&slope_eta);
    CoreRadiusWeights eta_square;
    CoreRadiusWeights eta_part;
    core_radius_eta_square(weights, scale, &eta_square);
    core_radius_scaled(&eta_square, d_eight, &eta_part);
    core_radius_sum_into(out, &eta_part);
    core_radius_released(&eta_square);
}

// the product of `left` and `right`, times `factor` where `scaled` is 1, which the call adds into `into`
static void core_radius_product_into(CoreRadiusWeights *into, const CoreRadiusWeights *left,
                                     const CoreRadiusWeights *right, int scaled, const SimRational &factor)
{
    CoreRadiusWeights product;
    core_radius_product(left, right, &product);
    if (scaled)
    {
        CoreRadiusWeights product_scaled;
        core_radius_scaled(&product, factor, &product_scaled);
        core_radius_released(&product);
        core_radius_sum_into(into, &product_scaled);
    }
    else
    {
        core_radius_sum_into(into, &product);
    }
}

void core_radius_extend(const CoreRadiusScale *scale, const SimRational &s, unsigned int order,
                        const OriorExactInteger *unit, CoreRadiusDevice *device, CoreRadiusOrders *orders)
{
    const SimRational one = core_radius_number(1LL, 1LL);
    const SimRational two = core_radius_number(2LL, 1LL);
    const SimRational eight_h = core_radius_times(core_radius_number(8LL, 1LL), scale->h);
    const SimRational angular_c = core_radius_plus(two, core_radius_times(two, scale->h));
    const SimRational along_c = core_radius_times(two, scale->a);
    const SimRational pressure_c = core_radius_times(core_radius_number(4LL, 1LL), scale->a);
    CoreRadiusWeights *const f = orders->f;
    CoreRadiusWeights *const g = orders->g;
    CoreRadiusWeights *const q = orders->q;
    CoreRadiusWeights *const inflow = orders->inflow;
    for (unsigned int k = 0u; k < orders->inflow_count; k += 1u)
    {
        core_radius_released(&inflow[k]);
    }
    orders->inflow_count = 0u;
    // the Z parts of each order to `order`, in cells of the temporary tier that the call gives back before it returns
    CoreRadiusWeights *const angular_turned =
        (CoreRadiusWeights *)platform_cell_cleared((unsigned long long)order + 1ULL, EMBED_SIZEOF(CoreRadiusWeights),
                                                   platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    CoreRadiusWeights *const along_turned =
        (CoreRadiusWeights *)platform_cell_cleared((unsigned long long)order + 1ULL, EMBED_SIZEOF(CoreRadiusWeights),
                                                   platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    // the orders hold order + 2 orders of each field, and the inflow order + 1
    const int room = (angular_turned != EMBED_NULL) && (along_turned != EMBED_NULL) && (orders->room >= order + 2u) &&
                     (orders->count != 0u);
    s_core_radius_unmet |= room ? 0 : 1;
    for (unsigned int k = 0u; room && (k <= order); k += 1u)
    {
        const SimRational order_k = core_radius_number((long long)k, 1LL);
        const SimRational next = core_radius_plus(order_k, one);
        core_radius_turned_weights(&g[k], along_c, k, scale, s, &along_turned[k]);
        CoreRadiusWeights inflow_made;
        core_radius_scaled(&along_turned[k], core_radius_times(s, sim_rational_reciprocal(next)), &inflow_made);
        core_radius_persistent_from(&inflow_made, &inflow[k]);
        orders->inflow_count = k + 1u;
        core_radius_turned_weights(&f[k], angular_c, k, scale, s, &angular_turned[k]);
        if (unit != EMBED_NULL)
        {
            core_radius_round_up(&along_turned[k], unit);
            core_radius_round_up(&inflow[k], unit);
            core_radius_round_up(&angular_turned[k], unit);
        }
        const int on_device = (device != EMBED_NULL) && (unit != EMBED_NULL);
        if (on_device)
        {
            core_radius_device_put(device, CORE_RADIUS_SPIN_WEIGHTS, k, &f[k], unit);
            core_radius_device_put(device, CORE_RADIUS_ALONG_WEIGHTS, k, &g[k], unit);
            core_radius_device_put(device, CORE_RADIUS_INFLOW_WEIGHTS, k, &inflow[k], unit);
            core_radius_device_put(device, CORE_RADIUS_ANGULAR_TURNED, k, &angular_turned[k], unit);
            core_radius_device_put(device, CORE_RADIUS_ALONG_TURNED, k, &along_turned[k], unit);
        }
        if (k + 1u < orders->count)
        {
            continue;
        }
        const SimRational d_eight = core_radius_times(core_radius_times(eight_h, order_k), scale->d);
        CoreRadiusWeights spin;
        core_radius_plain_part(&f[k], core_radius_plus(next, scale->h), d_eight, scale, s, &spin);
        CoreRadiusWeights along;
        core_radius_plain_part(&g[k], core_radius_plus(order_k, scale->a), d_eight, scale, s, &along);
        CoreRadiusWeights pressure_turned;
        core_radius_turned_weights(&q[k], pressure_c, k, scale, s, &pressure_turned);
        core_radius_sum_into(&along, &pressure_turned);
        CoreRadiusWeights square = {EMBED_NULL, 0u, 0u};
        if (on_device)
        {
            CoreRadiusWeights sums[CORE_RADIUS_SUMS];
            core_radius_device_sums(device, k, unit, sums);
            core_radius_sum_into(&spin, &sums[0]);
            core_radius_sum_into(&along, &sums[1]);
            square = sums[2];
        }
        else
        {
            for (unsigned int i = 0u; i <= k; i += 1u)
            {
                const unsigned int j = k - i;
                const SimRational rest = core_radius_number((long long)j, 1LL);
                core_radius_product_into(&spin, &inflow[i], &f[j], 1, core_radius_plus(rest, one));
                core_radius_product_into(&spin, &g[i], &angular_turned[j], 0, one);
                core_radius_product_into(&along, &inflow[i], &g[j], 1, rest);
                core_radius_product_into(&along, &g[i], &along_turned[j], 0, one);
                core_radius_product_into(&square, &f[i], &f[j], 0, one);
            }
        }
        const unsigned int at = orders->count;
        CoreRadiusWeights made;
        core_radius_scaled(
            &spin,
            sim_rational_reciprocal(core_radius_times(core_radius_times(two, next), core_radius_plus(next, one))),
            &made);
        core_radius_persistent_from(&made, &f[at]);
        core_radius_scaled(&along, sim_rational_reciprocal(core_radius_times(two, core_radius_times(next, next))),
                           &made);
        core_radius_persistent_from(&made, &g[at]);
        CoreRadiusWeights square_l;
        CoreRadiusWeights square_ll;
        core_radius_l(&square, scale, s, &square_l);
        core_radius_l(&square_l, scale, s, &square_ll);
        core_radius_scaled(&square_ll, sim_rational_reciprocal(next), &made);
        core_radius_persistent_from(&made, &q[at]);
        core_radius_released(&square_l);
        core_radius_released(&square_ll);
        orders->count = at + 1u;
        if (unit != EMBED_NULL)
        {
            core_radius_round_up(&f[at], unit);
            core_radius_round_up(&g[at], unit);
            core_radius_round_up(&q[at], unit);
        }
        core_radius_released(&spin);
        core_radius_released(&along);
        core_radius_released(&square);
    }
    for (unsigned int k = 0u; (angular_turned != EMBED_NULL) && (k <= order); k += 1u)
    {
        core_radius_released(&angular_turned[k]);
    }
    for (unsigned int k = 0u; (along_turned != EMBED_NULL) && (k <= order); k += 1u)
    {
        core_radius_released(&along_turned[k]);
    }
    platform_cell_released(angular_turned, platform_place_g_program_owner);
    platform_cell_released(along_turned, platform_place_g_program_owner);
}

int core_radius_same(const CoreRadiusWeights *left, const CoreRadiusWeights *right)
{
    const unsigned int length = (left->count > right->count) ? left->count : right->count;
    for (unsigned int m = 0u; m < length; m += 1u)
    {
        const SimRational one = (m < left->count) ? left->value[m] : core_radius_number(0LL, 1LL);
        const SimRational other = (m < right->count) ? right->value[m] : core_radius_number(0LL, 1LL);
        if (sim_rational_sign(sim_rational_difference(one, other)) != 0)
        {
            return 0;
        }
    }
    return 1;
}

SimRational core_radius_value(const CoreRadiusWeights *weights, const SimRational &xi)
{
    SimRational after = core_radius_number(0LL, 1LL);
    SimRational later = core_radius_number(0LL, 1LL);
    const SimRational twice = core_radius_times(core_radius_number(2LL, 1LL), xi);
    for (unsigned int m = weights->count; m > 1u; m -= 1u)
    {
        const SimRational current =
            sim_rational_difference(core_radius_plus(weights->value[m - 1u], core_radius_times(twice, after)), later);
        later = after;
        after = current;
    }
    const SimRational first = (weights->count == 0u) ? core_radius_number(0LL, 1LL) : weights->value[0];
    return sim_rational_difference(core_radius_plus(first, core_radius_times(xi, after)), later);
}

// the magnitudes of `weights`, or the weights themselves where `exact` is 1, as a copy on the persistent tier in
// `retained`
static void core_radius_persistent_signed(const CoreRadiusWeights *weights, int exact, CoreRadiusWeights *retained)
{
    core_radius_taken(retained, weights->count, 0);
    for (unsigned int m = 0u; m < retained->room; m += 1u)
    {
        core_radius_pushed(retained, exact ? weights->value[m] : sim_rational_absolute(weights->value[m]));
    }
}

void core_radius_weights(const CoreRadiusScale *scale, const CoreRadiusWeights *angular, const CoreRadiusWeights *axial,
                         const CoreRadiusWeights *pressure, unsigned int order, const SimRational &s,
                         CoreRadiusOrders *orders)
{
    const int exact = sim_rational_sign(s) < 0;
    core_radius_orders_taken(orders, order + 2u);
    const CoreRadiusWeights *const given[3] = {angular, axial, pressure};
    CoreRadiusWeights *const fields[3] = {orders->f, orders->g, orders->q};
    for (unsigned int field = 0u; (orders->room != 0u) && (field < 3u); field += 1u)
    {
        CoreRadiusWeights data;
        core_radius_cut_weights(given[field], scale->cut, &data);
        core_radius_persistent_signed(&data, exact, &fields[field][0]);
        core_radius_released(&data);
    }
    orders->count = (orders->room != 0u) ? 1u : 0u;
    core_radius_extend(scale, s, order, EMBED_NULL, EMBED_NULL, orders);
}

void core_radius_continued(const CoreRadiusScale *scale, const CoreRadiusOrders *exact, unsigned int order,
                           unsigned int last, const OriorExactInteger *unit, CoreRadiusDevice *device,
                           CoreRadiusOrders *continued)
{
    core_radius_orders_taken(continued, last + 2u);
    const int given = (continued->room != 0u) && (exact->count > order) && (last >= order);
    s_core_radius_unmet |= given ? 0 : 1;
    for (unsigned int k = 0u; given && (k <= order); k += 1u)
    {
        core_radius_persistent_signed(&exact->f[k], 0, &continued->f[k]);
        core_radius_persistent_signed(&exact->g[k], 0, &continued->g[k]);
        core_radius_persistent_signed(&exact->q[k], 0, &continued->q[k]);
        // the exact orders' magnitudes rounded up as they enter the carry, every weight it reads a multiple of 1 / unit
        core_radius_round_up(&continued->f[k], unit);
        core_radius_round_up(&continued->g[k], unit);
        core_radius_round_up(&continued->q[k], unit);
    }
    continued->count = given ? (order + 1u) : 0u;
    core_radius_extend(scale, core_radius_number(1LL, 1LL), last, unit, device, continued);
}
