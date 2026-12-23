// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_copy_test.c: Cut, Copy, Paste, Duplicate and Delete of an instance in the game editor of r2d, on a tree of its
// own. Each of them takes the instances below the selection too. A name that the game has gets a number. A paste keeps
// the place in the room or the values of the line, as its command names it. Each write is one step of the undo
#include "../../../../../includes/editor/view.h"
#include "../../../../../includes/window/block.h"
#include "../../../../../ui/r2d/game/game_editor.h"
#include "../../../../../ui/r2d/game/game_tree.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/view/gameview.h"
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

// the second game of the check, which has another object
static const char s_other[] = "game other\n"
                              "view 320 180\n"
                              "atlas dot dot.skeleton\n"
                              "object stone sprite_index dot.dot.move\n"
                              "instance stone 20 20 name rock_01";

// the instances of the game, in their order
#define BODY 0u
#define LEFT 1u
#define POST 2u
#define HAND 3u
#define LOOSE 4u
#define RIGHT 5u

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

// whether the text of the view is that of the check with `added` after it
static int view_adds(const char *added)
{
    char text[4096];
    VerbaLinea line = mmgr_line_over(text, sizeof(text));
    mmgr_line_put(&line, s_shown);
    mmgr_line_put(&line, added);
    return (mmgr_line_finish(&line) != 0ULL) && view_is(text);
}

// whether the selection is the room
static int room_picked(void)
{
    R2dGameTreeRow row;
    EMBED_CALL(r2d_game_tree.picked, R2dGameTreeCfg, .row_out = &row);
    return row.kind == R2D_GAME_TREE_ROOM;
}

// The commands have a use for a selected instance alone, and a paste needs a copy first
static void offered_checked(void)
{
    chosen(LEFT);
    cli_check(offered("cut") && offered("copy") && offered("duplicate") && offered("delete"),
              "an instance can be copied and deleted");
    cli_check(!offered("paste") && !offered("paste-as-child-world") && !offered("paste-as-child-local"),
              "no paste comes before a copy");
    (void)EMBED_CALL(r2d_game_selection.chosen, R2dGameEditorCfg, .index = 0u);
    cli_check(room_picked() && !offered("cut") && !offered("copy") && !offered("duplicate") && !offered("delete"),
              "the room has none of these commands");
}

// A duplicate stands in the same place below the same parent, after its last child, with new names
static void duplicated_checked(void)
{
    chosen(LEFT);
    const R2dGameEditorHandle before = handle_read(LEFT);
    cli_check(commanded("duplicate") && picked(6u) &&
                  view_adds("\ninstance limb.arm 10 0 name left_1 parent body\n"
                            "instance limb.arm 2 0 parent left_1 image_alpha 0.5"),
              "a duplicate takes the instance below it too, and its name gets a number");
    const R2dGameEditorHandle after = handle_read(6u);
    cli_check((after.x == before.x) && (after.y == before.y), "it stands on the first one");
    cli_check(commanded("duplicate") && picked(8u) &&
                  view_holds("\ninstance limb.arm 10 0 name left_2 parent body\n") &&
                  view_holds("\ninstance limb.arm 2 0 parent left_2 image_alpha 0.5"),
              "a duplicate of the duplicate gets the next number");
    cli_check(!undone() && undone(), "each duplicate is one step of the undo");
    chosen(HAND);
    cli_check(commanded("duplicate") && view_adds("\ninstance limb.arm 2 0 parent left image_alpha 0.5") && undone(),
              "an instance with no name gets none");
    cli_check(!offered("paste"), "a duplicate leaves the clipboard empty");
}

// A copy goes below the parent of the selection, or below the selection
static void pasted_checked(void)
{
    chosen(LEFT);
    cli_check(commanded("copy") && view_is(s_game) && picked(LEFT), "a copy changes no text and no selection");
    chosen(LOOSE);
    cli_check(commanded("paste") && picked(6u) &&
                  view_adds("\ninstance limb.arm 100 60 name left_1 image_xscale 2 image_yscale 2 image_angle 90\n"
                            "instance limb.arm 2 0 parent left_1 image_alpha 0.5"),
              "a paste beside an instance at the top keeps the place in the room");
    cli_check(commanded("paste") && view_holds(" name left_2 image_xscale 2") && !undone() && undone(),
              "a second paste gets the next number");
    chosen(RIGHT);
    cli_check(commanded("paste") && view_holds("\ninstance limb.arm 10 0 name left_1 parent body\n") && undone(),
              "a paste beside a child goes below the same parent");
    (void)EMBED_CALL(r2d_game_selection.chosen, R2dGameEditorCfg, .index = 0u);
    cli_check(room_picked() && offered("paste") && !offered("paste-as-child-local") && commanded("paste") &&
                  view_holds("\ninstance limb.arm 100 60 name left_1 image_xscale 2") && undone(),
              "with the room selected, a paste goes to the top");
    chosen(POST);
    cli_check(commanded("paste-as-child-local") && picked(6u) && view_holds("instance post 200 40 name post\n") &&
                  view_holds("\ninstance limb.arm 10 0 name left_1 parent post\ninstance limb.arm 2 0 parent left_1 "
                             "image_alpha 0.5") &&
                  undone(),
              "a paste as a child can keep the values of the line, and the parent gets a name");
    chosen(POST);
    cli_check(commanded("paste-as-child-world") &&
                  view_holds("\ninstance limb.arm -100 20 name left_1 parent post image_xscale 2 image_yscale 2 "
                             "image_angle 90\n") &&
                  undone(),
              "or it keeps the place in the room");
    chosen(POST);
    cli_check(commanded("paste-as-child-local"), "the parent has the name post now");
    chosen(POST);
    cli_check(commanded("copy") && undone() && view_holds("instance post 200 40\n"), "a copy has it, and the game not");
    chosen(POST);
    cli_check(commanded("paste-as-child-local") && view_holds("instance post 200 40 name post\n") &&
                  view_holds("\ninstance post 200 40 name post_1 parent post\n") && undone(),
              "a pasted instance does not take the new name of its parent");
    chosen(RIGHT);
    cli_check(commanded("copy"), "a second copy takes the place of the first");
    chosen(LOOSE);
    cli_check(commanded("paste-as-child-local") &&
                  view_adds("\ninstance limb.arm 5 5 parent loose name \"right arm_1\"") && undone(),
              "a name with a blank keeps its quotes");
}

// A delete takes the lines of the instance and of those below it, and each other statement stays
static void deleted_checked(void)
{
    EMBED_CALL(r2d_game_tree.eyed, R2dGameTreeCfg, .at = row_of(LOOSE));
    chosen(LEFT);
    cli_check(commanded("delete") && room_picked() &&
                  view_is(HEAD "instance post 100 80 name body image_angle 90 image_xscale 2 image_yscale 2\n"
                               "instance post 200 40\n"
                               "variable post age 3\n"
                               "instance limb.arm 120 60 name loose\n"
                               "instance limb.arm 5 5 parent body name \"right arm\""),
              "a delete takes the instance below it too, and the room is the selection");
    cli_check(EMBED_CALL(r2d_game_tree.unseen, R2dGameTreeCfg, .index = 2u) &&
                  !EMBED_CALL(r2d_game_tree.unseen, R2dGameTreeCfg, .index = 3u),
              "each other instance keeps its eye");
    cli_check(undone() && EMBED_CALL(r2d_game_tree.unseen, R2dGameTreeCfg, .index = LOOSE), "one undo gives them back");
    EMBED_CALL(r2d_game_tree.eyed, R2dGameTreeCfg, .at = row_of(LOOSE));
    chosen(RIGHT);
    cli_check(commanded("delete") && view_holds("instance limb.arm 120 60 name loose\n") && !view_holds("right arm") &&
                  undone(),
              "the last line of the file can go");
    chosen(BODY);
    cli_check(commanded("delete") &&
                  view_is(HEAD "instance post 200 40\nvariable post age 3\ninstance limb.arm 120 60 name loose\n") &&
                  undone(),
              "a delete goes down each level of the tree");
}

// A cut takes the instances out of the text, and a paste gives them their names back
static void cut_checked(void)
{
    chosen(LEFT);
    cli_check(commanded("cut") && !view_holds("name left") && room_picked(), "a cut takes the instance out");
    chosen(2u);
    cli_check(commanded("paste") && picked(4u) &&
                  view_holds("\ninstance limb.arm 100 60 name left image_xscale 2 image_yscale 2 image_angle 90\n"
                             "instance limb.arm 2 0 parent left image_alpha 0.5"),
              "a paste after a cut keeps the name");
    cli_check(!undone() && undone(), "the cut and the paste are two steps of the undo");
}

// A play has none of the commands, and a game with no such object takes no paste
static void refused_checked(void)
{
    EMBED_CALL(r2d_game_play.played, R2dGameEditorCfg, .key = s_check.key);
    stepped();
    cli_check(!offered("paste") && !offered("delete"), "a play has no copy and no delete");
    EMBED_CALL(r2d_game_play.played, R2dGameEditorCfg, .key = s_check.key);
    stepped();
    s_shown = s_other;
    game_opened("room/other.game");
    chosen(0u);
    cli_check(offered("paste") && !commanded("paste") && view_is(s_other), "a game with no such object keeps its text");
    cli_check(commanded("copy") && commanded("paste-as-child-local") &&
                  view_adds("\ninstance stone 20 20 name rock_01_1 parent rock_01") && undone(),
              "an instance can go below itself as a copy, and a number after a 0 is no number of a name");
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
    cli_check_folder("game_copy_tree", s_root);
    char room[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "room", .joined = room);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = room);
    file_written("room/nest.game", s_game);
    file_written("room/other.game", s_other);
    file_written("room/dot.skeleton", s_skeleton);
    game_opened("room/nest.game");
    EMBED_CALL(window_work.init, WorkCfg, .work = &s_check.work);
    EMBED_CALL(window_work.open, WorkCfg, .work = &s_check.work, .table = &r2d_gameview_table, .frame = &s_check.frame);
    g_r2d.game = 1;
    offered_checked();
    duplicated_checked();
    pasted_checked();
    deleted_checked();
    cut_checked();
    refused_checked();
    EMBED_CALL(r2d_game_editor.closed, R2dGameEditorCfg, .key = s_check.key);
    return cli_on_check();
}
