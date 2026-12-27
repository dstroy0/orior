// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_part_tool.c: the tools of the Scene, their snaps and their handles
#include "game_part.h"

int game_align_offered(const GamePart *part, const GameAlignCfg *args)
{
    if ((args->runner == EMBED_NULL) || (args->index >= args->runner->play.game.count.placements))
    {
        return 0;
    }
    GameAlignCenter center;
    const GameFrames frames = game_frames_view(part);
    return (game_align_command(args->name) != GAME_ALIGN_CENTER) ||
           (!game_live_plays(part, &(GameLiveCfg){.runner = EMBED_NULL}) &&
            game_align_centered(args, &frames, &center));
}

void game_snap_kept(const GamePart *part)
{
    const double *const value = part->owns->snap->snap.value;
    const int custom = (arith_abs(value[R2D_SNAP_PLACE_X]) > 0.0) || (arith_abs(value[R2D_SNAP_PLACE_Y]) > 0.0) ||
                       (arith_abs(value[R2D_SNAP_TURN]) > 0.0);
    if (custom)
    {
        part->owns->snap->custom[0] = value[R2D_SNAP_PLACE_X];
        part->owns->snap->custom[1] = value[R2D_SNAP_PLACE_Y];
        part->owns->snap->custom[2] = value[R2D_SNAP_TURN];
        part->owns->snap->snap.custom = 1;
    }
}

void game_snap_cleared(const GamePart *part, const GameSnapCfg *args)
{
    (void)args;
    part->owns->snap->begun = 0;
    game_snap_world(part, args);
    part->owns->snap->snap.custom = 0;
}

void game_snap_begun(const GamePart *part, const GameSnapCfg *args)
{
    if (part->owns->snap->begun)
    {
        return;
    }
    part->owns->snap->begun = 1;
    const Reddo2dPlay *const play = &args->runner->play;
    const int mapped = (play->game.count.maps != 0u) && (play->maps[0].tile_width != 0u);
    part->owns->snap->snap.value[R2D_SNAP_GRID_X] = mapped ? (double)play->maps[0].tile_width : R2D_SNAP_GRID;
    part->owns->snap->snap.value[R2D_SNAP_GRID_Y] = mapped ? (double)play->maps[0].tile_height : R2D_SNAP_GRID;
    part->owns->snap->snap.value[R2D_SNAP_STEP_X] = part->owns->snap->snap.value[R2D_SNAP_GRID_X] / 2.0;
    part->owns->snap->snap.value[R2D_SNAP_STEP_Y] = part->owns->snap->snap.value[R2D_SNAP_GRID_Y] / 2.0;
}

void game_snap_carried(const GamePart *part, const GameSnapCfg *args)
{
    if (args->parts != 0u)
    {
        part->owns->snap->snap.value[R2D_SNAP_PLACE_X] = args->from[0];
        part->owns->snap->snap.value[R2D_SNAP_PLACE_Y] = args->from[1];
    }
    else
    {
        part->owns->snap->snap.value[R2D_SNAP_TURN] = args->amount;
    }
    game_snap_kept(part);
}

void game_snap_world(const GamePart *part, const GameSnapCfg *args)
{
    (void)args;
    part->owns->snap->snap.value[R2D_SNAP_PLACE_X] = 0.0;
    part->owns->snap->snap.value[R2D_SNAP_PLACE_Y] = 0.0;
    part->owns->snap->snap.value[R2D_SNAP_TURN] = 0.0;
}

void game_snap_custom(const GamePart *part, const GameSnapCfg *args)
{
    (void)args;
    if (part->owns->snap->snap.custom)
    {
        part->owns->snap->snap.value[R2D_SNAP_PLACE_X] = part->owns->snap->custom[0];
        part->owns->snap->snap.value[R2D_SNAP_PLACE_Y] = part->owns->snap->custom[1];
        part->owns->snap->snap.value[R2D_SNAP_TURN] = part->owns->snap->custom[2];
    }
}

double game_tool_pointer(const GamePart *part, int x, int y)
{
    return arith_atan2((double)part->state->tool->at[1] - y, (double)x - part->state->tool->at[0]) * GAME_POSE_DEGREES;
}

unsigned int game_tool_spun(const GamePart *part, const GameToolCfg *args, double value[GAME_TOOL_VALUES])
{
    const GamePose *const start = &part->owns->tool->start;
    const double pointer = game_tool_pointer(part, args->x, args->y);
    part->owns->tool->turned += game_tool_angle(pointer - part->owns->tool->pointer);
    part->owns->tool->pointer = pointer;
    const double turned_by = game_snap_turn(
        &(GameSnapCfg){.snap = &part->owns->snap->snap, .amount = part->owns->tool->turned, .stepped = args->stepped});
    const double angle = arith_round(game_tool_angle(start->angle + turned_by) * 100.0) / 100.0;
    value[GAME_TOOL_ANGLE] = angle;
    const double turn = (angle - start->angle) / GAME_POSE_DEGREES;
    const GamePose turned = {.cosine = arith_cos(turn), .sine = arith_sin(turn)};
    double way[2];
    game_pose_turned(&turned, start->place[0] - start->middle[0], start->place[1] - start->middle[1], way);
    value[GAME_TOOL_X] = start->middle[0] + way[0];
    value[GAME_TOOL_Y] = start->middle[1] + way[1];
    const unsigned int places = part->owns->tool->center ? ((1u << GAME_TOOL_X) | (1u << GAME_TOOL_Y)) : 0u;
    return places | (1u << GAME_TOOL_ANGLE);
}

void game_tool_released(const GamePart *part, const GameToolCfg *args)
{
    (void)args;
    part->owns->tool->grip = R2D_SCENE_GRIP_NONE;
}

// The bounds of the values, in their order. A size of 0 is no grid, and thus the least size is an eighth of a pixel
static const SnapBound s_bounds[R2D_SNAP_VALUES] = {
    {0.125, 32767.0}, {0.125, 32767.0}, {0.125, 32767.0},    {0.125, 32767.0},    {0.01, 360.0},
    {0.0001, 1000.0}, {0.0, 1.0},       {-32767.0, 32767.0}, {-32767.0, 32767.0}, {-360.0, 360.0}};

// The variable of each value of a drag, by its GAME_TOOL_* number
static const unsigned int s_variables[GAME_TOOL_VALUES] = {REDDO2D_VARIABLE_X, REDDO2D_VARIABLE_Y,
                                                           REDDO2D_VARIABLE_IMAGE_XSCALE, REDDO2D_VARIABLE_IMAGE_YSCALE,
                                                           REDDO2D_VARIABLE_IMAGE_ANGLE};

// The instance put at the middle of the Scene, with the turn 0 where `turned` is 1. A group goes there by one way, with
// its gizmo at that middle
static int align_moved(const GamePart *part, const GameAlignCfg *args, int turned);
// the middle of the Scene put at the instance
static int align_viewed(const GamePart *part, const GameAlignCfg *args);
// The pose of the instance `index` of the game of `runner` into `pose_out`. Its gizmo is at the middle of its sprite
// where `center` is 1, and at its place where that is 0. 1, or 0 where game_pose_lives gives 0
static int game_pose_read(const GamePart *part, const GamePoseCfg *args);
// The pose of the gizmo of `args` into `pose_out`: that of the group, or that of the instance where the selection has
// no group. 1, or 0 where the game has no such instance
static int tool_pose(const GamePart *part, const GameToolCfg *args, GamePose *pose_out);
// Where the instance `index` is into `place_out`. The middle is that of the group where the selection has one. 1, or 0
// where the game has no such instance
static int game_tool_placed(const GamePart *part, const GameToolCfg *args);
// The pose of the gizmo of the group into `pose_out`, where the instance `index` of `tool` is the active one. Its
// scales are 1, and it has no skew. Its turn is that of the active instance, or 0 for the box of Rect with Global. 1,
// or 0 where the selection has no group: the instance then has the gizmo of its own
static int game_tool_group_pose(const GamePart *part, const GameToolGroupCfg *args);
// The place of each top at the press of a drag kept. 1, or 0 where the selection has no group
static int game_tool_group_taken(const GamePart *part, const GameToolGroupCfg *args);
// The group moved from the pose `start` of the press to the values `value` of that pose. The tops go round the pose
// where `round` is 1. The lines go into the view `key` of `tool` as one write with its `drag`, or into the world while
// the game plays. 1 where the text or the world changed
static int game_tool_group_moved(const GamePart *part, const GameToolGroupCfg *args);
// The group moved by one way, and the middle of its gizmo goes to the place `value` of the room. With `turned`, each
// top gets the turn 0 too. 1 where the text or the world changed. 0 where the selection has no group
static int game_tool_group_sent(const GamePart *part, const GameToolGroupCfg *args);
// Each top pushed to the grid on the axes of `parts` of `tool`, or with `push` of 0 turned as the grid. 1 where the
// text or the world changed
static int game_tool_group_gridded(const GamePart *part, const GameToolGroupCfg *args);
// The instance of `args` pushed on the grid on the axes of `parts`, or turned as the grid. With a group, each top of it
// goes. 1 where the text changed
static int tool_gridded(const GamePart *part, const GameToolCfg *args, const GameToolPlace *place, int push);
// The command `command` of Grid and Snap (game_editor.h) run on the instance `index`, on the axes of `parts` for a
// push. A push and an align go to each top of a group.
//
// 1 where the grid or the text in the view `key` changed
static int game_tool_snapped(const GamePart *part, const GameToolCfg *args);
// the new values of `args` written into the instance in the world. 1 where the world took one
static int tool_live_written(const GamePart *part, const GameToolCfg *args);
// The values `args->value` of the room as the values of the line into `local`: those inside the parent of the instance.
// A value that does not go in is that of the instance now. 1, or 0 where the parent gives no way back
static int tool_local(const GamePart *part, const GameToolCfg *args, double local[GAME_TOOL_VALUES]);

int game_part_scene_snap_run(const GamePart *part, const R2dSceneSnapCfg *args)
{
    R2dSceneSnap snap;
    game_part_scene_snap_read(part, &(R2dSceneSnapCfg){.snap_out = &snap});
    GameToolCfg tool = game_editor_tool(part, part->state->editor->key, 0);
    tool.command = args->at;
    tool.parts = args->parts;
    switch (args->at)
    {
    case R2D_SNAP_SETTINGS:
        game_part_scene_snap_switched(part, &(R2dSceneSnapCfg){.at = R2D_SNAP_OPEN});
        return 1;
    case R2D_SNAP_TOGGLE:
        game_part_scene_snap_switched(part, &(R2dSceneSnapCfg){.at = R2D_SNAP_GRIDDED});
        return 1;
    case R2D_SNAP_GROW:
    case R2D_SNAP_SHRINK:
        for (unsigned int axis = 0u; axis < 2u; axis += 1u)
        {
            const double times = (args->at == R2D_SNAP_GROW) ? 2.0 : 0.5;
            game_part_scene_snap_valued(part, &(R2dSceneSnapCfg){.at = R2D_SNAP_GRID_X + axis,
                                                                 .value = snap.value[R2D_SNAP_GRID_X + axis] * times});
        }
        return 1;
    case R2D_SNAP_WORLD:
        game_snap_world(part, &(GameSnapCfg){.runner = EMBED_NULL});
        return 1;
    case R2D_SNAP_CUSTOM:
        game_snap_custom(part, &(GameSnapCfg){.runner = EMBED_NULL});
        return snap.custom;
    default:
        return game_editor_snap_picks(args->at) && game_editor_snaps(part) &&
               game_editor_taken(part, game_tool_snapped(part, &tool));
    }
}

int game_part_scene_snap_grid(const GamePart *part, const R2dSceneSnapCfg *args)
{
    if (part->owns->editor->running == 0u)
    {
        return 0;
    }
    game_snap_begun(part, &(GameSnapCfg){.runner = &part->owns->editor->runner});
    R2dSceneSnap snap;
    game_part_scene_snap_read(part, &(R2dSceneSnapCfg){.snap_out = &snap});
    const GameLens lens = game_editor_lens(part);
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

static int align_moved(const GamePart *part, const GameAlignCfg *args, int turned)
{
    long long x = 0LL;
    long long y = 0LL;
    // a place of the camera is inside the places of a room, and a double holds it whole
    const int placed = game_part_camera_middle(part, &(GameCameraCfg){.x_out = &x, .y_out = &y});
    const double value[GAME_TOOL_VALUES] = {[GAME_TOOL_X] = (double)x, [GAME_TOOL_Y] = (double)y};
    const unsigned int written = (1u << GAME_TOOL_X) | (1u << GAME_TOOL_Y) | (turned ? (1u << GAME_TOOL_ANGLE) : 0u);
    const GameToolCfg tool = {.runner = args->runner,
                              .index = args->index,
                              .key = args->key,
                              .value = value,
                              .written = written,
                              .drag = R2D_TEXT_ALONE};
    GamePose pose;
    const GameToolGroupCfg group = {.tool = &tool, .pose_out = &pose, .value = value, .turned = turned};
    return placed &&
           (game_tool_group_pose(part, &group) ? game_tool_group_sent(part, &group) : game_tool_written(part, &tool));
}

static int align_viewed(const GamePart *part, const GameAlignCfg *args)
{
    Reddo2dTransform frame = {0};
    long long x = 0LL;
    long long y = 0LL;
    int zoom = 0;
    if (!game_part_camera_place(part, &(GameCameraCfg){.x_out = &x, .y_out = &y, .zoom_out = &zoom}) ||
        !game_part_nested_frame(part, &(GameNestedCfg){.index = args->index, .frame_out = &frame}))
    {
        return 0;
    }
    const double place[3] = {(double)frame.x, (double)frame.y, (double)zoom};
    game_camera_placed(part, &(GameCameraCfg){.place = place});
    return 1;
}

int game_align_commanded(const GamePart *part, const GameAlignCfg *args)
{
    if (!game_align_offered(part, args))
    {
        return 0;
    }
    GameAlignCenter center;
    const GameFrames frames = game_frames_view(part);
    switch (game_align_command(args->name))
    {
    case GAME_ALIGN_CENTER:
        return game_align_centered(args, &frames, &center) &&
               (EMBED_CALL(game_family_written, GameFamilyCfg, .game = center.game, .key = args->key,
                           .index = args->index, .edited = game_align_center_edited,
                           .context = &center) == REDDO2D_READ);
    case GAME_ALIGN_MOVE:
        return align_moved(part, args, 0);
    case GAME_ALIGN_WITH:
        return align_moved(part, args, 1);
    case GAME_ALIGN_VIEW:
        return align_viewed(part, args);
    case GAME_ALIGN_TOGGLE:
        return game_inspector_toggled(part, &(GameInspectorCfg){.game = &args->runner->play.game, .key = args->key});
    default:
        return 0;
    }
}

int game_handle_of(const GamePart *part, const GameHandleCfg *args)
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
    const int lives = game_part_nested_frame(part, &nested) && game_part_nested_active(part, &nested);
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
        .hidden = (!lives || game_part_tree_unseen(part, &(R2dGameTreeCfg){.index = args->index})) ? 1u : 0u,
    };
    return 1;
}

unsigned int game_handle_nearest(const GamePart *part, const GameHandleCfg *args)
{
    unsigned int nearest = R2D_GAME_EDITOR_NONE;
    long long least = (long long)R2D_GAME_EDITOR_GRIP * R2D_GAME_EDITOR_GRIP;
    R2dGameEditorHandle handle;
    GameHandleCfg each = *args;
    each.handle_out = &handle;
    for (each.index = 0u; game_handle_of(part, &each) != 0; each.index += 1u)
    {
        const long long across = (long long)handle.x - args->x;
        const long long down = (long long)handle.y - args->y;
        const long long distance = (across * across) + (down * down);
        if ((distance <= least) && (handle.hidden == 0u) &&
            !game_part_tree_barred(part, &(R2dGameTreeCfg){.index = each.index}))
        {
            least = distance;
            nearest = each.index;
        }
    }
    return nearest;
}

int game_part_scene_options_on(const GamePart *part, const R2dSceneOptionsCfg *args)
{
    return (args->at < R2D_OPTIONS) && part->state->options->on[args->at];
}

int game_pose_lives(const GamePart *part, const GamePoseCfg *args)
{
    Reddo2dTransform frame;
    return game_part_nested_frame(part, &(GameNestedCfg){.index = args->index, .frame_out = &frame});
}

static int game_pose_read(const GamePart *part, const GamePoseCfg *args)
{
    const Reddo2dWorld *const world = &args->runner->world;
    Reddo2dTransform frame = {0};
    if (!game_part_nested_frame(part, &(GameNestedCfg){.index = args->index, .frame_out = &frame}))
    {
        return 0;
    }
    const Reddo2dPlacement *const placement = &args->runner->play.game.placements[args->index];
    // the instance of a game that plays shows the sprite that the world gives it
    const unsigned int row = game_live_plays(part, &(GameLiveCfg){.index = args->index})
                                 ? game_live_row(part, &(GameLiveCfg){.index = args->index})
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

void game_part_scene_snap_read(const GamePart *part, const R2dSceneSnapCfg *args)
{
    *args->snap_out = part->state->snap->snap;
}

void game_part_scene_snap_switched(const GamePart *part, const R2dSceneSnapCfg *args)
{
    if (args->at < R2D_SNAP_SWITCHES)
    {
        part->owns->snap->snap.on[args->at] = !part->owns->snap->snap.on[args->at];
    }
}

void game_part_scene_snap_valued(const GamePart *part, const R2dSceneSnapCfg *args)
{
    if (args->at >= R2D_SNAP_VALUES)
    {
        return;
    }
    const double value = arith_clamp(args->value, s_bounds[args->at].least, s_bounds[args->at].most);
    part->owns->snap->snap.value[args->at] = value;
    // each size on x has its size on y after it
    if ((args->both != 0) && ((args->at == R2D_SNAP_GRID_X) || (args->at == R2D_SNAP_STEP_X)))
    {
        part->owns->snap->snap.value[args->at + 1u] = value;
    }
    game_snap_kept(part);
}

unsigned int game_part_scene_tool_picked(const GamePart *part, const R2dSceneToolCfg *args)
{
    (void)args;
    return part->state->tool->tool;
}

int game_part_scene_tool_centered(const GamePart *part, const R2dSceneToolCfg *args)
{
    (void)args;
    return part->state->tool->center;
}

int game_part_scene_tool_global(const GamePart *part, const R2dSceneToolCfg *args)
{
    (void)args;
    return part->state->tool->global;
}

static int tool_pose(const GamePart *part, const GameToolCfg *args, GamePose *pose_out)
{
    return game_tool_group_pose(part, &(GameToolGroupCfg){.tool = args, .pose_out = pose_out}) ||
           game_pose_read(part, &(GamePoseCfg){.runner = args->runner,
                                               .index = args->index,
                                               .center = part->state->tool->center,
                                               .pose_out = pose_out});
}

static int game_tool_placed(const GamePart *part, const GameToolCfg *args)
{
    GamePose own;
    GamePose pose;
    if (!tool_pose(part, args, &pose) ||
        !game_pose_read(part, &(GamePoseCfg){.runner = args->runner, .index = args->index, .pose_out = &own}))
    {
        return 0;
    }
    *args->place_out = (GameToolPlace){
        .place = {own.place[0], own.place[1]}, .middle = {pose.middle[0], pose.middle[1]}, .angle = own.angle};
    return 1;
}

int game_tool_box(const GamePart *part, const GameToolCfg *args)
{
    *args->gizmo_out = (R2dSceneGizmo){.tool = part->state->tool->tool};
    GamePose pose;
    if (!game_pose_read(part, &(GamePoseCfg){.runner = args->runner, .index = args->index, .pose_out = &pose}))
    {
        return 0;
    }
    args->gizmo_out->boxed = pose.boxed;
    game_tool_cornered(args, &pose, args->gizmo_out);
    return 1;
}

int game_tool_gizmo(const GamePart *part, const GameToolCfg *args)
{
    R2dSceneGizmo *const gizmo = args->gizmo_out;
    *gizmo = (R2dSceneGizmo){.tool = part->state->tool->tool, .grip = part->state->tool->grip};
    GamePose pose;
    if (!tool_pose(part, args, &pose))
    {
        return 0;
    }
    int middle[2];
    game_tool_framed(args, pose.middle[0], pose.middle[1], middle);
    gizmo->x = middle[0];
    gizmo->y = middle[1];
    const int whole = part->state->tool->tool == R2D_SCENE_TOOL_TRANSFORM;
    const int moves = whole || (part->state->tool->tool == R2D_SCENE_TOOL_MOVE);
    const int turns = whole || (part->state->tool->tool == R2D_SCENE_TOOL_ROTATE);
    const int scales = (whole && !part->state->tool->global) || (part->state->tool->tool == R2D_SCENE_TOOL_SCALE);
    // the parts of Transform stand past each other: its ring, then its axes, then the squares of its scale
    const int scaled = whole ? (args->size + (args->size / 4)) : args->size;
    game_tool_axis(gizmo, &pose, moves ? args->size : 0, 0, part->state->tool->global, gizmo->across);
    game_tool_axis(gizmo, &pose, moves ? args->size : 0, 1, part->state->tool->global, gizmo->up);
    game_tool_axis(gizmo, &pose, scales ? scaled : 0, 0, 0, gizmo->wider);
    game_tool_axis(gizmo, &pose, scales ? scaled : 0, 1, 0, gizmo->taller);
    gizmo->ring = turns ? (whole ? (args->size / 2) : args->size) : 0;
    gizmo->boxed = pose.boxed && (part->state->tool->tool == R2D_SCENE_TOOL_RECT);
    game_tool_cornered(args, &pose, gizmo);
    return 1;
}

unsigned int game_tool_grip(const GamePart *part, const GameToolCfg *args)
{
    R2dSceneGizmo gizmo;
    GameToolCfg read = *args;
    read.gizmo_out = &gizmo;
    if ((part->state->tool->tool == R2D_SCENE_TOOL_VIEW) || !game_tool_gizmo(part, &read))
    {
        return R2D_SCENE_GRIP_NONE;
    }
    return game_tool_gizmo_grip(&gizmo, part->state->tool->tool, args->x, args->y);
}

void game_tool_taken(const GamePart *part, const GameToolCfg *args)
{
    R2dSceneGizmo gizmo;
    GameToolCfg read = *args;
    read.gizmo_out = &gizmo;
    GamePose start;
    if ((args->grip == R2D_SCENE_GRIP_NONE) || !game_tool_gizmo(part, &read) || !tool_pose(part, args, &start))
    {
        return;
    }
    part->owns->tool->grip = args->grip;
    part->owns->tool->written = 0u;
    part->owns->tool->pressed[0] = args->x;
    part->owns->tool->pressed[1] = args->y;
    part->owns->tool->start = start;
    part->owns->tool->group = game_tool_group_taken(part, &(GameToolGroupCfg){.tool = args});
    part->owns->tool->at[0] = gizmo.x;
    part->owns->tool->at[1] = gizmo.y;
    part->owns->tool->size = (args->size > 0) ? args->size : 1;
    part->owns->tool->pointer = game_tool_pointer(part, args->x, args->y);
    part->owns->tool->turned = 0.0;
}

int game_tool_moved(const GamePart *part, const GameToolCfg *args)
{
    if ((part->owns->tool->grip == R2D_SCENE_GRIP_NONE) || !game_pose_lives(part, &(GamePoseCfg){.index = args->index}))
    {
        return 0;
    }
    const GamePose *const start = &part->owns->tool->start;
    double value[GAME_TOOL_VALUES] = {start->place[0], start->place[1], start->scale[0], start->scale[1], start->angle};
    unsigned int written = 0u;
    switch (part->owns->tool->grip)
    {
    case R2D_SCENE_GRIP_TURN:
        written = game_tool_spun(part, args, value);
        break;
    case R2D_SCENE_GRIP_WIDER:
    case R2D_SCENE_GRIP_TALLER:
    case R2D_SCENE_GRIP_SCALE:
        written = game_tool_drag_stretched(args, part->owns->tool, &part->owns->snap->snap, value);
        break;
    case R2D_SCENE_GRIP_ACROSS:
    case R2D_SCENE_GRIP_UP:
    case R2D_SCENE_GRIP_PLANE:
    case R2D_SCENE_GRIP_MIDDLE:
        written = game_tool_drag_moved(args, part->owns->tool, &part->owns->snap->snap, value);
        break;
    default:
        written = game_tool_drag_boxed(args, part->owns->tool, &part->owns->snap->snap, value);
        break;
    }
    if (!game_tool_fits(value))
    {
        return 0;
    }
    GameToolCfg line = *args;
    line.value = value;
    line.written = written;
    line.drag = (part->owns->tool->written != 0u) ? R2D_TEXT_JOINED : R2D_TEXT_BEGUN;
    // the box of Rect scales a group round its own edges with Pivot too
    const int round = part->owns->tool->center || (part->owns->tool->grip >= R2D_SCENE_GRIP_BOX);
    const int taken =
        part->owns->tool->group
            ? game_tool_group_moved(part,
                                    &(GameToolGroupCfg){.tool = &line, .start = start, .value = value, .round = round})
            : game_tool_written(part, &line);
    part->owns->tool->written = (taken || (part->owns->tool->written != 0u)) ? 1u : 0u;
    return taken;
}

static int game_tool_group_pose(const GamePart *part, const GameToolGroupCfg *args)
{
    const GameToolCfg *const tool = args->tool;
    GamePose *const pose = args->pose_out;
    if (!game_pose_read(part, &(GamePoseCfg){.runner = tool->runner, .index = tool->index, .pose_out = pose}) ||
        (game_group_marked(part, tool, part->owns->tool_group->marks) == 0u))
    {
        return 0;
    }
    const int along = game_part_scene_tool_global(part, &(R2dSceneToolCfg){.tool = 0u}) &&
                      (game_part_scene_tool_picked(part, &(R2dSceneToolCfg){.tool = 0u}) == R2D_SCENE_TOOL_RECT);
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
        const int goes = (part->state->tool_group->marks[at] != 0u) &&
                         game_pose_read(part, &(GamePoseCfg){.runner = tool->runner, .index = at, .pose_out = &top});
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
    if (game_part_scene_tool_centered(part, &(R2dSceneToolCfg){.tool = 0u}))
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

static int game_tool_group_taken(const GamePart *part, const GameToolGroupCfg *args)
{
    if (game_group_marked(part, args->tool, part->owns->tool_group->takes) == 0u)
    {
        return 0;
    }
    for (unsigned int at = 0u; at < args->tool->runner->play.game.count.placements; at += 1u)
    {
        part->owns->tool_group->wrote[at] = 0u;
        if (part->owns->tool_group->takes[at] != 0u)
        {
            (void)game_part_nested_frame(
                part, &(GameNestedCfg){.index = at, .frame_out = &part->owns->tool_group->frame[at]});
        }
    }
    return 1;
}

static int game_tool_group_moved(const GamePart *part, const GameToolGroupCfg *args)
{
    part->owns->tool_group->kind = GROUP_DRAG;
    part->owns->tool_group->from = *args->start;
    part->owns->tool_group->to = *args->start;
    part->owns->tool_group->to.place[0] = args->value[GAME_TOOL_X];
    part->owns->tool_group->to.place[1] = args->value[GAME_TOOL_Y];
    part->owns->tool_group->to.angle = args->value[GAME_TOOL_ANGLE];
    game_pose_turning(&part->owns->tool_group->to);
    part->owns->tool_group->turn = part->owns->tool_group->to.angle - part->owns->tool_group->from.angle;
    part->owns->tool_group->times[0] = args->value[GAME_TOOL_XSCALE];
    part->owns->tool_group->times[1] = args->value[GAME_TOOL_YSCALE];
    part->owns->tool_group->round = args->round;
    return game_group_put(part, args->tool);
}

static int game_tool_group_sent(const GamePart *part, const GameToolGroupCfg *args)
{
    GamePose pose;
    GameToolGroupCfg read = *args;
    read.pose_out = &pose;
    if (!game_tool_group_pose(part, &read) || !game_tool_group_taken(part, args))
    {
        return 0;
    }
    part->owns->tool_group->kind = args->turned ? GROUP_LEVEL : GROUP_DRAG;
    part->owns->tool_group->from = pose;
    part->owns->tool_group->to = pose;
    part->owns->tool_group->to.place[0] = args->value[GAME_TOOL_X];
    part->owns->tool_group->to.place[1] = args->value[GAME_TOOL_Y];
    part->owns->tool_group->turn = 0.0;
    part->owns->tool_group->times[0] = 1.0;
    part->owns->tool_group->times[1] = 1.0;
    part->owns->tool_group->round = 0;
    return game_group_put(part, args->tool);
}

static int game_tool_group_gridded(const GamePart *part, const GameToolGroupCfg *args)
{
    if (!game_tool_group_taken(part, args))
    {
        return 0;
    }
    R2dSceneSnap snap;
    game_part_scene_snap_read(part, &(R2dSceneSnapCfg){.snap_out = &snap});
    part->owns->tool_group->kind = args->push ? GROUP_PUSH : GROUP_ALIGN;
    part->owns->tool_group->parts = args->tool->parts;
    part->owns->tool_group->grid = snap.value[R2D_SNAP_TURN];
    GameToolCfg tool = *args->tool;
    tool.drag = R2D_TEXT_ALONE;
    return game_group_put(part, &tool);
}

static int tool_gridded(const GamePart *part, const GameToolCfg *args, const GameToolPlace *place, int push)
{
    GamePose pose;
    if (game_tool_group_pose(part, &(GameToolGroupCfg){.tool = args, .pose_out = &pose}))
    {
        return game_tool_group_gridded(part, &(GameToolGroupCfg){.tool = args, .push = push});
    }
    double way[2] = {0.0, 0.0};
    if (push)
    {
        game_snap_pushed(
            &(GameSnapCfg){.snap = &part->owns->snap->snap, .from = place->place, .way = way, .parts = args->parts});
    }
    R2dSceneSnap snap;
    game_part_scene_snap_read(part, &(R2dSceneSnapCfg){.snap_out = &snap});
    const double value[GAME_TOOL_VALUES] = {
        [GAME_TOOL_X] = place->place[0] + way[0],
        [GAME_TOOL_Y] = place->place[1] + way[1],
        [GAME_TOOL_ANGLE] = snap.value[R2D_SNAP_TURN],
    };
    GameToolCfg line = *args;
    line.value = value;
    line.written = push ? ((1u << GAME_TOOL_X) | (1u << GAME_TOOL_Y)) : (1u << GAME_TOOL_ANGLE);
    line.drag = R2D_TEXT_ALONE;
    return game_tool_written(part, &line);
}

static int game_tool_snapped(const GamePart *part, const GameToolCfg *args)
{
    GameToolPlace place;
    GameToolCfg read = *args;
    read.place_out = &place;
    if (!game_tool_placed(part, &read))
    {
        return 0;
    }
    const int global = game_part_scene_tool_global(part, &(R2dSceneToolCfg){.tool = 0u});
    switch (args->command)
    {
    case R2D_SNAP_PUSH:
        return tool_gridded(part, args, &place, 1);
    case R2D_SNAP_ALIGN:
        return tool_gridded(part, args, &place, 0);
    case R2D_SNAP_TO_HANDLE:
        game_snap_carried(part, &(GameSnapCfg){.from = place.middle, .parts = 3u});
        return 1;
    case R2D_SNAP_TO_OBJECT:
        game_snap_carried(part, &(GameSnapCfg){.from = place.place, .parts = 3u});
        return 1;
    case R2D_SNAP_TURN_TO_HANDLE:
        game_snap_carried(part, &(GameSnapCfg){.amount = global ? 0.0 : place.angle});
        return 1;
    case R2D_SNAP_TURN_TO_OBJECT:
        game_snap_carried(part, &(GameSnapCfg){.amount = place.angle});
        return 1;
    default:
        return 0;
    }
}

static int tool_live_written(const GamePart *part, const GameToolCfg *args)
{
    int taken = 0;
    for (unsigned int value = 0u; value < GAME_TOOL_VALUES; value += 1u)
    {
        const GameLiveCfg live = {.index = args->index, .variable = s_variables[value], .value = args->value[value]};
        const int put = (((args->written >> value) & 1u) != 0u) && game_part_live_written(part, &live);
        taken = taken || put;
    }
    return taken;
}

static int tool_local(const GamePart *part, const GameToolCfg *args, double local[GAME_TOOL_VALUES])
{
    Reddo2dTransform frame = {0};
    int taken = game_part_nested_frame(part, &(GameNestedCfg){.index = args->index, .frame_out = &frame});
    embed_i32 *const rooms[GAME_TOOL_VALUES] = {&frame.x, &frame.y, &frame.xscale, &frame.yscale, &frame.angle};
    for (unsigned int value = 0u; value < GAME_TOOL_VALUES; value += 1u)
    {
        taken = taken && ((((args->written >> value) & 1u) == 0u) ||
                          (statement_fixed(args->value[value], rooms[value]) == REDDO2D_READ));
    }
    EMBED_CALL(reddo2d_transform.turned, Reddo2dTransformCfg, .transform = &frame);
    Reddo2dTransform inside = {0};
    taken =
        taken && game_nested_local(part, &(GameNestedCfg){.index = args->index, .frame = &frame, .local_out = &inside});
    const embed_i32 lines[GAME_TOOL_VALUES] = {inside.x, inside.y, inside.xscale, inside.yscale, inside.angle};
    for (unsigned int value = 0u; value < GAME_TOOL_VALUES; value += 1u)
    {
        local[value] = (double)lines[value] / 65536.0;
    }
    return taken;
}

int game_tool_written(const GamePart *part, const GameToolCfg *args)
{
    if (game_live_plays(part, &(GameLiveCfg){.index = args->index}))
    {
        return tool_live_written(part, args);
    }
    const Reddo2dGame *const game = &args->runner->play.game;
    const Reddo2dPlacement *const placement = &game->placements[args->index];
    // an instance with no parent keeps each value as the drag gives it
    double local[GAME_TOOL_VALUES];
    const int nested = placement->parent != REDDO2D_NONE;
    if (nested && !tool_local(part, args, local))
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
