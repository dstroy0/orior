// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// registers_read.h: the registers of a form, read from the answers of its questions. Each reader takes the first
// question of the form at `questions`, and puts the runs, their places and the phase into the form. No call here asks a
// question or keeps state (registers_read.c)
#ifndef CU_TRANSPILER_LSTAR_PROTOCOL_KHW_LEARN_REGISTERS_READ_H
#define CU_TRANSPILER_LSTAR_PROTOCOL_KHW_LEARN_REGISTERS_READ_H
#include "khw_learn_internal.h"

// the runs of a predicate form, read from its own encoding
void khw_predicate_runs_read(KhwAnswered *form);
// the register fields of a ladder form
void khw_ladder_registers_read(KhwAnswered *ladder_form, const RunQuestion *questions, const KhwStaged *stage);
// the register fields of a wide form
void khw_wide_registers_read(KhwAnswered *wide_form, const RunQuestion *questions, const KhwStaged *stage);
// the address of a frame form, in one of the `fields` fields at `first` that are `bits` wide
void khw_frame_addresses_read(KhwAnswered *form, const RunQuestion *questions, const KhwStaged *stage,
                              const unsigned int *first, const unsigned int *bits, unsigned int fields);
// the runs of a frame form, read from the second stage
void khw_frame_registers_read(KhwAnswered *form, const RunQuestion *questions, const KhwStaged *stage);
// the runs of a wide frame form, read from the second stage
void khw_wide_frame_registers_read(KhwAnswered *form, const RunQuestion *questions, const KhwStaged *stage);

#endif
