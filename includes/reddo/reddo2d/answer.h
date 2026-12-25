// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// answer.h: the reason of each answer of reddo2d, as the answers table of skeleton_format.md and the list of
// reddo2d.h give it. The preview, the checker and each program show a refusal with it (answer.c)
#ifndef REDDO2D_ANSWER_H
#define REDDO2D_ANSWER_H
#include "embed_dispatch_layout.h"
#include "reddo2d.h"

typedef struct Reddo2dAnswerCfg Reddo2dAnswerCfg;

// The reason of `answer` as a terminated text. An answer past the table gives the reason of REDDO2D_UNKNOWN. Where
// `game` is 1, the reason is that of the answers table of game_format.md, where that table holds the answer
const char *reddo2d_answer_reason(const Reddo2dAnswerCfg *args);

struct Reddo2dAnswerCfg
{
    unsigned int answer;
    unsigned int game;
};

typedef struct
{
    const char *(*reason)(const Reddo2dAnswerCfg *args);
} Reddo2dAnswerNs;
EMBED_TABLE_LAYOUT(Reddo2dAnswerNs, reason);
EMBED_TABLE_STORAGE Reddo2dAnswerNs reddo2d_answer EMBED_UNUSED = {
    .reason = reddo2d_answer_reason,
};

#endif
