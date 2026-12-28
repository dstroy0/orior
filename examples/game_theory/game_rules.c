// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// game_rules.c: the three questions of this subject, and the words of the outcomes
#include "game_rules.h"
#include "memoria_operor/memoria_operor.h"

static const GameConditioning s_conditionings[GAME_CONDITIONINGS] = {
    {"null", "P(outcome | move), both sides moving uniformly at random", GAME_UNIFORM, GAME_UNIFORM},
    {"survivor", "P(outcome | move, both sides play into our line) -- survivorship pruned, an upper bound", GAME_BEST,
     GAME_BEST},
    {"adversary", "P(outcome | move, opponent plays its best reply) -- minimax, a lower bound", GAME_BEST, GAME_WORST}};

static const char *const s_outcomes[GAME_OUTCOMES + 1u] = {"win", "draw", "loss", "unresolved", "None"};

const GameConditioning *game_conditioning(GameConditioningName name)
{
    return &s_conditionings[name];
}

const char *game_outcome_name(GameOutcome outcome)
{
    return s_outcomes[outcome];
}

int game_move_order(const GameMove *left, const GameMove *right)
{
    const unsigned int shared = (left->count < right->count) ? left->count : right->count;
    const embed_iword differs =
        EMBED_CALL(memor.cmp, MemoriaCfg, .src = left->bytes, .other = right->bytes, .bytes = shared);
    if (differs != 0)
    {
        return (differs < 0) ? -1 : 1;
    }
    return (left->count < right->count) ? -1 : ((left->count > right->count) ? 1 : 0);
}

void game_rule_put(VerbaLinea *line, char mark, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_ch(line, mark);
    }
    mmgr_line_ch(line, '\n');
}
