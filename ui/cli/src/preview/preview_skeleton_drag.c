// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// preview_skeleton_drag.c: the drag of a bone in the preview of a skeleton. A press on a bone reads the text of the
// view once. It poses the setup as the bake does, and begins a drag of the bone (edit.h). The read takes its tables and
// its pose each in a temporary cell, and gives both back.
//
// Each move gives the bone its new values, and the statement of the bone takes them. The statement is a line of the
// text, and the view takes the new line as one replace
#include "preview_skeleton_internal.h"

#include "../../../../includes/reddo2d/edit.h"
#include "../../../../includes/text/text.h"
#include "../editor/document.h"
#include "../editor/view.h"
#include "memoria_operor/memoria_operor.h"

// the bytes of a statement of a bone that a drag writes at most
#define PREVIEW_DRAG_LINE_BYTES 1024u

_Static_assert(PREVIEW_SKELETON_TOOLS == REDDO2D_TOOLS, "the tool row names each tool of the drag");
_Static_assert(PREVIEW_SKELETON_WORDS == REDDO2D_TOOLS + REDDO2D_AXES, "the tool row names each axes of the drag");

// The drag that a press began: whether one holds, and the line of the statement of its bone, from 0. Then whether a
// write of it went to the view, and the place of the press in the units of the items. Last comes the drag of the edit
typedef struct
{
    int held;
    unsigned long long line;
    int written;
    int x;
    int y;
    Reddo2dEditDrag drag;
} PreviewDrag;

static PreviewDrag s_preview_drag;

// The read of a press: the place of the press in the units of the pose. Then the line of the statement of the bone,
// from 0, and whether the drag began
typedef struct
{
    float x;
    float y;
    unsigned long long line;
    int begun;
} PreviewDragRead;

// The write of a move: the values of the bone and the bits of those that changed, and the line of the statement. Then
// the new line, its length, and the UTF-16 units of the line that it replaces. Last, whether the line changed
typedef struct
{
    const Reddo2dPoseValues *values;
    unsigned int changed;
    unsigned long long line;
    char put[PREVIEW_DRAG_LINE_BYTES];
    unsigned long long length;
    unsigned long long units;
    int differs;
} PreviewDragWrite;

// The place `place` in the units of the items, along an extent of `extent` from `start`, as a place of the pose. The
// frame of the setup is `size` pixels along that extent, one pixel to a unit of the pose
static float drag_place(int place, int start, int extent, unsigned int size)
{
    // a place and a size of a frame are a few thousand pixels, far inside a float
    return ((float)(place - start) * (float)size) / (float)((extent > 0) ? extent : 1);
}

// The setup of the skeleton in the text of the view posed into a pose of a temporary cell. The drag of the bone then
// begins from that pose. The statement of that bone is at the line of the read
static void drag_text_read(const CliEachTextLengthCfg *args)
{
    PreviewDragRead *const read = (PreviewDragRead *)args->context;
    const PreviewSkeleton *const state = &g_preview_skeleton;
    Reddo2dSkeletonCounts counts;
    // a text under REDDO2D_FILE_BYTES fits an unsigned int
    const unsigned int length = (unsigned int)args->length;
    if ((args->length >= REDDO2D_FILE_BYTES) ||
        (EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = args->text, .length = length,
                    .counts_out = &counts) != REDDO2D_READ))
    {
        return;
    }
    // the tables of a text under REDDO2D_FILE_BYTES fit a size_t
    const size_t bytes = (size_t)EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts);
    void *const cell = g_platform_guard->temporary_buf_alloc(bytes, g_cli_preview_owner);
    Reddo2dPose *const pose = g_platform_guard->temporary_buf_alloc(sizeof(Reddo2dPose), g_cli_preview_owner);
    Reddo2dSkeleton skeleton;
    unsigned int line = 0u;
    if ((cell != NULL) && (pose != NULL))
    {
        EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = cell, .skeleton = &skeleton);
        const unsigned int answer =
            EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = args->text, .length = length,
                       .skeleton = &skeleton, .owner = g_cli_preview_owner, .line_out = &line);
        unsigned int bone = REDDO2D_NONE;
        // the lines of a skeleton count from 1
        for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < skeleton.count.bones); at += 1u)
        {
            bone = ((unsigned long long)skeleton.bones[at].line == read->line + 1ULL) ? at : bone;
        }
        if (bone != REDDO2D_NONE)
        {
            // the place of the box of a skeleton is far inside the range of a float
            EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = &skeleton, .pose = pose,
                       .skin = REDDO2D_NONE, .x = (float)-skeleton.x, .y = (float)-skeleton.y);
            EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = pose);
            EMBED_CALL(reddo2d_edit.begun, Reddo2dEditCfg, .pose_read = pose, .bone = bone, .tool = state->tool,
                       .axes = state->axes, .x = read->x, .y = read->y, .drag = &s_preview_drag.drag);
            read->begun = 1;
        }
    }
    if (pose != NULL)
    {
        g_platform_guard->buf_release(pose, g_cli_preview_owner);
    }
    if (cell != NULL)
    {
        g_platform_guard->buf_release(cell, g_cli_preview_owner);
    }
}

int cli_preview_skeleton_grabbed(const CliPreviewSkeletonCfg *args)
{
    const PreviewSkeleton *const state = &g_preview_skeleton;
    PreviewDragRead read = {drag_place(args->x, state->box_x, state->box_width, state->head.width),
                            drag_place(args->y, state->box_y, state->box_height, state->head.height), args->line, 0};
    s_preview_drag.held = 0;
    (void)EMBED_CALL(cli_document_key.text_each, CliDocumentKeyCfg, .key = args->key, .each = drag_text_read,
                     .context = &read);
    s_preview_drag.held = read.begun;
    s_preview_drag.line = args->line;
    s_preview_drag.written = 0;
    s_preview_drag.x = args->x;
    s_preview_drag.y = args->y;
    return read.begun;
}

// The statement at the line of the write found in the text of the view, and its new line written. The view takes the
// line after the walk of its text ends
static void drag_line_written(const CliEachTextLengthCfg *args)
{
    PreviewDragWrite *const write = (PreviewDragWrite *)args->context;
    const char *const end = args->text + args->length;
    const char *from = args->text;
    // the walk jumps from each line end to the next
    for (unsigned long long at = 0ULL; (at < write->line) && (from != NULL); at += 1ULL)
    {
        const char *const next =
            EMBED_CALL(memor.chr, MemoriaCfg, .src = from, .val = '\n', .bytes = (size_t)(end - from));
        from = (next != NULL) ? next + 1 : NULL;
    }
    if (from == NULL)
    {
        return;
    }
    const char *const stop = EMBED_CALL(memor.chr, MemoriaCfg, .src = from, .val = '\n', .bytes = (size_t)(end - from));
    // a line of a text under REDDO2D_FILE_BYTES fits an unsigned int
    const unsigned int length = (unsigned int)(((stop != NULL) ? stop : end) - from);
    VerbaLinea out = mmgr_line_over(write->put, sizeof(write->put));
    if (!EMBED_CALL(reddo2d_edit.written, Reddo2dEditCfg, .text = from, .length = length, .values_read = write->values,
                    .changed = write->changed, .out = &out))
    {
        return;
    }
    write->length = out.at;
    write->units = EMBED_CALL(cli_text_size_byte.units, CliTextSizeByteCfg, .text = from, .size = length);
    write->differs = (out.at != length) ||
                     (EMBED_CALL(memor.cmp, MemoriaCfg, .src = write->put, .other = from, .bytes = length) != 0);
}

int cli_preview_skeleton_dragged(const CliPreviewSkeletonCfg *args)
{
    const PreviewSkeleton *const state = &g_preview_skeleton;
    // a move that stays at the press writes nothing until the drag writes once
    const int still = !s_preview_drag.written && (args->x == s_preview_drag.x) && (args->y == s_preview_drag.y);
    if (!s_preview_drag.held || still)
    {
        return 0;
    }
    // the grip of a press in the units of the pose: one pixel of the frame is one unit
    const float grip =
        (CLI_PREVIEW_SKELETON_GRIP * (float)state->head.width) / (float)((state->box_width > 0) ? state->box_width : 1);
    Reddo2dPoseValues values;
    const unsigned int changed =
        EMBED_CALL(reddo2d_edit.moved, Reddo2dEditCfg, .drag = &s_preview_drag.drag,
                   .x = drag_place(args->x, state->box_x, state->box_width, state->head.width),
                   .y = drag_place(args->y, state->box_y, state->box_height, state->head.height), .grip = grip,
                   .values_out = &values);
    PreviewDragWrite write = {.values = &values, .changed = changed, .line = s_preview_drag.line};
    (void)EMBED_CALL(cli_document_key.text_each, CliDocumentKeyCfg, .key = args->key, .each = drag_line_written,
                     .context = &write);
    if (!write.differs)
    {
        return 0;
    }
    const CliViewInput replaced = {.type = CLI_VIEW_REPLACE,
                                   .text = write.put,
                                   .length = write.length,
                                   .from = {s_preview_drag.line, 0ULL},
                                   .to = {s_preview_drag.line, write.units},
                                   .drag = s_preview_drag.written ? CLI_VIEW_DRAG_MOVED : CLI_VIEW_DRAG_BEGUN};
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
    const int taken = EMBED_CALL(cli_view_input_table.input, CliViewInputCfg, .key = args->key, .input = &replaced,
                                 .err_msg = &err_msg) != 0;
    s_preview_drag.written = s_preview_drag.written || taken;
    return taken;
}
