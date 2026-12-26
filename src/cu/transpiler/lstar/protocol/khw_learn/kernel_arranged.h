// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// kernel_arranged.h: the code of a kernel arranged for a question. Which arrangement a question takes is state of
// khw_learn.c. The fields that an arrangement writes come from the machine file and the .ksc, and stay read
// (kernel_arranged.c)
#ifndef CU_TRANSPILER_LSTAR_PROTOCOL_KHW_LEARN_KERNEL_ARRANGED_H
#define CU_TRANSPILER_LSTAR_PROTOCOL_KHW_LEARN_KERNEL_ARRANGED_H
#include "khw_learn_internal.h"

typedef struct KhwKernelCfg KhwKernelCfg;

// the fields of the load and the store read. The result is 1, or 0 where one does not read
int khw_wide_fields_read(void);
// The place of the first load of the kernel at `code_read`, or the probe place where no load comes before it
unsigned int khw_load_place(const KhwKernelCfg *args);
// The kernel at `code` with a second copy of its first load, whose destination is the low register of the pair. Each
// place after the first load goes one place on, and the last place goes out
void khw_free_arranged(const KhwKernelCfg *args);
// The kernel at `code` arranged for the word `half` of a wide answer
void khw_wide_arranged(const KhwKernelCfg *args);
// The kernel at `code` with P0 as the guard of the store after the probe. It stays as it was where the .ksc gives no
// guard field
void khw_guard_arranged(const KhwKernelCfg *args);
// `low` and `high`, stalled the longest, with the yield bit after the stall clear
void khw_frame_stalled(unsigned long long *low, unsigned long long *high);

// A kernel of `places` places with its probe at `probe_place`. An arrangement writes it at `code`, and
// khw_load_place reads it at `code_read`
struct KhwKernelCfg
{
    unsigned char *code;
    const unsigned char *code_read;
    unsigned int places;
    unsigned int probe_place;
    unsigned int half;
};

#endif
