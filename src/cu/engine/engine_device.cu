// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// engine_device.cu: whether the engine reaches a device. The engine links this file with the device's jobs. A C
// program with no part of the device links engine_no_device.c in its place. The crystal's C pieces thus call the
// jobs only where the program holds them
#include "../../../includes/platform/platform_device.h"
#include "engine_crystal.h"

// 1 where the program reaches a device. A host with none lifts and lowers by the host's tower, which runs the device's
// step on the host
extern "C" int entry_on_device(void)
{
    int count = 0;
    return (platform_device_counted(&count) != 0) && (count > 0);
}
