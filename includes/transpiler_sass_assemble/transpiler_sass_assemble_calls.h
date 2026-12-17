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
        // every instruction stalls until the soonest read of the result of its operation. Where there is no measured
        // count, it stalls the longest that the field allows. It waits on every barrier, and one whose result comes
        // back late sets a barrier. That order is always in order
        SASS_CONTROL_SAFE = 1
    };

    // the count of instructions `text` contains, one a line, and each assembled into `code` at sixteen bytes apiece,
    // labels resolved from the lines that name them. 0 where a line did not assemble, with the reason printed; `code`
    // contains `room` bytes
    unsigned int sass_assemble_lines(const SassMachine *machine, const char *text, unsigned int control,
                                     unsigned char *code, unsigned long long room);

#ifdef __cplusplus
}
#endif

#endif
