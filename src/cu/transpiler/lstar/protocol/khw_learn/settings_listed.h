// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// settings_listed.h: the encodings that the register pass and the tie round ask of a form. The lists ask no question
// and keep no state (settings_listed.c)
#ifndef CU_TRANSPILER_LSTAR_PROTOCOL_KHW_LEARN_SETTINGS_LISTED_H
#define CU_TRANSPILER_LSTAR_PROTOCOL_KHW_LEARN_SETTINGS_LISTED_H
#include "khw_learn_internal.h"

// The encodings that one form asks at once, in the order of their questions. No list is longer than each setting of
// each run
typedef struct
{
    unsigned long long low[KHW_RUNS * KHW_SETTINGS];
    unsigned long long high[KHW_RUNS * KHW_SETTINGS];
    unsigned int count;
} KhwSettingTable;

_Static_assert(KHW_SETTINGS >= 2u, "KhwSettingTable: a run goes to two registers, and each must have a place");

// The encodings that the stage `stage` asks of `form`. `probed_form` is the form of the probe place, or EMBED_NULL. The
// first stage of a frame form reads the fields of it
void khw_stage_listed(const KhwAnswered *form, unsigned int stage, const KhwAnswered *probed_form,
                      KhwSettingTable *listed);
// The encodings that the tie round asks of `form`. Each candidate run (khw_tie_candidates) turns together with the bit
// past the combined predicate
void khw_ties_listed(const KhwAnswered *form, unsigned int guard_first, unsigned int guard_bits,
                     KhwSettingTable *listed);
// each run of `form` set to the first register, then to the second
void khw_run_registers_listed(const KhwAnswered *form, KhwSettingTable *listed);
// The encoding of `form` with the bit `bit` turned, into `low` and `high`
void khw_bit_turned(const KhwAnswered *form, unsigned int bit, unsigned long long *low, unsigned long long *high);

#endif
