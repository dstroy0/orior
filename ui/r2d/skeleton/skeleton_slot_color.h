// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_slot_color.h: the color of a `slot` and its changes that no key holds. A color has two parts, its red, green
// and blue, and its alpha. The dark color of Tint Black goes with the first part. The calls hold no state
// (skeleton_slot_color.c)
#ifndef R2D_SKELETON_SLOT_COLOR_H
#define R2D_SKELETON_SLOT_COLOR_H
#include "../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../includes/reddo/reddo2d/pose.h"
#include "skeleton_key_put.h"
#include "skeleton_key_state.h"

// the channels of a color with its alpha, before those of its dark color
#define R2D_SKELETON_SLOT_LIGHTS 4u
// the bits of the two parts of a color
#define R2D_SKELETON_SLOT_COLOR_BIT (1u << R2D_SKELETON_SLOT_COLOR)
#define R2D_SKELETON_SLOT_ALPHA_BIT (1u << R2D_SKELETON_SLOT_ALPHA)

typedef struct R2dSkeletonSlotColorCfg R2dSkeletonSlotColorCfg;

// 1 where a `slot` of the REDDO2D_SLOTS at `changed_read` has a change
int r2d_skeleton_slot_color_held(const R2dSkeletonSlotColorCfg *args);
// The end of a put of keys. The bits at `keying` go out of `changed` where `written` is 1, and each of them empties
void r2d_skeleton_slot_color_keyed(const R2dSkeletonSlotColorCfg *args);
// each change of `changes_read` whose part has a bit in `changed_read` put on its `slot` in `pose`
void r2d_skeleton_slot_color_posed(const R2dSkeletonSlotColorCfg *args);
// The parts `parts` of the color `color`, 0xRRGGBBAA, and of the dark color `dark`, 0xRRGGBB, into the channels at
// `change`, from 0 to 1 each. The other channels stay
void r2d_skeleton_slot_color_put(const R2dSkeletonSlotColorCfg *args);
// the bits of the parts in which the colors `color` and `other` differ
unsigned int r2d_skeleton_slot_color_parts(const R2dSkeletonSlotColorCfg *args);
// the color `other` with the parts `parts` of the color `color`
unsigned int r2d_skeleton_slot_color_mixed(const R2dSkeletonSlotColorCfg *args);
// The state of the key button of the part `part`, one of R2D_SKELETON_EDITOR_KEY_*. `parts` has the changed parts. The
// frame on show has a key of both parts where `whole` is 1, and one of the part alone where `own` is 1. With `separate`
// at 0, the two parts have one button
unsigned int r2d_skeleton_slot_color_state(const R2dSkeletonSlotColorCfg *args);

struct R2dSkeletonSlotColorCfg
{
    unsigned int *changed;
    unsigned int *keying;
    const unsigned int *changed_read;
    const float (*changes_read)[R2D_SKELETON_SLOT_CHANNELS];
    float *change;
    int written;
    Reddo2dPose *pose;
    unsigned int parts;
    unsigned int color;
    unsigned int other;
    unsigned int dark;
    unsigned int part;
    int separate;
    int whole;
    int own;
};

typedef struct
{
    int (*held)(const R2dSkeletonSlotColorCfg *args);
    void (*keyed)(const R2dSkeletonSlotColorCfg *args);
    void (*posed)(const R2dSkeletonSlotColorCfg *args);
    void (*put)(const R2dSkeletonSlotColorCfg *args);
    unsigned int (*parts)(const R2dSkeletonSlotColorCfg *args);
    unsigned int (*mixed)(const R2dSkeletonSlotColorCfg *args);
    unsigned int (*state)(const R2dSkeletonSlotColorCfg *args);
} R2dSkeletonSlotColorNs;
EMBED_TABLE_LAYOUT(R2dSkeletonSlotColorNs, held, keyed, posed, put, parts, mixed, state);
EMBED_TABLE_STORAGE R2dSkeletonSlotColorNs r2d_skeleton_slot_color EMBED_UNUSED = {
    .held = r2d_skeleton_slot_color_held,
    .keyed = r2d_skeleton_slot_color_keyed,
    .posed = r2d_skeleton_slot_color_posed,
    .put = r2d_skeleton_slot_color_put,
    .parts = r2d_skeleton_slot_color_parts,
    .mixed = r2d_skeleton_slot_color_mixed,
    .state = r2d_skeleton_slot_color_state,
};

#endif
