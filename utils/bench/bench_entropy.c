// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "../../includes/base/arith/arith.h"
#include "../../includes/codecs/sha256/sha256.h"
#include "../../includes/platform/platform.h"
#include "embed_types.h"

#define ALPHABET 256u

#define MAX_CORPUS 16384u

#define TRIALS 64u

#ifndef PROBE_SAMPLES
#define PROBE_SAMPLES 64u
#endif

typedef struct
{
    const char *name;
    double weight[ALPHABET];
    unsigned levels;
} Source;

static void source_uniform(Source *source, const char *name, unsigned levels)
{
    source->name = name;
    source->levels = levels;

    for (unsigned symbol = 0u; symbol < ALPHABET; symbol++)
    {
        source->weight[symbol] = (symbol < levels) ? (1.0 / (double)levels) : 0.0;
    }
}

static void source_zipf(Source *source, const char *name, double exponent)
{
    double total = 0.0;

    source->name = name;
    source->levels = ALPHABET;

    for (unsigned symbol = 0u; symbol < ALPHABET; symbol++)
    {
        source->weight[symbol] = 1.0 / arith_pow((double)(symbol + 1u), exponent);
        total += source->weight[symbol];
    }
    for (unsigned symbol = 0u; symbol < ALPHABET; symbol++)
    {
        source->weight[symbol] /= total;
    }
}

static void source_two_point(Source *source, const char *name, double heavy)
{
    source->name = name;
    source->levels = 2u;

    for (unsigned symbol = 0u; symbol < ALPHABET; symbol++)
    {
        source->weight[symbol] = 0.0;
    }
    source->weight[0] = heavy;
    source->weight[1] = 1.0 - heavy;
}

static double true_collision(const Source *source)
{
    double total = 0.0;

    for (unsigned symbol = 0u; symbol < ALPHABET; symbol++)
    {
        total += source->weight[symbol] * source->weight[symbol];
    }
    return total;
}

static void draw_from(const Source *source, embed_u8 *into, embed_word length, embed_u64 salt)
{
    embed_u8 seed[16];
    embed_u8 digest[SHA256_BYTES];
    embed_word written = 0u;
    unsigned spent = SHA256_BYTES;
    embed_u64 block = 0u;

    while (written < length)
    {
        if ((spent + 4u) > SHA256_BYTES)
        {
            for (unsigned index = 0u; index < 8u; index++)
            {
                seed[index] = (embed_u8)((salt >> (56u - (index * 8u))) & 0xFFu);
                seed[8u + index] = (embed_u8)((block >> (56u - (index * 8u))) & 0xFFu);
            }
            sha256(seed, EMBED_SIZEOF(seed), digest);
            spent = 0u;
            block++;
        }

        const embed_u32 raw = ((embed_u32)digest[spent] << 24) | ((embed_u32)digest[spent + 1u] << 16) |
                              ((embed_u32)digest[spent + 2u] << 8) | (embed_u32)digest[spent + 3u];
        const double point = (double)raw / 4294967296.0;
        double running = 0.0;
        unsigned chosen = 0u;

        spent += 4u;

        for (unsigned symbol = 0u; symbol < ALPHABET; symbol++)
        {
            running += source->weight[symbol];
            if (point < running)
            {
                chosen = symbol;
                break;
            }
        }
        into[written] = (embed_u8)chosen;
        written++;
    }
}

static void tally(const embed_u8 *corpus, embed_word length, embed_u32 *counts)
{
    for (unsigned symbol = 0u; symbol < ALPHABET; symbol++)
    {
        counts[symbol] = 0u;
    }
    for (embed_word index = 0u; index < length; index++)
    {
        counts[corpus[index]]++;
    }
}

static double estimate_plug_in(const embed_u32 *counts, embed_word length)
{
    double total = 0.0;

    for (unsigned symbol = 0u; symbol < ALPHABET; symbol++)
    {
        const double share = (double)counts[symbol] / (double)length;

        total += share * share;
    }
    return total;
}

static double estimate_unbiased(const embed_u32 *counts, embed_word length)
{
    double pairs = 0.0;

    for (unsigned symbol = 0u; symbol < ALPHABET; symbol++)
    {
        const double count = (double)counts[symbol];

        pairs += count * (count - 1.0);
    }
    return pairs / ((double)length * ((double)length - 1.0));
}

static double estimate_probe_with_self(const embed_u8 *corpus, embed_word length, embed_word samples)
{
    const embed_word step = (length > samples) ? (length / samples) : 1u;
    double total = 0.0;
    unsigned taken = 0u;

    for (embed_word at = 0u; at < length; at += step)
    {
        embed_u32 matching = 0u;

        for (embed_word index = 0u; index < length; index++)
        {
            if (corpus[index] == corpus[at])
            {
                matching++;
            }
        }
        total += (double)matching / (double)length;
        taken++;
    }
    return (taken == 0u) ? 0.0 : (total / (double)taken);
}

static double estimate_probe_without_self(const embed_u8 *corpus, embed_word length, embed_word samples)
{
    const embed_word step = (length > samples) ? (length / samples) : 1u;
    double total = 0.0;
    unsigned taken = 0u;

    for (embed_word at = 0u; at < length; at += step)
    {
        embed_u32 matching = 0u;

        for (embed_word index = 0u; index < length; index++)
        {
            if ((index != at) && (corpus[index] == corpus[at]))
            {
                matching++;
            }
        }
        total += (double)matching / ((double)length - 1.0);
        taken++;
    }
    return (taken == 0u) ? 0.0 : (total / (double)taken);
}

static double estimate_min_entropy(const embed_u32 *counts, embed_word length)
{
    embed_u32 highest = 0u;

    for (unsigned symbol = 0u; symbol < ALPHABET; symbol++)
    {
        if (counts[symbol] > highest)
        {
            highest = counts[symbol];
        }
    }

    const double share = (double)highest / (double)length;
    const double bound = share + (2.576 * arith_root((share * (1.0 - share)) / ((double)length - 1.0)));
    const double capped = (bound > 1.0) ? 1.0 : bound;

    return -arith_log2(capped);
}

#define MAX_ORDER 5u

static double true_renyi(const Source *source, unsigned order)
{
    double total = 0.0;

    for (unsigned symbol = 0u; symbol < ALPHABET; symbol++)
    {
        total += arith_pow(source->weight[symbol], (double)order);
    }
    return arith_log2(total) / (1.0 - (double)order);
}

static double plug_in_power(const embed_u32 *counts, embed_word length, unsigned order)
{
    double total = 0.0;

    for (unsigned symbol = 0u; symbol < ALPHABET; symbol++)
    {
        total += arith_pow((double)counts[symbol] / (double)length, (double)order);
    }
    return total;
}

static double unbiased_power(const embed_u32 *counts, embed_word length, unsigned order)
{
    double tuples = 0.0;
    double available = 1.0;

    for (unsigned symbol = 0u; symbol < ALPHABET; symbol++)
    {
        double falling = 1.0;

        for (unsigned step = 0u; step < order; step++)
        {
            falling *= (double)counts[symbol] - (double)step;
        }
        if (falling > 0.0)
        {
            tuples += falling;
        }
    }
    for (unsigned step = 0u; step < order; step++)
    {
        available *= (double)length - (double)step;
    }
    return tuples / available;
}

static void score_ladder(const Source *source, embed_word length)
{
    static embed_u8 corpus[MAX_CORPUS];
    embed_u32 counts[ALPHABET];

    for (unsigned order = 2u; order <= MAX_ORDER; order++)
    {
        const double truth = true_renyi(source, order);
        double plug_bias = 0.0;
        double free_bias = 0.0;
        double correction = 0.0;

        for (unsigned trial = 0u; trial < TRIALS; trial++)
        {
            draw_from(source, corpus, length, 0xA5000000u + trial);
            tally(corpus, length, counts);

            const double scale = 1.0 / (1.0 - (double)order);
            const double plug = arith_log2(plug_in_power(counts, length, order)) * scale;
            const double freed = arith_log2(unbiased_power(counts, length, order)) * scale;

            plug_bias += plug - truth;
            free_bias += freed - truth;
            correction += arith_abs(freed - plug);
        }

        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "ancorae_ladder,");
            mmgr_line_put(output_line, source->name);
            mmgr_line_put(output_line, ",");
            mmgr_line_decimal(output_line, (unsigned)length, 1u);
            mmgr_line_put(output_line, ",");
            mmgr_line_decimal(output_line, order, 1u);
            mmgr_line_put(output_line, ",");
            mmgr_line_decimal(output_line, TRIALS, 1u);
            mmgr_line_put(output_line, ",");
            mmgr_line_fixed(output_line, (double)(truth), 4u, 0u, EMBED_FALSE);
            mmgr_line_put(output_line, ",");
            mmgr_line_fixed(output_line, (double)(plug_bias / (double)TRIALS), 4u, 0u, EMBED_FALSE);
            mmgr_line_put(output_line, ",");
            mmgr_line_fixed(output_line, (double)(free_bias / (double)TRIALS), 4u, 0u, EMBED_FALSE);
            mmgr_line_put(output_line, ",");
            mmgr_line_fixed(output_line, (double)(correction / (double)TRIALS), 4u, 0u, EMBED_FALSE);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
}

static void score(const Source *source, embed_word length)
{
    static embed_u8 corpus[MAX_CORPUS];
    embed_u32 counts[ALPHABET];

    const double truth = -arith_log2(true_collision(source));

    double bias[4] = {0.0, 0.0, 0.0, 0.0};
    double squares[4] = {0.0, 0.0, 0.0, 0.0};
    double min_entropy = 0.0;

    for (unsigned trial = 0u; trial < TRIALS; trial++)
    {
        draw_from(source, corpus, length, 0xA5000000u + trial);
        tally(corpus, length, counts);

        const double estimate[4] = {
            -arith_log2(estimate_plug_in(counts, length)),
            -arith_log2(estimate_unbiased(counts, length)),
            -arith_log2(estimate_probe_with_self(corpus, length, PROBE_SAMPLES)),
            -arith_log2(estimate_probe_without_self(corpus, length, PROBE_SAMPLES)),
        };

        for (unsigned which = 0u; which < 4u; which++)
        {
            const double error = estimate[which] - truth;

            bias[which] += error;
            squares[which] += error * error;
        }
        min_entropy += estimate_min_entropy(counts, length);
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "ancorae_entropy,");
        mmgr_line_put(output_line, source->name);
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, (unsigned)length, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, TRIALS, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(truth), 4u, 0u, EMBED_FALSE);
        platform_line_out_ended();
    }
    for (unsigned which = 0u; which < 4u; which++)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(bias[which] / (double)TRIALS), 4u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(arith_root(squares[which] / (double)TRIALS)), 4u, 0u, EMBED_FALSE);
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(min_entropy / (double)TRIALS), 4u, 0u, EMBED_FALSE);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    Source sources[10];
    unsigned made = 0u;

    source_uniform(&sources[made], "point1", 1u);
    made++;
    source_uniform(&sources[made], "uniform2", 2u);
    made++;
    source_uniform(&sources[made], "uniform16", 16u);
    made++;
    source_uniform(&sources[made], "uniform256", 256u);
    made++;
    source_zipf(&sources[made], "zipf0.5", 0.5);
    made++;
    source_zipf(&sources[made], "zipf1.0", 1.0);
    made++;
    source_zipf(&sources[made], "zipf1.5", 1.5);
    made++;
    source_two_point(&sources[made], "skew0.90", 0.90);
    made++;
    source_two_point(&sources[made], "skew0.99", 0.99);
    made++;

    static const embed_word lengths[] = {256u, 1024u, 4096u, 16384u};

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line,
                      "bench,source,length,trials,true_h2,plugin_bias,plugin_rmse,unbiased_bias,unbiased_rmse,probe_"
                      "self_bias,probe_self_rmse,probe_nonself_bias,probe_nonself_rmse,mcv_min_entropy");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    for (unsigned which = 0u; which < made; which++)
    {
        for (embed_word index = 0u; index < (EMBED_SIZEOF(lengths) / EMBED_SIZEOF(lengths[0])); index++)
        {
            score(&sources[which], lengths[index]);
        }
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line,
                      "bench,source,length,order,trials,true_renyi,plugin_bias,unbiased_bias,correction_bits");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    for (unsigned which = 0u; which < made; which++)
    {
        for (embed_word index = 0u; index < (EMBED_SIZEOF(lengths) / EMBED_SIZEOF(lengths[0])); index++)
        {
            score_ladder(&sources[which], lengths[index]);
        }
    }
    return 0;
}
