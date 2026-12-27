// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_row.c: the words and the item of a row of the Dopesheet and of the Graph
#include "dopesheet_row.h"

#include "tree.h"

// the words of the timelines, in the order of REDDO2D_TIMELINE_*
static const char *const s_words[REDDO2D_TIMELINE_EVENT + 1u] = {
    [REDDO2D_TIMELINE_ROTATE] = "Rotate",
    [REDDO2D_TIMELINE_TRANSLATE] = "Translate",
    [REDDO2D_TIMELINE_TRANSLATE_X] = "Translate X",
    [REDDO2D_TIMELINE_TRANSLATE_Y] = "Translate Y",
    [REDDO2D_TIMELINE_SCALE] = "Scale",
    [REDDO2D_TIMELINE_SCALE_X] = "Scale X",
    [REDDO2D_TIMELINE_SCALE_Y] = "Scale Y",
    [REDDO2D_TIMELINE_SHEAR] = "Shear",
    [REDDO2D_TIMELINE_SHEAR_X] = "Shear X",
    [REDDO2D_TIMELINE_SHEAR_Y] = "Shear Y",
    [REDDO2D_TIMELINE_INHERIT] = "Inherit",
    [REDDO2D_TIMELINE_ATTACHMENT] = "Attach",
    [REDDO2D_TIMELINE_RGBA] = "RGBA",
    [REDDO2D_TIMELINE_RGB] = "RGB",
    [REDDO2D_TIMELINE_ALPHA] = "Alpha",
    [REDDO2D_TIMELINE_RGBA2] = "RGBA",
    [REDDO2D_TIMELINE_RGB2] = "RGB",
    [REDDO2D_TIMELINE_DRAWORDER] = "Draw Order",
    [REDDO2D_TIMELINE_MIX] = "Mix",
    [REDDO2D_TIMELINE_POSITION] = "Position",
    [REDDO2D_TIMELINE_SPACING] = "Spacing",
    [REDDO2D_TIMELINE_INERTIA] = "Inertia",
    [REDDO2D_TIMELINE_STRENGTH] = "Strength",
    [REDDO2D_TIMELINE_DAMPING] = "Damping",
    [REDDO2D_TIMELINE_MASS] = "Mass",
    [REDDO2D_TIMELINE_WIND] = "Wind",
    [REDDO2D_TIMELINE_GRAVITY] = "Gravity",
    [REDDO2D_TIMELINE_RESET] = "Reset",
    [REDDO2D_TIMELINE_TIME] = "Frame",
    [REDDO2D_TIMELINE_DEFORM] = "Deform",
    [REDDO2D_TIMELINE_SEQUENCE] = "Sequence",
    [REDDO2D_TIMELINE_EVENT] = "Event",
};

// the words of the mix of each kind of constraint, in the order of REDDO2D_CONSTRAINT_*
static const char *const s_mix_words[REDDO2D_CONSTRAINT_KINDS] = {"IK", "Transform", "Mix", "Mix", "Mix"};
_Static_assert((REDDO2D_CONSTRAINT_IK == 0u) && (REDDO2D_CONSTRAINT_TRANSFORM == 1u) &&
                   (REDDO2D_CONSTRAINT_PATH == 2u) && (REDDO2D_CONSTRAINT_PHYSICS == 3u) &&
                   (REDDO2D_CONSTRAINT_SLIDER == 4u),
               "the words of the mix keep the order of the kinds of constraint");

// the word of the timeline of the row `row`
static const char *row_word(const Reddo2dSkeleton *skeleton, const Reddo2dDopesheetRow *row)
{
    const unsigned int index = REDDO2D_SKELETON_INDEX(row->target);
    if ((row->timeline == REDDO2D_TIMELINE_MIX) && (index < skeleton->count.constraints))
    {
        // the read gives each constraint a kind of the table
        return s_mix_words[skeleton->constraints[index].kind];
    }
    return (row->timeline <= REDDO2D_TIMELINE_EVENT) ? s_words[row->timeline] : "";
}

// the kinds of the tree for the kinds of the table of names, each record of its own kind
static const unsigned int s_tree_kinds[REDDO2D_SKELETON_EVENT + 1u] = {
    REDDO2D_TREE_BONE, REDDO2D_TREE_BONE, REDDO2D_TREE_SLOT, REDDO2D_TREE_CONSTRAINT, REDDO2D_TREE_EVENT};

unsigned int reddo2d_dopesheet_row_owner(const Reddo2dDopesheetRowCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const unsigned int target = args->target;
    const unsigned int kind = REDDO2D_SKELETON_KIND(target);
    const unsigned int index = REDDO2D_SKELETON_INDEX(target);
    if ((kind == REDDO2D_SKELETON_SLOT) && (index < skeleton->count.slots))
    {
        return REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, skeleton->slots[index].bone);
    }
    if ((kind == REDDO2D_SKELETON_CONSTRAINT) && (index < skeleton->count.constraints) &&
        (skeleton->constraints[index].links != 0u))
    {
        return skeleton->links[skeleton->constraints[index].first_link];
    }
    return target;
}

unsigned int reddo2d_dopesheet_row_attachment(const Reddo2dDopesheetRowCfg *args)
{
    const Reddo2dKey *const key = args->key_read;
    return REDDO2D_TIMELINE_ATTACHED(key->timeline)
               ? EMBED_CALL(reddo2d_skeleton.attachment, Reddo2dSkeletonCfg, .skeleton_read = args->skeleton_read,
                            .skin = key->skin, .slot = REDDO2D_SKELETON_INDEX(key->target), .name = key->name)
               : REDDO2D_NONE;
}

// the attachment of the row `row`, NULL for a row that is of none
static const Reddo2dAttachment *row_attachment(const Reddo2dSkeleton *skeleton, const Reddo2dDopesheetRow *row)
{
    const int attached = (row->kind == REDDO2D_DOPESHEET_TIMELINE) && REDDO2D_TIMELINE_ATTACHED(row->timeline) &&
                         (row->attachment < skeleton->count.attachments);
    return attached ? &skeleton->attachments[row->attachment] : NULL;
}

// the name of the record at `target`, without its parents
static const char *row_item(const Reddo2dSkeleton *skeleton, unsigned int target)
{
    const unsigned int kind = REDDO2D_SKELETON_KIND(target);
    if (kind > REDDO2D_SKELETON_EVENT)
    {
        return s_words[REDDO2D_TIMELINE_DRAWORDER];
    }
    const Reddo2dTreeRow tree = {.kind = s_tree_kinds[kind], .place = REDDO2D_SKELETON_INDEX(target)};
    return EMBED_CALL(reddo2d_tree.name, Reddo2dTreeCfg, .skeleton_read = skeleton, .row = &tree);
}

void reddo2d_dopesheet_row_named(const Reddo2dDopesheetRowCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dDopesheetRow *const row = args->row;
    if (row->kind != REDDO2D_DOPESHEET_TIMELINE)
    {
        (void)mmgr_line_put(args->out, (row->kind == REDDO2D_DOPESHEET_OVERVIEW)
                                           ? skeleton->animations[args->animation].name
                                           : row_item(skeleton, row->target));
        return;
    }
    (void)mmgr_line_put(args->out, row_word(skeleton, row));
    if ((args->part != NULL) && (args->part[0] != '\0'))
    {
        (void)mmgr_line_put(args->out, " ");
        (void)mmgr_line_put(args->out, args->part);
    }
    if (REDDO2D_SKELETON_KIND(row->target) != REDDO2D_SKELETON_BONE)
    {
        (void)mmgr_line_put(args->out, ": ");
        (void)mmgr_line_put(args->out, row_item(skeleton, row->target));
    }
    const Reddo2dAttachment *const attachment = row_attachment(skeleton, row);
    if (attachment != NULL)
    {
        (void)mmgr_line_put(args->out, ": ");
        (void)mmgr_line_put(args->out, attachment->name);
    }
}

void reddo2d_dopesheet_row_whole(const Reddo2dDopesheetRowCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dDopesheetRow *const row = args->row;
    const unsigned int index = REDDO2D_SKELETON_INDEX(row->target);
    if (row->kind == REDDO2D_DOPESHEET_OVERVIEW)
    {
        return;
    }
    switch (REDDO2D_SKELETON_KIND(row->target))
    {
    case REDDO2D_SKELETON_BONE:
        (void)mmgr_line_put(args->out, skeleton->bones[index].name);
        break;
    case REDDO2D_SKELETON_SLOT:
        (void)mmgr_line_put(args->out, skeleton->slots[index].name);
        break;
    case REDDO2D_SKELETON_CONSTRAINT:
        (void)mmgr_line_put(args->out, skeleton->constraints[index].name);
        break;
    case REDDO2D_SKELETON_EVENT:
        (void)mmgr_line_put(args->out, skeleton->events[index].name);
        break;
    default:
        (void)mmgr_line_put(args->out, s_words[REDDO2D_TIMELINE_DRAWORDER]);
        break;
    }
    const Reddo2dAttachment *const attachment = row_attachment(skeleton, row);
    if (attachment != NULL)
    {
        (void)mmgr_line_put(args->out, " ");
        (void)mmgr_line_put(args->out, attachment->name);
        (void)mmgr_line_put(args->out, " ");
        (void)mmgr_line_put(args->out, skeleton->skins[attachment->skin].name);
    }
}

unsigned int reddo2d_dopesheet_row_line(const Reddo2dDopesheetRowCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dDopesheetRow *const row = args->row;
    const unsigned int index = REDDO2D_SKELETON_INDEX(row->target);
    const Reddo2dAttachment *const attachment = row_attachment(skeleton, row);
    if (attachment != NULL)
    {
        return attachment->line;
    }
    if (row->kind == REDDO2D_DOPESHEET_OVERVIEW)
    {
        return row->line;
    }
    switch (REDDO2D_SKELETON_KIND(row->target))
    {
    case REDDO2D_SKELETON_BONE:
        return skeleton->bones[index].line;
    case REDDO2D_SKELETON_SLOT:
        return skeleton->slots[index].line;
    case REDDO2D_SKELETON_CONSTRAINT:
        return skeleton->constraints[index].line;
    case REDDO2D_SKELETON_EVENT:
        return skeleton->events[index].line;
    default:
        return 0u;
    }
}
