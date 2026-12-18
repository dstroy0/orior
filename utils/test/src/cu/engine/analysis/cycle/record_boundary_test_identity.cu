// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// record_boundary_test_identity.cu: written, read off, through and the identity
#include "../../../../../../../includes/arith/arith.h"
#include "../../../../../../../includes/platform/platform.h"
#include "memoria_operor/memoria_operor.h"
#include "record_boundary_test_internal.h"

// write onto the boundary and read back: the fields are a crystal, T^-1 rebuilds the samples and T the crystal again.
// Flips of the crystal's bits are T^-1's precision.
void boundary_written(BoundaryResults *results)
{
    BoundaryProgram *const program = (BoundaryProgram *)platform_cell_cleared(
        1u, sizeof(BoundaryProgram), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    BoundaryTower *const back = (BoundaryTower *)platform_cell_cleared(
        1u, sizeof(BoundaryTower), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    BoundaryTower *const again = (BoundaryTower *)platform_cell_cleared(
        1u, sizeof(BoundaryTower), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if ((program == NULL) || (back == NULL) || (again == NULL))
    {
        boundary_check(results, 0, "the written boundary is allocated");
        platform_cell_released(program, platform_place_g_program_owner);
        platform_cell_released(back, platform_place_g_program_owner);
        platform_cell_released(again, platform_place_g_program_owner);
        return;
    }
    unsigned int crystal[BOUNDARY_TEST_SAMPLES];
    for (unsigned int at = 0u; at < BOUNDARY_TEST_SAMPLES; at += 1u)
    {
        crystal[at] = boundary_append(program, ENGINE_RECORD_FIELD_SIGNED, at, 0u);
    }
    boundary_inverse(program, crystal, NULL, NULL, back, BOUNDARY_TEST_SAMPLES, BOUNDARY_TEST_LEVELS);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = again->low[0], .src = back->low[0], .bytes = sizeof(again->low[0]));
    boundary_forward(program, again, BOUNDARY_TEST_SAMPLES, BOUNDARY_TEST_LEVELS);
    for (unsigned int at = 0u; at < BOUNDARY_TEST_SAMPLES; at += 1u)
    {
        boundary_output(program, back->low[0][at]);
    }
    for (unsigned int at = 0u; at < BOUNDARY_TEST_SAMPLES; at += 1u)
    {
        boundary_output(program, again->crystal[at]);
    }
    BoundaryLoaded loaded;
    const int loads = boundary_load(program, BOUNDARY_TEST_SAMPLES, &loaded);
    boundary_check(results, loads, "T^-1 then T over a written crystal encodes, arranges with reuse and loads");
    if (loads != 0)
    {
        int range = 0;
        boundary_precision(results, &loaded, program, boundary_host_inverse, g_boundary_inverse_matrix,
                           BOUNDARY_TEST_INVERSE_RANGE, 1, "written (T^-1 then T)", &range);
        boundary_check(results, range == (int)BOUNDARY_TEST_INVERSE_RANGE, "T^-1's range L + 2 is met on the device");
        boundary_free(&loaded);
    }
    platform_cell_released(program, platform_place_g_program_owner);
    platform_cell_released(back, platform_place_g_program_owner);
    platform_cell_released(again, platform_place_g_program_owner);
}

// T alone over the samples: its precision, then what passes through it, then the identity null permutations take
static void boundary_through(BoundaryResults *results, BoundaryLoaded *loaded, const BoundaryProgram *program);

static void boundary_identity(BoundaryResults *results, BoundaryLoaded *loaded, const BoundaryProgram *program);

void boundary_read_off(BoundaryResults *results)
{
    BoundaryProgram *const program = (BoundaryProgram *)platform_cell_cleared(
        1u, sizeof(BoundaryProgram), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    BoundaryTower *const tower = (BoundaryTower *)platform_cell_cleared(
        1u, sizeof(BoundaryTower), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if ((program == NULL) || (tower == NULL))
    {
        boundary_check(results, 0, "the forward tower is allocated");
        platform_cell_released(program, platform_place_g_program_owner);
        platform_cell_released(tower, platform_place_g_program_owner);
        return;
    }
    for (unsigned int at = 0u; at < BOUNDARY_TEST_SAMPLES; at += 1u)
    {
        tower->low[0][at] = boundary_append(program, ENGINE_RECORD_FIELD_SIGNED, at, 0u);
    }
    boundary_forward(program, tower, BOUNDARY_TEST_SAMPLES, BOUNDARY_TEST_LEVELS);
    for (unsigned int at = 0u; at < BOUNDARY_TEST_SAMPLES; at += 1u)
    {
        boundary_output(program, tower->crystal[at]);
    }
    BoundaryLoaded loaded;
    const int loads = boundary_load(program, BOUNDARY_TEST_SAMPLES, &loaded);
    boundary_check(results, loads, "T over 64 samples encodes, arranges with reuse and loads");
    if (loads != 0)
    {
        int range = 0;
        boundary_precision(results, &loaded, program, boundary_host_forward, g_boundary_forward_matrix,
                           BOUNDARY_TEST_RANGE, 0, "read off (T)", &range);
        boundary_check(results, range == (int)BOUNDARY_TEST_RANGE, "T's range 3L is met on the device");
        boundary_through(results, &loaded, program);
        boundary_identity(results, &loaded, program);
        boundary_free(&loaded);
    }
    platform_cell_released(program, platform_place_g_program_owner);
    platform_cell_released(tower, platform_place_g_program_owner);
}

// what passes through T, one type per quarter of the pairs: a constant c added to every sample must move only the
// crystal's lows, each by c; a vector 2^(3L) z must move the crystal by M z exactly; negation and doubling are
// counted where they pass
static void boundary_through(BoundaryResults *results, BoundaryLoaded *loaded, const BoundaryProgram *program)
{
    const unsigned int n = BOUNDARY_TEST_SAMPLES;
    const unsigned int lows = BOUNDARY_TEST_SAMPLES >> BOUNDARY_TEST_LEVELS;
    const unsigned int lanes = 2u * BOUNDARY_TEST_PAIRS;
    const unsigned int out_limbs = loaded->layout.out_limbs;
    unsigned int *const atoms = (unsigned int *)platform_cell_cleared(
        (size_t)lanes * n, sizeof(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const host_out = (unsigned int *)platform_cell_cleared(
        (size_t)lanes * out_limbs, sizeof(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const device_out = (unsigned int *)platform_cell_cleared(
        (size_t)lanes * out_limbs, sizeof(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    long long *const added = (long long *)platform_cell_cleared(
        (size_t)BOUNDARY_TEST_PAIRS * n, sizeof(long long), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const int buffers = (atoms != NULL) && (host_out != NULL) && (device_out != NULL) && (added != NULL);
    for (unsigned int pair = 0u; (buffers != 0) && (pair < BOUNDARY_TEST_PAIRS); pair += 1u)
    {
        const unsigned int type = pair % 4u;
        // a constant below 2^19 in magnitude, shared by every sample
        const long long constant = (long long)(boundary_random() & 0xFFFFFu) - (1LL << 19u);
        for (unsigned int at = 0u; at < n; at += 1u)
        {
            // a base sample below 2^21 in magnitude. Every moved sample stays inside the field
            const long long base = (long long)(boundary_random() & 0x3FFFFFu) - (1LL << 21u);
            long long moved = base;
            if (type == 0u)
            {
                added[((size_t)pair * n) + at] = constant;
                moved = base + constant;
            }
            else if (type == 1u)
            {
                const long long lattice = (long long)(boundary_random() & 0xFFu) - 128LL;
                added[((size_t)pair * n) + at] = lattice;
                moved = base + (lattice * (1LL << BOUNDARY_TEST_RANGE));
            }
            else if (type == 2u)
            {
                moved = -base;
            }
            else
            {
                moved = 2LL * base;
            }
            atoms[((size_t)(2u * pair) * n) + at] = boundary_word(base);
            atoms[((size_t)((2u * pair) + 1u) * n) + at] = boundary_word(moved);
        }
    }
    const int ran = (buffers != 0) && (boundary_run(loaded, atoms, lanes, host_out, device_out) != 0);
    unsigned int passed[4] = {0u, 0u, 0u, 0u};
    for (unsigned int pair = 0u; (ran != 0) && (pair < BOUNDARY_TEST_PAIRS); pair += 1u)
    {
        const unsigned int type = pair % 4u;
        const unsigned int *const base = &device_out[(size_t)(2u * pair) * out_limbs];
        const unsigned int *const moved = &device_out[(size_t)((2u * pair) + 1u) * out_limbs];
        int passes = 1;
        for (unsigned int at = 0u; at < n; at += 1u)
        {
            const DeviceRecordStep *const step = &loaded->layout.step_table[program->outputs[at]];
            const long long before = boundary_read(base, step);
            const long long after = boundary_read(moved, step);
            long long expected = 0LL;
            if (type == 0u)
            {
                expected = before + ((at < lows) ? added[(size_t)pair * n] : 0LL);
            }
            else if (type == 1u)
            {
                expected = before;
                for (unsigned int input = 0u; input < n; input += 1u)
                {
                    expected += g_boundary_forward_matrix[at][input] * added[((size_t)pair * n) + input];
                }
            }
            else if (type == 2u)
            {
                expected = -before;
            }
            else
            {
                expected = 2LL * before;
            }
            passes = passes && (after == expected);
        }
        passed[type] += (passes != 0) ? 1u : 0u;
    }
    const unsigned int each = BOUNDARY_TEST_PAIRS / 4u;
    mmgr_line_put(&results->line, "  through T, of ");
    mmgr_line_decimal(&results->line, each, 1u);
    mmgr_line_put(&results->line, " pairs each: a constant lands on the lows alone on ");
    mmgr_line_decimal(&results->line, passed[0], 1u);
    mmgr_line_put(&results->line, ", 2^12 z lands as M z on ");
    mmgr_line_decimal(&results->line, passed[1], 1u);
    mmgr_line_put(&results->line, "; negation passes on ");
    mmgr_line_decimal(&results->line, passed[2], 1u);
    mmgr_line_put(&results->line, ", doubling on ");
    mmgr_line_decimal(&results->line, passed[3], 1u);
    mmgr_line_ch(&results->line, '\n');
    boundary_check(results, ran != 0, "the pairs run on the host and the device, word for word");
    boundary_check(results, passed[0] == each, "a constant on every sample moves only the crystal's lows, each by it");
    boundary_check(results, passed[1] == each, "a vector in 2^(3L) Z^n moves the crystal by M times it exactly");
    boundary_check(results, (passed[2] < each) && (passed[3] < each), "negation and doubling do not pass through T");
    platform_cell_released(atoms, platform_place_g_program_owner);
    platform_cell_released(host_out, platform_place_g_program_owner);
    platform_cell_released(device_out, platform_place_g_program_owner);
    platform_cell_released(added, platform_place_g_program_owner);
}

// one lane's samples in a complexity class: 0 a ramp, 1 a ramp +-8, 2 a ramp +-1024, 3 noise over the field
void boundary_class_fill(unsigned int *atom, unsigned int type)
{
    const long long start = (long long)(boundary_random() & 0xFFFFFu) - (1LL << 19u);
    const long long slope = (long long)(boundary_random() & 0xFFFu) - 2048LL;
    for (unsigned int at = 0u; at < BOUNDARY_TEST_SAMPLES; at += 1u)
    {
        long long value = start + (slope * (long long)at);
        if (type == 1u)
        {
            value += (long long)(boundary_random() % 17u) - 8LL;
        }
        else if (type == 2u)
        {
            value += (long long)(boundary_random() % 2049u) - 1024LL;
        }
        atom[at] = (type == 3u) ? (boundary_random() & ((1u << BOUNDARY_TEST_FIELD_BITS) - 1u)) : boundary_word(value);
    }
}

// a value's heap: its magnitude's bits and a sign bit where it is not zero
unsigned int boundary_heap(long long value)
{
    // the magnitude of any value here is below 2^63
    unsigned long long magnitude = (value < 0LL) ? (unsigned long long)(-value) : (unsigned long long)value;
    unsigned int bits = 0u;
    while (magnitude != 0ULL)
    {
        magnitude >>= 1u;
        bits += 1u;
    }
    return (bits == 0u) ? 0u : (bits + 1u);
}

// The identity of a lane's structure, taken with T and null permutations of T's input. Each lane is drawn with
// BOUNDARY_TEST_IDENTITY_DRAWS keyed shuffles
// of its own samples. A shuffle preserves every value. The samples' heap is the same on every draw, and T preserves the
// count exactly (det M = 1, Haar measure). Whatever the crystal's heap distinguishes is the arrangement alone. A
// lane is identified when its crystal's heap is below every draw's. With no arrangement to find, the lane and its
// draws are exchangeable and a lane is identified with probability at max 1/(draws + 1), as the period reading's
// null (A12).
static void boundary_identity(BoundaryResults *results, BoundaryLoaded *loaded, const BoundaryProgram *program)
{
    const unsigned int n = BOUNDARY_TEST_SAMPLES;
    const unsigned int group = 1u + BOUNDARY_TEST_IDENTITY_DRAWS;
    const unsigned int lanes = BOUNDARY_TEST_CLASSES * BOUNDARY_TEST_IDENTITY_BASES * group;
    const unsigned int out_limbs = loaded->layout.out_limbs;
    unsigned int *const atoms = (unsigned int *)platform_cell_cleared(
        (size_t)lanes * n, sizeof(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const host_out = (unsigned int *)platform_cell_cleared(
        (size_t)lanes * out_limbs, sizeof(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const device_out = (unsigned int *)platform_cell_cleared(
        (size_t)lanes * out_limbs, sizeof(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const int buffers = (atoms != NULL) && (host_out != NULL) && (device_out != NULL);
    for (unsigned int first = 0u; (buffers != 0) && (first < lanes); first += group)
    {
        unsigned int *const own = &atoms[(size_t)first * n];
        boundary_class_fill(own, first / (BOUNDARY_TEST_IDENTITY_BASES * group));
        for (unsigned int draw = 1u; draw < group; draw += 1u)
        {
            unsigned int *const shuffled = &atoms[(size_t)(first + draw) * n];
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = shuffled, .src = own, .bytes = (size_t)n * sizeof(unsigned int));
            // Fisher-Yates from the top: each place swaps with one at or below it
            for (unsigned int at = n - 1u; at >= 1u; at -= 1u)
            {
                const unsigned int with = boundary_random() % (at + 1u);
                const unsigned int temporary = shuffled[at];
                shuffled[at] = shuffled[with];
                shuffled[with] = temporary;
            }
        }
    }
    const int ran = (buffers != 0) && (boundary_run(loaded, atoms, lanes, host_out, device_out) != 0);
    unsigned int identified[BOUNDARY_TEST_CLASSES] = {0u, 0u, 0u, 0u};
    unsigned long long own_heap[BOUNDARY_TEST_CLASSES] = {0ULL, 0ULL, 0ULL, 0ULL};
    unsigned long long null_heap[BOUNDARY_TEST_CLASSES] = {0ULL, 0ULL, 0ULL, 0ULL};
    int unchanged = 1;
    // the crystal is a one-to-one identity of its samples: a draw's crystal equals the lane's exactly when the
    // shuffle moved no value, and every draw that moved one must change the crystal
    unsigned int draws_fixed = 0u;
    unsigned int draws_one_to_one = 0u;
    for (unsigned int first = 0u; (ran != 0) && (first < lanes); first += group)
    {
        const unsigned int type = first / (BOUNDARY_TEST_IDENTITY_BASES * group);
        unsigned long long crystal[1u + BOUNDARY_TEST_IDENTITY_DRAWS];
        unsigned long long samples[1u + BOUNDARY_TEST_IDENTITY_DRAWS];
        for (unsigned int member = 0u; member < group; member += 1u)
        {
            const unsigned int lane = first + member;
            crystal[member] = 0ULL;
            samples[member] = 0ULL;
            for (unsigned int at = 0u; at < n; at += 1u)
            {
                crystal[member] += boundary_heap(boundary_read(&device_out[(size_t)lane * out_limbs],
                                                               &loaded->layout.step_table[program->outputs[at]]));
                samples[member] += boundary_heap(boundary_field(atoms[((size_t)lane * n) + at]));
            }
            unchanged = unchanged && (samples[member] == samples[0]);
        }
        int below = 1;
        for (unsigned int draw = 1u; draw < group; draw += 1u)
        {
            below = below && (crystal[0] < crystal[draw]);
            null_heap[type] += crystal[draw];
            const int same_samples =
                EMBED_CALL(memor.cmp, MemoriaCfg, .src = &atoms[(size_t)first * n],
                           .other = &atoms[(size_t)(first + draw) * n], .bytes = (size_t)n * sizeof(unsigned int)) == 0;
            int same_crystal = 1;
            for (unsigned int at = 0u; at < n; at += 1u)
            {
                const DeviceRecordStep *const step = &loaded->layout.step_table[program->outputs[at]];
                same_crystal = same_crystal && (boundary_read(&device_out[(size_t)first * out_limbs], step) ==
                                                boundary_read(&device_out[(size_t)(first + draw) * out_limbs], step));
            }
            draws_fixed += (same_samples != 0) ? 1u : 0u;
            draws_one_to_one += (same_samples == same_crystal) ? 1u : 0u;
        }
        own_heap[type] += crystal[0];
        identified[type] += (below != 0) ? 1u : 0u;
    }
    const char *const names[BOUNDARY_TEST_CLASSES] = {"ramp", "ramp +-8", "ramp +-1024", "noise"};
    mmgr_line_put(&results->line, "  identity by null permutation, ");
    mmgr_line_decimal(&results->line, BOUNDARY_TEST_IDENTITY_DRAWS, 1u);
    mmgr_line_put(&results->line, " draws a lane, lanes identified of ");
    mmgr_line_decimal(&results->line, BOUNDARY_TEST_IDENTITY_BASES, 1u);
    mmgr_line_put(&results->line, " (crystal heap against the draws' mean):");
    for (unsigned int type = 0u; type < BOUNDARY_TEST_CLASSES; type += 1u)
    {
        mmgr_line_put(&results->line, (type == 0u) ? " " : "; ");
        mmgr_line_put(&results->line, names[type]);
        mmgr_line_ch(&results->line, ' ');
        mmgr_line_decimal(&results->line, identified[type], 1u);
        mmgr_line_put(&results->line, " (");
        boundary_hundredths(&results->line, own_heap[type] * BOUNDARY_TEST_IDENTITY_DRAWS, null_heap[type]);
        mmgr_line_ch(&results->line, ')');
    }
    const unsigned int draws_total =
        BOUNDARY_TEST_CLASSES * BOUNDARY_TEST_IDENTITY_BASES * BOUNDARY_TEST_IDENTITY_DRAWS;
    mmgr_line_put(&results->line, "\n    one to one: ");
    mmgr_line_decimal(&results->line, draws_one_to_one, 1u);
    mmgr_line_put(&results->line, " of ");
    mmgr_line_decimal(&results->line, draws_total, 1u);
    mmgr_line_put(&results->line, " draws change the crystal exactly when they move a value (");
    mmgr_line_decimal(&results->line, draws_fixed, 1u);
    mmgr_line_put(&results->line, " moved none)\n");
    // the null's bound on identified noise lanes: bases / (draws + 1) and five of its standard deviations
    const double rate = 1.0 / (double)(BOUNDARY_TEST_IDENTITY_DRAWS + 1u);
    const double bases = (double)BOUNDARY_TEST_IDENTITY_BASES;
    const double ceiling = (bases * rate) + (5.0 * arith_root(bases * rate * (1.0 - rate)));
    boundary_check(results, ran != 0, "the identity lanes run on the host and the device, word for word");
    boundary_check(results, unchanged,
                   "a null permutation preserves every value: the samples' heap is the same on every draw");
    boundary_check(results, draws_one_to_one == draws_total,
                   "the crystal is a one-to-one identity: T(pi x) = T(x) exactly when pi x = x");
    // a structured lane is not promised to be identified: a shallow ramp under +-1024 is mostly noise, and its
    // shuffles have little arrangement to destroy. The null bounds the rate; each structured class must
    // are far past it
    boundary_check(results,
                   ((double)identified[0] > ceiling) && ((double)identified[1] > ceiling) &&
                       ((double)identified[2] > ceiling),
                   "each structured class is identified past the null's bound");
    boundary_check(results, (double)identified[3] <= ceiling,
                   "noise is identified no more often than the null allows, 1 / (draws + 1) within five deviations");
    platform_cell_released(atoms, platform_place_g_program_owner);
    platform_cell_released(host_out, platform_place_g_program_owner);
    platform_cell_released(device_out, platform_place_g_program_owner);
}
