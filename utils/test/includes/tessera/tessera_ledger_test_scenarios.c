// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tessera_ledger_test_scenarios.c: located, idle, head, shadow, scenarios, backfill and main
#include "../../../../includes/platform/platform.h"
#include "memoria_operor/memoria_operor.h"
#include "tessera_ledger_test_internal.h"

// A process that holds bytes as it requests gets them in its reservation beside its declaration. The ledger admits it
// on what it does not find yet, since the device's measured use already counts what it holds. The rule of the budget
// weighs its whole need against the recorded peak: what its process holds and its declaration. The reservation weighs
// the same sum
static void test_located(TestResults *results)
{
    TesseraLedger ledger;
    tessera_ledger_open(&ledger);
    tessera_ledger_device(&ledger, 0u, 1000ULL, 300ULL);
    TesseraEvent event;
    TesseraEvent events[TEST_EVENTS];
    TesseraJobRequest request = test_request(11ULL, 650ULL);
    request.located = 200ULL;
    unsigned long long first = 0ULL;
    test_check(results, tessera_ledger_submit(&ledger, &request, 0ULL, &first, &event) &&
                            (event.type == TESSERA_EVENT_NONE) &&
                            (tessera_ledger_wants(&ledger, tessera_ledger_job(&ledger, first)) == 850ULL));
    // its whole 850 passes the 700 free, but the 650 it has yet to find fits
    test_check(results, (tessera_ledger_admit(&ledger, 0ULL, events, TEST_EVENTS) == 1ULL) &&
                            (events[0].bytes == 850ULL) && (tessera_ledger_job(&ledger, first)->used == 200ULL));
    test_check(results, tessera_ledger_headroom(&ledger, 0u) == 50LL);
    unsigned long long second = 0ULL;
    const TesseraJobRequest after = test_request(12ULL, 100ULL);
    test_check(results, tessera_ledger_submit(&ledger, &after, 0ULL, &second, &event) &&
                            (tessera_ledger_admit(&ledger, 0ULL, events, TEST_EVENTS) == 0ULL));
    test_check(results, tessera_ledger_measure(&ledger, first, 900ULL, &event) && (event.type == TESSERA_EVENT_GREW) &&
                            (tessera_ledger_job(&ledger, first)->reservation == 900ULL));
    test_check(results, tessera_ledger_release(&ledger, first, 50ULL, 1) &&
                            (tessera_ledger_history(&ledger, &request.owner, &request.signum)->peak == 900ULL));
    // a job located on 200 that declares 650, a whole 850 under the recorded 900, is in budget. The recorded peak is
    // its reservation
    request.located = 200ULL;
    unsigned long long third = 0ULL;
    test_check(results, tessera_ledger_submit(&ledger, &request, 60ULL, &third, &event) &&
                            (event.type == TESSERA_EVENT_NONE) &&
                            (tessera_ledger_wants(&ledger, tessera_ledger_job(&ledger, third)) == 900ULL));
    // a job located on 300 that declares 650, a whole 950 over the recorded 900, is over budget
    TesseraJobRequest located_over = test_request(11ULL, 650ULL);
    located_over.located = 300ULL;
    unsigned long long fourth = 0ULL;
    test_check(results, tessera_ledger_submit(&ledger, &located_over, 70ULL, &fourth, &event) &&
                            (event.type == TESSERA_EVENT_OVER_BUDGET));
    // a job that declares 950 over the recorded 900 is over budget on no located bytes
    const TesseraJobRequest greedy = test_request(11ULL, 950ULL);
    unsigned long long fifth = 0ULL;
    test_check(results, tessera_ledger_submit(&ledger, &greedy, 80ULL, &fifth, &event) &&
                            (event.type == TESSERA_EVENT_OVER_BUDGET));
    tessera_ledger_close(&ledger);
}

// A job that declares the device whole measures a little past it, as a host job that declares its processors does. Its
// recorded peak then passes the capacity. The next job of its signum still starts on the empty device: the ledger
// counts the peak up to the capacity alone
static void test_overshoot(TestResults *results)
{
    TesseraLedger ledger;
    tessera_ledger_open(&ledger);
    tessera_ledger_device(&ledger, 0u, 2000ULL, 0ULL);
    TesseraEvent event;
    TesseraEvent events[TEST_EVENTS];
    const TesseraJobRequest request = test_request(21ULL, 2000ULL);
    unsigned long long first = 0ULL;
    test_check(results, tessera_ledger_submit(&ledger, &request, 0ULL, &first, &event) &&
                            (tessera_ledger_admit(&ledger, 0ULL, events, TEST_EVENTS) == 1ULL));
    test_check(results, tessera_ledger_measure(&ledger, first, 2058ULL, &event) &&
                            tessera_ledger_release(&ledger, first, 10ULL, 1) &&
                            (tessera_ledger_history(&ledger, &request.owner, &request.signum)->peak == 2058ULL));
    unsigned long long second = 0ULL;
    test_check(results, tessera_ledger_submit(&ledger, &request, 20ULL, &second, &event) &&
                            (event.type == TESSERA_EVENT_NONE) &&
                            (tessera_ledger_wants(&ledger, tessera_ledger_job(&ledger, second)) == 2000ULL));
    test_check(results, (tessera_ledger_admit(&ledger, 20ULL, events, TEST_EVENTS) == 1ULL) &&
                            (events[0].bytes == 2000ULL));
    // a job that declares more than the device holds still wants its whole declaration
    const TesseraJobRequest past = test_request(22ULL, 3000ULL);
    unsigned long long third = 0ULL;
    test_check(results, tessera_ledger_submit(&ledger, &past, 30ULL, &third, &event) &&
                            (tessera_ledger_wants(&ledger, tessera_ledger_job(&ledger, third)) == 3000ULL));
    tessera_ledger_close(&ledger);
}

static int test_idle_fired(TesseraLedger *ledger, unsigned long long now)
{
    TesseraEvent event;
    int idle = 0;
    while (tessera_ledger_fire(ledger, now, &event))
    {
        idle = idle || (event.type == TESSERA_EVENT_IDLE);
    }
    return idle;
}

static void test_idle(TestResults *results)
{
    TesseraLedger ledger;
    tessera_ledger_open(&ledger);
    tessera_ledger_device(&ledger, 0u, 1000ULL, 0ULL);
    // the daemon's own idle time, which no job sets
    tessera_ledger_idle(&ledger, 0ULL, 5000ULL);
    unsigned long long identity = 0ULL;
    TesseraEvent event;
    TesseraEvent events[TEST_EVENTS];
    const TesseraJobRequest request = test_request(3ULL, 10ULL);
    tessera_ledger_submit(&ledger, &request, 0ULL, &identity, &event);
    tessera_ledger_admit(&ledger, 0ULL, events, TEST_EVENTS);
    tessera_ledger_release(&ledger, identity, 50ULL, 1);
    test_check(results, tessera_ledger_history(&ledger, &request.owner, &request.signum) == NULL);
    test_check(results, test_idle_fired(&ledger, 50ULL + 4999ULL) == 0);
    test_check(results, test_idle_fired(&ledger, 50ULL + 5000ULL) == 1);

    tessera_ledger_submit(&ledger, &request, 6000ULL, &identity, &event);
    tessera_ledger_admit(&ledger, 6000ULL, events, TEST_EVENTS);
    tessera_ledger_release(&ledger, identity, 6100ULL, 1);
    tessera_ledger_submit(&ledger, &request, 6200ULL, &identity, &event);
    test_check(results, test_idle_fired(&ledger, 6100ULL + 5000ULL) == 0);
    tessera_ledger_close(&ledger);
}

// The pass refuses a job that needs more than the whole part. The refusal gives the bytes that the job needs and the
// room that the part can give it. The job leaves the ledger, and the jobs behind it go on. A job that a process
// outside the ledger blocks waits. Its sweep runs a pass, and the pass admits it once that process frees the room
static void test_refused(TestResults *results)
{
    TesseraLedger ledger;
    tessera_ledger_open(&ledger);
    tessera_ledger_device(&ledger, 0u, 1000ULL, 0ULL);
    TesseraEvent event;
    TesseraEvent events[TEST_EVENTS];
    // 1500 is past the part of 1000, and 50 behind it fits
    const TesseraJobRequest whole = test_request(61ULL, 1500ULL);
    const TesseraJobRequest small = test_request(62ULL, 50ULL);
    unsigned long long first = 0ULL;
    unsigned long long second = 0ULL;
    test_check(results, tessera_ledger_submit(&ledger, &whole, 0ULL, &first, &event) &&
                            tessera_ledger_submit(&ledger, &small, 0ULL, &second, &event));
    test_check(results, tessera_ledger_admit(&ledger, 0ULL, events, TEST_EVENTS) == 2ULL);
    test_check(results, (events[0].type == TESSERA_EVENT_REFUSED) && (events[0].identity == first) &&
                            (events[0].bytes == 1500ULL) && (events[0].measured == 1000ULL));
    test_check(results, (events[1].type == TESSERA_EVENT_ADMITTED) && (events[1].identity == second));
    test_check(results, tessera_ledger_job(&ledger, first) == NULL);
    tessera_ledger_close(&ledger);

    // a process with no job holds 900 of the 1000. A job of 200 waits, and its sweep comes each 100 while it waits.
    // Once the process frees 200, the next pass admits it
    tessera_ledger_open(&ledger);
    tessera_ledger_device(&ledger, 0u, 1000ULL, 900ULL);
    const TesseraJobRequest blocked = test_request(66ULL, 200ULL);
    unsigned long long sixth = 0ULL;
    test_check(results, tessera_ledger_submit(&ledger, &blocked, 0ULL, &sixth, &event) &&
                            (tessera_ledger_admit(&ledger, 0ULL, events, TEST_EVENTS) == 0ULL) &&
                            (tessera_ledger_job(&ledger, sixth)->state == TESSERA_JOB_WAITING));
    test_check(results, !tessera_ledger_fire(&ledger, 99ULL, &event));
    test_check(results, tessera_ledger_fire(&ledger, 100ULL, &event) && (event.type == TESSERA_EVENT_SWEEP) &&
                            (event.identity == sixth));
    test_check(results, tessera_ledger_admit(&ledger, 100ULL, events, TEST_EVENTS) == 0ULL);
    test_check(results, tessera_ledger_fire(&ledger, 200ULL, &event) && (event.type == TESSERA_EVENT_SWEEP) &&
                            (event.identity == sixth));
    tessera_ledger_device(&ledger, 0u, 1000ULL, 700ULL);
    test_check(results, (tessera_ledger_admit(&ledger, 200ULL, events, TEST_EVENTS) == 1ULL) &&
                            (events[0].type == TESSERA_EVENT_ADMITTED) && (events[0].identity == sixth));
    tessera_ledger_close(&ledger);

    // an override takes a job out of its over-budget state, and the job that then waits gets its sweep
    tessera_ledger_open(&ledger);
    tessera_ledger_device(&ledger, 0u, 1000ULL, 900ULL);
    const TesseraHistory seen = {.signum = blocked.signum, .owner = blocked.owner, .peak = 100ULL, .duration = 10ULL};
    test_check(results, tessera_ledger_remember(&ledger, &seen));
    unsigned long long seventh = 0ULL;
    test_check(results, tessera_ledger_submit(&ledger, &blocked, 0ULL, &seventh, &event) &&
                            (event.type == TESSERA_EVENT_OVER_BUDGET) &&
                            tessera_ledger_override(&ledger, seventh, 50ULL));
    test_check(results, tessera_ledger_fire(&ledger, 150ULL, &event) && (event.type == TESSERA_EVENT_SWEEP) &&
                            (event.identity == seventh));
    tessera_ledger_close(&ledger);

    // the pass refuses a job past the whole part, and the refusal that empties the ledger starts the idle time
    tessera_ledger_open(&ledger);
    tessera_ledger_device(&ledger, 0u, 1000ULL, 0ULL);
    tessera_ledger_idle(&ledger, 0ULL, 5000ULL);
    const TesseraJobRequest past = test_request(63ULL, 1500ULL);
    unsigned long long third = 0ULL;
    test_check(results, tessera_ledger_submit(&ledger, &past, 10ULL, &third, &event) &&
                            (tessera_ledger_admit(&ledger, 10ULL, events, TEST_EVENTS) == 1ULL));
    test_check(results, (events[0].type == TESSERA_EVENT_REFUSED) && (events[0].bytes == 1500ULL) &&
                            (events[0].measured == 1000ULL) && (ledger.job_count == 0ULL));
    test_check(results, test_idle_fired(&ledger, 10ULL + 4999ULL) == 0);
    test_check(results, test_idle_fired(&ledger, 10ULL + 5000ULL) == 1);
    tessera_ledger_close(&ledger);

    // a running job of no recorded run time holds 800. A job of 500 waits for it, and its release admits that job
    tessera_ledger_open(&ledger);
    tessera_ledger_device(&ledger, 0u, 1000ULL, 0ULL);
    const TesseraJobRequest holder = test_request(64ULL, 800ULL);
    const TesseraJobRequest waiter = test_request(65ULL, 500ULL);
    unsigned long long fourth = 0ULL;
    unsigned long long fifth = 0ULL;
    test_check(results, tessera_ledger_submit(&ledger, &holder, 20ULL, &fourth, &event) &&
                            (tessera_ledger_admit(&ledger, 20ULL, events, TEST_EVENTS) == 1ULL));
    test_check(results, tessera_ledger_submit(&ledger, &waiter, 21ULL, &fifth, &event) &&
                            (tessera_ledger_admit(&ledger, 21ULL, events, TEST_EVENTS) == 0ULL) &&
                            (tessera_ledger_job(&ledger, fifth)->state == TESSERA_JOB_WAITING));
    test_check(results, tessera_ledger_release(&ledger, fourth, 30ULL, 0) &&
                            (tessera_ledger_admit(&ledger, 30ULL, events, TEST_EVENTS) == 1ULL) &&
                            (events[0].type == TESSERA_EVENT_ADMITTED) && (events[0].identity == fifth));
    tessera_ledger_close(&ledger);
}

static const TesseraJob *test_head(const TesseraLedger *ledger)
{
    for (unsigned long long at = 0ULL; at < ledger->job_count; at += 1ULL)
    {
        if (ledger->jobs[at].state == TESSERA_JOB_WAITING)
        {
            return &ledger->jobs[at];
        }
    }
    return NULL;
}

static unsigned long long test_shadow(const TesseraLedger *ledger, unsigned long long wanted)
{
    unsigned long long ends[TEST_SCENARIO_JOBS];
    unsigned long long frees[TEST_SCENARIO_JOBS];
    unsigned int count = 0u;
    for (unsigned long long at = 0ULL; at < ledger->job_count; at += 1ULL)
    {
        const TesseraJob *const job = &ledger->jobs[at];
        if (job->state == TESSERA_JOB_RUNNING)
        {
            ends[count] = job->expected_end;
            frees[count] = (job->reservation > job->used) ? job->reservation : job->used;
            count += 1u;
        }
    }
    for (unsigned int at = 1u; at < count; at += 1u)
    {
        for (unsigned int back = at; (back > 0u) && (ends[back - 1u] > ends[back]); back -= 1u)
        {
            const unsigned long long end = ends[back];
            const unsigned long long free_bytes = frees[back];
            ends[back] = ends[back - 1u];
            frees[back] = frees[back - 1u];
            ends[back - 1u] = end;
            frees[back - 1u] = free_bytes;
        }
    }
    long long headroom = tessera_ledger_headroom(ledger, 0u);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        // the test's bytes stay far below two to the sixty-third
        headroom += (long long)frees[at];
        // the test's bytes stay far below two to the sixty-third
        if ((headroom >= (long long)wanted) && ((at + 1u == count) || (ends[at + 1u] != ends[at])))
        {
            return ends[at];
        }
    }
    return TEST_NEVER;
}

static void test_scenario(TestResults *head_results, TestResults *finished, const TestScenarioJob *jobs,
                          unsigned int count, unsigned long long capacity)
{
    TesseraLedger ledger;
    tessera_ledger_open(&ledger);
    // The history lasts in the ledger, which grows it, until tessera_ledger_close. It takes the tier of the ledger's
    // arrays: the persistent tier
    ledger.history = (TesseraHistory *)platform_cell_cleared(count, sizeof(TesseraHistory),
                                                             platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    ledger.history_capacity = count;
    for (unsigned int job = 0u; job < count; job += 1u)
    {
        ledger.history[job].signum = test_signum(1000ULL + job);
        ledger.history[job].peak = jobs[job].declared;
        ledger.history[job].duration = jobs[job].duration;
    }
    ledger.history_count = count;
    unsigned long long identities[TEST_SCENARIO_JOBS];
    unsigned long long ends[TEST_SCENARIO_JOBS];
    int running[TEST_SCENARIO_JOBS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = running, .bytes = sizeof(running), .val = 0);
    unsigned int submitted = 0u;
    unsigned int done = 0u;
    unsigned long long now = 0ULL;
    unsigned long long steps = 0ULL;
    while ((done < count) && (steps < 100000ULL))
    {
        steps += 1ULL;
        for (unsigned int job = 0u; job < count; job += 1u)
        {
            if (running[job] && (ends[job] == now))
            {
                tessera_ledger_release(&ledger, identities[job], now, 1);
                running[job] = 0;
                done += 1u;
            }
        }
        while ((submitted < count) && (jobs[submitted].arrival <= now))
        {
            TesseraEvent event;
            const TesseraJobRequest request = test_request(1000ULL + submitted, jobs[submitted].declared);
            tessera_ledger_submit(&ledger, &request, now, &identities[submitted], &event);
            submitted += 1u;
        }
        unsigned long long in_use = 0ULL;
        for (unsigned int job = 0u; job < count; job += 1u)
        {
            in_use += running[job] ? jobs[job].declared : 0ULL;
        }
        tessera_ledger_device(&ledger, 0u, capacity, in_use);
        const TesseraJob *const before = test_head(&ledger);
        const unsigned long long head = (before != NULL) ? before->identity : 0ULL;
        // the test's bytes stay far below two to the sixty-third
        const int blocked =
            (before != NULL) && ((long long)before->request.declared > tessera_ledger_headroom(&ledger, 0u));
        const unsigned long long shadow_before = blocked ? test_shadow(&ledger, before->request.declared) : TEST_NEVER;
        TesseraEvent events[TEST_EVENTS];
        const unsigned long long made = tessera_ledger_admit(&ledger, now, events, TEST_EVENTS);
        for (unsigned long long event = 0ULL; event < made; event += 1ULL)
        {
            for (unsigned int job = 0u; job < count; job += 1u)
            {
                if ((job < submitted) && (identities[job] == events[event].identity))
                {
                    running[job] = 1;
                    ends[job] = now + jobs[job].duration;
                    in_use += jobs[job].declared;
                    TesseraEvent measured;
                    tessera_ledger_measure(&ledger, identities[job], jobs[job].declared, &measured);
                }
            }
        }
        tessera_ledger_device(&ledger, 0u, capacity, in_use);
        const TesseraJob *const after = tessera_ledger_job(&ledger, head);
        if (blocked && (after != NULL) && (after->state == TESSERA_JOB_WAITING))
        {
            test_check(head_results, test_shadow(&ledger, after->request.declared) <= shadow_before);
        }
        unsigned long long next = TEST_NEVER;
        for (unsigned int job = 0u; job < count; job += 1u)
        {
            next = (running[job] && (ends[job] < next)) ? ends[job] : next;
        }
        next = ((submitted < count) && (jobs[submitted].arrival < next)) ? jobs[submitted].arrival : next;
        now = (next == TEST_NEVER) ? (now + 1ULL) : next;
    }
    test_check(finished, done == count);
    tessera_ledger_close(&ledger);
}

static void test_backfill(TestResults *head_results, TestResults *finished)
{
    for (unsigned int round = 0u; round < 20000u; round += 1u)
    {
        const unsigned int count = 2u + (unsigned int)test_below(TEST_SCENARIO_JOBS - 1u);
        const unsigned long long capacity = 100ULL;
        TestScenarioJob jobs[TEST_SCENARIO_JOBS];
        unsigned long long arrival = 0ULL;
        for (unsigned int job = 0u; job < count; job += 1u)
        {
            jobs[job].declared = 1ULL + test_below(capacity);
            jobs[job].duration = 1ULL + test_below(50ULL);
            jobs[job].arrival = arrival;
            arrival += test_below(10ULL);
        }
        test_scenario(head_results, finished, jobs, count, capacity);
    }
}

// One ledger of two devices. A job that holds device 1 holds back no job of device 0 behind it in the queue. Each
// device's headroom counts its own running jobs alone. A release on device 1 admits the job that waits there, and the
// ledger refuses a device past the table
static void test_devices(TestResults *results)
{
    TesseraLedger ledger;
    tessera_ledger_open(&ledger);
    tessera_ledger_device(&ledger, 0u, 1000ULL, 0ULL);
    tessera_ledger_device(&ledger, 1u, 1000ULL, 0ULL);
    TesseraEvent event;
    TesseraEvent events[TEST_EVENTS];
    TesseraJobRequest wide = test_request(31ULL, 900ULL);
    wide.device = 1u;
    TesseraJobRequest held = test_request(32ULL, 500ULL);
    held.device = 1u;
    const TesseraJobRequest host = test_request(33ULL, 800ULL);
    unsigned long long first = 0ULL;
    unsigned long long second = 0ULL;
    unsigned long long third = 0ULL;
    test_check(results, tessera_ledger_submit(&ledger, &wide, 0ULL, &first, &event) &&
                            tessera_ledger_submit(&ledger, &held, 0ULL, &second, &event) &&
                            tessera_ledger_submit(&ledger, &host, 0ULL, &third, &event));
    // the first job of device 1 starts, the second waits on it, and the job of device 0 behind them starts
    test_check(results, tessera_ledger_admit(&ledger, 0ULL, events, TEST_EVENTS) == 2ULL);
    test_check(results, (tessera_ledger_job(&ledger, first)->state == TESSERA_JOB_RUNNING) &&
                            (tessera_ledger_job(&ledger, second)->state == TESSERA_JOB_WAITING) &&
                            (tessera_ledger_job(&ledger, third)->state == TESSERA_JOB_RUNNING));
    test_check(results,
               (tessera_ledger_headroom(&ledger, 0u) == 200LL) && (tessera_ledger_headroom(&ledger, 1u) == 100LL));
    test_check(results, tessera_ledger_release(&ledger, first, 10ULL, 0) &&
                            (tessera_ledger_admit(&ledger, 10ULL, events, TEST_EVENTS) == 1ULL) &&
                            (events[0].identity == second));
    test_check(results,
               (tessera_ledger_headroom(&ledger, 0u) == 200LL) && (tessera_ledger_headroom(&ledger, 1u) == 500LL));
    TesseraJobRequest outside = test_request(34ULL, 1ULL);
    outside.device = TESSERA_LEDGER_DEVICES;
    unsigned long long refused = 0ULL;
    test_check(results, !tessera_ledger_submit(&ledger, &outside, 20ULL, &refused, &event));
    tessera_ledger_close(&ledger);
}

// A parent holds 2 of 12, and its own child asks for all 12. The child draws the parent's 2 and starts at once, and the
// lent 2 count once: the device's headroom is 0 then. A job of no parent that asks for 12 waits. Once the child
// releases, the parent's room is its own again
static void test_lend(TestResults *results)
{
    TesseraLedger ledger;
    tessera_ledger_open(&ledger);
    tessera_ledger_device(&ledger, 0u, 12ULL, 0ULL);
    TesseraEvent event;
    TesseraEvent events[TEST_EVENTS];
    const TesseraJobRequest suite = test_request(41ULL, 2ULL);
    unsigned long long parent = 0ULL;
    test_check(results, tessera_ledger_submit(&ledger, &suite, 0ULL, &parent, &event) &&
                            (tessera_ledger_admit(&ledger, 0ULL, events, TEST_EVENTS) == 1ULL));
    test_check(results, tessera_ledger_headroom(&ledger, 0u) == 10LL);
    const TesseraJobRequest stranger = test_request(42ULL, 12ULL);
    unsigned long long apart = 0ULL;
    test_check(results, tessera_ledger_submit(&ledger, &stranger, 1ULL, &apart, &event) &&
                            (tessera_ledger_admit(&ledger, 1ULL, events, TEST_EVENTS) == 0ULL));
    test_check(results, tessera_ledger_release(&ledger, apart, 2ULL, 0));
    TesseraJobRequest inside = test_request(43ULL, 12ULL);
    inside.parent = parent;
    unsigned long long child = 0ULL;
    test_check(results, tessera_ledger_submit(&ledger, &inside, 3ULL, &child, &event) &&
                            (tessera_ledger_admit(&ledger, 3ULL, events, TEST_EVENTS) == 1ULL) &&
                            (events[0].identity == child) && (tessera_ledger_job(&ledger, child)->lent == 2ULL));
    test_check(results, tessera_ledger_headroom(&ledger, 0u) == 0LL);
    test_check(results,
               tessera_ledger_release(&ledger, child, 4ULL, 0) && (tessera_ledger_headroom(&ledger, 0u) == 10LL));
    tessera_ledger_close(&ledger);
}

// Two users on one device. A job of the second user names the first user's running job as its parent. It draws on
// none of that room, and waits for the device's own headroom, as a job of no parent does. The peak of the first
// user's job of a signum judges the first user's next job of that signum. It judges none of the second user's
static void test_owners(TestResults *results)
{
    TesseraLedger ledger;
    tessera_ledger_open(&ledger);
    tessera_ledger_device(&ledger, 0u, 12ULL, 0ULL);
    TesseraEvent event;
    TesseraEvent events[TEST_EVENTS];
    const TesseraJobRequest suite = test_request(51ULL, 2ULL);
    unsigned long long parent = 0ULL;
    test_check(results, tessera_ledger_submit(&ledger, &suite, 0ULL, &parent, &event) &&
                            (tessera_ledger_admit(&ledger, 0ULL, events, TEST_EVENTS) == 1ULL));
    TesseraJobRequest borrower = test_request(52ULL, 12ULL);
    borrower.owner = test_signum(2ULL);
    borrower.parent = parent;
    unsigned long long other = 0ULL;
    test_check(results, tessera_ledger_submit(&ledger, &borrower, 1ULL, &other, &event) &&
                            (tessera_ledger_admit(&ledger, 1ULL, events, TEST_EVENTS) == 0ULL) &&
                            (tessera_ledger_job(&ledger, other)->lent == 0ULL));
    test_check(results, tessera_ledger_headroom(&ledger, 0u) == 10LL);
    test_check(results, tessera_ledger_release(&ledger, other, 2ULL, 0));
    // the first user's job grows to 9 and finishes, and its peak is the first user's alone
    test_check(results, tessera_ledger_measure(&ledger, parent, 9ULL, &event) &&
                            tessera_ledger_release(&ledger, parent, 3ULL, 1));
    TesseraJobRequest second = test_request(51ULL, 4ULL);
    second.owner = test_signum(2ULL);
    test_check(results, (tessera_ledger_history(&ledger, &suite.owner, &suite.signum) != NULL) &&
                            (tessera_ledger_history(&ledger, &suite.owner, &suite.signum)->peak == 9ULL) &&
                            (tessera_ledger_history(&ledger, &second.owner, &second.signum) == NULL));
    // its own declaration judges the second user's job of the same signum, and the first user's peak does not
    unsigned long long own = 0ULL;
    test_check(results, tessera_ledger_submit(&ledger, &second, 4ULL, &own, &event) &&
                            (tessera_ledger_wants(&ledger, tessera_ledger_job(&ledger, own)) == 4ULL));
    tessera_ledger_close(&ledger);
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    TestResults lend = {"a child draws its parent's room", 0ULL, 0ULL};
    TestResults owners = {"each user within its own jobs", 0ULL, 0ULL};
    TestResults devices = {"one queue over every device", 0ULL, 0ULL};
    TestResults headroom = {"headroom identity", 0ULL, 0ULL};
    TestResults heap = {"deadlines in order", 0ULL, 0ULL};
    TestResults budget = {"budget, over-budget, override, lost", 0ULL, 0ULL};
    TestResults located = {"located beside the declaration", 0ULL, 0ULL};
    TestResults overshoot = {"a peak past the capacity counts as the capacity", 0ULL, 0ULL};
    TestResults idle = {"idle teardown", 0ULL, 0ULL};
    TestResults refused = {"a job past the part, a job that waits on outside use", 0ULL, 0ULL};
    TestResults head_results = {"backfill preserves the head", 0ULL, 0ULL};
    TestResults finished = {"every scenario finishes", 0ULL, 0ULL};
    test_headroom(&headroom);
    test_heap_order(&heap);
    test_budget(&budget);
    test_located(&located);
    test_overshoot(&overshoot);
    test_idle(&idle);
    test_refused(&refused);
    test_backfill(&head_results, &finished);
    test_devices(&devices);
    test_lend(&lend);
    test_owners(&owners);
    test_report(&lend);
    test_report(&owners);
    test_report(&devices);
    test_report(&headroom);
    test_report(&heap);
    test_report(&budget);
    test_report(&located);
    test_report(&overshoot);
    test_report(&idle);
    test_report(&refused);
    test_report(&head_results);
    test_report(&finished);
    const unsigned long long failed = lend.failed + owners.failed + devices.failed + headroom.failed + heap.failed +
                                      budget.failed + located.failed + overshoot.failed + idle.failed + refused.failed +
                                      head_results.failed + finished.failed;
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  tessera ledger: ");
        mmgr_line_decimal(output_line, failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (failed == 0ULL) ? 0 : 1;
}
