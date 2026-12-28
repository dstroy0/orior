// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// posix_probe.c: the probe on POSIX: the rule that a signal names. The start itself is the platform's (platform.h)
#include "../../compute/transpiler/transpiler_interface/transpiler_interface_calls.h"
#include "platform/platform.h"

#if !defined(_WIN32)
#include "platform/posix/posix_kernel.h"

// the rule that a signal names
static InterfaceFault interface_fault_of(unsigned long long signal_number)
{
    switch (signal_number)
    {
    case KERNEL_SIGFPE:
        return INTERFACE_FAULT_ARITHMETIC;
    case KERNEL_SIGSEGV:
    case KERNEL_SIGBUS:
        return INTERFACE_FAULT_ADDRESS;
    case KERNEL_SIGILL:
        return INTERFACE_FAULT_INSTRUCTION;
    case KERNEL_SIGTRAP:
        return INTERFACE_FAULT_TRAP;
    case KERNEL_SIGABRT:
        return INTERFACE_FAULT_ABORT;
    default:
        return INTERFACE_FAULT_OTHER;
    }
}

void interface_ending_read(const PlatformEnding *ending, InterfaceAnswer *answer)
{
    answer->code = ending->code;
    answer->ending = ending->signaled ? INTERFACE_ENDING_SIGNALED : INTERFACE_ENDING_EXITED;
    answer->fault = ending->signaled ? interface_fault_of(ending->code) : INTERFACE_FAULT_NONE;
}
#endif
