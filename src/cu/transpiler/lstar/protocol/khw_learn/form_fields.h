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

#endif
