// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// frame_read.h: the cases of the frame, and the frame relation that a question answers over them. The cases and the
// answer of nothing are static state of frame_read.c
#ifndef CU_TRANSPILER_LSTAR_PROTOCOL_KHW_LEARN_FRAME_READ_H
#define CU_TRANSPILER_LSTAR_PROTOCOL_KHW_LEARN_FRAME_READ_H
#include "khw_learn_internal.h"

// the cases of the frame, written where they are not yet. They are the cases of the ladder taken round over FRAME_CASES
// threads
void khw_frame_cases_written(void);
// the two words of each case of the frame, FRAME_CASES of them. They hold once khw_frame_cases_written ran
const unsigned int (*khw_frame_word(void))[2];
// the answers of `question`, the unreached encoding at the probe place, kept as the answer of nothing
void khw_frame_nothing_read(const RunQuestion *question);
// The frame relation that `question` answers, into `form`, which holds the encoding asked. The return is 1 where one
// relation survived
int khw_frame_of(const RunQuestion *question, KhwAnswered *form);

#endif
