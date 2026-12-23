// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_position.c: the position handle of a path in the viewport, as in Spine. While a path is the
// selection, each path constraint with that path as its target has a handle at its position. A drag of the handle puts
// the position at the place on the path nearest to the pointer.
//
// Setup mode writes the position into the statement, and one press with its drag undoes as one step. In animate mode
// the position is a change that no key holds, which Auto Key keys at once and K keys.
//
// The handles come from a pose of the text. The read runs again only where the text, the pose on show or the selection
// is new. A playback shows no handle, as each of its frames is on show for a few milliseconds
#include "skeleton_editor_internal.h"

#include "../../../includes/editor/document.h"
#include "../../../includes/editor/view.h"
#include "../../../includes/platform/platform.h"
#include "../../../includes/reddo/reddo2d/skeleton.h"
#include "memoria_operor/memoria_operor.h"

// the marks of what the last read saw
#define POSITION_MARKS 8u

// The marks and the handles on show, with the place in the table and the line of the constraint of each one. Then come
// the handle that a press holds from 1, and the way from the press to its place. Last come the place of the press,
// whether a move left it, and whether a write went to the view
typedef struct
{
    unsigned long long marks[POSITION_MARKS];
    R2dSkeletonPosition handles[REDDO2D_CONSTRAINTS];
    unsigned int constraints[REDDO2D_CONSTRAINTS];
    unsigned int lines[REDDO2D_CONSTRAINTS];
    unsigned int count;
    unsigned int held;
    float way[2];
    float from[2];
    int moved;
    int written;
} SkeletonPosition;

static SkeletonPosition s_position;

// The read of a move: the constraint, the place of the pointer, whether the path gave a position, and that position
typedef struct
{
    unsigned int constraint;
    float x;
    float y;
    int found;
    float position;
} PositionRead;

// the handles of the selected path of `skeleton`
static void position_handles_read(const Reddo2dSkeleton *skeleton, void *context)
{
    (void)context;
    Reddo2dPose *const pose = skeleton_editor_vertices_posed(skeleton);
    if (pose == NULL)
    {
        return;
    }
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        const Reddo2dConstraint *const constraint = &skeleton->constraints[at];
        const int own = (constraint->kind == REDDO2D_CONSTRAINT_PATH) && (constraint->links != 0u) &&
                        ((REDDO2D_SKELETON_INDEX(constraint->target) + 1u) == g_skeleton_editor.shape);
        R2dSkeletonPosition *const handle = &s_position.handles[s_position.count % REDDO2D_CONSTRAINTS];
        const unsigned int shape = own ? EMBED_CALL(reddo2d_path.handle, Reddo2dPoseCfg, .pose_read = pose,
                                                    .constraint = at, .positions_out = handle->places)
                                       : REDDO2D_PATH_NONE;
        if (shape != REDDO2D_PATH_NONE)
        {
            handle->open = shape == REDDO2D_PATH_OPEN;
            handle->bone = REDDO2D_SKELETON_INDEX(skeleton->links[constraint->first_link]);
            s_position.constraints[s_position.count] = at;
            s_position.lines[s_position.count] = constraint->line;
            s_position.count += 1u;
        }
    }
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

static void position_handles_text(const EachTextLengthCfg *args)
{
    (void)skeleton_editor_read(&(SkeletonEditorRead){
        .text = args->text, .length = args->length, .use = position_handles_read, .context = args->context});
}

// the position nearest to the pointer of the read `context`, on the path of its constraint
static void position_nearest_read(const Reddo2dSkeleton *skeleton, void *context)
{
    PositionRead *const read = (PositionRead *)context;
    Reddo2dPose *const pose = skeleton_editor_vertices_posed(skeleton);
    if (pose == NULL)
    {
        return;
    }
    read->found = EMBED_CALL(reddo2d_path.nearest, Reddo2dPoseCfg, .pose_read = pose, .constraint = read->constraint,
                             .x = read->x, .y = read->y, .positions_out = &read->position);
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

static void position_nearest_text(const EachTextLengthCfg *args)
{
    (void)skeleton_editor_read(&(SkeletonEditorRead){
        .text = args->text, .length = args->length, .use = position_nearest_read, .context = args->context});
}

const R2dSkeletonPosition *skeleton_editor_positions(unsigned int *count_out)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    DocumentMarks marks;
    const int placed = (editor->key[0] != '\0') && document_marks(editor->key, &marks);
    const int shows = placed && editor->framed && !editor->playing && (editor->shape != 0u) &&
                      (editor->shape_type == REDDO2D_ATTACHMENT_PATH);
    const unsigned long long seen[POSITION_MARKS] = {
        shows ? 1ULL : 0ULL, shows ? marks.serial : 0ULL, editor->mode,       editor->at, editor->shape,
        editor->skin,        editor->pose_serial,         editor->span.frames};
    if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = seen, .other = s_position.marks, .bytes = sizeof(seen)) != 0)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_position.marks, .src = seen, .bytes = sizeof(seen));
        s_position.count = 0u;
        if (shows)
        {
            (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = editor->key, .each = position_handles_text,
                             .context = NULL);
        }
    }
    *count_out = s_position.count;
    return s_position.handles;
}

int r2d_skeleton_position_pressed(const R2dSkeletonEditorCfg *args)
{
    unsigned int count = 0u;
    const R2dSkeletonPosition *const handles = skeleton_editor_positions(&count);
    float nearest = args->grip * args->grip;
    unsigned int found = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const float across = handles[at].places[0] - args->x;
        const float down = handles[at].places[1] - args->y;
        const float far = (across * across) + (down * down);
        const int nearer = far <= nearest;
        nearest = nearer ? far : nearest;
        found = nearer ? (at + 1u) : found;
    }
    if (found == 0u)
    {
        return 0;
    }
    s_position.held = found;
    s_position.from[0] = args->x;
    s_position.from[1] = args->y;
    s_position.way[0] = handles[found - 1u].places[0] - args->x;
    s_position.way[1] = handles[found - 1u].places[1] - args->y;
    s_position.moved = 0;
    s_position.written = 0;
    return 1;
}

int skeleton_editor_position_held(void)
{
    return s_position.held != 0u;
}

int skeleton_editor_position_dragged(const R2dSkeletonEditorCfg *args)
{
    // a move that stays at the press writes nothing until the drag writes once
    s_position.moved = s_position.moved || (args->x != s_position.from[0]) || (args->y != s_position.from[1]);
    if (!s_position.moved)
    {
        return 0;
    }
    const unsigned int handle = s_position.held - 1u;
    PositionRead read = {.constraint = s_position.constraints[handle],
                         .x = args->x + s_position.way[0],
                         .y = args->y + s_position.way[1]};
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = position_nearest_text,
                     .context = &read);
    if (!read.found)
    {
        return 0;
    }
    const int taken =
        skeleton_editor_constraint_positioned(read.constraint, s_position.lines[handle], (double)read.position,
                                              s_position.written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN);
    s_position.written = s_position.written || taken;
    // the frame on show follows each move of animate mode, also where no key takes it
    return taken || (g_skeleton_editor.mode == R2D_SKELETON_EDITOR_ANIMATE);
}

void skeleton_editor_position_released(void)
{
    s_position.held = 0u;
}
