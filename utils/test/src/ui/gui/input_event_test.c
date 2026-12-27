// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// input_event_test.c: the check of the inputs. Each input carries the members of its type and leaves the rest zero.
// The table gives an input to the function of its type and to no other function
#include "../../../../../includes/window/input_event.h"
#include "../cli/cli_check.h"

// the input each function last took, by the function
static const Input *s_pressed;
static const Input *s_moved;
static struct WindowWindow *s_window_transferred;

static void transferred_pressed(const InputHandlerCfg *args)
{
    s_window_transferred = args->window;
    s_pressed = args->input;
}

static void transferred_moved(const InputHandlerCfg *args)
{
    s_window_transferred = args->window;
    s_moved = args->input;
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    const Input *const down = DOWN_INPUT(7, 9, MOD_SHIFT);
    cli_check((down->type == INPUT_DOWN) && (down->x == 7) && (down->y == 9) && (down->mods == MOD_SHIFT),
              "a press carries its place and its modifiers");
    cli_check((down->button == 0u) && (down->name == EMBED_NULL) && (down->text == EMBED_NULL) && (down->size == 0ULL),
              "and the rest of it is zero");
    const Input *const moved = MOVED_INPUT(3, 4);
    cli_check((moved->type == INPUT_MOVED) && (moved->x == 3) && (moved->y == 4),
              "the pointer moved carries its place");
    const Input *const up = UP_INPUT(5, 6);
    cli_check((up->type == INPUT_UP) && (up->x == 5) && (up->y == 6), "a release carries its place");
    cli_check(LEFT_INPUT()->type == INPUT_LEFT, "the pointer gone carries its type");
    const Input *const wheel = WHEEL_INPUT(1, 2, -3, -40, 0);
    cli_check((wheel->type == INPUT_WHEEL) && (wheel->x == 1) && (wheel->y == 2) && (wheel->rows == -3),
              "the wheel carries its place and its rows");
    cli_check((wheel->wheel_down == -40) && (wheel->wheel_across == 0),
              "the wheel carries its turn in units, a part of a notch retained");
    const Input *const key = KEY_INPUT("Mod+Left");
    cli_check((key->type == INPUT_KEY) && (key->name != EMBED_NULL) && (key->name[0] == 'M'), "a key carries its name");
    const Input *const pressed = KEY_PRESSED_INPUT("Left", MOD_SHIFT, 1u);
    cli_check((pressed->type == INPUT_KEY_PRESSED) && (pressed->name[0] == 'L') && (pressed->mods == MOD_SHIFT) &&
                  (pressed->repeat == 1u),
              "a key pressed carries its bare name, its modifiers and its repeat");
    const Input *const released = KEY_RELEASED_INPUT("Alt", MOD_ALT);
    cli_check((released->type == INPUT_KEY_RELEASED) && (released->name[0] == 'A') && (released->repeat == 0u),
              "a key let go carries its bare name and no repeat");
    const Input *const text = TEXT_INPUT("ab", 2ULL);
    cli_check((text->type == INPUT_TEXT) && (text->size == 2ULL) && (text->text[1] == 'b'),
              "text typed carries its bytes");

    // the table passes each type to the function it names, and a type it names none for goes nowhere
    InputHandlers handlers = {{EMBED_NULL}};
    handlers.by_type[INPUT_DOWN] = transferred_pressed;
    handlers.by_type[INPUT_MOVED] = transferred_moved;
    struct WindowWindow *const window = (struct WindowWindow *)&handlers;
    EMBED_CALL(input_event.handle, InputEventCfg, .handlers = &handlers, .window = window, .input = down);
    cli_check((s_pressed == down) && (s_moved == EMBED_NULL) && (s_window_transferred == window),
              "a press reaches the function its table names, with the window");
    EMBED_CALL(input_event.handle, InputEventCfg, .handlers = &handlers, .window = window, .input = moved);
    cli_check((s_moved == moved) && (s_pressed == down), "the pointer moved reaches its own");
    s_pressed = EMBED_NULL;
    s_moved = EMBED_NULL;
    EMBED_CALL(input_event.handle, InputEventCfg, .handlers = &handlers, .window = window, .input = key);
    cli_check((s_pressed == EMBED_NULL) && (s_moved == EMBED_NULL), "a type the table does not answer goes nowhere");
    EMBED_CALL(input_event.handle, InputEventCfg, .handlers = &handlers, .window = window,
               .input = &(Input){.type = INPUT_TYPES});
    EMBED_CALL(input_event.handle, InputEventCfg, .handlers = &handlers, .window = window,
               .input = &(Input){.type = 0xffffffffu});
    cli_check((s_pressed == EMBED_NULL) && (s_moved == EMBED_NULL), "and a type no table knows goes nowhere");
    return cli_on_check();
}
