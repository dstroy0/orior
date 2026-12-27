// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// record_gaussian_test_main.cu: main
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../includes/platform/platform_device.h"
#include "memoria_operor/memoria_operor.h"
#include "record_gaussian_test_internal.h"

// (1 + i)^k for k = 0 to 8, read off its polar form 2^(k/2) e^(i k pi / 4)
static const long long s_gaussian_power_real[GAUSSIAN_TEST_FLOORS + 1u] = {1LL,  1LL, 0LL, -2LL, -4LL,
                                                                           -4LL, 0LL, 8LL, 16LL};

static const long long s_gaussian_power_imaginary[GAUSSIAN_TEST_FLOORS + 1u] = {0LL,  1LL,  2LL,  2LL, 0LL,
                                                                                -4LL, -8LL, -8LL, 0LL};

// The most bytes that the test holds on the device at once, for the forward program `layout` and the inverse programs.
// The loads come in order, each beside the records before it. Then the forward run holds every record, and its
// lanes' fields and records stay while the inverse programs run over the lanes and over one pair
static unsigned long long gaussian_declared(const EngineRecordLayout *layout, const GaussianLoaded *inverse)
{
    unsigned long long most = cycle_record_load_bytes(layout);
    unsigned long long records = cycle_record_bytes(layout);
    for (unsigned int floors = 1u; floors <= GAUSSIAN_TEST_FLOORS; floors += 1u)
    {
        const unsigned long long load = records + cycle_record_load_bytes(&inverse[floors].layout);
        most = (load > most) ? load : most;
        records += cycle_record_bytes(&inverse[floors].layout);
    }
    const unsigned long long atoms =
        platform_cell_bytes((unsigned long long)GAUSSIAN_TEST_LANES * 2u * EMBED_SIZEOF(unsigned int));
    const unsigned long long held =
        records + atoms +
        platform_cell_bytes((unsigned long long)GAUSSIAN_TEST_LANES * layout->out_limbs * EMBED_SIZEOF(unsigned int));
    const unsigned long long forward = held + cycle_record_run_bytes(layout->out_limbs, GAUSSIAN_TEST_LANES);
    most = (forward > most) ? forward : most;
    const unsigned int eight_limbs = inverse[GAUSSIAN_TEST_FLOORS].layout.out_limbs;
    const unsigned long long eight =
        held + atoms +
        platform_cell_bytes((unsigned long long)GAUSSIAN_TEST_LANES * eight_limbs * EMBED_SIZEOF(unsigned int)) +
        cycle_record_run_bytes(eight_limbs, GAUSSIAN_TEST_LANES);
    most = (eight > most) ? eight : most;
    for (unsigned int floors = 1u; floors <= GAUSSIAN_TEST_FLOORS; floors += 1u)
    {
        const unsigned int limbs = inverse[floors].layout.out_limbs;
        const unsigned long long pair = held + platform_cell_bytes(2ULL * EMBED_SIZEOF(unsigned int)) +
                                        platform_cell_bytes((unsigned long long)limbs * EMBED_SIZEOF(unsigned int)) +
                                        cycle_record_run_bytes(limbs, 1ULL);
        most = (pair > most) ? pair : most;
    }
    return most;
}

int program_main(int count, char **arguments)
{
    char line_buffer[SIM_LINE_CAPACITY];
    SimResults results;
    sim_open(&results, line_buffer);

    // z = a + b i in fields 0 and 1; floor k writes a_k = a_(k-1) - b_(k-1) at step 2k and b_k = a_(k-1) + b_(k-1)
    // at step 2k + 1
    EngineRecordStep steps[GAUSSIAN_TEST_STEPS];
    unsigned int outputs[GAUSSIAN_TEST_OUTPUTS];
    steps[0] = EngineRecordStep{ENGINE_RECORD_FIELD_SIGNED, 0u, 0u, 0u};
    steps[1] = EngineRecordStep{ENGINE_RECORD_FIELD_SIGNED, 1u, 0u, 0u};
    for (unsigned int level = 1u; level <= GAUSSIAN_TEST_FLOORS; level += 1u)
    {
        const unsigned int real_before = 2u * (level - 1u);
        const unsigned int imaginary_before = real_before + 1u;
        steps[2u * level] = EngineRecordStep{ENGINE_RECORD_DIFFERENCE, real_before, imaginary_before, 0u};
        steps[(2u * level) + 1u] = EngineRecordStep{ENGINE_RECORD_SUM, real_before, imaginary_before, 0u};
        outputs[2u * (level - 1u)] = 2u * level;
        outputs[(2u * (level - 1u)) + 1u] = (2u * level) + 1u;
    }
    const unsigned int field_bits[2] = {GAUSSIAN_TEST_FIELD_BITS, GAUSSIAN_TEST_FIELD_BITS};
    const unsigned int field_offset[2] = {0u, 32u};
    const unsigned int in_limbs[ENGINE_RECORD_MEMBERS_MAX] = {2u, 0u, 0u};
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    EngineRecordKey key;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &key, .bytes = EMBED_SIZEOF(key), .val = 0);
    EngineRecordLayout layout;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &layout, .bytes = EMBED_SIZEOF(layout), .val = 0);
    CycleRecord *record = EMBED_NULL;
    const KeymathRecordRequest encode_request = {
        steps, GAUSSIAN_TEST_STEPS, field_bits, 2u, 1u, outputs, GAUSSIAN_TEST_OUTPUTS, EMBED_NULL, 0u, &key, &error};
    int ok = keymath_record_encode(&encode_request) != KEYMATH_ERROR;
    const KeyScheduleRecordRequest layout_request = {&key, field_offset, 2u, in_limbs, 1, &layout, &error};
    ok = ok && (key_schedule_record_layout(&layout_request) != KEY_SCHEDULE_ERROR);
    // one inverse program for each count of floors, 1 to 8; inverse[0] is unused
    GaussianLoaded inverse[GAUSSIAN_TEST_FLOORS + 1u];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = inverse, .bytes = EMBED_SIZEOF(inverse), .val = 0);
    for (unsigned int floors = 1u; floors <= GAUSSIAN_TEST_FLOORS; floors += 1u)
    {
        ok = ok && gaussian_inverse_build(floors, &inverse[floors], &error);
    }
    const unsigned long long declared = (ok != 0) ? gaussian_declared(&layout, inverse) : 0ULL;
    ok = ok && sim_job_submit(&results, "record_gaussian_test", count, arguments, declared);
    ok = ok && (cycle_record_load(&layout, &record, &error) != CYCLE_ERROR);
    for (unsigned int floors = 1u; floors <= GAUSSIAN_TEST_FLOORS; floors += 1u)
    {
        ok = ok && (cycle_record_load(&inverse[floors].layout, &inverse[floors].record, &error) != CYCLE_ERROR);
    }
    sim_check(&results, ok, "the Gaussian floors and the inverse floors encode, arrange and load");

    // the pair's norm doubles a floor. Its registers widen a bit every second floor: floor k is 24 + ceil(k / 2)
    int widths = ok;
    for (unsigned int level = 1u; (widths != 0) && (level <= GAUSSIAN_TEST_FLOORS); level += 1u)
    {
        const unsigned int need = GAUSSIAN_TEST_FIELD_BITS + ((level + 1u) / 2u);
        widths = (key.term[2u * level].bits == need) && (key.term[(2u * level) + 1u].bits == need);
    }
    sim_check(&results, widths,
              "the encoding widens the pair a bit every second floor: floor k is 24 + ceil(k / 2) bits");

    const unsigned int out_limbs = layout.out_limbs;
    unsigned int *const atoms =
        (unsigned int *)platform_cell_cleared((embed_word)GAUSSIAN_TEST_LANES * 2u, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    long long *const real = (long long *)platform_cell_taken((embed_word)GAUSSIAN_TEST_LANES * EMBED_SIZEOF(long long),
                                                             platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    long long *const imaginary =
        (long long *)platform_cell_taken((embed_word)GAUSSIAN_TEST_LANES * EMBED_SIZEOF(long long),
                                         platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const host_out = (unsigned int *)platform_cell_cleared(
        (embed_word)GAUSSIAN_TEST_LANES * out_limbs + 1u, EMBED_SIZEOF(unsigned int), platform_place_g_program_owner,
        PLATFORM_TIER_TEMPORARY);
    unsigned int *const device_out = (unsigned int *)platform_cell_cleared(
        (embed_word)GAUSSIAN_TEST_LANES * out_limbs + 1u, EMBED_SIZEOF(unsigned int), platform_place_g_program_owner,
        PLATFORM_TIER_TEMPORARY);
    ok = ok && (atoms != EMBED_NULL) && (real != EMBED_NULL) && (imaginary != EMBED_NULL) && (host_out != EMBED_NULL) &&
         (device_out != EMBED_NULL);
    for (unsigned int lane = 0u; (ok != 0) && (lane < GAUSSIAN_TEST_LANES); lane += 1u)
    {
        // every pair of edges meets once, and the rest are drawn
        real[lane] = gaussian_value(lane % 8u);
        imaginary[lane] = gaussian_value((lane / 8u) % 8u);
        atoms[2u * lane] = gaussian_word(real[lane]);
        atoms[(2u * lane) + 1u] = gaussian_word(imaginary[lane]);
    }

    unsigned int *device_atoms = EMBED_NULL;
    unsigned int *device_record = EMBED_NULL;
    ok = ok &&
         (platform_device_room_taken((embed_word)GAUSSIAN_TEST_LANES * 2u * EMBED_SIZEOF(unsigned int),
                                     platform_place_g_program_owner, 1, (void **)&device_atoms)) &&
         (platform_device_room_taken((embed_word)GAUSSIAN_TEST_LANES * out_limbs * EMBED_SIZEOF(unsigned int),
                                     platform_place_g_program_owner, 1, (void **)&device_record)) &&
         (platform_device_crossed_into(device_atoms, atoms,
                                       (embed_word)GAUSSIAN_TEST_LANES * 2u * EMBED_SIZEOF(unsigned int)));
    if (ok != 0)
    {
        const CycleRecordRunRequest run = {record,
                                           {device_atoms, EMBED_NULL, EMBED_NULL},
                                           {GAUSSIAN_TEST_LANES, 0ULL, 0ULL},
                                           EMBED_NULL,
                                           GAUSSIAN_TEST_LANES,
                                           device_record,
                                           &error};
        ok = (cycle_record_run(&run) == (long)GAUSSIAN_TEST_LANES) &&
             (platform_device_crossed_out(device_out, device_record,
                                          (embed_word)GAUSSIAN_TEST_LANES * out_limbs * EMBED_SIZEOF(unsigned int)));
    }
    const CycleRecordHostRequest host = {&layout,
                                         {atoms, EMBED_NULL, EMBED_NULL},
                                         {GAUSSIAN_TEST_LANES, 0ULL, 0ULL},
                                         EMBED_NULL,
                                         GAUSSIAN_TEST_LANES,
                                         host_out,
                                         &error};
    const int host_ran = (ok != 0) && (cycle_record_run_host(&host) == (long)GAUSSIAN_TEST_LANES);
    sim_check(&results,
              host_ran &&
                  (EMBED_CALL(memor.cmp, MemoriaCfg, .src = host_out, .other = device_out,
                              .bytes = (embed_word)GAUSSIAN_TEST_LANES * out_limbs * EMBED_SIZEOF(unsigned int)) == 0),
              "the device's records equal the host's word for word");

    int product = host_ran;
    int sixteen = host_ran;
    int half_turn = host_ran;
    int parity = host_ran;
    int in_range = host_ran;
    int reached = 0;
    const long long range = 1LL << (GAUSSIAN_TEST_FIELD_BITS + 3u);
    // whether some lane's value at each floor needs every bit of the floor's width: a magnitude of 2^(bits - 1) or more
    int filled[GAUSSIAN_TEST_FLOORS + 1u] = {0};
    for (unsigned int lane = 0u; (host_ran != 0) && (lane < GAUSSIAN_TEST_LANES); lane += 1u)
    {
        const unsigned int *const lane_record = &device_out[(embed_word)lane * out_limbs];
        for (unsigned int level = 1u; level <= GAUSSIAN_TEST_FLOORS; level += 1u)
        {
            const DeviceRecordStep *const real_step = &layout.step_table[2u * level];
            const DeviceRecordStep *const imaginary_step = &layout.step_table[(2u * level) + 1u];
            const long long real_at = gaussian_take(lane_record, real_step->out_offset, real_step->out_bits);
            const long long imaginary_at =
                gaussian_take(lane_record, imaginary_step->out_offset, imaginary_step->out_bits);
            // z (1 + i)^k = (a x - b y) + (a y + b x) i, with (1 + i)^k = x + y i
            const long long power_real = s_gaussian_power_real[level];
            const long long power_imaginary = s_gaussian_power_imaginary[level];
            product = product && (real_at == ((real[lane] * power_real) - (imaginary[lane] * power_imaginary))) &&
                      (imaginary_at == ((real[lane] * power_imaginary) + (imaginary[lane] * power_real)));
            // the image of a determinant-2 floor is the pairs of equal parity: one bit dropped a floor
            parity = parity && (((real_at - imaginary_at) % 2LL) == 0LL);
            const long long top = 1LL << (key.term[2u * level].bits - 1u);
            filled[level] = filled[level] || (real_at >= top) || (real_at <= -top) || (imaginary_at >= top) ||
                            (imaginary_at <= -top);
            if (level == 4u)
            {
                half_turn = half_turn && (real_at == (-4LL * real[lane])) && (imaginary_at == (-4LL * imaginary[lane]));
            }
            if (level == GAUSSIAN_TEST_FLOORS)
            {
                sixteen = sixteen && (real_at == (16LL * real[lane])) && (imaginary_at == (16LL * imaginary[lane])) &&
                          ((real_at % 16LL) == 0LL) && ((imaginary_at % 16LL) == 0LL);
                in_range = in_range && (real_at >= -range) && (real_at < range) && (imaginary_at >= -range) &&
                           (imaginary_at < range);
                reached = reached || (real_at == -range) || (imaginary_at == -range);
            }
        }
    }
    sim_check(&results, product, "every floor k is z (1 + i)^k on every lane, against the powers' polar form");
    sim_check(&results, half_turn, "four floors are -4 z on every lane: the turn has gone half way round");
    sim_check(&results, sixteen, "eight floors are 16 z on every lane: the turn closes and one hex digit is moved");
    sim_check(&results, parity,
              "every floor's two registers share their parity on every lane: one bit dropped a floor");
    sim_check(&results, in_range && (reached != 0),
              "floor 8's values lie in [-2^27, 2^27), 28 bits signed, and the max negative field reaches -2^27");
    int every_filled = host_ran;
    for (unsigned int level = 1u; level <= GAUSSIAN_TEST_FLOORS; level += 1u)
    {
        every_filled = every_filled && (filled[level] != 0);
    }
    sim_check(&results, every_filled, "some lane needs every bit of every floor's width: the norm's bound is tight");

    mmgr_line_put(&results.line, "  the encoding's widths, floors 1 to 8:");
    for (unsigned int level = 1u; (ok != 0) && (level <= GAUSSIAN_TEST_FLOORS); level += 1u)
    {
        mmgr_line_ch(&results.line, ' ');
        mmgr_line_decimal(&results.line, (unsigned long long)key.term[2u * level].bits, 1u);
    }
    mmgr_line_put(&results.line, " bits, half a bit a floor, as the values grow\n");

    // eight inverse floors take floor 8's 16 z back through z (1 + i)^(8 - k) to z, on every lane
    const unsigned int inverse_limbs = (ok != 0) ? inverse[GAUSSIAN_TEST_FLOORS].layout.out_limbs : 0u;
    unsigned int *const eight =
        (unsigned int *)platform_cell_cleared((embed_word)GAUSSIAN_TEST_LANES * 2u, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const inverse_host = (unsigned int *)platform_cell_cleared(
        (embed_word)GAUSSIAN_TEST_LANES * inverse_limbs + 1u, EMBED_SIZEOF(unsigned int),
        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const inverse_device = (unsigned int *)platform_cell_cleared(
        (embed_word)GAUSSIAN_TEST_LANES * inverse_limbs + 1u, EMBED_SIZEOF(unsigned int),
        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int returned =
        (host_ran != 0) && (eight != EMBED_NULL) && (inverse_host != EMBED_NULL) && (inverse_device != EMBED_NULL);
    const DeviceRecordStep *const eighth_real = &layout.step_table[2u * GAUSSIAN_TEST_FLOORS];
    const DeviceRecordStep *const eighth_imaginary = &layout.step_table[(2u * GAUSSIAN_TEST_FLOORS) + 1u];
    for (unsigned int lane = 0u; (returned != 0) && (lane < GAUSSIAN_TEST_LANES); lane += 1u)
    {
        const unsigned int *const lane_record = &device_out[(embed_word)lane * out_limbs];
        // floor 8's values lie in [-2^27, 2^27). Their low 32 bits of two's complement represent the whole value
        eight[2u * lane] = (unsigned int)(unsigned long long)gaussian_take(lane_record, eighth_real->out_offset,
                                                                           eighth_real->out_bits);
        eight[(2u * lane) + 1u] = (unsigned int)(unsigned long long)gaussian_take(
            lane_record, eighth_imaginary->out_offset, eighth_imaginary->out_bits);
    }
    returned = returned && (gaussian_inverse_run(&inverse[GAUSSIAN_TEST_FLOORS], eight, GAUSSIAN_TEST_LANES,
                                                 inverse_host, inverse_device, &error) == 1);
    for (unsigned int lane = 0u; (returned != 0) && (lane < GAUSSIAN_TEST_LANES); lane += 1u)
    {
        const unsigned int *const lane_record = &inverse_device[(embed_word)lane * inverse_limbs];
        for (unsigned int level = 1u; level <= GAUSSIAN_TEST_FLOORS; level += 1u)
        {
            const unsigned int at = 3u + (GAUSSIAN_TEST_INVERSE_STEPS_PER_FLOOR * (level - 1u));
            const DeviceRecordStep *const real_step = &inverse[GAUSSIAN_TEST_FLOORS].layout.step_table[at + 2u];
            const DeviceRecordStep *const imaginary_step = &inverse[GAUSSIAN_TEST_FLOORS].layout.step_table[at + 3u];
            const long long real_at = gaussian_take(lane_record, real_step->out_offset, real_step->out_bits);
            const long long imaginary_at =
                gaussian_take(lane_record, imaginary_step->out_offset, imaginary_step->out_bits);
            // k inverse floors from 16 z leave z (1 + i)^(8 - k)
            const long long power_real = s_gaussian_power_real[GAUSSIAN_TEST_FLOORS - level];
            const long long power_imaginary = s_gaussian_power_imaginary[GAUSSIAN_TEST_FLOORS - level];
            returned = returned && (real_at == ((real[lane] * power_real) - (imaginary[lane] * power_imaginary))) &&
                       (imaginary_at == ((real[lane] * power_imaginary) + (imaginary[lane] * power_real)));
        }
    }
    sim_check(&results, returned,
              "eight inverse floors take 16 z back through z (1 + i)^(8 - k) to z on every lane, the host's and the "
              "device's records alike");

    // The chosen pairs, each run alone through j inverse floors for j from 1 to 8: errored exactly where its valuation
    // is below j, and otherwise its every level is z / (1 + i)^k, taken on the CPU by the Gaussian division.
    long long pair_real[GAUSSIAN_TEST_PAIRS];
    long long pair_imaginary[GAUSSIAN_TEST_PAIRS];
    int valued = 1;
    for (unsigned int unit = 0u; unit < GAUSSIAN_TEST_UNITS; unit += 1u)
    {
        // w = a + b i with a - b odd. 1 + i does not divide it: two drawn 20-bit values, b moved to a's other parity
        const long long a = (long long)(gaussian_random() & 0xFFFFFu) - 0x80000LL;
        long long b = (long long)(gaussian_random() & 0xFFFFFu) - 0x80000LL;
        b += (((a - b) % 2LL) == 0LL) ? 1LL : 0LL;
        long long real_part = a;
        long long imaginary_part = b;
        for (unsigned int power = 0u; power < GAUSSIAN_TEST_POWERS; power += 1u)
        {
            const unsigned int index = (unit * GAUSSIAN_TEST_POWERS) + power;
            pair_real[index] = real_part;
            pair_imaginary[index] = imaginary_part;
            valued = valued && (gaussian_valuation(real_part, imaginary_part, GAUSSIAN_TEST_POWERS) == power);
            // z (1 + i) = (a - b) + (a + b) i: below 2^25 in magnitude at the ninth power, inside the 32-bit fields
            const long long next_real = real_part - imaginary_part;
            imaginary_part = real_part + imaginary_part;
            real_part = next_real;
        }
    }
    pair_real[GAUSSIAN_TEST_PAIRS - 1u] = 0LL;
    pair_imaginary[GAUSSIAN_TEST_PAIRS - 1u] = 0LL;
    sim_check(&results, valued, "the chosen pairs w (1 + i)^k have valuation k on the CPU, for k from 0 to 9");
    int agreed = returned;
    int errors = returned;
    int quotients = returned;
    unsigned long long ran_count = 0ULL;
    unsigned long long error_count = 0ULL;
    for (unsigned int floors = 1u; (agreed != 0) && (floors <= GAUSSIAN_TEST_FLOORS); floors += 1u)
    {
        for (unsigned int pair = 0u; (agreed != 0) && (pair < GAUSSIAN_TEST_PAIRS); pair += 1u)
        {
            // each value lies below 2^25 in magnitude. Its low 32 bits of two's complement represent it whole
            const unsigned int atoms_pair[2] = {(unsigned int)(unsigned long long)pair_real[pair],
                                                (unsigned int)(unsigned long long)pair_imaginary[pair]};
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
            const int ran =
                gaussian_inverse_run(&inverse[floors], atoms_pair, 1u, inverse_host, inverse_device, &error);
            agreed = ran >= 0;
            const int divides =
                gaussian_valuation(pair_real[pair], pair_imaginary[pair], GAUSSIAN_TEST_FLOORS) >= floors;
            errors = errors && ((ran == 1) == (divides != 0));
            ran_count += (ran == 1) ? 1ULL : 0ULL;
            error_count += (ran == 0) ? 1ULL : 0ULL;
            long long real_part = pair_real[pair];
            long long imaginary_part = pair_imaginary[pair];
            for (unsigned int level = 1u; (ran == 1) && (level <= floors); level += 1u)
            {
                // z / (1 + i) = z (1 - i) / 2, exact on the pairs of equal parity
                const long long next_real = (real_part + imaginary_part) / 2LL;
                imaginary_part = (imaginary_part - real_part) / 2LL;
                real_part = next_real;
                const unsigned int at = 3u + (GAUSSIAN_TEST_INVERSE_STEPS_PER_FLOOR * (level - 1u));
                const DeviceRecordStep *const real_step = &inverse[floors].layout.step_table[at + 2u];
                const DeviceRecordStep *const imaginary_step = &inverse[floors].layout.step_table[at + 3u];
                quotients = quotients &&
                            (gaussian_take(inverse_device, real_step->out_offset, real_step->out_bits) == real_part) &&
                            (gaussian_take(inverse_device, imaginary_step->out_offset, imaginary_step->out_bits) ==
                             imaginary_part);
            }
        }
    }
    sim_check(&results, agreed, "every run's host and device agree: both error on the lane, or both run to one record");
    sim_check(
        &results, errors,
        "j inverse floors error on a pair exactly where (1 + i)^j does not divide it: a pair of mixed parity is a "
        "lane the machine errors");
    sim_check(&results, quotients, "where they run, each level is z / (1 + i)^k, the Gaussian division on the CPU");
    mmgr_line_put(&results.line, "  the chosen pairs through 1 to 8 inverse floors: ");
    mmgr_line_decimal(&results.line, ran_count, 1u);
    mmgr_line_put(&results.line, " runs, ");
    mmgr_line_decimal(&results.line, error_count, 1u);
    mmgr_line_put(&results.line, " errored\n");
    platform_cell_released(eight, platform_place_g_program_owner);
    platform_cell_released(inverse_host, platform_place_g_program_owner);
    platform_cell_released(inverse_device, platform_place_g_program_owner);
    for (unsigned int floors = 1u; floors <= GAUSSIAN_TEST_FLOORS; floors += 1u)
    {
        gaussian_inverse_release(&inverse[floors]);
    }

    platform_device_given(device_atoms, platform_place_g_program_owner);
    platform_device_given(device_record, platform_place_g_program_owner);
    platform_cell_released(atoms, platform_place_g_program_owner);
    platform_cell_released(real, platform_place_g_program_owner);
    platform_cell_released(imaginary, platform_place_g_program_owner);
    platform_cell_released(host_out, platform_place_g_program_owner);
    platform_cell_released(device_out, platform_place_g_program_owner);
    if (record != EMBED_NULL)
    {
        cycle_record_release(record);
    }
    key_schedule_record_release(&layout);
    keymath_record_release(&key);
    return sim_close(&results, "record gaussian test");
}
