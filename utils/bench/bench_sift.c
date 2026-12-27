// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "../../includes/base/arith/arith.h"
#include "../../includes/codecs/sha256/sha256.h"
#include "../../includes/compute/instrument/orior/orior.h"
#include "../../includes/platform/platform.h"
#include "embed_types.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#define CORPUS_BYTES 2048u

#define NEEDLE_SAMPLES 64u

static const char s_english[] =
    "the quick brown fox jumps over the lazy dog while the quiet queen quietly questioned whether "
    "the quality of the quotation was quite equal to the requirements of the inquiry. she thought "
    "about the matter for some time and then decided that the answer was probably yes, although "
    "there were several other considerations that might reasonably be taken into account before "
    "any final judgement could be reached on a question of that particular type. the morning was "
    "bright and the air was cold, and the road ahead of them ran straight for a long distance "
    "before turning sharply to the left and disappearing behind a low hill covered in heather. "
    "they walked without speaking for perhaps half an hour, each of them thinking about something "
    "different, until the sound of running water reached them from somewhere ahead and below. "
    "the river was wider than either of them had expected and the crossing took longer than it "
    "should have done, partly because the stones were slippery and partly because neither of them "
    "wanted to admit to the other that they were frightened of falling. afterwards they sat on the "
    "far bank and dried their feet in the sun and agreed that it had not been so bad after all. "
    "later that evening the weather turned and a thin rain began to fall, first in single drops "
    "that marked the dust and then steadily. That within a quarter of an hour the whole valley "
    "was gray and the far side of it invisible. they sheltered under an overhanging rock and "
    "watched the water gather in the hollows and run away downhill in a hundred small channels, "
    "each one finding its own way among the stones without any apparent difficulty. it occurred to "
    "him that this was how max problems eventually resolved themselves, given enough time and a "
    "sufficient quantity of water, and he said as much aloud. she laughed and said that was the "
    "sort of remark that sounded wiser than it was, and he had to agree that she was probably "
    "right about that as well. by the time the rain stopped the light was almost gone and they "
    "made camp where they was. the fire took a long "
    "while to catch because everything was wet, and when it did catch it smoked badly and gave "
    "very little heat, but it was something to sit beside and they were both glad of it. in the "
    "morning the sky had cleared completely and the grass was heavy with water that soaked their "
    "boots within the first few steps. neither of them mentioned the conversation of the previous "
    "evening, though both remembered it, and they walked down toward the village in a silence "
    "that was comfortable. the bakery was already open when they arrived and "
    "the smell of it reached them from a considerable distance up the road, which improved their "
    "mood more than anything either of them could have said. ";

static embed_u8 s_english_corpus[CORPUS_BYTES];
static embed_u8 s_structured_corpus[CORPUS_BYTES];
static embed_u8 s_uniform_corpus[CORPUS_BYTES];
static embed_u8 s_periodic_corpus[CORPUS_BYTES];

static embed_u8 s_flat_corpus[CORPUS_BYTES];

static const char s_structured[] = "static void walk_rows(const uint8_t *bytes, size_t length, uint32_t *counts)\n"
                                   "{\n"
                                   "    for (size_t index = 0u; index < length; index++)\n"
                                   "    {\n"
                                   "        counts[bytes[index]]++;\n"
                                   "    }\n"
                                   "}\n"
                                   "\n"
                                   "static uint32_t pick_lowest(const uint8_t *needle, size_t length)\n"
                                   "{\n"
                                   "    uint32_t best = 0u;\n"
                                   "    unsigned best_cost = 256u;\n"
                                   "    for (size_t index = 0u; index < length; index++)\n"
                                   "    {\n"
                                   "        const unsigned cost = table[needle[index]];\n"
                                   "        if (cost < best_cost)\n"
                                   "        {\n"
                                   "            best_cost = cost;\n"
                                   "            best = (uint32_t)index;\n"
                                   "        }\n"
                                   "    }\n"
                                   "    return best;\n"
                                   "}\n"
                                   "\n"
                                   "embed_bool sift_span(const SiftCfg *args)\n"
                                   "{\n"
                                   "    ASSERT(args->bytes != NULL, \"a span with no bytes\");\n"
                                   "    if (args->length < args->needle_len)\n"
                                   "    {\n"
                                   "        return EMBED_FALSE;\n"
                                   "    }\n"
                                   "    const size_t anchor = pick_lowest(args->needle, args->needle_len);\n"
                                   "    for (size_t start = 0u; (start + args->needle_len) <= args->length; start++)\n"
                                   "    {\n"
                                   "        if (args->bytes[start + anchor] != args->needle[anchor])\n"
                                   "        {\n"
                                   "            continue;\n"
                                   "        }\n"
                                   "        if (span_equal(&args->bytes[start], args->needle, args->needle_len))\n"
                                   "        {\n"
                                   "            return EMBED_TRUE;\n"
                                   "        }\n"
                                   "    }\n"
                                   "    return EMBED_FALSE;\n"
                                   "}\n"
                                   "\n"
                                   "static uint32_t fold_word(uint32_t word, uint32_t mask, unsigned places)\n"
                                   "{\n"
                                   "    const uint32_t high = (word >> places) & mask;\n"
                                   "    const uint32_t low = (word << (32u - places)) & ~mask;\n"
                                   "    return high | low;\n"
                                   "}\n";

static embed_word fill_from_text(embed_u8 *into, const char *text, embed_word length)
{
    const embed_word text_bytes =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const embed_word usable = (text_bytes < length) ? text_bytes : length;

    for (embed_word index = 0u; index < usable; index++)
    {
        into[index] = (embed_u8)text[index];
    }
    return usable;
}

#define RECORD_BYTES 16u

static embed_word fill_periodic(embed_u8 *into, embed_word length)
{
    static const char hex[] = "0123456789abcdef";
    const embed_word records = length / RECORD_BYTES;

    for (embed_word record = 0u; record < records; record++)
    {
        embed_u8 *const at = &into[record * RECORD_BYTES];
        const embed_word counter = record * 2654435761u;

        at[0] = (embed_u8)hex[(counter >> 12) & 0xFu];
        at[1] = (embed_u8)hex[(counter >> 8) & 0xFu];
        at[2] = (embed_u8)hex[(counter >> 4) & 0xFu];
        at[3] = (embed_u8)hex[counter & 0xFu];
        at[4] = (embed_u8)',';
        for (unsigned character = 0u; character < 6u; character++)
        {
            at[5u + character] = (embed_u8)('a' + (int)((counter >> (character * 3u)) % 26u));
        }
        at[11] = (embed_u8)',';
        at[12] = (embed_u8)('0' + (int)((counter / 100u) % 10u));
        at[13] = (embed_u8)('0' + (int)((counter / 10u) % 10u));
        at[14] = (embed_u8)('0' + (int)(counter % 10u));
        at[15] = (embed_u8)'\n';
    }
    return records * RECORD_BYTES;
}

static void fill_uniform(embed_u8 *into, embed_word length)
{
    embed_u8 counter[8];
    embed_u8 digest[SHA256_BYTES];
    embed_word written = 0u;
    embed_u64 block = 0u;

    while (written < length)
    {
        for (unsigned index = 0u; index < 8u; index++)
        {
            counter[index] = (embed_u8)((block >> (56u - (index * 8u))) & 0xFFu);
        }
        sha256(counter, EMBED_SIZEOF(counter), digest);

        for (unsigned index = 0u; (index < SHA256_BYTES) && (written < length); index++)
        {
            into[written] = digest[index];
            written++;
        }
        block++;
    }
}

static void histogram(const embed_u8 *corpus, embed_word length, embed_u32 *counts)
{
    for (unsigned byte = 0u; byte < 256u; byte++)
    {
        counts[byte] = 0u;
    }
    for (embed_word index = 0u; index < length; index++)
    {
        counts[corpus[index]]++;
    }
}

typedef enum
{
    ANCHOR_BY_MAGNITUDE = 0,
    ANCHOR_BY_RANDOM = 1,
    ANCHOR_BY_MAXIMUM_ENTROPY = 2
} AnchorPolicy;

static unsigned s_random_cost[256];

// the census of the corpus a report is reading, which ANCHOR_BY_MAGNITUDE weighs a byte against
static OriorFieldCensus s_census;

static void fill_random_costs(void)
{
    embed_u8 digest[SHA256_BYTES];
    embed_u8 counter[8];
    unsigned drawn = SHA256_BYTES;
    embed_u64 block = 0u;

    for (unsigned at = 0u; at < 256u; at++)
    {
        s_random_cost[at] = at;
    }

    for (unsigned at = 255u; at > 0u; at--)
    {
        if (drawn == SHA256_BYTES)
        {
            for (unsigned index = 0u; index < 8u; index++)
            {
                counter[index] = (embed_u8)((block >> (56u - (index * 8u))) & 0xFFu);
            }
            sha256(counter, EMBED_SIZEOF(counter), digest);
            drawn = 0u;
            block++;
        }

        const unsigned pick = (unsigned)digest[drawn] % (at + 1u);
        const unsigned swapped = s_random_cost[at];

        drawn++;
        s_random_cost[at] = s_random_cost[pick];
        s_random_cost[pick] = swapped;
    }
}

static unsigned anchor_cost(embed_u8 byte, AnchorPolicy policy)
{
    switch (policy)
    {
    case ANCHOR_BY_RANDOM: {
        return s_random_cost[byte];
    }
    case ANCHOR_BY_MAXIMUM_ENTROPY: {
        return 0u;
    }
    case ANCHOR_BY_MAGNITUDE:
    default: {
        // the byte's own count in the corpus, at max CORPUS_BYTES, so narrowing to unsigned loses nothing
        return (unsigned)(s_census.total - orior_steer_magnitude(&s_census, byte));
    }
    }
}

static const char *policy_name(AnchorPolicy policy)
{
    switch (policy)
    {
    case ANCHOR_BY_RANDOM: {
        return "random";
    }
    case ANCHOR_BY_MAXIMUM_ENTROPY: {
        return "maxent";
    }
    case ANCHOR_BY_MAGNITUDE:
    default: {
        return "magnitude";
    }
    }
}

static embed_word cheapest_offset(const embed_u8 *needle, embed_word length, embed_word skip, AnchorPolicy policy)
{
    embed_word best = length;
    unsigned best_cost = 0xFFFFFFFFu;

    for (embed_word index = 0u; index < length; index++)
    {
        if (index == skip)
        {
            continue;
        }

        const unsigned cost = anchor_cost(needle[index], policy);

        if (cost < best_cost)
        {
            best_cost = cost;
            best = index;
        }
    }
    return best;
}

static embed_u32 candidates(const embed_u8 *corpus, embed_word length, embed_u8 first, embed_word first_at,
                            embed_u8 second, embed_word second_at, embed_word needle_len)
{
    embed_u32 surviving = 0u;

    for (embed_word start = 0u; (start + needle_len) <= length; start++)
    {
        if (corpus[start + first_at] != first)
        {
            continue;
        }
        if ((second_at != (embed_word)-1) && (corpus[start + second_at] != second))
        {
            continue;
        }
        surviving++;
    }
    return surviving;
}

#define CASCADE_MAX 6u

static unsigned pick_anchors(const embed_u8 *needle, embed_word needle_len, AnchorPolicy policy, embed_word *offsets,
                             unsigned count)
{
    unsigned taken = 0u;

    while (taken < count)
    {
        embed_word best = needle_len;
        unsigned best_cost = 0xFFFFFFFFu;

        for (embed_word index = 0u; index < needle_len; index++)
        {
            unsigned already = 0u;

            for (unsigned seen = 0u; seen < taken; seen++)
            {
                if (offsets[seen] == index)
                {
                    already = 1u;
                }
            }
            if (already != 0u)
            {
                continue;
            }

            const unsigned cost = anchor_cost(needle[index], policy);

            if (cost < best_cost)
            {
                best_cost = cost;
                best = index;
            }
        }
        if (best == needle_len)
        {
            break;
        }
        offsets[taken] = best;
        taken++;
    }
    return taken;
}

static embed_u32 candidates_n(const embed_u8 *corpus, embed_word length, const embed_u8 *needle,
                              const embed_word *offsets, unsigned count, embed_word needle_len)
{
    embed_u32 surviving = 0u;

    for (embed_word start = 0u; (start + needle_len) <= length; start++)
    {
        unsigned matched = 0u;

        while ((matched < count) && (corpus[start + offsets[matched]] == needle[offsets[matched]]))
        {
            matched++;
        }
        if (matched == count)
        {
            surviving++;
        }
    }
    return surviving;
}

static void report_cascade(const char *name, const embed_u8 *corpus, embed_word corpus_len, embed_word needle_len,
                           AnchorPolicy policy)
{
    if (needle_len >= (corpus_len / 4u))
    {
        return;
    }

    embed_u32 counts[256];
    histogram(corpus, corpus_len, counts);
    orior_field_census(corpus, corpus_len, &s_census);

    const embed_word step = (corpus_len - needle_len) / NEEDLE_SAMPLES;

    for (unsigned count = 1u; count <= CASCADE_MAX; count++)
    {
        double observed = 0.0;
        double predicted = 0.0;
        double squares = 0.0;
        unsigned samples = 0u;

        for (embed_word sample = 0u; sample < NEEDLE_SAMPLES; sample++)
        {
            const embed_u8 *const needle = &corpus[sample * step];
            embed_word offsets[CASCADE_MAX];
            const unsigned taken = pick_anchors(needle, needle_len, policy, offsets, count);

            if (taken < count)
            {
                continue;
            }

            double rate = 1.0;

            for (unsigned index = 0u; index < taken; index++)
            {
                rate *= (double)counts[needle[offsets[index]]] / (double)corpus_len;
            }

            const double excess = (double)candidates_n(corpus, corpus_len, needle, offsets, count, needle_len) - 1.0;

            observed += excess;
            squares += excess * excess;
            predicted += (double)(corpus_len - needle_len + 1u) * rate;
            samples++;
        }

        if (samples == 0u)
        {
            continue;
        }

        const double total = (double)samples;
        const double mean = observed / total;
        const double expect = predicted / total;
        const double variance = (total > 1.0) ? ((squares - (total * mean * mean)) / (total - 1.0)) : 0.0;
        const double error = (variance > 0.0) ? (arith_root(variance) / arith_root(total)) : 0.0;

        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "ancorae_cascade,");
            mmgr_line_put(output_line, name);
            mmgr_line_put(output_line, ",");
            mmgr_line_put(output_line, policy_name(policy));
            mmgr_line_put(output_line, ",");
            mmgr_line_decimal(output_line, (unsigned)needle_len, 1u);
            mmgr_line_put(output_line, ",");
            mmgr_line_decimal(output_line, count, 1u);
            mmgr_line_put(output_line, ",");
            mmgr_line_decimal(output_line, (unsigned)corpus_len, 1u);
            mmgr_line_put(output_line, ",");
            mmgr_line_decimal(output_line, samples, 1u);
            mmgr_line_put(output_line, ",");
            mmgr_line_fixed(output_line, (double)(mean), 3u, 0u, EMBED_FALSE);
            mmgr_line_put(output_line, ",");
            mmgr_line_fixed(output_line, (double)(expect), 4u, 0u, EMBED_FALSE);
            mmgr_line_put(output_line, ",");
            mmgr_line_fixed(output_line, (double)((expect > 0.0) ? (mean / expect) : 0.0), 2u, 0u, EMBED_FALSE);
            mmgr_line_put(output_line, ",");
            mmgr_line_fixed(output_line, (double)((error > 0.0) ? ((mean - expect) / error) : 0.0), 1u, 0u,
                            EMBED_FALSE);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
}

static embed_u32 error_occurrences(const embed_u8 *corpus, embed_word length, const embed_u8 *needle,
                                   embed_word needle_len, const embed_word *offsets, unsigned count, embed_u32 *found)
{
    embed_u32 error = 0u;
    embed_u32 occurrences = 0u;

    for (embed_word start = 0u; (start + needle_len) <= length; start++)
    {
        if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &corpus[start], .other = needle, .bytes = needle_len) != 0)
        {
            continue;
        }
        occurrences++;

        for (unsigned index = 0u; index < count; index++)
        {
            if (corpus[start + offsets[index]] != needle[offsets[index]])
            {
                error++;
                break;
            }
        }
    }
    *found = occurrences;
    return error;
}

static void report_invariant(const char *name, const embed_u8 *corpus, embed_word corpus_len, embed_word needle_len,
                             AnchorPolicy policy)
{
    if ((needle_len == 0u) || (needle_len > corpus_len))
    {
        return;
    }
    orior_field_census(corpus, corpus_len, &s_census);

    const embed_word positions = (corpus_len - needle_len) + 1u;

    const embed_word wanted = (needle_len > 128u) ? 8u : NEEDLE_SAMPLES;
    const embed_word step = (positions > wanted) ? (positions / wanted) : 1u;

    for (unsigned count = 1u; count <= CASCADE_MAX; count++)
    {
        embed_u32 checked = 0u;
        embed_u32 error = 0u;
        unsigned samples = 0u;

        for (embed_word at = 0u; at < positions; at += step)
        {
            const embed_u8 *const needle = &corpus[at];
            embed_word offsets[CASCADE_MAX];
            const unsigned taken = pick_anchors(needle, needle_len, policy, offsets, count);

            if (taken < count)
            {
                continue;
            }

            embed_u32 found = 0u;

            error += error_occurrences(corpus, corpus_len, needle, needle_len, offsets, count, &found);
            checked += found;
            samples++;
        }

        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "ancorae_invariant,");
            mmgr_line_put(output_line, name);
            mmgr_line_put(output_line, ",");
            mmgr_line_put(output_line, policy_name(policy));
            mmgr_line_put(output_line, ",");
            mmgr_line_decimal(output_line, (unsigned)needle_len, 1u);
            mmgr_line_put(output_line, ",");
            mmgr_line_decimal(output_line, count, 1u);
            mmgr_line_put(output_line, ",");
            mmgr_line_decimal(output_line, (unsigned)corpus_len, 1u);
            mmgr_line_put(output_line, ",");
            mmgr_line_decimal(output_line, samples, 1u);
            mmgr_line_put(output_line, ",");
            mmgr_line_decimal(output_line, checked, 1u);
            mmgr_line_put(output_line, ",");
            mmgr_line_decimal(output_line, error, 1u);
            mmgr_line_put(output_line, ",");
            mmgr_line_put(output_line, (checked == 0u) ? "none" : ((error == 0u) ? "pass" : "BROKEN"));
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
}

static void report(const char *name, const embed_u8 *corpus, embed_word corpus_len, embed_word needle_len,
                   embed_word anchor_stride, AnchorPolicy policy)
{
    if (needle_len >= (corpus_len / 4u))
    {
        return;
    }

    embed_u32 counts[256];
    histogram(corpus, corpus_len, counts);
    orior_field_census(corpus, corpus_len, &s_census);

    double one_total = 0.0;
    double two_total = 0.0;
    double two_squares = 0.0;
    double predicted_total = 0.0;
    unsigned samples = 0u;

    const embed_word step = (corpus_len - needle_len) / NEEDLE_SAMPLES;

    for (embed_word sample = 0u; sample < NEEDLE_SAMPLES; sample++)
    {
        const embed_word at = sample * step;
        const embed_u8 *const needle = &corpus[at];

        const embed_word first_at = cheapest_offset(needle, needle_len, needle_len, policy);

        embed_word second_at;

        if (anchor_stride == 0u)
        {
            second_at = cheapest_offset(needle, needle_len, first_at, policy);
        }
        else
        {
            second_at = first_at + anchor_stride;
            if (second_at >= needle_len)
            {
                continue;
            }
        }

        if ((first_at == needle_len) || (second_at == needle_len))
        {
            continue;
        }

        const embed_u32 one =
            candidates(corpus, corpus_len, needle[first_at], first_at, 0u, (embed_word)-1, needle_len);
        const embed_u32 two =
            candidates(corpus, corpus_len, needle[first_at], first_at, needle[second_at], second_at, needle_len);

        const double positions = (double)(corpus_len - needle_len + 1u);
        const double second_rate = (double)counts[needle[second_at]] / (double)corpus_len;

        const double two_excess = (double)two - 1.0;

        one_total += (double)one;
        two_total += two_excess;
        two_squares += two_excess * two_excess;
        predicted_total += ((double)one - 1.0) * second_rate;
        (void)positions;
        samples++;
    }

    if (samples == 0u)
    {
        return;
    }

    const double count = (double)samples;
    const double one_mean = (one_total / count) - 1.0;
    const double two_mean = two_total / count;
    const double predicted_mean = predicted_total / count;
    const double skip = (one_mean > 0.0) ? ((double)corpus_len / one_mean) : 0.0;
    const double independence = (predicted_mean > 0.0) ? (two_mean / predicted_mean) : 0.0;

    const double variance = (count > 1.0) ? ((two_squares - (count * two_mean * two_mean)) / (count - 1.0)) : 0.0;
    const double stderr_two = (variance > 0.0) ? (arith_root(variance) / arith_root(count)) : 0.0;

    const double zscore = (stderr_two > 0.0) ? ((two_mean - predicted_mean) / stderr_two) : 0.0;

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "ancorae_sift,");
        mmgr_line_put(output_line, name);
        mmgr_line_put(output_line, ",");
        mmgr_line_put(output_line, policy_name(policy));
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, (unsigned)needle_len, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, (unsigned)anchor_stride, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, (unsigned)corpus_len, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, samples, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(one_mean), 2u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(two_mean), 2u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(predicted_mean), 2u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(skip), 1u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(independence), 2u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(stderr_two), 3u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(zscore), 1u, 0u, EMBED_FALSE);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

static void report_domain(const char *name, const embed_u8 *corpus, embed_word corpus_len, embed_word needle_len)
{
    embed_u32 counts[256];
    unsigned distinct = 0u;
    double shannon = 0.0;
    double collision = 0.0;

    histogram(corpus, corpus_len, counts);

    for (unsigned byte = 0u; byte < 256u; byte++)
    {
        if (counts[byte] == 0u)
        {
            continue;
        }

        const double share = (double)counts[byte] / (double)corpus_len;

        distinct++;
        shannon -= share * arith_log2(share);
        collision += share * share;
    }

    const double positions = (double)((corpus_len - needle_len) + 1u);

    double shares[256];
    unsigned carried = 0u;

    for (unsigned byte = 0u; byte < 256u; byte++)
    {
        if (counts[byte] != 0u)
        {
            shares[carried] = (double)counts[byte] / (double)corpus_len;
            carried++;
        }
    }
    for (unsigned outer = 1u; outer < carried; outer++)
    {
        const double outer_share = shares[outer];
        unsigned inner = outer;

        while ((inner > 0u) && (shares[inner - 1u] > outer_share))
        {
            shares[inner] = shares[inner - 1u];
            inner--;
        }
        shares[inner] = outer_share;
    }

    double expected_min = 0.0;
    double previous = 0.0;
    double heavier = 1.0;

    for (unsigned index = 0u; index < carried; index++)
    {
        expected_min += (shares[index] - previous) * arith_pow(heavier, (double)needle_len);
        heavier -= shares[index];
        previous = shares[index];
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "ancorae_domain,");
        mmgr_line_put(output_line, name);
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, (unsigned)corpus_len, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, (unsigned)needle_len, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, distinct, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(shannon), 4u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(-arith_log2(collision)), 4u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(collision), 6u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(1.0 / collision), 2u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(positions * collision), 3u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(expected_min), 8u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)((expected_min > 0.0) ? (collision / expected_min) : 0.0), 3u, 0u,
                        EMBED_FALSE);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

static void report_refutation(const char *name, const embed_u8 *corpus, embed_word corpus_len, embed_word needle_len,
                              AnchorPolicy policy)
{
    if (needle_len >= (corpus_len / 4u))
    {
        return;
    }

    embed_u32 counts[256];
    histogram(corpus, corpus_len, counts);
    orior_field_census(corpus, corpus_len, &s_census);

    double collision = 0.0;

    for (unsigned byte = 0u; byte < 256u; byte++)
    {
        const double share = (double)counts[byte] / (double)corpus_len;

        collision += share * share;
    }

    const embed_word step = (corpus_len - needle_len) / NEEDLE_SAMPLES;
    double refuted = 0.0;
    double observations = 0.0;
    unsigned samples = 0u;

    for (embed_word sample = 0u; sample < NEEDLE_SAMPLES; sample++)
    {
        const embed_u8 *const needle = &corpus[sample * step];
        const embed_word anchor = cheapest_offset(needle, needle_len, needle_len, policy);

        if (anchor == needle_len)
        {
            continue;
        }

        embed_u32 inside[256];

        for (unsigned byte = 0u; byte < 256u; byte++)
        {
            inside[byte] = 0u;
        }
        for (embed_word index = 0u; index < needle_len; index++)
        {
            inside[needle[index]]++;
        }

        for (embed_word start = 0u; (start + needle_len) <= corpus_len; start++)
        {
            const embed_u8 seen = corpus[start + anchor];

            refuted += (double)needle_len - (double)inside[seen];
            observations += 1.0;
        }
        samples++;
    }

    if (samples == 0u)
    {
        return;
    }

    const double mean = refuted / observations;
    const double predicted = (double)needle_len * (1.0 - collision);

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "ancorae_refutation,");
        mmgr_line_put(output_line, name);
        mmgr_line_put(output_line, ",");
        mmgr_line_put(output_line, policy_name(policy));
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, (unsigned)needle_len, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, (unsigned)corpus_len, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, samples, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(mean), 4u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(predicted), 4u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)((predicted > 0.0) ? (mean / predicted) : 0.0), 3u, 0u, EMBED_FALSE);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

#define WIDEST_SYMBOL 16u

static embed_u32 s_width_counts[1u << WIDEST_SYMBOL];

static void report_widths(const char *name, const embed_u8 *corpus, embed_word corpus_len)
{
    const embed_word total_bits = corpus_len * 8u;

    for (unsigned width = 1u; width <= WIDEST_SYMBOL; width++)
    {
        if ((width != 1u) && (width != 2u) && (width != 3u) && (width != 4u) && (width != 6u) && (width != 8u) &&
            (width != 12u) && (width != 16u))
        {
            continue;
        }

        const embed_u32 values = 1u << width;

        for (embed_u32 value = 0u; value < values; value++)
        {
            s_width_counts[value] = 0u;
        }

        embed_word drawn = 0u;

        for (embed_word bit = 0u; (bit + width) <= total_bits; bit++)
        {
            embed_u32 symbol = 0u;

            for (unsigned step = 0u; step < width; step++)
            {
                const embed_word at = bit + step;
                const unsigned corpus_bit = (corpus[at / 8u] >> (7u - (at % 8u))) & 1u;

                symbol = (symbol << 1) | corpus_bit;
            }
            s_width_counts[symbol]++;
            drawn++;
        }

        double collision = 0.0;
        unsigned distinct = 0u;

        for (embed_u32 value = 0u; value < values; value++)
        {
            if (s_width_counts[value] == 0u)
            {
                continue;
            }

            const double share = (double)s_width_counts[value] / (double)drawn;

            distinct++;
            collision += share * share;
        }

        const double renyi = -arith_log2(collision);

        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "ancorae_width,");
            mmgr_line_put(output_line, name);
            mmgr_line_put(output_line, ",");
            mmgr_line_decimal(output_line, (unsigned)corpus_len, 1u);
            mmgr_line_put(output_line, ",");
            mmgr_line_decimal(output_line, width, 1u);
            mmgr_line_put(output_line, ",");
            mmgr_line_decimal(output_line, values, 1u);
            mmgr_line_put(output_line, ",");
            mmgr_line_decimal(output_line, distinct, 1u);
            mmgr_line_put(output_line, ",");
            mmgr_line_fixed(output_line, (double)(renyi), 4u, 0u, EMBED_FALSE);
            mmgr_line_put(output_line, ",");
            mmgr_line_fixed(output_line, (double)(renyi / (double)width), 4u, 0u, EMBED_FALSE);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    const embed_word english_len = fill_from_text(s_english_corpus, s_english, CORPUS_BYTES);
    const embed_word structured_len = fill_from_text(s_structured_corpus, s_structured, CORPUS_BYTES);
    const embed_word periodic_len = fill_periodic(s_periodic_corpus, CORPUS_BYTES);

    fill_uniform(s_uniform_corpus, CORPUS_BYTES);
    fill_random_costs();

    for (embed_word index = 0u; index < CORPUS_BYTES; index++)
    {
        s_flat_corpus[index] = (embed_u8)'A';
    }

    static const AnchorPolicy policies[] = {ANCHOR_BY_MAGNITUDE, ANCHOR_BY_RANDOM, ANCHOR_BY_MAXIMUM_ENTROPY};

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "bench,corpus,policy,needle_len,stride,corpus_bytes,samples,one_anchor,two_anchor,"
                                   "predicted,skip,independence,stderr,z");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line,
                      "bench,corpus,policy,needle_len,anchors,corpus_bytes,samples,candidates,predicted,ratio,z");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line,
                      "bench,corpus,policy,needle_len,anchors,corpus_bytes,samples,occurrences,errored,verdict");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "bench,corpus,corpus_bytes,needle_len,distinct,shannon,renyi2,collision,effective_"
                                   "alphabet,predicted_maxent,oracle_rate,ceiling");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    report_domain("english", s_english_corpus, english_len, 16u);
    report_domain("structured", s_structured_corpus, structured_len, 16u);
    report_domain("periodic16", s_periodic_corpus, periodic_len, 16u);
    report_domain("uniform", s_uniform_corpus, CORPUS_BYTES, 16u);
    report_domain("flat", s_flat_corpus, CORPUS_BYTES, 16u);

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "bench,corpus,corpus_bytes,symbol_bits,alphabet,distinct,renyi2,renyi2_per_bit");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    report_widths("english", s_english_corpus, english_len);
    report_widths("structured", s_structured_corpus, structured_len);
    report_widths("periodic16", s_periodic_corpus, periodic_len);
    report_widths("uniform", s_uniform_corpus, CORPUS_BYTES);
    report_widths("flat", s_flat_corpus, CORPUS_BYTES);

    static const embed_word lengths[] = {4u, 8u, 16u, 32u, 64u, 128u, 256u};

    static const embed_word strides[] = {0u, 1u, 2u, 3u, 4u, 5u, 7u, 8u, 11u, 13u, 16u, 17u};

    static const embed_word limits[] = {1u, 2u, 3u, 4u, 16u, 64u, 256u, 1024u, CORPUS_BYTES};

    for (embed_word which_policy = 0u; which_policy < (EMBED_SIZEOF(policies) / EMBED_SIZEOF(policies[0]));
         which_policy++)
    {
        const AnchorPolicy policy = policies[which_policy];

        for (embed_word index = 0u; index < (EMBED_SIZEOF(lengths) / EMBED_SIZEOF(lengths[0])); index++)
        {
            for (embed_word which = 0u; which < (EMBED_SIZEOF(strides) / EMBED_SIZEOF(strides[0])); which++)
            {
                report("english", s_english_corpus, english_len, lengths[index], strides[which], policy);
                report("structured", s_structured_corpus, structured_len, lengths[index], strides[which], policy);
                report("periodic16", s_periodic_corpus, periodic_len, lengths[index], strides[which], policy);
                report("uniform", s_uniform_corpus, CORPUS_BYTES, lengths[index], strides[which], policy);
            }

            report_cascade("english", s_english_corpus, english_len, lengths[index], policy);
            report_cascade("structured", s_structured_corpus, structured_len, lengths[index], policy);
            report_cascade("periodic16", s_periodic_corpus, periodic_len, lengths[index], policy);
            report_cascade("uniform", s_uniform_corpus, CORPUS_BYTES, lengths[index], policy);

            report_cascade("flat", s_flat_corpus, CORPUS_BYTES, lengths[index], policy);

            report_refutation("english", s_english_corpus, english_len, lengths[index], policy);
            report_refutation("structured", s_structured_corpus, structured_len, lengths[index], policy);
            report_refutation("periodic16", s_periodic_corpus, periodic_len, lengths[index], policy);
            report_refutation("uniform", s_uniform_corpus, CORPUS_BYTES, lengths[index], policy);
            report_refutation("flat", s_flat_corpus, CORPUS_BYTES, lengths[index], policy);
        }

        for (embed_word index = 0u; index < (EMBED_SIZEOF(limits) / EMBED_SIZEOF(limits[0])); index++)
        {
            report_invariant("english", s_english_corpus, english_len, limits[index], policy);
            report_invariant("structured", s_structured_corpus, structured_len, limits[index], policy);
            report_invariant("periodic16", s_periodic_corpus, periodic_len, limits[index], policy);
            report_invariant("uniform", s_uniform_corpus, CORPUS_BYTES, limits[index], policy);
            report_invariant("flat", s_flat_corpus, CORPUS_BYTES, limits[index], policy);
        }
    }
    return 0;
}
