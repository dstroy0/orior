// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// windows_probe.c: the probe on Windows: the rule that a fault names. The start itself is the platform's (platform.h)
#include "../../compute/transpiler/transpiler_interface/transpiler_interface_calls.h"
#include "platform/platform.h"

#if defined(_WIN32)
#define NOMINMAX
#include <windows.h>

// the rule that a Windows fault names: an unhandled exception ends its process with the exception's NTSTATUS as its
// code
static InterfaceFault interface_fault_of(unsigned long long code)
{
    switch (code)
    {
    // an integer division by zero, one that overflows, and the floating-point traps from denormal operand to
    // underflow
    case 0xC0000094ULL:
    case 0xC0000095ULL:
    case 0xC000008DULL:
    case 0xC000008EULL:
    case 0xC000008FULL:
    case 0xC0000090ULL:
    case 0xC0000091ULL:
    case 0xC0000092ULL:
    case 0xC0000093ULL:
        return INTERFACE_FAULT_ARITHMETIC;
    // an access violation, and a page the system could not bring in
    case 0xC0000005ULL:
    case 0xC0000006ULL:
        return INTERFACE_FAULT_ADDRESS;
    // an illegal instruction, and a privileged one
    case 0xC000001DULL:
    case 0xC0000096ULL:
        return INTERFACE_FAULT_INSTRUCTION;
    case 0xC00000FDULL:
        return INTERFACE_FAULT_STACK;
    case 0x80000003ULL:
        return INTERFACE_FAULT_TRAP;
    // the fail-fast that a runtime ends itself with, abort among its callers
    case 0xC0000409ULL:
        return INTERFACE_FAULT_ABORT;
    default:
        return INTERFACE_FAULT_OTHER;
    }
}

void interface_ending_read(const PlatformEnding *ending, InterfaceAnswer *answer)
{
    // an exit code with its top bit set is the NTSTATUS of the fault that ended the probe
    const int faulted = (ending->code & 0x80000000ULL) != 0ULL;
    answer->code = ending->code;
    answer->ending = faulted ? INTERFACE_ENDING_FAULTED : INTERFACE_ENDING_EXITED;
    answer->fault = faulted ? interface_fault_of(ending->code) : INTERFACE_FAULT_NONE;
}
#endif
