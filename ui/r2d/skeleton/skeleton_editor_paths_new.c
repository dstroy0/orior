// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_paths_new.c: the New tool of Edit Path in Spine. New deletes each vertex of the path, and each press
// then puts a knot after the last knot. A drag from the press pulls the handles of the new knot. A press on the first
// knot closes the path, and the tool goes back to Create.
//
// A path has two knots at least. Thus the first knot stays in the editor, and the viewport draws it from there. From
// the second knot on, each knot writes the block of the path again, open until the close. Each knot and its drag undo
// as one step.
//
// A polygon has three vertices at least, and each press puts one. A press on a vertex holds it for a drag, and a double
// press deletes it. A press on the first of three vertices or more ends New
#include "skeleton_editor_internal.h"

#include "../../../includes/editor/view.h"
#include "memoria_operor/memoria_operor.h"

// what the read of a press of New did: nothing, a knot kept in the editor, a knot written, or the close of the path.
// Last comes a vertex of a polygon deleted, where the text keeps its vertices
#define NEW_NONE 0u
#define NEW_KEPT 1u
#define NEW_WRITTEN 2u
#define NEW_CLOSED 3u
#define NEW_DELETED 4u

// The path that New makes: whether New holds one, and its vertices. Then comes whether a drag follows a press. The drag
// pulls the handles of the knot `vertex`, or moves that vertex of a polygon. Last comes whether a write of the drag
// went to the view
typedef struct
{
    int held;
    Reddo2dEditVertices made;
    int pulling;
    unsigned int vertex;
    int written;
} SkeletonPathNew;

static SkeletonPathNew s_new;

// The vertices of the path of the selection taken from the setup pose of `skeleton`, with each vertex deleted
static void new_begun(const Reddo2dSkeleton *skeleton, void *context)
{
    (void)context;
    Reddo2dPose *const pose = skeleton_editor_vertices_posed(skeleton);
    if (pose == NULL)
    {
        return;
    }
    const unsigned int at = skeleton_editor_vertices_shown(skeleton, pose);
    s_new.held = (at != REDDO2D_NONE) && EMBED_CALL(reddo2d_edit.vertices_taken, Reddo2dEditCfg, .pose_read = pose,
                                                    .slot = g_skeleton_editor.shape - 1u, .vertices_out = &s_new.made);
    g_platform_guard->buf_release(pose, g_skeleton_owner);
    // a new path has no vertices and no weights, and it is open until the close
    s_new.made.vertices = 0u;
    s_new.made.numbers = 0u;
    s_new.made.weights = 0u;
    s_new.made.weighted = 0u;
    s_new.made.closed = 0u;
}

void skeleton_editor_paths_new_begun(const char *key)
{
    s_new.held = 0;
    s_new.pulling = 0;
    SkeletonVertexRead read = {.use = new_begun};
    skeleton_editor_vertices_each(key, &read);
}

void skeleton_editor_paths_new_ended(void)
{
    s_new.held = 0;
    s_new.pulling = 0;
}

// the vertices that the text takes at least: those of two knots, or three of a polygon
static unsigned int new_least(void)
{
    return (s_new.made.type == REDDO2D_ATTACHMENT_PATH) ? 6u : 3u;
}

// The vertices of New written into the block of the statement of the attachment `at`. A path takes its `closed` too
static void new_put(SkeletonVertexRead *read, const Reddo2dSkeleton *skeleton, unsigned int at)
{
    const unsigned int line = skeleton->attachments[at].line;
    if (s_new.made.type == REDDO2D_ATTACHMENT_PATH)
    {
        skeleton_editor_vertices_keyed_put(read, skeleton, &s_new.made, line, R2D_SKELETON_SHAPE_CLOSED);
        return;
    }
    skeleton_editor_vertices_put(read, skeleton, &s_new.made, line);
}

// The vertex `vertex` of the polygon of New deleted. A vertex of New has no weights, and thus two numbers
static void new_deleted(unsigned int vertex)
{
    Reddo2dEditVertices *const made = &s_new.made;
    const size_t tail = 2u * (size_t)(made->vertices - vertex - 1u) * sizeof(float);
    EMBED_CALL(memor.move_down, MemoriaCfg, .dst = &made->number[2u * vertex], .src = &made->number[2u * (vertex + 1u)],
               .bytes = tail);
    EMBED_CALL(memor.move_down, MemoriaCfg, .dst = &made->world[2u * vertex], .src = &made->world[2u * (vertex + 1u)],
               .bytes = tail);
    made->vertices -= 1u;
    made->numbers -= 2u;
}

// The press of New at the place of the read, in the setup pose of `skeleton`. A press on the first knot closes the
// path, and another press puts a new knot after the last. A path of two knots or more goes into the block of the path.
// A press on a vertex of a polygon holds it, and a double press deletes it
static void new_pressed(const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonVertexRead *const read = (SkeletonVertexRead *)context;
    Reddo2dPose *const pose = skeleton_editor_vertices_posed(skeleton);
    if (pose == NULL)
    {
        return;
    }
    const unsigned int at = skeleton_editor_vertices_shown(skeleton, pose);
    Reddo2dEditVertices *const made = &s_new.made;
    const unsigned int found = EMBED_CALL(reddo2d_edit.vertex_found, Reddo2dEditCfg, .vertices_read = made,
                                          .x = read->x, .y = read->y, .grip = read->grip);
    const int path = made->type == REDDO2D_ATTACHMENT_PATH;
    // a vertex of the first knot is one of the first three
    const int closes = (made->vertices >= new_least()) && (found < (path ? 3u : 1u));
    made->closed = (closes && path) ? 1u : 0u;
    const int holds = !path && !closes && (found != REDDO2D_NONE);
    const int deletes = holds && (read->at >= 2u);
    if (deletes)
    {
        new_deleted(found);
    }
    const int appended = !closes && !holds &&
                         EMBED_CALL(reddo2d_edit.knot_appended, Reddo2dEditCfg, .vertices_read = made,
                                    .pose_read = pose, .x = read->x, .y = read->y, .vertices_out = made);
    // the knot of a path comes before the handle after it
    s_new.vertex = holds ? found : (made->vertices - (path ? 2u : 1u));
    const int writes = (at != REDDO2D_NONE) && (closes || appended || deletes) && (made->vertices >= new_least());
    if (writes)
    {
        new_put(read, skeleton, at);
    }
    const unsigned int kept = (appended || holds) ? NEW_KEPT : NEW_NONE;
    const unsigned int changed = writes ? NEW_WRITTEN : kept;
    read->answer = closes ? NEW_CLOSED : (deletes ? NEW_DELETED : changed);
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

unsigned int skeleton_editor_paths_new_pressed(const R2dSkeletonEditorCfg *args)
{
    if (!s_new.held)
    {
        return R2D_SKELETON_PATH_REFUSED;
    }
    SkeletonVertexRead read = {.use = new_pressed, .x = args->x, .y = args->y, .grip = args->grip, .at = args->at};
    skeleton_editor_vertices_each(args->key, &read);
    if (read.answer == NEW_CLOSED)
    {
        const int written = skeleton_editor_vertices_replaced(args->key, VIEW_DRAG_NONE);
        skeleton_editor_paths_new_ended();
        g_skeleton_editor.path_tool = R2D_SKELETON_PATH_CREATE;
        return written ? R2D_SKELETON_PATH_EDITED : R2D_SKELETON_PATH_REFUSED;
    }
    if (read.answer == NEW_DELETED)
    {
        s_new.pulling = 0;
        return skeleton_editor_vertices_replaced(args->key, VIEW_DRAG_NONE) ? R2D_SKELETON_PATH_EDITED
                                                                            : R2D_SKELETON_PATH_PICKED;
    }
    // the knot and the drag of its handles join one step of undo
    const int written = (read.answer == NEW_WRITTEN) && skeleton_editor_vertices_replaced(args->key, VIEW_DRAG_BEGUN);
    s_new.pulling = (read.answer == NEW_KEPT) || written;
    s_new.written = written;
    return written ? R2D_SKELETON_PATH_EDITED
                   : ((read.answer == NEW_KEPT) ? R2D_SKELETON_PATH_PICKED : R2D_SKELETON_PATH_REFUSED);
}

int skeleton_editor_paths_new_held(void)
{
    return s_new.held && s_new.pulling;
}

// The handles of the knot `vertex` of New pulled to the place of the read, or that vertex of a polygon moved there. The
// block takes the vertices where they are enough for the text
static void new_pulled(const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonVertexRead *const read = (SkeletonVertexRead *)context;
    Reddo2dPose *const pose = skeleton_editor_vertices_posed(skeleton);
    if (pose == NULL)
    {
        return;
    }
    const unsigned int at = skeleton_editor_vertices_shown(skeleton, pose);
    Reddo2dEditVertices *const made = &s_new.made;
    const int pulled = EMBED_CALL(reddo2d_edit.knot_pulled, Reddo2dEditCfg, .vertices_read = made, .pose_read = pose,
                                  .vertex = s_new.vertex, .x = read->x, .y = read->y, .vertices_out = made);
    if (pulled && (at != REDDO2D_NONE) && (made->vertices >= new_least()))
    {
        new_put(read, skeleton, at);
    }
    read->answer = pulled ? NEW_KEPT : NEW_NONE;
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

int skeleton_editor_paths_new_dragged(const char *key, float x, float y)
{
    SkeletonVertexRead read = {.use = new_pulled, .x = x, .y = y};
    skeleton_editor_vertices_each(key, &read);
    const int taken = skeleton_editor_vertices_replaced(key, s_new.written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN);
    s_new.written = s_new.written || taken;
    return taken || (read.answer == NEW_KEPT);
}

void skeleton_editor_paths_new_released(void)
{
    s_new.pulling = 0;
}

void skeleton_editor_paths_new_shown(R2dSkeletonEditorShown *shown)
{
    const int showing = s_new.held && (shown->path_editing != 0u) && (shown->path_tool == R2D_SKELETON_PATH_NEW);
    if (showing)
    {
        shown->shape_places = s_new.made.world;
        shown->shape_count = s_new.made.vertices;
        shown->shape_places_closed = 0u;
    }
}
