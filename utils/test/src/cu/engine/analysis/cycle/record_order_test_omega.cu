// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// record_order_test_omega.cu: permutations, the omega program and main
#include "platform/platform.h"
#include "memoria_operor/memoria_operor.h"
#include "record_order_test_internal.h"

// a permutation of the 2^16 states cut into cycles: the first half of a shuffled order on cycles no longer than the
// run, the second half on cycles longer than it
static void order_permutation(unsigned int *shuffled, unsigned int *forward, unsigned int *inverse)
{
    for (unsigned int state = 0u; state < ORDER_TEST_STATES; state += 1u)
    {
        shuffled[state] = state;
    }
    for (unsigned int state = ORDER_TEST_STATES - 1u; state > 0u; state -= 1u)
    {
        const unsigned int other = order_random() % (state + 1u);
        const unsigned int temporary = shuffled[state];
        shuffled[state] = shuffled[other];
        shuffled[other] = temporary;
    }
    unsigned int cursor = 0u;
    while (cursor < ORDER_TEST_STATES)
    {
        const unsigned int drawn = (cursor < (ORDER_TEST_STATES / 2u))
                                       ? (1u + (order_random() % ORDER_TEST_RUN))
                                       : (ORDER_TEST_RUN + 1u + (order_random() % (3u * ORDER_TEST_RUN)));
        const unsigned int length = (drawn < (ORDER_TEST_STATES - cursor)) ? drawn : (ORDER_TEST_STATES - cursor);
        for (unsigned int at = 0u; at < length; at += 1u)
        {
            forward[shuffled[cursor + at]] = shuffled[cursor + ((at + 1u) % length)];
        }
        cursor += length;
    }
    for (unsigned int state = 0u; state < ORDER_TEST_STATES; state += 1u)
    {
        inverse[forward[state]] = state;
    }
}

// a or b as record steps: a xor b and a and b share no set bit. Their xor is the or
static unsigned int order_or(OrderStack *stack, unsigned int left, unsigned int right)
{
    const unsigned int either = order_append(stack, ENGINE_RECORD_XOR, left, right);
    const unsigned int both = order_append(stack, ENGINE_RECORD_AND, left, right);
    return order_append(stack, ENGINE_RECORD_XOR, either, both);
}

// the window of one run: s_0 from the record, s_f = table 0 of s_(f-1), every bit's or and the halt flag (table 1)
// gathered over s_0 .. s_(RUN - 1), and s_RUN one floor past the window. The outputs: the or, the flag, s_RUN.
static void order_omega_program(OrderStack *stack, unsigned int *outputs)
{
    unsigned int state = order_append(stack, ENGINE_RECORD_FIELD, 0u, 0u);
    unsigned int gathered = state;
    unsigned int flag = order_append(stack, ENGINE_RECORD_TABLE, state, 1u);
    for (unsigned int floor = 1u; floor < ORDER_TEST_RUN; floor += 1u)
    {
        state = order_append(stack, ENGINE_RECORD_TABLE, state, 0u);
        gathered = order_or(stack, gathered, state);
        flag = order_or(stack, flag, order_append(stack, ENGINE_RECORD_TABLE, state, 1u));
    }
    state = order_append(stack, ENGINE_RECORD_TABLE, state, 0u);
    outputs[0] = gathered;
    outputs[1] = flag;
    outputs[2] = state;
}

// the CPU's walk of one window: the or, the flag and s_RUN, by the same table
static void order_window_cpu(const unsigned int *table, const unsigned int *halt, unsigned int start,
                             long long *gathered, long long *flag, long long *last)
{
    unsigned int state = start;
    unsigned int or_bits = 0u;
    unsigned int seen = 0u;
    for (unsigned int floor = 0u; floor < ORDER_TEST_RUN; floor += 1u)
    {
        or_bits |= state;
        seen |= halt[state];
        state = table[state];
    }
    *gathered = (long long)or_bits;
    *flag = (long long)seen;
    *last = (long long)state;
}

// the order omega on a finite window, forward by pi and backward by pi^-1, against each lane's whole cycle
static void order_omega(OrderResults *results)
{
    // every cell of this call goes back before it returns: the temporary tier
    unsigned int *const shuffled =
        (unsigned int *)platform_cell_taken((embed_word)ORDER_TEST_STATES * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const forward =
        (unsigned int *)platform_cell_taken((embed_word)ORDER_TEST_STATES * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const inverse =
        (unsigned int *)platform_cell_taken((embed_word)ORDER_TEST_STATES * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const halt = (unsigned int *)platform_cell_cleared(
        ORDER_TEST_STATES, EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const unsigned int count = 3u + ((ORDER_TEST_RUN - 1u) * ORDER_TEST_OMEGA_STEPS);
    OrderStack stack = {(EngineRecordStep *)platform_cell_cleared(count, EMBED_SIZEOF(EngineRecordStep),
                                                                  platform_place_g_program_owner,
                                                                  PLATFORM_TIER_TEMPORARY),
                        0u};
    if ((shuffled == EMBED_NULL) || (forward == EMBED_NULL) || (inverse == EMBED_NULL) || (halt == EMBED_NULL) ||
        (stack.steps == EMBED_NULL))
    {
        order_check(results, 0, "the omega run is allocated");
        platform_cell_released(shuffled, platform_place_g_program_owner);
        platform_cell_released(forward, platform_place_g_program_owner);
        platform_cell_released(inverse, platform_place_g_program_owner);
        platform_cell_released(halt, platform_place_g_program_owner);
        platform_cell_released(stack.steps, platform_place_g_program_owner);
        return;
    }
    order_permutation(shuffled, forward, inverse);
    for (unsigned int at = 0u; at < ORDER_TEST_HALTS; at += 1u)
    {
        halt[order_random() % ORDER_TEST_STATES] = 1u;
    }
    unsigned int covered = 0u;
    unsigned int undone = 0u;
    for (unsigned int state = 0u; state < ORDER_TEST_STATES; state += 1u)
    {
        covered += (inverse[state] < ORDER_TEST_STATES) ? 1u : 0u;
        undone += (inverse[forward[state]] == state) ? 1u : 0u;
        shuffled[state] = 0u;
    }
    for (unsigned int state = 0u; state < ORDER_TEST_STATES; state += 1u)
    {
        shuffled[forward[state]] += 1u;
    }
    unsigned int images = 0u;
    for (unsigned int state = 0u; state < ORDER_TEST_STATES; state += 1u)
    {
        images += (shuffled[state] == 1u) ? 1u : 0u;
    }
    order_check(results,
                (covered == ORDER_TEST_STATES) && (undone == ORDER_TEST_STATES) && (images == ORDER_TEST_STATES),
                "pi is a permutation of the 65,536 states and pi^-1 undoes it");
    unsigned int outputs[3];
    order_omega_program(&stack, outputs);
    const unsigned int field_bits[1] = {ORDER_TEST_STATE_BITS};
    const unsigned int field_offset[1] = {0u};
    EngineRecordTable forward_tables[2] = {{ORDER_TEST_STATE_BITS, ORDER_TEST_STATE_BITS, forward},
                                           {ORDER_TEST_STATE_BITS, 1u, halt}};
    EngineRecordTable backward_tables[2] = {{ORDER_TEST_STATE_BITS, ORDER_TEST_STATE_BITS, inverse},
                                            {ORDER_TEST_STATE_BITS, 1u, halt}};
    OrderLoaded upward;
    OrderLoaded downward;
    const int up_loads = order_load(&stack, field_bits, field_offset, 1u, 1u, outputs, 3u, forward_tables, 2u, &upward);
    const int down_loads =
        order_load(&stack, field_bits, field_offset, 1u, 1u, outputs, 3u, backward_tables, 2u, &downward);
    order_check(results, (up_loads != 0) && (down_loads != 0), "the window's program loads with pi and with pi^-1");
    if ((up_loads == 0) || (down_loads == 0))
    {
        if (up_loads != 0)
        {
            order_free(&upward);
        }
        if (down_loads != 0)
        {
            order_free(&downward);
        }
        platform_cell_released(shuffled, platform_place_g_program_owner);
        platform_cell_released(forward, platform_place_g_program_owner);
        platform_cell_released(inverse, platform_place_g_program_owner);
        platform_cell_released(halt, platform_place_g_program_owner);
        platform_cell_released(stack.steps, platform_place_g_program_owner);
        return;
    }
    const unsigned int lanes = ORDER_TEST_OMEGA_LANES;
    const unsigned int up_limbs = upward.layout.out_limbs;
    const unsigned int down_limbs = downward.layout.out_limbs;
    unsigned int *const atoms = (unsigned int *)platform_cell_taken(
        (embed_word)lanes * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const up_host =
        (unsigned int *)platform_cell_cleared((embed_word)lanes * up_limbs, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const up_device =
        (unsigned int *)platform_cell_cleared((embed_word)lanes * up_limbs, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const down_host =
        (unsigned int *)platform_cell_cleared((embed_word)lanes * down_limbs, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const down_device =
        (unsigned int *)platform_cell_cleared((embed_word)lanes * down_limbs, EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const int buffers = (atoms != EMBED_NULL) && (up_host != EMBED_NULL) && (up_device != EMBED_NULL) &&
                        (down_host != EMBED_NULL) && (down_device != EMBED_NULL);
    for (unsigned int lane = 0u; (buffers != 0) && (lane < lanes); lane += 1u)
    {
        atoms[lane] = order_random() % ORDER_TEST_STATES;
    }
    int up_host_ran = 0;
    int up_device_ran = 0;
    int down_host_ran = 0;
    int down_device_ran = 0;
    if (buffers != 0)
    {
        order_run(&upward, atoms, lanes, up_host, up_device, &up_host_ran, &up_device_ran);
        order_run(&downward, atoms, lanes, down_host, down_device, &down_host_ran, &down_device_ran);
    }
    const int ran = (up_host_ran != 0) && (up_device_ran != 0) && (down_host_ran != 0) && (down_device_ran != 0);
    unsigned int windows_ok = 0u;
    unsigned int cycles_closed = 0u;
    unsigned int decided = 0u;
    unsigned int decided_ok = 0u;
    unsigned int mirrored = 0u;
    unsigned int decided_halting = 0u;
    unsigned int open = 0u;
    unsigned int open_seen = 0u;
    unsigned int open_later = 0u;
    unsigned int seen_true = 0u;
    for (unsigned int lane = 0u; (ran != 0) && (lane < lanes); lane += 1u)
    {
        const unsigned int start = atoms[lane];
        long long gathered = 0LL;
        long long flag = 0LL;
        long long last = 0LL;
        long long back_gathered = 0LL;
        long long back_flag = 0LL;
        long long back_last = 0LL;
        order_window_cpu(forward, halt, start, &gathered, &flag, &last);
        order_window_cpu(inverse, halt, start, &back_gathered, &back_flag, &back_last);
        const unsigned int *const up = &up_device[(embed_word)lane * up_limbs];
        const unsigned int *const down = &down_device[(embed_word)lane * down_limbs];
        const long long up_gathered = order_output(&upward, up, outputs[0]);
        const long long up_flag = order_output(&upward, up, outputs[1]);
        const long long up_last = order_output(&upward, up, outputs[2]);
        const long long down_gathered = order_output(&downward, down, outputs[0]);
        const long long down_flag = order_output(&downward, down, outputs[1]);
        const long long down_last = order_output(&downward, down, outputs[2]);
        windows_ok += ((up_gathered == gathered) && (up_flag == flag) && (up_last == last) &&
                       (down_gathered == back_gathered) && (down_flag == back_flag) && (down_last == back_last))
                          ? 1u
                          : 0u;
        // the whole cycle: its length, every bit's or over it, and whether it meets the halt set
        unsigned int length = 1u;
        unsigned int cycle_or = start;
        unsigned int meets = halt[start];
        unsigned int state = forward[start];
        while ((state != start) && (length <= ORDER_TEST_STATES))
        {
            cycle_or |= state;
            meets |= halt[state];
            state = forward[state];
            length += 1u;
        }
        cycles_closed += (state == start) ? 1u : 0u;
        if (length <= ORDER_TEST_RUN)
        {
            decided += 1u;
            decided_halting += meets;
            decided_ok += ((up_gathered == (long long)cycle_or) && (up_flag == (long long)meets)) ? 1u : 0u;
            mirrored += ((down_gathered == up_gathered) && (down_flag == up_flag)) ? 1u : 0u;
        }
        else
        {
            open += 1u;
            open_seen += (up_flag != 0LL) ? 1u : 0u;
            open_later += ((up_flag == 0LL) && (meets != 0u)) ? 1u : 0u;
            seen_true += ((up_flag == 0LL) || (meets != 0u)) ? 1u : 0u;
        }
    }
    mmgr_line_put(&results->line, "  omega: pi of 2^16 states, a run of ");
    mmgr_line_decimal(&results->line, ORDER_TEST_RUN, 1u);
    mmgr_line_put(&results->line, " floors, ");
    mmgr_line_decimal(&results->line, stack.count, 1u);
    mmgr_line_put(&results->line, " steps, files ");
    mmgr_line_decimal(&results->line, upward.layout.file_limbs, 1u);
    mmgr_line_put(&results->line, " and ");
    mmgr_line_decimal(&results->line, downward.layout.file_limbs, 1u);
    mmgr_line_put(&results->line, " limbs, ");
    mmgr_line_decimal(&results->line, lanes, 1u);
    mmgr_line_put(&results->line, " lanes\n    every window equals the CPU's walk on ");
    mmgr_line_decimal(&results->line, windows_ok, 1u);
    mmgr_line_put(&results->line, "; every orbit returns to its start on ");
    mmgr_line_decimal(&results->line, cycles_closed, 1u);
    mmgr_line_put(&results->line, "\n    decided (the cycle fits the run): ");
    mmgr_line_decimal(&results->line, decided, 1u);
    mmgr_line_put(&results->line, ", +omega is the cycle's or and meeting on ");
    mmgr_line_decimal(&results->line, decided_ok, 1u);
    mmgr_line_put(&results->line, ", -omega equals +omega on ");
    mmgr_line_decimal(&results->line, mirrored, 1u);
    mmgr_line_put(&results->line, "; halts ");
    mmgr_line_decimal(&results->line, decided_halting, 1u);
    mmgr_line_put(&results->line, ", runs forever ");
    mmgr_line_decimal(&results->line, decided - decided_halting, 1u);
    mmgr_line_put(&results->line, "\n    open (the cycle is longer than the run): ");
    mmgr_line_decimal(&results->line, open, 1u);
    mmgr_line_put(&results->line, ", a halt seen on ");
    mmgr_line_decimal(&results->line, open_seen, 1u);
    mmgr_line_put(&results->line, ", clear and halting past the run on ");
    mmgr_line_decimal(&results->line, open_later, 1u);
    mmgr_line_put(&results->line, ", clear and never halting on ");
    mmgr_line_decimal(&results->line, open - open_seen - open_later, 1u);
    mmgr_line_ch(&results->line, '\n');
    order_check(results, ran, "the window runs on the host and the device, both ways");
    order_check(results,
                (ran != 0) &&
                    (EMBED_CALL(memor.cmp, MemoriaCfg, .src = up_host, .other = up_device,
                                .bytes = (embed_word)lanes * up_limbs * EMBED_SIZEOF(unsigned int)) == 0) &&
                    (EMBED_CALL(memor.cmp, MemoriaCfg, .src = down_host, .other = down_device,
                                .bytes = (embed_word)lanes * down_limbs * EMBED_SIZEOF(unsigned int)) == 0),
                "the window's device records equal the host's word for word, both ways");
    order_check(results, windows_ok == lanes, "every window's or, flag and last state equal the CPU's walk, both ways");
    order_check(results, cycles_closed == lanes, "every orbit returns to its own start: a bijection has no transient");
    order_check(results, decided_ok == decided,
                "where the cycle fits the run, +omega is the or over the cycle, and the "
                "flag is set exactly when the cycle meets the halt set");
    order_check(results, mirrored == decided, "where the cycle fits the run, -omega equals +omega");
    order_check(results, (decided_halting != 0u) && (decided_halting != decided),
                "the decided lanes contain both answers, halting and running forever");
    order_check(results, seen_true == open, "past the run, every set flag is a halt on the lane's own cycle");
    platform_cell_released(atoms, platform_place_g_program_owner);
    platform_cell_released(up_host, platform_place_g_program_owner);
    platform_cell_released(up_device, platform_place_g_program_owner);
    platform_cell_released(down_host, platform_place_g_program_owner);
    platform_cell_released(down_device, platform_place_g_program_owner);
    order_free(&upward);
    order_free(&downward);
    platform_cell_released(shuffled, platform_place_g_program_owner);
    platform_cell_released(forward, platform_place_g_program_owner);
    platform_cell_released(inverse, platform_place_g_program_owner);
    platform_cell_released(halt, platform_place_g_program_owner);
    platform_cell_released(stack.steps, platform_place_g_program_owner);
}

// the pool of the test. The check of the compiled run against the interpreter takes cells of up to 56 MiB on the
// temporary tier
extern "C" unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 30u;
}

int program_main(int count, char **arguments)
{
    OrderResults results;
    results.checks = 0ULL;
    results.failures = 0ULL;
    results.line.capacity = ORDER_TEST_LINE;
    // the program keeps its report to its end: the persistent tier
    results.line.out = (char *)platform_cell_taken((embed_word)ORDER_TEST_LINE, platform_place_g_program_owner,
                                                   PLATFORM_TIER_PERSISTENT);
    results.line.at = 0ULL;
    if (results.line.out == EMBED_NULL)
    {
        return 2;
    }
    // the count pass runs the cases on the host first, and the job declares the most that the device holds at once.
    // Its checks and its text go back with it
    OrderResults counting = results;
    order_counting_set(1);
    order_both_ways(&counting);
    order_omega(&counting);
    order_counting_set(0);
    char job_capacity[SIM_LINE_CAPACITY];
    SimResults job;
    sim_open(&job, job_capacity);
    const int admitted = sim_job_submit(&job, "record_order_test", count, arguments, order_counted());
    if (admitted != 0)
    {
        order_both_ways(&results);
        order_omega(&results);
    }
    sim_job_release(&job);
    sim_flush(&job);
    order_check(&results, (admitted != 0) && (job.failures == 0ULL),
                "tessera: the device's daemon admits the test's job and it releases");
    mmgr_line_put(&results.line, "  record order test: ");
    mmgr_line_decimal(&results.line, results.checks, 1u);
    mmgr_line_put(&results.line, " checks, ");
    mmgr_line_decimal(&results.line, results.failures, 1u);
    mmgr_line_put(&results.line, " failed\n");
    (void)(mmgr_line_ok(&results.line) &&
           (platform_line_out_put(results.line.out, mmgr_line_finish(&results.line)) == results.line.at));
    platform_cell_released(results.line.out, platform_place_g_program_owner);
    return (results.failures == 0ULL) ? 0 : 1;
}
