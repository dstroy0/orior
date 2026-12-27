// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// entry_device.cu: whether a program reaches a device. The engine and the device arto link this file with the
// device's jobs. A C program with no part of the device links entry_no_device.c in its place. The crystal's C pieces
// thus call the jobs only where the program holds them
#include "../../codecs/kcr/compression_floors.h"
#include "../../platform/platform.h"
#include "../../platform/platform_device.h"
#include "entry_crystal.h"

// The start of the device: 0 before it, 1 while a worker runs it, 2 when the program has the answer
#define ENTRY_DEVICE_UNSTARTED 0
#define ENTRY_DEVICE_STARTING 1
#define ENTRY_DEVICE_KNOWN 2

static PlatformWorker s_device_worker;
static int s_device_state;
// 1 where the start of the device took the pool of the device, else 0
static int s_device_reached;

// The start of the device on the worker: the driver, the context, the pool of the device and the staging region
static void entry_device_started(void *context)
{
    (void)context;
    s_device_reached = platform_device_storage_taken();
}

// 1 where the program reaches a device. A host with none lifts and lowers by the host's tower, which runs the device's
// step on the host. The first call waits for the worker that entry_memory_budget started. The answer then stays. A
// host with no device thus does not try again on each call. The engine calls it from one thread at a time
extern "C" int entry_on_device(void)
{
    if (s_device_state == ENTRY_DEVICE_STARTING)
    {
        platform_worker_joined(&s_device_worker);
        s_device_state = ENTRY_DEVICE_KNOWN;
    }
    if (s_device_state == ENTRY_DEVICE_UNSTARTED)
    {
        s_device_reached = platform_device_storage_taken();
        s_device_state = ENTRY_DEVICE_KNOWN;
    }
    return s_device_reached;
}

// the floors' job of the device where the program reaches one, else 0. The host's threads then code the floors
extern "C" CompressionFloorsJob entry_compression_floors(void)
{
    return (entry_on_device() != 0) ? compression_floors_job : 0;
}

extern "C" const CompressionFloorsSlots *entry_compression_slots(void)
{
    return (entry_on_device() != 0) ? compression_floors_slots() : EMBED_NULL;
}

extern "C" int entry_device_room(unsigned long long bytes)
{
    unsigned long long free_bytes = 0ULL;
    return (entry_on_device() != 0) && platform_device_free_read(&free_bytes) && (free_bytes >= bytes);
}

// The budget, and the pool of the device declared at it. A lift or a lower takes at most 12 bytes a lane on the device,
// under the ENTRY_TILE_LANE_BYTES of the budget. Thus a crystal that fits the budget fits the pool.
//
// The staging region of the device is a cell of the host pool, and -M bounds that pool. Thus a budget that the program
// names loses the staging region's bytes, and the crystals fit the host pool beside it. The budget loses them also
// where no device answers. The device then starts on a worker, and the program reads its source at the same time.
//
// The default host pool takes its pages only as the program touches them. A program that names no budget thus loses
// none. Its budget is that of the device where one answers, and so the device starts before the call returns
extern "C" unsigned long long entry_memory_budget(unsigned long long memory)
{
    const unsigned long long stage = platform_device_stage_held();
    const unsigned long long budget = (memory == 0ULL) ? (unsigned long long)PLATFORM_DEVICE_POOL_BYTES
                                      : (memory > (stage + ENTRY_TILE_LANE_BYTES)) ? (memory - stage)
                                                                                   : ENTRY_TILE_LANE_BYTES;
    // The start of the device takes the pool, and so the declaration comes first. A pool that already holds its
    // memory keeps it, and the first job then refuses a crystal past it
    (void)platform_device_pool_declared(budget);
    if (memory == 0ULL)
    {
        return (entry_on_device() != 0) ? budget : memory;
    }
    if ((s_device_state == ENTRY_DEVICE_UNSTARTED) &&
        (platform_worker_started(&s_device_worker, entry_device_started, EMBED_NULL) != 0))
    {
        s_device_state = ENTRY_DEVICE_STARTING;
    }
    return budget;
}
