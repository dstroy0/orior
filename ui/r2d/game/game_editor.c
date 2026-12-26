// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_editor.c: the editor of a .game (game_editor.h). One editor is open at a time, on the thread of the window. Its
// runner takes its cells from the owner of the editor, and a close gives each one back.
//
// The shape copies the game of the preview (ui/cli/src/preview/preview_game.c): the refusal, the scale and the draw.
// The read of the text copies the bake of r2d (ui/r2d/r2d.c): the serial of the text tells a change
#include "game_editor.h"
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
};
static const GamePart s_part = {.state = &s_part_state, .owns = &s_part_owns};

// The command `name` run for the instance `index`, in the text of the view `key`. 1 where the text, the world or the
// camera changed
static int game_align_commanded(const GameAlignCfg *args);

// The command Copy run for those tops. It writes no text. 1, or 0 where `name` is another command, or where
// the lines pass the room of the clipboard
static int game_copy_kept(const GameCopyCfg *args);
// The command `name` written into the text of the view `key`. The kind of the active row after it goes into `kind_out`,
// and its index into `index_out`. The selection is then each top of a paste or of a duplicate. 1 where the view took
// the text
static int game_copy_written(const GameCopyCfg *args);

// The tops for the instance `index` of `game` (r2d_game_picks_tops) and each instance below them in the text of the
// view `key` read into `block_out`. 1, or 0 where the lines pass the room of a block or the text has other lines there.
// The block is then empty
static int game_copy_block_read(const GameCopyBlockCfg *args);

// The handle `index` of the game of `runner` into `handle_out`, on the frame through the lens `lens`. An instance that
// the world has no more has a hidden handle. 1, or 0 where the game has no such instance
static int game_handle_of(const GameHandleCfg *args);
// The handle nearest to `x`, `y` on the frame inside R2D_GAME_EDITOR_GRIP, or R2D_GAME_EDITOR_NONE. The last of two
// handles at one distance is the answer, as it draws over the first
static unsigned int game_handle_nearest(const GameHandleCfg *args);

// The `field_length` bytes at `field` put into the world as the value of that row. The answer is REDDO2D_READ, or the
// reason why the value does not go in
static unsigned int game_live_rows_entered(const GameLiveRowsCfg *args);

// 1 where the game has the instance `index`, and the world has it still while the game plays. Else 0
static int game_pose_lives(const GamePoseCfg *args);
// The pose of the instance `index` of the game of `runner` into `pose_out`. Its gizmo is at the middle of its sprite
// where `center` is 1, and at its place where that is 0. 1, or 0 where game_pose_lives gives 0
static int game_pose_read(const GamePoseCfg *args);

// The pointer at `x`, `y`, over the game of `runner` through the lens `lens`. 1 where a rectangle changed the
// selection, else 0
static int game_region_moved(const R2dGameRegionCfg *args);
// the corners of r2d_game_region_outlined for the game of `runner` through the lens `lens`
static int game_region_outline(const R2dGameRegionCfg *args);

// The selected point kept where the selection `selected` of `game` still has it. Else no point stays selected
static void game_shape_read(const GameShapeCfg *args);
// The point `index` of the shapes of the selection `selected` of `game` into `point_out`, on the frame through the lens
// `lens`. 1, or 0 where the shapes have no such point
static int game_shape_point(const GameShapeCfg *args);
// 1 where a point of the shapes of the selection is inside the grip of the place `x`, `y` of the frame, else 0
static int game_shape_near(const GameShapeCfg *args);
// A press at `x`, `y` on the frame. A point inside R2D_GAME_EDITOR_GRIP takes the selection and the drag. Else an edge
// inside half the grip gives the view `key` a new point after the first point of the edge. 1 where the press took a
// point or an edge, and 0 where the press goes on to the handles
static int game_shape_pressed(const GameShapeCfg *args);
// A move to `x`, `y` on the frame while a press holds a point. The view `key` takes its new place. 1 where the text
// changed, and 0 where no press holds a point or the place did not change
static int game_shape_moved(const GameShapeCfg *args);
// The key `name`. Delete takes the line of the selected point out of the view `key`, where its shape keeps 3 points at
// least. The answer is one of R2D_GAME_EDITOR_PASSED, R2D_GAME_EDITOR_TAKEN and R2D_GAME_EDITOR_WRITTEN
static int game_shape_keyed(const GameShapeCfg *args);
// the place of the line of the selected point in the text into `at_out`, and its line into `line_out`. 1, or 0 for none
static int game_shape_line(const GameShapeCfg *args);
// the count of the points of the shapes and the selected point into `shown_out`
static void game_shape_shown(const GameShapeCfg *args);

static void game_state_written(const R2dSceneStateCfg *args);

// The text of the view of the file at the whole path `path` given to `each` with `context`, as Reddo2dOpenTexts gives
// it. The answer is 1, or 0 where no view of the file is open
static int game_texts_each(const char *path, void (*each)(const EachTextLengthCfg *args), void *context);

// The gizmo of the instance `index` of the game of `runner` into `gizmo_out`, through the lens `lens`, with axes of
// `size` pixels. 1, or 0 where the game has no such instance
static int game_tool_gizmo(const GameToolCfg *args);
// The corners of the box of the instance `index` into `gizmo_out`, with each tool of the Scene. `boxed` is 0 where the
// instance has no box. 1, or 0 where the game has no such instance
static int game_tool_box(const GameToolCfg *args);
// The part of that gizmo at `x`, `y` of the frame, R2D_SCENE_GRIP_NONE for none
static unsigned int game_tool_grip(const GameToolCfg *args);
// The drag of the part `grip` of that gizmo begun by a press at `x`, `y`
static void game_tool_taken(const GameToolCfg *args);
// The drag moved to `x`, `y`, from the values of the instance at the press. The corners of the box keep the shape of
// the sprite where `even` is 1. The drag goes by increments where `stepped` is 1. The first write of a drag begins a
// step of the undo in the view `key`, and each later write goes into that step. 1 where the text changed
static int game_tool_moved(const GameToolCfg *args);
// Where the instance `index` is into `place_out`. The middle is that of the group where the selection has one. 1, or 0
// where the game has no such instance
static int game_tool_placed(const GameToolCfg *args);
// The command `command` of Grid and Snap (game_editor.h) run on the instance `index`, on the axes of `parts` for a
// push. A push and an align go to each top of a group.
//
// 1 where the grid or the text in the view `key` changed (game_editor.c)
static int game_tool_snapped(const GameToolCfg *args);
// The values `value` of the room written over the line of the instance `index` in the view `key`, with the drag `drag`
// of view.h. The line of an instance with a parent takes the values inside its parent. A parent with no area gives no
// way back, and then nothing goes in.
//
// `written` has a bit for each value that goes in. A key that the line does not have goes in at the end of the line,
// where its value is not that of the object. While the game plays, the values go to the instance in the world, and the
// text does not change. 1 where the text or the world changed (game_editor.c)
static int game_tool_written(const GameToolCfg *args);

// The pose of the gizmo of the group into `pose_out`, where the instance `index` of `tool` is the active one. Its
// scales are 1, and it has no skew. Its turn is that of the active instance, or 0 for the box of Rect with Global. 1,
// or 0 where the selection has no group: the instance then has the gizmo of its own
static int game_tool_group_pose(const GameToolGroupCfg *args);
// The group moved by one way, and the middle of its gizmo goes to the place `value` of the room. With `turned`, each
// top gets the turn 0 too. 1 where the text or the world changed. 0 where the selection has no group
static int game_tool_group_sent(const GameToolGroupCfg *args);
// Each top pushed to the grid on the axes of `parts` of `tool`, or with `push` of 0 turned as the grid. 1 where the
// text or the world changed
static int game_tool_group_gridded(const GameToolGroupCfg *args);

// The edit of the name of the active instance begun. It goes to that instance alone, where a press on the row of the
// name names each selected one. 1, or 0 where the selection is no instance
static int game_inspector_renamed(const GameInspectorCfg *args);
// The state `active_self` of the active instance turned round, in the text of the view `key`, or in the world while the
// game plays. Each selected instance gets the new state. The key goes out of a line where the state is then that of the
// object. 1 where a state changed
static int game_inspector_toggled(const GameInspectorCfg *args);
// The key `name` to the edit of the view `key`, as r2d_game_editor_keyed gives it. Where no edit is open, the answer
// gives R2D_GAME_EDITOR_PASSED
static int game_inspector_keyed(const GameInspectorCfg *args);

// the place among all rows of the row `at` of those on show, or REDDO2D_NONE past them
static unsigned int game_tree_shown(unsigned int at);

// The instance of the selection taken from the Hierarchy. It is that of an instance or of its carried light, and
// R2D_GAME_EDITOR_NONE for each other kind
static void editor_followed(void)
{
    const R2dGameTreeRow row = game_editor_picked();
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
    GameShapeCfg shape = game_editor_shape(&s_part, s_editor.key);
    shape.at_out = &point_at;
    shape.line_out = &point_line;
    (void)game_shape_line(&shape);
    const R2dGameTreeRow row = game_editor_picked();
    game_inspector_read(&s_part, &(GameInspectorCfg){.game = &s_editor.runner.play.game,
                                                     .kind = row.kind,
                                                     .index = row.index,
                                                     .text = text,
                                                     .length = length,
                                                     .point_at = point_at,
                                                     .point_line = point_line,
                                                     .play_read = &s_editor.runner.play,
                                                     .room = s_editor.runner.world.room});
}

// the room selected
static void editor_unselected(void)
{
    editor_chosen(R2D_GAME_TREE_ROOM, 0u);
    game_editor_selection_ended(&s_part);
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
    game_live_begun(&s_part, &(GameLiveCfg){.runner = NULL});
    game_nested_read(&s_part, &(GameNestedCfg){.game = NULL});
    game_frame_cleared(&s_part, &(GameFrameCfg){.runner = NULL});
    game_batch_cleared(&s_part, &(GameBatchCfg){.runner = NULL});
    game_body_cleared(&s_part, &(GameBodyCfg){.world = NULL});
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
    const unsigned int kind = game_editor_picked().kind;
    s_editor.room = s_editor.runner.world.room;
    EMBED_CALL(r2d_game_tree.read, R2dGameTreeCfg, .play_read = &s_editor.runner.play, .room = s_editor.room);
    if (game_editor_picked().kind != kind)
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

// The game of the text `args` begun into the runner with the view `seen` of the Scene, or with the view of the game
// where `seen` is NULL. The answer is that of the runner, with the file and the line of a refusal in `refused` and
// `line`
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
        if ((answer == REDDO2D_READ) && !game_camera_refused(&s_part, &(GameCameraCfg){.runner = NULL}))
        {
            EMBED_CALL(reddo2d_runner.ended, Reddo2dRunnerCfg, .runner = &s_editor.runner);
            answer = first;
        }
    }
    game_texts_kept(&s_part, &(GameTextsCfg){.play_read = &s_editor.runner.play,
                                             .path = (answer == REDDO2D_READ) ? NULL : refused});
    if (answer == REDDO2D_READ)
    {
        s_editor.running = 1u;
        s_editor.owed = 1u;
        game_nested_read(&s_part, &(GameNestedCfg){.game = &s_editor.runner.play.game});
        EMBED_CALL(reddo2d_runner.held, Reddo2dRunnerCfg, .runner = &s_editor.runner);
        // the hold sets the clock that the share of the table reads, and thus the table follows it
        game_live_begun(&s_part, &(GameLiveCfg){.runner = &s_editor.runner});
        if (EMBED_CALL(r2d_game_play.playing, R2dGameEditorCfg, .key = NULL))
        {
            EMBED_CALL(reddo2d_runner.sounded, Reddo2dRunnerCfg, .runner = &s_editor.runner,
                       .sound = game_play_sound(&s_part, &(GamePlayCfg){.runner = NULL}));
        }
        game_body_read(&s_part, &(GameBodyCfg){.world = &s_editor.runner.world});
        editor_tree_read();
        editor_made();
        const GameShapeCfg shape = game_editor_shape(&s_part, s_editor.key);
        game_shape_read(&shape);
        editor_inspected(args->text, args->length);
    }
    else
    {
        game_shape_cleared(&s_part, &(GameShapeCfg){.game = NULL});
        game_inspector_cleared(&s_part, &(GameInspectorCfg){.game = NULL});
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
    game_camera_cleared(&s_part, &(GameCameraCfg){.runner = NULL});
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
    game_snap_cleared(&s_part, &(GameSnapCfg){.runner = NULL});
    game_profile_cleared(&s_part, &(GameProfileCfg){.runner = NULL});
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
    if (game_editor_picked().kind == R2D_GAME_TREE_LAYER)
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
    s_editor.owed = 1u;
    s_editor.read = (ended != 0u) ? 0u : s_editor.read;
    game_live_owed(&s_part, &(GameLiveCfg){.runner = NULL});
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
    const int again = game_play_again(&s_part, &(GamePlayCfg){.runner = NULL});
    const int same = marks.serial == s_editor.serial;
    // a game that the pool had no cell for reads again at each step, until the pool has the cells
    s_editor.retried = (same && (s_editor.cell_refused != 0u)) ? 1u : 0u;
    if (!again && (s_editor.retried == 0u) && (s_editor.read != 0u) && same &&
        !game_texts_changed(&s_part, &(GameTextsCfg){.play_read = &s_editor.runner.play}))
    {
        EMBED_CALL(audio.stated, AudioCfg, .mixer = &s_editor.runner.mixer,
                   .state = game_play_sound(&s_part, &(GamePlayCfg){.runner = NULL}));
        return editor_moved();
    }
    s_editor.serial = marks.serial;
    s_editor.read = 1u;
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_editor.path, .src = args->path, .cap = PATH_MAX_LEN);
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = s_editor.key, .each = editor_text_read,
                     .context = NULL);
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
    game_frame_cleared(&s_part, &(GameFrameCfg){.runner = NULL});
    EMBED_CALL(r2d_game_tree.lifted, R2dGameTreeCfg, .at = 0u);
    const unsigned int answer = reddo2d_runner.rescaled(&view);
    EMBED_CALL(r2d_game_tree.placed, R2dGameTreeCfg, .at = 0u);
    if (answer != REDDO2D_READ)
    {
        // the refused runner gave back its cells, and its play keeps the path and the line of the refusal
        editor_stopped();
        game_shape_cleared(&s_part, &(GameShapeCfg){.game = NULL});
        game_inspector_cleared(&s_part, &(GameInspectorCfg){.game = NULL});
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
    game_live_owed(&s_part, &(GameLiveCfg){.runner = NULL});
    if (game_live_plays(&s_part, &(GameLiveCfg){.runner = NULL}))
    {
        game_body_read(&s_part, &(GameBodyCfg){.world = &s_editor.runner.world,
                                               .live = 1,
                                               .share = EMBED_CALL(reddo2d_runner.share, Reddo2dRunnerCfg,
                                                                   .runner_read = &s_editor.runner)});
    }
    const int lit = EMBED_CALL(r2d_scene_options.on, R2dSceneOptionsCfg, .at = R2D_OPTION_LIT);
    Reddo2dSceneHidden hidden = {.room = s_editor.room, .unlit = lit ? 0u : 1u};
    const int hides = EMBED_CALL(r2d_game_tree.hides, R2dGameTreeCfg, .hidden_out = &hidden) || !lit;
    if (!game_frame_drawn(&s_part, &(GameFrameCfg){.runner = &s_editor.runner,
                                                   .shrink = game_editor_lens(&s_part).shrink,
                                                   .hidden = hides ? &hidden : NULL}))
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
    game_shape_shown(&shape);
    game_body_shown(&s_part, &(GameBodyCfg){.shown_out = shown});
    game_batch_shown(&s_part, &(GameBatchCfg){.shown_out = shown, .lens = &lens});
    game_profile_shown(&s_part, &(GameProfileCfg){.shown_out = shown});
    shown->playing = (unsigned int)EMBED_CALL(r2d_game_play.playing, R2dGameEditorCfg, .key = NULL);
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
    if (game_profile_open(&s_part, &(GameProfileCfg){.runner = NULL}))
    {
        r2d_game_editor_profiled(args);
    }
    game_batch_turned(&s_part, &(GameBatchCfg){.runner = NULL});
    // the next view draws the frame again, and the batches read that draw
    s_editor.owed = 1u;
}

void r2d_game_editor_profiled(const R2dGameEditorCfg *args)
{
    editor_let_go();
    if (game_batch_open(&s_part, &(GameBatchCfg){.runner = NULL}))
    {
        game_batch_turned(&s_part, &(GameBatchCfg){.runner = NULL});
    }
    game_profile_turned(&s_part, &(GameProfileCfg){.runner = NULL});
    game_play_profiled(&s_part, &(GamePlayCfg){.on = r2d_game_editor_profiling(args)});
}

int r2d_game_editor_profiling(const R2dGameEditorCfg *args)
{
    (void)args;
    return game_profile_open(&s_part, &(GameProfileCfg){.runner = NULL});
}

int r2d_game_editor_moving(const R2dGameEditorCfg *args)
{
    (void)args;
    return (s_editor.running != 0u) && game_play_moving(&s_part, &(GamePlayCfg){.runner = NULL});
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
    return game_shape_point(&shape);
}

int r2d_game_editor_body(const R2dGameEditorCfg *args)
{
    return game_body_body(&s_part, &(GameBodyCfg){.world = &s_editor.runner.world,
                                                  .lens = game_editor_lens(&s_part),
                                                  .index = args->index,
                                                  .body_out = args->body_out});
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
        game_region_waits(&s_part, &(R2dGameRegionCfg){.index = nearest, .how = args->how, .x = args->x, .y = args->y});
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
    if (game_editor_listed(&s_part))
    {
        return 0;
    }
    GameShapeCfg shape = game_editor_shape(&s_part, s_editor.key);
    shape.x = args->x;
    shape.y = args->y;
    game_tool_released(&s_part, &(GameToolCfg){.runner = NULL});
    game_region_cleared(&s_part, &(R2dGameRegionCfg){.runner = NULL});
    // the Scene changes no row whose hand is off, and a gizmo that does not show takes no press
    const int handed = (game_editor_picked().off == 0u) &&
                       EMBED_CALL(r2d_scene_options.on, R2dSceneOptionsCfg, .at = R2D_OPTION_GIZMOS);
    // the points of a shape are of the text, and a play shows none of them
    const int shaped = handed && !game_live_plays(&s_part, &(GameLiveCfg){.runner = NULL}) &&
                       EMBED_CALL(r2d_scene_options.on, R2dSceneOptionsCfg, .at = R2D_OPTION_SHAPES);
    GameToolCfg tool = game_editor_tool(&s_part, s_editor.key, args->size);
    tool.x = args->x;
    tool.y = args->y;
    const unsigned int nearest =
        (s_editor.running != 0u)
            ? game_handle_nearest(&(GameHandleCfg){
                  .runner = &s_editor.runner, .lens = game_editor_lens(&s_part), .x = args->x, .y = args->y})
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
            game_region_waits(&s_part,
                              &(R2dGameRegionCfg){.index = nearest, .how = args->how, .x = args->x, .y = args->y});
        }
        return 0;
    }
    if (shaped && game_shape_pressed(&shape))
    {
        game_inspector_cleared(&s_part, &(GameInspectorCfg){.game = NULL});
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
        game_region_begun(&s_part, &(R2dGameRegionCfg){.how = args->how, .x = args->x, .y = args->y});
    }
    // a press that leaves the shapes takes the selected point back, and so the rows read again
    game_inspector_cleared(&s_part, &(GameInspectorCfg){.game = NULL});
    editor_rows_again();
    return (s_editor.selected != before) || ((args->how != R2D_GAME_PICK_ALONE) && (nearest != R2D_GAME_EDITOR_NONE));
}

// the editor on the new selection of the tree
static void editor_selection_begun(void)
{
    game_editor_selection_ended(&s_part);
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

// The answer `taken` of a write by a tool or a row. The world of a play that took it owes a frame
static int editor_taken(int taken)
{
    s_editor.owed = (taken && game_live_plays(&s_part, &(GameLiveCfg){.runner = NULL})) ? 1u : s_editor.owed;
    return taken;
}

int r2d_scene_snap_run(const R2dSceneSnapCfg *args)
{
    R2dSceneSnap snap;
    EMBED_CALL(r2d_scene_snap.read, R2dSceneSnapCfg, .snap_out = &snap);
    GameToolCfg tool = game_editor_tool(&s_part, s_editor.key, 0);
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
        game_snap_world(&s_part, &(GameSnapCfg){.runner = NULL});
        return 1;
    case R2D_SNAP_CUSTOM:
        game_snap_custom(&s_part, &(GameSnapCfg){.runner = NULL});
        return snap.custom;
    default:
        return game_editor_snap_picks(args->at) && game_editor_snaps(&s_part) && editor_taken(game_tool_snapped(&tool));
    }
}

int r2d_scene_snap_grid(const R2dSceneSnapCfg *args)
{
    if (s_editor.running == 0u)
    {
        return 0;
    }
    game_snap_begun(&s_part, &(GameSnapCfg){.runner = &s_editor.runner});
    R2dSceneSnap snap;
    EMBED_CALL(r2d_scene_snap.read, R2dSceneSnapCfg, .snap_out = &snap);
    const GameLens lens = game_editor_lens(&s_part);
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

int r2d_game_editor_commanded(const R2dGameEditorCfg *args)
{
    const R2dGameTreeRow row = game_editor_picked();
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
    const GameNestCfg nest = game_editor_nest(&s_part, args->name);
    const GameCopyCfg copy = game_editor_copy(&s_part, args->name);
    if (game_nest_adopted(&s_part, &nest) || game_copy_kept(&copy))
    {
        return 1;
    }
    const GameAlignCfg align = game_editor_align(&s_part, args->name);
    if (game_align_named(&align))
    {
        (void)editor_taken(game_align_commanded(&align));
        return 1;
    }
    if (game_editor_isolates(args->name))
    {
        r2d_game_editor_isolated(args);
        return 1;
    }
    if (game_editor_renames(args->name))
    {
        return (nest.game != NULL) && game_inspector_renamed(&(GameInspectorCfg){.game = nest.game});
    }
    return game_camera_commanded(&s_part, &(GameCameraCfg){.runner = (s_editor.running != 0u) ? &s_editor.runner : NULL,
                                                           .name = args->name,
                                                           .kind = row.kind,
                                                           .index = row.index});
}

int r2d_game_nest_takes(const R2dGameNestCfg *args)
{
    GameNestCfg nest = game_editor_nest(&s_part, NULL);
    return game_nest_rowed(&s_part, &nest, args) && game_nest_placeable(&s_part, &nest);
}

int r2d_game_nest_dropped(const R2dGameNestCfg *args)
{
    GameNestCfg nest = game_editor_nest(&s_part, NULL);
    const int written = game_nest_rowed(&s_part, &nest, args) && game_nest_written(&s_part, &nest);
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
    const GameNestCfg nest = game_editor_nest(&s_part, args->name);
    if (game_nest_named(&nest))
    {
        return !game_nest_offered(&s_part, &nest);
    }
    const GameCopyCfg copy = game_editor_copy(&s_part, args->name);
    if (game_copy_named(&copy))
    {
        return !game_copy_offered(&s_part, &copy);
    }
    const GameAlignCfg align = game_editor_align(&s_part, args->name);
    if (game_align_named(&align))
    {
        return !game_align_offered(&s_part, &align);
    }
    if (game_editor_isolates(args->name))
    {
        R2dGameTreeEyes eyes = {0};
        EMBED_CALL(r2d_game_tree.eyes, R2dGameTreeCfg, .eyes_out = &eyes);
        return (eyes.isolating == 0u) && (game_editor_picked().kind == R2D_GAME_TREE_ROOM);
    }
    if (game_editor_renames(args->name))
    {
        return (nest.game == NULL) || (nest.index >= nest.game->count.placements);
    }
    const GameCreateCfg create = editor_create(args->name);
    const int camera = game_camera_named(&(GameCameraCfg){.name = args->name});
    const unsigned int snap = game_snap_command(&(GameSnapCfg){.name = args->name});
    if (snap != R2D_SNAP_COMMANDS)
    {
        return (s_editor.running == 0u) || (game_editor_snap_picks(snap) && !game_editor_snaps(&s_part));
    }
    return camera ? (s_editor.running == 0u) : (game_create_named(&create) && !game_create_offered(&s_part, &create));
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
        return game_copy_written(&copy) ? R2D_GAME_EDITOR_WRITTEN : R2D_GAME_EDITOR_TAKEN;
    }
    GameCreateCfg create = editor_create(args->name);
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

// the editor on the active instance of a selection that changed in the Scene, where `changed` is 1
static void editor_joined(int changed)
{
    if (changed)
    {
        editor_followed();
        game_inspector_cleared(&s_part, &(GameInspectorCfg){.game = NULL});
        editor_rows_again();
    }
}

int r2d_game_editor_moved(const R2dGameEditorCfg *args)
{
    GameShapeCfg shape = game_editor_shape(&s_part, s_editor.key);
    shape.x = args->x;
    shape.y = args->y;
    if (!game_live_plays(&s_part, &(GameLiveCfg){.runner = NULL}) && game_shape_moved(&shape))
    {
        return 1;
    }
    // a press that begins a rectangle takes no part of a gizmo, and thus no drag of a tool follows here
    editor_joined((s_editor.running != 0u) &&
                  game_region_moved(&(R2dGameRegionCfg){
                      .runner = &s_editor.runner, .lens = game_editor_lens(&s_part), .x = args->x, .y = args->y}));
    GameToolCfg tool = game_editor_tool(&s_part, s_editor.key, args->size);
    tool.x = args->x;
    tool.y = args->y;
    tool.even = args->even;
    tool.stepped = args->stepped;
    return (s_editor.running != 0u) && (s_editor.selected != R2D_GAME_EDITOR_NONE) &&
           editor_taken(game_tool_moved(&tool));
}

int r2d_scene_tool_gizmo(const R2dSceneToolCfg *args)
{
    GameToolCfg tool = game_editor_tool(&s_part, s_editor.key, args->size);
    tool.gizmo_out = args->gizmo_out;
    return !game_editor_listed(&s_part) && (tool.index != R2D_GAME_EDITOR_NONE) && (game_editor_picked().off == 0u) &&
           game_tool_gizmo(&tool);
}

void r2d_game_editor_released(const R2dGameEditorCfg *args)
{
    (void)args;
    game_tool_released(&s_part, &(GameToolCfg){.runner = NULL});
    game_shape_released(&s_part, &(GameShapeCfg){.game = NULL});
    editor_joined(game_region_released(&s_part, &(R2dGameRegionCfg){.runner = NULL}));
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
    game_state_read(&s_part, args);
    s_editor.owed = 1u;
    return 1;
}

void r2d_scene_options_switched(const R2dSceneOptionsCfg *args)
{
    game_options_switched(&s_part, args);
    s_editor.owed = 1u;
}

int r2d_game_editor_keyed(const R2dGameEditorCfg *args)
{
    const int inspected = game_inspector_keyed(
        &(GameInspectorCfg){.game = &s_editor.runner.play.game, .key = args->key, .name = args->name});
    (void)editor_taken(inspected == R2D_GAME_EDITOR_WRITTEN);
    if ((inspected != R2D_GAME_EDITOR_PASSED) || game_editor_listed(&s_part))
    {
        return inspected;
    }
    if (game_editor_key_is(args->name, "L"))
    {
        EMBED_CALL(r2d_game_tree.handed, R2dGameTreeCfg, .at = REDDO2D_NONE, .every = 1);
        return R2D_GAME_EDITOR_TAKEN;
    }
    if (game_editor_key_is(args->name, "H"))
    {
        EMBED_CALL(r2d_scene_visibility.eyed, R2dGameEditorCfg, .index = R2D_GAME_EDITOR_NONE, .every = 1);
        return R2D_GAME_EDITOR_TAKEN;
    }
    if (game_editor_key_is(args->name, "Shift+H"))
    {
        r2d_game_editor_isolated(args);
        return R2D_GAME_EDITOR_TAKEN;
    }
    GameShapeCfg shape = game_editor_shape(&s_part, args->key);
    shape.name = args->name;
    return game_live_plays(&s_part, &(GameLiveCfg){.runner = NULL}) ? R2D_GAME_EDITOR_PASSED : game_shape_keyed(&shape);
}

// The commands that place the selected instance (game_editor.h). A place goes in through the write of a
// drag, as a push on the grid does (game_editor.c). A parent and its children go in through the write of a name
// (game_editor.h). The module takes no memory

// The instance put at the middle of the Scene, with the turn 0 where `turned` is 1. A group goes there by one way, with
// its gizmo at that middle
static int align_moved(const GameAlignCfg *args, int turned)
{
    long long x = 0LL;
    long long y = 0LL;
    // a place of the camera is inside the places of a room, and a double holds it whole
    const int placed = EMBED_CALL(game_camera_middle, GameCameraCfg, .x_out = &x, .y_out = &y);
    const double value[GAME_TOOL_VALUES] = {[GAME_TOOL_X] = (double)x, [GAME_TOOL_Y] = (double)y};
    const unsigned int written = (1u << GAME_TOOL_X) | (1u << GAME_TOOL_Y) | (turned ? (1u << GAME_TOOL_ANGLE) : 0u);
    const GameToolCfg tool = {.runner = args->runner,
                              .index = args->index,
                              .key = args->key,
                              .value = value,
                              .written = written,
                              .drag = VIEW_DRAG_NONE};
    GamePose pose;
    const GameToolGroupCfg group = {.tool = &tool, .pose_out = &pose, .value = value, .turned = turned};
    return placed && (game_tool_group_pose(&group) ? game_tool_group_sent(&group) : game_tool_written(&tool));
}

// the middle of the Scene put at the instance
static int align_viewed(const GameAlignCfg *args)
{
    Reddo2dTransform frame = {0};
    long long x = 0LL;
    long long y = 0LL;
    int zoom = 0;
    if (!EMBED_CALL(game_camera_place, GameCameraCfg, .x_out = &x, .y_out = &y, .zoom_out = &zoom) ||
        !game_nested_frame(&(GameNestedCfg){.index = args->index, .frame_out = &frame}))
    {
        return 0;
    }
    const double place[3] = {(double)frame.x, (double)frame.y, (double)zoom};
    game_camera_placed(&s_part, &(GameCameraCfg){.place = place});
    return 1;
}

static int game_align_commanded(const GameAlignCfg *args)
{
    if (!game_align_offered(&s_part, args))
    {
        return 0;
    }
    GameAlignCenter center;
    const GameFrames frames = game_frames_view(&s_part);
    switch (game_align_command(args->name))
    {
    case GAME_ALIGN_CENTER:
        return game_align_centered(args, &frames, &center) &&
               (EMBED_CALL(game_family_written, GameFamilyCfg, .game = center.game, .key = args->key,
                           .index = args->index, .edited = game_align_center_edited,
                           .context = &center) == REDDO2D_READ);
    case GAME_ALIGN_MOVE:
        return align_moved(args, 0);
    case GAME_ALIGN_WITH:
        return align_moved(args, 1);
    case GAME_ALIGN_VIEW:
        return align_viewed(args);
    case GAME_ALIGN_TOGGLE:
        return game_inspector_toggled(&(GameInspectorCfg){.game = &args->runner->play.game, .key = args->key});
    default:
        return 0;
    }
}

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
    if ((s_batches.selected == R2D_GAME_EDITOR_NONE) || (args->index >= s_batches.edges))
    {
        return 0;
    }
    const Compositor *const compositor = &s_batches.runner->compositor;
    const CompositorEdge *const edge =
        &compositor->surface[GAME_BATCH_SURFACE].edge[compositor->lane[0].edge_reaching[args->index]];
    const GameLens *const lens = &s_batches.lens;
    const unsigned int drawn = s_batches.runner->fit.drawn;
    // an edge of a room lies far inside an int, and thus its place in 16.16 fits 64 bits
    *args->body_out = (R2dGameEditorBody){.x0 = game_batch_framed(lens, drawn, (long long)(edge->x0 * BATCH_ONE), 0u),
                                          .y0 = game_batch_framed(lens, drawn, (long long)(edge->y0 * BATCH_ONE), 1u),
                                          .x1 = game_batch_framed(lens, drawn, (long long)(edge->x1 * BATCH_ONE), 0u),
                                          .y1 = game_batch_framed(lens, drawn, (long long)(edge->y1 * BATCH_ONE), 1u),
                                          .kind = R2D_GAME_EDITOR_EDGE};
    return 1;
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
    *args->x_out = s_camera.x;
    *args->y_out = s_camera.y;
    *args->zoom_out = s_camera.zoom;
    return s_camera.zoom != 0;
}

int game_camera_middle(const GameCameraCfg *args)
{
    if (s_camera.zoom == 0)
    {
        return 0;
    }
    *args->x_out = s_camera.x >> REDDO2D_FIXED_SHIFT;
    *args->y_out = s_camera.y >> REDDO2D_FIXED_SHIFT;
    return 1;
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
    if (s_camera.zoom == 0)
    {
        return;
    }
    const GameLens before = game_zoom_lens(&(GameZoomCfg){.zoom = s_camera.zoom});
    const int steps = (args->steps < 0) ? -args->steps : args->steps;
    for (int step = 0; step < steps; step += 1)
    {
        const GameZoomCfg step_zoom = {
            .zoom = s_camera.zoom, .nearest = s_camera.nearest, .farthest = s_camera.farthest};
        s_camera.zoom = (args->steps > 0) ? game_zoom_nearer(&step_zoom) : game_zoom_farther(&step_zoom);
    }
    const GameLens after = game_zoom_lens(&(GameZoomCfg){.zoom = s_camera.zoom});
    // the sides of the Scene are far inside an int
    const long long across = (long long)args->x - (long long)(s_camera.width / 2u);
    const long long down = (long long)args->y - (long long)(s_camera.height / 2u);
    if (s_camera.locked == 0u)
    {
        s_camera.x += game_lens_way(&before, across) - game_lens_way(&after, across);
        s_camera.y += game_lens_way(&before, down) - game_lens_way(&after, down);
    }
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

static int game_copy_kept(const GameCopyCfg *args)
{
    return (game_copy_command(args->name) == GAME_COPY_COPY) && game_copy_offered(&s_part, args) &&
           EMBED_CALL(game_copy_block_read, GameCopyBlockCfg, .game = args->game, .key = args->key,
                      .index = args->index, .block_out = &s_clipboard);
}

// a duplicate of each top, below its own parent. The clipboard stays
static int copy_duplicated(const GameCopyCfg *args)
{
    GameCopyBlock *const block = g_platform_guard->temporary_buf_alloc(sizeof(*block), g_game_editor_owner);
    if (block == NULL)
    {
        return 0;
    }
    const int put = EMBED_CALL(game_copy_block_read, GameCopyBlockCfg, .game = args->game, .key = args->key,
                               .index = args->index, .block_out = block) &&
                    game_copy_put(&s_part, args, block, REDDO2D_NONE, COPY_LINE);
    g_platform_guard->buf_release(block, g_game_editor_owner);
    return put;
}

static int game_copy_written(const GameCopyCfg *args)
{
    if (!game_copy_offered(&s_part, args))
    {
        return 0;
    }
    const unsigned int count = args->game->count.placements;
    const unsigned int beside = (args->index < count) ? args->game->placements[args->index].parent : REDDO2D_NONE;
    switch (game_copy_command(args->name))
    {
    case GAME_COPY_CUT:
        return EMBED_CALL(game_copy_block_read, GameCopyBlockCfg, .game = args->game, .key = args->key,
                          .index = args->index, .block_out = &s_clipboard) &&
               game_copy_deleted(&s_part, args);
    case GAME_COPY_PASTE:
        return game_copy_put(&s_part, args, &s_clipboard, beside, COPY_WORLD);
    case GAME_COPY_CHILD_WORLD:
        return game_copy_put(&s_part, args, &s_clipboard, args->index, COPY_WORLD);
    case GAME_COPY_CHILD_LOCAL:
        return game_copy_put(&s_part, args, &s_clipboard, args->index, COPY_LOCAL);
    case GAME_COPY_DUPLICATE:
        return copy_duplicated(args);
    case GAME_COPY_DELETE:
        return game_copy_deleted(&s_part, args);
    default:
        return 0;
    }
}

// The block of a copy (game_editor.h). A parent stands before its children in the text, and thus
// one pass over the instances finds each one below a top.
//
// The names of the game and those of the block go into one temporary cell at their count, sorted once. A name is a stem
// and a number after a `_`. The records of one stem stand together, and the last of them has the greatest number

// the Transform of the instance `index` in the room and the values of its line put into `line`. 0 where the editor has
// no Transform for it
static int block_top_read(const Reddo2dGame *game, unsigned int index, GameCopyLine *line)
{
    const Reddo2dPlacement *const placement = &game->placements[index];
    line->local = (Reddo2dTransform){.x = placement->x,
                                     .y = placement->y,
                                     .xscale = placement->value[REDDO2D_PLACEMENT_IMAGE_XSCALE],
                                     .yscale = placement->value[REDDO2D_PLACEMENT_IMAGE_YSCALE],
                                     .angle = placement->value[REDDO2D_PLACEMENT_IMAGE_ANGLE]};
    return game_nested_frame(&(GameNestedCfg){.index = index, .frame_out = &line->frame});
}

// the lines of the block copied from the text, inside the call that reads the text
static void block_copied(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the call of the block
    const GameCopyBlockCfg *const cfg = (const GameCopyBlockCfg *)args->context;
    const Reddo2dGame *const game = cfg->game;
    GameCopyBlock *const block = cfg->block_out;
    if (args->length > REDDO2D_FILE_BYTES)
    {
        return;
    }
    unsigned int count = 0u;
    unsigned int length = 0u;
    for (unsigned int at = 0u; at < game->count.placements; at += 1u)
    {
        const Reddo2dPlacement *const placement = &game->placements[at];
        const int top = s_block_tops[at] != 0u;
        const unsigned int up =
            (!top && (placement->parent != REDDO2D_NONE)) ? s_line[placement->parent] : REDDO2D_NONE;
        const int below = top || (up != REDDO2D_NONE);
        s_line[at] = below ? count : REDDO2D_NONE;
        if (!below)
        {
            continue;
        }
        if (placement->at >= args->length)
        {
            return;
        }
        // the length is REDDO2D_FILE_BYTES at most, as tested
        const unsigned int end = EMBED_CALL(game_nest_line_end, GameNestLineCfg, .text = args->text,
                                            .length = (unsigned int)args->length, .at = placement->at);
        const unsigned int bytes = end - placement->at;
        if (bytes >= (GAME_COPY_BYTES - length))
        {
            return;
        }
        GameCopyLine *const line = &block->lines[count];
        if (top && !block_top_read(game, at, line))
        {
            return;
        }
        line->at = length;
        line->up = up;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = line->name, .src = placement->name, .bytes = sizeof(line->name));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = block->text + length, .src = args->text + placement->at,
                   .bytes = bytes);
        block->text[length + bytes] = '\n';
        length += bytes + 1u;
        count += 1u;
    }
    block->count = count;
    block->length = length;
}

static int game_copy_block_read(const GameCopyBlockCfg *args)
{
    GameCopyBlock *const block = args->block_out;
    block->count = 0u;
    if ((args->game == NULL) || (args->index >= args->game->count.placements))
    {
        return 0;
    }
    r2d_game_picks.tops(
        &(R2dGamePicksCfg){.index = args->index, .count = args->game->count.placements, .tops_out = s_block_tops});
    // Explicit cast gives the call of the block to the read of the text, which gives it back as it is
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = block_copied,
                     .context = (void *)args);
    return block->count != 0u;
}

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
    const Raster *const frame = (s_mean.raster.pixels != NULL) ? &s_mean.raster : &s_frame.raster;
    const int inside = (frame->pixels != NULL) && (args->y < frame->height) && (args->x <= frame->width) &&
                       (args->width <= frame->width - args->x);
    if (!inside)
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->out,
               .src = frame->pixels + ((unsigned long long)args->y * frame->width) + args->x,
               .bytes = (unsigned long long)args->width * sizeof(Color));
    return 1;
}

// The handles of the instances on the frame (game_editor.h). A place of the room goes onto the frame
// through the lens of the editor

static int game_handle_of(const GameHandleCfg *args)
{
    const Reddo2dGame *const game = &args->runner->play.game;
    if (args->index >= game->count.placements)
    {
        return 0;
    }
    const Reddo2dPlacement *const placement = &game->placements[args->index];
    // an instance that the world has no more, or that is not active, keeps a handle that does not show
    Reddo2dTransform frame = {0};
    const GameNestedCfg nested = {.index = args->index, .frame_out = &frame};
    const int lives = game_nested_frame(&nested) && game_nested_active(&nested);
    const Reddo2dObject *const object = &game->objects[placement->object];
    const int x = game_lens_across(&args->lens, frame.x);
    const int y = game_lens_down(&args->lens, frame.y);
    const int lit = object->light[0] != '\0';
    // the light of an instance takes its scale and its turn, as the scene puts it
    GamePlace way;
    long long light[2];
    game_place_of(&(GamePlaceCfg){.frame = &frame, .place_out = &way});
    game_place_out(&(GamePlaceCfg){.place = &way,
                                   .own_x = object->value[REDDO2D_OBJECT_LIGHT_X],
                                   .own_y = object->value[REDDO2D_OBJECT_LIGHT_Y],
                                   .way_out = light});
    *args->handle_out = (R2dGameEditorHandle){
        .x = x,
        .y = y,
        .line = placement->line,
        .light_x = game_lens_across(&args->lens, frame.x + light[0]),
        .light_y = game_lens_down(&args->lens, frame.y + light[1]),
        .lit = lit ? 1u : 0u,
        .hidden = (!lives || EMBED_CALL(r2d_game_tree.unseen, R2dGameTreeCfg, .index = args->index)) ? 1u : 0u,
    };
    return 1;
}

static unsigned int game_handle_nearest(const GameHandleCfg *args)
{
    unsigned int nearest = R2D_GAME_EDITOR_NONE;
    long long least = (long long)R2D_GAME_EDITOR_GRIP * R2D_GAME_EDITOR_GRIP;
    R2dGameEditorHandle handle;
    GameHandleCfg each = *args;
    each.handle_out = &handle;
    for (each.index = 0u; game_handle_of(&each) != 0; each.index += 1u)
    {
        const long long across = (long long)handle.x - args->x;
        const long long down = (long long)handle.y - args->y;
        const long long distance = (across * across) + (down * down);
        if ((distance <= least) && (handle.hidden == 0u) &&
            !EMBED_CALL(r2d_game_tree.barred, R2dGameTreeCfg, .index = each.index))
        {
            least = distance;
            nearest = each.index;
        }
    }
    return nearest;
}

// The inspector of the game editor (game_editor.h, game_editor.h). The keys of each line come from
// the read of the keys of reddo2d (game_keys.c). The rows are a static table at a bound that the build proves.
//
// The write of an edit is in game_editor.c. The rows of a selection of more than one instance come from
// game_editor.c

void r2d_game_editor_folded(const R2dGameEditorCfg *args)
{
    EMBED_CALL(r2d_game_sections.turned, R2dGameSectionsCfg, .index = args->index, .every = args->every);
    if ((s_inspector.editing != R2D_GAME_EDITOR_NONE) &&
        !EMBED_CALL(r2d_game_sections.shows, R2dGameSectionsCfg, .row = s_inspector.editing))
    {
        game_inspector_edit_ended(&s_part);
    }
}

static int game_inspector_renamed(const GameInspectorCfg *args)
{
    (void)args;
    const unsigned int row = game_inspector_own_row(&s_part, "name");
    if ((row == R2D_GAME_EDITOR_NONE) || !EMBED_CALL(r2d_game_editor_row_pressed, R2dGameEditorCfg, .index = row))
    {
        return 0;
    }
    // the field has the name of the active instance, where the row of more than one name has a dash
    const R2dGameEditorRow *const own = &s_inspector.rows[row].shown;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_inspector.field, .src = own->value, .bytes = own->length + 1u);
    s_inspector.field_length = own->length;
    s_inspector.alone = 1u;
    s_inspector.blank = 0u;
    return 1;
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
    const GameProfileCfg profile = {.index = args->index};
    if (game_profile_open(&s_part, &profile))
    {
        return game_profile_pressed(&s_part, &profile);
    }
    const GameBatchCfg batch = {.index = args->index};
    if (game_batch_open(&s_part, &batch))
    {
        return game_batch_pressed(&s_part, &batch);
    }
    R2dGameEditorRow row;
    if (!game_inspector_row(&s_part, args->index, &row) || (row.refused != 0u) ||
        (row.kind == R2D_GAME_EDITOR_ROW_VALUE))
    {
        return 0;
    }
    // the field of a mixed value begins empty, and it writes nothing until the reader changes it
    row.length = (row.mixed != 0u) ? 0u : row.length;
    row.value[row.length] = '\0';
    s_inspector.editing = args->index;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_inspector.field, .src = row.value, .bytes = row.length + 1u);
    s_inspector.field_length = row.length;
    s_inspector.refused = REDDO2D_READ;
    s_inspector.alone = 0u;
    s_inspector.blank = row.mixed;
    return 1;
}

int r2d_game_editor_typed(const R2dGameEditorCfg *args)
{
    if (s_inspector.editing == R2D_GAME_EDITOR_NONE)
    {
        return 0;
    }
    const unsigned long long room = R2D_GAME_EDITOR_VALUE_BYTES - 1u - s_inspector.field_length;
    // a text takes a blank, the first of the gaps, and its write puts it in quotes
    R2dGameEditorRow row = {.spaced = 0u};
    const unsigned int blank = (game_inspector_row(&s_part, s_inspector.editing, &row) && (row.spaced != 0u)) ? 1u : 0u;
    const int parted = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = args->text, .cap = args->length,
                                  .other = s_inspector_gaps + blank,
                                  .other_cap = sizeof(s_inspector_gaps) - 1u - blank) != args->length;
    s_inspector.refused = (args->length > room) ? REDDO2D_TEXT_LONG : (parted ? REDDO2D_WORD_COUNT : REDDO2D_READ);
    if (s_inspector.refused != REDDO2D_READ)
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_inspector.field + s_inspector.field_length, .src = args->text,
               .bytes = args->length);
    // the room of the field is below R2D_GAME_EDITOR_VALUE_BYTES
    s_inspector.field_length += (unsigned int)args->length;
    s_inspector.field[s_inspector.field_length] = '\0';
    s_inspector.blank = 0u;
    return 1;
}

// The field put into the world for each instance that the edit goes to. The answer is REDDO2D_READ, or the reason of
// the first instance that does not take it
static unsigned int inspector_played(const Reddo2dGame *game, int grouped)
{
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < game->count.placements); at += 1u)
    {
        const GameLiveCfg lives = {.index = at};
        // an instance that the world has no more takes no value, and the others do
        if (game_inspector_takes(&s_part, at, grouped) &&
            ((at == s_inspector.instance) || (game_live_row(&s_part, &lives) != REDDO2D_NONE)))
        {
            answer = game_live_rows_entered(&(GameLiveRowsCfg){.index = at,
                                                               .row = s_inspector.editing,
                                                               .field = s_inspector.field,
                                                               .field_length = s_inspector.field_length});
        }
    }
    return answer;
}

// The field written to the place of its row. A row of an instance that plays goes to the world, and a row of a layer
// goes to its map. The name of an instance goes to each line that has it. Each other row goes to the view `args->key`.
// With `states`, the field is a state of the instances. The answer is REDDO2D_READ, REDDO2D_UNKNOWN where nothing
// changed, or the reason why the field does not go in
static unsigned int inspector_put(const GameInspectorCfg *args, int states)
{
    const unsigned int editing = s_inspector.editing;
    const int grouped = (s_inspector.alone == 0u) && game_inspector_grouped(&s_part, editing);
    if (game_live_rows_lives(&s_part, &(GameLiveRowsCfg){.index = s_inspector.instance, .row = editing}))
    {
        return inspector_played(args->game, grouped);
    }
    // an instance with no child can lose its name, as it can lose each other key
    if ((editing == game_inspector_own_row(&s_part, "name")) &&
        ((s_inspector.field_length != 0u) || game_inspector_parent(&s_part, args->game, grouped)))
    {
        return game_rename_written(&s_part, &(GameRenameCfg){.game = args->game,
                                                             .key = args->key,
                                                             .name = s_inspector.field,
                                                             .index = s_inspector.instance,
                                                             .every = grouped});
    }
    if (grouped)
    {
        const GameInspectorRow *const row = &s_inspector.rows[editing];
        return game_inspector_group_entered(
            &s_part,
            &(GameInspectorGroupCfg){.game = args->game,
                                     .kind = row->kind,
                                     .word = row->word,
                                     .key = args->key,
                                     .field = s_inspector.field,
                                     .field_length = s_inspector.field_length,
                                     .states = states,
                                     .active = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_inspector.field,
                                                          .other = "true", .cap = R2D_GAME_EDITOR_VALUE_BYTES)});
    }
    if (editing < s_inspector.count)
    {
        return game_inspector_entered(&(GameInspectorWriteCfg){.row = &s_inspector.rows[editing],
                                                               .key = args->key,
                                                               .field = s_inspector.field,
                                                               .field_length = s_inspector.field_length});
    }
    return game_layer_rows_entered(&s_part, &(GameLayerRowsCfg){.index = editing - s_inspector.count,
                                                                .field = s_inspector.field,
                                                                .field_length = s_inspector.field_length})
               ? REDDO2D_READ
               : REDDO2D_UNKNOWN;
}

// The field written as inspector_put writes it, with the reason of a refusal for its row. 1 where something changed
static int inspector_written(const GameInspectorCfg *args, int states)
{
    const unsigned int answer = inspector_put(args, states);
    s_inspector.refused = (answer == REDDO2D_UNKNOWN) ? REDDO2D_READ : answer;
    return answer == REDDO2D_READ;
}

static int game_inspector_keyed(const GameInspectorCfg *args)
{
    if (s_inspector.editing == R2D_GAME_EDITOR_NONE)
    {
        return R2D_GAME_EDITOR_PASSED;
    }
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->name, .other = "Backspace", .cap = 16u))
    {
        game_inspector_erased(&s_part);
        return R2D_GAME_EDITOR_TAKEN;
    }
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->name, .other = "Escape", .cap = 16u))
    {
        game_inspector_edit_ended(&s_part);
        return R2D_GAME_EDITOR_TAKEN;
    }
    if (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->name, .other = "Enter", .cap = 16u))
    {
        return R2D_GAME_EDITOR_TAKEN;
    }
    // the field of a mixed value with no change leaves each value as it is
    const int written = (s_inspector.blank == 0u) && inspector_written(args, 0);
    if (s_inspector.refused != REDDO2D_READ)
    {
        return R2D_GAME_EDITOR_TAKEN;
    }
    game_inspector_edit_ended(&s_part);
    return written ? R2D_GAME_EDITOR_WRITTEN : R2D_GAME_EDITOR_TAKEN;
}

static int game_inspector_toggled(const GameInspectorCfg *args)
{
    const unsigned int at = game_inspector_own_row(&s_part, "active_self");
    R2dGameEditorRow row;
    if ((at == R2D_GAME_EDITOR_NONE) || !game_inspector_row(&s_part, at, &row) || (row.refused != 0u))
    {
        return 0;
    }
    const GameLiveRowsCfg live = {.index = s_inspector.instance, .row = at, .row_out = &row};
    const Reddo2dPlacement *const placement = &args->game->placements[s_inspector.instance];
    const int lives = game_live_rows_lives(&s_part, &live);
    if (lives)
    {
        // a mixed row has a dash in place of the state of the active instance
        game_live_rows_shown(&s_part, &live);
    }
    const int active = lives ? (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = row.value, .other = "true",
                                           .cap = R2D_GAME_EDITOR_VALUE_BYTES) != 0)
                             : (placement->value[REDDO2D_PLACEMENT_ACTIVE] != 0);
    const int plain = args->game->objects[placement->object].value[REDDO2D_OBJECT_ACTIVE] != 0;
    // One instance in the text with the state of its object needs no key. The write of more than one tests that for
    // each
    const int needless = !lives && !game_inspector_grouped(&s_part, at) && (plain != active);
    VerbaLinea put = mmgr_line_over(s_inspector.field, sizeof(s_inspector.field));
    mmgr_line_put(&put, needless ? "" : (active ? "false" : "true"));
    // the two states are far below the bound of a value
    s_inspector.field_length = (unsigned int)mmgr_line_finish(&put);
    s_inspector.editing = at;
    s_inspector.refused = REDDO2D_READ;
    s_inspector.alone = 0u;
    const int written = inspector_written(args, 1);
    game_inspector_edit_ended(&s_part);
    return written;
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

// The instances of a game that plays (game_editor.h). The world moves its rows as an instance leaves it. A
// table gives the row of each placement. One pass over the world fills it as the game begins, after each step and
// before each draw. The table is static at the bound of the instances, as the table of the bodies is (game_editor.c)

int game_live_written(const GameLiveCfg *args)
{
    embed_i32 fixed = 0;
    const unsigned int row = game_live_plays(&s_part, args) ? game_live_row(&s_part, args) : REDDO2D_NONE;
    if ((row == REDDO2D_NONE) || (statement_fixed(args->value, &fixed) != REDDO2D_READ))
    {
        return 0;
    }
    EMBED_CALL(reddo2d_world.put, Reddo2dWorldCfg, .world = &s_live.runner->world, .row = row,
               .variable = args->variable, .value = fixed);
    return 1;
}

// The rows of an instance in the Inspector while the game plays (game_editor.h). The rows come in
// the order of the words of the `instance` line (game_keys.c): the object, the place, then each key. A table gives the
// variable of each row, and the words of a value go through the grammar of the statements of a game

// The variable of each row past that of the object. A place, a scale and a turn are those inside the parent, as on the
// line. An instance with no parent has its values of the room in them
static const unsigned int s_row_variables[LIVE_ROWS] = {
    [1] = REDDO2D_VARIABLE_LOCAL_X,
    [2] = REDDO2D_VARIABLE_LOCAL_Y,
    [LIVE_PLACES + REDDO2D_PLACEMENT_DEPTH] = REDDO2D_VARIABLE_DEPTH,
    [LIVE_PLACES + REDDO2D_PLACEMENT_VISIBLE] = REDDO2D_VARIABLE_VISIBLE,
    [LIVE_PLACES + REDDO2D_PLACEMENT_IMAGE_SPEED] = REDDO2D_VARIABLE_IMAGE_SPEED,
    [LIVE_PLACES + REDDO2D_PLACEMENT_IMAGE_XSCALE] = REDDO2D_VARIABLE_LOCAL_XSCALE,
    [LIVE_PLACES + REDDO2D_PLACEMENT_IMAGE_YSCALE] = REDDO2D_VARIABLE_LOCAL_YSCALE,
    [LIVE_PLACES + REDDO2D_PLACEMENT_IMAGE_ANGLE] = REDDO2D_VARIABLE_LOCAL_ANGLE,
    [LIVE_PLACES + REDDO2D_PLACEMENT_IMAGE_ALPHA] = REDDO2D_VARIABLE_IMAGE_ALPHA,
    [LIVE_PLACES + REDDO2D_PLACEMENT_ACTIVE] = REDDO2D_VARIABLE_ACTIVE};

static unsigned int game_live_rows_entered(const GameLiveRowsCfg *args)
{
    if (args->field_length == 0u)
    {
        return REDDO2D_WORD_COUNT;
    }
    const StatementWord word = {.text = args->field, .length = args->field_length};
    double value = 0.0;
    const unsigned int answer =
        game_live_truth(args->row) ? statement_truth(word, &value) : statement_number(word, &value);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    const int written =
        game_live_written(&(GameLiveCfg){.index = args->index, .variable = s_row_variables[args->row], .value = value});
    return written ? REDDO2D_READ : REDDO2D_RANGE;
}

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

// The instances with a parent in the game editor (game_editor.h). A parent stands before its children in
// the text. Thus one pass over the instances in their order gives the Transform of each of them. The tables are static
// at the bound of the instances, as the table of the rows is (game_editor.c)

int game_nested_frame(const GameNestedCfg *args)
{
    const GameFrames frames = game_frames_view(&s_part);
    return game_frames_frame(&frames, args->index, args->frame_out);
}

int game_nested_active(const GameNestedCfg *args)
{
    const GameFrames frames = game_frames_view(&s_part);
    return game_frames_active(&frames, args->index);
}

// The View Options of the Scene (game_editor.h). The state is one static record, as that of the grid
// is (game_editor.c)

int r2d_scene_options_on(const R2dSceneOptionsCfg *args)
{
    return (args->at < R2D_OPTIONS) && s_options.on[args->at];
}

// The selection of more than one instance (game_editor.h). A selected instance has the state `chosen` in
// its row of the tree. A read of the game keeps it as it keeps an eye or a hand (game_editor.c). Thus the module takes
// no memory

// the instances on show from the active row to the row `row` of all rows as the new selection
static void picks_through(unsigned int row)
{
    const unsigned int active = game_tree_active(&s_part);
    const unsigned int first = (active < row) ? active : row;
    const unsigned int last = (active < row) ? row : active;
    for (unsigned int at = 0u; game_tree_at(&s_part, at) != NULL; at += 1u)
    {
        game_tree_chosen_put(&s_part, at, 0u);
    }
    for (unsigned int shown = 0u; game_tree_shown(shown) != REDDO2D_NONE; shown += 1u)
    {
        const unsigned int at = game_tree_shown(shown);
        game_tree_chosen_put(&s_part, at,
                             ((at >= first) && (at <= last) && game_picks_instance(&s_part, at)) ? 1u : 0u);
    }
    // the active row can stand under a closed arrow
    game_tree_chosen_put(&s_part, active, 1u);
}

// The row `row` of all rows joined to the selection by `how`. 1, or 0 for a row of REDDO2D_NONE
static int picks_joined(unsigned int row, unsigned int how)
{
    if (row == REDDO2D_NONE)
    {
        return 0;
    }
    if ((how == R2D_GAME_PICK_KEPT) && (game_tree_at(&s_part, row)->chosen != 0u))
    {
        return 1;
    }
    const int alone = (how == R2D_GAME_PICK_ALONE) || (how == R2D_GAME_PICK_KEPT);
    if (alone || !game_picks_instance(&s_part, row) || !game_picks_instance(&s_part, game_tree_active(&s_part)))
    {
        const R2dGameTreeRow *const read = game_tree_at(&s_part, row);
        EMBED_CALL(r2d_game_tree.chosen, R2dGameTreeCfg, .kind = read->kind, .index = read->index);
    }
    else if (how == R2D_GAME_PICK_TURNED)
    {
        game_picks_turned(&s_part, row);
    }
    else if (how == R2D_GAME_PICK_ADDED)
    {
        game_tree_chosen_put(&s_part, row, 1u);
        game_tree_activated(&s_part, row);
    }
    else
    {
        picks_through(row);
    }
    return 1;
}

int r2d_game_picks_joined(const R2dGamePicksCfg *args)
{
    return picks_joined(game_tree_shown(args->at), args->how);
}

int r2d_game_picks_pressed(const R2dGamePicksCfg *args)
{
    const int joined = picks_joined(game_part_picks_row(&s_part, args->index), args->how);
    game_tree_revealed(&s_part);
    return joined;
}

void r2d_game_picks_marked(const R2dGamePicksCfg *args)
{
    const GameTreeRows tree = game_tree_rows(&s_part);
    game_picks_marked(&tree, args);
}

int r2d_game_picks_given(const R2dGamePicksCfg *args)
{
    unsigned int changed = 0u;
    for (unsigned int at = 0u; game_tree_at(&s_part, at) != NULL; at += 1u)
    {
        const R2dGameTreeRow *const row = game_tree_at(&s_part, at);
        const int is =
            game_picks_instance(&s_part, at) && (row->index < args->count) && (args->marks[row->index] != 0u);
        changed |= ((row->chosen != 0u) != is) ? 1u : 0u;
        game_tree_chosen_put(&s_part, at, is ? 1u : 0u);
    }
    if ((changed != 0u) && (game_tree_at(&s_part, game_tree_active(&s_part))->chosen == 0u))
    {
        game_picks_first_activated(&s_part);
    }
    return changed != 0u;
}

unsigned int r2d_game_picks_count(const R2dGamePicksCfg *args)
{
    const GameTreeRows tree = game_tree_rows(&s_part);
    return game_picks_count(&tree, args);
}

int r2d_game_picks_has(const R2dGamePicksCfg *args)
{
    const R2dGameTreeRow *const read = game_tree_at(&s_part, game_part_picks_row(&s_part, args->index));
    return (read != NULL) && (read->chosen != 0u);
}

void r2d_game_picks_tops(const R2dGamePicksCfg *args)
{
    const GameTreeRows tree = game_tree_rows(&s_part);
    game_picks_tops(&tree, args, r2d_game_picks_has(args));
}

int r2d_game_picks_activated(const R2dGamePicksCfg *args)
{
    if (!r2d_game_picks_has(args))
    {
        return 0;
    }
    game_tree_activated(&s_part, game_part_picks_row(&s_part, args->index));
    game_tree_revealed(&s_part);
    return 1;
}

int r2d_game_picks_offered(const R2dGamePicksCfg *args)
{
    const unsigned int command = game_picks_command(args->name);
    if (command == PICKS_NONE)
    {
        return (game_tree_at(&s_part, 0u) != NULL) && (game_tree_active(&s_part) != 0u);
    }
    if (command == PICKS_CHILDREN)
    {
        return r2d_game_picks_count(&(R2dGamePicksCfg){.tops = 1}) != 0u;
    }
    const GameTreeRows tree = game_tree_rows(&s_part);
    return (command < PICKS_COMMANDS) && game_picks_instances(&tree);
}

int r2d_game_picks_commanded(const R2dGamePicksCfg *args)
{
    if (!r2d_game_picks_offered(args))
    {
        return 0;
    }
    const unsigned int command = game_picks_command(args->name);
    unsigned int top = REDDO2D_NONE;
    for (unsigned int at = 0u; game_tree_at(&s_part, at) != NULL; at += 1u)
    {
        const R2dGameTreeRow *const row = game_tree_at(&s_part, at);
        const int before = row->chosen != 0u;
        const int below = !game_picks_top(row, before, &top) && (top != REDDO2D_NONE);
        const int left = (command == PICKS_CHILDREN) ? (before || below) : ((command == PICKS_INVERTED) && !before);
        game_tree_chosen_put(&s_part, at,
                             (game_picks_instance(&s_part, at) && ((command == PICKS_ALL) || left)) ? 1u : 0u);
    }
    const R2dGameTreeRow *const active = game_tree_at(&s_part, game_tree_active(&s_part));
    if ((active == NULL) || (active->chosen == 0u))
    {
        game_picks_first_activated(&s_part);
    }
    return 1;
}

// The scale and the turn of an instance in the game editor (game_editor.h). The matrix is the matrix of
// the scene (scene_internal.h). It works in doubles, and each answer rounds to its nearest whole number

// The play of the game editor (game_editor.h), with the calls of the editor that turn it (game_editor.h).
// Its state is one static record, as that of the 2D profiler is (game_editor.c)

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
    (void)args;
    return s_play.playing != 0u;
}

int r2d_game_editor_pausing(const R2dGameEditorCfg *args)
{
    (void)args;
    return s_play.paused != 0u;
}

// The pose of an instance in the room, and the ways along its axes (game_editor.h). The module takes no
// memory

static int game_pose_lives(const GamePoseCfg *args)
{
    Reddo2dTransform frame;
    return game_nested_frame(&(GameNestedCfg){.index = args->index, .frame_out = &frame});
}

static int game_pose_read(const GamePoseCfg *args)
{
    const Reddo2dWorld *const world = &args->runner->world;
    Reddo2dTransform frame = {0};
    if (!game_nested_frame(&(GameNestedCfg){.index = args->index, .frame_out = &frame}))
    {
        return 0;
    }
    const Reddo2dPlacement *const placement = &args->runner->play.game.placements[args->index];
    // the instance of a game that plays shows the sprite that the world gives it
    const unsigned int row = game_live_plays(&s_part, &(GameLiveCfg){.index = args->index})
                                 ? game_live_row(&s_part, &(GameLiveCfg){.index = args->index})
                                 : REDDO2D_NONE;
    const unsigned int sprite = (row != REDDO2D_NONE) ? world->sprite[row] : world->object_sprite[placement->object];
    GamePose *const pose = args->pose_out;
    *pose = (GamePose){.place = {game_pose_value(frame.x), game_pose_value(frame.y)},
                       .scale = {game_pose_value(frame.xscale), game_pose_value(frame.yscale)},
                       .angle = game_pose_value(frame.angle),
                       .shear = game_pose_value(frame.shear)};
    game_pose_turning(pose);
    pose->middle[0] = pose->place[0];
    pose->middle[1] = pose->place[1];
    if (sprite == REDDO2D_NONE)
    {
        return 1;
    }
    const Reddo2dSprite *const drawn = &world->sprites[sprite];
    pose->boxed = (drawn->right > drawn->left) && (drawn->bottom > drawn->top);
    pose->box[0] = game_pose_value(drawn->left);
    pose->box[1] = game_pose_value(drawn->top);
    pose->box[2] = game_pose_value(drawn->right);
    pose->box[3] = game_pose_value(drawn->bottom);
    if (pose->boxed && args->center)
    {
        double way[2];
        game_pose_out(pose, (pose->box[0] + pose->box[2]) * 0.5, (pose->box[1] + pose->box[3]) * 0.5, way);
        pose->middle[0] += way[0];
        pose->middle[1] += way[1];
    }
    return 1;
}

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
    if (!s_region.on || ((s_region.from[0] == s_region.to[0]) && (s_region.from[1] == s_region.to[1])))
    {
        return 0;
    }
    for (unsigned int axis = 0u; axis < 2u; axis += 1u)
    {
        const int back = s_region.to[axis] < s_region.from[axis];
        args->box_out[axis] = back ? s_region.to[axis] : s_region.from[axis];
        args->box_out[axis + 2u] = back ? s_region.from[axis] : s_region.to[axis];
    }
    return 1;
}

// 1 where the instance `index` shows in the Scene. The place of its handle goes into `handle`, and its box into `gizmo`
static int region_shows(const R2dGameRegionCfg *args, unsigned int index, R2dGameEditorHandle *handle,
                        R2dSceneGizmo *gizmo)
{
    const GameToolCfg tool = {.runner = args->runner, .lens = args->lens, .index = index, .gizmo_out = gizmo};
    return game_handle_of(
               &(GameHandleCfg){.runner = args->runner, .lens = args->lens, .index = index, .handle_out = handle}) &&
           (handle->hidden == 0u) && game_tool_box(&tool);
}

// 1 where the instance `index` touches the rectangle `box`
static int region_has(const R2dGameRegionCfg *args, unsigned int index, const int box[4])
{
    R2dGameEditorHandle handle;
    R2dSceneGizmo gizmo;
    if (!region_shows(args, index, &handle, &gizmo) || EMBED_CALL(r2d_game_tree.barred, R2dGameTreeCfg, .index = index))
    {
        return 0;
    }
    return gizmo.boxed ? game_region_touches(gizmo.corner, box)
                       : ((handle.x >= box[0]) && (handle.x <= box[2]) && (handle.y >= box[1]) && (handle.y <= box[3]));
}

static int game_region_moved(const R2dGameRegionCfg *args)
{
    const int across = args->x - s_region.from[0];
    const int down = args->y - s_region.from[1];
    s_region.waits = s_region.waits && (across <= REGION_STILL) && (across >= -REGION_STILL) &&
                     (down <= REGION_STILL) && (down >= -REGION_STILL);
    if (!s_region.on)
    {
        return 0;
    }
    s_region.to[0] = args->x;
    s_region.to[1] = args->y;
    int box[4];
    const int boxed = r2d_game_region_boxed(&(R2dGameRegionCfg){.box_out = box});
    const unsigned int count = args->runner->play.game.count.placements;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const int before = s_region.before[at] == R2D_GAME_REGION_CHOSEN;
        const int has = boxed && region_has(args, at, box);
        const int is = ((s_region.how == R2D_GAME_PICK_TURNED) && has) ? !before : (before || has);
        s_region.marks[at] = is ? R2D_GAME_REGION_CHOSEN : R2D_GAME_REGION_NONE;
    }
    return r2d_game_picks.given(&(R2dGamePicksCfg){.count = count, .marks = s_region.marks});
}

unsigned int r2d_game_region_mark(const R2dGameRegionCfg *args)
{
    return s_region.marks[args->index];
}

static int game_region_outline(const R2dGameRegionCfg *args)
{
    R2dGameEditorHandle handle;
    R2dSceneGizmo gizmo;
    if ((s_region.marks[args->index] == R2D_GAME_REGION_NONE) || !region_shows(args, args->index, &handle, &gizmo) ||
        !gizmo.boxed)
    {
        return 0;
    }
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        args->corner_out[at][0] = gizmo.corner[at][0];
        args->corner_out[at][1] = gizmo.corner[at][1];
    }
    return 1;
}

// A new name of an instance, or of each selected one (game_editor.h). A name goes into the line of its
// instance and into the `parent` of each of its children, as one write (game_editor.h)

// One replace of a span of the text of a game (game_editor.h)

// The sections of the inspector of the game editor (game_editor.h). The sections are a static table
// at a bound that the build proves, as the rows of the inspector are (game_editor.c). Each kind has one section at
// most, thus the count of the kinds bounds the table. A row that stands alone is a head statement with no line

void r2d_game_sections_cleared(const R2dGameSectionsCfg *args)
{
    (void)args;
    s_sections.count = 0u;
    s_sections.rows = 0u;
}

void r2d_game_sections_added(const R2dGameSectionsCfg *args)
{
    if (s_sections.count >= R2D_GAME_SECTION_KINDS)
    {
        return;
    }
    GameSection *const section = &s_sections.sections[s_sections.count];
    section->kind = args->kind;
    section->first = args->row;
    section->length = (args->length < R2D_GAME_SECTION_BYTES) ? args->length : (R2D_GAME_SECTION_BYTES - 1u);
    if (section->length != 0u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = section->text, .src = args->text, .bytes = section->length);
    }
    section->text[section->length] = '\0';
    s_sections.count += 1u;
}

void r2d_game_sections_ended(const R2dGameSectionsCfg *args)
{
    s_sections.rows = args->row;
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
    if ((args->index >= s_sections.count) || (game_sections_headed(&s_sections.sections[args->index]) == 0u))
    {
        return;
    }
    const GameSectionsView view = game_sections_view(&s_part);
    const unsigned char closed = (game_sections_closed(&view, &s_sections.sections[args->index]) == 0u) ? 1u : 0u;
    s_sections.closed[s_sections.sections[args->index].kind] = closed;
    for (unsigned int index = 0u; args->every && (index < s_sections.count); index += 1u)
    {
        if (game_sections_headed(&s_sections.sections[index]) != 0u)
        {
            s_sections.closed[s_sections.sections[index].kind] = closed;
        }
    }
}

int r2d_game_sections_shows(const R2dGameSectionsCfg *args)
{
    const GameSectionsView view = game_sections_view(&s_part);
    return game_sections_shows(&view, args->row);
}

// The shapes of the game editor (game_editor.h). The points of a shape come from the read of the game,
// each with the place of its line. The place of a point copies the place of the scene (scene_light.c). The drag copies
// the drag of an instance, and the changes of the text go through game_editor.c

// The shapes of the selection into `shapes`. The answer is the count of their points, 0 where the selection has none
static unsigned int shapes_of(const GameShapeCfg *args, GameShapes *shapes)
{
    *shapes = (GameShapes){.way = {{1.0, 0.0, 0.0, 1.0}}};
    const Reddo2dGame *const game = args->game;
    if ((game == NULL) || (args->selected >= game->count.placements))
    {
        return 0u;
    }
    // an instance that is not active draws no light and casts no shadow, and thus it shows no shape
    Reddo2dTransform frame = {0};
    const GameNestedCfg nested = {.index = args->selected, .frame_out = &frame};
    if (!game_nested_frame(&nested) || !game_nested_active(&nested))
    {
        return 0u;
    }
    return game_shapes_of(game, args->selected, &frame, shapes);
}

// the selected point of the shapes of the selection into `point`. 1, or 0 where the selection has no selected point
static int shape_selected(const GameShapeCfg *args, GameShapes *shapes, GameShapePoint *point)
{
    return (s_shape.selected != R2D_GAME_EDITOR_NONE) && (shapes_of(args, shapes) != 0u) &&
           game_shape_point_at(args->game, shapes, s_shape.selected, point);
}

static void game_shape_read(const GameShapeCfg *args)
{
    GameShapes shapes;
    if ((s_shape.selected != R2D_GAME_EDITOR_NONE) && (s_shape.selected >= shapes_of(args, &shapes)))
    {
        game_shape_cleared(&s_part, args);
    }
}

static int game_shape_point(const GameShapeCfg *args)
{
    GameShapes shapes;
    return (shapes_of(args, &shapes) != 0u) && game_shape_framed(args, &shapes, args->index, args->point_out);
}

static int game_shape_near(const GameShapeCfg *args)
{
    GameShapes shapes;
    const unsigned int count = shapes_of(args, &shapes);
    return game_shape_nearest(args, &shapes, count) != R2D_GAME_EDITOR_NONE;
}

static int game_shape_pressed(const GameShapeCfg *args)
{
    GameShapes shapes;
    const unsigned int count = shapes_of(args, &shapes);
    const unsigned int nearest = game_shape_nearest(args, &shapes, count);
    GameShapePoint point;
    if ((nearest != R2D_GAME_EDITOR_NONE) && game_shape_point_at(args->game, &shapes, nearest, &point))
    {
        s_shape = (GameShape){nearest, 1u, 0u, args->x, args->y, point.own_x, point.own_y};
        return 1;
    }
    game_shape_cleared(&s_part, args);
    const unsigned int edge = game_shape_edge(args, &shapes, count);
    if (edge == R2D_GAME_EDITOR_NONE)
    {
        return 0;
    }
    s_shape.selected = game_shape_point_added(args, &shapes, edge) ? (edge + 1u) : R2D_GAME_EDITOR_NONE;
    return 1;
}

static int game_shape_moved(const GameShapeCfg *args)
{
    GameShapes shapes;
    GameShapePoint point;
    if ((s_shape.held == 0u) || !shape_selected(args, &shapes, &point))
    {
        return 0;
    }
    // the way of the pointer goes back through the scale and the turn of the instance
    int back[2];
    game_place_back(&(GamePlaceCfg){
        .place = &shapes.way, .x = args->x - s_shape.pressed_x, .y = args->y - s_shape.pressed_y, .pixels_out = back});
    GameShapeCfg placed = *args;
    placed.at = point.at;
    placed.line = point.line;
    placed.place_x = (long long)s_shape.start_x >> REDDO2D_FIXED_SHIFT;
    placed.place_y = (long long)s_shape.start_y >> REDDO2D_FIXED_SHIFT;
    placed.x = back[0];
    placed.y = back[1];
    placed.drag = (s_shape.written != 0u) ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN;
    const int taken = game_shape_placed(&placed);
    s_shape.written = (taken || (s_shape.written != 0u)) ? 1u : 0u;
    return taken;
}

static int game_shape_keyed(const GameShapeCfg *args)
{
    const int cut = (args->name != NULL) &&
                    EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->name, .other = "Delete", .cap = 16u);
    if (!cut || (s_shape.selected == R2D_GAME_EDITOR_NONE))
    {
        return R2D_GAME_EDITOR_PASSED;
    }
    GameShapes shapes;
    GameShapePoint point;
    if (!shape_selected(args, &shapes, &point) || (point.mesh != 0u) || (point.count <= 3u))
    {
        return R2D_GAME_EDITOR_TAKEN;
    }
    GameShapeCfg taken_out = *args;
    taken_out.at = point.at;
    taken_out.line = point.line;
    const int taken = game_shape_cut(&taken_out);
    game_shape_cleared(&s_part, args);
    return taken ? R2D_GAME_EDITOR_WRITTEN : R2D_GAME_EDITOR_TAKEN;
}

static int game_shape_line(const GameShapeCfg *args)
{
    GameShapes shapes;
    GameShapePoint point;
    if (!shape_selected(args, &shapes, &point))
    {
        return 0;
    }
    *args->at_out = point.at;
    *args->line_out = point.line;
    return 1;
}

static void game_shape_shown(const GameShapeCfg *args)
{
    GameShapes shapes;
    args->shown_out->points = shapes_of(args, &shapes);
    args->shown_out->point = s_shape.selected;
}

// The changes of the text that the shapes give (game_editor.h). Each change reads its line inside
// the call that reads the text, then goes to the view as one replace. The replace copies the write of the inspector
// (game_editor.c)

// The model of the grid and the snaps (game_editor.h). The state is one static record, as that of the tools
// (game_editor.c). A turn goes counterclockwise and y goes down, as there

// The bounds of the values, in their order. A size of 0 is no grid, and thus the least size is an eighth of a pixel
static const SnapBound s_bounds[R2D_SNAP_VALUES] = {
    {0.125, 32767.0}, {0.125, 32767.0}, {0.125, 32767.0},    {0.125, 32767.0},    {0.01, 360.0},
    {0.0001, 1000.0}, {0.0, 1.0},       {-32767.0, 32767.0}, {-32767.0, 32767.0}, {-360.0, 360.0}};

void r2d_scene_snap_read(const R2dSceneSnapCfg *args)
{
    *args->snap_out = s_snap.snap;
}

void r2d_scene_snap_switched(const R2dSceneSnapCfg *args)
{
    if (args->at < R2D_SNAP_SWITCHES)
    {
        s_snap.snap.on[args->at] = !s_snap.snap.on[args->at];
    }
}

void r2d_scene_snap_valued(const R2dSceneSnapCfg *args)
{
    if (args->at >= R2D_SNAP_VALUES)
    {
        return;
    }
    const double value = arith_clamp(args->value, s_bounds[args->at].least, s_bounds[args->at].most);
    s_snap.snap.value[args->at] = value;
    // each size on x has its size on y after it
    if ((args->both != 0) && ((args->at == R2D_SNAP_GRID_X) || (args->at == R2D_SNAP_STEP_X)))
    {
        s_snap.snap.value[args->at + 1u] = value;
    }
    game_snap_kept(&s_part);
}

// The state of the Scene as a text (game_editor.h). The lines go through the grammar of the statements of
// a game (includes/reddo/reddo2d/statement.h). The read counts the lines of the rows first. It then takes one temporary
// cell at that count, as the tree takes the states of its rows (game_editor.c)

static void game_state_written(const R2dSceneStateCfg *args)
{
    VerbaLinea *const out = args->out;
    mmgr_line_put(out, STATE_TOOL);
    game_state_put(out, (double)EMBED_CALL(r2d_scene_tool.picked, R2dSceneToolCfg, .tool = 0u));
    game_state_put(out, (double)EMBED_CALL(r2d_scene_tool.centered, R2dSceneToolCfg, .tool = 0u));
    game_state_put(out, (double)EMBED_CALL(r2d_scene_tool.global, R2dSceneToolCfg, .tool = 0u));
    mmgr_line_put(out, "\n");
    long long x = 0LL;
    long long y = 0LL;
    int zoom = 0;
    if (game_camera_place(&(GameCameraCfg){.x_out = &x, .y_out = &y, .zoom_out = &zoom}))
    {
        // a place of a room in 16.16 has 32 bits, which a double holds
        mmgr_line_put(out, STATE_CAMERA);
        game_state_put(out, (double)x);
        game_state_put(out, (double)y);
        game_state_put(out, (double)zoom);
        mmgr_line_put(out, "\n");
    }
    game_state_snap_put(out);
    mmgr_line_put(out, STATE_OPTIONS);
    for (unsigned int at = 0u; at < R2D_OPTIONS; at += 1u)
    {
        game_state_put(out, (double)EMBED_CALL(r2d_scene_options.on, R2dSceneOptionsCfg, .at = at));
    }
    mmgr_line_put(out, "\n");
    R2dGameTreeEyes eyes;
    EMBED_CALL(r2d_game_tree.eyes, R2dGameTreeCfg, .eyes_out = &eyes);
    mmgr_line_put(out, STATE_EYES);
    game_state_put(out, (double)eyes.opened);
    mmgr_line_put(out, "\n");
    R2dGameTreeState state;
    for (unsigned int row = 0u; EMBED_CALL(r2d_game_tree.state, R2dGameTreeCfg, .at = row, .state_out = &state) != 0;
         row += 1u)
    {
        if (state.bits != 0u)
        {
            mmgr_line_put(out, STATE_ROW " ");
            mmgr_line_decimal(out, state.bits, 1u);
            mmgr_line_put(out, " ");
            mmgr_line_hex(out, state.id, 1u);
            mmgr_line_put(out, "\n");
        }
    }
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
           EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = each, .context = context);
}

// The tools of the Scene, their gizmos and their drags (game_editor.h). A drag works out the new values from
// those at the press, in doubles and in pixels of the room. The state is two static records: the tools with their drag,
// and the places of the group of that drag. They have the shape of the state of the camera (game_editor.c)

// The place of each top at the press of a drag kept. 1, or 0 where the selection has no group
static int game_tool_group_taken(const GameToolGroupCfg *args);
// The group moved from the pose `start` of the press to the values `value` of that pose. The tops go round the pose
// where `round` is 1. The lines go into the view `key` of `tool` as one write with its `drag`, or into the world while
// the game plays. 1 where the text or the world changed
static int game_tool_group_moved(const GameToolGroupCfg *args);

// the keys of the tools, in their order
static const char *const s_tool_keys[R2D_SCENE_TOOLS] = {"Q", "W", "E", "R", "T", "Y"};

unsigned int r2d_scene_tool_picked(const R2dSceneToolCfg *args)
{
    (void)args;
    return s_tool.tool;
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
    (void)args;
    return s_tool.center;
}

void r2d_scene_tool_centering(const R2dSceneToolCfg *args)
{
    (void)args;
    s_tool.center = !s_tool.center;
}

int r2d_scene_tool_global(const R2dSceneToolCfg *args)
{
    (void)args;
    return s_tool.global;
}

void r2d_scene_tool_globalizing(const R2dSceneToolCfg *args)
{
    (void)args;
    s_tool.global = !s_tool.global;
}

// The pose of the gizmo of `args` into `pose_out`: that of the group, or that of the instance where the selection has
// no group. 1, or 0 where the game has no such instance
static int tool_pose(const GameToolCfg *args, GamePose *pose_out)
{
    return game_tool_group_pose(&(GameToolGroupCfg){.tool = args, .pose_out = pose_out}) ||
           game_pose_read(&(GamePoseCfg){
               .runner = args->runner, .index = args->index, .center = s_tool.center, .pose_out = pose_out});
}

static int game_tool_placed(const GameToolCfg *args)
{
    GamePose own;
    GamePose pose;
    if (!tool_pose(args, &pose) ||
        !game_pose_read(&(GamePoseCfg){.runner = args->runner, .index = args->index, .pose_out = &own}))
    {
        return 0;
    }
    *args->place_out = (GameToolPlace){
        .place = {own.place[0], own.place[1]}, .middle = {pose.middle[0], pose.middle[1]}, .angle = own.angle};
    return 1;
}

static int game_tool_box(const GameToolCfg *args)
{
    *args->gizmo_out = (R2dSceneGizmo){.tool = s_tool.tool};
    GamePose pose;
    if (!game_pose_read(&(GamePoseCfg){.runner = args->runner, .index = args->index, .pose_out = &pose}))
    {
        return 0;
    }
    args->gizmo_out->boxed = pose.boxed;
    game_tool_cornered(args, &pose, args->gizmo_out);
    return 1;
}

static int game_tool_gizmo(const GameToolCfg *args)
{
    R2dSceneGizmo *const gizmo = args->gizmo_out;
    *gizmo = (R2dSceneGizmo){.tool = s_tool.tool, .grip = s_tool.grip};
    GamePose pose;
    if (!tool_pose(args, &pose))
    {
        return 0;
    }
    int middle[2];
    game_tool_framed(args, pose.middle[0], pose.middle[1], middle);
    gizmo->x = middle[0];
    gizmo->y = middle[1];
    const int whole = s_tool.tool == R2D_SCENE_TOOL_TRANSFORM;
    const int moves = whole || (s_tool.tool == R2D_SCENE_TOOL_MOVE);
    const int turns = whole || (s_tool.tool == R2D_SCENE_TOOL_ROTATE);
    const int scales = (whole && !s_tool.global) || (s_tool.tool == R2D_SCENE_TOOL_SCALE);
    // the parts of Transform stand past each other: its ring, then its axes, then the squares of its scale
    const int scaled = whole ? (args->size + (args->size / 4)) : args->size;
    game_tool_axis(gizmo, &pose, moves ? args->size : 0, 0, s_tool.global, gizmo->across);
    game_tool_axis(gizmo, &pose, moves ? args->size : 0, 1, s_tool.global, gizmo->up);
    game_tool_axis(gizmo, &pose, scales ? scaled : 0, 0, 0, gizmo->wider);
    game_tool_axis(gizmo, &pose, scales ? scaled : 0, 1, 0, gizmo->taller);
    gizmo->ring = turns ? (whole ? (args->size / 2) : args->size) : 0;
    gizmo->boxed = pose.boxed && (s_tool.tool == R2D_SCENE_TOOL_RECT);
    game_tool_cornered(args, &pose, gizmo);
    return 1;
}

static unsigned int game_tool_grip(const GameToolCfg *args)
{
    R2dSceneGizmo gizmo;
    GameToolCfg read = *args;
    read.gizmo_out = &gizmo;
    if ((s_tool.tool == R2D_SCENE_TOOL_VIEW) || !game_tool_gizmo(&read))
    {
        return R2D_SCENE_GRIP_NONE;
    }
    return game_tool_gizmo_grip(&gizmo, s_tool.tool, args->x, args->y);
}

static void game_tool_taken(const GameToolCfg *args)
{
    R2dSceneGizmo gizmo;
    GameToolCfg read = *args;
    read.gizmo_out = &gizmo;
    GamePose start;
    if ((args->grip == R2D_SCENE_GRIP_NONE) || !game_tool_gizmo(&read) || !tool_pose(args, &start))
    {
        return;
    }
    s_tool.grip = args->grip;
    s_tool.written = 0u;
    s_tool.pressed[0] = args->x;
    s_tool.pressed[1] = args->y;
    s_tool.start = start;
    s_tool.group = game_tool_group_taken(&(GameToolGroupCfg){.tool = args});
    s_tool.at[0] = gizmo.x;
    s_tool.at[1] = gizmo.y;
    s_tool.size = (args->size > 0) ? args->size : 1;
    s_tool.pointer = game_tool_pointer(&s_part, args->x, args->y);
    s_tool.turned = 0.0;
}

static int game_tool_moved(const GameToolCfg *args)
{
    if ((s_tool.grip == R2D_SCENE_GRIP_NONE) || !game_pose_lives(&(GamePoseCfg){.index = args->index}))
    {
        return 0;
    }
    const GamePose *const start = &s_tool.start;
    double value[GAME_TOOL_VALUES] = {start->place[0], start->place[1], start->scale[0], start->scale[1], start->angle};
    unsigned int written = 0u;
    switch (s_tool.grip)
    {
    case R2D_SCENE_GRIP_TURN:
        written = game_tool_spun(&s_part, args, value);
        break;
    case R2D_SCENE_GRIP_WIDER:
    case R2D_SCENE_GRIP_TALLER:
    case R2D_SCENE_GRIP_SCALE:
        written = game_tool_drag_stretched(args, &s_tool, &s_snap.snap, value);
        break;
    case R2D_SCENE_GRIP_ACROSS:
    case R2D_SCENE_GRIP_UP:
    case R2D_SCENE_GRIP_PLANE:
    case R2D_SCENE_GRIP_MIDDLE:
        written = game_tool_drag_moved(args, &s_tool, &s_snap.snap, value);
        break;
    default:
        written = game_tool_drag_boxed(args, &s_tool, &s_snap.snap, value);
        break;
    }
    if (!game_tool_fits(value))
    {
        return 0;
    }
    GameToolCfg line = *args;
    line.value = value;
    line.written = written;
    line.drag = (s_tool.written != 0u) ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN;
    // the box of Rect scales a group round its own edges with Pivot too
    const int round = s_tool.center || (s_tool.grip >= R2D_SCENE_GRIP_BOX);
    const int taken =
        s_tool.group
            ? game_tool_group_moved(&(GameToolGroupCfg){.tool = &line, .start = start, .value = value, .round = round})
            : game_tool_written(&line);
    s_tool.written = (taken || (s_tool.written != 0u)) ? 1u : 0u;
    return taken;
}

// The gizmo and the drags of a group of instances (game_editor.h). The gizmo of a group is that
// of one pose, and game_editor.c works out a drag of that pose. This module takes the drag to each top.
//
// The state is one static record with a row for each instance, as that of the rectangle of the Scene is
// (game_editor.c). The lines go in through the write of a family (game_editor.h)

// The tops that a write for the instance of `args` takes, into `marks`. The answer is the count of them, or 0 where the
// one top is that instance itself
static unsigned int group_marked(const GameToolCfg *args, unsigned char *marks)
{
    const unsigned int count = args->runner->play.game.count.placements;
    r2d_game_picks.tops(&(R2dGamePicksCfg){.index = args->index, .count = count, .tops_out = marks});
    unsigned int tops = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const int goes = (marks[at] != 0u) && game_pose_lives(&(GamePoseCfg){.index = at}) &&
                         !EMBED_CALL(r2d_game_tree.barred, R2dGameTreeCfg, .index = at);
        marks[at] = goes ? 1u : 0u;
        tops += goes ? 1u : 0u;
    }
    return ((tops == 1u) && (marks[args->index] != 0u)) ? 0u : tops;
}

static int game_tool_group_pose(const GameToolGroupCfg *args)
{
    const GameToolCfg *const tool = args->tool;
    GamePose *const pose = args->pose_out;
    if (!game_pose_read(&(GamePoseCfg){.runner = tool->runner, .index = tool->index, .pose_out = pose}) ||
        (group_marked(tool, s_tool_group.marks) == 0u))
    {
        return 0;
    }
    const int along = EMBED_CALL(r2d_scene_tool.global, R2dSceneToolCfg, .tool = 0u) &&
                      (EMBED_CALL(r2d_scene_tool.picked, R2dSceneToolCfg, .tool = 0u) == R2D_SCENE_TOOL_RECT);
    pose->scale[0] = 1.0;
    pose->scale[1] = 1.0;
    pose->shear = 0.0;
    pose->angle = along ? 0.0 : pose->angle;
    game_pose_turning(pose);
    // the box of the group from the place of the pose, along the room and along the axes of the pose
    double room[4] = {GROUP_FAR, GROUP_FAR, -GROUP_FAR, -GROUP_FAR};
    double own[4] = {GROUP_FAR, GROUP_FAR, -GROUP_FAR, -GROUP_FAR};
    for (unsigned int at = 0u; at < tool->runner->play.game.count.placements; at += 1u)
    {
        GamePose top;
        const int goes = (s_tool_group.marks[at] != 0u) &&
                         game_pose_read(&(GamePoseCfg){.runner = tool->runner, .index = at, .pose_out = &top});
        // an instance with no box counts with its place
        const unsigned int corners = goes ? (top.boxed ? 4u : 1u) : 0u;
        for (unsigned int corner = 0u; corner < corners; corner += 1u)
        {
            double place[2] = {top.place[0], top.place[1]};
            if (top.boxed)
            {
                game_pose_corner(&top, corner, place);
            }
            double way[2] = {place[0] - pose->place[0], place[1] - pose->place[1]};
            game_group_bounded(room, way[0], way[1]);
            game_pose_in(pose, way[0], way[1], way);
            game_group_bounded(own, way[0], way[1]);
        }
    }
    double middle[2] = {0.0, 0.0};
    if (EMBED_CALL(r2d_scene_tool.centered, R2dSceneToolCfg, .tool = 0u))
    {
        middle[0] = (room[0] + room[2]) * 0.5;
        middle[1] = (room[1] + room[3]) * 0.5;
    }
    double shift[2];
    game_pose_in(pose, middle[0], middle[1], shift);
    for (unsigned int side = 0u; side < 4u; side += 1u)
    {
        pose->box[side] = own[side] - shift[side % 2u];
    }
    pose->boxed = (own[2] > own[0]) && (own[3] > own[1]);
    for (unsigned int axis = 0u; axis < 2u; axis += 1u)
    {
        pose->place[axis] += middle[axis];
        pose->middle[axis] = pose->place[axis];
    }
    return 1;
}

static int game_tool_group_taken(const GameToolGroupCfg *args)
{
    if (group_marked(args->tool, s_tool_group.takes) == 0u)
    {
        return 0;
    }
    for (unsigned int at = 0u; at < args->tool->runner->play.game.count.placements; at += 1u)
    {
        s_tool_group.wrote[at] = 0u;
        if (s_tool_group.takes[at] != 0u)
        {
            (void)game_nested_frame(&(GameNestedCfg){.index = at, .frame_out = &s_tool_group.frame[at]});
        }
    }
    return 1;
}

// the values of each top put into the world of the game that plays. 1 where the world took one
static int group_played(const GameToolCfg *tool)
{
    int taken = 0;
    for (unsigned int at = 0u; at < tool->runner->play.game.count.placements; at += 1u)
    {
        if ((s_tool_group.takes[at] != 0u) && game_pose_lives(&(GamePoseCfg){.index = at}))
        {
            double value[GAME_TOOL_VALUES];
            GameToolCfg line = *tool;
            line.index = at;
            line.value = value;
            line.written = game_tool_group_valued(&s_tool_group, &s_snap.snap, at, value);
            // the bits of five values are inside a byte
            s_tool_group.wrote[at] = (unsigned char)line.written;
            const int put = game_tool_written(&line);
            taken = taken || put;
        }
    }
    return taken;
}

// the change of the group put into the text or into the world. 1 where that changed
static int group_put(const GameToolCfg *tool)
{
    if (!game_tool_group_fits(tool, &s_tool_group, &s_snap.snap))
    {
        return 0;
    }
    if (game_live_plays(&s_part, &(GameLiveCfg){.index = tool->index}))
    {
        return group_played(tool);
    }
    return EMBED_CALL(game_family_written, GameFamilyCfg, .game = &tool->runner->play.game, .key = tool->key,
                      .marks = s_tool_group.takes, .edited = game_group_edited,
                      .context = &(GamePartUse){&s_part, NULL}, .drag = tool->drag) == REDDO2D_READ;
}

static int game_tool_group_moved(const GameToolGroupCfg *args)
{
    s_tool_group.kind = GROUP_DRAG;
    s_tool_group.from = *args->start;
    s_tool_group.to = *args->start;
    s_tool_group.to.place[0] = args->value[GAME_TOOL_X];
    s_tool_group.to.place[1] = args->value[GAME_TOOL_Y];
    s_tool_group.to.angle = args->value[GAME_TOOL_ANGLE];
    game_pose_turning(&s_tool_group.to);
    s_tool_group.turn = s_tool_group.to.angle - s_tool_group.from.angle;
    s_tool_group.times[0] = args->value[GAME_TOOL_XSCALE];
    s_tool_group.times[1] = args->value[GAME_TOOL_YSCALE];
    s_tool_group.round = args->round;
    return group_put(args->tool);
}

static int game_tool_group_sent(const GameToolGroupCfg *args)
{
    GamePose pose;
    GameToolGroupCfg read = *args;
    read.pose_out = &pose;
    if (!game_tool_group_pose(&read) || !game_tool_group_taken(args))
    {
        return 0;
    }
    s_tool_group.kind = args->turned ? GROUP_LEVEL : GROUP_DRAG;
    s_tool_group.from = pose;
    s_tool_group.to = pose;
    s_tool_group.to.place[0] = args->value[GAME_TOOL_X];
    s_tool_group.to.place[1] = args->value[GAME_TOOL_Y];
    s_tool_group.turn = 0.0;
    s_tool_group.times[0] = 1.0;
    s_tool_group.times[1] = 1.0;
    s_tool_group.round = 0;
    return group_put(args->tool);
}

static int game_tool_group_gridded(const GameToolGroupCfg *args)
{
    if (!game_tool_group_taken(args))
    {
        return 0;
    }
    R2dSceneSnap snap;
    EMBED_CALL(r2d_scene_snap.read, R2dSceneSnapCfg, .snap_out = &snap);
    s_tool_group.kind = args->push ? GROUP_PUSH : GROUP_ALIGN;
    s_tool_group.parts = args->tool->parts;
    s_tool_group.grid = snap.value[R2D_SNAP_TURN];
    GameToolCfg tool = *args->tool;
    tool.drag = VIEW_DRAG_NONE;
    return group_put(&tool);
}

// The commands of Grid and Snap on the selection (game_editor.h). A push and an align write the
// line of the instance as one step of the undo, through the write of a drag (game_editor.c). The others change the
// grid alone (game_editor.h)

// The instance of `args` pushed on the grid on the axes of `parts`, or turned as the grid. With a group, each top of it
// goes. 1 where the text changed
static int tool_gridded(const GameToolCfg *args, const GameToolPlace *place, int push)
{
    GamePose pose;
    if (game_tool_group_pose(&(GameToolGroupCfg){.tool = args, .pose_out = &pose}))
    {
        return game_tool_group_gridded(&(GameToolGroupCfg){.tool = args, .push = push});
    }
    double way[2] = {0.0, 0.0};
    if (push)
    {
        game_snap_pushed(&(GameSnapCfg){.snap = &s_snap.snap, .from = place->place, .way = way, .parts = args->parts});
    }
    R2dSceneSnap snap;
    EMBED_CALL(r2d_scene_snap.read, R2dSceneSnapCfg, .snap_out = &snap);
    const double value[GAME_TOOL_VALUES] = {
        [GAME_TOOL_X] = place->place[0] + way[0],
        [GAME_TOOL_Y] = place->place[1] + way[1],
        [GAME_TOOL_ANGLE] = snap.value[R2D_SNAP_TURN],
    };
    GameToolCfg line = *args;
    line.value = value;
    line.written = push ? ((1u << GAME_TOOL_X) | (1u << GAME_TOOL_Y)) : (1u << GAME_TOOL_ANGLE);
    line.drag = VIEW_DRAG_NONE;
    return game_tool_written(&line);
}

static int game_tool_snapped(const GameToolCfg *args)
{
    GameToolPlace place;
    GameToolCfg read = *args;
    read.place_out = &place;
    if (!game_tool_placed(&read))
    {
        return 0;
    }
    const int global = EMBED_CALL(r2d_scene_tool.global, R2dSceneToolCfg, .tool = 0u);
    switch (args->command)
    {
    case R2D_SNAP_PUSH:
        return tool_gridded(args, &place, 1);
    case R2D_SNAP_ALIGN:
        return tool_gridded(args, &place, 0);
    case R2D_SNAP_TO_HANDLE:
        game_snap_carried(&s_part, &(GameSnapCfg){.from = place.middle, .parts = 3u});
        return 1;
    case R2D_SNAP_TO_OBJECT:
        game_snap_carried(&s_part, &(GameSnapCfg){.from = place.place, .parts = 3u});
        return 1;
    case R2D_SNAP_TURN_TO_HANDLE:
        game_snap_carried(&s_part, &(GameSnapCfg){.amount = global ? 0.0 : place.angle});
        return 1;
    case R2D_SNAP_TURN_TO_OBJECT:
        game_snap_carried(&s_part, &(GameSnapCfg){.amount = place.angle});
        return 1;
    default:
        return 0;
    }
}

// The write of an `instance` line by a tool of the Scene (game_editor.h). The read of the keys of
// reddo2d (game_keys.c) gives the words of the line. The write goes from the first word that changes to the last word
// of the line, and it copies each other word. The replace is that of the shapes (game_editor.c)

// The variable of each value of a drag, by its GAME_TOOL_* number
static const unsigned int s_variables[GAME_TOOL_VALUES] = {REDDO2D_VARIABLE_X, REDDO2D_VARIABLE_Y,
                                                           REDDO2D_VARIABLE_IMAGE_XSCALE, REDDO2D_VARIABLE_IMAGE_YSCALE,
                                                           REDDO2D_VARIABLE_IMAGE_ANGLE};

// the new values of `args` written into the instance in the world. 1 where the world took one
static int tool_live_written(const GameToolCfg *args)
{
    int taken = 0;
    for (unsigned int value = 0u; value < GAME_TOOL_VALUES; value += 1u)
    {
        const GameLiveCfg live = {.index = args->index, .variable = s_variables[value], .value = args->value[value]};
        const int put = (((args->written >> value) & 1u) != 0u) && game_live_written(&live);
        taken = taken || put;
    }
    return taken;
}

// The values `args->value` of the room as the values of the line into `local`: those inside the parent of the instance.
// A value that does not go in is that of the instance now. 1, or 0 where the parent gives no way back
static int tool_local(const GameToolCfg *args, double local[GAME_TOOL_VALUES])
{
    Reddo2dTransform frame = {0};
    int taken = game_nested_frame(&(GameNestedCfg){.index = args->index, .frame_out = &frame});
    embed_i32 *const rooms[GAME_TOOL_VALUES] = {&frame.x, &frame.y, &frame.xscale, &frame.yscale, &frame.angle};
    for (unsigned int value = 0u; value < GAME_TOOL_VALUES; value += 1u)
    {
        taken = taken && ((((args->written >> value) & 1u) == 0u) ||
                          (statement_fixed(args->value[value], rooms[value]) == REDDO2D_READ));
    }
    EMBED_CALL(reddo2d_transform.turned, Reddo2dTransformCfg, .transform = &frame);
    Reddo2dTransform inside = {0};
    taken = taken &&
            game_nested_local(&s_part, &(GameNestedCfg){.index = args->index, .frame = &frame, .local_out = &inside});
    const embed_i32 lines[GAME_TOOL_VALUES] = {inside.x, inside.y, inside.xscale, inside.yscale, inside.angle};
    for (unsigned int value = 0u; value < GAME_TOOL_VALUES; value += 1u)
    {
        local[value] = (double)lines[value] / 65536.0;
    }
    return taken;
}

static int game_tool_written(const GameToolCfg *args)
{
    if (game_live_plays(&s_part, &(GameLiveCfg){.index = args->index}))
    {
        return tool_live_written(args);
    }
    const Reddo2dGame *const game = &args->runner->play.game;
    const Reddo2dPlacement *const placement = &game->placements[args->index];
    // an instance with no parent keeps each value as the drag gives it
    double local[GAME_TOOL_VALUES];
    const int nested = placement->parent != REDDO2D_NONE;
    if (nested && !tool_local(args, local))
    {
        return 0;
    }
    GameToolEntry entry = {.placement = placement,
                           .object = &game->objects[placement->object],
                           .value = nested ? local : args->value,
                           .written = args->written};
    return game_replace_sent(&(GameReplaceCfg){.key = args->key,
                                               .each = game_tool_line_read,
                                               .context = &entry,
                                               .replace = &entry.replace,
                                               .drag = args->drag});
}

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
    game_tree_states_moved(&s_part, args->places, args->count);
    for (unsigned int place = 0u; (args->picks != NULL) && (place < args->count); place += 1u)
    {
        const unsigned int bits = (unsigned int)s_moved[place] & ~(1u << GAME_TREE_CHOSEN);
        // the bits are those of a short
        s_moved[place] = (unsigned short)(bits | ((unsigned int)args->picks[place] << GAME_TREE_CHOSEN));
    }
}

void r2d_game_tree_lifted(const R2dGameTreeCfg *args)
{
    (void)args;
    void *const cell =
        ((s_tree.rows != NULL) && (s_tree.lifted == 0u))
            ? g_platform_guard->temporary_buf_alloc(game_tree_bytes(&s_part, s_tree.room), g_game_editor_owner)
            : NULL;
    if (cell != NULL)
    {
        game_tree_cell_moved(&s_part, cell);
        s_tree.lifted = 1u;
    }
}

void r2d_game_tree_placed(const R2dGameTreeCfg *args)
{
    if (s_tree.lifted == 0u)
    {
        return;
    }
    // The rows last until the next read of the tree, past this call: the persistent tier
    void *const cell =
        g_platform_guard->persistent_buf_alloc(game_tree_bytes(&s_part, s_tree.room), g_game_editor_owner);
    if (cell == NULL)
    {
        r2d_game_tree_cleared(args);
        return;
    }
    game_tree_cell_moved(&s_part, cell);
    s_tree.lifted = 0u;
}

void r2d_game_tree_read(const R2dGameTreeCfg *args)
{
    const Reddo2dPlay *const play = args->play_read;
    const int written = s_moved_count != 0u;
    if (!written)
    {
        game_tree_states_moved(&s_part, NULL, s_tree.instances);
    }
    const unsigned int active = (s_tree.count != 0u) ? s_tree.rows[s_tree.pick.row].index : 0u;
    GameTreeFolds folds[GAME_TREE_STATES];
    for (unsigned int state = 0u; state < GAME_TREE_STATES; state += 1u)
    {
        folds[state] = game_tree_folds_taken(s_tree.rows, s_tree.count, state);
    }
    const GameTree before = s_tree;
    r2d_game_tree_cleared(args);
    s_tree.isolating = before.isolating;
    s_tree.opened = before.opened;
    // the tables of a game come from a text of REDDO2D_FILE_BYTES at most, and their counts are far inside a size
    s_tree.layers = (args->room < play->game.count.maps) ? play->maps[args->room].layers_count : 0u;
    s_tree.lights = play->game.count.lights;
    const size_t count =
        1u + (size_t)s_tree.layers + s_tree.lights + ((size_t)play->game.count.placements * GAME_TREE_INSTANCE_ROWS);
    // The rows last until the next read of the tree, past this call: the persistent tier
    void *const cell = g_platform_guard->persistent_buf_alloc(game_tree_bytes(&s_part, count), g_game_editor_owner);
    // a game with no instance and no object still takes one number, as a cell of no byte is no cell
    const size_t numbers =
        ((2u * (size_t)play->game.count.placements) + play->game.count.objects + 1u) * sizeof(unsigned int);
    unsigned int *const links =
        (cell != NULL) ? g_platform_guard->temporary_buf_alloc(numbers, g_game_editor_owner) : NULL;
    if (links != NULL)
    {
        game_tree_cell_put(&s_part, cell, count);
        s_tree.shows = 1u;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = links, .val = 0, .bytes = numbers);
        game_tree_filled(&s_part, play, args->room, links);
        g_platform_guard->buf_release(links, g_game_editor_owner);
        // The places of a write give each selected instance, whatever its name is now. The editor makes the active one
        // of them active after this read
        const int objects_stay = game_tree_objects_stay(&s_part, &play->game);
        s_moved_count = (written || objects_stay) ? s_moved_count : 0u;
        const int moved = game_tree_folds_put(&s_part, folds, written);
        // an edit of a parent gives its row another place, and the place of its line stays
        const int lined = moved && !written &&
                          ((before.pick.kind == R2D_GAME_TREE_INSTANCE) || (before.pick.kind == R2D_GAME_TREE_CARRIED));
        const unsigned int found =
            lined ? game_tree_row_of(s_tree.rows, s_tree.count, s_tree.placed[active], before.pick.kind)
                  : game_tree_pick_found(s_tree.rows, s_tree.count, &before.pick);
        s_tree.pick = game_tree_pick_of(s_tree.rows, s_tree.count, found);
        if (!moved)
        {
            game_tree_chosen_kept(&s_part, folds[GAME_TREE_CHOSEN].count > 1u);
        }
    }
    else if (cell != NULL)
    {
        g_platform_guard->buf_release(cell, g_game_editor_owner);
    }
    // the last cell goes back first
    for (unsigned int left = GAME_TREE_STATES; left > 0u; left -= 1u)
    {
        if (folds[left - 1u].ids != NULL)
        {
            g_platform_guard->buf_release(folds[left - 1u].ids, g_game_editor_owner);
        }
    }
}

void r2d_game_tree_hidden(const R2dGameTreeCfg *args)
{
    (void)args;
    s_tree.shows = 0u;
}

void r2d_game_tree_cleared(const R2dGameTreeCfg *args)
{
    (void)args;
    if (s_tree.rows != NULL)
    {
        g_platform_guard->buf_release(s_tree.rows, g_game_editor_owner);
    }
    s_tree = (GameTree){.rows = NULL};
}

unsigned int r2d_game_tree_seen(const R2dGameTreeCfg *args)
{
    (void)args;
    return (s_tree.shows != 0u) ? s_tree.seen_count : 0u;
}

int r2d_game_tree_row(const R2dGameTreeCfg *args)
{
    if (args->at >= r2d_game_tree_seen(args))
    {
        return 0;
    }
    const unsigned int row = s_tree.seen[args->at];
    *args->row_out = s_tree.rows[row];
    args->row_out->lit = (row == s_tree.pick.row) ? 1u : 0u;
    args->row_out->mixed = game_tree_mixed(s_tree.rows, s_tree.count, row, GAME_TREE_OFF);
    args->row_out->hidden_mixed = game_tree_mixed(s_tree.rows, s_tree.count, row, GAME_TREE_HIDDEN);
    const unsigned int kind = s_tree.rows[row].kind;
    const int placed = (kind == R2D_GAME_TREE_INSTANCE) || (kind == R2D_GAME_TREE_CARRIED);
    args->row_out->dim = (placed && !game_nested_active(&(GameNestedCfg){.index = s_tree.rows[row].index})) ? 1u : 0u;
    return 1;
}

void r2d_game_tree_turned(const R2dGameTreeCfg *args)
{
    if (args->at >= r2d_game_tree_seen(args))
    {
        return;
    }
    const unsigned int turned = s_tree.seen[args->at];
    const unsigned int depth = s_tree.rows[turned].depth;
    const unsigned int closed = s_tree.rows[turned].parent & ((s_tree.rows[turned].closed == 0u) ? 1u : 0u);
    s_tree.rows[turned].closed = closed;
    for (unsigned int at = turned + 1u; args->every && (at < s_tree.count) && (s_tree.rows[at].depth > depth); at += 1u)
    {
        s_tree.rows[at].closed = s_tree.rows[at].parent & closed;
    }
    game_tree_seen_listed(&s_part);
}

// The row that `args` names: the selection for a place of REDDO2D_NONE, or the row at that place of those on show. The
// count of the rows where it names none
static unsigned int tree_named(const R2dGameTreeCfg *args)
{
    const unsigned int seen = r2d_game_tree_seen(args);
    if ((seen == 0u) || ((args->at >= seen) && (args->at != REDDO2D_NONE)))
    {
        return s_tree.count;
    }
    return (args->at == REDDO2D_NONE) ? s_tree.pick.row : s_tree.seen[args->at];
}

// The row that `args` names turns its state `state`, and with `every` each row below it takes the new state. Where
// `args` names the selection, each selected row takes that state too
static void tree_state_turned(const R2dGameTreeCfg *args, unsigned int state)
{
    const unsigned int first = tree_named(args);
    if (first >= s_tree.count)
    {
        return;
    }
    const unsigned int on = (game_tree_stated(&s_tree.rows[first], state) == 0u) ? 1u : 0u;
    unsigned int top = REDDO2D_NONE;
    for (unsigned int at = 0u; at < s_tree.count; at += 1u)
    {
        R2dGameTreeRow *const row = &s_tree.rows[at];
        const int named = (at == first) || ((args->at == REDDO2D_NONE) && (row->chosen != 0u));
        if (game_tree_reached(row->depth, named, args->every, &top))
        {
            row->off = (state == GAME_TREE_OFF) ? on : row->off;
            row->hidden = (state == GAME_TREE_HIDDEN) ? on : row->hidden;
        }
    }
}

void r2d_game_tree_handed(const R2dGameTreeCfg *args)
{
    tree_state_turned(args, GAME_TREE_OFF);
}

void r2d_game_tree_eyed(const R2dGameTreeCfg *args)
{
    tree_state_turned(args, GAME_TREE_HIDDEN);
}

int r2d_game_tree_isolated(const R2dGameTreeCfg *args)
{
    (void)args;
    const int begins = s_tree.isolating == 0u;
    if ((s_tree.count == 0u) || (begins && (s_tree.pick.row == 0u)))
    {
        return 0;
    }
    unsigned int top = REDDO2D_NONE;
    for (unsigned int at = 0u; at < s_tree.count; at += 1u)
    {
        R2dGameTreeRow *const row = &s_tree.rows[at];
        const int named = (at == s_tree.pick.row) || (row->chosen != 0u);
        const unsigned int outside = game_tree_reached(row->depth, named, 1, &top) ? 0u : 1u;
        const unsigned int before = begins ? row->hidden : 0u;
        row->hidden = begins ? outside : row->before;
        row->before = before;
    }
    s_tree.isolating = begins ? 1u : 0u;
    return 1;
}

void r2d_game_tree_opened(const R2dGameTreeCfg *args)
{
    (void)args;
    s_tree.opened = (s_tree.opened == 0u) ? 1u : 0u;
}

void r2d_game_tree_eyes(const R2dGameTreeCfg *args)
{
    R2dGameTreeEyes eyes = {.isolating = s_tree.isolating, .opened = s_tree.opened};
    for (unsigned int at = 0u; at < s_tree.count; at += 1u)
    {
        eyes.hidden += s_tree.rows[at].hidden;
    }
    *args->eyes_out = eyes;
}

unsigned int r2d_game_tree_states(const R2dGameTreeCfg *args)
{
    (void)args;
    return s_tree.count;
}

int r2d_game_tree_state(const R2dGameTreeCfg *args)
{
    if (args->at >= s_tree.count)
    {
        return 0;
    }
    const R2dGameTreeRow *const row = &s_tree.rows[args->at];
    const unsigned int hidden = (s_tree.isolating != 0u) ? row->before : row->hidden;
    *args->state_out = (R2dGameTreeState){.id = row->id,
                                          .bits = ((row->closed != 0u) ? R2D_GAME_TREE_STATE_CLOSED : 0u) |
                                                  ((row->off != 0u) ? R2D_GAME_TREE_STATE_OFF : 0u) |
                                                  ((hidden != 0u) ? R2D_GAME_TREE_STATE_HIDDEN : 0u) |
                                                  ((row->adopts != 0u) ? R2D_GAME_TREE_STATE_ADOPTS : 0u)};
    return 1;
}

void r2d_game_tree_stated(const R2dGameTreeCfg *args)
{
    if (statement_sorted(args->states, args->count, sizeof(R2dGameTreeState), game_tree_state_order,
                         g_game_editor_owner) == REDDO2D_NONE)
    {
        return;
    }
    s_tree.isolating = 0u;
    // a text can name more than one default parent, and only the first of them counts
    unsigned int adopts = 1u;
    for (unsigned int at = 0u; at < s_tree.count; at += 1u)
    {
        R2dGameTreeRow *const row = &s_tree.rows[at];
        const unsigned int bits = game_tree_state_bits(args->states, args->count, row->id);
        row->closed = ((row->parent != 0u) && ((bits & R2D_GAME_TREE_STATE_CLOSED) != 0u)) ? 1u : 0u;
        row->off = ((bits & R2D_GAME_TREE_STATE_OFF) != 0u) ? 1u : 0u;
        row->hidden = ((bits & R2D_GAME_TREE_STATE_HIDDEN) != 0u) ? 1u : 0u;
        row->adopts =
            ((row->kind == R2D_GAME_TREE_INSTANCE) && ((bits & R2D_GAME_TREE_STATE_ADOPTS) != 0u)) ? adopts : 0u;
        adopts -= row->adopts;
        row->before = 0u;
    }
    game_tree_seen_listed(&s_part);
}

int r2d_game_tree_hides(const R2dGameTreeCfg *args)
{
    if ((s_tree.count == 0u) || (s_tree.opened != 0u))
    {
        return 0;
    }
    // the layers, then the lights, then the placements, each with a row of the cell at least
    unsigned char *const lights = s_tree.hides + s_tree.layers;
    unsigned char *const placements = lights + s_tree.lights;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_tree.hides, .val = 0, .bytes = s_tree.room);
    unsigned int count[R2D_GAME_TREE_CARRIED + 1u] = {0u};
    for (unsigned int at = 0u; at < s_tree.count; at += 1u)
    {
        const R2dGameTreeRow *const row = &s_tree.rows[at];
        if ((row->hidden == 0u) || (row->kind == R2D_GAME_TREE_ROOM))
        {
            continue;
        }
        const int carried = row->kind == R2D_GAME_TREE_CARRIED;
        unsigned char *const table = (row->kind == R2D_GAME_TREE_LAYER)
                                         ? s_tree.hides
                                         : ((row->kind == R2D_GAME_TREE_LIGHT) ? lights : placements);
        // a bit of REDDO2D_HIDES_* is a byte
        table[row->index] |= (unsigned char)(carried ? REDDO2D_HIDES_LIGHT : REDDO2D_HIDES_SPRITE);
        count[row->kind] += 1u;
    }
    const unsigned int instances = count[R2D_GAME_TREE_INSTANCE] + count[R2D_GAME_TREE_CARRIED];
    args->hidden_out->layers = (count[R2D_GAME_TREE_LAYER] != 0u) ? s_tree.hides : NULL;
    args->hidden_out->lights = (count[R2D_GAME_TREE_LIGHT] != 0u) ? lights : NULL;
    args->hidden_out->placements = (instances != 0u) ? placements : NULL;
    return (count[R2D_GAME_TREE_LAYER] + count[R2D_GAME_TREE_LIGHT] + instances) != 0u;
}

int r2d_game_tree_barred(const R2dGameTreeCfg *args)
{
    const R2dGameTreeRow *const row = game_tree_instance(&s_part, args->index);
    return (row != NULL) && (row->off != 0u);
}

int r2d_game_tree_unseen(const R2dGameTreeCfg *args)
{
    const R2dGameTreeRow *const row = (s_tree.opened == 0u) ? game_tree_instance(&s_part, args->index) : NULL;
    return (row != NULL) && (row->hidden != 0u);
}

void r2d_game_tree_adopted(const R2dGameTreeCfg *args)
{
    for (unsigned int at = 0u; at < s_tree.instances; at += 1u)
    {
        s_tree.rows[s_tree.placed[at]].adopts = (at == args->index) ? 1u : 0u;
    }
}

unsigned int r2d_game_tree_adopter(const R2dGameTreeCfg *args)
{
    (void)args;
    unsigned int at = 0u;
    while ((at < s_tree.instances) && (s_tree.rows[s_tree.placed[at]].adopts == 0u))
    {
        at += 1u;
    }
    return (at < s_tree.instances) ? at : REDDO2D_NONE;
}

void r2d_game_tree_chosen(const R2dGameTreeCfg *args)
{
    unsigned int row = 0u;
    while ((row < s_tree.count) && ((s_tree.rows[row].kind != args->kind) || (s_tree.rows[row].index != args->index)))
    {
        row += 1u;
    }
    // the room is the first row
    s_tree.pick = game_tree_pick_of(s_tree.rows, s_tree.count, (row < s_tree.count) ? row : 0u);
    game_tree_chosen_kept(&s_part, 0);
    game_tree_revealed(&s_part);
}

void r2d_game_tree_picked(const R2dGameTreeCfg *args)
{
    *args->row_out = (s_tree.count != 0u) ? s_tree.rows[s_tree.pick.row] : (R2dGameTreeRow){.kind = R2D_GAME_TREE_ROOM};
}

static unsigned int game_tree_shown(unsigned int at)
{
    return (at < r2d_game_tree_seen(&(R2dGameTreeCfg){.at = at})) ? s_tree.seen[at] : REDDO2D_NONE;
}
