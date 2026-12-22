// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_mesh_test.c: the meshes of the skeleton editor, on a tree of its own. The art is an SVG file with a box of 6
// by 4 in the group `face`, and the region of the check leaves its size out. The check bakes the text through the store
// of the sheets, which then gives the size of the image
#include "../../../../../includes/arith/arith.h"
#include "../../../../../includes/command_line/command_line.h"
#include "../../../../../includes/editor/view.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_editor.h"
#include "../cli/cli_check.h"

// the state that main.c of r2d defines, as this check links the sources of r2d without main.c
R2d g_r2d;

void r2d_said(const R2dCfg *args)
{
    cli_check(0, args->text);
}

int r2d_refused(const R2dCfg *args)
{
    cli_check(0, args->text);
    return 1;
}

#define CHECK_TEXT 4096u
static char s_root[PATH_MAX_LEN];
static char s_path[PATH_MAX_LEN];
static char s_text[CHECK_TEXT];
static R2dSkeletonEditorShown s_shown;

static const char s_art[] = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"32\" height=\"32\">"
                            "<g id=\"face\"><rect x=\"10\" y=\"12\" width=\"6\" height=\"4\" fill=\"#00ff00\"/></g>"
                            "</svg>";

#define CHECK_HEAD                                                                                                     \
    "skeleton quad\nx -8\ny -8\nsize 16 16\nfps 1\nimages art.svg\nbone root\n"                                        \
    "slot root.body attachment m\nskin default\n"
#define CHECK_TAIL                                                                                                     \
    "attachment root.body.dot region\ncircle 0 0 2 color ff0000ff\nend\nend\nskin girl\nend\n"                         \
    "animation still\ntime 0\nend\n"
static const char s_region[] = CHECK_HEAD "attachment root.body.m region path face x 1\n" CHECK_TAIL;
static const char s_mesh[] = CHECK_HEAD "attachment root.body.m mesh path face hull 4\nuvs 0 0 1 0 1 1 0 1\n"
                                        "triangles 0 1 2 0 2 3\nvertices -2 -2 4 -2 4 2 -2 2\nend\n" CHECK_TAIL;

// the length of a terminated text of the check
static size_t length_of(const char *text)
{
    return EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = CHECK_TEXT);
}

// the file `relative` of the tree written with `text`, its whole path into `path`
static void file_written(const char *relative, const char *text, char *path)
{
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = relative, .joined = path);
    cli_check(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path, .bytes = text,
                         .size = length_of(text)),
              relative);
}

// the text of a view copied into the text of the check, cut at its room
static void text_copied(const EachTextLengthCfg *args)
{
    const size_t bytes = (args->length < (CHECK_TEXT - 1u)) ? (size_t)args->length : (CHECK_TEXT - 1u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_text, .src = args->text, .bytes = bytes);
    s_text[bytes] = '\0';
}

// 1 where the text of the view `key` is the terminated `text`
static int view_is(const char *key, const char *text)
{
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = text_copied, .context = NULL);
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_text, .other = text, .cap = CHECK_TEXT) != EMBED_FALSE;
}

// the editor shown on the view `key` and stepped, and what it shows read
static void stepped(const char *key)
{
    EMBED_CALL(r2d_skeleton_editor.shown, R2dSkeletonEditorCfg, .key = key, .root = NULL, .path = s_path);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    EMBED_CALL(r2d_skeleton_editor.view, R2dSkeletonEditorCfg, .shown_out = &s_shown);
}

// the cursor of the view `key` put on the line `line` from 1, as the view of the editor puts it. 1 where it goes there
static int cursor_put(const char *key, unsigned int line)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
    const ViewInput placed = {.type = VIEW_POSITION, .row = (unsigned long long)line - 1ULL};
    return EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &placed, .err_msg = &err_msg) != 0;
}

// Mesh pressed, and the cursor put on the line that it gives. The answer is that line
static unsigned int mesh_pressed(const char *key)
{
    const unsigned int line = EMBED_CALL(r2d_skeleton_mesh.turned, R2dSkeletonEditorCfg, .key = key);
    cli_check((line != 0u) && cursor_put(key, line), "Mesh gives the line of the attachment");
    return line;
}

// The attachment `name` of the tree pressed: its row picked, and the cursor on its statement
static int row_pressed(const char *key, const char *name)
{
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; at < s_shown.rows; at += 1u)
    {
        const R2dSkeletonTreeRow *const row = &s_shown.tree[at];
        const int same =
            (row->kind == REDDO2D_TREE_ATTACHMENT) &&
            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = row->name, .other = name, .cap = REDDO2D_CHAIN_BYTES);
        found = same ? at : found;
    }
    if (found == REDDO2D_NONE)
    {
        return 0;
    }
    EMBED_CALL(r2d_skeleton_editor.tree_picked, R2dSkeletonEditorCfg, .at = found);
    const int put = cursor_put(key, s_shown.tree[found].line);
    stepped(key);
    return put;
}

static void mesh_checked(const char *key)
{
    Reddo2dBakeImage image;
    cli_check(EMBED_CALL(r2d_sheets.image, CliServersSheetsCfg, .path = s_path, .name = "face", .image_out = &image) &&
                  (image.width == 6u) && (image.height == 4u),
              "the store gives the size of the covered pixels of a group of the art");
    cli_check(!EMBED_CALL(r2d_sheets.image, CliServersSheetsCfg, .path = s_path, .name = "nose", .image_out = &image),
              "the store has no image of an unknown name");
    cli_check(row_pressed(key, "m") && (s_shown.properties == R2D_SKELETON_PROPERTIES_MESH) &&
                  (s_shown.mesh_offered == R2D_SKELETON_MESH_OFF),
              "a picked region of an image shows Mesh, and it is off");
    cli_check((mesh_pressed(key) == 10u) && view_is(key, s_mesh),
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

// a press of Edit Mesh at `x`, `y`, with `clicks` presses in a row
static unsigned int mesh_put(const char *key, float x, float y, unsigned int clicks)
{
    return EMBED_CALL(r2d_skeleton_mesh.pressed, R2dSkeletonEditorCfg, .key = key, .x = x, .y = y, .grip = 0.5f,
                      .at = clicks);
}

// the drag of the last press to `x`, `y`, and what the editor then shows
static int mesh_moved(const char *key, float x, float y)
{
    const int moved =
        EMBED_CALL(r2d_skeleton_editor.dragged, R2dSkeletonEditorCfg, .key = key, .x = x, .y = y, .grip = 0.5f);
    stepped(key);
    return moved;
}

// the release of the last press, and what the editor then shows
static void mesh_let_go(const char *key)
{
    EMBED_CALL(r2d_skeleton_editor.released, R2dSkeletonEditorCfg, .key = key);
    stepped(key);
}

// the word `at` of Edit Mesh pressed, and what the editor then shows
static int mesh_word(const char *key, unsigned int at)
{
    const int edited = EMBED_CALL(r2d_skeleton_mesh.picked, R2dSkeletonEditorCfg, .key = key, .at = at);
    stepped(key);
    return edited;
}

// 1 where the vertex `vertex` on show is at `x`, `y`, inside a hundredth of a pixel
static int vertex_at(unsigned int vertex, float x, float y)
{
    const float *const place = &s_shown.mesh.places[2u * vertex];
    return (vertex < s_shown.mesh.vertices) && ((arith_abs_f32(place[0] - x) + arith_abs_f32(place[1] - y)) < 0.01f);
}

// 1 where the text of the view `key` holds `line`
static int view_holds(const char *key, const char *line)
{
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = text_copied, .context = NULL);
    const size_t length = length_of(line);
    return EMBED_CALL(cellul.has, CatenaFinitaCfg, .src = s_text, .cap = CHECK_TEXT, .other = line,
                      .other_cap = length + 1u, .other_len = length) != EMBED_FALSE;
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
                  (s_shown.mesh.vertices == 5u) && (s_shown.mesh.line != NULL) && (s_shown.mesh.edges == 0u),
              "Create puts an inner vertex at the press, and an edge follows the drag");
    mesh_let_go(key);
    cli_check((s_shown.mesh.line == NULL) && (s_shown.mesh.edges == 1u) && view_holds(key, "edges 4 1\n"),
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
    (void)mesh_word(key, 9u);
    cli_check((s_shown.mesh.options == (R2D_SKELETON_MESH_TRIANGLES | R2D_SKELETON_MESH_DEFORMED)) &&
                  vertex_at(0u, 6.0f, 6.0f) && (s_shown.frame->page < REDDO2D_PAGES),
              "Deformed shows the vertices at their places on the bone, over the frame of the store");
    (void)mesh_word(key, 9u);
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

// the whole text of the view `key` replaced by `text`
static void text_put(const char *key, const char *text)
{
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = text_copied, .context = NULL);
    unsigned long long lines = 0ULL;
    const char *next = EMBED_CALL(memor.chr, MemoriaCfg, .src = s_text, .val = '\n', .bytes = length_of(s_text));
    while (next != NULL)
    {
        lines += 1ULL;
        const size_t rest = length_of(s_text) - (size_t)(next + 1 - s_text);
        next = EMBED_CALL(memor.chr, MemoriaCfg, .src = next + 1, .val = '\n', .bytes = rest);
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
    const ViewInput replaced = {
        .type = VIEW_REPLACE, .text = text, .length = length_of(text), .to = {lines, 0ULL}, .drag = VIEW_DRAG_NONE};
    cli_check(EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &replaced, .err_msg = &err_msg) !=
                  0,
              "the view takes a new text");
}

// the text of the view baked again, as the servers bake it, and what the editor then shows
static void baked_again(const char *key)
{
    static unsigned long long s_run = 1ULL;
    s_run += 1ULL;
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = text_copied, .context = NULL);
    EMBED_CALL(r2d_sheets.baked, CliServersSheetsCfg, .path = s_path, .text = s_text, .size = length_of(s_text),
               .run = s_run);
    stepped(key);
}

// the row of the mesh pressed, and its attachment then the selection of the viewport
static int mesh_row_pressed(const char *key)
{
    const int pressed = row_pressed(key, "m");
    for (unsigned int at = 0u; pressed && (at < s_shown.rows); at += 1u)
    {
        if (s_shown.tree[at].mesh == R2D_SKELETON_MESH_ON)
        {
            EMBED_CALL(r2d_skeleton_vertices.shaped, R2dSkeletonEditorCfg, .key = key, .line = s_shown.tree[at].line);
        }
    }
    stepped(key);
    return pressed && (s_shown.shape_slot == 0u) && (s_shown.shape_type == REDDO2D_ATTACHMENT_MESH);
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
    (void)mesh_word(key, 9u);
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
    (void)mesh_word(key, 9u);
    EMBED_CALL(r2d_skeleton_mesh.edited, R2dSkeletonEditorCfg, .key = key);
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check_folder("skeleton_mesh_tree", s_root);
    char art[PATH_MAX_LEN];
    file_written("art.svg", s_art, art);
    file_written("quad.skeleton", s_region, s_path);
    char key[NAME_MAX_LEN];
    char why_text[ERR_MSG_MAX_LEN];
    VerbaLinea why = mmgr_line_over(why_text, sizeof(why_text));
    const int place = view_file_open(s_root, "quad.skeleton", 40u, 120u, NULL, &why);
    // the place of the view is not negative where the view opens
    if ((place < 0) || !editor_view_key(&(ViewAtCfg){.at = (unsigned int)place, .key_out = key}))
    {
        cli_check(0, "the view opens");
        return cli_on_check();
    }
    cli_check(EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key), "the tab opens as a skeleton");
    EMBED_CALL(r2d_sheets.baked, CliServersSheetsCfg, .path = s_path, .text = s_region, .size = length_of(s_region),
               .run = 1ULL);
    stepped(key);
    mesh_checked(key);
    edit_checked(key);
    edit_words_checked(key);
    shape_checked(key);
    border_checked(key);
    return cli_on_check();
}
