// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_bone_parent.c: Set Parent and New Bone of Spine for the selected bones, in setup mode alone. Set
// Parent takes the next press on a bone, in the tree or in the viewport. A drag of a bone onto another in the tree does
// the same (skeletonview_parent.c).
//
// Each selected bone goes under the new parent and keeps its place in the world (edit_bone_parent.c). A bone under
// another selected bone goes with that one. The moves undo as one step, and the bones stay the selection.
//
// New Bone puts a bone at the tip of the bone on show. The new bone is then the selection
#include "skeleton_editor_internal.h"

#include "../../../includes/editor/document.h"
#include "../../../includes/editor/view.h"
#include "../../../includes/platform/platform.h"
#include "memoria_operor/memoria_operor.h"

// The bytes that the new values of a bone or a new bone add at most. Then come those of a dot, a number and two quotes
#define PARENT_ADDS 256u
#define PARENT_LINK 16u

// The chains of the bones that move, and their count. A bone that moved has its new chain here
static char s_parent_names[REDDO2D_BONES][REDDO2D_CHAIN_BYTES];
static unsigned int s_parent_count;

// The read of the text for one step. First come its run, the bone on show and the new parent by their places in the
// table. Then come the chain of the new parent, the place of the move among the names, and the bits of the bones that
// moved
typedef struct
{
    SkeletonEditorRun run;
    unsigned int lead;
    unsigned int parent;
    char name[REDDO2D_CHAIN_BYTES];
    unsigned int at;
    unsigned long long picks[R2D_SKELETON_PICK_WORDS];
} BoneParentRead;

// the text of the view `key` read as a skeleton, and given to `use` with `read`
typedef struct
{
    void (*use)(const Reddo2dSkeleton *skeleton, void *context);
    BoneParentRead *read;
} BoneParentUse;

static void bone_parent_text_read(const EachTextLengthCfg *args)
{
    const BoneParentUse *const use = (const BoneParentUse *)args->context;
    use->read->run.text = args->text;
    use->read->run.length = args->length;
    (void)skeleton_editor_read(
        &(SkeletonEditorRead){.text = args->text, .length = args->length, .use = use->use, .context = use->read});
}

static void bone_parent_text_each(const char *key, void (*use)(const Reddo2dSkeleton *skeleton, void *context),
                                  BoneParentRead *read)
{
    BoneParentUse text = {.use = use, .read = read};
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = bone_parent_text_read,
                     .context = &text);
}

// the place of the bone `name` in `skeleton`, or REDDO2D_NONE
static unsigned int bone_parent_found(const Reddo2dSkeleton *skeleton, const char *name)
{
    const unsigned int code =
        EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .name = name);
    const int bone = (code != REDDO2D_NONE) && (REDDO2D_SKELETON_KIND(code) == REDDO2D_SKELETON_BONE);
    return bone ? REDDO2D_SKELETON_INDEX(code) : REDDO2D_NONE;
}

int skeleton_editor_bone_parents(void)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const unsigned int lead = skeleton_editor_bone_lead();
    return (editor->mode == R2D_SKELETON_EDITOR_SETUP) && !editor->skin_adding && !skeleton_editor_parent_shown() &&
           (lead != REDDO2D_NONE) && !skeleton_editor_bone_rooted(lead);
}

int skeleton_editor_bone_parenting(void)
{
    return g_skeleton_editor.parenting && skeleton_editor_bone_parents();
}

// The chains of the bones that move into the names: each selected bone with no selected bone over it. The new parent
// and each bone over it stay
static void bone_parent_names_read(const Reddo2dSkeleton *skeleton, void *context)
{
    BoneParentRead *const read = (BoneParentRead *)context;
    unsigned char under[REDDO2D_BONES] = {0u};
    // a text that changed since the last read of the tree moves nothing
    if ((read->parent >= skeleton->count.bones) || (skeleton->count.bones != skeleton_editor_bone_count()))
    {
        return;
    }
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = read->name, .src = skeleton->bones[read->parent].name,
               .cap = REDDO2D_CHAIN_BYTES);
    unsigned char over[REDDO2D_BONES] = {0u};
    for (unsigned int at = read->parent; at != REDDO2D_NONE; at = skeleton->bones[at].parent)
    {
        over[at] = 1u;
    }
    // a parent stands before its child bones in the table
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        const unsigned int own = skeleton->bones[at].parent;
        const int held = (own != REDDO2D_NONE) && (under[own] != 0u);
        const int takes = ((at == read->lead) || skeleton_editor_bone_picked(at)) && (own != REDDO2D_NONE) &&
                          (own != read->parent) && (over[at] == 0u);
        if (takes && !held)
        {
            EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_parent_names[s_parent_count],
                       .src = skeleton->bones[at].name, .cap = REDDO2D_CHAIN_BYTES);
            s_parent_count += 1u;
        }
        under[at] = (takes || held) ? 1u : 0u;
    }
}

// the run of the move of the bone at its place among the names, in `skeleton`
static void bone_parent_moved(const Reddo2dSkeleton *skeleton, void *context)
{
    BoneParentRead *const read = (BoneParentRead *)context;
    const unsigned int bone = bone_parent_found(skeleton, s_parent_names[read->at]);
    const unsigned int parent = bone_parent_found(skeleton, read->name);
    if ((bone == REDDO2D_NONE) || (parent == REDDO2D_NONE))
    {
        return;
    }
    // each word that names a thing takes the chain of the new parent and one link more
    const size_t names = (size_t)skeleton->count.bones + skeleton->count.slots + skeleton->count.constraints +
                         skeleton->count.keys + skeleton->count.links + (2u * (size_t)skeleton->count.attachments);
    const size_t adds = cellul.len(&(CatenaFinitaCfg){.src = read->name, .cap = REDDO2D_CHAIN_BYTES}) + PARENT_LINK;
    const size_t room = (size_t)read->run.length + (names * adds) + PARENT_ADDS;
    Reddo2dPose *const pose = g_platform_guard->temporary_buf_alloc(sizeof(Reddo2dPose), g_skeleton_owner);
    if (pose == NULL)
    {
        return;
    }
    skeleton_editor_posed(skeleton, pose);
    read->run.cell = g_platform_guard->temporary_buf_alloc(room, g_skeleton_owner);
    if (read->run.cell != NULL)
    {
        VerbaLinea out = mmgr_line_over(read->run.cell, room);
        unsigned int places[2] = {0u, 0u};
        unsigned int line = 0u;
        const int made =
            EMBED_CALL(reddo2d_edit_bone.parented, Reddo2dEditCfg, .skeleton_read = skeleton, .poses = pose,
                       .bone = bone, .parent = parent, .text = read->run.text,
                       // a text under REDDO2D_FILE_BYTES fits an unsigned int
                       .length = (unsigned int)read->run.length, .out = &out, .places_out = places, .lines_out = &line,
                       .name_out = s_parent_names[read->at], .owner = g_skeleton_owner);
        skeleton_editor_run_made(&read->run, places, out.at, made ? line : 0u);
    }
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

// the bits of the bones that moved, and the line of the last of them from 1
static void bone_parent_picks_read(const Reddo2dSkeleton *skeleton, void *context)
{
    BoneParentRead *const read = (BoneParentRead *)context;
    for (unsigned int at = 0u; at < s_parent_count; at += 1u)
    {
        const unsigned int bone = bone_parent_found(skeleton, s_parent_names[at]);
        if (bone != REDDO2D_NONE)
        {
            read->picks[bone / 64u] |= 1ULL << (bone % 64u);
            read->run.line = skeleton->bones[bone].line;
        }
    }
}

// The bone at the line `line` picked in the tree, with the cursor of the text on its statement. The rows follow the
// text before the next bake
static void bone_parent_row_picked(const char *key, unsigned int line)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    skeleton_editor_cursor_placed(key, line);
    skeleton_editor_tree_read();
    unsigned int row = 0u;
    while ((row < editor->rows) && ((editor->tree[row].line != line) || (editor->tree[row].kind != REDDO2D_TREE_BONE)))
    {
        row += 1u;
    }
    EMBED_CALL(r2d_skeleton_editor.tree_picked, R2dSkeletonEditorCfg, .at = row);
}

unsigned int r2d_skeleton_parent_bone_put(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if (!skeleton_editor_bone_parents() || (args->at >= editor->rows) ||
        (editor->tree[args->at].kind != REDDO2D_TREE_BONE))
    {
        return 0u;
    }
    BoneParentRead names = {.lead = skeleton_editor_bone_lead(), .parent = editor->tree[args->at].bone};
    s_parent_count = 0u;
    bone_parent_text_each(args->key, bone_parent_names_read, &names);
    unsigned int moved = 0u;
    for (unsigned int at = 0u; at < s_parent_count; at += 1u)
    {
        BoneParentRead read = {.at = at, .run = {.drag = (moved != 0u) ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN}};
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = read.name, .src = names.name, .cap = REDDO2D_CHAIN_BYTES);
        bone_parent_text_each(args->key, bone_parent_moved, &read);
        moved += (skeleton_editor_run_put(args->key, &read.run) != 0u) ? 1u : 0u;
    }
    if (moved == 0u)
    {
        return 0u;
    }
    editor->parenting = 0;
    BoneParentRead picks = {.lead = REDDO2D_NONE};
    bone_parent_text_each(args->key, bone_parent_picks_read, &picks);
    bone_parent_row_picked(args->key, picks.run.line);
    skeleton_editor_picks_put(picks.picks, picks.run.line);
    return picks.run.line;
}

// the run of a new bone at the tip of the bone on show, in `skeleton`
static void bone_parent_grown(const Reddo2dSkeleton *skeleton, void *context)
{
    BoneParentRead *const read = (BoneParentRead *)context;
    if ((read->lead >= skeleton->count.bones) || (skeleton->count.bones != skeleton_editor_bone_count()))
    {
        return;
    }
    Reddo2dPose *const pose = g_platform_guard->temporary_buf_alloc(sizeof(Reddo2dPose), g_skeleton_owner);
    if (pose == NULL)
    {
        return;
    }
    skeleton_editor_posed(skeleton, pose);
    const size_t room = REDDO2D_CHAIN_BYTES + PARENT_ADDS;
    read->run.cell = g_platform_guard->temporary_buf_alloc(room, g_skeleton_owner);
    if (read->run.cell != NULL)
    {
        const Reddo2dPoseBone *const bone = &pose->bones[read->lead];
        const float length = bone->local.length;
        VerbaLinea out = mmgr_line_over(read->run.cell, room);
        unsigned int places[2] = {0u, 0u};
        unsigned int line = 0u;
        const int made = EMBED_CALL(
            reddo2d_edit_bone.made, Reddo2dEditCfg, .skeleton_read = skeleton, .pose_read = pose, .bone = read->lead,
            .x = bone->world_x + (bone->a * length), .y = bone->world_y + (bone->c * length), .text = read->run.text,
            // a text under REDDO2D_FILE_BYTES fits an unsigned int
            .length = (unsigned int)read->run.length, .out = &out, .places_out = places, .lines_out = &line);
        skeleton_editor_run_made(&read->run, places, out.at, made ? line : 0u);
    }
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

unsigned int r2d_skeleton_parent_grown(const R2dSkeletonEditorCfg *args)
{
    if (!skeleton_editor_new_offered())
    {
        return 0u;
    }
    BoneParentRead read = {.lead = skeleton_editor_bone_lead()};
    bone_parent_text_each(args->key, bone_parent_grown, &read);
    const unsigned int line = skeleton_editor_run_put(args->key, &read.run);
    if (line != 0u)
    {
        EMBED_CALL(r2d_skeleton_bones.cleared, R2dSkeletonEditorCfg, .key = NULL);
        bone_parent_row_picked(args->key, line);
    }
    return line;
}
