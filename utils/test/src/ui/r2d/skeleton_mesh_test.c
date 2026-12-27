// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_mesh_test.c: Mesh, Edit Mesh and the transform tools of a mesh in the skeleton editor
#include "skeleton_mesh_check.h"

static void mesh_checked(const char *key)
{
    Reddo2dBakeImage image;
    cli_check(EMBED_CALL(r2d_sheets.image, CliServersSheetsCfg, .path = s_path, .name = "face", .image_out = &image) &&
                  (image.width == 6u) && (image.height == 4u),
              "the store gives the size of the covered pixels of a group of the art");
    cli_check(!EMBED_CALL(r2d_sheets.image, CliServersSheetsCfg, .path = s_path, .name = "nose", .image_out = &image),
              "the store has no image of an unknown name");
    static const char s_sized[] =
        CHECK_HEAD "attachment root.body.m mesh path face width 6 height 4 hull 4\nuvs 0 0 1 0 1 1 0 1\n"
                   "triangles 0 1 2 0 2 3\nvertices -2 -2 4 -2 4 2 -2 2\nend\n" CHECK_TAIL;
    cli_check(row_pressed(key, "m") && (s_shown.properties == R2D_SKELETON_PROPERTIES_MESH) &&
                  (s_shown.mesh_offered == R2D_SKELETON_MESH_OFF),
              "a picked region of an image shows Mesh, and it is off");
    cli_check((mesh_pressed(key) == 10u) && view_is(key, s_sized),
              "Mesh turns the region into a mesh at the size of its image");
    stepped(key);
    cli_check((s_shown.properties == R2D_SKELETON_PROPERTIES_MESH) && (s_shown.mesh_offered == R2D_SKELETON_MESH_ON),
              "the mesh stays the pick, and Mesh is on before the next bake");
    cli_check((mesh_pressed(key) == 10u) && view_is(key, s_region), "Mesh turns the mesh back into its region");
    stepped(key);
    cli_check(row_pressed(key, "dot") && (s_shown.mesh_offered == R2D_SKELETON_MESH_NONE) &&
                  (s_shown.properties == R2D_SKELETON_PROPERTIES_NONE) &&
                  (EMBED_CALL(r2d_skeleton_mesh.turned, R2dSkeletonEditorCfg, .key = key) == 0u) &&
                  view_is(key, s_region),
              "a region of shapes has no image, and so no Mesh");
}

// Edit Mesh with Deformed off. The image of 6 by 4 stands from 6, 6 to 12, 10 of the frame
static void edit_checked(const char *key)
{
    cli_check(row_pressed(key, "m") && (mesh_pressed(key) == 10u), "the region is a mesh again");
    stepped(key);
    EMBED_CALL(r2d_skeleton_mesh.edited, R2dSkeletonEditorCfg, .key = key);
    stepped(key);
    cli_check((s_shown.mesh.editing == 1u) && (s_shown.mesh.tool == R2D_SKELETON_MESH_MODIFY) &&
                  (s_shown.mesh.vertices == 4u) && (s_shown.mesh.hull == 4u) && vertex_at(0u, 6.0f, 6.0f) &&
                  vertex_at(2u, 12.0f, 10.0f),
              "Edit Mesh shows a vertex at each corner of the image");
    cli_check((s_shown.frame->page >= REDDO2D_PAGES) && (s_shown.frame->width == 6u) && (s_shown.frame->height == 4u),
              "the viewport shows the whole image from the pose bake");
    cli_check((mesh_put(key, 6.1f, 6.0f, 1u) == R2D_SKELETON_PATH_PICKED) && mesh_moved(key, 7.6f, 7.0f) &&
                  vertex_at(0u, 7.5f, 7.0f) && view_holds(key, "uvs 0.25 0.25 1 0 1 1 0 1\n") &&
                  view_holds(key, "vertices -2 -2 4 -2 4 2 -2 2\n"),
              "Modify moves a vertex on the image, and it keeps its place on the bone");
    mesh_let_go(key);
    cli_check((s_shown.frame->width == 6u) && (s_shown.frame->height == 4u), "the whole image stays after the move");
    (void)mesh_word(key, R2D_SKELETON_MESH_CREATE);
    cli_check((mesh_put(key, 10.0f, 8.0f, 1u) == R2D_SKELETON_PATH_EDITED) && mesh_moved(key, 11.9f, 6.1f) &&
                  (s_shown.mesh.vertices == 5u) && (s_shown.mesh.line != EMBED_NULL) && (s_shown.mesh.edges == 0u),
              "Create puts an inner vertex at the press, and an edge follows the drag");
    mesh_let_go(key);
    cli_check((s_shown.mesh.line == EMBED_NULL) && (s_shown.mesh.edges == 1u) && view_holds(key, "edges 4 1\n"),
              "the release writes the edge to the vertex under the pointer");
    cli_check((mesh_put(key, 10.0f, 8.0f, 1u) == R2D_SKELETON_PATH_PICKED) && mesh_moved(key, 8.5f, 9.0f),
              "a drag begins");
    mesh_let_go(key);
    cli_check((s_shown.mesh.vertices == 6u) && (s_shown.mesh.edges == 2u) && vertex_at(5u, 8.5f, 9.0f),
              "a drag that ends on no vertex makes a vertex and its edge");
    (void)mesh_word(key, R2D_SKELETON_MESH_DELETE);
    cli_check((mesh_put(key, 9.25f, 8.5f, 1u) == R2D_SKELETON_PATH_EDITED), "Delete takes a manual edge");
    mesh_let_go(key);
    cli_check((s_shown.mesh.vertices == 6u) && (s_shown.mesh.edges == 1u), "the vertices of a deleted edge stay");
    cli_check((mesh_put(key, 8.5f, 9.0f, 1u) == R2D_SKELETON_PATH_EDITED), "Delete takes a vertex");
    mesh_let_go(key);
    (void)mesh_word(key, R2D_SKELETON_MESH_MODIFY);
    cli_check((mesh_put(key, 10.0f, 8.0f, 2u) == R2D_SKELETON_PATH_EDITED), "a double press deletes a vertex");
    mesh_let_go(key);
    cli_check((s_shown.mesh.vertices == 4u) && (s_shown.mesh.edges == 0u), "a deleted vertex takes its edges with it");
}

// Deformed, New, Generate and Reset, and the end of the edit mode
static void edit_words_checked(const char *key)
{
    (void)mesh_word(key, R2D_SKELETON_MESH_TOOLS + 3u);
    cli_check((s_shown.mesh.options == (R2D_SKELETON_MESH_TRIANGLES | R2D_SKELETON_MESH_DEFORMED)) &&
                  vertex_at(0u, 6.0f, 6.0f) && (s_shown.frame->page < REDDO2D_PAGES),
              "Deformed shows the vertices at their places on the bone, over the frame of the store");
    (void)mesh_word(key, R2D_SKELETON_MESH_TOOLS + 3u);
    cli_check(vertex_at(0u, 7.5f, 7.0f), "with Deformed off, the vertices stand on the image again");
    (void)mesh_word(key, R2D_SKELETON_MESH_NEW);
    cli_check((s_shown.mesh.open == 1u) && (s_shown.mesh.vertices == 0u), "New begins with no vertex");
    static const float s_hull[3][2] = {{6.0f, 6.0f}, {12.0f, 6.0f}, {9.0f, 9.0f}};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        (void)mesh_put(key, s_hull[at][0], s_hull[at][1], 1u);
        mesh_let_go(key);
    }
    cli_check((s_shown.mesh.vertices == 3u) && view_holds(key, "uvs 0.25 0.25 1 0 1 1 0 1\n"),
              "New holds its vertices, and the text keeps the mesh until the hull closes");
    cli_check((mesh_put(key, 9.0f, 9.0f, 1u) == R2D_SKELETON_PATH_PICKED) && mesh_moved(key, 9.0f, 10.0f) &&
                  vertex_at(2u, 9.0f, 10.0f),
              "a drag moves a vertex of New");
    mesh_let_go(key);
    cli_check((mesh_put(key, 6.0f, 6.0f, 1u) == R2D_SKELETON_PATH_EDITED),
              "a press on the first vertex closes the hull");
    mesh_let_go(key);
    cli_check((s_shown.mesh.open == 0u) && (s_shown.mesh.hull == 3u) && view_holds(key, "uvs 0 0 1 0 0.5 1\n"),
              "the closed hull is the mesh of the text");
    cli_check(mesh_word(key, R2D_SKELETON_MESH_RESET) && (s_shown.mesh.vertices == 4u) && vertex_at(0u, 6.0f, 6.0f),
              "Reset leaves a vertex in each corner");
    cli_check(mesh_word(key, R2D_SKELETON_MESH_GENERATE) && (s_shown.mesh.vertices > 4u), "Generate adds vertices");
    EMBED_CALL(r2d_skeleton_mesh.edited, R2dSkeletonEditorCfg, .key = key);
    stepped(key);
    cli_check((s_shown.mesh.editing == 0u) && (s_shown.frame->page < REDDO2D_PAGES),
              "Edit Mesh again ends the mode, and the frame of the store is back");
    EMBED_CALL(r2d_skeleton_mesh.edited, R2dSkeletonEditorCfg, .key = key);
    (void)row_pressed(key, "dot");
    cli_check(s_shown.mesh.editing == 0u, "a press on another row ends Edit Mesh");
}

// the tool `tool` dragged on the selection from `from` to `to`
static void shape_dragged(const char *key, unsigned int tool, const float *from, const float *to)
{
    EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = tool, .axes = REDDO2D_AXES_LOCAL);
    (void)EMBED_CALL(r2d_skeleton_vertices.tooled, R2dSkeletonEditorCfg, .key = key, .x = from[0], .y = from[1],
                     .grip = 0.5f);
    (void)mesh_moved(key, to[0], to[1]);
    mesh_let_go(key);
}

// 1 where the crosshair of the origin stands at `x`, `y` of the frame
static int origin_at(float x, float y)
{
    return (s_shown.origin != EMBED_NULL) &&
           ((arith_abs_f32(s_shown.origin[0] - x) + arith_abs_f32(s_shown.origin[1] - y)) < 0.01f);
}

// a press on the crosshair at `x`, `y`
static int origin_pressed(float x, float y)
{
    return EMBED_CALL(r2d_skeleton_origin.pressed, R2dSkeletonEditorCfg, .x = x, .y = y, .grip = 0.5f);
}

// The origin of Rotate and Scale on the mesh, whose corners stand from 6, 6 to 12, 10 of the frame
static void origin_checked(const char *key)
{
    text_put(key, s_mesh);
    baked_again(key);
    EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = REDDO2D_TOOL_ROTATE,
               .axes = REDDO2D_AXES_LOCAL);
    cli_check(mesh_row_pressed(key) && origin_at(9.0f, 8.0f), "Rotate shows its origin at the centroid of the mesh");
    EMBED_CALL(r2d_skeleton_origin.pointed, R2dSkeletonEditorCfg, .x = 9.2f, .y = 8.0f, .grip = 0.5f, .at = 1u);
    stepped(key);
    const int circled = s_shown.origin_circled;
    EMBED_CALL(r2d_skeleton_origin.pointed, R2dSkeletonEditorCfg, .x = 7.0f, .y = 8.0f, .grip = 0.5f, .at = 1u);
    stepped(key);
    cli_check(circled && !s_shown.origin_circled, "a circle shows round the origin while the pointer is on it");
    cli_check(!origin_pressed(7.0f, 8.0f) && origin_pressed(9.0f, 8.0f) && !mesh_moved(key, 10.0f, 9.0f) &&
                  origin_at(10.0f, 9.0f) && s_shown.origin_circled,
              "a drag of the crosshair moves the origin, and the text stays");
    (void)mesh_moved(key, 11.8f, 6.1f);
    mesh_let_go(key);
    cli_check(origin_at(12.0f, 6.0f) && !s_shown.origin_circled, "the drag snaps to a vertex");
    static const float s_turns[2][2] = {{14.0f, 6.0f}, {12.0f, 8.0f}};
    shape_dragged(key, REDDO2D_TOOL_ROTATE, s_turns[0], s_turns[1]);
    cli_check(view_holds(key, "\nvertices 4 -8 4 -2 0 -2 0 -8\n"), "Rotate goes round the moved origin");
    baked_again(key);
    cli_check(origin_at(12.0f, 6.0f), "the origin stays after Rotate");
    static const float s_moves[2][2] = {{9.0f, 14.0f}, {10.0f, 14.0f}};
    shape_dragged(key, REDDO2D_TOOL_TRANSLATE, s_moves[0], s_moves[1]);
    baked_again(key);
    cli_check(s_shown.origin == EMBED_NULL, "Translate has no origin");
    EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = REDDO2D_TOOL_SCALE,
               .axes = REDDO2D_AXES_LOCAL);
    stepped(key);
    cli_check(origin_at(11.0f, 3.0f), "Translate puts the origin back at the centroid");
    (void)EMBED_CALL(r2d_skeleton_vertices.pressed, R2dSkeletonEditorCfg, .key = key, .x = 13.0f, .y = 6.0f,
                     .grip = 0.5f);
    mesh_let_go(key);
    cli_check(origin_at(13.0f, 6.0f) && !origin_pressed(13.0f, 6.0f), "one selected vertex takes the press on it");
    mesh_let_go(key);
    cli_check(EMBED_CALL(r2d_skeleton_vertices.emptied, R2dSkeletonEditorCfg, .key = key),
              "the selection of the vertex ends");
}

// The mesh as the selection of the viewport, outside of Edit Mesh. Its corners stand from 6, 6 to 12, 10 of the frame
static void shape_checked(const char *key)
{
    text_put(key, s_mesh);
    baked_again(key);
    cli_check(mesh_row_pressed(key) && (s_shown.properties == R2D_SKELETON_PROPERTIES_MESH) &&
                  (s_shown.wire_count == 1u) && (s_shown.wires[0].vertices == 4u) && (s_shown.wires[0].hull == 4u) &&
                  (s_shown.wires[0].triangles == 2u),
              "a picked mesh is the selection of the viewport, with its edges");
    static const float s_moves[2][2] = {{9.0f, 8.0f}, {10.0f, 8.0f}};
    shape_dragged(key, REDDO2D_TOOL_TRANSLATE, s_moves[0], s_moves[1]);
    cli_check(view_holds(key, "mesh path face hull 4\n") && view_holds(key, "\nvertices -1 -2 5 -2 5 2 -1 2\n"),
              "Translate moves the whole mesh");
    static const float s_scales[2][2] = {{13.0f, 8.0f}, {16.0f, 8.0f}};
    shape_dragged(key, REDDO2D_TOOL_SCALE, s_scales[0], s_scales[1]);
    cli_check(view_holds(key, "hull 4 scaleX 2\n") && view_holds(key, "\nvertices -4 -2 8 -2 8 2 -4 2\n"),
              "Scale moves the vertices and keeps its scale in the statement");
    static const float s_turns[2][2] = {{13.0f, 8.0f}, {10.0f, 11.0f}};
    shape_dragged(key, REDDO2D_TOOL_ROTATE, s_turns[0], s_turns[1]);
    cli_check(view_holds(key, "hull 4 rotation 90 scaleX 2\n") && view_holds(key, "\nvertices 4 -6 4 6 0 6 0 -6\n"),
              "Rotate turns the vertices and keeps its rotation in the statement");
    cli_check(EMBED_CALL(r2d_skeleton_mesh.frozen, R2dSkeletonEditorCfg, .key = key) &&
                  view_holds(key, "mesh path face hull 4\n") && view_holds(key, "\nvertices 4 -6 4 6 0 6 0 -6\n") &&
                  !EMBED_CALL(r2d_skeleton_mesh.frozen, R2dSkeletonEditorCfg, .key = key),
              "Freeze takes the rotation and the scale out, and the vertices stay");
    stepped(key);
    cli_check((s_shown.mesh_wireframe == 0u) && EMBED_CALL(r2d_skeleton_mesh.wired, R2dSkeletonEditorCfg, .key = key) &&
                  view_holds(key, "hull 4 wireframe true\n"),
              "Wireframe goes into the statement");
    baked_again(key);
    cli_check(s_shown.mesh_wireframe == 1u, "Wireframe is on");
    cli_check(row_pressed(key, "dot"), "another row is the pick");
    EMBED_CALL(r2d_skeleton_vertices.shaped, R2dSkeletonEditorCfg, .key = key, .line = 1ULL);
    stepped(key);
    cli_check((s_shown.shape_slot == REDDO2D_NONE) && (s_shown.wire_count == 1u) && (s_shown.wires[0].wireframe == 1u),
              "with Wireframe, the edges of the mesh show while it is not the selection");
    cli_check(EMBED_CALL(r2d_skeleton_vertices.pressed, R2dSkeletonEditorCfg, .key = key, .x = 12.0f, .y = 2.0f,
                         .grip = 0.5f, .at = 1u) == 0ULL,
              "a mesh that is not the selection gives no vertex to a press");
    cli_check(mesh_row_pressed(key) &&
                  (EMBED_CALL(r2d_skeleton_vertices.pressed, R2dSkeletonEditorCfg, .key = key, .x = 12.0f, .y = 2.0f,
                              .grip = 0.5f) != 0ULL) &&
                  mesh_moved(key, 13.0f, 3.0f) && view_holds(key, "\nvertices 5 -5 4 6 0 6 0 -6\n"),
              "a drag of a vertex moves it alone");
    mesh_let_go(key);
    cli_check(EMBED_CALL(r2d_skeleton_vertices.emptied, R2dSkeletonEditorCfg, .key = key) &&
                  !EMBED_CALL(r2d_skeleton_vertices.emptied, R2dSkeletonEditorCfg, .key = key) &&
                  (s_shown.shape_slot == 0u),
              "Escape deselects the vertices, and the mesh stays the selection");
    baked_again(key);
    EMBED_CALL(r2d_skeleton_bones.boxed, R2dSkeletonEditorCfg, .x = 7.0f, .y = 12.0f, .adds = 1);
    (void)EMBED_CALL(r2d_skeleton_bones.swept, R2dSkeletonEditorCfg, .x = 14.0f, .y = 15.0f);
    mesh_let_go(key);
    cli_check(s_shown.vertex_picks[0] == 6ULL, "Ctrl and a drag in empty space select the vertices in the box");
}

// With Deformed on, the sides of the image near the vertex of a drag show
static void border_checked(const char *key)
{
    EMBED_CALL(r2d_skeleton_mesh.edited, R2dSkeletonEditorCfg, .key = key);
    (void)mesh_word(key, R2D_SKELETON_MESH_RESET);
    (void)mesh_word(key, R2D_SKELETON_MESH_TOOLS + 3u);
    const float x = s_shown.mesh.places[0];
    const float y = s_shown.mesh.places[1];
    cli_check((s_shown.mesh.borders == 0u) && (mesh_put(key, x, y, 1u) == R2D_SKELETON_PATH_PICKED),
              "a press on a corner");
    stepped(key);
    cli_check((s_shown.mesh.borders == 2u) && (arith_abs_f32(s_shown.mesh.border[0] - x) < 0.01f) &&
                  (arith_abs_f32(s_shown.mesh.border[1] - y) < 0.01f),
              "the two sides of the image at the corner show");
    mesh_let_go(key);
    cli_check(s_shown.mesh.borders == 0u, "the sides go at the release");
    (void)mesh_word(key, R2D_SKELETON_MESH_TOOLS + 3u);
    EMBED_CALL(r2d_skeleton_mesh.edited, R2dSkeletonEditorCfg, .key = key);
}

// The image resize of Spine. The statement gives an image of 3 by 4, and the bake has one of 6 by 4
static void resize_checked(const char *key)
{
    static const char s_small[] =
        CHECK_HEAD "attachment root.body.m mesh path face width 3 height 4 hull 4\nuvs 0 0 1 0 1 1 0 1\n"
                   "triangles 0 1 2 0 2 3\nvertices -2 -2 4 -2 4 2 -2 2\nend\n" CHECK_TAIL;
    text_put(key, s_small);
    baked_again(key);
    cli_check((s_shown.resize_name != EMBED_NULL) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_shown.resize_name, .other = "m", .cap = 8ULL),
              "a larger image asks the question of Spine for its mesh");
    cli_check((EMBED_CALL(r2d_skeleton_resize.answered, R2dSkeletonEditorCfg, .key = key, .at = 1u) == 10u) &&
                  view_holds(key, "mesh path face width 6 height 4 hull 4\nuvs 0.25 0 0.75 0 0.75 1 0.25 1\n") &&
                  view_holds(key, "\nvertices -2 -2 4 -2 4 2 -2 2\n"),
              "Yes scales the texture coordinates across, and the vertices stay");
    stepped(key);
    cli_check(s_shown.resize_name == EMBED_NULL, "the question goes with its answer");
    baked_again(key);
    cli_check((s_shown.resize_name == EMBED_NULL) &&
                  (EMBED_CALL(r2d_skeleton_resize.answered, R2dSkeletonEditorCfg, .key = key, .at = 1u) == 0u),
              "the next bake asks no question, and an answer without one changes nothing");
    text_put(key, s_small);
    baked_again(key);
    cli_check((s_shown.resize_name != EMBED_NULL) &&
                  (EMBED_CALL(r2d_skeleton_resize.answered, R2dSkeletonEditorCfg, .key = key) == 10u) &&
                  view_holds(key, "mesh path face width 6 height 4 hull 4\nuvs 0 0 1 0 1 1 0 1\n"),
              "No leaves the mesh as it is, with the new size in its statement");
    text_put(key, s_mesh);
    baked_again(key);
    cli_check(s_shown.resize_name == EMBED_NULL, "a mesh with no size in its statement asks no question");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    char key[NAME_MAX_LEN];
    if (!mesh_begun("skeleton_mesh_tree", key))
    {
        return cli_on_check();
    }
    mesh_checked(key);
    edit_checked(key);
    edit_words_checked(key);
    origin_checked(key);
    shape_checked(key);
    border_checked(key);
    resize_checked(key);
    return cli_on_check();
}
