// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_mesh_check.h: what the checks of the meshes of the skeleton editor share, on a tree of their own. The art is
// an SVG file with a box of 6 by 4 in the group `face`, and the region of the check leaves its size out. The check
// bakes the text through the store of the sheets, which then gives the size of the image
#ifndef SKELETON_MESH_CHECK_H
#define SKELETON_MESH_CHECK_H
#include "../../../../../includes/base/arith/arith.h"
#include "../../../../../includes/develop/editor/view.h"
#include "../../../../../includes/program/command_line/command_line.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_editor.h"
#include "../../../../../ui/r2d/skeleton/skeleton_editor_bone.h"
#include "../../../../../ui/r2d/skeleton/skeleton_editor_keys.h"
#include "../../../../../ui/r2d/skeleton/skeleton_editor_mesh.h"
#include "../../../../../ui/r2d/skeleton/skeleton_editor_tree.h"
#include "../cli/cli_check.h"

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
static inline size_t length_of(const char *text)
{
    return EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = CHECK_TEXT);
}

// the file `relative` of the tree written with `text`, its whole path into `path`
static inline void file_written(const char *relative, const char *text, char *path)
{
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = relative, .joined = path);
    cli_check(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path, .bytes = text,
                         .size = length_of(text)),
              relative);
}

// the text of a view copied into the text of the check, cut at its room
static inline void text_copied(const EachTextLengthCfg *args)
{
    const size_t bytes = (args->length < (CHECK_TEXT - 1u)) ? (size_t)args->length : (CHECK_TEXT - 1u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_text, .src = args->text, .bytes = bytes);
    s_text[bytes] = '\0';
}

// 1 where the text of the view `key` is the terminated `text`
static inline int view_is(const char *key, const char *text)
{
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = text_copied, .context = NULL);
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_text, .other = text, .cap = CHECK_TEXT) != EMBED_FALSE;
}

// the editor shown on the view `key` and stepped, and what it shows read
static inline void stepped(const char *key)
{
    EMBED_CALL(r2d_skeleton_editor.shown, R2dSkeletonEditorCfg, .key = key, .root = NULL, .path = s_path);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = key);
    EMBED_CALL(r2d_skeleton_editor.view, R2dSkeletonEditorCfg, .shown_out = &s_shown);
}

// the cursor of the view `key` put on the line `line` from 1, as the view of the editor puts it. 1 where it goes there
static inline int cursor_put(const char *key, unsigned int line)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
    const ViewInput placed = {.type = VIEW_POSITION, .row = (unsigned long long)line - 1ULL};
    return EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &placed, .err_msg = &err_msg) != 0;
}

// Mesh pressed, and the cursor put on the line that it gives. The answer is that line
static inline unsigned int mesh_pressed(const char *key)
{
    const unsigned int line = EMBED_CALL(r2d_skeleton_mesh.turned, R2dSkeletonEditorCfg, .key = key);
    cli_check((line != 0u) && cursor_put(key, line), "Mesh gives the line of the attachment");
    return line;
}

// The attachment `name` of the tree pressed: its row picked, and the cursor on its statement
static inline int row_pressed(const char *key, const char *name)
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

// a press of Edit Mesh at `x`, `y`, with `clicks` presses in a row
static inline unsigned int mesh_put(const char *key, float x, float y, unsigned int clicks)
{
    return EMBED_CALL(r2d_skeleton_mesh.pressed, R2dSkeletonEditorCfg, .key = key, .x = x, .y = y, .grip = 0.5f,
                      .at = clicks);
}

// the drag of the last press to `x`, `y`, and what the editor then shows
static inline int mesh_moved(const char *key, float x, float y)
{
    const int moved =
        EMBED_CALL(r2d_skeleton_editor.dragged, R2dSkeletonEditorCfg, .key = key, .x = x, .y = y, .grip = 0.5f);
    stepped(key);
    return moved;
}

// the release of the last press, and what the editor then shows
static inline void mesh_let_go(const char *key)
{
    EMBED_CALL(r2d_skeleton_editor.released, R2dSkeletonEditorCfg, .key = key);
    stepped(key);
}

// the word `at` of Edit Mesh pressed, and what the editor then shows
static inline int mesh_word(const char *key, unsigned int at)
{
    const int edited = EMBED_CALL(r2d_skeleton_mesh.picked, R2dSkeletonEditorCfg, .key = key, .at = at);
    stepped(key);
    return edited;
}

// 1 where the vertex `vertex` on show is at `x`, `y`, inside a hundredth of a pixel
static inline int vertex_at(unsigned int vertex, float x, float y)
{
    const float *const place = &s_shown.mesh.places[2u * vertex];
    return (vertex < s_shown.mesh.vertices) && ((arith_abs_f32(place[0] - x) + arith_abs_f32(place[1] - y)) < 0.01f);
}

// 1 where the text of the view `key` holds `line`
static inline int view_holds(const char *key, const char *line)
{
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = text_copied, .context = NULL);
    const size_t length = length_of(line);
    return EMBED_CALL(cellul.has, CatenaFinitaCfg, .src = s_text, .cap = CHECK_TEXT, .other = line,
                      .other_cap = length + 1u, .other_len = length) != EMBED_FALSE;
}

// the whole text of the view `key` replaced by `text`
static inline void text_put(const char *key, const char *text)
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
static inline void baked_again(const char *key)
{
    static unsigned long long s_run = 1ULL;
    s_run += 1ULL;
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = text_copied, .context = NULL);
    EMBED_CALL(r2d_sheets.baked, CliServersSheetsCfg, .path = s_path, .text = s_text, .size = length_of(s_text),
               .run = s_run);
    stepped(key);
}

// the row of the mesh pressed, and its attachment then the selection of the viewport
static inline int mesh_row_pressed(const char *key)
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

// The tree of the check made in the folder `folder`, with the region in its `.skeleton`. The view then opens as a
// skeleton, and its key goes into `key`, NAME_MAX_LEN bytes. 1, or 0 where the view does not open
static inline int mesh_begun(const char *folder, char *key)
{
    cli_check_folder(folder, s_root);
    char art[PATH_MAX_LEN];
    file_written("art.svg", s_art, art);
    file_written("quad.skeleton", s_region, s_path);
    char why_text[ERR_MSG_MAX_LEN];
    VerbaLinea why = mmgr_line_over(why_text, sizeof(why_text));
    const int place = view_file_open(s_root, "quad.skeleton", 40u, 120u, NULL, &why);
    // the place of the view is not negative where the view opens
    if ((place < 0) || !editor_view_key(&(ViewAtCfg){.at = (unsigned int)place, .key_out = key}))
    {
        cli_check(0, "the view opens");
        return 0;
    }
    cli_check(EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = key), "the tab opens as a skeleton");
    EMBED_CALL(r2d_sheets.baked, CliServersSheetsCfg, .path = s_path, .text = s_region, .size = length_of(s_region),
               .run = 1ULL);
    stepped(key);
    return 1;
}

#endif
