// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// stage_read.h: the answers of a stage read into its forms. A call takes the carried questions through a const pointer,
// and no call here asks a question or keeps state (stage_read.c)
#ifndef CU_TRANSPILER_LSTAR_PROTOCOL_KHW_LEARN_STAGE_READ_H
#define CU_TRANSPILER_LSTAR_PROTOCOL_KHW_LEARN_STAGE_READ_H
#include "khw_learn_internal.h"

// The turns of the form of `stage`, from the question of its first turn at `questions`. `reached` is 0 where one of
// them did not reach the part. The return is 1, or 0 where the call read no turn
int khw_turns_read(const KhwStaged *stage, const RunQuestion *questions, int reached);
// The forms of `staged` from `first` to `count` whose turn cases the carried round `pool` answered as the host
// expected, each at the next place from 0. The return is their count
unsigned int khw_turning_read(const RunQuestion *pool, KhwStaged *staged, unsigned int first, unsigned int count);
// the ties of the forms of `staged` from `first` to `count`. The return is the count of forms with a tied run
unsigned int khw_ties_staged_read(const RunQuestion *pool, const KhwStaged *staged, unsigned int first,
                                  unsigned int count, unsigned int guard_first, unsigned int guard_bits);
// the guarded read of `question`, put at `low` and `high`, settled into `related`. The return is 1 where it answered
int khw_guarded_settled(const RunQuestion *question, unsigned long long low, unsigned long long high,
                        unsigned int plain_place, unsigned int count, int writes_predicate, KhwAnswered *related,
                        unsigned int *found);

#endif
