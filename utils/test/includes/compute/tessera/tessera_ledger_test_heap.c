// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tessera_ledger_test_heap.c: requests, headroom, heap order and budget
#include "../../../../../includes/platform/platform.h"
#include "memoria_operor/memoria_operor.h"
#include "tessera_ledger_test_internal.h"

// The arrays of the ledgers of these tests, each at its bound. Each test closes its ledger before the next opens
static TesseraLedgerRoom s_room;

static unsigned long long test_state = 0x9E3779B97F4A7C15ULL;

static unsigned long long test_random(void)
{
    test_state ^= test_state << 13u;
    test_state ^= test_state >> 7u;
    test_state ^= test_state << 17u;
    return test_state;
}

unsigned long long test_below(unsigned long long bound)
{
    return test_random() % bound;
}

void test_check(TestResults *results, int passed)
{
    results->cases += 1ULL;
    results->failed += passed ? 0ULL : 1ULL;
}

void test_report(const TestResults *results)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  ");
    mmgr_line_put_columns(output_line, results->name, 30u);
    mmgr_line_put(output_line, " ");
    mmgr_line_decimal_columns(output_line, results->cases, 9u);
    mmgr_line_put(output_line, " cases, ");
    mmgr_line_decimal(output_line, results->failed, 1u);
    mmgr_line_put(output_line, " failed");
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

EngineSignum test_signum(unsigned long long seed)
{
    EngineSignum signum;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &signum, .bytes = EMBED_SIZEOF(signum), .val = 0);
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        // each byte is one eighth of the seed, which fits in an unsigned char
        signum.bytes[at] = (unsigned char)(seed >> (8u * at));
    }
    return signum;
}

TesseraJobRequest test_request(unsigned long long seed, unsigned long long declared)
{
    TesseraJobRequest request;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &request, .bytes = EMBED_SIZEOF(request), .val = 0);
    request.signum = test_signum(seed);
    request.declared = declared;
    request.grace_microseconds = 1000ULL;
    request.sweep_microseconds = 100ULL;
    return request;
}

static long long test_headroom_direct(const TesseraLedger *ledger)
{
    long long used = 0LL;
    long long blocked = 0LL;
    for (unsigned long long at = 0ULL; at < ledger->job_count; at += 1ULL)
    {
        const TesseraJob *const job = &ledger->jobs[at];
        if (job->state == TESSERA_JOB_RUNNING)
        {
            // the test's bytes stay far below two to the sixty-third
            used += (long long)job->used;
            // the test's bytes stay far below two to the sixty-third
            blocked += (long long)((job->reservation > job->used) ? job->reservation : job->used);
        }
    }
    // the test's bytes stay far below two to the sixty-third
    const long long outside = (long long)ledger->in_use[0] - used;
    // the test's bytes stay far below two to the sixty-third
    return (long long)ledger->capacity[0] - outside - blocked;
}

void test_headroom(TestResults *results)
{
    for (unsigned int round = 0u; round < 2000u; round += 1u)
    {
        TesseraLedger ledger;
        tessera_ledger_open(&ledger, &s_room);
        const unsigned long long capacity = 1000000ULL + test_below(1000000ULL);
        tessera_ledger_device(&ledger, 0u, capacity, 0ULL);
        const unsigned int jobs = 1u + (unsigned int)test_below(8u);
        TesseraEvent events[TEST_EVENTS];
        for (unsigned int job = 0u; job < jobs; job += 1u)
        {
            unsigned long long identity = 0ULL;
            TesseraEvent event;
            const TesseraJobRequest request = test_request(round * 64ULL + job, 1ULL + test_below(capacity / jobs));
            tessera_ledger_submit(&ledger, &request, 0ULL, &identity, &event);
        }
        tessera_ledger_admit(&ledger, 0ULL, events, TEST_EVENTS);
        unsigned long long used_total = 0ULL;
        for (unsigned long long at = 0ULL; at < ledger.job_count; at += 1ULL)
        {
            if (ledger.jobs[at].state == TESSERA_JOB_RUNNING)
            {
                TesseraEvent event;
                const unsigned long long used = test_below(2ULL * ledger.jobs[at].reservation + 1ULL);
                tessera_ledger_measure(&ledger, ledger.jobs[at].identity, used, &event);
                used_total += used;
            }
        }
        tessera_ledger_device(&ledger, 0u, capacity, used_total + test_below(capacity / 4ULL));
        test_check(results, tessera_ledger_headroom(&ledger, 0u) == test_headroom_direct(&ledger));
        tessera_ledger_close(&ledger);
    }
}

void test_heap_order(TestResults *results)
{
    for (unsigned int round = 0u; round < 200u; round += 1u)
    {
        TesseraLedger ledger;
        tessera_ledger_open(&ledger, &s_room);
        tessera_ledger_device(&ledger, 0u, 1ULL << 40u, 0ULL);
        const unsigned int jobs = 1u + (unsigned int)test_below(300u);
        for (unsigned int job = 0u; job < jobs; job += 1u)
        {
            unsigned long long identity = 0ULL;
            TesseraEvent event;
            TesseraJobRequest request = test_request(job, 1ULL);
            request.sweep_microseconds = 1ULL + test_below(100000ULL);
            tessera_ledger_submit(&ledger, &request, 0ULL, &identity, &event);
        }
        TesseraEvent events[TEST_EVENTS];
        while (tessera_ledger_admit(&ledger, 0ULL, events, TEST_EVENTS) != 0ULL)
        {
        }
        unsigned long long last = 0ULL;
        unsigned long long fired = 0ULL;
        int ordered = 1;
        TesseraDeadline root;
        while ((fired < 3000ULL) && tessera_ledger_next(&ledger, &root))
        {
            TesseraEvent event;
            if (tessera_ledger_fire(&ledger, root.when, &event))
            {
                ordered = ordered && (root.when >= last) && (event.type == TESSERA_EVENT_SWEEP);
                last = root.when;
                fired += 1ULL;
            }
        }
        test_check(results, ordered && (fired == 3000ULL));
        tessera_ledger_close(&ledger);
    }
}

void test_budget(TestResults *results)
{
    TesseraLedger ledger;
    tessera_ledger_open(&ledger, &s_room);
    tessera_ledger_device(&ledger, 0u, 1000ULL, 0ULL);
    unsigned long long first = 0ULL;
    TesseraEvent event;
    TesseraEvent events[TEST_EVENTS];
    const TesseraJobRequest request = test_request(7ULL, 400ULL);
    test_check(results,
               tessera_ledger_submit(&ledger, &request, 0ULL, &first, &event) && (event.type == TESSERA_EVENT_NONE));
    test_check(results, (tessera_ledger_admit(&ledger, 0ULL, events, TEST_EVENTS) == 1ULL) &&
                            (events[0].type == TESSERA_EVENT_ADMITTED));
    test_check(results, tessera_ledger_measure(&ledger, first, 250ULL, &event) && (event.type == TESSERA_EVENT_NONE));
    test_check(results, tessera_ledger_measure(&ledger, first, 450ULL, &event) && (event.type == TESSERA_EVENT_GREW) &&
                            (tessera_ledger_job(&ledger, first)->reservation == 450ULL) && (event.measured == 450ULL));
    test_check(results, tessera_ledger_measure(&ledger, first, 300ULL, &event) &&
                            (tessera_ledger_job(&ledger, first)->reservation == 450ULL));
    test_check(results, tessera_ledger_release(&ledger, first, 90ULL, 1));
    const TesseraHistory *const previous = tessera_ledger_history(&ledger, &request.owner, &request.signum);
    test_check(results, (previous != EMBED_NULL) && (previous->peak == 450ULL) && (previous->duration == 90ULL));

    unsigned long long second = 0ULL;
    const TesseraJobRequest greedy = test_request(7ULL, 600ULL);
    test_check(results, tessera_ledger_submit(&ledger, &greedy, 100ULL, &second, &event) &&
                            (event.type == TESSERA_EVENT_OVER_BUDGET) && (event.measured == 450ULL) &&
                            (tessera_ledger_job(&ledger, second)->state == TESSERA_JOB_OVER_BUDGET));
    test_check(results, tessera_ledger_admit(&ledger, 100ULL, events, TEST_EVENTS) == 0ULL);
    test_check(results, !tessera_ledger_fire(&ledger, 100ULL + 999ULL, &event));
    test_check(results, tessera_ledger_fire(&ledger, 100ULL + 1000ULL, &event) && (event.type == TESSERA_EVENT_LOST) &&
                            (event.identity == second) && (tessera_ledger_job(&ledger, second) == EMBED_NULL));

    unsigned long long third = 0ULL;
    test_check(results, tessera_ledger_submit(&ledger, &greedy, 2000ULL, &third, &event) &&
                            (event.type == TESSERA_EVENT_OVER_BUDGET));
    test_check(results, tessera_ledger_override(&ledger, third, 2500ULL) &&
                            (tessera_ledger_job(&ledger, third)->state == TESSERA_JOB_WAITING));
    test_check(results,
               (tessera_ledger_admit(&ledger, 2500ULL, events, TEST_EVENTS) == 1ULL) && (events[0].bytes == 600ULL));
    int lost_after_override = 0;
    while (tessera_ledger_fire(&ledger, 3000ULL, &event))
    {
        lost_after_override = lost_after_override || (event.type == TESSERA_EVENT_LOST);
    }
    test_check(results, lost_after_override == 0);
    test_check(results, tessera_ledger_release(&ledger, third, 3100ULL, 0) &&
                            (tessera_ledger_history(&ledger, &greedy.owner, &greedy.signum)->peak == 450ULL));

    unsigned long long late = 0ULL;
    test_check(results, tessera_ledger_submit(&ledger, &greedy, 4000ULL, &late, &event) &&
                            !tessera_ledger_override(&ledger, late, 5001ULL));
    // a job that declares nothing on top: its process already holds all that it needs, and that is its whole need
    TesseraJobRequest held = test_request(9ULL, 0ULL);
    held.located = 300ULL;
    unsigned long long holder = 0ULL;
    test_check(results, tessera_ledger_submit(&ledger, &held, 6000ULL, &holder, &event) &&
                            (event.type == TESSERA_EVENT_NONE) &&
                            (tessera_ledger_wants(&ledger, tessera_ledger_job(&ledger, holder)) == 300ULL));
    tessera_ledger_close(&ledger);

    // A job that declares 0 asks the ledger for nothing, and it is never over budget. Its process holds more than the
    // recorded peak of its signum, and the job waits for its sweep as any job in budget does
    TesseraLedger holding;
    tessera_ledger_open(&holding, &s_room);
    tessera_ledger_device(&holding, 0u, 1000ULL, 0ULL);
    const TesseraHistory held_before = {.signum = held.signum, .owner = held.owner, .peak = 250ULL, .duration = 90ULL};
    test_check(results, tessera_ledger_remember(&holding, &held_before));
    unsigned long long grown = 0ULL;
    test_check(results, tessera_ledger_submit(&holding, &held, 6500ULL, &grown, &event) &&
                            (event.type == TESSERA_EVENT_NONE) &&
                            (tessera_ledger_job(&holding, grown)->state == TESSERA_JOB_WAITING));
    test_check(results, (tessera_ledger_admit(&holding, 6500ULL, events, TEST_EVENTS) == 1ULL) &&
                            (events[0].type == TESSERA_EVENT_ADMITTED));
    tessera_ledger_close(&holding);

    // A job that declares less than its recorded peak gets the peak as its reservation. With room for its declaration
    // but not for its peak, it waits. Once the peak fits, the ledger admits it and reserves the peak
    TesseraLedger saved;
    tessera_ledger_open(&saved, &s_room);
    tessera_ledger_device(&saved, 0u, 1000ULL, 700ULL);
    const TesseraHistory remembered = {
        .signum = request.signum, .owner = request.owner, .peak = 450ULL, .duration = 90ULL};
    test_check(results, tessera_ledger_remember(&saved, &remembered));
    unsigned long long modest = 0ULL;
    const TesseraJobRequest under = test_request(7ULL, 100ULL);
    test_check(results, tessera_ledger_submit(&saved, &under, 7000ULL, &modest, &event) &&
                            (event.type == TESSERA_EVENT_NONE) &&
                            (tessera_ledger_wants(&saved, tessera_ledger_job(&saved, modest)) == 450ULL));
    test_check(results, tessera_ledger_admit(&saved, 7000ULL, events, TEST_EVENTS) == 0ULL);
    tessera_ledger_device(&saved, 0u, 1000ULL, 500ULL);
    test_check(results, (tessera_ledger_admit(&saved, 7100ULL, events, TEST_EVENTS) == 1ULL) &&
                            (events[0].bytes == 450ULL) && (tessera_ledger_job(&saved, modest)->reservation == 450ULL));
    tessera_ledger_close(&saved);
}
