// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
//
// The device pool (engine/runtime/device_pool): a job's device buffers as slices of one allocation. A plan arranges
// each slice at the running sum rounded up to 256 bytes, and the pool is the sum rounded up to the 2 MiB page once:
// a job knows the bytes it declares before any device work. Eight slices of none to 1,000 bytes are arranged at offsets
// worked by hand; single slices on either side of a page round as worked by hand; a plan that would pass 2^62 bytes
// is spoiled and names no pool, and its reserve errors. The pool is reserved as one allocation: each take in the plan's
// order returns the slice the plan arranged, a kernel writes each slice and another reads it back with nothing landing
// between slices, a take past the pool errors and leaves the pool as it was, and a return gives every slice back.
// The pool's cost is read through the counter tessera's daemon reads, for the tower's four buffers as one pool and as
// four allocations. The test is one job on the device's tessera daemon, submitted before its first device work.
#include "../../../../../../../src/cu/engine/runtime/daemon/tessera_measure.h"
#include "../../../../../../../src/cu/engine/runtime/device_pool/device_pool.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"
#include "sim.h"

#include "../../../../../../../includes/platform/platform_device.h"

#if defined(_WIN32)
#define NOMINMAX
#include <windows.h>
#else
#include "../../../../../../../includes/platform/posix/posix_kernel.h"
#endif

#define DEVICE_POOL_TEST_SLICES 8u

// the last slice's end, 2,560 + 8
#define DEVICE_POOL_TEST_SUM 2568ULL

// where a take after the plan's slices starts: the sum rounded up to 256
#define DEVICE_POOL_TEST_NEXT 2816ULL

// the first seven slices, none to 1,000 bytes, are marked by the kernels; the last is their counter
static const unsigned long long s_device_pool_test_bytes[DEVICE_POOL_TEST_SLICES] = {1ULL, 255ULL,  256ULL, 257ULL,
                                                                                     0ULL, 1000ULL, 3ULL,   8ULL};

// worked by hand: each slice starts at the running sum rounded up to 256
static const unsigned long long s_device_pool_test_offset[DEVICE_POOL_TEST_SLICES] = {
    0ULL, 256ULL, 512ULL, 768ULL, 1280ULL, 1280ULL, 2304ULL, 2560ULL};

#define DEVICE_POOL_TEST_PAGINGS 6u

// a lone slice's bytes and its pool's bytes, worked by hand against a page of 2,097,152
static const unsigned long long s_device_pool_test_paged[DEVICE_POOL_TEST_PAGINGS][2] = {{0ULL, 0ULL},
                                                                                         {1ULL, 2097152ULL},
                                                                                         {2097151ULL, 2097152ULL},
                                                                                         {2097152ULL, 2097152ULL},
                                                                                         {2097153ULL, 4194304ULL},
                                                                                         {3145728ULL, 4194304ULL}};

// the tower's four buffers for a block of 1,100,000 voxels: the coefficients and the scratch, an int a voxel, the
// overflow flag and the mismatch count
#define DEVICE_POOL_TEST_TOWER_LANES 1100000ULL

#define DEVICE_POOL_TEST_TOWER_BUFFERS 4u

// the max the test allocates at once is the tower's four buffers as four allocations, each page-rounded: 6, 6 and 2
// MiB for the two small ones sharing a page
#define DEVICE_POOL_TEST_DECLARED (16ULL << 20u)

#define DEVICE_POOL_TEST_SETTLE_MILLISECONDS 600u

#define DEVICE_POOL_TEST_THREADS 256u

PLATFORM_DEVICE_KERNEL(device_pool_test_fill, unsigned char *slice, unsigned long long bytes, unsigned char mark)
#if defined(__CUDACC__)
{
    const unsigned long long jump = (unsigned long long)gridDim.x * blockDim.x;
    for (unsigned long long at = ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x; at < bytes; at += jump)
    {
        slice[at] = mark;
    }
}
#endif

PLATFORM_DEVICE_KERNEL(device_pool_test_count, const unsigned char *slice, unsigned long long bytes, unsigned char mark,
                       unsigned long long *matched)
#if defined(__CUDACC__)
{
    const unsigned long long jump = (unsigned long long)gridDim.x * blockDim.x;
    unsigned long long found = 0ULL;
    for (unsigned long long at = ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x; at < bytes; at += jump)
    {
        found += (slice[at] == mark) ? 1ULL : 0ULL;
    }
    if (found != 0ULL)
    {
        atomicAdd(matched, found);
    }
}
#endif

// an error the pool raised as a request it cannot meet
static int device_pool_test_error(long result, const EngineError *error)
{
    return (result == DEVICE_POOL_ERROR) && (error->type == ENGINE_ERROR_REQUEST) &&
           (error->module == ENGINE_MODULE_DEVICE_POOL);
}

static void device_pool_test_plan(SimResults *results)
{
    DevicePoolPlan plan = {0ULL, 0ULL, 0};
    int offsets_ok = 1;
    for (unsigned int at = 0u; at < DEVICE_POOL_TEST_SLICES; at += 1u)
    {
        const unsigned long long offset = device_pool_plan_slice(&plan, s_device_pool_test_bytes[at]);
        offsets_ok = offsets_ok && (offset == s_device_pool_test_offset[at]);
    }
    sim_check(results, offsets_ok,
              "each slice is arranged at the offset worked by hand, the running sum rounded up to 256 bytes");
    sim_check(results,
              (plan.bytes == DEVICE_POOL_TEST_SUM) && (plan.slices == DEVICE_POOL_TEST_SLICES) && (plan.spoiled == 0),
              "the plan's sum is its last slice's end, over every slice arranged");
    sim_check(results, device_pool_plan_bytes(&plan) == 2097152ULL, "the plan's 2,568 bytes are a pool of one page");
    int paged = 1;
    for (unsigned int at = 0u; at < DEVICE_POOL_TEST_PAGINGS; at += 1u)
    {
        DevicePoolPlan lone = {0ULL, 0ULL, 0};
        device_pool_plan_slice(&lone, s_device_pool_test_paged[at][0]);
        paged = paged && (device_pool_plan_bytes(&lone) == s_device_pool_test_paged[at][1]);
    }
    sim_check(results, paged,
              "a pool is its plan's sum rounded up to the 2 MiB page once, and a plan of nothing no pool");
    DevicePoolPlan max = {0ULL, 0ULL, 0};
    device_pool_plan_slice(&max, 1ULL << 62u);
    sim_check(results, (max.spoiled == 0) && (device_pool_plan_bytes(&max) == (1ULL << 62u)),
              "a plan of 2^62 bytes is valid, and is its own pool");
    device_pool_plan_slice(&max, 1ULL);
    sim_check(results,
              (max.spoiled != 0) && (max.bytes == (1ULL << 62u)) && (max.slices == 1ULL) &&
                  (device_pool_plan_bytes(&max) == 0ULL),
              "a byte past 2^62 spoils the plan, its sum and count left as they were, and it names no pool");
    DevicePoolPlan wide = {0ULL, 0ULL, 0};
    device_pool_plan_slice(&wide, 1ULL);
    device_pool_plan_slice(&wide, 0xFFFFFFFFFFFFFFFFULL);
    device_pool_plan_slice(&wide, 1ULL);
    sim_check(
        results, (wide.spoiled != 0) && (wide.bytes == 1ULL) && (wide.slices == 1ULL),
        "a slice of 2^64 - 1 bytes spoils the plan without wrapping its sum, and a spoiled plan arranges nothing more");
}

static void device_pool_test_reserve(SimResults *results)
{
    DevicePoolPlan spoiled = {0ULL, 0ULL, 0};
    device_pool_plan_slice(&spoiled, 0xFFFFFFFFFFFFFFFFULL);
    unsigned char marker = 0u;
    DevicePool pool = {&marker, 7ULL, 3ULL};
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = sizeof(error), .val = 0);
    const DevicePoolReserveRequest from_spoiled = {&spoiled, &pool, &error};
    sim_check(results,
              device_pool_test_error(device_pool_reserve(&from_spoiled), &error) && (pool.base == &marker) &&
                  (pool.bytes == 7ULL) && (pool.used == 3ULL),
              "a spoiled plan's reserve errors, and the pool is left as it was");
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = sizeof(error), .val = 0);
    const DevicePoolReserveRequest planless = {NULL, &pool, &error};
    sim_check(results, device_pool_test_error(device_pool_reserve(&planless), &error) && (pool.base == &marker),
              "a reserve with no plan errors");
    const DevicePoolReserveRequest unanswered = {&spoiled, &pool, NULL};
    sim_check(results, (device_pool_reserve(&unanswered) == DEVICE_POOL_ERROR) && (pool.base == &marker),
              "a reserve with no error to raise errors");
    DevicePoolPlan empty = {0ULL, 0ULL, 0};
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = sizeof(error), .val = 0);
    const DevicePoolReserveRequest from_empty = {&empty, &pool, &error};
    sim_check(results,
              (device_pool_reserve(&from_empty) == 0L) && (pool.base == NULL) && (pool.bytes == 0ULL) &&
                  (pool.used == 0ULL) && (error.type == ENGINE_ERROR_NONE),
              "a plan of nothing reserves an empty pool and allocates nothing");
    device_pool_release(&pool);
}

static int device_pool_test_marks(SimResults *results, unsigned char *const *slice, unsigned long long *matched)
{
    int ran = 1;
    for (unsigned int at = 0u; (ran != 0) && (at < (DEVICE_POOL_TEST_SLICES - 1u)); at += 1u)
    {
        // a slice's mark is its place, 1 to 7
        PLATFORM_DEVICE_LAUNCH(device_pool_test_fill, 1u, DEVICE_POOL_TEST_THREADS, 0u, slice[at],
                               s_device_pool_test_bytes[at], (unsigned char)(at + 1u));
        ran = sim_status_check(results, !platform_device_waited(), "a slice is marked");
    }
    int counted = ran;
    for (unsigned int at = 0u; (ran != 0) && (at < (DEVICE_POOL_TEST_SLICES - 1u)); at += 1u)
    {
        unsigned long long found = 0ULL;
        ran =
            sim_status_check(results, !platform_device_filled(matched, (unsigned char)(0), sizeof(unsigned long long)),
                             "the counter is zeroed");
        if (ran != 0)
        {
            // a slice's mark is its place, 1 to 7
            PLATFORM_DEVICE_LAUNCH(device_pool_test_count, 1u, DEVICE_POOL_TEST_THREADS, 0u, slice[at],
                                   s_device_pool_test_bytes[at], (unsigned char)(at + 1u), matched);
            ran = sim_status_check(results, !platform_device_waited(), "a slice is counted") &&
                  sim_status_check(results, !platform_device_crossed_out(&found, matched, sizeof(unsigned long long)),
                                   "the count is read");
        }
        counted = counted && (ran != 0) && (found == s_device_pool_test_bytes[at]);
    }
    sim_check(results, counted, "a kernel marks each slice and another reads every byte of it back");
    return ran;
}

static void device_pool_test_slices(SimResults *results)
{
    DevicePoolPlan plan = {0ULL, 0ULL, 0};
    for (unsigned int at = 0u; at < DEVICE_POOL_TEST_SLICES; at += 1u)
    {
        device_pool_plan_slice(&plan, s_device_pool_test_bytes[at]);
    }
    DevicePool pool;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &pool, .bytes = sizeof(pool), .val = 0);
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = sizeof(error), .val = 0);
    const DevicePoolReserveRequest reserve = {&plan, &pool, &error};
    const int ok = device_pool_reserve(&reserve) == 0L;
    // a device address read as an integer, for its alignment only
    sim_check(results,
              ok && (pool.base != NULL) && (pool.bytes == 2097152ULL) && (pool.used == 0ULL) &&
                  ((((embed_word)pool.base) % 256u) == 0u),
              "the plan's pool is reserved as one allocation of 2 MiB on a 256-byte boundary, nothing taken");
    if (!ok)
    {
        return;
    }
    unsigned char *slice[DEVICE_POOL_TEST_SLICES];
    int taken = 1;
    for (unsigned int at = 0u; at < DEVICE_POOL_TEST_SLICES; at += 1u)
    {
        void *slice_base = NULL;
        const DevicePoolTakeRequest take = {&pool, s_device_pool_test_bytes[at], &slice_base, &error};
        taken = taken && (device_pool_take(&take) == 0L) &&
                (slice_base == (void *)(pool.base + s_device_pool_test_offset[at]));
        slice[at] = (unsigned char *)slice_base;
    }
    sim_check(results, taken && (pool.used == DEVICE_POOL_TEST_SUM),
              "each take in the plan's order returns the slice the plan arranged");
    // the pool is one page, 2 MiB
    int ran =
        taken && sim_status_check(results, !platform_device_filled(pool.base, (unsigned char)(0), (size_t)pool.bytes),
                                  "the pool is zeroed");
    // the last slice, 8 bytes on a 256-byte boundary, stores the kernels' count
    ran = ran && device_pool_test_marks(results, slice, (unsigned long long *)slice[DEVICE_POOL_TEST_SLICES - 1u]);
    unsigned char read[2560];
    ran = ran &&
          sim_status_check(results, !platform_device_crossed_out(read, pool.base, sizeof(read)), "the slices are read");
    int apart = ran;
    for (unsigned long long byte = 0ULL; byte < sizeof(read); byte += 1ULL)
    {
        unsigned char mark = 0u;
        for (unsigned int at = 0u; at < (DEVICE_POOL_TEST_SLICES - 1u); at += 1u)
        {
            const unsigned long long start = s_device_pool_test_offset[at];
            // a slice's mark is its place, 1 to 7
            mark =
                ((byte >= start) && (byte < (start + s_device_pool_test_bytes[at]))) ? (unsigned char)(at + 1u) : mark;
        }
        apart = apart && (read[byte] == mark);
    }
    sim_check(results, apart, "every byte before the counter is its slice's mark, and every byte between slices is 0");
    const unsigned long long remaining = pool.bytes - DEVICE_POOL_TEST_NEXT;
    void *untouched = &error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = sizeof(error), .val = 0);
    const DevicePoolTakeRequest over = {&pool, remaining + 1ULL, &untouched, &error};
    sim_check(results,
              device_pool_test_error(device_pool_take(&over), &error) && (pool.used == DEVICE_POOL_TEST_SUM) &&
                  (untouched == (void *)&error),
              "a take one byte past the pool errors, nothing taken and the slice not written");
    void *last = NULL;
    const DevicePoolTakeRequest rest = {&pool, remaining, &last, &error};
    sim_check(results,
              (device_pool_take(&rest) == 0L) && (last == (void *)(pool.base + DEVICE_POOL_TEST_NEXT)) &&
                  (pool.used == pool.bytes),
              "a take of the rest of the pool is granted, at the next 256-byte offset, and fills the pool");
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = sizeof(error), .val = 0);
    const DevicePoolTakeRequest full = {&pool, 1ULL, &untouched, &error};
    sim_check(results,
              device_pool_test_error(device_pool_take(&full), &error) && (pool.used == pool.bytes) &&
                  (untouched == (void *)&error),
              "a take from a full pool errors");
    device_pool_return(&pool);
    const int returned = pool.used == 0ULL;
    void *first = NULL;
    const DevicePoolTakeRequest again = {&pool, 1ULL, &first, &error};
    sim_check(results,
              returned && (device_pool_take(&again) == 0L) && (first == (void *)pool.base) && (pool.used == 1ULL),
              "a return gives every slice back, and the next take starts the pool again");
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = sizeof(error), .val = 0);
    const DevicePoolTakeRequest nowhere = {&pool, 1ULL, NULL, &error};
    sim_check(results, device_pool_test_error(device_pool_take(&nowhere), &error) && (pool.used == 1ULL),
              "a take with nowhere to write its slice errors");
    device_pool_release(&pool);
    sim_check(results, (pool.base == NULL) && (pool.bytes == 0ULL) && (pool.used == 0ULL),
              "a release leaves the pool empty");
}

typedef struct
{
    TesseraMeasure *measure;
    unsigned long long pid;
} DevicePoolTestCounter;

static int device_pool_test_read(const DevicePoolTestCounter *counter, unsigned long long *used)
{
    // the counter settles a moment after the driver maps or unmaps a page
    platform_paused(DEVICE_POOL_TEST_SETTLE_MILLISECONDS);
    return tessera_measure_process(counter->measure, counter->pid, used);
}

static void device_pool_test_measurement(SimResults *results, const char *what, unsigned long long from,
                                         unsigned long long to)
{
    mmgr_line_put(&results->line, what);
    // a difference of two readings of one process's device bytes, each below 2^40
    mmgr_line_decimal_signed(&results->line, (long long)to - (long long)from);
    mmgr_line_put(&results->line, " bytes\n");
}

static void device_pool_test_cost(SimResults *results)
{
    int device = 0;
    PlatformDeviceIdentity properties;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &properties, .bytes = sizeof(properties), .val = 0);
    const int known =
        sim_status_check(results, !platform_device_identity_read(&properties), "the device's properties are read");
    unsigned long long luid = 0ULL;
#if defined(_WIN32)
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &luid, .src = properties.luid, .bytes = sizeof(luid));
    const unsigned long long pid = (unsigned long long)GetCurrentProcessId();
#else
    // a process id is positive
    const unsigned long long pid = (unsigned long long)kernel_getpid();
#endif
    TesseraMeasure *const measure = known ? tessera_measure_open((const unsigned char *)properties.uuid, luid) : NULL;
    const DevicePoolTestCounter counter = {measure, pid};
    sim_check(results, counter.measure != NULL, "the device's counter opens for this process");
    if (counter.measure == NULL)
    {
        return;
    }
    const unsigned long long buffer_bytes[DEVICE_POOL_TEST_TOWER_BUFFERS] = {
        DEVICE_POOL_TEST_TOWER_LANES * sizeof(int), DEVICE_POOL_TEST_TOWER_LANES * sizeof(int), sizeof(unsigned int),
        sizeof(unsigned long long)};
    DevicePoolPlan plan = {0ULL, 0ULL, 0};
    for (unsigned int at = 0u; at < DEVICE_POOL_TEST_TOWER_BUFFERS; at += 1u)
    {
        device_pool_plan_slice(&plan, buffer_bytes[at]);
    }
    const unsigned long long pool_bytes = device_pool_plan_bytes(&plan);
    unsigned long long before = 0ULL;
    unsigned long long pooled = 0ULL;
    unsigned long long freed = 0ULL;
    unsigned long long apart = 0ULL;
    DevicePool pool;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &pool, .bytes = sizeof(pool), .val = 0);
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = sizeof(error), .val = 0);
    const DevicePoolReserveRequest reserve = {&plan, &pool, &error};
    int read = device_pool_test_read(&counter, &before) && (device_pool_reserve(&reserve) == 0L) &&
               device_pool_test_read(&counter, &pooled);
    device_pool_release(&pool);
    read = read && device_pool_test_read(&counter, &freed);
    void *buffers[DEVICE_POOL_TEST_TOWER_BUFFERS] = {NULL, NULL, NULL, NULL};
    for (unsigned int at = 0u; (read != 0) && (at < DEVICE_POOL_TEST_TOWER_BUFFERS); at += 1u)
    {
        // each buffer is below 2^32 bytes
        read = sim_status_check(results,
                                !platform_device_room_taken((size_t)buffer_bytes[at], platform_place_g_program_owner, 1,
                                                            (void **)&buffers[at]),
                                "a buffer is allocated separately");
    }
    read = read && device_pool_test_read(&counter, &apart);
    for (unsigned int at = 0u; at < DEVICE_POOL_TEST_TOWER_BUFFERS; at += 1u)
    {
        platform_device_given(buffers[at], platform_place_g_program_owner);
    }
    tessera_measure_close(counter.measure);
    sim_check(results, read, "every reading of the device's counter is taken");
    mmgr_line_put(&results->line, "  the tower's four buffers for 1,100,000 voxels: ");
    mmgr_line_decimal(&results->line, plan.bytes, 1u);
    mmgr_line_put(&results->line, " bytes planned, a pool of ");
    mmgr_line_decimal(&results->line, pool_bytes, 1u);
    mmgr_line_put(&results->line, "\n");
    device_pool_test_measurement(results, "    as one pool:", before, pooled);
    device_pool_test_measurement(results, "    the pool released:        ", pooled, freed);
    device_pool_test_measurement(results, "    as four allocations:", freed, apart);
    sim_flush(results);
    sim_check(results, read && (pooled >= before) && ((pooled - before) == pool_bytes),
              "the pool costs its plan's page-rounded bytes, to the byte");
    sim_check(results, read && (freed == before), "a release gives every page of the pool back");
    sim_check(results, read && (apart >= freed) && ((apart - freed) >= (pooled - before)),
              "the pool costs no more than its four buffers allocated separately");
}

int program_main(int count, char **arguments)
{
    // every check here is of the device, which the words choose and the machine must have
    if (!platform_device_required(&count, arguments))
    {
        return 1;
    }
    char line_buffer[SIM_LINE_CAPACITY];
    SimResults results;
    sim_open(&results, line_buffer);
    mmgr_line_put(&results.line,
                  "  the device pool: a job's buffers as slices of one allocation, rounded to the page once\n");
    device_pool_test_plan(&results);
    if (sim_job_submit(&results, "device_pool_test", count, arguments, DEVICE_POOL_TEST_DECLARED) != 0)
    {
        device_pool_test_reserve(&results);
        device_pool_test_slices(&results);
        device_pool_test_cost(&results);
    }
    return sim_close(&results, "device pool test");
}
