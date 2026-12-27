// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_keys.c: the keys and the typed text of the window, and the focus that comes and goes (window_keys.h)
#include "window_keys.h"
#include "gui_frames.h"
#include "gui_preferences.h"
#include "gui_work.h"
#include "window_commands.h"
#include "window_file_opens.h"
#include "window_frame.h"
#include "window_menu_choices.h"
#include "window_own.h"
#include "window_view_frames.h"
#include "window_view_inputs.h"
#include "wordmark.h"

// The keys that the input of the fonts takes while it composes, by name in the order of their bytes. Then the kind
// of each (font_input.h)
#define WINDOW_INPUT_KEYS 9u
static const char *const s_input_key_names[WINDOW_INPUT_KEYS] = {"Backspace", "Down",   "Enter", "Escape", "Left",
                                                                 "PageDown",  "PageUp", "Right", "Up"};
static const unsigned int s_input_key_kinds[WINDOW_INPUT_KEYS] = {
    FONT_INPUT_BACK,      FONT_INPUT_DOWN,    FONT_INPUT_ENTER, FONT_INPUT_ESCAPE, FONT_INPUT_LEFT,
    FONT_INPUT_PAGE_DOWN, FONT_INPUT_PAGE_UP, FONT_INPUT_RIGHT, FONT_INPUT_UP};

// The key `name` given to the input of the fonts that is on, by a binary search of the names. 1 where the input takes
// it, and the window draws again
static int window_input_keyed(const GuiWindowCtx *args)
{
    unsigned int low = 0u;
    unsigned int high = WINDOW_INPUT_KEYS;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int order = EMBED_CALL(text_size_one.order, TextSizeOneCfg, .one = s_input_key_names[middle],
                                     .other_pointer = args->name);
        if (order == 0)
        {
            const unsigned int answer =
                EMBED_CALL(plugins_font.input_key, PluginsFontCfg, .kind = s_input_key_kinds[middle]);
            EMBED_CALL(gui_redraw.owe_where, GuiRedrawCfg, .on = (answer != 0u));
            return (answer & FONT_INPUT_TAKEN) != 0u;
        }
        if (order < 0)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    return 0;
}

// The text `name`, `row` bytes, given to the input of the fonts that is on. A space and a printable byte of ASCII go to
// it, one key at a time. 1 where the input takes it, and the window draws again
static int window_input_typed(const GuiWindowCtx *args)
{
    const char byte = args->name[0];
    if ((args->row != 1ULL) || (byte < ' ') || (byte > '~'))
    {
        return 0;
    }
    const unsigned int answer = EMBED_CALL(plugins_font.input_key, PluginsFontCfg,
                                           .kind = (byte == ' ') ? FONT_INPUT_SPACE : FONT_INPUT_TYPED, .byte = byte);
    EMBED_CALL(gui_redraw.owe_where, GuiRedrawCfg, .on = (answer != 0u));
    return (answer & FONT_INPUT_TAKEN) != 0u;
}

// The catalog's item of the keys `name` runs its command, where these keys are not the ones a command passed on, as
// `keyed` says. A person pressed the keys, and a command that needs its words asks for them. 1 where the window ran
// the command. A command with no branch in the window gives 0, and its keys go on
static int window_keyed_run(const GuiWindowCtx *args)
{
    CommandLineItem item;
    if (args->keyed || !menus_keyed(&(MenusCfg){.name = args->name, .item = &item}))
    {
        return 0;
    }
    EMBED_CALL(cli_view_commands.person, CliViewCommandsCfg, .on = 1);
    const int ran = EMBED_CALL(window_command_run, GuiWindowCtx, .window_read = window_own_read(), .name = item.command,
                               .item = &item, .keyed = 1);
    EMBED_CALL(cli_view_commands.person, CliViewCommandsCfg, .on = 0);
    return ran != 0;
}

// The key `name` taken, `on` where the name's pane is and no view takes it. The menu key and Shift+F10 open the
// terminal's menu at its key field while the panel takes the keys. They open the view's menu under the caret while the
// editor has them. The panel takes the keys ahead of the window while no menu is open. Then the menus' keys, a
// command's own, a tool's, the panels' and else the view's
void window_key_take(const GuiWindowCtx *args)
{
    const GuiRename *const symbol_box = EMBED_CALL(gui_rename.state, GuiRenameCfg, .box = GUI_RENAME_SYMBOL);
    const GuiRename *const remote_box = EMBED_CALL(gui_rename.state, GuiRenameCfg, .box = GUI_RENAME_REMOTE);
    const GuiRename *const words_box = EMBED_CALL(gui_rename.state, GuiRenameCfg, .box = GUI_RENAME_WORDS);
    const WindowWindow *const window = args->window_read;
    const char *const name = args->name;
    // The quick open takes every key while it is open, and the keys of its commands open it. A choice opens its file
    // or runs its command
    CliQuickChoice choice = {CLI_QUICK_CHOSE_NONE, "", {0ULL, 0ULL}, 0, "", ""};
    if (!symbol_box->open && !remote_box->open && !words_box->open &&
        EMBED_CALL(gui_quick.key, GuiQuickCfg, .frame = &window->frame, .name = name, .root = command_line_root(),
                   .key = gui_frames.displayed_key(), .now_ms = clock_milliseconds(), .choice_out = &choice))
    {
        EMBED_CALL(window_quick_chosen, GuiWindowCtx, .window_read = window, .choice = &choice);
        gui_redraw.owe();
        return;
    }
    // the rename box takes every key while it is open
    if (symbol_box->open)
    {
        const unsigned int answer = EMBED_CALL(gui_rename.key, GuiRenameCfg, .box = GUI_RENAME_SYMBOL, .name = name);
        if (answer == GUI_RENAME_ACCEPTS)
        {
            EMBED_CALL(window_rename_accepted, GuiWindowCtx, .window_read = window_own_read());
        }
        else if (answer == GUI_RENAME_CLOSES)
        {
            EMBED_CALL(gui_rename.close, GuiRenameCfg, .box = GUI_RENAME_SYMBOL);
        }
        gui_redraw.owe();
        return;
    }
    // The box of a command's words takes every key while it is open. Enter closes it and runs the command with the
    // words typed. The command can open the box again, and for that reason the box closes first
    if (words_box->open)
    {
        const unsigned int answer = EMBED_CALL(gui_rename.key, GuiRenameCfg, .box = GUI_RENAME_WORDS, .name = name);
        if ((answer == GUI_RENAME_ACCEPTS) || (answer == GUI_RENAME_CLOSES))
        {
            // the words that the command had, then the words typed after a space
            char typed[2u * NAME_MAX_LEN];
            char command[LABEL_MAX_LEN];
            VerbaLinea typed_line = {typed, EMBED_SIZEOF(typed), 0ULL};
            const CliViewQuestion *const question = cli_view_commands_question();
            if (question->given[0] != '\0')
            {
                mmgr_line_put(&typed_line, question->given);
                mmgr_line_ch(&typed_line, ' ');
            }
            mmgr_line_put(&typed_line, words_box->text);
            (void)mmgr_line_finish(&typed_line);
            memor.cpy(&(MemoriaCfg){.dst = command, .src = question->command, .bytes = EMBED_SIZEOF(command)});
            // the pattern the box opened with, still whole, is no words the reader typed
            const int typed_some = !words_box->selected;
            EMBED_CALL(gui_rename.close, GuiRenameCfg, .box = GUI_RENAME_WORDS);
            if ((answer == GUI_RENAME_ACCEPTS) && typed_some)
            {
                char copied[PATH_MAX_LEN];
                const char *words[GUI_WINDOW_WORDS];
                const unsigned int count = EMBED_CALL(window_words_split, GuiWindowCtx, .name = typed,
                                                      .value_out = copied, .words_out = words, .byte = ' ');
                EMBED_CALL(cli_view_commands.person, CliViewCommandsCfg, .on = 1);
                (void)EMBED_CALL(window_command_run, GuiWindowCtx, .window_read = window_own_read(), .name = command,
                                 .words = words, .count = count);
                EMBED_CALL(cli_view_commands.person, CliViewCommandsCfg, .on = 0);
            }
        }
        gui_redraw.owe();
        return;
    }
    // the box of the far tree takes every key while it is open, and Enter opens the tree that it names
    if (remote_box->open)
    {
        const unsigned int answer = EMBED_CALL(gui_rename.key, GuiRenameCfg, .box = GUI_RENAME_REMOTE, .name = name);
        if (answer == GUI_RENAME_ACCEPTS)
        {
            (void)EMBED_CALL(cli_project_commands.remote, CliProjectCfg, .address = remote_box->text);
        }
        if ((answer == GUI_RENAME_ACCEPTS) || (answer == GUI_RENAME_CLOSES))
        {
            EMBED_CALL(gui_rename.close, GuiRenameCfg, .box = GUI_RENAME_REMOTE);
        }
        gui_redraw.owe();
        return;
    }
    // The first stroke of a chord waits for the next, as Ctrl+K of Ctrl+K V. The next stroke joins it after a space,
    // and the two go on as one key. A chord that names no command does nothing. The last stroke types text only with no
    // Ctrl and no Alt down. Only then does the window drop the text that comes after it
    if ((menus_levels() == 0u) && !args->on && (gui_chord.first()[0] != '\0'))
    {
        char joined[2u * GUI_WINDOW_CHORD];
        const int joins =
            EMBED_CALL(gui_chord.join, GuiChordCfg, .name = name, .joined = joined, .capacity = EMBED_SIZEOF(joined));
        gui_redraw.owe();
        if (joins)
        {
            EMBED_CALL(window_key_take, GuiWindowCtx, .window_read = window, .name = joined, .keyed = args->keyed);
        }
        return;
    }
    // A key's name from the system fits the chord's bytes, and a longer name starts no chord. A tap of the shift key
    // starts no chord: the quick open reads two taps at its own pace, in cli_quick_shift
    if ((menus_levels() == 0u) && !args->on &&
        (cellul.len(&(CatenaFinitaCfg){.src = name, .cap = GUI_WINDOW_CHORD}) < GUI_WINDOW_CHORD) &&
        !EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "Shift") &&
        menus_chord_first(&(MenusCfg){.name = name}))
    {
        EMBED_CALL(gui_chord.wait, GuiChordCfg, .name = name);
        gui_redraw.owe();
        return;
    }
    const int menu_key = (menus_levels() == 0u) && !args->on &&
                         (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "ContextMenu") ||
                          EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "Shift+F10"));
    if (menu_key && terminal_tabs_checked(&(TerminalTabsCfg){.name = "terminal-keys"}))
    {
        menus_own_open(&(MenusCfg){.rows = terminal_tabs_menu(),
                                   .count = TERMINAL_MENU_ROWS,
                                   .place = MENU_PLACE_TERMINAL_KEYS,
                                   .x = 0,
                                   .y = 0});
        EMBED_CALL(window_own_menus_positioned, GuiWindowCtx);
        return;
    }
    if (menu_key && gui_caret.state()->editing && EMBED_CALL(window_editor_menu, GuiWindowCtx, .window_read = window))
    {
        const Rect caret = EMBED_CALL(gui_editor_position.caret_rect, GuiEditorPositionCfg,
                                      .place = window->frame.editor, .scale = window->frame.scale);
        menus_own_open(&(MenusCfg){.rows = EMBED_NULL,
                                   .count = menus_own_count(),
                                   .place = MENU_PLACE_POINT,
                                   .x = caret.x,
                                   .y = caret.y + caret.height});
        EMBED_CALL(window_own_menus_positioned, GuiWindowCtx);
        return;
    }
    // the panel gives a key that the catalog binds to its menu's command back as that command's ID. The window runs it
    // as it runs any command
    const char *terminal_command = EMBED_NULL;
    if ((menus_levels() == 0u) && !args->on &&
        terminal_tabs_key(&(TerminalTabsCfg){.name = name, .command_out = &terminal_command}))
    {
        EMBED_CALL(window_terminal_take, GuiWindowCtx, .window_read = window_own_read());
        return;
    }
    if (terminal_command != EMBED_NULL)
    {
        (void)EMBED_CALL(window_command_run, GuiWindowCtx, .window_read = window_own_read(), .name = terminal_command);
        EMBED_CALL(window_terminal_take, GuiWindowCtx, .window_read = window_own_read());
        return;
    }
    CommandLineItem chosen;
    int chose = 0;
    if (command_line_menus_key(&(MenusCfg){.name = name, .chosen = &chosen, .chose = &chose}))
    {
        EMBED_CALL(window_menu_chosen, GuiWindowCtx, .window_read = window, .on = chose, .item = &chosen);
        return;
    }
    if (args->on)
    {
        return;
    }
    // A notebook over the editor takes its own keys first, as Shift+Enter runs a cell. Then the catalog's item of the
    // keys runs, where the window has a branch for its command. The keys of every other command go to the cell in the
    // edit, as its view undoes, copies and pastes
    const int notebook = gui_work.here()->open == gui_notebook_work_table();
    if (notebook &&
        EMBED_CALL(cli_notebook_edit_key.key, CliNotebookEditKeyCfg, .key = gui_notebook_shown(), .pressed = name))
    {
        gui_redraw.owe();
        return;
    }
    if (notebook &&
        EMBED_CALL(window_keyed_run, GuiWindowCtx, .window_read = window, .name = name, .keyed = args->keyed))
    {
        return;
    }
    // The view over the editor takes its keys, and Escape closes it where the view passes Escape. A view that moved the
    // cursor of the tab's view, or changed its text, has the view taken anew
    const int answer =
        EMBED_CALL(window_work.key, WorkCfg, .work = gui_work.here(), .frame = &window->frame, .name = name);
    if ((answer == (int)WORK_CURSOR) || (answer == (int)WORK_EDITED))
    {
        EMBED_CALL(window_view_take, GuiWindowCtx, .window_read = window_own_read(),
                   .edited = answer == (int)WORK_EDITED);
    }
    if (answer != 0)
    {
        gui_redraw.owe();
        return;
    }
    // the reference peek takes its keys while it is open on the view displayed, ahead of the panes
    {
        GuiPaneOpen open = {EMBED_NULL, {0ULL, 0ULL}, 0, 0};
        const int peeked = EMBED_CALL(gui_reference_peek.key, GuiReferencePeekCfg, .name = name,
                                      .key = gui_frames.displayed_key(), .open_out = &open);
        if (peeked == GUI_REFERENCE_PEEK_OPEN)
        {
            EMBED_CALL(window_file_open, GuiWindowCtx, .window_read = window_own_read(), .name = open.path,
                       .place = &open.place);
        }
        if (peeked != GUI_REFERENCE_PEEK_NONE)
        {
            gui_redraw.owe();
            return;
        }
    }
    // the displayed pane's field, the side's, the foot's, the right's or the Definitions pane's, takes the key while it
    // has the keys
    if (EMBED_CALL(gui_pane.key, GuiPaneCfg,
                   .table = EMBED_CALL(window_pane_table, GuiWindowCtx, .window_read = window),
                   .pane_number = EMBED_CALL(window_pane_number, GuiWindowCtx, .window_read = window), .name = name,
                   .root = command_line_root(), .save_all = window_own_save_all, .command_run = window_pane_command) ||
        EMBED_CALL(
            gui_pane.key, GuiPaneCfg, .table = EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = window),
            .pane_number = EMBED_CALL(window_foot_pane_number, GuiWindowCtx, .window_read = window), .name = name,
            .root = command_line_root(), .save_all = window_own_save_all, .command_run = window_pane_command) ||
        EMBED_CALL(
            gui_pane.key, GuiPaneCfg, .table = EMBED_CALL(window_right_table, GuiWindowCtx, .window_read = window),
            .pane_number = EMBED_CALL(window_right_pane_number, GuiWindowCtx, .window_read = window), .name = name,
            .root = command_line_root(), .save_all = window_own_save_all, .command_run = window_pane_command) ||
        EMBED_CALL(gui_pane.key, GuiPaneCfg,
                   .table = EMBED_CALL(window_definitions_table, GuiWindowCtx, .window_read = window),
                   .pane_number = GUI_PANE_DEFINITIONS, .name = name, .root = command_line_root(),
                   .save_all = window_own_save_all, .command_run = window_pane_command))
    {
        gui_redraw.owe();
        return;
    }
    // the notebook tried the catalog above
    if (!notebook &&
        EMBED_CALL(window_keyed_run, GuiWindowCtx, .window_read = window, .name = name, .keyed = args->keyed))
    {
        return;
    }
    // a retained macro bound to the keys plays once
    const char *const macro = cli_macro_commands_keyed(name);
    if (macro != EMBED_NULL)
    {
        const char *const words[1] = {macro};
        (void)EMBED_CALL(window_command_run, GuiWindowCtx, .window_read = window_own_read(), .name = "macro-play",
                         .words = words, .count = 1u);
        return;
    }
    // the change peek takes Escape while it is, ahead of the panels
    if (EMBED_CALL(gui_change_peek.key, GuiChangePeekCfg, .name = name))
    {
        gui_redraw.owe();
        return;
    }
    if (servers_panels_key(&(ServersPanelsCfg){.name = name}))
    {
        EMBED_CALL(window_panels_take, GuiWindowCtx, .window_read = window);
        gui_redraw.owe();
        EMBED_CALL(window_view_take, GuiWindowCtx, .window_read = window_own_read(), .edited = 1);
        return;
    }
    // the pages of a PDF file have no text for the key to move in, and it moves them
    if (EMBED_CALL(cli_preview_scroll.key, CliPreviewScrollCfg, .name = name))
    {
        EMBED_CALL(window_view_take, GuiWindowCtx, .window_read = window_own_read(), .edited = 0);
        return;
    }
    const ViewInput keyed = {.type = EDITOR_VIEW_KEY, .name = name};
    cli_macro_commands_taken(&keyed);
    EMBED_CALL(window_own_editing, GuiWindowCtx, .on = 1);
    EMBED_CALL(window_view_input, GuiWindowCtx, .window_read = window, .view_input = &keyed, .edited = 1);
}

void window_key(const InputHandlerCfg *args)
{
    const WindowWindow *const window = args->window;
    // a key that comes clears the text of the last key, and this key can end a chord
    gui_chord.key();
    // While a chord's first stroke waits, the system repeats only that stroke as the reader holds it. The chord waits
    // on
    if (args->input->repeat && (gui_chord.first()[0] != '\0'))
    {
        return;
    }
    EMBED_CALL(window_tip_cleared, GuiWindowCtx, .window_read = window);
    notices_key(&(NoticesCfg){.name = args->input->name, .editing = gui_caret.state()->editing});
    // the input of the fonts takes its keys while it composes, before any part of the window
    if (!EMBED_CALL(wordmark_still_table.state, WordmarkStillCfg)->exists &&
        EMBED_CALL(window_input_keyed, GuiWindowCtx, .window_read = window, .name = args->input->name))
    {
        return;
    }
    EMBED_CALL(window_key_take, GuiWindowCtx, .window_read = window, .name = args->input->name,
               .on = EMBED_CALL(wordmark_still_table.state, WordmarkStillCfg)->exists);
}

// The keys gone to another window: the menus open close, and the caret stands still until the keys come back.
void window_blur(const InputHandlerCfg *args)
{
    EMBED_CALL(gui_caret.blurred_set, GuiCaretCfg, .on = 1);
    // a chord's first stroke waits no longer
    gui_chord.clear();
    gui_redraw.owe();
    EMBED_CALL(window_tip_cleared, GuiWindowCtx, .window_read = args->window);
    EMBED_CALL(window_menus_close, GuiWindowCtx, .window_read = args->window);
    // the changed tabs saved as the window loses the focus while auto save is on
    cli_save_commands_left();
    window_own_saved_done();
}

// The focus come to the main window or to Preferences' window: the signal moves to the edge of the one that holds it.
// On the main window, the caret's blink begins again after the input rest.
void window_focus(const InputHandlerCfg *args)
{
    // the reader can change menus.json while the window is in the back
    EMBED_CALL(window_own_reader_menus_read, GuiWindowCtx);
    EMBED_CALL(gui_caret.blurred_set, GuiCaretCfg, .on = 0);
    gui_caret.rest();
    gui_preferences_record.blurred();
    gui_redraw.owe();
}

void window_text(const InputHandlerCfg *args)
{
    const WindowWindow *const window = args->window;
    notices_input();
    // while the name's pane is no view takes the text. The text of the key that ended a chord goes nowhere
    const int dropped = gui_chord.text_dropped();
    if (EMBED_CALL(wordmark_still_table.state, WordmarkStillCfg)->exists || dropped)
    {
        return;
    }
    // The quick open and the rename box take all text while one is open. The box of the far tree and the box of a
    // command's words do too
    if (EMBED_CALL(gui_quick.text, GuiQuickCfg, .text = args->input->text, .length = args->input->size,
                   .now_ms = clock_milliseconds()) ||
        EMBED_CALL(gui_rename.text, GuiRenameCfg, .box = GUI_RENAME_SYMBOL, .text = args->input->text,
                   .length = args->input->size) ||
        EMBED_CALL(gui_rename.text, GuiRenameCfg, .box = GUI_RENAME_REMOTE, .text = args->input->text,
                   .length = args->input->size) ||
        EMBED_CALL(gui_rename.text, GuiRenameCfg, .box = GUI_RENAME_WORDS, .text = args->input->text,
                   .length = args->input->size))
    {
        gui_redraw.owe();
        return;
    }
    if (terminal_tabs_text(&(TerminalTabsCfg){.bytes = args->input->text, .length = args->input->size}))
    {
        EMBED_CALL(window_terminal_take, GuiWindowCtx, .window_read = window_own_read());
        return;
    }
    // The view over the editor takes the text while it is there. A view that moved the cursor of the tab's view, or
    // changed its text, has the view taken anew
    const int answer = EMBED_CALL(window_work.text, WorkCfg, .work = gui_work.here(), .frame = &window->frame,
                                  .text = args->input->text, .length = args->input->size);
    if ((answer == (int)WORK_CURSOR) || (answer == (int)WORK_EDITED))
    {
        EMBED_CALL(window_view_take, GuiWindowCtx, .window_read = window_own_read(),
                   .edited = answer == (int)WORK_EDITED);
    }
    if (answer != 0)
    {
        gui_redraw.owe();
        return;
    }
    // the displayed pane's field, the side's, the foot's, the right's or the Definitions pane's, takes the text while
    // it has the keys
    if (EMBED_CALL(gui_pane.text, GuiPaneCfg,
                   .table = EMBED_CALL(window_pane_table, GuiWindowCtx, .window_read = window),
                   .pane_number = EMBED_CALL(window_pane_number, GuiWindowCtx, .window_read = window),
                   .text = args->input->text, .length = args->input->size, .root = command_line_root()) ||
        EMBED_CALL(gui_pane.text, GuiPaneCfg,
                   .table = EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = window),
                   .pane_number = EMBED_CALL(window_foot_pane_number, GuiWindowCtx, .window_read = window),
                   .text = args->input->text, .length = args->input->size, .root = command_line_root()) ||
        EMBED_CALL(gui_pane.text, GuiPaneCfg,
                   .table = EMBED_CALL(window_right_table, GuiWindowCtx, .window_read = window),
                   .pane_number = EMBED_CALL(window_right_pane_number, GuiWindowCtx, .window_read = window),
                   .text = args->input->text, .length = args->input->size, .root = command_line_root()) ||
        EMBED_CALL(gui_pane.text, GuiPaneCfg,
                   .table = EMBED_CALL(window_definitions_table, GuiWindowCtx, .window_read = window),
                   .pane_number = GUI_PANE_DEFINITIONS, .text = args->input->text, .length = args->input->size,
                   .root = command_line_root()))
    {
        gui_redraw.owe();
        return;
    }
    // the input of the fonts that is on takes the text that goes to the view
    if (EMBED_CALL(window_input_typed, GuiWindowCtx, .window_read = window, .name = args->input->text,
                   .row = args->input->size))
    {
        return;
    }
    const ViewInput typed = {.type = VIEW_TEXT, .text = args->input->text, .length = args->input->size};
    cli_macro_commands_taken(&typed);
    EMBED_CALL(window_own_editing, GuiWindowCtx, .on = 1);
    servers_panels_text(&(ServersPanelsCfg){.text = args->input->text, .length = args->input->size});
    EMBED_CALL(window_view_input, GuiWindowCtx, .window_read = window, .view_input = &typed, .edited = 1);
    EMBED_CALL(window_panels_take, GuiWindowCtx, .window_read = window);
}
