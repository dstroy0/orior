// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_region_test.c: the presses in the Scene that select more than one instance. Shift adds the instance of a press,
// and Control turns it round. A drag from an empty place makes a rectangle, which selects each instance that it
// touches. The selected instances and those below them have outlines
#include "../../../../../ui/r2d/game/game_options.h"
#include "../../../../../ui/r2d/game/game_region.h"
#include "../../../../../ui/r2d/view/gameview_inspector.h"
#include "game_scene_check.h"

#include "memoria_operor/memoria_operor.h"

// a press on the handle of the instance `at`, let go at once
static void handle_pressed(unsigned int at, unsigned int mods)
{
    scene_pressed(s_places[at], mods);
    scene_released();
}

// the selection made that of one press on the handle of the instance `at`, after a press on an empty place
static void only(unsigned int at)
{
    scene_pressed((RoomPlace){1, 1}, 0u);
    scene_released();
    cli_check((picks_read() == 0u) && (lit_at() == ROW_ROOM), "a press on an empty place selects the room");
    handle_pressed(at, 0u);
    cli_check(picks_are(BIT(at), at), "a press on a handle selects its instance alone");
}

// The presses with Shift and with Control. `waits` is 1 where the gizmo of the tool has a part at the handle of the
// active one, whose press waits for the release
static void presses_checked(int waits)
{
    only(ONE);
    handle_pressed(THREE, MOD_SHIFT);
    cli_check(picks_are(BIT(ONE) | BIT(THREE), THREE), "Shift adds an instance, and it is the active one");
    handle_pressed(ONE, MOD_SHIFT);
    cli_check(picks_are(BIT(ONE) | BIT(THREE), ONE), "Shift on a selected instance makes it the active one");
    handle_pressed(THREE, MOD_CONTROL);
    cli_check(picks_are(BIT(ONE), ONE), "Control takes a selected instance out");
    handle_pressed(LAMP, MOD_CONTROL);
    cli_check(picks_are(BIT(ONE) | BIT(LAMP), LAMP), "Control puts another one in");
    scene_pressed((RoomPlace){1, 1}, MOD_SHIFT);
    scene_released();
    cli_check(picks_are(BIT(ONE) | BIT(LAMP), LAMP), "Shift on an empty place keeps the selection");
    scene_pressed(s_places[LAMP], MOD_CONTROL);
    cli_check(picks_are(waits ? (BIT(ONE) | BIT(LAMP)) : BIT(ONE), waits ? LAMP : ONE),
              "a press on a part of the gizmo waits for the release, and one on the handle alone does not");
    scene_released();
    cli_check(picks_are(BIT(ONE), ONE), "and the release takes it out");
    handle_pressed(ONE, MOD_CONTROL);
    cli_check((picks_read() == 0u) && (lit_at() == ROW_ROOM), "with none left, the room is the selection");
}

// a press with no key on one of the selected instances
static void alone_checked(void)
{
    only(ONE);
    handle_pressed(THREE, MOD_SHIFT);
    scene_pressed(s_places[ONE], 0u);
    cli_check(picks_are(BIT(ONE) | BIT(THREE), ONE), "a press on a selected instance keeps the selection");
    scene_released();
    cli_check(picks_are(BIT(ONE), ONE), "its release with no drag selects the instance alone");
    handle_pressed(THREE, MOD_SHIFT);
    scene_pressed(s_places[THREE], 0u);
    scene_moved((RoomPlace){18, 5});
    scene_released();
    (void)editor_stepped();
    cli_check(picks_are(BIT(ONE) | BIT(THREE), THREE), "a drag from that press keeps the selection");
    undone();
    cli_check(picks_are(BIT(ONE) | BIT(THREE), THREE), "and so does the undo of the drag");
    only(ONE);
    scene_pressed(s_places[THREE], MOD_SHIFT);
    scene_moved((RoomPlace){18, 5});
    scene_released();
    (void)editor_stepped();
    cli_check(view_is(s_game) && picks_are(BIT(ONE) | BIT(THREE), THREE),
              "a drag from a press with Shift moves nothing");
}

// an instance below a closed arrow joins by a press, and the arrow opens
static void arrow_checked(void)
{
    only(ONE);
    EMBED_CALL(r2d_game_tree.turned, R2dGameTreeCfg, .at = ROW_OF(TWO));
    handle_pressed(LEFT, MOD_SHIFT);
    cli_check(picks_are(BIT(ONE) | BIT(LEFT), LEFT), "a press adds an instance below a closed arrow, and it opens");
}

// a rectangle from `from` to `to` with no release
static void region_made(RoomPlace from, RoomPlace to, unsigned int mods)
{
    scene_pressed(from, mods);
    scene_moved(to);
}

// the rectangle
static void region_checked(void)
{
    int box[4] = {0, 0, 0, 0};
    only(THREE);
    scene_pressed((RoomPlace){1, 1}, 0u);
    cli_check(!EMBED_CALL(r2d_game_region.boxed, R2dGameRegionCfg, .box_out = box), "a press alone has no rectangle");
    scene_moved((RoomPlace){10, 22});
    const Rect frame = frame_laid();
    const RoomPlace from = window_place((RoomPlace){1, 1});
    const RoomPlace to = window_place((RoomPlace){10, 22});
    cli_check(EMBED_CALL(r2d_game_region.boxed, R2dGameRegionCfg, .box_out = box) && ((box[0] + frame.x) == from.x) &&
                  ((box[1] + frame.y) == from.y) && ((box[2] + frame.x) == to.x) && ((box[3] + frame.y) == to.y),
              "a drag from an empty place has a rectangle from the press to the pointer");
    cli_check(picks_are(BIT(ONE), ONE), "each move selects the instances that the rectangle touches");
    scene_moved((RoomPlace){22, 22});
    cli_check(picks_are(BIT(ONE) | BIT(TWO) | BIT(LEFT) | BIT(THREE) | BIT(LAMP), ONE),
              "a larger rectangle selects more of them, by their boxes");
    scene_moved((RoomPlace){2, 2});
    cli_check(picks_read() == 0u, "a smaller one lets them go");
    scene_moved((RoomPlace){10, 22});
    scene_released();
    cli_check(picks_are(BIT(ONE), ONE) && !EMBED_CALL(r2d_game_region.boxed, R2dGameRegionCfg, .box_out = box),
              "the release keeps the selection, and the rectangle ends");
    scene_moved((RoomPlace){22, 22});
    cli_check(picks_are(BIT(ONE), ONE), "a move after the release selects nothing");
    region_made((RoomPlace){30, 1}, (RoomPlace){13, 7}, MOD_SHIFT);
    cli_check(EMBED_CALL(r2d_game_region.boxed, R2dGameRegionCfg, .box_out = box) && (box[0] < box[2]) &&
                  picks_are(BIT(ONE) | BIT(THREE), ONE),
              "with Shift, a rectangle to the left adds the instances");
    scene_released();
    region_made((RoomPlace){1, 1}, (RoomPlace){10, 22}, MOD_CONTROL);
    cli_check(picks_are(BIT(THREE), THREE), "with Control, a selected instance goes out");
    scene_moved((RoomPlace){14, 22});
    cli_check(picks_are(BIT(LAMP), LAMP), "and another one goes in");
    scene_moved((RoomPlace){2, 2});
    cli_check(picks_read() == (BIT(ONE) | BIT(THREE)), "a smaller one gives the first selection back");
    scene_released();
    only(TWO);
    region_made((RoomPlace){31, 22}, (RoomPlace){31, 14}, MOD_CONTROL);
    cli_check(picks_are(BIT(TWO) | BIT(RIGHT), TWO), "with Control, a child of a selected instance goes in");
    scene_released();
    region_made((RoomPlace){1, 1}, (RoomPlace){10, 22}, 0u);
    (void)EMBED_CALL(r2d_game_selection.chosen, R2dGameEditorCfg, .index = ROW_OF(LAMP));
    scene_moved((RoomPlace){22, 22});
    cli_check(picks_are(BIT(LAMP), LAMP), "another selection ends the rectangle");
    scene_released();
}

// The box of an instance touches the rectangle and not its place alone. A turned box does so with its own sides. An
// instance with its eye or its hand off takes no part
static void touches_checked(void)
{
    region_made((RoomPlace){1, 9}, (RoomPlace){5, 11}, 0u);
    cli_check(picks_are(BIT(ONE), ONE), "a rectangle over a part of a box selects its instance");
    scene_released();
    region_made((RoomPlace){1, 1}, (RoomPlace){3, 22}, 0u);
    cli_check(picks_read() == 0u, "a rectangle beside a box does not");
    scene_released();
    lines_replaced(LINE_FIRST, LINE_FIRST + 1u, "instance crate 8 12 name one image_angle 45\n");
    region_made((RoomPlace){1, 1}, (RoomPlace){4, 8}, 0u);
    cli_check(picks_read() == 0u, "a rectangle at the corner of a turned box does not touch it");
    scene_moved((RoomPlace){4, 12});
    cli_check(picks_are(BIT(ONE), ONE), "a rectangle over the point of a turned box does");
    scene_released();
    region_made((RoomPlace){1, 22}, (RoomPlace){4, 16}, 0u);
    cli_check(picks_read() == 0u, "a rectangle at the next corner of a turned box does not touch it");
    scene_released();
    region_made((RoomPlace){1, 1}, (RoomPlace){2, 22}, 0u);
    cli_check(picks_read() == 0u, "a high rectangle beside a turned box does not touch it");
    scene_released();
    region_made((RoomPlace){1, 22}, (RoomPlace){11, 19}, 0u);
    cli_check(picks_read() == 0u, "a wide rectangle below a turned box does not touch it");
    scene_released();
    undone();
    EMBED_CALL(r2d_scene_visibility.eyed, R2dGameEditorCfg, .index = ROW_OF(ONE));
    (void)editor_stepped();
    region_made((RoomPlace){1, 1}, (RoomPlace){14, 22}, 0u);
    cli_check(picks_read() == (BIT(THREE) | BIT(LAMP)), "a rectangle passes over an instance whose eye is off");
    scene_released();
    EMBED_CALL(r2d_scene_visibility.eyed, R2dGameEditorCfg, .index = ROW_OF(ONE));
    (void)editor_stepped();
    EMBED_CALL(r2d_game_tree.handed, R2dGameTreeCfg, .at = ROW_OF(THREE));
    region_made((RoomPlace){1, 1}, (RoomPlace){14, 22}, 0u);
    cli_check(picks_read() == (BIT(ONE) | BIT(LAMP)), "a rectangle passes over an instance whose hand is off");
    scene_released();
    EMBED_CALL(r2d_game_tree.handed, R2dGameTreeCfg, .at = ROW_OF(THREE));
}

// the marks of the instances in a draw, two bits for each
static unsigned int marks_read(void)
{
    unsigned int marks = 0u;
    const unsigned int count = EMBED_CALL(r2d_game_region.marked, R2dGameRegionCfg, .index = 0u);
    cli_check(count == INSTANCES, "a draw reads the marks of each instance");
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        marks |= EMBED_CALL(r2d_game_region.mark, R2dGameRegionCfg, .index = at) << (2u * at);
    }
    return marks;
}

// the pixel of the window that stands `left` pixels to the left of the place `at` of the room, after a draw
static Color pixel_beside(RoomPlace at, int left)
{
    memor.set(&(MemoriaCfg){.dst = s_check.raster.pixels,
                            .val = 0,
                            .bytes = (embed_word)s_check.raster.width * s_check.raster.height * sizeof(Color)});
    EMBED_CALL(window_work.draw, WorkCfg, .work_read = &s_check.work, .frame = &s_check.frame,
               .raster = &s_check.raster, .glyphs = &s_check.glyphs, .icons = &s_icons,
               .palette = EMBED_CALL(palette_scheme.palette, PaletteCfg, .scheme = SCHEME_DARK));
    const RoomPlace place = window_place(at);
    // the places of the check are inside the raster, and thus not negative
    return s_check.raster.pixels[((unsigned int)place.y * s_check.raster.width) + (unsigned int)(place.x - left)];
}

// the pixel of the window at the place `at` of the room, after a draw
static Color pixel_at(RoomPlace at)
{
    return pixel_beside(at, 0);
}

// the outlines, and the draw of them and of the rectangle
static void outlines_checked(void)
{
    const Palette *const palette = EMBED_CALL(palette_scheme.palette, PaletteCfg, .scheme = SCHEME_DARK);
    only(THREE);
    handle_pressed(TWO, MOD_SHIFT);
    const unsigned int chosen = (R2D_GAME_REGION_CHOSEN << (2u * TWO)) | (R2D_GAME_REGION_CHOSEN << (2u * THREE));
    const unsigned int below = (R2D_GAME_REGION_BELOW << (2u * LEFT)) | (R2D_GAME_REGION_BELOW << (2u * RIGHT));
    cli_check(marks_read() == (chosen | below), "the selected instances have a mark, and those below them another one");
    only(LAMP);
    cli_check(marks_read() == (R2D_GAME_REGION_CHOSEN << (2u * LAMP)), "the light of an instance gives no mark");
    static const unsigned char s_marks[INSTANCES] = {[TWO] = 1u};
    cli_check(r2d_game_picks.given(&(R2dGamePicksCfg){.count = INSTANCES, .marks = s_marks}) &&
                  !r2d_game_picks.given(&(R2dGamePicksCfg){.count = INSTANCES, .marks = s_marks}),
              "the same selection a second time is no change");
    only(THREE);
    handle_pressed(TWO, MOD_SHIFT);
    (void)marks_read();
    int corner[4][2];
    const Rect frame = frame_laid();
    const RoomPlace top = window_place((RoomPlace){12, 0});
    const RoomPlace foot = window_place((RoomPlace){20, 8});
    cli_check(EMBED_CALL(r2d_game_region.outlined, R2dGameRegionCfg, .index = THREE, .corner_out = corner) &&
                  ((corner[0][0] + frame.x) == top.x) && ((corner[0][1] + frame.y) == top.y) &&
                  ((corner[2][0] + frame.x) == foot.x) && ((corner[2][1] + frame.y) == foot.y),
              "an outline goes round the box of its instance");
    cli_check(!EMBED_CALL(r2d_game_region.outlined, R2dGameRegionCfg, .index = ONE, .corner_out = corner),
              "an instance with no mark has no outline");
    // the box of a body has the same sides, and it does not show here
    EMBED_CALL(r2d_scene_options.switched, R2dSceneOptionsCfg, .at = R2D_OPTION_COLLIDERS);
    cli_check(pixel_at((RoomPlace){14, 8}) == palette->signal,
              "a selected instance has an outline in the signal color");
    cli_check(pixel_at((RoomPlace){31, 16}) == palette->link, "one below it has an outline in the link color");
    cli_check(pixel_at((RoomPlace){22, 16}) == palette->signal, "the outline of a selected one stands over the other");
    EMBED_CALL(r2d_scene_options.switched, R2dSceneOptionsCfg, .at = R2D_OPTION_OUTLINE);
    cli_check(pixel_at((RoomPlace){14, 8}) != palette->signal, "the option Selection Outline takes the outlines away");
    EMBED_CALL(r2d_scene_options.switched, R2dSceneOptionsCfg, .at = R2D_OPTION_OUTLINE);
    EMBED_CALL(r2d_scene_options.switched, R2dSceneOptionsCfg, .at = R2D_OPTION_COLLIDERS);
    const WorkCfg work = {.frame = &s_check.frame};
    const int half = gameview_scaled(&work, R2D_GAME_EDITOR_GRIP) / 2;
    cli_check((pixel_beside(s_places[THREE], half) == palette->signal) &&
                  (pixel_beside(s_places[ONE], half) == palette->link),
              "the handle of each selected instance has the signal color, and the others have the link color");
    region_made((RoomPlace){1, 1}, (RoomPlace){3, 22}, 0u);
    cli_check(pixel_at((RoomPlace){3, 5}) == palette->guide, "the rectangle has its lines in the guide color");
    EMBED_CALL(r2d_scene_options.switched, R2dSceneOptionsCfg, .at = R2D_OPTION_GIZMOS);
    cli_check(pixel_at((RoomPlace){3, 5}) == palette->guide, "and it shows with the gizmos off");
    EMBED_CALL(r2d_scene_options.switched, R2dSceneOptionsCfg, .at = R2D_OPTION_GIZMOS);
    scene_released();
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    if (!picks_begun("game_region"))
    {
        return cli_on_check();
    }
    tool_used(R2D_SCENE_TOOL_MOVE);
    presses_checked(1);
    alone_checked();
    arrow_checked();
    region_checked();
    touches_checked();
    tool_used(R2D_SCENE_TOOL_RECT);
    presses_checked(1);
    alone_checked();
    tool_used(R2D_SCENE_TOOL_ROTATE);
    presses_checked(0);
    outlines_checked();
    EMBED_CALL(r2d_game_editor.closed, R2dGameEditorCfg, .key = s_check.key);
    return cli_on_check();
}
