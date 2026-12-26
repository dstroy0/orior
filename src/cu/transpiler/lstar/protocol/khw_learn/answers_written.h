// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// answers_written.h: what the learner passes to the run. It is the answers, the working set, and the lines that leave
// the machine file. The text that a call puts together is static state of answers_written.c
#ifndef CU_TRANSPILER_LSTAR_PROTOCOL_KHW_LEARN_ANSWERS_WRITTEN_H
#define CU_TRANSPILER_LSTAR_PROTOCOL_KHW_LEARN_ANSWERS_WRITTEN_H
#include "khw_learn_internal.h"

// Those of the `count` forms at `named` that the part answered for, passed to the run as KHW_FORMS_NAME, one a line.
// The writer of the vendor names and arranges them. Each line holds:
//   - the relation that the gate read.
//   - whether the answers read a word as signed, and whether the part got the query.
//   - the encoding.
//   - the first and last bit of each run, and its place in the tuple of the relation.
//
// A form not yet classified, or one with no operand run, names nothing, and the vendor arranges none of them. The
// result is 1, or 0 with the reason printed
int khw_answers_written(const KhwAnswered *named, unsigned int count);

// The working set, the `count` forms at `named`, passed to the run as KHW_WORK_NAME. Each form of it is a line, and
// khw_forms_read reads it back the next pass. The line holds its phase, the read order of its words, the relation, the
// signedness and the encoding. It also holds its runs with their places.
//
// A discovered form carries no run. A turned form carries the candidates that its register-runs sort, each with no
// place. A classified form carries the kept operands.
//
// It is the state that the passes of the split hand each other, kept apart from what the vendor arranges. The result
// is 1, or 0 with the reason printed
int khw_forms_work_written(const KhwAnswered *named, unsigned int count);

// The `count` forms at `left`, passed to the run as KHW_LEFT_NAME. Each is a line `<relation> <low> <high>`, the
// encoding in hex. The result is 1, or 0 with the reason printed
int khw_forms_left_written(const KhwLeft *left, unsigned int count);

#endif
