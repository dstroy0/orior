// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file bench_nature_cuda.cu
 * @brief The two-language lag sweep on the device, every lag at once.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * @note The host sweep takes nearly three minutes for a handful of corpora at four thousand lags.
 *       The work is one 256-bin histogram per lag per language, over a couple of million bytes. That
 *       is a block of threads each, and nothing about it wants a CPU.
 * @note One block per lag, with both languages in shared memory at once. Thus the kernel reads the
 *       corpus once for both, and not twice. Two histograms take two kilobytes of shared memory per
 *       block, and occupancy does not change.
 * @note The statistics stay on the host, in bench_nature_score.h, which both arms include. A device
 *       that computed its own grip would be a second implementation of the same statistic: failure
 *       mode fifteen.
 */

#include "../../includes/platform/platform.h"
#include "bench_nature_score.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"

#include "../../includes/platform/platform_device.h"
namespace
{

/** @brief Longest lag examined. */
const unsigned LAG_LIMIT = 4096u;

/** @brief Bytes read from each corpus. */
const embed_word SAMPLE_CAP = 2000000u;

/**
 * @brief Histograms the differences of both languages at one lag per block.
 *
 * @param[in]  seats  The corpus bytes on the device [BORROWS].
 * @param[in]  length How many bytes.
 * @param[out] counts Room for LAG_LIMIT by 2 by 256 counters [BORROWS].
 * @note Shared memory first, and global once at the end. A global atomic per byte over two million
 *       bytes and four thousand lags is sixteen billion round trips to memory. A shared atomic is not.
 */
PLATFORM_DEVICE_KERNEL(histogram_lags, const unsigned char *seats, embed_word length, unsigned *counts)
#if defined(__CUDACC__)
{
    __shared__ unsigned by_xor[256];
    __shared__ unsigned by_add[256];

    const unsigned lag = blockIdx.x + 1u;
    for (unsigned bin = threadIdx.x; bin < 256u; bin += blockDim.x)
    {
        by_xor[bin] = 0u;
        by_add[bin] = 0u;
    }
    __syncthreads();

    if ((embed_word)lag < length)
    {
        const embed_word pairs = length - lag;
        for (embed_word at = threadIdx.x; at < pairs; at += blockDim.x)
        {
            const unsigned char left = seats[at];
            const unsigned char right = seats[at + lag];
            atomicAdd(&by_xor[left ^ right], 1u);
            atomicAdd(&by_add[(unsigned char)(left - right)], 1u);
        }
    }
    __syncthreads();

    unsigned *const out = &counts[(embed_word)blockIdx.x * 512u];
    for (unsigned bin = threadIdx.x; bin < 256u; bin += blockDim.x)
    {
        out[bin] = by_xor[bin];
        out[256u + bin] = by_add[bin];
    }
}
#endif

/** @brief What one corpus reported. */
struct Reading
{
    double best_xor;
    double best_add;
    unsigned xor_lag;
    unsigned add_lag;
};

/**
 * @brief Sweeps every lag on the device and reads the best grip each language found.
 *
 * @param[in] seats  The corpus bytes [BORROWS].
 * @param[in] length How many bytes.
 * @return           Best grip and where it sat, per language.
 */
Reading sweep(const unsigned char *seats, embed_word length)
{
    embed_u64 marginal[256];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = marginal, .bytes = EMBED_SIZEOF(marginal), .val = 0);
    for (embed_word at = 0u; at < length; at += 1u)
    {
        marginal[seats[at]] += 1u;
    }
    const double xor_baseline = bench_nature_baseline(marginal, (embed_u64)length, 0);
    const double add_baseline = bench_nature_baseline(marginal, (embed_u64)length, 1);

    unsigned char *device_seats = nullptr;
    unsigned *device_counts = nullptr;
    (void)platform_device_room_taken(length, platform_place_g_program_owner, 1, (void **)&device_seats);
    (void)platform_device_room_taken((embed_word)LAG_LIMIT * 512u * EMBED_SIZEOF(unsigned),
                                     platform_place_g_program_owner, 1, (void **)&device_counts);
    (void)platform_device_crossed_into(device_seats, seats, length);
    (void)platform_device_filled(device_counts, (unsigned char)(0),
                                 (embed_word)LAG_LIMIT * 512u * EMBED_SIZEOF(unsigned));

    PLATFORM_DEVICE_LAUNCH(histogram_lags, LAG_LIMIT, 256, 0u, device_seats, length, device_counts);
    (void)platform_device_waited();

    // the counts of every lag, static for their size; one sweep reads them at a time
    static unsigned counts[(embed_word)LAG_LIMIT * 512u];
    (void)platform_device_crossed_out(counts, device_counts, EMBED_SIZEOF(counts));
    platform_device_given(device_seats, platform_place_g_program_owner);
    platform_device_given(device_counts, platform_place_g_program_owner);

    Reading out = {0.0, 0.0, 0u, 0u};
    for (unsigned lag = 1u; lag <= LAG_LIMIT; lag += 1u)
    {
        if ((embed_word)lag >= length)
        {
            break;
        }
        const unsigned *const row = &counts[(embed_word)(lag - 1u) * 512u];
        embed_u64 wide_xor[256];
        embed_u64 wide_add[256];
        for (unsigned bin = 0u; bin < 256u; bin += 1u)
        {
            wide_xor[bin] = (embed_u64)row[bin];
            wide_add[bin] = (embed_u64)row[256u + bin];
        }
        const embed_u64 pairs = (embed_u64)(length - lag);

        const double by_xor = bench_nature_shortfall(wide_xor, pairs) - xor_baseline;
        const double by_add = bench_nature_shortfall(wide_add, pairs) - add_baseline;
        if (by_xor > out.best_xor)
        {
            out.best_xor = by_xor;
            out.xor_lag = lag;
        }
        if (by_add > out.best_add)
        {
            out.best_add = by_add;
            out.add_lag = lag;
        }
    }
    return out;
}

/** @brief Builds a sequence one language reads exactly and the other cannot. */
embed_word built_control(unsigned char *out, int additive, embed_word length, unsigned period)
{
    embed_word made = 0u;

    unsigned char block[64];
    embed_u32 state = 20260908u;
    for (unsigned at = 0u; at < period; at += 1u)
    {
        state = (state * 1103515245u) + 12345u;
        block[at] = (unsigned char)(state >> 16);
    }

    const unsigned char offset = 0x5au;
    while (made < length)
    {
        for (unsigned at = 0u; (at < period) && (made < length); at += 1u)
        {
            out[made] = block[at];
            made += 1u;
        }
        for (unsigned at = 0u; at < period; at += 1u)
        {
            block[at] = (additive != 0) ? (unsigned char)(block[at] + offset) : (unsigned char)(block[at] ^ offset);
        }
    }
    return made;
}

} // namespace

/** @brief The stream under read, SAMPLE_CAP bytes. */
static unsigned char g_stream[SAMPLE_CAP];

int program_main(int argc, char **argv)
{
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "  The two-language lag sweep, on the device\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  One block per lag, both languages histogrammed in shared memory at once, so\n");
    mmgr_line_put(platform_line_out(), "  the corpus is read once for both instead of twice and the sixteen billion\n");
    mmgr_line_put(platform_line_out(), "  global round trips a naive version would make never happen.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Every statistic is the host's own, from bench_nature_score.h, included by both\n");
    mmgr_line_put(platform_line_out(),
                  "  arms. A device computing its own grip would be the same statistic implemented\n");
    mmgr_line_put(platform_line_out(), "  twice, which has already cost this tree two wrong numbers.\n");

    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_columns(platform_line_out(), "corpus", 34u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "xor", 10u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "add", 10u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "xor lag", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "add lag", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "which", 8u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "----------------------------------", 34u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------", 10u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------", 10u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------", 8u);
    mmgr_line_put(platform_line_out(), "\n");

    // The built controls first, read at their own period. Every row below them is readable only if
    // they behave, and they must fail in opposite directions.
    for (int additive = 0; additive < 2; additive += 1)
    {
        const unsigned designed = 8u;
        unsigned char *const made = g_stream;
        const embed_word made_size = built_control(made, additive, SAMPLE_CAP, designed);

        embed_u64 marginal[256];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = marginal, .bytes = EMBED_SIZEOF(marginal), .val = 0);
        for (embed_word at = 0u; at < made_size; at += 1u)
        {
            marginal[made[at]] += 1u;
        }

        embed_u64 by_xor[256];
        embed_u64 by_add[256];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = by_xor, .bytes = EMBED_SIZEOF(by_xor), .val = 0);
        EMBED_CALL(memor.set, MemoriaCfg, .dst = by_add, .bytes = EMBED_SIZEOF(by_add), .val = 0);
        const embed_word pairs = made_size - designed;
        for (embed_word at = 0u; at < pairs; at += 1u)
        {
            by_xor[made[at] ^ made[at + designed]] += 1u;
            by_add[(unsigned char)(made[at] - made[at + designed])] += 1u;
        }

        const double at_xor =
            bench_nature_shortfall(by_xor, (embed_u64)pairs) - bench_nature_baseline(marginal, (embed_u64)made_size, 0);
        const double at_add =
            bench_nature_shortfall(by_add, (embed_u64)pairs) - bench_nature_baseline(marginal, (embed_u64)made_size, 1);

        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_columns(platform_line_out(),
                              (additive != 0) ? "[built] add at its own lag" : "[built] xor at its own lag", 34u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(at_xor), 4u, 10u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(at_add), 4u, 10u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(designed), 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(designed), 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(),
                            (at_xor > (at_add + 0.02)) ? "xor" : ((at_add > (at_xor + 0.02)) ? "add" : "level"), 8u);
        mmgr_line_put(platform_line_out(), "\n");
    }

    for (int at = 1; at < argc; at += 1)
    {
        PlatformFile *const handle = platform_file_open(argv[at], "rb");
        if (handle == nullptr)
        {
            continue;
        }
        unsigned char *const body = g_stream;
        const embed_word read = platform_file_read_items(body, 1u, SAMPLE_CAP, handle);
        platform_file_close(handle);
        if (read < 100000u)
        {
            continue;
        }

        // the name of the file past its last folder, and before its last dot, 34 characters at most
        const char *label = argv[at];
        const embed_word named = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = label, .cap = ~(embed_word)0);
        const char *const slash = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = label, .cap = named, .byte = '/');
        const char *const backslash =
            EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = label, .cap = named, .byte = '\\');
        const char *const folder =
            ((slash != nullptr) && ((backslash == nullptr) || (slash > backslash))) ? slash : backslash;
        label = (folder != nullptr) ? folder + 1u : label;
        const embed_word rest = named - (embed_word)(label - argv[at]);
        const char *const dot = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = label, .cap = rest, .byte = '.');
        const embed_word retained = (dot != nullptr) ? (embed_word)(dot - label) : rest;
        const int shown = (int)((retained < 34u) ? retained : 34u);

        const Reading found = sweep(body, read);
        mmgr_line_put(platform_line_out(), "  ");
        {
            char piece_1[64];
            VerbaLinea piece_1_line = mmgr_line_over(piece_1, EMBED_SIZEOF(piece_1));
            mmgr_line_put_max(&piece_1_line, label, (embed_word)(shown));
            (void)mmgr_line_finish(&piece_1_line);
            mmgr_line_put_columns(platform_line_out(), piece_1, 34u);
        }
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(found.best_xor), 4u, 10u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(found.best_add), 4u, 10u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(found.xor_lag), 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(found.add_lag), 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(),
                            (found.best_xor > (found.best_add + 0.02))
                                ? "xor"
                                : ((found.best_add > (found.best_xor + 0.02)) ? "add" : "level"),
                            8u);
        mmgr_line_put(platform_line_out(), "\n");
    }

    mmgr_line_put(platform_line_out(),
                  "\n  The two built rows must come out lopsided in opposite directions, and they are\n");
    mmgr_line_put(platform_line_out(),
                  "  lopsided by different amounts because each saturates its own ceiling: a grip\n");
    mmgr_line_put(platform_line_out(),
                  "  cannot exceed eight bits less that corpus's baseline, and the two controls have\n");
    mmgr_line_put(platform_line_out(),
                  "  different alphabets. That is scarcity setting what can be measured at all.\n");
    return 0;
}
