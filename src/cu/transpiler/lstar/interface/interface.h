// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef INTERFACE_H
#define INTERFACE_H

// The interface, a probe runner (engine_table.md item 11(f) 3). A probe is a small program that asks the target one
// question. It runs in a probe process that the interface can lose, and the interface records how it ended. That is the
// exit status, or the signal or fault that ended it, with the output that it wrote and the time that it took. Its death
// answers a probe that kills its process, and the next question goes from a fresh process

#include "../../../../../includes/compute/transpiler/transpiler_interface/transpiler_interface_calls.h"
#include "../../../../../includes/platform/platform.h"
#include "../../../engine/engine_config.h"

#ifdef __cplusplus
extern "C"
{
#endif

    // A probe that runs while its caller goes on. It holds the program, the time that it started and the bytes of
    // output that the interface read. `drained` is 1 once its pipe reached its end, and `started` is 1 while it holds a
    // program
    typedef struct
    {
        PlatformProgram program;
        unsigned long long began;
        unsigned long long total;
        int drained;
        int started;
    } InterfaceRunning;

    // The probe started, and the call returns at once. The answer starts empty, and gets how the probe ended where it
    // did not start. Then `running->started` is 0. The return is 0, or -1 where the interface itself failed
    long interface_probe_begun(const InterfaceProbe *probe, InterfaceRunning *running, InterfaceAnswer *answer,
                               EngineError *error);

    // The output that the probe wrote since the last read, put in the answer after the output before it. The call
    // waits at max `microseconds` for the end of the probe. The return is 1 once the probe ended, or where it holds
    // none, and 0 while it runs
    int interface_probe_polled(InterfaceRunning *running, InterfaceAnswer *answer, unsigned long long microseconds);

    // The end of the probe read into the answer, with the rest of its output, as interface_probe_run reads them. Where
    // `out_of_time` is 1, the call first ends the probe and every process that it started. The call then lets go of
    // the program. The return is 0, or -1 where no wait read the end of the probe
    long interface_probe_ended(InterfaceRunning *running, InterfaceAnswer *answer, int out_of_time, EngineError *error);

    const char *interface_fault_name(InterfaceFault fault);

#ifdef __cplusplus
}
#endif

#endif
