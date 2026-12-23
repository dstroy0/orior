// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_mesh.c: Mesh of Spine for the picked attachment of the tree, in setup mode. It turns a region into a
// mesh with a vertex in each corner, and a mesh back into its region (edit_mesh.c). Each change is one step of undo,
// and the attachment stays the pick.
//
// A region can leave out its size, and its image then gives it. The last bake of the file holds the size of each image
#include "skeleton_editor_internal.h"

#include "../../../includes/editor/document.h"
#include "../../../includes/platform/platform.h"
#include "../../../includes/reddo/reddo2d/edit_mesh.h"

// the bytes that a mesh of four corners or the transform of a region adds at most, past the bytes of the text
#define MESH_ADDS 1024u

// the read of a change: the run of the text that it changes, and the line of the picked attachment
typedef struct
{
    SkeletonEditorRun run;
    unsigned int line;
} MeshRead;

unsigned int skeleton_editor_mesh_offered(void)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const int held = (editor->mode == R2D_SKELETON_EDITOR_SETUP) && skeleton_editor_attachment_held();
    return held ? editor->tree[editor->attachment_row].mesh : R2D_SKELETON_MESH_NONE;
}

void skeleton_editor_mesh_image_read(const Reddo2dAttachment *attachment, float *size_out)
{
    Reddo2dBakeImage image = {.width = 0u, .height = 0u};
    const int found = EMBED_CALL(r2d_sheets.image, CliServersSheetsCfg, .path = g_skeleton_editor.path,
                                 .name = attachment->path, .image_out = &image);
    // The side of an image is under 2 to the 24, and a float holds it whole. The attachment can give its size, and the
    // change refuses one with no size
    size_out[0] = found ? (float)image.width : 0.0f;
    size_out[1] = found ? (float)image.height : 0.0f;
}

// The change of the picked attachment in `skeleton` into a cell of the temporary tier
static void mesh_change_made(const Reddo2dSkeleton *skeleton, void *context)
{
    MeshRead *const read = (MeshRead *)context;
    unsigned int at = 0u;
    while ((at < skeleton->count.attachments) && (skeleton->attachments[at].line != read->line))
    {
        at += 1u;
    }
    if (at == skeleton->count.attachments)
    {
        return;
    }
    const Reddo2dAttachment *const attachment = &skeleton->attachments[at];
    float size[2];
    skeleton_editor_mesh_image_read(attachment, size);
    // a text is under REDDO2D_FILE_BYTES, and so the bytes are far inside a size
    const size_t room = (size_t)read->run.length + MESH_ADDS;
    Reddo2dPose *const pose = skeleton_editor_vertices_posed(skeleton);
    read->run.cell = (pose != NULL) ? g_platform_guard->temporary_buf_alloc(room, g_skeleton_owner) : NULL;
    if (read->run.cell != NULL)
    {
        VerbaLinea out = mmgr_line_over(read->run.cell, room);
        unsigned int places[2] = {0u, 0u};
        unsigned int line = 0u;
        int (*const change)(const Reddo2dEditCfg *) =
            (attachment->type == REDDO2D_ATTACHMENT_REGION) ? reddo2d_edit_mesh.made : reddo2d_edit_mesh.unmade;
        const int made = EMBED_CALL(
            change, Reddo2dEditCfg, .skeleton_read = skeleton, .pose_read = pose, .text = read->run.text,
            // a text under REDDO2D_FILE_BYTES fits an unsigned int
            .length = (unsigned int)read->run.length, .attachment = at, .image_width = size[0], .image_height = size[1],
            .out = &out, .places_out = places, .lines_out = &line, .owner = g_skeleton_owner);
        skeleton_editor_run_made(&read->run, places, out.at, made ? line : 0u);
    }
    if (pose != NULL)
    {
        g_platform_guard->buf_release(pose, g_skeleton_owner);
    }
}

static void mesh_text_read(const EachTextLengthCfg *args)
{
    MeshRead *const read = (MeshRead *)args->context;
    read->run.text = args->text;
    read->run.length = args->length;
    (void)skeleton_editor_read(
        &(SkeletonEditorRead){.text = args->text, .length = args->length, .use = mesh_change_made, .context = read});
}

unsigned int r2d_skeleton_mesh_turned(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const unsigned int offered = skeleton_editor_mesh_offered();
    // a linked mesh takes the vertices of its parent, and so it does not become a region
    if ((offered != R2D_SKELETON_MESH_OFF) && (offered != R2D_SKELETON_MESH_ON))
    {
        return 0u;
    }
    MeshRead read = {.line = editor->tree[editor->attachment_row].line};
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = mesh_text_read,
                     .context = &read);
    const unsigned int line = skeleton_editor_run_put(args->key, &read.run);
    if (line != 0u)
    {
        // The rows take their new lines and Mesh its new state before the next bake. A new mesh is the selection of the
        // viewport, and a region is not
        skeleton_editor_tree_read();
        EMBED_CALL(r2d_skeleton_vertices.shaped, R2dSkeletonEditorCfg, .key = args->key, .line = line);
    }
    return line;
}
