// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_part_picks.c: the selection of the Scene and the texts of the editor
#include "../r2d_text.h"
#include "game_part.h"

GameLens game_editor_lens(const GamePart *part)
{
    GameLens view;
    game_live_lens(part, &(GameLiveCfg){.lens_out = &view});
    return (part->state->editor->runner.seen.width != 0u) ? part->state->editor->lens : view;
}

GameShapeCfg game_editor_shape(const GamePart *part, const char *key)
{
    return (GameShapeCfg){.game =
                              (part->owns->editor->running != 0u) ? &part->owns->editor->runner.play.game : EMBED_NULL,
                          .lens = game_editor_lens(part),
                          .selected = part->owns->editor->selected,
                          .key = key};
}

GameToolCfg game_editor_tool(const GamePart *part, const char *key, int size)
{
    return (GameToolCfg){.runner = &part->owns->editor->runner,
                         .lens = game_editor_lens(part),
                         .index =
                             (part->owns->editor->running != 0u) ? part->owns->editor->selected : R2D_GAME_EDITOR_NONE,
                         .size = size,
                         .key = key};
}

R2dGameTreeRow game_editor_picked(const GamePart *part)
{
    R2dGameTreeRow row;
    game_part_tree_picked(part, &(R2dGameTreeCfg){.row_out = &row});
    return row;
}

void game_editor_selection_ended(const GamePart *part)
{
    game_tool_released(part, &(GameToolCfg){.runner = EMBED_NULL});
    game_region_cleared(part, &(R2dGameRegionCfg){.runner = EMBED_NULL});
    game_shape_cleared(part, &(GameShapeCfg){.game = EMBED_NULL});
    game_inspector_cleared(part, &(GameInspectorCfg){.game = EMBED_NULL});
}

unsigned int game_editor_room(unsigned int pixels)
{
    return (pixels != 0u) ? pixels : 1u;
}

unsigned int game_editor_inside(const GamePart *part, unsigned int side)
{
    const unsigned int margins = 2u * part->state->editor->margin;
    return (side > margins) ? (side - margins) : 1u;
}

int game_editor_still(const GamePart *part, int scene)
{
    const Reddo2dRunnerSeen *const now = &part->owns->editor->runner.seen;
    const Reddo2dRunnerSeen *const next = &part->owns->editor->seen;
    return scene ? ((now->x == next->x) && (now->y == next->y) && (now->width == next->width) &&
                    (now->height == next->height) && (now->clear == next->clear))
                 : (now->width == 0u);
}

CompositorRect game_editor_framed(const GameLens *lens, long long x, long long y, long long width, long long height)
{
    const int left = game_lens_across(lens, x);
    const int top = game_lens_down(lens, y);
    return (CompositorRect){left, top, game_lens_across(lens, x + width) - left,
                            game_lens_down(lens, y + height) - top};
}

int game_editor_listed(const GamePart *part)
{
    return game_batch_open(part, &(GameBatchCfg){.runner = EMBED_NULL}) ||
           game_profile_open(part, &(GameProfileCfg){.runner = EMBED_NULL});
}

int game_editor_snap_picks(unsigned int command)
{
    return (command == R2D_SNAP_PUSH) || (command == R2D_SNAP_ALIGN) ||
           ((command >= R2D_SNAP_TO_HANDLE) && (command <= R2D_SNAP_TURN_TO_OBJECT));
}

int game_editor_snaps(const GamePart *part)
{
    return (part->state->editor->running != 0u) && !game_editor_listed(part) &&
           (part->state->editor->selected != R2D_GAME_EDITOR_NONE) && (game_editor_picked(part).off == 0u);
}

GameNestCfg game_editor_nest(const GamePart *part, const char *name)
{
    const int still =
        (part->owns->editor->running != 0u) && !game_live_plays(part, &(GameLiveCfg){.runner = EMBED_NULL});
    return (GameNestCfg){.game = still ? &part->owns->editor->runner.play.game : EMBED_NULL,
                         .key = part->owns->editor->key,
                         .name = name,
                         .index = part->owns->editor->selected,
                         .index_out = &part->owns->editor->made_index};
}

int game_editor_renames(const char *name)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = EDITOR_RENAME, .cap = REDDO2D_CHAIN_BYTES) != 0;
}

GameCopyCfg game_editor_copy(const GamePart *part, const char *name)
{
    return (GameCopyCfg){.game = game_editor_nest(part, name).game,
                         .key = part->owns->editor->key,
                         .name = name,
                         .index = part->owns->editor->selected,
                         .kind_out = &part->owns->editor->made_kind,
                         .index_out = &part->owns->editor->made_index};
}

int game_editor_isolates(const char *name)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = EDITOR_ISOLATE, .cap = REDDO2D_CHAIN_BYTES) !=
           0;
}

GameAlignCfg game_editor_align(const GamePart *part, const char *name)
{
    return (GameAlignCfg){.runner = (part->owns->editor->running != 0u) ? &part->owns->editor->runner : EMBED_NULL,
                          .key = part->owns->editor->key,
                          .name = name,
                          .index = part->owns->editor->selected};
}

int game_editor_key_is(const char *name, const char *key)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = key, .cap = 16u) != 0;
}

int game_picks_instance(const GamePart *part, unsigned int row)
{
    const R2dGameTreeRow *const read = game_tree_at(part, row);
    return (read != EMBED_NULL) && (read->kind == R2D_GAME_TREE_INSTANCE);
}

void game_picks_first_activated(const GamePart *part)
{
    unsigned int first = 0u;
    while ((game_tree_at(part, first) != EMBED_NULL) && (game_tree_at(part, first)->chosen == 0u))
    {
        first += 1u;
    }
    game_tree_activated(part, (game_tree_at(part, first) != EMBED_NULL) ? first : 0u);
}

void game_picks_turned(const GamePart *part, unsigned int row)
{
    const unsigned int chosen = (game_tree_at(part, row)->chosen == 0u) ? 1u : 0u;
    game_tree_chosen_put(part, row, chosen);
    if (chosen != 0u)
    {
        game_tree_activated(part, row);
    }
    else if (game_tree_active(part) == row)
    {
        game_picks_first_activated(part);
    }
}

unsigned int game_part_picks_row(const GamePart *part, unsigned int index)
{
    const GameTreeRows tree = game_tree_rows(part);
    return game_picks_row(&tree, index);
}

// the rows of the inspector read for the selection, inside the call that reads the text
static void editor_rows_read(const EachTextLengthCfg *given);
// the rows of the inspector read again for the selection
static void editor_rows_again(const GamePart *part);
// The press of `args` on the handle of the instance `nearest`. A press with no key on a selected instance makes it the
// active one, and the release selects it alone
static void editor_handle_pressed(const GamePart *part, const R2dGameEditorCfg *args, GameToolCfg *tool,
                                  unsigned int nearest);
// the editor on the active instance of a selection that changed in the Scene, where `changed` is 1
static void editor_joined(const GamePart *part, int changed);
// the instances on show from the active row to the row `row` of all rows as the new selection
static void picks_through(const GamePart *part, unsigned int row);
// The row `row` of all rows joined to the selection by `how`. 1, or 0 for a row of REDDO2D_NONE
static int picks_joined(const GamePart *part, unsigned int row, unsigned int how);

void game_editor_chosen(const GamePart *part, unsigned int kind, unsigned int index)
{
    game_part_tree_chosen(part, &(R2dGameTreeCfg){.kind = kind, .index = index});
    job_ring_run(part->jobs->ring, part->jobs->followed, EMBED_NULL);
}

void game_editor_inspected(const GamePart *part, const char *text, unsigned long long length)
{
    unsigned int point_at = 0u;
    unsigned int point_line = 0u;
    GameShapeCfg shape = game_editor_shape(part, part->owns->editor->key);
    shape.at_out = &point_at;
    shape.line_out = &point_line;
    (void)game_shape_line(part, &shape);
    const R2dGameTreeRow row = game_editor_picked(part);
    game_inspector_read(part, &(GameInspectorCfg){.game = &part->owns->editor->runner.play.game,
                                                  .kind = row.kind,
                                                  .index = row.index,
                                                  .text = text,
                                                  .length = length,
                                                  .point_at = point_at,
                                                  .point_line = point_line,
                                                  .play_read = &part->owns->editor->runner.play,
                                                  .room = part->owns->editor->runner.world.room});
}

void game_editor_unselected(const GamePart *part)
{
    game_editor_chosen(part, R2D_GAME_TREE_ROOM, 0u);
    game_editor_selection_ended(part);
}

static void editor_rows_read(const EachTextLengthCfg *given)
{
    // Explicit cast reads the context as the records with the context of the caller
    const GamePartUse *const held = (const GamePartUse *)given->context;
    const GamePart *const part = held->part;
    EachTextLengthCfg text = *given;
    text.context = held->context;
    const EachTextLengthCfg *const args = &text;
    (void)args->context;
    game_editor_inspected(part, args->text, args->length);
}

static void editor_rows_again(const GamePart *part)
{
    (void)EMBED_CALL(r2d_text.whole, R2dTextCfg, .key = part->state->editor->key, .each = editor_rows_read,
                     .context = &(GamePartUse){part, (void *)EMBED_NULL});
}

void game_editor_room_followed(const GamePart *part)
{
    if (part->state->editor->runner.world.room == part->state->editor->room)
    {
        return;
    }
    if (game_editor_picked(part).kind == R2D_GAME_TREE_LAYER)
    {
        game_editor_unselected(part);
    }
    job_ring_run(part->jobs->ring, part->jobs->tree_read, EMBED_NULL);
    editor_rows_again(part);
}

void game_editor_let_go(const GamePart *part)
{
    (void)game_inspector_keyed(part, &(GameInspectorCfg){.game = &part->owns->editor->runner.play.game,
                                                         .key = part->owns->editor->key,
                                                         .name = "Escape"});
    game_part_editor_released(part, &(R2dGameEditorCfg){.key = EMBED_NULL});
}

void game_part_editor_profiled(const GamePart *part, const R2dGameEditorCfg *args)
{
    game_editor_let_go(part);
    if (game_batch_open(part, &(GameBatchCfg){.runner = EMBED_NULL}))
    {
        game_batch_turned(part, &(GameBatchCfg){.runner = EMBED_NULL});
    }
    game_profile_turned(part, &(GameProfileCfg){.runner = EMBED_NULL});
    game_play_profiled(part, &(GamePlayCfg){.on = game_part_editor_profiling(part, args)});
}

int game_part_editor_profiling(const GamePart *part, const R2dGameEditorCfg *args)
{
    (void)args;
    return game_profile_open(part, &(GameProfileCfg){.runner = EMBED_NULL});
}

static void editor_handle_pressed(const GamePart *part, const R2dGameEditorCfg *args, GameToolCfg *tool,
                                  unsigned int nearest)
{
    const int alone = args->how == R2D_GAME_PICK_ALONE;
    const int kept = alone && game_part_picks_has(part, &(R2dGamePicksCfg){.index = nearest});
    (void)game_part_picks_pressed(part,
                                  &(R2dGamePicksCfg){.index = nearest, .how = kept ? R2D_GAME_PICK_ADDED : args->how});
    job_ring_run(part->jobs->ring, part->jobs->followed, EMBED_NULL);
    if (kept)
    {
        game_region_waits(part, &(R2dGameRegionCfg){.index = nearest, .how = args->how, .x = args->x, .y = args->y});
    }
    const unsigned int picked = game_part_scene_tool_picked(part, &(R2dSceneToolCfg){.tool = 0u});
    if (alone && (picked != R2D_SCENE_TOOL_ROTATE) && (picked != R2D_SCENE_TOOL_SCALE))
    {
        tool->index = nearest;
        tool->grip = R2D_SCENE_GRIP_PLANE;
        game_tool_taken(part, tool);
    }
}

int game_part_editor_pressed(const GamePart *part, const R2dGameEditorCfg *args)
{
    if (game_editor_listed(part))
    {
        return 0;
    }
    GameShapeCfg shape = game_editor_shape(part, part->owns->editor->key);
    shape.x = args->x;
    shape.y = args->y;
    game_tool_released(part, &(GameToolCfg){.runner = EMBED_NULL});
    game_region_cleared(part, &(R2dGameRegionCfg){.runner = EMBED_NULL});
    // the Scene changes no row whose hand is off, and a gizmo that does not show takes no press
    const int handed = (game_editor_picked(part).off == 0u) &&
                       game_part_scene_options_on(part, &(R2dSceneOptionsCfg){.at = R2D_OPTION_GIZMOS});
    // the points of a shape are of the text, and a play shows none of them
    const int shaped = handed && !game_live_plays(part, &(GameLiveCfg){.runner = EMBED_NULL}) &&
                       game_part_scene_options_on(part, &(R2dSceneOptionsCfg){.at = R2D_OPTION_SHAPES});
    GameToolCfg tool = game_editor_tool(part, part->owns->editor->key, args->size);
    tool.x = args->x;
    tool.y = args->y;
    const unsigned int nearest = (part->owns->editor->running != 0u)
                                     ? game_handle_nearest(part, &(GameHandleCfg){.runner = &part->owns->editor->runner,
                                                                                  .lens = game_editor_lens(part),
                                                                                  .x = args->x,
                                                                                  .y = args->y})
                                     : R2D_GAME_EDITOR_NONE;
    tool.grip =
        (handed && !(shaped && game_shape_near(part, &shape))) ? game_tool_grip(part, &tool) : R2D_SCENE_GRIP_NONE;
    // the handle of another instance comes before the inside of the box of Rect
    const int other = (tool.grip == R2D_SCENE_GRIP_MIDDLE) && (nearest != R2D_GAME_EDITOR_NONE);
    if ((tool.grip != R2D_SCENE_GRIP_NONE) && !(other && (nearest != part->owns->editor->selected)))
    {
        game_tool_taken(part, &tool);
        // the press is one on the handle of the active instance too, where the gizmo stands over it
        if ((nearest != R2D_GAME_EDITOR_NONE) && (nearest == part->owns->editor->selected))
        {
            game_region_waits(part,
                              &(R2dGameRegionCfg){.index = nearest, .how = args->how, .x = args->x, .y = args->y});
        }
        return 0;
    }
    if (shaped && game_shape_pressed(part, &shape))
    {
        game_inspector_cleared(part, &(GameInspectorCfg){.game = EMBED_NULL});
        editor_rows_again(part);
        return 1;
    }
    const unsigned int before = part->owns->editor->selected;
    if (nearest != R2D_GAME_EDITOR_NONE)
    {
        editor_handle_pressed(part, args, &tool, nearest);
    }
    else if (args->how == R2D_GAME_PICK_ALONE)
    {
        game_editor_chosen(part, R2D_GAME_TREE_ROOM, 0u);
    }
    if ((nearest == R2D_GAME_EDITOR_NONE) && (part->owns->editor->running != 0u))
    {
        game_region_begun(part, &(R2dGameRegionCfg){.how = args->how, .x = args->x, .y = args->y});
    }
    // a press that leaves the shapes takes the selected point back, and so the rows read again
    game_inspector_cleared(part, &(GameInspectorCfg){.game = EMBED_NULL});
    editor_rows_again(part);
    return (part->owns->editor->selected != before) ||
           ((args->how != R2D_GAME_PICK_ALONE) && (nearest != R2D_GAME_EDITOR_NONE));
}

void game_editor_selection_begun(const GamePart *part)
{
    game_editor_selection_ended(part);
    job_ring_run(part->jobs->ring, part->jobs->followed, EMBED_NULL);
    editor_rows_again(part);
}

GameCreateCfg game_editor_create(const GamePart *part, const char *name)
{
    const Reddo2dGame *const game =
        (part->owns->editor->running != 0u) ? &part->owns->editor->runner.play.game : EMBED_NULL;
    const Reddo2dWorld *const world = &part->owns->editor->runner.world;
    GameCreateCfg create = {.game = game,
                            .key = part->owns->editor->key,
                            .name = name,
                            .selected = part->owns->editor->selected,
                            .adopter = game_part_tree_adopter(part, &(R2dGameTreeCfg){.at = 0u}),
                            .place_x = ((long long)world->view_x + (world->view_width / 2)) >> REDDO2D_FIXED_SHIFT,
                            .place_y = ((long long)world->view_y + (world->view_height / 2)) >> REDDO2D_FIXED_SHIFT};
    (void)game_part_camera_middle(part, &(GameCameraCfg){.x_out = &create.place_x, .y_out = &create.place_y});
    return create;
}

int game_editor_taken(const GamePart *part, int taken)
{
    if (taken && game_live_plays(part, &(GameLiveCfg){.runner = EMBED_NULL}))
    {
        job_ring_run(part->jobs->ring, part->jobs->owed, EMBED_NULL);
    }
    return taken;
}

int game_part_editor_commanded(const GamePart *part, const R2dGameEditorCfg *args)
{
    const R2dGameTreeRow row = game_editor_picked(part);
    const unsigned int snap = game_snap_command(&(GameSnapCfg){.name = args->name});
    if (snap != R2D_SNAP_COMMANDS)
    {
        (void)game_part_scene_snap_run(part, &(R2dSceneSnapCfg){.at = snap, .parts = 3u});
        return 1;
    }
    const R2dGamePicksCfg picks = {.name = args->name};
    if (r2d_game_picks_named(&picks))
    {
        if (game_part_picks_commanded(part, &picks))
        {
            game_editor_selection_begun(part);
        }
        return 1;
    }
    const GameNestCfg nest = game_editor_nest(part, args->name);
    const GameCopyCfg copy = game_editor_copy(part, args->name);
    if (game_nest_adopted(part, &nest) || game_copy_kept(part, &copy))
    {
        return 1;
    }
    const GameAlignCfg align = game_editor_align(part, args->name);
    if (game_align_named(&align))
    {
        (void)game_editor_taken(part, game_align_commanded(part, &align));
        return 1;
    }
    if (game_editor_isolates(args->name))
    {
        game_part_editor_isolated(part, args);
        return 1;
    }
    if (game_editor_renames(args->name))
    {
        return (nest.game != EMBED_NULL) && game_inspector_renamed(part, &(GameInspectorCfg){.game = nest.game});
    }
    return game_camera_commanded(
        part, &(GameCameraCfg){.runner = (part->owns->editor->running != 0u) ? &part->owns->editor->runner : EMBED_NULL,
                               .name = args->name,
                               .kind = row.kind,
                               .index = row.index});
}

int game_part_editor_barred(const GamePart *part, const R2dGameEditorCfg *args)
{
    const R2dGamePicksCfg picks = {.name = args->name};
    if (r2d_game_picks_named(&picks))
    {
        return !game_part_picks_offered(part, &picks);
    }
    const GameNestCfg nest = game_editor_nest(part, args->name);
    if (game_nest_named(&nest))
    {
        return !game_nest_offered(part, &nest);
    }
    const GameCopyCfg copy = game_editor_copy(part, args->name);
    if (game_copy_named(&copy))
    {
        return !game_copy_offered(part, &copy);
    }
    const GameAlignCfg align = game_editor_align(part, args->name);
    if (game_align_named(&align))
    {
        return !game_align_offered(part, &align);
    }
    if (game_editor_isolates(args->name))
    {
        R2dGameTreeEyes eyes = {0};
        game_part_tree_eyes(part, &(R2dGameTreeCfg){.eyes_out = &eyes});
        return (eyes.isolating == 0u) && (game_editor_picked(part).kind == R2D_GAME_TREE_ROOM);
    }
    if (game_editor_renames(args->name))
    {
        return (nest.game == EMBED_NULL) || (nest.index >= nest.game->count.placements);
    }
    const GameCreateCfg create = game_editor_create(part, args->name);
    const int camera = game_camera_named(&(GameCameraCfg){.name = args->name});
    const unsigned int snap = game_snap_command(&(GameSnapCfg){.name = args->name});
    if (snap != R2D_SNAP_COMMANDS)
    {
        return (part->state->editor->running == 0u) || (game_editor_snap_picks(snap) && !game_editor_snaps(part));
    }
    return camera ? (part->state->editor->running == 0u)
                  : (game_create_named(&create) && !game_create_offered(part, &create));
}

static void editor_joined(const GamePart *part, int changed)
{
    if (changed)
    {
        job_ring_run(part->jobs->ring, part->jobs->followed, EMBED_NULL);
        game_inspector_cleared(part, &(GameInspectorCfg){.game = EMBED_NULL});
        editor_rows_again(part);
    }
}

int game_part_editor_moved(const GamePart *part, const R2dGameEditorCfg *args)
{
    GameShapeCfg shape = game_editor_shape(part, part->owns->editor->key);
    shape.x = args->x;
    shape.y = args->y;
    if (!game_live_plays(part, &(GameLiveCfg){.runner = EMBED_NULL}) && game_shape_moved(part, &shape))
    {
        return 1;
    }
    // a press that begins a rectangle takes no part of a gizmo, and thus no drag of a tool follows here
    editor_joined(part, (part->owns->editor->running != 0u) &&
                            game_region_moved(part, &(R2dGameRegionCfg){.runner = &part->owns->editor->runner,
                                                                        .lens = game_editor_lens(part),
                                                                        .x = args->x,
                                                                        .y = args->y}));
    GameToolCfg tool = game_editor_tool(part, part->owns->editor->key, args->size);
    tool.x = args->x;
    tool.y = args->y;
    tool.even = args->even;
    tool.stepped = args->stepped;
    return (part->owns->editor->running != 0u) && (part->owns->editor->selected != R2D_GAME_EDITOR_NONE) &&
           game_editor_taken(part, game_tool_moved(part, &tool));
}

void game_part_editor_released(const GamePart *part, const R2dGameEditorCfg *args)
{
    (void)args;
    game_tool_released(part, &(GameToolCfg){.runner = EMBED_NULL});
    game_shape_released(part, &(GameShapeCfg){.game = EMBED_NULL});
    editor_joined(part, game_region_released(part, &(R2dGameRegionCfg){.runner = EMBED_NULL}));
}

void game_part_editor_eyed(const GamePart *part, const R2dGameEditorCfg *args)
{
    game_part_tree_eyed(part, &(R2dGameTreeCfg){.at = args->index, .every = args->every});
    job_ring_run(part->jobs->ring, part->jobs->owed, EMBED_NULL);
}

void game_part_editor_isolated(const GamePart *part, const R2dGameEditorCfg *args)
{
    (void)args;
    (void)game_part_tree_isolated(part, &(R2dGameTreeCfg){.at = 0u});
    job_ring_run(part->jobs->ring, part->jobs->owed, EMBED_NULL);
}

int game_part_editor_keyed(const GamePart *part, const R2dGameEditorCfg *args)
{
    const int inspected = game_inspector_keyed(
        part, &(GameInspectorCfg){.game = &part->owns->editor->runner.play.game, .key = args->key, .name = args->name});
    (void)game_editor_taken(part, inspected == R2D_GAME_EDITOR_WRITTEN);
    if ((inspected != R2D_GAME_EDITOR_PASSED) || game_editor_listed(part))
    {
        return inspected;
    }
    if (game_editor_key_is(args->name, "L"))
    {
        game_part_tree_handed(part, &(R2dGameTreeCfg){.at = REDDO2D_NONE, .every = 1});
        return R2D_GAME_EDITOR_TAKEN;
    }
    if (game_editor_key_is(args->name, "H"))
    {
        game_part_editor_eyed(part, &(R2dGameEditorCfg){.index = R2D_GAME_EDITOR_NONE, .every = 1});
        return R2D_GAME_EDITOR_TAKEN;
    }
    if (game_editor_key_is(args->name, "Shift+H"))
    {
        game_part_editor_isolated(part, args);
        return R2D_GAME_EDITOR_TAKEN;
    }
    GameShapeCfg shape = game_editor_shape(part, args->key);
    shape.name = args->name;
    return game_live_plays(part, &(GameLiveCfg){.runner = EMBED_NULL}) ? R2D_GAME_EDITOR_PASSED
                                                                       : game_shape_keyed(part, &shape);
}

int game_part_editor_edge(const GamePart *part, const R2dGameEditorCfg *args)
{
    if ((part->owns->batches->selected == R2D_GAME_EDITOR_NONE) || (args->index >= part->owns->batches->edges))
    {
        return 0;
    }
    const Compositor *const compositor = &part->owns->batches->runner->compositor;
    const CompositorEdge *const edge =
        &compositor->surface[GAME_BATCH_SURFACE].edge[compositor->lane[0].edge_reaching[args->index]];
    const GameLens *const lens = &part->owns->batches->lens;
    const unsigned int drawn = part->owns->batches->runner->fit.drawn;
    // an edge of a room lies far inside an int, and thus its place in 16.16 fits 64 bits
    *args->body_out = (R2dGameEditorBody){.x0 = game_batch_framed(lens, drawn, (long long)(edge->x0 * BATCH_ONE), 0u),
                                          .y0 = game_batch_framed(lens, drawn, (long long)(edge->y0 * BATCH_ONE), 1u),
                                          .x1 = game_batch_framed(lens, drawn, (long long)(edge->x1 * BATCH_ONE), 0u),
                                          .y1 = game_batch_framed(lens, drawn, (long long)(edge->y1 * BATCH_ONE), 1u),
                                          .kind = R2D_GAME_EDITOR_EDGE};
    return 1;
}

void game_part_editor_zoomed(const GamePart *part, const R2dGameEditorCfg *args)
{
    if (part->owns->camera->zoom == 0)
    {
        return;
    }
    const GameLens before = game_zoom_lens(&(GameZoomCfg){.zoom = part->owns->camera->zoom});
    const int steps = (args->steps < 0) ? -args->steps : args->steps;
    for (int step = 0; step < steps; step += 1)
    {
        const GameZoomCfg step_zoom = {.zoom = part->owns->camera->zoom,
                                       .nearest = part->owns->camera->nearest,
                                       .farthest = part->owns->camera->farthest};
        part->owns->camera->zoom = (args->steps > 0) ? game_zoom_nearer(&step_zoom) : game_zoom_farther(&step_zoom);
    }
    const GameLens after = game_zoom_lens(&(GameZoomCfg){.zoom = part->owns->camera->zoom});
    // the sides of the Scene are far inside an int
    const long long across = (long long)args->x - (long long)(part->owns->camera->width / 2u);
    const long long down = (long long)args->y - (long long)(part->owns->camera->height / 2u);
    if (part->owns->camera->locked == 0u)
    {
        part->owns->camera->x += game_lens_way(&before, across) - game_lens_way(&after, across);
        part->owns->camera->y += game_lens_way(&before, down) - game_lens_way(&after, down);
    }
}

int game_part_editor_row(const GamePart *part, const WindowImageRowCfg *args)
{
    const Raster *const frame =
        (part->owns->mean->raster.pixels != EMBED_NULL) ? &part->owns->mean->raster : &part->owns->frame->raster;
    const int inside = (frame->pixels != EMBED_NULL) && (args->y < frame->height) && (args->x <= frame->width) &&
                       (args->width <= frame->width - args->x);
    if (!inside)
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->out,
               .src = frame->pixels + ((unsigned long long)args->y * frame->width) + args->x,
               .bytes = (unsigned long long)args->width * EMBED_SIZEOF(Color));
    return 1;
}

int game_part_editor_row_pressed(const GamePart *part, const R2dGameEditorCfg *args)
{
    const GameProfileCfg profile = {.index = args->index};
    if (game_profile_open(part, &profile))
    {
        return game_profile_pressed(part, &profile);
    }
    const GameBatchCfg batch = {.index = args->index};
    if (game_batch_open(part, &batch))
    {
        return game_batch_pressed(part, &batch);
    }
    R2dGameEditorRow row;
    if (!game_inspector_row(part, args->index, &row) || (row.refused != 0u) || (row.kind == R2D_GAME_EDITOR_ROW_VALUE))
    {
        return 0;
    }
    // the field of a mixed value begins empty, and it writes nothing until the reader changes it
    row.length = (row.mixed != 0u) ? 0u : row.length;
    row.value[row.length] = '\0';
    part->owns->inspector->editing = args->index;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = part->owns->inspector->field, .src = row.value, .bytes = row.length + 1u);
    part->owns->inspector->field_length = row.length;
    part->owns->inspector->refused = REDDO2D_READ;
    part->owns->inspector->alone = 0u;
    part->owns->inspector->blank = row.mixed;
    return 1;
}

int game_part_editor_typed(const GamePart *part, const R2dGameEditorCfg *args)
{
    if (part->owns->inspector->editing == R2D_GAME_EDITOR_NONE)
    {
        return 0;
    }
    const unsigned long long room = R2D_GAME_EDITOR_VALUE_BYTES - 1u - part->owns->inspector->field_length;
    // a text takes a blank, the first of the gaps, and its write puts it in quotes
    R2dGameEditorRow row = {.spaced = 0u};
    const unsigned int blank =
        (game_inspector_row(part, part->owns->inspector->editing, &row) && (row.spaced != 0u)) ? 1u : 0u;
    const int parted = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = args->text, .cap = args->length,
                                  .other = s_inspector_gaps + blank,
                                  .other_cap = EMBED_SIZEOF(s_inspector_gaps) - 1u - blank) != args->length;
    part->owns->inspector->refused =
        (args->length > room) ? REDDO2D_TEXT_LONG : (parted ? REDDO2D_WORD_COUNT : REDDO2D_READ);
    if (part->owns->inspector->refused != REDDO2D_READ)
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = part->owns->inspector->field + part->owns->inspector->field_length,
               .src = args->text, .bytes = args->length);
    // the room of the field is below R2D_GAME_EDITOR_VALUE_BYTES
    part->owns->inspector->field_length += (unsigned int)args->length;
    part->owns->inspector->field[part->owns->inspector->field_length] = '\0';
    part->owns->inspector->blank = 0u;
    return 1;
}

static void picks_through(const GamePart *part, unsigned int row)
{
    const unsigned int active = game_tree_active(part);
    const unsigned int first = (active < row) ? active : row;
    const unsigned int last = (active < row) ? row : active;
    for (unsigned int at = 0u; game_tree_at(part, at) != EMBED_NULL; at += 1u)
    {
        game_tree_chosen_put(part, at, 0u);
    }
    for (unsigned int shown = 0u; game_tree_shown(part, shown) != REDDO2D_NONE; shown += 1u)
    {
        const unsigned int at = game_tree_shown(part, shown);
        game_tree_chosen_put(part, at, ((at >= first) && (at <= last) && game_picks_instance(part, at)) ? 1u : 0u);
    }
    // the active row can stand under a closed arrow
    game_tree_chosen_put(part, active, 1u);
}

static int picks_joined(const GamePart *part, unsigned int row, unsigned int how)
{
    if (row == REDDO2D_NONE)
    {
        return 0;
    }
    if ((how == R2D_GAME_PICK_KEPT) && (game_tree_at(part, row)->chosen != 0u))
    {
        return 1;
    }
    const int alone = (how == R2D_GAME_PICK_ALONE) || (how == R2D_GAME_PICK_KEPT);
    if (alone || !game_picks_instance(part, row) || !game_picks_instance(part, game_tree_active(part)))
    {
        const R2dGameTreeRow *const read = game_tree_at(part, row);
        game_part_tree_chosen(part, &(R2dGameTreeCfg){.kind = read->kind, .index = read->index});
    }
    else if (how == R2D_GAME_PICK_TURNED)
    {
        game_picks_turned(part, row);
    }
    else if (how == R2D_GAME_PICK_ADDED)
    {
        game_tree_chosen_put(part, row, 1u);
        game_tree_activated(part, row);
    }
    else
    {
        picks_through(part, row);
    }
    return 1;
}

int game_part_picks_joined(const GamePart *part, const R2dGamePicksCfg *args)
{
    return picks_joined(part, game_tree_shown(part, args->at), args->how);
}

int game_part_picks_pressed(const GamePart *part, const R2dGamePicksCfg *args)
{
    const int joined = picks_joined(part, game_part_picks_row(part, args->index), args->how);
    game_tree_revealed(part);
    return joined;
}

void game_part_picks_marked(const GamePart *part, const R2dGamePicksCfg *args)
{
    const GameTreeRows tree = game_tree_rows(part);
    game_picks_marked(&tree, args);
}

int game_part_picks_given(const GamePart *part, const R2dGamePicksCfg *args)
{
    unsigned int changed = 0u;
    for (unsigned int at = 0u; game_tree_at(part, at) != EMBED_NULL; at += 1u)
    {
        const R2dGameTreeRow *const row = game_tree_at(part, at);
        const int is = game_picks_instance(part, at) && (row->index < args->count) && (args->marks[row->index] != 0u);
        changed |= ((row->chosen != 0u) != is) ? 1u : 0u;
        game_tree_chosen_put(part, at, is ? 1u : 0u);
    }
    if ((changed != 0u) && (game_tree_at(part, game_tree_active(part))->chosen == 0u))
    {
        game_picks_first_activated(part);
    }
    return changed != 0u;
}

unsigned int game_part_picks_count(const GamePart *part, const R2dGamePicksCfg *args)
{
    const GameTreeRows tree = game_tree_rows(part);
    return game_picks_count(&tree, args);
}

int game_part_picks_has(const GamePart *part, const R2dGamePicksCfg *args)
{
    const R2dGameTreeRow *const read = game_tree_at(part, game_part_picks_row(part, args->index));
    return (read != EMBED_NULL) && (read->chosen != 0u);
}

void game_part_picks_tops(const GamePart *part, const R2dGamePicksCfg *args)
{
    const GameTreeRows tree = game_tree_rows(part);
    game_picks_tops(&tree, args, game_part_picks_has(part, args));
}

int game_part_picks_activated(const GamePart *part, const R2dGamePicksCfg *args)
{
    if (!game_part_picks_has(part, args))
    {
        return 0;
    }
    game_tree_activated(part, game_part_picks_row(part, args->index));
    game_tree_revealed(part);
    return 1;
}

int game_part_picks_offered(const GamePart *part, const R2dGamePicksCfg *args)
{
    const unsigned int command = game_picks_command(args->name);
    if (command == PICKS_NONE)
    {
        return (game_tree_at(part, 0u) != EMBED_NULL) && (game_tree_active(part) != 0u);
    }
    if (command == PICKS_CHILDREN)
    {
        return game_part_picks_count(part, &(R2dGamePicksCfg){.tops = 1}) != 0u;
    }
    const GameTreeRows tree = game_tree_rows(part);
    return (command < PICKS_COMMANDS) && game_picks_instances(&tree);
}

int game_part_picks_commanded(const GamePart *part, const R2dGamePicksCfg *args)
{
    if (!game_part_picks_offered(part, args))
    {
        return 0;
    }
    const unsigned int command = game_picks_command(args->name);
    unsigned int top = REDDO2D_NONE;
    for (unsigned int at = 0u; game_tree_at(part, at) != EMBED_NULL; at += 1u)
    {
        const R2dGameTreeRow *const row = game_tree_at(part, at);
        const int before = row->chosen != 0u;
        const int below = !game_picks_top(row, before, &top) && (top != REDDO2D_NONE);
        const int left = (command == PICKS_CHILDREN) ? (before || below) : ((command == PICKS_INVERTED) && !before);
        game_tree_chosen_put(part, at, (game_picks_instance(part, at) && ((command == PICKS_ALL) || left)) ? 1u : 0u);
    }
    const R2dGameTreeRow *const active = game_tree_at(part, game_tree_active(part));
    if ((active == EMBED_NULL) || (active->chosen == 0u))
    {
        game_picks_first_activated(part);
    }
    return 1;
}

int game_part_editor_playing(const GamePart *part, const R2dGameEditorCfg *args)
{
    (void)args;
    return part->state->play->playing != 0u;
}
