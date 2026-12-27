// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// platform_device_test.cu: the pool of the device and the crossings of the host (platform_device.h) on the GPU. The
// host takes a record cell from the pool.
//
// One thread places the pool and takes a temporary cell. A grid writes each
// byte of the cell through its address, and one thread reads each byte back and gives the cell back. One thread writes
// a movable cell through its handle and reads it back. It takes and gives back a persistent cell, and asks for more
// bytes than the pool holds. Each answer goes into the record, and the host crosses the record out once and agrees
// with it.
//
// Then the copy engines carry a pattern in, and a grid fills a span and copies a span on the device. The copy engines
// carry it out. It then takes a movable cell, crosses the pattern into it, fills a span, grows the cell, crosses it out
// and gives it back.
//
// At the close, a hook of the test reads the primary context of the device from the driver. The device's own hook ran
// before it, and the pool of the host is still there. The context must be inactive. The device then holds no page of
// the host pool mapped when the pool gives its pages back to the system
#include "../../../../includes/platform/platform.h"
#include "../../../../includes/platform/platform_device.h"
#include "../../../../includes/platform/platform_places.h"

#include "memoria_operor/memoria_operor.h"

// the bytes of the temporary cell that the grid writes, and the grid that writes it
#define DEVICE_TEST_CELL_BYTES (1u << 20u)
#define DEVICE_TEST_BLOCKS 256u
#define DEVICE_TEST_BLOCK_THREADS 256u

// the bytes that the movable case writes and reads back
#define DEVICE_TEST_MOVABLE_BYTES 64u

// the owner that the cells count to
#define DEVICE_TEST_PLACE 3u

// The bytes of the crossing case. The span that the fill sets, and the span that the device copy moves, from the start
// to the second half
#define DEVICE_TEST_CROSSING_BYTES (40ULL << 20u)
#define DEVICE_TEST_FILL_AT 1000ULL
#define DEVICE_TEST_FILL_BYTES 4099ULL
#define DEVICE_TEST_FILL_VALUE 0xA5u
#define DEVICE_TEST_COPY_BYTES (3ULL << 20u)
#define DEVICE_TEST_COPY_INTO (DEVICE_TEST_CROSSING_BYTES / 2u)

// the bytes that the movable crossing case grows its cell by past the bytes of the crossing
#define DEVICE_TEST_GROWTH_BYTES (1ULL << 20u)

// The pool of the device that the program defines, twice the default. The process declares more before the first take,
// and the persistent tier must then offer more than this holds
static const unsigned long long s_device_pool_bytes = 2ULL * PLATFORM_DEVICE_POOL_BYTES;

extern "C" unsigned long long device_pool_bytes(void)
{
    return s_device_pool_bytes;
}

// the pool of the host: the two host copies of the crossing case, with room beside them
extern "C" unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 28u;
}

// What the kernels found, which the host crosses out after the last of them ends, and the state that they share
typedef struct
{
    unsigned int opened;       // 1 where the first open placed the pool.
    unsigned int opened_again; // 1 where a second open answers 1 again.
    unsigned int taken;        // 1 where the temporary cell came.
    unsigned int bytes_agree;  // 1 where each byte of the cell is the byte the grid wrote.
    unsigned int given_back;   // 1 where the free bytes after the give are the free bytes before the take.

    unsigned int movable_taken;   // 1 where the movable cell came.
    unsigned int movable_agrees;  // 1 where the bytes read back out of the movable cell are the bytes written.
    unsigned int persistent_back; // 1 where a persistent take and give leave the free bytes as they were.
    unsigned int refused;         // 1 where a take past the bytes of the pool answers EMBED_NULL.

    unsigned char *cell;       // the temporary cell, which the first kernel takes and the last gives back
    unsigned long long before; // the free bytes of the pool before the temporary take
} DeviceTestRecord;

// One thread: the pool placed, and the temporary cell taken
PLATFORM_DEVICE_KERNEL(device_test_opened, DeviceTestRecord *record)
#if defined(__CUDACC__)
{
    record->opened = (unsigned int)platform_device_open();
    record->opened_again = (unsigned int)platform_device_open();
    record->before = platform_device_available();
    // Explicit cast takes the address of the cell as its bytes
    record->cell = (unsigned char *)platform_device_cell_taken(DEVICE_TEST_CELL_BYTES, DEVICE_TEST_PLACE, 1);
    record->taken = (unsigned int)(record->cell != EMBED_NULL);
}
#endif

// The grid: each thread writes the bytes at its index and at each index a grid's width past it
PLATFORM_DEVICE_KERNEL(device_test_written, DeviceTestRecord *record)
#if defined(__CUDACC__)
{
    unsigned char *const cell = record->cell;
    if (cell == EMBED_NULL)
    {
        return;
    }
    const unsigned int stride = gridDim.x * blockDim.x;
    for (unsigned int at = (blockIdx.x * blockDim.x) + threadIdx.x; at < DEVICE_TEST_CELL_BYTES; at += stride)
    {
        // Explicit cast keeps the low byte of the index, the byte that the read back expects
        cell[at] = (unsigned char)(at * 7u);
    }
}
#endif

// One thread: each byte read back, the cell given back, and the movable, persistent and refused cases
PLATFORM_DEVICE_KERNEL(device_test_read, DeviceTestRecord *record)
#if defined(__CUDACC__)
{
    unsigned char *const cell = record->cell;
    unsigned int agree = (cell != EMBED_NULL) ? 1u : 0u;
    for (unsigned int at = 0u; (agree != 0u) && (at < DEVICE_TEST_CELL_BYTES); at++)
    {
        // Explicit cast keeps the low byte of the index, the byte that the grid wrote
        agree = (cell[at] == (unsigned char)(at * 7u)) ? 1u : 0u;
    }
    record->bytes_agree = agree;
    platform_device_cell_released(cell, DEVICE_TEST_PLACE);
    record->given_back = (unsigned int)(platform_device_available() == record->before);

    unsigned char written[DEVICE_TEST_MOVABLE_BYTES];
    unsigned char read[DEVICE_TEST_MOVABLE_BYTES];
    for (unsigned int at = 0u; at < DEVICE_TEST_MOVABLE_BYTES; at++)
    {
        // Explicit cast keeps the low byte, a pattern no two neighbors share
        written[at] = (unsigned char)((at * 13u) + 1u);
        read[at] = 0u;
    }
    const void *const movable = platform_device_movable_taken(DEVICE_TEST_MOVABLE_BYTES, DEVICE_TEST_PLACE);
    record->movable_taken = (unsigned int)(movable != EMBED_NULL);
    unsigned int same =
        (unsigned int)(platform_device_movable_written(movable, 0ULL, written, DEVICE_TEST_MOVABLE_BYTES) &&
                       platform_device_movable_read(movable, 0ULL, read, DEVICE_TEST_MOVABLE_BYTES));
    for (unsigned int at = 0u; (same != 0u) && (at < DEVICE_TEST_MOVABLE_BYTES); at++)
    {
        same = (read[at] == written[at]) ? 1u : 0u;
    }
    record->movable_agrees = same;
    platform_device_movable_released(movable, DEVICE_TEST_PLACE);

    const unsigned long long left = platform_device_available();
    void *const retained = platform_device_cell_taken(4096ULL, DEVICE_TEST_PLACE, 0);
    platform_device_cell_released(retained, DEVICE_TEST_PLACE);
    record->persistent_back = (unsigned int)((retained != EMBED_NULL) && (platform_device_available() == left));
    // a take of one MiB past the bytes that the pool can still give, which no size of the pool meets
    record->refused = (unsigned int)(platform_device_cell_taken(platform_device_available() + (1ULL << 20u),
                                                                DEVICE_TEST_PLACE, 0) == EMBED_NULL);
}
#endif

// one check, printed as it passes or fails
static unsigned int device_test_check(unsigned int held, const char *what)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, (held != 0u) ? "  ok   " : "  FAIL ");
    mmgr_line_put(output_line, what);
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
    return (held != 0u) ? 0u : 1u;
}

// the byte of the pattern of the crossing case at `at`, which no two neighbors share
static unsigned char device_test_pattern(unsigned long long at)
{
    // Explicit cast keeps the low byte of the mix of the index
    return (unsigned char)((at * 31u) ^ (at >> 9u));
}

// The crossing case: the pattern crossed in, a span filled, a span copied on the device, and the whole crossed out.
// Each byte that comes back must be the byte that the host predicts. 1 where every byte agrees
static unsigned int device_test_crossing(unsigned int *crossed)
{
    unsigned char *const sent = (unsigned char *)platform_cell_taken(
        DEVICE_TEST_CROSSING_BYTES, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned char *const back = (unsigned char *)platform_cell_taken(
        DEVICE_TEST_CROSSING_BYTES, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    void *device = EMBED_NULL;
    *crossed = 0u;
    if ((sent == EMBED_NULL) || (back == EMBED_NULL) ||
        !platform_device_room_taken(DEVICE_TEST_CROSSING_BYTES, DEVICE_TEST_PLACE, 1, &device))
    {
        platform_cell_released(back, platform_place_g_program_owner);
        platform_cell_released(sent, platform_place_g_program_owner);
        return 0u;
    }
    for (unsigned long long at = 0ULL; at < DEVICE_TEST_CROSSING_BYTES; at++)
    {
        sent[at] = device_test_pattern(at);
    }
    unsigned char *const cell = (unsigned char *)device;
    *crossed =
        (unsigned int)(platform_device_crossed_into(cell, sent, DEVICE_TEST_CROSSING_BYTES) &&
                       platform_device_filled(cell + DEVICE_TEST_FILL_AT, DEVICE_TEST_FILL_VALUE,
                                              DEVICE_TEST_FILL_BYTES) &&
                       platform_device_copied(cell + DEVICE_TEST_COPY_INTO, cell, DEVICE_TEST_COPY_BYTES) &&
                       platform_device_waited() && platform_device_crossed_out(back, cell, DEVICE_TEST_CROSSING_BYTES));
    // the bytes that the host predicts: the pattern, the fill over it, then the copy of the start over the second half
    EMBED_CALL(memor.set, MemoriaCfg, .dst = sent + DEVICE_TEST_FILL_AT, .bytes = DEVICE_TEST_FILL_BYTES,
               .val = DEVICE_TEST_FILL_VALUE);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = sent + DEVICE_TEST_COPY_INTO, .src = sent,
               .bytes = DEVICE_TEST_COPY_BYTES);
    const unsigned int agree =
        (unsigned int)((*crossed != 0u) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = back, .other = sent,
                                                       .bytes = DEVICE_TEST_CROSSING_BYTES) == 0));
    platform_device_given(device, DEVICE_TEST_PLACE);
    platform_cell_released(back, platform_place_g_program_owner);
    platform_cell_released(sent, platform_place_g_program_owner);
    return agree;
}

// The movable crossing case: a movable cell taken from the host, the pattern crossed in, a span filled, and the cell
// grown past the crossing. The whole grown cell then crosses out. Each byte must be the byte that the host predicts,
// with 0 past the bytes that the growth kept. The cell must refuse a crossing past its end. 1 where all of it
// holds, and `crossed` is 1 where each call answered 1. `working_agrees` is 1 where a copy out of the cell into a cell
// of the device and a copy back in agree with the host
static unsigned int device_test_movable_crossing(unsigned int *crossed, unsigned int *working_agrees)
{
    *working_agrees = 0u;
    const unsigned long long grown_bytes = DEVICE_TEST_CROSSING_BYTES + DEVICE_TEST_GROWTH_BYTES;
    unsigned char *const sent =
        (unsigned char *)platform_cell_taken(grown_bytes, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned char *const back =
        (unsigned char *)platform_cell_taken(grown_bytes, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const void *cell = EMBED_NULL;
    *crossed = 0u;
    if ((sent == EMBED_NULL) || (back == EMBED_NULL) ||
        !platform_device_movable_room_taken(DEVICE_TEST_CROSSING_BYTES, DEVICE_TEST_PLACE, &cell))
    {
        platform_cell_released(back, platform_place_g_program_owner);
        platform_cell_released(sent, platform_place_g_program_owner);
        return 0u;
    }
    for (unsigned long long at = 0ULL; at < DEVICE_TEST_CROSSING_BYTES; at++)
    {
        sent[at] = device_test_pattern(at);
    }
    int ran = platform_device_movable_crossed_into(cell, 0ULL, sent, DEVICE_TEST_CROSSING_BYTES, DEVICE_TEST_PLACE) &&
              platform_device_movable_filled(cell, DEVICE_TEST_FILL_AT, DEVICE_TEST_FILL_VALUE, DEVICE_TEST_FILL_BYTES);
    const void *const grown =
        (ran != 0) ? platform_device_movable_grown(cell, DEVICE_TEST_CROSSING_BYTES, grown_bytes, DEVICE_TEST_PLACE)
                   : EMBED_NULL;
    cell = (grown != EMBED_NULL) ? grown : cell;
    ran =
        (grown != EMBED_NULL) && platform_device_movable_crossed_out(back, cell, 0ULL, grown_bytes, DEVICE_TEST_PLACE);
    *crossed = (unsigned int)ran;
    // the bytes that the host predicts: the pattern, the fill over it, then 0 past the crossing
    EMBED_CALL(memor.set, MemoriaCfg, .dst = sent + DEVICE_TEST_FILL_AT, .bytes = DEVICE_TEST_FILL_BYTES,
               .val = DEVICE_TEST_FILL_VALUE);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = sent + DEVICE_TEST_CROSSING_BYTES, .bytes = DEVICE_TEST_GROWTH_BYTES,
               .val = 0);
    const int agree =
        (ran != 0) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = back, .other = sent, .bytes = grown_bytes) == 0);
    // a crossing of one byte past the end of the grown cell, which the cell refuses
    const int past_refused =
        (platform_device_movable_crossed_out(back, cell, grown_bytes, 1ULL, DEVICE_TEST_PLACE) == 0);
    // The working copy: the grown cell copied on the device into a temporary cell. The start of the temporary cell
    // then goes back over the second half of the movable cell. The whole movable cell then crosses out
    void *working = EMBED_NULL;
    const int copied =
        (agree != 0) && platform_device_room_taken(grown_bytes, DEVICE_TEST_PLACE, 1, &working) &&
        platform_device_movable_copied_out(working, cell, 0ULL, grown_bytes) &&
        platform_device_movable_copied_in(cell, DEVICE_TEST_COPY_INTO, working, DEVICE_TEST_COPY_BYTES) &&
        platform_device_movable_crossed_out(back, cell, 0ULL, grown_bytes, DEVICE_TEST_PLACE);
    platform_device_given(working, DEVICE_TEST_PLACE);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = sent + DEVICE_TEST_COPY_INTO, .src = sent,
               .bytes = DEVICE_TEST_COPY_BYTES);
    *working_agrees = (unsigned int)((copied != 0) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = back, .other = sent,
                                                                  .bytes = grown_bytes) == 0));
    platform_device_movable_given(cell, DEVICE_TEST_PLACE);
    platform_cell_released(back, platform_place_g_program_owner);
    platform_cell_released(sent, platform_place_g_program_owner);
    return (unsigned int)(agree && past_refused);
}

// The entry points of the driver that the hook of the close reads: the device of an ordinal, and the state of its
// primary context. A status of 0 is success
typedef int (*DeviceTestDeviceGet)(int *, int);
typedef int (*DeviceTestContextState)(int, unsigned int *, int *);

// The state of the primary context of device 0, read from the driver. 1 where a reference holds it, 0 where none
// holds it, and -1 where the driver does not answer
static int device_test_context_active(void)
{
#if defined(_WIN32)
    void *const library = platform_library_opened("nvcuda.dll");
#else
    void *const library = platform_library_opened("libcuda.so.1");
#endif
    if (library == EMBED_NULL)
    {
        return -1;
    }
    DeviceTestDeviceGet device_get = EMBED_NULL;
    DeviceTestContextState state_get = EMBED_NULL;
    // the address of each entry point is the function that the driver exports under that name
    *(void **)&device_get = platform_library_symbol(library, "cuDeviceGet");
    *(void **)&state_get = platform_library_symbol(library, "cuDevicePrimaryCtxGetState");
    int device = 0;
    unsigned int flags = 0u;
    int active = -1;
    const int read = (device_get != EMBED_NULL) && (state_get != EMBED_NULL) && (device_get(&device, 0) == 0) &&
                     (state_get(device, &flags, &active) == 0);
    platform_library_closed(library);
    return read ? active : -1;
}

// The hook of the test at the close. The hooks run last one first, and the device placed its hook after this one. The
// device thus let go of its context first. A context that is still active ends the process with 1
static void device_test_closed(void)
{
    if (device_test_check((unsigned int)(device_test_context_active() == 0),
                          "the close lets the primary context go before the host pool gives its pages back") != 0u)
    {
        platform_process_ended(1);
    }
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    // the hook of the test goes in before the device opens, so that the hook of the device runs before it
    const int hooked = platform_at_close(device_test_closed);
    // The process declares three times the default, past the twice of s_device_pool_bytes. The memory of the pool then
    // comes from the system before the first kernel opens the pool, and a later declaration changes nothing
    const int declared = platform_device_pool_declared(3ULL * PLATFORM_DEVICE_POOL_BYTES);
    const int stored = platform_device_storage_taken();
    const int declared_late = platform_device_pool_declared(4ULL * PLATFORM_DEVICE_POOL_BYTES);
    void *record_cell = EMBED_NULL;
    const int record_taken =
        platform_device_room_taken(EMBED_SIZEOF(DeviceTestRecord), DEVICE_TEST_PLACE, 1, &record_cell);
    DeviceTestRecord *const device_record = (DeviceTestRecord *)record_cell;
    DeviceTestRecord record;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &record, .bytes = EMBED_SIZEOF(record), .val = 0);
    int ran = 0;
    if (record_taken)
    {
        PLATFORM_DEVICE_LAUNCH(device_test_opened, 1, 1, 0u, device_record);
        PLATFORM_DEVICE_LAUNCH(device_test_written, DEVICE_TEST_BLOCKS, DEVICE_TEST_BLOCK_THREADS, 0u, device_record);
        PLATFORM_DEVICE_LAUNCH(device_test_read, 1, 1, 0u, device_record);
        ran = platform_device_waited() && platform_device_crossed_out(&record, device_record, EMBED_SIZEOF(record));
    }
    unsigned int crossed = 0u;
    const unsigned int crossing_agrees = device_test_crossing(&crossed);
    unsigned int movable_crossed = 0u;
    unsigned int working_agrees = 0u;
    const unsigned int movable_crossing_agrees = device_test_movable_crossing(&movable_crossed, &working_agrees);
    // a take from the host past every byte of the pool, which the platform refuses and notes on the error stream
    void *past = EMBED_NULL;
    const unsigned int past_refused =
        (unsigned int)((platform_device_room_taken(1ULL << 40u, DEVICE_TEST_PLACE, 1, &past) == 0) &&
                       (past == EMBED_NULL));
    platform_device_given(record_cell, DEVICE_TEST_PLACE);
    unsigned int failed = device_test_check((unsigned int)hooked, "the hook of the test is in place for the close");
    failed += device_test_check((unsigned int)stored, "the memory of the pool comes from the system");
    failed += device_test_check((unsigned int)(declared && (record.before > 2ULL * PLATFORM_DEVICE_POOL_BYTES)),
                                "the pool holds the bytes that the process declares, past device_pool_bytes");
    failed += device_test_check((unsigned int)(declared_late == 0), "a declaration after the take is refused");
    failed += device_test_check((unsigned int)record_taken, "the host takes a cell of the pool for the record");
    failed += device_test_check((unsigned int)ran, "the three kernels ran and the record crossed out");
    failed += device_test_check(record.opened, "the pool of the device is placed");
    failed += device_test_check(record.opened_again, "a second open answers that the pool is placed");
    failed += device_test_check(record.taken, "a temporary cell of 1 MiB comes from the pool");
    failed += device_test_check(record.bytes_agree, "each byte a grid wrote through the cell reads back");
    failed += device_test_check(record.given_back, "the give back leaves the pool the bytes it had");
    failed += device_test_check(record.movable_taken, "a movable cell comes from the pool");
    failed += device_test_check(record.movable_agrees, "the bytes written through the handle read back");
    failed += device_test_check(record.persistent_back, "a persistent take and give leave the pool as it was");
    failed += device_test_check(record.refused, "a take past the bytes of the pool is refused");
    failed += device_test_check(crossed, "40 MiB cross in, a fill and a device copy run, and 40 MiB cross out");
    failed += device_test_check(crossing_agrees, "every byte that crosses out is the byte that the host predicts");
    failed += device_test_check(movable_crossed,
                                "40 MiB cross into a movable cell, a fill runs, the cell grows, and it crosses out");
    failed += device_test_check(movable_crossing_agrees,
                                "the grown movable cell keeps every byte, holds 0 past them, and refuses a span past "
                                "its end");
    failed += device_test_check(working_agrees,
                                "a movable cell copies out into a cell of the device, and a span copies back in");
    failed += device_test_check(past_refused, "a take from the host past the bytes of the pool is refused");
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  platform device test: 21 checks before the close, ");
    mmgr_line_decimal(output_line, failed, 1u);
    mmgr_line_put(output_line, " failed\n");
    platform_line_out_ended();
    return (failed == 0u) ? 0 : 1;
}
