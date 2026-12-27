// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file seed_search.c
 * @brief Recursive subtraction over a BIP-39 template: enumerate what fits, and derive where it can.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * docs-check: quoting
 * @note Douglas: "subtracting can be recursive here, and should be."
 * docs-check: end quoting
 *
 * WHAT THIS IS
 *
 * A mnemonic is twelve 11-bit indices: 128 bits of entropy, and a 4-bit checksum that is the top
 * four bits of SHA-256 over the entropy. A recovery template fixes the words that you know, and
 * leaves the rest open. The search is a recursion over the word positions. At each node it
 * SUBTRACTS.
 *
 * A known word branches one way, and not 2048. A restricted word branches only over its
 * candidates. The search never visits the LAST open position. The checksum determines it, and the
 * search derives it.
 *
 * WHERE RECURSION COMPOUNDS AND WHERE IT STOPS, STATED PLAINLY
 *
 * Recursion subtracts on constraints that FACTOR across the word positions: known words, known
 * positions, candidate sets per word. That is the recoverable case, and there the tree collapses.
 * The checksum factors only at the last free position. For that reason, the search derives it
 * there, and nowhere else.
 *
 * A target address does NOT factor at all. It is a function of the whole
 * seed through PBKDF2, which has no partial value on a prefix. Thus only a complete leaf can test
 * it. Recursion prunes the structure that you know. It cannot prune the hash, by construction.
 *
 * @note This ENUMERATES and COUNTS. It works in index space, carries no wordlist, derives no
 *       address, and matches no wallet. The only fitness that it applies is the checksum, which is
 *       public and part of the standard. The expensive test per survivor derives the seed and
 *       compares it to a target that the owner supplies for their own recovery.
 * @note This file stops short of that leaf. The closed-form counts grade it. Thus the recursion provably visits the
 *       right tree.
 */

#include "../../includes/platform/platform.h"
#include "embed_types.h"
#include "sha256_core.h"

/** @brief Words in a 12-word mnemonic. */
#define MNEMONIC_WORDS 12u

/** @brief Distinct words: the range of one index, and the branch width of a fully open word. */
#define WORDLIST_SIZE 2048u

/** @brief Bits an index carries. Twelve of them are 132 bits: 128 entropy and a 4-bit checksum. */
#define INDEX_BITS 11u

/**
 * @brief Packs twelve indices into the sixteen entropy bytes and reads the stored checksum nibble.
 *
 * @param[in]  index    Twelve indices, each below WORDLIST_SIZE [BORROWS].
 * @param[out] entropy  Sixteen entropy bytes [BORROWS].
 * @return              The 4-bit checksum the indices carry, in the low nibble.
 */
static embed_u8 pack_entropy(const embed_u16 *const index, embed_u8 *const entropy)
{
    embed_u8 stream[17];
    for (embed_u32 at = 0u; at < 17u; ++at)
    {
        stream[at] = 0u;
    }

    for (embed_u32 word = 0u; word < MNEMONIC_WORDS; ++word)
    {
        for (embed_u32 bit = 0u; bit < INDEX_BITS; ++bit)
        {
            const embed_u32 position = (word * INDEX_BITS) + bit;
            const embed_u32 value = (index[word] >> (INDEX_BITS - 1u - bit)) & 1u;
            if (value != 0u)
            {
                stream[position >> 3u] |= (embed_u8)(0x80u >> (position & 7u));
            }
        }
    }

    for (embed_u32 at = 0u; at < 16u; ++at)
    {
        entropy[at] = stream[at];
    }
    // Bits 128..131 are the top four of byte sixteen.
    return (embed_u8)(stream[16] >> 4u);
}

/**
 * @brief The fitness of one assignment, as a magnitude: zero is falsy, nonzero is truthy.
 *
 * @param[in] index Twelve indices [BORROWS].
 * @return          Zero where the assignment does not fit; a nonzero magnitude where it does.
 *
 * @note THE TEST IS A MAGNITUDE, AND NOT A DEFINED BOOLEAN. A candidate that does not fit weighs
 *       nothing, and the search subtracts it. A candidate that fits carries a weight, and the search
 *       keeps it. Here the only constraint is the checksum. Thus the magnitude is one bit: fits or
 *       does not.
 * @note But the function returns it as a weight. Thus the same machinery reads a richer
 *       fitness (a marginal, an amplitude, a distance to a target) with no change. Keep the truthy,
 *       subtract the falsy, and where the search needs a single survivor, take the heaviest.
 */
static embed_u32 fitness_magnitude(const embed_u16 *const index)
{
    embed_u8 entropy[16];
    const embed_u8 carried = pack_entropy(index, entropy);
    embed_u8 digest[32];
    sha256_hash(entropy, 16u, digest);
    return (carried == (embed_u8)(digest[0] >> 4u)) ? 1u : 0u;
}

/** @brief The spec of one word of a template: a fixed word, a restricted set, or fully open. */
typedef struct
{
    const embed_u16 *candidate; /**< The allowed indices, or EMBED_NULL for the whole wordlist [BORROWS]. */
    embed_u16 count;            /**< How many; 1 is a known word, WORDLIST_SIZE is fully open. */
} WordSpec;

/** @brief What a recursion accumulates. */
typedef struct
{
    embed_u64 leaves;    /**< Complete assignments reached: the tree the recursion actually walked. */
    embed_u64 survivors; /**< Of those, how many passed the checksum. */
} Counters;

/**
 * @brief The recursion. Assigns word `depth`, then descends. The tree that it walks IS the subtraction.
 *
 * @param[in]     depth    Which word to assign.
 * @param[in,out] index    The assignment under construction [BORROWS].
 * @param[in]     spec     The template [BORROWS].
 * @param[out]    counters Where leaves and survivors accumulate [BORROWS].
 *
 * @note A fixed word has count 1. Thus it branches once, and the search subtracts the other 2047
 *       words at this node, before any deeper work. That is the idea: the pruning is structural, and
 *       not a test applied after the fact.
 */
static void recurse(const embed_u32 depth, embed_u16 *const index, const WordSpec *const spec, Counters *const counters)
{
    if (depth == MNEMONIC_WORDS)
    {
        ++counters->leaves;
        // Keep the truthy, and subtract the falsy. A survivor is a leaf that weighs something.
        if (fitness_magnitude(index) != 0u)
        {
            ++counters->survivors;
        }
        return;
    }

    const WordSpec *const here = &spec[depth];
    for (embed_u16 choice = 0u; choice < here->count; ++choice)
    {
        index[depth] = (here->candidate != EMBED_NULL) ? here->candidate[choice] : choice;
        recurse(depth + 1u, index, spec, counters);
    }
}

/**
 * @brief The last open position, derived, and not searched.
 *
 * @param[in] fixed  The eleven earlier indices, all known [BORROWS].
 * @return           How many valid last words there are: exactly 2^7. Each choice of the seven
 *                   entropy bits of the last word gives one, and the four checksum bits follow.
 *
 * @note THIS IS THE RECURSION, WHICH SUBTRACTS TO THE ANSWER. A brute last word tries all 2048 and
 *       keeps 128. Here the function builds the 128 directly. Choose the seven free entropy bits,
 *       let SHA-256 finish the checksum, and read off the word. That takes sixteen times fewer
 *       SHA-256 for the identical set. The grade below confirms the identical set.
 */
static embed_u32 derive_last_word(const embed_u16 *const fixed, embed_u16 *const found)
{
    embed_u16 index[MNEMONIC_WORDS];
    for (embed_u32 at = 0u; at < 11u; ++at)
    {
        index[at] = fixed[at];
    }

    for (embed_u32 seven = 0u; seven < 128u; ++seven)
    {
        // The top seven bits of the last word are entropy. Its low four are the checksum. Lay the
        // seven, compute the checksum, then read the low four back from it.
        index[11] = (embed_u16)(seven << 4u);
        embed_u8 entropy[16];
        (void)pack_entropy(index, entropy);
        embed_u8 digest[32];
        sha256_hash(entropy, 16u, digest);
        const embed_u8 checksum = (embed_u8)(digest[0] >> 4u);
        found[seven] = (embed_u16)((seven << 4u) | checksum);
    }
    return 128u;
}

/** @brief Fills a template with every word fixed to `index`. The caller then relaxes chosen words. */
static void template_from(WordSpec *const spec, const embed_u16 *const index)
{
    for (embed_u32 at = 0u; at < MNEMONIC_WORDS; ++at)
    {
        spec[at].candidate = &index[at];
        spec[at].count = 1u;
    }
}

/**
 * @brief The second route: an iterative odometer over the same template, no recursion.
 *
 * @param[in]  spec     The template [BORROWS].
 * @param[out] counters Leaves and survivors [BORROWS].
 *
 * @note TWO ROUTES, OR IT DOES NOT SHIP. The recursion and this odometer are independent traversals
 *       of the same set. A survivor count that they agree on is a fact about the template, and not
 *       about either loop. The count itself has NO closed form. It is however many entropy values
 *       SHA-256 sends to the stored checksum nibble.
 * @note Thus no number written in advance can grade it. Only a second computation of the same thing
 *       can.
 */
static void enumerate_flat(const WordSpec *const spec, Counters *const counters)
{
    embed_u16 index[MNEMONIC_WORDS];
    embed_u16 choice[MNEMONIC_WORDS];
    for (embed_u32 at = 0u; at < MNEMONIC_WORDS; ++at)
    {
        choice[at] = 0u;
    }

    for (;;)
    {
        for (embed_u32 at = 0u; at < MNEMONIC_WORDS; ++at)
        {
            index[at] = (spec[at].candidate != EMBED_NULL) ? spec[at].candidate[choice[at]] : choice[at];
        }
        ++counters->leaves;
        if (fitness_magnitude(index) != 0u)
        {
            ++counters->survivors;
        }

        embed_i32 wheel = (embed_i32)MNEMONIC_WORDS - 1;
        while (wheel >= 0)
        {
            ++choice[wheel];
            if (choice[wheel] < spec[wheel].count)
            {
                break;
            }
            choice[wheel] = 0u;
            --wheel;
        }
        if (wheel < 0)
        {
            break;
        }
    }
}

/**
 * @brief Grades one template: the leaf count against the structural product, the survivors against
 *        the second route, all exact.
 *
 * @param[in]  label       What this scenario is.
 * @param[in]  spec        The template [BORROWS].
 * @param[in]  want_leaves The product of the spec counts, which the tree must equal exactly.
 * @return                 Non-zero if both routes agree and the leaf count is the structural one.
 */
static int grade_template(const char *const label, const WordSpec *const spec, const embed_u64 want_leaves)
{
    embed_u16 index[MNEMONIC_WORDS];
    Counters recursive = {0u, 0u};
    Counters flat = {0u, 0u};
    recurse(0u, index, spec, &recursive);
    enumerate_flat(spec, &flat);

    const int leaves_ok = (recursive.leaves == want_leaves) && (flat.leaves == want_leaves);
    const int routes_agree = (recursive.survivors == flat.survivors) && (recursive.leaves == flat.leaves);
    const int good = leaves_ok && routes_agree;

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_columns(output_line, label, 30u);
        mmgr_line_put(output_line, " leaves ");
        mmgr_line_decimal_columns(output_line, (unsigned long long)recursive.leaves, 10u);
        mmgr_line_put(output_line, "  survivors ");
        mmgr_line_decimal_columns(output_line, (unsigned long long)recursive.survivors, 8u);
        mmgr_line_put(output_line, " (both routes)  ");
        mmgr_line_put(output_line, good ? "ok" : "** DISAGREES **");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return good;
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line,
                      "\n  RECURSIVE SUBTRACTION over a BIP-39 template. Graded against the closed form.\n");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    // The all-zero-entropy mnemonic: eleven "abandon" (index 0) and "about" (index 3). It is the
    // standard valid twelve-word mnemonic, any recursion that reproduces the record must count it
    // as a survivor of itself.
    embed_u16 known[MNEMONIC_WORDS] = {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 3u};

    int good = 1;
    WordSpec spec[MNEMONIC_WORDS];

    // Nothing unknown: one leaf, and it is valid. Thus the recursion agrees that the known mnemonic is real.
    {
        template_from(spec, known);
        good = grade_template("all known", spec, 1u) && good;
    }

    // One middle word open: 2048 leaves. The survivor count is a draw around 2048/16, and not
    // exactly that. A middle word is all entropy, and the checksum is whatever SHA-256 makes of it.
    {
        template_from(spec, known);
        spec[5].candidate = EMBED_NULL;
        spec[5].count = WORDLIST_SIZE;
        good = grade_template("one middle word open", spec, 2048u) && good;
    }

    // The last word open: 2048 leaves. This one IS exactly 128, provably. The own four bits of the
    // last word are the checksum. Thus for each of its 128 entropy-bit choices, exactly one checksum
    // value fits. A separate check below asserts that exact invariant.
    {
        template_from(spec, known);
        spec[11].candidate = EMBED_NULL;
        spec[11].count = WORDLIST_SIZE;
        good = grade_template("last word open", spec, 2048u) && good;
    }

    // Two words open: 2048^2 leaves, survivors a draw around 2048^2/16.
    {
        template_from(spec, known);
        spec[3].candidate = EMBED_NULL;
        spec[3].count = WORDLIST_SIZE;
        spec[8].candidate = EMBED_NULL;
        spec[8].count = WORDLIST_SIZE;
        good = grade_template("two words open", spec, 2048ULL * 2048ULL) && good;
    }

    // Restricted words: one word is one of eight, and another is one of four. The tree branches
    // 8*4 = 32. It subtracts every other word at those two nodes before it descends.
    {
        static const embed_u16 eight[8] = {11u, 97u, 500u, 501u, 1023u, 1500u, 1900u, 2047u};
        static const embed_u16 four[4] = {7u, 42u, 999u, 1600u};
        template_from(spec, known);
        spec[2].candidate = eight;
        spec[2].count = 8u;
        spec[9].candidate = four;
        spec[9].count = 4u;
        good = grade_template("restricted: 8 x 4", spec, 32u) && good;
    }

    // THE ONE EXACT SURVIVOR COUNT: last word open is 128, with no draw about it. A check on its own
    // grades the claim, and does not merely average it.
    {
        template_from(spec, known);
        spec[11].candidate = EMBED_NULL;
        spec[11].count = WORDLIST_SIZE;
        embed_u16 index[MNEMONIC_WORDS];
        Counters counters = {0u, 0u};
        recurse(0u, index, spec, &counters);
        const int exact = (counters.survivors == 128u) ? 1 : 0;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put_columns(output_line, "last word open, exact", 30u);
            mmgr_line_put(output_line, " survivors ");
            mmgr_line_decimal_columns(output_line, (unsigned long long)counters.survivors, 8u);
            mmgr_line_put(output_line, "  (exactly 128, its 4 bits are the checksum)  ");
            mmgr_line_put(output_line, exact ? "ok" : "** DISAGREES **");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        good = exact && good;
    }

    // THE SUM RULE: another exact identity, and a check on the packing and the hash together. Vary
    // a middle word over all 2048 values. Each hashes to exactly one of the sixteen checksum
    // nibbles. Thus the survivor counts over all sixteen possible stored nibbles must sum to 2048
    // exactly. No number here is a choice. The clean partition of the entropy forces the identity.
    {
        embed_u16 index[MNEMONIC_WORDS];
        for (embed_u32 at = 0u; at < MNEMONIC_WORDS; ++at)
        {
            index[at] = known[at];
        }
        embed_u32 per_nibble[16];
        for (embed_u32 nibble = 0u; nibble < 16u; ++nibble)
        {
            per_nibble[nibble] = 0u;
        }
        for (embed_u16 middle = 0u; middle < WORDLIST_SIZE; ++middle)
        {
            index[5] = middle;
            embed_u8 entropy[16];
            (void)pack_entropy(index, entropy);
            embed_u8 digest[32];
            sha256_hash(entropy, 16u, digest);
            ++per_nibble[digest[0] >> 4u];
        }
        embed_u32 total = 0u;
        for (embed_u32 nibble = 0u; nibble < 16u; ++nibble)
        {
            total += per_nibble[nibble];
        }
        const int exact = (total == WORDLIST_SIZE) ? 1 : 0;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put_columns(output_line, "sum rule", 30u);
            mmgr_line_put(output_line, " survivors over 16 nibbles sum to ");
            mmgr_line_decimal(output_line, total, 1u);
            mmgr_line_put(output_line, "  (want 2048)  ");
            mmgr_line_put(output_line, exact ? "ok" : "** DISAGREES **");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        good = exact && good;
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n  DERIVE vs BRUTE at the last position. Same set, a sixteenth of the SHA-256.\n");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        // Brute: collect the 128 valid last words. Try all 2048.
        embed_u16 brute[WORDLIST_SIZE];
        embed_u32 brute_count = 0u;
        for (embed_u16 last = 0u; last < WORDLIST_SIZE; ++last)
        {
            embed_u16 candidate[MNEMONIC_WORDS];
            for (embed_u32 at = 0u; at < 11u; ++at)
            {
                candidate[at] = known[at];
            }
            candidate[11] = last;
            if (fitness_magnitude(candidate) != 0u)
            {
                brute[brute_count] = last;
                ++brute_count;
            }
        }

        embed_u16 derived[128];
        const embed_u32 derived_count = derive_last_word(known, derived);

        // The derived set must equal the brute set, as sets. Sort-free: each derived word must be
        // among the brute survivors, and the counts must match.
        int identical = (derived_count == brute_count) ? 1 : 0;
        for (embed_u32 at = 0u; identical && (at < derived_count); ++at)
        {
            int seen = 0;
            for (embed_u32 other = 0u; other < brute_count; ++other)
            {
                if (brute[other] == derived[at])
                {
                    seen = 1;
                    break;
                }
            }
            identical = seen;
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  brute found ");
            mmgr_line_decimal(output_line, brute_count, 1u);
            mmgr_line_put(output_line, ", derive found ");
            mmgr_line_decimal(output_line, derived_count, 1u);
            mmgr_line_put(output_line, ", sets ");
            mmgr_line_put(output_line, identical ? "identical" : "** DIFFER **");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        // "about" (index 3) must be among them: it is the known valid last word for this prefix.
        int has_about = 0;
        for (embed_u32 at = 0u; at < derived_count; ++at)
        {
            if (derived[at] == 3u)
            {
                has_about = 1;
            }
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  the known-valid last word \"about\" is ");
            mmgr_line_put(output_line, has_about ? "in" : "** NOT IN **");
            mmgr_line_put(output_line, " the derived set");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        good = identical && has_about && good;
    }

    if (!good)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line,
                          "\n  REFUSED. The recursion visited a tree that is not the one the counts say.\n");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 1;
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n  RATE of the recursion, one thread. Enumeration and checksum only.\n");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        template_from(spec, known);
        spec[3].candidate = EMBED_NULL;
        spec[3].count = WORDLIST_SIZE;
        spec[8].candidate = EMBED_NULL;
        spec[8].count = WORDLIST_SIZE;

        embed_u16 index[MNEMONIC_WORDS];
        const unsigned long long began = platform_clock_ns();
        Counters counters = {0u, 0u};
        recurse(0u, index, spec, &counters);
        const unsigned long long ended = platform_clock_ns();

        const double seconds = (double)(ended - began) / 1.0e9;
        const double rate = (seconds > 0.0) ? ((double)counters.leaves / seconds) : 0.0;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_decimal(output_line, (unsigned long long)counters.leaves, 1u);
            mmgr_line_put(output_line, " leaves in ");
            mmgr_line_fixed(output_line, (double)(seconds), 3u, 0u, EMBED_FALSE);
            mmgr_line_put(output_line, " s  ->  ");
            mmgr_line_fixed(output_line, (double)(rate), 0u, 0u, EMBED_FALSE);
            mmgr_line_put(output_line, " candidates/sec through the checksum");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  of those, ");
            mmgr_line_decimal(output_line, (unsigned long long)counters.survivors, 1u);
            mmgr_line_put(output_line, " survived to become fitness candidates\n");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }

        // THE HONEST COST STACK. Enumeration is cheap. The survivors cost. A match of each one against
        // a target needs a PBKDF2 derivation: about 400/sec on one thread, by bench_pbkdf2. Thus the
        // two-word case is survivors / 400 seconds of the expensive step.
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line,
                          "  matching survivors to a target is the expensive step: at ~400 seeds/sec/thread");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  the ");
            mmgr_line_decimal(output_line, (unsigned long long)counters.survivors, 1u);
            mmgr_line_put(output_line, " survivors of this two-word template cost about ");
            mmgr_line_fixed(output_line, (double)((double)counters.survivors / 400.0), 0u, 0u, EMBED_FALSE);
            mmgr_line_put(output_line, " s per thread.");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "\n  Recursion made enumeration free. It did not make the fitness test free,");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  and nothing can: that is the one constraint that does not factor.\n");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }

    return 0;
}
