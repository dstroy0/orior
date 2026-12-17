// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cycle_sweep.cu: the key sweep's kernels
#include "cycle_internal.h"

unsigned long long cycle_reflect(long long position, long long length)
{
    if ((position >= 0LL) && (position < length))
    {
        return (unsigned long long)position;
    }
    if ((position < 0LL) && (position >= -length))
    {
        return (unsigned long long)(-1LL - position);
    }
    if ((position >= length) && (position < (2LL * length)))
    {
        return (unsigned long long)((2LL * length) - 1LL - position);
    }
    const long long period = 2LL * length;
    long long folded = position % period;
    if (folded < 0LL)
    {
        folded += period;
    }
    if (folded >= length)
    {
        folded = period - 1LL - folded;
    }
    return (unsigned long long)folded;
}
