// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_slot_color.c: the color of a `slot` and its changes that no key holds
#include "skeleton_slot_color.h"

// the channels of a color with no alpha
#define SLOT_CHANNELS 3u
#define SLOT_PARTS_BOTH (R2D_SKELETON_SLOT_COLOR_BIT | R2D_SKELETON_SLOT_ALPHA_BIT)

int r2d_skeleton_slot_color_held(const R2dSkeletonSlotColorCfg *args)
{
    unsigned int any = 0u;
    for (unsigned int slot = 0u; slot < REDDO2D_SLOTS; slot += 1u)
    {
        any |= args->changed_read[slot];
    }
    return any != 0u;
}

void r2d_skeleton_slot_color_keyed(const R2dSkeletonSlotColorCfg *args)
{
    for (unsigned int slot = 0u; slot < REDDO2D_SLOTS; slot += 1u)
    {
        args->changed[slot] &= ~(args->written ? args->keying[slot] : 0u);
        args->keying[slot] = 0u;
    }
}

void r2d_skeleton_slot_color_posed(const R2dSkeletonSlotColorCfg *args)
{
    for (unsigned int slot = 0u; slot < args->pose->skeleton->count.slots; slot += 1u)
    {
        Reddo2dPoseSlot *const own = &args->pose->slots[slot];
        const float *const change = args->changes_read[slot];
        const int color = (args->changed_read[slot] & R2D_SKELETON_SLOT_COLOR_BIT) != 0u;
        const int alpha = (args->changed_read[slot] & R2D_SKELETON_SLOT_ALPHA_BIT) != 0u;
        for (unsigned int channel = 0u; channel < SLOT_CHANNELS; channel += 1u)
        {
            own->color[channel] = color ? change[channel] : own->color[channel];
            own->dark[channel] = color ? change[R2D_SKELETON_SLOT_LIGHTS + channel] : own->dark[channel];
        }
        own->color[SLOT_CHANNELS] = alpha ? change[SLOT_CHANNELS] : own->color[SLOT_CHANNELS];
    }
}

void r2d_skeleton_slot_color_put(const R2dSkeletonSlotColorCfg *args)
{
    const int color = (args->parts & R2D_SKELETON_SLOT_COLOR_BIT) != 0u;
    const int alpha = (args->parts & R2D_SKELETON_SLOT_ALPHA_BIT) != 0u;
    float *const change = args->change;
    for (unsigned int channel = 0u; channel < SLOT_CHANNELS; channel += 1u)
    {
        // a byte fits a float
        const float light = (float)((args->color >> (24u - (8u * channel))) & 0xffu) / 255.0f;
        const float dark = (float)((args->dark >> (16u - (8u * channel))) & 0xffu) / 255.0f;
        change[channel] = color ? light : change[channel];
        change[R2D_SKELETON_SLOT_LIGHTS + channel] = color ? dark : change[R2D_SKELETON_SLOT_LIGHTS + channel];
    }
    // a byte fits a float
    change[SLOT_CHANNELS] = alpha ? ((float)(args->color & 0xffu) / 255.0f) : change[SLOT_CHANNELS];
}

unsigned int r2d_skeleton_slot_color_parts(const R2dSkeletonSlotColorCfg *args)
{
    const unsigned int turned = args->color ^ args->other;
    return (((turned >> 8u) != 0u) ? R2D_SKELETON_SLOT_COLOR_BIT : 0u) |
           (((turned & 0xffu) != 0u) ? R2D_SKELETON_SLOT_ALPHA_BIT : 0u);
}

unsigned int r2d_skeleton_slot_color_mixed(const R2dSkeletonSlotColorCfg *args)
{
    const unsigned int mask = (((args->parts & R2D_SKELETON_SLOT_COLOR_BIT) != 0u) ? 0xffffff00u : 0u) |
                              (((args->parts & R2D_SKELETON_SLOT_ALPHA_BIT) != 0u) ? 0xffu : 0u);
    return (args->other & ~mask) | (args->color & mask);
}

unsigned int r2d_skeleton_slot_color_state(const R2dSkeletonSlotColorCfg *args)
{
    const int keyed = args->whole || (args->separate && args->own);
    const unsigned int changed = args->parts & (args->separate ? (1u << args->part) : SLOT_PARTS_BOTH);
    const unsigned int held = keyed ? R2D_SKELETON_EDITOR_KEY_KEYED : R2D_SKELETON_EDITOR_KEY_NONE;
    return (changed != 0u) ? R2D_SKELETON_EDITOR_KEY_CHANGED : held;
}
