// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_paths.c: Edit Path of Spine in the skeleton editor. It goes on from the properties of the selected
// path in setup mode, and Space, Escape or Edit Path again turn it off.
//
// The Create tool puts a new knot on a curve where a press finds no vertex, and the new knot then follows the pointer.
// The Delete tool deletes the knot of a pressed vertex, with its handles, and so does a double press with Create. A
// press on a vertex selects it, and its drag moves it as outside Edit Path. A right press changes the tool.
//
// A press that finds no vertex and no curve begins a box. At the release, the vertices of the path in the box become
// the selection, or join it with Ctrl. Each write is one replace of the block of the path
#include "skeleton_editor_internal.h"

#include "../../../../includes/arith/arith.h"
#include "../../../../includes/editor/view.h"
#include "memoria_operor/memoria_operor.h"

// What the read of a press found. It found no vertex and no curve, or a vertex. Or it put a new knot, deleted a knot,
// or met a path that refuses the delete
#define PATHS_FOUND_NONE 0u
#define PATHS_FOUND_VERTEX 1u
#define PATHS_FOUND_INSERTED 2u
#define PATHS_FOUND_DELETED 3u
#define PATHS_FOUND_REFUSED 4u

// the vertices of the path at a press, and the vertices after its edit
static Reddo2dEditVertices s_paths_taken;
static Reddo2dEditVertices s_paths_made;

// the selection of the vertices emptied, and the vertex `vertex` selected where it is inside the bound
static void paths_picks_put(unsigned int vertex)
{
    unsigned long long *const picks = g_skeleton_editor.vertex_picks;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = picks, .val = 0, .bytes = sizeof(g_skeleton_editor.vertex_picks));
    if (vertex < REDDO2D_EDIT_VERTICES)
    {
        picks[vertex / 64u] = 1ULL << (vertex % 64u);
    }
}

void cli_skeleton_paths_turned(const CliSkeletonEditorCfg *args)
{
    (void)args;
    SkeletonEditor *const editor = &g_skeleton_editor;
    const int can = (editor->shape != 0u) && (editor->shape_type == REDDO2D_ATTACHMENT_PATH) &&
                    (editor->mode == CLI_SKELETON_EDITOR_SETUP);
    editor->path_editing = !editor->path_editing && can;
    editor->path_tool = CLI_SKELETON_PATH_CREATE;
    skeleton_editor_paths_new_ended();
}

void cli_skeleton_paths_picked(const CliSkeletonEditorCfg *args)
{
    if (args->at >= CLI_SKELETON_PATH_TOOLS)
    {
        return;
    }
    g_skeleton_editor.path_tool = args->at;
    skeleton_editor_paths_new_ended();
    if (args->at == CLI_SKELETON_PATH_NEW)
    {
        paths_picks_put(REDDO2D_NONE);
        skeleton_editor_paths_new_begun(args->key);
    }
}

void cli_skeleton_paths_switched(const CliSkeletonEditorCfg *args)
{
    (void)args;
    g_skeleton_editor.path_tool =
        (g_skeleton_editor.path_tool == CLI_SKELETON_PATH_CREATE) ? CLI_SKELETON_PATH_DELETE : CLI_SKELETON_PATH_CREATE;
    skeleton_editor_paths_new_ended();
}

// The edit of a press on the path `at` of the selection, with the vertices of the path taken from `pose`. The edit
// finds the vertex at the press. As the tool and the count of presses ask, it deletes the knot of the vertex or puts a
// new knot on a curve. The answer goes into the read
static void paths_edited(SkeletonVertexRead *read, const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose,
                         unsigned int at)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const unsigned int line = skeleton->attachments[at].line;
    const unsigned int vertex = EMBED_CALL(reddo2d_edit.vertex_found, Reddo2dEditCfg, .vertices_read = &s_paths_taken,
                                           .x = read->x, .y = read->y, .grip = read->grip);
    const int deletes =
        (vertex != REDDO2D_NONE) && ((editor->path_tool == CLI_SKELETON_PATH_DELETE) || (read->at >= 2u));
    if (deletes)
    {
        const int deleted = EMBED_CALL(reddo2d_edit.vertex_deleted, Reddo2dEditCfg, .vertices_read = &s_paths_taken,
                                       .vertex = vertex, .vertices_out = &s_paths_made);
        read->answer = deleted ? PATHS_FOUND_DELETED : PATHS_FOUND_REFUSED;
    }
    else if (vertex != REDDO2D_NONE)
    {
        read->answer = PATHS_FOUND_VERTEX;
        return;
    }
    else if ((editor->path_tool == CLI_SKELETON_PATH_CREATE) && !read->begins &&
             EMBED_CALL(reddo2d_edit.knot_inserted, Reddo2dEditCfg, .vertices_read = &s_paths_taken, .pose_read = pose,
                        .x = read->x, .y = read->y, .grip = read->grip, .vertices_out = &s_paths_made))
    {
        // the new knot lies on its curve at the place nearest the press, inside the grip
        read->vertex = EMBED_CALL(reddo2d_edit.vertex_found, Reddo2dEditCfg, .vertices_read = &s_paths_made,
                                  .x = read->x, .y = read->y, .grip = read->grip);
        read->answer = PATHS_FOUND_INSERTED;
    }
    if ((read->answer == PATHS_FOUND_DELETED) || (read->answer == PATHS_FOUND_INSERTED))
    {
        skeleton_editor_vertices_put(read, skeleton, &s_paths_made, line);
    }
}

// The press on the path of the selection, read from the setup pose of `skeleton`
static void paths_pressed(const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonVertexRead *const read = (SkeletonVertexRead *)context;
    Reddo2dPose *const pose = skeleton_editor_vertices_posed(skeleton);
    if (pose == NULL)
    {
        return;
    }
    const unsigned int at = skeleton_editor_vertices_shown(skeleton, pose);
    const int taken = (at != REDDO2D_NONE) && (skeleton->attachments[at].type == REDDO2D_ATTACHMENT_PATH) &&
                      EMBED_CALL(reddo2d_edit.vertices_taken, Reddo2dEditCfg, .pose_read = pose,
                                 .slot = g_skeleton_editor.shape - 1u, .vertices_out = &s_paths_taken);
    if (taken)
    {
        paths_edited(read, skeleton, pose, at);
    }
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

unsigned int cli_skeleton_paths_pressed(const CliSkeletonEditorCfg *args)
{
    if (g_skeleton_editor.path_tool == CLI_SKELETON_PATH_NEW)
    {
        return skeleton_editor_paths_new_pressed(args);
    }
    // Ctrl selects and puts no knot, as the read holds it in `begins`
    SkeletonVertexRead read = {.use = paths_pressed,
                               .x = args->x,
                               .y = args->y,
                               .grip = args->grip,
                               .at = args->at,
                               .begins = args->adds,
                               .vertex = REDDO2D_NONE};
    skeleton_editor_vertices_each(args->key, &read);
    if (read.answer == PATHS_FOUND_VERTEX)
    {
        (void)cli_skeleton_vertices_pressed(&(CliSkeletonEditorCfg){
            .key = args->key, .x = args->x, .y = args->y, .grip = args->grip, .adds = args->adds, .at = 0u});
        return CLI_SKELETON_PATH_PICKED;
    }
    if (read.answer == PATHS_FOUND_INSERTED)
    {
        // the new knot and its drag join one step of undo
        if (!skeleton_editor_vertices_replaced(args->key, VIEW_DRAG_BEGUN))
        {
            return CLI_SKELETON_PATH_REFUSED;
        }
        paths_picks_put(read.vertex);
        skeleton_editor_vertices_grabbed(args->key, args->x, args->y);
        return CLI_SKELETON_PATH_EDITED;
    }
    if (read.answer == PATHS_FOUND_DELETED)
    {
        paths_picks_put(REDDO2D_NONE);
        return skeleton_editor_vertices_replaced(args->key, VIEW_DRAG_NONE) ? CLI_SKELETON_PATH_EDITED
                                                                            : CLI_SKELETON_PATH_REFUSED;
    }
    if (read.answer == PATHS_FOUND_REFUSED)
    {
        return CLI_SKELETON_PATH_REFUSED;
    }
    if (!args->adds)
    {
        paths_picks_put(REDDO2D_NONE);
    }
    return CLI_SKELETON_PATH_PASSED;
}

int skeleton_editor_paths_boxed(const float *box, int adds)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if (!editor->path_editing || (editor->shape == 0u))
    {
        return 0;
    }
    const float left = arith_min_f32(box[0], box[2]);
    const float right = arith_max_f32(box[0], box[2]);
    const float top = arith_min_f32(box[1], box[3]);
    const float bottom = arith_max_f32(box[1], box[3]);
    unsigned long long *const picks = editor->vertex_picks;
    if (!adds)
    {
        paths_picks_put(REDDO2D_NONE);
    }
    for (unsigned int at = 0u; at < editor->outline_count; at += 1u)
    {
        const Reddo2dBakeOutline *const outline = &editor->outlines[at];
        if ((outline->attachment == REDDO2D_NONE) || (editor->shape != (outline->slot + 1u)))
        {
            continue;
        }
        const float *const places = &editor->outline_places[2u * outline->first];
        const unsigned int count = (outline->count < REDDO2D_EDIT_VERTICES) ? outline->count : REDDO2D_EDIT_VERTICES;
        for (unsigned int vertex = 0u; vertex < count; vertex += 1u)
        {
            const float x = places[2u * vertex];
            const float y = places[(2u * vertex) + 1u];
            const unsigned long long inside =
                ((x >= left) && (x <= right) && (y >= top) && (y <= bottom)) ? 1ULL : 0ULL;
            picks[vertex / 64u] |= inside << (vertex % 64u);
        }
    }
    return 1;
}
