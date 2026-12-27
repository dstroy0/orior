// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_commands.c: a command that the window runs, by its name, for a pane or from the command line, and the pointer
// that one drives (window_commands.h)
#include "window_commands.h"
#include "gui_preferences.h"
#include "gui_work.h"
#include "window_control_places.h"
#include "window_item_states.h"
#include "window_keys.h"
#include "window_own.h"
#include "window_results.h"

// The window's own pointer, or a hand, driven as the CLI read it off the words of the `pointer` command. A name gives
// the hand of that name, made where there is none. Each input goes on the queue that the view's thread takes as the
// system's own.
//
// 1, or 0 where no hand is free for a new name, the window has no such control, or the queue cannot take each input
static int window_pointer_drive(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    const PointerDrive *const pointed = args->pointed;
    const unsigned int hand = (pointed->hand != EMBED_NULL)
                                  ? EMBED_CALL(window_hands.named, WindowHandsCfg, .name = pointed->hand, .make = 1)
                                  : 0u;
    if ((pointed->hand != EMBED_NULL) && (hand == 0u))
    {
        return 0;
    }
    EMBED_CALL(window_hands.verb, WindowHandsCfg, .hand = hand, .pointed = pointed);
    if (pointed->verb == POINTER_DRIVE_OFF)
    {
        EMBED_CALL(gui_redraw.owe_where, GuiRedrawCfg, .on = (hand != 0u));
        return 1;
    }
    Rect rect = {0, 0, 0, 0};
    if ((pointed->verb == POINTER_DRIVE_TO) &&
        !EMBED_CALL(window_control_rect, GuiWindowCtx, .window_read = window, .key = pointed->type,
                    .name = pointed->name, .rect_out = &rect))
    {
        return 0;
    }
    // a glide owes a frame for its first step
    EMBED_CALL(gui_redraw.owe_where, GuiRedrawCfg,
               .on = ((pointed->verb == POINTER_DRIVE_TO) && (pointed->speed != 0u)));
    return EMBED_CALL(window_hands.drive, WindowHandsCfg, .hand = hand, .pointed = pointed, .x = window->pointer.x,
                      .y = window->pointer.y, .to_x = rect.x + (rect.width / 2), .to_y = rect.y + (rect.height / 2));
}

// The command `name` run by the CLI with its `count` `words`, whoever asked for it. The window then draws what the
// command left. The catalog's `item` comes where a person chose a row or pressed the keys of one, and EMBED_NULL where
// the command comes by its name alone. 1, or 0 where the CLI refused it or has no such command
int window_command_run(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    int ran = 0;
    cli_cursor_commands_compares(EMBED_CALL(window_work_compares, GuiWindowCtx, .at = 0u));
    cli_compare_commands_row(gui_work.view()->scroll);
    const int known =
        EMBED_CALL(cli_view_commands.command, CliViewCommandsCfg, .name = args->name, .words = args->words,
                   .count = args->count, .root = command_line_root(), .now_ms = clock_milliseconds(), .ran_out = &ran,
                   .item = args->item, .console = (args->item != EMBED_NULL) && args->item->console);
    const int keyed = cli_item_commands_key_taken() != EMBED_NULL;
    const int terminal = cli_item_commands_terminal_taken();
    const PointerDrive *const pointed = cli_door_commands_pointer_taken();
    const CliDoorAsk *const asked = cli_door_commands_ask_taken();
    if (pointed != EMBED_NULL)
    {
        // Each input that the pointer drives owes the frame that its handler finds, and the command owes none
        ran = EMBED_CALL(window_pointer_drive, GuiWindowCtx, .window_read = window, .pointed = pointed);
    }
    else if (known)
    {
        EMBED_CALL(window_view_result_shown, GuiWindowCtx, .window_read = window);
    }
    if (asked != EMBED_NULL)
    {
        // The dialog is modal over the window that has the focus. The door waits until a person answers, and the
        // answer is the label of the button
        const unsigned int owner = (gui_preferences_record.state()->preferences.displayed &&
                                    gui_preferences_record.state()->preferences.focused)
                                       ? VIEW_PREFERENCES
                                       : VIEW_MAIN;
        ran = EMBED_CALL(gui_window_dialog_asking.ask, GuiWindowDialogAskCfg, .owner = owner, .title = asked->title,
                         .body = asked->body, .labels = asked->labels, .count = asked->count, .preferred = 0u,
                         .held = 1, .error = asked->error)
                  ? REACH_HOLD
                  : 0;
    }
    if (terminal)
    {
        EMBED_CALL(window_own_terminal, GuiWindowCtx);
    }
    if (keyed)
    {
        // a command of the editor goes to the part with the keys, as a key of its name
        EMBED_CALL(window_key_take, GuiWindowCtx, .window_read = window, .name = args->name, .on = 0, .keyed = 1);
    }
    // The command's telemetry line to the error stream: `command <chain> <part> <outcome>`. The part is where it got
    // to: the window, its keys, the view by its name, a terminal tab, or none. The outcome is ran, refused where the
    // CLI refused it, passed where its keys go on down their own path, or none
    if (cli_door_commands_telemetry())
    {
        const char *const met = keyed ? "view" : (terminal ? "terminal" : "window");
        const char *const outcome = known ? (ran ? "ran" : "refused") : (args->keyed ? "passed" : "none");
        char text[ERR_MSG_MAX_LEN];
        VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
        mmgr_line_put(&line, "command ");
        mmgr_line_put(&line, args->name);
        mmgr_line_ch(&line, ' ');
        mmgr_line_put(&line, known ? met : (args->keyed ? "keys" : "none"));
        mmgr_line_ch(&line, ' ');
        mmgr_line_put(&line, outcome);
        mmgr_line_ch(&line, '\n');
        EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 1, .text = text,
                   .length = mmgr_line_finish(&line));
    }
    return ran;
}

// A command the command line asks for, through the interface or as the window started. A path's file opens, or a
// command of the menus, the window's or the view's runs. Returns 1, 0 where its part refused it, and REACH_NONE
// where it is none of them
int window_command_named(const char *command, const char *const *words, unsigned int count)
{
    const WindowWindow *const window = window_own_read();
    if (window == EMBED_NULL)
    {
        return 0;
    }
    CommandLineItem item;
    const int keyed = menus_named(&(MenusCfg){.name = command, .item = &item});
    // a command under a group of its own, as Preferences' rows run it, has its chain joined by dots
    CommandLineItem chained;
    const int known = keyed || chain_item(&(CommandsMenuCfg){.word_text = command, .item = &chained});
    // the window refuses a command of the menus it runs no part for, and the interface answers that it is none of the
    // window's
    if (!known)
    {
        return REACH_NONE;
    }
    return EMBED_CALL(window_command_run, GuiWindowCtx, .window_read = window, .name = command, .words = words,
                      .count = count);
}

// a command of the command line run, with each notice that it posts shown at once as its answer
int window_command_asked(const char *command, const char *const *words, unsigned int count)
{
    notices_command();
    cli_door_commands_came(&(CliViewCommandsCfg){.name = command, .words = words, .count = count});
    const int ran = window_command_named(command, words, count);
    cli_door_commands_went();
    notices_commanded();
    return ran;
}

// the command `name` of the menus run for a pane with its `count` `words`: 1 where it ran
int window_pane_command(void *context, const char *name, const char *const *words, unsigned int count)
{
    (void)context;
    return EMBED_CALL(window_command_run, GuiWindowCtx, .window_read = window_own_read(), .name = name, .words = words,
                      .count = count) == 1;
}

// The bar's tool `at` pressed. Notifications presses the notice the status bar shows, as the page's bell opened the
// notices. Every other tool runs the command of its name, as the menus run theirs. The window refuses a command it has
// no part for, as it refuses any
void window_bar_tool_pressed(const GuiWindowCtx *args)
{
    const TopMenuTool *const tool = window_own_top_tool(args->at);
    if (tool == EMBED_NULL)
    {
        return;
    }
    if (args->at == TOP_MENU_TOOL_NOTIFICATIONS)
    {
        notices_press(&(NoticesCfg){.part = NOTICES_PRESS_NOTICE});
        gui_redraw.owe();
        return;
    }
    (void)window_command_named(tool->name, EMBED_NULL, 0u);
}
