// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "../../includes/compute/instrument/orior/orior.h"
#include "../../includes/platform/platform.h"
#include "embed_types.h"

#include "memoria_operor/memoria_operor.h"

#define BENCH_NEEDLE_LEN 16u
#define BENCH_CANDIDATES ORIOR_STEER_ANCHORS
#define BENCH_MIN_MILLISECONDS 60.0
#define BENCH_MAX_RUNS 2000u

static const embed_word candidate_offsets[BENCH_CANDIDATES] = {0u, 4u, 8u, 12u};

typedef struct
{
    const embed_u32 *corpus;
    const embed_u32 *needle;
} BenchSymbolField;

static int bench_same_symbol(const void *field, embed_word corpus_at, embed_word needle_at)
{
    const BenchSymbolField *const pair = (const BenchSymbolField *)field;
    return (pair->corpus[corpus_at] == pair->needle[needle_at]) ? 1 : 0;
}

static embed_u64 bench_rng_state = 88172645463325252ULL;

static embed_u32 bench_next_random(void)
{
    bench_rng_state ^= bench_rng_state << 13;
    bench_rng_state ^= bench_rng_state >> 7;
    bench_rng_state ^= bench_rng_state << 17;
    return (embed_u32)(bench_rng_state >> 11);
}

static double bench_elapsed_milliseconds(unsigned long long since)
{
    return (double)(platform_clock_ns() - since) * 1000.0 / 1.0e9;
}

static int bench_table_once(const embed_u32 *corpus, embed_word corpus_len, const embed_u32 *needle, embed_word sigma,
                            embed_word *order_out)
{
    embed_u32 *const counts = (embed_u32 *)platform_cell_cleared(
        sigma, EMBED_SIZEOF(embed_u32), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);

    if (counts == EMBED_NULL)
    {
        return 0;
    }
    for (embed_word at = 0u; at < corpus_len; at += 1u)
    {
        counts[corpus[at]] += 1u;
    }

    int taken[BENCH_CANDIDATES];

    EMBED_CALL(memor.set, MemoriaCfg, .dst = taken, .bytes = EMBED_SIZEOF(taken), .val = 0);
    for (embed_word place = 0u; place < BENCH_CANDIDATES; place += 1u)
    {
        embed_word rarest = BENCH_CANDIDATES;

        for (embed_word candidate = 0u; candidate < BENCH_CANDIDATES; candidate += 1u)
        {
            if (taken[candidate] != 0)
            {
                continue;
            }
            if ((rarest == BENCH_CANDIDATES) ||
                (counts[needle[candidate_offsets[candidate]]] < counts[needle[candidate_offsets[rarest]]]))
            {
                rarest = candidate;
            }
        }
        taken[rarest] = 1;
        order_out[place] = candidate_offsets[rarest];
    }
    platform_cell_released(counts, platform_place_g_program_owner);
    return 1;
}

static embed_word bench_oracle_once(const embed_u32 *corpus, embed_word corpus_len, const embed_u32 *needle,
                                    embed_word *order_out, embed_u8 *survivors)
{
    const embed_word alignments = (corpus_len - BENCH_NEEDLE_LEN) + 1u;

    for (embed_word candidate = 0u; candidate < BENCH_CANDIDATES; candidate += 1u)
    {
        order_out[candidate] = candidate_offsets[candidate];
    }

    const BenchSymbolField pair = {corpus, needle};
    const OriorField any = {
        .same = bench_same_symbol, .field = &pair, .alignments = alignments, .needle_len = BENCH_NEEDLE_LEN};

    const OriorSteerDescent args = {.place = platform_place_g_program_owner,
                                    .offsets = order_out,
                                    .count = BENCH_CANDIDATES,
                                    .survivors = survivors,
                                    .survivors_length = alignments,
                                    .any = &any};

    return orior_steer_plan_recursive(&args);
}

static double bench_time_table(const embed_u32 *corpus, embed_word corpus_len, const embed_u32 *needle,
                               embed_word sigma, embed_word *order_out)
{
    const unsigned long long start = platform_clock_ns();
    embed_word runs = 0u;

    while (bench_elapsed_milliseconds(start) < BENCH_MIN_MILLISECONDS)
    {
        if (bench_table_once(corpus, corpus_len, needle, sigma, order_out) == 0)
        {
            return -1.0;
        }
        runs += 1u;
        if (runs >= BENCH_MAX_RUNS)
        {
            break;
        }
    }
    return bench_elapsed_milliseconds(start) / (double)runs;
}

static double bench_time_oracle(const embed_u32 *corpus, embed_word corpus_len, const embed_u32 *needle,
                                embed_word *order_out, embed_u8 *survivors, embed_word *placed_out)
{
    const unsigned long long start = platform_clock_ns();
    embed_word runs = 0u;

    while (bench_elapsed_milliseconds(start) < BENCH_MIN_MILLISECONDS)
    {
        *placed_out = bench_oracle_once(corpus, corpus_len, needle, order_out, survivors);
        runs += 1u;
        if (runs >= BENCH_MAX_RUNS)
        {
            break;
        }
    }
    return bench_elapsed_milliseconds(start) / (double)runs;
}

static void bench_fill(embed_u32 *corpus, embed_word corpus_len, embed_word sigma, embed_u32 *needle,
                       embed_word needle_from)
{
    for (embed_word at = 0u; at < corpus_len; at += 1u)
    {
        corpus[at] = bench_next_random() % (embed_u32)sigma;
    }
    for (embed_word offset = 0u; offset < BENCH_NEEDLE_LEN; offset += 1u)
    {
        needle[offset] = corpus[needle_from + offset];
    }
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    const embed_word corpus_cap = 1u << 17;
    embed_u32 *const corpus = (embed_u32 *)platform_cell_taken(corpus_cap * EMBED_SIZEOF(embed_u32),
                                                               platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    embed_u8 *const survivors =
        (embed_u8 *)platform_cell_taken(corpus_cap, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    embed_u32 needle[BENCH_NEEDLE_LEN];
    embed_word order[BENCH_CANDIDATES];

    if ((corpus == EMBED_NULL) || (survivors == EMBED_NULL))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  allocation errored, nothing measured");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        platform_cell_released(corpus, platform_place_g_program_owner);
        platform_cell_released(survivors, platform_place_g_program_owner);
        return 1;
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  corpus ");
        mmgr_line_decimal(output_line, corpus_cap, 1u);
        mmgr_line_put(output_line, " symbols of 4 bytes, needle ");
        mmgr_line_decimal(output_line, BENCH_NEEDLE_LEN, 1u);
        mmgr_line_put(output_line, ", ");
        mmgr_line_decimal(output_line, BENCH_CANDIDATES, 1u);
        mmgr_line_put(output_line, " candidates ordered by rarity on both");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  routes. Milliseconds are per iteration, repeated to at least ");
        mmgr_line_fixed(output_line, (double)(BENCH_MIN_MILLISECONDS), 0u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, "ms.\n");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  alphabet grows, corpus fixed at ");
        mmgr_line_decimal(output_line, corpus_cap, 1u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_columns(output_line, "sigma", 10u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_columns(output_line, "table ms", 12u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_columns(output_line, "table bytes", 14u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_columns(output_line, "oracle ms", 12u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_columns(output_line, "oracle bytes", 14u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put(output_line, "placed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    static const unsigned int shifts[] = {8u, 12u, 16u, 20u, 22u, 24u};

    for (embed_word which = 0u; which < EMBED_SIZEOF(shifts) / EMBED_SIZEOF(shifts[0]); which += 1u)
    {
        const embed_word sigma = (embed_word)1u << shifts[which];

        bench_fill(corpus, corpus_cap, sigma, needle, 1000u);

        const double table_ms = bench_time_table(corpus, corpus_cap, needle, sigma, order);
        embed_word placed = 0u;
        const double oracle_ms = bench_time_oracle(corpus, corpus_cap, needle, order, survivors, &placed);

        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  2^");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_decimal(&linea_piece_line, (embed_u64)(shifts[which]), 1u);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 8u);
            }
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[48];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_fixed(&linea_piece_line, (double)(table_ms), 3u, 0u, EMBED_FALSE);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 12u);
            }
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_decimal(&linea_piece_line, (embed_u64)(sigma * EMBED_SIZEOF(embed_u32)), 1u);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 14u);
            }
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[48];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_fixed(&linea_piece_line, (double)(oracle_ms), 3u, 0u, EMBED_FALSE);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 12u);
            }
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_decimal(&linea_piece_line, (embed_u64)((corpus_cap - BENCH_NEEDLE_LEN) + 1u), 1u);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 14u);
            }
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal(output_line, placed, 1u);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line,
                      "\n  A four byte symbol over its whole range is NOT MEASURED here. The table would want");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_fixed(output_line, (double)((double)(1ULL << 32) * 4.0 / 1073741824.0), 1u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " GB of counters at four bytes a counter. The oracle column does not move, because");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  nothing in it is indexed by a symbol.\n");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  corpus grows, alphabet fixed at 2^16");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_columns(output_line, "corpus", 10u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_columns(output_line, "table ms", 12u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_columns(output_line, "table bytes", 14u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_columns(output_line, "oracle ms", 12u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_columns(output_line, "oracle bytes", 14u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put(output_line, "placed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    static const embed_word lengths[] = {4096u, 16384u, 65536u, 131072u};
    const embed_word sigma_fixed = 1u << 16;

    for (embed_word which = 0u; which < EMBED_SIZEOF(lengths) / EMBED_SIZEOF(lengths[0]); which += 1u)
    {
        const embed_word corpus_len = lengths[which];

        bench_fill(corpus, corpus_len, sigma_fixed, needle, 100u);

        const double table_ms = bench_time_table(corpus, corpus_len, needle, sigma_fixed, order);
        embed_word placed = 0u;
        const double oracle_ms = bench_time_oracle(corpus, corpus_len, needle, order, survivors, &placed);

        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_decimal(&linea_piece_line, (embed_u64)(corpus_len), 1u);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 10u);
            }
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[48];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_fixed(&linea_piece_line, (double)(table_ms), 3u, 0u, EMBED_FALSE);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 12u);
            }
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_decimal(&linea_piece_line, (embed_u64)(sigma_fixed * EMBED_SIZEOF(embed_u32)), 1u);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 14u);
            }
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[48];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_fixed(&linea_piece_line, (double)(oracle_ms), 3u, 0u, EMBED_FALSE);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 12u);
            }
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_decimal(&linea_piece_line, (embed_u64)((corpus_len - BENCH_NEEDLE_LEN) + 1u), 1u);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 14u);
            }
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal(output_line, placed, 1u);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }

    platform_cell_released(corpus, platform_place_g_program_owner);
    platform_cell_released(survivors, platform_place_g_program_owner);
    return 0;
}
