// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_editor.c: the editor of a .game (game_editor.h). One editor is open at a time, on the thread of the window. Its
// runner takes its cells from the owner of the editor, and a close gives each one back.
//
// The shape copies the game of the preview (ui/cli/src/preview/preview_game.c): the refusal, the scale and the draw.
// The read of the text copies the bake of r2d (ui/r2d/r2d_frame.c): the serial of the text tells a change
#include "game_editor.h"
#include "game_inspector.h"

#include "../../../../includes/editor/document.h"
#include "../../../../includes/editor/view.h"
#include "../../../../includes/reddo/reddo2d/answer.h"
#include "../../../../includes/reddo/reddo2d/runner.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// The editor. It holds the key of its view, the whole path of its file, and the serial of the text that it last read.
// Then it holds the runner, and whether the runner holds a game. Then it holds the room of the last view in the pixels
// of the window, and whether the next view draws the whole frame. Last, it holds the refusal and its bytes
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
    unsigned int whole;
    char refusal[CLI_GAME_EDITOR_REFUSAL_BYTES];
    unsigned int refusal_length;
    unsigned int selected;
    unsigned int held;
    unsigned int written;
    int pressed_x;
    int pressed_y;
    embed_i32 start_x;
    embed_i32 start_y;
} GameEditor;

// The place of a drag that goes to the text. First the place of the instance in whole pixels of the game, and the place
// of its line in the text. Then the new place as text and its bytes. Then the span of the old place in the line, from
// the first byte of x to the last byte of y. Last, whether the new place differs from the old
typedef struct
{
    long long x;
    long long y;
    unsigned int at;
    char put[CLI_GAME_EDITOR_LINE_BYTES];
    unsigned long long length;
    unsigned long long from;
    unsigned long long to;
    int differs;
} GameEditorWrite;

// the bytes that part the words of a line
static const char s_gaps[] = " \t\r";

static GameEditor s_editor;

// the room of the view across and down, 1 at least, as a room of none still makes a view of the scale 1
static unsigned int editor_room(unsigned int pixels)
{
    return (pixels != 0u) ? pixels : 1u;
}

// The refusal `answer` of the file `path` at the line `line`, 0 for none, written as a compiler gives a fault
static void editor_refused(const char *path, unsigned int line, unsigned int answer)
{
    VerbaLinea text = mmgr_line_over(s_editor.refusal, CLI_GAME_EDITOR_REFUSAL_BYTES);
    mmgr_line_put(&text, path);
    if (line != 0u)
    {
        mmgr_line_ch(&text, ':');
        mmgr_line_decimal(&text, line, 1u);
    }
    mmgr_line_put(&text, ": ");
    mmgr_line_put(&text, EMBED_CALL(reddo2d_answer.reason, Reddo2dAnswerCfg, .answer = answer, .game = 1u));
    const size_t length = mmgr_line_finish(&text);
    // a refusal is at most CLI_GAME_EDITOR_REFUSAL_BYTES, which an unsigned int holds
    s_editor.refusal_length = (unsigned int)length;
}

// the game ended and its cells given back, with no refusal left
static void editor_ended(void)
{
    if (s_editor.running != 0u)
    {
        EMBED_CALL(reddo2d_runner.ended, Reddo2dRunnerCfg, .runner = &s_editor.runner);
    }
    s_editor.running = 0u;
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
    // a text of a game is 64 MiB at most, which an unsigned int holds
    const unsigned int answer =
        (args->length > REDDO2D_FILE_BYTES)
            ? REDDO2D_TOO_LARGE
            : EMBED_CALL(reddo2d_runner.begun, Reddo2dRunnerCfg, .runner = &s_editor.runner, .path = s_editor.path,
                         .text = args->text, .length = (unsigned int)args->length, .owner = g_game_editor_owner,
                         .width = editor_room(s_editor.width), .height = editor_room(s_editor.height), .width_max = ~0u,
                         .height_max = ~0u, .path_out = &refused, .line_out = &line);
    if (answer == REDDO2D_READ)
    {
        s_editor.running = 1u;
        s_editor.whole = 1u;
        EMBED_CALL(reddo2d_runner.held, Reddo2dRunnerCfg, .runner = &s_editor.runner);
        // an edit that takes the selected statement out takes the selection with it
        if ((s_editor.selected != CLI_GAME_EDITOR_NONE) &&
            (s_editor.selected >= s_editor.runner.play.game.count.placements))
        {
            s_editor.selected = CLI_GAME_EDITOR_NONE;
            s_editor.held = 0u;
        }
        game_inspector_read(&(GameInspectorCfg){.game = &s_editor.runner.play.game,
                                                .selected = s_editor.selected,
                                                .text = args->text,
                                                .length = args->length});
    }
    else
    {
        game_inspector_cleared(&(GameInspectorCfg){.game = NULL});
        editor_refused(refused, line, answer);
    }
}

// the rows of the inspector read for the selection, inside the call that reads the text
static void editor_rows_read(const EachTextLengthCfg *args)
{
    (void)args->context;
    game_inspector_read(&(GameInspectorCfg){
        .game = &s_editor.runner.play.game, .selected = s_editor.selected, .text = args->text, .length = args->length});
}

int cli_game_editor_opened(const CliGameEditorCfg *args)
{
    if (EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->key, .cap = NAME_MAX_LEN) == NAME_MAX_LEN)
    {
        return 0;
    }
    editor_ended();
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_editor.key, .src = args->key, .cap = NAME_MAX_LEN);
    s_editor.read = 0u;
    s_editor.selected = CLI_GAME_EDITOR_NONE;
    s_editor.held = 0u;
    game_inspector_cleared(&(GameInspectorCfg){.game = NULL});
    return 1;
}

void cli_game_editor_closed(const CliGameEditorCfg *args)
{
    if (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_editor.key, .other = args->key, .cap = NAME_MAX_LEN))
    {
        return;
    }
    editor_ended();
    s_editor.key[0] = '\0';
    s_editor.read = 0u;
    s_editor.selected = CLI_GAME_EDITOR_NONE;
    s_editor.held = 0u;
    game_inspector_cleared(&(GameInspectorCfg){.game = NULL});
}

int cli_game_editor_step(const CliGameEditorCfg *args)
{
    DocumentMarks marks;
    const int open = (s_editor.key[0] != '\0') && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_editor.key,
                                                             .other = args->key, .cap = NAME_MAX_LEN);
    if (!open || !document_marks(s_editor.key, &marks) || ((s_editor.read != 0u) && (marks.serial == s_editor.serial)))
    {
        return 0;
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
    s_editor.whole = 1u;
    if (answer != REDDO2D_READ)
    {
        // the refused runner gave back its cells, and its play keeps the path and the line of the refusal
        s_editor.running = 0u;
        game_inspector_cleared(&(GameInspectorCfg){.game = NULL});
        editor_refused(s_editor.runner.play.game_path, s_editor.runner.play.line, answer);
    }
}

// the world drawn whole into the view, with the texts of the game over it
static void editor_drawn(void)
{
    Raster *const view = &s_editor.runner.view;
    // the sides of a view are far inside an int
    const CompositorRect clip = {0, 0, (embed_i32)view->width, (embed_i32)view->height};
    CompositorRect texts = {0, 0, 0, 0};
    CompositorRect made = {0, 0, 0, 0};
    EMBED_CALL(reddo2d_runner.drawn, Reddo2dRunnerCfg, .runner = &s_editor.runner, .left = 0, .top = 0, .clip = clip,
               .whole = 1u, .box_out = &texts, .made_out = &made);
    (void)EMBED_CALL(reddo2d_scene.shown, Reddo2dSceneCfg, .scene = &s_editor.runner.play.scene,
                     .compositor = &s_editor.runner.compositor, .raster = view, .clip = clip);
    s_editor.whole = 0u;
}

void cli_game_editor_view(const CliGameEditorCfg *args)
{
    s_editor.width = args->width;
    s_editor.height = args->height;
    if (s_editor.running != 0u)
    {
        editor_rescaled();
    }
    if ((s_editor.running != 0u) && (s_editor.whole != 0u))
    {
        editor_drawn();
    }
    CliGameEditorShown *const shown = args->shown_out;
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = shown->key, .src = s_editor.key, .cap = NAME_MAX_LEN);
    shown->framed = s_editor.running;
    shown->width = (s_editor.running != 0u) ? s_editor.runner.view.width : 0u;
    shown->height = (s_editor.running != 0u) ? s_editor.runner.view.height : 0u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = shown->refusal, .src = s_editor.refusal, .bytes = s_editor.refusal_length);
    shown->refusal_length = s_editor.refusal_length;
    shown->scale = (s_editor.running != 0u) ? s_editor.runner.scale : 0u;
    shown->handles = (s_editor.running != 0u) ? s_editor.runner.play.game.count.placements : 0u;
    shown->selected = (s_editor.running != 0u) ? s_editor.selected : CLI_GAME_EDITOR_NONE;
    game_inspector_shown(&(GameInspectorCfg){.shown_out = shown});
}

// The place `place` across or down, in 16.16 of the room, on the frame whose view starts at `view`, in the pixels of
// the window
static int editor_on_frame(embed_i32 place, embed_i32 view)
{
    // a place of a room and a whole scale give a pixel of the window far inside an int
    return (int)((((long long)place - (long long)view) * (long long)s_editor.runner.scale) >> REDDO2D_FIXED_SHIFT);
}

int cli_game_editor_handle(const CliGameEditorCfg *args)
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
    *args->handle_out = (CliGameEditorHandle){
        .x = x,
        .y = y,
        .line = placement->line,
        .light_x = x + editor_on_frame(object->value[REDDO2D_OBJECT_LIGHT_X], 0),
        .light_y = y + editor_on_frame(object->value[REDDO2D_OBJECT_LIGHT_Y], 0),
        .lit = lit ? 1u : 0u,
    };
    return 1;
}

int cli_game_editor_pressed(const CliGameEditorCfg *args)
{
    const unsigned int before = s_editor.selected;
    unsigned int nearest = CLI_GAME_EDITOR_NONE;
    long long least = (long long)CLI_GAME_EDITOR_GRIP * CLI_GAME_EDITOR_GRIP;
    CliGameEditorHandle handle;
    for (unsigned int index = 0u;
         EMBED_CALL(cli_game_editor.handle, CliGameEditorCfg, .index = index, .handle_out = &handle) != 0; index += 1u)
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
    s_editor.held = (nearest != CLI_GAME_EDITOR_NONE) ? 1u : 0u;
    s_editor.written = 0u;
    s_editor.pressed_x = args->x;
    s_editor.pressed_y = args->y;
    if (nearest != CLI_GAME_EDITOR_NONE)
    {
        const Reddo2dPlacement *const placement = &s_editor.runner.play.game.placements[nearest];
        s_editor.start_x = placement->x;
        s_editor.start_y = placement->y;
    }
    if (nearest != before)
    {
        game_inspector_cleared(&(GameInspectorCfg){.game = NULL});
        (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = s_editor.key, .each = editor_rows_read,
                         .context = NULL);
    }
    return nearest != before;
}

// the `bytes` bytes at `text` that start with a run of gaps, and the bytes of that run
static size_t editor_gap(const char *text, size_t bytes)
{
    return EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text, .cap = bytes, .other = s_gaps,
                      .other_cap = sizeof(s_gaps));
}

// the `bytes` bytes at `text` that start with a word, and the bytes of that word
static size_t editor_word(const char *text, size_t bytes)
{
    return EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text, .cap = bytes, .other = s_gaps,
                      .other_cap = sizeof(s_gaps));
}

// The new place of a drag laid against the `instance` line of the text, inside the call that reads the text. The
// line holds the word `instance`, the object, then x and y. The span from x to y takes the new place
static void editor_line_read(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write that the drag gave
    GameEditorWrite *const write = (GameEditorWrite *)args->context;
    if (write->at >= args->length)
    {
        return;
    }
    const char *const line = args->text + write->at;
    const size_t rest = (size_t)(args->length - write->at);
    const char *const end = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = line, .cap = rest, .byte = '\n');
    // the end of a line is inside the text, after its start
    const size_t bytes = (end != NULL) ? (size_t)(end - line) : rest;
    size_t at = editor_word(line, bytes);
    at += editor_gap(line + at, bytes - at);
    at += editor_word(line + at, bytes - at);
    at += editor_gap(line + at, bytes - at);
    const size_t from = at;
    at += editor_word(line + at, bytes - at);
    at += editor_gap(line + at, bytes - at);
    at += editor_word(line + at, bytes - at);
    VerbaLinea put = mmgr_line_over(write->put, CLI_GAME_EDITOR_LINE_BYTES);
    mmgr_line_decimal_signed(&put, write->x);
    mmgr_line_ch(&put, ' ');
    mmgr_line_decimal_signed(&put, write->y);
    write->length = mmgr_line_finish(&put);
    write->from = from;
    write->to = at;
    write->differs =
        ((at - from) != write->length) || (EMBED_CALL(memor.cmp, MemoriaCfg, .src = line + from, .other = write->put,
                                                      .bytes = (embed_word)write->length) != 0);
}

// `pixels` of the window in whole pixels of the game, rounded down
static long long editor_in_game(int pixels)
{
    const long long scale = (s_editor.runner.scale != 0u) ? (long long)s_editor.runner.scale : 1LL;
    const long long whole = pixels / scale;
    return ((pixels < 0) && ((whole * scale) != pixels)) ? (whole - 1LL) : whole;
}

int cli_game_editor_moved(const CliGameEditorCfg *args)
{
    if ((s_editor.held == 0u) || (s_editor.running == 0u) || (s_editor.selected == CLI_GAME_EDITOR_NONE))
    {
        return 0;
    }
    const Reddo2dPlacement *const placement = &s_editor.runner.play.game.placements[s_editor.selected];
    GameEditorWrite write = {
        .x = ((long long)s_editor.start_x >> REDDO2D_FIXED_SHIFT) + editor_in_game(args->x - s_editor.pressed_x),
        .y = ((long long)s_editor.start_y >> REDDO2D_FIXED_SHIFT) + editor_in_game(args->y - s_editor.pressed_y),
        .at = placement->at,
    };
    const unsigned int line = placement->line;
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = s_editor.key, .each = editor_line_read,
                     .context = &write);
    if (!write.differs || (line == 0u))
    {
        return 0;
    }
    // The words of an `instance` line before its place are names of the game, and their bytes are their units
    const ViewInput replaced = {.type = VIEW_REPLACE,
                                .text = write.put,
                                .length = write.length,
                                .from = {(unsigned long long)line - 1ULL, write.from},
                                .to = {(unsigned long long)line - 1ULL, write.to},
                                .drag = (s_editor.written != 0u) ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
    const int taken = EMBED_CALL(view_input_table.input, ViewInputCfg, .key = s_editor.key, .input = &replaced,
                                 .err_msg = &err_msg) != 0;
    s_editor.written = (taken || (s_editor.written != 0u)) ? 1u : 0u;
    return taken;
}

void cli_game_editor_released(const CliGameEditorCfg *args)
{
    (void)args;
    s_editor.held = 0u;
    s_editor.written = 0u;
}

int cli_game_editor_row(const CliPreviewImageCfg *args)
{
    const Raster *const view = &s_editor.runner.view;
    const int inside = (s_editor.running != 0u) && (args->y < view->height) && (args->x <= view->width) &&
                       (args->width <= view->width - args->x);
    if (!inside)
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->out,
               .src = view->pixels + ((unsigned long long)args->y * view->width) + args->x,
               .bytes = (unsigned long long)args->width * sizeof(Color));
    return 1;
}
