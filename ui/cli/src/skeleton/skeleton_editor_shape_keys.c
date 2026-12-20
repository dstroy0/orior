// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_shape_keys.c: Closed and Constant Speed of Spine, which turn the keys `closed` and `constantSpeed`
// of the statement of the selected path. The block of the path takes the new key in its first line as one replace
#include "skeleton_editor_internal.h"

#include "../../../../includes/editor/view.h"
#include "memoria_operor/memoria_operor.h"

// the keys of the statement of a path that Closed and Constant Speed turn, in the order of CLI_SKELETON_SHAPE_*
static const char *const s_shape_keys[CLI_SKELETON_SHAPE_KEYS] = {"closed", "constantSpeed"};
static const unsigned int s_shape_values[CLI_SKELETON_SHAPE_KEYS] = {REDDO2D_ATTACHMENT_CLOSED,
                                                                     REDDO2D_ATTACHMENT_CONSTANT_SPEED};

// The block `block` of `length` bytes and `lines` lines, at the line `line` from 1, kept on the write. Its first line
// takes the key `key` of CLI_SKELETON_SHAPE_* at the value `value`
static void vertices_block_keyed(const SkeletonVertexRead *read, const char *block, size_t length, unsigned int lines,
                                 unsigned int line, unsigned int key, unsigned int value)
{
    const char *const next = EMBED_CALL(memor.chr, MemoriaCfg, .src = block, .val = '\n', .bytes = length);
    const char *const rest = (next != NULL) ? next : block + length;
    VerbaLinea out = skeleton_editor_vertices_write_over();
    // the first line of a block under SKELETON_VERTEX_BLOCK_BYTES fits an unsigned int
    const unsigned int header = (unsigned int)(rest - block);
    if (!EMBED_CALL(reddo2d_edit.attachment_keyed, Reddo2dEditCfg, .text = block, .length = header,
                    .key_word = s_shape_keys[key], .value_word = (value != 0u) ? "true" : "false", .out = &out))
    {
        return;
    }
    // the rest of the block lies inside it
    const size_t tail = length - (size_t)(rest - block);
    if (mmgr_line_put_n(&out, rest, tail) != tail)
    {
        return;
    }
    skeleton_editor_vertices_span_kept(read, line, lines, &out);
    // the strip shows the new value before the next bake of the text
    unsigned int *const shown[CLI_SKELETON_SHAPE_KEYS] = {&g_skeleton_editor.shape_closed,
                                                          &g_skeleton_editor.shape_constant};
    *shown[key] = value;
}

void skeleton_editor_vertices_keyed_put(const SkeletonVertexRead *read, const Reddo2dSkeleton *skeleton,
                                        const Reddo2dEditVertices *made, unsigned int line, unsigned int key)
{
    char *const block = (key < CLI_SKELETON_SHAPE_KEYS)
                            ? g_platform_guard->temporary_buf_alloc(SKELETON_VERTEX_BLOCK_BYTES, g_skeleton_owner)
                            : NULL;
    if (block == NULL)
    {
        return;
    }
    const unsigned int values[CLI_SKELETON_SHAPE_KEYS] = {made->closed, made->constant};
    VerbaLinea whole = mmgr_line_over(block, SKELETON_VERTEX_BLOCK_BYTES);
    unsigned int lines = 0u;
    if (EMBED_CALL(reddo2d_edit.vertices_written, Reddo2dEditCfg, .text = read->text, .length = read->length,
                   .line = line, .skeleton_read = skeleton, .vertices_read = made, .out = &whole, .lines_out = &lines))
    {
        vertices_block_keyed(read, block, whole.at, lines, line, key, values[key]);
    }
    g_platform_guard->buf_release(block, g_skeleton_owner);
}

// The block of the selected path written again with the key of the read turned. A path whose speed is not constant
// takes its `lengths` again, as Spine measures them with the new key. The selection keeps the new value
static void vertices_keyed(const Reddo2dSkeleton *skeleton, void *context)
{
    const SkeletonVertexRead *const read = (const SkeletonVertexRead *)context;
    Reddo2dPose *const pose = skeleton_editor_vertices_posed(skeleton);
    if (pose == NULL)
    {
        return;
    }
    const unsigned int at = skeleton_editor_vertices_shown(skeleton, pose);
    Reddo2dEditVertices *const made = skeleton_editor_vertices_made();
    const int taken = (at != REDDO2D_NONE) && (skeleton->attachments[at].type == REDDO2D_ATTACHMENT_PATH) &&
                      EMBED_CALL(reddo2d_edit.vertices_taken, Reddo2dEditCfg, .pose_read = pose,
                                 .slot = g_skeleton_editor.shape - 1u, .vertices_out = made);
    g_platform_guard->buf_release(pose, g_skeleton_owner);
    if (!taken)
    {
        return;
    }
    const Reddo2dAttachment *const attachment = &skeleton->attachments[at];
    const int on = attachment->value[s_shape_values[read->at]] != 0.0;
    unsigned int *const values[CLI_SKELETON_SHAPE_KEYS] = {&made->closed, &made->constant};
    *values[read->at] = on ? 0u : 1u;
    skeleton_editor_vertices_keyed_put(read, skeleton, made, attachment->line, read->at);
}

int cli_skeleton_vertices_keyed(const CliSkeletonEditorCfg *args)
{
    if (args->at >= CLI_SKELETON_SHAPE_KEYS)
    {
        return 0;
    }
    SkeletonVertexRead read = {.use = vertices_keyed, .at = args->at};
    skeleton_editor_vertices_write_emptied();
    skeleton_editor_vertices_each(args->key, &read);
    return skeleton_editor_vertices_replaced(args->key, VIEW_DRAG_NONE);
}
