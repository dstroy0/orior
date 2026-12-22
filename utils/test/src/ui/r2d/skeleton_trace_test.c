// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_trace_test.c: Trace and the edge loop selection of Edit Mesh in the skeleton editor
#include "skeleton_mesh_check.h"

// the press on the edge at `x`, `y` with Shift, and with Ctrl where `adds` is 1
static unsigned int loop_put(const char *key, float x, float y, int adds)
{
    const unsigned int answer = EMBED_CALL(r2d_skeleton_mesh.pressed, R2dSkeletonEditorCfg, .key = key, .x = x, .y = y,
                                           .grip = 0.5f, .at = 1u, .adds = adds, .keep = REDDO2D_EDIT_ANGLE);
    mesh_let_go(key);
    return answer;
}

// a press on the part `at` of the settings of Trace at the share `place`, and what the editor then shows
static int trace_put(const char *key, unsigned int at, float place)
{
    const int edited = EMBED_CALL(r2d_skeleton_mesh.traced, R2dSkeletonEditorCfg, .key = key, .at = at, .place = place);
    stepped(key);
    return edited;
}

// The edge loop selection and Trace of Edit Mesh. The image stands from 6, 6 to 12, 10 of the frame
static void trace_checked(const char *key)
{
    text_put(key, s_mesh);
    baked_again(key);
    cli_check(mesh_row_pressed(key), "the mesh is the pick");
    EMBED_CALL(r2d_skeleton_mesh.edited, R2dSkeletonEditorCfg, .key = key);
    (void)mesh_word(key, R2D_SKELETON_MESH_CREATE);
    cli_check(mesh_put(key, 9.0f, 6.0f, 1u) == R2D_SKELETON_PATH_EDITED, "Create puts a vertex on the top edge");
    mesh_let_go(key);
    (void)mesh_word(key, R2D_SKELETON_MESH_MODIFY);
    cli_check((mesh_put(key, 7.5f, 6.0f, 1u) == R2D_SKELETON_PATH_PICKED) && mesh_moved(key, 7.5f, 7.0f) &&
                  vertex_at(0u, 6.0f, 7.0f) && vertex_at(1u, 9.0f, 7.0f) && vertex_at(2u, 12.0f, 6.0f),
              "a drag of an edge moves its two vertices");
    (void)mesh_moved(key, 7.5f, 6.0f);
    mesh_let_go(key);
    cli_check((loop_put(key, 7.5f, 6.0f, 0) == R2D_SKELETON_PATH_PICKED) && (s_shown.mesh.picks[0] == 7ULL),
              "Shift selects each edge in a line with the edge of the press");
    cli_check((loop_put(key, 6.0f, 8.0f, 1) == R2D_SKELETON_PATH_PICKED) && (s_shown.mesh.picks[0] == 23ULL),
              "Shift and Ctrl add an edge loop to the selection");
    cli_check(mesh_word(key, R2D_SKELETON_MESH_TRACE) && (s_shown.mesh.tracing == 1u) &&
                  (s_shown.mesh.vertices == 4u) && (s_shown.mesh.hull == 4u) && (s_shown.mesh.picks[0] == 0ULL),
              "Trace of a box gives its four corners and shows its settings");
    const unsigned int detail = s_shown.mesh.trace[0];
    (void)trace_put(key, 0u, 1.0f);
    cli_check((s_shown.mesh.trace[0] == s_shown.mesh.trace_most[0]) && (s_shown.mesh.trace_held == 1u) &&
                  (s_shown.mesh.vertices == 4u),
              "a press on Detail puts it at the place of the press");
    (void)EMBED_CALL(r2d_skeleton_mesh.valued, R2dSkeletonEditorCfg, .key = key, .place = 0.0f);
    stepped(key);
    cli_check(s_shown.mesh.trace[0] == 0u, "a drag moves the setting");
    // the settings stay from one Trace to the next
    (void)EMBED_CALL(r2d_skeleton_mesh.valued, R2dSkeletonEditorCfg, .key = key,
                     .place = (float)detail / (float)s_shown.mesh.trace_most[0]);
    mesh_let_go(key);
    cli_check((s_shown.mesh.trace[0] == detail) && (s_shown.mesh.trace_held == 0u) &&
                  !EMBED_CALL(r2d_skeleton_mesh.valued, R2dSkeletonEditorCfg, .key = key, .place = 1.0f),
              "the release ends the drag of a setting");
    (void)trace_put(key, R2D_SKELETON_TRACE_REFRESH, 0.0f);
    cli_check((s_shown.mesh.vertices == 4u) && (s_shown.mesh.trace_held == 0u), "Refresh makes the hull again");
    (void)mesh_word(key, R2D_SKELETON_MESH_TOOLS + 3u);
    cli_check((mesh_word(key, R2D_SKELETON_MESH_TRACE) == 0) && (s_shown.mesh.tracing == 0u),
              "Trace again hides its settings");
    (void)mesh_word(key, R2D_SKELETON_MESH_RESET);
    cli_check(vertex_at(0u, 6.0f, 6.0f) && vertex_at(2u, 12.0f, 10.0f), "the image keeps its place with Trace");
    EMBED_CALL(r2d_skeleton_mesh.edited, R2dSkeletonEditorCfg, .key = key);
    stepped(key);
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    char key[NAME_MAX_LEN];
    if (!mesh_begun("skeleton_trace_tree", key))
    {
        return cli_on_check();
    }
    trace_checked(key);
    return cli_on_check();
}
