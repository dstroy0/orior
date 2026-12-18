// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gamepad_test.c: the check of the mappings of pads. A line of the gamecontrollerdb of SDL gives its device and the raw
// control of each standard control. A file of lines sorts, and a later line of a device takes the place of an earlier
// one. A find gives the mapping of a device. A raw state goes through a mapping to the standard pad, and a change of
// the pad goes on as inputs
#include "../../../../../includes/platform/platform.h"
#include "../../../../../includes/window/gamepad.h"
#include "../cli/cli_check.h"

// a pad of Xbox 360 on Linux, as the gamecontrollerdb has it, with the d-pad on hat 0 and the triggers on axes 2 and 5
static const char s_xbox[] = "030000005e0400008e02000014010000,Xbox 360 Controller,a:b0,b:b1,back:b6,dpdown:h0.4,"
                             "dpleft:h0.8,dpright:h0.2,dpup:h0.1,guide:b8,leftshoulder:b4,leftstick:b9,lefttrigger:a2,"
                             "leftx:a0,lefty:a1,rightshoulder:b5,rightstick:b10,righttrigger:a5,rightx:a3,righty:a4,"
                             "start:b7,x:b2,y:b3,platform:Linux,";

// A file of three pads. It holds a comment, a pad of Windows that a read on Linux passes by, and the pad above. Then a
// later line of that device, a pad with its axes in halves and inverted, and a blank line
static const char s_file[] =
    "# pads\n"
    "03000000de2800000112000000000000,Steam,a:b0,platform:Windows,\n"
    "030000005e0400008e02000014010000,Xbox old,a:b1,platform:Linux,\n"
    "  03000000790000000600000010010000,Generic,a:b2,-leftx:h0.8,+leftx:h0.2,lefty:a1~,platform:Linux,\r\n"
    "\n"
    "030000005e0400008e02000014010000,Xbox new,a:b0,lefttrigger:+a2,platform:Linux,\n";

// the inputs that a change gave, at most eight
static Input s_inputs[8];
static unsigned int s_inputs_count;

static void gamepad_input_taken(void *context, const Input *input)
{
    (void)context;
    if (s_inputs_count < 8u)
    {
        s_inputs[s_inputs_count] = *input;
        s_inputs_count += 1u;
    }
}

static unsigned int gamepad_line_read(const char *text, GamepadMapping *mapping)
{
    // a line of a check is short, inside an unsigned int
    return EMBED_CALL(gamepad.mapping_read, GamepadCfg, .text = text,
                      .length = (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 1024u),
                      .platform = "Linux", .mapping_out = mapping);
}

static void gamepad_line_checked(void)
{
    GamepadMapping mapping;
    cli_check(gamepad_line_read(s_xbox, &mapping) == GAMEPAD_READ, "a line of the database reads");
    cli_check((mapping.vendor == 0x045eu) && (mapping.product == 0x028eu) && (mapping.version == 0x0114u),
              "its GUID gives the vendor, the product and the version, low byte first");
    cli_check((mapping.buttons[GAMEPAD_SOUTH].kind == GAMEPAD_BUTTON) &&
                  (mapping.buttons[GAMEPAD_SOUTH].index == 0u) &&
                  (mapping.buttons[GAMEPAD_RIGHT_STICK].index == 10u),
              "a button names its raw button");
    cli_check((mapping.buttons[GAMEPAD_LEFT].kind == GAMEPAD_HAT) &&
                  (mapping.buttons[GAMEPAD_LEFT].part == GAMEPAD_HAT_LEFT),
              "a button of the d-pad names a bit of a hat");
    cli_check((mapping.buttons[GAMEPAD_RIGHT_TRIGGER].kind == GAMEPAD_AXIS) &&
                  (mapping.buttons[GAMEPAD_RIGHT_TRIGGER].index == 5u) &&
                  (mapping.axes[GAMEPAD_RIGHT_Y][0].index == 4u) && (mapping.halves[GAMEPAD_RIGHT_Y] == 0u),
              "a trigger and a stick name their raw axes");
    cli_check(gamepad_line_read("030000005e0400008e02000014010000,X,a:b0,platform:Mac OS X,", &mapping) ==
                  GAMEPAD_OTHER,
              "a line of another platform is another platform's");
    cli_check(gamepad_line_read("030000005e0400008e0200001401000,X,a:b0,", &mapping) == GAMEPAD_UNKNOWN,
              "a GUID short of a digit is unknown");
    cli_check(gamepad_line_read("030000005e0400008e02000014010000,X,a:q0,", &mapping) == GAMEPAD_UNKNOWN,
              "a raw control of no kind is unknown");
    cli_check(gamepad_line_read("030000005e0400008e02000014010000,X,a:b64,", &mapping) == GAMEPAD_UNKNOWN,
              "a button past the raw buttons is unknown");
    cli_check(gamepad_line_read("030000005e0400008e02000014010000,X,a:+b0,", &mapping) == GAMEPAD_UNKNOWN,
              "a half of a button is unknown");
    cli_check(gamepad_line_read("030000005e0400008e02000014010000,X,a:b0,misc1:b11,touchpad:b12,", &mapping) ==
                  GAMEPAD_READ,
              "a field that the standard pad has no place for goes by");
}

static void gamepad_file_checked(void)
{
    static GamepadMapping mappings[4];
    unsigned int count = 0u;
    unsigned int line = 0u;
    const unsigned int length = (unsigned int)(sizeof(s_file) - 1u);
    cli_check(EMBED_CALL(gamepad.counted, GamepadCfg, .text = s_file, .length = length) == 4u,
              "the count takes each line that can hold a mapping");
    cli_check(EMBED_CALL(gamepad.read, GamepadCfg, .text = s_file, .length = length, .platform = "Linux",
                         .mappings = mappings, .room = 4u, .count_out = &count, .line_out = &line,
                         .owner = g_view_owner) == GAMEPAD_READ,
              "the file reads");
    cli_check((count == 2u) && (mappings[0].vendor == 0x0079u) && (mappings[1].vendor == 0x045eu),
              "the mappings of Linux sort by vendor, one for each device");
    cli_check(mappings[1].buttons[GAMEPAD_SOUTH].index == 0u, "the later line of a device takes its place");
    const GamepadMapping *const found =
        EMBED_CALL(gamepad.found, GamepadCfg, .mappings_read = mappings, .count = count, .vendor = 0x0079u,
                   .product = 0x0006u, .version = 0x0110u);
    cli_check((found == &mappings[0]) && (found->halves[GAMEPAD_LEFT_X] == 1u) &&
                  (found->axes[GAMEPAD_LEFT_Y][0].inverted == 1u),
              "a find gives the mapping of the device, with halves and an inverted axis");
    cli_check(EMBED_CALL(gamepad.found, GamepadCfg, .mappings_read = mappings, .count = count, .vendor = 0x045eu,
                         .product = 0x028eu, .version = 0x0999u) == NULL,
              "a version that no mapping has finds none, where no mapping is of version 0");
    cli_check(EMBED_CALL(gamepad.found, GamepadCfg, .mappings_read = mappings, .count = count, .vendor = 0x1234u,
                         .product = 0x0001u) == NULL,
              "a device with no mapping finds none");
    cli_check(EMBED_CALL(gamepad.read, GamepadCfg, .text = s_file, .length = length, .platform = "Linux",
                         .mappings = mappings, .room = 1u, .count_out = &count, .line_out = &line,
                         .owner = g_view_owner) == GAMEPAD_FULL_TABLE,
              "a table with no room is full");
    static const char bad[] = "# pads\n\n030000005e0400008e02000014010000,X,a:z,\n";
    cli_check((EMBED_CALL(gamepad.read, GamepadCfg, .text = bad, .length = (unsigned int)(sizeof(bad) - 1u),
                          .platform = "Linux", .mappings = mappings, .room = 4u, .count_out = &count, .line_out = &line,
                          .owner = g_view_owner) == GAMEPAD_UNKNOWN) &&
                  (line == 3u),
              "an unknown line gives its number");
}

static void gamepad_fold_checked(void)
{
    GamepadMapping mapping;
    (void)gamepad_line_read(s_xbox, &mapping);
    GamepadRaw raw = {0};
    raw.buttons = (1ULL << 0u) | (1ULL << 10u);
    raw.hats[0] = GAMEPAD_HAT_UP | GAMEPAD_HAT_LEFT;
    raw.axes[0] = -32768;
    raw.axes[1] = 16384;
    raw.axes[2] = 32767;
    raw.axes[5] = -32768;
    GamepadState state;
    EMBED_CALL(gamepad.mapped, GamepadCfg, .mapping = &mapping, .raw = &raw, .state_out = &state);
    cli_check((state.buttons[GAMEPAD_SOUTH] == GAMEPAD_FULL) && (state.buttons[GAMEPAD_EAST] == 0) &&
                  (state.buttons[GAMEPAD_RIGHT_STICK] == GAMEPAD_FULL),
              "a raw button down is a button full on");
    cli_check((state.buttons[GAMEPAD_UP] == GAMEPAD_FULL) &&
                  (state.buttons[GAMEPAD_LEFT] == GAMEPAD_FULL) && (state.buttons[GAMEPAD_DOWN] == 0),
              "each bit of a hat is a button of the d-pad");
    cli_check((state.buttons[GAMEPAD_LEFT_TRIGGER] == GAMEPAD_FULL) &&
                  (state.buttons[GAMEPAD_RIGHT_TRIGGER] == 0),
              "a trigger runs from 0 at the least of its axis to full at the most");
    cli_check((state.axes[GAMEPAD_LEFT_X] == -GAMEPAD_FULL) && (state.axes[GAMEPAD_LEFT_Y] == 16384),
              "a stick goes as its axis is, inside the full range");

    static const char halves[] = "03000000790000000600000010010000,G,-leftx:h0.8,+leftx:h0.2,lefty:a1~,a:-a3,";
    (void)gamepad_line_read(halves, &mapping);
    raw = (GamepadRaw){0};
    raw.hats[0] = GAMEPAD_HAT_RIGHT;
    raw.axes[1] = 100;
    raw.axes[3] = -32768;
    EMBED_CALL(gamepad.mapped, GamepadCfg, .mapping = &mapping, .raw = &raw, .state_out = &state);
    cli_check((state.axes[GAMEPAD_LEFT_X] == GAMEPAD_FULL) && (state.axes[GAMEPAD_LEFT_Y] == -101),
              "an axis in halves takes each half, and an inverted axis goes the other way");
    cli_check(state.buttons[GAMEPAD_SOUTH] == GAMEPAD_FULL, "a button on the half below of an axis is on");

    GamepadState before = state;
    state.buttons[GAMEPAD_START] = GAMEPAD_FULL;
    state.axes[GAMEPAD_RIGHT_Y] = -5;
    s_inputs_count = 0u;
    EMBED_CALL(gamepad.changed, GamepadCfg, .before = &before, .state = &state, .pad = 3u,
               .each = gamepad_input_taken);
    cli_check((s_inputs_count == 2u) && (s_inputs[0].type == INPUT_PAD_BUTTON) && (s_inputs[0].pad == 3u) &&
                  (s_inputs[0].control == GAMEPAD_START) && (s_inputs[0].value == GAMEPAD_FULL),
              "a button that changed goes on as an input of its pad");
    cli_check((s_inputs[1].type == INPUT_PAD_AXIS) && (s_inputs[1].control == GAMEPAD_RIGHT_Y) &&
                  (s_inputs[1].value == -5),
              "an axis that changed goes on as an input of its pad");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    gamepad_line_checked();
    gamepad_file_checked();
    gamepad_fold_checked();
    return cli_on_check();
}
