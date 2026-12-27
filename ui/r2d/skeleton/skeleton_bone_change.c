// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_bone_change.c: the edits of the bones of a skeleton, each one as a run of its text
#include "skeleton_bone_change.h"

#include "../../../includes/platform/platform.h"
#include "../../../includes/reddo/reddo2d/edit_tree.h"
#include "../../../includes/reddo/reddo2d/skeleton_line.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the bytes that a new statement takes at most past its name, and those that a write adds to a statement at most
#define BONE_CHANGE_ADDS 256u
// the bytes that a new bone of a split adds past its name: its numbers, its color, its icon and its checks
#define BONE_CHANGE_SPLIT_ADDS 640u

// the cell of `run` of `room` bytes, and the line `out` over it. 1, or 0 where the pool has no room
static int bone_change_begun(R2dSkeletonRun *run, embed_word room, VerbaLinea *out)
{
    run->cell = g_platform_guard->temporary_buf_alloc(room, run->owner);
    if (run->cell == EMBED_NULL)
    {
        return 0;
    }
    *out = mmgr_line_over(run->cell, room);
    return 1;
}

// the length of the text of `run`. A text under REDDO2D_FILE_BYTES alone reads as a skeleton, and it fits an unsigned
// int
static unsigned int bone_change_length(const R2dSkeletonRun *run)
{
    return (unsigned int)run->length;
}

void r2d_skeleton_bone_change_made(const R2dSkeletonBoneChangeCfg *args)
{
    VerbaLinea out;
    if (!bone_change_begun(args->run, REDDO2D_CHAIN_BYTES + BONE_CHANGE_ADDS, &out))
    {
        return;
    }
    unsigned int places[2] = {0u, 0u};
    unsigned int line = 0u;
    const int made =
        EMBED_CALL(reddo2d_edit_bone.made, Reddo2dEditCfg, .skeleton_read = args->skeleton_read,
                   .pose_read = args->pose, .bone = args->bone, .x = args->x, .y = args->y, .text = args->run->text,
                   .length = bone_change_length(args->run), .out = &out, .places_out = places, .lines_out = &line);
    EMBED_CALL(r2d_skeleton_run.made, R2dSkeletonRunCfg, .run = args->run, .places_read = places, .bytes = out.at,
               .line = made ? line : 0u);
}

void r2d_skeleton_bone_change_grown(const R2dSkeletonBoneChangeCfg *args)
{
    const Reddo2dPoseBone *const bone = &args->pose->bones[args->bone];
    const float length = bone->local.length;
    R2dSkeletonBoneChangeCfg tip = *args;
    tip.x = bone->world_x + (bone->a * length);
    tip.y = bone->world_y + (bone->c * length);
    r2d_skeleton_bone_change_made(&tip);
}

// The nodes of the arguments under the bone `parent`, by the call `edit` of the tree onto the run. `way` is what its
// pieces do. The new chains go into `names_out`. 1, or 0 for no change
static int bone_change_parented(const R2dSkeletonBoneChangeCfg *args, int (*edit)(const Reddo2dEditTreeCfg *own),
                                unsigned int way)
{
    // the new lines grow through the edit, and thus they go onto the movable tier
    PlatformText lines;
    platform_text_begun(&lines, REDDO2D_FILE_BYTES, platform_owner_place(args->run->owner), PLATFORM_TIER_MOVABLE);
    unsigned int places[2] = {0u, 0u};
    PlatformArray *const pieces = EMBED_CALL(r2d_skeleton_run.pieced, R2dSkeletonRunCfg, .run = args->run, .way = way);
    const int made =
        EMBED_CALL(edit, Reddo2dEditTreeCfg, .skeleton_read = args->skeleton_read, .poses = args->pose,
                   .parent = args->parent, .lead = args->slot, .lines = args->run->lines, .context = args->run->key,
                   .nodes_read = args->nodes_read, .names_out = args->names_out, .nodes = args->count,
                   .out = &lines.line, .places_out = places, .pieces_out = pieces, .owner = args->run->owner);
    return EMBED_CALL(r2d_skeleton_run.filled, R2dSkeletonRunCfg, .run = args->run, .text_out = &lines, .made = made);
}

// The slots with a bit in `slot_picks_read` with new chains by the call `edit` of the tree. The bone that each `slot`
// had goes into `rode_out`. The chain after those of the slots goes into `name_out`, EMBED_NULL for none. 1, or 0 for
// no change
static int bone_change_slots_moved(const R2dSkeletonBoneChangeCfg *args, int (*edit)(const Reddo2dEditTreeCfg *own))
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    unsigned int nodes[REDDO2D_SLOTS];
    char (*const chains)[REDDO2D_CHAIN_BYTES] =
        (args->slot < skeleton->count.slots)
            ? g_platform_guard->temporary_buf_alloc((embed_word)(REDDO2D_SLOTS + 1u) * REDDO2D_CHAIN_BYTES,
                                                    args->run->owner)
            : EMBED_NULL;
    if (chains == EMBED_NULL)
    {
        return 0;
    }
    R2dSkeletonBoneChangeCfg own = *args;
    own.parent = args->bone;
    own.nodes_read = nodes;
    own.names_out = chains;
    own.count = 0u;
    for (unsigned int slot = 0u; slot < skeleton->count.slots; slot += 1u)
    {
        args->rode_out[slot] = skeleton->slots[slot].bone;
        nodes[own.count] = REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_SLOT, slot);
        own.count += (((args->slot_picks_read[slot / 64u] >> (slot % 64u)) & 1ULL) != 0ULL) ? 1u : 0u;
    }
    const int made = bone_change_parented(&own, edit, REDDO2D_PIECES_RENAME);
    if (made && (args->name_out != EMBED_NULL))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->name_out, .src = chains[own.count],
                   .bytes = REDDO2D_CHAIN_BYTES);
    }
    args->run->line = made ? skeleton->slots[args->slot].line : 0u;
    g_platform_guard->buf_release(chains, args->run->owner);
    return made;
}

void r2d_skeleton_bone_change_slots_parented(const R2dSkeletonBoneChangeCfg *args)
{
    (void)bone_change_slots_moved(args, reddo2d_edit_tree.parented);
}

int r2d_skeleton_bone_change_boned(const R2dSkeletonBoneChangeCfg *args)
{
    return bone_change_slots_moved(args, reddo2d_edit_tree.boned);
}

int r2d_skeleton_bone_change_slots_picked(const R2dSkeletonBoneChangeCfg *args)
{
    int held = 0;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const int slot = REDDO2D_SKELETON_KIND(args->nodes_read[at]) == REDDO2D_SKELETON_SLOT;
        const unsigned int place = REDDO2D_SKELETON_INDEX(args->nodes_read[at]) % REDDO2D_SLOTS;
        args->picks_out[place / 64u] |= (slot ? 1ULL : 0ULL) << (place % 64u);
        held = held || slot;
    }
    return held;
}

int r2d_skeleton_bone_change_slotted(const R2dSkeletonBoneChangeCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dEditCfg values = {.skeleton_read = skeleton, .bone = args->bone, .name_read = args->name_out};
    const int made = EMBED_CALL(r2d_skeleton_run.edited, R2dSkeletonRunCfg, .run = args->run,
                                .way = REDDO2D_PIECES_COME, .edit = reddo2d_edit_bone.named, .values_read = &values);
    for (unsigned int slot = 0u; made && (slot < skeleton->count.slots); slot += 1u)
    {
        // the new bone moves each bone after it one place on in the table
        const unsigned int rode = args->rode_out[slot];
        args->rode_out[slot] = rode + ((skeleton->bones[rode].line >= args->run->line) ? 1u : 0u);
    }
    return made;
}

void r2d_skeleton_bone_change_stretched(const R2dSkeletonBoneChangeCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    unsigned int changed[REDDO2D_BONES];
    const int stretched = EMBED_CALL(reddo2d_edit_bone.stretched, Reddo2dEditCfg, .poses = args->pose,
                                     .bone = args->bone, .places_read = args->from_read, .x = args->x, .y = args->y,
                                     .keep = args->keep, .vertex_picks = args->picks_read, .changed_out = changed);
    VerbaLinea out;
    if (!stretched ||
        !bone_change_begun(
            args->run, (embed_word)args->run->length + ((embed_word)skeleton->count.bones * BONE_CHANGE_ADDS), &out))
    {
        return;
    }
    // a value that a move before this one changed goes with it, also where it is back at the press
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        args->touched_out[at] |= changed[at];
    }
    unsigned int places[2] = {0u, 0u};
    const int made = EMBED_CALL(reddo2d_edit_bone.written, Reddo2dEditCfg, .text = args->run->text,
                                .length = bone_change_length(args->run), .pose_read = args->pose,
                                .changed_read = args->touched_out, .out = &out, .places_out = places);
    EMBED_CALL(r2d_skeleton_run.made, R2dSkeletonRunCfg, .run = args->run, .places_read = places, .bytes = out.at,
               .line = made ? skeleton->bones[args->bone].line : 0u);
}

unsigned int r2d_skeleton_bone_change_moving(const R2dSkeletonBoneChangeCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    unsigned int count = 0u;
    unsigned char under[REDDO2D_BONES] = {0u};
    unsigned char over[REDDO2D_BONES] = {0u};
    for (unsigned int at = args->parent; at != REDDO2D_NONE; at = skeleton->bones[at].parent)
    {
        over[at] = 1u;
    }
    // a parent stands before its child bones in the table
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        const unsigned int own = skeleton->bones[at].parent;
        const int held = (own != REDDO2D_NONE) && (under[own] != 0u);
        const int picked = ((args->picks_read[at / 64u] >> (at % 64u)) & 1ULL) != 0ULL;
        const int takes =
            ((at == args->bone) || picked) && (own != REDDO2D_NONE) && (own != args->parent) && (over[at] == 0u);
        if (takes && !held)
        {
            EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = args->names_out[count], .src = skeleton->bones[at].name,
                       .cap = REDDO2D_CHAIN_BYTES);
            count += 1u;
        }
        under[at] = (takes || held) ? 1u : 0u;
    }
    return count;
}

// The bones with the chains at `names_out` under the bone with the chain `parent_name`, as the two calls after it do
static void bone_change_bones_parented(const R2dSkeletonBoneChangeCfg *args, int (*edit)(const Reddo2dEditTreeCfg *own),
                                       unsigned int way)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    unsigned int nodes[REDDO2D_BONES];
    R2dSkeletonBoneChangeCfg own = *args;
    own.parent = EMBED_CALL(reddo2d_skeleton_line.named, Reddo2dSkeletonLineCfg, .skeleton_read = skeleton,
                            .kind = REDDO2D_SKELETON_BONE, .name = args->parent_name);
    int found = (own.parent != REDDO2D_NONE) && (args->count != 0u) && (args->count <= REDDO2D_BONES);
    for (unsigned int at = 0u; found && (at < args->count); at += 1u)
    {
        const unsigned int bone =
            EMBED_CALL(reddo2d_skeleton_line.named, Reddo2dSkeletonLineCfg, .skeleton_read = skeleton,
                       .kind = REDDO2D_SKELETON_BONE, .name = args->names_out[at]);
        found = bone != REDDO2D_NONE;
        nodes[at] = REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, bone);
    }
    // an order gives no new chain, and the names of the bones stay for the move after it
    char (*const chains)[REDDO2D_CHAIN_BYTES] =
        found ? g_platform_guard->temporary_buf_alloc((embed_word)args->count * REDDO2D_CHAIN_BYTES, args->run->owner)
              : EMBED_NULL;
    if (chains == EMBED_NULL)
    {
        return;
    }
    own.nodes_read = nodes;
    own.names_out = chains;
    if (bone_change_parented(&own, edit, way) && (way == REDDO2D_PIECES_RENAME))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->names_out, .src = chains,
                   .bytes = (embed_word)args->count * REDDO2D_CHAIN_BYTES);
    }
    g_platform_guard->buf_release(chains, args->run->owner);
}

void r2d_skeleton_bone_change_ordered(const R2dSkeletonBoneChangeCfg *args)
{
    bone_change_bones_parented(args, reddo2d_edit_tree.ordered, REDDO2D_PIECES_ORDER);
}

void r2d_skeleton_bone_change_parented(const R2dSkeletonBoneChangeCfg *args)
{
    bone_change_bones_parented(args, reddo2d_edit_tree.parented, REDDO2D_PIECES_RENAME);
}

void r2d_skeleton_bone_change_split(const R2dSkeletonBoneChangeCfg *args)
{
    // the bones and the new bones are REDDO2D_BONES at most
    const embed_word adds = (embed_word)REDDO2D_BONES * (REDDO2D_CHAIN_BYTES + BONE_CHANGE_SPLIT_ADDS);
    VerbaLinea out;
    if (!bone_change_begun(args->run, (embed_word)args->run->length + adds, &out))
    {
        return;
    }
    unsigned int places[2] = {0u, 0u};
    unsigned int line = 0u;
    const int made =
        EMBED_CALL(reddo2d_edit_bone.split, Reddo2dEditCfg, .skeleton_read = args->skeleton_read, .poses = args->pose,
                   .bone = args->bone, .count = args->count, .options = args->options, .vertex_picks = args->picks_read,
                   .text = args->run->text, .length = bone_change_length(args->run), .out = &out, .places_out = places,
                   .lines_out = &line, .picks_out = args->picks_out, .owner = args->run->owner);
    EMBED_CALL(r2d_skeleton_run.made, R2dSkeletonRunCfg, .run = args->run, .places_read = places, .bytes = out.at,
               .line = made ? line : 0u);
}

void r2d_skeleton_bone_change_compensated(const R2dSkeletonBoneChangeCfg *args)
{
    const R2dSkeletonBonesSet *const set = args->set_read;
    R2dSkeletonRun *const run = args->run;
    const Reddo2dEditCfg values = {.poses = args->pose,
                                   .vertex_picks = args->picks_read,
                                   .changed_read = args->changed_read,
                                   .items_read = set->item,
                                   .count = set->items,
                                   .bones = set->rode,
                                   .options = args->options,
                                   .attachment = args->attachment,
                                   .vertices_out = args->vertices_out};
    if (!EMBED_CALL(r2d_skeleton_run.edited, R2dSkeletonRunCfg, .run = run, .way = REDDO2D_PIECES_RENAME,
                    .edit = reddo2d_edit_compensation.written, .values_read = &values))
    {
        return;
    }
    // the cursor stays with its statement, and a piece before it can have another count of lines
    unsigned int line = set->line;
    for (unsigned long long at = 0ULL; at < run->pieces.count; at += 1ULL)
    {
        Reddo2dSkeletonPiece piece = {0u, 0u, 0u, 0u};
        unsigned long long units = 0ULL;
        const int before = platform_array_read(&run->pieces, at, &piece) && (piece.line < set->line);
        // each line of a piece has its line end, and the lines of a text fit an unsigned int
        const unsigned int come =
            before ? (unsigned int)EMBED_CALL(r2d_skeleton_run.end, R2dSkeletonRunCfg, .text = run->cell + piece.from,
                                              .length = piece.bytes, .units_out = &units)
                   : piece.out;
        // the sum wraps back where the count goes down
        line += come - piece.out;
    }
    run->line = line;
}
