// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "../../includes/base/arith/arith.h"
#include "../../includes/platform/platform.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"

#include "../../includes/codecs/sha256/sha256.h"
#include "../../includes/compute/instrument/orior/orior.h"

#if defined(__x86_64__) || defined(__i386__)
#include <x86intrin.h>
#define CYCLES_ARE_REAL 1
#else
#define CYCLES_ARE_REAL 0
#endif

#define CORPUS_BYTES 65536u

static const embed_word NEEDLE_LENGTHS[] = {4u, 8u, 16u, 32u, 64u, 128u, 256u};

#define NEEDLES_PER_ROW 64u

#define TIMED_TRIALS 7u

static embed_u64 cycles_now(void)
{
#if CYCLES_ARE_REAL
    __asm__ __volatile__("" ::: "memory");
    const embed_u64 taken = (embed_u64)__rdtsc();
    __asm__ __volatile__("" ::: "memory");
    return taken;
#else
    return (embed_u64)platform_clock_ns();
#endif
}

static void fill_uniform(embed_u8 *corpus, embed_word length, embed_u32 seed)
{
    embed_u8 digest[SHA256_BYTES];
    embed_u8 counter[8];
    embed_word written = 0u;
    embed_u32 step = 0u;

    while (written < length)
    {
        for (embed_word at = 0u; at < 4u; at += 1u)
        {
            counter[at] = (embed_u8)((seed >> (8u * at)) & 0xFFu);
            counter[at + 4u] = (embed_u8)((step >> (8u * at)) & 0xFFu);
        }
        sha256(counter, EMBED_SIZEOF(counter), digest);

        embed_word taking = length - written;
        if (taking > SHA256_BYTES)
        {
            taking = SHA256_BYTES;
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = corpus + written, .src = digest, .bytes = taking);
        written += taking;
        step += 1u;
    }
}

static void fill_skewed(embed_u8 *corpus, embed_word length)
{
    embed_u8 table[256];
    embed_word filled = 0u;
    embed_u8 symbol = 0u;

    while ((filled < EMBED_SIZEOF(table)) && (symbol < 27u))
    {
        embed_word width = (EMBED_SIZEOF(table) - filled) / 2u;
        if (width == 0u)
        {
            width = 1u;
        }
        if ((filled + width) > EMBED_SIZEOF(table))
        {
            width = EMBED_SIZEOF(table) - filled;
        }
        // Explicit cast takes the symbol, a letter, as the byte that the fill writes
        EMBED_CALL(memor.set, MemoriaCfg, .dst = table + filled, .bytes = width, .val = (embed_u8)('a' + symbol));
        filled += width;
        symbol += 1u;
    }
    while (filled < EMBED_SIZEOF(table))
    {
        table[filled] = (embed_u8)' ';
        filled += 1u;
    }
    for (embed_word at = 0u; at < length; at += 1u)
    {
        corpus[at] = table[corpus[at]];
    }
}

static void fill_periodic(embed_u8 *corpus, embed_word length)
{
    for (embed_word at = 0u; at < length; at += 1u)
    {
        corpus[at] = (embed_u8)(at % 16u);
    }
}

static double collision_entropy(const embed_u8 *corpus, embed_word length, embed_word *distinct)
{
    embed_word counts[256] = {0};
    double squared = 0.0;
    embed_word used = 0u;

    for (embed_word at = 0u; at < length; at += 1u)
    {
        counts[corpus[at]] += 1u;
    }
    for (embed_word index = 0u; index < 256u; index += 1u)
    {
        if (counts[index] != 0u)
        {
            const double share = (double)counts[index] / (double)length;
            squared += share * share;
            used += 1u;
        }
    }
    *distinct = used;
    return -arith_log2(squared);
}

typedef struct
{
    const char *name;
    OriorEngine run;
} Arm;

typedef struct
{
    const char *name;
    void (*fill)(embed_u8 *corpus, embed_word length);
} Corpus;

static void corpus_uniform(embed_u8 *corpus, embed_word length)
{
    fill_uniform(corpus, length, 0xD7723247u);
}

static void corpus_skewed(embed_u8 *corpus, embed_word length)
{
    fill_uniform(corpus, length, 0xD7723247u);
    fill_skewed(corpus, length);
}

static void corpus_periodic(embed_u8 *corpus, embed_word length)
{
    fill_periodic(corpus, length);
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    static embed_u8 corpus[CORPUS_BYTES];
    static const Arm ARMS[] = {
        {"naive", orior_naive},
        {"orior_inorder", orior_inorder},
        {"orior_free", orior_free},
    };
    static const Corpus CORPORA[] = {
        {"skewed", corpus_skewed},
        {"uniform", corpus_uniform},
        {"periodic16", corpus_periodic},
    };
    const embed_word arm_count = EMBED_SIZEOF(ARMS) / EMBED_SIZEOF(ARMS[0]);
    const embed_word corpus_count = EMBED_SIZEOF(CORPORA) / EMBED_SIZEOF(CORPORA[0]);
    const embed_word length_count = EMBED_SIZEOF(NEEDLE_LENGTHS) / EMBED_SIZEOF(NEEDLE_LENGTHS[0]);
    double timed[EMBED_SIZEOF(ARMS) / EMBED_SIZEOF(ARMS[0])];
    int disagreed = 0;

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line,
                      "bench,corpus,needle_len,corpus_bytes,arm,cycles_per_search,cycles_per_byte,found,agree");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line,
                      "bench,corpus,needle_len,h2,distinct,chosen,fastest,chosen_cycles,fastest_cycles,cost");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    for (embed_word which = 0u; which < corpus_count; which += 1u)
    {
        CORPORA[which].fill(corpus, CORPUS_BYTES);

        embed_word distinct = 0u;
        const double entropy = collision_entropy(corpus, CORPUS_BYTES, &distinct);

        for (embed_word step = 0u; step < length_count; step += 1u)
        {
            const embed_word needle_len = NEEDLE_LENGTHS[step];
            embed_word starts[NEEDLES_PER_ROW];
            embed_word reference = 0u;

            for (embed_word pick = 0u; pick < NEEDLES_PER_ROW; pick += 1u)
            {
                starts[pick] = (pick * 977u) % (CORPUS_BYTES - needle_len);
                reference += orior_naive(corpus, CORPUS_BYTES, corpus + starts[pick], needle_len);
            }

            for (embed_word at = 0u; at < arm_count; at += 1u)
            {
                embed_u64 best = 0xFFFFFFFFFFFFFFFFULL;
                embed_word total_found = 0u;

                for (embed_word trial = 0u; trial < TIMED_TRIALS; trial += 1u)
                {
                    const embed_u64 opened = cycles_now();
                    embed_word seen = 0u;

                    for (embed_word pick = 0u; pick < NEEDLES_PER_ROW; pick += 1u)
                    {
                        seen += ARMS[at].run(corpus, CORPUS_BYTES, corpus + starts[pick], needle_len);
                    }

                    const embed_u64 closed = cycles_now();
                    if ((closed - opened) < best)
                    {
                        best = closed - opened;
                    }
                    total_found = seen;
                }

                const int matched = (total_found == reference);
                if (!matched)
                {
                    disagreed = 1;
                }

                timed[at] = (double)best / (double)NEEDLES_PER_ROW;
                {
                    VerbaLinea *const output_line = platform_line_out();
                    mmgr_line_put(output_line, "ancorae_cycles,");
                    mmgr_line_put(output_line, CORPORA[which].name);
                    mmgr_line_put(output_line, ",");
                    mmgr_line_decimal(output_line, needle_len, 1u);
                    mmgr_line_put(output_line, ",");
                    mmgr_line_decimal(output_line, (unsigned)CORPUS_BYTES, 1u);
                    mmgr_line_put(output_line, ",");
                    mmgr_line_put(output_line, ARMS[at].name);
                    mmgr_line_put(output_line, ",");
                    mmgr_line_fixed(output_line, (double)(timed[at]), 1u, 0u, EMBED_FALSE);
                    mmgr_line_put(output_line, ",");
                    mmgr_line_fixed(output_line, (double)(timed[at] / (double)CORPUS_BYTES), 4u, 0u, EMBED_FALSE);
                    mmgr_line_put(output_line, ",");
                    mmgr_line_decimal(output_line, total_found, 1u);
                    mmgr_line_put(output_line, ",");
                    mmgr_line_put(output_line, matched ? "agree" : "DIFFER");
                    mmgr_line_ch(output_line, '\n');
                    platform_line_out_ended();
                }
            }

            OriorFieldCensus census;
            orior_field_census(corpus, CORPUS_BYTES, &census);
            const OriorPlan plan = {
                .census = &census,
                .needle_len = needle_len,
            };
            const OriorEngine chosen = orior_choose(&plan);

            embed_word fastest = 0u;
            embed_word picked = 0u;
            for (embed_word at = 1u; at < arm_count; at += 1u)
            {
                if (timed[at] < timed[fastest])
                {
                    fastest = at;
                }
            }
            for (embed_word at = 0u; at < arm_count; at += 1u)
            {
                if (ARMS[at].run == chosen)
                {
                    picked = at;
                }
            }

            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "ancorae_dispatch,");
                mmgr_line_put(output_line, CORPORA[which].name);
                mmgr_line_put(output_line, ",");
                mmgr_line_decimal(output_line, needle_len, 1u);
                mmgr_line_put(output_line, ",");
                mmgr_line_fixed(output_line, (double)(entropy), 4u, 0u, EMBED_FALSE);
                mmgr_line_put(output_line, ",");
                mmgr_line_decimal(output_line, distinct, 1u);
                mmgr_line_put(output_line, ",");
                mmgr_line_put(output_line, orior_engine_name(chosen));
                mmgr_line_put(output_line, ",");
                mmgr_line_put(output_line, ARMS[fastest].name);
                mmgr_line_put(output_line, ",");
                mmgr_line_fixed(output_line, (double)(timed[picked]), 1u, 0u, EMBED_FALSE);
                mmgr_line_put(output_line, ",");
                mmgr_line_fixed(output_line, (double)(timed[fastest]), 1u, 0u, EMBED_FALSE);
                mmgr_line_put(output_line, ",");
                mmgr_line_fixed(output_line, (double)(timed[picked] / timed[fastest]), 3u, 0u, EMBED_FALSE);
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
        }
    }

    return disagreed;
}
