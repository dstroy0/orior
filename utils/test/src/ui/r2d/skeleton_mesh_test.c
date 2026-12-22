// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_mesh_test.c: the meshes of the skeleton editor, on a tree of its own. The art is an SVG file with a box of 6
// by 4 in the group `face`, and the region of the check leaves its size out. The check bakes the text through the store
// of the sheets, which then gives the size of the image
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
    return cli_on_check();
}
