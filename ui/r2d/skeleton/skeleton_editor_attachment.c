// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_attachment.c: `New Bounding Box`, `New Clipping`, `New Path` and `New Point` of Spine. They show in
// the Inspector in setup mode while a bone or a `slot` is the pick. The new attachment goes into the text as one step
// of undo (edit_attachment.c). The edit of an outline then turns on with the New tool, and each press in the viewport
// puts a vertex
#include "skeleton_editor_internal.h"

#include "../../../includes/editor/document.h"
#include "../../../includes/platform/platform.h"

// the bytes that the two statements and a new skin add at most: six names and the words between them
#define BOX_ADDS ((6u * REDDO2D_CHAIN_BYTES) + 256u)

// The read of a new attachment: the run of the text that it changes, its type, and the `slot` or the bone of the pick.
// A new linked mesh has the line of the picked mesh in place of them
typedef struct
{
    SkeletonEditorRun run;
    unsigned int type;
    unsigned int slot;
    unsigned int bone;
    unsigned int line;
} BoxRead;

int skeleton_editor_new_offered(void)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const int bone = (editor->link_kind == REDDO2D_TREE_BONE) && !editor->skin_adding && skeleton_editor_link_held();
    return (editor->mode == R2D_SKELETON_EDITOR_SETUP) && ((editor->slot_picked != REDDO2D_NONE) || bone);
}

// The change of the new attachment in `skeleton` into a cell of the temporary tier. The run holds text of the file
// and the new statements. Thus the text and the new statements bound it
static void box_change_made(const Reddo2dSkeleton *skeleton, void *context)
{
    BoxRead *const read = (BoxRead *)context;
    unsigned int mesh = 0u;
    while ((mesh < skeleton->count.attachments) && (skeleton->attachments[mesh].line != read->line))
    {
        mesh += 1u;
    }
    const int links = read->type == REDDO2D_ATTACHMENT_LINKEDMESH;
    if (links && (mesh == skeleton->count.attachments))
    {
        return;
    }
    // a text is under REDDO2D_FILE_BYTES, and so the bytes are far inside a size
    const size_t room = (size_t)read->run.length + BOX_ADDS;
    read->run.cell = g_platform_guard->temporary_buf_alloc(room, g_skeleton_owner);
    if (read->run.cell == NULL)
    {
        return;
    }
    VerbaLinea out = mmgr_line_over(read->run.cell, room);
    unsigned int places[2] = {0u, 0u};
    unsigned int line = 0u;
    const int made = EMBED_CALL(reddo2d_edit.attachment_made, Reddo2dEditCfg, .skeleton_read = skeleton,
                                .options = read->type, .text = read->run.text, .length = (unsigned int)read->run.length,
                                .slot = links ? skeleton->attachments[mesh].slot : read->slot, .attachment = mesh,
                                .bone = read->bone, .out = &out, .places_out = places, .lines_out = &line);
    skeleton_editor_run_made(&read->run, places, out.at, made ? line : 0u);
}

static void box_text_read(const EachTextLengthCfg *args)
{
    BoxRead *const read = (BoxRead *)args->context;
    read->run.text = args->text;
    read->run.length = args->length;
    (void)skeleton_editor_read(
        &(SkeletonEditorRead){.text = args->text, .length = args->length, .use = box_change_made, .context = read});
}

unsigned int r2d_skeleton_paths_made(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if (!skeleton_editor_new_offered())
    {
        return 0u;
    }
    const int slotted = editor->slot_picked != REDDO2D_NONE;
    BoxRead read = {.type = args->at, .slot = editor->slot_picked, .bone = slotted ? REDDO2D_NONE : editor->link_place};
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = box_text_read, .context = &read);
    const unsigned int line = skeleton_editor_run_put(args->key, &read.run);
    if (line == 0u)
    {
        return 0u;
    }
    // the new attachment is the selection, and its row takes the light from the row of the pick
    editor->slot_picked = REDDO2D_NONE;
    editor->slot_row = REDDO2D_NONE;
    EMBED_CALL(r2d_skeleton_vertices.shaped, R2dSkeletonEditorCfg, .key = args->key, .line = line);
    if (editor->shape != 0u)
    {
        editor->path_editing = 0;
        EMBED_CALL(r2d_skeleton_paths.turned, R2dSkeletonEditorCfg, .key = args->key);
        EMBED_CALL(r2d_skeleton_paths.picked, R2dSkeletonEditorCfg, .key = args->key, .at = R2D_SKELETON_PATH_NEW);
    }
    return line;
}

unsigned int r2d_skeleton_mesh_linked(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const unsigned int offered = skeleton_editor_mesh_offered();
    if ((offered != R2D_SKELETON_MESH_ON) && (offered != R2D_SKELETON_MESH_LINKED))
    {
        return 0u;
    }
    BoxRead read = {.type = REDDO2D_ATTACHMENT_LINKEDMESH, .line = editor->tree[editor->attachment_row].line};
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = box_text_read, .context = &read);
    const unsigned int line = skeleton_editor_run_put(args->key, &read.run);
    if (line != 0u)
    {
        // the rows take their new lines before the next bake. The linked mesh is the pick of the tree and the selection
        // of the viewport
        skeleton_editor_tree_read();
        unsigned int row = 0u;
        while ((row < editor->rows) &&
               ((editor->tree[row].line != line) || (editor->tree[row].kind != REDDO2D_TREE_ATTACHMENT)))
        {
            row += 1u;
        }
        EMBED_CALL(r2d_skeleton_editor.tree_picked, R2dSkeletonEditorCfg, .at = row);
        EMBED_CALL(r2d_skeleton_vertices.shaped, R2dSkeletonEditorCfg, .key = args->key, .line = line);
    }
    return line;
}
