// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_properties.c: the properties under the tree that a selection shows
#include "skeleton_properties.h"

#include "../../../includes/reddo/reddo2d/skeleton.h"
#include "../../../includes/reddo/reddo2d/tree.h"

// the properties of an attachment with vertices that the viewport selects
static unsigned int properties_shaped(unsigned int type)
{
    const unsigned int polygon =
        (type == REDDO2D_ATTACHMENT_CLIPPING) ? R2D_SKELETON_PROPERTIES_CLIPPING : R2D_SKELETON_PROPERTIES_BOUNDINGBOX;
    return (type == REDDO2D_ATTACHMENT_PATH) ? R2D_SKELETON_PROPERTIES_PATH : polygon;
}

// the properties of a folder of the records `records`, which takes the new records of its group
static unsigned int properties_foldered(unsigned int records, int setup)
{
    static const unsigned int s_folders[REDDO2D_TREE_KINDS] = {[REDDO2D_TREE_SKIN] = R2D_SKELETON_PROPERTIES_SKINS,
                                                               [REDDO2D_TREE_EVENT] = R2D_SKELETON_PROPERTIES_EVENTS,
                                                               [REDDO2D_TREE_ANIMATION] =
                                                                   R2D_SKELETON_PROPERTIES_ANIMATIONS};
    // Reset of a folder of constraints is an edit of setup mode
    return ((records == REDDO2D_TREE_CONSTRAINT) && setup) ? R2D_SKELETON_PROPERTIES_CONSTRAINTS
                                                           : s_folders[records % REDDO2D_TREE_KINDS];
}

// The properties of the group `group` into `shown_out`. 1, or 0 for a group that has none of its own
static int properties_grouped(unsigned int group, int setup, unsigned int *shown_out)
{
    switch (group)
    {
    case REDDO2D_TREE_SKINS:
        *shown_out = R2D_SKELETON_PROPERTIES_SKINS;
        return 1;
    case REDDO2D_TREE_EVENTS:
        *shown_out = R2D_SKELETON_PROPERTIES_EVENTS;
        return 1;
    case REDDO2D_TREE_ANIMATIONS:
        *shown_out = R2D_SKELETON_PROPERTIES_ANIMATIONS;
        return 1;
    case REDDO2D_TREE_CONSTRAINTS:
        *shown_out = setup ? R2D_SKELETON_PROPERTIES_CONSTRAINTS : R2D_SKELETON_PROPERTIES_NONE;
        return 1;
    default:
        return 0;
    }
}

// the properties of a picked bone, `slot`, skin, constraint, animation or attachment
static unsigned int properties_picked(const R2dSkeletonPropertiesCfg *args)
{
    if (args->event)
    {
        return R2D_SKELETON_PROPERTIES_NONE;
    }
    if (args->slot)
    {
        return R2D_SKELETON_PROPERTIES_SLOT;
    }
    if (!args->adding && args->animation)
    {
        return R2D_SKELETON_PROPERTIES_ANIMATION;
    }
    if (!args->adding && args->skin)
    {
        return R2D_SKELETON_PROPERTIES_SKIN;
    }
    if (!args->adding && args->parents)
    {
        return R2D_SKELETON_PROPERTIES_ATTACHMENT;
    }
    if (!args->adding && args->meshed)
    {
        return R2D_SKELETON_PROPERTIES_MESH;
    }
    // Add to Skin takes the active skin, and Remove the skins of the rows of the pick
    if (args->skinned && (args->adding || (args->linked && !args->under)))
    {
        return R2D_SKELETON_PROPERTIES_LINK;
    }
    if (args->linked && args->under)
    {
        return R2D_SKELETON_PROPERTIES_UNLINK;
    }
    return args->bone ? R2D_SKELETON_PROPERTIES_BONE : R2D_SKELETON_PROPERTIES_NONE;
}

unsigned int r2d_skeleton_properties_shown(const R2dSkeletonPropertiesCfg *args)
{
    unsigned int shown = R2D_SKELETON_PROPERTIES_NONE;
    if (args->shaped)
    {
        return properties_shaped(args->shape_type);
    }
    if (args->foldered)
    {
        return properties_foldered(args->records, args->setup);
    }
    if (properties_grouped(args->group, args->setup, &shown))
    {
        return shown;
    }
    if (args->files)
    {
        return R2D_SKELETON_PROPERTIES_FILES;
    }
    if (args->filed)
    {
        shown = args->parents_image ? R2D_SKELETON_PROPERTIES_IMAGE : R2D_SKELETON_PROPERTIES_NONE;
        return args->sound ? R2D_SKELETON_PROPERTIES_SOUND : shown;
    }
    return properties_picked(args);
}
