// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// entropy_history.c: what both bodies of the entropy history share, in C of the host. Every program of the history
// links it: the count of the windows, the check of a request, the close of a projection, and the report
#include "entropy_history_internal.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"

#include "codecs/crc/crc.h"

// the most voxels whose cloud a word holds, each at the largest density in both of its windows
#define ENTROPY_HISTORY_VOXELS_MAX (~0ULL / (ENTROPY_HISTORY_DENSITY_MAX * ENTROPY_HISTORY_DENSITY_MAX))

long entropy_history_windows(const unsigned long long extent[4], EngineError *error)
{
    if (error == EMBED_NULL)
    {
        return ENTROPY_HISTORY_ERROR;
    }
    if (!ENTROPY_HISTORY_CHECK(extent != EMBED_NULL, &extent, error, ENGINE_ERROR_REQUEST))
    {
        return ENTROPY_HISTORY_ERROR;
    }
    const unsigned long long frames = extent[0];
    if (!ENTROPY_HISTORY_CHECK(frames >= 2ULL, &extent[0], error, ENGINE_ERROR_REQUEST))
    {
        return ENTROPY_HISTORY_ERROR;
    }
    const unsigned long long windows = ((frames - 1ULL) + ENGINE_HISTORY_WINDOW - 1ULL) / ENGINE_HISTORY_WINDOW;
    // A volume of no voxel has no transition, and the report divides by the count of them. The bound of each axis comes
    // before its product, and thus no word overflows
    int bounded = windows <= ENGINE_HISTORY_WINDOWS_MAX;
    unsigned long long voxels = 1ULL;
    for (unsigned int axis = 1u; bounded && (axis < 4u); axis += 1u)
    {
        bounded = (extent[axis] != 0ULL) && (extent[axis] <= (ENTROPY_HISTORY_VOXELS_MAX / voxels));
        voxels = bounded ? (voxels * extent[axis]) : voxels;
    }
    return ENTROPY_HISTORY_CHECK(bounded, extent, error, ENGINE_ERROR_REQUEST) ? (long)windows : ENTROPY_HISTORY_ERROR;
}

long entropy_history_begun(const EntropyHistoryProjectRequest *request, const unsigned long long *broken)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL))
    {
        return ENTROPY_HISTORY_ERROR;
    }
    if (!ENTROPY_HISTORY_CHECK((request->history != EMBED_NULL) && (request->volume != EMBED_NULL) &&
                                   (broken != EMBED_NULL),
                               request, request->error, ENGINE_ERROR_REQUEST))
    {
        return ENTROPY_HISTORY_ERROR;
    }
    return entropy_history_windows(request->extent, request->error);
}

long entropy_history_ended(const EntropyHistoryProjectRequest *request, unsigned long long windows, int ok,
                           unsigned long long broken)
{
    if ((ok == 0) || !ENTROPY_HISTORY_CHECK(broken == 0ULL, &broken, request->error, ENGINE_ERROR_LOGIC))
    {
        return ENTROPY_HISTORY_ERROR;
    }
    EngineHistory *const history = request->history;
    const unsigned long long voxels = request->extent[1] * request->extent[2] * request->extent[3];
    for (unsigned long long one = 0ULL; one < windows; one += 1ULL)
    {
        for (unsigned long long other = 0ULL; other < one; other += 1ULL)
        {
            history->cloud[(embed_word)((one * windows) + other)] =
                history->cloud[(embed_word)((other * windows) + one)];
        }
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = history->extent, .src = request->extent,
               .bytes = EMBED_SIZEOF(history->extent));
    history->windows = windows;
    history->sample = request->sample;
    history->payload_crc = crc_words(CRC_TABLE, history->history, (embed_word)(windows * voxels));
    history->cloud_crc = crc_words(CRC_TABLE, history->cloud, (embed_word)(windows * windows));
    return 0L;
}

static void entropy_history_report_cloud(const EngineHistory *history)
{
    const unsigned long long windows = history->windows;
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(
            output_line,
            "    the cloud: each floor's quietest partner, the first floor its nulls are drawn from:\n      floor");
        platform_line_out_ended();
    }
    for (unsigned long long floor = 0ULL; floor < windows; floor += 1ULL)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, " ");
        mmgr_line_decimal_columns(output_line, floor, 2u);
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n      quiet");
        platform_line_out_ended();
    }
    for (unsigned long long floor = 0ULL; floor < windows; floor += 1ULL)
    {
        unsigned long long quietest = (floor == 0ULL) ? 1ULL : 0ULL;
        for (unsigned long long other = 0ULL; other < windows; other += 1ULL)
        {
            const int better = (other != floor) && (history->cloud[(embed_word)((floor * windows) + other)] <
                                                    history->cloud[(embed_word)((floor * windows) + quietest)]);
            quietest = better ? other : quietest;
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal_columns(output_line, quietest, 2u);
            platform_line_out_ended();
        }
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

void entropy_history_report(const EngineHistory *history)
{
    const unsigned long long frames = history->extent[0];
    const unsigned long long voxels = history->extent[1] * history->extent[2] * history->extent[3];
    const unsigned long long windows = history->windows;
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "    flips per thousand transitions, bit by window:\n      bit");
        platform_line_out_ended();
    }
    for (unsigned long long window = 0ULL; window < windows; window += 1ULL)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, " ");
        mmgr_line_decimal_columns(output_line, window, 5u);
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    for (unsigned int bit = ENGINE_HISTORY_BITS; bit > 0u; bit -= 1u)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "      ");
            mmgr_line_decimal_columns(output_line, bit - 1u, 3u);
            platform_line_out_ended();
        }
        for (unsigned long long window = 0ULL; window < windows; window += 1ULL)
        {
            const unsigned long long first = (window * ENGINE_HISTORY_WINDOW) + 1ULL;
            const unsigned long long last = ((first + ENGINE_HISTORY_WINDOW - 1ULL) < frames)
                                                ? (first + ENGINE_HISTORY_WINDOW - 1ULL)
                                                : (frames - 1ULL);
            const unsigned long long taken = last - first + 1ULL;
            const unsigned long long read = ((taken * voxels) != 0ULL) ? (taken * voxels) : 1ULL;
            unsigned long long flips = 0ULL;
            const unsigned long long *const row = &history->history[(embed_word)(window * voxels)];
            for (unsigned long long voxel = 0ULL; voxel < voxels; voxel += 1ULL)
            {
                flips += (row[voxel] >> (4u * (bit - 1u))) & 0xFULL;
            }
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, " ");
                mmgr_line_decimal_columns(output_line, (1000ULL * flips) / read, 5u);
                platform_line_out_ended();
            }
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    entropy_history_report_cloud(history);
}
