// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// obsignatio_test_main.cu: device errors, staging, the report and main
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../includes/platform/platform_device.h"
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
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = sizeof(error), .val = 0);
    const ObsignatioManyRequest many = {bytes, 1ull, 1ull, 1ull, NULL, OBSIGNATIO_MODE_HASH, signa, &error};
    test_count(results, (obsignatio_many(&many) == OBSIGNATIO_ERROR) && (error.type == ENGINE_ERROR_RESOURCE) &&
                            (error.module == ENGINE_MODULE_OBSIGNATIO));
    test_count(results, obsignatio_many(NULL) == OBSIGNATIO_ERROR);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = sizeof(error), .val = 0);
    const unsigned long long offsets[2] = {0ull, 0ull};
    const ObsignatioBitsRequest bits = {NULL, offsets, 1ull, 0ull, NULL, OBSIGNATIO_MODE_HASH, signa, &error};
    test_count(results, (obsignatio_bits(&bits) == OBSIGNATIO_ERROR) && (error.type == ENGINE_ERROR_RESOURCE) &&
                            (error.module == ENGINE_MODULE_OBSIGNATIO));
    test_count(results, obsignatio_bits(NULL) == OBSIGNATIO_ERROR);
}
#endif

static int test_staged(VerbaLinea *line, const char *text, unsigned int columns)
{
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    char *const staged = (char *)platform_cell_cleared((length / 8u) + 1u, 8u, platform_place_g_program_owner, 0);
    if (staged == NULL)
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
        (count * TEST_REPORT_ROW) + 1ull;
    VerbaLinea line = {(char *)platform_cell_taken((size_t)capacity, platform_place_g_program_owner, 0), capacity,
                       0ull};
    if (line.out == NULL)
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
        if (results->failures != 0ull)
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
                                sizeof("  usage: obsignatio_test <test_vectors.json>\n") - 1ULL);
        return 2;
    }
    TestVectors vectors;
    if (test_vectors_load(argv[1], &vectors) == 0)
    {
        platform_terminal_write(1, "  the test vectors could not be read\n",
                                sizeof("  the test vectors could not be read\n") - 1ULL);
        return 2;
    }
    unsigned char *const pattern =
        (unsigned char *)platform_cell_taken((size_t)vectors.longest + 1u, platform_place_g_program_owner, 0);
    unsigned char context_key[OBSIGNATIO_KEY_BYTES];
#if defined(__CUDACC__)
    unsigned char *device_pattern = NULL;
    unsigned char *device_signum = NULL;
    const int ready = (pattern != NULL) &&
                      (platform_device_room_taken((size_t)vectors.longest + 1u, platform_place_g_program_owner, 1,
                                                  (void **)&device_pattern)) &&
                      (platform_device_room_taken(OBSIGNATIO_SIGNUM_BYTES, platform_place_g_program_owner, 1,
                                                  (void **)&device_signum));
#else
    const int ready = pattern != NULL;
#endif
    if (ready == 0)
    {
        platform_terminal_write(1, "  the test could not place its pattern\n",
                                sizeof("  the test could not place its pattern\n") - 1ULL);
        return 2;
    }
    for (unsigned long long byte = 0ull; byte <= vectors.longest; byte += 1ull)
    {
        // a byte index taken modulo 251 lies below 256
        pattern[byte] = (unsigned char)(byte % TEST_PATTERN_PERIOD);
    }
#if defined(__CUDACC__)
    const int copied = platform_device_crossed_into(device_pattern, pattern, (size_t)vectors.longest + 1u);
#else
    const int copied = 1;
#endif
    const int placed = copied && (test_signum((const unsigned char *)vectors.context,
                                              EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = vectors.context,
                                                         .cap = PLATFORM_TEXT_TO_TERMINATOR),
                                              NULL, OBSIGNATIO_MODE_CONTEXT, context_key, OBSIGNATIO_KEY_BYTES) == 0L);
    if (placed == 0)
    {
        platform_terminal_write(1, "  the test could not place its pattern or context key\n",
                                sizeof("  the test could not place its pattern or context key\n") - 1ULL);
        return 2;
    }
#if defined(__CUDACC__)
    TestResults tallies[] = {{"host vectors", 0ull, 0ull, 0ull},
                             {"device vectors", 0ull, 0ull, 0ull},
                             {"device context", 0ull, 0ull, 0ull},
                             {"every length", 0ull, 0ull, 0ull},
                             {"bit flips", 0ull, 0ull, 0ull},
                             {"determinism", 0ull, 0ull, 0ull},
                             {"fail closed", 0ull, 0ull, 0ull},
                             {"level keys", 0ull, 0ull, 0ull},
                             {"lanes reference", 0ull, 0ull, 0ull},
                             {"lanes locality", 0ull, 0ull, 0ull},
                             {"lanes closed", 0ull, 0ull, 0ull},
                             {"bits reference", 0ull, 0ull, 0ull},
                             {"bits locality", 0ull, 0ull, 0ull},
                             {"bits closed", 0ull, 0ull, 0ull},
                             {"seal", 0ull, 0ull, 0ull}};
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
    TestResults tallies[] = {{"host vectors", 0ull, 0ull, 0ull},
                             {"level keys", 0ull, 0ull, 0ull},
                             {"seal", 0ull, 0ull, 0ull},
                             {"device errored", 0ull, 0ull, 0ull}};
    test_host_vectors(&vectors, pattern, context_key, &tallies[0]);
    test_level_keys(&tallies[1]);
    test_seal(pattern, &tallies[2]);
    test_device_error(&tallies[3]);
#endif
    const unsigned int count = (unsigned int)(sizeof(tallies) / sizeof(tallies[0]));
    const int reported = test_report(tallies, count, argv[1]);
    unsigned long long failures = (reported != 0) ? 0ull : 1ull;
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
    return (failures == 0ull) ? 0 : 1;
}
