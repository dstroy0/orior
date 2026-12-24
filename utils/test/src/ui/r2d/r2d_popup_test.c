// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_popup_test.c: the menu of a right press on the Hierarchy of r2d. A press on a row selects the row, and a press
// past the rows selects the room. The menu opens at the pointer, and a press on one of its rows runs its command. A
// right press on the Scene moves the camera and opens no menu
#include "../../../../../includes/window/block.h"
#include "../../../../../ui/gui/src/faces.h"
#include "../../../../../ui/gui/src/pages.h"
#include "../../../../../ui/r2d/game/game_camera.h"
#include "../../../../../ui/r2d/game/game_editor.h"
#include "../../../../../ui/r2d/game/game_picks.h"
#include "../../../../../ui/r2d/game/game_tree.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/view/gameview.h"
#include "../../../../../ui/r2d/view/gameview_tree.h"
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

// The body has a turn of 90 degrees and a scale of 2. Its two arms have their lines apart, with other statements and an
// instance between them. The last line has no line end
static const char s_game[] = "game nest\n"
                             "view 320 180\n"
                             "atlas dot dot.skeleton\n"
                             "object post sprite_index dot.dot.move\n"
                             "object limb.arm sprite_index dot.dot.move\n"
                             "instance post 100 80 name body image_angle 90 image_xscale 2 image_yscale 2\n"
                             "instance limb.arm 10 0 name left parent body\n"
                             "instance post 200 40\n"
                             "variable post age 3\n"
                             "instance limb.arm 2 0 parent left image_alpha 0.5\n"
                             "instance limb.arm 120 60 name loose\n"
                             "instance limb.arm 5 5 parent body name \"right arm\"";

// the instances of the game, in their order
#define LEFT 1u
#define LOOSE 4u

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

// what each part of the check reads: the key of the view and the file of the game
typedef struct
{
    char key[NAME_MAX_LEN];
    char path[PATH_MAX_LEN];
} Check;

static Check s_check;

static char s_root[PATH_MAX_LEN];

// the file `relative` of the tree written with `text`
static void file_written(const char *relative, const char *text)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = relative, .joined = path);
    cli_check(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path, .bytes = text,
                         .size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = 1ULL << 20u})),
              relative);
}

// what the editor shows for the middle of the view
static R2dGameEditorShown shown_read(void)
{
    R2dGameEditorShown shown;
    const WorkCfg work = {.frame = &g_r2d.frame, .rect = g_r2d.frame.editor};
    (void)gameview_laid(&work, &shown);
    return shown;
}

// the step of the editor, which reads a changed text
static void stepped(void)
{
    (void)EMBED_CALL(r2d_game_editor.step, R2dGameEditorCfg, .key = s_check.key, .path = s_check.path);
}

// the game of the file `relative` opened in the editor, in place of the game that it shows
static void game_opened(const char *relative)
{
    char error_text[ERR_MSG_MAX_LEN];
    VerbaLinea why = {error_text, sizeof(error_text), 0ULL};
    EMBED_CALL(r2d_game_editor.closed, R2dGameEditorCfg, .key = s_check.key);
    const int place = view_file_open(s_root, relative, 40u, 120u, NULL, &why);
    // the place of the view is not negative, as checked
    cli_check((place >= 0) && editor_view_key(&(ViewAtCfg){.at = (unsigned int)place, .key_out = s_check.key}),
              "the view of the game opens");
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = relative, .joined = s_check.path);
    const int reads = EMBED_CALL(r2d_game_editor.opened, R2dGameEditorCfg, .key = s_check.key) &&
                      EMBED_CALL(r2d_game_editor.step, R2dGameEditorCfg, .key = s_check.key, .path = s_check.path);
    const R2dGameEditorShown shown = shown_read();
    cli_check(reads && (shown.refusal_length == 0u), (shown.refusal_length == 0u) ? relative : shown.refusal);
}

// the text of a view copied into the text of the context, cut at its room
static void text_copied(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the text of the check
    char *const out = (char *)args->context;
    const size_t bytes = (args->length < 4095ULL) ? (size_t)args->length : 4095u;
    memor.cpy(&(MemoriaCfg){.dst = out, .src = args->text, .bytes = bytes});
    out[bytes] = '\0';
}

// whether the text of the view holds `line`
static int view_holds(const char *line)
{
    char text[4096] = {0};
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = s_check.key, .each = text_copied, .context = text);
    const size_t length = cellul.len(&(CatenaFinitaCfg){.src = line, .cap = sizeof(text)});
    return cellul.has(&(CatenaFinitaCfg){
        .src = text, .cap = sizeof(text), .other = line, .other_cap = length + 1u, .other_len = length});
}

// the row of the instance `index` in the Hierarchy
static unsigned int row_of(unsigned int index)
{
    unsigned int at = 0u;
    R2dGameTreeRow row = {0};
    while (EMBED_CALL(r2d_game_tree.row, R2dGameTreeCfg, .at = at, .row_out = &row) &&
           ((row.kind != R2D_GAME_TREE_INSTANCE) || (row.index != index)))
    {
        at += 1u;
    }
    return at;
}

// the instance `index` selected by its row in the Hierarchy
static void chosen(unsigned int index)
{
    cli_check(EMBED_CALL(r2d_game_selection.chosen, R2dGameEditorCfg, .index = row_of(index)) &&
                  (shown_read().selected == index),
              "a row of the Hierarchy selects its instance");
}

// The first place down the window, from its middle across the Hierarchy, whose hit is `index`. 1, or 0 for no such
// place
static int hit_found(unsigned int index, Input *place)
{
    const Rect editor = g_r2d.frame.editor;
    for (int y = editor.y; y < (editor.y + editor.height); y += 1)
    {
        *place = (Input){.type = INPUT_DOWN, .button = BUTTON_RIGHT, .x = editor.x + 90, .y = y};
        if (EMBED_CALL(window_work.hit, WorkCfg, .work_read = &g_r2d.work, .frame = &g_r2d.frame,
                       .glyphs = &g_r2d.glyphs, .x = place->x, .y = y) == index)
        {
            return 1;
        }
    }
    return 0;
}

// The place of the row of the open menu whose command is `command` into `place`. 1, or 0 where the menu has none
static int row_found(const char *command, Input *place)
{
    const Rect menu = g_r2d.menubar.menu_rect[0];
    for (int y = menu.y; y < (menu.y + menu.height); y += 1)
    {
        unsigned int level = 0u;
        unsigned int index = 0u;
        CommandLineItem item;
        *place = (Input){.type = INPUT_DOWN, .button = BUTTON_LEFT, .x = menu.x + (menu.width / 2), .y = y};
        if ((EMBED_CALL(gui_menubar_x.hit, GuiMenubarXCfg, .menubar_read = &g_r2d.menubar, .scale = g_r2d.frame.scale,
                        .x = place->x, .y = y, .level = &level, .index = &index) == CLI_HIT_MENU_ROW) &&
            menus_row(&(MenusCfg){.level = level, .at = index, .item = &item}) &&
            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = item.command, .other = command, .cap = LABEL_MAX_LEN))
        {
            return 1;
        }
    }
    return 0;
}

// a press with the right button at `place`
static void right_pressed(const Input *place)
{
    EMBED_CALL(r2d_right_pressed, R2dCfg, .r2d = &g_r2d, .input = place);
}

// a right press on a selected row keeps the selection, and one on another row selects that row alone
static void kept_checked(void)
{
    Input place;
    chosen(LEFT);
    cli_check(
        EMBED_CALL(r2d_game_selection.chosen, R2dGameEditorCfg, .index = row_of(LOOSE), .how = R2D_GAME_PICK_TURNED) &&
            hit_found(R2D_GAMEVIEW_TREE_ROWS + row_of(LEFT), &place),
        "a second row goes into the selection");
    right_pressed(&place);
    cli_check((r2d_game_picks.count(&(R2dGamePicksCfg){.tops = 0}) == 2u) && (menus_levels() == 1u),
              "a right press on a selected row keeps the selection for the commands of the menu");
    menus_close(&(MenusCfg){.level = 0u});
    cli_check(hit_found(R2D_GAMEVIEW_TREE_ROWS + row_of(0u), &place), "the Hierarchy has the row of the body");
    right_pressed(&place);
    cli_check((r2d_game_picks.count(&(R2dGamePicksCfg){.tops = 0}) == 1u) && (shown_read().selected == 0u),
              "a right press on another row selects it alone");
    menus_close(&(MenusCfg){.level = 0u});
}

// The menu of a row
static void row_checked(void)
{
    Input place;
    const unsigned int at = row_of(LEFT);
    cli_check(hit_found(R2D_GAMEVIEW_TREE_ROWS + at, &place), "the Hierarchy has the row of the left arm");
    right_pressed(&place);
    cli_check(shown_read().selected == LEFT, "a right press on a row selects its instance");
    cli_check((menus_levels() == 1u) && (g_r2d.held == R2D_HELD_NONE), "a menu opens, and no press holds the view");
    const Rect menu = g_r2d.menubar.menu_rect[0];
    cli_check((menu.width > 0) && (menu.x >= place.x) && (menu.x <= (place.x + 8)) && (menu.y >= place.y) &&
                  (menu.y <= (place.y + 8)),
              "the menu stands at the pointer");
    static const char *const s_rows[] = {"cut",
                                         "copy",
                                         "paste",
                                         "paste-as-child-world",
                                         "paste-as-child-local",
                                         "rename",
                                         "duplicate",
                                         "delete",
                                         "set-as-first-sibling",
                                         "set-as-last-sibling",
                                         "set-as-default-parent",
                                         "clear-default-parent",
                                         "create-empty",
                                         "create-empty-child",
                                         "create-empty-parent",
                                         "freeform-light-2d",
                                         "global-light-2d"};
    for (unsigned int row = 0u; row < (sizeof(s_rows) / sizeof(s_rows[0])); row += 1u)
    {
        Input at_row;
        cli_check(row_found(s_rows[row], &at_row), s_rows[row]);
    }
    Input row;
    cli_check(row_found("paste", &row) && EMBED_CALL(r2d_menus_pressed, R2dCfg, .r2d = &g_r2d, .input = &row) &&
                  (menus_levels() == 1u),
              "with no copy, the row of Paste cannot be chosen");
    cli_check(row_found("duplicate", &row) && EMBED_CALL(r2d_menus_pressed, R2dCfg, .r2d = &g_r2d, .input = &row) &&
                  (menus_levels() == 0u),
              "a press on Duplicate closes the menu");
    stepped();
    cli_check(view_holds("name left_1 parent body"), "and the game has a second left arm");
}

// The menu past the rows, and on a row of a hand
static void rest_checked(void)
{
    Input place;
    cli_check(hit_found(R2D_GAMEVIEW_TREE_ROWS + row_of(LOOSE), &place), "the Hierarchy has the row of the loose arm");
    Input hand = place;
    hand.x = g_r2d.frame.editor.x + 30;
    right_pressed(&hand);
    cli_check((shown_read().selected == LOOSE) && (menus_levels() == 1u), "a right press on a hand is on its row");
    // the last row of the panel is far below the rows of the game
    place.y = g_r2d.frame.editor.y + g_r2d.frame.editor.height;
    while ((place.y > g_r2d.frame.editor.y) &&
           !EMBED_CALL(window_work.menu, WorkCfg, .work_read = &g_r2d.work, .frame = &g_r2d.frame,
                       .glyphs = &g_r2d.glyphs, .index = WORK_NOTHING, .x = place.x, .y = place.y))
    {
        place.y -= 1;
    }
    right_pressed(&place);
    R2dGameTreeRow row;
    EMBED_CALL(r2d_game_tree.picked, R2dGameTreeCfg, .row_out = &row);
    cli_check((row.kind == R2D_GAME_TREE_ROOM) && (menus_levels() == 1u),
              "a right press past the rows selects the room and opens the menu");
    menus_close(&(MenusCfg){.level = 0u});
}

// the move of the pointer to `x`, `y` while the view has the press
static void work_moved_to(int x, int y)
{
    (void)EMBED_CALL(window_work.moved, WorkCfg, .work = &g_r2d.work, .frame = &g_r2d.frame, .glyphs = &g_r2d.glyphs,
                     .x = x, .y = y);
}

// A press of the right button at `from` with the keys `mods`, a move by `across` and `down`, and the release there. The
// answer is the count of the levels of the open menu
static unsigned int right_dragged(Input from, unsigned int mods, int across, int down)
{
    menus_close(&(MenusCfg){.level = 0u});
    from.mods = mods;
    right_pressed(&from);
    cli_check((menus_levels() == 0u) && (g_r2d.held == R2D_HELD_RIGHT), "a right press on the Scene holds the camera");
    work_moved_to(from.x + across, from.y + down);
    from.type = INPUT_UP;
    from.x += across;
    from.y += down;
    EMBED_CALL(r2d_released, R2dCfg, .r2d = &g_r2d, .input = &from);
    cli_check(g_r2d.held == R2D_HELD_NONE, "the release lets the view go");
    return menus_levels();
}

// 1 where the open menu has each of the `count` commands `rows`
static int rows_found(const char *const *rows, unsigned int count)
{
    unsigned int found = 0u;
    for (unsigned int row = 0u; row < count; row += 1u)
    {
        Input place;
        found += row_found(rows[row], &place) ? 1u : 0u;
    }
    return found == count;
}

// A press of the button `button` at `at` and its release there, with no menu open before
static void clicked(unsigned int button, Input at)
{
    menus_close(&(MenusCfg){.level = 0u});
    const unsigned int index = EMBED_CALL(window_work.hit, WorkCfg, .work_read = &g_r2d.work, .frame = &g_r2d.frame,
                                          .glyphs = &g_r2d.glyphs, .x = at.x, .y = at.y);
    const WorkCfg press = {.work = &g_r2d.work,
                           .frame = &g_r2d.frame,
                           .glyphs = &g_r2d.glyphs,
                           .index = index,
                           .x = at.x,
                           .y = at.y,
                           .clicks = 1u};
    (void)((button == BUTTON_MIDDLE) ? window_work.middle_press(&press) : window_work.press(&press));
    g_r2d.held = (button == BUTTON_MIDDLE) ? R2D_HELD_MIDDLE : R2D_HELD_LEFT;
    at.type = INPUT_UP;
    at.button = button;
    EMBED_CALL(r2d_released, R2dCfg, .r2d = &g_r2d, .input = &at);
}

// 1 where a right press at `at` of the Hierarchy opens the menu of the Hierarchy, which alone has Rename
static int tree_menu_opens(const Input *at)
{
    Input place;
    menus_close(&(MenusCfg){.level = 0u});
    right_pressed(at);
    const int opens = (menus_levels() == 1u) && row_found("rename", &place);
    menus_close(&(MenusCfg){.level = 0u});
    return opens;
}

// The menu of the Hierarchy after each way that a press on the Scene ends. No release but that of the right button
// opens a menu
static void ends_checked(Input scene)
{
    Input row;
    cli_check(hit_found(R2D_GAMEVIEW_TREE_ROWS + row_of(LEFT), &row), "the Hierarchy has the row of the left arm");
    (void)right_dragged(scene, 0u, 0, 0);
    cli_check(tree_menu_opens(&row), "after the menu of the Scene, a right press on a row opens that of the Hierarchy");
    (void)right_dragged(scene, 0u, 0, 0);
    clicked(BUTTON_LEFT, row);
    cli_check(menus_levels() == 0u, "a press of the left button on a row opens no menu");
    cli_check(tree_menu_opens(&row), "and a right press on the row then opens the menu of the Hierarchy");
    clicked(BUTTON_MIDDLE, scene);
    cli_check(menus_levels() == 0u, "a press of the middle button on the Scene opens no menu");
    cli_check(tree_menu_opens(&row), "and a right press on a row then opens the menu of the Hierarchy");
    cli_check((right_dragged(scene, 0u, 0, -40) == 0u) && (right_dragged(scene, 0u, 0, 40) == 0u) &&
                  (right_dragged(scene, 0u, -40, 0) == 0u),
              "a right drag up, down or to the left opens no menu");
}

// an isolation of an instance ends with the room as the selection too
static void isolation_checked(void)
{
    R2dGameTreeEyes eyes = {0};
    chosen(LOOSE);
    (void)EMBED_CALL(r2d_command_run, R2dCfg, .r2d = &g_r2d, .text = "isolate");
    (void)EMBED_CALL(r2d_game_selection.chosen, R2dGameEditorCfg, .index = 0u);
    const int offered = !EMBED_CALL(r2d_game_selection.barred, R2dGameEditorCfg, .name = "isolate");
    (void)EMBED_CALL(r2d_command_run, R2dCfg, .r2d = &g_r2d, .text = "isolate");
    EMBED_CALL(r2d_game_tree.eyes, R2dGameTreeCfg, .eyes_out = &eyes);
    cli_check(offered && (eyes.isolating == 0u), "with the room selected, Isolate ends an isolation");
}

// The menu of the Scene. It opens at the release of a right press with no drag
static void scene_checked(void)
{
    static const char *const s_plain[] = {"paste", "create-empty", "freeform-light-2d", "global-light-2d"};
    static const char *const s_rows[] = {"cut",
                                         "copy",
                                         "paste",
                                         "duplicate",
                                         "delete",
                                         "frame-selected",
                                         "lock-view-to-selected",
                                         "align-view-to-selected",
                                         "move-to-view",
                                         "align-with-view",
                                         "isolate",
                                         "light-2d",
                                         "shadow-caster-2d",
                                         "composite-shadow-caster-2d",
                                         "center-on-children",
                                         "push-to-grid",
                                         "move-grid-to-handle-position",
                                         "reset-grid-to-world"};
    const Rect editor = g_r2d.frame.editor;
    const Input scene = {
        .button = BUTTON_RIGHT, .x = editor.x + (editor.width / 2), .y = editor.y + (editor.height / 3)};
    long long before[2] = {0LL, 0LL};
    long long after[2] = {0LL, 0LL};
    Input place;
    (void)shown_read();
    (void)EMBED_CALL(game_camera_middle, GameCameraCfg, .x_out = &before[0], .y_out = &before[1]);
    cli_check(right_dragged(scene, 0u, 2, 1) == 1u, "a right press with no drag opens the menu of the Scene");
    const Rect menu = g_r2d.menubar.menu_rect[0];
    cli_check((menu.x >= scene.x) && (menu.x <= (scene.x + 10)) && (menu.y >= scene.y) && (menu.y <= (scene.y + 9)),
              "it stands at the pointer");
    cli_check(rows_found(s_plain, 4u) && !row_found("delete", &place) && !row_found("isolate", &place),
              "with the room selected it has the rows of the room");
    (void)EMBED_CALL(game_camera_middle, GameCameraCfg, .x_out = &after[0], .y_out = &after[1]);
    cli_check((before[0] == after[0]) && (before[1] == after[1]), "the camera stays where it was");
    chosen(LOOSE);
    cli_check((right_dragged(scene, 0u, 0, 0) == 1u) && (shown_read().selected == LOOSE),
              "the press selects nothing else");
    cli_check(rows_found(s_rows, (unsigned int)(sizeof(s_rows) / sizeof(s_rows[0]))),
              "with an instance selected it has the rows of an instance");
    R2dGameTreeEyes eyes = {0};
    cli_check(row_found("isolate", &place) && EMBED_CALL(r2d_menus_pressed, R2dCfg, .r2d = &g_r2d, .input = &place) &&
                  (menus_levels() == 0u),
              "a press on Isolate closes the menu");
    EMBED_CALL(r2d_game_tree.eyes, R2dGameTreeCfg, .eyes_out = &eyes);
    cli_check(eyes.isolating == 1u, "and the Scene shows the instance alone");
    cli_check((EMBED_CALL(r2d_command_run, R2dCfg, .r2d = &g_r2d, .text = "isolate") == 1), "the command runs again");
    EMBED_CALL(r2d_game_tree.eyes, R2dGameTreeCfg, .eyes_out = &eyes);
    cli_check(eyes.isolating == 0u, "and ends the isolation");
    cli_check(!EMBED_CALL(r2d_command_named, R2dCfg, .text = "freeze-lattice"), "a setting is no command");
    cli_check(right_dragged(scene, 0u, 40, 0) == 0u, "a right drag opens no menu");
    (void)shown_read();
    (void)EMBED_CALL(game_camera_middle, GameCameraCfg, .x_out = &after[0], .y_out = &after[1]);
    cli_check(after[0] < before[0], "and it moves the camera");
    cli_check(right_dragged(scene, MOD_ALT, 0, 0) == 0u, "a right press with Alt opens no menu");
    cli_check(hit_found(R2D_GAMEVIEW_TREE_ROWS + row_of(LEFT), &place), "the Hierarchy has the row of the left arm");
    cli_check((right_dragged(scene, 0u, place.x - scene.x, place.y - scene.y) == 0u) &&
                  (shown_read().selected == LOOSE),
              "a drag that ends on the Hierarchy opens no menu there and selects nothing");
    (void)EMBED_CALL(r2d_game_selection.chosen, R2dGameEditorCfg, .index = 0u);
    cli_check(EMBED_CALL(r2d_game_selection.barred, R2dGameEditorCfg, .name = "isolate") != 0,
              "the room has no isolation");
    isolation_checked();
    ends_checked(scene);
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check(EMBED_CALL(window_block_size.init, BlockSizeCfg, .pages = &g_gui_pages, .width = CLI_CHECK_MONITOR_WIDTH,
                         .height = CLI_CHECK_MONITOR_HEIGHT),
              "the block is reserved for the monitor");
    char error_text[ERR_MSG_MAX_LEN];
    VerbaLinea why = {error_text, sizeof(error_text), 0ULL};
    // the catalog read first, as main.c reads it
    if (!EMBED_CALL(command_line_commands.read, CommandsCfg, .err_msg = &why) ||
        !EMBED_CALL(window_glyphs.init, GlyphsCfg, .glyphs = &g_r2d.glyphs, .faces = &g_gui_faces, .err_msg = &why))
    {
        (void)mmgr_line_finish(&why);
        cli_check(0, error_text);
        return cli_on_check();
    }
    cli_check_folder("r2d_popup_tree", s_root);
    char room[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "room", .joined = room);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = room);
    file_written("room/nest.game", s_game);
    file_written("room/dot.skeleton", s_skeleton);
    EMBED_CALL(window_icons.init, IconsCfg, .icons = &g_r2d.icons);
    EMBED_CALL(palette_scheme.own_init, PaletteCfg, .own = &g_r2d.palette_own, .scheme = SCHEME_DARK);
    g_r2d.palette = &g_r2d.palette_own.colors;
    g_r2d.game = 1;
    g_r2d.monitor_width = CLI_CHECK_MONITOR_WIDTH;
    g_r2d.monitor_height = CLI_CHECK_MONITOR_HEIGHT;
    // no paint of the lattice wakes a window, as the check opens none
    EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &g_r2d.paced, .value = R2D_PACER_ENDED);
    cli_check(EMBED_CALL(r2d_chrome_begun, R2dCfg, .r2d = &g_r2d) &&
                  EMBED_CALL(r2d_chrome_sized, R2dCfg, .r2d = &g_r2d, .width = 1440u, .height = 920u, .scale = 100),
              "the chrome of r2d takes its size");
    game_opened("room/nest.game");
    EMBED_CALL(window_work.init, WorkCfg, .work = &g_r2d.work);
    EMBED_CALL(window_work.open, WorkCfg, .work = &g_r2d.work, .table = &r2d_gameview_table, .frame = &g_r2d.frame);
    kept_checked();
    row_checked();
    rest_checked();
    scene_checked();
    EMBED_CALL(r2d_chrome_ended, R2dCfg, .r2d = &g_r2d);
    EMBED_CALL(r2d_game_editor.closed, R2dGameEditorCfg, .key = s_check.key);
    return cli_on_check();
}
