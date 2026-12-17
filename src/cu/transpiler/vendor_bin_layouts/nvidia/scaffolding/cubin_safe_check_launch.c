// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cubin_safe_check_launch.c: rules 7 and 8 of cubin_safe, checked against what each reports of one launch. The cases
// need no machine file, and nothing here touches a device.
#include "../../../../../../includes/platform/platform.h"
#include "cubin_safe_check.h"

// The verdict `verdict` on the launch `name` against `wanted`, added to `counts` and written as one line
static void check_launch_verdict(const char *name, unsigned int verdict, unsigned int wanted,
                                 CubinSafeCheckCounts *counts)
{
    counts->checks += 1u;
    counts->failed += (verdict == wanted) ? 0u : 1u;
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, (verdict == wanted) ? "  " : "  FAILED: ");
    mmgr_line_put(output_line, name);
    mmgr_line_put(output_line, ": ");
    mmgr_line_put(output_line, cubin_safe_name(verdict));
    if (verdict != wanted)
    {
        mmgr_line_put(output_line, ", where ");
        mmgr_line_put(output_line, cubin_safe_name(wanted));
    }
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

// rule 7 checked against the driver's status on the stop event and the nanoseconds the host read it
static void check_launch(const char *name, int status, unsigned long long waited, unsigned int wanted,
                         CubinSafeCheckCounts *counts)
{
    check_launch_verdict(name, cubin_safe_launch(status, waited), wanted, counts);
}

// rule 8 checked against the part's fault stamp and the driver's status on the stop event
static void check_fault(const char *name, int part_faulted, int status, unsigned int wanted,
                        CubinSafeCheckCounts *counts)
{
    check_launch_verdict(name, cubin_safe_fault(part_faulted, status), wanted, counts);
}

void cubin_safe_check_launches(CubinSafeCheckCounts *counts)
{
    check_launch("a launch reached inside the bound", 0, 1000ULL, CUBIN_SAFE, counts);
    check_launch("a launch the driver timed out", CUBIN_SAFE_STATUS_LAUNCH_TIMEOUT, 0ULL, CUBIN_SAFE_LAUNCH_TIMEOUT,
                 counts);
    check_launch("a launch not reached yet, inside the bound", CUBIN_SAFE_STATUS_NOT_READY, CUBIN_SAFE_LAUNCH_BOUND,
                 CUBIN_SAFE, counts);
    check_launch("a launch not reached past the bound", CUBIN_SAFE_STATUS_NOT_READY, CUBIN_SAFE_LAUNCH_BOUND + 1ULL,
                 CUBIN_SAFE_LAUNCH_TIMEOUT, counts);
    check_launch("a launch the part refused", 700, 0ULL, CUBIN_SAFE, counts);
    check_fault("a launch the part did not fault", 0, 0, CUBIN_SAFE, counts);
    check_fault("a launch the part stamped a critical error", 1, 0, CUBIN_SAFE_LAUNCH_FAULT, counts);
    check_fault("a launch the driver named an illegal address", 0, CUBIN_SAFE_STATUS_ILLEGAL_ADDRESS,
                CUBIN_SAFE_LAUNCH_FAULT, counts);
    check_fault("a launch the driver named an illegal instruction", 0, CUBIN_SAFE_STATUS_ILLEGAL_INSTRUCTION,
                CUBIN_SAFE_LAUNCH_FAULT, counts);
    check_fault("a launch the driver failed outright", 0, CUBIN_SAFE_STATUS_LAUNCH_FAILED, CUBIN_SAFE_LAUNCH_FAULT,
                counts);
    check_fault("a launch timed out is no fault", 0, CUBIN_SAFE_STATUS_LAUNCH_TIMEOUT, CUBIN_SAFE, counts);
}
