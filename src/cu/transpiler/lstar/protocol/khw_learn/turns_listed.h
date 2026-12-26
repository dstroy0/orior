// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// turns_listed.h: the turned encodings that a widen step asks. The list asks no question (turns_listed.c)
#ifndef CU_TRANSPILER_LSTAR_PROTOCOL_KHW_LEARN_TURNS_LISTED_H
#define CU_TRANSPILER_LSTAR_PROTOCOL_KHW_LEARN_TURNS_LISTED_H
#include "khw_learn_internal.h"

// Each turned encoding once. `framed` is 1 where it came from a frame form. The program puts the encodings of a frame
// form whole over the cases of the frame, and reads them against the relations of the frame
typedef struct
{
    unsigned long long low[KHW_FORMS];
    unsigned long long high[KHW_FORMS];
    int framed[KHW_FORMS];
    unsigned int count;
} KhwTurnedTable;

typedef struct KhwTurnsCfg KhwTurnsCfg;

// The turns of the forms from `from` to `until` of the working set at `named_read`, into `turned`, those of the newest
// form first. The call turns each bit outside the operand runs of a form, its key and the word of the scheduler. It
// leaves out an encoding that the working set or the table holds. Where `discover` is not 0, only a classified form
// gives turns
void khw_turns_listed(const KhwTurnsCfg *args, KhwTurnedTable *turned);

struct KhwTurnsCfg
{
    const KhwAnswered *named_read;
    unsigned int from;
    unsigned int until;
    int discover;
};

#endif
