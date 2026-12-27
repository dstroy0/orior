// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// entry_no_device.c: the device as a C program with no part of it sees it. Such a program, arto among them, links
// this file in place of entry_device.cu and the device's jobs. It reaches no device. The crystal's C pieces thus
// lift, lower and seal on the host. The jobs below exist so that the program links. A request for one errors, as
// obsignatio_many errors in a part with no CUDA toolchain, since the part lacks the resource
#include "entry_crystal.h"

int entry_on_device(void)
{
    return 0;
}

CompressionFloorsJob entry_compression_floors(void)
{
    return 0;
}

const CompressionFloorsSlots *entry_compression_slots(void)
{
    return EMBED_NULL;
}

int entry_device_room(unsigned long long bytes)
{
    (void)bytes;
    return 0;
}

unsigned long long entry_memory_budget(unsigned long long memory)
{
    return memory;
}

long tower_lift_job(const TowerLiftJobRequest *request)
{
    return ENGINE_CHECK(0, request, request->error, ENGINE_ERROR_RESOURCE) ? 0L : ENGINE_ERROR;
}

long tower_lower_job(const TowerLowerJobRequest *request)
{
    return ENGINE_CHECK(0, request, request->error, ENGINE_ERROR_RESOURCE) ? 0L : ENGINE_ERROR;
}

long obsignatio_lanes_job(const ObsignatioLanesJobRequest *request)
{
    return ENGINE_CHECK(0, request, request->error, ENGINE_ERROR_RESOURCE) ? 0L : OBSIGNATIO_ERROR;
}

long obsignatio_bits_job(const ObsignatioBitsJobRequest *request)
{
    return ENGINE_CHECK(0, request, request->error, ENGINE_ERROR_RESOURCE) ? 0L : OBSIGNATIO_ERROR;
}
