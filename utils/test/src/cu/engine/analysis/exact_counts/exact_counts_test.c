// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// exact_counts_test.c: the counts of exact_counts against multinomials worked apart from it, each the bit length of
// M - 1 for M = total! / prod parts!. Exact integers outside the tree's code gave the large cases.
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../src/cu/engine/analysis/exact_counts/exact_counts.h"

unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 30;
}

static unsigned int s_failed;
static unsigned int s_checks;

static void test_say(const char *text)
{
    unsigned long long length = 0ULL;
    while (text[length] != '\0')
    {
        length += 1ULL;
    }
    platform_terminal_write(0, text, length);
}

static void test_number(unsigned long long number)
{
    char digits[20];
    unsigned int at = 20u;
    do
    {
        at -= 1u;
        digits[at] = (char)('0' + (number % 10ULL));
        number /= 10ULL;
    } while (number != 0ULL);
    platform_terminal_write(0, digits + at, 20ULL - at);
}

static void test_bits(ExactCountsCtx *counts, const char *name, unsigned long long total,
                      const unsigned long long *parts, unsigned long long count, unsigned long long expected)
{
    unsigned long long bits = 0ULL;
    const int ok = exact_counts_multinomial_bits(counts, total, parts, count, &bits);
    s_checks += 1u;
    if (!ok || (bits != expected))
    {
        s_failed += 1u;
        test_say("  FAIL ");
        test_say(name);
        test_say(": ");
        test_number(bits);
        test_say(" bits, expected ");
        test_number(expected);
        test_say("\n");
    }
}

#define TEST_CODE_SYMBOLS 5000u
#define TEST_CODE_VALUES 37u

static unsigned int s_symbols[TEST_CODE_SYMBOLS];
static unsigned int s_decoded[TEST_CODE_SYMBOLS];
static unsigned int s_rank[TEST_CODE_SYMBOLS];
static unsigned long long s_counts[TEST_CODE_VALUES];

// one group through the code and back: the decode gives the symbols, the bits are the count of C0, and the rank fits
// them
static void test_code_group(ExactCodeCtx *code, ExactCountsCtx *counts, const char *name, unsigned long long n,
                            unsigned long long values)
{
    for (unsigned long long value = 0ULL; value < values; value += 1ULL)
    {
        s_counts[value] = 0ULL;
    }
    for (unsigned long long at = 0ULL; at < n; at += 1ULL)
    {
        s_counts[s_symbols[at]] += 1ULL;
    }
    unsigned long long rank_limbs = 0ULL;
    unsigned long long bits = 0ULL;
    unsigned long long expected = 0ULL;
    unsigned long long parts[TEST_CODE_VALUES];
    unsigned long long parts_count = 0ULL;
    for (unsigned long long value = 0ULL; value < values; value += 1ULL)
    {
        if (s_counts[value] != 0ULL)
        {
            parts[parts_count] = s_counts[value];
            parts_count += 1ULL;
        }
    }
    s_checks += 1u;
    int good = exact_code_encode(code, s_symbols, n, s_counts, values, s_rank, &rank_limbs, &bits) &&
               exact_counts_multinomial_bits(counts, n, parts, parts_count, &expected) && (bits == expected);
    // the rank is below the arrangements, under 2^bits: its used limbs hold no bit past `bits`
    unsigned long long rank_bits = 0ULL;
    if (good && (rank_limbs != 0ULL))
    {
        unsigned int top = s_rank[rank_limbs - 1ULL];
        rank_bits = (rank_limbs - 1ULL) * 32ULL;
        while (top != 0u)
        {
            rank_bits += 1ULL;
            top >>= 1u;
        }
    }
    good = good && (rank_bits <= bits) && exact_code_decode(code, s_rank, rank_limbs, n, s_counts, values, s_decoded);
    for (unsigned long long at = 0ULL; good && (at < n); at += 1ULL)
    {
        good = (s_decoded[at] == s_symbols[at]);
    }
    if (!good)
    {
        s_failed += 1u;
        test_say("  FAIL the code of ");
        test_say(name);
        test_say("\n");
    }
}

#define TEST_ARITH_GROUPS 6u
#define TEST_ARITH_BYTES 65536u

static unsigned int s_arith_symbols[TEST_ARITH_GROUPS][TEST_CODE_SYMBOLS];
static unsigned long long s_arith_counts[TEST_ARITH_GROUPS][TEST_CODE_VALUES];
static unsigned long long s_arith_n[TEST_ARITH_GROUPS];
static unsigned long long s_arith_values[TEST_ARITH_GROUPS];
static unsigned int s_arith_groups;
static unsigned char s_arith_bytes[TEST_ARITH_BYTES];

// one group kept for the arithmetic code's stream, from s_symbols
static void test_arith_keep(unsigned long long n, unsigned long long values)
{
    const unsigned int group = s_arith_groups;
    s_arith_groups += 1u;
    s_arith_n[group] = n;
    s_arith_values[group] = values;
    for (unsigned long long value = 0ULL; value < values; value += 1ULL)
    {
        s_arith_counts[group][value] = 0ULL;
    }
    for (unsigned long long at = 0ULL; at < n; at += 1ULL)
    {
        s_arith_symbols[group][at] = s_symbols[at];
        s_arith_counts[group][s_symbols[at]] += 1ULL;
    }
}

// The kept groups in one arithmetic stream, each its counts and then its symbols. The decode gives each back. The
// stream's bits are at max the sum of C0's bits of the groups' symbols and counts, plus 1. The loss of these few steps
// is under 2^-20 bits
static void test_arith(ExactCountsCtx *counts)
{
    ExactArithCtx *arith = exact_arith_open(TEST_CODE_VALUES);
    s_checks += 1u;
    int good = (arith != 0);
    unsigned long long ideal = 0ULL;
    if (good)
    {
        exact_arith_encode_start(arith, s_arith_bytes, TEST_ARITH_BYTES);
    }
    for (unsigned int group = 0u; good && (group < s_arith_groups); group += 1u)
    {
        const unsigned long long n = s_arith_n[group];
        const unsigned long long values = s_arith_values[group];
        unsigned long long parts[TEST_CODE_VALUES];
        unsigned long long parts_count = 0ULL;
        for (unsigned long long value = 0ULL; value < values; value += 1ULL)
        {
            if (s_arith_counts[group][value] != 0ULL)
            {
                parts[parts_count] = s_arith_counts[group][value];
                parts_count += 1ULL;
            }
        }
        const unsigned long long stars_and_bars[2] = {n, values - 1ULL};
        unsigned long long symbol_bits = 0ULL;
        unsigned long long count_bits = 0ULL;
        good = exact_counts_multinomial_bits(counts, n, parts, parts_count, &symbol_bits) &&
               exact_counts_multinomial_bits(counts, n + values - 1ULL, stars_and_bars, 2ULL, &count_bits) &&
               exact_arith_encode_counts(arith, s_arith_counts[group], values, n) &&
               exact_arith_encode_group(arith, s_arith_symbols[group], n, s_arith_counts[group], values);
        ideal += symbol_bits + count_bits;
    }
    unsigned long long bits = 0ULL;
    unsigned long long totals = 0ULL;
    good = good && exact_arith_encode_finish(arith, &bits, &totals) && (bits <= (ideal + 1ULL)) &&
           (totals < (1ULL << 36));
    if (good)
    {
        exact_arith_decode_start(arith, s_arith_bytes, bits);
    }
    for (unsigned int group = 0u; good && (group < s_arith_groups); group += 1u)
    {
        const unsigned long long values = s_arith_values[group];
        unsigned long long decoded_counts[TEST_CODE_VALUES];
        good = exact_arith_decode_counts(arith, values, s_arith_n[group], decoded_counts) &&
               exact_arith_decode_group(arith, s_arith_n[group], decoded_counts, values, s_decoded);
        for (unsigned long long value = 0ULL; good && (value < values); value += 1ULL)
        {
            good = (decoded_counts[value] == s_arith_counts[group][value]);
        }
        for (unsigned long long at = 0ULL; good && (at < s_arith_n[group]); at += 1ULL)
        {
            good = (s_decoded[at] == s_arith_symbols[group][at]);
        }
    }
    if (!good)
    {
        s_failed += 1u;
        test_say("  FAIL the arithmetic code: ");
        test_number(bits);
        test_say(" bits against C0's ");
        test_number(ideal);
        test_say("\n");
    }
    exact_arith_close(arith);
}

// The code of groups of one symbol, of two, of 1 1 2 3, and of 5,000 symbols drawn over 37 values, the first and the
// last arrangement among them
static void test_code(void)
{
    ExactCodeCtx *code = exact_code_open(TEST_CODE_SYMBOLS, TEST_CODE_VALUES);
    ExactCountsCtx *counts = exact_counts_open(1ULL << 20);
    s_checks += 1u;
    if ((code == 0) || (counts == 0))
    {
        s_failed += 1u;
        test_say("  FAIL the code did not open\n");
        exact_code_close(code);
        exact_counts_close(counts);
        return;
    }
    s_arith_groups = 0u;
    s_symbols[0] = 0u;
    test_code_group(code, counts, "one symbol", 1ULL, 1ULL);
    test_arith_keep(1ULL, 1ULL);
    s_symbols[0] = 1u;
    s_symbols[1] = 0u;
    test_code_group(code, counts, "1 0", 2ULL, 2ULL);
    test_arith_keep(2ULL, 2ULL);
    s_symbols[0] = 1u;
    s_symbols[1] = 1u;
    s_symbols[2] = 2u;
    s_symbols[3] = 3u;
    test_code_group(code, counts, "1 1 2 3", 4ULL, 4ULL);
    test_arith_keep(4ULL, 4ULL);
    unsigned long long state = 0x9E3779B97F4A7C15ULL;
    for (unsigned long long at = 0ULL; at < TEST_CODE_SYMBOLS; at += 1ULL)
    {
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        // a skewed draw: low values more often, as residuals fall
        const unsigned int drawn = (unsigned int)((state >> 20) % TEST_CODE_VALUES);
        s_symbols[at] = (drawn * drawn) / TEST_CODE_VALUES;
    }
    test_code_group(code, counts, "5,000 drawn symbols", TEST_CODE_SYMBOLS, TEST_CODE_VALUES);
    test_arith_keep(TEST_CODE_SYMBOLS, TEST_CODE_VALUES);
    // the first arrangement, every value in order, has rank 0; the last, in reverse, has the greatest
    for (unsigned long long at = 0ULL; at < TEST_CODE_SYMBOLS; at += 1ULL)
    {
        s_symbols[at] = (unsigned int)((at * TEST_CODE_VALUES) / TEST_CODE_SYMBOLS);
    }
    test_code_group(code, counts, "the first arrangement", TEST_CODE_SYMBOLS, TEST_CODE_VALUES);
    test_arith_keep(TEST_CODE_SYMBOLS, TEST_CODE_VALUES);
    for (unsigned long long at = 0ULL; at < TEST_CODE_SYMBOLS; at += 1ULL)
    {
        s_symbols[at] = (unsigned int)(TEST_CODE_VALUES - 1ULL - ((at * TEST_CODE_VALUES) / TEST_CODE_SYMBOLS));
    }
    test_code_group(code, counts, "the last arrangement", TEST_CODE_SYMBOLS, TEST_CODE_VALUES);
    test_arith_keep(TEST_CODE_SYMBOLS, TEST_CODE_VALUES);
    test_arith(counts);
    exact_code_close(code);
    exact_counts_close(counts);
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    ExactCountsCtx *counts = exact_counts_open(1ULL << 20);
    if (counts == 0)
    {
        test_say("  FAIL the counts did not open\n");
        return 1;
    }
    // 4! / (2! 1! 1!) = 12, under 2^4
    const unsigned long long twelve[3] = {2ULL, 1ULL, 1ULL};
    test_bits(counts, "4! / 2! 1! 1!", 4ULL, twelve, 3ULL, 4ULL);
    // 10! = 3,628,800, under 2^22
    const unsigned long long ones[10] = {1ULL, 1ULL, 1ULL, 1ULL, 1ULL, 1ULL, 1ULL, 1ULL, 1ULL, 1ULL};
    test_bits(counts, "10!", 10ULL, ones, 10ULL, 22ULL);
    // C(19, 9) = 92,378, under 2^17
    const unsigned long long nineteen[2] = {10ULL, 9ULL};
    test_bits(counts, "C(19, 9)", 19ULL, nineteen, 2ULL, 17ULL);
    // one value alone has one arrangement, and it costs nothing
    const unsigned long long alone[1] = {5ULL};
    test_bits(counts, "5! / 5!", 5ULL, alone, 1ULL, 0ULL);
    // an exact power of two: 8 arrangements take 3 bits and not 4, and 2 take 1
    const unsigned long long eight[2] = {7ULL, 1ULL};
    test_bits(counts, "8! / 7!", 8ULL, eight, 2ULL, 3ULL);
    const unsigned long long two[2] = {1ULL, 1ULL};
    test_bits(counts, "2! / 1! 1!", 2ULL, two, 2ULL, 1ULL);
    // 6 arrangements, between the powers 4 and 8
    const unsigned long long six[2] = {2ULL, 2ULL};
    test_bits(counts, "4! / 2! 2!", 4ULL, six, 2ULL, 3ULL);
    // C(100, 50) = 100,891,344,545,564,193,334,812,497,256, under 2^97
    const unsigned long long hundred[2] = {50ULL, 50ULL};
    test_bits(counts, "C(100, 50)", 100ULL, hundred, 2ULL, 97ULL);
    // 300 parts of (7919 i mod 613) + 1, which sum to 92,717: a product of many limbs
    static unsigned long long many[300];
    unsigned long long total = 0ULL;
    for (unsigned long long i = 0ULL; i < 300ULL; i += 1ULL)
    {
        many[i] = ((i * 7919ULL) % 613ULL) + 1ULL;
        total += many[i];
    }
    test_bits(counts, "92,717 over 300 parts", total, many, 300ULL, 735680ULL);
    // parts that do not sum to the total are no multinomial, and the call refuses them
    unsigned long long bits = 0ULL;
    s_checks += 1u;
    if (exact_counts_multinomial_bits(counts, 5ULL, twelve, 3ULL, &bits))
    {
        s_failed += 1u;
        test_say("  FAIL parts of 4 taken as a total of 5\n");
    }
    // a group of the values 1, 1, 2 and 3: 12 arrangements, and C(4 + 3 - 1, 3 - 1) = 15 for its counts
    const int values[4] = {1, 1, 2, 3};
    ExactCountsBound bound = {0ULL, 0ULL};
    s_checks += 1u;
    if (!exact_counts_group(counts, values, 0, 4ULL, &bound) || (bound.bits != 4ULL) || (bound.count_bits != 4ULL))
    {
        s_failed += 1u;
        test_say("  FAIL the group 1, 1, 2, 3\n");
    }
    // Laplace's code of three contexts: 1 one in 3 takes 4! / (1! 2!) = 12, 0 in 2 takes 3! / (0! 2!) = 3, and an
    // empty context 1. The product 36 is under 2^6
    const unsigned long long decisions[3] = {3ULL, 2ULL, 0ULL};
    const unsigned long long hits[3] = {1ULL, 0ULL, 0ULL};
    s_checks += 1u;
    if (!exact_counts_laplace_bits(counts, decisions, hits, 3ULL, &bits) || (bits != 6ULL))
    {
        s_failed += 1u;
        test_say("  FAIL Laplace's code of 1 in 3 and 0 in 2\n");
    }
    // one context of 50 ones in 99 is 100! / (50! 49! 1!), the multinomial's count of the same parts
    const unsigned long long wide_n[1] = {99ULL};
    const unsigned long long wide_k[1] = {50ULL};
    const unsigned long long wide_parts[3] = {50ULL, 49ULL, 1ULL};
    unsigned long long expected = 0ULL;
    s_checks += 1u;
    if (!exact_counts_laplace_bits(counts, wide_n, wide_k, 1ULL, &bits) ||
        !exact_counts_multinomial_bits(counts, 100ULL, wide_parts, 3ULL, &expected) || (bits != expected))
    {
        s_failed += 1u;
        test_say("  FAIL Laplace's code of 50 in 99 against its multinomial\n");
    }
    // more ones than decisions is no context, and the call refuses it
    s_checks += 1u;
    if (exact_counts_laplace_bits(counts, wide_k, wide_n, 1ULL, &bits))
    {
        s_failed += 1u;
        test_say("  FAIL 99 ones in 50 decisions taken as a context\n");
    }
    exact_counts_close(counts);
    // Two frames of 3 x 1, 10 12 15 then 13 12 11. Each pixel's level is its two samples' sum: 23, 24 and 26, with
    // differences 3, 0 and -4. Each neighbor pair's level is its four samples' sum: 47 and 50, with e = 3 - 0 and
    // 0 - (-4). A second pass of the same frames doubles each sum
    ExactTransferCtx *transfer = exact_transfer_open();
    const unsigned short before[3] = {10u, 12u, 15u};
    const unsigned short after[3] = {13u, 12u, 11u};
    s_checks += 1u;
    if ((transfer == 0) || !exact_transfer_add(transfer, before, after, 3ULL, 1ULL, 0) ||
        !exact_transfer_add(transfer, before, after, 3ULL, 1ULL, 0))
    {
        s_failed += 1u;
        test_say("  FAIL the transfer sums did not open or add\n");
    }
    else
    {
        const unsigned long long time_levels[3] = {23ULL, 24ULL, 26ULL};
        const long long time_sums[3] = {6LL, 0LL, -8LL};
        const unsigned long long time_squares[3] = {18ULL, 0ULL, 32ULL};
        int good = (exact_transfer_time(transfer, 25ULL)->pairs == 0ULL);
        for (unsigned int at = 0u; at < 3u; at += 1u)
        {
            const ExactTransferSums *sums = exact_transfer_time(transfer, time_levels[at]);
            good = good && (sums->pairs == 2ULL) && (sums->sum == time_sums[at]) && (sums->squares == time_squares[at]);
        }
        const ExactTransferSums *first = exact_transfer_neighbor(transfer, 47ULL);
        const ExactTransferSums *second = exact_transfer_neighbor(transfer, 50ULL);
        good = good && (first->pairs == 2ULL) && (first->sum == 6LL) && (first->squares == 18ULL) &&
               (second->pairs == 2ULL) && (second->sum == 8LL) && (second->squares == 32ULL);
        if (!good)
        {
            s_failed += 1u;
            test_say("  FAIL the transfer sums of 10 12 15 then 13 12 11\n");
        }
        // C18 on d = 3 0 -4, added twice. The squares are 2 x (9 + 0 + 16) = 50, and so are the columns, one pixel
        // each. The one row's sum, -1, squared twice is 2, and so is the plane's
        const unsigned long long lines[EXACT_TRANSFER_LINE_SUMS] = {50ULL, 2ULL, 50ULL, 2ULL};
        s_checks += 1u;
        int lines_good = (exact_transfer_frame_pairs(transfer) == 2ULL);
        for (unsigned int which = 0u; which < EXACT_TRANSFER_LINE_SUMS; which += 1u)
        {
            const unsigned int *sum = exact_transfer_line(transfer, which);
            lines_good = lines_good && (sum[0] == (unsigned int)lines[which]);
            for (unsigned int limb = 1u; limb < EXACT_TRANSFER_LINE_LIMBS; limb += 1u)
            {
                lines_good = lines_good && (sum[limb] == 0u);
            }
        }
        if (!lines_good)
        {
            s_failed += 1u;
            test_say("  FAIL the line sums of C18\n");
        }
    }
    exact_transfer_close(transfer);
    // The same frames with the third pixel out of the mask. The time table keeps levels 23 and 24 and drops 26. The
    // neighbor table keeps the pair at 47 and drops the pair at 50, whose second pixel is out
    const unsigned char mask[3] = {1u, 1u, 0u};
    ExactTransferCtx *masked = exact_transfer_open();
    s_checks += 1u;
    int masked_good = (masked != 0) && exact_transfer_add(masked, before, after, 3ULL, 1ULL, mask);
    masked_good = masked_good && (exact_transfer_time(masked, 23ULL)->pairs == 1ULL) &&
                  (exact_transfer_time(masked, 24ULL)->pairs == 1ULL) &&
                  (exact_transfer_time(masked, 26ULL)->pairs == 0ULL) &&
                  (exact_transfer_neighbor(masked, 47ULL)->pairs == 1ULL) &&
                  (exact_transfer_neighbor(masked, 47ULL)->squares == 9ULL) &&
                  (exact_transfer_neighbor(masked, 50ULL)->pairs == 0ULL);
    if (!masked_good)
    {
        s_failed += 1u;
        test_say("  FAIL the transfer sums under a mask\n");
    }
    exact_transfer_close(masked);
    test_code();
    test_say("  exact_counts: ");
    test_number(s_checks);
    test_say(" checks, ");
    test_number(s_failed);
    test_say(" failed\n");
    return (s_failed == 0u) ? 0 : 1;
}
