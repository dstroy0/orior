// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_choose.c: the press that gives a constraint its target or a bone
#include "skeleton_choose.h"

#include "../../../includes/platform/platform.h"
#include "../../../includes/reddo/reddo2d/edit.h"
#include "../../../includes/reddo/reddo2d/skeleton_line.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"

// the bytes of a new constraint or of a new bone past its names
#define CHOOSE_ADDS 256u

// The bone whose statement is at the line `line`, or the `slot` of it where `slots` is 1. An attachment gives its
// `slot`. REDDO2D_NONE for none
static unsigned int choose_line_found(const Reddo2dSkeleton *skeleton, unsigned int line, int slots)
{
    const unsigned int attachment =
        slots ? EMBED_CALL(reddo2d_skeleton_line.found, Reddo2dSkeletonLineCfg, .skeleton_read = skeleton,
                           .kind = REDDO2D_LINE_ATTACHMENT, .line = line)
              : REDDO2D_NONE;
    return (attachment != REDDO2D_NONE)
               ? skeleton->attachments[attachment].slot
               : EMBED_CALL(reddo2d_skeleton_line.found, Reddo2dSkeletonLineCfg, .skeleton_read = skeleton,
                            .kind = slots ? REDDO2D_SKELETON_SLOT : REDDO2D_SKELETON_BONE, .line = line);
}

// the constraint of the read into it, with its bones and its target. 1, or 0 where it is not there
static int choose_constraint_read(const Reddo2dSkeleton *skeleton, R2dSkeletonChooseRead *read)
{
    const unsigned int at = read->constraint;
    if (at >= skeleton->count.constraints)
    {
        return 0;
    }
    const Reddo2dConstraint *const constraint = &skeleton->constraints[at];
    read->kind = constraint->kind;
    read->count = constraint->links;
    read->target =
        (constraint->kind == REDDO2D_CONSTRAINT_PHYSICS) ? REDDO2D_NONE : REDDO2D_SKELETON_INDEX(constraint->target);
    for (unsigned int link = 0u; (link < constraint->links) && (link < REDDO2D_BONES); link += 1u)
    {
        read->bones[link] = REDDO2D_SKELETON_INDEX(skeleton->links[constraint->first_link + link]);
    }
    return constraint->links <= REDDO2D_BONES;
}

// the names of the list as the bones of the read. 1, or 0 where one of them is not there
static int choose_names_read(const Reddo2dSkeleton *skeleton, R2dSkeletonChooseRead *read)
{
    read->count = read->list->count;
    int found = 1;
    for (unsigned int at = 0u; at < read->list->count; at += 1u)
    {
        read->bones[at] = EMBED_CALL(reddo2d_skeleton_line.named, Reddo2dSkeletonLineCfg, .skeleton_read = skeleton,
                                     .kind = REDDO2D_SKELETON_BONE, .name = read->list->names[at]);
        found = found && (read->bones[at] != REDDO2D_NONE);
    }
    return found;
}

// the bone `bone` put at the end of the list of the names, or taken out of it
static void choose_name_turned(const Reddo2dSkeleton *skeleton, const R2dSkeletonChooseRead *read, unsigned int bone)
{
    const char *const name = skeleton->bones[bone].name;
    unsigned int at = 0u;
    while ((at < read->list->count) && !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = read->list->names[at],
                                                   .other = name, .cap = REDDO2D_CHAIN_BYTES))
    {
        at += 1u;
    }
    if (at == read->list->count)
    {
        if (at < REDDO2D_BONES)
        {
            EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = read->list->names[at], .src = name,
                       .cap = REDDO2D_CHAIN_BYTES);
            read->list->count += 1u;
        }
        return;
    }
    // the names after it keep their order, and move down by one
    EMBED_CALL(memor.move_down, MemoriaCfg, .dst = read->list->names[at], .src = read->list->names[at + 1u],
               .bytes = (embed_word)(read->list->count - at - 1u) * REDDO2D_CHAIN_BYTES);
    read->list->count -= 1u;
}

// The bone, the `slot` or the animation of the press put into the read, by the mode. 1 where the constraint can take it
static int choose_pressed(const Reddo2dSkeleton *skeleton, R2dSkeletonChooseRead *read)
{
    const int slots = (read->kind == REDDO2D_CONSTRAINT_PATH) &&
                      ((read->mode == R2D_SKELETON_CHOOSE_NEW) || (read->mode == R2D_SKELETON_CHOOSE_TARGET));
    const int slider = read->kind == REDDO2D_CONSTRAINT_SLIDER;
    const int animations =
        slider && ((read->mode == R2D_SKELETON_CHOOSE_NEW) || (read->mode == R2D_SKELETON_CHOOSE_TARGET));
    const unsigned int found =
        animations ? EMBED_CALL(reddo2d_skeleton_line.found, Reddo2dSkeletonLineCfg, .skeleton_read = skeleton,
                                .kind = REDDO2D_SKELETON_ANIMATION, .line = read->line)
                   : choose_line_found(skeleton, read->line, slots);
    if (read->mode == R2D_SKELETON_CHOOSE_CLEARED)
    {
        // a slider clears its one bone, and an ik its second bone
        read->count = slider ? 0u : 1u;
        return 1;
    }
    if (found == REDDO2D_NONE)
    {
        return 0;
    }
    if ((read->mode == R2D_SKELETON_CHOOSE_NEW) || (read->mode == R2D_SKELETON_CHOOSE_TARGET))
    {
        read->target = found;
        return 1;
    }
    if (read->mode == R2D_SKELETON_CHOOSE_CHILD)
    {
        read->bones[1] = found;
        read->count = 2u;
        return 1;
    }
    if ((read->kind == REDDO2D_CONSTRAINT_TRANSFORM) || (read->kind == REDDO2D_CONSTRAINT_PATH))
    {
        choose_name_turned(skeleton, read, found);
        return choose_names_read(skeleton, read);
    }
    // a parent of another chain takes the child out
    const int pair = (read->count == 2u) && (skeleton->bones[read->bones[1]].parent == found);
    read->bones[0] = found;
    read->count = pair ? 2u : 1u;
    return 1;
}

// 1 where the press makes a new target: in empty space, or on a constrained bone of an ik. The place of the read then
// is the place of the new bone
static int choose_grown(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose, R2dSkeletonChooseRead *read)
{
    const int targets = (read->mode == R2D_SKELETON_CHOOSE_NEW) || (read->mode == R2D_SKELETON_CHOOSE_TARGET);
    if (!targets || (read->kind == REDDO2D_CONSTRAINT_PATH) || (read->kind == REDDO2D_CONSTRAINT_SLIDER))
    {
        return 0;
    }
    if (read->line == 0u)
    {
        return read->placed;
    }
    const unsigned int bone = choose_line_found(skeleton, read->line, 0);
    int own = 0;
    for (unsigned int at = 0u; at < read->count; at += 1u)
    {
        own |= read->bones[at] == bone;
    }
    if (!own || (read->kind != REDDO2D_CONSTRAINT_IK))
    {
        return 0;
    }
    const Reddo2dPoseBone *const posed = &pose->bones[bone];
    read->x = posed->world_x + (posed->a * posed->local.length);
    read->y = posed->world_y + (posed->c * posed->local.length);
    return 1;
}

// the run of the new target under the root of the first bone
static void choose_bone_put(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose, R2dSkeletonChooseRead *read)
{
    unsigned int root = read->bones[0];
    while (skeleton->bones[root].parent != REDDO2D_NONE)
    {
        root = skeleton->bones[root].parent;
    }
    const embed_word room = REDDO2D_CHAIN_BYTES + CHOOSE_ADDS;
    // a constrained root has no bone over it that the target can go under
    read->run.cell =
        (root != read->bones[0]) ? g_platform_guard->temporary_buf_alloc(room, read->run.owner) : EMBED_NULL;
    if (read->run.cell == EMBED_NULL)
    {
        return;
    }
    VerbaLinea out = mmgr_line_over(read->run.cell, room);
    unsigned int places[2] = {0u, 0u};
    unsigned int line = 0u;
    const int made =
        EMBED_CALL(reddo2d_edit_bone.made, Reddo2dEditCfg, .skeleton_read = skeleton, .pose_read = pose, .bone = root,
                   .x = read->x, .y = read->y, .text = read->run.text,
                   // a text under REDDO2D_FILE_BYTES fits an unsigned int
                   .length = (unsigned int)read->run.length, .out = &out, .places_out = places, .lines_out = &line);
    EMBED_CALL(r2d_skeleton_run.made, R2dSkeletonRunCfg, .run = &read->run, .places_read = places, .bytes = out.at,
               .line = made ? line : 0u);
    read->grows = made;
}

// the start of the line `line` from 1 in the text of the run, and its end without the line break into `end_out`
static const char *choose_line_cut(const R2dSkeletonChooseRead *read, unsigned int line, const char **end_out)
{
    const char *const stop = read->run.text + read->run.length;
    const char *const from = EMBED_CALL(reddo2d_skeleton_line.passed, Reddo2dSkeletonLineCfg, .text = read->run.text,
                                        .end = stop, .lines = (unsigned long long)line - 1ULL);
    *end_out = EMBED_CALL(reddo2d_skeleton_line.stop, Reddo2dSkeletonLineCfg, .text = from, .end = stop);
    return from;
}

// the run of the statement of the constraint: a new one, or the one of the properties with its new names
static void choose_statement_put(const Reddo2dSkeleton *skeleton, R2dSkeletonChooseRead *read)
{
    const int news = read->mode == R2D_SKELETON_CHOOSE_NEW;
    const unsigned int line = news ? 0u : skeleton->constraints[read->constraint].line;
    const char *end = EMBED_NULL;
    const char *const from = news ? read->run.text : choose_line_cut(read, line, &end);
    if (from == EMBED_NULL)
    {
        return;
    }
    const embed_word held = news ? 0u : (embed_word)(end - from);
    // each name stands in quotes at most, after a blank
    const embed_word room = held + (((embed_word)read->count + 2u) * (REDDO2D_CHAIN_BYTES + 3u)) + CHOOSE_ADDS;
    read->run.cell = g_platform_guard->temporary_buf_alloc(room, read->run.owner);
    if (read->run.cell == EMBED_NULL)
    {
        return;
    }
    VerbaLinea out = mmgr_line_over(read->run.cell, room);
    unsigned int before = 0u;
    Reddo2dEditCfg edit = {.skeleton_read = skeleton,
                           .kind = read->kind,
                           .constraint = read->constraint,
                           .bones = read->bones,
                           .count = read->count,
                           .target = read->target,
                           .text = from,
                           // a statement is under REDDO2D_FILE_BYTES, and its length fits an unsigned int
                           .length = (unsigned int)held,
                           .out = &out,
                           .lines_out = &before};
    if (!news)
    {
        const int named = reddo2d_edit_constraint.named(&edit);
        mmgr_line_ch(&out, '\n');
        const unsigned int places[2] = {line, line + 1u};
        read->taken = named && (mmgr_line_ok(&out) != EMBED_FALSE);
        EMBED_CALL(r2d_skeleton_run.made, R2dSkeletonRunCfg, .run = &read->run, .places_read = places, .bytes = out.at,
                   .line = read->taken ? line : 0u);
        return;
    }
    // a statement after an open last line begins a line of its own
    unsigned long long breaks = 0ULL;
    unsigned long long units = 0ULL;
    breaks = EMBED_CALL(r2d_skeleton_run.end, R2dSkeletonRunCfg, .text = read->run.text, .length = read->run.length,
                        .units_out = &units);
    VerbaLinea sized = mmgr_line_over(read->run.cell, room);
    edit.out = &sized;
    read->taken = reddo2d_edit_constraint.made(&edit);
    const int open = (before == 0u) && (units != 0ULL);
    if (open)
    {
        mmgr_line_ch(&out, '\n');
    }
    edit.out = &out;
    read->taken = read->taken && reddo2d_edit_constraint.made(&edit);
    const unsigned int places[2] = {before, before};
    // the count of the lines of a text under REDDO2D_FILE_BYTES fits an unsigned int
    const unsigned int last = (unsigned int)breaks + 1u + (unsigned int)open;
    EMBED_CALL(r2d_skeleton_run.made, R2dSkeletonRunCfg, .run = &read->run, .places_read = places, .bytes = out.at,
               .line = read->taken ? ((before != 0u) ? before : last) : 0u);
}

void r2d_skeleton_choose_made(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonChooseRead *const read = (R2dSkeletonChooseRead *)context;
    const int news = read->mode == R2D_SKELETON_CHOOSE_NEW;
    read->target = REDDO2D_NONE;
    const int found = news ? choose_names_read(skeleton, read) : choose_constraint_read(skeleton, read);
    // a slider can have no bone, and each other kind has one at least
    const int slider = read->kind == REDDO2D_CONSTRAINT_SLIDER;
    if (!found || (!slider && (read->count == 0u)))
    {
        return;
    }
    if (choose_grown(skeleton, read->pose, read))
    {
        choose_bone_put(skeleton, read->pose, read);
        return;
    }
    const int physics = news && (read->kind == REDDO2D_CONSTRAINT_PHYSICS);
    if (physics)
    {
        read->bones[0] = read->bones[read->single];
        read->count = 1u;
    }
    if ((physics || choose_pressed(skeleton, read)) && (slider || (read->count != 0u)))
    {
        choose_statement_put(skeleton, read);
    }
}
