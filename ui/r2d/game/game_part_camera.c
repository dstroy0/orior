// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_part_camera.c: the camera of the Scene, its region and its frames
#include "game_part.h"

// The camera begun on the view of the game: its middle, at the largest whole scale that fits the Scene inside the
// margin
static void camera_begun(const GamePart *part, const GameCameraCfg *args);
// The box of the instance `index` in 16.16 of the room, as left, top, right and bottom. It is the mask of the instance,
// or a square about its place where it has none. 1, or 0 where the instance does not live
static int camera_box(const GamePart *part, const Reddo2dWorld *world, unsigned int index, long long box[4]);
// The box round each instance that the camera follows, as camera_box gives one. 1, or 0 with none that lives
static int camera_followed(const GamePart *part, const Reddo2dRunner *runner, long long box[4]);
// The instances of the active row with the instance `index` marked as those that the camera follows. They are the
// selected ones, or the one instance that carries the light of the row
static void camera_marked(const GamePart *part, const GameCameraCfg *args);
// the camera put with its middle at the middle of `box`
static void camera_centered(const GamePart *part, const long long box[4]);
// the camera put on `box`, at the largest zoom that shows it in half of the Scene
static void camera_framed(const GamePart *part, const long long box[4]);

static void camera_begun(const GamePart *part, const GameCameraCfg *args)
{
    const Reddo2dWorld *const world = &args->runner->world;
    const unsigned int margins = 2u * args->margin;
    const unsigned int fit = EMBED_CALL(reddo2d_runner.scale, Reddo2dRunnerCfg, .runner_read = args->runner,
                                        .width = (args->width > margins) ? (args->width - margins) : 1u,
                                        .height = (args->height > margins) ? (args->height - margins) : 1u);
    part->owns->camera->zoom =
        (fit > (unsigned int)part->owns->camera->nearest) ? part->owns->camera->nearest : (int)fit;
    part->owns->camera->x = (long long)world->view_x + (world->view_width / 2);
    part->owns->camera->y = (long long)world->view_y + (world->view_height / 2);
}

static int camera_box(const GamePart *part, const Reddo2dWorld *world, unsigned int index, long long box[4])
{
    const unsigned int row = game_live_row(part, &(GameLiveCfg){.index = index});
    if (row == REDDO2D_NONE)
    {
        return 0;
    }
    game_zoom_box(&(GameZoomCfg){.world = world, .row = row, .box_out = box});
    return 1;
}

static int camera_followed(const GamePart *part, const Reddo2dRunner *runner, long long box[4])
{
    int lives = 0;
    for (unsigned int at = 0u; at < runner->play.game.count.placements; at += 1u)
    {
        long long own[4];
        if (game_tree_follows(part, at) && camera_box(part, &runner->world, at, own))
        {
            box[0] = (lives && (box[0] < own[0])) ? box[0] : own[0];
            box[1] = (lives && (box[1] < own[1])) ? box[1] : own[1];
            box[2] = (lives && (box[2] > own[2])) ? box[2] : own[2];
            box[3] = (lives && (box[3] > own[3])) ? box[3] : own[3];
            lives = 1;
        }
    }
    return lives;
}

static void camera_marked(const GamePart *part, const GameCameraCfg *args)
{
    const unsigned int count = args->runner->play.game.count.placements;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        // while the row of a light is the active one, no instance is in the selection
        const int takes = (at == args->index) || game_part_picks_has(part, &(R2dGamePicksCfg){.index = at});
        part->owns->camera_marks[at] = takes ? 1u : 0u;
    }
    game_tree_followed(part, part->owns->camera_marks);
}

static void camera_centered(const GamePart *part, const long long box[4])
{
    part->owns->camera->x = (box[0] + box[2]) / 2LL;
    part->owns->camera->y = (box[1] + box[3]) / 2LL;
}

static void camera_framed(const GamePart *part, const long long box[4])
{
    camera_centered(part, box);
    part->owns->camera->zoom = game_zoom_framed(&(GameZoomCfg){.box = box,
                                                               .nearest = part->owns->camera->nearest,
                                                               .farthest = part->owns->camera->farthest,
                                                               .width = part->owns->camera->width,
                                                               .height = part->owns->camera->height});
}

void game_camera_cleared(const GamePart *part, const GameCameraCfg *args)
{
    (void)args;
    (*part->owns->camera) = (GameCamera){.nearest = GAME_ZOOM_NEAREST, .farthest = GAME_ZOOM_FARTHEST};
}

void game_camera_looked(const GamePart *part, const GameCameraCfg *args)
{
    if (part->owns->camera->zoom == 0)
    {
        camera_begun(part, args);
    }
    long long box[4];
    if ((part->owns->camera->locked != 0u) && camera_followed(part, args->runner, box))
    {
        camera_centered(part, box);
    }
    GameLens lens = game_zoom_fitted(
        &(GameZoomCfg){.zoom = part->owns->camera->zoom, .width = args->width, .height = args->height});
    if (part->owns->camera->zoom < 0)
    {
        // a share is a small number, and thus it fits an int
        part->owns->camera->zoom = (lens.shrink > 1u) ? -(int)lens.shrink : 1;
    }
    const unsigned int across = args->width * lens.shrink;
    const unsigned int down = args->height * lens.shrink;
    long long middle_x = part->owns->camera->x;
    long long middle_y = part->owns->camera->y;
    lens.x = game_zoom_start(&(GameZoomCfg){
        .middle = part->owns->camera->x, .pixels = across, .scale = lens.scale, .middle_out = &middle_x});
    lens.y = game_zoom_start(
        &(GameZoomCfg){.middle = part->owns->camera->y, .pixels = down, .scale = lens.scale, .middle_out = &middle_y});
    part->owns->camera->x = middle_x;
    part->owns->camera->y = middle_y;
    part->owns->camera->lens = lens;
    part->owns->camera->width = args->width;
    part->owns->camera->height = args->height;
    *args->lens_out = lens;
    // the start of a frame lies inside the places of a room, which 16.16 holds
    *args->seen_out =
        (Reddo2dRunnerSeen){.x = (embed_i32)lens.x, .y = (embed_i32)lens.y, .width = across, .height = down};
}

int game_camera_refused(const GamePart *part, const GameCameraCfg *args)
{
    (void)args;
    const int zoom = part->owns->camera->zoom;
    if (zoom > 1)
    {
        part->owns->camera->zoom =
            game_zoom_farther(&(GameZoomCfg){.zoom = zoom, .farthest = part->owns->camera->farthest});
        part->owns->camera->nearest = part->owns->camera->zoom;
        return 1;
    }
    if (zoom < 0)
    {
        part->owns->camera->zoom =
            game_zoom_nearer(&(GameZoomCfg){.zoom = zoom, .nearest = part->owns->camera->nearest});
        part->owns->camera->farthest = (part->owns->camera->zoom < 0) ? -part->owns->camera->zoom : 1;
        return 1;
    }
    return 0;
}

void game_camera_placed(const GamePart *part, const GameCameraCfg *args)
{
    // the clamps keep each number inside its type
    const int zoom = (int)arith_clamp(args->place[2], -(double)GAME_ZOOM_FARTHEST, (double)GAME_ZOOM_NEAREST);
    if ((zoom == 0) || (zoom == -1))
    {
        return;
    }
    part->owns->camera->x = (long long)arith_clamp(args->place[0], (double)GAME_ZOOM_LEAST, (double)GAME_ZOOM_MOST);
    part->owns->camera->y = (long long)arith_clamp(args->place[1], (double)GAME_ZOOM_LEAST, (double)GAME_ZOOM_MOST);
    part->owns->camera->zoom = zoom;
    part->owns->camera->locked = 0u;
}

int game_camera_named(const GameCameraCfg *args)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->name, .other = GAME_CAMERA_LOCK, .cap = LABEL_MAX_LEN) ||
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->name, .other = GAME_CAMERA_FRAME, .cap = LABEL_MAX_LEN);
}

int game_camera_commanded(const GamePart *part, const GameCameraCfg *args)
{
    if (!game_camera_named(args))
    {
        return 0;
    }
    const int locks =
        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->name, .other = GAME_CAMERA_LOCK, .cap = LABEL_MAX_LEN);
    const int unlocks = locks && (part->owns->camera->locked != 0u);
    part->owns->camera->locked = 0u;
    if (unlocks || (args->runner == EMBED_NULL) || (part->owns->camera->zoom == 0))
    {
        return 1;
    }
    const Reddo2dWorld *const world = &args->runner->world;
    if ((args->kind != R2D_GAME_TREE_INSTANCE) && (args->kind != R2D_GAME_TREE_CARRIED))
    {
        camera_framed(part, (const long long[4]){0LL, 0LL, world->room_width, world->room_height});
        return 1;
    }
    long long box[4];
    camera_marked(part, args);
    if (camera_followed(part, args->runner, box))
    {
        camera_framed(part, box);
        part->owns->camera->locked = locks ? 1u : 0u;
    }
    return 1;
}

void game_frame_cleared(const GamePart *part, const GameFrameCfg *args)
{
    (void)args;
    // the last cell taken goes first
    game_frame_released(part->owns->mean);
    game_frame_released(part->owns->frame);
}

int game_frame_drawn(const GamePart *part, const GameFrameCfg *args)
{
    Reddo2dRunner *const runner = args->runner;
    const Raster *const view = runner->shown;
    const unsigned int shrink = args->shrink;
    const CompositorLimitsCfg *const limits = &runner->compositor.limits;
    const unsigned long long cells = (unsigned long long)limits->width_max * limits->height_max;
    const unsigned long long pixels = (unsigned long long)view->width * view->height;
    const unsigned long long room = (cells > pixels) ? cells : pixels;
    const int resized = (part->owns->frame->raster.pixels == EMBED_NULL) ||
                        (part->owns->frame->raster.width != view->width) ||
                        (part->owns->frame->raster.height != view->height) ||
                        ((shrink > 1u) && (part->owns->mean->raster.width != view->width / shrink));
    if (shrink == 1u)
    {
        game_frame_released(part->owns->mean);
    }
    if (!game_frame_sized(part->owns->frame, view->width, view->height, room) ||
        ((shrink > 1u) && !game_frame_sized(part->owns->mean, view->width / shrink, view->height / shrink,
                                            room / ((unsigned long long)shrink * shrink) + 1ULL)))
    {
        return 0;
    }
    // the sides of a view are far inside an int
    const CompositorRect clip = {0, 0, (embed_i32)view->width, (embed_i32)view->height};
    CompositorRect texts = {0, 0, 0, 0};
    CompositorRect made = {0, 0, 0, 0};
    EMBED_CALL(reddo2d_runner.drawn, Reddo2dRunnerCfg, .runner = runner, .left = 0, .top = 0, .clip = clip, .whole = 0u,
               .box_out = &texts, .made_out = &made, .hidden = args->hidden);
    made = resized ? clip : made;
    if ((made.width <= 0) || (made.height <= 0))
    {
        return 1;
    }
    // the box of the tiles lies inside the view, and its sides are above 0, as tested
    const unsigned int left = (unsigned int)made.x;
    const unsigned int top = (unsigned int)made.y;
    for (unsigned int row = 0u; row < (unsigned int)made.height; row += 1u)
    {
        const unsigned long long at = ((unsigned long long)(top + row) * view->width) + left;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = part->owns->frame->raster.pixels + at, .src = view->pixels + at,
                   .bytes = (unsigned long long)(unsigned int)made.width * EMBED_SIZEOF(Color));
    }
    (void)EMBED_CALL(reddo2d_scene.shown, Reddo2dSceneCfg, .scene = &runner->play.scene,
                     .compositor = &runner->compositor, .raster = &part->owns->frame->raster, .clip = made);
    if (shrink > 1u)
    {
        game_frame_averaged(&part->owns->frame->raster, part->owns->mean->raster.pixels, part->owns->mean->raster.width,
                            made, shrink);
    }
    return 1;
}

GameFrames game_frames_view(const GamePart *part)
{
    GameFrames frames = {
        .game = part->state->nested->game, .frame = part->state->nested->frame, .active = part->state->nested->active};
    if (game_live_plays(part, &(GameLiveCfg){.index = 0u}))
    {
        frames.world = &part->owns->live->runner->world;
        frames.row = part->owns->live->row;
        frames.rows = part->owns->live->runner->play.game.count.placements;
        frames.share = part->owns->live->share;
    }
    return frames;
}

void game_play_turned(const GamePart *part, unsigned int playing)
{
    part->owns->play->playing = playing;
    part->owns->play->owed = 0u;
    part->owns->play->dropped = 1u;
    part->owns->play->again = 1u;
}

void game_play_profiled(const GamePart *part, const GamePlayCfg *args)
{
    if (args->on && (part->owns->play->playing == 0u))
    {
        part->owns->play->profiled = 1u;
        game_play_turned(part, 1u);
    }
    else if (!args->on && (part->owns->play->profiled != 0u))
    {
        part->owns->play->profiled = 0u;
        game_play_turned(part, 0u);
    }
}

int game_play_moving(const GamePart *part, const GamePlayCfg *args)
{
    (void)args;
    return (part->state->play->playing != 0u) && ((part->state->play->paused == 0u) || (part->state->play->owed != 0u));
}

unsigned int game_play_due(const GamePart *part, const GamePlayCfg *args)
{
    if (!game_play_moving(part, args))
    {
        return 0u;
    }
    if (part->owns->play->paused != 0u)
    {
        part->owns->play->owed = 0u;
        return 1u;
    }
    const unsigned int due = EMBED_CALL(reddo2d_runner.due, Reddo2dRunnerCfg, .runner = args->runner);
    const unsigned int steps = (part->owns->play->dropped != 0u) ? 0u : due;
    part->owns->play->dropped = 0u;
    return steps;
}

unsigned int game_play_sound(const GamePart *part, const GamePlayCfg *args)
{
    (void)args;
    return (part->state->play->paused != 0u) ? AUDIO_PAUSED
                                             : ((part->state->play->muted != 0u) ? AUDIO_MUTED : AUDIO_SOUNDING);
}

int game_play_again(const GamePart *part, const GamePlayCfg *args)
{
    (void)args;
    const int again = part->owns->play->again != 0u;
    part->owns->play->again = 0u;
    return again;
}

void game_region_cleared(const GamePart *part, const R2dGameRegionCfg *args)
{
    (void)args;
    part->owns->region->on = 0;
    part->owns->region->waits = 0;
}

void game_region_begun(const GamePart *part, const R2dGameRegionCfg *args)
{
    part->owns->region->on = 1;
    part->owns->region->waits = 0;
    part->owns->region->how = args->how;
    part->owns->region->from[0] = args->x;
    part->owns->region->from[1] = args->y;
    part->owns->region->to[0] = args->x;
    part->owns->region->to[1] = args->y;
    game_part_picks_marked(part,
                           &(R2dGamePicksCfg){.count = REDDO2D_INSTANCES, .tops_out = part->owns->region->before});
}

void game_region_waits(const GamePart *part, const R2dGameRegionCfg *args)
{
    part->owns->region->on = 0;
    part->owns->region->waits = 1;
    part->owns->region->index = args->index;
    part->owns->region->how = args->how;
    part->owns->region->from[0] = args->x;
    part->owns->region->from[1] = args->y;
}

int game_region_released(const GamePart *part, const R2dGameRegionCfg *args)
{
    const int waits = part->state->region->waits;
    game_region_cleared(part, args);
    return waits && game_part_picks_pressed(
                        part, &(R2dGamePicksCfg){.index = part->state->region->index, .how = part->state->region->how});
}

unsigned int game_region_marks(const GamePart *part, const R2dGameRegionCfg *args)
{
    const unsigned int count = args->runner->play.game.count.placements;
    game_part_picks_marked(part, &(R2dGamePicksCfg){.count = count, .tops_out = part->owns->region->marks});
    return count;
}

// 1 where the instance `index` shows in the Scene. The place of its handle goes into `handle`, and its box into `gizmo`
static int region_shows(const GamePart *part, const R2dGameRegionCfg *args, unsigned int index,
                        R2dGameEditorHandle *handle, R2dSceneGizmo *gizmo);
// 1 where the instance `index` touches the rectangle `box`
static int region_has(const GamePart *part, const R2dGameRegionCfg *args, unsigned int index, const int box[4]);

int game_part_camera_place(const GamePart *part, const GameCameraCfg *args)
{
    *args->x_out = part->state->camera->x;
    *args->y_out = part->state->camera->y;
    *args->zoom_out = part->state->camera->zoom;
    return part->state->camera->zoom != 0;
}

int game_part_camera_middle(const GamePart *part, const GameCameraCfg *args)
{
    if (part->state->camera->zoom == 0)
    {
        return 0;
    }
    *args->x_out = part->state->camera->x >> REDDO2D_FIXED_SHIFT;
    *args->y_out = part->state->camera->y >> REDDO2D_FIXED_SHIFT;
    return 1;
}

int game_part_region_boxed(const GamePart *part, const R2dGameRegionCfg *args)
{
    if (!part->state->region->on || ((part->state->region->from[0] == part->state->region->to[0]) &&
                                     (part->state->region->from[1] == part->state->region->to[1])))
    {
        return 0;
    }
    for (unsigned int axis = 0u; axis < 2u; axis += 1u)
    {
        const int back = part->state->region->to[axis] < part->state->region->from[axis];
        args->box_out[axis] = back ? part->state->region->to[axis] : part->state->region->from[axis];
        args->box_out[axis + 2u] = back ? part->state->region->from[axis] : part->state->region->to[axis];
    }
    return 1;
}

static int region_shows(const GamePart *part, const R2dGameRegionCfg *args, unsigned int index,
                        R2dGameEditorHandle *handle, R2dSceneGizmo *gizmo)
{
    const GameToolCfg tool = {.runner = args->runner, .lens = args->lens, .index = index, .gizmo_out = gizmo};
    return game_handle_of(
               part,
               &(GameHandleCfg){.runner = args->runner, .lens = args->lens, .index = index, .handle_out = handle}) &&
           (handle->hidden == 0u) && game_tool_box(part, &tool);
}

static int region_has(const GamePart *part, const R2dGameRegionCfg *args, unsigned int index, const int box[4])
{
    R2dGameEditorHandle handle;
    R2dSceneGizmo gizmo;
    if (!region_shows(part, args, index, &handle, &gizmo) ||
        game_part_tree_barred(part, &(R2dGameTreeCfg){.index = index}))
    {
        return 0;
    }
    return gizmo.boxed ? game_region_touches(gizmo.corner, box)
                       : ((handle.x >= box[0]) && (handle.x <= box[2]) && (handle.y >= box[1]) && (handle.y <= box[3]));
}

int game_region_moved(const GamePart *part, const R2dGameRegionCfg *args)
{
    const int across = args->x - part->owns->region->from[0];
    const int down = args->y - part->owns->region->from[1];
    part->owns->region->waits = part->owns->region->waits && (across <= REGION_STILL) && (across >= -REGION_STILL) &&
                                (down <= REGION_STILL) && (down >= -REGION_STILL);
    if (!part->owns->region->on)
    {
        return 0;
    }
    part->owns->region->to[0] = args->x;
    part->owns->region->to[1] = args->y;
    int box[4];
    const int boxed = game_part_region_boxed(part, &(R2dGameRegionCfg){.box_out = box});
    const unsigned int count = args->runner->play.game.count.placements;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const int before = part->owns->region->before[at] == R2D_GAME_REGION_CHOSEN;
        const int has = boxed && region_has(part, args, at, box);
        const int is = ((part->owns->region->how == R2D_GAME_PICK_TURNED) && has) ? !before : (before || has);
        part->owns->region->marks[at] = is ? R2D_GAME_REGION_CHOSEN : R2D_GAME_REGION_NONE;
    }
    return game_part_picks_given(part, &(R2dGamePicksCfg){.count = count, .marks = part->owns->region->marks});
}

int game_region_outline(const GamePart *part, const R2dGameRegionCfg *args)
{
    R2dGameEditorHandle handle;
    R2dSceneGizmo gizmo;
    if ((part->state->region->marks[args->index] == R2D_GAME_REGION_NONE) ||
        !region_shows(part, args, args->index, &handle, &gizmo) || !gizmo.boxed)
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
