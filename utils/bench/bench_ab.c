// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "../../includes/base/arith/arith.h"
#include "../../includes/codecs/sha256/sha256.h"
#include "../../includes/compute/instrument/orior/orior.h"
#include "../../includes/platform/platform.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"

#include "cellularum_laboro/cellularum_laboro.h"

#define AB_CORPUS_BYTES 4096u

#define AB_SAMPLES 64u

#define AB_MAX_NEEDLE 256u

#define AB_FILE_BYTES (1u << 20)

#define AB_FILE_UNITS (1u << 18)

#define AB_TOKEN_BUDGET 25000u

typedef struct
{
    embed_u64 reads;
    embed_u32 found;
} AbResult;

static embed_u8 s_ab_english[AB_CORPUS_BYTES];
static embed_u8 s_ab_structured[AB_CORPUS_BYTES];
static embed_u8 s_ab_periodic[AB_CORPUS_BYTES];
static embed_u8 s_ab_uniform[AB_CORPUS_BYTES];

static embed_u8 s_ab_mixed[AB_CORPUS_BYTES];

static const char s_ab_prose[] =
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
    "made camp where they was and did not risk the descent in darkness. the fire took a long "
    "while to catch because everything was wet, and when it did catch it smoked badly and gave "
    "very little heat, but it was something to sit beside and they were both glad of it. in the "
    "morning the sky had cleared completely and the grass was heavy with water that soaked their "
    "boots within the first few steps. neither of them mentioned the conversation of the previous "
    "evening, though both remembered it, and they walked down toward the village in a silence "
    "that was comfortable and not awkward. the bakery was already open when they arrived and "
    "the smell of it reached them from a considerable distance up the road, which improved their "
    "mood more than anything either of them could have said. ";

static const char s_ab_source[] = "static void walk_rows(const uint8_t *bytes, size_t length, uint32_t *counts)\n"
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
                                  "}\n";

static embed_word ab_fill_text(embed_u8 *into, const char *text, embed_word length)
{
    const embed_word available =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const embed_word usable = (available < length) ? available : length;

    for (embed_word index = 0u; index < usable; index++)
    {
        into[index] = (embed_u8)text[index];
    }
    return usable;
}

static embed_word ab_fill_periodic(embed_u8 *into, embed_word length)
{
    static const char digits[] = "0123456789abcdef";
    const embed_word records = length / 16u;

    for (embed_word record = 0u; record < records; record++)
    {
        embed_u8 *const at = &into[record * 16u];
        const embed_word counter = record * 2654435761u;

        at[0] = (embed_u8)digits[(counter >> 12) & 0xFu];
        at[1] = (embed_u8)digits[(counter >> 8) & 0xFu];
        at[2] = (embed_u8)digits[(counter >> 4) & 0xFu];
        at[3] = (embed_u8)digits[counter & 0xFu];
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
    return records * 16u;
}

static void ab_fill_uniform(embed_u8 *into, embed_word length)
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

static AbResult ab_naive(const embed_u8 *corpus, embed_word corpus_len, const embed_u8 *needle, embed_word needle_len)
{
    AbResult result = {0u, 0u};

    for (embed_word start = 0u; (start + needle_len) <= corpus_len; start++)
    {
        embed_word index = 0u;

        while (index < needle_len)
        {
            result.reads++;
            if (corpus[start + index] != needle[index])
            {
                break;
            }
            index++;
        }
        if (index == needle_len)
        {
            result.found++;
        }
    }
    return result;
}

static AbResult ab_kmp(const embed_u8 *corpus, embed_word corpus_len, const embed_u8 *needle, embed_word needle_len)
{
    static embed_word border[AB_MAX_NEEDLE];
    AbResult result = {0u, 0u};
    embed_word length = 0u;

    border[0] = 0u;
    for (embed_word index = 1u; index < needle_len; index++)
    {
        while ((length > 0u) && (needle[index] != needle[length]))
        {
            length = border[length - 1u];
        }
        if (needle[index] == needle[length])
        {
            length++;
        }
        border[index] = length;
    }

    embed_word state = 0u;

    for (embed_word at = 0u; at < corpus_len; at++)
    {
        const embed_u8 seen = corpus[at];

        result.reads++;
        while ((state > 0u) && (seen != needle[state]))
        {
            state = border[state - 1u];
        }
        if (seen == needle[state])
        {
            state++;
        }
        if (state == needle_len)
        {
            result.found++;
            state = border[state - 1u];
        }
    }
    return result;
}

static AbResult ab_anchored(const embed_u8 *corpus, embed_word corpus_len, const embed_u8 *needle,
                            embed_word needle_len, embed_word anchor)
{
    embed_word advance[256];
    AbResult result = {0u, 0u};

    for (unsigned byte = 0u; byte < 256u; byte++)
    {
        advance[byte] = anchor + 1u;
    }
    for (embed_word index = 0u; index < anchor; index++)
    {
        advance[needle[index]] = anchor - index;
    }

    embed_word start = 0u;

    while ((start + needle_len) <= corpus_len)
    {
        const embed_u8 seen = corpus[start + anchor];

        result.reads++;
        if (seen == needle[anchor])
        {
            embed_word index = 0u;

            while (index < needle_len)
            {
                if (index != anchor)
                {
                    result.reads++;
                    if (corpus[start + index] != needle[index])
                    {
                        break;
                    }
                }
                index++;
            }
            if (index == needle_len)
            {
                result.found++;
            }
            start++;
        }
        else
        {
            start += advance[seen];
        }
    }
    return result;
}

static AbResult ab_horspool_rare(const embed_u8 *corpus, embed_word corpus_len, const embed_u8 *needle,
                                 embed_word needle_len, embed_word rare)
{
    embed_word advance[256];
    AbResult result = {0u, 0u};
    const embed_word anchor = needle_len - 1u;

    for (unsigned byte = 0u; byte < 256u; byte++)
    {
        advance[byte] = anchor + 1u;
    }
    for (embed_word index = 0u; index < anchor; index++)
    {
        advance[needle[index]] = anchor - index;
    }

    embed_word start = 0u;

    while ((start + needle_len) <= corpus_len)
    {
        const embed_u8 seen = corpus[start + anchor];

        result.reads++;
        if (seen != needle[anchor])
        {
            start += advance[seen];
            continue;
        }

        if (rare != anchor)
        {
            result.reads++;
            if (corpus[start + rare] != needle[rare])
            {
                start++;
                continue;
            }
        }

        embed_word index = 0u;

        while (index < needle_len)
        {
            if ((index != anchor) && (index != rare))
            {
                result.reads++;
                if (corpus[start + index] != needle[index])
                {
                    break;
                }
            }
            index++;
        }
        if (index == needle_len)
        {
            result.found++;
        }
        start++;
    }
    return result;
}

static embed_word ab_best_anchor(const embed_u8 *needle, embed_word length, const double *frequency)
{
    embed_word best = length - 1u;
    double best_value = -1.0;

    for (embed_word anchor = 0u; anchor < length; anchor++)
    {
        embed_word advance[256];

        for (unsigned byte = 0u; byte < 256u; byte++)
        {
            advance[byte] = anchor + 1u;
        }
        for (embed_word index = 0u; index < anchor; index++)
        {
            advance[needle[index]] = anchor - index;
        }
        advance[needle[anchor]] = 1u;

        double value = 0.0;

        for (unsigned byte = 0u; byte < 256u; byte++)
        {
            value += frequency[byte] * (double)advance[byte];
        }
        if (value > best_value)
        {
            best_value = value;
            best = anchor;
        }
    }
    return best;
}

static AbResult ab_interrogative(const embed_u8 *corpus, embed_word corpus_len, const embed_u8 *needle,
                                 embed_word needle_len, embed_u32 *carried)
{
    embed_u32 local_count[256];
    embed_u32 *const seen_count = (carried != EMBED_NULL) ? carried : local_count;
    double estimate[256];
    embed_word advance[256];
    AbResult result = {0u, 0u};

    if (carried == EMBED_NULL)
    {
        for (unsigned byte = 0u; byte < 256u; byte++)
        {
            local_count[byte] = 1u;
        }
    }

    double total = 0.0;

    for (unsigned byte = 0u; byte < 256u; byte++)
    {
        total += (double)seen_count[byte];
    }
    embed_word anchor = needle_len - 1u;
    embed_word since_review = 0u;
    embed_word start = 0u;

    for (unsigned byte = 0u; byte < 256u; byte++)
    {
        advance[byte] = anchor + 1u;
    }
    for (embed_word index = 0u; index < anchor; index++)
    {
        advance[needle[index]] = anchor - index;
    }
    advance[needle[anchor]] = 1u;

    while ((start + needle_len) <= corpus_len)
    {
        const embed_u8 answer = corpus[start + anchor];

        result.reads++;
        seen_count[answer]++;
        total += 1.0;
        since_review++;

        if (answer == needle[anchor])
        {
            embed_word index = 0u;

            while (index < needle_len)
            {
                if (index != anchor)
                {
                    result.reads++;
                    seen_count[corpus[start + index]]++;
                    total += 1.0;
                    if (corpus[start + index] != needle[index])
                    {
                        break;
                    }
                }
                index++;
            }
            if (index == needle_len)
            {
                result.found++;
            }
            start++;
        }
        else
        {
            start += advance[answer];
        }

        if (since_review < needle_len)
        {
            continue;
        }
        since_review = 0u;

        for (unsigned byte = 0u; byte < 256u; byte++)
        {
            estimate[byte] = (double)seen_count[byte] / total;
        }

        const embed_word chosen = ab_best_anchor(needle, needle_len, estimate);

        if (chosen != anchor)
        {
            anchor = chosen;
        }
        for (unsigned byte = 0u; byte < 256u; byte++)
        {
            advance[byte] = anchor + 1u;
        }
        for (embed_word index = 0u; index < anchor; index++)
        {
            advance[needle[index]] = anchor - index;
        }
        advance[needle[anchor]] = 1u;
    }
    return result;
}

static AbResult ab_distance_only(const embed_u8 *corpus, embed_word corpus_len, const embed_u8 *needle,
                                 embed_word needle_len, double *carried, unsigned steer, unsigned pull_to_center,
                                 double gain_now, double gain_history, double gain_trend)
{
    double local_value[AB_MAX_NEEDLE];
    double *const value = (carried != EMBED_NULL) ? carried : local_value;
    embed_word advance[256];
    AbResult result = {0u, 0u};

    double recent = 0.0;
    double settled = 0.0;
    embed_word since_reset = 0u;

    double background = (double)needle_len / 2.0;

    double history[AB_MAX_NEEDLE];
    double last_error[AB_MAX_NEEDLE];

    for (embed_word offset = 0u; offset < needle_len; offset++)
    {
        history[offset] = 0.0;
        last_error[offset] = 0.0;
    }

    if (carried == EMBED_NULL)
    {
        for (embed_word offset = 0u; offset < needle_len; offset++)
        {
            value[offset] = (double)(offset + 1u);
        }
    }

    embed_word anchor = needle_len - 1u;
    embed_word since_review = 0u;
    embed_word start = 0u;

    for (unsigned byte = 0u; byte < 256u; byte++)
    {
        advance[byte] = anchor + 1u;
    }
    for (embed_word index = 0u; index < anchor; index++)
    {
        advance[needle[index]] = anchor - index;
    }
    advance[needle[anchor]] = 1u;

    while ((start + needle_len) <= corpus_len)
    {
        const embed_u8 answer = corpus[start + anchor];
        embed_word traveled;

        result.reads++;
        since_review++;

        if (answer == needle[anchor])
        {
            embed_word index = 0u;

            while (index < needle_len)
            {
                if (index != anchor)
                {
                    result.reads++;
                    if (corpus[start + index] != needle[index])
                    {
                        break;
                    }
                }
                index++;
            }
            if (index == needle_len)
            {
                result.found++;
            }
            traveled = 1u;
        }
        else
        {
            traveled = advance[answer];
        }
        start += traveled;

        embed_word previous = needle_len;

        for (embed_word offset = 0u; offset < needle_len; offset++)
        {
            const double would_travel =
                (needle[offset] == answer)
                    ? 1.0
                    : ((previous == needle_len) ? (double)(offset + 1u) : (double)(offset - previous));

            if (gain_trend < 0.0)
            {
                const double excess = would_travel - background;
                const double deadband = 0.25 * background;

                if ((excess > deadband) || (excess < -deadband))
                {
                    value[offset] += gain_now * (would_travel - value[offset]);
                }
                else
                {
                    value[offset] += gain_history * ((double)(offset + 1u) - value[offset]);
                }
                if (needle[offset] == answer)
                {
                    previous = offset;
                }
                continue;
            }

            const double error = would_travel - value[offset];
            const double trend = error - last_error[offset];

            history[offset] += error;
            if (history[offset] > 64.0)
            {
                history[offset] = 64.0;
            }
            if (history[offset] < -64.0)
            {
                history[offset] = -64.0;
            }

            value[offset] += (gain_now * error) + (gain_history * history[offset]) + (gain_trend * trend);
            last_error[offset] = error;

            if (needle[offset] == answer)
            {
                previous = offset;
            }
        }

        recent += 0.30 * ((double)traveled - recent);
        settled += 0.02 * ((double)traveled - settled);
        background += 0.02 * ((double)traveled - background);
        since_reset++;

        if ((steer != 0u) && (since_reset > (4u * needle_len)) && (recent < (0.6 * settled)))
        {
            for (embed_word offset = 0u; offset < needle_len; offset++)
            {
                value[offset] = (double)(offset + 1u);
            }
            recent = 0.0;
            settled = 0.0;
            since_reset = 0u;
            since_review = 8u;
        }

        if (since_review < 8u)
        {
            continue;
        }
        since_review = 0u;

        embed_word best = anchor;

        if (pull_to_center != 0u)
        {
            double mass = 0.0;
            double moment = 0.0;

            for (embed_word offset = 0u; offset < needle_len; offset++)
            {
                mass += value[offset];
                moment += value[offset] * (double)offset;
            }
            best = (mass > 0.0) ? (embed_word)((moment / mass) + 0.5) : anchor;
            if (best >= needle_len)
            {
                best = needle_len - 1u;
            }
        }
        else
        {
            for (embed_word offset = 0u; offset < needle_len; offset++)
            {
                if (value[offset] > value[best])
                {
                    best = offset;
                }
            }
        }
        if (best == anchor)
        {
            continue;
        }
        anchor = best;

        for (unsigned byte = 0u; byte < 256u; byte++)
        {
            advance[byte] = anchor + 1u;
        }
        for (embed_word index = 0u; index < anchor; index++)
        {
            advance[needle[index]] = anchor - index;
        }
        advance[needle[anchor]] = 1u;
    }
    return result;
}

static AbResult ab_free_order(const embed_u8 *corpus, embed_word corpus_len, const embed_u8 *needle,
                              embed_word needle_len, embed_word stride, embed_word *depth, unsigned confirm,
                              embed_u64 *mirror)
{
    static embed_u8 alive[AB_CORPUS_BYTES];
    AbResult result = {0u, 0u};

    if ((needle_len == 0u) || (corpus_len < needle_len))
    {
        *depth = 0u;
        return result;
    }

    const embed_word alignments = (corpus_len - needle_len) + 1u;

    for (embed_word start = 0u; start < alignments; start++)
    {
        alive[start] = 1u;
    }

    for (embed_word at = 0u; at < corpus_len; at += stride)
    {
        const embed_u8 answer = corpus[at];
        const embed_word lowest = (at >= (needle_len - 1u)) ? ((at - needle_len) + 1u) : 0u;
        const embed_word highest = (at < alignments) ? at : (alignments - 1u);

        result.reads++;

        for (embed_word start = lowest; start <= highest; start++)
        {
            if ((alive[start] != 0u) && (needle[at - start] != answer))
            {
                alive[start] = 0u;
            }
        }
    }

    if (mirror != EMBED_NULL)
    {
        for (embed_word start = 0u; start < alignments; start++)
        {
            if (alive[start] == 0u)
            {
                continue;
            }
            for (embed_word past = 0u; past < corpus_len; past += stride)
            {
                if ((past < start) || ((past - start) >= needle_len))
                {
                    continue;
                }
                if (needle[past - start] != corpus[past])
                {
                    (*mirror)++;
                }
            }
        }
    }

    *depth = 0u;

    for (embed_word start = 0u; start < alignments; start++)
    {
        if (alive[start] == 0u)
        {
            continue;
        }
        (*depth)++;

        if (confirm == 0u)
        {
            result.found++;
            continue;
        }

        embed_word index = 0u;

        while (index < needle_len)
        {
            if ((((start + index) % stride) != 0u))
            {
                result.reads++;
                if (corpus[start + index] != needle[index])
                {
                    break;
                }
            }
            else if (corpus[start + index] != needle[index])
            {
                break;
            }
            index++;
        }
        if (index == needle_len)
        {
            result.found++;
        }
    }

    return result;
}

static AbResult ab_adaptive(const embed_u8 *corpus, embed_word corpus_len, const embed_u8 *needle,
                            embed_word needle_len, embed_word *probes, embed_u64 *mirror)
{
    static embed_u8 alive[AB_CORPUS_BYTES];
    static embed_u8 probed[AB_CORPUS_BYTES];
    static embed_u32 before[AB_CORPUS_BYTES + 1u];
    AbResult result = {0u, 0u};

    *probes = 0u;
    if ((needle_len == 0u) || (corpus_len < needle_len))
    {
        return result;
    }

    const embed_word alignments = (corpus_len - needle_len) + 1u;
    embed_word living = alignments;

    for (embed_word start = 0u; start < alignments; start++)
    {
        alive[start] = 1u;
    }
    for (embed_word at = 0u; at < corpus_len; at++)
    {
        probed[at] = 0u;
    }

    unsigned stalled = 0u;

    while ((living > 1u) && (stalled < 2u))
    {
        before[0] = 0u;
        for (embed_word start = 0u; start < alignments; start++)
        {
            before[start + 1u] = before[start] + (embed_u32)alive[start];
        }

        embed_word chosen = corpus_len;
        embed_u32 best = 0u;

        for (embed_word at = 0u; at < corpus_len; at++)
        {
            if (probed[at] != 0u)
            {
                continue;
            }

            const embed_word lowest = (at >= (needle_len - 1u)) ? ((at - needle_len) + 1u) : 0u;
            const embed_word highest = (at < alignments) ? at : (alignments - 1u);

            if (lowest > highest)
            {
                continue;
            }

            const embed_u32 covered = before[highest + 1u] - before[lowest];

            if (covered > best)
            {
                best = covered;
                chosen = at;
            }
        }

        if ((chosen == corpus_len) || (best == 0u))
        {
            break;
        }

        const embed_u8 answer = corpus[chosen];
        const embed_word lowest = (chosen >= (needle_len - 1u)) ? ((chosen - needle_len) + 1u) : 0u;
        const embed_word highest = (chosen < alignments) ? chosen : (alignments - 1u);
        embed_word killed = 0u;

        probed[chosen] = 1u;
        result.reads++;
        (*probes)++;

        for (embed_word start = lowest; start <= highest; start++)
        {
            if ((alive[start] != 0u) && (needle[chosen - start] != answer))
            {
                alive[start] = 0u;
                killed++;
            }
        }
        living -= killed;
        stalled = (killed == 0u) ? (stalled + 1u) : 0u;
    }

    for (embed_word start = 0u; start < alignments; start++)
    {
        if (alive[start] == 0u)
        {
            continue;
        }

        if (mirror != EMBED_NULL)
        {
            for (embed_word at = 0u; at < corpus_len; at++)
            {
                if ((probed[at] == 0u) || (at < start) || ((at - start) >= needle_len))
                {
                    continue;
                }
                if (needle[at - start] != corpus[at])
                {
                    (*mirror)++;
                }
            }
        }

        embed_word index = 0u;

        while (index < needle_len)
        {
            if (probed[start + index] == 0u)
            {
                result.reads++;
                if (corpus[start + index] != needle[index])
                {
                    break;
                }
            }
            else if (corpus[start + index] != needle[index])
            {
                break;
            }
            index++;
        }
        if (index == needle_len)
        {
            result.found++;
        }
    }
    return result;
}

#define AB_DISCOVER_READS 512u

static void ab_draw_noise(embed_u8 *into, embed_word length, embed_u64 salt)
{
    embed_u8 seed[16];
    embed_u8 digest[SHA256_BYTES];
    embed_word written = 0u;
    embed_u64 block = 0u;

    while (written < length)
    {
        for (unsigned index = 0u; index < 8u; index++)
        {
            seed[index] = (embed_u8)((salt >> (56u - (index * 8u))) & 0xFFu);
            seed[8u + index] = (embed_u8)((block >> (56u - (index * 8u))) & 0xFFu);
        }
        sha256(seed, EMBED_SIZEOF(seed), digest);

        for (unsigned index = 0u; (index < SHA256_BYTES) && (written < length); index++)
        {
            into[written] = digest[index];
            written++;
        }
        block++;
    }
}

static double ab_shift_survey(const embed_u8 *corpus, embed_word corpus_len, unsigned *found, double *peak,
                              embed_word *peak_shift)
{
    static embed_word spots[AB_DISCOVER_READS];
    static embed_u8 seen[AB_DISCOVER_READS];
    static embed_u32 tests[AB_CORPUS_BYTES];
    static embed_u32 agrees[AB_CORPUS_BYTES];
    static embed_u8 noise[AB_DISCOVER_READS * 2u];

    ab_draw_noise(noise, EMBED_SIZEOF(noise), 0xD15C0FEEuLL);

    for (unsigned index = 0u; index < AB_DISCOVER_READS; index++)
    {
        const embed_u32 drawn = ((embed_u32)noise[index * 2u] << 8) | (embed_u32)noise[(index * 2u) + 1u];

        spots[index] = (embed_word)(drawn % (embed_u32)corpus_len);
        seen[index] = corpus[spots[index]];
    }

    for (embed_word shift = 0u; shift < corpus_len; shift++)
    {
        tests[shift] = 0u;
        agrees[shift] = 0u;
    }

    double collision = 0.0;
    embed_u32 counts[256];

    for (unsigned byte = 0u; byte < 256u; byte++)
    {
        counts[byte] = 0u;
    }
    for (embed_word index = 0u; index < corpus_len; index++)
    {
        counts[corpus[index]]++;
    }
    for (unsigned byte = 0u; byte < 256u; byte++)
    {
        const double share = (double)counts[byte] / (double)corpus_len;

        collision += share * share;
    }

    for (unsigned left = 0u; left < AB_DISCOVER_READS; left++)
    {
        for (unsigned right = left + 1u; right < AB_DISCOVER_READS; right++)
        {
            const embed_word apart =
                (spots[left] > spots[right]) ? (spots[left] - spots[right]) : (spots[right] - spots[left]);
            if (apart == 0u)
            {
                continue;
            }

            tests[apart]++;
            if (seen[left] == seen[right])
            {
                agrees[apart]++;
            }
        }
    }

    unsigned reported = 0u;
    double strongest = 0.0;
    embed_word strongest_shift = 0u;

    for (embed_word shift = 1u; shift < corpus_len; shift++)
    {
        if (tests[shift] < 8u)
        {
            continue;
        }

        const double rate = (double)agrees[shift] / (double)tests[shift];
        const double spread = arith_root((collision * (1.0 - collision)) / (double)tests[shift]);
        const double excess = (spread > 0.0) ? ((rate - collision) / spread) : 0.0;

        if (excess > 6.0)
        {
            reported++;
        }
        if (excess > strongest)
        {
            strongest = excess;
            strongest_shift = shift;
        }
    }

    *found = reported;
    *peak = strongest;
    *peak_shift = strongest_shift;
    return collision;
}

static void ab_discover(const char *name, const embed_u8 *corpus, embed_word corpus_len)
{
    static embed_u8 shuffled[AB_CORPUS_BYTES];
    static embed_u8 noise[AB_CORPUS_BYTES * 2u];

    unsigned real_found = 0u;
    unsigned null_found = 0u;
    double real_peak = 0.0;
    double null_peak = 0.0;
    embed_word real_shift = 0u;
    embed_word null_shift = 0u;

    const double collision = ab_shift_survey(corpus, corpus_len, &real_found, &real_peak, &real_shift);

    for (embed_word index = 0u; index < corpus_len; index++)
    {
        shuffled[index] = corpus[index];
    }
    ab_draw_noise(noise, corpus_len * 2u, 0x5417FFuLL);

    for (embed_word at = corpus_len - 1u; at > 0u; at--)
    {
        const embed_u32 drawn = ((embed_u32)noise[at * 2u] << 8) | (embed_u32)noise[(at * 2u) + 1u];
        const embed_word pick = (embed_word)(drawn % (embed_u32)(at + 1u));
        const embed_u8 swapped = shuffled[at];

        shuffled[at] = shuffled[pick];
        shuffled[pick] = swapped;
    }

    (void)ab_shift_survey(shuffled, corpus_len, &null_found, &null_peak, &null_shift);

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "ancorae_discover,");
        mmgr_line_put(output_line, name);
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, (unsigned)corpus_len, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(collision), 6u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, real_found, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, null_found, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, (unsigned)real_shift, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(real_peak), 1u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(null_peak), 1u, 0u, EMBED_FALSE);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

static double ab_spacing(const embed_u8 *corpus, embed_word length, unsigned *which, double *gap)
{
    embed_word seen_at[256];
    embed_u32 counted[256];
    double total[256];
    double squares[256];

    for (unsigned byte = 0u; byte < 256u; byte++)
    {
        seen_at[byte] = length;
        counted[byte] = 0u;
        total[byte] = 0.0;
        squares[byte] = 0.0;
    }

    for (embed_word at = 0u; at < length; at++)
    {
        const embed_u8 current_byte = corpus[at];

        if (seen_at[current_byte] != length)
        {
            const double apart = (double)(at - seen_at[current_byte]);

            counted[current_byte]++;
            total[current_byte] += apart;
            squares[current_byte] += apart * apart;
        }
        seen_at[current_byte] = at;
    }

    double tightest = 1.0;

    *which = 0u;
    *gap = 0.0;

    for (unsigned byte = 0u; byte < 256u; byte++)
    {
        if (counted[byte] < 16u)
        {
            continue;
        }

        const double runs = (double)counted[byte];
        const double mean = total[byte] / runs;
        const double spread = (squares[byte] / runs) - (mean * mean);
        const double dispersion = (mean > 0.0) ? (spread / (mean * mean)) : 1.0;

        if (dispersion < 0.05)
        {
            continue;
        }

        if (mean > 64.0)
        {
            continue;
        }

        if (dispersion < tightest)
        {
            tightest = dispersion;
            *which = byte;
            *gap = mean;
        }
    }
    return tightest;
}

static void ab_language(const char *name, const embed_u8 *corpus, embed_word corpus_len)
{
    static embed_u8 shuffled[AB_FILE_BYTES];
    static embed_u8 noise[AB_FILE_BYTES * 2u];

    unsigned real_byte = 0u;
    unsigned null_byte = 0u;
    double real_gap = 0.0;
    double null_gap = 0.0;

    const double real_tight = ab_spacing(corpus, corpus_len, &real_byte, &real_gap);

    for (embed_word index = 0u; index < corpus_len; index++)
    {
        shuffled[index] = corpus[index];
    }
    ab_draw_noise(noise, corpus_len * 2u, 0xB0DEEuLL);

    for (embed_word at = corpus_len - 1u; at > 0u; at--)
    {
        const embed_u32 drawn = ((embed_u32)noise[at * 2u] << 8) | (embed_u32)noise[(at * 2u) + 1u];
        const embed_word pick = (embed_word)(drawn % (embed_u32)(at + 1u));
        const embed_u8 swapped = shuffled[at];

        shuffled[at] = shuffled[pick];
        shuffled[pick] = swapped;
    }

    const double null_tight = ab_spacing(shuffled, corpus_len, &null_byte, &null_gap);

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "ancorae_language,");
        mmgr_line_put(output_line, name);
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, (unsigned)corpus_len, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, real_byte, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(real_gap), 2u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(real_tight), 4u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, null_byte, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(null_tight), 4u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)((real_tight > 0.0) ? (null_tight / real_tight) : 0.0), 2u, 0u,
                        EMBED_FALSE);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

static void ab_boundary_filter(const char *name, const embed_u8 *corpus, embed_word corpus_len, embed_word needle_len,
                               embed_u8 marker)
{
    embed_word marked = 0u;

    for (embed_word at = 0u; at < corpus_len; at++)
    {
        if (corpus[at] == marker)
        {
            marked++;
        }
    }
    if (marked < 4u)
    {
        return;
    }

    const embed_word alignments = (corpus_len - needle_len) + 1u;
    const embed_word step = (alignments > AB_SAMPLES) ? (alignments / AB_SAMPLES) : 1u;

    double survivors = 0.0;
    double signature = 0.0;
    unsigned samples = 0u;

    for (embed_word at = 0u; at < alignments; at += step)
    {
        embed_word inside[64];
        unsigned boundary_count = 0u;

        for (embed_word index = 0u; (index < needle_len) && (boundary_count < 64u); index++)
        {
            if (corpus[at + index] == marker)
            {
                inside[boundary_count] = index;
                boundary_count++;
            }
        }
        if (boundary_count < 2u)
        {
            continue;
        }

        embed_word survivor_count = 0u;

        for (embed_word start = 0u; start < alignments; start++)
        {
            unsigned matched = 0u;

            while (matched < boundary_count)
            {
                if (corpus[start + inside[matched]] != marker)
                {
                    break;
                }
                matched++;
            }
            if (matched == boundary_count)
            {
                survivor_count++;
            }
        }

        survivors += (double)survivor_count;
        signature += (double)boundary_count;
        samples++;
    }

    if (samples == 0u)
    {
        return;
    }

    const double count = (double)samples;
    const double mean_marks = signature / count;
    const double mean_survivors = survivors / count;

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "ancorae_boundary,");
        mmgr_line_put(output_line, name);
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, (unsigned)needle_len, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, (unsigned)corpus_len, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, (unsigned)marked, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(mean_marks), 2u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(mean_survivors), 2u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)((double)alignments / ((mean_survivors > 0.0) ? mean_survivors : 1.0)), 1u,
                        0u, EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)((double)marked / (double)corpus_len), 4u, 0u, EMBED_FALSE);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

typedef struct
{
    embed_u64 stamp;
    embed_u32 seen;
    embed_u32 span;
} AbUnit;

static int ab_by_frequency(const void *left, const void *right)
{
    const AbUnit *const one = (const AbUnit *)left;
    const AbUnit *const other = (const AbUnit *)right;

    if (one->seen != other->seen)
    {
        return (one->seen < other->seen) ? 1 : -1;
    }
    return 0;
}

static int ab_by_stamp(const void *left, const void *right)
{
    const AbUnit *const one = (const AbUnit *)left;
    const AbUnit *const other = (const AbUnit *)right;

    if (one->stamp != other->stamp)
    {
        return (one->stamp < other->stamp) ? -1 : 1;
    }
    return 0;
}

static void ab_universals(const char *name, const embed_u8 *corpus, embed_word corpus_len, embed_u8 marker)
{
    static AbUnit units[AB_FILE_UNITS];
    embed_word count = 0u;
    embed_word at = 0u;
    embed_word distinct_budgeted = 0u;

    while ((at < corpus_len) && (count < AB_FILE_UNITS))
    {
        while ((at < corpus_len) && (corpus[at] == marker))
        {
            at++;
        }

        const embed_word opened = at;
        embed_u64 stamp = 1469598103934665603uLL;

        while ((at < corpus_len) && (corpus[at] != marker))
        {
            stamp ^= (embed_u64)corpus[at];
            stamp *= 1099511628211uLL;
            at++;
        }
        if (at > opened)
        {
            units[count].stamp = stamp;
            units[count].seen = 1u;
            units[count].span = (embed_u32)(at - opened);
            count++;
        }
    }

    if (count < 32u)
    {
        return;
    }

    {
        // the sort of MMgr, a merge through a temporary cell of every element
        void *const sort_scratch = platform_cell_taken((unsigned long long)(count) * (EMBED_SIZEOF(units[0])),
                                                       platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        if (sort_scratch == EMBED_NULL)
        {
            platform_terminal_write(1, "the pool refused the cell of a sort\n", 36ULL);
            platform_process_ended(1);
        }
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = units, .bytes = EMBED_SIZEOF(units[0]), .scratch = sort_scratch,
                         .count = count, .order = ab_by_stamp);
        platform_cell_released(sort_scratch, platform_place_g_program_owner);
    }

    embed_word distinct = 0u;

    for (embed_word index = 0u; index < count;)
    {
        embed_word run = index + 1u;

        while ((run < count) && (units[run].stamp == units[index].stamp))
        {
            run++;
        }
        units[distinct].stamp = units[index].stamp;
        units[distinct].seen = (embed_u32)(run - index);
        units[distinct].span = units[index].span;
        distinct++;
        index = run;
    }

    {
        // the sort of MMgr, a merge through a temporary cell of every element
        void *const sort_scratch = platform_cell_taken((unsigned long long)(distinct) * (EMBED_SIZEOF(units[0])),
                                                       platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        if (sort_scratch == EMBED_NULL)
        {
            platform_terminal_write(1, "the pool refused the cell of a sort\n", 36ULL);
            platform_process_ended(1);
        }
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = units, .bytes = EMBED_SIZEOF(units[0]), .scratch = sort_scratch,
                         .count = distinct, .order = ab_by_frequency);
        platform_cell_released(sort_scratch, platform_place_g_program_owner);
    }

    const embed_word ranked = (distinct < 100u) ? distinct : 100u;
    double sum_x = 0.0;
    double sum_y = 0.0;
    double sum_xx = 0.0;
    double sum_xy = 0.0;

    for (embed_word index = 0u; index < ranked; index++)
    {
        const double rank = arith_log((double)(index + 1u));
        const double freq = arith_log((double)units[index].seen);

        sum_x += rank;
        sum_y += freq;
        sum_xx += rank * rank;
        sum_xy += rank * freq;
    }

    const double ranks = (double)ranked;
    const double denominator = (ranks * sum_xx) - (sum_x * sum_x);
    const double slope = (denominator != 0.0) ? (((ranks * sum_xy) - (sum_x * sum_y)) / denominator) : 0.0;

    double mean_span = 0.0;
    double mean_freq = 0.0;

    for (embed_word index = 0u; index < distinct; index++)
    {
        mean_span += (double)units[index].span;
        mean_freq += arith_log((double)units[index].seen);
    }
    mean_span /= (double)distinct;
    mean_freq /= (double)distinct;

    double covariance = 0.0;
    double span_spread = 0.0;
    double freq_spread = 0.0;

    for (embed_word index = 0u; index < distinct; index++)
    {
        const double span_off = (double)units[index].span - mean_span;
        const double freq_off = arith_log((double)units[index].seen) - mean_freq;

        covariance += span_off * freq_off;
        span_spread += span_off * span_off;
        freq_spread += freq_off * freq_off;
    }

    const double spread = arith_root(span_spread * freq_spread);
    const double brevity = (spread > 0.0) ? (covariance / spread) : 0.0;

    double carried = 0.0;

    if (count >= AB_TOKEN_BUDGET)
    {
        static AbUnit budgeted[AB_TOKEN_BUDGET];
        embed_word taken = 0u;
        embed_word walk = 0u;

        at = 0u;
        while ((at < corpus_len) && (taken < AB_TOKEN_BUDGET))
        {
            while ((at < corpus_len) && (corpus[at] == marker))
            {
                at++;
            }

            const embed_word opened = at;
            embed_u64 stamp = 1469598103934665603uLL;

            while ((at < corpus_len) && (corpus[at] != marker))
            {
                stamp ^= (embed_u64)corpus[at];
                stamp *= 1099511628211uLL;
                at++;
            }
            if (at > opened)
            {
                budgeted[taken].stamp = stamp;
                budgeted[taken].seen = 1u;
                budgeted[taken].span = (embed_u32)(at - opened);
                taken++;
            }
        }

        {
            // the sort of MMgr, a merge through a temporary cell of every element
            void *const sort_scratch = platform_cell_taken((unsigned long long)(taken) * (EMBED_SIZEOF(budgeted[0])),
                                                           platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
            if (sort_scratch == EMBED_NULL)
            {
                platform_terminal_write(1, "the pool refused the cell of a sort\n", 36ULL);
                platform_process_ended(1);
            }
            (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = budgeted, .bytes = EMBED_SIZEOF(budgeted[0]),
                             .scratch = sort_scratch, .count = taken, .order = ab_by_stamp);
            platform_cell_released(sort_scratch, platform_place_g_program_owner);
        }

        while (walk < taken)
        {
            embed_word run = walk + 1u;

            while ((run < taken) && (budgeted[run].stamp == budgeted[walk].stamp))
            {
                run++;
            }

            const double share = (double)(run - walk) / (double)taken;

            carried -= share * arith_log2(share);
            budgeted[distinct_budgeted] = budgeted[walk];
            distinct_budgeted++;
            walk = run;
        }
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "ancorae_universal,");
        mmgr_line_put(output_line, name);
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, (unsigned)corpus_len, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, (unsigned)count, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, (unsigned)distinct, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(mean_span), 2u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(slope), 3u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(brevity), 3u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, (unsigned)distinct_budgeted, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(carried), 3u, 0u, EMBED_FALSE);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

typedef struct
{
    embed_u64 stamp;
    embed_u64 next;
    embed_u32 where;
    embed_u32 span;
} AbLink;

static int ab_by_pair(const void *left, const void *right)
{
    const AbLink *const one = (const AbLink *)left;
    const AbLink *const other = (const AbLink *)right;

    if (one->stamp != other->stamp)
    {
        return (one->stamp < other->stamp) ? -1 : 1;
    }
    if (one->next != other->next)
    {
        return (one->next < other->next) ? -1 : 1;
    }
    return 0;
}

static void ab_variety(const char *name, const embed_u8 *corpus, embed_word corpus_len, embed_u8 marker)
{
    static AbLink links[AB_TOKEN_BUDGET];
    embed_word taken = 0u;
    embed_word at = 0u;

    while ((at < corpus_len) && (taken < AB_TOKEN_BUDGET))
    {
        while ((at < corpus_len) && (corpus[at] == marker))
        {
            at++;
        }

        const embed_word opened = at;
        embed_u64 stamp = 1469598103934665603uLL;

        while ((at < corpus_len) && (corpus[at] != marker))
        {
            stamp ^= (embed_u64)corpus[at];
            stamp *= 1099511628211uLL;
            at++;
        }
        if (at > opened)
        {
            links[taken].stamp = stamp;
            links[taken].where = (embed_u32)opened;
            links[taken].span = (embed_u32)(at - opened);
            taken++;
        }
    }

    if (taken < 1024u)
    {
        return;
    }

    for (embed_word index = 0u; (index + 1u) < taken; index++)
    {
        links[index].next = links[index + 1u].stamp;
    }
    links[taken - 1u].next = 0u;

    {
        // the sort of MMgr, a merge through a temporary cell of every element
        void *const sort_scratch = platform_cell_taken((unsigned long long)(taken) * (EMBED_SIZEOF(links[0])),
                                                       platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        if (sort_scratch == EMBED_NULL)
        {
            platform_terminal_write(1, "the pool refused the cell of a sort\n", 36ULL);
            platform_process_ended(1);
        }
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = links, .bytes = EMBED_SIZEOF(links[0]), .scratch = sort_scratch,
                         .count = taken, .order = ab_by_pair);
        platform_cell_released(sort_scratch, platform_place_g_program_owner);
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "# ");
        mmgr_line_put(output_line, name);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    embed_word index = 0u;
    AbLink best[12];
    double score[12];
    embed_word counted[12];
    embed_word varied[12];
    unsigned chosen_count = 0u;

    double variety_total = 0.0;
    unsigned variety_count = 0u;

    while (index < taken)
    {
        embed_word run = index + 1u;
        embed_word followers = 1u;

        while ((run < taken) && (links[run].stamp == links[index].stamp))
        {
            if (links[run].next != links[run - 1u].next)
            {
                followers++;
            }
            run++;
        }

        const embed_word seen = run - index;

        if (seen >= 24u)
        {
            const double variety = (double)followers / (double)seen;

            variety_total += variety;
            variety_count++;

            if (chosen_count < 12u)
            {
                best[chosen_count] = links[index];
                score[chosen_count] = variety;
                counted[chosen_count] = seen;
                varied[chosen_count] = followers;
                chosen_count++;
            }
            else
            {
                unsigned worst = 0u;

                for (unsigned position = 1u; position < 12u; position++)
                {
                    if (score[position] > score[worst])
                    {
                        worst = position;
                    }
                }
                if (variety < score[worst])
                {
                    best[worst] = links[index];
                    score[worst] = variety;
                    counted[worst] = seen;
                    varied[worst] = followers;
                }
            }
        }
        index = run;
    }

    for (unsigned position = 0u; position < chosen_count; position++)
    {
        unsigned pick = position;

        for (unsigned other = position + 1u; other < chosen_count; other++)
        {
            if (score[other] < score[pick])
            {
                pick = other;
            }
        }

        const AbLink swapped = best[position];
        const double swap = score[position];
        const embed_word swap_seen = counted[position];
        const embed_word swap_varied = varied[position];

        best[position] = best[pick];
        score[position] = score[pick];
        counted[position] = counted[pick];
        varied[position] = varied[pick];
        best[pick] = swapped;
        score[pick] = swap;
        counted[pick] = swap_seen;
        varied[pick] = swap_varied;

        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "#   ");
            {
                char linea_piece[256u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                (void)mmgr_line_put_max(&linea_piece_line, &corpus[best[position].where],
                                        (embed_word)((int)best[position].span));
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 18u);
            }
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_decimal(&linea_piece_line, (embed_u64)((unsigned)counted[position]), 1u);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 8u);
            }
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_decimal(&linea_piece_line, (embed_u64)((unsigned)varied[position]), 1u);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 10u);
            }
            mmgr_line_put(output_line, " ");
            mmgr_line_fixed(output_line, (double)(score[position]), 3u, 0u, EMBED_FALSE);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "ancorae_formula,");
        mmgr_line_put(output_line, name);
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, (unsigned)taken, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, variety_count, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)((variety_count > 0u) ? (variety_total / (double)variety_count) : 0.0), 4u,
                        0u, EMBED_FALSE);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

static int ab_by_place(const void *left, const void *right)
{
    const AbLink *const one = (const AbLink *)left;
    const AbLink *const other = (const AbLink *)right;

    if (one->stamp != other->stamp)
    {
        return (one->stamp < other->stamp) ? -1 : 1;
    }
    if (one->where != other->where)
    {
        return (one->where < other->where) ? -1 : 1;
    }
    return 0;
}

static void ab_salience(const char *name, const embed_u8 *corpus, embed_word corpus_len, embed_u8 marker)
{
    static AbLink places[AB_TOKEN_BUDGET];
    embed_word taken = 0u;
    embed_word at = 0u;

    while ((at < corpus_len) && (taken < AB_TOKEN_BUDGET))
    {
        while ((at < corpus_len) && (corpus[at] == marker))
        {
            at++;
        }

        const embed_word opened = at;
        embed_u64 stamp = 1469598103934665603uLL;

        while ((at < corpus_len) && (corpus[at] != marker))
        {
            stamp ^= (embed_u64)corpus[at];
            stamp *= 1099511628211uLL;
            at++;
        }
        if (at > opened)
        {
            places[taken].stamp = stamp;
            places[taken].next = (embed_u64)taken;
            places[taken].where = (embed_u32)opened;
            places[taken].span = (embed_u32)(at - opened);
            taken++;
        }
    }

    if (taken < 1024u)
    {
        return;
    }

    {
        // the sort of MMgr, a merge through a temporary cell of every element
        void *const sort_scratch = platform_cell_taken((unsigned long long)(taken) * (EMBED_SIZEOF(places[0])),
                                                       platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        if (sort_scratch == EMBED_NULL)
        {
            platform_terminal_write(1, "the pool refused the cell of a sort\n", 36ULL);
            platform_process_ended(1);
        }
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = places, .bytes = EMBED_SIZEOF(places[0]),
                         .scratch = sort_scratch, .count = taken, .order = ab_by_place);
        platform_cell_released(sort_scratch, platform_place_g_program_owner);
    }

    AbLink best[10];
    double score[10];
    embed_word counted[10];
    unsigned chosen_count = 0u;
    embed_word index = 0u;

    while (index < taken)
    {
        embed_word run = index + 1u;

        while ((run < taken) && (places[run].stamp == places[index].stamp))
        {
            run++;
        }

        const embed_word seen = run - index;

        if (seen >= 24u)
        {
            double total = 0.0;
            double squares = 0.0;

            for (embed_word step = index + 1u; step < run; step++)
            {
                const double apart = (double)places[step].next - (double)places[step - 1u].next;

                total += apart;
                squares += apart * apart;
            }

            const double runs = (double)(seen - 1u);
            const double mean = total / runs;
            const double spread = (squares / runs) - (mean * mean);
            const double burst = (mean > 0.0) ? (spread / (mean * mean)) : 0.0;

            if (chosen_count < 10u)
            {
                best[chosen_count] = places[index];
                score[chosen_count] = burst;
                counted[chosen_count] = seen;
                chosen_count++;
            }
            else
            {
                unsigned worst = 0u;

                for (unsigned position = 1u; position < 10u; position++)
                {
                    if (score[position] < score[worst])
                    {
                        worst = position;
                    }
                }
                if (burst > score[worst])
                {
                    best[worst] = places[index];
                    score[worst] = burst;
                    counted[worst] = seen;
                }
            }
        }
        index = run;
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "# ");
        mmgr_line_put(output_line, name);
        mmgr_line_put(output_line, ", burst");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    for (unsigned position = 0u; position < chosen_count; position++)
    {
        unsigned pick = position;

        for (unsigned other = position + 1u; other < chosen_count; other++)
        {
            if (score[other] > score[pick])
            {
                pick = other;
            }
        }

        const AbLink swapped = best[position];
        const double swap = score[position];
        const embed_word swap_seen = counted[position];

        best[position] = best[pick];
        score[position] = score[pick];
        counted[position] = counted[pick];
        best[pick] = swapped;
        score[pick] = swap;
        counted[pick] = swap_seen;

        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "#   ");
            {
                char linea_piece[256u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                (void)mmgr_line_put_max(&linea_piece_line, &corpus[best[position].where],
                                        (embed_word)((int)best[position].span));
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 18u);
            }
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_decimal(&linea_piece_line, (embed_u64)((unsigned)counted[position]), 1u);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 8u);
            }
            mmgr_line_put(output_line, " ");
            mmgr_line_fixed(output_line, (double)(score[position]), 2u, 0u, EMBED_FALSE);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
}

static embed_word ab_rarest(const embed_u8 *needle, embed_word length, const OriorFieldCensus *census)
{
    embed_word best = 0u;
    embed_u64 best_magnitude = 0u;

    for (embed_word index = 0u; index < length; index++)
    {
        const embed_u64 magnitude = orior_steer_magnitude(census, needle[index]);

        if (magnitude > best_magnitude)
        {
            best_magnitude = magnitude;
            best = index;
        }
    }
    return best;
}

static embed_word ab_salted_offset(embed_word length, embed_u64 salt)
{
    embed_u8 seed[8];
    embed_u8 digest[SHA256_BYTES];

    for (unsigned index = 0u; index < 8u; index++)
    {
        seed[index] = (embed_u8)((salt >> (56u - (index * 8u))) & 0xFFu);
    }
    sha256(seed, EMBED_SIZEOF(seed), digest);

    const embed_u32 drawn = ((embed_u32)digest[0] << 24) | ((embed_u32)digest[1] << 16) | ((embed_u32)digest[2] << 8) |
                            (embed_u32)digest[3];

    return (embed_word)(drawn % (embed_u32)length);
}

static void ab_report(const char *name, const embed_u8 *corpus, embed_word corpus_len, embed_word needle_len)
{
    if (needle_len >= (corpus_len / 4u))
    {
        return;
    }

    double frequency[256];
    embed_u32 counts[256];

    for (unsigned byte = 0u; byte < 256u; byte++)
    {
        counts[byte] = 0u;
    }
    for (embed_word index = 0u; index < corpus_len; index++)
    {
        counts[corpus[index]]++;
    }
    for (unsigned byte = 0u; byte < 256u; byte++)
    {
        frequency[byte] = (double)counts[byte] / (double)corpus_len;
    }

    double collision = 0.0;

    for (unsigned byte = 0u; byte < 256u; byte++)
    {
        collision += frequency[byte] * frequency[byte];
    }

    const double renyi = -arith_log2(collision);
    const double covers = (renyi > 0.0) ? (arith_log2((double)needle_len * renyi * arith_log(2.0)) / renyi) : 1.0;
    embed_word free_stride = (covers > 0.0) ? (embed_word)(((double)needle_len / covers) + 0.5) : needle_len;

    if (free_stride < 1u)
    {
        free_stride = 1u;
    }

    const double alignments = (double)((corpus_len - needle_len) + 1u);
    const double covers_unique = (renyi > 0.0) ? (arith_log2(alignments) / renyi) : 1.0;
    embed_word unique_stride = (covers_unique > 0.0) ? (embed_word)(((double)needle_len / covers_unique) + 0.5) : 1u;

    if (unique_stride < 1u)
    {
        unique_stride = 1u;
    }

    double unique_reads = 0.0;
    unsigned unique_wrong = 0u;
    unsigned unique_over = 0u;

    embed_u64 mirror_error = 0u;

    const embed_word step = (corpus_len - needle_len) / AB_SAMPLES;

    double totals[12] = {0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0};
    embed_u64 worst[12] = {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u};
    embed_word free_depth = 0u;

    double distance_value[AB_MAX_NEEDLE];
    double steered_value[AB_MAX_NEEDLE];

    for (embed_word offset = 0u; offset < needle_len; offset++)
    {
        distance_value[offset] = (double)(offset + 1u);
        steered_value[offset] = (double)(offset + 1u);
    }

    embed_u32 carried[256];

    for (unsigned byte = 0u; byte < 256u; byte++)
    {
        carried[byte] = 1u;
    }

    OriorFieldCensus census;

    orior_field_census(corpus, corpus_len, &census);

    unsigned samples = 0u;
    unsigned disagreed = 0u;

    for (embed_word sample = 0u; sample < AB_SAMPLES; sample++)
    {
        const embed_u8 *const needle = &corpus[sample * step];
        const embed_word rare = ab_rarest(needle, needle_len, &census);
        const embed_word salted = ab_salted_offset(needle_len, 0xA5A5u + (embed_u64)sample);
        const embed_word ideal = ab_best_anchor(needle, needle_len, frequency);

        const AbResult arms[12] = {
            ab_naive(corpus, corpus_len, needle, needle_len),
            ab_kmp(corpus, corpus_len, needle, needle_len),
            ab_anchored(corpus, corpus_len, needle, needle_len, needle_len - 1u),
            ab_anchored(corpus, corpus_len, needle, needle_len, rare),
            ab_anchored(corpus, corpus_len, needle, needle_len, salted),
            ab_horspool_rare(corpus, corpus_len, needle, needle_len, rare),
            ab_anchored(corpus, corpus_len, needle, needle_len, ideal),
            ab_interrogative(corpus, corpus_len, needle, needle_len, EMBED_NULL),
            ab_interrogative(corpus, corpus_len, needle, needle_len, carried),
            ab_distance_only(corpus, corpus_len, needle, needle_len, distance_value, 0u, 0u, 0.1, 0.0, 0.0),
            ab_distance_only(corpus, corpus_len, needle, needle_len, steered_value, 0u, 0u, 0.35, 0.05, -1.0),
            ab_free_order(corpus, corpus_len, needle, needle_len, free_stride, &free_depth, 1u, &mirror_error),
        };

        embed_word unique_depth = 0u;
        const AbResult unique =
            ab_free_order(corpus, corpus_len, needle, needle_len, unique_stride, &unique_depth, 0u, &mirror_error);

        unique_reads += (double)unique.reads;
        if (unique.found != arms[0].found)
        {
            unique_wrong++;
            if (unique.found > arms[0].found)
            {
                unique_over++;
            }
        }

        unsigned agreed = 1u;

        for (unsigned which = 1u; which < 12u; which++)
        {
            if (arms[which].found != arms[0].found)
            {
                agreed = 0u;
            }
        }
        if (agreed == 0u)
        {
            disagreed++;
            continue;
        }

        for (unsigned which = 0u; which < 12u; which++)
        {
            totals[which] += (double)arms[which].reads;
            if (arms[which].reads > worst[which])
            {
                worst[which] = arms[which].reads;
            }
        }
        samples++;
    }

    if (samples == 0u)
    {
        return;
    }

    const double count = (double)samples;

    const embed_u8 *const calibrator = &corpus[0];
    const embed_u32 calibrator_truth = ab_naive(corpus, corpus_len, calibrator, needle_len).found;
    embed_word low = 1u;
    embed_word high = needle_len;
    double calibration_reads = 0.0;

    while (low < high)
    {
        const embed_word middle = low + (((high - low) + 1u) / 2u);
        embed_word reached = 0u;
        const AbResult trial =
            ab_free_order(corpus, corpus_len, calibrator, needle_len, middle, &reached, 0u, &mirror_error);

        calibration_reads += (double)trial.reads;
        if (trial.found == calibrator_truth)
        {
            low = middle;
        }
        else
        {
            high = middle - 1u;
        }
    }

    const embed_word calibrated_stride = low;
    double calibrated_reads = 0.0;
    unsigned calibrated_wrong = 0u;
    unsigned calibrated_tried = 0u;

    for (embed_word sample = 1u; sample < AB_SAMPLES; sample++)
    {
        const embed_u8 *const needle = &corpus[sample * step];
        embed_word reached = 0u;
        const AbResult result =
            ab_free_order(corpus, corpus_len, needle, needle_len, calibrated_stride, &reached, 0u, &mirror_error);

        calibrated_reads += (double)result.reads;
        if (result.found != ab_naive(corpus, corpus_len, needle, needle_len).found)
        {
            calibrated_wrong++;
        }
        calibrated_tried++;
    }

    double adaptive_reads = 0.0;
    double adaptive_probes = 0.0;
    unsigned adaptive_wrong = 0u;

    for (embed_word sample = 0u; sample < AB_SAMPLES; sample++)
    {
        const embed_u8 *const needle = &corpus[sample * step];
        embed_word used = 0u;
        const AbResult result = ab_adaptive(corpus, corpus_len, needle, needle_len, &used, &mirror_error);

        adaptive_reads += (double)result.reads;
        adaptive_probes += (double)used;
        if (result.found != ab_naive(corpus, corpus_len, needle, needle_len).found)
        {
            adaptive_wrong++;
        }
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "ancorae_adaptive,");
        mmgr_line_put(output_line, name);
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, (unsigned)needle_len, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, (unsigned)corpus_len, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(totals[2] / count), 1u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(adaptive_reads / (double)AB_SAMPLES), 1u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(adaptive_probes / (double)AB_SAMPLES), 1u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, adaptive_wrong, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(
            output_line,
            (double)((adaptive_reads > 0.0) ? (totals[2] / count / (adaptive_reads / (double)AB_SAMPLES)) : 0.0), 3u,
            0u, EMBED_FALSE);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "ancorae_mirror,");
        mmgr_line_put(output_line, name);
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, (unsigned)needle_len, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, (unsigned)corpus_len, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, (unsigned long long)mirror_error, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_put(output_line, (mirror_error == 0u) ? "exact" : "BROKEN");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "ancorae_calib,");
        mmgr_line_put(output_line, name);
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, (unsigned)needle_len, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, (unsigned)corpus_len, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, (unsigned)calibrated_stride, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, (unsigned)unique_stride, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(calibration_reads), 1u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(calibrated_reads / (double)calibrated_tried), 1u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, calibrated_wrong, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, calibrated_tried, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line,
                        (double)((calibrated_reads > 0.0)
                                     ? (totals[2] / count / (calibrated_reads / (double)calibrated_tried))
                                     : 0.0),
                        2u, 0u, EMBED_FALSE);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "ancorae_ab,");
        mmgr_line_put(output_line, name);
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, (unsigned)needle_len, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, (unsigned)corpus_len, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, samples, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(totals[0] / count), 1u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(totals[1] / count), 1u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(totals[2] / count), 1u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(totals[3] / count), 1u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(totals[4] / count), 1u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(totals[5] / count), 1u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(totals[6] / count), 1u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(totals[7] / count), 1u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(totals[8] / count), 1u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(totals[9] / count), 1u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(totals[10] / count), 1u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(totals[11] / count), 1u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)(unique_reads / count), 1u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, (unsigned)unique_stride, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, unique_wrong, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_decimal(output_line, unique_over, 1u);
        mmgr_line_put(output_line, ",");
        mmgr_line_fixed(output_line, (double)((unique_reads > 0.0) ? (totals[2] / unique_reads) : 0.0), 4u, 0u,
                        EMBED_FALSE);
        mmgr_line_put(output_line, ",");
        mmgr_line_put(output_line, (disagreed == 0u) ? "agree" : "BROKEN");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

static embed_word ab_fill_mixed(embed_u8 *into, embed_word length)
{
    const embed_word region = length / 4u;

    ab_fill_text(&into[0], s_ab_prose, region);
    ab_fill_text(&into[region], s_ab_source, region);
    ab_fill_periodic(&into[region * 2u], region);
    ab_fill_uniform(&into[region * 3u], region);

    return region * 4u;
}

int program_main(int argc, char **argv)
{
    if (argc > 1)
    {
        static embed_u8 file_bytes[AB_FILE_BYTES];

        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(
                output_line,
                "bench,corpus,corpus_bytes,tightest_byte,mean_gap,dispersion,shuffled_byte,shuffled_dispersion,ratio");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line,
                          "bench,corpus,corpus_bytes,units,distinct,mean_unit,zipf_slope,brevity_correlation");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }

        for (int which = 1; which < argc; which++)
        {
            PlatformFile *const source = platform_file_open(argv[which], "rb");

            if (source == EMBED_NULL)
            {
                {
                    VerbaLinea *const output_line = platform_line_out();
                    mmgr_line_put(output_line, "# cannot open ");
                    mmgr_line_put(output_line, argv[which]);
                    mmgr_line_ch(output_line, '\n');
                    platform_line_out_ended();
                }
                continue;
            }

            const embed_word taken = platform_file_read_items(file_bytes, 1u, EMBED_SIZEOF(file_bytes), source);

            (void)platform_file_close(source);

            for (embed_word index = 0u; index < taken; index++)
            {
                if ((file_bytes[index] == 0x0Du) || (file_bytes[index] == 0x0Au))
                {
                    file_bytes[index] = 0x20u;
                }
            }
            if (taken < 1024u)
            {
                {
                    VerbaLinea *const output_line = platform_line_out();
                    mmgr_line_put(output_line, "# ");
                    mmgr_line_put(output_line, argv[which]);
                    mmgr_line_put(output_line, " too short at ");
                    mmgr_line_decimal(output_line, (unsigned)taken, 1u);
                    mmgr_line_put(output_line, " bytes");
                    mmgr_line_ch(output_line, '\n');
                    platform_line_out_ended();
                }
                continue;
            }

            // the name past the last separator of either kind
            const char *const slash = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = argv[which],
                                                 .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '/');
            const char *const back = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = argv[which],
                                                .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\\');
            const char *const last = ((back != EMBED_NULL) && ((slash == EMBED_NULL) || (back > slash))) ? back : slash;
            const char *const label = (last != EMBED_NULL) ? (last + 1) : argv[which];

            unsigned marker = 0u;
            double gap = 0.0;

            (void)ab_spacing(file_bytes, taken, &marker, &gap);
            ab_language(label, file_bytes, taken);
            ab_universals(label, file_bytes, taken, (embed_u8)marker);
            ab_variety(label, file_bytes, taken, (embed_u8)marker);
            ab_salience(label, file_bytes, taken, (embed_u8)marker);
        }
        return 0;
    }

    const embed_word english_len = ab_fill_text(s_ab_english, s_ab_prose, AB_CORPUS_BYTES);
    const embed_word structured_len = ab_fill_text(s_ab_structured, s_ab_source, AB_CORPUS_BYTES);
    const embed_word periodic_len = ab_fill_periodic(s_ab_periodic, AB_CORPUS_BYTES);

    ab_fill_uniform(s_ab_uniform, AB_CORPUS_BYTES);

    const embed_word mixed_len = ab_fill_mixed(s_ab_mixed, AB_CORPUS_BYTES);

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(
            output_line,
            "bench,corpus,needle_len,corpus_bytes,samples,naive,kmp,horspool,rare_anchor,salted_anchor,horspool_rare,"
            "product_rule,interrogative_cold,interrogative_warm,distance_field,distance_field_steered,free_order,"
            "unconfirmed,unique_stride,unconfirmed_wrong,unconfirmed_over,horspool_over_unconfirmed,check");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "bench,corpus,needle_len,corpus_bytes,calibrated_stride,derived_stride,calibration_"
                                   "reads,reads_per_search,wrong,tried,horspool_over_calibrated");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "bench,corpus,needle_len,corpus_bytes,horspool,adaptive_reads,adaptive_probes,wrong,"
                                   "horspool_over_adaptive");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "bench,corpus,needle_len,corpus_bytes,mirror_residual,verdict");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(
            output_line,
            "bench,corpus,corpus_bytes,collision,shifts_real,shifts_shuffled,strongest_shift,peak_real,peak_shuffled");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(
            output_line,
            "bench,corpus,corpus_bytes,tightest_byte,mean_gap,dispersion,shuffled_byte,shuffled_dispersion,ratio");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    ab_language("english", s_ab_english, english_len);
    ab_language("structured", s_ab_structured, structured_len);
    ab_language("periodic16", s_ab_periodic, periodic_len);
    ab_language("uniform", s_ab_uniform, AB_CORPUS_BYTES);
    ab_language("mixed", s_ab_mixed, mixed_len);

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "bench,corpus,corpus_bytes,units,distinct,mean_unit,zipf_slope,brevity_correlation");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    ab_universals("english", s_ab_english, english_len, 0x20u);
    ab_universals("structured", s_ab_structured, structured_len, 0x20u);
    ab_universals("periodic16", s_ab_periodic, periodic_len, 0x0Au);
    ab_universals("uniform", s_ab_uniform, AB_CORPUS_BYTES, 0x45u);
    ab_universals("mixed", s_ab_mixed, mixed_len, 0x20u);

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line,
                      "bench,corpus,needle_len,corpus_bytes,markers,marks_in_needle,survivors,reduction,marker_rate");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    static const embed_word marked_lengths[] = {16u, 32u, 64u, 128u, 256u};

    for (embed_word index = 0u; index < (EMBED_SIZEOF(marked_lengths) / EMBED_SIZEOF(marked_lengths[0])); index++)
    {
        ab_boundary_filter("english", s_ab_english, english_len, marked_lengths[index], 0x20u);
        ab_boundary_filter("structured", s_ab_structured, structured_len, marked_lengths[index], 0x3Bu);
        ab_boundary_filter("periodic16", s_ab_periodic, periodic_len, marked_lengths[index], 0x0Au);
        ab_boundary_filter("uniform", s_ab_uniform, AB_CORPUS_BYTES, marked_lengths[index], 0x45u);
    }

    ab_discover("english", s_ab_english, english_len);
    ab_discover("structured", s_ab_structured, structured_len);
    ab_discover("periodic16", s_ab_periodic, periodic_len);
    ab_discover("uniform", s_ab_uniform, AB_CORPUS_BYTES);
    ab_discover("mixed", s_ab_mixed, mixed_len);

    static const embed_word lengths[] = {4u, 8u, 16u, 32u, 64u, 128u, 256u};

    for (embed_word index = 0u; index < (EMBED_SIZEOF(lengths) / EMBED_SIZEOF(lengths[0])); index++)
    {
        ab_report("english", s_ab_english, english_len, lengths[index]);
        ab_report("structured", s_ab_structured, structured_len, lengths[index]);
        ab_report("periodic16", s_ab_periodic, periodic_len, lengths[index]);
        ab_report("uniform", s_ab_uniform, AB_CORPUS_BYTES, lengths[index]);
        ab_report("mixed", s_ab_mixed, mixed_len, lengths[index]);
    }
    return 0;
}
