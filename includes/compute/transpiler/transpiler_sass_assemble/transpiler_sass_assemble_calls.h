// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// transpiler_sass_assemble_calls.h: the part of sass_assemble.h that the platform and the shared headers under
// includes/ use. The engine includes it too
#ifndef TRANSPILER_SASS_ASSEMBLE_CALLS_H
#define TRANSPILER_SASS_ASSEMBLE_CALLS_H
#include "../transpiler_sass_machine/transpiler_sass_machine_calls.h"
#include "embed_types.h"

#ifdef __cplusplus
extern "C"
{
#endif

    // what the assembler does with the scheduler's bits, which no listing prints and no probe read
    enum SassControl
    {
        // the own bits of the base, for an instruction that the call writes back as it read it
        SASS_CONTROL_BASE = 0,
        // every instruction of a text stalls until each later one that reads its result can read it, as the part
        // answered for that pair. A pair with no answer takes the longest stall, and so does an instruction that the
        // call assembles alone. It waits on every barrier, and one whose result comes back late sets a barrier
        SASS_CONTROL_SAFE = 1
    };

    // the count of instructions `text` contains, one a line, and each assembled into `code` at sixteen bytes apiece,
    // labels resolved from the lines that name them. 0 where a line did not assemble, with the reason printed; `code`
    // contains `room` bytes
    // The offset of a constant in `low` and `high`, as the assembler writes it. A run from bit `first` to bit `last`
    // lies inside the constant field. The call reads that whole field and counts it in the units of the field. It
    // returns 0 for a run outside the field, else 1.
    int sass_constant_offset_read(unsigned long long low, unsigned long long high, unsigned int first,
                                  unsigned int last, unsigned long long *offset);

    unsigned int sass_assemble_lines(const SassMachine *machine, const char *text, unsigned int control,
                                     unsigned char *code, unsigned long long room);

#ifdef __cplusplus
}
#endif

#endif
