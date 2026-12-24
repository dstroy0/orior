// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gameview.c: the game view over the model of the game editor of r2d (gameview.h). The draw gives the model the room of
// the middle, and the model lays its frame there. The frame then goes over the well one pixel of the frame to one pixel
// of the window. The shape of the draw copies the viewport of the skeleton view
// (skeletonview_draw.c)
#include "gameview.h"
#include "consoleview.h"
#include "gameview_bar.h"
#include "gameview_batch.h"
#include "gameview_camera.h"
#include "gameview_inspector.h"
#include "gameview_menu.h"
#include "gameview_options.h"
#include "gameview_play.h"
#include "gameview_profile.h"
#include "gameview_region.h"
#include "gameview_snap.h"
#include "gameview_tool.h"
#include "gameview_tree.h"
#include "viewpanels.h"

#include "../../../includes/window/image.h"
#include "../../../includes/window/input_event.h"
#include "../game/game_editor.h"
#include "../game/game_picks.h"
#include "../game/game_region.h"
#include "cellularum_laboro/cellularum_laboro.h"

// The color of the Scene where the game draws nothing. The draw takes it from the palette, and each other call lays the
// frame with the color of the last draw
static Color s_ground;

// the refusal `text` of `length` bytes drawn at the top left of the view, inside the pad, in the signal color
static void gameview_refusal_draw(const WorkCfg *args, const char *text, unsigned int length)
{
    const Rect rect = args->rect;
    const int pad = gameview_scaled(args, R2D_GAMEVIEW_PAD);
    const Rect line = {rect.x + pad, rect.y + pad, rect.width - (2 * pad), gameview_row_height(args)};
    gameview_text_draw(args, line, text, length, args->palette->signal, rect);
}

R2dViewPanels gameview_panels(const WorkCfg *args)
{
    const int whole = EMBED_CALL(gameview_play.maximized, GameviewPlayCfg, .name = NULL);
    R2dViewPanels panels;
    EMBED_CALL(r2d_view_panels.laid, R2dViewPanelsCfg, .work = args, .laid_out = &panels,
               .shows = whole ? R2D_MIDDLE_BIT(R2D_MIDDLE_GAME) : R2D_GAMEVIEW_PANELS);
    return panels;
}

// the room of the frame in `panels`: the body of the middle, and under the bar while the Game is on show
static Rect gameview_room(const WorkCfg *args, const R2dViewPanels *panels)
{
    const Rect body = panels->body[R2D_PANEL_SCENE];
    return (panels->middle_on == R2D_MIDDLE_GAME)
               ? EMBED_CALL(gameview_bar.room, GameviewBarCfg, .work = args, .panel = body)
               : body;
}

// the Scene laid over the room `rect` of the middle, with the editor into `shown`
static Rect gameview_scene_laid(const WorkCfg *args, Rect rect, R2dGameEditorShown *shown)
{
    // a room of none or less asks the model for the least view, and the pad is a few dozen pixels
    EMBED_CALL(r2d_game_editor.view, R2dGameEditorCfg, .width = (rect.width > 0) ? (unsigned int)rect.width : 0u,
               .height = (rect.height > 0) ? (unsigned int)rect.height : 0u, .camera = 1,
               .margin = (unsigned int)gameview_scaled(args, R2D_GAMEVIEW_PAD), .ground = s_ground, .shown_out = shown);
    const int framed = (shown->framed != 0u) && (shown->refusal_length == 0u);
    // the sides of a frame are a few thousand pixels, far inside an int
    return framed ? (Rect){rect.x, rect.y, (int)shown->width, (int)shown->height} : (Rect){rect.x, rect.y, 0, 0};
}

Rect gameview_laid(const WorkCfg *args, R2dGameEditorShown *shown)
{
    const R2dViewPanels panels = gameview_panels(args);
    const Rect rect = gameview_room(args, &panels);
    if (panels.middle_on != R2D_MIDDLE_GAME)
    {
        return gameview_scene_laid(args, rect, shown);
    }
    const int pad = gameview_scaled(args, R2D_GAMEVIEW_PAD);
    const int across = rect.width - (2 * pad);
    const int down = rect.height - (2 * pad);
    // a room of none or less asks the model for the least view
    EMBED_CALL(r2d_game_editor.view, R2dGameEditorCfg, .width = (across > 0) ? (unsigned int)across : 0u,
               .height = (down > 0) ? (unsigned int)down : 0u,
               .scale = EMBED_CALL(gameview_bar.scale, GameviewBarCfg, .work = args), .shown_out = shown);
    if ((shown->framed == 0u) || (shown->refusal_length != 0u))
    {
        return (Rect){rect.x, rect.y, 0, 0};
    }
    // the sides of a frame are a few thousand pixels, far inside an int
    const int width = (int)shown->width;
    const int height = (int)shown->height;
    const Rect place = {rect.x + pad + ((across - width) / 2), rect.y + pad + ((down - height) / 2), width, height};
    return EMBED_CALL(gameview_bar.placed, GameviewBarCfg, .work = args, .panel = panels.body[R2D_PANEL_SCENE],
                      .place = place);
}

// the outline of a square of the side `side` round `x`, `y` in `color`, no further than the view
static void gameview_square_draw(const WorkCfg *args, int x, int y, int side, Color color)
{
    const int half = side / 2;
    const Rect edges[4] = {{x - half, y - half, side, 1},
                           {x - half, y + half, side, 1},
                           {x - half, y - half, 1, side},
                           {x + half, y - half, 1, side + 1}};
    for (unsigned int edge = 0u; edge < 4u; edge += 1u)
    {
        EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = args->raster,
                   .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = edges[edge], .other = args->rect),
                   .color = color);
    }
}

// The bodies of the physics of the room over the frame at `place`. A box is an outline in the note color. A bone is a
// line in the link color, with a small square at its joint. A limit is a line in the warning color
static void gameview_bodies_draw(const WorkCfg *args, Rect place, const R2dGameEditorShown *shown)
{
    const Palette *const palette = args->palette;
    const int side = gameview_scaled(args, R2D_GAME_EDITOR_GRIP) / 4;
    for (unsigned int index = 0u; index < shown->bodies; index += 1u)
    {
        R2dGameEditorBody body;
        if ((EMBED_CALL(r2d_game_editor.body, R2dGameEditorCfg, .index = index, .body_out = &body) == 0) ||
            (body.hidden != 0u))
        {
            continue;
        }
        const unsigned int kind = (body.kind == R2D_GAME_EDITOR_BOX)
                                      ? R2D_OPTION_COLLIDERS
                                      : ((body.kind == R2D_GAME_EDITOR_BONE) ? R2D_OPTION_BONES : R2D_OPTION_LIMITS);
        if (!EMBED_CALL(r2d_scene_options.on, R2dSceneOptionsCfg, .at = kind))
        {
            continue;
        }
        const int x0 = place.x + body.x0;
        const int y0 = place.y + body.y0;
        const int x1 = place.x + body.x1;
        const int y1 = place.y + body.y1;
        if (body.kind == R2D_GAME_EDITOR_BOX)
        {
            const int edges[4][4] = {{x0, y0, x1, y0}, {x1, y0, x1, y1}, {x1, y1, x0, y1}, {x0, y1, x0, y0}};
            for (unsigned int edge = 0u; edge < 4u; edge += 1u)
            {
                EMBED_CALL(raster_color_x_0.line, RasterColorX0Cfg, .raster = args->raster, .color = palette->note,
                           .x0 = edges[edge][0], .y0 = edges[edge][1], .x1 = edges[edge][2], .y1 = edges[edge][3],
                           .clip = args->rect);
            }
            continue;
        }
        const Color color = (body.kind == R2D_GAME_EDITOR_BONE) ? palette->link : palette->warning;
        EMBED_CALL(raster_color_x_0.line, RasterColorX0Cfg, .raster = args->raster, .color = color, .x0 = x0, .y0 = y0,
                   .x1 = x1, .y1 = y1, .clip = args->rect);
        if (body.kind == R2D_GAME_EDITOR_BONE)
        {
            gameview_square_draw(args, x0, y0, side, color);
        }
    }
}

// The handles over the frame at `place`, after the marks of the draw. Each instance has a square at its place. The
// square of a selected one takes the signal color, and each other square takes the link color. A light has a smaller
// square at its place
static void gameview_handles_draw(const WorkCfg *args, Rect place, const R2dGameEditorShown *shown)
{
    const int side = gameview_scaled(args, R2D_GAME_EDITOR_GRIP);
    const int instances = EMBED_CALL(r2d_scene_options.on, R2dSceneOptionsCfg, .at = R2D_OPTION_INSTANCES);
    const int lights = EMBED_CALL(r2d_scene_options.on, R2dSceneOptionsCfg, .at = R2D_OPTION_LIGHTS);
    R2dGameEditorHandle handle;
    for (unsigned int index = 0u;
         EMBED_CALL(r2d_game_editor.handle, R2dGameEditorCfg, .index = index, .handle_out = &handle) != 0; index += 1u)
    {
        const int chosen = EMBED_CALL(r2d_game_region.mark, R2dGameRegionCfg, .index = index) == R2D_GAME_REGION_CHOSEN;
        const Color color = (chosen || (index == shown->selected)) ? args->palette->signal : args->palette->link;
        if (handle.hidden != 0u)
        {
            continue;
        }
        if (instances)
        {
            gameview_square_draw(args, place.x + handle.x, place.y + handle.y, side, color);
        }
        if (lights && (handle.lit != 0u))
        {
            gameview_square_draw(args, place.x + handle.light_x, place.y + handle.light_y, side / 2, color);
        }
    }
}

// The shapes of the selection over the frame at `place`. Each edge is a line in the guide color, and each point is a
// small square. The square of the selected point takes the signal color, and each other square takes the link color
static void gameview_points_draw(const WorkCfg *args, Rect place, const R2dGameEditorShown *shown)
{
    const int side = gameview_scaled(args, R2D_GAME_EDITOR_GRIP) / 2;
    for (unsigned int index = 0u; index < shown->points; index += 1u)
    {
        R2dGameEditorPoint point;
        R2dGameEditorPoint next;
        const int edged = EMBED_CALL(r2d_game_editor.point, R2dGameEditorCfg, .index = index, .point_out = &point) &&
                          (point.next != R2D_GAME_EDITOR_NONE) &&
                          EMBED_CALL(r2d_game_editor.point, R2dGameEditorCfg, .index = point.next, .point_out = &next);
        if (edged)
        {
            EMBED_CALL(raster_color_x_0.line, RasterColorX0Cfg, .raster = args->raster, .color = args->palette->guide,
                       .x0 = place.x + point.x, .y0 = place.y + point.y, .x1 = place.x + next.x, .y1 = place.y + next.y,
                       .clip = args->rect);
        }
    }
    for (unsigned int index = 0u; index < shown->points; index += 1u)
    {
        R2dGameEditorPoint point;
        if (EMBED_CALL(r2d_game_editor.point, R2dGameEditorCfg, .index = index, .point_out = &point))
        {
            const Color color = (index == shown->point) ? args->palette->signal : args->palette->link;
            gameview_square_draw(args, place.x + point.x, place.y + point.y, side, color);
        }
    }
}

// The frame at `place` over the work `scene`, whose rectangle is the room of the middle. A refusal of the game takes
// the place of the frame. The Game with no Gizmos shows the frame alone, and the Scene shows the outlines of the
// camera. The chart of the 2D profiler, or the light batches, take the place of the handles. `bare` is 1 where the
// gizmos are off
static void gameview_middle_draw(const WorkCfg *scene, Rect place, const R2dGameEditorShown *shown, int game, int bare)
{
    if (shown->refusal_length != 0u)
    {
        gameview_refusal_draw(scene, shown->refusal, shown->refusal_length);
        return;
    }
    if ((place.width == 0) || (place.height == 0))
    {
        return;
    }
    EMBED_CALL(window_image.draw, WindowImageCfg, .raster = scene->raster, .place = place, .clip = scene->rect,
               .source = (WindowImage){0u, 0u, 0u, shown->width, shown->height}, .row = r2d_game_editor_row);
    if (!game)
    {
        EMBED_CALL(gameview_snap.lines, GameviewSnapCfg, .work = scene, .place = place);
    }
    if (!game && !bare && EMBED_CALL(r2d_scene_options.on, R2dSceneOptionsCfg, .at = R2D_OPTION_CAMERA))
    {
        EMBED_CALL(gameview_camera.draw, GameviewCameraCfg, .work = scene, .place = place, .shown = shown);
    }
    if (shown->profiling != 0u)
    {
        gameview_profile_draw(scene, place, shown);
        return;
    }
    // the light batches of the Scene are no gizmo
    if (bare && (game || (shown->batching == 0u)))
    {
        return;
    }
    if (shown->batching != 0u)
    {
        gameview_batch_draw(scene, place, shown);
        return;
    }
    gameview_bodies_draw(scene, place, shown);
    gameview_outlines_draw(scene, place);
    gameview_handles_draw(scene, place, shown);
    // the points of a shape are of the text, which a play does not follow
    if ((shown->playing == 0u) && EMBED_CALL(r2d_scene_options.on, R2dSceneOptionsCfg, .at = R2D_OPTION_SHAPES))
    {
        gameview_points_draw(scene, place, shown);
    }
    if (!game)
    {
        EMBED_CALL(gameview_tool.gizmo, GameviewToolCfg, .work = scene, .place = place);
    }
}

// The view drawn: the panels, then the frame in the middle of the Scene with its handles, or the refusal in its place.
// While the light batches are open, the tiles and the edges of the selected lamp stand in place of the handles. While
// the 2D profiler is open, its chart stands there. The Game shows none of them while Gizmos is off, and its bar stands
// over the frame. No part of them goes past the Scene
static void gameview_drawn(const WorkCfg *args)
{
    s_ground = args->palette->well;
    const R2dViewPanels panels = gameview_panels(args);
    EMBED_CALL(r2d_view_panels.draw, R2dViewPanelsCfg, .work = args, .laid = &panels);
    const int game = panels.middle_on == R2D_MIDDLE_GAME;
    WorkCfg scene = *args;
    scene.rect = gameview_room(args, &panels);
    R2dGameEditorShown shown;
    const Rect place = gameview_laid(args, &shown);
    gameview_tree_draw(args, panels.body[R2D_PANEL_HIERARCHY], &shown);
    r2d_consoleview_draw(args, &panels);
    gameview_inspector_draw(args, panels.body[R2D_PANEL_INSPECTOR], &shown);
    gameview_middle_draw(&scene, place, &shown, game,
                         game ? !EMBED_CALL(gameview_bar.gizmos, GameviewBarCfg, .work = args)
                              : !EMBED_CALL(r2d_scene_options.on, R2dSceneOptionsCfg, .at = R2D_OPTION_GIZMOS));
    if (game)
    {
        EMBED_CALL(gameview_bar.draw, GameviewBarCfg, .work = args, .panel = panels.body[R2D_PANEL_SCENE],
                   .shown = &shown);
    }
    else if ((place.width != 0) && (shown.refusal_length == 0u))
    {
        gameview_region_draw(&scene, place);
        EMBED_CALL(gameview_tool.draw, GameviewToolCfg, .work = &scene, .panel = scene.rect);
        EMBED_CALL(gameview_options.draw, GameviewOptionsCfg, .work = &scene, .panel = scene.rect);
        EMBED_CALL(gameview_snap.draw, GameviewSnapCfg, .work = &scene, .panel = scene.rect);
    }
}

// Each point of a space between two panels is on that space, and each point of a tab of the middle is on that tab. Each
// point of the frame is on the frame, which is 0. Each
// row of the inspector that shows is 1 past its place among the rows. The head of a section has the numbers of
// gameview_inspector.h, and a row of the Hierarchy and its arrow have those of gameview_tree.h. Each other point is on
// nothing, or on the ground while the game has the keys
static int gameview_hit(const WorkCfg *args)
{
    const R2dViewPanels panels = gameview_panels(args);
    unsigned int space = 0u;
    if (EMBED_CALL(r2d_view_panels.hit, R2dViewPanelsCfg, .work = args, .laid = &panels, .at_out = &space))
    {
        *args->index_out = R2D_PANEL_SPACES + space;
        return 1;
    }
    if (r2d_consoleview_hit(args, &panels) || gameview_tree_hit(args, panels.body[R2D_PANEL_HIERARCHY]))
    {
        return 1;
    }
    for (unsigned int tab = 0u; tab < R2D_MIDDLES; tab += 1u)
    {
        if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = panels.middle[tab], .x = args->x,
                       .y = args->y))
        {
            *args->index_out = R2D_GAMEVIEW_TABS + tab;
            return 1;
        }
    }
    R2dGameEditorShown shown;
    const Rect place = gameview_laid(args, &shown);
    if ((panels.middle_on == R2D_MIDDLE_GAME) && EMBED_CALL(gameview_bar.hit, GameviewBarCfg, .work = args,
                                                            .panel = panels.body[R2D_PANEL_SCENE], .shown = &shown))
    {
        return 1;
    }
    if ((panels.middle_on != R2D_MIDDLE_GAME) && (place.width != 0) &&
        (EMBED_CALL(gameview_tool.hit, GameviewToolCfg, .work = args, .panel = gameview_room(args, &panels)) ||
         EMBED_CALL(gameview_snap.hit, GameviewSnapCfg, .work = args, .panel = gameview_room(args, &panels)) ||
         EMBED_CALL(gameview_options.hit, GameviewOptionsCfg, .work = args, .panel = gameview_room(args, &panels))))
    {
        return 1;
    }
    const Rect seen =
        EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = place, .other = gameview_room(args, &panels));
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = seen, .x = args->x, .y = args->y))
    {
        *args->index_out = 0u;
        return 1;
    }
    if (gameview_inspector_hit(args, panels.body[R2D_PANEL_INSPECTOR], &shown))
    {
        return 1;
    }
    *args->index_out = R2D_GAMEVIEW_GROUND;
    return EMBED_CALL(gameview_play.listens, GameviewPlayCfg, .name = NULL);
}

// A press on the frame selects the nearest handle and holds it, and the row of the selection comes into the Hierarchy.
// With Shift that handle goes into the selection, and with Control it goes in or out. A press with no handle begins a
// rectangle.
//
// A press on a row of the Hierarchy selects it, and a press on a row of the inspector opens its field. A
// press on the head of a section closes or opens it. A press on a tab of the middle puts its panel on show. A press on
// the frame of the Game selects nothing, and gives the keys to a game that plays. A press on the bar of the Game leaves
// the keys where they are
static unsigned int gameview_press(const WorkCfg *args)
{
    // each press ends the open number of Grid and Snap, and a press on a number opens it
    if (EMBED_CALL(gameview_snap.pressed, GameviewSnapCfg, .work = args) ||
        EMBED_CALL(gameview_options.pressed, GameviewOptionsCfg, .work = args))
    {
        return WORK_TAKEN;
    }
    const int game = EMBED_CALL(r2d_view_panels.middle, R2dViewPanelsCfg, .at = 0u) == R2D_MIDDLE_GAME;
    const int tabbed = (args->index >= R2D_GAMEVIEW_TABS) && (args->index < R2D_GAMEVIEW_TABS + R2D_MIDDLES);
    const int barred =
        (args->index >= R2D_GAMEVIEW_BARS) && (args->index < R2D_GAMEVIEW_BARS + R2D_GAMEVIEW_BAR_CONTROLS);
    if (!barred)
    {
        EMBED_CALL(gameview_play.focused, GameviewPlayCfg, .on = game && (args->index == 0u));
    }
    if (game && (barred || (args->index == 0u)))
    {
        const R2dViewPanels panels = gameview_panels(args);
        R2dGameEditorShown shown;
        (void)gameview_laid(args, &shown);
        (void)EMBED_CALL(gameview_bar.pressed, GameviewBarCfg, .work = args, .panel = panels.body[R2D_PANEL_SCENE],
                         .shown = &shown);
        return WORK_TAKEN;
    }
    if (tabbed)
    {
        EMBED_CALL(r2d_view_panels.middled, R2dViewPanelsCfg, .at = args->index - R2D_GAMEVIEW_TABS);
        EMBED_CALL(gameview_play.focused, GameviewPlayCfg, .on = args->index == R2D_GAMEVIEW_TABS + R2D_MIDDLE_GAME);
        return WORK_TAKEN;
    }
    if (args->index == R2D_GAMEVIEW_GROUND)
    {
        return WORK_TAKEN;
    }
    if (args->index >= R2D_PANEL_SPACES)
    {
        const R2dViewPanels panels = gameview_panels(args);
        EMBED_CALL(r2d_view_panels.held, R2dViewPanelsCfg, .work = args, .laid = &panels,
                   .at = args->index - R2D_PANEL_SPACES);
        return WORK_TAKEN;
    }
    if (EMBED_CALL(gameview_tool.pressed, GameviewToolCfg, .work = args) || r2d_consoleview_pressed(args) ||
        gameview_tree_pressed(args))
    {
        return WORK_TAKEN;
    }
    R2dGameEditorShown shown;
    const Rect place = gameview_laid(args, &shown);
    if (args->index != 0u)
    {
        gameview_inspector_pressed(args);
        return WORK_TAKEN;
    }
    if (EMBED_CALL(gameview_camera.pressed, GameviewCameraCfg, .work = args, .button = BUTTON_LEFT, .place = place))
    {
        return WORK_TAKEN;
    }
    const unsigned int added = ((args->mods & MOD_SHIFT) != 0u) ? R2D_GAME_PICK_ADDED : R2D_GAME_PICK_ALONE;
    const unsigned int how = ((args->mods & MOD_CONTROL) != 0u) ? R2D_GAME_PICK_TURNED : added;
    (void)EMBED_CALL(r2d_game_editor.pressed, R2dGameEditorCfg, .how = how, .x = args->x - place.x,
                     .y = args->y - place.y, .size = EMBED_CALL(gameview_tool.size, GameviewToolCfg, .work = args));
    gameview_tree_followed(args, gameview_panels(args).body[R2D_PANEL_HIERARCHY]);
    return WORK_TAKEN;
}

// The press of the button `button` on the frame of the Scene, which moves the camera. Each other place passes it on
static unsigned int gameview_camera_press(const WorkCfg *args, unsigned int button)
{
    const int scene = EMBED_CALL(r2d_view_panels.middle, R2dViewPanelsCfg, .at = 0u) != R2D_MIDDLE_GAME;
    if (!scene || (args->index != 0u))
    {
        return WORK_PASSED;
    }
    R2dGameEditorShown shown;
    const Rect place = gameview_laid(args, &shown);
    return EMBED_CALL(gameview_camera.pressed, GameviewCameraCfg, .work = args, .button = button, .place = place)
               ? WORK_TAKEN
               : WORK_PASSED;
}

// a press of the right button
static unsigned int gameview_right_press(const WorkCfg *args)
{
    return gameview_camera_press(args, BUTTON_RIGHT);
}

// The menu of a right press. That of the Hierarchy opens at the press, and that of the Scene opens at the release of a
// press with no drag
static int gameview_menu(const WorkCfg *args)
{
    const int ended = EMBED_CALL(gameview_camera.ended, GameviewCameraCfg, .work = args);
    if (ended == GAMEVIEW_CAMERA_STILL)
    {
        R2dGameEditorShown shown;
        (void)gameview_laid(args, &shown);
        gameview_menu_scene(shown.selected != R2D_GAME_EDITOR_NONE);
    }
    if (ended != GAMEVIEW_CAMERA_NONE)
    {
        return ended == GAMEVIEW_CAMERA_STILL;
    }
    return gameview_tree_menu(args, gameview_panels(args).body[R2D_PANEL_HIERARCHY]);
}

// a press of the middle button
static unsigned int gameview_middle_press(const WorkCfg *args)
{
    return gameview_camera_press(args, BUTTON_MIDDLE);
}

// A move while a press holds a handle drags its instance, and the text of the view takes the new place. While a press
// holds the frame of the Game, a move moves the frame
static unsigned int gameview_moved(const WorkCfg *args)
{
    const R2dViewPanels panels = gameview_panels(args);
    if (EMBED_CALL(r2d_view_panels.moved, R2dViewPanelsCfg, .work = args, .laid = &panels) ||
        gameview_tree_moved(args, panels.body[R2D_PANEL_HIERARCHY]) ||
        EMBED_CALL(gameview_bar.moved, GameviewBarCfg, .work = args) ||
        EMBED_CALL(gameview_camera.moved, GameviewCameraCfg, .work = args))
    {
        return WORK_TAKEN;
    }
    R2dGameEditorShown shown;
    const Rect place = gameview_laid(args, &shown);
    const int written = EMBED_CALL(r2d_game_editor.moved, R2dGameEditorCfg, .key = shown.key, .x = args->x - place.x,
                                   .y = args->y - place.y, .even = (args->mods & MOD_SHIFT) != 0u,
                                   .stepped = (args->mods & MOD_CONTROL) != 0u,
                                   .size = EMBED_CALL(gameview_tool.size, GameviewToolCfg, .work = args));
    return (written != 0) ? WORK_EDITED : WORK_TAKEN;
}

// a move with no press shows the hand of the row of the Hierarchy under the pointer
static void gameview_pointed(const WorkCfg *args)
{
    gameview_tree_pointed(args, gameview_panels(args).body[R2D_PANEL_HIERARCHY]);
}

// the press let go
static void gameview_released(const WorkCfg *args)
{
    EMBED_CALL(gameview_bar.released, GameviewBarCfg, .work = args);
    EMBED_CALL(gameview_camera.released, GameviewCameraCfg, .work = args);
    if (EMBED_CALL(r2d_view_panels.released, R2dViewPanelsCfg, .work = args) || gameview_tree_released())
    {
        return;
    }
    EMBED_CALL(r2d_game_editor.released, R2dGameEditorCfg, .key = NULL);
}

// The wheel over the Hierarchy or the Console moves its rows. Over the Game it changes the scale of the frame, and over
// the Scene it zooms the camera at the pointer.
// Elsewhere it moves the lines of the inspector
static unsigned int gameview_wheel(const WorkCfg *args)
{
    const R2dViewPanels panels = gameview_panels(args);
    if (r2d_consoleview_wheel(args, &panels) || gameview_tree_wheel(args, panels.body[R2D_PANEL_HIERARCHY]))
    {
        return WORK_TAKEN;
    }
    R2dGameEditorShown shown;
    const Rect place = gameview_laid(args, &shown);
    const Rect middle = panels.body[R2D_PANEL_SCENE];
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = middle, .x = args->x, .y = args->y))
    {
        if (panels.middle_on == R2D_MIDDLE_GAME)
        {
            EMBED_CALL(gameview_bar.wheel, GameviewBarCfg, .work = args, .panel = middle, .shown = &shown);
        }
        else
        {
            EMBED_CALL(gameview_camera.wheel, GameviewCameraCfg, .work = args, .place = place);
        }
        return WORK_TAKEN;
    }
    gameview_inspector_wheel(args, &shown);
    return WORK_TAKEN;
}

// A key goes to the field while one is open, and Enter writes the field into the text. While no field is open, an arrow
// key moves the camera of the Scene, and the key of a tool picks it. Each other key passes on. Thus undo and redo go to
// the keys of r2d. A key of a game that plays with the keys goes to no part of the editor
static unsigned int gameview_key(const WorkCfg *args)
{
    if (EMBED_CALL(gameview_play.keyed, GameviewPlayCfg, .name = args->name) ||
        EMBED_CALL(gameview_snap.keyed, GameviewSnapCfg, .name = args->name))
    {
        return WORK_TAKEN;
    }
    R2dGameEditorShown shown;
    (void)gameview_laid(args, &shown);
    const int answer = EMBED_CALL(r2d_game_editor.keyed, R2dGameEditorCfg, .key = shown.key, .name = args->name);
    const int scene = EMBED_CALL(r2d_view_panels.middle, R2dViewPanelsCfg, .at = 0u) != R2D_MIDDLE_GAME;
    if ((answer == R2D_GAME_EDITOR_PASSED) && scene &&
        (EMBED_CALL(gameview_camera.keyed, GameviewCameraCfg, .name = args->name) ||
         EMBED_CALL(r2d_scene_tool.keyed, R2dSceneToolCfg, .name = args->name)))
    {
        return WORK_TAKEN;
    }
    return (answer == R2D_GAME_EDITOR_WRITTEN) ? WORK_EDITED
                                               : ((answer == R2D_GAME_EDITOR_TAKEN) ? WORK_TAKEN : WORK_PASSED);
}

// a typed text goes to the field while one is open, and passes on while none is open
static unsigned int gameview_text_typed(const WorkCfg *args)
{
    if (EMBED_CALL(gameview_snap.typed, GameviewSnapCfg, .work = args))
    {
        return WORK_TAKEN;
    }
    R2dGameEditorShown shown;
    (void)gameview_laid(args, &shown);
    if (shown.editing == R2D_GAME_EDITOR_NONE)
    {
        return WORK_PASSED;
    }
    (void)EMBED_CALL(r2d_game_editor.typed, R2dGameEditorCfg, .text = args->text, .length = args->length);
    return WORK_TAKEN;
}

static const WorkTable s_work_table = {
    .name = "game",
    .draw = gameview_drawn,
    .hit = gameview_hit,
    .press = gameview_press,
    .wheel = gameview_wheel,
    .key = gameview_key,
    .text = gameview_text_typed,
    .menu = gameview_menu,
    .moved = gameview_moved,
    .released = gameview_released,
    .right_press = gameview_right_press,
    .pointed = gameview_pointed,
    .middle_press = gameview_middle_press,
};

const WorkTable *r2d_gameview_work_table(void)
{
    return &s_work_table;
}
