// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// descent_placed.c: the cases that orior's descent places for a relation, and its verdict on each arrangement
#include "descent_placed.h"
#include "../../../../../../includes/compute/instrument/orior/orior.h"
#include "../../../../../../includes/platform/platform.h"
#include "memoria_operor/memoria_operor.h"

// the needle at its longest: the ladder's cases, then the sweep's words
#define DESCENT_NEEDLE_MAX (LADDER_CASE_COUNT + CHAIN_SWEEP)

// the descents of one relation at max. Each places at max ORIOR_STEER_ANCHORS cases, and the relation resumes until
// one places none
#define DESCENT_RUNS_MAX 16u

EMBED_STATIC_ASSERT((DESCENT_RUNS_MAX * ORIOR_STEER_ANCHORS) <= DESCENT_PLACED_MAX,
                    "DESCENT_PLACED_MAX must hold every case the descents of one relation place");

// what the oracle reads: the arrangements, and every case that the needle holds with the word of the relation
typedef struct
{
    const ChainSet *arrangements;
    PreceptCase given[DESCENT_NEEDLE_MAX];
    unsigned int expected[DESCENT_NEEDLE_MAX];
    unsigned int cases;
} DescentField;

static DescentField s_field;

// 1 where arrangement (corpus_at - needle_at) gives case needle_at the word that the relation gives it
static int descent_same_at(const void *field, embed_word corpus_at, embed_word needle_at)
{
    const DescentField *const read = (const DescentField *)field;
    const Chain *const chain = &read->arrangements->chain[corpus_at - needle_at];
    unsigned int answered = 0u;
    if (precept_value(chain->node, chain->nodes, &read->given[needle_at], &answered) == 0)
    {
        return 0;
    }
    return (answered == read->expected[needle_at]) ? 1 : 0;
}

// The ladder's cases of `anchor` into the field and into `cases`, then the words of the sweep from the anchor's own
// seed. The count of the ladder's cases
static unsigned int descent_cases(unsigned int anchor, LadderQuestion *cases)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_field, .bytes = EMBED_SIZEOF(s_field), .val = 0);
    unsigned int ladder = 0u;
    for (unsigned int at = 0u; at < LADDER_CASE_COUNT; at += 1u)
    {
        if (s_ladder_cases[at].anchor != anchor)
        {
            continue;
        }
        cases[ladder] = s_ladder_cases[at];
        PreceptCase *const given = &s_field.given[ladder];
        given->operands = s_ladder_cases[at].words;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = given->operand, .src = s_ladder_cases[at].word,
                   .bytes = EMBED_SIZEOF(unsigned int) * s_ladder_cases[at].words);
        s_field.expected[ladder] = s_ladder_cases[at].expected;
        ladder += 1u;
    }
    unsigned int state = 0x9e3779b9u + anchor;
    for (unsigned int at = 0u; at < CHAIN_SWEEP; at += 1u)
    {
        PreceptCase *const given = &s_field.given[ladder + at];
        given->operands = 2u;
        given->operand[0] = ladder_swept(&state);
        given->operand[1] = ladder_swept(&state);
        (void)ladder_answer(anchor, given->operand, 2u, &s_field.expected[ladder + at]);
    }
    s_field.cases = ladder + CHAIN_SWEEP;
    return ladder;
}

unsigned int descent_placed(unsigned int anchor, DescentPlaced *descent)
{
    static LadderQuestion s_cases[LADDER_CASE_COUNT];
    descent->placed = 0u;
    descent->fitted.chains = 0u;
    if ((anchor >= LADDER_ANCHOR_COUNT) || (s_ladder_measured[anchor] != 0))
    {
        return 0u;
    }
    const unsigned int found = descent_cases(anchor, s_cases);
    if (found == 0u)
    {
        return 0u;
    }
    (void)chain_build_cases(&descent->fitted, s_cases, found, 0);
    s_field.arrangements = &descent->fitted;
    const unsigned int alignments = descent->fitted.chains;
    if (alignments == 0u)
    {
        return 0u;
    }
    const OriorField field = {descent_same_at, &s_field, alignments, s_field.cases};
    embed_word offsets[ORIOR_STEER_ANCHORS];
    int resume = 0;
    for (unsigned int run = 0u; run < DESCENT_RUNS_MAX; run += 1u)
    {
        // the protocol runs as a program, and any cell of the scan counts to its owner
        const embed_word depth =
            ORIOR_STEER_CALL(orior_steer_spawn_coarms, OriorSteerDescent, .place = platform_place_g_program_owner,
                             .offsets = offsets, .count = ORIOR_STEER_ANCHORS, .survivors = descent->located,
                             .survivors_length = alignments, .sample_stride = 1u, .any = &field, .resume = resume);
        for (embed_word index = 0u; index < depth; index += 1u)
        {
            const embed_word at = offsets[index];
            unsigned int *const word = descent->word[descent->placed];
            word[0] = s_field.given[at].operand[0];
            word[1] = s_field.given[at].operand[1];
            word[2] = s_field.expected[at];
            descent->placed += 1u;
        }
        resume = 1;
        if (depth == 0u)
        {
            break;
        }
    }
    return alignments;
}
