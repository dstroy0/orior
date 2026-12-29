// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// entropy_history_host_test.c: the host body of the entropy history, with no device. It projects the seeded volume of
// entropy_history_case.h. The history and the cloud must equal the count of the host, the count that the device test
// holds the device body to. A voxel whose flips break parity must fail the projection, and so must a request with no
// volume.
//
//     utils/test/includes/compute/instrument/entropy_history/entropy_history_host_test.sh
#include "../../../../../../includes/compute/instrument/entropy_history/entropy_history_internal.h"
#include "entropy_history_case.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"

static const unsigned long long s_pool_bytes = 1ULL << 26u;

unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return s_pool_bytes;
}

typedef struct
{
    unsigned int checks;
    unsigned int failed;
} EntropyHostTestCtx;

static EntropyHostTestCtx s_host_test;

static void entropy_host_check(int held, const char *what)
{
    s_host_test.checks += 1u;
    s_host_test.failed += (held != 0) ? 0u : 1u;
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, (held != 0) ? "  ok   " : "  FAIL ");
    mmgr_line_put(output_line, what);
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

// the request of the case's volume into the history of the body
static long entropy_host_projected(EntropyTestCase *one, EngineHistory *history, EngineError *error,
                                   unsigned long long *broken)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = error, .bytes = EMBED_SIZEOF(*error), .val = 0u);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = history, .bytes = EMBED_SIZEOF(*history), .val = 0u);
    history->history = one->history[0];
    history->cloud = one->cloud[0];
    EntropyHistoryProjectRequest request;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &request, .bytes = EMBED_SIZEOF(request), .val = 0u);
    request.volume = one->volume;
    request.extent[0] = ENTROPY_TEST_FRAMES;
    request.extent[1] = ENTROPY_TEST_DEPTH;
    request.extent[2] = ENTROPY_TEST_HEIGHT;
    request.extent[3] = ENTROPY_TEST_WIDTH;
    request.history = history;
    request.place = (unsigned int)platform_place_g_program_owner;
    request.error = error;
    return entropy_history_project(&request, broken);
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    if (!platform_open(s_pool_bytes))
    {
        return 2;
    }
    const unsigned int place = platform_place_g_program_owner;
    EntropyTestCase *const one =
        (EntropyTestCase *)platform_cell_cleared(1ULL, EMBED_SIZEOF(EntropyTestCase), place, PLATFORM_TIER_TEMPORARY);
    if (one == EMBED_NULL)
    {
        return 2;
    }
    entropy_test_drawn_volume(one);
    entropy_test_counted(one);
    EngineHistory history;
    EngineError error;
    unsigned long long broken = 1ULL;
    entropy_host_check(entropy_host_projected(one, &history, &error, &broken) == 0L,
                       "the host body projects the volume");
    entropy_host_check((broken == 0ULL) && (history.windows == ENTROPY_TEST_WINDOWS),
                       "the parity of each voxel holds over its windows");
    entropy_host_check(EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->history[0], .other = one->history[1],
                                  .bytes = EMBED_SIZEOF(one->history[0])) == 0,
                       "the history of the host body is the count of the host");
    entropy_host_check(EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->cloud[0], .other = one->cloud[1],
                                  .bytes = EMBED_SIZEOF(one->cloud[0])) == 0,
                       "the cloud of the host body is the count of the host");
    entropy_host_check((history.extent[0] == ENTROPY_TEST_FRAMES) && (history.extent[3] == ENTROPY_TEST_WIDTH) &&
                           (history.payload_crc != 0ULL) && (history.cloud_crc != 0ULL),
                       "the close writes the extent and the CRC of the history and of the cloud");
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the CRC of the history 0x");
        mmgr_line_hex(output_line, history.payload_crc, 16u);
        mmgr_line_put(output_line, ", of the cloud 0x");
        mmgr_line_hex(output_line, history.cloud_crc, 16u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    // The body counts every flip, and so no volume breaks the parity of a voxel. The close takes the count of the
    // breaks, and a count of 1 reaches its check
    EntropyHistoryProjectRequest request;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &request, .bytes = EMBED_SIZEOF(request), .val = 0u);
    request.history = &history;
    request.place = (unsigned int)platform_place_g_program_owner;
    request.error = &error;
    request.extent[0] = ENTROPY_TEST_FRAMES;
    request.extent[1] = 1ULL;
    request.extent[2] = 1ULL;
    request.extent[3] = 1ULL;
    entropy_host_check(entropy_history_project(&request, &broken) == ENTROPY_HISTORY_ERROR,
                       "a request with no volume fails");
    request.volume = one->volume;
    request.extent[0] = 1ULL;
    entropy_host_check(entropy_history_project(&request, &broken) == ENTROPY_HISTORY_ERROR,
                       "a volume of one frame fails, since it has no transition");
    request.extent[0] = ENTROPY_TEST_FRAMES;
    request.extent[2] = 0ULL;
    entropy_host_check(entropy_history_project(&request, &broken) == ENTROPY_HISTORY_ERROR,
                       "a volume of no voxel fails, since its report has no count to divide by");
    request.extent[2] = 1ULL;
    entropy_host_check(entropy_history_ended(&request, ENTROPY_TEST_WINDOWS, 1, 1ULL) == ENTROPY_HISTORY_ERROR,
                       "a projection with a broken voxel fails at its close");

    platform_cell_released(one, place);
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  entropy history host test: ");
    mmgr_line_decimal(output_line, s_host_test.checks, 1u);
    mmgr_line_put(output_line, " checks, ");
    mmgr_line_decimal(output_line, s_host_test.failed, 1u);
    mmgr_line_put(output_line, " failed\n");
    platform_line_out_ended();
    return (s_host_test.failed == 0u) ? 0 : 1;
}
