// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// platform_device_defaults.c: the defaults of the device's settings that a program may define, which
// platform_device.cu reads (platform_device.h). Each is a weak call of C, and a program's own call replaces it
#include "embed_types.h"

// the nanoseconds of a wait for the device that the program declares: 0, which reads as PLATFORM_DEVICE_WAIT_NS
EMBED_WEAK_DEFAULT(device_wait_ns)
EMBED_WEAK unsigned long long EMBED_WEAK_NAME(device_wait_ns)(void)
{
    return 0ULL;
}

// the bytes of the pool of the device where the program declares none: 0, which reads as PLATFORM_DEVICE_POOL_BYTES
EMBED_WEAK_DEFAULT(device_pool_bytes)
EMBED_WEAK unsigned long long EMBED_WEAK_NAME(device_pool_bytes)(void)
{
    return 0ULL;
}

// the bytes of the stack of each device thread where the program declares none: 0, which reads as
// PLATFORM_DEVICE_STACK_BYTES
EMBED_WEAK_DEFAULT(device_stack_bytes)
EMBED_WEAK unsigned long long EMBED_WEAK_NAME(device_stack_bytes)(void)
{
    return 0ULL;
}
