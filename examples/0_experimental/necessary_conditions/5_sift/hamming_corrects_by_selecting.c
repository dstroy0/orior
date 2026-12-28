// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: EXP-x-003
//
// The code of Hamming (1950) corrects a flipped bit, as its checks allow a single word.
//
//   Usage:  examples/0_experimental/necessary_conditions/build_necessary_conditions.sh hamming_corrects_by_selecting
//
// The program reads no corpus. A word has four bits of data and three of parity. Each check is a necessary condition of
// a word of the code. The checks that fail are the number of the bit to flip.
//
// Two decoders read each word. The first one reads the checks. The second one takes the nearest of the sixteen words of
// the code, and it reads no check. The code is a perfect one, and the two must thus agree on every word. A third
// decoder that corrects nothing shows that they could disagree.
//
// The floor is the bound of Hamming. Two flips look like one flip of another word, and both decoders give that word.
#include "platform/platform.h"

#include "../../exact_zeta/zeta_shuffle.h"

#define HAMMING_SEED 0x8A33u
#define HAMMING_TRIALS 400u
#define HAMMING_BITS 7u
#define HAMMING_DATA 4u
#define HAMMING_CHECKS 3u
#define HAMMING_WORDS 16u

// The places of the data and of the parity in a word. A check has one bit for each place that it covers
static const unsigned int s_data[HAMMING_DATA] = {2u, 4u, 5u, 6u};
static const unsigned int s_parity[HAMMING_CHECKS] = {0u, 1u, 3u};
static const unsigned int s_checks[HAMMING_CHECKS] = {0x55u, 0x66u, 0x78u};

typedef struct
{
    unsigned int by_checks;
    unsigned int by_nearest;
    unsigned int agreed;
} HammingTally;

// each word is a number, and the pool holds the lines of the output
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 20u;
}

static unsigned int hamming_ones(unsigned int bits)
{
    unsigned int count = 0u;
    for (unsigned int left = bits; left != 0u; left &= left - 1u)
    {
        count += 1u;
    }
    return count;
}

// the word of four bits of data, with an even count of ones in every check
static unsigned int hamming_word(unsigned int data)
{
    unsigned int word = 0u;
    for (unsigned int bit = 0u; bit < HAMMING_DATA; bit += 1u)
    {
        word |= ((data >> bit) & 1u) << s_data[bit];
    }
    for (unsigned int check = 0u; check < HAMMING_CHECKS; check += 1u)
    {
        word |= (hamming_ones(word & s_checks[check]) % 2u) << s_parity[check];
    }
    return word;
}

static unsigned int hamming_data(unsigned int word)
{
    unsigned int data = 0u;
    for (unsigned int bit = 0u; bit < HAMMING_DATA; bit += 1u)
    {
        data |= ((word >> s_data[bit]) & 1u) << bit;
    }
    return data;
}

// The data of a word by its checks. `*flipped` is the number of the bit that they name from 1, or 0 where none fails
static unsigned int hamming_checked(unsigned int word, unsigned int *flipped)
{
    *flipped = 0u;
    for (unsigned int check = 0u; check < HAMMING_CHECKS; check += 1u)
    {
        *flipped |= (hamming_ones(word & s_checks[check]) % 2u) << check;
    }
    return hamming_data((*flipped != 0u) ? (word ^ (1u << (*flipped - 1u))) : word);
}

// the data of the nearest word of the code
static unsigned int hamming_nearest(unsigned int word)
{
    unsigned int best = 0u;
    unsigned int least = HAMMING_BITS + 1u;
    for (unsigned int data = 0u; data < HAMMING_WORDS; data += 1u)
    {
        const unsigned int apart = hamming_ones(hamming_word(data) ^ word);
        best = (apart < least) ? data : best;
        least = (apart < least) ? apart : least;
    }
    return best;
}

// four drawn bits
static unsigned int hamming_drawn(ZetaTwister *twister)
{
    unsigned int data = 0u;
    for (unsigned int bit = 0u; bit < HAMMING_DATA; bit += 1u)
    {
        data |= twister_below(twister, 2u) << bit;
    }
    return data;
}

// Words with `flips` drawn bits flipped, each at another place, through both decoders
static HammingTally hamming_sent(ZetaTwister *twister, unsigned int flips)
{
    HammingTally tally = {0};
    for (unsigned int trial = 0u; trial < HAMMING_TRIALS; trial += 1u)
    {
        const unsigned int data = hamming_drawn(twister);
        unsigned int word = hamming_word(data);
        unsigned int places[HAMMING_BITS] = {0u, 1u, 2u, 3u, 4u, 5u, 6u};
        unsigned int flipped = 0u;
        for (unsigned int flip = 0u; flip < flips; flip += 1u)
        {
            const unsigned int last = HAMMING_BITS - flip - 1u;
            const unsigned int drawn = twister_below(twister, last + 1u);
            word ^= 1u << places[drawn];
            places[drawn] = places[last];
        }
        const unsigned int checked = hamming_checked(word, &flipped);
        const unsigned int nearest = hamming_nearest(word);
        tally.by_checks += (checked == data) ? 1u : 0u;
        tally.by_nearest += (nearest == data) ? 1u : 0u;
        tally.agreed += (checked == nearest) ? 1u : 0u;
    }
    return tally;
}

static void hamming_count_put(VerbaLinea *line, const char *label, unsigned int count, const char *after)
{
    mmgr_line_put(line, label);
    mmgr_line_decimal(line, count, 1u);
    mmgr_line_put(line, " / ");
    mmgr_line_decimal(line, HAMMING_TRIALS, 1u);
    mmgr_line_put(line, after);
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    VerbaLinea *const line = platform_line_out();
    ZetaTwister twister;
    unsigned int flipped = 0u;
    unsigned int clean = 0u;
    twister_seed(&twister, HAMMING_SEED);
    const HammingTally one = hamming_sent(&twister, 1u);
    // one flip of the bit in the middle of a word, for the decoder that corrects nothing
    const unsigned int hit = hamming_word(0xDu) ^ (1u << 4u);
    const int splits = hamming_checked(hit, &flipped) != hamming_data(hit);
    for (unsigned int trial = 0u; trial < HAMMING_TRIALS; trial += 1u)
    {
        const unsigned int data = hamming_drawn(&twister);
        clean += ((hamming_checked(hamming_word(data), &flipped) == data) && (flipped == 0u)) ? 1u : 0u;
    }
    const HammingTally two = hamming_sent(&twister, 2u);
    mmgr_line_put(line, "  Hamming(7,4) corrects by selecting the codeword the parity checks allow\n"
                        "  declared inputs: trials=");
    mmgr_line_decimal(line, HAMMING_TRIALS, 1u);
    mmgr_line_put(line, " seed=0x8A33\n\n  single-bit errors over ");
    mmgr_line_decimal(line, HAMMING_TRIALS, 1u);
    hamming_count_put(line, " trials:\n    syndrome recovered the sent word:  ", one.by_checks, "\n");
    hamming_count_put(line, "    nearest  recovered the sent word:  ", one.by_nearest, "\n");
    hamming_count_put(line, "    the two routes agreed:             ", one.agreed, "\n");
    mmgr_line_put(line, "\n  divergence probe: broken decoder splits from the good one: ");
    mmgr_line_put(line, splits ? "True\n" : "False\n");
    hamming_count_put(line, "  null: with no channel error, nothing is corrected: ", clean, " untouched\n");
    mmgr_line_put(line, "\n  floor: two-bit errors, over ");
    mmgr_line_decimal(line, HAMMING_TRIALS, 1u);
    hamming_count_put(line, " trials:\n    corrected to the WRONG word:       ", HAMMING_TRIALS - two.by_checks, "\n");
    hamming_count_put(line, "    and the two routes still agreed:   ", two.agreed, "\n");
    mmgr_line_put(line, "\n  within one flip the recovery is exact and both routes agree by the perfect-code\n"
                        "  theorem; the broken probe shows that agreement can fail. It means something. two\n"
                        "  flips are the floor: corrected confidently to a wrong codeword the two routes still\n"
                        "  agree on, the Hamming bound and not a defect.\n");
    const int ok =
        (one.by_checks == HAMMING_TRIALS) && (one.by_nearest == HAMMING_TRIALS) && (one.agreed == HAMMING_TRIALS);
    return ok ? 0 : 1;
}
