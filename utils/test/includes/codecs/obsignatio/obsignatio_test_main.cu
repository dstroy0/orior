// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// obsignatio_test_main.cu: device errors, staging, the report and main
#include "../../../../../includes/platform/platform.h"
#include "../../../../../includes/platform/platform_device.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "obsignatio_test_internal.h"

#if !(defined(__CUDACC__))
// with no device, a request for device memory errors as a resource the part lacks, and one with no error errors
static void test_device_error(TestResults *results)
{
    unsigned char bytes[OBSIGNATIO_SIGNUM_BYTES] = {0};
    unsigned char signa[OBSIGNATIO_SIGNUM_BYTES];
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const ObsignatioManyRequest many = {bytes, 1ULL, 1ULL, 1ULL, EMBED_NULL, OBSIGNATIO_MODE_HASH, signa, &error};
    test_count(results, (obsignatio_many(&many) == OBSIGNATIO_ERROR) && (error.type == ENGINE_ERROR_RESOURCE) &&
                            (error.module == ENGINE_MODULE_OBSIGNATIO));
    test_count(results, obsignatio_many(EMBED_NULL) == OBSIGNATIO_ERROR);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const unsigned long long offsets[2] = {0ULL, 0ULL};
    const ObsignatioBitsRequest bits = {EMBED_NULL,           offsets, 1ULL,  0ULL, EMBED_NULL,
                                        OBSIGNATIO_MODE_HASH, signa,   &error};
    test_count(results, (obsignatio_bits(&bits) == OBSIGNATIO_ERROR) && (error.type == ENGINE_ERROR_RESOURCE) &&
                            (error.module == ENGINE_MODULE_OBSIGNATIO));
    test_count(results, obsignatio_bits(EMBED_NULL) == OBSIGNATIO_ERROR);
}
#endif

static int test_staged(VerbaLinea *line, const char *text, unsigned int columns)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    char *const staged =
        (char *)platform_cell_cleared((length / 8u) + 1u, 8u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (staged == EMBED_NULL)
    {
        line->at = line->capacity;
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = staged, .src = text, .bytes = length);
    if (columns == 0u)
    {
        mmgr_line_put(line, staged);
    }
    else
    {
        mmgr_line_put_columns(line, staged, columns);
    }
    platform_cell_released(staged, platform_place_g_program_owner);
    return 1;
}

static int test_report(const TestResults *tallies, unsigned int count, const char *vectors_path)
{
    const unsigned long long capacity =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = "  obsignatio against \n", .cap = PLATFORM_TEXT_TO_TERMINATOR) +
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = vectors_path, .cap = PLATFORM_TEXT_TO_TERMINATOR) +
        (count * TEST_REPORT_ROW) + 1ULL;
    VerbaLinea line = {
        (char *)platform_cell_taken((embed_word)capacity, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY),
        capacity, 0ULL};
    if (line.out == EMBED_NULL)
    {
        return 0;
    }
    test_staged(&line, "  obsignatio against ", 0u);
    test_staged(&line, vectors_path, 0u);
    mmgr_line_ch(&line, '\n');
    for (unsigned int index = 0u; index < count; index += 1u)
    {
        const TestResults *const results = &tallies[index];
        test_staged(&line, "  ", 0u);
        test_staged(&line, results->name, TEST_NAME_COLUMNS);
        mmgr_line_decimal_columns(&line, results->cases, TEST_COUNT_COLUMNS);
        test_staged(&line, " cases, ", 0u);
        mmgr_line_decimal(&line, results->failures, 1u);
        test_staged(&line, " failed", 0u);
        if (results->failures != 0ULL)
        {
            test_staged(&line, ", first at case ", 0u);
            mmgr_line_decimal(&line, results->first_failure, 1u);
        }
        mmgr_line_ch(&line, '\n');
    }
    const int written = (mmgr_line_ok(&line) && (platform_line_out_put(line.out, mmgr_line_finish(&line)) == line.at));
    platform_cell_released(line.out, platform_place_g_program_owner);
    return written;
}

int program_main(int argc, char **argv)
{
    if (argc != 2)
    {
        platform_terminal_write(1, "  usage: obsignatio_test <test_vectors.json>\n",
                                EMBED_SIZEOF("  usage: obsignatio_test <test_vectors.json>\n") - 1ULL);
        return 2;
    }
    TestVectors vectors;
    if (test_vectors_load(argv[1], &vectors) == 0)
    {
        platform_terminal_write(1, "  the test vectors could not be read\n",
                                EMBED_SIZEOF("  the test vectors could not be read\n") - 1ULL);
        return 2;
    }
    unsigned char *const pattern = (unsigned char *)platform_cell_taken(
        (embed_word)vectors.longest + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned char context_key[OBSIGNATIO_KEY_BYTES];
#if defined(__CUDACC__)
    unsigned char *device_pattern = EMBED_NULL;
    unsigned char *device_signum = EMBED_NULL;
    const int ready = (pattern != EMBED_NULL) &&
                      (platform_device_room_taken((embed_word)vectors.longest + 1u, platform_place_g_program_owner, 1,
                                                  (void **)&device_pattern)) &&
                      (platform_device_room_taken(OBSIGNATIO_SIGNUM_BYTES, platform_place_g_program_owner, 1,
                                                  (void **)&device_signum));
#else
    const int ready = pattern != EMBED_NULL;
#endif
    if (ready == 0)
    {
        platform_terminal_write(1, "  the test could not place its pattern\n",
                                EMBED_SIZEOF("  the test could not place its pattern\n") - 1ULL);
        return 2;
    }
    for (unsigned long long byte = 0ULL; byte <= vectors.longest; byte += 1ULL)
    {
        // a byte index taken modulo 251 lies below 256
        pattern[byte] = (unsigned char)(byte % TEST_PATTERN_PERIOD);
    }
#if defined(__CUDACC__)
    const int copied = platform_device_crossed_into(device_pattern, pattern, (embed_word)vectors.longest + 1u);
#else
    const int copied = 1;
#endif
    const int placed =
        copied && (test_signum((const unsigned char *)vectors.context,
                               EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = vectors.context,
                                          .cap = PLATFORM_TEXT_TO_TERMINATOR),
                               EMBED_NULL, OBSIGNATIO_MODE_CONTEXT, context_key, OBSIGNATIO_KEY_BYTES) == 0L);
    if (placed == 0)
    {
        platform_terminal_write(1, "  the test could not place its pattern or context key\n",
                                EMBED_SIZEOF("  the test could not place its pattern or context key\n") - 1ULL);
        return 2;
    }
#if defined(__CUDACC__)
    TestResults tallies[] = {{"host vectors", 0ULL, 0ULL, 0ULL},
                             {"device vectors", 0ULL, 0ULL, 0ULL},
                             {"device context", 0ULL, 0ULL, 0ULL},
                             {"every length", 0ULL, 0ULL, 0ULL},
                             {"bit flips", 0ULL, 0ULL, 0ULL},
                             {"determinism", 0ULL, 0ULL, 0ULL},
                             {"fail closed", 0ULL, 0ULL, 0ULL},
                             {"level keys", 0ULL, 0ULL, 0ULL},
                             {"lanes reference", 0ULL, 0ULL, 0ULL},
                             {"lanes locality", 0ULL, 0ULL, 0ULL},
                             {"lanes closed", 0ULL, 0ULL, 0ULL},
                             {"bits reference", 0ULL, 0ULL, 0ULL},
                             {"bits locality", 0ULL, 0ULL, 0ULL},
                             {"bits closed", 0ULL, 0ULL, 0ULL},
                             {"seal", 0ULL, 0ULL, 0ULL}};
    test_host_vectors(&vectors, pattern, context_key, &tallies[0]);
    test_device_vectors(&vectors, pattern, context_key, &tallies[1]);
    test_device_context(&vectors, context_key, &tallies[2]);
    test_every_length(&vectors, pattern, device_pattern, context_key, device_signum, &tallies[3]);
    test_bit_flips(&vectors, device_pattern, &tallies[4]);
    test_determinism(&vectors, device_pattern, &tallies[5]);
    test_fail_closed(&vectors, pattern, device_pattern, device_signum, &tallies[6]);
    test_level_keys(&tallies[7]);
    test_lanes_reference(&tallies[8]);
    test_lanes_locality(&tallies[9]);
    test_lanes_closed(&tallies[10]);
    test_bits_reference(&vectors, &tallies[11]);
    test_bits_locality(&tallies[12]);
    test_bits_closed(&vectors, &tallies[13]);
    test_seal(pattern, &tallies[14]);
#else
    TestResults tallies[] = {{"host vectors", 0ULL, 0ULL, 0ULL},
                             {"level keys", 0ULL, 0ULL, 0ULL},
                             {"seal", 0ULL, 0ULL, 0ULL},
                             {"device errored", 0ULL, 0ULL, 0ULL}};
    test_host_vectors(&vectors, pattern, context_key, &tallies[0]);
    test_level_keys(&tallies[1]);
    test_seal(pattern, &tallies[2]);
    test_device_error(&tallies[3]);
#endif
    const unsigned int count = (unsigned int)(EMBED_SIZEOF(tallies) / EMBED_SIZEOF(tallies[0]));
    const int reported = test_report(tallies, count, argv[1]);
    unsigned long long failures = (reported != 0) ? 0ULL : 1ULL;
    for (unsigned int index = 0u; index < count; index += 1u)
    {
        failures += tallies[index].failures;
    }
#if defined(__CUDACC__)
    platform_device_given(device_signum, platform_place_g_program_owner);
    platform_device_given(device_pattern, platform_place_g_program_owner);
#endif
    platform_cell_released(pattern, platform_place_g_program_owner);
    test_vectors_release(&vectors);
    return (failures == 0ULL) ? 0 : 1;
}
