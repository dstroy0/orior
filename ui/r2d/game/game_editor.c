// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_editor.c: the editor of a .game (game_editor.h). One editor is open at a time, on the thread of the window. Its
// runner takes its cells from the owner of the editor, and a close gives each one back.
//
// The shape copies the game of the preview (ui/cli/src/preview/preview_game.c): the refusal, the scale and the draw.
// The read of the text copies the bake of r2d (ui/r2d/r2d_frame.c): the serial of the text tells a change
#include "game_editor.h"
#include "../console.h"
#include "game_align.h"
#include "game_batch.h"
#include "game_body.h"
#include "game_camera.h"
#include "game_copy.h"
#include "game_create.h"
#include "game_frame.h"
#include "game_handle.h"
#include "game_inspector.h"
#include "game_live.h"
#include "game_nest.h"
#include "game_nested.h"
#include "game_options.h"
#include "game_picks.h"
#include "game_play.h"
#include "game_profile.h"
#include "game_region.h"
#include "game_shape.h"
#include "game_snap.h"
#include "game_state.h"
#include "game_texts.h"
#include "game_tool.h"
#include "game_tree.h"

#include "../../../includes/arith/arith.h"
#include "../../../includes/editor/document.h"
#include "../../../includes/editor/view.h"
#include "../../../includes/reddo/reddo2d/answer.h"
#include "../../../includes/reddo/reddo2d/runner.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// The editor. It holds the key of its view, the whole path of its file, and the serial of the text that it last read.
// Then it holds the runner, and whether the runner holds a game. Then it holds the room of the last view in the pixels
// of the window, and whether the next view draws the frame. Then it holds the refusal and its bytes.
//
// The Hierarchy holds the selection (game_tree.h), and `selected` is the instance of that selection. Then it holds
// the room of the world whose rows the Hierarchy holds. Then it holds the kind and the index of the row that the next
// read of the text selects. The kind is R2D_GAME_EDITOR_NONE for none. After them it holds the scale that
// the last view asked for, 0 for the largest that fits. Then it holds the scale that the game refused, 0 for none.
//
// Then come the view and the lens of the Scene, with a width of 0 where the last view was not the Scene. Last, it holds
// the margin that the last view asked for round the view of the game
typedef struct
{
    char key[NAME_MAX_LEN];
    char path[PATH_MAX_LEN];
    unsigned long long serial;
    unsigned int read;
    Reddo2dRunner runner;
    unsigned int running;
    unsigned int width;
    unsigned int height;
    unsigned int owed;
    char refusal[R2D_GAME_EDITOR_REFUSAL_BYTES];
    unsigned int refusal_length;
    unsigned int selected;
    unsigned int room;
    unsigned int made_kind;
    unsigned int made_index;
    unsigned int scale;
    unsigned int scale_refused;
    Reddo2dRunnerSeen seen;
    GameLens lens;
    unsigned int margin;
} GameEditor;

static GameEditor s_editor = {.made_kind = R2D_GAME_EDITOR_NONE};

// the lens of the frame: that of the camera while the runner shows the Scene, and else that of the view of the world
static GameLens editor_lens(void)
{
    GameLens view;
    game_live_lens(&(GameLiveCfg){.lens_out = &view});
    return (s_editor.runner.seen.width != 0u) ? s_editor.lens : view;
}

// the shapes of the selection as the game and the frame of the editor give them, for the view `key`
static GameShapeCfg editor_shape(const char *key)
{
    return (GameShapeCfg){.game = (s_editor.running != 0u) ? &s_editor.runner.play.game : NULL,
                          .lens = editor_lens(),
                          .selected = s_editor.selected,
                          .key = key};
}

// The tools of the Scene on the selection, for the view `key`, with axes of `size` pixels
static GameToolCfg editor_tool(const char *key, int size)
{
    return (GameToolCfg){.runner = &s_editor.runner,
                         .lens = editor_lens(),
                         .index = (s_editor.running != 0u) ? s_editor.selected : R2D_GAME_EDITOR_NONE,
                         .size = size,
                         .key = key};
}

// the row of the selection in the Hierarchy
static R2dGameTreeRow editor_picked(void)
{
    R2dGameTreeRow row;
    EMBED_CALL(r2d_game_tree.picked, R2dGameTreeCfg, .row_out = &row);
    return row;
}

// The instance of the selection taken from the Hierarchy. It is that of an instance or of its carried light, and
// R2D_GAME_EDITOR_NONE for each other kind
static void editor_followed(void)
{
    const R2dGameTreeRow row = editor_picked();
    const int instance = (row.kind == R2D_GAME_TREE_INSTANCE) || (row.kind == R2D_GAME_TREE_CARRIED);
    s_editor.selected = instance ? row.index : R2D_GAME_EDITOR_NONE;
}

// the row of the kind `kind` and the index `index` selected in the Hierarchy
static void editor_chosen(unsigned int kind, unsigned int index)
{
    EMBED_CALL(r2d_game_tree.chosen, R2dGameTreeCfg, .kind = kind, .index = index);
    editor_followed();
}

// The rows of the inspector read for the selection and its selected point, from the `length` bytes at `text`
static void editor_inspected(const char *text, unsigned long long length)
{
    unsigned int point_at = 0u;
    unsigned int point_line = 0u;
    GameShapeCfg shape = editor_shape(s_editor.key);
    shape.at_out = &point_at;
    shape.line_out = &point_line;
    (void)game_shape_line(&shape);
    const R2dGameTreeRow row = editor_picked();
    game_inspector_read(&(GameInspectorCfg){.game = &s_editor.runner.play.game,
                                            .kind = row.kind,
                                            .index = row.index,
                                            .text = text,
                                            .length = length,
                                            .point_at = point_at,
                                            .point_line = point_line,
                                            .play_read = &s_editor.runner.play,
                                            .room = s_editor.runner.world.room});
}

// the selected point, the drag and the rows of the inspector gone, as each of them is part of the last selection
static void editor_selection_ended(void)
{
    game_tool_released(&(GameToolCfg){.runner = NULL});
    game_region_cleared(&(R2dGameRegionCfg){.runner = NULL});
    game_shape_cleared(&(GameShapeCfg){.game = NULL});
    game_inspector_cleared(&(GameInspectorCfg){.game = NULL});
}

// the room selected
static void editor_unselected(void)
{
    editor_chosen(R2D_GAME_TREE_ROOM, 0u);
    editor_selection_ended();
}

// the room of the view across and down, 1 at least, as a room of none still makes a view of the scale 1
static unsigned int editor_room(unsigned int pixels)
{
    return (pixels != 0u) ? pixels : 1u;
}

// The refusal `answer` of the file `path` at the line `line`, 0 for none, written as a compiler gives a fault. The
// rows of the Hierarchy go off show with the game
static void editor_refused(const char *path, unsigned int line, unsigned int answer)
{
    EMBED_CALL(r2d_game_tree.hidden, R2dGameTreeCfg, .at = 0u);
    VerbaLinea text = mmgr_line_over(s_editor.refusal, R2D_GAME_EDITOR_REFUSAL_BYTES);
    mmgr_line_put(&text, path);
    if (line != 0u)
    {
        mmgr_line_ch(&text, ':');
        mmgr_line_decimal(&text, line, 1u);
    }
    mmgr_line_put(&text, ": ");
    mmgr_line_put(&text, EMBED_CALL(reddo2d_answer.reason, Reddo2dAnswerCfg, .answer = answer, .game = 1u));
    const size_t length = mmgr_line_finish(&text);
    // a refusal is at most R2D_GAME_EDITOR_REFUSAL_BYTES, which an unsigned int holds
    s_editor.refusal_length = (unsigned int)length;
    EMBED_CALL(r2d_console.put, R2dConsoleCfg, .text = s_editor.refusal, .length = length);
}

// the marks of a game that no longer runs taken back, with the cell of its frame
static void editor_stopped(void)
{
    s_editor.running = 0u;
    game_live_begun(&(GameLiveCfg){.runner = NULL});
    game_nested_read(&(GameNestedCfg){.game = NULL});
    game_frame_cleared(&(GameFrameCfg){.runner = NULL});
    game_batch_cleared(&(GameBatchCfg){.runner = NULL});
    game_body_cleared(&(GameBodyCfg){.world = NULL});
}

// the game ended and its cells given back, with no refusal left
static void editor_ended(void)
{
    if (s_editor.running != 0u)
    {
        EMBED_CALL(reddo2d_runner.ended, Reddo2dRunnerCfg, .runner = &s_editor.runner);
    }
    editor_stopped();
    s_editor.refusal_length = 0u;
}

// The rows of the Hierarchy read from the game, for the room of the world. Where the game no longer has the
// selected statement, the room becomes the selection
static void editor_tree_read(void)
{
    const unsigned int kind = editor_picked().kind;
    s_editor.room = s_editor.runner.world.room;
    EMBED_CALL(r2d_game_tree.read, R2dGameTreeCfg, .play_read = &s_editor.runner.play, .room = s_editor.room);
    if (editor_picked().kind != kind)
    {
        editor_unselected();
    }
    editor_followed();
}

// The row that a command of the menus made, selected after the read of its text. Where the write selects more than that
// row, each of them stays selected, and that row is the active one
static void editor_made(void)
{
    if (s_editor.made_kind == R2D_GAME_EDITOR_NONE)
    {
        return;
    }
    const int instance = s_editor.made_kind == R2D_GAME_TREE_INSTANCE;
    if (instance && r2d_game_picks.activated(&(R2dGamePicksCfg){.index = s_editor.made_index}))
    {
        editor_followed();
    }
    else
    {
        editor_chosen(s_editor.made_kind, s_editor.made_index);
    }
    s_editor.made_kind = R2D_GAME_EDITOR_NONE;
}

// the side `side` of the last view inside its margin, 1 at least
static unsigned int editor_inside(unsigned int side)
{
    const unsigned int margins = 2u * s_editor.margin;
    return (side > margins) ? (side - margins) : 1u;
}

// The game of the text `args` begun into the runner with the view `seen` of the Scene, or with the view of the game
// where `seen` is NULL. The answer is that of the runner, with the file and the line of a refusal in `refused` and
// `line`
static unsigned int editor_begun(const EachTextLengthCfg *args, const Reddo2dRunnerSeen *seen, const char **refused,
                                 unsigned int *line)
{
    *refused = s_editor.path;
    *line = 0u;
    game_texts_begun(&(GameTextsCfg){.key = s_editor.key, .path = s_editor.path});
    // a text of a game is 64 MiB at most, which an unsigned int holds
    return (args->length > REDDO2D_FILE_BYTES)
               ? REDDO2D_TOO_LARGE
               : EMBED_CALL(reddo2d_runner.begun, Reddo2dRunnerCfg, .runner = &s_editor.runner, .path = s_editor.path,
                            .text = args->text, .length = (unsigned int)args->length, .owner = g_game_editor_owner,
                            .width = editor_inside(s_editor.width), .height = editor_inside(s_editor.height),
                            .width_max = ~0u, .height_max = ~0u, .open_texts = game_texts_each, .path_out = refused,
                            .line_out = line, .seen = seen, .scale = s_editor.lens.scale);
}

// The whole text of the view made into the game, inside the call that reads the text. The game that ran before ends
// first. The runner holds the world as it begins, and the sounds go on where the game plays. The runner can refuse
// a game at the zoom of the Scene. That game begins with its own view, and the next view of the editor finds the zoom
// that the game takes
static void editor_text_read(const EachTextLengthCfg *args)
{
    (void)args->context;
    editor_ended();
    EMBED_CALL(r2d_game_tree.lifted, R2dGameTreeCfg, .at = 0u);
    const char *refused = s_editor.path;
    unsigned int line = 0u;
    const int scene = s_editor.seen.width != 0u;
    unsigned int answer = editor_begun(args, scene ? &s_editor.seen : NULL, &refused, &line);
    if (scene && (answer != REDDO2D_READ))
    {
        const unsigned int first = answer;
        answer = editor_begun(args, NULL, &refused, &line);
        s_editor.seen = (Reddo2dRunnerSeen){0};
        // the game takes its own view, and thus the zoom of the Scene is the reason of the refusal
        if ((answer == REDDO2D_READ) && !game_camera_refused(&(GameCameraCfg){.runner = NULL}))
        {
            EMBED_CALL(reddo2d_runner.ended, Reddo2dRunnerCfg, .runner = &s_editor.runner);
            answer = first;
        }
    }
    game_texts_kept(
        &(GameTextsCfg){.play_read = &s_editor.runner.play, .path = (answer == REDDO2D_READ) ? NULL : refused});
    if (answer == REDDO2D_READ)
    {
        s_editor.running = 1u;
        s_editor.owed = 1u;
        game_live_begun(&(GameLiveCfg){.runner = &s_editor.runner});
        game_nested_read(&(GameNestedCfg){.game = &s_editor.runner.play.game});
        EMBED_CALL(reddo2d_runner.held, Reddo2dRunnerCfg, .runner = &s_editor.runner);
        if (EMBED_CALL(r2d_game_play.playing, R2dGameEditorCfg, .key = NULL))
        {
            EMBED_CALL(reddo2d_runner.sounded, Reddo2dRunnerCfg, .runner = &s_editor.runner,
                       .sound = game_play_sound(&(GamePlayCfg){.runner = NULL}));
        }
        game_body_read(&(GameBodyCfg){.world = &s_editor.runner.world});
        editor_tree_read();
        editor_made();
        const GameShapeCfg shape = editor_shape(s_editor.key);
        game_shape_read(&shape);
        editor_inspected(args->text, args->length);
    }
    else
    {
        game_shape_cleared(&(GameShapeCfg){.game = NULL});
        game_inspector_cleared(&(GameInspectorCfg){.game = NULL});
        editor_refused(refused, line, answer);
        s_editor.made_kind = R2D_GAME_EDITOR_NONE;
    }
    EMBED_CALL(r2d_game_tree.placed, R2dGameTreeCfg, .at = 0u);
}

// the rows of the inspector read for the selection, inside the call that reads the text
static void editor_rows_read(const EachTextLengthCfg *args)
{
    (void)args->context;
    editor_inspected(args->text, args->length);
}

// the rows of the inspector read again for the selection
static void editor_rows_again(void)
{
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = s_editor.key, .each = editor_rows_read,
                     .context = NULL);
}

// the camera of the Scene with no place, and no view of the Scene
static void editor_camera_cleared(void)
{
    game_camera_cleared(&(GameCameraCfg){.runner = NULL});
    s_editor.seen = (Reddo2dRunnerSeen){0};
}

int r2d_game_editor_opened(const R2dGameEditorCfg *args)
{
    if (EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->key, .cap = NAME_MAX_LEN) == NAME_MAX_LEN)
    {
        return 0;
    }
    editor_ended();
    editor_camera_cleared();
    game_snap_cleared(&(GameSnapCfg){.runner = NULL});
    game_profile_cleared(&(GameProfileCfg){.runner = NULL});
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_editor.key, .src = args->key, .cap = NAME_MAX_LEN);
    s_editor.read = 0u;
    editor_unselected();
    EMBED_CALL(r2d_game_tree.cleared, R2dGameTreeCfg, .at = 0u);
    return 1;
}

void r2d_game_editor_closed(const R2dGameEditorCfg *args)
{
    if (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_editor.key, .other = args->key, .cap = NAME_MAX_LEN))
    {
        return;
    }
    editor_ended();
    editor_camera_cleared();
    s_editor.key[0] = '\0';
    s_editor.read = 0u;
    editor_unselected();
    EMBED_CALL(r2d_game_tree.cleared, R2dGameTreeCfg, .at = 0u);
}

// The Hierarchy read again where the world went into another room. A layer of the last room is no selection of the new
// one
static void editor_room_followed(void)
{
    if (s_editor.runner.world.room == s_editor.room)
    {
        return;
    }
    if (editor_picked().kind == R2D_GAME_TREE_LAYER)
    {
        editor_unselected();
    }
    editor_tree_read();
    editor_rows_again();
}

// The steps that the world owes while the game plays. A world that ends begins again at the next step of the editor. 1
// where the world moved
static int editor_moved(void)
{
    const unsigned int due = (s_editor.running != 0u) ? game_play_due(&(GamePlayCfg){.runner = &s_editor.runner}) : 0u;
    if (due == 0u)
    {
        return 0;
    }
    game_profile_begun(&(GameProfileCfg){.runner = &s_editor.runner});
    unsigned int ended = 0u;
    for (unsigned int step = 0u; (step < due) && (ended == 0u); step += 1u)
    {
        ended = EMBED_CALL(reddo2d_runner.stepped, Reddo2dRunnerCfg, .runner = &s_editor.runner);
    }
    s_editor.owed = 1u;
    s_editor.read = (ended != 0u) ? 0u : s_editor.read;
    game_live_owed(&(GameLiveCfg){.runner = NULL});
    editor_room_followed();
    return 1;
}

int r2d_game_editor_step(const R2dGameEditorCfg *args)
{
    DocumentMarks marks;
    const int open = (s_editor.key[0] != '\0') && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_editor.key,
                                                             .other = args->key, .cap = NAME_MAX_LEN);
    if (!open || !document_marks(s_editor.key, &marks))
    {
        return 0;
    }
    const int again = game_play_again(&(GamePlayCfg){.runner = NULL});
    if (!again && (s_editor.read != 0u) && (marks.serial == s_editor.serial) &&
        !game_texts_changed(&(GameTextsCfg){.play_read = &s_editor.runner.play}))
    {
        EMBED_CALL(audio.stated, AudioCfg, .mixer = &s_editor.runner.mixer,
                   .state = game_play_sound(&(GamePlayCfg){.runner = NULL}));
        return editor_moved();
    }
    s_editor.serial = marks.serial;
    s_editor.read = 1u;
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_editor.path, .src = args->path, .cap = PATH_MAX_LEN);
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = s_editor.key, .each = editor_text_read,
                     .context = NULL);
    return 1;
}

// The view of the Scene of the call `args` into the editor, by the camera. The answer is its whole scale
static unsigned int editor_looked(const R2dGameEditorCfg *args)
{
    game_camera_looked(&(GameCameraCfg){.runner = &s_editor.runner,
                                        .width = editor_room(args->width),
                                        .height = editor_room(args->height),
                                        .margin = args->margin,
                                        .seen_out = &s_editor.seen,
                                        .lens_out = &s_editor.lens});
    s_editor.seen.clear = args->ground;
    return s_editor.lens.scale;
}

// The view `args` of an editor with no game yet. The next game begins with cells of the size of the Scene, at the scale
// that the camera then takes. Thus the first look of the camera takes no other cells. After a refusal, the next game
// begins with the last look of the camera
static void editor_awaited(const R2dGameEditorCfg *args)
{
    if ((args->camera != 0) && (s_editor.seen.width != 0u))
    {
        return;
    }
    s_editor.lens = (GameLens){0};
    s_editor.seen = (args->camera != 0) ? (Reddo2dRunnerSeen){.width = editor_room(args->width),
                                                              .height = editor_room(args->height),
                                                              .clear = args->ground}
                                        : (Reddo2dRunnerSeen){0};
}

// 1 where the runner shows the view of the editor already: that of the Scene where `scene` is 1, or that of the game
static int editor_still(int scene)
{
    const Reddo2dRunnerSeen *const now = &s_editor.runner.seen;
    const Reddo2dRunnerSeen *const next = &s_editor.seen;
    return scene ? ((now->x == next->x) && (now->y == next->y) && (now->width == next->width) &&
                    (now->height == next->height) && (now->clear == next->clear))
                 : (now->width == 0u);
}

// The view made again where its scale or its camera moved. The scale is that of the last view, or the largest whole
// scale that fits the room. A game that refuses the scale of a view begins again at the largest that fits. A game that
// refuses the view of the Scene begins again with it, as each cell of the game is then free.
//
// A larger block of the runner needs the place over the last block. Thus the cells of the frame and of the Hierarchy
// leave that place first. A refusal ends the game and keeps its reason
static void editor_rescaled(const R2dGameEditorCfg *args)
{
    const int scene = args->camera != 0;
    const unsigned int fit = EMBED_CALL(reddo2d_runner.scale, Reddo2dRunnerCfg, .runner_read = &s_editor.runner,
                                        .width = editor_room(s_editor.width), .height = editor_room(s_editor.height));
    const int asked = !scene && (s_editor.scale != 0u) && (s_editor.scale != s_editor.scale_refused);
    s_editor.seen = (Reddo2dRunnerSeen){0};
    const unsigned int whole = scene ? editor_looked(args) : (asked ? s_editor.scale : fit);
    if ((whole == s_editor.runner.scale) && editor_still(scene))
    {
        return;
    }
    s_editor.owed = 1u;
    const Reddo2dRunnerCfg view = {.runner = &s_editor.runner,
                                   .seen = scene ? &s_editor.seen : NULL,
                                   .scale = whole,
                                   .width_max = ~0u,
                                   .height_max = ~0u};
    if (reddo2d_runner.moved(&view))
    {
        return;
    }
    game_frame_cleared(&(GameFrameCfg){.runner = NULL});
    EMBED_CALL(r2d_game_tree.lifted, R2dGameTreeCfg, .at = 0u);
    const unsigned int answer = reddo2d_runner.rescaled(&view);
    EMBED_CALL(r2d_game_tree.placed, R2dGameTreeCfg, .at = 0u);
    if (answer != REDDO2D_READ)
    {
        // the refused runner gave back its cells, and its play keeps the path and the line of the refusal
        editor_stopped();
        game_shape_cleared(&(GameShapeCfg){.game = NULL});
        game_inspector_cleared(&(GameInspectorCfg){.game = NULL});
        game_texts_kept(&(GameTextsCfg){.play_read = &s_editor.runner.play, .path = s_editor.runner.play.game_path});
        editor_refused(s_editor.runner.play.game_path, s_editor.runner.play.line, answer);
        s_editor.scale_refused = asked ? whole : s_editor.scale_refused;
        s_editor.read = (scene || asked) ? 0u : s_editor.read;
    }
}

// The world drawn into the frame, which the light batches and the 2D profiler then read. A frame with no cell ends the
// game with that refusal
static void editor_drawn(void)
{
    s_editor.owed = 0u;
    // the handles and the bodies of a play lie where this frame shows their instances
    game_live_owed(&(GameLiveCfg){.runner = NULL});
    if (game_live_plays(&(GameLiveCfg){.runner = NULL}))
    {
        game_body_read(&(GameBodyCfg){
            .world = &s_editor.runner.world,
            .live = 1,
            .share = EMBED_CALL(reddo2d_runner.share, Reddo2dRunnerCfg, .runner_read = &s_editor.runner)});
    }
    const int lit = EMBED_CALL(r2d_scene_options.on, R2dSceneOptionsCfg, .at = R2D_OPTION_LIT);
    Reddo2dSceneHidden hidden = {.room = s_editor.room, .unlit = lit ? 0u : 1u};
    const int hides = EMBED_CALL(r2d_game_tree.hides, R2dGameTreeCfg, .hidden_out = &hidden) || !lit;
    if (!game_frame_drawn(&(GameFrameCfg){
            .runner = &s_editor.runner, .shrink = editor_lens().shrink, .hidden = hides ? &hidden : NULL}))
    {
        editor_ended();
        editor_refused(s_editor.path, 0u, REDDO2D_NO_CELL);
        return;
    }
    game_batch_read(&(GameBatchCfg){.runner = &s_editor.runner});
    game_profile_kept(&(GameProfileCfg){.runner = &s_editor.runner});
}

// The place of the room from `x`, `y` on, `width` by `height`, on the frame. Each number is in 16.16 of the room
static CompositorRect editor_framed(const GameLens *lens, long long x, long long y, long long width, long long height)
{
    const int left = game_lens_across(lens, x);
    const int top = game_lens_down(lens, y);
    return (CompositorRect){left, top, game_lens_across(lens, x + width) - left,
                            game_lens_down(lens, y + height) - top};
}

void r2d_game_editor_view(const R2dGameEditorCfg *args)
{
    s_editor.width = args->width;
    s_editor.height = args->height;
    s_editor.scale = args->scale;
    s_editor.margin = args->margin;
    if (s_editor.running != 0u)
    {
        editor_rescaled(args);
    }
    else
    {
        editor_awaited(args);
    }
    if ((s_editor.running != 0u) && (s_editor.owed != 0u))
    {
        editor_drawn();
    }
    R2dGameEditorShown *const shown = args->shown_out;
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = shown->key, .src = s_editor.key, .cap = NAME_MAX_LEN);
    shown->framed = s_editor.running;
    const GameLens lens = editor_lens();
    const Reddo2dWorld *const world = &s_editor.runner.world;
    const int runs = s_editor.running != 0u;
    shown->width = runs ? (s_editor.runner.shown->width / lens.shrink) : 0u;
    shown->height = runs ? (s_editor.runner.shown->height / lens.shrink) : 0u;
    shown->shrink = runs ? lens.shrink : 1u;
    const Reddo2dGame *const game = &s_editor.runner.play.game;
    // a view of a game has REDDO2D_VIEW_MOST pixels on a side at most, and thus it holds in 16.16
    shown->view = runs ? editor_framed(&lens, world->view_x, world->view_y, REDDO2D_FIXED(game->view_width),
                                       REDDO2D_FIXED(game->view_height))
                       : (CompositorRect){0, 0, 0, 0};
    const long long margin_x = 2LL * REDDO2D_FIXED((int)s_editor.runner.fit.margin_x);
    const long long margin_y = 2LL * REDDO2D_FIXED((int)s_editor.runner.fit.margin_y);
    shown->visible = runs ? editor_framed(&lens, world->view_x - (margin_x / 2LL), world->view_y - (margin_y / 2LL),
                                          world->view_width + margin_x, world->view_height + margin_y)
                          : (CompositorRect){0, 0, 0, 0};
    shown->room =
        runs ? editor_framed(&lens, 0LL, 0LL, world->room_width, world->room_height) : (CompositorRect){0, 0, 0, 0};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = shown->refusal, .src = s_editor.refusal, .bytes = s_editor.refusal_length);
    shown->refusal_length = s_editor.refusal_length;
    shown->scale = (s_editor.running != 0u) ? s_editor.runner.scale : 0u;
    shown->handles = (s_editor.running != 0u) ? s_editor.runner.play.game.count.placements : 0u;
    shown->selected = (s_editor.running != 0u) ? s_editor.selected : R2D_GAME_EDITOR_NONE;
    game_inspector_shown(&(GameInspectorCfg){.shown_out = shown});
    GameShapeCfg shape = editor_shape(s_editor.key);
    shape.shown_out = shown;
    game_shape_shown(&shape);
    game_body_shown(&(GameBodyCfg){.shown_out = shown});
    game_batch_shown(&(GameBatchCfg){.shown_out = shown, .lens = &lens});
    game_profile_shown(&(GameProfileCfg){.shown_out = shown});
    shown->playing = (unsigned int)EMBED_CALL(r2d_game_play.playing, R2dGameEditorCfg, .key = NULL);
}

// 1 where no handle shows, as the light batches or the 2D profiler are open. Else 0
static int editor_listed(void)
{
    return game_batch_open(&(GameBatchCfg){.runner = NULL}) || game_profile_open(&(GameProfileCfg){.runner = NULL});
}

// The open edit of a row ended with nothing written, as the key Escape ends it, and the drag let go
static void editor_let_go(void)
{
    (void)game_inspector_keyed(
        &(GameInspectorCfg){.game = &s_editor.runner.play.game, .key = s_editor.key, .name = "Escape"});
    EMBED_CALL(r2d_game_editor.released, R2dGameEditorCfg, .key = NULL);
}

void r2d_game_editor_batched(const R2dGameEditorCfg *args)
{
    editor_let_go();
    if (game_profile_open(&(GameProfileCfg){.runner = NULL}))
    {
        r2d_game_editor_profiled(args);
    }
    game_batch_turned(&(GameBatchCfg){.runner = NULL});
    // the next view draws the frame again, and the batches read that draw
    s_editor.owed = 1u;
}

void r2d_game_editor_profiled(const R2dGameEditorCfg *args)
{
    editor_let_go();
    if (game_batch_open(&(GameBatchCfg){.runner = NULL}))
    {
        game_batch_turned(&(GameBatchCfg){.runner = NULL});
    }
    game_profile_turned(&(GameProfileCfg){.runner = NULL});
    game_play_profiled(&(GamePlayCfg){.on = r2d_game_editor_profiling(args)});
}

int r2d_game_editor_profiling(const R2dGameEditorCfg *args)
{
    (void)args;
    return game_profile_open(&(GameProfileCfg){.runner = NULL});
}

int r2d_game_editor_moving(const R2dGameEditorCfg *args)
{
    (void)args;
    return (s_editor.running != 0u) && game_play_moving(&(GamePlayCfg){.runner = NULL});
}

unsigned int r2d_game_editor_sound(const R2dGameEditorCfg *args)
{
    (void)args;
    const AudioMixer *const mixer = &s_editor.runner.mixer;
    const int sounds = (s_editor.running != 0u) && (mixer->sounds_count != 0u);
    return sounds ? EMBED_ATOMIC_LOAD(&mixer->state) : R2D_GAME_EDITOR_SILENT;
}

void r2d_game_editor_given(const R2dGameEditorCfg *args)
{
    if (s_editor.running != 0u)
    {
        EMBED_CALL(reddo2d_runner.input, Reddo2dRunnerCfg, .runner = &s_editor.runner, .input = args->input);
    }
}

int r2d_game_editor_handle(const R2dGameEditorCfg *args)
{
    return (s_editor.running != 0u) && game_handle_of(&(GameHandleCfg){
                                           .runner = &s_editor.runner,
                                           .lens = editor_lens(),
                                           .index = args->index,
                                           .handle_out = args->handle_out,
                                       });
}

int r2d_game_editor_point(const R2dGameEditorCfg *args)
{
    GameShapeCfg shape = editor_shape(s_editor.key);
    shape.index = args->index;
    shape.point_out = args->point_out;
    return game_shape_point(&shape);
}

int r2d_game_editor_body(const R2dGameEditorCfg *args)
{
    return game_body_body(&(GameBodyCfg){
        .world = &s_editor.runner.world, .lens = editor_lens(), .index = args->index, .body_out = args->body_out});
}

// The press of `args` on the handle of the instance `nearest`. A press with no key on a selected instance makes it the
// active one, and the release selects it alone
static void editor_handle_pressed(const R2dGameEditorCfg *args, GameToolCfg *tool, unsigned int nearest)
{
    const int alone = args->how == R2D_GAME_PICK_ALONE;
    const int kept = alone && r2d_game_picks.has(&(R2dGamePicksCfg){.index = nearest});
    (void)r2d_game_picks.pressed(&(R2dGamePicksCfg){.index = nearest, .how = kept ? R2D_GAME_PICK_ADDED : args->how});
    editor_followed();
    if (kept)
    {
        game_region_waits(&(R2dGameRegionCfg){.index = nearest, .how = args->how, .x = args->x, .y = args->y});
    }
    const unsigned int picked = EMBED_CALL(r2d_scene_tool.picked, R2dSceneToolCfg, .tool = 0u);
    if (alone && (picked != R2D_SCENE_TOOL_ROTATE) && (picked != R2D_SCENE_TOOL_SCALE))
    {
        tool->index = nearest;
        tool->grip = R2D_SCENE_GRIP_PLANE;
        game_tool_taken(tool);
    }
}

int r2d_game_editor_pressed(const R2dGameEditorCfg *args)
{
    if (editor_listed())
    {
        return 0;
    }
    GameShapeCfg shape = editor_shape(s_editor.key);
    shape.x = args->x;
    shape.y = args->y;
    game_tool_released(&(GameToolCfg){.runner = NULL});
    game_region_cleared(&(R2dGameRegionCfg){.runner = NULL});
    // the Scene changes no row whose hand is off, and a gizmo that does not show takes no press
    const int handed =
        (editor_picked().off == 0u) && EMBED_CALL(r2d_scene_options.on, R2dSceneOptionsCfg, .at = R2D_OPTION_GIZMOS);
    // the points of a shape are of the text, and a play shows none of them
    const int shaped = handed && !game_live_plays(&(GameLiveCfg){.runner = NULL}) &&
                       EMBED_CALL(r2d_scene_options.on, R2dSceneOptionsCfg, .at = R2D_OPTION_SHAPES);
    GameToolCfg tool = editor_tool(s_editor.key, args->size);
    tool.x = args->x;
    tool.y = args->y;
    const unsigned int nearest =
        (s_editor.running != 0u) ? game_handle_nearest(&(GameHandleCfg){
                                       .runner = &s_editor.runner, .lens = editor_lens(), .x = args->x, .y = args->y})
                                 : R2D_GAME_EDITOR_NONE;
    tool.grip = (handed && !(shaped && game_shape_near(&shape))) ? game_tool_grip(&tool) : R2D_SCENE_GRIP_NONE;
    // the handle of another instance comes before the inside of the box of Rect
    const int other = (tool.grip == R2D_SCENE_GRIP_MIDDLE) && (nearest != R2D_GAME_EDITOR_NONE);
    if ((tool.grip != R2D_SCENE_GRIP_NONE) && !(other && (nearest != s_editor.selected)))
    {
        game_tool_taken(&tool);
        // the press is one on the handle of the active instance too, where the gizmo stands over it
        if ((nearest != R2D_GAME_EDITOR_NONE) && (nearest == s_editor.selected))
        {
            game_region_waits(&(R2dGameRegionCfg){.index = nearest, .how = args->how, .x = args->x, .y = args->y});
        }
        return 0;
    }
    if (shaped && game_shape_pressed(&shape))
    {
        game_inspector_cleared(&(GameInspectorCfg){.game = NULL});
        editor_rows_again();
        return 1;
    }
    const unsigned int before = s_editor.selected;
    if (nearest != R2D_GAME_EDITOR_NONE)
    {
        editor_handle_pressed(args, &tool, nearest);
    }
    else if (args->how == R2D_GAME_PICK_ALONE)
    {
        editor_chosen(R2D_GAME_TREE_ROOM, 0u);
    }
    if ((nearest == R2D_GAME_EDITOR_NONE) && (s_editor.running != 0u))
    {
        game_region_begun(&(R2dGameRegionCfg){.how = args->how, .x = args->x, .y = args->y});
    }
    // a press that leaves the shapes takes the selected point back, and so the rows read again
    game_inspector_cleared(&(GameInspectorCfg){.game = NULL});
    editor_rows_again();
    return (s_editor.selected != before) || ((args->how != R2D_GAME_PICK_ALONE) && (nearest != R2D_GAME_EDITOR_NONE));
}

// the editor on the new selection of the tree
static void editor_selection_begun(void)
{
    editor_selection_ended();
    editor_followed();
    editor_rows_again();
}

int r2d_game_editor_chosen(const R2dGameEditorCfg *args)
{
    if (!r2d_game_picks.joined(&(R2dGamePicksCfg){.at = args->index, .how = args->how}))
    {
        return 0;
    }
    editor_selection_begun();
    return 1;
}

// a command of the menus GameObject and Component for the game and its selection. A new instance goes to the middle of
// the Scene. While the Scene has no camera, it goes to the middle of the view of the world
static GameCreateCfg editor_create(const char *name)
{
    const Reddo2dGame *const game = (s_editor.running != 0u) ? &s_editor.runner.play.game : NULL;
    const Reddo2dWorld *const world = &s_editor.runner.world;
    GameCreateCfg create = {.game = game,
                            .key = s_editor.key,
                            .name = name,
                            .selected = s_editor.selected,
                            .adopter = EMBED_CALL(r2d_game_tree.adopter, R2dGameTreeCfg, .at = 0u),
                            .place_x = ((long long)world->view_x + (world->view_width / 2)) >> REDDO2D_FIXED_SHIFT,
                            .place_y = ((long long)world->view_y + (world->view_height / 2)) >> REDDO2D_FIXED_SHIFT};
    (void)game_camera_middle(&(GameCameraCfg){.x_out = &create.place_x, .y_out = &create.place_y});
    return create;
}

// 1 where the command `command` of Grid and Snap runs on the selected instance
static int editor_snap_picks(unsigned int command)
{
    return (command == R2D_SNAP_PUSH) || (command == R2D_SNAP_ALIGN) ||
           ((command >= R2D_SNAP_TO_HANDLE) && (command <= R2D_SNAP_TURN_TO_OBJECT));
}

// The answer `taken` of a write by a tool or a row. The world of a play that took it owes a frame
static int editor_taken(int taken)
{
    s_editor.owed = (taken && game_live_plays(&(GameLiveCfg){.runner = NULL})) ? 1u : s_editor.owed;
    return taken;
}

// 1 where the Scene shows the gizmo of an instance, which those commands need
static int editor_snaps(void)
{
    return (s_editor.running != 0u) && !editor_listed() && (s_editor.selected != R2D_GAME_EDITOR_NONE) &&
           (editor_picked().off == 0u);
}

int r2d_scene_snap_run(const R2dSceneSnapCfg *args)
{
    R2dSceneSnap snap;
    EMBED_CALL(r2d_scene_snap.read, R2dSceneSnapCfg, .snap_out = &snap);
    GameToolCfg tool = editor_tool(s_editor.key, 0);
    tool.command = args->at;
    tool.parts = args->parts;
    switch (args->at)
    {
    case R2D_SNAP_SETTINGS:
        EMBED_CALL(r2d_scene_snap.switched, R2dSceneSnapCfg, .at = R2D_SNAP_OPEN);
        return 1;
    case R2D_SNAP_TOGGLE:
        EMBED_CALL(r2d_scene_snap.switched, R2dSceneSnapCfg, .at = R2D_SNAP_GRIDDED);
        return 1;
    case R2D_SNAP_GROW:
    case R2D_SNAP_SHRINK:
        for (unsigned int axis = 0u; axis < 2u; axis += 1u)
        {
            const double times = (args->at == R2D_SNAP_GROW) ? 2.0 : 0.5;
            EMBED_CALL(r2d_scene_snap.valued, R2dSceneSnapCfg, .at = R2D_SNAP_GRID_X + axis,
                       .value = snap.value[R2D_SNAP_GRID_X + axis] * times);
        }
        return 1;
    case R2D_SNAP_WORLD:
        game_snap_world(&(GameSnapCfg){.runner = NULL});
        return 1;
    case R2D_SNAP_CUSTOM:
        game_snap_custom(&(GameSnapCfg){.runner = NULL});
        return snap.custom;
    default:
        return editor_snap_picks(args->at) && editor_snaps() && editor_taken(game_tool_snapped(&tool));
    }
}

int r2d_scene_snap_grid(const R2dSceneSnapCfg *args)
{
    if (s_editor.running == 0u)
    {
        return 0;
    }
    game_snap_begun(&(GameSnapCfg){.runner = &s_editor.runner});
    R2dSceneSnap snap;
    EMBED_CALL(r2d_scene_snap.read, R2dSceneSnapCfg, .snap_out = &snap);
    const GameLens lens = editor_lens();
    if (!snap.on[R2D_SNAP_SHOWN] || (lens.scale == 0u) || (lens.shrink == 0u))
    {
        return 0;
    }
    const double pixels = (double)lens.scale / (double)lens.shrink;
    const double turn = snap.value[R2D_SNAP_TURN] * ARITH_PI / 180.0;
    double size[2] = {snap.value[R2D_SNAP_GRID_X] * pixels, snap.value[R2D_SNAP_GRID_Y] * pixels};
    for (unsigned int axis = 0u; axis < 2u; axis += 1u)
    {
        // a size is an eighth of a pixel at least, and a share is a small whole number, thus the doubles are few
        while (size[axis] < R2D_SNAP_LEAST)
        {
            size[axis] *= 2.0;
        }
    }
    // a place of the lens is far below 2^50, and a double holds it whole
    *args->grid_out = (R2dSceneGrid){.x = (snap.value[R2D_SNAP_PLACE_X] - ((double)lens.x / 65536.0)) * pixels,
                                     .y = (snap.value[R2D_SNAP_PLACE_Y] - ((double)lens.y / 65536.0)) * pixels,
                                     .across = {size[0] * arith_cos(turn), -size[0] * arith_sin(turn)},
                                     .down = {size[1] * arith_sin(turn), size[1] * arith_cos(turn)}};
    return 1;
}

// The parent and the siblings of the selected instance, for the command `name`. While the game plays, they have no game
// and thus no use. The rows are then those of the text and not those of the world
static GameNestCfg editor_nest(const char *name)
{
    const int still = (s_editor.running != 0u) && !game_live_plays(&(GameLiveCfg){.runner = NULL});
    return (GameNestCfg){.game = still ? &s_editor.runner.play.game : NULL,
                         .key = s_editor.key,
                         .name = name,
                         .index = s_editor.selected,
                         .index_out = &s_editor.made_index};
}

// the command that opens the field of the name
#define EDITOR_RENAME "rename"

// 1 where `name` is Rename
static int editor_renames(const char *name)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = EDITOR_RENAME, .cap = REDDO2D_CHAIN_BYTES) != 0;
}

// The copies of the selected instance, for the command `name`. While the game plays, they have no game
static GameCopyCfg editor_copy(const char *name)
{
    return (GameCopyCfg){.game = editor_nest(name).game,
                         .key = s_editor.key,
                         .name = name,
                         .index = s_editor.selected,
                         .kind_out = &s_editor.made_kind,
                         .index_out = &s_editor.made_index};
}

// the command of an isolation of the selection, or of the end of one
#define EDITOR_ISOLATE "isolate"

// 1 where `name` is that command
static int editor_isolates(const char *name)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = EDITOR_ISOLATE, .cap = REDDO2D_CHAIN_BYTES) !=
           0;
}

// the commands that place the selected instance, for the command `name`
static GameAlignCfg editor_align(const char *name)
{
    return (GameAlignCfg){.runner = (s_editor.running != 0u) ? &s_editor.runner : NULL,
                          .key = s_editor.key,
                          .name = name,
                          .index = s_editor.selected};
}

int r2d_game_editor_commanded(const R2dGameEditorCfg *args)
{
    const R2dGameTreeRow row = editor_picked();
    const unsigned int snap = game_snap_command(&(GameSnapCfg){.name = args->name});
    if (snap != R2D_SNAP_COMMANDS)
    {
        (void)EMBED_CALL(r2d_scene_snap.run, R2dSceneSnapCfg, .at = snap, .parts = 3u);
        return 1;
    }
    const R2dGamePicksCfg picks = {.name = args->name};
    if (r2d_game_picks.named(&picks))
    {
        if (r2d_game_picks.commanded(&picks))
        {
            editor_selection_begun();
        }
        return 1;
    }
    const GameNestCfg nest = editor_nest(args->name);
    const GameCopyCfg copy = editor_copy(args->name);
    if (game_nest_adopted(&nest) || game_copy_kept(&copy))
    {
        return 1;
    }
    const GameAlignCfg align = editor_align(args->name);
    if (game_align_named(&align))
    {
        (void)editor_taken(game_align_commanded(&align));
        return 1;
    }
    if (editor_isolates(args->name))
    {
        r2d_game_editor_isolated(args);
        return 1;
    }
    if (editor_renames(args->name))
    {
        return (nest.game != NULL) && game_inspector_renamed(&(GameInspectorCfg){.game = nest.game});
    }
    return game_camera_commanded(&(GameCameraCfg){.runner = (s_editor.running != 0u) ? &s_editor.runner : NULL,
                                                  .name = args->name,
                                                  .kind = row.kind,
                                                  .index = row.index});
}

int r2d_game_nest_takes(const R2dGameNestCfg *args)
{
    GameNestCfg nest = editor_nest(NULL);
    return game_nest_rowed(&nest, args) && game_nest_placeable(&nest);
}

int r2d_game_nest_dropped(const R2dGameNestCfg *args)
{
    GameNestCfg nest = editor_nest(NULL);
    const int written = game_nest_rowed(&nest, args) && game_nest_written(&nest);
    s_editor.made_kind = written ? R2D_GAME_TREE_INSTANCE : s_editor.made_kind;
    return written;
}

int r2d_game_editor_barred(const R2dGameEditorCfg *args)
{
    const R2dGamePicksCfg picks = {.name = args->name};
    if (r2d_game_picks.named(&picks))
    {
        return !r2d_game_picks.offered(&picks);
    }
    const GameNestCfg nest = editor_nest(args->name);
    if (game_nest_named(&nest))
    {
        return !game_nest_offered(&nest);
    }
    const GameCopyCfg copy = editor_copy(args->name);
    if (game_copy_named(&copy))
    {
        return !game_copy_offered(&copy);
    }
    const GameAlignCfg align = editor_align(args->name);
    if (game_align_named(&align))
    {
        return !game_align_offered(&align);
    }
    if (editor_isolates(args->name))
    {
        R2dGameTreeEyes eyes = {0};
        EMBED_CALL(r2d_game_tree.eyes, R2dGameTreeCfg, .eyes_out = &eyes);
        return (eyes.isolating == 0u) && (editor_picked().kind == R2D_GAME_TREE_ROOM);
    }
    if (editor_renames(args->name))
    {
        return (nest.game == NULL) || (nest.index >= nest.game->count.placements);
    }
    const GameCreateCfg create = editor_create(args->name);
    const int camera = game_camera_named(&(GameCameraCfg){.name = args->name});
    const unsigned int snap = game_snap_command(&(GameSnapCfg){.name = args->name});
    if (snap != R2D_SNAP_COMMANDS)
    {
        return (s_editor.running == 0u) || (editor_snap_picks(snap) && !editor_snaps());
    }
    return camera ? (s_editor.running == 0u) : (game_create_named(&create) && !game_create_offered(&create));
}

int r2d_game_editor_created(const R2dGameEditorCfg *args)
{
    const GameNestCfg nest = editor_nest(args->name);
    if (game_nest_named(&nest))
    {
        const int nested = game_nest_commanded(&nest);
        s_editor.made_kind = nested ? R2D_GAME_TREE_INSTANCE : s_editor.made_kind;
        return nested ? R2D_GAME_EDITOR_WRITTEN : R2D_GAME_EDITOR_TAKEN;
    }
    const GameCopyCfg copy = editor_copy(args->name);
    if (game_copy_named(&copy))
    {
        return game_copy_written(&copy) ? R2D_GAME_EDITOR_WRITTEN : R2D_GAME_EDITOR_TAKEN;
    }
    GameCreateCfg create = editor_create(args->name);
    if (!game_create_named(&create))
    {
        return R2D_GAME_EDITOR_PASSED;
    }
    create.kind_out = &s_editor.made_kind;
    create.index_out = &s_editor.made_index;
    if (!game_create_written(&create))
    {
        s_editor.made_kind = R2D_GAME_EDITOR_NONE;
        return R2D_GAME_EDITOR_TAKEN;
    }
    return R2D_GAME_EDITOR_WRITTEN;
}

// the editor on the active instance of a selection that changed in the Scene, where `changed` is 1
static void editor_joined(int changed)
{
    if (changed)
    {
        editor_followed();
        game_inspector_cleared(&(GameInspectorCfg){.game = NULL});
        editor_rows_again();
    }
}

int r2d_game_editor_moved(const R2dGameEditorCfg *args)
{
    GameShapeCfg shape = editor_shape(s_editor.key);
    shape.x = args->x;
    shape.y = args->y;
    if (!game_live_plays(&(GameLiveCfg){.runner = NULL}) && game_shape_moved(&shape))
    {
        return 1;
    }
    // a press that begins a rectangle takes no part of a gizmo, and thus no drag of a tool follows here
    editor_joined((s_editor.running != 0u) &&
                  game_region_moved(&(R2dGameRegionCfg){
                      .runner = &s_editor.runner, .lens = editor_lens(), .x = args->x, .y = args->y}));
    GameToolCfg tool = editor_tool(s_editor.key, args->size);
    tool.x = args->x;
    tool.y = args->y;
    tool.even = args->even;
    tool.stepped = args->stepped;
    return (s_editor.running != 0u) && (s_editor.selected != R2D_GAME_EDITOR_NONE) &&
           editor_taken(game_tool_moved(&tool));
}

int r2d_scene_tool_gizmo(const R2dSceneToolCfg *args)
{
    GameToolCfg tool = editor_tool(s_editor.key, args->size);
    tool.gizmo_out = args->gizmo_out;
    return !editor_listed() && (tool.index != R2D_GAME_EDITOR_NONE) && (editor_picked().off == 0u) &&
           game_tool_gizmo(&tool);
}

void r2d_game_editor_released(const R2dGameEditorCfg *args)
{
    (void)args;
    game_tool_released(&(GameToolCfg){.runner = NULL});
    game_shape_released(&(GameShapeCfg){.game = NULL});
    editor_joined(game_region_released(&(R2dGameRegionCfg){.runner = NULL}));
}

unsigned int r2d_game_region_marked(const R2dGameRegionCfg *args)
{
    (void)args;
    const int shows = (s_editor.running != 0u) && !editor_listed();
    return shows ? game_region_marks(&(R2dGameRegionCfg){.runner = &s_editor.runner}) : 0u;
}

int r2d_game_region_outlined(const R2dGameRegionCfg *args)
{
    R2dGameRegionCfg region = *args;
    region.runner = &s_editor.runner;
    region.lens = editor_lens();
    return game_region_outline(&region);
}

void r2d_game_editor_eyed(const R2dGameEditorCfg *args)
{
    EMBED_CALL(r2d_game_tree.eyed, R2dGameTreeCfg, .at = args->index, .every = args->every);
    s_editor.owed = 1u;
}

void r2d_game_editor_isolated(const R2dGameEditorCfg *args)
{
    (void)args;
    (void)EMBED_CALL(r2d_game_tree.isolated, R2dGameTreeCfg, .at = 0u);
    s_editor.owed = 1u;
}

void r2d_game_editor_eyes_opened(const R2dGameEditorCfg *args)
{
    (void)args;
    EMBED_CALL(r2d_game_tree.opened, R2dGameTreeCfg, .at = 0u);
    s_editor.owed = 1u;
}

unsigned long long r2d_scene_state_room(const R2dSceneStateCfg *args)
{
    return game_state_room(args);
}

int r2d_scene_state_written(const R2dSceneStateCfg *args)
{
    if ((s_editor.running == 0u) || (EMBED_CALL(r2d_game_tree.states, R2dGameTreeCfg, .at = 0u) == 0u))
    {
        return 0;
    }
    game_state_written(args);
    return 1;
}

int r2d_scene_state_read(const R2dSceneStateCfg *args)
{
    if ((s_editor.running == 0u) || (EMBED_CALL(r2d_game_tree.states, R2dGameTreeCfg, .at = 0u) == 0u))
    {
        return 0;
    }
    game_state_read(args);
    s_editor.owed = 1u;
    return 1;
}

void r2d_scene_options_switched(const R2dSceneOptionsCfg *args)
{
    game_options_switched(args);
    s_editor.owed = 1u;
}

// 1 where `name` is the key `key`
static int editor_key_is(const char *name, const char *key)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = key, .cap = 16u) != 0;
}

int r2d_game_editor_keyed(const R2dGameEditorCfg *args)
{
    const int inspected = game_inspector_keyed(
        &(GameInspectorCfg){.game = &s_editor.runner.play.game, .key = args->key, .name = args->name});
    (void)editor_taken(inspected == R2D_GAME_EDITOR_WRITTEN);
    if ((inspected != R2D_GAME_EDITOR_PASSED) || editor_listed())
    {
        return inspected;
    }
    if (editor_key_is(args->name, "L"))
    {
        EMBED_CALL(r2d_game_tree.handed, R2dGameTreeCfg, .at = REDDO2D_NONE, .every = 1);
        return R2D_GAME_EDITOR_TAKEN;
    }
    if (editor_key_is(args->name, "H"))
    {
        EMBED_CALL(r2d_scene_visibility.eyed, R2dGameEditorCfg, .index = R2D_GAME_EDITOR_NONE, .every = 1);
        return R2D_GAME_EDITOR_TAKEN;
    }
    if (editor_key_is(args->name, "Shift+H"))
    {
        r2d_game_editor_isolated(args);
        return R2D_GAME_EDITOR_TAKEN;
    }
    GameShapeCfg shape = editor_shape(args->key);
    shape.name = args->name;
    return game_live_plays(&(GameLiveCfg){.runner = NULL}) ? R2D_GAME_EDITOR_PASSED : game_shape_keyed(&shape);
}
