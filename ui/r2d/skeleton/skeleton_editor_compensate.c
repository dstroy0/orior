// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_compensate.c: Compensation of Spine for the drag and the number fields of a bone. With Images on, the
// attachments of the bone stay in their place, and with Bones on its child bones do (edit_compensate.c).
//
// The first change of a drag keeps the text and the values of each bone, and each move works from them. Thus no round
// of a move goes into the next one. In setup mode a move is one write, from the first changed statement to the last.
// The writes of a drag undo as one step.
//
// In animate mode the child bones take a change as the bone does, and each
// attachment with vertices takes a deform. Auto Key keys each. Spine keys no transform of a region, and thus a region
// goes with its bone there.
//
// While a drag applies one of the two, its word stands in the color of a change
#include "skeleton_editor_internal.h"

#include "../../../includes/editor/document.h"
#include "../../../includes/editor/view.h"
#include "../../../includes/platform/platform.h"
#include "memoria_operor/memoria_operor.h"

// The bytes that a write adds at most: for each statement its keys with their numbers, and for each number of a vertex
// its digits. A line of vertices adds its own word and its blanks
#define COMPENSATE_ADDS 256u
#define COMPENSATE_NUMBER 24u

// The press of a change. It holds whether one is kept, the cell of its text and the length, and the values of each
// bone. Then come the bits of the child values that a move changed. Whether a write went to the view and its end
// there follow, and then the options that the last move applied. Last come the options that the change forces
typedef struct
{
    int held;
    const CarcerMovableEntry *cell;
    unsigned long long length;
    Reddo2dPoseValues local[REDDO2D_BONES];
    unsigned int touched[REDDO2D_BONES];
    int put;
    Position end;
    unsigned int applied;
    unsigned int forced;
} SkeletonCompensate;

static SkeletonCompensate s_compensate;
// the vertices of an attachment after the move, kept here until the write has them in its text
static Reddo2dEditVertices s_compensate_made;

// The read of a move: the change of the bones, and the step of undo. Then come the run of the write, and whether the
// read of the text gave the move
typedef struct
{
    const SkeletonEditorBones *set;
    unsigned int drag;
    SkeletonEditorRun run;
    int made;
    int keyed;
} CompensateRead;

unsigned int skeleton_editor_compensating(void)
{
    return g_skeleton_editor.compensate & (REDDO2D_COMPENSATE_IMAGES | REDDO2D_COMPENSATE_BONES);
}

// the options that the change on now takes: those that are on, and those that it forces
static unsigned int compensate_options(void)
{
    return skeleton_editor_compensating() | s_compensate.forced;
}

unsigned int skeleton_editor_compensated(void)
{
    // a word lights only where its option is on
    return s_compensate.applied & skeleton_editor_compensating();
}

void skeleton_editor_compensate_forced(void)
{
    s_compensate.forced = REDDO2D_COMPENSATE_IMAGES | REDDO2D_COMPENSATE_BONES;
}

void r2d_skeleton_compensate_turned(const R2dSkeletonEditorCfg *args)
{
    g_skeleton_editor.compensate ^= args->at & (REDDO2D_COMPENSATE_IMAGES | REDDO2D_COMPENSATE_BONES);
}

// the kept text given back, and nothing kept of the press
static void compensate_dropped(void)
{
    if (s_compensate.cell != NULL)
    {
        (void)g_platform_guard->movable_buf_release(s_compensate.cell, g_skeleton_owner);
        s_compensate.cell = NULL;
    }
    s_compensate.held = 0;
    s_compensate.applied = 0u;
}

void skeleton_editor_compensate_released(void)
{
    compensate_dropped();
    s_compensate.forced = 0u;
}

// the values of each bone in the pose on show, and the deforms there, kept as those of the press
static void compensate_posed(const Reddo2dSkeleton *skeleton, void *context)
{
    (void)context;
    Reddo2dPose *const pose = skeleton_editor_vertices_posed(skeleton);
    if (pose == NULL)
    {
        return;
    }
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        s_compensate.local[at] = pose->bones[at].local;
    }
    skeleton_editor_deform_pressed();
    g_platform_guard->buf_release(pose, g_skeleton_owner);
    s_compensate.held = 1;
}

// the text of the view kept in a cell of the movable tier, which outlasts the call until the release
static void compensate_text_kept(const EachTextLengthCfg *args)
{
    // a text is under REDDO2D_FILE_BYTES, and so the bytes are far inside a size
    const size_t bytes = (size_t)args->length;
    s_compensate.cell = g_platform_guard->movable_buf_alloc(bytes, g_skeleton_owner);
    s_compensate.length = args->length;
    if ((s_compensate.cell != NULL) && g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                                           .cell = s_compensate.cell, .offset = 0u, .src = args->text, .bytes = bytes}))
    {
        (void)skeleton_editor_read(&(SkeletonEditorRead){
            .text = args->text, .length = args->length, .use = compensate_posed, .context = args->context});
    }
}

// The deforms of the move of `read` given to the pose on show in animate mode. An attachment takes one where the move
// changes it, or where Images keeps it in its place
static void compensate_deformed(const CompensateRead *read, const Reddo2dSkeleton *skeleton, Reddo2dPose *poses,
                                const unsigned long long *picks)
{
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        if (EMBED_CALL(reddo2d_edit_compensation.deformed, Reddo2dEditCfg, .poses = poses, .vertex_picks = picks,
                       .items_read = read->set->item, .count = read->set->items, .bones = read->set->rode,
                       .options = compensate_options(), .attachment = at, .vertices_out = &s_compensate_made))
        {
            skeleton_editor_deform_moved(skeleton, &poses[0], &s_compensate_made);
        }
    }
    if (g_skeleton_editor.auto_key != 0)
    {
        skeleton_editor_deform_keying();
    }
}

// Each changed bone and each child bone with a change given to the pose on show in animate mode
static void compensate_keyed(CompensateRead *read, const Reddo2dSkeleton *skeleton, const Reddo2dPose *to,
                             const unsigned int *changed)
{
    unsigned int bones[REDDO2D_BONES];
    unsigned int bits[REDDO2D_BONES];
    Reddo2dPoseValues values[REDDO2D_BONES];
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        // a value that a move before this one changed goes with it, also where it is back at the press
        s_compensate.touched[at] |= changed[at];
        if (s_compensate.touched[at] != 0u)
        {
            bones[count] = at;
            bits[count] = s_compensate.touched[at];
            values[count] = to->bones[at].local;
            count += 1u;
        }
    }
    read->keyed = skeleton_editor_chain_keyed(bones, count, values, bits, read->drag);
}

// The run of the write in setup mode into a cell of the temporary tier. The text, with the most that each statement and
// each number adds, bounds it
static void compensate_run_made(CompensateRead *read, const Reddo2dSkeleton *skeleton, Reddo2dPose *poses,
                                const unsigned long long *picks, const unsigned int *changed)
{
    const size_t statements = (size_t)skeleton->count.bones + skeleton->count.attachments;
    const size_t numbers = (size_t)skeleton->count.numbers + skeleton->count.links;
    // a changed mesh has its statement twice until the write takes the old one out
    const size_t heads = (read->set->items != 0u) ? (size_t)read->run.length : 0u;
    const size_t room =
        (size_t)read->run.length + heads + (statements * COMPENSATE_ADDS) + (numbers * COMPENSATE_NUMBER);
    read->run.cell = g_platform_guard->temporary_buf_alloc(room, g_skeleton_owner);
    if (read->run.cell == NULL)
    {
        return;
    }
    VerbaLinea out = mmgr_line_over(read->run.cell, room);
    unsigned int places[2] = {0u, 0u};
    unsigned int line = 0u;
    const int made = EMBED_CALL(reddo2d_edit_compensation.written, Reddo2dEditCfg, .text = read->run.text,
                                // a text under REDDO2D_FILE_BYTES fits an unsigned int
                                .length = (unsigned int)read->run.length, .poses = poses, .vertex_picks = picks,
                                .changed_read = changed, .items_read = read->set->item, .count = read->set->items,
                                .line = read->set->line, .bones = read->set->rode, .lines_out = &line,
                                .options = compensate_options(), .vertices_out = &s_compensate_made, .out = &out,
                                .places_out = places);
    skeleton_editor_run_made(&read->run, places, out.at, made ? line : 0u);
}

// the move of the read worked out from the press, in the skeleton of the text of the press
static void compensate_moved(const Reddo2dSkeleton *skeleton, void *context)
{
    CompensateRead *const read = (CompensateRead *)context;
    Reddo2dPose *const poses = g_platform_guard->temporary_buf_alloc(2u * sizeof(Reddo2dPose), g_skeleton_owner);
    if (poses == NULL)
    {
        return;
    }
    skeleton_editor_posed(skeleton, &poses[0]);
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        poses[0].bones[at].local = s_compensate.local[at];
    }
    skeleton_editor_deform_press_posed(&poses[0]);
    const SkeletonEditorBones *const set = read->set;
    unsigned int changed[REDDO2D_BONES] = {0u};
    unsigned long long picks[R2D_SKELETON_PICK_WORDS] = {0ULL};
    Reddo2dPoseValues values[REDDO2D_BONES];
    for (unsigned int at = 0u; at < set->count; at += 1u)
    {
        const unsigned int bone = set->bones[at] % REDDO2D_BONES;
        values[bone] = set->values[at];
        changed[bone] = set->changed[at];
        picks[bone / 64u] |= 1ULL << (bone % 64u);
    }
    const unsigned int options =
        EMBED_CALL(reddo2d_edit_compensation.posed, Reddo2dEditCfg, .poses = poses, .vertex_picks = picks,
                   .values_read = values, .options = compensate_options(), .changed_out = changed);
    s_compensate.applied = options;
    if (g_skeleton_editor.mode == R2D_SKELETON_EDITOR_ANIMATE)
    {
        compensate_deformed(read, skeleton, poses, picks);
        compensate_keyed(read, skeleton, &poses[1], changed);
    }
    else
    {
        compensate_run_made(read, skeleton, poses, picks, changed);
    }
    read->made = 1;
    g_platform_guard->buf_release(poses, g_skeleton_owner);
}

// The run of `read` put into the view `key`. Each run of a drag starts at the same line, and it takes the place of the
// run before it. 1 where the text changed
static int compensate_run_put(const char *key, CompensateRead *read)
{
    SkeletonEditorRun *const run = &read->run;
    if ((run->cell == NULL) || (run->line == 0u))
    {
        return (int)skeleton_editor_run_put(key, run);
    }
    run->ends[1] = s_compensate.put ? s_compensate.end : run->ends[1];
    // the end of the run counts from its first line, which it takes from column 0
    Position end = {0ULL, 0ULL};
    skeleton_editor_text_end(run->cell, run->bytes, &end.line, &end.col);
    end.line += run->ends[0].line;
    const int put = skeleton_editor_run_put(key, run) != 0u;
    s_compensate.end = put ? end : s_compensate.end;
    s_compensate.put = s_compensate.put || put;
    if (put)
    {
        // the cursor goes back to the statement of the bone, and the bone stays the selection
        skeleton_editor_cursor_placed(key, run->line);
    }
    return put;
}

int skeleton_editor_compensate_moved(const char *key, const SkeletonEditorBones *set, unsigned int drag, int *changes)
{
    if ((compensate_options() == 0u) && (set->items == 0u))
    {
        return 0;
    }
    const int selected = skeleton_editor_picks_held();
    if (!s_compensate.held)
    {
        compensate_dropped();
        s_compensate.put = 0;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = s_compensate.touched, .val = 0, .bytes = sizeof(s_compensate.touched));
        (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = compensate_text_kept,
                         .context = NULL);
    }
    // a text is under REDDO2D_FILE_BYTES, and so the bytes are far inside a size
    const size_t bytes = (size_t)s_compensate.length;
    char *const text = s_compensate.held ? g_platform_guard->temporary_buf_alloc(bytes, g_skeleton_owner) : NULL;
    if (text == NULL)
    {
        return 0;
    }
    CompensateRead read = {.set = set, .drag = drag};
    read.run.text = text;
    read.run.length = s_compensate.length;
    read.run.drag = drag;
    if (g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_compensate.cell, .offset = 0u, .dst = text, .bytes = bytes}))
    {
        (void)skeleton_editor_read(&(SkeletonEditorRead){
            .text = text, .length = s_compensate.length, .use = compensate_moved, .context = &read});
    }
    if (read.made)
    {
        const int animate = g_skeleton_editor.mode == R2D_SKELETON_EDITOR_ANIMATE;
        *changes = animate ? read.keyed : compensate_run_put(key, &read);
        if (selected && !animate && *changes)
        {
            // the statement can have a new line, and the selection stays with it
            g_skeleton_editor.pick_cursor = skeleton_editor_cursor_line() - 1ULL;
        }
    }
    g_platform_guard->buf_release(text, g_skeleton_owner);
    return read.made;
}
