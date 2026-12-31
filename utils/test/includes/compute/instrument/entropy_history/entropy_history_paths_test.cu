// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// entropy_history_paths_test.cu: the path of the entropy history on the device, with the engine linked into the
// program. The test draws a seeded volume and projects its history. The history and the cloud must equal the history
// and the cloud that the host counts flip by flip. The signum of both must equal the signum of the device path
#include "codecs/obsignatio/obsignatio.h"
#include "../../../../../../includes/compute/instrument/entropy_history/entropy_history.h"
#include "platform/platform.h"
#include "platform/platform_device.h"
#include "../../../../../../src/cu/engine/engine.h"
#include "entropy_history_case.h"

#include "memoria_operor/memoria_operor.h"

// the pool of the test, for its volume and its history
extern "C" unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 26u;
}
// the count of the checks, and one check, printed as it passes or fails
static unsigned int s_checks = 0u;

static unsigned int entropy_test_check(int held, const char *what)
{
    s_checks += 1u;
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, (held != 0) ? "  ok   " : "  FAIL ");
    mmgr_line_put(output_line, what);
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
    return (held != 0) ? 0u : 1u;
}

// the first 8 bytes of the signum of `count` bytes as a word, little end first, or 0 where the signum errors
static unsigned long long entropy_test_signum(const void *bytes, unsigned long long count)
{
    unsigned char signum[OBSIGNATIO_SIGNUM_BYTES];
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    // Explicit cast reads the history as the bytes that the signum reads
    const ObsignatioSignumRequest request = {
        (const unsigned char *)bytes, count, EMBED_NULL, OBSIGNATIO_MODE_HASH, signum, OBSIGNATIO_SIGNUM_BYTES, &error};
    if ((count == 0ULL) || (obsignatio_signum(&request) != 0L))
    {
        return 0ULL;
    }
    unsigned long long word = 0ULL;
    for (unsigned int at = 0u; at < 8u; at++)
    {
        word |= (unsigned long long)signum[at] << (8u * at);
    }
    return word;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    // the first word of the signum of the history and the cloud of the device, the answer of the device path
    static const unsigned long long SIGNUM = 0x7f631766f71e8cf0ULL;
    const unsigned int place = platform_place_g_program_owner;
    EntropyTestCase *const one =
        (EntropyTestCase *)platform_cell_taken(EMBED_SIZEOF(EntropyTestCase), place, PLATFORM_TIER_TEMPORARY);
    if (one == EMBED_NULL)
    {
        return 1;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = one, .bytes = EMBED_SIZEOF(*one), .val = 0);
    entropy_test_drawn_volume(one);
    entropy_test_counted(one);
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    EngineHistory history;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &history, .bytes = EMBED_SIZEOF(history), .val = 0);
    history.history = one->history[0];
    history.cloud = one->cloud[0];
    EntropyHistoryProjectRequest request;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &request, .bytes = EMBED_SIZEOF(request), .val = 0);
    request.volume = one->volume;
    request.extent[0] = ENTROPY_TEST_FRAMES;
    request.extent[1] = ENTROPY_TEST_DEPTH;
    request.extent[2] = ENTROPY_TEST_HEIGHT;
    request.extent[3] = ENTROPY_TEST_WIDTH;
    request.history = &history;
    request.place = (unsigned int)platform_place_g_program_owner;
    request.error = &error;
    unsigned long long broken = 1ULL;
    int devices = 0;
    unsigned int failed = entropy_test_check(platform_device_counted(&devices) && (devices >= 1), "a device answers");
    failed +=
        entropy_test_check(entropy_history_project(&request, &broken) == 0L, "the entropy history projects the volume");
    failed += entropy_test_check((broken == 0ULL) && (history.windows == ENTROPY_TEST_WINDOWS),
                                 "the parity of each voxel holds over its windows");
    failed += entropy_test_check(EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->history[0], .other = one->history[1],
                                            .bytes = EMBED_SIZEOF(one->history[0])) == 0,
                                 "the history of the device is the history of the host");
    failed += entropy_test_check(EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->cloud[0], .other = one->cloud[1],
                                            .bytes = EMBED_SIZEOF(one->cloud[0])) == 0,
                                 "the cloud of the device is the cloud of the host");
    const unsigned long long word =
        entropy_test_signum(one->history[0], EMBED_SIZEOF(one->history) + EMBED_SIZEOF(one->cloud));
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the history and the cloud: signum 0x");
        mmgr_line_hex(output_line, word, 16u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    failed += entropy_test_check((word != 0ULL) && (word == SIGNUM),
                                 "the history and the cloud are the answer of the device path");
    platform_cell_released(one, place);
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  entropy history paths test: ");
    mmgr_line_decimal(output_line, s_checks, 1u);
    mmgr_line_put(output_line, " checks, ");
    mmgr_line_decimal(output_line, failed, 1u);
    mmgr_line_put(output_line, " failed\n");
    platform_line_out_ended();
    return (failed == 0u) ? 0 : 1;
}
