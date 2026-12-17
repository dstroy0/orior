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

// The budget, and the pool of the device declared at it. A lift or a lower takes at most 12 bytes a lane on the device,
// under the ENTRY_TILE_LANE_BYTES of the budget. Thus a crystal that fits the budget fits the pool.
//
// The staging region of the device is a cell of the host pool, and -M bounds that pool. Thus a budget that the program
// names loses the staging region's bytes, and the crystals fit the host pool beside it. The default host pool takes
// its pages only as the program touches them. A program that names no budget thus loses none
extern "C" unsigned long long entry_memory_budget(unsigned long long memory)
{
    const unsigned long long stage = platform_device_stage_held();
    const unsigned long long budget =
        (memory == 0ULL)                              ? (unsigned long long)PLATFORM_DEVICE_POOL_BYTES
        : (memory > (stage + ENTRY_TILE_LANE_BYTES)) ? (memory - stage)
                                                      : ENTRY_TILE_LANE_BYTES;
    // The count of the devices takes the pool, and so the declaration comes first. A pool that already holds its
    // memory keeps it, and the first job then refuses a crystal past it
    (void)platform_device_pool_declared(budget);
    return (entry_on_device() != 0) ? budget : memory;
}
