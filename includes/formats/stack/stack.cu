// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// stack.cu: a .stack crossed into the device. The host's reads of a .stack are stack.c
#include "../../platform/platform.h"
#include "../../platform/platform_device.h"
#include "memoria_operor/memoria_operor.h"
#include "stack.h"

extern "C" int stack_upload(const char *path, unsigned long long extent[4], unsigned short **device_lanes)
{
    unsigned int header[4] = {0u, 0u, 0u, 0u};
    PlatformFile *const stack = stack_open(path, header);
    for (unsigned int axis = 0u; axis < 4u; axis += 1u)
    {
        extent[axis] = header[axis];
    }
    const embed_word lanes = (embed_word)(extent[0] * extent[1] * extent[2] * extent[3]);
    // the volume ends with this call, once it crosses into the device: a cell of the temporary tier
    unsigned short *const volume = (unsigned short *)platform_cell_taken(
        (lanes + 1u) * EMBED_SIZEOF(unsigned short), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    *device_lanes = EMBED_NULL;
    const int ok = (stack != EMBED_NULL) && (volume != EMBED_NULL) &&
                   (platform_file_read_items(volume, EMBED_SIZEOF(unsigned short), lanes, stack) == lanes) &&
                   (platform_device_room_taken(lanes * EMBED_SIZEOF(unsigned short), platform_place_g_program_owner, 1,
                                               (void **)(device_lanes))) &&
                   (platform_device_crossed_into(*device_lanes, volume, lanes * EMBED_SIZEOF(unsigned short)));
    if (stack != EMBED_NULL)
    {
        platform_file_close(stack);
    }
    platform_cell_released(volume, platform_place_g_program_owner);
    return ok;
}
