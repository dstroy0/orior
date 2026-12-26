// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_properties.h: the properties under the tree that a selection shows. The call works on its arguments alone
// and holds no state (skeleton_properties.c)
#ifndef R2D_SKELETON_PROPERTIES_H
#define R2D_SKELETON_PROPERTIES_H
#include "../../../includes/base/callback_cfg/callback_cfg.h"

// The properties under the tree, as the selection gives them: none, those of a path, those of the group Skins, and
// those of a `slot`. Then come Add to Skin and Remove of a bone or a constraint, and Duplicate of a skin. Set
// Parent of an attachment follows, those of a `boundingbox` and of a clip, and those of a bone. Last is Mesh of a
// region or of a mesh while no skin is active
#define R2D_SKELETON_PROPERTIES_NONE 0u
#define R2D_SKELETON_PROPERTIES_PATH 1u
#define R2D_SKELETON_PROPERTIES_SKINS 2u
#define R2D_SKELETON_PROPERTIES_SLOT 3u
#define R2D_SKELETON_PROPERTIES_LINK 4u
#define R2D_SKELETON_PROPERTIES_UNLINK 5u
#define R2D_SKELETON_PROPERTIES_SKIN 6u
#define R2D_SKELETON_PROPERTIES_ATTACHMENT 7u
#define R2D_SKELETON_PROPERTIES_BOUNDINGBOX 8u
#define R2D_SKELETON_PROPERTIES_CLIPPING 9u
#define R2D_SKELETON_PROPERTIES_BONE 10u
#define R2D_SKELETON_PROPERTIES_MESH 11u
#define R2D_SKELETON_PROPERTIES_EVENTS 12u
#define R2D_SKELETON_PROPERTIES_CONSTRAINTS 13u
// Clean Up and `Layered` of an animation
#define R2D_SKELETON_PROPERTIES_ANIMATION 14u
// New Animation of the group Animations
#define R2D_SKELETON_PROPERTIES_ANIMATIONS 15u
// Refresh and Browse of the groups Images and Audio, and New Event of a file under Audio
#define R2D_SKELETON_PROPERTIES_FILES 16u
#define R2D_SKELETON_PROPERTIES_SOUND 17u
// Set Parent of a file under Images, in setup mode
#define R2D_SKELETON_PROPERTIES_IMAGE 18u

typedef struct R2dSkeletonPropertiesCfg R2dSkeletonPropertiesCfg;

// The properties that the selection shows, one of R2D_SKELETON_PROPERTIES_*. The first thing of the selection that has
// properties gives them, in the order of the members of R2dSkeletonPropertiesCfg
unsigned int r2d_skeleton_properties_shown(const R2dSkeletonPropertiesCfg *args);

struct R2dSkeletonPropertiesCfg
{
    int setup;
    // The type of the selected attachment of the viewport, one of REDDO2D_ATTACHMENT_*. `shaped` is 0 for no
    // attachment, and for a mesh and a region, which show the properties of their row
    int shaped;
    unsigned int shape_type;
    // 1 for a picked folder, with the kind of its records, REDDO2D_TREE_*
    int foldered;
    unsigned int records;
    // the picked group, one of REDDO2D_TREE_SKINS and the places after it, REDDO2D_NONE for none
    unsigned int group;
    // 1 where the groups Images and Audio offer their buttons
    int files;
    // 1 for a picked file, 1 where it is a sound, and 1 where Set Parent takes it
    int filed;
    int sound;
    int parents_image;
    int event;
    int slot;
    // 1 while Add to Skin takes the picks, which hides the next four
    int adding;
    int animation;
    int skin;
    int parents;
    int meshed;
    // 1 where a skin is active, and 1 for a picked bone or constraint, with 1 where it stands under a skin
    int skinned;
    int linked;
    int under;
    int bone;
};

typedef struct
{
    unsigned int (*shown)(const R2dSkeletonPropertiesCfg *args);
} R2dSkeletonPropertiesNs;
EMBED_TABLE_LAYOUT(R2dSkeletonPropertiesNs, shown);
EMBED_TABLE_STORAGE R2dSkeletonPropertiesNs r2d_skeleton_properties EMBED_UNUSED = {
    .shown = r2d_skeleton_properties_shown,
};

#endif
