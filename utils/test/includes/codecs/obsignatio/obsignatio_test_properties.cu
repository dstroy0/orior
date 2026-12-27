// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// obsignatio_test_properties.cu: every length, bit flips, determinism, errors and the seal
#include "../../../../../includes/platform/platform.h"
#include "../../../../../includes/platform/platform_device.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "obsignatio_test_internal.h"

#if (defined(__CUDACC__))

void test_every_length(const TestVectors *vectors, const unsigned char *pattern, const unsigned char *device_pattern,
                       const unsigned char *context_key, unsigned char *device_signum, TestResults *results)
{
    for (unsigned long long length = 0ULL; length <= vectors->longest; length += 1ULL)
    {
        for (unsigned int mode = 0u; mode < 3u; mode += 1u)
        {
            const unsigned char *const key = test_mode_key(test_modes[mode], vectors, context_key);
            unsigned char host[OBSIGNATIO_SIGNUM_BYTES];
            unsigned char device[OBSIGNATIO_SIGNUM_BYTES];
            EMBED_CALL(memor.set, MemoriaCfg, .dst = device, .bytes = EMBED_SIZEOF(device), .val = 0);
            const int ran =
                (test_signum(pattern, length, key, test_modes[mode], host, OBSIGNATIO_SIGNUM_BYTES) == 0L) &&
                (test_many(device_pattern, 1ULL, length, length, key, test_modes[mode], device_signum) == 0L) &&
                (platform_device_crossed_out(device, device_signum, OBSIGNATIO_SIGNUM_BYTES));
            test_count(results, ran && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = host, .other = device,
                                                   .bytes = OBSIGNATIO_SIGNUM_BYTES) == 0));
        }
    }
}

PLATFORM_DEVICE_KERNEL(test_flip_kernel, const unsigned char *pattern, unsigned long long length,
                       unsigned long long first_flip, unsigned long long flips, unsigned char *out)
#if defined(__CUDACC__)
{
    const unsigned long long jump = (unsigned long long)gridDim.x * blockDim.x;
    for (unsigned long long index = ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x;
         index < (flips * length); index += jump)
    {
        const unsigned long long byte = index % length;
        const unsigned long long flip = first_flip + (index / length);
        // a bit index below 8 selects one bit of a byte
        const unsigned char mask = (unsigned char)(1u << (unsigned int)(flip % TEST_BYTE_BITS));
        // the flipped byte is a byte XOR a one-bit mask, still below 256
        out[index] = (unsigned char)(pattern[byte] ^ ((byte == (flip / TEST_BYTE_BITS)) ? mask : 0u));
    }
}
#endif

static int test_signum_order(const void *left, const void *right)
{
    return EMBED_CALL(memor.cmp, MemoriaCfg, .src = left, .other = right, .bytes = OBSIGNATIO_SIGNUM_BYTES);
}

void test_bit_flips(const TestVectors *vectors, const unsigned char *device_pattern, TestResults *results)
{
    for (unsigned int index = 0u; index < vectors->count; index += 1u)
    {
        const TestCase *const one = &vectors->cases[index];
        const unsigned long long flips = one->length * TEST_BYTE_BITS;
        if (flips == 0ULL)
        {
            continue;
        }
        unsigned char *const signa =
            (unsigned char *)platform_cell_taken((embed_word)((flips + 1ULL) * OBSIGNATIO_SIGNUM_BYTES),
                                                 platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        unsigned char *device_flipped = EMBED_NULL;
        unsigned char *device_signa = EMBED_NULL;
        int ready = (signa != EMBED_NULL) &&
                    (platform_device_room_taken((embed_word)(TEST_FLIP_BATCH * one->length),
                                                platform_place_g_program_owner, 1, (void **)&device_flipped)) &&
                    (platform_device_room_taken((embed_word)(TEST_FLIP_BATCH * OBSIGNATIO_SIGNUM_BYTES),
                                                platform_place_g_program_owner, 1, (void **)&device_signa));
        for (unsigned long long first = 0ULL; ready && (first < flips); first += TEST_FLIP_BATCH)
        {
            const unsigned long long batch = ((flips - first) < TEST_FLIP_BATCH) ? (flips - first) : TEST_FLIP_BATCH;
            PLATFORM_DEVICE_LAUNCH(test_flip_kernel, TEST_PATTERN_PERIOD, TEST_PATTERN_PERIOD, 0u, device_pattern,
                                   one->length, first, batch, device_flipped);
            ready = (platform_device_waited()) &&
                    (test_many(device_flipped, batch, one->length, one->length, EMBED_NULL, OBSIGNATIO_MODE_HASH,
                               device_signa) == 0L) &&
                    (platform_device_crossed_out(&signa[first * OBSIGNATIO_SIGNUM_BYTES], device_signa,
                                                 (embed_word)(batch * OBSIGNATIO_SIGNUM_BYTES)));
        }
        for (unsigned long long flip = 0ULL; flip < flips; flip += 1ULL)
        {
            test_count(results,
                       ready && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &signa[flip * OBSIGNATIO_SIGNUM_BYTES],
                                            .other = one->hash, .bytes = OBSIGNATIO_SIGNUM_BYTES) != 0));
        }
        int distinct = ready;
        if (ready)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &signa[flips * OBSIGNATIO_SIGNUM_BYTES], .src = one->hash,
                       .bytes = OBSIGNATIO_SIGNUM_BYTES);
            {
                // the sort of MMgr, a merge through a temporary cell of every element
                void *const sort_scratch =
                    platform_cell_taken((unsigned long long)((embed_word)(flips + 1ULL)) * (OBSIGNATIO_SIGNUM_BYTES),
                                        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
                if (sort_scratch == EMBED_NULL)
                {
                    platform_terminal_write(1, "the pool refused the cell of a sort\n", 36ULL);
                    platform_process_ended(1);
                }
                (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = signa, .bytes = OBSIGNATIO_SIGNUM_BYTES,
                                 .scratch = sort_scratch, .count = (embed_word)(flips + 1ULL),
                                 .order = test_signum_order);
                platform_cell_released(sort_scratch, platform_place_g_program_owner);
            }
            for (unsigned long long at = 1ULL; at <= flips; at += 1ULL)
            {
                distinct =
                    distinct &&
                    (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &signa[(at - 1ULL) * OBSIGNATIO_SIGNUM_BYTES],
                                .other = &signa[at * OBSIGNATIO_SIGNUM_BYTES], .bytes = OBSIGNATIO_SIGNUM_BYTES) != 0);
            }
        }
        test_count(results, distinct);
        platform_device_given(device_signa, platform_place_g_program_owner);
        platform_device_given(device_flipped, platform_place_g_program_owner);
        platform_cell_released(signa, platform_place_g_program_owner);
    }
}

void test_determinism(const TestVectors *vectors, const unsigned char *device_pattern, TestResults *results)
{
    const unsigned long long length = vectors->longest - TEST_PATTERN_PERIOD;
    const embed_word bytes = (embed_word)(TEST_PATTERN_PERIOD * OBSIGNATIO_SIGNUM_BYTES);
    unsigned char *const first =
        (unsigned char *)platform_cell_taken(bytes, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned char *const second =
        (unsigned char *)platform_cell_taken(bytes, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned char *device_signa = EMBED_NULL;
    const int ran = (first != EMBED_NULL) && (second != EMBED_NULL) && (vectors->longest > TEST_PATTERN_PERIOD) &&
                    (platform_device_room_taken(bytes, platform_place_g_program_owner, 1, (void **)&device_signa)) &&
                    (test_many(device_pattern, TEST_PATTERN_PERIOD, length, 1ULL, EMBED_NULL, OBSIGNATIO_MODE_HASH,
                               device_signa) == 0L) &&
                    (platform_device_crossed_out(first, device_signa, bytes)) &&
                    (platform_device_filled(device_signa, (unsigned char)(0), bytes)) &&
                    (test_many(device_pattern, TEST_PATTERN_PERIOD, length, 1ULL, EMBED_NULL, OBSIGNATIO_MODE_HASH,
                               device_signa) == 0L) &&
                    (platform_device_crossed_out(second, device_signa, bytes));
    test_count(results, ran && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = first, .other = second, .bytes = bytes) == 0));
    int windows_differ = ran;
    for (unsigned long long window = 1ULL; ran && (window < TEST_PATTERN_PERIOD); window += 1ULL)
    {
        windows_differ =
            windows_differ &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &first[(window - 1ULL) * OBSIGNATIO_SIGNUM_BYTES],
                        .other = &first[window * OBSIGNATIO_SIGNUM_BYTES], .bytes = OBSIGNATIO_SIGNUM_BYTES) != 0);
    }
    test_count(results, windows_differ);
    platform_device_given(device_signa, platform_place_g_program_owner);
    platform_cell_released(second, platform_place_g_program_owner);
    platform_cell_released(first, platform_place_g_program_owner);
}

static int test_error_signum(const ObsignatioSignumRequest *request, const unsigned char *out_before,
                             const unsigned char *out)
{
    const long status = obsignatio_signum(request);
    const int untouched = (out == EMBED_NULL) || (EMBED_CALL(memor.cmp, MemoriaCfg, .src = out, .other = out_before,
                                                             .bytes = OBSIGNATIO_SIGNUM_BYTES) == 0);
    const int raised =
        (request == EMBED_NULL) || (request->error == EMBED_NULL) ||
        ((request->error->type == ENGINE_ERROR_REQUEST) && (request->error->module == ENGINE_MODULE_OBSIGNATIO));
    return (status == OBSIGNATIO_ERROR) && untouched && raised;
}

static int test_error_many(const ObsignatioManyRequest *request, const unsigned char *device_signa,
                           const unsigned char *signa_before)
{
    const long status = obsignatio_many(request);
    unsigned char after[OBSIGNATIO_SIGNUM_BYTES];
    const int read = platform_device_crossed_out(after, device_signa, OBSIGNATIO_SIGNUM_BYTES);
    const int raised =
        (request == EMBED_NULL) || (request->error == EMBED_NULL) ||
        ((request->error->type == ENGINE_ERROR_REQUEST) && (request->error->module == ENGINE_MODULE_OBSIGNATIO));
    return (status == OBSIGNATIO_ERROR) && read &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = after, .other = signa_before, .bytes = OBSIGNATIO_SIGNUM_BYTES) ==
            0) &&
           raised;
}

void test_fail_closed(const TestVectors *vectors, const unsigned char *pattern, const unsigned char *device_pattern,
                      unsigned char *device_signum, TestResults *results)
{
    unsigned char before[OBSIGNATIO_SIGNUM_BYTES];
    unsigned char out[OBSIGNATIO_SIGNUM_BYTES];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = before, .bytes = EMBED_SIZEOF(before), .val = 0xA5);
    const unsigned char *const key = vectors->key;
    EngineError error;
    const ObsignatioSignumRequest signum_cases[] = {
        {EMBED_NULL, 1ULL, EMBED_NULL, OBSIGNATIO_MODE_HASH, out, OBSIGNATIO_SIGNUM_BYTES, &error},
        {pattern, 1ULL, EMBED_NULL, OBSIGNATIO_MODE_HASH, EMBED_NULL, OBSIGNATIO_SIGNUM_BYTES, &error},
        {pattern, 1ULL, EMBED_NULL, 1u, out, OBSIGNATIO_SIGNUM_BYTES, &error},
        {pattern, 1ULL, key, OBSIGNATIO_MODE_KEYED | OBSIGNATIO_MODE_MATERIAL, out, OBSIGNATIO_SIGNUM_BYTES, &error},
        {pattern, 1ULL, EMBED_NULL, OBSIGNATIO_MODE_KEYED, out, OBSIGNATIO_SIGNUM_BYTES, &error},
        {pattern, 1ULL, EMBED_NULL, OBSIGNATIO_MODE_MATERIAL, out, OBSIGNATIO_SIGNUM_BYTES, &error},
        {pattern, 1ULL, key, OBSIGNATIO_MODE_HASH, out, OBSIGNATIO_SIGNUM_BYTES, &error},
        {pattern, 1ULL, key, OBSIGNATIO_MODE_CONTEXT, out, OBSIGNATIO_SIGNUM_BYTES, &error},
    };
    for (unsigned int index = 0u; index < (unsigned int)(EMBED_SIZEOF(signum_cases) / EMBED_SIZEOF(signum_cases[0]));
         index += 1u)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = before, .bytes = EMBED_SIZEOF(out));
        test_count(results, test_error_signum(&signum_cases[index], before, out));
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = before, .bytes = EMBED_SIZEOF(out));
    const ObsignatioSignumRequest unfinished = {
        pattern, 1ULL, EMBED_NULL, OBSIGNATIO_MODE_HASH, out, OBSIGNATIO_SIGNUM_BYTES, EMBED_NULL};
    test_count(results, test_error_signum(&unfinished, before, out));
    test_count(results, obsignatio_signum(EMBED_NULL) == OBSIGNATIO_ERROR);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const ObsignatioSignumRequest empty = {
        EMBED_NULL, 0ULL, EMBED_NULL, OBSIGNATIO_MODE_HASH, out, OBSIGNATIO_SIGNUM_BYTES, &error};
    test_count(results, (obsignatio_signum(&empty) == 0L) &&
                            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = out, .other = vectors->cases[0].hash,
                                        .bytes = EMBED_SIZEOF(out)) == 0) &&
                            (vectors->cases[0].length == 0ULL) && (error.type == ENGINE_ERROR_NONE));
    const int placed = platform_device_crossed_into(device_signum, before, EMBED_SIZEOF(before));
    const ObsignatioManyRequest many_cases[] = {
        {EMBED_NULL, 1ULL, 1ULL, 1ULL, EMBED_NULL, OBSIGNATIO_MODE_HASH, device_signum, &error},
        {device_pattern, 1ULL, 1ULL, 1ULL, EMBED_NULL, 1u, device_signum, &error},
        {device_pattern, 1ULL, 1ULL, 1ULL, EMBED_NULL, OBSIGNATIO_MODE_KEYED, device_signum, &error},
        {device_pattern, 1ULL, 1ULL, 1ULL, EMBED_NULL, OBSIGNATIO_MODE_MATERIAL, device_signum, &error},
        {device_pattern, 1ULL, 1ULL, 1ULL, key, OBSIGNATIO_MODE_HASH, device_signum, &error},
        {device_pattern, 1ULL, 1ULL, 1ULL, key, OBSIGNATIO_MODE_CONTEXT, device_signum, &error},
    };
    for (unsigned int index = 0u; index < (unsigned int)(EMBED_SIZEOF(many_cases) / EMBED_SIZEOF(many_cases[0]));
         index += 1u)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
        test_count(results, placed && test_error_many(&many_cases[index], device_signum, before));
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const ObsignatioManyRequest unsigned_out = {device_pattern,       1ULL,       1ULL,  1ULL, EMBED_NULL,
                                                OBSIGNATIO_MODE_HASH, EMBED_NULL, &error};
    test_count(results, (obsignatio_many(&unsigned_out) == OBSIGNATIO_ERROR) && (error.type == ENGINE_ERROR_REQUEST));
    test_count(results, obsignatio_many(EMBED_NULL) == OBSIGNATIO_ERROR);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const ObsignatioManyRequest nothing = {EMBED_NULL,           0ULL,       1ULL,  1ULL, EMBED_NULL,
                                           OBSIGNATIO_MODE_HASH, EMBED_NULL, &error};
    test_count(results, (obsignatio_many(&nothing) == 0L) && (error.type == ENGINE_ERROR_NONE));
}
#endif

void test_level_keys(TestResults *results)
{
    unsigned char keys[OBSIGNATIO_LEVELS][OBSIGNATIO_KEY_BYTES];
    const char *contexts[OBSIGNATIO_LEVELS];
    const char *const prefix = "obsignatio aeterna 2026-09-23 ";
    int derived = 1;
    for (unsigned int level = 0u; level < OBSIGNATIO_LEVELS; level += 1u)
    {
        EngineError error;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
        // a level below OBSIGNATIO_LEVELS is one of the enumerated levels
        const ObsignatioLevel named = (ObsignatioLevel)level;
        const char *const context = obsignatio_level_context(named);
        contexts[level] = context;
        unsigned char expected[OBSIGNATIO_KEY_BYTES];
        // the context's chars are hashed as the unsigned bytes they are stored as
        const int passed =
            (context != EMBED_NULL) &&
            (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = context, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = prefix, .ci = EMBED_FALSE)) &&
            (obsignatio_level_key(named, keys[level], &error) == 0L) &&
            (test_signum((const unsigned char *)context,
                         EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = context, .cap = PLATFORM_TEXT_TO_TERMINATOR),
                         EMBED_NULL, OBSIGNATIO_MODE_CONTEXT, expected, OBSIGNATIO_KEY_BYTES) == 0L) &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = expected, .other = keys[level], .bytes = OBSIGNATIO_KEY_BYTES) ==
             0);
        test_count(results, passed);
        derived = derived && passed;
    }
    int distinct = derived;
    for (unsigned int left = 0u; derived && (left < OBSIGNATIO_LEVELS); left += 1u)
    {
        for (unsigned int right = left + 1u; right < OBSIGNATIO_LEVELS; right += 1u)
        {
            distinct = distinct &&
                       (EMBED_CALL(memor.cmp, MemoriaCfg, .src = keys[left], .other = keys[right],
                                   .bytes = OBSIGNATIO_KEY_BYTES) != 0) &&
                       (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = contexts[left],
                                    .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = contexts[right], .ci = EMBED_FALSE));
        }
    }
    test_count(results, distinct);
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    unsigned char key[OBSIGNATIO_KEY_BYTES];
    test_count(results, (obsignatio_level_context(OBSIGNATIO_LEVELS) == EMBED_NULL) &&
                            (obsignatio_level_key(OBSIGNATIO_LEVELS, key, &error) == OBSIGNATIO_ERROR) &&
                            (error.type == ENGINE_ERROR_REQUEST) && (error.module == ENGINE_MODULE_OBSIGNATIO));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    test_count(results, (obsignatio_level_key(OBSIGNATIO_LEVEL_ROW, EMBED_NULL, &error) == OBSIGNATIO_ERROR) &&
                            (error.type == ENGINE_ERROR_REQUEST));
    test_count(results, obsignatio_level_key(OBSIGNATIO_LEVEL_ROW, key, EMBED_NULL) == OBSIGNATIO_ERROR);
}

void test_seal(const unsigned char *pattern, TestResults *results)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    unsigned char file_key[OBSIGNATIO_KEY_BYTES];
    const int keyed = obsignatio_level_key(OBSIGNATIO_LEVEL_FILE, file_key, &error) == 0L;
    test_count(results, keyed);
    const unsigned long long lengths[4] = {0ULL, 1ULL, 64ULL, 1500ULL};
    for (unsigned int which = 0u; which < 4u; which += 1u)
    {
        unsigned char sealed[OBSIGNATIO_SIGNUM_BYTES];
        unsigned char expected[OBSIGNATIO_SIGNUM_BYTES];
        const ObsignatioSealRequest seal = {pattern, lengths[which], sealed, &error};
        const int passed = keyed && (obsignatio_seal(&seal) == 0L) &&
                           (test_signum(pattern, lengths[which], file_key, OBSIGNATIO_MODE_KEYED, expected,
                                        OBSIGNATIO_SIGNUM_BYTES) == 0L) &&
                           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = sealed, .other = expected,
                                       .bytes = OBSIGNATIO_SIGNUM_BYTES) == 0) &&
                           (obsignatio_seal_verify(&seal) == 1L);
        test_count(results, passed);
    }
    unsigned char message[64];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = message, .src = pattern, .bytes = EMBED_SIZEOF(message));
    unsigned char sealed[OBSIGNATIO_SIGNUM_BYTES];
    const ObsignatioSealRequest clean = {message, EMBED_SIZEOF(message), sealed, &error};
    const int sealed_clean = obsignatio_seal(&clean) == 0L;
    for (unsigned int bit = 0u; bit < (8u * EMBED_SIZEOF(message)); bit += 1u)
    {
        // one bit of the message flipped
        message[bit / 8u] = (unsigned char)(message[bit / 8u] ^ (1u << (bit % 8u)));
        test_count(results, sealed_clean && (obsignatio_seal_verify(&clean) == 0L));
        // the same bit flipped back
        message[bit / 8u] = (unsigned char)(message[bit / 8u] ^ (1u << (bit % 8u)));
    }
    for (unsigned int bit = 0u; bit < (8u * OBSIGNATIO_SIGNUM_BYTES); bit += 1u)
    {
        // one bit of the seal flipped
        sealed[bit / 8u] = (unsigned char)(sealed[bit / 8u] ^ (1u << (bit % 8u)));
        test_count(results, sealed_clean && (obsignatio_seal_verify(&clean) == 0L));
        // the same bit flipped back
        sealed[bit / 8u] = (unsigned char)(sealed[bit / 8u] ^ (1u << (bit % 8u)));
    }
    test_count(results, sealed_clean && (obsignatio_seal_verify(&clean) == 1L));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const ObsignatioSealRequest no_signum = {message, EMBED_SIZEOF(message), EMBED_NULL, &error};
    test_count(results, (obsignatio_seal(&no_signum) == OBSIGNATIO_ERROR) && (error.type == ENGINE_ERROR_REQUEST) &&
                            (error.module == ENGINE_MODULE_OBSIGNATIO));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    test_count(results,
               (obsignatio_seal_verify(&no_signum) == OBSIGNATIO_ERROR) && (error.type == ENGINE_ERROR_REQUEST));
    const ObsignatioSealRequest no_error = {message, EMBED_SIZEOF(message), sealed, EMBED_NULL};
    test_count(results, (obsignatio_seal(&no_error) == OBSIGNATIO_ERROR) &&
                            (obsignatio_seal_verify(&no_error) == OBSIGNATIO_ERROR));
    test_count(results, obsignatio_seal(EMBED_NULL) == OBSIGNATIO_ERROR);
}
