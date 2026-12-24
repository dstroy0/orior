// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_tool_group_test.c: the tools of the Scene on a selection of more than one instance. One gizmo stands for the
// group, and each drag of it goes to each top as one step of the undo. A turn and a scale go round each place with
// Pivot, and round the middle of the group with Center
#include "../../../../../ui/r2d/game/game_nested.h"
#include "../../../../../ui/r2d/game/game_play.h"
#include "../../../../../ui/r2d/game/game_snap.h"
#include "../../../../../ui/r2d/view/gameview_tool.h"
#include "game_scene_check.h"

// the lines of the game that no check of a drag changes
#define LINES_LIMBS LINE_LEFT LINE_RIGHT

// the gizmo of the selection, with the axes that the view gives it
static R2dSceneGizmo gizmo_read(void)
{
    R2dSceneGizmo gizmo = {0};
    const WorkCfg work = {
        .work_read = &s_check.work, .frame = &s_check.frame, .glyphs = &s_check.glyphs, .rect = s_check.frame.editor};
    cli_check(EMBED_CALL(r2d_scene_tool.gizmo, R2dSceneToolCfg,
                         .size = EMBED_CALL(gameview_tool.size, GameviewToolCfg, .work = &work), .gizmo_out = &gizmo),
              "the selection has a gizmo");
    return gizmo;
}

// the event of the pointer at the place `x`, `y` of the frame of the Scene
static WorkCfg frame_event(int x, int y)
{
    const Rect frame = frame_laid();
    WorkCfg event = {.work_read = &s_check.work,
                     .work = &s_check.work,
                     .frame = &s_check.frame,
                     .glyphs = &s_check.glyphs,
                     .x = frame.x + x,
                     .y = frame.y + y};
    event.index = window_work.hit(&event);
    return event;
}

// a drag from the place `from` of the frame to the place `to`, and the step that reads its text
static void frame_dragged(const int from[2], const int to[2])
{
    const WorkCfg press = frame_event(from[0], from[1]);
    (void)window_work.press(&press);
    const WorkCfg move = frame_event(to[0], to[1]);
    (void)window_work.moved(&move);
    window_work.released(&move);
    (void)editor_stepped();
}

// a drag from the place `from` of the room to the place `to`, and the step that reads its text
static void room_dragged(RoomPlace from, RoomPlace to)
{
    scene_pressed(from, 0u);
    scene_moved(to);
    scene_released();
    (void)editor_stepped();
}

// one undo gives the text `text` back, and the selection stays
static void undo_checked(const char *text)
{
    const unsigned int bits = picks_read();
    undone();
    cli_check(view_is(text), "one undo takes the whole drag back");
    cli_check(picks_read() == bits, "and the selection stays");
}

// Move, with a parent and its child in the selection, and with two moves between two reads of the text
static void move_checked(void)
{
    tool_used(R2D_SCENE_TOOL_MOVE);
    group_picked(BIT(ONE) | BIT(TWO), TWO);
    const RoomPlace two = window_place(s_places[TWO]);
    const Rect frame = frame_laid();
    const R2dSceneGizmo gizmo = gizmo_read();
    cli_check(((gizmo.x + frame.x) == two.x) && ((gizmo.y + frame.y) == two.y),
              "with Pivot the gizmo is at the active instance");
    room_dragged(s_places[TWO], (RoomPlace){26, 15});
    cli_check(
        view_is(PICKS_HEAD
                "instance crate 10 15 name one\ninstance crate 26 15 name two\n" LINES_LIMBS LINE_THREE LINE_LAMP),
        "a drag moves each top by the same way");
    undo_checked(s_game);
    group_picked(BIT(TWO) | BIT(LEFT), LEFT);
    room_dragged(s_places[LEFT], (RoomPlace){28, 14});
    cli_check(view_is(PICKS_HEAD LINE_ONE "instance crate 26 14 name two\n" LINES_LIMBS LINE_THREE LINE_LAMP),
              "a drag of a selected child moves its selected parent, and the child goes with it once");
    undo_checked(s_game);
    group_picked(BIT(ONE) | BIT(THREE) | BIT(LAMP), ONE);
    scene_pressed(s_places[ONE], 0u);
    scene_moved((RoomPlace){12, 12});
    scene_moved((RoomPlace){7, 12});
    scene_moved((RoomPlace){10, 13});
    scene_released();
    (void)editor_stepped();
    cli_check(view_is(PICKS_HEAD "instance crate 10 13 name one\n" LINE_TWO LINES_LIMBS
                                 "instance crate 18 5 name three\ninstance lamp 18 21 name lamp\n"),
              "each move of a drag writes the lines, with no read between two of them");
    undo_checked(s_game);
    group_picked(BIT(ONE) | BIT(THREE), ONE);
    // the handles give the places of the room, and they move with the first step
    const WorkCfg back = scene_event(s_places[ONE], 0u);
    scene_pressed(s_places[ONE], 0u);
    scene_moved((RoomPlace){12, 12});
    (void)editor_stepped();
    (void)window_work.moved(&back);
    scene_released();
    (void)editor_stepped();
    cli_check(view_is(s_game), "a drag back to its start gives each line back");
}

// a drag in a parent with a turn, and an instance whose hand is off
static void nested_checked(void)
{
#define LINE_TURNED "instance crate 24 12 name two image_angle 90\n"
    lines_replaced(LINE_FIRST + 1u, LINE_FIRST + 2u, LINE_TURNED);
    tool_used(R2D_SCENE_TOOL_MOVE);
    group_picked(BIT(ONE) | BIT(LEFT), ONE);
    room_dragged(s_places[ONE], (RoomPlace){11, 15});
    cli_check(view_is(PICKS_HEAD "instance crate 11 15 name one\n" LINE_TURNED
                                 "instance crate -1 3 name left parent two\n" LINE_RIGHT LINE_THREE LINE_LAMP),
              "a top below a parent gets its new place inside that parent");
    undone();
    undone();
    cli_check(view_is(s_game), "the undo gives the game of the check back");
    group_picked(BIT(ONE) | BIT(THREE), ONE);
    EMBED_CALL(r2d_game_tree.handed, R2dGameTreeCfg, .at = ROW_OF(THREE));
    room_dragged(s_places[ONE], (RoomPlace){9, 13});
    cli_check(view_is(PICKS_HEAD "instance crate 9 13 name one\n" LINE_TWO LINES_LIMBS LINE_THREE LINE_LAMP),
              "a selected instance whose hand is off stays");
    undone();
    EMBED_CALL(r2d_game_tree.handed, R2dGameTreeCfg, .at = ROW_OF(THREE));
}

// a quarter turn of the ring, counterclockwise
static void ring_turned(void)
{
    const R2dSceneGizmo gizmo = gizmo_read();
    frame_dragged((const int[]){gizmo.x + gizmo.ring, gizmo.y}, (const int[]){gizmo.x, gizmo.y - gizmo.ring});
}

// Rotate, with Pivot and with Center
static void turn_checked(void)
{
    tool_used(R2D_SCENE_TOOL_ROTATE);
    group_picked(BIT(ONE) | BIT(THREE), THREE);
    ring_turned();
    cli_check(view_is(PICKS_HEAD "instance crate 8 12 name one image_angle 90\n" LINE_TWO LINES_LIMBS
                                 "instance crate 16 4 name three image_angle 90\n" LINE_LAMP),
              "with Pivot each top turns round its own place");
    undo_checked(s_game);
    lines_replaced(LINE_FIRST, LINE_FIRST + 1u, "instance crate 8 12 name one image_angle 120\n");
    ring_turned();
    cli_check(view_is(PICKS_HEAD "instance crate 8 12 name one image_angle -150\n" LINE_TWO LINES_LIMBS
                                 "instance crate 16 4 name three image_angle 90\n" LINE_LAMP),
              "a turn past a half turn goes on from the other side");
    undone();
    undone();
    EMBED_CALL(r2d_scene_tool.centering, R2dSceneToolCfg, .tool = 0u);
    const RoomPlace middle = window_place((RoomPlace){12, 8});
    const Rect frame = frame_laid();
    const R2dSceneGizmo gizmo = gizmo_read();
    cli_check(((gizmo.x + frame.x) == middle.x) && ((gizmo.y + frame.y) == middle.y),
              "with Center the gizmo is at the middle of the box round the group");
    R2dSceneSnap snap;
    EMBED_CALL(r2d_scene_snap.run, R2dSceneSnapCfg, .at = R2D_SNAP_TO_HANDLE);
    EMBED_CALL(r2d_scene_snap.read, R2dSceneSnapCfg, .snap_out = &snap);
    // both places are whole pixels, which a double holds
    cli_check((snap.value[R2D_SNAP_PLACE_X] == 12.0) && (snap.value[R2D_SNAP_PLACE_Y] == 8.0),
              "the grid goes to the gizmo of the group");
    EMBED_CALL(r2d_scene_snap.run, R2dSceneSnapCfg, .at = R2D_SNAP_WORLD);
    ring_turned();
    cli_check(view_is(PICKS_HEAD "instance crate 16 12 name one image_angle 90\n" LINE_TWO LINES_LIMBS
                                 "instance crate 8 4 name three image_angle 90\n" LINE_LAMP),
              "and each top goes round that middle");
    undo_checked(s_game);
    EMBED_CALL(r2d_scene_tool.centering, R2dSceneToolCfg, .tool = 0u);
}

// a drag of the axis across of Scale by its own length, which gives the factor 2
static void axis_doubled(void)
{
    const R2dSceneGizmo gizmo = gizmo_read();
    frame_dragged(gizmo.wider, (const int[]){(2 * gizmo.wider[0]) - gizmo.x, (2 * gizmo.wider[1]) - gizmo.y});
}

// Scale, with Pivot and with Center, and with an instance whose turn is not that of the active one
static void scale_checked(void)
{
    tool_used(R2D_SCENE_TOOL_SCALE);
    group_picked(BIT(ONE) | BIT(THREE), ONE);
    axis_doubled();
    cli_check(view_is(PICKS_HEAD "instance crate 8 12 name one image_xscale 2\n" LINE_TWO LINES_LIMBS
                                 "instance crate 16 4 name three image_xscale 2\n" LINE_LAMP),
              "with Pivot a scale changes each scale and no place");
    undo_checked(s_game);
    EMBED_CALL(r2d_scene_tool.centering, R2dSceneToolCfg, .tool = 0u);
    axis_doubled();
    cli_check(view_is(PICKS_HEAD "instance crate 4 12 name one image_xscale 2\n" LINE_TWO LINES_LIMBS
                                 "instance crate 20 4 name three image_xscale 2\n" LINE_LAMP),
              "with Center the places go away from the middle too");
    undo_checked(s_game);
#define THREE_AT(angle_, scales_) "instance crate 16 4 name three image_angle " angle_ scales_ "\n"
    lines_replaced(LINE_FIRST + 4u, LINE_FIRST + 5u, THREE_AT("90", ""));
    axis_doubled();
    cli_check(view_is(PICKS_HEAD "instance crate 4 12 name one image_xscale 2\n" LINE_TWO LINES_LIMBS
                                 "instance crate 20 4 name three image_angle 90 image_yscale 2\n" LINE_LAMP),
              "the axis down of an instance with a quarter turn takes the scale across");
    undone();
    lines_replaced(LINE_FIRST + 4u, LINE_FIRST + 5u, THREE_AT("0", " image_xscale 20000"));
    axis_doubled();
    cli_check(view_is(PICKS_HEAD LINE_ONE LINE_TWO LINES_LIMBS THREE_AT("0", " image_xscale 20000") LINE_LAMP),
              "a scale past the bound of a line changes no line");
    undone();
    undone();
    EMBED_CALL(r2d_scene_tool.centering, R2dSceneToolCfg, .tool = 0u);
    cli_check(view_is(s_game), "the undo gives the game of the check back");
}

// 1 where the corner `corner` of `gizmo` is at the place `at` of the room
static int corner_is(const R2dSceneGizmo *gizmo, unsigned int corner, RoomPlace at)
{
    const RoomPlace place = window_place(at);
    const Rect frame = frame_laid();
    return ((gizmo->corner[corner][0] + frame.x) == place.x) && ((gizmo->corner[corner][1] + frame.y) == place.y);
}

// the box of Rect round the group, with Local and with Global
static void rect_checked(void)
{
    tool_used(R2D_SCENE_TOOL_RECT);
    group_picked(BIT(ONE) | BIT(THREE), ONE);
    const R2dSceneGizmo gizmo = gizmo_read();
    cli_check(corner_is(&gizmo, 0u, (RoomPlace){4, 0}) && corner_is(&gizmo, 2u, (RoomPlace){20, 16}),
              "the box of Rect goes round the group");
    EMBED_CALL(r2d_scene_tool.centering, R2dSceneToolCfg, .tool = 0u);
    const R2dSceneGizmo center = gizmo_read();
    cli_check(corner_is(&center, 0u, (RoomPlace){4, 0}) && corner_is(&center, 2u, (RoomPlace){20, 16}),
              "and it stays there with the gizmo at the middle");
    EMBED_CALL(r2d_scene_tool.centering, R2dSceneToolCfg, .tool = 0u);
    frame_dragged(gizmo.corner[2], (const int[]){(2 * gizmo.corner[2][0]) - gizmo.corner[0][0],
                                                 (2 * gizmo.corner[2][1]) - gizmo.corner[0][1]});
    cli_check(view_is(PICKS_HEAD "instance crate 12 24 name one image_xscale 2 image_yscale 2\n" LINE_TWO LINES_LIMBS
                                 "instance crate 28 8 name three image_xscale 2 image_yscale 2\n" LINE_LAMP),
              "a drag of a corner scales the group from the corner across from it");
    undo_checked(s_game);
    lines_replaced(LINE_FIRST, LINE_FIRST + 1u, "instance crate 8 12 name one image_angle 90\n");
    const R2dSceneGizmo turned = gizmo_read();
    cli_check(corner_is(&turned, 0u, (RoomPlace){4, 16}) && corner_is(&turned, 2u, (RoomPlace){20, 0}),
              "with Local the box has the turn of the active instance");
    EMBED_CALL(r2d_scene_tool.globalizing, R2dSceneToolCfg, .tool = 0u);
    const R2dSceneGizmo level = gizmo_read();
    cli_check(corner_is(&level, 0u, (RoomPlace){4, 0}) && corner_is(&level, 2u, (RoomPlace){20, 16}),
              "with Global it goes along the room");
    EMBED_CALL(r2d_scene_tool.globalizing, R2dSceneToolCfg, .tool = 0u);
    undone();
}

// a push to the grid, and the turn of the grid
static void grid_checked(void)
{
    group_picked(BIT(ONE) | BIT(THREE), ONE);
    EMBED_CALL(r2d_scene_snap.valued, R2dSceneSnapCfg, .at = R2D_SNAP_GRID_X, .value = 10.0);
    EMBED_CALL(r2d_scene_snap.valued, R2dSceneSnapCfg, .at = R2D_SNAP_GRID_Y, .value = 10.0);
    cli_check(EMBED_CALL(r2d_scene_snap.run, R2dSceneSnapCfg, .at = R2D_SNAP_PUSH, .parts = 3u) && editor_stepped(),
              "a push to the grid changes the text");
    cli_check(view_is(PICKS_HEAD "instance crate 10 10 name one\n" LINE_TWO LINES_LIMBS
                                 "instance crate 20 0 name three\n" LINE_LAMP),
              "each top goes to its own crossing of the grid");
    undo_checked(s_game);
    cli_check(EMBED_CALL(r2d_scene_snap.run, R2dSceneSnapCfg, .at = R2D_SNAP_PUSH, .parts = 1u) && editor_stepped(),
              "a push along one axis changes the text");
    cli_check(view_is(PICKS_HEAD "instance crate 10 12 name one\n" LINE_TWO LINES_LIMBS
                                 "instance crate 20 4 name three\n" LINE_LAMP),
              "and it leaves the other axis");
    undo_checked(s_game);
    EMBED_CALL(r2d_scene_snap.valued, R2dSceneSnapCfg, .at = R2D_SNAP_TURN, .value = 30.0);
    cli_check(EMBED_CALL(r2d_scene_snap.run, R2dSceneSnapCfg, .at = R2D_SNAP_ALIGN) && editor_stepped(),
              "an align to the grid changes the text");
    cli_check(view_is(PICKS_HEAD "instance crate 8 12 name one image_angle 30\n" LINE_TWO LINES_LIMBS
                                 "instance crate 16 4 name three image_angle 30\n" LINE_LAMP),
              "each top gets the turn of the grid");
    undo_checked(s_game);
}

// the place of the instance `at` in the room, in whole pixels
static RoomPlace room_place(unsigned int at)
{
    Reddo2dTransform frame = {0};
    (void)game_nested_frame(&(GameNestedCfg){.index = at, .frame_out = &frame});
    return (RoomPlace){frame.x / 65536, frame.y / 65536};
}

// a drag while the game plays goes to the world, and the text stays
static void play_checked(void)
{
    tool_used(R2D_SCENE_TOOL_MOVE);
    group_picked(BIT(ONE) | BIT(THREE), ONE);
    EMBED_CALL(r2d_game_play.played, R2dGameEditorCfg, .key = s_check.key);
    (void)editor_stepped();
    const RoomPlace one = room_place(ONE);
    const RoomPlace three = room_place(THREE);
    const R2dSceneGizmo gizmo = gizmo_read();
    const RoomPlace from = window_place((RoomPlace){8, 12});
    const RoomPlace to = window_place((RoomPlace){11, 14});
    frame_dragged((const int[]){gizmo.x, gizmo.y}, (const int[]){gizmo.x + (to.x - from.x), gizmo.y + (to.y - from.y)});
    const RoomPlace one_now = room_place(ONE);
    const RoomPlace three_now = room_place(THREE);
    cli_check((one_now.x == (one.x + 3)) && (one_now.y == (one.y + 2)) && (three_now.x == (three.x + 3)) &&
                  (three_now.y == (three.y + 2)),
              "a drag in a play moves each top in the world");
    cli_check(view_is(s_game), "and the text stays");
    const RoomPlace two = room_place(TWO);
    cli_check((two.x == s_places[TWO].x) && (two.y == s_places[TWO].y), "an instance out of the selection stays too");
    // the frame of the Scene stays as it is, and the gizmo goes with the drag
    const R2dSceneGizmo moved = gizmo_read();
    const WorkCfg press = frame_event(moved.x, moved.y);
    const WorkCfg away = frame_event(moved.x + (to.x - from.x), moved.y);
    (void)window_work.press(&press);
    (void)window_work.moved(&away);
    const RoomPlace one_away = room_place(ONE);
    (void)window_work.moved(&press);
    window_work.released(&press);
    (void)editor_stepped();
    const RoomPlace one_back = room_place(ONE);
    const RoomPlace three_back = room_place(THREE);
    cli_check((one_away.x == (one_now.x + 3)) && (one_back.x == one_now.x) && (three_back.x == three_now.x),
              "a drag back to its start gives each place in the world back");
    EMBED_CALL(r2d_game_play.played, R2dGameEditorCfg, .key = s_check.key);
    (void)editor_stepped();
    lines_replaced(LINE_FIRST + 4u, LINE_FIRST + 5u, "instance crate 32765 4 name three\n");
    EMBED_CALL(r2d_game_play.played, R2dGameEditorCfg, .key = s_check.key);
    (void)editor_stepped();
    const RoomPlace near_most = room_place(ONE);
    const R2dSceneGizmo last = gizmo_read();
    frame_dragged((const int[]){last.x, last.y}, (const int[]){last.x + (to.x - from.x), last.y});
    const RoomPlace kept = room_place(ONE);
    cli_check((kept.x == near_most.x) && (kept.y == near_most.y) && (room_place(THREE).x == 32765),
              "a drag that takes one top past the largest place moves none of them");
    EMBED_CALL(r2d_game_play.played, R2dGameEditorCfg, .key = s_check.key);
    (void)editor_stepped();
    undone();
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    if (!picks_begun("game_tool_group"))
    {
        return cli_on_check();
    }
    move_checked();
    nested_checked();
    turn_checked();
    scale_checked();
    rect_checked();
    grid_checked();
    play_checked();
    EMBED_CALL(r2d_game_editor.closed, R2dGameEditorCfg, .key = s_check.key);
    return cli_on_check();
}
