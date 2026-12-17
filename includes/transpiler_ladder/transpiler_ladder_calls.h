// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// transpiler_ladder_calls.h: the part of ladder.h that the platform and the shared headers under includes/ use.
// The engine includes it too
#ifndef TRANSPILER_LADDER_CALLS_H
#define TRANSPILER_LADDER_CALLS_H

#ifdef __cplusplus
extern "C"
{
#endif

// The anchors, the relations that fix each one, how many words a question of it carries, and whether the system
// alone fixes its answer. The cases show the relations, and no formula does. A target can answer a case, and it
// cannot answer a formula.
//
// The last column separates the two types of question on the ladder. A relation's answer follows from the words of
// its question, the same way on every system that has the relation. The compiler can find a chain of primitives for
// it, and check the chain before it queries a system. A measure's answer follows from the system: the count of places
// in a word is true of the part and of nothing else. No chain produces it, and only a query gets it. A chain builder
// that gets a measure finds arrangements that hit the one answer by accident.
#define LADDER_ANCHORS(anchor_)                                                                                        \
    /* a word against itself. Shows the channel carries an answer at all, and what this system answers with when */    \
    /* two things are the same. Required */                                                                            \
    anchor_(SAME, "same", 2u, 0)                                                                                       \
    /* how many places a word contains: the count of moves that a one makes up the word until it goes out */         \
    anchor_(PLACES, "places", 1u, 1)                                                                                   \
    /* 1,1 -> 2 and the rest of its cases. Required: nothing reaches it without a rank of gates for every place, */    \
    /* and the count of places is what PLACES measures */                                                              \
    anchor_(ADD, "add", 2u, 0)                                                                                         \
    /* 3,1 -> 2 */                                                                                                     \
    anchor_(TAKE, "take", 2u, 0)                                                                                       \
    /* 1,1 -> 2 as well, and 1,2 -> 4: a word moved toward the end it grows at */                                      \
    anchor_(UP, "up", 2u, 0)                                                                                           \
    /* 4,1 -> 2 */                                                                                                     \
    anchor_(DOWN, "down", 2u, 0)                                                                                       \
    /* 3,3 -> 9 */                                                                                                     \
    anchor_(PRODUCT, "product", 2u, 0)                                                                                 \
    /* the orderings and the inequality. Each is a predicate relation (ladder_predicate), with an answer of the form */ \
    /* that SAME gives. That answer is a word of ones where it is true, and of zeroes where it is false. 0,1 -> ones */ \
    /* for less. The part reads 0xffffffff,0 as it reads a word, unsigned or signed */                                 \
    anchor_(LESS, "less", 2u, 0)                                                                                       \
    anchor_(AT_MAX, "at_max", 2u, 0)                                                                                 \
    anchor_(MORE, "more", 2u, 0)                                                                                       \
    anchor_(AT_LEAST, "at_least", 2u, 0)                                                                               \
    anchor_(APART, "apart", 2u, 0)                                                                                     \
    /* 7,2 -> 3: the count of whole times the second word goes into the first. No answer for a second word of 0 */      \
    anchor_(QUOTIENT, "quotient", 2u, 0)                                                                               \
    /* 7,2 -> 1: what stays of the first word after the quotient. No answer for a second word of 0 */                \
    anchor_(REMAINDER, "remainder", 2u, 0)                                                                             \
    /* 12,10 -> 8: each place that holds a one in both words */                                                         \
    anchor_(BOTH, "both", 2u, 0)                                                                                       \
    /* 12,10 -> 14: each place that holds a one in either word */                                                       \
    anchor_(EITHER, "either", 2u, 0)                                                                                   \
    /* 12,10 -> 6: each place where the two words differ */                                                             \
    anchor_(DIFFER, "differ", 2u, 0)                                                                                   \
    /* the anchors of one word, which a kernel that loads two words does not ask. 1 -> 0xffffffff: the word whose */    \
    /* sum with the first word is 0 */                                                                      \
    anchor_(NEGATE, "negate", 1u, 0)                                                                                   \
    /* 5 -> 0xfffffffa: each place of the word changed */                                                               \
    anchor_(INVERT, "invert", 1u, 0)                                                                                   \
    /* 0 -> ones: a predicate, true where the word is 0, with an answer of the form that SAME gives */                                        \
    anchor_(ZERO, "zero", 1u, 0)                                                                                       \
    /* 5 -> 5: the word itself */                                                                                      \
    anchor_(COPY, "copy", 1u, 0)

#define LADDER_NAMED(name_, text_, words_, measured_) LADDER_##name_,

    typedef enum
    {
        LADDER_ANCHORS(LADDER_NAMED) LADDER_ANCHOR_COUNT
    } LadderAnchor;

// the max words a question carries
#define LADDER_WORDS 4u

    // One question: its words, and the word that must come back. `anchor` is the compiler's own label for the relation,
    // and nothing that a target reads contains it. `answered` gets what came back
    typedef struct
    {
        unsigned int anchor;
        unsigned int word[LADDER_WORDS];
        unsigned int words;
        unsigned int expected;
        unsigned int answered;
        int agreed;
    } LadderQuestion;

// The width of a relation before the answer to PLACES comes back. The first questions go at this width, and the
// answer to PLACES sets the width of the rest
#define LADDER_PLACES_ASSUMED 32u

#define LADDER_CASE_COUNT (sizeof(s_ladder_cases) / sizeof(s_ladder_cases[0]))

    // What `anchor` answers for `words` of them, through `answered`. The result is 1, or 0 where there is no answer. A
    // measure has no answer here, because its answer is the system's and follows from no words. A quotient and a
    // remainder over 0 have no answer either.
    //
    // The cases above are the order the ladder climbs, and not the whole of a relation. A relation is true for every
    // word, and this function states it for each of them. Thus a check of an arrangement can go past the few small
    // words of the ladder. It is arithmetic, and it runs wherever the compiler runs. The compiler knows 1,1 -> 2
    // because the system under it computes, and every system that computes agrees. This function learns nothing about a
    // target and queries no target.
    //
    // The count for UP and DOWN comes from the low places of the second word, the way precept_value.h reads one. Thus
    // the check puts the same question to a chain and to the relation for it.
    static inline int ladder_answer(unsigned int anchor, const unsigned int *word, unsigned int words,
                                    unsigned int *answered)
    {
        // the anchors of one word
        if (words >= 1u)
        {
            switch (anchor)
            {
            case LADDER_NEGATE:
                *answered = 0u - word[0];
                return 1;
            case LADDER_INVERT:
                *answered = ~word[0];
                return 1;
            case LADDER_ZERO:
                *answered = (word[0] == 0u) ? 0xffffffffu : 0u;
                return 1;
            case LADDER_COPY:
                *answered = word[0];
                return 1;
            default:
                break;
            }
        }
        if (words < 2u)
        {
            return 0;
        }
        const unsigned int count = word[1] & (LADDER_PLACES_ASSUMED - 1u);
        switch (anchor)
        {
        case LADDER_SAME:
            *answered = (word[0] == word[1]) ? 0xffffffffu : 0u;
            return 1;
        case LADDER_ADD:
            *answered = word[0] + word[1];
            return 1;
        case LADDER_TAKE:
            *answered = word[0] - word[1];
            return 1;
        case LADDER_UP:
            *answered = (count == 0u) ? word[0] : (word[0] << count);
            return 1;
        case LADDER_DOWN:
            *answered = (count == 0u) ? word[0] : (word[0] >> count);
            return 1;
        case LADDER_PRODUCT:
            *answered = word[0] * word[1];
            return 1;
        case LADDER_LESS:
            *answered = (word[0] < word[1]) ? 0xffffffffu : 0u;
            return 1;
        case LADDER_AT_MAX:
            *answered = (word[0] <= word[1]) ? 0xffffffffu : 0u;
            return 1;
        case LADDER_MORE:
            *answered = (word[0] > word[1]) ? 0xffffffffu : 0u;
            return 1;
        case LADDER_AT_LEAST:
            *answered = (word[0] >= word[1]) ? 0xffffffffu : 0u;
            return 1;
        case LADDER_APART:
            *answered = (word[0] != word[1]) ? 0xffffffffu : 0u;
            return 1;
        case LADDER_QUOTIENT:
            if (word[1] == 0u)
            {
                return 0;
            }
            *answered = word[0] / word[1];
            return 1;
        case LADDER_REMAINDER:
            if (word[1] == 0u)
            {
                return 0;
            }
            *answered = word[0] % word[1];
            return 1;
        case LADDER_BOTH:
            *answered = word[0] & word[1];
            return 1;
        case LADDER_EITHER:
            *answered = word[0] | word[1];
            return 1;
        case LADDER_DIFFER:
            *answered = word[0] ^ word[1];
            return 1;
        default:
            return 0;
        }
    }

    // 1 where `anchor` is a predicate relation: its answer is a truth and no word. These are SAME, the orderings, the
    // inequality and ZERO, read off the part through a store guarded by the predicate the probe writes
    static inline int ladder_predicate(unsigned int anchor)
    {
        return (anchor == (unsigned int)LADDER_SAME) || (anchor == (unsigned int)LADDER_LESS) ||
               (anchor == (unsigned int)LADDER_AT_MAX) || (anchor == (unsigned int)LADDER_MORE) ||
               (anchor == (unsigned int)LADDER_AT_LEAST) || (anchor == (unsigned int)LADDER_APART) ||
               (anchor == (unsigned int)LADDER_ZERO);
    }

    // What the host answers for `anchor` on the two words `word` where it reads a word as signed. The two readings of a
    // case differ where a word moves toward the low end. There the high place comes back as itself when signed, and as
    // nothing when unsigned. They differ for the orderings, the quotient and the remainder too. Every other relation of
    // the ladder gives the same answer both ways at one width
    static inline unsigned int ladder_signed_answer(unsigned int anchor, const unsigned int *word)
    {
        unsigned int answered = 0u;
        // the orderings read signed: the high place a sign, 0xffffffff below 0
        const int left = (int)word[0];
        const int right = (int)word[1];
        switch (anchor)
        {
        case LADDER_LESS:
            return (left < right) ? 0xffffffffu : 0u;
        case LADDER_AT_MAX:
            return (left <= right) ? 0xffffffffu : 0u;
        case LADDER_MORE:
            return (left > right) ? 0xffffffffu : 0u;
        case LADDER_AT_LEAST:
            return (left >= right) ? 0xffffffffu : 0u;
        case LADDER_QUOTIENT:
        case LADDER_REMAINDER:
            // a quotient read signed cuts toward 0. A divisor of 0 has no answer. The lowest word over all ones wraps
            // to the lowest word, with a remainder of 0
            if (right == 0)
            {
                return 0u;
            }
            if ((word[0] == 0x80000000u) && (word[1] == 0xffffffffu))
            {
                return (anchor == (unsigned int)LADDER_QUOTIENT) ? 0x80000000u : 0u;
            }
            return (unsigned int)((anchor == (unsigned int)LADDER_QUOTIENT) ? (left / right) : (left % right));
        default:
            break;
        }
        if (anchor != (unsigned int)LADDER_DOWN)
        {
            return ladder_answer(anchor, word, 2u, &answered) ? answered : 0u;
        }
        const unsigned int count = word[1] & (LADDER_PLACES_ASSUMED - 1u);
        if (count == 0u)
        {
            return word[0];
        }
        const unsigned int moved = word[0] >> count;
        const unsigned int filled =
            ((word[0] & 0x80000000u) != 0u) ? (0xffffffffu << (LADDER_PLACES_ASSUMED - count)) : 0u;
        return moved | filled;
    }

#ifdef __cplusplus
}
#endif

#endif
