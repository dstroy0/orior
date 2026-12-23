// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_resize.c: the image resize of Spine for a mesh. The statement of a mesh holds the size of its image.
// An image that the last bake found larger than that opens a pane with the question of Spine.
//
// Yes scales the texture coordinates, and so the image contents keep their size. No leaves the mesh as it is. The
// statement takes the new size with each answer, as one step of undo. The question shows in setup mode, for one mesh at
// a time, and not while Edit Mesh or the pane of Duplicate is open
#include "skeleton_editor_mesh_internal.h"

#include "../../../includes/editor/view.h"
#include "memoria_operor/memoria_operor.h"

// the pixels that an image must grow by. The size in the text can have a part of a pixel
#define RESIZE_LEAST 1.0

// 1 where the image of the mesh `attachment` is larger than the size of its statement, with its size in `size_out`
static int resize_larger(const Reddo2dAttachment *attachment, float *size_out)
{
    const unsigned int sides = (1u << REDDO2D_ATTACHMENT_WIDTH) | (1u << REDDO2D_ATTACHMENT_HEIGHT);
    if ((attachment->type != REDDO2D_ATTACHMENT_MESH) || ((attachment->given & sides) != sides))
    {
        return 0;
    }
    skeleton_editor_mesh_image_read(attachment, size_out);
    // a float widens to a double with no loss
    const double wider = (double)size_out[0] - attachment->value[REDDO2D_ATTACHMENT_WIDTH];
    const double taller = (double)size_out[1] - attachment->value[REDDO2D_ATTACHMENT_HEIGHT];
    // an image that the store does not have is 0 by 0
    return (size_out[0] > 0.0f) && (size_out[1] > 0.0f) && ((wider >= RESIZE_LEAST) || (taller >= RESIZE_LEAST));
}

void skeleton_editor_resize_followed(const Reddo2dSkeleton *skeleton)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    editor->resize_line = 0u;
    for (unsigned int at = 0u; (editor->resize_line == 0u) && (at < skeleton->count.attachments); at += 1u)
    {
        const Reddo2dAttachment *const attachment = &skeleton->attachments[at];
        if (resize_larger(attachment, editor->resize_size))
        {
            editor->resize_line = attachment->line;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = editor->resize_name, .src = attachment->name,
                       .bytes = sizeof(editor->resize_name));
        }
    }
}

const char *skeleton_editor_resize_shown(void)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const int open = (editor->resize_line != 0u) && (editor->mode == R2D_SKELETON_EDITOR_SETUP) &&
                     !editor->duplicate_open && (skeleton_editor_mesh_editing() == 0u);
    return open ? editor->resize_name : NULL;
}

unsigned int r2d_skeleton_resize_answered(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if (skeleton_editor_resize_shown() == NULL)
    {
        return 0u;
    }
    const Reddo2dEditCfg change = {.image_width = editor->resize_size[0],
                                   .image_height = editor->resize_size[1],
                                   .options = (args->at != 0u) ? REDDO2D_MESH_CONTENTS : 0u};
    const unsigned int line = skeleton_editor_mesh_line_changed(args->key, editor->resize_line,
                                                                reddo2d_edit_mesh.resized, &change, VIEW_DRAG_NONE);
    editor->resize_line = 0u;
    if (line != 0u)
    {
        // the rows take their new lines, and the next mesh with a larger image has its question
        skeleton_editor_tree_read();
    }
    return line;
}
