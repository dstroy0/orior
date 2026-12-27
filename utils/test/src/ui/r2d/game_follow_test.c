// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_follow_test.c: Frame Selected and Lock View to Selected over the selection. The camera of the Scene stands at
// the middle of the box round the selected instances. It follows them through the changes of the text
#include "../../../../../ui/r2d/game/game_camera.h"
#include "../../../../../ui/r2d/game/game_editor.h"
#include "game_picks_check.h"
#include "game_pool_check.h"

// what the editor shows, after a look of the camera
static R2dGameEditorShown shown_read(void)
{
    R2dGameEditorShown shown;
    const WorkCfg work = {.frame = &s_check.frame, .rect = s_check.frame.editor};
    (void)gameview_laid(&work, &shown);
    return shown;
}

// 1 where the middle of the Scene is the place `x`, `y` of the room
static int middle_is(long long x, long long y)
{
    long long place[2] = {0LL, 0LL};
    (void)shown_read();
    return game_camera_middle(&(GameCameraCfg){.x_out = &place[0], .y_out = &place[1]}) && (place[0] == x) &&
           (place[1] == y);
}

// the command `name` of the camera
static void commanded(const char *name)
{
    cli_check(EMBED_CALL(r2d_game_camera.commanded, R2dGameEditorCfg, .name = name) == 1, name);
}

// the box round the selection. The box of a crate goes 4 pixels to each side of its place
static void framed_checked(void)
{
    group_picked(BIT(ONE) | BIT(THREE), ONE);
    commanded(GAME_CAMERA_FRAME);
    cli_check(middle_is(12LL, 8LL), "the camera stands at the middle of the two boxes");
    lines_replaced(LINE_FIRST + 4u, LINE_FIRST + 5u, "instance crate 200 4 name three\n");
    commanded(GAME_CAMERA_FRAME);
    const R2dGameEditorShown shown = shown_read();
    cli_check(middle_is(104LL, 8LL) && (2u * 200u * shown.scale <= shown.width) &&
                  (2u * 200u * (shown.scale + 1u) > shown.width),
              "the zoom is the largest one that shows the box in half of the Scene");
    undone();
    lines_replaced(LINE_FIRST + 4u, LINE_FIRST + 5u, "instance crate 16 28 name three\n");
    commanded(GAME_CAMERA_FRAME);
    cli_check(middle_is(12LL, 20LL), "the first line can have the top side of the box");
    undone();
    lines_replaced(LINE_FIRST + 4u, LINE_FIRST + 5u, "instance crate 200 4 name three\n");
    lines_replaced(LINE_FIRST, LINE_FIRST + 1u, "instance crate 8 12 name one active_self false\n");
    commanded(GAME_CAMERA_FRAME);
    cli_check(middle_is(104LL, 8LL), "an instance that is not active has its part in the box");
    undone();
    undone();
    row_pressed(ROW_ROOM, 0u);
    commanded(GAME_CAMERA_FRAME);
    cli_check(middle_is(16LL, 12LL), "the row of the room has the box of the room");
    row_pressed(ROW_GLOW, 0u);
    commanded(GAME_CAMERA_FRAME);
    cli_check(middle_is(16LL, 20LL), "the light of an instance has the box of that instance");
}

// the lock over two instances, through a move, another selection, and lines that come and go
static void locked_checked(void)
{
    group_picked(BIT(ONE) | BIT(THREE), ONE);
    commanded(GAME_CAMERA_LOCK);
    cli_check(middle_is(12LL, 8LL), "Lock View puts the camera there too");
    lines_replaced(LINE_FIRST, LINE_FIRST + 1u, "instance crate 8 20 name one\n");
    cli_check(middle_is(12LL, 12LL), "the camera follows the middle of the two");
    row_pressed(ROW_OF(TWO), 0u);
    cli_check(middle_is(12LL, 12LL), "another selection does not move the camera");
    lines_replaced(LINE_FIRST, LINE_FIRST + 1u, "instance crate 8 28 name other\n");
    cli_check(middle_is(12LL, 16LL), "the camera follows an instance through a new name");
    undone();
    cli_check(middle_is(12LL, 12LL), "and through the undo of it");
    lines_replaced(LINE_FIRST, LINE_FIRST, "instance crate 100 100 name first\n");
    cli_check(middle_is(12LL, 12LL), "a new line over them does not change what the camera follows");
    lines_replaced(LINE_FIRST + 5u, LINE_FIRST + 6u, "instance crate 16 12 name three\n");
    cli_check(middle_is(12LL, 16LL), "and the camera goes on after them");
    lines_replaced(LINE_FIRST + 1u, LINE_FIRST + 2u, "");
    cli_check(middle_is(16LL, 12LL), "with one of them out of the text, the camera follows the other one");
    lines_replaced(LINE_FIRST + 4u, LINE_FIRST + 5u, "");
    cli_check(middle_is(16LL, 12LL), "with none left, the camera stays");
    undone();
    undone();
    undone();
    undone();
    undone();
    cli_check(view_is(s_game), "the undo gives the game of the check back");
    commanded(GAME_CAMERA_LOCK);
    group_picked(BIT(TWO) | BIT(THREE), THREE);
    commanded(GAME_CAMERA_LOCK);
    cli_check(middle_is(20LL, 8LL), "the next lock follows the instances of its own selection");
    commanded(GAME_CAMERA_LOCK);
    lines_replaced(LINE_FIRST + 4u, LINE_FIRST + 5u, "instance crate 16 12 name three\n");
    cli_check(middle_is(20LL, 8LL), "the same command ends the lock");
    undone();
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    if (!picks_begun("game_follow"))
    {
        return cli_on_check();
    }
    framed_checked();
    locked_checked();
    EMBED_CALL(r2d_game_editor.closed, R2dGameEditorCfg, .key = s_check.key);
    return cli_on_check();
}
