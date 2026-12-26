// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// ladder_cases.h: the cases that the learner reads a relation of the ladder over, and that read. The cases and the
// candidates are static state of ladder_cases.c. khw_union_written writes them once (khw_learn_internal.h)
#ifndef CU_TRANSPILER_LSTAR_PROTOCOL_KHW_LEARN_LADDER_CASES_H
#define CU_TRANSPILER_LSTAR_PROTOCOL_KHW_LEARN_LADDER_CASES_H
#include "khw_learn_internal.h"

// the two words of each case, and how many cases there are. Both hold once khw_union_written ran
const unsigned int (*khw_union_word(void))[2];
unsigned int khw_union_cases(void);

#endif
