// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file bench_reach.cpp
 * @brief Exact reachability over the SHA-256 round graph. It tells absence from effect.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * @note This is failure mode one in theory/workbooks/orior/failure-modes.md. It is a measurement of
 *       an effect along a path that does not exist. The nothing that results then reads as a result.
 *       Three cases show it. The nonce enters at W[3] in round three. Thus a rotation of the nonce,
 *       and not of the chaining value, gives a decay that does not occur.
 * @note Second, W[17] does not depend on W[3]. A measurement through it gives 100.000% agreement,
 *       which is zero equal to zero. Third, before round three the nonce does not arrive. A premise
 *       test on rounds one to three then reads "no" for that reason alone.
 * @note The subtraction is a precondition, and not a correction. Before you measure how much of
 *       input X reaches output Y, establish that any path from X to Y exists at all. Where none
 *       does, the measurement is of absence, and no sample size fixes it.
 * @note The bench computes this, and does not sample it. The circuit is a fixed graph. Thus
 *       reachability is decidable, and "no path exists" is a constraint of a different type from
 *       "no effect observed". Every state bit carries the set of input bits that can reach it, propagated
 *       through the real operations:
 *
 *         Rotate right by n:  output bit i takes input bit (i + n) mod 32.
 *         Shift right by n:   output bit i takes input bit i + n, and nothing where that is off.
 *         Xor, and, or, not:  output bit i takes bit i of each operand.
 *         Addition:           output bit i takes bits 0 through i of both operands, by the carry.
 *
 * @note Addition is the only operation that widens, and it widens upward only. For that reason, the
 *       analysis is an over-approximation. A path in this graph may still carry no influence, but
 *       the absence of a path is exact. For a precondition, an over-approximation errs on the right
 *       side, because it never says absent when something is present.
 * @note The sampled check is the control, and runs in the opposite direction. Where the analysis
 *       says no path, a flip of the input must never change the output, over many random messages.
 *       Where it says a path exists, some fraction must actually change. An analysis that claims
 *       reachability everywhere would pass the first test trivially. Thus the bench needs both halves.
 */

#include "../../includes/platform/platform.h"
#include "../../src/cu/transpiler/lstar/protocol/table/table_draw.h"
#include "sha256_core.h"
#include "verba_scribo/verba_linea.h"

#include "embed_types.h"

namespace
{

/** @brief Message block bits, 16 words of 32. */
const unsigned MESSAGE_BITS = 512u;

/** @brief Chaining value bits, 8 words of 32. */
const unsigned CHAINING_BITS = 256u;

/** @brief Every input bit of one compression call. */
const unsigned INPUT_BITS = MESSAGE_BITS + CHAINING_BITS;

/** @brief Rounds in the compression function. */
const unsigned ROUNDS = 64u;

/** @brief The word that holds the nonce in the second block of a Bitcoin header. */
const unsigned NONCE_WORD = 3u;

/** @brief The 64-bit words of a cone: one bit for each input bit. */
const unsigned CONE_WORDS = (INPUT_BITS + 63u) / 64u;

/** @brief Which input bits can reach one bit of the circuit, one bit each, empty at its start. */
struct Cone
{
    embed_u64 word[CONE_WORDS] = {};

    /** @brief Puts input bit `at` in the cone. */
    void set(unsigned at)
    {
        word[at / 64u] |= 1ULL << (at % 64u);
    }

    /** @brief Returns whether input bit `at` is in the cone. */
    bool test(unsigned at) const
    {
        return ((word[at / 64u] >> (at % 64u)) & 1ULL) != 0u;
    }

    /** @brief Returns the count of input bits in the cone. */
    embed_word count() const
    {
        embed_word total = 0u;
        for (unsigned at = 0u; at < CONE_WORDS; at += 1u)
        {
            total += (embed_word)__builtin_popcountll(word[at]);
        }
        return total;
    }

    /** @brief Puts each input bit of `other` in the cone. */
    Cone &operator|=(const Cone &other)
    {
        for (unsigned at = 0u; at < CONE_WORDS; at += 1u)
        {
            word[at] |= other.word[at];
        }
        return *this;
    }
};

/** @brief Returns the input bits of either cone. */
Cone operator|(Cone left, const Cone &right)
{
    left |= right;
    return left;
}

/** @brief A 32-bit word, one dependency set per bit, least significant bit first. */
struct WordCone
{
    Cone bit[32];
};

/**
 * @brief Rotates a word's dependency sets right, which permutes which bit holds which set.
 *
 * @param[in] source   Dependency sets to rotate [BORROWS].
 * @param[in] distance How far right.
 * @return             The rotated sets.
 */
WordCone rotate_right(const WordCone &source, unsigned distance)
{
    WordCone result;
    for (unsigned position = 0u; position < 32u; position += 1u)
    {
        result.bit[position] = source.bit[(position + distance) & 31u];
    }
    return result;
}

/**
 * @brief Shifts the dependency sets of a word right. The sets that fall off the top drop out.
 *
 * @param[in] source   Dependency sets to shift [BORROWS].
 * @param[in] distance How far right.
 * @return             The shifted sets. The vacated high bits depend on nothing.
 */
WordCone shift_right(const WordCone &source, unsigned distance)
{
    WordCone result;
    for (unsigned position = 0u; position < 32u; position += 1u)
    {
        if ((position + distance) < 32u)
        {
            result.bit[position] = source.bit[position + distance];
        }
    }
    return result;
}

/**
 * @brief Combines two words bitwise. Each bit gets the union of its dependency set and its opposite.
 *
 * @param[in] left  One operand [BORROWS].
 * @param[in] right The other [BORROWS].
 * @return          The union, bit by bit.
 * @note This covers xor, and, or and every other bitwise operation at once. At this granularity,
 *       they differ in what they compute, and not in what they read.
 */
WordCone combine_bitwise(const WordCone &left, const WordCone &right)
{
    WordCone result;
    for (unsigned position = 0u; position < 32u; position += 1u)
    {
        result.bit[position] = left.bit[position] | right.bit[position];
    }
    return result;
}

/**
 * @brief Adds two words. Each bit gets the union of its set and every lower bit of both operands.
 *
 * @param[in] left  One operand [BORROWS].
 * @param[in] right The other [BORROWS].
 * @return          The dependency sets of the sum.
 * @note Only the carry makes addition differ from xor here. Bit i of a sum reads bits 0 through i
 *       of both inputs. Addition is the only operation in SHA-256 that moves dependency upward
 *       through bit positions. It is therefore the only reason that the analysis is an
 *       over-approximation, and not exact.
 */
WordCone combine_addition(const WordCone &left, const WordCone &right)
{
    WordCone result;
    Cone running;
    for (unsigned position = 0u; position < 32u; position += 1u)
    {
        running |= left.bit[position];
        running |= right.bit[position];
        result.bit[position] = running;
    }
    return result;
}

/** @brief The low mix function of the round, as dependency sets. */
WordCone mix_low(const WordCone &value)
{
    return combine_bitwise(combine_bitwise(rotate_right(value, 2u), rotate_right(value, 13u)),
                           rotate_right(value, 22u));
}

/** @brief The high mix function of the round, as dependency sets. */
WordCone mix_high(const WordCone &value)
{
    return combine_bitwise(combine_bitwise(rotate_right(value, 6u), rotate_right(value, 11u)),
                           rotate_right(value, 25u));
}

/** @brief The schedule's low expansion function, as dependency sets. */
WordCone expand_low(const WordCone &value)
{
    return combine_bitwise(combine_bitwise(rotate_right(value, 7u), rotate_right(value, 18u)), shift_right(value, 3u));
}

/** @brief The schedule's high expansion function, as dependency sets. */
WordCone expand_high(const WordCone &value)
{
    return combine_bitwise(combine_bitwise(rotate_right(value, 17u), rotate_right(value, 19u)),
                           shift_right(value, 10u));
}

/**
 * @brief Builds the dependency sets of all 64 schedule words.
 *
 * @param[out] schedule Sixty-four words of dependency sets [BORROWS].
 * @note Words 0 through 15 depend on themselves alone, which seeds everything after them.
 */
void build_schedule(WordCone *schedule)
{
    for (unsigned word = 0u; word < ROUNDS; word += 1u)
    {
        schedule[word] = WordCone();
    }

    for (unsigned word = 0u; word < 16u; word += 1u)
    {
        for (unsigned position = 0u; position < 32u; position += 1u)
        {
            schedule[word].bit[position].set((word * 32u) + position);
        }
    }

    for (unsigned word = 16u; word < ROUNDS; word += 1u)
    {
        const WordCone high = expand_high(schedule[word - 2u]);
        const WordCone low = expand_low(schedule[word - 15u]);
        schedule[word] =
            combine_addition(combine_addition(high, schedule[word - 7u]), combine_addition(low, schedule[word - 16u]));
    }
}

/**
 * @brief Runs the dependency analysis through the rounds, and records the state after each.
 *
 * @param[in]  schedule Schedule dependency sets [BORROWS].
 * @param[out] history  State dependency sets after every round, 65 entries with entry 0 the input.
 */
void run_rounds(const WordCone *schedule, WordCone (*history)[8])
{
    WordCone state[8];
    for (unsigned word = 0u; word < 8u; word += 1u)
    {
        for (unsigned position = 0u; position < 32u; position += 1u)
        {
            state[word].bit[position].set(MESSAGE_BITS + (word * 32u) + position);
        }
    }

    for (unsigned word = 0u; word < 8u; word += 1u)
    {
        history[0][word] = state[word];
    }

    for (unsigned round = 0u; round < ROUNDS; round += 1u)
    {
        // The round constant depends on no input. Thus it contributes nothing to a dependency set,
        // and is absent here deliberately, and not by oversight.
        const WordCone choice = combine_bitwise(state[4], combine_bitwise(state[5], state[6]));
        const WordCone carry_one =
            combine_addition(combine_addition(state[7], mix_high(state[4])), combine_addition(choice, schedule[round]));
        const WordCone majority = combine_bitwise(state[0], combine_bitwise(state[1], state[2]));
        const WordCone carry_two = combine_addition(mix_low(state[0]), majority);

        WordCone next[8];
        next[7] = state[6];
        next[6] = state[5];
        next[5] = state[4];
        next[4] = combine_addition(state[3], carry_one);
        next[3] = state[2];
        next[2] = state[1];
        next[1] = state[0];
        next[0] = combine_addition(carry_one, carry_two);

        for (unsigned word = 0u; word < 8u; word += 1u)
        {
            state[word] = next[word];
            history[round + 1u][word] = next[word];
        }
    }
}

/**
 * @brief Counts how many bits of a word a given input word can reach.
 *
 * @param[in] cone       The dependency sets of the word [BORROWS].
 * @param[in] input_word Which of the sixteen message words to ask about.
 * @return               How many of the 32 bits have a path from any bit of that word.
 */
unsigned bits_reached_from(const WordCone &cone, unsigned input_word)
{
    unsigned reached = 0u;
    for (unsigned position = 0u; position < 32u; position += 1u)
    {
        for (unsigned source = 0u; source < 32u; source += 1u)
        {
            if (cone.bit[position].test((input_word * 32u) + source))
            {
                reached += 1u;
                break;
            }
        }
    }
    return reached;
}

/**
 * @brief Rotates a word right, on real values instead of dependency sets.
 *
 * @param[in] value    The word.
 * @param[in] distance How far.
 * @return             The rotated word.
 */
embed_u32 rotate_word(embed_u32 value, unsigned distance)
{
    distance &= 31u;
    return (distance == 0u) ? value : ((value >> distance) | (value << (32u - distance)));
}

/**
 * @brief Runs the real compression to a chosen round and returns the state.
 *
 * @param[in]  message Sixteen message words [BORROWS].
 * @param[in]  input   Eight chaining words [BORROWS].
 * @param[in]  rounds  How many rounds to run.
 * @param[out] output  Eight state words after those rounds [BORROWS].
 */
void compress_to(const embed_u32 *message, const embed_u32 *input, unsigned rounds, embed_u32 *output)
{
    static const embed_u32 ROUND_CONSTANT[64] = {
        0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
        0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
        0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
        0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
        0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
        0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
        0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
        0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u};

    embed_u32 schedule[64];
    for (unsigned word = 0u; word < 16u; word += 1u)
    {
        schedule[word] = message[word];
    }
    for (unsigned word = 16u; word < 64u; word += 1u)
    {
        const embed_u32 high =
            rotate_word(schedule[word - 2u], 17u) ^ rotate_word(schedule[word - 2u], 19u) ^ (schedule[word - 2u] >> 10);
        const embed_u32 low = rotate_word(schedule[word - 15u], 7u) ^ rotate_word(schedule[word - 15u], 18u) ^
                              (schedule[word - 15u] >> 3);
        schedule[word] = high + schedule[word - 7u] + low + schedule[word - 16u];
    }

    embed_u32 state[8];
    for (unsigned word = 0u; word < 8u; word += 1u)
    {
        state[word] = input[word];
    }

    for (unsigned round = 0u; round < rounds; round += 1u)
    {
        const embed_u32 high = rotate_word(state[4], 6u) ^ rotate_word(state[4], 11u) ^ rotate_word(state[4], 25u);
        const embed_u32 choice = state[6] ^ (state[4] & (state[5] ^ state[6]));
        const embed_u32 carry_one = state[7] + high + choice + ROUND_CONSTANT[round] + schedule[round];
        const embed_u32 low = rotate_word(state[0], 2u) ^ rotate_word(state[0], 13u) ^ rotate_word(state[0], 22u);
        const embed_u32 majority = (state[0] & state[1]) | (state[2] & (state[0] ^ state[1]));
        const embed_u32 carry_two = low + majority;

        state[7] = state[6];
        state[6] = state[5];
        state[5] = state[4];
        state[4] = state[3] + carry_one;
        state[3] = state[2];
        state[2] = state[1];
        state[1] = state[0];
        state[0] = carry_one + carry_two;
    }

    for (unsigned word = 0u; word < 8u; word += 1u)
    {
        output[word] = state[word];
    }
}

} // namespace

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "  Exact reachability over the SHA-256 round graph\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Failure mode one: measuring an effect along a path that does not exist and\n");
    mmgr_line_put(platform_line_out(),
                  "  reading the resulting nothing as a result. It has produced three defects here.\n");
    mmgr_line_put(platform_line_out(), "  H6 rotated the nonce instead of the chaining value. H23 measured through\n");
    mmgr_line_put(platform_line_out(), "  W[17], which does not depend on W[3], and reported 100.000% agreement.\n");
    mmgr_line_put(platform_line_out(), "  bench_closeness graded rounds one to three before the nonce had arrived.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  This is computed, not sampled. Every state bit carries the set of input bits\n");
    mmgr_line_put(platform_line_out(),
                  "  that can reach it. Addition is the only operation that widens a set, upward\n");
    mmgr_line_put(platform_line_out(),
                  "  through the carry, a path here may carry no influence but the absence of a\n");
    mmgr_line_put(platform_line_out(), "  path is exact. That is the right side to err on for a precondition.\n");

    // the schedule and the state after each round, static for their size
    static WordCone schedule[ROUNDS];
    static WordCone history[ROUNDS + 1u][8];
    build_schedule(schedule);
    run_rounds(schedule, history);

    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  Where the nonce reaches, round by round\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "\n  The nonce occupies W[");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(NONCE_WORD), 1u);
    mmgr_line_put(platform_line_out(), "] of the header's second block. A round writes only\n");
    mmgr_line_put(platform_line_out(), "  state[0] and state[4]; the other six are shifted copies. Both are shown.\n");
    mmgr_line_put(platform_line_out(), "\n  The column counts rounds completed, not a round index. W[");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(NONCE_WORD), 1u);
    mmgr_line_put(platform_line_out(), "] is consumed by\n");
    mmgr_line_put(platform_line_out(), "  the fourth round, which is index ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(NONCE_WORD), 1u);
    mmgr_line_put(platform_line_out(), " counting from zero, so the first row that\n");
    mmgr_line_put(platform_line_out(),
                  "  can carry it is the one reading 4. The two conventions name the same round and\n");
    mmgr_line_put(platform_line_out(), "  confusing them is how this was got wrong before.\n");
    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_right(platform_line_out(), "rounds done", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "bits of state[0]", 18u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "bits of state[4]", 18u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "verdict", 14u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_right(platform_line_out(), "--------------", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "------------------", 18u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "------------------", 18u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------", 14u);
    mmgr_line_put(platform_line_out(), "\n");

    unsigned first_arrival = ROUNDS + 1u;
    for (unsigned round = 1u; round <= 12u; round += 1u)
    {
        const unsigned in_zero = bits_reached_from(history[round][0], NONCE_WORD);
        const unsigned in_four = bits_reached_from(history[round][4], NONCE_WORD);
        const char *verdict = ((in_zero == 0u) && (in_four == 0u))     ? "not arrived"
                              : ((in_zero == 32u) && (in_four == 32u)) ? "saturated"
                                                                       : "arriving";
        if ((first_arrival > ROUNDS) && ((in_zero != 0u) || (in_four != 0u)))
        {
            first_arrival = round;
        }
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(round), 14u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(in_zero), 18u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(in_four), 18u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), verdict, 14u);
        mmgr_line_put(platform_line_out(), "\n");
    }

    mmgr_line_put(platform_line_out(), "\n  The nonce reaches no state bit until ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(first_arrival), 1u);
    mmgr_line_put(platform_line_out(), " rounds have run, and saturates both\n");
    mmgr_line_put(platform_line_out(),
                  "  written words immediately on arriving. Any measurement of its effect at fewer\n");
    mmgr_line_put(platform_line_out(),
                  "  rounds than that is a measurement of absence, and no sample size fixes it.\n");
    mmgr_line_put(platform_line_out(),
                  "  This is the precondition H6, H23 and bench_closeness each needed and none had.\n");

    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  Which schedule words carry the nonce\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "\n  H23 measured through W[17]. The expansion is\n");
    mmgr_line_put(platform_line_out(),
                  "  W[t] = sigma1(W[t-2]) + W[t-7] + sigma0(W[t-15]) + W[t-16], so W[17] reads\n");
    mmgr_line_put(platform_line_out(), "  W[15], W[10], W[2] and W[1], and W[3] is in none of them.\n");
    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_right(platform_line_out(), "schedule", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "bits reachable from W[3]", 28u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_right(platform_line_out(), "--------", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------------------------", 28u);
    mmgr_line_put(platform_line_out(), "\n");
    for (unsigned word = 16u; word < 26u; word += 1u)
    {
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(word), 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(),
                                  (embed_u64)(unsigned)(bits_reached_from(schedule[word], NONCE_WORD)), 28u);
        mmgr_line_put(platform_line_out(), "\n");
    }

    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  Full diffusion: when does every output bit read every input bit\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_right(platform_line_out(), "round", 6u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "state[0] input bits", 22u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "all eight words", 22u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_right(platform_line_out(), "------", 6u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------------------", 22u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------------------", 22u);
    mmgr_line_put(platform_line_out(), "\n");

    unsigned saturated_at = 0u;
    for (unsigned round = 1u; round <= ROUNDS; round += 1u)
    {
        unsigned widest = 0u;
        embed_word total = 0u;
        for (unsigned position = 0u; position < 32u; position += 1u)
        {
            const embed_word here = history[round][0].bit[position].count();
            widest = (here > widest) ? (unsigned)here : widest;
        }
        for (unsigned word = 0u; word < 8u; word += 1u)
        {
            for (unsigned position = 0u; position < 32u; position += 1u)
            {
                total += history[round][word].bit[position].count();
            }
        }
        const int complete = (total == (embed_word)8u * 32u * INPUT_BITS) ? 1 : 0;
        if ((saturated_at == 0u) && (complete != 0))
        {
            saturated_at = round;
        }
        if ((round <= 12u) || (complete != 0 && saturated_at == round))
        {
            mmgr_line_put(platform_line_out(), "  ");
            mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(round), 6u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(widest), 22u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(),
                            (double)(100.0 * (double)total / (double)((embed_word)8u * 32u * INPUT_BITS)), 4u, 22u,
                            EMBED_FALSE);
            mmgr_line_put(platform_line_out(), "%\n");
        }
    }
    mmgr_line_put(platform_line_out(), "\n  Every one of the 256 state bits reads all ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(INPUT_BITS), 1u);
    mmgr_line_put(platform_line_out(), " input bits from round ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(saturated_at), 1u);
    mmgr_line_put(platform_line_out(), " on.\n");

    // -------------------------------------------------------------------------------------
    // The backward cone.
    //
    // In bench_depth, the forward direction saturates at six rounds for both the 5-to-8 and 9-to-16
    // weight strata. The inverted direction still separates them, nine against eight. If that
    // asymmetry is topology, it is decidable here, and needs no sample.
    //
    // The forward cone grows thirty-two bits a round after the first two, and saturates at
    // twenty-one. Once a cone covers the word under read, extra input weight cannot buy anything.
    // That is exactly a floor that does not move with weight.
    //
    // The backward round is a different function from the forward one. Thus its cone is a different
    // graph. The same analysis on the inverse says whether the slower backward diffusion, measured
    // statistically, is a slower cone, measured exactly.
    // -------------------------------------------------------------------------------------
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  The cone in both directions, computed instead of sampled\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  A round writes state[0] and state[4] going forward and state[3] and state[7]\n");
    mmgr_line_put(platform_line_out(),
                  "  coming back, so the two directions are different functions and entitled to\n");
    mmgr_line_put(platform_line_out(), "  different cones. This is reachability, so it is exact.\n");
    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_right(platform_line_out(), "rounds", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "forward cone", 20u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "backward cone", 20u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "ratio", 14u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_right(platform_line_out(), "--------", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------------", 20u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------------", 20u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------", 14u);
    mmgr_line_put(platform_line_out(), "\n");

    {
        WordCone backward[8];
        for (unsigned word = 0u; word < 8u; word += 1u)
        {
            for (unsigned position = 0u; position < 32u; position += 1u)
            {
                backward[word].bit[position].set(MESSAGE_BITS + (word * 32u) + position);
            }
        }

        for (unsigned round = 1u; round <= 24u; round += 1u)
        {
            // The inverse round, as dependency sets. Six words shift the other way. The two that it
            // writes are state[3] and state[7]. The inverse of the two additions recovers them.
            const WordCone before_a = backward[1];
            const WordCone before_b = backward[2];
            const WordCone before_c = backward[3];
            const WordCone before_e = backward[5];
            const WordCone before_f = backward[6];
            const WordCone before_g = backward[7];

            const WordCone carry_two =
                combine_addition(mix_low(before_a), combine_bitwise(before_a, combine_bitwise(before_b, before_c)));
            const WordCone carry_one = combine_addition(backward[0], carry_two);
            const WordCone before_d = combine_addition(backward[4], carry_one);
            // The schedule word that the inverse consumes. It must stay in. Without it, the backward
            // cone cannot exceed its seed of 256 chaining bits. It reads exactly 256 at every depth.
            // That would look like a dramatic structural fact, when it is only an absent input.
            const unsigned undoing = (24u - round) & 63u;
            const WordCone before_h = combine_addition(
                carry_one, combine_addition(combine_addition(mix_high(before_e), schedule[undoing]),
                                            combine_bitwise(before_e, combine_bitwise(before_f, before_g))));

            backward[0] = before_a;
            backward[1] = before_b;
            backward[2] = before_c;
            backward[3] = before_d;
            backward[4] = before_e;
            backward[5] = before_f;
            backward[6] = before_g;
            backward[7] = before_h;

            embed_word forward_widest = 0u;
            embed_word backward_widest = 0u;
            for (unsigned position = 0u; position < 32u; position += 1u)
            {
                const embed_word ahead = history[round][0].bit[position].count();
                forward_widest = (ahead > forward_widest) ? ahead : forward_widest;
                for (unsigned word = 0u; word < 8u; word += 1u)
                {
                    const embed_word behind = backward[word].bit[position].count();
                    backward_widest = (behind > backward_widest) ? behind : backward_widest;
                }
            }

            if ((round <= 12u) || ((round % 4u) == 0u))
            {
                mmgr_line_put(platform_line_out(), "  ");
                mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(round), 8u);
                mmgr_line_put(platform_line_out(), " ");
                mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(forward_widest), 20u);
                mmgr_line_put(platform_line_out(), " ");
                mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(backward_widest), 20u);
                mmgr_line_put(platform_line_out(), " ");
                mmgr_line_fixed(
                    platform_line_out(),
                    (double)((backward_widest > 0u) ? ((double)forward_widest / (double)backward_widest) : 0.0), 3u,
                    14u, EMBED_FALSE);
                mmgr_line_put(platform_line_out(), "\n");
            }
        }
    }

    mmgr_line_put(platform_line_out(), "\n  A backward cone that grows more slowly is the statistical asymmetry in\n");
    mmgr_line_put(platform_line_out(),
                  "  bench_depth stated as a graph property, and it would say the saturation floor\n");
    mmgr_line_put(platform_line_out(), "  is topology instead of anything about the differences fed through it. A\n");
    mmgr_line_put(platform_line_out(),
                  "  backward cone that grows at the same rate leaves that asymmetry unexplained\n");
    mmgr_line_put(platform_line_out(), "  and means the cause is elsewhere.\n");

    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  The write mask: how much of the output a round did not write\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Failure mode four. A SHA-256 round computes state[0] and state[4]; the other\n");
    mmgr_line_put(platform_line_out(),
                  "  six words are the previous state shifted along. A measurement that reads all\n");
    mmgr_line_put(platform_line_out(),
                  "  eight words after one round is reading six words that were carried through\n");
    mmgr_line_put(platform_line_out(),
                  "  unchanged, and they agree with themselves for free. H30 did exactly that and\n");
    mmgr_line_put(platform_line_out(), "  reported P = 1.00000000.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Established by running the real rounds and asking which output words are\n");
    mmgr_line_put(platform_line_out(), "  bit-identical to an input word on every one of many random inputs.\n");
    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_right(platform_line_out(), "rounds done", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "words written", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "words carried", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "fraction of a read that is free", 28u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_right(platform_line_out(), "--------------", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------------------------", 28u);
    mmgr_line_put(platform_line_out(), "\n");

    {
        TableDraw mask_generator;
        table_draw_seeded(&mask_generator, 20260908u);
        const unsigned mask_trials = 2000u;

        for (unsigned depth = 1u; depth <= 6u; depth += 1u)
        {
            // At the start, every output word is a candidate copy of every input word. Each trial
            // removes the pairs that fail. A word that survives every trial is a word that the rounds
            // carried, and did not write.
            bool carried[8][8];
            for (unsigned out = 0u; out < 8u; out += 1u)
            {
                for (unsigned in = 0u; in < 8u; in += 1u)
                {
                    carried[out][in] = true;
                }
            }

            for (unsigned trial = 0u; trial < mask_trials; trial += 1u)
            {
                embed_u32 message[16];
                embed_u32 input[8];
                embed_u32 output[8];
                for (unsigned word = 0u; word < 16u; word += 1u)
                {
                    message[word] = table_draw_next(&mask_generator);
                }
                for (unsigned word = 0u; word < 8u; word += 1u)
                {
                    input[word] = table_draw_next(&mask_generator);
                }
                compress_to(message, input, depth, output);

                for (unsigned out = 0u; out < 8u; out += 1u)
                {
                    for (unsigned in = 0u; in < 8u; in += 1u)
                    {
                        if (output[out] != input[in])
                        {
                            carried[out][in] = false;
                        }
                    }
                }
            }

            unsigned free_words = 0u;
            for (unsigned out = 0u; out < 8u; out += 1u)
            {
                for (unsigned in = 0u; in < 8u; in += 1u)
                {
                    if (carried[out][in])
                    {
                        free_words += 1u;
                        break;
                    }
                }
            }

            mmgr_line_put(platform_line_out(), "  ");
            mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(depth), 14u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(8u - free_words), 14u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(free_words), 14u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)(100.0 * (double)free_words / 8.0), 1u, 27u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), "%\n");
        }
    }

    mmgr_line_put(platform_line_out(),
                  "\n  Read the last column as the share of an eight-word comparison that agrees\n");
    mmgr_line_put(platform_line_out(),
                  "  before the round function is consulted. At one round it is most of the read.\n");

    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  The control, run in the opposite direction\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  An analysis that claimed reachability everywhere would pass an absence test\n");
    mmgr_line_put(platform_line_out(),
                  "  trivially, so both halves are needed. Where the analysis says no path exists,\n");
    mmgr_line_put(platform_line_out(),
                  "  flipping the input bit must never change the output bit. Where it says a path\n");
    mmgr_line_put(platform_line_out(), "  exists, some flips must land.\n");

    TableDraw generator;
    table_draw_seeded(&generator, 20260908u);
    const unsigned trials = 4000u;
    unsigned absent_checked = 0u;
    unsigned absent_violated = 0u;
    unsigned present_checked = 0u;
    unsigned present_landed = 0u;

    for (unsigned round = 1u; round <= 6u; round += 1u)
    {
        for (unsigned trial = 0u; trial < trials; trial += 1u)
        {
            embed_u32 message[16];
            embed_u32 input[8];
            for (unsigned word = 0u; word < 16u; word += 1u)
            {
                message[word] = table_draw_next(&generator);
            }
            for (unsigned word = 0u; word < 8u; word += 1u)
            {
                input[word] = table_draw_next(&generator);
            }

            const unsigned flip_word = table_draw_next(&generator) % 16u;
            const unsigned flip_bit = table_draw_next(&generator) % 32u;
            const unsigned read_word = table_draw_next(&generator) % 8u;
            const unsigned read_bit = table_draw_next(&generator) % 32u;

            embed_u32 plain[8];
            embed_u32 altered[8];
            compress_to(message, input, round, plain);
            message[flip_word] ^= (1u << flip_bit);
            compress_to(message, input, round, altered);

            const embed_u32 changed = plain[read_word] ^ altered[read_word];
            const int landed = (((changed >> read_bit) & 1u) != 0u) ? 1 : 0;
            const int has_path = history[round][read_word].bit[read_bit].test((flip_word * 32u) + flip_bit) ? 1 : 0;

            if (has_path != 0)
            {
                present_checked += 1u;
                present_landed += (unsigned)landed;
            }
            else
            {
                absent_checked += 1u;
                absent_violated += (unsigned)landed;
            }
        }
    }

    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_columns(platform_line_out(), "pairs the analysis called unreachable", 40u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(absent_checked), 12u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "of those, a flip that changed the bit", 40u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(absent_violated), 12u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "pairs the analysis called reachable", 40u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(present_checked), 12u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "of those, a flip that landed", 40u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_fixed(platform_line_out(),
                    (double)((present_checked > 0u) ? (100.0 * (double)present_landed / (double)present_checked) : 0.0),
                    4u, 11u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "%\n");

    mmgr_line_put(platform_line_out(),
                  "\n  A single violation in the first count would falsify the analysis outright,\n");
    mmgr_line_put(platform_line_out(), "  since it claims no path exists. The second count must sit well below one\n");
    mmgr_line_put(platform_line_out(),
                  "  hundred percent and well above zero: an over-approximation admits paths that\n");
    mmgr_line_put(platform_line_out(),
                  "  carry nothing, and a value at either extreme would mean the analysis is not\n");
    mmgr_line_put(platform_line_out(), "  discriminating.\n");

    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  Using it\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Before measuring how much of input X reaches output Y, ask this first. Where\n");
    mmgr_line_put(platform_line_out(),
                  "  the answer is that no path exists, the measurement is of absence and belongs\n");
    mmgr_line_put(platform_line_out(),
                  "  in no table. Where a path exists, the measurement is of its strength and the\n");
    mmgr_line_put(platform_line_out(), "  result means what it says.\n");
    return 0;
}
