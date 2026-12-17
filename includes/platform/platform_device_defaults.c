// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// platform_device_defaults.c: the defaults of the device's settings that a program may define, which
// platform_device.cu reads (platform_device.h). They stand in a unit of C. Under GCC, EMBED_WEAK_ZERO makes each a
// common symbol of C, and a program's own definition replaces it. In C++ it is a weak const. The compiler folds that
// default into each read after it in its unit, and the read never sees the program's definition
#include "embed_types.h"

// the nanoseconds of a wait for the device that the program declares: 0, which reads as PLATFORM_DEVICE_WAIT_NS
EMBED_WEAK_ZERO(const unsigned long long, g_device_wait_ns)

// the bytes of the pool of the device where the program declares none: 0, which reads as PLATFORM_DEVICE_POOL_BYTES
EMBED_WEAK_ZERO(const unsigned long long, g_device_pool_bytes)

// the bytes of the stack of each device thread where the program declares none: 0, which reads as
// PLATFORM_DEVICE_STACK_BYTES
EMBED_WEAK_ZERO(const unsigned long long, g_device_stack_bytes)
