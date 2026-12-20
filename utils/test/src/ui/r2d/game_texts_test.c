// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_texts_test.c: the texts of the files of a game in the game editor, on a tree of its own. The game names one map.
//
// The step reads the game again where the view of the map opens, changes or closes. A change in the view of the map
// that the disk does not hold refuses the game. Thus the play reads the map from its view, and not from the disk. One
// undo takes the change back, and the game runs again
#include "../../../../../includes/editor/view.h"
#include "../../../../../ui/r2d/game/game_editor.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../cli/cli_check.h"

// The state that main.c of r2d defines. The script gui_test.sh links the sources of r2d without main.c, and this check
// runs the editor alone, with no window of r2d
R2d g_r2d;

// The editor of the check gives no text of r2d, and thus a text is a failure
void r2d_said(const R2dCfg *args)
{
    cli_check(0, args->text);
}

// The editor of the check refuses nothing of r2d, and thus a refusal is a failure. The answer is 1, as main.c gives it
int r2d_refused(const R2dCfg *args)
{
    cli_check(0, args->text);
    return 1;
}

static char s_root[PATH_MAX_LEN];

// a room of 32 by 24 with the map `one`
static const char s_game[] = "game texts\n"
                             "view 32 24\n"
                             "map one one.tmx\n";

// a map of two empty cells
static const char s_map[] =
    "<map orientation=\"orthogonal\" width=\"2\" height=\"1\" tilewidth=\"8\" tileheight=\"8\">\n"
    " <layer name=\"ground\" width=\"2\" height=\"1\"><data encoding=\"csv\">0,0</data></layer>\n"
    "</map>\n";

// the file `relative` of the tree written with `text`
static void file_written(const char *relative, const char *text)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = relative, .joined = path);
    cli_check(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path, .bytes = text,
                         .size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = 1ULL << 20u})),
              relative);
}

// the editor of the view `key` stepped. 1 where the frame or the refusal changed
static int editor_stepped(const char *key)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "room/texts.game", .joined = path);
    return EMBED_CALL(r2d_game_editor.step, R2dGameEditorCfg, .key = key, .path = path);
}

// the bytes of the refusal that the editor shows, 0 where the game runs
static unsigned int refusal_bytes(void)
{
    R2dGameEditorShown shown;
    EMBED_CALL(r2d_game_editor.view, R2dGameEditorCfg, .width = 640u, .height = 480u, .shown_out = &shown);
    return shown.refusal_length;
}

// The view of the file `relative` opened, with its key into `key` and its place into `place_out`. 1 where it opened
static int view_opened(const char *relative, char *key, unsigned int *place_out)
{
    char why_text[ERR_MSG_MAX_LEN];
    VerbaLinea why = {why_text, sizeof(why_text), 0ULL};
    const int place = view_file_open(s_root, relative, 40u, 120u, NULL, &why);
    // the place of the view is not negative, as checked
    *place_out = (place >= 0) ? (unsigned int)place : 0u;
    return (place >= 0) && editor_view_key(&(ViewAtCfg){.at = *place_out, .key_out = key});
}

// The bytes `text` put in place of the bytes from `from` to `to` on the first line of the view `key`, as one undo step
static int first_line_replaced(const char *key, unsigned long long from, unsigned long long to, const char *text)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const ViewInput replaced = {.type = VIEW_REPLACE,
                                .text = text,
                                .length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = 64u}),
                                .from = {0ULL, from},
                                .to = {0ULL, to},
                                .drag = VIEW_DRAG_NONE};
    return EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &replaced, .err_msg = &err_msg);
}

// One undo of the view `key`. 1 where the view took it
static int undone(const char *key)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const ViewInput undo = {.type = EDITOR_VIEW_KEY, .name = "undo"};
    return EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &undo, .err_msg = &err_msg);
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check_folder("game_texts_tree", s_root);
    char room[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "room", .joined = room);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = room);
    file_written("room/texts.game", s_game);
    file_written("room/one.tmx", s_map);
    char game_key[NAME_MAX_LEN];
    unsigned int game_place = 0u;
    cli_check(view_opened("room/texts.game", game_key, &game_place), "the view of the game opens");
    cli_check(EMBED_CALL(r2d_game_editor.opened, R2dGameEditorCfg, .key = game_key) && editor_stepped(game_key) &&
                  (refusal_bytes() == 0u),
              "the editor reads the game and its map from the disk");
    cli_check(!editor_stepped(game_key), "a step with no change reads nothing");
    char map_key[NAME_MAX_LEN];
    unsigned int map_place = 0u;
    cli_check(view_opened("room/one.tmx", map_key, &map_place), "the view of the map opens");
    cli_check(editor_stepped(game_key) && (refusal_bytes() == 0u), "the step reads the map from its view");
    cli_check(!editor_stepped(game_key), "the next step reads nothing");
    cli_check(first_line_replaced(map_key, 1ULL, 4ULL, "pam"), "the view of the map takes a change");
    cli_check(editor_stepped(game_key) && (refusal_bytes() != 0u),
              "a change in the view of the map that the disk does not hold refuses the game");
    cli_check(!editor_stepped(game_key), "a refused game reads nothing with no change");
    cli_check(undone(map_key) && editor_stepped(game_key) && (refusal_bytes() == 0u),
              "one undo in the view of the map runs the game again");
    view_file_close(&(ViewAtCfg){.at = map_place});
    cli_check(editor_stepped(game_key) && (refusal_bytes() == 0u), "a close of the view of the map reads the disk");
    cli_check(!editor_stepped(game_key), "the step after the close reads nothing");
    EMBED_CALL(r2d_game_editor.closed, R2dGameEditorCfg, .key = game_key);
    return cli_on_check();
}
