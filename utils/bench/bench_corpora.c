// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "bench_corpora.h"
#include "embed_types.h"

#include "memoria_operor/memoria_operor.h"

#define SKEWED_SYMBOLS 27u

static embed_u64 splitmix64(embed_u64 *state)
{
    *state += 0x9E3779B97F4A7C15ULL;
    embed_u64 mixed = *state;

    mixed = (mixed ^ (mixed >> 30)) * 0xBF58476D1CE4E5B9ULL;
    mixed = (mixed ^ (mixed >> 27)) * 0x94D049BB133111EBULL;
    return mixed ^ (mixed >> 31);
}

static void fill_uniform(embed_u8 *bytes, embed_word length, embed_u64 seed)
{
    embed_u64 state = seed;
    embed_word written = 0u;

    while (written < length)
    {
        const embed_u64 drawn = splitmix64(&state);
        embed_word taking = length - written;

        if (taking > EMBED_SIZEOF(drawn))
        {
            taking = EMBED_SIZEOF(drawn);
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = bytes + written, .src = &drawn, .bytes = taking);
        written += taking;
    }
}

static void map_skewed(embed_u8 *bytes, embed_word length)
{
    embed_u8 table[256];
    embed_word filled = 0u;
    embed_u8 symbol = 0u;

    while ((filled < EMBED_SIZEOF(table)) && (symbol < SKEWED_SYMBOLS))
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
        bytes[at] = table[bytes[at]];
    }
}

static void fill_periodic(embed_u8 *bytes, embed_word length)
{
    for (embed_word at = 0u; at < length; at += 1u)
    {
        bytes[at] = (embed_u8)(at % 16u);
    }
}

void bench_build_bytes(embed_u8 *bytes, embed_word length, CorpusType type, embed_u64 seed)
{
    if (type == CORPUS_PERIODIC)
    {
        fill_periodic(bytes, length);
        return;
    }
    fill_uniform(bytes, length, seed);
    if (type == CORPUS_SKEWED)
    {
        map_skewed(bytes, length);
    }
}

const char *bench_corpus_name(CorpusType type)
{
    if (type == CORPUS_UNIFORM)
    {
        return "uniform";
    }
    if (type == CORPUS_SKEWED)
    {
        return "skewed";
    }
    if (type == CORPUS_PERIODIC)
    {
        return "periodic16";
    }
    return "unknown";
}

double bench_collision_entropy(const embed_u8 *corpus, embed_word length, embed_word *distinct)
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

    double walk = squared;
    double bits = 0.0;

    while (walk < 1.0)
    {
        walk *= 2.0;
        bits += 1.0;
    }
    const double fraction = walk - 1.0;

    return bits - (fraction * 1.4426950) + (fraction * fraction * 0.7213475);
}

#define PERIOD_SAMPLES 200000u

#define PERIOD_FLOOR 0.05

BenchPeriod bench_recover_period(const embed_u8 *corpus, embed_word length)
{
    BenchPeriod found = {0u, 0.0, 0.0, 0.0};
    double agreement[BENCH_LONGEST_LAG + 1u];

    if (length < (2u * BENCH_LONGEST_LAG))
    {
        return found;
    }

    embed_word counts[256] = {0};

    for (embed_word at = 0u; at < length; at += 1u)
    {
        counts[corpus[at]] += 1u;
    }
    for (embed_word index = 0u; index < 256u; index += 1u)
    {
        const double share = (double)counts[index] / (double)length;

        found.at_chance += share * share;
    }

    const embed_word usable = length - BENCH_LONGEST_LAG;
    embed_word stride = usable / PERIOD_SAMPLES;

    if (stride == 0u)
    {
        stride = 1u;
    }

    for (embed_word lag = 1u; lag <= BENCH_LONGEST_LAG; lag += 1u)
    {
        embed_word same = 0u;
        embed_word seen = 0u;

        for (embed_word at = 0u; at < usable; at += stride)
        {
            if (corpus[at] == corpus[at + lag])
            {
                same += 1u;
            }
            seen += 1u;
        }
        agreement[lag] = (seen != 0u) ? ((double)same / (double)seen) : 0.0;
    }

    for (embed_word period = 2u; period <= (BENCH_LONGEST_LAG / 2u); period += 1u)
    {
        double inside = 0.0;
        double outside = 0.0;
        embed_word within = 0u;
        embed_word beyond = 0u;

        for (embed_word lag = 1u; lag <= BENCH_LONGEST_LAG; lag += 1u)
        {
            if (((lag % period) == 0u) && (lag <= (2u * period)))
            {
                inside += agreement[lag];
                within += 1u;
            }
            else if ((lag % period) != 0u)
            {
                outside += agreement[lag];
                beyond += 1u;
            }
        }
        if ((within < 2u) || (beyond == 0u))
        {
            continue;
        }

        const double margin = (inside / (double)within) - (outside / (double)beyond);

        if (margin > found.margin)
        {
            found.margin = margin;
            found.period = period;
            found.agreement = agreement[period];
        }
    }

    if (found.margin < PERIOD_FLOOR)
    {
        found.period = 0u;
        found.agreement = 0.0;
    }
    return found;
}

double bench_predicted_rate(double entropy, double anchors)
{
    double rate = 1.0;
    double remaining = entropy * anchors;

    while (remaining >= 1.0)
    {
        rate *= 0.5;
        remaining -= 1.0;
    }
    return rate * (1.0 - (remaining * 0.6931472) + (remaining * remaining * 0.2402265));
}
