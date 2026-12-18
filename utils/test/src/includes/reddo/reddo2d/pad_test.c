// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pad_test.c: the check of the fold of pads. A pad joins with its name. A button is down past its press. The tick
// that it changes in holds its press or its release, and the end of the tick clears both. A stick inside its dead
// zone is at its middle, and past it runs to full along its direction. A pad gone releases each button down
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/pad.h"
#include "../../../ui/cli/cli_check.h"

static Reddo2dPads s_pads;

static void pad_fold(const GuiInput *input)
{
    EMBED_CALL(reddo2d_pad.folded, Reddo2dPadCfg, .pads = &s_pads, .input = input);
}

static void pad_buttons_checked(void)
{
    pad_fold(&(GuiInput){.type = GUI_INPUT_PAD_JOINED, .pad = 2u, .name = "Wireless Controller"});
    cli_check((s_pads.pads[2].joined == 1u) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_pads.pads[2].name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "Wireless Controller"),
              "a pad joins with the name of its device");
    pad_fold(
        &(GuiInput){.type = GUI_INPUT_PAD_BUTTON, .pad = 2u, .control = GUI_GAMEPAD_SOUTH, .value = GUI_GAMEPAD_FULL});
    const Reddo2dPad *const pad = &s_pads.pads[2];
    const embed_u32 south = 1u << GUI_GAMEPAD_SOUTH;
    cli_check((pad->down == south) && (pad->pressed == south) && (pad->released == 0u),
              "a button full on is down, and pressed in its tick");
    EMBED_CALL(reddo2d_pad.ticked, Reddo2dPadCfg, .pads = &s_pads);
    cli_check((pad->down == south) && (pad->pressed == 0u),
              "the end of a tick clears the press, and the button stays down");
    const embed_u32 trigger = 1u << GUI_GAMEPAD_LEFT_TRIGGER;
    pad_fold(&(GuiInput){
        .type = GUI_INPUT_PAD_BUTTON, .pad = 2u, .control = GUI_GAMEPAD_LEFT_TRIGGER, .value = GUI_GAMEPAD_PRESS - 1});
    cli_check(((pad->down & trigger) == 0u) && (pad->buttons[GUI_GAMEPAD_LEFT_TRIGGER] == GUI_GAMEPAD_PRESS - 1),
              "a trigger short of its press holds its value and is not down");
    pad_fold(&(GuiInput){.type = GUI_INPUT_PAD_BUTTON, .pad = 2u, .control = GUI_GAMEPAD_SOUTH, .value = 0});
    pad_fold(
        &(GuiInput){.type = GUI_INPUT_PAD_BUTTON, .pad = 2u, .control = GUI_GAMEPAD_SOUTH, .value = GUI_GAMEPAD_FULL});
    cli_check((pad->down == south) && (pad->pressed == south) && (pad->released == south),
              "a button let go and pressed again in one tick is both, and down at the end");
    EMBED_CALL(reddo2d_pad.ticked, Reddo2dPadCfg, .pads = &s_pads);
    pad_fold(&(GuiInput){.type = GUI_INPUT_PAD_LEFT, .pad = 2u});
    cli_check((pad->joined == 0u) && (pad->down == 0u) && (pad->released == south),
              "a pad gone releases each button down");
    pad_fold(&(GuiInput){.type = GUI_INPUT_PAD_BUTTON, .pad = GUI_GAMEPADS, .control = 0u, .value = GUI_GAMEPAD_FULL});
    pad_fold(&(GuiInput){
        .type = GUI_INPUT_PAD_BUTTON, .pad = 1u, .control = GUI_GAMEPAD_BUTTONS, .value = GUI_GAMEPAD_FULL});
    cli_check((s_pads.pads[1].down == 0u) && (s_pads.pads[1].pressed == 0u),
              "a pad or a button past the standard pad changes nothing");
}

static void pad_sticks_checked(void)
{
    pad_fold(&(GuiInput){.type = GUI_INPUT_PAD_AXIS, .pad = 0u, .control = GUI_GAMEPAD_LEFT_X, .value = 7000});
    const Reddo2dPad *const pad = &s_pads.pads[0];
    cli_check((pad->axes[GUI_GAMEPAD_LEFT_X] == 0) && (pad->axes_given[GUI_GAMEPAD_LEFT_X] == 7000),
              "a stick inside its dead zone is at its middle");
    pad_fold(&(GuiInput){.type = GUI_INPUT_PAD_AXIS, .pad = 0u, .control = GUI_GAMEPAD_LEFT_Y, .value = 7000});
    cli_check((pad->axes[GUI_GAMEPAD_LEFT_X] > 0) && (pad->axes[GUI_GAMEPAD_LEFT_Y] == pad->axes[GUI_GAMEPAD_LEFT_X]),
              "a stick at a slant past the zone moves, though each axis alone is inside it");
    pad_fold(&(GuiInput){.type = GUI_INPUT_PAD_AXIS, .pad = 0u, .control = GUI_GAMEPAD_LEFT_Y, .value = 0});
    pad_fold(
        &(GuiInput){.type = GUI_INPUT_PAD_AXIS, .pad = 0u, .control = GUI_GAMEPAD_LEFT_X, .value = -GUI_GAMEPAD_FULL});
    cli_check((pad->axes[GUI_GAMEPAD_LEFT_X] <= -(GUI_GAMEPAD_FULL - 1)) && (pad->axes[GUI_GAMEPAD_LEFT_Y] == 0),
              "a stick full over is full");
    pad_fold(&(GuiInput){.type = GUI_INPUT_PAD_AXIS, .pad = 0u, .control = GUI_GAMEPAD_RIGHT_X, .value = 16384});
    cli_check((pad->axes[GUI_GAMEPAD_RIGHT_X] > 0) && (pad->axes[GUI_GAMEPAD_RIGHT_X] < 16384) &&
                  (pad->axes[GUI_GAMEPAD_LEFT_X] <= -(GUI_GAMEPAD_FULL - 1)),
              "the right stick runs from the edge of its zone, and leaves the left alone");
    EMBED_CALL(reddo2d_pad.folded, Reddo2dPadCfg, .pads = &s_pads,
               .input =
                   &(GuiInput){.type = GUI_INPUT_PAD_AXIS, .pad = 0u, .control = GUI_GAMEPAD_RIGHT_X, .value = 16384},
               .dead_zone = 20000);
    cli_check(pad->axes[GUI_GAMEPAD_RIGHT_X] == 0, "the dead zone of the game holds a stick inside it at its middle");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)cli_pool_made(CLI_POOL_BYTES);
    pad_buttons_checked();
    pad_sticks_checked();
    return cli_on_check();
}
