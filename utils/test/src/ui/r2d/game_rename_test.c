// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_rename_test.c: Rename of an instance in the game editor of r2d, on a tree of its own. The command opens the
// field of the name, and the row of the Hierarchy shows it. The write changes the `parent` of each child too, as one
// step of the undo. A name that another instance has is a refusal, and the text stays
#include "../../../../../includes/editor/view.h"
#include "../../../../../includes/window/block.h"
#include "../../../../../includes/window/icons.h"
#include "../../../../../ui/gui/src/pane.h"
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

// the instances of the game, in their order
#define BODY 0u
#define LEFT 1u
#define POST 2u
#define FINGER 3u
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

// the head of the text of the check, before its instances
#define HEAD                                                                                                           \
    "game nest\nview 320 180\natlas dot dot.skeleton\nobject post sprite_index dot.dot.move\n"                         \
    "object limb.arm sprite_index dot.dot.move\n"

// the key `name` to the view, as a press of it, and the step after it
static void keyed(const char *name)
{
    (void)EMBED_CALL(window_work.key, WorkCfg, .work = &s_check.work, .frame = &s_check.frame,
                     .glyphs = &s_check.glyphs, .name = name);
    stepped();
}

// Rename of the selection: its field emptied, then `text` typed into it, then Enter
static void renamed(const char *text)
{
    cli_check(commanded("rename"), "Rename opens a field");
    while (shown_read().field_length != 0u)
    {
        keyed("Backspace");
    }
    (void)EMBED_CALL(window_work.text, WorkCfg, .work = &s_check.work, .frame = &s_check.frame,
                     .glyphs = &s_check.glyphs, .text = text,
                     .length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = REDDO2D_CHAIN_BYTES}));
    keyed("Enter");
}

// whether the field of a name is open with `text`
static int field_is(const char *text)
{
    const R2dGameEditorShown shown = shown_read();
    return (shown.renaming != 0u) &&
           (cellul.eq(&(CatenaFinitaCfg){.src = shown.field, .other = text, .cap = sizeof(shown.field)}) != 0);
}

// whether no field is open and the game reads
static int settled(void)
{
    const R2dGameEditorShown shown = shown_read();
    return (shown.editing == R2D_GAME_EDITOR_NONE) && (shown.renaming == 0u) && (shown.refusal_length == 0u);
}

// the pixels with the color of the caret in the row `at` of the Hierarchy, after a draw of the view
static unsigned int caret_pixels(unsigned int at)
{
    const WorkCfg work = {.frame = &s_check.frame, .rect = s_check.frame.editor};
    const Rect body = gameview_panels(&work).body[R2D_PANEL_HIERARCHY];
    EMBED_CALL(window_work.draw, WorkCfg, .work_read = &s_check.work, .frame = &s_check.frame,
               .raster = &s_check.raster, .glyphs = &s_check.glyphs, .icons = &s_icons, .palette = s_check.palette);
    unsigned int count = 0u;
    for (int y = 0; y < GUI_PANE_ROW; y += 1)
    {
        for (int x = body.x; x < (body.x + body.width); x += 1)
        {
            // the rows of the check are few, and each place is inside the raster and thus not negative
            const unsigned int place =
                ((unsigned int)(body.y + ((int)at * GUI_PANE_ROW) + y) * s_check.raster.width) + (unsigned int)x;
            count += (s_check.raster.pixels[place] == s_check.palette->caret) ? 1u : 0u;
        }
    }
    return count;
}

// the field of the name in the row of the Hierarchy
static void field_checked(void)
{
    (void)EMBED_CALL(r2d_game_selection.chosen, R2dGameEditorCfg, .index = 0u);
    cli_check(!offered("rename"), "the room has no Rename");
    chosen(LEFT);
    cli_check(offered("rename") && (caret_pixels(row_of(LEFT)) == 0u), "an instance can get a new name");
    cli_check(commanded("rename") && field_is("left"), "Rename opens a field with the name");
    cli_check((caret_pixels(row_of(LEFT)) != 0u) && (caret_pixels(row_of(LOOSE)) == 0u),
              "the row of the instance shows the field");
    keyed("Escape");
    cli_check(settled() && view_is(s_game), "Escape keeps the name");
    cli_check(commanded("rename"), "and the field opens again");
    keyed("Enter");
    cli_check(settled() && view_is(s_game), "Enter with the same name keeps the text");
}

// The new name in the line of the instance and in those of its children
static void renamed_checked(void)
{
    EMBED_CALL(r2d_game_tree.eyed, R2dGameTreeCfg, .at = row_of(LEFT));
    chosen(LEFT);
    renamed("hand");
    cli_check(settled() && view_is(HEAD "instance post 100 80 name body image_angle 90 image_xscale 2 image_yscale 2\n"
                                        "instance limb.arm 10 0 name hand parent body\n"
                                        "instance post 200 40\n"
                                        "variable post age 3\n"
                                        "instance limb.arm 2 0 parent hand image_alpha 0.5\n"
                                        "instance limb.arm 120 60 name loose\n"
                                        "instance limb.arm 5 5 parent body name \"right arm\""),
              "a new name goes to the instance and to the parent of its child");
    cli_check((shown_read().selected == LEFT) && EMBED_CALL(r2d_game_tree.unseen, R2dGameTreeCfg, .index = LEFT),
              "the selection and the eye stay with it");
    cli_check(undone() && settled(), "one undo gives each line back");
    EMBED_CALL(r2d_game_tree.eyed, R2dGameTreeCfg, .at = row_of(LEFT));
    chosen(LEFT);
    renamed("left hand");
    cli_check(settled() && view_holds(" name \"left hand\" parent body\n") &&
                  view_holds(" parent \"left hand\" image_alpha") && undone(),
              "a name with a blank goes in quotes");
    chosen(BODY);
    renamed("trunk");
    cli_check(settled() && view_holds("instance post 100 80 name trunk image_angle") &&
                  view_holds(" name left parent trunk\n") && view_holds("5 5 parent trunk name \"right arm\"") &&
                  undone(),
              "each child gets the new name, and the last line of the file too");
    chosen(POST);
    renamed("post");
    cli_check(settled() && view_holds("instance post 200 40 name post\n") && undone(),
              "an instance with no name can get one");
}

// The names that an instance cannot have
static void refused_checked(void)
{
    chosen(LEFT);
    renamed("loose");
    cli_check((shown_read().field_refusal != NULL) && field_is("loose") && view_is(s_game),
              "a name that another instance has is a refusal, and the field stays");
    keyed("Escape");
    renamed("");
    cli_check((shown_read().field_refusal != NULL) && view_is(s_game), "an instance with a child keeps a name");
    keyed("Escape");
    // with a name on each instance, no other instance has the empty name
    chosen(POST);
    renamed("post");
    const int posted = settled();
    chosen(FINGER);
    renamed("finger");
    const int named = posted && settled();
    chosen(LEFT);
    renamed("");
    cli_check(named && (shown_read().field_refusal != NULL) && view_holds(" name left"),
              "it keeps the name where each other instance has a name too");
    keyed("Escape");
    cli_check(!undone() && undone(), "two undos take the two names back");
    chosen(LOOSE);
    renamed("");
    cli_check(settled() && view_holds("instance limb.arm 120 60\n") && undone(),
              "an instance with no child can lose its name");
    EMBED_CALL(r2d_game_play.played, R2dGameEditorCfg, .key = s_check.key);
    stepped();
    cli_check(!offered("rename"), "a play has no Rename");
    EMBED_CALL(r2d_game_play.played, R2dGameEditorCfg, .key = s_check.key);
    stepped();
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
    EMBED_CALL(window_icons.init, IconsCfg, .icons = &s_icons);
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &s_check.raster, .width = 1440u, .height = 920u),
              "the raster of the view is taken");
    s_check.palette = EMBED_CALL(palette_scheme.palette, PaletteCfg, .scheme = SCHEME_DARK);
    EMBED_CALL(frame_scale.layout, FrameScaleCfg, .frame = &s_check.frame, .width = 1440u, .height = 920u,
               .scale = 100);
    cli_check_folder("game_rename_tree", s_root);
    char room[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "room", .joined = room);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = room);
    file_written("room/nest.game", s_game);
    file_written("room/dot.skeleton", s_skeleton);
    game_opened("room/nest.game");
    EMBED_CALL(window_work.init, WorkCfg, .work = &s_check.work);
    EMBED_CALL(window_work.open, WorkCfg, .work = &s_check.work, .table = &r2d_gameview_table, .frame = &s_check.frame);
    g_r2d.game = 1;
    field_checked();
    renamed_checked();
    refused_checked();
    EMBED_CALL(r2d_game_editor.closed, R2dGameEditorCfg, .key = s_check.key);
    return cli_on_check();
}
