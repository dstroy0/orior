// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_test.c: the chrome of r2d (ui/r2d/r2d.c) on a skeleton of a tree of its own. The script gui_test.sh
// compiles the sources of r2d with this check, without main.c, and the check holds the state that main.c defines. No
// system window opens, and the check calls the chrome of r2d as the events of its window call it.
//
// The chrome begins with one view and no tools in the bar, and the strip holds the seven tools of r2d. The bar, the
// strip and the status bar stay on the window while the pointer is in the view. The sides and the corners are borders,
// and the middle is the client.
//
// Each control is its own hit. A press on Close holds Close, and a release off it lets the press go. A rest on a
// control shows its name over it, and a rest on the eye shows the name of the program. Each tool of the strip sets the
// mode, the view at the foot or the play, and the strip lights the tools of that state. Preview and Preferences each
// open and close their window, and the strip lights the tool of each open window.
//
// Play, Pause and Step stand at the middle of the toolbar. Pause holds the animation, and Step moves it by one frame.
//
// The menu bar has the titles of the Unity editor. A press on a title opens its menu, a press on a row runs its
// command, and a press off the menus closes them. In animate mode the status bar shows the animation and its frame at
// its right
#include "../../../../../includes/program/machine/reach.h"
#include "../../../../../includes/window/bar_mark.h"
#include "../../../../../includes/window/claim.h"
#include "../../../../../includes/window/controls.h"
#include "../../../../../includes/window/faces.h"
#include "../../../../../includes/window/pages.h"
#include "../../../../../ui/gui/src/thread.h"
#include "../../../../../ui/r2d/console.h"
#include "../../../../../ui/r2d/game/game_editor.h"
#include "../../../../../ui/r2d/r2d.c"
#include "../../../../../ui/r2d/r2d_icons.h"
#include "../../../../../ui/r2d/skeleton/skeleton_editor_keys.h"
#include "../../../../../ui/r2d/view/gameview_play.h"
#include "../cli/cli_check.h"
#include "../gui/test_clock.h"

// the size of the client of the check, and its middle
#define R2D_TEST_WIDTH 1440u
#define R2D_TEST_HEIGHT 920u
#define R2D_TEST_MIDDLE_X 720
#define R2D_TEST_MIDDLE_Y 460

// The rows of the status bar that the check keeps. The bar at the scale of 100 is far below them
#define R2D_TEST_STATUS_ROWS 64u

// the right half of the rows of the status bar, as the first of two frames drew them
static Color s_status[R2D_TEST_STATUS_ROWS * R2D_TEST_WIDTH];

static char s_root[PATH_MAX_LEN];

// A square of eight units on a frame of sixteen, with a bone of four units from its middle. The animation turn turns
// the bone a half turn in a second, at two frames a second
static const char s_square[] = "skeleton dot\n"
                               "x -8\n"
                               "y -8\n"
                               "size 16 16\n"
                               "fps 2\n"
                               "bone root length 4\n"
                               "slot root.body attachment square\n"
                               "skin default\n"
                               "attachment root.body.square region\n"
                               "rect -4 -4 8 8 color ff0000ff\n"
                               "end\n"
                               "end\n"
                               "animation turn\n"
                               "time 0\n"
                               "root.rotate(deg 0)\n"
                               "time 1\n"
                               "root.rotate(deg 180)\n"
                               "end\n";

// R2d says a text only where a command or a file refuses. No case of the check refuses, and thus a text is a failure
void r2d_said(const R2dCfg *args)
{
    cli_check(0, args->text);
}

// 1 while a case of the check refuses
static int s_refuses;

// A refusal is a failure where no case of the check refuses. The answer is 1, as main.c gives it
int r2d_refused(const R2dCfg *args)
{
    if (s_refuses == 0)
    {
        cli_check(0, args->text);
    }
    return 1;
}

// the clock moved on by `ms`, and the chrome ticked at that time
static void r2d_waited(R2d *r2d, unsigned long long ms)
{
    test_clock_set(test_clock_given() + ms);
    EMBED_CALL(r2d_chrome_ticked, R2dCfg, .r2d = r2d);
}

// The pointer moved to x, y and kept there for a rest. Then the part that the rest brings slides out, and the part
// that goes slides away first
static void r2d_rested(R2d *r2d, int x, int y)
{
    EMBED_CALL(r2d_chrome_moved, R2dCfg, .r2d = r2d, .input = MOVED_INPUT(x, y));
    r2d_waited(r2d, AUTOHIDE_HIDE_DELAY_MS + 1ULL);
    r2d_waited(r2d, AUTOHIDE_ANIMATION_MS + 1ULL);
    r2d_waited(r2d, AUTOHIDE_ANIMATION_MS + 1ULL);
}

// the middle of the rectangle `rect`
static Input r2d_middle(Rect rect)
{
    return (Input){.type = INPUT_DOWN, .x = rect.x + (rect.width / 2), .y = rect.y + (rect.height / 2)};
}

// what the place x, y is on the window, as the system asks r2d
static unsigned int r2d_hit_at(R2d *r2d, int x, int y)
{
    return s_r2d_events.hit(&(EachInputCfg){.context = r2d, .input = MOVED_INPUT(x, y)});
}

// The editor shown on the view and stepped, as each frame of r2d does. Then what the editor shows read into the state,
// as r2d reads it before it draws
static void r2d_viewed(R2d *r2d)
{
    EMBED_CALL(r2d_skeleton_editor.shown, R2dSkeletonEditorCfg, .key = r2d->view_key, .root = EMBED_NULL,
               .path = r2d->path);
    (void)EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = r2d->view_key,
                     .now_ms = clock_milliseconds());
    EMBED_CALL(r2d_skeleton_editor.view, R2dSkeletonEditorCfg, .key = EMBED_NULL, .shown_out = &r2d->shown);
}

// the base and the chrome's parts drawn, as r2d draws a frame
static void r2d_drawn_here(R2d *r2d)
{
    r2d_viewed(r2d);
    EMBED_CALL(r2d_chrome_ground, R2dCfg, .r2d = r2d);
    EMBED_CALL(r2d_chrome_parts, R2dCfg, .r2d = r2d);
}

// the tool `at` of the strip pressed and let go at its middle, with the pointer on it first
static int r2d_tool_pressed(R2d *r2d, unsigned int at)
{
    const Rect button = EMBED_CALL(window_side_menu.button, SideMenuCfg, .side_menu_read = &r2d->chrome.side_menu,
                                   .at = at, .frame = &r2d->frame);
    const Input press = r2d_middle(button);
    EMBED_CALL(r2d_chrome_moved, R2dCfg, .r2d = r2d, .input = MOVED_INPUT(press.x, press.y));
    const int taken = EMBED_CALL(r2d_chrome_pressed, R2dCfg, .r2d = r2d, .input = &press);
    EMBED_CALL(r2d_chrome_released, R2dCfg, .r2d = r2d, .input = UP_INPUT(press.x, press.y));
    r2d_waited(r2d, 20ULL);
    r2d_viewed(r2d);
    return taken;
}

// The right half of each row of the status bar kept, or compared with what the check kept. 1 where each row is the same
static int r2d_status_same(const R2d *r2d, int keep)
{
    const Rect status = r2d->frame.status;
    const Raster *const raster = r2d->raster;
    const unsigned int half = (unsigned int)status.width / 2u;
    int same = 1;
    for (unsigned int row = 0u; (row < (unsigned int)status.height) && (row < R2D_TEST_STATUS_ROWS); row += 1u)
    {
        const Color *const from =
            &raster->pixels[(((unsigned int)status.y + row) * raster->width) + (unsigned int)status.x + half];
        Color *const kept = &s_status[row * R2D_TEST_WIDTH];
        if (keep)
        {
            memor.cpy(&(MemoriaCfg){.dst = kept, .src = from, .bytes = half * EMBED_SIZEOF(Color)});
        }
        else
        {
            same = same &&
                   (memor.cmp(&(MemoriaCfg){.src = kept, .other = from, .bytes = half * EMBED_SIZEOF(Color)}) == 0);
        }
    }
    return same;
}

// the file of the skeleton written into the tree, its view opened, and the editor opened on the view
static int r2d_skeleton_opened(R2d *r2d)
{
    cli_check_folder("r2d_tree", s_root);
    char skel[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "skel", .joined = skel);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = skel);
    memor.cpy(&(MemoriaCfg){.dst = r2d->root, .src = s_root, .bytes = EMBED_SIZEOF(s_root)});
    r2d->relative = "skel/dot.skeleton";
    r2d->title = "dot.skeleton";
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = r2d->root, .relative = r2d->relative, .joined = r2d->path);
    cli_check(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = r2d->path,
                         .bytes = s_square, .size = EMBED_SIZEOF(s_square) - 1u),
              "the skeleton is written");
    char why_text[ERR_MSG_MAX_LEN];
    VerbaLinea why = mmgr_line_over(why_text, EMBED_SIZEOF(why_text));
    r2d->viewed = EMBED_CALL(r2d_text.opened, R2dTextCfg, .root = r2d->root, .path = r2d->relative,
                             .key_out = r2d->view_key, .err_msg = &why);
    if (!r2d->viewed || !EMBED_CALL(r2d_skeleton_editor.opened, R2dSkeletonEditorCfg, .key = r2d->view_key))
    {
        cli_check(0, "the view of the skeleton opens in the skeleton editor");
        return 0;
    }
    EMBED_CALL(r2d_sheets.baked, CliServersSheetsCfg, .root = r2d->root, .path = r2d->path, .text = s_square,
               .size = EMBED_SIZEOF(s_square) - 1u, .run = 1ULL);
    return 1;
}

// the hits of the edges, the middle, and each control while the controls show
static void r2d_hits_checked(R2d *r2d)
{
    cli_check(r2d_hit_at(r2d, 0, R2D_TEST_MIDDLE_Y) == HIT_LEFT, "the left side is a border");
    cli_check(r2d_hit_at(r2d, (int)R2D_TEST_WIDTH - 1, (int)R2D_TEST_HEIGHT - 1) == HIT_BOTTOM_RIGHT,
              "the bottom right corner is a border");
    cli_check(r2d_hit_at(r2d, R2D_TEST_MIDDLE_X, 0) == HIT_TOP, "the top side is a border");
    cli_check(r2d_hit_at(r2d, R2D_TEST_MIDDLE_X, R2D_TEST_MIDDLE_Y) == HIT_CLIENT, "the middle is the client");
    r2d_rested(r2d, (int)R2D_TEST_WIDTH - 10, 8);
    static const unsigned int s_hits[WINDOW_CONTROLS] = {HIT_MINIMIZE, HIT_MAXIMIZE, HIT_CLOSE};
    for (unsigned int which = 0u; which < WINDOW_CONTROLS; which += 1u)
    {
        const Rect control = EMBED_CALL(window_controls.rect, ControlsCfg, .frame = &r2d->frame, .which = which);
        const Input middle = r2d_middle(control);
        cli_check((control.width > 0) && (control.x >= 0) && ((control.x + control.width) <= (int)R2D_TEST_WIDTH) &&
                      (control.y >= 0) && (control.y < (int)(R2D_TEST_HEIGHT / 4u)),
                  "each control stands in the top right of the window");
        cli_check(r2d_hit_at(r2d, middle.x, middle.y) == s_hits[which], "each control is its own hit");
    }
    const Input close =
        r2d_middle(EMBED_CALL(window_controls.rect, ControlsCfg, .frame = &r2d->frame, .which = CONTROL_CLOSE));
    cli_check(EMBED_CALL(r2d_chrome_pressed, R2dCfg, .r2d = r2d, .input = &close) && (r2d->chrome.pressed == HIT_CLOSE),
              "a press on Close is the chrome's, and holds Close");
    EMBED_CALL(r2d_chrome_released, R2dCfg, .r2d = r2d, .input = UP_INPUT(R2D_TEST_MIDDLE_X, R2D_TEST_MIDDLE_Y));
    cli_check(r2d->chrome.pressed == HIT_CLIENT, "a release off Close lets the press go");
    r2d_rested(r2d, R2D_TEST_MIDDLE_X, R2D_TEST_MIDDLE_Y);
}

// 1 where the pointer of r2d is on the window in `shape` at x, y, after a move there
static int r2d_pointer_at(R2d *r2d, int x, int y, unsigned int shape)
{
    (void)EMBED_CALL(r2d_chrome_pointed, R2dCfg, .r2d = r2d, .input = MOVED_INPUT(x, y));
    return r2d->pointer.shown && (r2d->pointer.shape == shape) && (r2d->pointer.x == x) && (r2d->pointer.y == y);
}

// The pointer that r2d draws, as the pointer of tab is. It is the arrow over the view, and the arrow both ways on a
// side. It is the hand on a control and on a tool of the strip. It goes off the window as the pointer leaves
static void r2d_pointer_checked(R2d *r2d)
{
    cli_check(r2d_pointer_at(r2d, R2D_TEST_MIDDLE_X, R2D_TEST_MIDDLE_Y, POINTER_ARROW),
              "over the view the pointer is the arrow");
    cli_check(r2d_pointer_at(r2d, 0, R2D_TEST_MIDDLE_Y, POINTER_RESIZE_EW),
              "on the left side the pointer is the arrow both ways");
    cli_check(r2d_pointer_at(r2d, R2D_TEST_MIDDLE_X, 0, POINTER_RESIZE_NS),
              "on the top side the pointer is the arrow up and down");
    r2d_rested(r2d, (int)R2D_TEST_WIDTH - 10, 8);
    const Input close =
        r2d_middle(EMBED_CALL(window_controls.rect, ControlsCfg, .frame = &r2d->frame, .which = CONTROL_CLOSE));
    cli_check(r2d_pointer_at(r2d, close.x, close.y, POINTER_HAND), "on Close the pointer is the hand");
    r2d_rested(r2d, 10, R2D_TEST_MIDDLE_Y);
    const Rect tool = EMBED_CALL(window_side_menu.button, SideMenuCfg, .side_menu_read = &r2d->chrome.side_menu,
                                 .at = R2D_TOOL_PLAY, .frame = &r2d->frame);
    const Input play = r2d_middle(tool);
    cli_check((tool.width > 0) && r2d_pointer_at(r2d, play.x, play.y, POINTER_HAND),
              "on a tool of the strip the pointer is the hand");
    (void)EMBED_CALL(r2d_chrome_pointed, R2dCfg, .r2d = r2d, .input = EMBED_NULL);
    cli_check(!r2d->pointer.shown, "the pointer goes off the window as it leaves");
    r2d_rested(r2d, R2D_TEST_MIDDLE_X, R2D_TEST_MIDDLE_Y);
}

// 1 where the tip shows the label `label` over the rectangle `anchor`, after a rest on that rectangle
static int r2d_tip_shows(R2d *r2d, const char *label, Rect anchor)
{
    const Tip *const tip = EMBED_CALL(window_tip_read.state, TipCfg);
    const Input middle = r2d_middle(anchor);
    EMBED_CALL(r2d_chrome_moved, R2dCfg, .r2d = r2d, .input = MOVED_INPUT(middle.x, middle.y));
    r2d_waited(r2d, TIP_REST_MS + 1ULL);
    return tip->displayed && (tip->label != EMBED_NULL) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = tip->label, .other = label, .cap = LABEL_MAX_LEN) &&
           (tip->anchor.x == anchor.x) && (tip->anchor.y == anchor.y) && (tip->anchor.width == anchor.width) &&
           (tip->anchor.height == anchor.height);
}

// The tips of the controls and of the eye. Each control shows its name over it, as the controls of tab do. The eye in
// the bar shows the name of the program over it, as the eye of tab does
static void r2d_tips_checked(R2d *r2d)
{
    const Tip *const tip = EMBED_CALL(window_tip_read.state, TipCfg);
    static const char *const s_labels[WINDOW_CONTROLS] = {"window.minimize", "window.maximize", "window.close"};
    r2d_rested(r2d, (int)R2D_TEST_WIDTH - 10, 8);
    for (unsigned int which = 0u; which < WINDOW_CONTROLS; which += 1u)
    {
        const Rect control = EMBED_CALL(window_controls.rect, ControlsCfg, .frame = &r2d->frame, .which = which);
        cli_check(r2d_tip_shows(r2d, command_line_message(s_labels[which]), control),
                  "a rest on a control shows its name over it");
    }
    r2d_rested(r2d, R2D_TEST_MIDDLE_X, 8);
    const Rect eye = EMBED_CALL(window_bar_mark.rect, BarMarkCfg, .frame = &r2d->frame);
    cli_check(r2d_tip_shows(r2d, "orior", eye), "a rest on the eye shows the name of the program over it");
    r2d_rested(r2d, R2D_TEST_MIDDLE_X, R2D_TEST_MIDDLE_Y);
    cli_check(!tip->displayed, "off the bar, the tip goes");
}

// The last row of the Console shows in the status bar, where the pointer is a hand. A press on it shows the Console at
// the foot. With no row, no place of the bar is a hand
static void r2d_console_checked(R2d *r2d)
{
    static const char s_row[] = "room/bad.game:3: a check row";
    const Rect bar = r2d->frame.status;
    const int y = bar.y + (bar.height / 2);
    int found[2] = {0, 0};
    for (unsigned int filled = 0u; filled < 2u; filled += 1u)
    {
        EMBED_CALL(r2d_console.cleared, R2dConsoleCfg, .at = 0u);
        EMBED_CALL(r2d_console.put, R2dConsoleCfg, .text = s_row,
                   .length = (filled != 0u) ? EMBED_SIZEOF(s_row) - 1u : 0u);
        r2d_drawn_here(r2d);
        for (int x = bar.x; (x < bar.x + bar.width) && (found[filled] == 0); x += 8)
        {
            (void)EMBED_CALL(r2d_chrome_pointed, R2dCfg, .r2d = r2d, .input = MOVED_INPUT(x, y));
            found[filled] = (r2d->pointer.shape == POINTER_HAND) ? x : 0;
        }
    }
    cli_check((found[0] == 0) && (found[1] != 0), "the last row of the Console shows in the status bar");
    EMBED_CALL(r2d_view_panels.footed, R2dViewPanelsCfg, .at = R2D_FOOT_ANIMATION);
    const Input press = {.type = INPUT_DOWN, .x = found[1], .y = y};
    const int taken = EMBED_CALL(r2d_chrome_pressed, R2dCfg, .r2d = r2d, .input = &press);
    EMBED_CALL(r2d_chrome_released, R2dCfg, .r2d = r2d, .input = UP_INPUT(press.x, press.y));
    const WorkCfg work = {.frame = &r2d->frame, .rect = r2d->frame.editor};
    R2dViewPanels laid;
    EMBED_CALL(r2d_view_panels.laid, R2dViewPanelsCfg, .work = &work, .laid_out = &laid,
               .shows = R2D_SKELETONVIEW_PANELS(R2D_SKELETON_EDITOR_ANIMATE));
    cli_check(taken && (laid.foot_on == R2D_FOOT_CONSOLE), "a press on the row shows the Console at the foot");
    EMBED_CALL(r2d_view_panels.footed, R2dViewPanelsCfg, .at = R2D_FOOT_ANIMATION);
    EMBED_CALL(r2d_console.cleared, R2dConsoleCfg, .at = 0u);
}

// About puts its row into the Console and shows it. Keyboard Shortcuts opens Preferences at its shortcuts, and a second
// one keeps Preferences open. Each command of the Help menu has its name in the menus
static void r2d_help_checked(R2d *r2d)
{
    static const char *const s_names[] = {"r2d-keys", "report-issue", "show-release-notes", "about"};
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_names) / EMBED_SIZEOF(s_names[0])); at += 1u)
    {
        cli_check(EMBED_CALL(r2d_command_named, R2dReadCfg, .text = s_names[at]), s_names[at]);
    }
    EMBED_CALL(r2d_console.cleared, R2dConsoleCfg, .at = 0u);
    const R2dConsoleRow *row = EMBED_NULL;
    const int shown = EMBED_CALL(r2d_command_run, R2dCfg, .r2d = r2d, .text = "about");
    cli_check((shown == 1) && EMBED_CALL(r2d_console.row, R2dConsoleCfg, .at = 0u, .row_out = &row) &&
                  (row->type == R2D_CONSOLE_LOG) &&
                  cellul.eq(&(CatenaFinitaCfg){.src = row->text, .other = "r2d " VERSION, .cap = R2D_CONSOLE_BYTES}),
              "About puts the version of r2d into the Console");
    const WindowPreferences *const preferences = &r2d->preferences_view.preferences;
    const int first = EMBED_CALL(r2d_command_run, R2dCfg, .r2d = r2d, .text = "r2d-keys");
    cli_check((first == 1) && preferences->displayed && (preferences->section == WINDOW_PREFERENCES_SHORTCUTS),
              "Keyboard Shortcuts opens Preferences at its shortcuts");
    const int second = EMBED_CALL(r2d_command_run, R2dCfg, .r2d = r2d, .text = "r2d-keys");
    cli_check((second == 1) && preferences->displayed, "a second Keyboard Shortcuts keeps Preferences open");
    r2d_preferences_toggled(&(R2dCfg){.r2d = r2d});
    EMBED_CALL(r2d_view_panels.footed, R2dViewPanelsCfg, .at = R2D_FOOT_ANIMATION);
    EMBED_CALL(r2d_console.cleared, R2dConsoleCfg, .at = 0u);
}

// A file for tab goes to the other windows of the tree alone. The window of this process has a door here that nobody
// answers. A request that tries a door with no answer takes its file away, and thus the file of this process stays
static void r2d_tab_checked(R2d *r2d)
{
    char reason[ERR_MSG_MAX_LEN];
    char home[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    VerbaLinea why = mmgr_line_over(reason, EMBED_SIZEOF(reason));
    const int stored = EMBED_CALL(machine_reach.store, ReachCfg, .root = r2d->root, .address = "none", .key = "none",
                                  .err_msg = &why) &&
                       EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = home);
    s_refuses = 1;
    const int opened = EMBED_CALL(r2d_file_opened, R2dCfg, .r2d = r2d, .text = "notes.txt");
    s_refuses = 0;
    VerbaLinea file = mmgr_line_over(path, EMBED_SIZEOF(path));
    mmgr_line_put(&file, home);
    mmgr_line_put(&file, "/windows/");
    mmgr_line_decimal(&file, process_own(), 1u);
    mmgr_line_put(&file, ".window");
    (void)mmgr_line_finish(&file);
    cli_check(stored && !opened && EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path),
              "a file for tab with no tab open is a refusal, and r2d does not ask its own door");
    reach_forget();
}

// The path of the program tab beside this check into `path`, sized for PATH_MAX_LEN, and `end` after it
static void r2d_tab_path(char *path, const char *end)
{
    (void)EMBED_CALL(path_capacity_internal.program_own, PathCapacityCtx, .path_out = path,
                     .capacity_bytes = PATH_MAX_LEN);
    VerbaLinea line = mmgr_line_over(path, PATH_MAX_LEN);
    line.at = EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = path,
                         .at = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = PATH_MAX_LEN}), .set = "/\\");
    mmgr_line_put(&line, "tab");
    mmgr_line_put(&line, system_facts()->program_end);
    mmgr_line_put(&line, end);
    (void)mmgr_line_finish(&line);
}

// This program under the name tab writes the words of its start into a file beside it, each with a line end. The file
// takes its last name after the last byte is in it. 1 where the program has that name, else 0
static int r2d_tab_ran(void)
{
    char own[PATH_MAX_LEN] = {'\0'};
    char path[PATH_MAX_LEN];
    char part[PATH_MAX_LEN];
    char text[PATH_MAX_LEN];
    const char *words[8u];
    (void)EMBED_CALL(path_capacity_internal.program_own, PathCapacityCtx, .path_out = own,
                     .capacity_bytes = EMBED_SIZEOF(own));
    r2d_tab_path(path, "");
    if (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = own, .other = path, .cap = PATH_MAX_LEN))
    {
        return 0;
    }
    const unsigned int count = EMBED_CALL(capacity_count_internal.arguments, CapacityCountCtx, .count_i32 = 0,
                                          .supplied = EMBED_NULL, .words_read = words, .capacity_u32 = 8u);
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_put(&line, words[at]);
        mmgr_line_ch(&line, '\n');
    }
    r2d_tab_path(path, ".words");
    r2d_tab_path(part, ".part");
    (void)platform_file_written(part, text, line.at);
    (void)EMBED_CALL(query_from_internal.file_rename, QueryFromCtx, .from = part, .to = path);
    return 1;
}

// The words that the program tab started with into `text`, sized for PATH_MAX_LEN. The call waits for them, 20 seconds
// at most, and `text` is empty where none came
static void r2d_tab_words(char *text)
{
    char path[PATH_MAX_LEN];
    unsigned long long got = 0ULL;
    r2d_tab_path(path, ".words");
    for (unsigned int turn = 0u;
         (turn < 1000u) && !EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path);
         turn += 1u)
    {
        platform_paused(20u);
    }
    text[platform_file_read(path, text, PATH_MAX_LEN - 1u, &got) ? got : 0ULL] = '\0';
    (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = path);
}

// With no window of tab open on the tree, a file starts the program tab beside r2d with the command of its File menu.
// A copy of this check stands there for tab
static void r2d_tab_start_checked(R2d *r2d)
{
    char own[PATH_MAX_LEN] = {'\0'};
    char path[PATH_MAX_LEN];
    char words[PATH_MAX_LEN];
    (void)EMBED_CALL(path_capacity_internal.program_own, PathCapacityCtx, .path_out = own,
                     .capacity_bytes = EMBED_SIZEOF(own));
    r2d_tab_path(path, ".words");
    (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = path);
    r2d_tab_path(path, "");
    cli_check(EMBED_CALL(query_from_internal.file_copy, QueryFromCtx, .from = own, .to = path),
              "a copy of the check stands for the program tab");
    const int opened = EMBED_CALL(r2d_file_opened, R2dCfg, .r2d = r2d, .text = "notes.txt");
    r2d_tab_words(words);
    cli_check(opened && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words, .other = "file\nopen-file\nnotes.txt\n",
                                   .cap = PATH_MAX_LEN),
              "a file for tab with no tab open starts tab, which opens the file");
    const int mounted = EMBED_CALL(r2d_mount_opened, R2dCfg, .r2d = r2d, .text = "C:/out/notes.md");
    r2d_tab_words(words);
    cli_check(mounted && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words,
                                    .other = "file\nadd-file\nC:/out/notes.md\n", .cap = PATH_MAX_LEN),
              "a file outside the tree with no tab open starts tab, which adds the file");
    // the copy ends soon after it wrote its words, and a program that runs keeps its file
    for (unsigned int turn = 0u;
         (turn < 1000u) && !EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = path);
         turn += 1u)
    {
        platform_paused(20u);
    }
}

// the strip brought at the left edge, and each of its tools pressed
static void r2d_strip_checked(R2d *r2d)
{
    r2d_rested(r2d, 10, R2D_TEST_MIDDLE_Y);
    const Rect strip = r2d->frame.side_menu;
    cli_check((strip.width > 0) && (strip.x >= 0) && ((strip.x + strip.width) < (int)(R2D_TEST_WIDTH / 4u)),
              "the strip stands at the left of the window");
    cli_check(r2d_tool_pressed(r2d, R2D_TOOL_ANIMATE) && (r2d->shown.mode == R2D_SKELETON_EDITOR_ANIMATE),
              "Animate puts the editor in animate mode");
    cli_check(r2d_tool_pressed(r2d, R2D_TOOL_GRAPH) && (r2d->shown.tab == R2D_SKELETON_EDITOR_GRAPH),
              "Graph puts the Graph at the foot");
    r2d_drawn_here(r2d);
    cli_check((r2d->chrome.side_menu.panes->displayed == (int)R2D_TOOL_ANIMATE) &&
                  (r2d->chrome.side_menu.panes->foot == (int)R2D_TOOL_GRAPH),
              "the strip lights the tool of the mode and the tool of the view at the foot");
    cli_check(r2d_tool_pressed(r2d, R2D_TOOL_DOPESHEET) && (r2d->shown.tab == R2D_SKELETON_EDITOR_DOPESHEET),
              "Dopesheet puts the Dopesheet at the foot");
    cli_check(r2d_tool_pressed(r2d, R2D_TOOL_PLAY) && (r2d->shown.playing != 0), "Play plays the animation");
    r2d_drawn_here(r2d);
    cli_check(r2d->chrome.side_menu.panes->right == (int)R2D_TOOL_PLAY,
              "the strip lights Play while the animation plays");
    cli_check(r2d_tool_pressed(r2d, R2D_TOOL_PLAY) && (r2d->shown.playing == 0), "Play again stops the play");
    cli_check(r2d_tool_pressed(r2d, R2D_TOOL_SETUP) && (r2d->shown.mode == R2D_SKELETON_EDITOR_SETUP),
              "Setup puts the editor in setup mode");
    r2d_drawn_here(r2d);
    cli_check((r2d->chrome.side_menu.panes->displayed == (int)R2D_TOOL_SETUP) &&
                  (r2d->chrome.side_menu.panes->foot == SIDE_MENU_NONE),
              "in setup mode the strip lights Setup and no view at the foot");
    const unsigned int preview = 1u << R2D_TOOL_PREVIEW;
    const unsigned int preferences = 1u << R2D_TOOL_PREFERENCES;
    cli_check(r2d_tool_pressed(r2d, R2D_TOOL_PREVIEW) && (r2d->shown.panes.pane[R2D_SKELETON_PANE_PREVIEW].open != 0),
              "Preview opens the Preview");
    r2d_drawn_here(r2d);
    cli_check(r2d->chrome.side_menu.window_lit == preview, "the strip lights Preview while the Preview is open");
    cli_check(r2d_tool_pressed(r2d, R2D_TOOL_PREFERENCES) && r2d->preferences_view.preferences.displayed,
              "Preferences opens the Preferences");
    r2d_drawn_here(r2d);
    cli_check(r2d->chrome.side_menu.window_lit == (preview | preferences),
              "the strip lights Preview and Preferences while both are open");
    cli_check(r2d_tool_pressed(r2d, R2D_TOOL_PREVIEW) && (r2d->shown.panes.pane[R2D_SKELETON_PANE_PREVIEW].open == 0),
              "Preview again closes the Preview");
    cli_check(r2d_tool_pressed(r2d, R2D_TOOL_PREFERENCES) && !r2d->preferences_view.preferences.displayed,
              "Preferences again closes the Preferences");
    r2d_drawn_here(r2d);
    cli_check(r2d->chrome.side_menu.window_lit == 0u, "the strip lights no window where none is open");
}

// the status bar brought at the foot, with its text in setup mode and in animate mode
static void r2d_status_checked(R2d *r2d)
{
    r2d_rested(r2d, R2D_TEST_MIDDLE_X, (int)R2D_TEST_HEIGHT - 12);
    const Rect status = r2d->frame.status;
    cli_check((status.height > 0) && (status.height <= (int)R2D_TEST_STATUS_ROWS) &&
                  (status.y > (int)(R2D_TEST_HEIGHT / 2u)) && ((status.y + status.height) <= (int)R2D_TEST_HEIGHT),
              "the status bar stands at the foot of the window");
    r2d_drawn_here(r2d);
    (void)r2d_status_same(r2d, 1);
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_ANIMATE);
    r2d_drawn_here(r2d);
    cli_check((r2d->shown.span != EMBED_NULL) && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = r2d->shown.span->name,
                                                            .other = "turn", .cap = REDDO2D_CHAIN_BYTES),
              "animate mode shows the animation turn");
    cli_check(!r2d_status_same(r2d, 0),
              "animate mode writes the animation and its frame at the right of the status bar");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    r2d_drawn_here(r2d);
    cli_check(r2d_status_same(r2d, 0), "setup mode leaves the right of the status bar as it was");
    r2d_rested(r2d, R2D_TEST_MIDDLE_X, R2D_TEST_MIDDLE_Y);
}

// 1 where `text` and `other` are the same text of a menu
static int r2d_words_same(const char *text, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .other = other, .cap = LABEL_MAX_LEN);
}

// the title of the bar whose text is `text` pressed at its middle: 1 where the menus took the press
static int r2d_title_pressed(R2d *r2d, const char *text)
{
    for (unsigned int at = 0u; at < r2d->menubar.titles; at += 1u)
    {
        if (r2d_words_same(
                menu_title_text(&(MenusCfg){.menu = menu_title_menu(&(MenusCfg){.at = r2d->menubar.title[at].menu})}),
                text))
        {
            const Input press = r2d_middle(r2d->menubar.title[at].rect);
            return EMBED_CALL(r2d_menus_pressed, R2dCfg, .r2d = r2d, .input = &press);
        }
    }
    return 0;
}

// The place of the row of the open menu whose command is `command` into `place`, found down the menu a pixel at a time.
// 1, or 0 where the menu has no such row
static int r2d_row_found(const R2d *r2d, const char *command, Input *place)
{
    const Rect menu = r2d->menubar.menu_rect[0];
    for (int y = menu.y; y < (menu.y + menu.height); y += 1)
    {
        unsigned int level = 0u;
        unsigned int index = 0u;
        CommandLineItem item;
        *place = (Input){.type = INPUT_DOWN, .x = menu.x + (menu.width / 2), .y = y};
        if ((EMBED_CALL(window_menubar_x.hit, WindowMenubarXCfg, .menubar_read = &r2d->menubar,
                        .scale = r2d->frame.scale, .x = place->x, .y = y, .level = &level,
                        .index = &index) == WINDOW_HIT_MENU_ROW) &&
            menus_row(&(MenusCfg){.level = level, .at = index, .item = &item}) && r2d_words_same(item.command, command))
        {
            return 1;
        }
    }
    return 0;
}

// The menus of the bar. Each title is the client's, and not the caption's. The press of a title opens its menu over the
// view, and the press of a row runs its command and closes the menu. A row of the other kind of file does nothing
// the count of the rows of the recent projects, with the last one into `item`
static unsigned int r2d_recent_rows(unsigned int at, CommandLineItem *item)
{
    menus_own_begin();
    r2d_recent_filled("recent-projects");
    (void)menus_own_read(&(MenusCfg){.at = at, .item = item});
    return menus_own_count();
}

// The recent projects: the newest is first, a project comes one time, and one that is not there has no row
static void r2d_recent_checked(const R2d *r2d)
{
    CommandLineItem item;
    char other[PATH_MAX_LEN];
    char full[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = r2d->root, .relative = "skel/second.skeleton",
               .joined = other);
    cli_check(platform_file_written(other, s_square, EMBED_SIZEOF(s_square) - 1u) &&
                  EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx, .path = other, .full = full,
                             .capacity = EMBED_SIZEOF(full)),
              "a second project is there");
    r2d_recent_put(r2d->path);
    r2d_recent_put(other);
    r2d_recent_put(r2d->path);
    r2d_recent_put(other);
    cli_check(
        (r2d_recent_rows(0u, &item) == 2u) &&
            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = item.args, .other = full, .cap = PATH_MAX_LEN) &&
            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = item.command, .other = "open-project", .cap = LABEL_MAX_LEN),
        "the last project that opened is first, and each project has one row");
    cli_check(platform_file_removed(other) && (r2d_recent_rows(0u, &item) == 1u),
              "a project that is not there has no row");
    menus_own_begin();
    r2d_recent_filled("others");
    cli_check(menus_own_count() == 0u, "r2d fills no other list");
}

static void r2d_menus_checked(R2d *r2d)
{
    unsigned int menu = 0u;
    cli_check(command_line_menu_by_name(&(CommandsWordCfg){.word_text = "r2d", .menu_pointer = &menu}),
              "the menu r2d takes each command of the command line, and the bar does not show it");
    static const char *const s_titles[] = {"File", "Edit", "Assets", "GameObject", "Component", "Window", "Help"};
    const unsigned int count = (unsigned int)(EMBED_SIZEOF(s_titles) / EMBED_SIZEOF(s_titles[0]));
    int named = (menu_titles() == count) && (r2d->menubar.titles == count);
    for (unsigned int at = 0u; named && (at < count); at += 1u)
    {
        const Input middle = r2d_middle(r2d->menubar.title[at].rect);
        named = r2d_words_same(menu_title_text(&(MenusCfg){.menu = menu_title_menu(&(MenusCfg){.at = at})}),
                               s_titles[at]) &&
                (r2d_hit_at(r2d, middle.x, middle.y) == HIT_CLIENT);
    }
    cli_check(named, "the bar shows the titles of the Unity editor, and each title is the client's");
    Input row;
    cli_check(r2d_title_pressed(r2d, "Window") && (menus_levels() == 1u) && r2d_row_found(r2d, "r2d-graph", &row) &&
                  (r2d_hit_at(r2d, row.x, row.y) == HIT_CLIENT),
              "a press on Window opens its menu, and the menu has Graph");
    r2d_drawn_here(r2d);
    cli_check(EMBED_CALL(r2d_menus_pressed, R2dCfg, .r2d = r2d, .input = &row) && (menus_levels() == 0u),
              "a press on Graph closes the menu");
    r2d_viewed(r2d);
    cli_check((r2d->shown.mode == R2D_SKELETON_EDITOR_ANIMATE) && (r2d->shown.tab == R2D_SKELETON_EDITOR_GRAPH),
              "Graph of the menu puts the Graph at the foot");
    cli_check(r2d_title_pressed(r2d, "Window") && r2d_row_found(r2d, "r2d-profiler", &row) &&
                  EMBED_CALL(r2d_menus_pressed, R2dCfg, .r2d = r2d, .input = &row) && (menus_levels() == 1u),
              "for a skeleton, the row of the 2D Profiler cannot be chosen");
    cli_check(EMBED_CALL(r2d_game_selection.barred, R2dGameEditorCfg, .name = "create-empty") &&
                  (EMBED_CALL(r2d_command_run, R2dCfg, .r2d = r2d, .text = "create-empty") == 0),
              "for a skeleton, Create Empty has no use");
    const Input off = {.type = INPUT_DOWN, .x = R2D_TEST_MIDDLE_X, .y = R2D_TEST_MIDDLE_Y};
    (void)EMBED_CALL(r2d_menus_pressed, R2dCfg, .r2d = r2d, .input = &off);
    cli_check(menus_levels() == 0u, "a press off the menus closes them");
    cli_check(EMBED_CALL(r2d_menus_keyed, R2dCfg, .r2d = r2d, .text = "Alt+e") && (menus_levels() == 1u) &&
                  r2d_row_found(r2d, "undo", &row),
              "Alt with the first letter of Edit opens Edit");
    cli_check(EMBED_CALL(r2d_menus_keyed, R2dCfg, .r2d = r2d, .text = "Escape") && (menus_levels() == 0u),
              "Escape closes the menu");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    r2d_viewed(r2d);
}

// The place of the button of the toolbar whose command is `command` into `place`, found along the row a pixel at a
// time. 1, or 0 where the toolbar has no such button
static int r2d_button_found(R2d *r2d, const char *command, Input *place)
{
    const Rect row = r2d->frame.tool_row;
    for (int x = row.x; x < (row.x + row.width); x += 1)
    {
        Rect button;
        const char *found = "";
        *place = (Input){.type = INPUT_DOWN, .x = x, .y = row.y + (row.height / 2)};
        if ((EMBED_CALL(r2d_toolbar_tip, R2dReadCfg, .r2d = r2d, .input = place, .rects_out = &button,
                        .command_out = &found) != EMBED_NULL) &&
            r2d_words_same(found, command))
        {
            *place = r2d_middle(button);
            return 1;
        }
    }
    return 0;
}

// the button of the toolbar whose command is `command` pressed, and the state of the editor read. 1 where it took it
static int r2d_button_pressed(R2d *r2d, const char *command)
{
    Input place;
    const int taken =
        r2d_button_found(r2d, command, &place) && EMBED_CALL(r2d_chrome_pressed, R2dCfg, .r2d = r2d, .input = &place);
    r2d_drawn_here(r2d);
    return taken;
}

// Play, Pause and Step of the toolbar, for a skeleton of two frames
static void r2d_toolbar_checked(R2d *r2d)
{
    Input play;
    Input pause;
    Input step;
    cli_check(r2d_button_found(r2d, "r2d-play", &play) && r2d_button_found(r2d, "r2d-pause", &pause) &&
                  r2d_button_found(r2d, "r2d-step", &step) && (play.x < pause.x) && (pause.x < step.x) &&
                  (pause.x >= (R2D_TEST_MIDDLE_X - 1)) && (pause.x <= (R2D_TEST_MIDDLE_X + 1)) &&
                  (pause.y > (r2d->frame.top_menu.y + r2d->frame.top_menu.height)) && (pause.y < r2d->frame.editor.y),
              "Play, Pause and Step stand at the middle of the row under the titles");
    cli_check((r2d_hit_at(r2d, play.x, play.y) == HIT_CLIENT) && r2d_pointer_at(r2d, play.x, play.y, POINTER_HAND),
              "a button of the toolbar is the client's, and the pointer on it is the hand");
    cli_check(
        r2d_tip_shows(r2d, command_line_message("menu.edit.r2d-pause"), (Rect){pause.x - 13, pause.y - 13, 26, 26}),
        "a rest on Pause shows its name");
    cli_check(r2d_button_pressed(r2d, "r2d-pause") && r2d_button_pressed(r2d, "r2d-step") &&
                  (r2d->shown.playing == 0) && (r2d->paused_way == 0),
              "with no play, Pause and Step do nothing");
    cli_check(r2d_button_pressed(r2d, "r2d-play") && (r2d->shown.mode == R2D_SKELETON_EDITOR_ANIMATE) &&
                  (r2d->shown.playing == 1),
              "Play plays the animation from the setup mode too");
    cli_check(r2d_button_pressed(r2d, "r2d-pause") && (r2d->shown.playing == 0) && (r2d->paused_way == 1),
              "Pause holds the animation");
    const unsigned int at = r2d->shown.at;
    cli_check(r2d_button_pressed(r2d, "r2d-step") && (r2d->shown.at != at) && (r2d->paused_way == 1),
              "Step moves the animation by one frame, and the pause stays on");
    cli_check(r2d_button_pressed(r2d, "r2d-pause") && (r2d->shown.playing == 1) && (r2d->paused_way == 0),
              "Pause again lets the animation go on");
    cli_check(r2d_button_pressed(r2d, "r2d-play") && (r2d->shown.playing == 0) && (r2d->paused_way == 0),
              "Play again ends the play");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    r2d_drawn_here(r2d);
}

// the row of Preferences whose key is `key`, and the count of the rows where none is
static unsigned int r2d_row_of(const R2d *r2d, const char *key)
{
    const WindowPreferenceValues *const values = &r2d->preferences_view.values;
    unsigned int at = 0u;
    while ((at < values->rows) && !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = values->row[at].key, .other = key,
                                              .cap = WINDOW_PREFERENCES_TEXT))
    {
        at += 1u;
    }
    return at;
}

// 1 where the row `key` of Preferences is there with the value `value`
static int r2d_row_at(const R2d *r2d, const char *key, const char *value)
{
    const unsigned int at = r2d_row_of(r2d, key);
    return (at < r2d->preferences_view.values.rows) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = r2d->preferences_view.values.row[at].value, .other = value,
                      .cap = WINDOW_PREFERENCES_TEXT);
}

// the setting `at` that is a number, as the editor has it
static unsigned int r2d_number_now(unsigned int at)
{
    return EMBED_CALL(r2d_skeleton_size.value, R2dSkeletonSizeCfg, .at = at);
}

// the count of the backups heard, and the name of the last one
typedef struct
{
    unsigned int count;
    char name[PATH_MAX_LEN];
} TestBackups;

static void r2d_backup_heard(void *context, const char *name, int folder)
{
    // Explicit cast reads the context as the backups that the check gave
    TestBackups *const backups = (TestBackups *)context;
    if (!folder)
    {
        backups->count += 1u;
        (void)EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = backups->name, .src = name, .cap = PATH_MAX_LEN);
    }
}

// the line that the check of the backups puts before the text of the check
static const char s_line[] = "; a line\n";

// 1 where the folder of the backups holds one copy of the file of r2d. It has the first `front` bytes of s_line and
// then the text of the check. That copy then goes
static int r2d_backup_alone(embed_word front)
{
    static char s_text[EMBED_SIZEOF(s_square) + EMBED_SIZEOF(s_line) + 8u];
    TestBackups backups = {0};
    char folder[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    unsigned long long got = 0ULL;
    if (!EMBED_CALL(r2d_backup.folder, R2dBackupCfg, .folder_out = folder) ||
        !platform_folder_listed(folder, r2d_backup_heard, &backups) || (backups.count != 1u))
    {
        return 0;
    }
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = backups.name, .joined = path);
    return EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = backups.name, .other = "dot-20", .cap = PATH_MAX_LEN) &&
           EMBED_CALL(cellul.has, CatenaFinitaCfg, .src = backups.name, .cap = PATH_MAX_LEN, .other = ".skeleton",
                      .other_len = 9u) &&
           platform_file_read(path, s_text, EMBED_SIZEOF(s_text), &got) &&
           (got == (front + EMBED_SIZEOF(s_square) - 1u)) &&
           (memor.cmp(&(MemoriaCfg){.src = s_text, .other = s_line, .bytes = front}) == 0) &&
           (memor.cmp(&(MemoriaCfg){.src = s_text + front, .other = s_square, .bytes = EMBED_SIZEOF(s_square) - 1u}) ==
            0) &&
           platform_file_removed(path);
}

static int r2d_backup_at(R2d *r2d, unsigned long long now_ms, unsigned int minutes)
{
    return EMBED_CALL(r2d_backup.ticked, R2dBackupCfg, .backup = &r2d->backup, .key = r2d->view_key, .path = r2d->path,
                      .now_ms = now_ms, .minutes = minutes);
}

// The backups in the folder of the check: one before a save, and one after the minutes of Automatic backup
static void r2d_backup_checked(R2d *r2d)
{
    cli_check(r2d_number_now(R2D_SKELETON_SIZE_BACKUP) == 15u, "Automatic backup starts at 15 minutes");
    cli_check(EMBED_CALL(r2d_backup.copied, R2dBackupCfg, .path = r2d->path) && r2d_backup_alone(0u),
              "a copy of the file goes into the folder of the backups before a save");
    cli_check(r2d_backup_at(r2d, 1000ULL, 15u) && (r2d->backup.due_ms == 0ULL), "a text with no change has no backup");
    const embed_word front = EMBED_SIZEOF(s_line) - 1u;
    cli_check(EMBED_CALL(r2d_text.replaced, R2dTextCfg, .key = r2d->view_key, .text = s_line, .length = front),
              "the text takes a line");
    cli_check(r2d_backup_at(r2d, 1000ULL, 0u) && (r2d->backup.due_ms == 0ULL), "0 minutes turn Automatic backup off");
    cli_check(r2d_backup_at(r2d, 1000ULL, 15u) && (r2d->backup.due_ms == 901000ULL) &&
                  r2d_backup_at(r2d, 900999ULL, 15u) && !r2d_backup_alone(front),
              "a text with a change waits the minutes of Automatic backup");
    cli_check(r2d_backup_at(r2d, 901000ULL, 15u) && (r2d->backup.due_ms == 0ULL) && r2d_backup_alone(front),
              "after those minutes the text goes into the folder of the backups");
    cli_check(r2d_backup_at(r2d, 901001ULL, 15u) && (r2d->backup.due_ms == 0ULL),
              "a text that has its backup waits for its next change");
    char why_text[ERR_MSG_MAX_LEN];
    VerbaLinea why = mmgr_line_over(why_text, EMBED_SIZEOF(why_text));
    cli_check(EMBED_CALL(r2d_text.stepped, R2dTextCfg, .key = r2d->view_key, .name = "undo", .err_msg = &why) &&
                  !EMBED_CALL(r2d_text.modified, R2dTextCfg, .key = r2d->view_key),
              "one undo gives the text of the file again");
}

// a press of the key `name` in the skeleton view, as r2d gives it to the hotkeys. The answer of the hotkeys
static int r2d_hotkey_pressed(R2d *r2d, const char *name)
{
    r2d->text_taken = 0;
    const int done = EMBED_CALL(r2d_hotkey_keyed, R2dCfg, .r2d = r2d, .text = name);
    r2d_viewed(r2d);
    return done;
}

// The hotkeys of the skeleton view: their first keys, a key that a person gives, and a command with no key at first
static void r2d_hotkeys_checked(R2d *r2d)
{
    const WorkTable *const none = r2d->work.open;
    r2d->work.open = r2d_skeletonview_work_table();
    r2d_viewed(r2d);
    cli_check(r2d_hotkey_pressed(r2d, "V") && r2d->text_taken && (r2d->shown.tool == REDDO2D_TOOL_TRANSLATE),
              "V picks Translate, and the view does not take its text again");
    cli_check(!r2d_hotkey_pressed(r2d, "Q") && !r2d->text_taken, "a key with no hotkey goes on to the view");
    cli_check(!r2d_hotkey_pressed(r2d, "Shift+C") && r2d->text_taken,
              "Shift with the letter of a hotkey goes on, and its text picks no tool");
    commands_keys_own(&(MenusCfg){.command = "rotate-tool", .keys = "R"});
    cli_check(r2d_hotkey_pressed(r2d, "C") && r2d->text_taken && (r2d->shown.tool == REDDO2D_TOOL_TRANSLATE),
              "the first key of a hotkey does nothing after a person gives it another key");
    cli_check(r2d_hotkey_pressed(r2d, "R") && (r2d->shown.tool == REDDO2D_TOOL_ROTATE),
              "the key that a person gives runs the hotkey");
    commands_keys_own(&(MenusCfg){.command = "rotate-tool", .keys = "C"});
    commands_keys_own(&(MenusCfg){.command = "simulate", .keys = "Ctrl+M"});
    cli_check(r2d_hotkey_pressed(r2d, "Mod+M") && !r2d->text_taken && r2d_hotkey_pressed(r2d, "Mod+M"),
              "Simulate takes a key, and a second press turns it back");
    cli_check((EMBED_CALL(r2d_hotkey_run, R2dCfg, .r2d = r2d, .text = "scale-tool") == 1) &&
                  (EMBED_CALL(r2d_hotkey_run, R2dCfg, .r2d = r2d, .text = "save") == REACH_NONE) &&
                  (r2d_hotkey_barred(r2d, "copy") == 0),
              "the menus and the door run a hotkey by its command, and Copy is one for a skeleton");
    r2d_viewed(r2d);
    const int scaled = r2d->shown.tool == REDDO2D_TOOL_SCALE;
    r2d->work.open = r2d_gameview_work_table();
    cli_check(scaled && !r2d_hotkey_pressed(r2d, "C") && (r2d_hotkey_barred(r2d, "rotate-tool") == 1) &&
                  (r2d_hotkey_barred(r2d, "copy") == REACH_NONE),
              "a game has no hotkey of the skeleton view, and keeps its own Copy");
    r2d->work.open = none;
}

// the frame on show after a press of the key `name`
static unsigned int r2d_frame_after(R2d *r2d, const char *name)
{
    return r2d_hotkey_pressed(r2d, name) ? r2d->shown.at : REDDO2D_NONE;
}

// The hotkeys of animate mode on the animation turn, which has keys at the frames 0 and 2. In setup mode F is Frame
// Selected, and the others do nothing
static void r2d_animate_hotkeys_checked(R2d *r2d)
{
    const WorkTable *const none = r2d->work.open;
    r2d->work.open = r2d_skeletonview_work_table();
    r2d_viewed(r2d);
    cli_check(!r2d_hotkey_pressed(r2d, "D") && (r2d->shown.playing == 0) &&
                  (r2d_hotkey_barred(r2d, "play-forward") == 1) && (r2d_hotkey_barred(r2d, "filter-ik") == 1) &&
                  (r2d_hotkey_barred(r2d, "frame-selected") == 0),
              "setup mode has no hotkey of the playback");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_ANIMATE);
    r2d_viewed(r2d);
    cli_check((r2d_frame_after(r2d, "Q") == 0u) && (r2d_frame_after(r2d, "R") == 1u) &&
                  (r2d_frame_after(r2d, "F") == 0u),
              "R goes to the next frame and F to the frame before");
    cli_check((r2d_frame_after(r2d, "W") == 2u) && (r2d_frame_after(r2d, "W") == 2u) &&
                  (r2d_frame_after(r2d, "S") == 0u) && (r2d_frame_after(r2d, "E") == 2u),
              "W goes to the next key, S to the key before and E to the last key");
    cli_check((r2d_frame_after(r2d, "Shift+R") == 12u) && (r2d_frame_after(r2d, "Shift+F") == 2u) &&
                  (r2d_frame_after(r2d, "Shift+F") == 0u),
              "Shift with R and with F jumps ten frames, and no lower than the first");
    const int looped = r2d->shown.loop;
    cli_check(r2d_hotkey_pressed(r2d, "Mod+R") && (r2d->shown.loop != looped) && r2d_hotkey_pressed(r2d, "Mod+R") &&
                  (r2d->shown.loop == looped),
              "Ctrl with R turns the loop");
    const int forward = r2d_hotkey_pressed(r2d, "D") ? r2d->shown.playing : 0;
    const int stopped = r2d_hotkey_pressed(r2d, "D") && (r2d->shown.playing == 0);
    const int backward = r2d_hotkey_pressed(r2d, "A") ? r2d->shown.playing : 0;
    cli_check((forward > 0) && stopped && (backward < 0) && r2d_hotkey_pressed(r2d, "A") && (r2d->shown.playing == 0),
              "D plays forward and stops, and A plays backward and stops");
    const unsigned int whole = r2d->shown.filter;
    commands_keys_own(&(MenusCfg){.command = "filter-scale-x", .keys = "Ctrl+M"});
    const int left = r2d_hotkey_pressed(r2d, "Mod+M") && r2d->shown.filtering &&
                     (r2d->shown.filter == (whole & ~EMBED_CALL(r2d_skeleton_filter.bits, R2dSkeletonEditorCfg,
                                                                .at = R2D_SKELETON_FILTER_SCALE_X)));
    cli_check(left && r2d_hotkey_pressed(r2d, "Mod+M") && (r2d->shown.filter == whole),
              "the hotkey of a filter takes it out, and a second press puts it back");
    commands_keys_own(&(MenusCfg){.command = "filter-scale-x", .keys = ""});
    EMBED_CALL(r2d_skeleton_filter.turned, R2dSkeletonEditorCfg, .key = EMBED_NULL);
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    r2d_viewed(r2d);
    r2d->work.open = none;
}

// the bytes of a text put into the number at the context
static void r2d_bytes_taken(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the number that r2d_text_bytes gives
    *(unsigned long long *)args->context = args->length;
}

// the bytes of the text of the view
static unsigned long long r2d_text_bytes(const R2d *r2d)
{
    unsigned long long size = 0ULL;
    (void)EMBED_CALL(r2d_text.whole, R2dTextCfg, .key = r2d->view_key, .each = r2d_bytes_taken, .context = &size);
    return size;
}

// The bone root of the text selected, as a press on its row selects it. The answer is its row
static unsigned int r2d_root_selected(R2d *r2d)
{
    unsigned int row = 0u;
    while ((row < r2d->shown.rows) && (r2d->shown.tree[row].kind != REDDO2D_TREE_BONE))
    {
        row += 1u;
    }
    EMBED_CALL(r2d_skeleton_editor.tree_picked, R2dSkeletonEditorCfg, .at = row);
    (void)EMBED_CALL(r2d_text.placed, R2dTextCfg, .key = r2d->view_key,
                     .from = {r2d->shown.tree[row].line - 1ULL, 0ULL});
    r2d_viewed(r2d);
    return row;
}

// H turns the visibility of the selected bone. L keys the picked tool on it at the frame on show, and Ctrl with L keys
// each transform, both as one step of undo
static void r2d_bone_hotkeys_checked(R2d *r2d)
{
    const WorkTable *const none = r2d->work.open;
    r2d->work.open = r2d_skeletonview_work_table();
    r2d_viewed(r2d);
    const unsigned int row = r2d_root_selected(r2d);
    const int shows = r2d->shown.tree[row].viewport == R2D_SKELETON_TREE_DOT_ON;
    const int hides = r2d_hotkey_pressed(r2d, "H") && (r2d->shown.tree[row].viewport == R2D_SKELETON_TREE_DOT_OFF);
    cli_check(shows && hides && r2d_hotkey_pressed(r2d, "H") &&
                  (r2d->shown.tree[row].viewport == R2D_SKELETON_TREE_DOT_ON),
              "H hides the selected bone, and shows it again");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_ANIMATE);
    r2d_viewed(r2d);
    (void)r2d_root_selected(r2d);
    (void)r2d_hotkey_pressed(r2d, "C");
    (void)r2d_frame_after(r2d, "Q");
    (void)r2d_frame_after(r2d, "R");
    const unsigned long long bare = r2d_text_bytes(r2d);
    const unsigned int keys = r2d->shown.key_count;
    (void)r2d_hotkey_pressed(r2d, "L");
    const unsigned long long one = r2d_text_bytes(r2d);
    char why_text[ERR_MSG_MAX_LEN];
    VerbaLinea why = mmgr_line_over(why_text, EMBED_SIZEOF(why_text));
    const int undone = EMBED_CALL(r2d_text.stepped, R2dTextCfg, .key = r2d->view_key, .name = "undo", .err_msg = &why);
    cli_check((keys != 0u) && (one > bare) && undone && (r2d_text_bytes(r2d) == bare),
              "L keys the picked tool of the selected bone, and one undo takes the key back");
    r2d_viewed(r2d);
    (void)r2d_hotkey_pressed(r2d, "Mod+L");
    const unsigned long long four = r2d_text_bytes(r2d);
    const int again = EMBED_CALL(r2d_text.stepped, R2dTextCfg, .key = r2d->view_key, .name = "undo", .err_msg = &why);
    cli_check((four > one) && again && (r2d_text_bytes(r2d) == bare) &&
                  !EMBED_CALL(r2d_text.modified, R2dTextCfg, .key = r2d->view_key),
              "Ctrl with L keys each transform of the bone, and one undo takes all of them back");
    EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_SETUP);
    r2d_viewed(r2d);
    r2d->work.open = none;
}

// Editor frame rate with a frame each 8 milliseconds, and Show FPS in the title of a play. The times are in
// nanoseconds, far past 0
static void r2d_rate_checked(R2d *r2d)
{
    const unsigned long long ms = 1000000ULL;
    const unsigned long long begun = 1000ULL * ms;
    R2dRate rate = {0};
    cli_check(r2d_number_now(R2D_SKELETON_SIZE_RATE) == 0u, "Editor frame rate starts at each refresh of the display");
    cli_check(r2d_rate_due(&rate, 30u, begun), "the first frame is due at once");
    r2d_rate_drawn(&rate, 0, begun);
    cli_check(r2d_rate_due(&rate, 0u, begun) && !r2d_rate_due(&rate, 30u, begun + (17ULL * ms)) &&
                  r2d_rate_due(&rate, 30u, begun + (33ULL * ms)) && !r2d_rate_due(&rate, 60u, begun + (8ULL * ms)) &&
                  r2d_rate_due(&rate, 60u, begun + (16ULL * ms)) && !r2d_rate_due(&rate, 15u, begun + (60ULL * ms)) &&
                  r2d_rate_due(&rate, 15u, begun + (66ULL * ms)),
              "the frames of 15, 30 and 60 a second wait for their refresh, and at 0 each frame draws");
    for (unsigned long long at = 0ULL; at <= 63ULL; at += 1ULL)
    {
        r2d_rate_drawn(&rate, 1, begun + (at * 8ULL * ms));
    }
    cli_check(rate.shown == 125u, "a play with a frame each 8 milliseconds has 125 frames a second");
    char text[PATH_MAX_LEN];
    r2d->rate = rate;
    cli_check(r2d_titled(r2d, text, EMBED_SIZEOF(text)) == r2d->title,
              "with Show FPS off, the title is the name of the file");
    EMBED_CALL(r2d_skeleton_sheet.setting_set, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_SHOW_FPS, .on = 1);
    const char *const title = r2d_titled(r2d, text, EMBED_SIZEOF(text));
    cli_check((title == text) && EMBED_CALL(cellul.has, CatenaFinitaCfg, .src = text, .cap = EMBED_SIZEOF(text),
                                            .other = " - 125 FPS", .other_len = 10u),
              "with Show FPS on, the title of a play has its frames a second");
    r2d_rate_drawn(&r2d->rate, 0, begun + (600ULL * ms));
    cli_check(r2d_titled(r2d, text, EMBED_SIZEOF(text)) == r2d->title, "with no play the title has no frames a second");
    EMBED_CALL(r2d_skeleton_sheet.setting_set, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_SHOW_FPS, .on = 0);
    r2d->rate = (R2dRate){0};
}

// The settings read from a folder of the check. Each view setting shows the state that the editor starts with, and a
// step of its row changes the editor and the folder. A zoom changes the scale of the frame. A second read of the
// folder gives the same settings, for a game too
static int r2d_file_is(const R2d *r2d, const char *text, embed_word length)
{
    static char s_read[EMBED_SIZEOF(s_square) + EMBED_SIZEOF(s_line) + 8u];
    unsigned long long got = 0ULL;
    return platform_file_read(r2d->path, s_read, EMBED_SIZEOF(s_read), &got) && (got >= length) &&
           (memor.cmp(&(MemoriaCfg){.src = s_read, .other = text, .bytes = length}) == 0);
}

// The question before a close: a text with a change asks, Cancel changes nothing, and Save and continue writes the file
static void r2d_unsaved_checked(R2d *r2d)
{
    cli_check(!EMBED_CALL(r2d_unsaved_asked, R2dCfg, .r2d = r2d) && !r2d_unsaved_displayed(),
              "a file with no change closes with no question");
    cli_check(EMBED_CALL(r2d_text.replaced, R2dTextCfg, .key = r2d->view_key, .text = s_line,
                         .length = EMBED_SIZEOF(s_line) - 1u) &&
                  EMBED_CALL(r2d_unsaved_asked, R2dCfg, .r2d = r2d) && r2d_unsaved_displayed(),
              "a file with a change asks before the window closes");
    EMBED_CALL(r2d_unsaved_keyed, R2dCfg, .r2d = r2d, .text = "Escape");
    cli_check(!r2d_unsaved_displayed() && !EMBED_CALL(r2d_unsaved_framed, R2dCfg, .r2d = r2d) &&
                  r2d_file_is(r2d, s_square, EMBED_SIZEOF(s_square) - 1u) &&
                  EMBED_CALL(r2d_text.modified, R2dTextCfg, .key = r2d->view_key),
              "Escape leaves the window open, with the change as it was");
    (void)EMBED_CALL(r2d_unsaved_asked, R2dCfg, .r2d = r2d);
    EMBED_CALL(r2d_unsaved_keyed, R2dCfg, .r2d = r2d, .text = "Shift+Tab");
    EMBED_CALL(r2d_unsaved_keyed, R2dCfg, .r2d = r2d, .text = "Enter");
    cli_check(EMBED_CALL(r2d_unsaved_framed, R2dCfg, .r2d = r2d) &&
                  r2d_file_is(r2d, s_square, EMBED_SIZEOF(s_square) - 1u),
              "Continue without saving closes the window and leaves the file");
    (void)EMBED_CALL(r2d_unsaved_asked, R2dCfg, .r2d = r2d);
    EMBED_CALL(r2d_unsaved_keyed, R2dCfg, .r2d = r2d, .text = "Enter");
    cli_check(EMBED_CALL(r2d_unsaved_framed, R2dCfg, .r2d = r2d) &&
                  r2d_file_is(r2d, s_line, EMBED_SIZEOF(s_line) - 1u) &&
                  !EMBED_CALL(r2d_text.modified, R2dTextCfg, .key = r2d->view_key),
              "Enter saves the file and closes the window");
    char why_text[ERR_MSG_MAX_LEN];
    VerbaLinea why = mmgr_line_over(why_text, EMBED_SIZEOF(why_text));
    cli_check(EMBED_CALL(r2d_text.stepped, R2dTextCfg, .key = r2d->view_key, .name = "undo", .err_msg = &why) &&
                  EMBED_CALL(r2d_text.saved, R2dTextCfg, .key = r2d->view_key, .err_msg = &why),
              "the text goes back");
}

static void r2d_preferences_checked(R2d *r2d)
{
    char home_before[PATH_MAX_LEN] = {0};
    (void)EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_HOME",
                     .value_out = home_before, .capacity = EMBED_SIZEOF(home_before));
    char home[PATH_MAX_LEN];
    cli_check_folder("r2d_home", home);
    (void)EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = home);
    r2d_backup_checked(r2d);
    WindowPreferencesView *const view = &r2d->preferences_view;
    EMBED_CALL(r2d_preferences_read, R2dCfg, .r2d = r2d);
    r2d_viewed(r2d);
    cli_check(r2d_row_at(r2d, "spine.toolbar", "on") && r2d_row_at(r2d, "spine.sync", "off") &&
                  r2d_row_at(r2d, "spine.hide-viewport-skin-bones", "on") &&
                  r2d_row_at(r2d, "spine.hide-skeleton-names", "off") &&
                  r2d_row_at(r2d, "spine.delete-confirmation", "on") &&
                  r2d_row_at(r2d, "spine.double-click-shortcuts", "on") && r2d_row_at(r2d, "spine.tooltips", "on") &&
                  r2d->shown.view_settings[R2D_SKELETON_SETTING_TOOLBAR] &&
                  !r2d->shown.view_settings[R2D_SKELETON_SETTING_SYNC],
              "with no setting saved, the rows of Preferences show the state that the editor starts with");
    const WindowPreferenceChange sync = {
        .type = WINDOW_PREFERENCE_STEPPED, .at = r2d_row_of(r2d, "spine.sync"), .by = 1, .round = 1};
    EMBED_CALL(window_preferences_view_change, WindowPreferencesViewCfg, .view = view, .change = &sync);
    r2d_viewed(r2d);
    cli_check(r2d_row_at(r2d, "spine.sync", "on") && r2d->shown.view_settings[R2D_SKELETON_SETTING_SYNC],
              "a step of the row Sync turns Sync on in the editor");
    const WindowPreferenceChange whole = {
        .type = WINDOW_PREFERENCE_SLID, .at = r2d_row_of(r2d, "spine.row-height"), .share = 1000u};
    const int first = r2d_row_at(r2d, "spine.row-height", "22") && r2d_row_at(r2d, "spine.tree-indentation", "12");
    EMBED_CALL(window_preferences_view_change, WindowPreferencesViewCfg, .view = view, .change = &whole);
    const WindowPreferenceChange less = {
        .type = WINDOW_PREFERENCE_STEPPED, .at = r2d_row_of(r2d, "spine.tree-indentation"), .by = -1};
    EMBED_CALL(window_preferences_view_change, WindowPreferencesViewCfg, .view = view, .change = &less);
    cli_check(first && r2d_row_at(r2d, "spine.row-height", "32") && r2d_row_at(r2d, "spine.tree-indentation", "11") &&
                  (r2d_number_now(R2D_SKELETON_SIZE_ROW) == 32u) && (r2d_number_now(R2D_SKELETON_SIZE_INDENT) == 11u),
              "the sliders of Row height and Tree indentation set the numbers of the editor");
    EMBED_CALL(r2d_skeleton_size.put, R2dSkeletonSizeCfg, .at = R2D_SKELETON_SIZE_ROW, .value = 22u);
    EMBED_CALL(r2d_preferences_read, R2dCfg, .r2d = r2d);
    cli_check((r2d_number_now(R2D_SKELETON_SIZE_ROW) == 32u) && r2d_row_at(r2d, "spine.row-height", "32"),
              "a second read of the folder gives Row height back");
    EMBED_CALL(r2d_skeleton_size.put, R2dSkeletonSizeCfg, .at = R2D_SKELETON_SIZE_ROW, .value = 22u);
    EMBED_CALL(r2d_skeleton_size.put, R2dSkeletonSizeCfg, .at = R2D_SKELETON_SIZE_INDENT, .value = 12u);
    static const char s_device[] = "{0.0.0.00000000}.{b3f8fa53-0004-438e-9003-51a46e139bfc}";
    EMBED_CALL(r2d_skeleton_audio.loudness, R2dSkeletonAudioCfg, .volume = 40u, .muted = 1u);
    EMBED_CALL(r2d_skeleton_audio.named, R2dSkeletonAudioCfg, .output = s_device);
    r2d_preferences_play_saved();
    EMBED_CALL(r2d_skeleton_audio.loudness, R2dSkeletonAudioCfg, .volume = 100u, .muted = 0u);
    EMBED_CALL(r2d_skeleton_audio.named, R2dSkeletonAudioCfg, .output = "");
    EMBED_CALL(r2d_preferences_read, R2dCfg, .r2d = r2d);
    R2dSkeletonAudioShown sound;
    EMBED_CALL(r2d_skeleton_audio.view, R2dSkeletonAudioCfg, .shown_out = &sound);
    cli_check(
        (sound.volume == 40u) && (sound.muted == 1u) &&
            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = sound.output, .other = s_device, .cap = AUDIO_OUTPUT_BYTES),
        "the folder gives the volume, the mute and the output of the Audio pane back");
    EMBED_CALL(r2d_skeleton_audio.loudness, R2dSkeletonAudioCfg, .volume = 100u, .muted = 0u);
    EMBED_CALL(r2d_skeleton_audio.named, R2dSkeletonAudioCfg, .output = "");
    r2d_preferences_play_saved();
    const int moves = r2d_row_at(r2d, "spine.interface-animations", "on") && !r2d->chrome.motion_still;
    const WindowPreferenceChange still = {
        .type = WINDOW_PREFERENCE_STEPPED, .at = r2d_row_of(r2d, "spine.interface-animations"), .by = 1, .round = 1};
    EMBED_CALL(window_preferences_view_change, WindowPreferencesViewCfg, .view = view, .change = &still);
    const int stays = r2d->chrome.motion_still;
    EMBED_CALL(window_preferences_view_change, WindowPreferencesViewCfg, .view = view, .change = &still);
    cli_check(moves && stays && !r2d->chrome.motion_still,
              "with Interface animations off, the chrome moves no part, and on again it moves them");
    const int left =
        r2d_row_at(r2d, "spine.toolbar-position", "left") && r2d_row_at(r2d, "spine.toolbar-text-labels", "automatic");
    const WindowPreferenceChange center = {
        .type = WINDOW_PREFERENCE_STEPPED, .at = r2d_row_of(r2d, "spine.toolbar-position"), .by = 1, .round = 1};
    EMBED_CALL(window_preferences_view_change, WindowPreferencesViewCfg, .view = view, .change = &center);
    const WindowPreferenceChange hidden = {
        .type = WINDOW_PREFERENCE_STEPPED, .at = r2d_row_of(r2d, "spine.toolbar-text-labels"), .by = -1, .round = 1};
    EMBED_CALL(window_preferences_view_change, WindowPreferencesViewCfg, .view = view, .change = &hidden);
    cli_check(left && r2d_row_at(r2d, "spine.toolbar-position", "center") &&
                  r2d_row_at(r2d, "spine.toolbar-text-labels", "hidden") &&
                  (r2d_number_now(R2D_SKELETON_SIZE_TOOLBAR) == 1u) &&
                  (r2d_number_now(R2D_SKELETON_SIZE_LABELS) == R2D_SKELETON_LABELS_HIDDEN),
              "a step of a choice takes its next word, and round from the first word to the last");
    EMBED_CALL(r2d_skeleton_size.put, R2dSkeletonSizeCfg, .at = R2D_SKELETON_SIZE_TOOLBAR, .value = 0u);
    EMBED_CALL(r2d_preferences_read, R2dCfg, .r2d = r2d);
    cli_check((r2d_number_now(R2D_SKELETON_SIZE_TOOLBAR) == 1u) && r2d_row_at(r2d, "spine.toolbar-position", "center"),
              "a second read of the folder gives the choice back");
    EMBED_CALL(r2d_skeleton_size.put, R2dSkeletonSizeCfg, .at = R2D_SKELETON_SIZE_TOOLBAR, .value = 0u);
    EMBED_CALL(r2d_skeleton_size.put, R2dSkeletonSizeCfg, .at = R2D_SKELETON_SIZE_LABELS, .value = 0u);
    const int scale = r2d->frame.scale;
    EMBED_CALL(window_preferences_view.zoom_stepped, WindowPreferencesViewCfg, .view = view, .by = 1);
    const int zoomed = r2d->frame.scale;
    cli_check(zoomed > scale, "a step of the zoom makes the scale of the frame greater");
    EMBED_CALL(r2d_skeleton_sheet.setting_set, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_SYNC, .on = 0);
    EMBED_CALL(r2d_preferences_read, R2dCfg, .r2d = r2d);
    r2d_viewed(r2d);
    cli_check((r2d->frame.scale == zoomed) && r2d_row_at(r2d, "spine.sync", "on") &&
                  r2d->shown.view_settings[R2D_SKELETON_SETTING_SYNC],
              "a second read of the folder gives the zoom and Sync back");
    EMBED_CALL(gameview_play.moded, GameviewPlayCfg, .at = R2D_GAMEVIEW_PLAY_MAXIMIZED);
    EMBED_CALL(gameview_play.shortcuts, GameviewPlayCfg, .on = 1);
    EMBED_CALL(r2d_game_play.muted, R2dGameEditorCfg, .on = 1);
    r2d_preferences_play_saved();
    EMBED_CALL(gameview_play.moded, GameviewPlayCfg, .at = R2D_GAMEVIEW_PLAY_FOCUSED);
    EMBED_CALL(gameview_play.shortcuts, GameviewPlayCfg, .on = 0);
    EMBED_CALL(r2d_game_play.muted, R2dGameEditorCfg, .on = 0);
    EMBED_CALL(r2d_preferences_read, R2dCfg, .r2d = r2d);
    cli_check((EMBED_CALL(gameview_play.mode, GameviewPlayCfg, .name = EMBED_NULL) == R2D_GAMEVIEW_PLAY_MAXIMIZED) &&
                  EMBED_CALL(gameview_play.shortcut, GameviewPlayCfg, .name = EMBED_NULL) &&
                  EMBED_CALL(r2d_game_play.muting, R2dGameEditorCfg, .key = EMBED_NULL),
              "the folder gives the mode of Play, Unity Shortcuts and Mute Audio back");
    EMBED_CALL(gameview_play.moded, GameviewPlayCfg, .at = R2D_GAMEVIEW_PLAY_FOCUSED);
    EMBED_CALL(gameview_play.shortcuts, GameviewPlayCfg, .on = 0);
    EMBED_CALL(r2d_game_play.muted, R2dGameEditorCfg, .on = 0);
    r2d_preferences_play_saved();
    r2d->game = 1;
    r2d_preferences_toggled(&(R2dCfg){.r2d = r2d});
    r2d_tools_lit(&(R2dCfg){.r2d = r2d});
    cli_check(view->preferences.displayed && r2d_row_at(r2d, "spine.sync", "on") &&
                  (r2d->chrome.side_menu.window_lit == (1u << R2D_GAME_TOOL_PREFERENCES)),
              "for a game, Preferences opens with the same rows, and the strip lights its gear");
    r2d_preferences_toggled(&(R2dCfg){.r2d = r2d});
    r2d->game = 0;
    EMBED_CALL(window_preferences_view.zoom_stepped, WindowPreferencesViewCfg, .view = view, .by = 0);
    (void)EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = home_before);
}

// The top of the tree is its whole path, whichever slashes its setting has. The door finds the window by that path
static void r2d_top_checked(void)
{
    static R2d read;
    char before[PATH_MAX_LEN];
    char full[PATH_MAX_LEN];
    char slashed[PATH_MAX_LEN];
    char name[] = "a.skeleton";
    char program[] = "r2d";
    char *words[2] = {program, name};
    const int had = r2d_setting_read(R2D_SETTING_ROOT, before, EMBED_SIZEOF(before));
    const int whole = EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx, .path = ".",
                                 .full = full, .capacity = EMBED_SIZEOF(full));
    VerbaLinea line = mmgr_line_over(slashed, EMBED_SIZEOF(slashed));
    EMBED_CALL(text_set_table.append_replace, TextSetCfg, .out = &line, .text = full, .set = "\\", .with = "/");
    (void)mmgr_line_finish(&line);
    (void)EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = R2D_SETTING_ROOT, .value = slashed);
    cli_check(whole && r2d_words_read(&read, 2, words) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = read.root, .other = full, .cap = PATH_MAX_LEN),
              "the top of the tree with other slashes is the whole path that the programs use");
    (void)EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = R2D_SETTING_ROOT,
                     .value = had ? before : EMBED_NULL);
}

// the command `name` of the door with its `count` words
static int r2d_door_asked(R2d *r2d, const char *name, const char *const *words, unsigned int count)
{
    return EMBED_CALL(r2d_command_run, R2dCfg, .r2d = r2d, .text = name, .words = words, .count = count);
}

// 1 where the next input of the queue is of the type `type` at the place `x`, `y`
static int r2d_driven_is(unsigned int type, int x, int y)
{
    Input next = {0};
    return r2d_drive_next(&next) && (next.type == type) && (next.x == x) && (next.y == y);
}

// The pointer and the keys that the door gives. The words that r2d refuses leave no input, and the inputs of a command
// come in their order
static void r2d_driven_checked(R2d *r2d)
{
    Input next = {0};
    static const char *const s_place[] = {"300", "200"};
    static const char *const s_click[] = {"click"};
    static const char *const s_off[] = {"off"};
    cli_check(!r2d_drive_next(&next), "with no command the queue is empty");
    cli_check((r2d_door_asked(r2d, R2D_COMMAND_POINTER, s_place, 2u) == 1) && window_hands.state()->own &&
                  r2d_driven_is(INPUT_MOVED, 300, 200) && !r2d_drive_next(&next),
              "a place moves the pointer there");
    r2d->pointer.x = 300;
    r2d->pointer.y = 200;
    cli_check((r2d_door_asked(r2d, R2D_COMMAND_POINTER, s_click, 1u) == 1) && r2d_driven_is(INPUT_DOWN, 300, 200) &&
                  r2d_driven_is(INPUT_UP, 300, 200) && !r2d_drive_next(&next),
              "a click presses and lets go where the pointer is");
    Input graph = {0};
    static const char *const s_tool[] = {"to", "tool", "r2d-play", "--speed", "0"};
    cli_check(r2d_button_found(r2d, "r2d-play", &graph) &&
                  (r2d_door_asked(r2d, R2D_COMMAND_POINTER, s_tool, 5u) == 1) && r2d_drive_next(&next) &&
                  (r2d_toolbar_hit(r2d, &next) == TOOLBAR_PLAY),
              "a tool by its command takes the pointer onto its button");
    while (r2d_drive_next(&next))
    {
    }
    static const char *const s_none[] = {"to", "tool", "no-such-tool"};
    static const char *const s_hand[] = {"--as", "one", "5", "5"};
    static const char *const s_wrong[] = {"5"};
    cli_check((r2d_door_asked(r2d, R2D_COMMAND_POINTER, s_none, 3u) == 0) &&
                  (r2d_door_asked(r2d, R2D_COMMAND_POINTER, s_hand, 4u) == 0) &&
                  (r2d_door_asked(r2d, R2D_COMMAND_POINTER, s_wrong, 1u) == 0) && !r2d_drive_next(&next),
              "a tool that is not there, a hand and a place of one number are refusals");
    cli_check((r2d_door_asked(r2d, R2D_COMMAND_POINTER, s_off, 1u) == 1) && !window_hands.state()->own,
              "off gives the pointer back");
    static const char *const s_lines[] = {"key Ctrl+Z", "text a\\\\b"};
    cli_check((r2d_door_asked(r2d, R2D_COMMAND_INPUT, s_lines, 2u) == 1) && r2d_drive_next(&next) &&
                  (next.type == INPUT_KEY) && r2d_words_same(next.name, "Ctrl+Z") && r2d_drive_next(&next) &&
                  (next.type == INPUT_TEXT) && (next.size == 3ULL) && r2d_words_same(next.text, "a\\b") &&
                  !r2d_drive_next(&next),
              "the lines of a macro give a key and a text");
    static const char *const s_other[] = {"key F", "word F"};
    cli_check((r2d_door_asked(r2d, R2D_COMMAND_INPUT, s_other, 2u) == 0) &&
                  (r2d_door_asked(r2d, R2D_COMMAND_INPUT, EMBED_NULL, 0u) == 0) && !r2d_drive_next(&next),
              "a line of another type refuses each line of its command");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    R2d *const r2d = &s_r2d;
    test_clock_set(10000ULL);
    (void)pool_made(POOL_BYTES);
    if (r2d_tab_ran())
    {
        return 0;
    }
    // no paint of the lattice wakes a window, as the check opens none
    EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &r2d->ended, .value = 1u);
    r2d->monitor_width = CLI_CHECK_MONITOR_WIDTH;
    r2d->monitor_height = CLI_CHECK_MONITOR_HEIGHT;
    cli_check(EMBED_CALL(window_block_size.init, BlockSizeCfg, .pages = window_block_pages(),
                         .width = r2d->monitor_width, .height = r2d->monitor_height),
              "the block is reserved for the monitor");
    char error_text[ERR_MSG_MAX_LEN];
    VerbaLinea why = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
    // the catalog read first, as main.c reads it: each tool of the strip runs only a command of the catalog
    if (!EMBED_CALL(command_line_commands.read, CommandsCfg, .err_msg = &why) ||
        !EMBED_CALL(window_glyphs.init, GlyphsCfg, .faces = window_glyph_faces(), .err_msg = &why))
    {
        (void)mmgr_line_finish(&why);
        cli_check(0, error_text);
        return cli_on_check();
    }
    EMBED_CALL(window_icons.init, IconsCfg, .shapes = r2d_icons, .shapes_count = R2D_ICONS_COUNT);
    EMBED_CALL(palette_scheme.own_init, PaletteCfg, .own = &r2d->palette_own, .scheme = SCHEME_DARK);
    r2d->palette = &r2d->palette_own.colors;
    cli_check(EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = command_line_message("menu.window.r2d-setup"),
                         .other = "Setup", .cap = LABEL_MAX_LEN) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = command_line_message("window.close"), .other = "Close",
                             .cap = LABEL_MAX_LEN),
              "the messages of r2d and of the library read from one catalog");
    if (!r2d_skeleton_opened(r2d))
    {
        return cli_on_check();
    }
    cli_check(EMBED_CALL(r2d_chrome_begun, R2dCfg, .r2d = r2d), "the chrome of r2d begins");
    cli_check(r2d->frame.single_view && (r2d->frame.top_menu_tools_count == 0u),
              "the frame of r2d holds one view and no tools in the bar");
    cli_check(r2d->chrome.side_menu.tools_count == R2D_TOOLS, "the strip holds the seven tools of r2d");
    cli_check(EMBED_CALL(r2d_chrome_sized, R2dCfg, .r2d = r2d, .width = R2D_TEST_WIDTH, .height = R2D_TEST_HEIGHT,
                         .scale = 100),
              "the chrome takes the first size");
    cli_check((r2d->frame.width == R2D_TEST_WIDTH) && (r2d->frame.height == R2D_TEST_HEIGHT) &&
                  !r2d->chrome.claim.autohidden,
              "the first size makes the claim, and the claim takes no edge");
    // the frame that follows the first size shows the editor on the view, as r2d_sized does
    r2d_viewed(r2d);
    r2d_waited(r2d, AUTOHIDE_ANIMATION_MS + 1ULL);
    r2d_rested(r2d, R2D_TEST_MIDDLE_X, R2D_TEST_MIDDLE_Y);
    cli_check((r2d->frame.top_menu.height > 0) && (r2d->frame.top_menu.y >= 0) && (r2d->frame.side_menu.width > 0) &&
                  (r2d->frame.side_menu.x >= 0) && (r2d->frame.status.height > 0) &&
                  ((r2d->frame.status.y + r2d->frame.status.height) <= (int)R2D_TEST_HEIGHT),
              "with the pointer in the view, the bar, the strip and the status bar stay on the window");
    // the check has no system window, as r2d has none while the system makes it
    r2d->owed = 0;
    const Input focus = {.type = INPUT_FOCUS};
    s_r2d_events.input(&(EachInputCfg){.context = r2d, .input = &focus});
    cli_check((r2d->system == EMBED_NULL) && !r2d->owed,
              "a focus that comes before the window is there changes nothing");
    r2d_top_checked();
    r2d_hits_checked(r2d);
    r2d_pointer_checked(r2d);
    r2d_tips_checked(r2d);
    r2d_menus_checked(r2d);
    r2d_recent_checked(r2d);
    r2d_toolbar_checked(r2d);
    r2d_strip_checked(r2d);
    r2d_driven_checked(r2d);
    r2d_console_checked(r2d);
    r2d_help_checked(r2d);
    r2d_tab_checked(r2d);
    r2d_tab_start_checked(r2d);
    r2d_status_checked(r2d);
    r2d_preferences_checked(r2d);
    r2d_rate_checked(r2d);
    r2d_hotkeys_checked(r2d);
    r2d_animate_hotkeys_checked(r2d);
    r2d_bone_hotkeys_checked(r2d);
    r2d_unsaved_checked(r2d);
    EMBED_CALL(r2d_chrome_ended, R2dCfg, .r2d = r2d);
    EMBED_CALL(r2d_skeleton_editor.closed, R2dSkeletonEditorCfg, .key = r2d->view_key);
    EMBED_CALL(r2d_text.closed, R2dTextCfg, .key = r2d->view_key);
    EMBED_CALL(window_glyphs.free, GlyphsCfg);
    EMBED_CALL(window_block_size.free, BlockSizeCfg);
    return cli_on_check();
}
