// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_editor.c: the editor of a .game (game_editor.h). One editor is open at a time, on the thread of the window. Its
// runner takes its cells from the owner of the editor, and a close gives each one back.
//
// The shape copies the game of the preview (ui/cli/src/preview/preview_game.c): the refusal, the scale and the draw.
// The read of the text copies the bake of r2d (ui/r2d/r2d.c): the serial of the text tells a change
#include "game_editor.h"
#include "../r2d_text.h"
#include "game_part.h"

static GameEditor s_editor = {.made_kind = R2D_GAME_EDITOR_NONE};
static GameBatches s_batches = {.selected = R2D_GAME_EDITOR_NONE, .lens = {.scale = 1u, .shrink = 1u}};
static GameBodies s_bodies = {.count = 0u};
static GameCamera s_camera = {.nearest = GAME_ZOOM_NEAREST, .farthest = GAME_ZOOM_FARTHEST};
// a mark for each instance that a command of the camera takes
static unsigned char s_camera_marks[REDDO2D_INSTANCES];
// the clipboard, which lasts from one copy to the next
static GameCopyBlock s_clipboard;
// the place of each instance among the instances of the new text
static unsigned int s_copy_places[REDDO2D_INSTANCES];
// 1 for each instance that goes out with Delete, or for each one of the new text that a paste selects
static unsigned char s_copy_marks[REDDO2D_INSTANCES];
// the line of each instance of the game in the block, or REDDO2D_NONE
static unsigned int s_line[REDDO2D_INSTANCES];
// 1 for each instance that is a top of the block
static unsigned char s_block_tops[REDDO2D_INSTANCES];
// the place of each instance among the instances of the new text
static unsigned int s_create_places[REDDO2D_INSTANCES];
// 1 for each instance that goes below the new parent
static unsigned char s_parent_tops[REDDO2D_INSTANCES];
// the place of each instance among the instances of the new text
static unsigned int s_parent_places[REDDO2D_INSTANCES];
// The frame with the texts of the game over it. Then its mean, with no pixels while one pixel of the frame is one pixel
// of the window
static GameFrameCell s_frame;
static GameFrameCell s_mean;
static GameInspector s_inspector = {.editing = R2D_GAME_EDITOR_NONE, .instance = REDDO2D_NONE};
static Reddo2dGameKey s_inspector_keys[REDDO2D_GAME_KEYS];
static GameInspectorGroup s_inspector_group;
static Reddo2dGameKey s_group_keys[REDDO2D_GAME_KEYS];
static Reddo2dGameKey s_others[REDDO2D_GAME_KEYS];
static GameLayerRows s_layer_rows;
static GameLive s_live;
static GameNestOrder s_order;
static OrderGroup s_groups[REDDO2D_INSTANCES + 1u];
// the group that each line which moves goes to
static unsigned int s_goes[REDDO2D_INSTANCES];
static GameNested s_nested;
static GameOptions s_options = {.on = {1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1}};
static GamePlay s_play;
static GameProfiler s_profiler = {.selected = R2D_GAME_EDITOR_NONE};
static GameRegion s_region;
static GameRename s_rename;
static GameSections s_sections;
static GameShape s_shape = {.selected = R2D_GAME_EDITOR_NONE};
static GameSnap s_snap = {.snap = {.on = {1, 0, 0, 0, 0, 0},
                                   .value = {R2D_SNAP_GRID, R2D_SNAP_GRID, R2D_SNAP_GRID / 2.0, R2D_SNAP_GRID / 2.0,
                                             15.0, 0.25, 0.25, 0.0, 0.0, 0.0}}};
static GameTexts s_texts = {.rooted = 0u};
static GameTool s_tool = {.tool = R2D_SCENE_TOOL_MOVE};
static GameToolGroup s_tool_group;
static GameTree s_tree;
// The states of the instances by their places in the new text, and the count of those places. They last from a write of
// the editor to its read. The first GAME_TREE_STATES bits are the states of the instance, and the others are those of
// the light that it carries
static unsigned short s_moved[REDDO2D_INSTANCES];
static unsigned int s_moved_count;
// The identity of each instance with a name, by its place in the text, and 0 for one with none. The first table is of
// this read, and the second one is of the last read
static unsigned long long s_named[REDDO2D_INSTANCES];
static unsigned long long s_named_before[REDDO2D_INSTANCES];
// The digest of the name of each instance's object, by the place of the instance in the last text
static unsigned long long s_objects[REDDO2D_INSTANCES];

// the records again, as the modules read them and write them
static const GamePartState s_part_state = {
    .editor = &s_editor,
    .batches = &s_batches,
    .bodies = &s_bodies,
    .camera = &s_camera,
    .camera_marks = s_camera_marks,
    .clipboard = &s_clipboard,
    .copy_places = s_copy_places,
    .copy_marks = s_copy_marks,
    .create_places = s_create_places,
    .parent_tops = s_parent_tops,
    .parent_places = s_parent_places,
    .frame = &s_frame,
    .mean = &s_mean,
    .inspector = &s_inspector,
    .inspector_keys = s_inspector_keys,
    .inspector_group = &s_inspector_group,
    .group_keys = s_group_keys,
    .others = s_others,
    .layer_rows = &s_layer_rows,
    .live = &s_live,
    .order = &s_order,
    .groups = s_groups,
    .goes = s_goes,
    .nested = &s_nested,
    .options = &s_options,
    .play = &s_play,
    .profiler = &s_profiler,
    .region = &s_region,
    .rename = &s_rename,
    .sections = &s_sections,
    .shape = &s_shape,
    .snap = &s_snap,
    .texts = &s_texts,
    .tool = &s_tool,
    .tool_group = &s_tool_group,
    .tree = &s_tree,
    .moved = s_moved,
    .moved_count = &s_moved_count,
    .named = s_named,
    .named_before = s_named_before,
    .objects = s_objects,
    .line = s_line,
    .block_tops = s_block_tops,
};
static const GamePartOwns s_part_owns = {
    .editor = &s_editor,
    .batches = &s_batches,
    .bodies = &s_bodies,
    .camera = &s_camera,
    .camera_marks = s_camera_marks,
    .clipboard = &s_clipboard,
    .copy_places = s_copy_places,
    .copy_marks = s_copy_marks,
    .create_places = s_create_places,
    .parent_tops = s_parent_tops,
    .parent_places = s_parent_places,
    .frame = &s_frame,
    .mean = &s_mean,
    .inspector = &s_inspector,
    .inspector_keys = s_inspector_keys,
    .inspector_group = &s_inspector_group,
    .group_keys = s_group_keys,
    .others = s_others,
    .layer_rows = &s_layer_rows,
    .live = &s_live,
    .order = &s_order,
    .groups = s_groups,
    .goes = s_goes,
    .nested = &s_nested,
    .options = &s_options,
    .play = &s_play,
    .profiler = &s_profiler,
    .region = &s_region,
    .rename = &s_rename,
    .sections = &s_sections,
    .shape = &s_shape,
    .snap = &s_snap,
    .texts = &s_texts,
    .tool = &s_tool,
    .tool_group = &s_tool_group,
    .tree = &s_tree,
    .moved = s_moved,
    .moved_count = &s_moved_count,
    .named = s_named,
    .named_before = s_named_before,
    .objects = s_objects,
    .line = s_line,
    .block_tops = s_block_tops,
};
// the ring of the state changes, and those changes as its jobs
static JobRing s_part_ring = JOB_RING_INIT(s_part_ring);
static const GamePartJobs s_part_jobs;
static const GamePart s_part = {.jobs = &s_part_jobs, .state = &s_part_state, .owns = &s_part_owns};

// The text of the view of the file at the whole path `path` given to `each` with `context`, as Reddo2dOpenTexts gives
// it. The answer is 1, or 0 where no view of the file is open
static int game_texts_each(const char *path, void (*each)(const EachTextLengthCfg *args), void *context);

// the next frame due, where nothing else asks for one
static void editor_owed(void)
{
    s_editor.owed = 1u;
}

// The instance of the selection taken from the Hierarchy. It is that of an instance or of its carried light, and
// R2D_GAME_EDITOR_NONE for each other kind
static void editor_followed(void)
{
    const R2dGameTreeRow row = game_editor_picked(&s_part);
    const int instance = (row.kind == R2D_GAME_TREE_INSTANCE) || (row.kind == R2D_GAME_TREE_CARRIED);
    s_editor.selected = instance ? row.index : R2D_GAME_EDITOR_NONE;
}

// The refusal `answer` of the file `path` at the line `line`, 0 for none, written as a compiler gives a fault. The
// rows of the Hierarchy go off show with the game
static void editor_refused(const char *path, unsigned int line, unsigned int answer)
{
    game_part_tree_hidden(&s_part, &(R2dGameTreeCfg){.at = 0u});
    VerbaLinea text = mmgr_line_over(s_editor.refusal, R2D_GAME_EDITOR_REFUSAL_BYTES);
    mmgr_line_put(&text, path);
    if (line != 0u)
    {
        mmgr_line_ch(&text, ':');
        mmgr_line_decimal(&text, line, 1u);
    }
    mmgr_line_put(&text, ": ");
    mmgr_line_put(&text, EMBED_CALL(reddo2d_answer.reason, Reddo2dAnswerCfg, .answer = answer, .game = 1u));
    const embed_word length = mmgr_line_finish(&text);
    // a refusal is at most R2D_GAME_EDITOR_REFUSAL_BYTES, which an unsigned int holds
    s_editor.refusal_length = (unsigned int)length;
    s_editor.cell_refused = (answer == REDDO2D_NO_CELL) ? 1u : 0u;
    // the console has the refusal of the first read, and a read again for the same reason adds no line
    if ((s_editor.cell_refused == 0u) || (s_editor.retried == 0u))
    {
        EMBED_CALL(r2d_console.put, R2dConsoleCfg, .text = s_editor.refusal, .length = length);
    }
}

// the marks of a game that no longer runs taken back, with the cell of its frame
static void editor_stopped(void)
{
    s_editor.running = 0u;
    game_live_begun(&s_part, &(GameLiveCfg){.runner = EMBED_NULL});
    game_nested_read(&s_part, &(GameNestedCfg){.game = EMBED_NULL});
    game_frame_cleared(&s_part, &(GameFrameCfg){.runner = EMBED_NULL});
    game_batch_cleared(&s_part, &(GameBatchCfg){.runner = EMBED_NULL});
    game_body_cleared(&s_part, &(GameBodyCfg){.world = EMBED_NULL});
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
    s_editor.cell_refused = 0u;
}

// The rows of the Hierarchy read from the game, for the room of the world. Where the game no longer has the
// selected statement, the room becomes the selection
static void editor_tree_read(void)
{
    const unsigned int kind = game_editor_picked(&s_part).kind;
    s_editor.room = s_editor.runner.world.room;
    game_part_tree_read(&s_part, &(R2dGameTreeCfg){.play_read = &s_editor.runner.play, .room = s_editor.room});
    if (game_editor_picked(&s_part).kind != kind)
    {
        game_editor_unselected(&s_part);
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
    if (instance && game_part_picks_activated(&s_part, &(R2dGamePicksCfg){.index = s_editor.made_index}))
    {
        editor_followed();
    }
    else
    {
        game_editor_chosen(&s_part, s_editor.made_kind, s_editor.made_index);
    }
    s_editor.made_kind = R2D_GAME_EDITOR_NONE;
}

// The game of the text `args` begun into the runner with the view `seen` of the Scene, or with the view of the game
// where `seen` is EMBED_NULL. The answer is that of the runner, with the file and the line of a refusal in `refused`
// and `line`
static unsigned int editor_begun(const EachTextLengthCfg *args, const Reddo2dRunnerSeen *seen, const char **refused,
                                 unsigned int *line)
{
    *refused = s_editor.path;
    *line = 0u;
    game_texts_begun(&s_part, &(GameTextsCfg){.key = s_editor.key, .path = s_editor.path});
    // a text of a game is 64 MiB at most, which an unsigned int holds
    return (args->length > REDDO2D_FILE_BYTES)
               ? REDDO2D_TOO_LARGE
               : EMBED_CALL(reddo2d_runner.begun, Reddo2dRunnerCfg, .runner = &s_editor.runner, .path = s_editor.path,
                            .text = args->text, .length = (unsigned int)args->length, .owner = g_game_editor_owner,
                            .width = game_editor_inside(&s_part, s_editor.width),
                            .height = game_editor_inside(&s_part, s_editor.height), .width_max = ~0u, .height_max = ~0u,
                            .open_texts = game_texts_each, .path_out = refused, .line_out = line, .seen = seen,
                            .scale = s_editor.lens.scale);
}

// The whole text of the view made into the game, inside the call that reads the text. The game that ran before ends
// first. The runner holds the world as it begins, and the sounds go on where the game plays. The runner can refuse
// a game at the zoom of the Scene. That game begins with its own view, and the next view of the editor finds the zoom
// that the game takes
static void editor_text_read(const EachTextLengthCfg *args)
{
    (void)args->context;
    editor_ended();
    game_part_tree_lifted(&s_part, &(R2dGameTreeCfg){.at = 0u});
    const char *refused = s_editor.path;
    unsigned int line = 0u;
    const int scene = s_editor.seen.width != 0u;
    unsigned int answer = editor_begun(args, scene ? &s_editor.seen : EMBED_NULL, &refused, &line);
    if (scene && (answer != REDDO2D_READ))
    {
        const unsigned int first = answer;
        answer = editor_begun(args, EMBED_NULL, &refused, &line);
        s_editor.seen = (Reddo2dRunnerSeen){0};
        // the game takes its own view, and thus the zoom of the Scene is the reason of the refusal
        if ((answer == REDDO2D_READ) && !game_camera_refused(&s_part, &(GameCameraCfg){.runner = EMBED_NULL}))
        {
            EMBED_CALL(reddo2d_runner.ended, Reddo2dRunnerCfg, .runner = &s_editor.runner);
            answer = first;
        }
    }
    game_texts_kept(&s_part, &(GameTextsCfg){.play_read = &s_editor.runner.play,
                                             .path = (answer == REDDO2D_READ) ? EMBED_NULL : refused});
    if (answer == REDDO2D_READ)
    {
        s_editor.running = 1u;
        editor_owed();
        game_nested_read(&s_part, &(GameNestedCfg){.game = &s_editor.runner.play.game});
        EMBED_CALL(reddo2d_runner.held, Reddo2dRunnerCfg, .runner = &s_editor.runner);
        // the hold sets the clock that the share of the table reads, and thus the table follows it
        game_live_begun(&s_part, &(GameLiveCfg){.runner = &s_editor.runner});
        if (game_part_editor_playing(&s_part, &(R2dGameEditorCfg){.key = EMBED_NULL}))
        {
            EMBED_CALL(reddo2d_runner.sounded, Reddo2dRunnerCfg, .runner = &s_editor.runner,
                       .sound = game_play_sound(&s_part, &(GamePlayCfg){.runner = EMBED_NULL}));
        }
        game_body_read(&s_part, &(GameBodyCfg){.world = &s_editor.runner.world});
        editor_tree_read();
        editor_made();
        const GameShapeCfg shape = game_editor_shape(&s_part, s_editor.key);
        game_shape_read(&s_part, &shape);
        game_editor_inspected(&s_part, args->text, args->length);
    }
    else
    {
        game_shape_cleared(&s_part, &(GameShapeCfg){.game = EMBED_NULL});
        game_inspector_cleared(&s_part, &(GameInspectorCfg){.game = EMBED_NULL});
        editor_refused(refused, line, answer);
        s_editor.made_kind = R2D_GAME_EDITOR_NONE;
    }
    game_part_tree_placed(&s_part, &(R2dGameTreeCfg){.at = 0u});
}

// the camera of the Scene with no place, and no view of the Scene
static void editor_camera_cleared(void)
{
    game_camera_cleared(&s_part, &(GameCameraCfg){.runner = EMBED_NULL});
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
    game_snap_cleared(&s_part, &(GameSnapCfg){.runner = EMBED_NULL});
    game_profile_cleared(&s_part, &(GameProfileCfg){.runner = EMBED_NULL});
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_editor.key, .src = args->key, .cap = NAME_MAX_LEN);
    s_editor.read = 0u;
    game_editor_unselected(&s_part);
    game_part_tree_cleared(&s_part, &(R2dGameTreeCfg){.at = 0u});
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
    game_editor_unselected(&s_part);
    game_part_tree_cleared(&s_part, &(R2dGameTreeCfg){.at = 0u});
}

// The steps that the world owes while the game plays. A world that ends begins again at the next step of the editor. 1
// where the world moved
static int editor_moved(void)
{
    const unsigned int due =
        (s_editor.running != 0u) ? game_play_due(&s_part, &(GamePlayCfg){.runner = &s_editor.runner}) : 0u;
    if (due == 0u)
    {
        return 0;
    }
    game_profile_begun(&s_part, &(GameProfileCfg){.runner = &s_editor.runner});
    unsigned int ended = 0u;
    for (unsigned int step = 0u; (step < due) && (ended == 0u); step += 1u)
    {
        ended = EMBED_CALL(reddo2d_runner.stepped, Reddo2dRunnerCfg, .runner = &s_editor.runner);
    }
    editor_owed();
    s_editor.read = (ended != 0u) ? 0u : s_editor.read;
    game_live_owed(&s_part, &(GameLiveCfg){.runner = EMBED_NULL});
    game_editor_room_followed(&s_part);
    return 1;
}

int r2d_game_editor_step(const R2dGameEditorCfg *args)
{
    R2dTextMarks marks;
    const int open = (s_editor.key[0] != '\0') && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_editor.key,
                                                             .other = args->key, .cap = NAME_MAX_LEN);
    if (!open || !r2d_text_marks(s_editor.key, &marks))
    {
        return 0;
    }
    const int again = game_play_again(&s_part, &(GamePlayCfg){.runner = EMBED_NULL});
    const int same = marks.serial == s_editor.serial;
    // a game that the pool had no cell for reads again at each step, until the pool has the cells
    s_editor.retried = (same && (s_editor.cell_refused != 0u)) ? 1u : 0u;
    if (!again && (s_editor.retried == 0u) && (s_editor.read != 0u) && same &&
        !game_texts_changed(&s_part, &(GameTextsCfg){.play_read = &s_editor.runner.play}))
    {
        EMBED_CALL(audio.stated, AudioCfg, .mixer = &s_editor.runner.mixer,
                   .state = game_play_sound(&s_part, &(GamePlayCfg){.runner = EMBED_NULL}));
        return editor_moved();
    }
    s_editor.serial = marks.serial;
    s_editor.read = 1u;
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_editor.path, .src = args->path, .cap = PATH_MAX_LEN);
    (void)EMBED_CALL(r2d_text.whole, R2dTextCfg, .key = s_editor.key, .each = editor_text_read, .context = EMBED_NULL);
    return (s_editor.retried == 0u) || (s_editor.cell_refused == 0u);
}

// The view of the Scene of the call `args` into the editor, by the camera. The answer is its whole scale
static unsigned int editor_looked(const R2dGameEditorCfg *args)
{
    game_camera_looked(&s_part, &(GameCameraCfg){.runner = &s_editor.runner,
                                                 .width = game_editor_room(args->width),
                                                 .height = game_editor_room(args->height),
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
    s_editor.seen = (args->camera != 0) ? (Reddo2dRunnerSeen){.width = game_editor_room(args->width),
                                                              .height = game_editor_room(args->height),
                                                              .clear = args->ground}
                                        : (Reddo2dRunnerSeen){0};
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
    const unsigned int fit =
        EMBED_CALL(reddo2d_runner.scale, Reddo2dRunnerCfg, .runner_read = &s_editor.runner,
                   .width = game_editor_room(s_editor.width), .height = game_editor_room(s_editor.height));
    const int asked = !scene && (s_editor.scale != 0u) && (s_editor.scale != s_editor.scale_refused);
    s_editor.seen = (Reddo2dRunnerSeen){0};
    const unsigned int whole = scene ? editor_looked(args) : (asked ? s_editor.scale : fit);
    if ((whole == s_editor.runner.scale) && game_editor_still(&s_part, scene))
    {
        return;
    }
    editor_owed();
    const Reddo2dRunnerCfg view = {.runner = &s_editor.runner,
                                   .seen = scene ? &s_editor.seen : EMBED_NULL,
                                   .scale = whole,
                                   .width_max = ~0u,
                                   .height_max = ~0u};
    if (reddo2d_runner.moved(&view))
    {
        return;
    }
    game_frame_cleared(&s_part, &(GameFrameCfg){.runner = EMBED_NULL});
    game_part_tree_lifted(&s_part, &(R2dGameTreeCfg){.at = 0u});
    const unsigned int answer = reddo2d_runner.rescaled(&view);
    game_part_tree_placed(&s_part, &(R2dGameTreeCfg){.at = 0u});
    if (answer != REDDO2D_READ)
    {
        // the refused runner gave back its cells, and its play keeps the path and the line of the refusal
        editor_stopped();
        game_shape_cleared(&s_part, &(GameShapeCfg){.game = EMBED_NULL});
        game_inspector_cleared(&s_part, &(GameInspectorCfg){.game = EMBED_NULL});
        game_texts_kept(&s_part,
                        &(GameTextsCfg){.play_read = &s_editor.runner.play, .path = s_editor.runner.play.game_path});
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
    game_live_owed(&s_part, &(GameLiveCfg){.runner = EMBED_NULL});
    if (game_live_plays(&s_part, &(GameLiveCfg){.runner = EMBED_NULL}))
    {
        game_body_read(&s_part, &(GameBodyCfg){.world = &s_editor.runner.world,
                                               .live = 1,
                                               .share = EMBED_CALL(reddo2d_runner.share, Reddo2dRunnerCfg,
                                                                   .runner_read = &s_editor.runner)});
    }
    const int lit = game_part_scene_options_on(&s_part, &(R2dSceneOptionsCfg){.at = R2D_OPTION_LIT});
    Reddo2dSceneHidden hidden = {.room = s_editor.room, .unlit = lit ? 0u : 1u};
    const int hides = game_part_tree_hides(&s_part, &(R2dGameTreeCfg){.hidden_out = &hidden}) || !lit;
    if (!game_frame_drawn(&s_part, &(GameFrameCfg){.runner = &s_editor.runner,
                                                   .shrink = game_editor_lens(&s_part).shrink,
                                                   .hidden = hides ? &hidden : EMBED_NULL}))
    {
        editor_ended();
        editor_refused(s_editor.path, 0u, REDDO2D_NO_CELL);
        return;
    }
    game_batch_read(&s_part, &(GameBatchCfg){.runner = &s_editor.runner});
    game_profile_kept(&s_part, &(GameProfileCfg){.runner = &s_editor.runner});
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
    const GameLens lens = game_editor_lens(&s_part);
    const Reddo2dWorld *const world = &s_editor.runner.world;
    const int runs = s_editor.running != 0u;
    shown->width = runs ? (s_editor.runner.shown->width / lens.shrink) : 0u;
    shown->height = runs ? (s_editor.runner.shown->height / lens.shrink) : 0u;
    shown->shrink = runs ? lens.shrink : 1u;
    const Reddo2dGame *const game = &s_editor.runner.play.game;
    // a view of a game has REDDO2D_VIEW_MOST pixels on a side at most, and thus it holds in 16.16
    shown->view = runs ? game_editor_framed(&lens, world->view_x, world->view_y, REDDO2D_FIXED(game->view_width),
                                            REDDO2D_FIXED(game->view_height))
                       : (CompositorRect){0, 0, 0, 0};
    const long long margin_x = 2LL * REDDO2D_FIXED((int)s_editor.runner.fit.margin_x);
    const long long margin_y = 2LL * REDDO2D_FIXED((int)s_editor.runner.fit.margin_y);
    shown->visible = runs
                         ? game_editor_framed(&lens, world->view_x - (margin_x / 2LL), world->view_y - (margin_y / 2LL),
                                              world->view_width + margin_x, world->view_height + margin_y)
                         : (CompositorRect){0, 0, 0, 0};
    shown->room = runs ? game_editor_framed(&lens, 0LL, 0LL, world->room_width, world->room_height)
                       : (CompositorRect){0, 0, 0, 0};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = shown->refusal, .src = s_editor.refusal, .bytes = s_editor.refusal_length);
    shown->refusal_length = s_editor.refusal_length;
    shown->scale = (s_editor.running != 0u) ? s_editor.runner.scale : 0u;
    shown->handles = (s_editor.running != 0u) ? s_editor.runner.play.game.count.placements : 0u;
    shown->selected = (s_editor.running != 0u) ? s_editor.selected : R2D_GAME_EDITOR_NONE;
    game_inspector_shown(&s_part, &(GameInspectorCfg){.shown_out = shown});
    GameShapeCfg shape = game_editor_shape(&s_part, s_editor.key);
    shape.shown_out = shown;
    game_shape_shown(&s_part, &shape);
    game_body_shown(&s_part, &(GameBodyCfg){.shown_out = shown});
    game_batch_shown(&s_part, &(GameBatchCfg){.shown_out = shown, .lens = &lens});
    game_profile_shown(&s_part, &(GameProfileCfg){.shown_out = shown});
    shown->playing = (unsigned int)game_part_editor_playing(&s_part, &(R2dGameEditorCfg){.key = EMBED_NULL});
}

void r2d_game_editor_batched(const R2dGameEditorCfg *args)
{
    game_editor_let_go(&s_part);
    if (game_profile_open(&s_part, &(GameProfileCfg){.runner = EMBED_NULL}))
    {
        game_part_editor_profiled(&s_part, args);
    }
    game_batch_turned(&s_part, &(GameBatchCfg){.runner = EMBED_NULL});
    // the next view draws the frame again, and the batches read that draw
    editor_owed();
}

void r2d_game_editor_profiled(const R2dGameEditorCfg *args)
{
    game_part_editor_profiled(&s_part, args);
}

int r2d_game_editor_profiling(const R2dGameEditorCfg *args)
{
    return game_part_editor_profiling(&s_part, args);
}

int r2d_game_editor_moving(const R2dGameEditorCfg *args)
{
    (void)args;
    return (s_editor.running != 0u) && game_play_moving(&s_part, &(GamePlayCfg){.runner = EMBED_NULL});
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
    return (s_editor.running != 0u) && game_handle_of(&s_part, &(GameHandleCfg){
                                                                   .runner = &s_editor.runner,
                                                                   .lens = game_editor_lens(&s_part),
                                                                   .index = args->index,
                                                                   .handle_out = args->handle_out,
                                                               });
}

int r2d_game_editor_point(const R2dGameEditorCfg *args)
{
    GameShapeCfg shape = game_editor_shape(&s_part, s_editor.key);
    shape.index = args->index;
    shape.point_out = args->point_out;
    return game_shape_point(&s_part, &shape);
}

int r2d_game_editor_body(const R2dGameEditorCfg *args)
{
    return game_body_body(&s_part, &(GameBodyCfg){.world = &s_editor.runner.world,
                                                  .lens = game_editor_lens(&s_part),
                                                  .index = args->index,
                                                  .body_out = args->body_out});
}

int r2d_game_editor_pressed(const R2dGameEditorCfg *args)
{
    return game_part_editor_pressed(&s_part, args);
}

int r2d_game_editor_chosen(const R2dGameEditorCfg *args)
{
    if (!game_part_picks_joined(&s_part, &(R2dGamePicksCfg){.at = args->index, .how = args->how}))
    {
        return 0;
    }
    game_editor_selection_begun(&s_part);
    return 1;
}

int r2d_scene_snap_run(const R2dSceneSnapCfg *args)
{
    return game_part_scene_snap_run(&s_part, args);
}

int r2d_scene_snap_grid(const R2dSceneSnapCfg *args)
{
    return game_part_scene_snap_grid(&s_part, args);
}

int r2d_game_editor_commanded(const R2dGameEditorCfg *args)
{
    return game_part_editor_commanded(&s_part, args);
}

int r2d_game_nest_takes(const R2dGameNestCfg *args)
{
    GameNestCfg nest = game_editor_nest(&s_part, EMBED_NULL);
    return game_nest_rowed(&s_part, &nest, args) && game_nest_placeable(&s_part, &nest);
}

int r2d_game_nest_dropped(const R2dGameNestCfg *args)
{
    GameNestCfg nest = game_editor_nest(&s_part, EMBED_NULL);
    const int written = game_nest_rowed(&s_part, &nest, args) && game_nest_written(&s_part, &nest);
    s_editor.made_kind = written ? R2D_GAME_TREE_INSTANCE : s_editor.made_kind;
    return written;
}

int r2d_game_editor_barred(const R2dGameEditorCfg *args)
{
    return game_part_editor_barred(&s_part, args);
}

int r2d_game_editor_created(const R2dGameEditorCfg *args)
{
    const GameNestCfg nest = game_editor_nest(&s_part, args->name);
    if (game_nest_named(&nest))
    {
        const int nested = game_nest_commanded(&s_part, &nest);
        s_editor.made_kind = nested ? R2D_GAME_TREE_INSTANCE : s_editor.made_kind;
        return nested ? R2D_GAME_EDITOR_WRITTEN : R2D_GAME_EDITOR_TAKEN;
    }
    const GameCopyCfg copy = game_editor_copy(&s_part, args->name);
    if (game_copy_named(&copy))
    {
        return game_copy_written(&s_part, &copy) ? R2D_GAME_EDITOR_WRITTEN : R2D_GAME_EDITOR_TAKEN;
    }
    GameCreateCfg create = game_editor_create(&s_part, args->name);
    if (!game_create_named(&create))
    {
        return R2D_GAME_EDITOR_PASSED;
    }
    create.kind_out = &s_editor.made_kind;
    create.index_out = &s_editor.made_index;
    if (!game_create_written(&s_part, &create))
    {
        s_editor.made_kind = R2D_GAME_EDITOR_NONE;
        return R2D_GAME_EDITOR_TAKEN;
    }
    return R2D_GAME_EDITOR_WRITTEN;
}

int r2d_game_editor_moved(const R2dGameEditorCfg *args)
{
    return game_part_editor_moved(&s_part, args);
}

int r2d_scene_tool_gizmo(const R2dSceneToolCfg *args)
{
    GameToolCfg tool = game_editor_tool(&s_part, s_editor.key, args->size);
    tool.gizmo_out = args->gizmo_out;
    return !game_editor_listed(&s_part) && (tool.index != R2D_GAME_EDITOR_NONE) &&
           (game_editor_picked(&s_part).off == 0u) && game_tool_gizmo(&s_part, &tool);
}

void r2d_game_editor_released(const R2dGameEditorCfg *args)
{
    game_part_editor_released(&s_part, args);
}

unsigned int r2d_game_region_marked(const R2dGameRegionCfg *args)
{
    (void)args;
    const int shows = (s_editor.running != 0u) && !game_editor_listed(&s_part);
    return shows ? game_region_marks(&s_part, &(R2dGameRegionCfg){.runner = &s_editor.runner}) : 0u;
}

int r2d_game_region_outlined(const R2dGameRegionCfg *args)
{
    R2dGameRegionCfg region = *args;
    region.runner = &s_editor.runner;
    region.lens = game_editor_lens(&s_part);
    return game_region_outline(&s_part, &region);
}

void r2d_game_editor_eyed(const R2dGameEditorCfg *args)
{
    game_part_editor_eyed(&s_part, args);
}

void r2d_game_editor_isolated(const R2dGameEditorCfg *args)
{
    game_part_editor_isolated(&s_part, args);
}

void r2d_game_editor_eyes_opened(const R2dGameEditorCfg *args)
{
    (void)args;
    game_part_tree_opened(&s_part, &(R2dGameTreeCfg){.at = 0u});
    editor_owed();
}

unsigned long long r2d_scene_state_room(const R2dSceneStateCfg *args)
{
    return game_state_room(args);
}

int r2d_scene_state_written(const R2dSceneStateCfg *args)
{
    if ((s_editor.running == 0u) || (game_part_tree_states(&s_part, &(R2dGameTreeCfg){.at = 0u}) == 0u))
    {
        return 0;
    }
    game_state_written(&s_part, args);
    return 1;
}

int r2d_scene_state_read(const R2dSceneStateCfg *args)
{
    if ((s_editor.running == 0u) || (game_part_tree_states(&s_part, &(R2dGameTreeCfg){.at = 0u}) == 0u))
    {
        return 0;
    }
    game_state_read(&s_part, args);
    editor_owed();
    return 1;
}

void r2d_scene_options_switched(const R2dSceneOptionsCfg *args)
{
    game_options_switched(&s_part, args);
    editor_owed();
}

int r2d_game_editor_keyed(const R2dGameEditorCfg *args)
{
    return game_part_editor_keyed(&s_part, args);
}

// The commands that place the selected instance (game_editor.h). A place goes in through the write of a
// drag, as a push on the grid does (game_editor.c). A parent and its children go in through the write of a name
// (game_editor.h). The module takes no memory

// The light batches of the frame in the game editor (game_editor.h). The read takes the lamps and the
// caster edges that the last draw gave to the surface of the compositor. Two layers side by side are in one batch where
// each lamp and each edge acts on both or on neither.
//
// The table holds each row that the room can have, at a bound that the build knows. The counts of a row come once, at
// the read. The edges of the selected lamp come from the compositor at each show

int r2d_game_editor_batching(const R2dGameEditorCfg *args)
{
    (void)args;
    return s_batches.open != 0u;
}

int r2d_game_editor_edge(const R2dGameEditorCfg *args)
{
    return game_part_editor_edge(&s_part, args);
}

// The bodies of the physics of the room in the game editor (game_editor.h). The read asks the world to put
// each ragdoll at the pose of its instance, then keeps a box for each instance with a mask. A ragdoll then gives a bone
// for each point with a parent, and two limits for each joint with a range. The table holds each body that the room can
// have, at a bound that the build knows

// The camera of the Scene (game_editor.h), with the calls of the editor that move it (game_editor.h).
// Its state is one static record, as that of the play is (game_editor.c).
//
// The camera keeps the place of the room at the middle of the Scene. Thus a new size of the panel shows more of the
// room on each side alike. The top left of the frame is a whole pixel of the raster, and no line of the room blurs.
// The steps of the zoom and the frame of a zoom keep no state, and they are in game_zoom.c

int game_camera_place(const GameCameraCfg *args)
{
    return game_part_camera_place(&s_part, args);
}

int game_camera_middle(const GameCameraCfg *args)
{
    return game_part_camera_middle(&s_part, args);
}

void r2d_game_editor_panned(const R2dGameEditorCfg *args)
{
    if (s_camera.zoom == 0)
    {
        return;
    }
    s_camera.locked = 0u;
    s_camera.x -= game_lens_way(&s_camera.lens, args->x);
    s_camera.y -= game_lens_way(&s_camera.lens, args->y);
}

void r2d_game_editor_zoomed(const R2dGameEditorCfg *args)
{
    game_part_editor_zoomed(&s_part, args);
}

// Cut, Copy, Paste, Duplicate and Delete of an instance (game_editor.h). The clipboard is a static block, as
// that of the keys is (ui/r2d/skeleton/skeleton_editor.c). A duplicate takes a block on the temporary tier,
// and the clipboard stays.
//
// A paste goes in as one replace after the last instance, as a new instance does (game_editor.c). A parent with no name
// gets one with a second replace of the same drag, and thus one undo takes back both.
//
// Paste keeps each top where it is in the room, and so does Paste as Child (Keep World Transform). Paste as Child (Keep
// Local Transform) keeps the values of its line. A duplicate keeps its parent too

// The block of a copy (game_editor.h). A parent stands before its children in the text, and thus
// one pass over the instances finds each one below a top.
//
// The names of the game and those of the block go into one temporary cell at their count, sorted once. A name is a stem
// and a number after a `_`. The records of one stem stand together, and the last of them has the greatest number

// The commands of the menus GameObject and Component (game_editor.h). Each command reads its places
// inside the call that reads the text. It then goes to the view as a replace, as the points of a shape do
// (game_editor.c). A command with two replaces joins them as one drag, and thus one undo takes back both.
//
// The second replace of a command lies before the first in the text. Thus its places stay right after the first.
//
// Create Empty Child puts its instance at the place of the selection, as its child, and a parent with no name gets one.
// Each other new instance goes below the default parent of the Hierarchy, where it has one, and keeps its place in the
// room.
//
// Create Empty Parent has a file of its own (game_editor.c).
//
// A light of the menu GameObject is an instance of a new object that carries a new light. Its lines go after the last
// instance of the file. A global light has no instance, and its line goes before the first light. A blend style has one
// global light on a layer, and thus a new one takes the first blend style that has none.
//
// A component goes on the object of the selected instance. A new light is a spot, as a new Light 2D of Unity is. A new
// caster takes the shape of its sprite. An object with no sprite takes the square of a new freeform light

// Create Empty Parent (game_editor.h). The line of the new parent goes before that of the
// first top, and each top keeps its place in the text. Thus a parent stands before its children.
//
// The new parent has no turn and the scale 1, and the change of a place is then a difference. The span from the first
// top to the last one goes to the view as one replace, as that of a family does (game_editor.c)

// The lines of an instance and of its children, or of the marked instances (game_editor.h). The span
// from the first of the lines to the last one has each line that changes. That span goes to the view as one replace.
//
// A drag can write again before the editor reads the text. The place of the first line is still right then, and so is
// the number of each line. Thus the module finds each later line by its number, from the first one on.
//
// The text between those lines stays. The first read of the text gives the size of the cell. The second read fills it,
// as the write of a parent does (game_editor.c)

// The frame of the room in the game editor (game_editor.h). The draw copies the show of the game
// compositor (ui/reddo2d/game_frame.c) at the scale of the view. The cell of the frame is on the persistent tier.
// The frame lives as long as the game of the editor, as the view of the runner does.
//
// A Scene with a zoom below 1 has a second raster, which holds the mean of each square of the frame. Both rasters take
// their cells at the room that the runner has. Thus a panel that grows by a few pixels takes no new cell. A game with
// an upscale shows its picture in place of its view, and the frame then takes the pixels of that picture

int r2d_game_editor_row(const WindowImageRowCfg *args)
{
    return game_part_editor_row(&s_part, args);
}

// The handles of the instances on the frame (game_editor.h). A place of the room goes onto the frame
// through the lens of the editor

// The inspector of the game editor (game_editor.h, game_editor.h). The keys of each line come from
// the read of the keys of reddo2d (game_keys.c). The rows are a static table at a bound that the build proves.
//
// The write of an edit is in game_editor.c. The rows of a selection of more than one instance come from
// game_editor.c

void r2d_game_editor_folded(const R2dGameEditorCfg *args)
{
    game_part_sections_turned(&s_part, &(R2dGameSectionsCfg){.index = args->index, .every = args->every});
    if ((s_inspector.editing != R2D_GAME_EDITOR_NONE) &&
        !game_part_sections_shows(&s_part, &(R2dGameSectionsCfg){.row = s_inspector.editing}))
    {
        game_inspector_edit_ended(&s_part);
    }
}

int r2d_game_editor_inspected(const R2dGameEditorCfg *args)
{
    const GameProfileCfg profile = {.index = args->index, .row_out = args->row_out};
    if (game_profile_open(&s_part, &profile))
    {
        return game_profile_row(&s_part, &profile);
    }
    const GameBatchCfg batch = {.index = args->index, .row_out = args->row_out};
    return game_batch_open(&s_part, &batch) ? game_batch_row(&s_part, &batch)
                                            : game_inspector_row(&s_part, args->index, args->row_out);
}

int r2d_game_editor_row_pressed(const R2dGameEditorCfg *args)
{
    return game_part_editor_row_pressed(&s_part, args);
}

int r2d_game_editor_typed(const R2dGameEditorCfg *args)
{
    return game_part_editor_typed(&s_part, args);
}

// The lines that the selected instances share in the inspector (game_editor.h). Two
// instances of one object have one line of it, and thus the module lists each line once, in the order of the text.
//
// The write copies that of a family (game_editor.c). The span from the first line to the last one goes to the view as
// one replace, and the text between the lines stays. The first read of the text gives the size of the cell, and the
// second read fills it

// The write of an edit of the inspector (game_editor.h). It finds the place in the
// line in UTF-16 units. Then it sends one replace, and the view takes it as one step of the undo (game_editor.h). The
// module takes no memory

// The rows of the layers of the map of the room (game_editor.h). The places of the keys and of
// the layers come from the keys of the map (map_keys.c), in bytes of its text. The rows are a static table at
// GAME_LAYER_ROWS_EACH for each of REDDO2D_MAP_LAYERS layers: the order of the layer, then its keys.
//
// The write copies the write of the inspector (game_editor.c). It finds the line and the UTF-16 unit of each end of
// its span. Then it sends one replace, and the view takes it as one step of the undo. A move of a layer takes its text
// to the place of another layer with the same parent. The text of the span goes into one cell on the temporary tier,
// and the write gives the cell back

int game_live_written(const GameLiveCfg *args)
{
    return game_part_live_written(&s_part, args);
}

// The rows of an instance in the Inspector while the game plays (game_editor.h). The rows come in
// the order of the words of the `instance` line (game_keys.c): the object, the place, then each key. A table gives the
// variable of each row, and the words of a value go through the grammar of the statements of a game

// The parent of an instance by hand (game_editor.h). The lines of each top and of the instances below it go
// to their new place, as game_editor.c gives it. The span from the first to the last line that changes goes to the
// view as one replace. The points of a shape go in the same way (game_editor.c).
//
// One temporary cell takes the text of the span at its size. The first read of the text gives that size, and the
// second read fills the cell

// The line of an instance with its changes (game_editor.h). The grammar of the game gives the
// place of each word of the line. The put copies the line up to each word that changes, as a drag of a tool does
// (game_editor.c). The keys that the line does not have go after its last word

// The lines that a write of a place moves (game_editor.h). Each top goes to a group, and a group
// is the children of one parent. A drag has one group, and the places among the siblings have one for each parent.
//
// A group whose children keep their order moves no line. A parent stands before its children in the text, and thus each
// walk goes over the instances one time

int game_nested_frame(const GameNestedCfg *args)
{
    return game_part_nested_frame(&s_part, args);
}

int game_nested_active(const GameNestedCfg *args)
{
    return game_part_nested_active(&s_part, args);
}

int r2d_scene_options_on(const R2dSceneOptionsCfg *args)
{
    return game_part_scene_options_on(&s_part, args);
}

// The selection of more than one instance (game_editor.h). A selected instance has the state `chosen` in
// its row of the tree. A read of the game keeps it as it keeps an eye or a hand (game_editor.c). Thus the module takes
// no memory

int r2d_game_picks_joined(const R2dGamePicksCfg *args)
{
    return game_part_picks_joined(&s_part, args);
}

int r2d_game_picks_pressed(const R2dGamePicksCfg *args)
{
    return game_part_picks_pressed(&s_part, args);
}

void r2d_game_picks_marked(const R2dGamePicksCfg *args)
{
    game_part_picks_marked(&s_part, args);
}

int r2d_game_picks_given(const R2dGamePicksCfg *args)
{
    return game_part_picks_given(&s_part, args);
}

unsigned int r2d_game_picks_count(const R2dGamePicksCfg *args)
{
    return game_part_picks_count(&s_part, args);
}

int r2d_game_picks_has(const R2dGamePicksCfg *args)
{
    return game_part_picks_has(&s_part, args);
}

void r2d_game_picks_tops(const R2dGamePicksCfg *args)
{
    game_part_picks_tops(&s_part, args);
}

int r2d_game_picks_activated(const R2dGamePicksCfg *args)
{
    return game_part_picks_activated(&s_part, args);
}

int r2d_game_picks_offered(const R2dGamePicksCfg *args)
{
    return game_part_picks_offered(&s_part, args);
}

int r2d_game_picks_commanded(const R2dGamePicksCfg *args)
{
    return game_part_picks_commanded(&s_part, args);
}

// The scale and the turn of an instance in the game editor (game_editor.h). The matrix is the matrix of
// the scene (scene_internal.h). It works in doubles, and each answer rounds to its nearest whole number

void r2d_game_editor_played(const R2dGameEditorCfg *args)
{
    (void)args;
    s_play.profiled = 0u;
    game_play_turned(&s_part, (s_play.playing == 0u) ? 1u : 0u);
}

void r2d_game_editor_paused(const R2dGameEditorCfg *args)
{
    (void)args;
    s_play.paused = (s_play.paused == 0u) ? 1u : 0u;
    s_play.owed = 0u;
    s_play.dropped = 1u;
}

void r2d_game_editor_stepped(const R2dGameEditorCfg *args)
{
    (void)args;
    if (s_play.playing != 0u)
    {
        s_play.paused = 1u;
        s_play.owed = 1u;
    }
}

void r2d_game_editor_muted(const R2dGameEditorCfg *args)
{
    s_play.muted = args->on ? 1u : 0u;
}

int r2d_game_editor_muting(const R2dGameEditorCfg *args)
{
    (void)args;
    return s_play.muted != 0u;
}

int r2d_game_editor_playing(const R2dGameEditorCfg *args)
{
    return game_part_editor_playing(&s_part, args);
}

int r2d_game_editor_pausing(const R2dGameEditorCfg *args)
{
    (void)args;
    return s_play.paused != 0u;
}

// The pose of an instance in the room, and the ways along its axes (game_editor.h). The module takes no
// memory

// The 2D profiler of the game editor (game_editor.h). The frames are a ring in a static table, at a
// bound that the build knows. A new frame takes the place of the oldest where the ring is full.
//
// The rows copy the rows of the light batches (game_editor.c). The times are in nanoseconds, and a row writes them in
// milliseconds with two digits of a fraction

void r2d_game_editor_counting(const R2dGameEditorCfg *args)
{
    game_profile_counting(&s_part, &(GameProfileCfg){.on = args->on});
}

int r2d_game_editor_counted(const R2dGameEditorCfg *args)
{
    return (s_profiler.counting != 0u) &&
           game_profile_row(&s_part, &(GameProfileCfg){.index = args->index, .row_out = args->row_out});
}

int r2d_game_editor_sample(const R2dGameEditorCfg *args)
{
    if (args->index >= s_profiler.count)
    {
        return 0;
    }
    const GameProfileRing ring = game_profile_ring(&s_part);
    *args->sample_out = game_profile_value(&ring, game_profile_charted(&s_part), args->index);
    return 1;
}

// The rectangle of the Scene and the outlines of the selection (game_editor.h). The state is one static
// record, as that of the tools is (game_editor.c). Its two tables have the bound of the instances of a game

int r2d_game_region_boxed(const R2dGameRegionCfg *args)
{
    return game_part_region_boxed(&s_part, args);
}

unsigned int r2d_game_region_mark(const R2dGameRegionCfg *args)
{
    return s_region.marks[args->index];
}

// A new name of an instance, or of each selected one (game_editor.h). A name goes into the line of its
// instance and into the `parent` of each of its children, as one write (game_editor.h)

// One replace of a span of the text of a game (game_editor.h)

// The sections of the inspector of the game editor (game_editor.h). The sections are a static table
// at a bound that the build proves, as the rows of the inspector are (game_editor.c). Each kind has one section at
// most, thus the count of the kinds bounds the table. A row that stands alone is a head statement with no line

void r2d_game_sections_cleared(const R2dGameSectionsCfg *args)
{
    game_part_sections_cleared(&s_part, args);
}

void r2d_game_sections_added(const R2dGameSectionsCfg *args)
{
    game_part_sections_added(&s_part, args);
}

void r2d_game_sections_ended(const R2dGameSectionsCfg *args)
{
    game_part_sections_ended(&s_part, args);
}

unsigned int r2d_game_sections_lines(const R2dGameSectionsCfg *args)
{
    (void)args;
    const GameSectionsView view = game_sections_view(&s_part);
    return game_sections_lines(&view);
}

int r2d_game_sections_line(const R2dGameSectionsCfg *args)
{
    const GameSectionsView view = game_sections_view(&s_part);
    return game_sections_line(&view, args->at, args->line_out);
}

void r2d_game_sections_turned(const R2dGameSectionsCfg *args)
{
    game_part_sections_turned(&s_part, args);
}

int r2d_game_sections_shows(const R2dGameSectionsCfg *args)
{
    return game_part_sections_shows(&s_part, args);
}

// The shapes of the game editor (game_editor.h). The points of a shape come from the read of the game,
// each with the place of its line. The place of a point copies the place of the scene (scene_light.c). The drag copies
// the drag of an instance, and the changes of the text go through game_editor.c

// The model of the grid and the snaps (game_editor.h). The state is one static record, as that of the tools
// (game_editor.c). A turn goes counterclockwise and y goes down, as there

void r2d_scene_snap_read(const R2dSceneSnapCfg *args)
{
    game_part_scene_snap_read(&s_part, args);
}

void r2d_scene_snap_switched(const R2dSceneSnapCfg *args)
{
    game_part_scene_snap_switched(&s_part, args);
}

void r2d_scene_snap_valued(const R2dSceneSnapCfg *args)
{
    game_part_scene_snap_valued(&s_part, args);
}

// The texts of the files of a game in the game editor (game_editor.h). The key of a view starts with the
// head of a key. Then comes the path of its file from the top of the tree, as view_files.c makes it. The top of the
// tree comes from the whole path of the game and the key of its view.
//
// The serials have the shape of the tables of the play. There is one for each atlas, one for each map, and one for
// each tileset of each map. A view that is not open gives the serial 0

static int game_texts_each(const char *path, void (*each)(const EachTextLengthCfg *args), void *context)
{
    char key[GAME_TEXTS_KEY_BYTES];
    return EMBED_CALL(game_texts_key, GameTextsCfg, .path = path, .root = game_texts_root(&s_part), .key_out = key) &&
           EMBED_CALL(r2d_text.whole, R2dTextCfg, .key = key, .each = each, .context = context);
}

// the keys of the tools, in their order
static const char *const s_tool_keys[R2D_SCENE_TOOLS] = {"Q", "W", "E", "R", "T", "Y"};

unsigned int r2d_scene_tool_picked(const R2dSceneToolCfg *args)
{
    return game_part_scene_tool_picked(&s_part, args);
}

void r2d_scene_tool_used(const R2dSceneToolCfg *args)
{
    s_tool.tool = (args->tool < R2D_SCENE_TOOLS) ? args->tool : s_tool.tool;
}

int r2d_scene_tool_keyed(const R2dSceneToolCfg *args)
{
    for (unsigned int tool = 0u; tool < R2D_SCENE_TOOLS; tool += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->name, .other = s_tool_keys[tool], .cap = 16u))
        {
            s_tool.tool = tool;
            return 1;
        }
    }
    return 0;
}

int r2d_scene_tool_centered(const R2dSceneToolCfg *args)
{
    return game_part_scene_tool_centered(&s_part, args);
}

void r2d_scene_tool_centering(const R2dSceneToolCfg *args)
{
    (void)args;
    s_tool.center = !s_tool.center;
}

int r2d_scene_tool_global(const R2dSceneToolCfg *args)
{
    return game_part_scene_tool_global(&s_part, args);
}

void r2d_scene_tool_globalizing(const R2dSceneToolCfg *args)
{
    (void)args;
    s_tool.global = !s_tool.global;
}

// The gizmo and the drags of a group of instances (game_editor.h). The gizmo of a group is that
// of one pose, and game_editor.c works out a drag of that pose. This module takes the drag to each top.
//
// The state is one static record with a row for each instance, as that of the rectangle of the Scene is
// (game_editor.c). The lines go in through the write of a family (game_editor.h)

// The commands of Grid and Snap on the selection (game_editor.h). A push and an align write the
// line of the instance as one step of the undo, through the write of a drag (game_editor.c). The others change the
// grid alone (game_editor.h)

// The Hierarchy of the game editor (game_editor.h). The rows are one cell at their count, which the tables
// of the game give before the fill. The cell is on the persistent tier, as the frame of the editor is.
// It stays from one read of the game to the next.
//
// The arrows copy those of the tree of a skeleton (ui/r2d/skeleton/skeleton_editor.c). The identity of a row is a
// digest of its kind, its name and the identity of the row over it. That of an instance leaves out the row over it, and
// thus its states stay with a new parent. The name of an instance is the name of no other one. An instance with no name
// has its turn among such instances of its object in its identity, as they show one name.
//
// A read puts the identities of the closed rows into one temporary cell at their count and sorts it once. A binary
// search then finds each new row in it. The rows in each other state go into a cell of the same shape. After a write of
// the editor that moves instances, the places of that write give the states in place of the identities.
//
// An instance with a parent has its row under that of its parent. The instances have the order of the text, and the
// rows have that of the tree. One temporary cell gives the first child and the next sibling of each instance for the
// fill

void r2d_game_tree_moved(const R2dGameTreeCfg *args)
{
    game_part_tree_moved(&s_part, args);
}

void r2d_game_tree_lifted(const R2dGameTreeCfg *args)
{
    game_part_tree_lifted(&s_part, args);
}

void r2d_game_tree_placed(const R2dGameTreeCfg *args)
{
    game_part_tree_placed(&s_part, args);
}

void r2d_game_tree_read(const R2dGameTreeCfg *args)
{
    game_part_tree_read(&s_part, args);
}

void r2d_game_tree_hidden(const R2dGameTreeCfg *args)
{
    game_part_tree_hidden(&s_part, args);
}

void r2d_game_tree_cleared(const R2dGameTreeCfg *args)
{
    game_part_tree_cleared(&s_part, args);
}

unsigned int r2d_game_tree_seen(const R2dGameTreeCfg *args)
{
    return game_part_tree_seen(&s_part, args);
}

int r2d_game_tree_row(const R2dGameTreeCfg *args)
{
    return game_part_tree_row(&s_part, args);
}

void r2d_game_tree_turned(const R2dGameTreeCfg *args)
{
    game_part_tree_turned(&s_part, args);
}

void r2d_game_tree_handed(const R2dGameTreeCfg *args)
{
    game_part_tree_handed(&s_part, args);
}

void r2d_game_tree_eyed(const R2dGameTreeCfg *args)
{
    game_part_tree_eyed(&s_part, args);
}

int r2d_game_tree_isolated(const R2dGameTreeCfg *args)
{
    return game_part_tree_isolated(&s_part, args);
}

void r2d_game_tree_opened(const R2dGameTreeCfg *args)
{
    game_part_tree_opened(&s_part, args);
}

void r2d_game_tree_eyes(const R2dGameTreeCfg *args)
{
    game_part_tree_eyes(&s_part, args);
}

unsigned int r2d_game_tree_states(const R2dGameTreeCfg *args)
{
    return game_part_tree_states(&s_part, args);
}

int r2d_game_tree_state(const R2dGameTreeCfg *args)
{
    return game_part_tree_state(&s_part, args);
}

void r2d_game_tree_stated(const R2dGameTreeCfg *args)
{
    game_part_tree_stated(&s_part, args);
}

int r2d_game_tree_hides(const R2dGameTreeCfg *args)
{
    return game_part_tree_hides(&s_part, args);
}

int r2d_game_tree_barred(const R2dGameTreeCfg *args)
{
    return game_part_tree_barred(&s_part, args);
}

int r2d_game_tree_unseen(const R2dGameTreeCfg *args)
{
    return game_part_tree_unseen(&s_part, args);
}

void r2d_game_tree_adopted(const R2dGameTreeCfg *args)
{
    game_part_tree_adopted(&s_part, args);
}

unsigned int r2d_game_tree_adopter(const R2dGameTreeCfg *args)
{
    return game_part_tree_adopter(&s_part, args);
}

void r2d_game_tree_chosen(const R2dGameTreeCfg *args)
{
    game_part_tree_chosen(&s_part, args);
}

void r2d_game_tree_picked(const R2dGameTreeCfg *args)
{
    game_part_tree_picked(&s_part, args);
}

static void followed_job(void *context)
{
    (void)context;
    editor_followed();
}

static void ended_job(void *context)
{
    (void)context;
    editor_ended();
}

static void stopped_job(void *context)
{
    (void)context;
    editor_stopped();
}

static void camera_cleared_job(void *context)
{
    (void)context;
    editor_camera_cleared();
}

static void tree_read_job(void *context)
{
    (void)context;
    editor_tree_read();
}

static void owed_job(void *context)
{
    (void)context;
    editor_owed();
}

static const GamePartJobs s_part_jobs = {
    .ring = &s_part_ring,
    .followed = followed_job,
    .ended = ended_job,
    .stopped = stopped_job,
    .camera_cleared = camera_cleared_job,
    .tree_read = tree_read_job,
    .owed = owed_job,
};
