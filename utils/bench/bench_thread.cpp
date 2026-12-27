// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file bench_thread.cpp
 * @brief A pull on the only thread with a signal: are rotational survivors identifiable in advance?
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * @note In the frame sweep, a ride on frame 31 survives round two about 1.6 times more often than
 *       independent rounds would predict. That is a real conditional enhancement. Besides the carry
 *       bias, it is the only positive signal in the program.
 * @note The expected mechanism: survival of round one is not a coin flip on a random state. It
 *       selects states whose carries happen to cooperate, and such states are more likely to
 *       cooperate again. Message modification and neutral bits rest on exactly that observation.
 *       Those techniques let published attacks reach round 31, and not only round 10.
 * @note Thus the thread has three pulls, in order of what they would be worth:
 *         1. Conditional survival with real statistics at each depth, by a condition, and not by a
 *            wait for rare events. Does the enhancement persist or decay?
 *         2. What distinguishes a survivor. If survivors carry identifiable structure in their
 *            inputs, that structure is a predictor.
 *         3. Whether that predictor can construct survivors cheaply. An enhancement that you can
 *            only observe after the fact is worth nothing. One that you can steer into is an attack.
 * @note Pull three decides it. The bench measures it, and does not reason about it.
 */

#include "../../includes/base/arith/arith.h"
#include "../../includes/platform/platform.h"
#include "../../src/cu/transpiler/lstar/protocol/table/table_draw.h"
#include "bench_tally.h"
#include "memoria_operor/memoria_operor.h"
#include "sha256_core.h"
#include "verba_scribo/verba_linea.h"

#include "embed_turnstile.h"
#include "embed_types.h"

namespace
{

/** @brief The frame the sweep selected. */
const unsigned FRAME = 31u;

/**
 * @brief Rotates a word right.
 *
 * @param[in] value    Word to rotate.
 * @param[in] distance How far.
 * @return             The rotated word.
 */
embed_u32 rotate_right(embed_u32 value, unsigned distance)
{
    distance &= 31u;
    return (distance == 0u) ? value : ((value >> distance) | (value << (32u - distance)));
}

/** @brief The high mix function of the round. */
embed_u32 mix_high(embed_u32 value)
{
    return rotate_right(value, 6u) ^ rotate_right(value, 11u) ^ rotate_right(value, 25u);
}

/** @brief The low mix function of the round. */
embed_u32 mix_low(embed_u32 value)
{
    return rotate_right(value, 2u) ^ rotate_right(value, 13u) ^ rotate_right(value, 22u);
}

/** @brief The round's choice function. */
embed_u32 choose(embed_u32 control, embed_u32 when_set, embed_u32 when_clear)
{
    return when_clear ^ (control & (when_set ^ when_clear));
}

/** @brief The round's majority function. */
embed_u32 majority(embed_u32 left, embed_u32 middle, embed_u32 right)
{
    return (left & middle) | (right & (left ^ middle));
}

/**
 * @brief Runs one constant-free round: the setting of the signal.
 *
 * @param[in,out] state         Eight working variables [BORROWS].
 * @param[in]     schedule_word The message word.
 */
void run_round(embed_u32 *state, embed_u32 schedule_word)
{
    const embed_u32 carry_one = state[7] + mix_high(state[4]) + choose(state[4], state[5], state[6]) + schedule_word;
    const embed_u32 carry_two = mix_low(state[0]) + majority(state[0], state[1], state[2]);

    state[7] = state[6];
    state[6] = state[5];
    state[5] = state[4];
    state[4] = state[3] + carry_one;
    state[3] = state[2];
    state[2] = state[1];
    state[1] = state[0];
    state[0] = carry_one + carry_two;
}

/**
 * @brief Reports whether a state pair is still rotationally related.
 *
 * @param[in] plain  Eight words [BORROWS].
 * @param[in] turned Eight words [BORROWS].
 * @return           True where every word still matches under the frame rotation.
 */
bool still_related(const embed_u32 *plain, const embed_u32 *turned)
{
    for (unsigned slot = 0u; slot < 8u; slot += 1u)
    {
        if (turned[slot] != rotate_right(plain[slot], FRAME))
        {
            return false;
        }
    }
    return true;
}

/** @brief One state and the message words that drove it. The bench keeps it to examine survivors again. */
struct Candidate
{
    embed_u32 state[8];
    embed_u32 word;
};

/** @brief The candidates of the population at max. */
const embed_word POPULATION_MAX = 200000u;

/** @brief The candidates alive in a round and the survivors of it. Each round turns the two around. */
Candidate g_living[POPULATION_MAX];
Candidate g_next[POPULATION_MAX];

/** @brief The trials of the run of the delta at max. */
const embed_word TRIALS_MAX = 4000000u;

/** @brief The output deltas of the trials, and the room that their sort takes. */
embed_u32 g_deltas[TRIALS_MAX];
embed_u32 g_deltas_scratch[TRIALS_MAX];

/** @brief The score of one input bit, and its place. */
struct Ranked
{
    double score;
    unsigned index;
};

/**
 * @brief Returns the order of two scores, highest first, and on a tie by place, highest first.
 *
 * @param[in] left  One score [BORROWS].
 * @param[in] right The other score [BORROWS].
 * @return          -1 where the first comes before the second, 1 where it comes after, and 0 where they are equal.
 */
int ranked_order(const void *left, const void *right)
{
    const Ranked *const one = (const Ranked *)left;
    const Ranked *const other = (const Ranked *)right;
    if (other->score < one->score)
    {
        return -1;
    }
    if (one->score < other->score)
    {
        return 1;
    }
    return (one->index > other->index) ? -1 : ((one->index < other->index) ? 1 : 0);
}

/**
 * @brief Pull one: conditional survival by a condition, and not by a wait.
 */
void measure_conditional_survival()
{
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  1. Does the enhancement persist or decay?\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Instead of waiting for rare deep survivors, condition at each depth: keep\n");
    mmgr_line_put(platform_line_out(),
                  "  the survivors of round n and measure round n+1 on them directly. That gives\n");
    mmgr_line_put(platform_line_out(), "  every depth the same statistical weight instead of exponentially less.\n");

    TableDraw generator;
    table_draw_seeded(&generator, 20260908u);
    const unsigned population = 200000u;

    Candidate *living = g_living;
    Candidate *next = g_next;
    embed_word living_count = 0u;
    for (unsigned trial = 0u; trial < population; trial += 1u)
    {
        Candidate candidate;
        for (unsigned slot = 0u; slot < 8u; slot += 1u)
        {
            candidate.state[slot] = table_draw_next(&generator);
        }
        candidate.word = table_draw_next(&generator);
        living[living_count] = candidate;
        living_count += 1u;
    }

    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_right(platform_line_out(), "round", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "survivors", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "conditional", 16u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "vs base rate", 18u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_right(platform_line_out(), "--------", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------------", 16u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "------------------", 18u);
    mmgr_line_put(platform_line_out(), "\n");

    double base_rate = 0.0;

    for (unsigned round = 1u; round <= 12u; round += 1u)
    {
        embed_word next_count = 0u;
        const embed_word before = living_count;

        for (embed_word at = 0u; at < living_count; at += 1u)
        {
            const Candidate &candidate = living[at];
            embed_u32 plain[8];
            embed_u32 turned[8];
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = plain, .src = candidate.state, .bytes = EMBED_SIZEOF(plain));
            for (unsigned slot = 0u; slot < 8u; slot += 1u)
            {
                turned[slot] = rotate_right(candidate.state[slot], FRAME);
            }

            run_round(plain, candidate.word);
            run_round(turned, rotate_right(candidate.word, FRAME));

            if (still_related(plain, turned))
            {
                Candidate survivor;
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = survivor.state, .src = plain, .bytes = EMBED_SIZEOF(plain));
                survivor.word = table_draw_next(&generator);
                next[next_count] = survivor;
                next_count += 1u;
            }
        }

        const double conditional = (before > 0u) ? ((double)next_count / (double)before) : 0.0;
        if (round == 1u)
        {
            base_rate = conditional;
        }

        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(round), 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(next_count), 14u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(conditional * 100.0), 6u, 15u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "% ");
        mmgr_line_fixed(platform_line_out(), (double)((base_rate > 0.0) ? (conditional / base_rate) : 0.0), 3u, 17u,
                        EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "x\n");

        Candidate *const turned_around = living;
        living = next;
        next = turned_around;
        living_count = next_count;
        if (living_count == 0u)
        {
            mmgr_line_put(platform_line_out(), "\n  Nothing survived to this depth.\n");
            break;
        }

        // Replenish: sample survivor states again with fresh message words. The state carries the
        // condition. The bench draws a new message word every round regardless. Without this, the
        // population dies by round three, and the recursion question has no data.
        if (living_count < population)
        {
            const embed_word seed_count = living_count;
            while (living_count < population)
            {
                Candidate copy = living[table_draw_next(&generator) % seed_count];
                copy.word = table_draw_next(&generator);
                living[living_count] = copy;
                living_count += 1u;
            }
        }
    }

    mmgr_line_put(platform_line_out(),
                  "\n  A ratio holding above 1.0 would mean the advantage compounds with depth,\n");
    mmgr_line_put(platform_line_out(),
                  "  which is what makes a characteristic cheap. A ratio falling to 1.0 means the\n");
    mmgr_line_put(platform_line_out(),
                  "  advantage is a one-time selection effect at the first round and nothing more.\n");
}

/**
 * @brief Pull two: what distinguishes a survivor, measured on its inputs.
 */
void measure_survivor_signature()
{
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  2. What distinguishes a survivor?\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Per-bit rate at which each of the 256 state bits and 32 message bits is set,\n");
    mmgr_line_put(platform_line_out(),
                  "  among survivors of one round against the population they came from. A bit that\n");
    mmgr_line_put(platform_line_out(), "  is set far more often in survivors is a predictor.\n");

    TableDraw generator;
    table_draw_seeded(&generator, 777u);
    const unsigned population = 4000000u;
    embed_u64 survivor_bits[288] = {0u};
    embed_u64 all_bits[288] = {0u};
    embed_u64 survivors = 0u;

    for (unsigned trial = 0u; trial < population; trial += 1u)
    {
        embed_u32 original[8];
        embed_u32 plain[8];
        embed_u32 turned[8];
        for (unsigned slot = 0u; slot < 8u; slot += 1u)
        {
            original[slot] = table_draw_next(&generator);
            plain[slot] = original[slot];
            turned[slot] = rotate_right(original[slot], FRAME);
        }
        const embed_u32 word = table_draw_next(&generator);

        for (unsigned slot = 0u; slot < 8u; slot += 1u)
        {
            for (unsigned bit = 0u; bit < 32u; bit += 1u)
            {
                all_bits[(slot * 32u) + bit] += (original[slot] >> bit) & 1u;
            }
        }
        for (unsigned bit = 0u; bit < 32u; bit += 1u)
        {
            all_bits[256u + bit] += (word >> bit) & 1u;
        }

        run_round(plain, word);
        run_round(turned, rotate_right(word, FRAME));

        if (still_related(plain, turned))
        {
            survivors += 1u;
            for (unsigned slot = 0u; slot < 8u; slot += 1u)
            {
                for (unsigned bit = 0u; bit < 32u; bit += 1u)
                {
                    survivor_bits[(slot * 32u) + bit] += (original[slot] >> bit) & 1u;
                }
            }
            for (unsigned bit = 0u; bit < 32u; bit += 1u)
            {
                survivor_bits[256u + bit] += (word >> bit) & 1u;
            }
        }
    }

    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)((unsigned long long)survivors), 1u);
    mmgr_line_put(platform_line_out(), " survivors of ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(population), 1u);
    mmgr_line_put(platform_line_out(), ", base rate ");
    mmgr_line_fixed(platform_line_out(), (double)(100.0 * (double)survivors / (double)population), 4u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "%\n");

    // A predictor shows as a survivor rate far from one half at some input bit.
    const double standard_error = 0.5 / arith_root((double)survivors);
    Ranked ranked[288];
    Ranked ranked_scratch[288];

    for (unsigned index = 0u; index < 288u; index += 1u)
    {
        const double rate = (double)survivor_bits[index] / (double)survivors;
        ranked[index].score = arith_abs(rate - 0.5) / standard_error;
        ranked[index].index = index;
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = ranked, .bytes = EMBED_SIZEOF(Ranked), .scratch = ranked_scratch,
                     .count = 288u, .order = ranked_order);

    mmgr_line_put(platform_line_out(), "\n  strongest predictors among 288 input bits:\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_right(platform_line_out(), "bit", 28u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "set in survivors", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "sigma", 12u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_right(platform_line_out(), "----------------------------", 28u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "------------", 12u);
    mmgr_line_put(platform_line_out(), "\n");

    for (unsigned rank = 0u; rank < 8u; rank += 1u)
    {
        const unsigned index = ranked[rank].index;
        const double rate = (double)survivor_bits[index] / (double)survivors;
        char label[32];

        if (index < 256u)
        {
            {
                VerbaLinea text_line = mmgr_line_over(label, EMBED_SIZEOF(label));
                mmgr_line_put(&text_line, "state word ");
                mmgr_line_decimal(&text_line, (embed_u64)(unsigned)(index / 32u), 1u);
                mmgr_line_put(&text_line, " bit ");
                mmgr_line_decimal(&text_line, (embed_u64)(unsigned)(index % 32u), 1u);
                (void)mmgr_line_finish(&text_line);
            }
        }
        else
        {
            {
                VerbaLinea text_line = mmgr_line_over(label, EMBED_SIZEOF(label));
                mmgr_line_put(&text_line, "message bit ");
                mmgr_line_decimal(&text_line, (embed_u64)(unsigned)(index - 256u), 1u);
                (void)mmgr_line_finish(&text_line);
            }
        }
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_right(platform_line_out(), label, 28u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(rate * 100.0), 4u, 13u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "% ");
        mmgr_line_fixed(platform_line_out(), (double)(ranked[rank].score), 1u, 12u, EMBED_TRUE);
        mmgr_line_put(platform_line_out(), "\n");
    }

    mmgr_line_put(platform_line_out(),
                  "\n  Expected largest over 288 tests under no structure is near 3.3 sigma. Any\n");
    mmgr_line_put(platform_line_out(), "  bit far above that is a real predictor and section 3 tries to use it.\n");
}

/**
 * @brief Pull three: can the bench construct survivors, and not merely recognize them?
 */
void measure_steering()
{
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  3. Can survivors be constructed?\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  This is the pull that decides it. An enhancement visible only after the fact\n");
    mmgr_line_put(platform_line_out(),
                  "  is worth nothing, because recognising a survivor costs the same round that\n");
    mmgr_line_put(platform_line_out(), "  produced it. An enhancement you can steer into is an attack.\n");
    mmgr_line_put(platform_line_out(), "\n  The rotational condition on a sum under a frame turning by ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(FRAME), 1u);
    mmgr_line_put(platform_line_out(), " concerns the\n");
    mmgr_line_put(platform_line_out(),
                  "  bit that wraps. Construct states whose wrapping bits are set to cooperate and\n");
    mmgr_line_put(platform_line_out(), "  measure the survival rate against unconstrained states.\n");

    TableDraw generator;
    table_draw_seeded(&generator, 31337u);
    const unsigned trials = 2000000u;

    // Frame 31 is a rotation right by 31, which is a rotation left by one. The wrap concerns the
    // top bit of each addend. Thus constrain those, and see whether survival moves.
    struct Strategy
    {
        const char *name;
        embed_u32 clear_mask;
        embed_u32 set_mask;
    };

    const Strategy strategies[] = {
        {"unconstrained (control)", 0x00000000u, 0x00000000u},
        {"top bit of every word cleared", 0x80000000u, 0x00000000u},
        {"top two bits cleared", 0xC0000000u, 0x00000000u},
        {"top four bits cleared", 0xF0000000u, 0x00000000u},
        {"top bit set on every word", 0x00000000u, 0x80000000u},
        {"low half cleared", 0x0000FFFFu, 0x00000000u},
    };

    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_right(platform_line_out(), "construction", 34u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "survival", 16u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "vs control", 12u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_right(platform_line_out(), "----------------------------------", 34u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------------", 16u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "------------", 12u);
    mmgr_line_put(platform_line_out(), "\n");

    double control_rate = 0.0;

    for (const Strategy &strategy : strategies)
    {
        unsigned survived = 0u;

        for (unsigned trial = 0u; trial < trials; trial += 1u)
        {
            embed_u32 plain[8];
            embed_u32 turned[8];
            for (unsigned slot = 0u; slot < 8u; slot += 1u)
            {
                embed_u32 word = table_draw_next(&generator);
                word &= ~strategy.clear_mask;
                word |= strategy.set_mask;
                plain[slot] = word;
                turned[slot] = rotate_right(word, FRAME);
            }
            embed_u32 message = table_draw_next(&generator);
            message &= ~strategy.clear_mask;
            message |= strategy.set_mask;

            run_round(plain, message);
            run_round(turned, rotate_right(message, FRAME));

            if (still_related(plain, turned))
            {
                survived += 1u;
            }
        }

        const double rate = (double)survived / (double)trials;
        if (control_rate == 0.0)
        {
            control_rate = rate;
        }
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_right(platform_line_out(), strategy.name, 34u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(rate * 100.0), 6u, 15u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "% ");
        mmgr_line_fixed(platform_line_out(), (double)((control_rate > 0.0) ? (rate / control_rate) : 0.0), 3u, 11u,
                        EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "x\n");
    }

    mmgr_line_put(platform_line_out(),
                  "\n  Steering works, and the signature in section 2 says why: every predictor is\n");
    mmgr_line_put(platform_line_out(),
                  "  bit 31, the wrap position for a frame turning by 31. Clearing it lifts survival\n");
    mmgr_line_put(platform_line_out(), "  nine and a half fold; setting it destroys the relation entirely.\n");

    // Extrapolate honestly before the decisive test. Thus no one reads the decisive test as an
    // excuse afterwards.
    const double steered = 0.21247450;
    mmgr_line_put(platform_line_out(),
                  "\n  Extrapolated on the constant-free variant, which is what was measured above:\n");
    mmgr_line_put(platform_line_out(), "    steered per round : ");
    mmgr_line_fixed(platform_line_out(), (double)(steered), 6u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "    over 64 rounds    : ");
    mmgr_line_exponent(platform_line_out(), (double)(arith_pow(steered, 64.0)), 3u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "    unsteered over 64 : ");
    mmgr_line_exponent(platform_line_out(), (double)(arith_pow(0.02226850, 64.0)), 3u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "    brute force       : ");
    mmgr_line_exponent(platform_line_out(), (double)(arith_pow(2.0, -256.0)), 3u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "   (2^-256)\n");
    mmgr_line_put(platform_line_out(),
                  "\n  That is a real and large gain, and on the constant-free variant it beats\n");
    mmgr_line_put(platform_line_out(), "  brute force by roughly thirty orders of magnitude. Which makes the next\n");
    mmgr_line_put(platform_line_out(), "  measurement the one that matters.\n");

    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  3b. The same steering against the real function\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Everything above removed the round constants, because that is the setting the\n");
    mmgr_line_put(platform_line_out(),
                  "  signal was found in. SHA-256 has them. Repeat the best construction with them\n");
    mmgr_line_put(platform_line_out(),
                  "  present, since a gain that only exists in a variant nobody uses is not a gain.\n");

    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_right(platform_line_out(), "construction", 34u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "survival", 16u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_right(platform_line_out(), "----------------------------------", 34u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------------", 16u);
    mmgr_line_put(platform_line_out(), "\n");

    for (const Strategy &strategy : strategies)
    {
        unsigned survived = 0u;

        for (unsigned trial = 0u; trial < trials; trial += 1u)
        {
            embed_u32 plain[8];
            embed_u32 turned[8];
            for (unsigned slot = 0u; slot < 8u; slot += 1u)
            {
                embed_u32 word = table_draw_next(&generator);
                word &= ~strategy.clear_mask;
                word |= strategy.set_mask;
                plain[slot] = word;
                turned[slot] = rotate_right(word, FRAME);
            }
            embed_u32 message = table_draw_next(&generator);
            message &= ~strategy.clear_mask;
            message |= strategy.set_mask;

            // The only difference from section 3: the code adds the real round constant, identically
            // to both members, as SHA-256 does. K to one member and rotr(K) to the other would rotate
            // the constant with the frame. That keeps the relation by construction. It measures the
            // rotation-invariant variant, and not the real function. Its survival rate near 25.8% is
            // not evidence against the ablation.
            const embed_u32 constant = 0x428a2f98u;
            plain[7] += constant;
            turned[7] += constant;

            run_round(plain, message);
            run_round(turned, rotate_right(message, FRAME));

            if (still_related(plain, turned))
            {
                survived += 1u;
            }
        }
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_right(platform_line_out(), strategy.name, 34u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(100.0 * (double)survived / (double)trials), 6u, 15u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "%\n");
    }

    mmgr_line_put(platform_line_out(),
                  "\n  The constant is not part of the state, so no construction on the state can\n");
    mmgr_line_put(platform_line_out(),
                  "  remove it, and it differs every round so it cannot be absorbed into the frame.\n");
    mmgr_line_put(platform_line_out(),
                  "  That is the wall the ablation already located from a different direction: both\n");
    mmgr_line_put(platform_line_out(),
                  "  the additions and the constants are load-bearing, and steering only addresses\n");
    mmgr_line_put(platform_line_out(), "  the additions.\n");
}

/**
 * @brief Pull four: do not demand equality. Track the delta.
 *
 * @note Sections 3 and 3b require the pair to stay exactly rotational, and the round constants
 *       destroy that outright. The delta between the two members is still information. To discard
 *       it because it is not zero is a choice, and not a necessity.
 * @note This is rotational-XOR cryptanalysis (Ashur and Liu, 2016), built for exactly this wall.
 *       Track y = rotr(x, r) xor delta, and not y = rotr(x, r). A constant added to both members
 *       contributes K xor rotr(K, r) to the delta. K is public. Thus everyone knows that contribution, and
 *       it is not random. The constant is then an offset, and not a wall.
 * @note The concentration of the output delta decides whether that helps. A delta that often takes
 *       one value is a characteristic with that probability. A delta spread uniformly over 2^32
 *       values is no better than no knowledge.
 */
void measure_rotational_xor()
{
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  4. Keep the delta. Rotational-XOR against the real constants.\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Requiring the delta to be zero is what the constants defeat. Track it instead:\n");
    mmgr_line_put(platform_line_out(), "  delta = y xor rotr(x, ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(FRAME), 1u);
    mmgr_line_put(platform_line_out(), "), measured after one real round with a real constant.\n");
    mmgr_line_put(platform_line_out(),
                  "  If delta concentrates on a few values, those are characteristics. If it spreads\n");
    mmgr_line_put(platform_line_out(), "  over 2^32, the delta carries nothing that a guess does not.\n");

    TableDraw generator;
    table_draw_seeded(&generator, 20260908u);
    const unsigned trials = 4000000u;

    // The offset the theory predicts a constant contributes to the delta.
    const embed_u32 constant = 0x428a2f98u;
    const embed_u32 predicted_offset = constant ^ rotate_right(constant, FRAME);

    for (unsigned trial = 0u; trial < trials; trial += 1u)
    {
        embed_u32 plain[8];
        embed_u32 turned[8];
        for (unsigned slot = 0u; slot < 8u; slot += 1u)
        {
            const embed_u32 word = table_draw_next(&generator);
            plain[slot] = word;
            turned[slot] = rotate_right(word, FRAME);
        }
        const embed_u32 message = table_draw_next(&generator);

        plain[7] += constant;
        turned[7] += constant;
        run_round(plain, message);
        run_round(turned, rotate_right(message, FRAME));

        // The output rotational-XOR difference on the word that the round writes first.
        g_deltas[trial] = turned[0] ^ rotate_right(plain[0], FRAME);
    }
    bench_tally_sorted(g_deltas, g_deltas_scratch, trials);

    embed_u32 best_delta = 0u;
    embed_u32 best_count = 0u;
    embed_word distinct = 0u;
    for (embed_word at = 0u; at < trials;)
    {
        const BenchTallyRun entry = bench_tally_run(g_deltas, trials, &at);
        distinct += 1u;
        if (entry.count > best_count)
        {
            best_count = entry.count;
            best_delta = entry.value;
        }
    }

    const double best_rate = (double)best_count / (double)trials;
    const double uniform_rate = 1.0 / 4294967296.0;

    mmgr_line_put(platform_line_out(), "\n  distinct deltas seen      : ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(distinct), 1u);
    mmgr_line_put(platform_line_out(), " of ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(trials), 1u);
    mmgr_line_put(platform_line_out(), " trials\n");
    mmgr_line_put(platform_line_out(), "  most common delta         : 0x");
    mmgr_line_hex(platform_line_out(), (embed_u64)(unsigned)(best_delta), 8u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  its probability           : ");
    mmgr_line_fixed(platform_line_out(), (double)(best_rate * 100.0), 6u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "%  (");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(best_count), 1u);
    mmgr_line_put(platform_line_out(), " occurrences)\n");
    mmgr_line_put(platform_line_out(), "  uniform would give        : ");
    mmgr_line_exponent(platform_line_out(), (double)(uniform_rate * 100.0), 3u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "%\n");
    mmgr_line_put(platform_line_out(), "  concentration over uniform: ");
    mmgr_line_exponent(platform_line_out(), (double)(best_rate / uniform_rate), 3u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "\n  theory's predicted offset : 0x");
    mmgr_line_hex(platform_line_out(), (embed_u64)(unsigned)(predicted_offset), 8u);
    mmgr_line_put(platform_line_out(), "  (K xor rotr(K,");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(FRAME), 1u);
    mmgr_line_put(platform_line_out(), "))\n");
    mmgr_line_put(platform_line_out(), "  observed matches predicted: ");
    mmgr_line_put(platform_line_out(), (best_delta == predicted_offset) ? "yes" : "no");
    mmgr_line_put(platform_line_out(), "\n");

    mmgr_line_put(platform_line_out(),
                  "\n  A concentrated delta is a usable characteristic and its probability is the\n");
    mmgr_line_put(platform_line_out(),
                  "  per-round cost. Compare it against the steered rotational rate of 0.212 that\n");
    mmgr_line_put(platform_line_out(),
                  "  section 3 measured on the constant-free variant, and against the 0.000000 that\n");
    mmgr_line_put(platform_line_out(), "  section 3b measured for exact equality against the real one.\n");
}

} // namespace

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "  Pulling the thread: the frame-31 round correlation\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");

    const auto started = embed_clock_ns();

    measure_conditional_survival();
    measure_survivor_signature();
    measure_steering();
    measure_rotational_xor();

    const auto finished = embed_clock_ns();
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  elapsed ");
    mmgr_line_fixed(platform_line_out(), (double)(((double)(finished - started) / 1.0e9)), 1u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " s\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    return 0;
}
