// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_nest_test.c: the parent of an instance by hand in the game editor of r2d, on a tree of its own. A drag of a row
// of the Hierarchy onto another row makes it a child, and a drag between two rows gives it that place. The instance
// stays where it is in the room. The menu GameObject has the commands for a parent, for the siblings and for a new
// parent or a new child. Each of them is one step of the undo. It has those of the default parent too
#include "../../../../../includes/editor/view.h"
#include "../../../../../includes/window/block.h"
#include "../../../../../includes/window/icons.h"
#include "../../../../../includes/window/input_event.h"
#include "../../../../../ui/gui/src/pane.h"
#include "../../../../../ui/r2d/game/game_editor.h"
#include "../../../../../ui/r2d/game/game_state.h"
#include "../../../../../ui/r2d/game/game_tree.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/view/gameview.h"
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

// The second game of the check. It has a light with no object, and an object that carries a light. The numbers after
// the names of its posts do not rise. The line of the post in the middle has its parent before its turn
static const char s_more[] = "game more\n"
                             "view 80 40\n"
                             "atlas dot dot.skeleton\n"
                             "light sun global\n"
                             "light torch spot outer_radius 20\n"
                             "object post sprite_index dot.dot.move\n"
                             "object lantern sprite_index dot.dot.move light torch\n"
                             "instance post 10 10 name post\n"
                             "instance post 20 10 name post_3\n"
                             "instance post 30 10 name post_2\n"
                             "instance lantern 40 10 name lamp image_angle 90\n"
                             "instance lantern 5 0 parent lamp image_angle 10\n"
                             "instance post 60 10\n";

// the instances of the second game that the check names, in their order
#define FIRST 0u
#define THIRD 1u
#define LAMP 3u
#define INNER 4u
#define PLAIN 5u

// the instances of the game, in their order
#define BODY 0u
#define LEFT 1u
#define POST 2u
#define HAND 3u
#define LOOSE 4u
#define RIGHT 5u

// the place in the height of a row where a drag ends: near its top, in its middle, and near its foot
#define ROW_TOP 2
#define ROW_MIDDLE (GUI_PANE_ROW / 2)
#define ROW_FOOT (GUI_PANE_ROW - 2)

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

// what each part of the check reads: the view with its frame, and the file of the game
typedef struct
{
    Work work;
    WindowFrame frame;
    Glyphs glyphs;
    Raster raster;
    const Palette *palette;
    char key[NAME_MAX_LEN];
    char path[PATH_MAX_LEN];
} Check;

static Check s_check;

// the icons of the rows that the view draws
static Icons s_icons;

// the text of the game that the editor shows
static const char *s_shown = s_game;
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
    const WorkCfg work = {.frame = &s_check.frame, .rect = s_check.frame.editor};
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

// the handle of the instance `index` on the frame
static R2dGameEditorHandle handle_read(unsigned int index)
{
    R2dGameEditorHandle handle = {0};
    (void)EMBED_CALL(r2d_game_editor.handle, R2dGameEditorCfg, .index = index, .handle_out = &handle);
    return handle;
}

// whether the whole text of the view is `text`
static int view_is(const char *text)
{
    char now[4096] = {0};
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = s_check.key, .each = text_copied, .context = now);
    return cellul.eq(&(CatenaFinitaCfg){.src = now, .other = text, .cap = sizeof(now)}) != 0;
}

// one undo of the view, and the step after it. 1 where the text is the game of the check again
static int undone(void)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const ViewInput undo = {.type = EDITOR_VIEW_KEY, .name = "undo"};
    const int taken =
        EMBED_CALL(view_input_table.input, ViewInputCfg, .key = s_check.key, .input = &undo, .err_msg = &err_msg);
    stepped();
    return taken && view_is(s_shown);
}

// the body of the Hierarchy in the view
static Rect tree_body(void)
{
    const WorkCfg work = {.frame = &s_check.frame, .rect = s_check.frame.editor};
    R2dViewPanels laid;
    EMBED_CALL(r2d_view_panels.laid, R2dViewPanelsCfg, .work = &work, .laid_out = &laid, .shows = R2D_GAMEVIEW_PANELS);
    return laid.body[R2D_PANEL_HIERARCHY];
}

// the event of the pointer on the name of the row `at` of the Hierarchy, `down` pixels below the top of the row
static WorkCfg row_event(unsigned int at, int down)
{
    const Rect body = tree_body();
    WorkCfg event = {.work = &s_check.work,
                     .frame = &s_check.frame,
                     .glyphs = &s_check.glyphs,
                     .x = body.x + body.width - 10,
                     // the rows of the check are few
                     .y = body.y + ((int)at * GUI_PANE_ROW) + down,
                     .clicks = 1u};
    event.index = EMBED_CALL(window_work.hit, WorkCfg, .work_read = &s_check.work, .frame = &s_check.frame,
                             .glyphs = &s_check.glyphs, .x = event.x, .y = event.y);
    return event;
}

// A drag of the row `from` of the Hierarchy to the row `to`, `down` pixels below the top of that row, then the step
// that reads the text
static void row_dragged(unsigned int from, unsigned int to, int down)
{
    const WorkCfg press = row_event(from, ROW_MIDDLE);
    (void)window_work.press(&press);
    const WorkCfg half = row_event(from, ROW_MIDDLE + 6);
    (void)window_work.moved(&half);
    stepped();
    const WorkCfg move = row_event(to, down);
    (void)window_work.moved(&move);
    window_work.released(&move);
    stepped();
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

// whether the command `name` has a use now
static int offered(const char *name)
{
    return !EMBED_CALL(r2d_game_selection.barred, R2dGameEditorCfg, .name = name);
}

// The command `name` run as the menu runs it, then the step that reads its text. 1 where the game reads the text with
// no refusal
static int commanded(const char *name)
{
    const int taken = offered(name) && (EMBED_CALL(r2d_command_run, R2dCfg, .r2d = &g_r2d, .text = name) == 1);
    stepped();
    return taken && (shown_read().refusal_length == 0u);
}

// whether the selection is the instance `index`
static int picked(unsigned int index)
{
    R2dGameTreeRow row;
    EMBED_CALL(r2d_game_tree.picked, R2dGameTreeCfg, .row_out = &row);
    return (row.kind == R2D_GAME_TREE_INSTANCE) && (row.index == index);
}

// the head of the text of the check, before its instances
#define HEAD                                                                                                           \
    "game nest\nview 320 180\natlas dot dot.skeleton\nobject post sprite_index dot.dot.move\n"                         \
    "object limb.arm sprite_index dot.dot.move\n"

// A drag onto a row makes the instance the last child of that row, and it stays where it is in the room
static void onto_checked(void)
{
    const R2dGameEditorHandle before = handle_read(LOOSE);
    row_dragged(row_of(LOOSE), row_of(BODY), ROW_MIDDLE);
    // the way of 20 to the right and 20 up in the room is 10 down and 10 to the right inside the body
    cli_check(view_is(HEAD "instance post 100 80 name body image_angle 90 image_xscale 2 image_yscale 2\n"
                           "instance limb.arm 10 0 name left parent body\n"
                           "instance post 200 40\n"
                           "variable post age 3\n"
                           "instance limb.arm 2 0 parent left image_alpha 0.5\n"
                           "instance limb.arm 5 5 parent body name \"right arm\"\n"
                           "instance limb.arm 10 10 name loose parent body image_xscale 0.5 image_yscale 0.5 "
                           "image_angle -90"),
              "a drag onto a row writes the values inside the new parent, after its last child");
    const R2dGameEditorHandle after = handle_read(RIGHT);
    cli_check(picked(RIGHT) && (after.x == before.x) && (after.y == before.y),
              "the instance stays the selection, and it stays in its place in the room");
    cli_check(undone(), "one undo takes the drag back");
    row_dragged(row_of(LEFT), row_of(HAND), ROW_MIDDLE);
    cli_check(view_is(s_game), "a drag onto a row below the instance changes nothing");
    row_dragged(row_of(RIGHT), row_of(BODY), ROW_MIDDLE);
    cli_check(view_is(s_game), "a drag of the last child onto its parent changes nothing");
}

// A parent with no name takes one from the last link of its object
static void named_checked(void)
{
    row_dragged(row_of(LOOSE), row_of(POST), ROW_MIDDLE);
    cli_check(view_is(HEAD "instance post 100 80 name body image_angle 90 image_xscale 2 image_yscale 2\n"
                           "instance limb.arm 10 0 name left parent body\n"
                           "instance post 200 40 name post\n"
                           "instance limb.arm -80 20 name loose parent post\n"
                           "variable post age 3\n"
                           "instance limb.arm 2 0 parent left image_alpha 0.5\n"
                           "instance limb.arm 5 5 parent body name \"right arm\"") &&
                  undone(),
              "a parent with no name takes the name of its object, and other statements stay");
    row_dragged(row_of(POST), row_of(HAND), ROW_MIDDLE);
    cli_check(view_is(HEAD "instance post 100 80 name body image_angle 90 image_xscale 2 image_yscale 2\n"
                           "instance limb.arm 10 0 name left parent body\n"
                           "variable post age 3\n"
                           "instance limb.arm 2 0 parent left image_alpha 0.5 name arm\n"
                           "instance post 8 50 parent arm image_xscale 0.5 image_yscale 0.5 image_angle -90\n"
                           "instance limb.arm 120 60 name loose\n"
                           "instance limb.arm 5 5 parent body name \"right arm\"") &&
                  picked(HAND) && undone(),
              "the name is the last link of the object, and a line can go down to its new parent");
}

// A drag between two rows gives the place there. The rows below the instance go with it
static void between_checked(void)
{
    row_dragged(row_of(RIGHT), row_of(LEFT), ROW_TOP);
    cli_check(view_is(HEAD "instance post 100 80 name body image_angle 90 image_xscale 2 image_yscale 2\n"
                           "instance limb.arm 5 5 parent body name \"right arm\"\n"
                           "instance limb.arm 10 0 name left parent body\n"
                           "instance post 200 40\n"
                           "variable post age 3\n"
                           "instance limb.arm 2 0 parent left image_alpha 0.5\n"
                           "instance limb.arm 120 60 name loose") &&
                  picked(LEFT) && undone(),
              "a drag to the top of a row puts the instance before it, among the same children");
    row_dragged(row_of(LEFT), row_of(LOOSE), ROW_FOOT);
    // the way in the room is 20 up, and the turn and the scales of the room go into the line
    cli_check(view_is(HEAD "instance post 100 80 name body image_angle 90 image_xscale 2 image_yscale 2\n"
                           "instance post 200 40\n"
                           "variable post age 3\n"
                           "instance limb.arm 120 60 name loose\n"
                           "instance limb.arm 5 5 parent body name \"right arm\"\n"
                           "instance limb.arm 100 60 name left image_xscale 2 image_yscale 2 image_angle 90\n"
                           "instance limb.arm 2 0 parent left image_alpha 0.5") &&
                  picked(4u) && undone(),
              "a drag to the foot of the last row takes the instance out of its parent, with its child");
    row_dragged(row_of(LOOSE), row_of(BODY), ROW_FOOT);
    cli_check(view_is(HEAD "instance post 100 80 name body image_angle 90 image_xscale 2 image_yscale 2\n"
                           "instance limb.arm 10 10 name loose parent body image_xscale 0.5 image_yscale 0.5 "
                           "image_angle -90\n"
                           "instance limb.arm 10 0 name left parent body\n"
                           "instance post 200 40\n"
                           "variable post age 3\n"
                           "instance limb.arm 2 0 parent left image_alpha 0.5\n"
                           "instance limb.arm 5 5 parent body name \"right arm\"") &&
                  undone(),
              "a drag to the foot of an open parent makes the instance its first child");
    row_dragged(row_of(RIGHT), 12u, ROW_TOP);
    cli_check(!view_is(s_game) && picked(RIGHT) && undone(), "a drag below the last row takes the instance to the top");
    row_dragged(row_of(LOOSE), 0u, ROW_MIDDLE);
    cli_check(view_is(s_game), "a drag of the last instance at the top onto the room changes nothing");
}

// the commands of the siblings and of Clear Parent
static void siblings_checked(void)
{
    chosen(LOOSE);
    cli_check(!offered("set-as-first-sibling") && !offered("set-as-last-sibling") && !offered("clear-parent"),
              "an instance with no parent has no command of a sibling");
    chosen(RIGHT);
    cli_check(commanded("set-as-first-sibling") && picked(LEFT) &&
                  view_holds("image_yscale 2\ninstance limb.arm 5 5 parent body name \"right arm\"\n") && undone(),
              "Set as first sibling puts the instance before the other children");
    chosen(LEFT);
    cli_check(commanded("set-as-last-sibling") && picked(RIGHT - 1u) &&
                  view_holds("name \"right arm\"\ninstance limb.arm 10 0 name left parent body\n"
                             "instance limb.arm 2 0 parent left image_alpha 0.5") &&
                  undone(),
              "Set as last sibling puts it after them");
    chosen(HAND);
    cli_check(commanded("clear-parent") && picked(RIGHT) &&
                  view_holds("\ninstance limb.arm 100 56 image_alpha 0.5 image_xscale 2 image_yscale 2 "
                             "image_angle 90") &&
                  undone(),
              "Clear Parent takes the instance to the top, and its place in the room stays");
}

// Create Empty Child and Create Empty Parent
static void created_checked(void)
{
    chosen(LEFT);
    cli_check(commanded("create-empty-child") && picked(6u) &&
                  view_holds("name \"right arm\"\nobject game_object\ninstance game_object 0 0 parent left") &&
                  undone(),
              "Create Empty Child puts an empty at the place of the selection, as its child");
    chosen(POST);
    cli_check(commanded("create-empty-child") && view_holds("instance post 200 40 name post\n") &&
                  view_holds("\ninstance game_object 0 0 parent post") && undone(),
              "it gives a parent with no name one, and one undo takes both back");
    chosen(LEFT);
    const R2dGameEditorHandle before = handle_read(LEFT);
    cli_check(commanded("create-empty-parent") && picked(LEFT) &&
                  view_holds("image_yscale 2\nobject game_object\n"
                             "instance game_object 10 0 parent body name game_object\n"
                             "instance limb.arm 0 0 name left parent game_object\n"),
              "Create Empty Parent puts an empty between the instance and its parent, at the place of the instance");
    const R2dGameEditorHandle after = handle_read(LEFT + 1u);
    cli_check((after.x == before.x) && (after.y == before.y) && undone(), "and the instance stays where it is");
    chosen(POST);
    cli_check(commanded("create-empty-parent") &&
                  view_holds("object game_object\ninstance game_object 200 40 name game_object\n"
                             "instance post 0 0 parent game_object\n") &&
                  undone(),
              "an instance at the top gets its parent there");
    EMBED_CALL(r2d_game_play.played, R2dGameEditorCfg, .key = s_check.key);
    stepped();
    cli_check(!offered("create-empty-parent") && !offered("clear-parent"), "a play has no command of a parent");
    row_dragged(row_of(LOOSE), row_of(BODY), ROW_MIDDLE);
    cli_check(view_is(s_game), "and a drag of a row changes nothing");
    EMBED_CALL(r2d_game_play.played, R2dGameEditorCfg, .key = s_check.key);
    stepped();
}

// the instance that is the default parent, or REDDO2D_NONE
static unsigned int adopter(void)
{
    return EMBED_CALL(r2d_game_tree.adopter, R2dGameTreeCfg, .at = 0u);
}

// the pixels with the color of a name in the row `at` of the Hierarchy, after a draw of the view
static unsigned int name_pixels(unsigned int at)
{
    EMBED_CALL(window_work.draw, WorkCfg, .work_read = &s_check.work, .frame = &s_check.frame,
               .raster = &s_check.raster, .glyphs = &s_check.glyphs, .icons = &s_icons, .palette = s_check.palette);
    const Rect body = tree_body();
    unsigned int count = 0u;
    for (int y = 0; y < GUI_PANE_ROW; y += 1)
    {
        // the eye and the hand stand at the left of the row
        for (int x = body.x + (2 * GUI_PANE_ROW); x < (body.x + body.width); x += 1)
        {
            // the rows of the check are few, and each place is inside the raster and thus not negative
            const unsigned int place =
                ((unsigned int)(body.y + ((int)at * GUI_PANE_ROW) + y) * s_check.raster.width) + (unsigned int)x;
            count += (s_check.raster.pixels[place] == s_check.palette->text) ? 1u : 0u;
        }
    }
    return count;
}

// One instance at most is the default parent, and its name is bold. It stays the default parent below a new parent and
// in the state of the Scene
static void adopter_checked(void)
{
    static char s_state[4096];
    chosen(LOOSE);
    const unsigned int plain = name_pixels(row_of(BODY));
    chosen(BODY);
    cli_check((adopter() == REDDO2D_NONE) && offered("set-as-default-parent") && !offered("clear-default-parent"),
              "a game begins with no default parent");
    cli_check(commanded("set-as-default-parent") && (adopter() == BODY) && !offered("set-as-default-parent") &&
                  offered("clear-default-parent") && view_is(s_game),
              "Set as Default Parent takes the selection, and the text stays");
    chosen(LOOSE);
    cli_check(name_pixels(row_of(BODY)) > plain, "the name of the default parent is bold");
    cli_check(!offered("clear-default-parent") && commanded("set-as-default-parent") && (adopter() == LOOSE),
              "a second default parent takes the place of the first");
    cli_check(name_pixels(row_of(BODY)) == plain, "and the name of the first is plain again");
    row_dragged(row_of(LOOSE), row_of(BODY), ROW_MIDDLE);
    cli_check(adopter() == RIGHT, "the default parent stays so below a new parent");
    cli_check(undone() && (adopter() == LOOSE), "and after an undo");
    VerbaLinea line = mmgr_line_over(s_state, sizeof(s_state));
    cli_check(EMBED_CALL(r2d_scene_state.written, R2dSceneStateCfg, .out = &line) != 0, "the Scene has a state");
    // the text of the state is a few hundred bytes
    const unsigned int length = (unsigned int)mmgr_line_finish(&line);
    chosen(LOOSE);
    cli_check(commanded("clear-default-parent") && (adopter() == REDDO2D_NONE), "Clear Default Parent leaves none");
    cli_check(EMBED_CALL(r2d_scene_state.read, R2dSceneStateCfg, .text = s_state, .length = length) &&
                  (adopter() == LOOSE),
              "the state of the Scene gives it back");
    chosen(0u);
    EMBED_CALL(r2d_game_play.played, R2dGameEditorCfg, .key = s_check.key);
    stepped();
    cli_check(!offered("set-as-default-parent"), "a play has no command of the default parent");
    EMBED_CALL(r2d_game_play.played, R2dGameEditorCfg, .key = s_check.key);
    stepped();
    cli_check(adopter() == LOOSE, "and the default parent stays after a play");
}

// A new instance goes below the default parent, at the middle of the Scene as with none
static void adopted_checked(void)
{
    chosen(LOOSE);
    (void)commanded("clear-default-parent");
    cli_check(commanded("create-empty") && view_holds("\ninstance game_object 160 90"),
              "with no default parent a new instance stands at the top");
    const R2dGameEditorHandle before = handle_read(6u);
    cli_check(undone(), "one undo takes it back");
    chosen(LEFT);
    (void)commanded("set-as-default-parent");
    chosen(LOOSE);
    cli_check(commanded("create-empty") && picked(6u) && view_holds("\ninstance game_object -15 30 parent left") &&
                  (adopter() == LEFT),
              "Create Empty puts the new instance below the default parent");
    const R2dGameEditorHandle after = handle_read(6u);
    cli_check((after.x == before.x) && (after.y == before.y) && undone(),
              "it stands in the room as it does with no default parent");
    cli_check(commanded("spot-light-2d") && view_holds("\ninstance spot_light_2d -15 30 parent left") && undone(),
              "a new light goes there too");
    cli_check(commanded("global-light-2d") && !view_holds("instance global_light_2d") && undone(),
              "a global light has no instance and no parent");
    chosen(BODY);
    cli_check(commanded("create-empty-child") && view_holds("\ninstance game_object 0 0 parent body") && undone(),
              "Create Empty Child keeps the selection as the parent");
    chosen(LOOSE);
    cli_check(commanded("create-empty-parent") && (adopter() == LEFT) &&
                  view_holds("instance game_object 120 60 name game_object\n") && undone(),
              "Create Empty Parent keeps the place of the selection");
    chosen(POST);
    cli_check(commanded("set-as-default-parent") && commanded("create-empty") && (adopter() == POST) &&
                  view_holds("instance post 200 40 name post\n") &&
                  view_holds("\ninstance game_object -40 50 parent post") && undone(),
              "a default parent with no name gets one, and one undo takes both back");
    chosen(POST);
    (void)commanded("set-as-default-parent");
    (void)commanded("clear-default-parent");
}

// whether the instance `index` has a closed row with its eye off, and the instance after it has its hand off
static int stated(unsigned int index)
{
    R2dGameTreeRow row = {0};
    return EMBED_CALL(r2d_game_tree.row, R2dGameTreeCfg, .at = row_of(index), .row_out = &row) && (row.closed == 1u) &&
           (row.hidden == 1u) && EMBED_CALL(r2d_game_tree.barred, R2dGameTreeCfg, .index = index + 1u);
}

// whether the Scene does not show the instance `index`
static int unseen(unsigned int index)
{
    return EMBED_CALL(r2d_game_tree.unseen, R2dGameTreeCfg, .index = index);
}

// the arrow and the eye of the row of the instance `index` and the hand of the instance under it in their other state
static void states_turned(unsigned int index)
{
    EMBED_CALL(r2d_game_tree.eyed, R2dGameTreeCfg, .at = row_of(index));
    EMBED_CALL(r2d_game_tree.turned, R2dGameTreeCfg, .at = row_of(index));
}

// A row keeps its arrow, its eye and its hand below a new parent. An instance with no name keeps them too
static void states_checked(void)
{
    EMBED_CALL(r2d_game_tree.handed, R2dGameTreeCfg, .at = row_of(HAND));
    states_turned(LEFT);
    row_dragged(row_of(LEFT), row_of(LOOSE), ROW_FOOT);
    cli_check(!view_is(s_game) && stated(4u), "a row that moves keeps its arrow, its eye and its hand, as do its rows");
    row_dragged(row_of(4u), row_of(1u), ROW_MIDDLE);
    R2dGameTreeRow row = {0};
    (void)EMBED_CALL(r2d_game_tree.row, R2dGameTreeCfg, .at = row_of(1u), .row_out = &row);
    cli_check((row.hidden == 0u) && (row.off == 0u), "a parent that gets a name takes no state of another row");
    cli_check(!undone() && undone() && EMBED_CALL(r2d_game_tree.barred, R2dGameTreeCfg, .index = HAND),
              "an undo leaves the states too");
    states_turned(LEFT);
    EMBED_CALL(r2d_game_tree.handed, R2dGameTreeCfg, .at = row_of(HAND));
    // an instance with no name gets one as a parent, and a second one of its object has none
    cli_check(!unseen(POST), "each eye is on again");
    EMBED_CALL(r2d_game_tree.eyed, R2dGameTreeCfg, .at = row_of(POST));
    row_dragged(row_of(LOOSE), row_of(POST), ROW_MIDDLE);
    cli_check(unseen(POST) && !unseen(POST + 1u) && !unseen(BODY),
              "an instance that gets a name as a parent keeps its eye");
    cli_check(undone() && !unseen(LOOSE), "and no other instance takes it");
    EMBED_CALL(r2d_game_tree.eyed, R2dGameTreeCfg, .at = REDDO2D_NONE);
    chosen(HAND);
    EMBED_CALL(r2d_game_tree.eyed, R2dGameTreeCfg, .at = row_of(HAND));
    cli_check(commanded("create-empty-parent") && unseen(HAND + 1u) && !unseen(HAND),
              "the eye of an instance goes with it below a new parent");
    chosen(HAND + 1u);
    cli_check(commanded("create-empty-child") && unseen(HAND + 1u) && !unseen(HAND) && !unseen(RIGHT + 2u),
              "and it stays after the instance gets a name for a new child");
    cli_check(!undone() && undone(), "each command is one step of the undo");
    EMBED_CALL(r2d_game_tree.eyed, R2dGameTreeCfg, .at = row_of(HAND));
}

// the pixels with the color of a place in the two lines from the line `down` of the row `at`, in the drawn Hierarchy
static unsigned int placed_pixels(unsigned int at, int down)
{
    const Rect body = tree_body();
    unsigned int count = 0u;
    for (int y = 0; y < 2; y += 1)
    {
        for (int x = body.x; x < (body.x + body.width); x += 1)
        {
            // the rows of the check are few, and each place is inside the raster and thus not negative
            const unsigned int line = (unsigned int)(body.y + ((int)at * GUI_PANE_ROW) + down + y);
            const unsigned int place = (line * s_check.raster.width) + (unsigned int)x;
            count += (s_check.raster.pixels[place] == s_check.palette->signal) ? 1u : 0u;
        }
    }
    return count;
}

// whether a drag at the place `down` of the row `at` shows a line at its top where `top` is 1, and at its foot where
// `foot` is 1
static int place_shows(unsigned int at, int down, int top, int foot)
{
    const WorkCfg move = row_event(at, down);
    (void)window_work.moved(&move);
    EMBED_CALL(window_work.draw, WorkCfg, .work_read = &s_check.work, .frame = &s_check.frame,
               .raster = &s_check.raster, .glyphs = &s_check.glyphs, .icons = &s_icons, .palette = s_check.palette);
    // the width of the body is not negative, and the mark is two lines high
    const unsigned int wide = 2u * (unsigned int)tree_body().width;
    return ((placed_pixels(at, 0) == wide) == (top != 0)) &&
           ((placed_pixels(at, GUI_PANE_ROW - 2) == wide) == (foot != 0));
}

// A press that goes a few pixels is no drag. A drag shows its place, and it shows none past the Hierarchy
static void pressed_checked(void)
{
    const WorkCfg press = row_event(row_of(RIGHT), ROW_TOP);
    const WorkCfg near = row_event(row_of(RIGHT) - 1u, ROW_FOOT);
    (void)window_work.press(&press);
    (void)window_work.moved(&near);
    window_work.released(&near);
    stepped();
    cli_check(view_is(s_game), "a press that goes a few pixels over the edge of a row changes nothing");
    const WorkCfg again = row_event(row_of(RIGHT), ROW_TOP);
    (void)window_work.press(&again);
    cli_check(place_shows(row_of(BODY), ROW_TOP, 1, 0), "a drag at the top of a row shows a line there");
    cli_check(place_shows(row_of(BODY), ROW_FOOT, 0, 1), "a drag at the foot of a row shows a line there");
    cli_check(place_shows(row_of(LEFT), ROW_MIDDLE, 1, 1), "a drag on a row shows a line round it");
    cli_check(place_shows(row_of(BODY), ROW_MIDDLE, 0, 0), "a drag onto the parent of the last child shows none");
    (void)window_work.moved(&near);
    window_work.released(&near);
    stepped();
    cli_check(!view_is(s_game) && undone(), "a drag that comes back near its press stays a drag");
    const WorkCfg last = row_event(row_of(RIGHT), ROW_TOP);
    (void)window_work.press(&last);
    WorkCfg past = row_event(row_of(BODY), ROW_TOP);
    (void)window_work.moved(&past);
    past.x = tree_body().x + tree_body().width + 40;
    (void)window_work.moved(&past);
    window_work.released(&past);
    stepped();
    cli_check(view_is(s_game), "a drag that ends past the Hierarchy changes nothing");
    cli_check(
        !r2d_game_nest.takes(&(R2dGameNestCfg){.from = row_of(LEFT), .to = row_of(HAND), .side = R2D_GAME_NEST_ONTO}),
        "an instance has no place below itself");
    EMBED_CALL(r2d_game_tree.eyed, R2dGameTreeCfg, .at = row_of(LEFT));
    row_dragged(row_of(RIGHT), row_of(LEFT), ROW_TOP);
    cli_check(unseen(LEFT + 1u) && !unseen(LEFT) && undone(), "the instance after the new place keeps its eye");
    EMBED_CALL(r2d_game_tree.eyed, R2dGameTreeCfg, .at = row_of(LEFT));
}

// the light that the instance `index` carries, as the row under that of the instance
static R2dGameTreeRow carried_row(unsigned int index)
{
    R2dGameTreeRow row = {0};
    (void)EMBED_CALL(r2d_game_tree.row, R2dGameTreeCfg, .at = row_of(index) + 1u, .row_out = &row);
    return row;
}

// the rows of the lights, the numbers of the names and the states, in the second game
static void more_checked(void)
{
    row_dragged(row_of(FIRST), row_of(PLAIN), ROW_MIDDLE);
    cli_check(view_holds("\ninstance post 60 10 name post_4\ninstance post -50 0 name post parent post_4\n") &&
                  undone(),
              "a new name takes the number past the greatest one");
    // the row 1 is that of the light with no object
    row_dragged(row_of(PLAIN), 1u, ROW_MIDDLE);
    cli_check(picked(FIRST) && view_holds("light torch\ninstance post 60 10\ninstance post 10 10 name post\n") &&
                  undone(),
              "a drag onto a light with no object puts the instance before the others");
    row_dragged(row_of(PLAIN), row_of(LAMP) + 1u, ROW_MIDDLE);
    cli_check(view_holds("image_angle 10\ninstance post 0 20 parent lamp image_angle -90\n") && undone(),
              "a drag onto the light of an instance makes the last child of that instance");
    row_dragged(row_of(PLAIN), row_of(LAMP) + 1u, ROW_FOOT);
    cli_check(picked(INNER) && view_holds("\ninstance post 0 20 parent lamp image_angle -90\ninstance lantern 5") &&
                  undone(),
              "a drag to the foot of that light makes the first child");
    EMBED_CALL(r2d_game_tree.turned, R2dGameTreeCfg, .at = row_of(LAMP));
    row_dragged(row_of(FIRST), row_of(LAMP), ROW_FOOT);
    cli_check(view_holds("image_angle 10\ninstance post 10 10 name post\ninstance post 60 10\n") && undone(),
              "a drag to the foot of a closed row puts the instance after it");
    EMBED_CALL(r2d_game_tree.turned, R2dGameTreeCfg, .at = row_of(LAMP));
    EMBED_CALL(r2d_game_tree.eyed, R2dGameTreeCfg, .at = row_of(INNER) + 1u);
    row_dragged(row_of(INNER), 12u, ROW_TOP);
    cli_check(view_holds("\ninstance post 60 10\ninstance lantern 40 5 image_angle 100\n"),
              "a line with its parent before its turn loses the one and changes the other");
    cli_check((carried_row(PLAIN).hidden == 1u) && (carried_row(LAMP).hidden == 0u) && undone(),
              "the light of an instance keeps its eye with it");
    cli_check(carried_row(INNER).hidden == 1u, "and after an undo");
    EMBED_CALL(r2d_game_tree.eyed, R2dGameTreeCfg, .at = row_of(INNER) + 1u);
}

// An isolation goes on over a move, and its end gives each eye the state from before it
static void isolated_checked(void)
{
    EMBED_CALL(r2d_game_tree.eyed, R2dGameTreeCfg, .at = row_of(THIRD));
    chosen(LAMP);
    cli_check(EMBED_CALL(r2d_game_tree.isolated, R2dGameTreeCfg, .at = 0u) && unseen(FIRST) && !unseen(LAMP),
              "an isolation shows the selection alone");
    row_dragged(row_of(FIRST), row_of(PLAIN), ROW_FOOT);
    cli_check(unseen(PLAIN) && !unseen(LAMP - 1u), "the isolation goes on after a move");
    cli_check(EMBED_CALL(r2d_game_tree.isolated, R2dGameTreeCfg, .at = 0u) && unseen(THIRD - 1u) && !unseen(PLAIN) &&
                  !unseen(THIRD),
              "its end gives each instance the eye from before it");
    cli_check(undone(), "one undo takes the move back");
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
        !EMBED_CALL(window_glyphs.init, GlyphsCfg, .glyphs = &s_check.glyphs, .faces = &g_gui_faces, .err_msg = &why))
    {
        (void)mmgr_line_finish(&why);
        cli_check(0, error_text);
        return cli_on_check();
    }
    EMBED_CALL(frame_scale.layout, FrameScaleCfg, .frame = &s_check.frame, .width = 1440u, .height = 920u,
               .scale = 100);
    cli_check_folder("game_nest_tree", s_root);
    char room[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "room", .joined = room);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = room);
    file_written("room/nest.game", s_game);
    file_written("room/more.game", s_more);
    file_written("room/dot.skeleton", s_skeleton);
    EMBED_CALL(window_icons.init, IconsCfg, .icons = &s_icons);
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &s_check.raster, .width = 1440u, .height = 920u),
              "the raster has its pixels");
    s_check.palette = EMBED_CALL(palette_scheme.palette, PaletteCfg, .scheme = SCHEME_DARK);
    // the game with lights needs the greater cells, and thus it comes first
    s_shown = s_more;
    game_opened("room/more.game");
    EMBED_CALL(window_work.init, WorkCfg, .work = &s_check.work);
    EMBED_CALL(window_work.open, WorkCfg, .work = &s_check.work, .table = &r2d_gameview_table, .frame = &s_check.frame);
    g_r2d.game = 1;
    more_checked();
    isolated_checked();
    s_shown = s_game;
    game_opened("room/nest.game");
    pressed_checked();
    onto_checked();
    named_checked();
    between_checked();
    siblings_checked();
    created_checked();
    adopter_checked();
    adopted_checked();
    states_checked();
    EMBED_CALL(r2d_game_editor.closed, R2dGameEditorCfg, .key = s_check.key);
    return cli_on_check();
}
