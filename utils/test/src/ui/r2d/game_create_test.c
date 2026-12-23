// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_create_test.c: the commands of the menus GameObject and Component, on a tree of its own. Each command runs as
// the menu runs it, and the check reads the lines that it writes into the text. The game reads that text with no
// refusal, the new row is the selection, and one undo gives the text before back.
//
// A command has no use where its component is on the object, or where the selection is no instance
#include "../../../../../includes/editor/view.h"
#include "../../../../../includes/window/block.h"
#include "../../../../../ui/r2d/game/game_editor.h"
#include "../../../../../ui/r2d/game/game_tree.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/view/gameview.h"
#include "../../../../../ui/r2d/view/viewpanels.h"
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

// the parts that each step of the check takes: the host of the view, its frame, its glyphs and the key of the game
typedef struct
{
    Work work;
    WindowFrame frame;
    Glyphs glyphs;
    char key[NAME_MAX_LEN];
    int place;
} TreeCheck;

static TreeCheck s_check;
static char s_root[PATH_MAX_LEN];

// One light with the first blend style, and two instances. The hero has a sprite, and the marker has none
static const char s_game[] = "game tree\n"
                             "view 32 24\n"
                             "atlas dot dot.skeleton\n"
                             "map one one.tmx\n"
                             "light sun global\n"
                             "object hero sprite_index dot.dot.move\n"
                             "object marker shadow_caster none depth 1\n"
                             "instance hero 8 12\n"
                             "instance marker 24 12\n";

// a map of 2 by 2 tiles
static const char s_map[] =
    "<map orientation=\"orthogonal\" width=\"2\" height=\"2\" tilewidth=\"16\" tileheight=\"16\">\n"
    " <layer name=\"ground\" offsetx=\"4\" width=\"2\" height=\"2\"><data encoding=\"csv\">0,0,0,0</data></layer>\n"
    "</map>\n";

// a game whose view gets half of its size as the world begins
static const char s_sized[] = "game sized\n"
                              "view 32 24\n"
                              "object marker\n"
                              "create view.size.set(px 16 12)\n"
                              "instance marker 4 4\n";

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
static void file_written(const char *relative, const char *text)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = relative, .joined = path);
    cli_check(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path, .bytes = text,
                         .size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = 1ULL << 20u})),
              relative);
}

// the editor stepped. 1 where the frame or the refusal changed
static int editor_stepped(void)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "room/tree.game", .joined = path);
    return EMBED_CALL(r2d_game_editor.step, R2dGameEditorCfg, .key = s_check.key, .path = path);
}

// the body of the panel `panel` of the game view
static Rect panel_body(unsigned int panel)
{
    const WorkCfg work = {.frame = &s_check.frame, .rect = s_check.frame.editor};
    R2dViewPanels laid;
    EMBED_CALL(r2d_view_panels.laid, R2dViewPanelsCfg, .work = &work, .laid_out = &laid, .shows = R2D_GAMEVIEW_PANELS);
    return laid.body[panel];
}

// what the editor shows for the room of the Scene
static R2dGameEditorShown shown_read(void)
{
    R2dGameEditorShown shown;
    const WorkCfg work = {.frame = &s_check.frame, .rect = s_check.frame.editor};
    (void)gameview_laid(&work, &shown);
    return shown;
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

// whether the text of the view `key` holds `lines`. The text clears first. Thus no text of an earlier read stays past
// the end of this one
static int view_holds(const char *key, const char *lines)
{
    char text[4096];
    memor.set(&(MemoriaCfg){.dst = text, .val = 0, .bytes = sizeof(text)});
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = text_copied, .context = text);
    const size_t length = cellul.len(&(CatenaFinitaCfg){.src = lines, .cap = sizeof(text)});
    return cellul.has(&(CatenaFinitaCfg){
        .src = text, .cap = sizeof(text), .other = lines, .other_cap = length + 1u, .other_len = length});
}

// one undo in the view of the game, then the step that reads it. 1 where the text is the text of the check again
static int undone(void)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const ViewInput undo = {.type = EDITOR_VIEW_KEY, .name = "undo"};
    char text[4096];
    memor.set(&(MemoriaCfg){.dst = text, .val = 0, .bytes = sizeof(text)});
    const int taken =
        EMBED_CALL(view_input_table.input, ViewInputCfg, .key = s_check.key, .input = &undo, .err_msg = &err_msg) &&
        editor_stepped();
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = s_check.key, .each = text_copied, .context = text);
    return taken && cellul.eq(&(CatenaFinitaCfg){.src = text, .other = s_game, .cap = sizeof(text)});
}

// whether the command `name` has a use now
static int offered(const char *name)
{
    return !EMBED_CALL(r2d_game_selection.barred, R2dGameEditorCfg, .name = name);
}

// The command `name` run as the menu runs it, then the step that reads its text. 1 where the text holds `lines`, and
// the game reads it with no refusal
static int created(const char *name, const char *lines)
{
    return offered(name) && (EMBED_CALL(r2d_command_run, R2dCfg, .r2d = &g_r2d, .text = name) == 1) &&
           editor_stepped() && view_holds(s_check.key, lines) && (shown_read().refusal_length == 0u);
}

// whether the selection is the row of the kind `kind` with the index `index`
static int picked(unsigned int kind, unsigned int index)
{
    R2dGameTreeRow row;
    EMBED_CALL(r2d_game_tree.picked, R2dGameTreeCfg, .row_out = &row);
    return (row.kind == kind) && (row.index == index);
}

// the instance `index` selected through its row of the Hierarchy
static void instance_chosen(unsigned int index)
{
    R2dGameTreeRow row = {.kind = R2D_GAME_TREE_ROOM};
    unsigned int at = 0u;
    while (EMBED_CALL(r2d_game_tree.row, R2dGameTreeCfg, .at = at, .row_out = &row) &&
           ((row.kind != R2D_GAME_TREE_INSTANCE) || (row.index != index)))
    {
        at += 1u;
    }
    cli_check(EMBED_CALL(r2d_game_selection.chosen, R2dGameEditorCfg, .index = at) && (shown_read().selected == index),
              "the row of the instance selects it");
}

// the menu GameObject: each command adds its lines, and the new row is the selection
static void objects_checked(void)
{
    cli_check(created("create-empty", "instance marker 24 12\nobject game_object\ninstance game_object 16 12\n") &&
                  picked(R2D_GAME_TREE_INSTANCE, 2u),
              "Create Empty puts an instance of a new object at the middle of the view and selects it");
    cli_check(created("create-empty", "object game_object_1\ninstance game_object_1 16 12\n") &&
                  picked(R2D_GAME_TREE_INSTANCE, 3u),
              "the next one takes the next free name");
    cli_check(!undone() && undone(), "each command is one step of the undo");
    cli_check(created("spot-light-2d", "\nlight spot_light_2d_light spot\nobject spot_light_2d light "
                                       "spot_light_2d_light\ninstance spot_light_2d 16 12\n") &&
                  picked(R2D_GAME_TREE_INSTANCE, 2u) && undone(),
              "Spot Light 2D puts an instance that carries a new spot");
    cli_check(created("freeform-light-2d", "\nlight freeform_light_2d_light freeform\n") && undone(),
              "Freeform Light 2D adds a freeform light");
    cli_check(created("sprite-light-2d", "\nlight sprite_light_2d_light sprite sprite dot.dot.move\n") && undone(),
              "Sprite Light 2D takes a sprite of the game");
}

// a global light takes a blend style that has none, and four of them leave none
static void globals_checked(void)
{
    cli_check(created("global-light-2d", "\nlight global_light_2d global blend_style 1\nlight sun global\n") &&
                  picked(R2D_GAME_TREE_LIGHT, 0u),
              "Global Light 2D takes the first free blend style and is the selection");
    cli_check(created("global-light-2d", "global blend_style 2\n") && created("global-light-2d", "blend_style 3\n"),
              "the next ones take the next blend styles");
    cli_check(!offered("global-light-2d"), "with each blend style taken, Global Light 2D has no use");
    cli_check(!undone() && !undone() && undone(), "three undos give the text back");
}

// the menu Component: each command adds to the object of the selected instance, which stays the selection
static void components_checked(void)
{
    cli_check(EMBED_CALL(r2d_game_selection.chosen, R2dGameEditorCfg, .index = 0u) && !offered("light-2d") &&
                  !offered("shadow-caster-2d") && !offered("composite-shadow-caster-2d"),
              "with the room selected, no component has a use");
    instance_chosen(0u);
    cli_check(
        created("light-2d", "\nlight hero_light spot\nobject hero sprite_index dot.dot.move light hero_light\n") &&
            picked(R2D_GAME_TREE_INSTANCE, 0u) && !offered("light-2d"),
        "Light 2D adds a spot to the object, and an object has one light");
    cli_check(undone(), "one undo takes back the light and its key");
    cli_check(!offered("composite-shadow-caster-2d"), "with no caster, the composite has no use");
    cli_check(created("shadow-caster-2d", "sprite_index dot.dot.move shadow_caster sprite_renderer\n") &&
                  !offered("shadow-caster-2d"),
              "Shadow Caster 2D takes the shape of the sprite");
    cli_check(created("composite-shadow-caster-2d", "shadow_caster sprite_renderer composite 1\n") &&
                  !offered("composite-shadow-caster-2d"),
              "Composite Shadow Caster 2D gives the object a group");
    cli_check(!undone() && undone(), "two undos take back the caster and its group");
    instance_chosen(1u);
    cli_check(created("shadow-caster-2d", "object marker shadow_caster shape_editor depth 1\n"
                                          "caster_point marker -50 -50\ncaster_point marker 50 -50\n"
                                          "caster_point marker 50 50\ncaster_point marker -50 50\n") &&
                  undone(),
              "a caster with no sprite takes the corners of a square, and one undo takes them back");
}

// A new instance goes to the middle of the view of the world while the Scene has no camera. The view of this game is
// smaller than the one that its head names
static void sized_checked(void)
{
    char why_text[ERR_MSG_MAX_LEN];
    VerbaLinea why = {why_text, sizeof(why_text), 0ULL};
    file_written("room/sized.game", s_sized);
    const int place = view_file_open(s_root, "room/sized.game", 40u, 120u, NULL, &why);
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "room/sized.game", .joined = path);
    // the place of the view is not negative, as checked
    cli_check((place >= 0) && editor_view_key(&(ViewAtCfg){.at = (unsigned int)place, .key_out = s_check.key}) &&
                  EMBED_CALL(r2d_game_editor.opened, R2dGameEditorCfg, .key = s_check.key) &&
                  EMBED_CALL(r2d_game_editor.step, R2dGameEditorCfg, .key = s_check.key, .path = path),
              "the game with the smaller view opens");
    cli_check((EMBED_CALL(r2d_command_run, R2dCfg, .r2d = &g_r2d, .text = "create-empty") == 1) &&
                  view_holds(s_check.key, "instance game_object 8 6\n"),
              "with no camera, a new instance goes to the middle of the view that the world has");
    EMBED_CALL(r2d_game_editor.closed, R2dGameEditorCfg, .key = s_check.key);
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check(EMBED_CALL(window_block_size.init, BlockSizeCfg, .pages = &g_gui_pages, .width = CLI_CHECK_MONITOR_WIDTH,
                         .height = CLI_CHECK_MONITOR_HEIGHT),
              "the block is reserved for the monitor");
    char error_text[1024];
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
    cli_check_folder("game_tree_tree", s_root);
    char room[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "room", .joined = room);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = room);
    file_written("room/tree.game", s_game);
    file_written("room/one.tmx", s_map);
    file_written("room/dot.skeleton", s_skeleton);
    s_check.place = view_file_open(s_root, "room/tree.game", 40u, 120u, NULL, &why);
    // the place of the view is not negative, as checked
    cli_check((s_check.place >= 0) &&
                  editor_view_key(&(ViewAtCfg){.at = (unsigned int)s_check.place, .key_out = s_check.key}),
              "the view of the game opens");
    cli_check(EMBED_CALL(r2d_game_editor.opened, R2dGameEditorCfg, .key = s_check.key) && editor_stepped(),
              "the editor opens and reads the game");
    // the bytes of a refusal have no end mark, and so its length goes with them
    cli_check_text(shown_read().refusal, shown_read().refusal_length, "", "the read gives no refusal");
    EMBED_CALL(window_work.init, WorkCfg, .work = &s_check.work);
    EMBED_CALL(window_work.open, WorkCfg, .work = &s_check.work, .table = &r2d_gameview_table, .frame = &s_check.frame);
    g_r2d.game = 1;
    objects_checked();
    globals_checked();
    components_checked();
    cli_check(EMBED_CALL(r2d_game_selection.created, R2dGameEditorCfg, .name = "undo") == R2D_GAME_EDITOR_PASSED,
              "another command passes on");
    EMBED_CALL(r2d_game_editor.closed, R2dGameEditorCfg, .key = s_check.key);
    sized_checked();
    cli_check(!offered("create-empty"), "with no game, no command has a use");
    cli_check(mmgr_owner_in_use(g_game_editor_owner) == 0u, "a close gives each cell back");
    return cli_on_check();
}
