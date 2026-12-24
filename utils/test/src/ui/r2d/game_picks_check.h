// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_picks_check.h: what the checks of a selection of more than one instance share, on a tree of their own. The game
// has six instances. Two of them are below the second one, and the last one carries a light. The check presses the rows
// of the Hierarchy as the window does
#ifndef GAME_PICKS_CHECK_H
#define GAME_PICKS_CHECK_H
#include "../../../../../includes/editor/view.h"
#include "../../../../../includes/window/block.h"
#include "../../../../../includes/window/icons.h"
#include "../../../../../ui/gui/src/pane.h"
#include "../../../../../ui/r2d/game/game_editor.h"
#include "../../../../../ui/r2d/game/game_picks.h"
#include "../../../../../ui/r2d/game/game_tree.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/view/gameview.h"
#include "../../../../../ui/r2d/view/gameview_tree.h"
#include "../../../../../ui/r2d/view/viewpanels.h"
#include "../cli/cli_check.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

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

// the parts that each step of the check takes: the host of the view, its frame, its glyphs and the key of the game
typedef struct
{
    Work work;
    WindowFrame frame;
    Glyphs glyphs;
    Raster raster;
    char key[NAME_MAX_LEN];
    int place;
} PicksCheck;

static PicksCheck s_check;
static Icons s_icons;
static char s_root[PATH_MAX_LEN];

// The instances of the game, in the order of their lines, which is that of their rows too. The two limbs are below the
// second one
#define ONE 0u
#define TWO 1u
#define LEFT 2u
#define RIGHT 3u
#define THREE 4u
#define LAMP 5u
#define INSTANCES 6u

// the rows: the room, the free light, the six instances, and the light that the last one carries
#define PICKS_ROWS 9u
#define ROW_ROOM 0u
#define ROW_SUN 1u
#define ROW_OF(instance_) ((instance_) + 2u)
#define ROW_GLOW 8u

// the text of the game in two parts: the statements before the instances, and the line of each instance
#define PICKS_HEAD                                                                                                     \
    "game picks\n"                                                                                                     \
    "view 32 24\n"                                                                                                     \
    "atlas dot dot.skeleton\n"                                                                                         \
    "light sun global color ffffff intensity 1\n"                                                                      \
    "light glow spot color ffffff intensity 1 outer_radius 8\n"                                                        \
    "object crate sprite_index dot.dot.move\n"                                                                         \
    "object lamp sprite_index dot.dot.move light glow\n"
#define LINE_ONE "instance crate 8 12 name one\n"
#define LINE_TWO "instance crate 24 12 name two\n"
#define LINE_LEFT "instance crate 2 0 name left parent two\n"
#define LINE_RIGHT "instance crate 4 0 name right parent two\n"
#define LINE_THREE "instance crate 16 4 name three\n"
#define LINE_LAMP "instance lamp 16 20 name lamp\n"
#define PICKS_LINES LINE_ONE LINE_TWO LINE_LEFT LINE_RIGHT LINE_THREE LINE_LAMP
static const char s_game[] = PICKS_HEAD PICKS_LINES;

// the line of the first instance in that text, from 0
#define LINE_FIRST 7ULL

// a red square of eight units round its root, and an animation that holds it still
static const char s_skeleton[] = "skeleton dot\n"
                                 "x -8\n"
                                 "y -8\n"
                                 "size 16 16\n"
                                 "fps 2\n"
                                 "bone root\n"
                                 "slot root.body attachment square\n"
                                 "skin default\n"
                                 "attachment root.body.square region\n"
                                 "rect -4 -4 8 8 color ff0000ff\n"
                                 "end\n"
                                 "end\n"
                                 "animation move\n"
                                 "time 0\n"
                                 "root.translate(px 0 0)\n"
                                 "end\n";

// the file `relative` of the tree written with `text`
static inline void file_written(const char *relative, const char *text)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = relative, .joined = path);
    cli_check(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path, .bytes = text,
                         .size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = 1ULL << 20u})),
              relative);
}

// the editor stepped. 1 where the frame or the refusal changed
static inline int editor_stepped(void)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "room/picks.game", .joined = path);
    return EMBED_CALL(r2d_game_editor.step, R2dGameEditorCfg, .key = s_check.key, .path = path);
}

// the body of the Hierarchy
static inline Rect tree_body(void)
{
    const WorkCfg work = {.frame = &s_check.frame, .rect = s_check.frame.editor};
    R2dViewPanels laid;
    EMBED_CALL(r2d_view_panels.laid, R2dViewPanelsCfg, .work = &work, .laid_out = &laid, .shows = R2D_GAMEVIEW_PANELS);
    return laid.body[R2D_PANEL_HIERARCHY];
}

// the instance that the editor selects, R2D_GAME_EDITOR_NONE for none
static inline unsigned int selected_read(void)
{
    R2dGameEditorShown shown;
    const WorkCfg work = {.frame = &s_check.frame, .rect = s_check.frame.editor};
    (void)gameview_laid(&work, &shown);
    return shown.selected;
}

// a press on the name of the row at the place `at` with the keys `mods` down, let go at once
static inline void row_pressed(unsigned int at, unsigned int mods)
{
    const Rect body = tree_body();
    const int x = body.x + body.width - 8;
    // a row of the check is far inside an int
    const int y = body.y + ((int)at * GUI_PANE_ROW) + (GUI_PANE_ROW / 2);
    const unsigned int index = EMBED_CALL(window_work.hit, WorkCfg, .work_read = &s_check.work, .frame = &s_check.frame,
                                          .glyphs = &s_check.glyphs, .x = x, .y = y);
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = &s_check.work, .frame = &s_check.frame,
                     .glyphs = &s_check.glyphs, .index = index, .x = x, .y = y, .mods = mods);
    EMBED_CALL(window_work.released, WorkCfg, .work = &s_check.work, .frame = &s_check.frame, .glyphs = &s_check.glyphs,
               .x = x, .y = y);
    cli_check(index == R2D_GAMEVIEW_TREE_ROWS + at, "a row takes a press");
}

// the row of the active one, R2D_GAME_EDITOR_NONE where the rows do not light one row alone
static inline unsigned int lit_at(void)
{
    R2dGameTreeRow row;
    unsigned int found = R2D_GAME_EDITOR_NONE;
    unsigned int count = 0u;
    for (unsigned int at = 0u; EMBED_CALL(r2d_game_tree.row, R2dGameTreeCfg, .at = at, .row_out = &row) != 0; at += 1u)
    {
        found = (row.lit != 0u) ? at : found;
        count += row.lit;
    }
    return (count == 1u) ? found : R2D_GAME_EDITOR_NONE;
}

// The selected instances as bits, one for each place in the text. It is 0 where the count of them or a row differs
static inline unsigned int picks_read(void)
{
    unsigned int bits = 0u;
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < INSTANCES; at += 1u)
    {
        const unsigned int has = r2d_game_picks.has(&(R2dGamePicksCfg){.index = at}) ? 1u : 0u;
        bits |= has << at;
        count += has;
    }
    R2dGameTreeRow row;
    unsigned int rows = 0u;
    for (unsigned int at = 0u; EMBED_CALL(r2d_game_tree.row, R2dGameTreeCfg, .at = at, .row_out = &row) != 0; at += 1u)
    {
        rows += row.chosen;
    }
    const int alike = (count == rows) && (count == r2d_game_picks.count(&(R2dGamePicksCfg){.tops = 0}));
    return alike ? bits : 0u;
}

// 1 where the selection has the instances `bits`, and `active` is the active one of them
static inline int picks_are(unsigned int bits, unsigned int active)
{
    return (picks_read() == bits) && (lit_at() == ROW_OF(active)) && (selected_read() == active);
}

// the selected instances with no selected instance over them
static inline unsigned int tops_read(void)
{
    return r2d_game_picks.count(&(R2dGamePicksCfg){.tops = 1});
}

// a bit of the instance `instance_`
#define BIT(instance_) (1u << (instance_))

// The text from the start of the line `from` to the start of the line `to`, from 0, replaced with `text` in the view
// of the game. Then the step that reads it
static inline void lines_replaced(unsigned long long from, unsigned long long to, const char *text)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const ViewInput replaced = {.type = VIEW_REPLACE,
                                .text = text,
                                .length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = 256u}),
                                .from = {from, 0ULL},
                                .to = {to, 0ULL},
                                .drag = VIEW_DRAG_NONE};
    cli_check(
        EMBED_CALL(view_input_table.input, ViewInputCfg, .key = s_check.key, .input = &replaced, .err_msg = &err_msg) &&
            editor_stepped(),
        "the view takes the edit, and the step reads it");
}

// the room for the text of the game with the copies of the check
#define WRITE_TEXT 4096u

// the text of a view copied into the text of the context, cut at its room
static inline void text_copied(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the text of the check
    char *const out = (char *)args->context;
    // a length below WRITE_TEXT is inside a size
    const size_t bytes = (args->length < (WRITE_TEXT - 1ULL)) ? (size_t)args->length : (WRITE_TEXT - 1u);
    memor.cpy(&(MemoriaCfg){.dst = out, .src = args->text, .bytes = bytes});
    out[bytes] = '\0';
}

// 1 where the whole text of the view is `text`
static inline int view_is(const char *text)
{
    char now[WRITE_TEXT] = {0};
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = s_check.key, .each = text_copied, .context = now);
    return cellul.eq(&(CatenaFinitaCfg){.src = now, .other = text, .cap = sizeof(now)}) != 0;
}

// one undo in the view of the game, then the step that reads it
static inline void undone(void)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const ViewInput undo = {.type = EDITOR_VIEW_KEY, .name = "undo"};
    cli_check(
        EMBED_CALL(view_input_table.input, ViewInputCfg, .key = s_check.key, .input = &undo, .err_msg = &err_msg) &&
            editor_stepped(),
        "the view takes the undo, and the step reads it");
}

// The pool, the window of the check, and the editor on the game. The files go into the folder `folder`. 1, or 0 where
// the window has no glyphs
static inline int picks_begun(const char *folder)
{
    (void)pool_made(POOL_BYTES);
    cli_check(EMBED_CALL(window_block_size.init, BlockSizeCfg, .pages = &g_gui_pages, .width = CLI_CHECK_MONITOR_WIDTH,
                         .height = CLI_CHECK_MONITOR_HEIGHT),
              "the block is reserved for the monitor");
    char error_text[1024];
    VerbaLinea why = {error_text, sizeof(error_text), 0ULL};
    if (!EMBED_CALL(window_glyphs.init, GlyphsCfg, .glyphs = &s_check.glyphs, .faces = &g_gui_faces, .err_msg = &why))
    {
        (void)mmgr_line_finish(&why);
        cli_check(0, error_text);
        return 0;
    }
    EMBED_CALL(window_icons.init, IconsCfg, .icons = &s_icons);
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &s_check.raster, .width = 1440u, .height = 920u),
              "the raster of the window has its pixels");
    EMBED_CALL(frame_scale.layout, FrameScaleCfg, .frame = &s_check.frame, .width = 1440u, .height = 920u,
               .scale = 100);
    cli_check_folder(folder, s_root);
    char room[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "room", .joined = room);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = room);
    file_written("room/picks.game", s_game);
    file_written("room/dot.skeleton", s_skeleton);
    s_check.place = view_file_open(s_root, "room/picks.game", 40u, 120u, NULL, &why);
    // the place of the view is not negative, as checked
    cli_check((s_check.place >= 0) &&
                  editor_view_key(&(ViewAtCfg){.at = (unsigned int)s_check.place, .key_out = s_check.key}),
              "the view of the game opens");
    cli_check(EMBED_CALL(r2d_game_editor.opened, R2dGameEditorCfg, .key = s_check.key) && editor_stepped(),
              "the editor opens and reads the game");
    EMBED_CALL(window_work.init, WorkCfg, .work = &s_check.work);
    EMBED_CALL(window_work.open, WorkCfg, .work = &s_check.work, .table = &r2d_gameview_table, .frame = &s_check.frame);
    cli_check((EMBED_CALL(r2d_game_tree.seen, R2dGameTreeCfg, .at = 0u) == PICKS_ROWS) && (picks_read() == 0u),
              "the tree has its rows, and no instance is selected");
    return 1;
}

// the instances `bits` selected by their rows, with `active` as the active one of them
static inline void group_picked(unsigned int bits, unsigned int active)
{
    unsigned int mods = 0u;
    for (unsigned int at = 0u; at < INSTANCES; at += 1u)
    {
        if (((bits & BIT(at)) != 0u) && (at != active))
        {
            row_pressed(ROW_OF(at), mods);
            mods = MOD_CONTROL;
        }
    }
    row_pressed(ROW_OF(active), mods);
    cli_check(picks_are(bits, active), "the presses select the group");
}

#endif
