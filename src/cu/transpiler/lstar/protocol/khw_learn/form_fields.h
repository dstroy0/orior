// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// form_fields.h: what the readers of a form take from its runs
#ifndef CU_TRANSPILER_LSTAR_PROTOCOL_KHW_LEARN_FORM_FIELDS_H
#define CU_TRANSPILER_LSTAR_PROTOCOL_KHW_LEARN_FORM_FIELDS_H
#include "khw_learn_internal.h"

// The aligned offset of the second word of a record. A load and a store answer it apart, and a number answers as
// itself
#define KHW_OFFSET_WORD 4u

// 1 where the run `run` of `form` lies inside the field that the .ksc of the part names `immediate`
int khw_run_immediate(const KhwAnswered *form, unsigned int run);
// The fields of the instruction word that hold the operand runs of `probed_form`, as the .ksc of the part gives them.
// That is the form of the probe place. In these register fields, the program looks for the address of a frame form,
// into `first` and `bits`, KHW_RUNS of each. The return is the count. It is 0 where `probed_form` is EMBED_NULL, or
// where the .ksc names no index or record register to probe with
unsigned int khw_probe_fields(const KhwAnswered *probed_form, unsigned int *first, unsigned int *bits);
// The run of a lane form or a block form that names the special register, whole. Each register run with no place takes
// the narrowest field of the .ksc that covers it, where that field is as wide as a register. A form of another relation
// keeps its runs, because a load holds its qualifiers in the same bits
void khw_special_register_whole(KhwAnswered *form);

#endif
