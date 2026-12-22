// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_editor.c: the editor of a .game (game_editor.h). One editor is open at a time, on the thread of the window. Its
// runner takes its cells from the owner of the editor, and a close gives each one back.
//
// The shape copies the game of the preview (ui/cli/src/preview/preview_game.c): the refusal, the scale and the draw.
// The read of the text copies the bake of r2d (ui/r2d/r2d_frame.c): the serial of the text tells a change
#include "game_editor.h"
#include "game_batch.h"
#include "game_body.h"
#include "game_frame.h"
#include "game_inspector.h"
#include "game_play.h"
#include "game_profile.h"
#include "game_shape.h"
#include "game_texts.h"

#include "../../../includes/editor/document.h"
#include "../../../includes/editor/view.h"
#include "../../../includes/reddo/reddo2d/answer.h"
#include "../../../includes/reddo/reddo2d/runner.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// The editor. It holds the key of its view, the whole path of its file, and the serial of the text that it last read.
// Then it holds the runner, and whether the runner holds a game. Then it holds the room of the last view in the pixels
// of the window, and whether the next view draws the frame. Last, it holds the refusal and its bytes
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
    unsigned int held;
    unsigned int written;
    int pressed_x;
    int pressed_y;
    embed_i32 start_x;
    embed_i32 start_y;
} GameEditor;

static GameEditor s_editor;

// the shapes of the selection as the game and the frame of the editor give them, for the view `key`
static GameShapeCfg editor_shape(const char *key)
{
    const Reddo2dWorld *const world = &s_editor.runner.world;
    return (GameShapeCfg){.game = (s_editor.running != 0u) ? &s_editor.runner.play.game : NULL,
                          .view_x = world->view_x,
                          .view_y = world->view_y,
                          .scale = s_editor.runner.scale,
                          .selected = s_editor.selected,
                          .key = key};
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
    game_inspector_read(&(GameInspectorCfg){.game = &s_editor.runner.play.game,
                                            .selected = s_editor.selected,
                                            .text = text,
                                            .length = length,
                                            .point_at = point_at,
                                            .point_line = point_line,
                                            .play_read = &s_editor.runner.play,
                                            .room = s_editor.runner.world.room});
}

// the selection, its point, its drag and the rows of the inspector taken back
static void editor_unselected(void)
{
    s_editor.selected = R2D_GAME_EDITOR_NONE;
    s_editor.held = 0u;
    game_shape_cleared(&(GameShapeCfg){.game = NULL});
    game_inspector_cleared(&(GameInspectorCfg){.game = NULL});
}

// the room of the view across and down, 1 at least, as a room of none still makes a view of the scale 1
static unsigned int editor_room(unsigned int pixels)
{
    return (pixels != 0u) ? pixels : 1u;
}

// The refusal `answer` of the file `path` at the line `line`, 0 for none, written as a compiler gives a fault
static void editor_refused(const char *path, unsigned int line, unsigned int answer)
{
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
}

// the marks of a game that no longer runs taken back, with the cell of its frame
static void editor_stopped(void)
{
    s_editor.running = 0u;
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

// The whole text of the view made into the game, inside the call that reads the text. The game that ran before ends
// first. The runner holds the world as it begins
static void editor_text_read(const EachTextLengthCfg *args)
{
    (void)args->context;
    editor_ended();
    const char *refused = s_editor.path;
    unsigned int line = 0u;
    game_texts_begun(&(GameTextsCfg){.key = s_editor.key, .path = s_editor.path});
    // a text of a game is 64 MiB at most, which an unsigned int holds
    const unsigned int answer =
        (args->length > REDDO2D_FILE_BYTES)
            ? REDDO2D_TOO_LARGE
            : EMBED_CALL(reddo2d_runner.begun, Reddo2dRunnerCfg, .runner = &s_editor.runner, .path = s_editor.path,
                         .text = args->text, .length = (unsigned int)args->length, .owner = g_game_editor_owner,
                         .width = editor_room(s_editor.width), .height = editor_room(s_editor.height), .width_max = ~0u,
                         .height_max = ~0u, .open_texts = game_texts_each, .path_out = &refused, .line_out = &line);
    game_texts_kept(
        &(GameTextsCfg){.play_read = &s_editor.runner.play, .path = (answer == REDDO2D_READ) ? NULL : refused});
    if (answer == REDDO2D_READ)
    {
        s_editor.running = 1u;
        s_editor.owed = 1u;
        EMBED_CALL(reddo2d_runner.held, Reddo2dRunnerCfg, .runner = &s_editor.runner);
        game_body_read(&(GameBodyCfg){.world = &s_editor.runner.world});
        // an edit that takes the selected statement out takes the selection with it
        if ((s_editor.selected != R2D_GAME_EDITOR_NONE) &&
            (s_editor.selected >= s_editor.runner.play.game.count.placements))
        {
            editor_unselected();
        }
        const GameShapeCfg shape = editor_shape(s_editor.key);
        game_shape_read(&shape);
        editor_inspected(args->text, args->length);
    }
    else
    {
        game_shape_cleared(&(GameShapeCfg){.game = NULL});
        game_inspector_cleared(&(GameInspectorCfg){.game = NULL});
        editor_refused(refused, line, answer);
    }
}

// the rows of the inspector read for the selection, inside the call that reads the text
static void editor_rows_read(const EachTextLengthCfg *args)
{
    (void)args->context;
    editor_inspected(args->text, args->length);
}

int r2d_game_editor_opened(const R2dGameEditorCfg *args)
{
    if (EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->key, .cap = NAME_MAX_LEN) == NAME_MAX_LEN)
    {
        return 0;
    }
    editor_ended();
    game_profile_cleared(&(GameProfileCfg){.runner = NULL});
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_editor.key, .src = args->key, .cap = NAME_MAX_LEN);
    s_editor.read = 0u;
    editor_unselected();
    return 1;
}

void r2d_game_editor_closed(const R2dGameEditorCfg *args)
{
    if (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_editor.key, .other = args->key, .cap = NAME_MAX_LEN))
    {
        return;
    }
    editor_ended();
    s_editor.key[0] = '\0';
    s_editor.read = 0u;
    editor_unselected();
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
        return editor_moved();
    }
    s_editor.serial = marks.serial;
    s_editor.read = 1u;
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_editor.path, .src = args->path, .cap = PATH_MAX_LEN);
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = s_editor.key, .each = editor_text_read,
                     .context = NULL);
    return 1;
}

// The view made again at the largest whole scale that fits the room, where that scale moved. A refusal ends the game
// and keeps its reason
static void editor_rescaled(void)
{
    const unsigned int whole = EMBED_CALL(reddo2d_runner.scale, Reddo2dRunnerCfg, .runner_read = &s_editor.runner,
                                          .width = editor_room(s_editor.width), .height = editor_room(s_editor.height));
    if (whole == s_editor.runner.scale)
    {
        return;
    }
    const unsigned int answer = EMBED_CALL(reddo2d_runner.rescaled, Reddo2dRunnerCfg, .runner = &s_editor.runner,
                                           .scale = whole, .width_max = ~0u, .height_max = ~0u);
    s_editor.owed = 1u;
    if (answer != REDDO2D_READ)
    {
        // the refused runner gave back its cells, and its play keeps the path and the line of the refusal
        editor_stopped();
        game_shape_cleared(&(GameShapeCfg){.game = NULL});
        game_inspector_cleared(&(GameInspectorCfg){.game = NULL});
        game_texts_kept(&(GameTextsCfg){.play_read = &s_editor.runner.play, .path = s_editor.runner.play.game_path});
        editor_refused(s_editor.runner.play.game_path, s_editor.runner.play.line, answer);
    }
}

// The world drawn into the frame, which the light batches and the 2D profiler then read. A frame with no cell ends the
// game with that refusal
static void editor_drawn(void)
{
    s_editor.owed = 0u;
    if (!game_frame_drawn(&(GameFrameCfg){.runner = &s_editor.runner}))
    {
        editor_ended();
        editor_refused(s_editor.path, 0u, REDDO2D_NO_CELL);
        return;
    }
    game_batch_read(&(GameBatchCfg){.runner = &s_editor.runner});
    game_profile_kept(&(GameProfileCfg){.runner = &s_editor.runner});
}

void r2d_game_editor_view(const R2dGameEditorCfg *args)
{
    s_editor.width = args->width;
    s_editor.height = args->height;
    if (s_editor.running != 0u)
    {
        editor_rescaled();
    }
    if ((s_editor.running != 0u) && (s_editor.owed != 0u))
    {
        editor_drawn();
    }
    R2dGameEditorShown *const shown = args->shown_out;
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = shown->key, .src = s_editor.key, .cap = NAME_MAX_LEN);
    shown->framed = s_editor.running;
    shown->width = (s_editor.running != 0u) ? s_editor.runner.view.width : 0u;
    shown->height = (s_editor.running != 0u) ? s_editor.runner.view.height : 0u;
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
    game_batch_shown(&(GameBatchCfg){.shown_out = shown});
    game_profile_shown(&(GameProfileCfg){.shown_out = shown});
    shown->playing = (unsigned int)EMBED_CALL(r2d_game_play.playing, R2dGameEditorCfg, .key = NULL);
}

// 1 where no handle shows: the light batches or the 2D profiler are open, or the game plays. Else 0
static int editor_listed(void)
{
    return game_batch_open(&(GameBatchCfg){.runner = NULL}) || game_profile_open(&(GameProfileCfg){.runner = NULL}) ||
           EMBED_CALL(r2d_game_play.playing, R2dGameEditorCfg, .key = NULL);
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

// The place `place` across or down, in 16.16 of the room, on the frame whose view starts at `view`, in the pixels of
// the window
static int editor_on_frame(embed_i32 place, embed_i32 view)
{
    // a place of a room and a whole scale give a pixel of the window far inside an int
    return (int)((((long long)place - (long long)view) * (long long)s_editor.runner.scale) >> REDDO2D_FIXED_SHIFT);
}

int r2d_game_editor_handle(const R2dGameEditorCfg *args)
{
    if ((s_editor.running == 0u) || (args->index >= s_editor.runner.play.game.count.placements))
    {
        return 0;
    }
    const Reddo2dGame *const game = &s_editor.runner.play.game;
    const Reddo2dPlacement *const placement = &game->placements[args->index];
    const Reddo2dObject *const object = &game->objects[placement->object];
    const Reddo2dWorld *const world = &s_editor.runner.world;
    const int x = editor_on_frame(placement->x, world->view_x);
    const int y = editor_on_frame(placement->y, world->view_y);
    const int lit = object->light[0] != '\0';
    // the light of an instance that faces back lies to the other side of its place, as the scene puts it
    const int across = (object->value[REDDO2D_OBJECT_IMAGE_XSCALE] < 0) ? -1 : 1;
    const int down = (object->value[REDDO2D_OBJECT_IMAGE_YSCALE] < 0) ? -1 : 1;
    *args->handle_out = (R2dGameEditorHandle){
        .x = x,
        .y = y,
        .line = placement->line,
        .light_x = x + (across * editor_on_frame(object->value[REDDO2D_OBJECT_LIGHT_X], 0)),
        .light_y = y + (down * editor_on_frame(object->value[REDDO2D_OBJECT_LIGHT_Y], 0)),
        .lit = lit ? 1u : 0u,
    };
    return 1;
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
    return game_body_body(&(GameBodyCfg){.world = &s_editor.runner.world,
                                         .scale = s_editor.runner.scale,
                                         .index = args->index,
                                         .body_out = args->body_out});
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
    if (game_shape_pressed(&shape))
    {
        s_editor.held = 0u;
        game_inspector_cleared(&(GameInspectorCfg){.game = NULL});
        (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = s_editor.key, .each = editor_rows_read,
                         .context = NULL);
        return 1;
    }
    const unsigned int before = s_editor.selected;
    unsigned int nearest = R2D_GAME_EDITOR_NONE;
    long long least = (long long)R2D_GAME_EDITOR_GRIP * R2D_GAME_EDITOR_GRIP;
    R2dGameEditorHandle handle;
    for (unsigned int index = 0u;
         EMBED_CALL(r2d_game_editor.handle, R2dGameEditorCfg, .index = index, .handle_out = &handle) != 0; index += 1u)
    {
        const long long across = (long long)handle.x - args->x;
        const long long down = (long long)handle.y - args->y;
        const long long distance = (across * across) + (down * down);
        if (distance <= least)
        {
            least = distance;
            nearest = index;
        }
    }
    s_editor.selected = nearest;
    s_editor.held = (nearest != R2D_GAME_EDITOR_NONE) ? 1u : 0u;
    s_editor.written = 0u;
    s_editor.pressed_x = args->x;
    s_editor.pressed_y = args->y;
    if (nearest != R2D_GAME_EDITOR_NONE)
    {
        const Reddo2dPlacement *const placement = &s_editor.runner.play.game.placements[nearest];
        s_editor.start_x = placement->x;
        s_editor.start_y = placement->y;
    }
    // a press that leaves the shapes takes the selected point back, and so the rows read again
    game_inspector_cleared(&(GameInspectorCfg){.game = NULL});
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = s_editor.key, .each = editor_rows_read,
                     .context = NULL);
    return nearest != before;
}

int r2d_game_editor_moved(const R2dGameEditorCfg *args)
{
    GameShapeCfg shape = editor_shape(s_editor.key);
    shape.x = args->x;
    shape.y = args->y;
    if (game_shape_moved(&shape))
    {
        return 1;
    }
    if ((s_editor.held == 0u) || (s_editor.running == 0u) || (s_editor.selected == R2D_GAME_EDITOR_NONE))
    {
        return 0;
    }
    const Reddo2dPlacement *const placement = &s_editor.runner.play.game.placements[s_editor.selected];
    shape.x = args->x - s_editor.pressed_x;
    shape.y = args->y - s_editor.pressed_y;
    shape.at = placement->at;
    shape.line = placement->line;
    shape.place_x = (long long)s_editor.start_x >> REDDO2D_FIXED_SHIFT;
    shape.place_y = (long long)s_editor.start_y >> REDDO2D_FIXED_SHIFT;
    shape.drag = (s_editor.written != 0u) ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN;
    const int taken = game_shape_placed(&shape);
    s_editor.written = (taken || (s_editor.written != 0u)) ? 1u : 0u;
    return taken;
}

void r2d_game_editor_released(const R2dGameEditorCfg *args)
{
    (void)args;
    s_editor.held = 0u;
    s_editor.written = 0u;
    game_shape_released(&(GameShapeCfg){.game = NULL});
}

int r2d_game_editor_keyed(const R2dGameEditorCfg *args)
{
    const int inspected = game_inspector_keyed(
        &(GameInspectorCfg){.game = &s_editor.runner.play.game, .key = args->key, .name = args->name});
    if ((inspected != R2D_GAME_EDITOR_PASSED) || editor_listed())
    {
        return inspected;
    }
    GameShapeCfg shape = editor_shape(args->key);
    shape.name = args->name;
    return game_shape_keyed(&shape);
}
