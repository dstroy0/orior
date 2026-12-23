// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_bone.c: the Create tool and the bone length tool of Spine in the viewport, both in setup mode alone.
// A press with Create makes a bone under the selected bone, and the drag from there gives the bone its turn and its
// length. With Alt they put the selected bone there again, and its child bones and its attachments
// keep their place in the world (skeleton_editor_compensate.c).
//
// With selected attachments beside the parent, the press also takes their slots to the new bone, which has the name of
// the first `slot`. The attachments keep their place in the world as they do with Alt.
//
//
// With Rotate, Translate or Scale, a press on the tip of a selected bone holds the tip. The drag changes the length of
// each selected bone, and with Alt each child bone goes with the tip of its parent.
//
// Each move reads the text of the view and works from the values of the press. Thus no round of a move goes into the
// next one. The writes of one press and its drag undo as one step
#include "skeleton_editor_internal.h"

#include "../../../includes/arith/arith.h"
#include "../../../includes/editor/document.h"
#include "../../../includes/editor/view.h"
#include "../../../includes/platform/platform.h"
#include "memoria_operor/memoria_operor.h"

// what a press holds: nothing, a new bone, a bone that takes a new place, or the tip of a bone
#define BONE_NONE 0u
#define BONE_CREATED 1u
#define BONE_RECREATED 2u
#define BONE_STRETCHED 3u
// the bytes that a new statement takes at most, and those that a write adds to a statement at most
#define BONE_ADDS 256u

// The press. It holds what the press took, the line of the statement of the bone from 1, and the line that the cursor
// keeps from 1. Then come the place of the press, whether a move left it, and whether a write went to the view. The
// values of each bone at the press follow, with whether they are kept, and the bits of the values that a move changed.
// Then come the bits of the selected bones, whether slots went to the new bone, and the bone that each `slot` had
// before. Last come the place of the pointer, and the tip under it
typedef struct
{
    unsigned int held;
    unsigned long long line;
    unsigned long long cursor;
    float from[2];
    int moved;
    int written;
    int kept;
    Reddo2dPoseValues local[REDDO2D_BONES];
    unsigned int touched[REDDO2D_BONES];
    unsigned long long picks[R2D_SKELETON_PICK_WORDS];
    int slotted;
    unsigned int rode[REDDO2D_SLOTS];
    R2dSkeletonEditorCfg pointer;
    float tip[2];
} SkeletonBone;

static SkeletonBone s_bone;
// the change of the last move of the Create tool, a set of one bone
static SkeletonEditorBones s_bone_set;

// The read of a press or of a move: the arguments of the call, and the run of its write. Then come the place of the
// bone in the table, its new values and the bits of those that change
typedef struct
{
    const R2dSkeletonEditorCfg *args;
    SkeletonEditorRun run;
    unsigned int bone;
    Reddo2dPoseValues values;
    unsigned int changed;
} SkeletonBoneRead;

// the place of the bone of `skeleton` whose statement is at `line` from 1, or REDDO2D_NONE
static unsigned int bone_found(const Reddo2dSkeleton *skeleton, unsigned long long line)
{
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        found = ((unsigned long long)skeleton->bones[at].line == line) ? at : found;
    }
    return found;
}

// the pose on show of `skeleton` in a temporary cell, NULL where the pool has no room
static Reddo2dPose *bone_posed(const Reddo2dSkeleton *skeleton)
{
    Reddo2dPose *const pose = g_platform_guard->temporary_buf_alloc(sizeof(Reddo2dPose), g_skeleton_owner);
    if (pose != NULL)
    {
        skeleton_editor_posed(skeleton, pose);
    }
    return pose;
}

// the text of the view `key` read as a skeleton, and given to `use` with `read`
typedef struct
{
    void (*use)(const Reddo2dSkeleton *skeleton, void *context);
    SkeletonBoneRead *read;
} SkeletonBoneUse;

static void bone_text_read(const EachTextLengthCfg *args)
{
    const SkeletonBoneUse *const use = (const SkeletonBoneUse *)args->context;
    use->read->run.text = args->text;
    use->read->run.length = args->length;
    (void)skeleton_editor_read(
        &(SkeletonEditorRead){.text = args->text, .length = args->length, .use = use->use, .context = use->read});
}

static void bone_text_each(const char *key, void (*use)(const Reddo2dSkeleton *skeleton, void *context),
                           SkeletonBoneRead *read)
{
    SkeletonBoneUse text = {.use = use, .read = read};
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = bone_text_read, .context = &text);
}

// The run of a new bone under the first selected bone of `skeleton`, which takes the slots of the selected attachments
static void bone_slotted(const Reddo2dSkeleton *skeleton, SkeletonBoneRead *read)
{
    const unsigned int parent = read->bone;
    // each record names two slots at most, and a chain is under REDDO2D_CHAIN_BYTES
    const size_t names = (size_t)skeleton->count.slots + skeleton->count.constraints + skeleton->count.keys +
                         (2u * (size_t)skeleton->count.attachments);
    const size_t room = (size_t)read->run.length + (names * REDDO2D_CHAIN_BYTES) + BONE_ADDS;
    read->run.cell = g_platform_guard->temporary_buf_alloc(room, g_skeleton_owner);
    if (read->run.cell == NULL)
    {
        return;
    }
    VerbaLinea out = mmgr_line_over(read->run.cell, room);
    unsigned int places[2] = {0u, 0u};
    unsigned int line = 0u;
    s_bone.slotted = EMBED_CALL(reddo2d_edit_bone.slotted, Reddo2dEditCfg, .skeleton_read = skeleton, .bone = parent,
                                .slot = skeleton_editor_slot_first(), .vertex_picks = g_skeleton_editor.slot_picks,
                                .text = read->run.text,
                                // a text under REDDO2D_FILE_BYTES fits an unsigned int
                                .length = (unsigned int)read->run.length, .out = &out, .places_out = places,
                                .lines_out = &line, .owner = g_skeleton_owner);
    for (unsigned int slot = 0u; slot < skeleton->count.slots; slot += 1u)
    {
        // the new bone moves each bone after it one place on in the table
        const unsigned int rode = skeleton->slots[slot].bone;
        s_bone.rode[slot] = rode + ((skeleton->bones[rode].line >= line) ? 1u : 0u);
    }
    s_bone.cursor = skeleton->bones[parent].line;
    skeleton_editor_run_made(&read->run, places, out.at, s_bone.slotted ? line : 0u);
}

// The press of Create in `skeleton`. With Alt it finds the bone under the cursor. Else it makes the run of a new bone
// under that bone
static void bone_pressed(const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonBoneRead *const read = (SkeletonBoneRead *)context;
    read->bone = bone_found(skeleton, s_bone.cursor);
    const int first = skeleton->count.bones == 0u;
    const unsigned int parent = skeleton_editor_bone_first();
    if (((read->args->keep & R2D_SKELETON_CREATE_AGAIN) == 0u) && (parent < skeleton->count.bones) &&
        (skeleton_editor_slot_first() < skeleton->count.slots))
    {
        read->bone = parent;
        bone_slotted(skeleton, read);
        return;
    }
    if (((read->args->keep & R2D_SKELETON_CREATE_AGAIN) != 0u) || ((read->bone == REDDO2D_NONE) && !first))
    {
        return;
    }
    Reddo2dPose *const pose = bone_posed(skeleton);
    read->run.cell = (pose != NULL) ? g_platform_guard->temporary_buf_alloc(BONE_ADDS, g_skeleton_owner) : NULL;
    if (read->run.cell != NULL)
    {
        VerbaLinea out = mmgr_line_over(read->run.cell, BONE_ADDS);
        unsigned int places[2] = {0u, 0u};
        unsigned int line = 0u;
        const int made =
            EMBED_CALL(reddo2d_edit_bone.made, Reddo2dEditCfg, .skeleton_read = skeleton, .pose_read = pose,
                       .bone = read->bone, .x = read->args->x, .y = read->args->y, .text = read->run.text,
                       // a text under REDDO2D_FILE_BYTES fits an unsigned int
                       .length = (unsigned int)read->run.length, .out = &out, .places_out = places, .lines_out = &line);
        skeleton_editor_run_made(&read->run, places, out.at, made ? line : 0u);
    }
    if (pose != NULL)
    {
        g_platform_guard->buf_release(pose, g_skeleton_owner);
    }
}

// The values of each bone of `pose` put back to those of the press. The first read of a press keeps them
static void bone_values_kept(Reddo2dPose *pose)
{
    for (unsigned int at = 0u; at < pose->skeleton->count.bones; at += 1u)
    {
        s_bone.local[at] = s_bone.kept ? s_bone.local[at] : pose->bones[at].local;
        pose->bones[at].local = s_bone.local[at];
    }
    s_bone.kept = 1;
}

// the bone of the press drawn from its press to the pointer in `skeleton`
static void bone_drawn(const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonBoneRead *const read = (SkeletonBoneRead *)context;
    read->bone = bone_found(skeleton, s_bone.line);
    Reddo2dPose *const pose = (read->bone != REDDO2D_NONE) ? bone_posed(skeleton) : NULL;
    if (pose == NULL)
    {
        return;
    }
    bone_values_kept(pose);
    read->changed = EMBED_CALL(reddo2d_edit_bone.drawn, Reddo2dEditCfg, .poses = pose, .bone = read->bone,
                               .values_read = &s_bone.local[read->bone], .places_read = s_bone.from, .x = read->args->x,
                               .y = read->args->y, .grip = read->args->grip, .values_out = &read->values);
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

// The length of each selected bone of `skeleton` changed by the way of the pointer, as a run of the text
static void bone_stretched(const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonBoneRead *const read = (SkeletonBoneRead *)context;
    const unsigned int bone = bone_found(skeleton, s_bone.line);
    Reddo2dPose *const pose = (bone != REDDO2D_NONE) ? bone_posed(skeleton) : NULL;
    if (pose == NULL)
    {
        return;
    }
    bone_values_kept(pose);
    unsigned int changed[REDDO2D_BONES];
    const int stretched = EMBED_CALL(reddo2d_edit_bone.stretched, Reddo2dEditCfg, .poses = pose, .bone = bone,
                                     .places_read = s_bone.from, .x = read->args->x, .y = read->args->y,
                                     .keep = read->args->keep, .vertex_picks = s_bone.picks, .changed_out = changed);
    const size_t room = (size_t)read->run.length + ((size_t)skeleton->count.bones * BONE_ADDS);
    read->run.cell = stretched ? g_platform_guard->temporary_buf_alloc(room, g_skeleton_owner) : NULL;
    if (read->run.cell != NULL)
    {
        // a value that a move before this one changed goes with it, also where it is back at the press
        for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
        {
            s_bone.touched[at] |= changed[at];
        }
        VerbaLinea out = mmgr_line_over(read->run.cell, room);
        unsigned int places[2] = {0u, 0u};
        const int made = EMBED_CALL(reddo2d_edit_bone.written, Reddo2dEditCfg, .text = read->run.text,
                                    // a text under REDDO2D_FILE_BYTES fits an unsigned int
                                    .length = (unsigned int)read->run.length, .pose_read = pose,
                                    .changed_read = s_bone.touched, .out = &out, .places_out = places);
        skeleton_editor_run_made(&read->run, places, out.at, made ? skeleton->bones[bone].line : 0u);
    }
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

// a press that holds `held` begun at the place of `args`
static void bone_begun(const R2dSkeletonEditorCfg *args, unsigned int held)
{
    s_bone.held = held;
    s_bone.from[0] = args->x;
    s_bone.from[1] = args->y;
    s_bone.moved = 0;
    s_bone.written = 0;
    s_bone.kept = 0;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_bone.touched, .val = 0, .bytes = sizeof(s_bone.touched));
}

unsigned long long r2d_skeleton_bone_created(const R2dSkeletonEditorCfg *args)
{
    if (g_skeleton_editor.mode != R2D_SKELETON_EDITOR_SETUP)
    {
        return 0ULL;
    }
    s_bone.cursor = skeleton_editor_cursor_line();
    s_bone.slotted = 0;
    SkeletonBoneRead read = {.args = args, .bone = REDDO2D_NONE};
    bone_text_each(args->key, bone_pressed, &read);
    if ((args->keep & R2D_SKELETON_CREATE_AGAIN) != 0u)
    {
        if (read.bone == REDDO2D_NONE)
        {
            return 0ULL;
        }
        bone_begun(args, BONE_RECREATED);
        s_bone.line = s_bone.cursor;
        s_bone.moved = 1;
        // the press alone puts the bone there with no length
        (void)skeleton_editor_bone_dragged(args);
        return s_bone.cursor;
    }
    read.run.drag = VIEW_DRAG_BEGUN;
    const unsigned int line = skeleton_editor_run_put(args->key, &read.run);
    if (line == 0u)
    {
        return 0ULL;
    }
    bone_begun(args, s_bone.slotted ? BONE_RECREATED : BONE_CREATED);
    s_bone.written = 1;
    s_bone.line = line;
    const int keeps = ((args->keep & R2D_SKELETON_CREATE_KEEPS) != 0u) && (read.bone != REDDO2D_NONE);
    s_bone.cursor = keeps ? s_bone.cursor : line;
    skeleton_editor_cursor_placed(args->key, s_bone.cursor);
    if (s_bone.slotted)
    {
        // the press alone puts the bone there with no length, and its attachments stay in their place
        s_bone.moved = 1;
        (void)skeleton_editor_bone_dragged(args);
    }
    return s_bone.cursor;
}

// The bone whose tip is nearest the place of `args` inside its grip, among the selected bones on show. A bone shorter
// than the grip gives way to the tool. REDDO2D_NONE for none
static unsigned int bone_tipped(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const int tooled = (editor->mode == R2D_SKELETON_EDITOR_SETUP) && (editor->tool <= REDDO2D_TOOL_SCALE);
    const unsigned int bones = (tooled && editor->framed) ? editor->head.bones : 0u;
    const unsigned long long line = skeleton_editor_cursor_line();
    const float reach = args->grip * args->grip;
    float nearest = reach;
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; at < bones; at += 1u)
    {
        const Reddo2dBakeBone *const bone = &editor->bones[at];
        const float across = args->x - bone->x1;
        const float down = args->y - bone->y1;
        const float far = (across * across) + (down * down);
        const float long_x = bone->x1 - bone->x0;
        const float long_y = bone->y1 - bone->y0;
        const int picked = skeleton_editor_bone_picked(at) || ((unsigned long long)editor->head.bone_lines[at] == line);
        const int nearer = picked && skeleton_editor_bone_viewed(at) && (far <= nearest) &&
                           (((long_x * long_x) + (long_y * long_y)) > reach);
        nearest = nearer ? far : nearest;
        found = nearer ? at : found;
    }
    return found;
}

int r2d_skeleton_bone_tipped(const R2dSkeletonEditorCfg *args)
{
    const unsigned int bone = bone_tipped(args);
    if (bone == REDDO2D_NONE)
    {
        return 0;
    }
    const SkeletonEditor *const editor = &g_skeleton_editor;
    bone_begun(args, BONE_STRETCHED);
    s_bone.cursor = skeleton_editor_cursor_line();
    s_bone.line = editor->head.bone_lines[bone];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_bone.picks, .val = 0, .bytes = sizeof(s_bone.picks));
    for (unsigned int at = 0u; at < editor->head.bones; at += 1u)
    {
        const int picked = skeleton_editor_bone_picked(at) || (at == bone);
        s_bone.picks[(at / 64u) % R2D_SKELETON_PICK_WORDS] |= (unsigned long long)picked << (at % 64u);
    }
    return 1;
}

void r2d_skeleton_bone_pointed(const R2dSkeletonEditorCfg *args)
{
    s_bone.pointer = (R2dSkeletonEditorCfg){.x = args->x, .y = args->y, .grip = args->grip, .at = args->at};
}

const float *skeleton_editor_bone_tip(void)
{
    // each read finds the tip again, and thus the mark follows the bone and the tool
    const int seeks = (s_bone.pointer.at != 0u) && (s_bone.held == BONE_NONE);
    const unsigned int bone = seeks ? bone_tipped(&s_bone.pointer) : REDDO2D_NONE;
    if (bone == REDDO2D_NONE)
    {
        return NULL;
    }
    s_bone.tip[0] = g_skeleton_editor.bones[bone].x1;
    s_bone.tip[1] = g_skeleton_editor.bones[bone].y1;
    return s_bone.tip;
}

const R2dSkeletonEditorCfg *skeleton_editor_bone_pointer(void)
{
    return (s_bone.pointer.at != 0u) ? &s_bone.pointer : NULL;
}

int skeleton_editor_bone_pointing(void)
{
    return s_bone.pointer.at != 0u;
}

int skeleton_editor_bone_held(void)
{
    return s_bone.held != BONE_NONE;
}

int skeleton_editor_bone_dragged(const R2dSkeletonEditorCfg *args)
{
    s_bone.pointer.x = args->x;
    s_bone.pointer.y = args->y;
    // a move that stays at the press writes nothing until the drag writes once
    s_bone.moved = s_bone.moved || (args->x != s_bone.from[0]) || (args->y != s_bone.from[1]);
    if (!s_bone.moved)
    {
        return 0;
    }
    SkeletonBoneRead read = {.args = args, .bone = REDDO2D_NONE};
    const unsigned int drag = s_bone.written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN;
    int taken = 0;
    if (s_bone.held == BONE_STRETCHED)
    {
        bone_text_each(args->key, bone_stretched, &read);
        read.run.drag = drag;
        taken = skeleton_editor_run_put(args->key, &read.run) != 0u;
    }
    else
    {
        bone_text_each(args->key, bone_drawn, &read);
        if (read.changed == 0u)
        {
            return 0;
        }
        const int again = s_bone.held == BONE_RECREATED;
        if (again)
        {
            skeleton_editor_compensate_forced();
            s_bone_set.count = 0u;
            s_bone_set.items = 0u;
            s_bone_set.rode = s_bone.slotted ? s_bone.rode : NULL;
            // a line of a text under REDDO2D_FILE_BYTES fits an unsigned int
            s_bone_set.line = (unsigned int)s_bone.line;
            const Reddo2dPoseValues *const local = &s_bone.local[read.bone];
            // each move writes the text of the press again, and a value that is as it was there needs no write
            const unsigned int kept =
                ((read.values.rotation == local->rotation) ? REDDO2D_EDIT_BIT(REDDO2D_BONE_ROTATION) : 0u) |
                ((read.values.length == local->length) ? REDDO2D_EDIT_BIT(REDDO2D_BONE_LENGTH) : 0u);
            skeleton_editor_bones_put(&s_bone_set, read.bone, local, &read.values, read.changed & ~kept);
        }
        if (!again || !skeleton_editor_compensate_moved(args->key, &s_bone_set, drag, &taken))
        {
            taken = skeleton_editor_line_written(args->key, s_bone.line - 1ULL, &read.values, read.changed, drag);
        }
    }
    s_bone.written = s_bone.written || taken;
    if (taken)
    {
        skeleton_editor_cursor_placed(args->key, s_bone.cursor);
    }
    return taken;
}

void skeleton_editor_bone_released(void)
{
    s_bone.held = BONE_NONE;
}
