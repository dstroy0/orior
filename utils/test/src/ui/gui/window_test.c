// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_test.c: the window's check on a tree of its own. The check starts the window as the view starts it. It drives
// the window as the command line and the system drive it. It opens files and sends commands through the interface. It
// gives keys and text as the system passes them.
//
// A tab shows a change while its view is away from its save point. Save and Save All write the texts to their files
// with their line ends. The close of a changed tab waits for a second. Close All closes the tabs with no change and
// marks the changed tabs. Save and Save All are on only while a text has a change.
//
// A save that cannot write posts its failure, and the tab keeps its change. Reduce Motion shows on while the saved
// setting or the system asks for less motion. The menu key opens the terminal's menu at its key field while the panel
// takes the keys. A right press away closes that menu.
#include "../../../../../includes/base/error_frame/error_note.h"
#include "../../../../../includes/base/system_calls/query_internal.h"
#include "../../../../../includes/develop/editor/document.h"
#include "../../../../../includes/develop/editor/view.h"
#include "../../../../../includes/develop/runner/job_runs.h"
#include "../../../../../includes/develop/servers/servers.h"
#include "../../../../../includes/develop/servers/servers_internal.h"
#include "../../../../../includes/develop/terminal/terminal_tabs.h"
#include "../../../../../includes/program/command_line/command_line.h"
#include "../../../../../includes/program/command_line/reader_menus.h"
#include "../../../../../includes/program/machine/reach.h"
#include "../../../../../includes/program/machine/state.h"
#include "../../../../../includes/text/messages/messages.h"
#include "../../../../../includes/text/text.h"
#include "../../../../../includes/window/controls.h"
#include "../../../../../includes/window/top_menu.h"
#include "../../../../../includes/window/work.h"
#include "../../../../../ui/cli/src/builds/builds.h"
#include "../../../../../ui/cli/src/code/git.h"
#include "../../../../../ui/cli/src/code/references.h"
#include "../../../../../ui/cli/src/code/review_comments.h"
#include "../../../../../ui/cli/src/code/symbols_tree.h"
#include "../../../../../ui/cli/src/command_line/command_job.h"
#include "../../../../../ui/cli/src/command_line/door_commands.h"
#include "../../../../../ui/cli/src/command_line/macro_commands.h"
#include "../../../../../ui/cli/src/command_line/save_commands.h"
#include "../../../../../ui/cli/src/command_line/theme_commands.h"
#include "../../../../../ui/cli/src/comms/sessions.h"
#include "../../../../../ui/cli/src/databases/db.h"
#include "../../../../../ui/cli/src/databases/db_pane.h"
#include "../../../../../ui/cli/src/deploy/containers_pane.h"
#include "../../../../../ui/cli/src/editor/quick.h"
#include "../../../../../ui/cli/src/machine/settings_sync.h"
#include "../../../../../ui/cli/src/machine/trust.h"
#include "../../../../../ui/cli/src/notebooks/notebook_cells.h"
#include "../../../../../ui/cli/src/plugins/templates.h"
#include "../../../../../ui/cli/src/preview/preview.h"
#include "../../../../../ui/cli/src/tests/testing.h"
#include "../../../../../ui/gui/src/dialog_window.h"
#include "../../../../../ui/gui/src/explorer.h"
#include "../../../../../ui/gui/src/floated_raster.h"
#include "../../../../../ui/gui/src/gui_chrome.h"
#include "../../../../../ui/gui/src/gui_given.h"
#include "../../../../../ui/gui/src/gui_palette.h"
#include "../../../../../ui/gui/src/gui_preferences.h"
#include "../../../../../ui/gui/src/gui_questions.h"
#include "../../../../../ui/gui/src/gui_switches.h"
#include "../../../../../ui/gui/src/gui_work.h"
#include "../../../../../ui/gui/src/reader_bar.h"
#include "../../../../../ui/gui/src/reference_peek.h"
#include "../../../../../ui/gui/src/run.h"
#include "../../../../../ui/gui/src/theme_image.h"
#include "../../../../../ui/gui/src/window.h"
#include "../../../../../ui/gui/src/window_floated.h"
#include "../../../../../ui/gui/src/wordmark.h"
#include "../cli/cli_check.h"
#include "embed_types.h"
#include "test_clock.h"

static WindowWindow s_window;
static char s_root[PATH_MAX_LEN];

// The frame the window last built for the view on display, read into the checks' buffer for the check, EMBED_NULL for
// none. It also goes into the window's editor record, which the window empties at the end of each of its calls
static const ViewFrame *editor_frame(void)
{
    char key[NAME_MAX_LEN];
    const int displayed = editor_view_displayed();
    const ViewFrame *const frame =
        ((displayed >= 0) && editor_view_key(&(ViewAtCfg){.at = (unsigned int)displayed, .key_out = key}))
            ? cli_check_frame_last(key)
            : EMBED_NULL;
    EMBED_CALL(gui_editor_set.frame, GuiEditorSetCfg, .frame = frame);
    return frame;
}

// the number of the window's first editor, with the frame the window last built read into it for the check
static unsigned int editor_framed(void)
{
    (void)editor_frame();
    return GUI_EDITOR_FIRST;
}

// A command the check asks of the window through the interface, on a thread of its own, as the command line asks it.
// The record holds the command, its word, EMBED_NULL for none, what the window answered, what the ask came to, and
// whether the answer came.
typedef struct
{
    const char *command;
    const char *const *words;
    unsigned int count;
    ReachAnswer answer;
    int requested;
    embed_atomic_u32 done;
} WindowAsk;

static WindowAsk s_ask;

static void window_woken(void)
{
}

// On the ask's thread: send the command through the interface and wait for its answer.
static void window_ask_run(void *context)
{
    WindowAsk *const ask = (WindowAsk *)context;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    ask->requested =
        EMBED_CALL(reach_menu.request, ReachMenuCfg, .root = command_line_root(), .menu = "", .command = ask->command,
                   .request = ask->words, .count = ask->count, .answer = &ask->answer, .err_msg = &err_msg);
    // an ask that did not reach the window keeps the reason in place of the answer, for the note of the refusal
    if ((ask->requested <= 0) && (mmgr_line_finish(&err_msg) != 0ULL))
    {
        VerbaLinea text = {ask->answer.text, EMBED_SIZEOF(ask->answer.text), 0ULL};
        mmgr_line_put(&text, why);
        (void)mmgr_line_finish(&text);
    }
    EMBED_ATOMIC_STORE(&ask->done, 1u);
}

// The steps since an ask began, and the longest step, the longest tick and the longest time between two steps, in
// milliseconds. The note of an ask with no answer gives them. A long step is a wait in the window, and a long time
// between two steps is a thread that the system did not run
static struct
{
    unsigned long long steps;
    unsigned long long step_ms;
    unsigned long long tick_ms;
    unsigned long long between_ms;
    unsigned long long ended_ms;
} s_stepped;

// A step of this many milliseconds writes a note with the processor time of the process in it. A long step with little
// processor time is a wait on the system, and one with much of it is work of the program
#define STEP_LONG_MS 2000ULL

// the processor time that the process used so far, in milliseconds, 0 where the system does not say
static unsigned long long processor_ms(void)
{
    ProcessMemory measured;
    return EMBED_CALL(pid_internal.process_memory, PidCtx, .pid = process_own(), .memory = &measured)
               ? (measured.processor_us / 1000ULL)
               : 0ULL;
}

// the window stepped once and its tick run, as the view's thread runs them
static void stepped(void)
{
    const unsigned long long processor_from_ms = processor_ms();
    const unsigned long long from_ms = clock_milliseconds();
    EMBED_CALL(gui_window_table.step, GuiWindowCfg, .window = &s_window);
    const unsigned long long stepped_ms = clock_milliseconds();
    EMBED_CALL(gui_window_table.tick, GuiWindowCfg, .window = &s_window);
    const unsigned long long ended_ms = clock_milliseconds();
    const unsigned long long step_ms = stepped_ms - from_ms;
    const unsigned long long tick_ms = ended_ms - stepped_ms;
    const unsigned long long between_ms = (s_stepped.ended_ms != 0ULL) ? (from_ms - s_stepped.ended_ms) : 0ULL;
    s_stepped.steps += 1ULL;
    s_stepped.step_ms = (step_ms > s_stepped.step_ms) ? step_ms : s_stepped.step_ms;
    s_stepped.tick_ms = (tick_ms > s_stepped.tick_ms) ? tick_ms : s_stepped.tick_ms;
    s_stepped.between_ms = (between_ms > s_stepped.between_ms) ? between_ms : s_stepped.between_ms;
    s_stepped.ended_ms = ended_ms;
    if ((ended_ms - from_ms) >= STEP_LONG_MS)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  long step ");
        mmgr_line_decimal(&engine_note.line, step_ms, 1u);
        mmgr_line_put(&engine_note.line, " ms, tick ");
        mmgr_line_decimal(&engine_note.line, tick_ms, 1u);
        mmgr_line_put(&engine_note.line, " ms, processor ");
        mmgr_line_decimal(&engine_note.line, processor_ms() - processor_from_ms, 1u);
        mmgr_line_put(&engine_note.line, " ms\n");
        engine_note_written(&engine_note);
    }
}

// The longest time between two wakes of the thread that waits PULSE_MS at a time while an ask runs. The thread touches
// no part of the window. Thus a long time here is a process that the system did not run, and not a wait of the window
#define PULSE_MS 5ULL
static unsigned long long s_pulse_longest_ms;
static embed_atomic_u32 s_pulse_ended;

static void pulse_run(void *context)
{
    (void)context;
    Wake pause = WAKE_INIT;
    unsigned long long longest_ms = 0ULL;
    unsigned long long last_ms = clock_milliseconds();
    while (EMBED_ATOMIC_LOAD(&s_ask.done) == 0u)
    {
        (void)EMBED_CALL(wake_internal.wake_wait_for, WakeCtx, .wake = &pause, .milliseconds_u64 = PULSE_MS);
        const unsigned long long now_ms = clock_milliseconds();
        longest_ms = ((now_ms - last_ms) > longest_ms) ? (now_ms - last_ms) : longest_ms;
        last_ms = now_ms;
    }
    s_pulse_longest_ms = longest_ms;
    EMBED_ATOMIC_STORE(&s_pulse_ended, 1u);
}

// Ask the command `command` with its `words`, `count` of them, of the window through the interface. Step the window
// until it answers or ten seconds pass. Return 1 if it ran.
static int asked_words(const char *command, const char *const *words, unsigned int count)
{
    s_ask = (WindowAsk){.command = command, .words = words, .count = count};
    memor.set(&(MemoriaCfg){.dst = &s_stepped, .val = 0, .bytes = EMBED_SIZEOF(s_stepped)});
    static Thread s_thread;
    s_thread = (Thread){window_ask_run, &s_ask, PLATFORM_PRIORITY_WORK};
    if (!EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &s_thread))
    {
        return 0;
    }
    static Thread s_pulse;
    s_pulse = (Thread){pulse_run, EMBED_NULL, PLATFORM_PRIORITY_WORK};
    EMBED_ATOMIC_STORE(&s_pulse_ended, 0u);
    s_pulse_longest_ms = 0ULL;
    if (!EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &s_pulse))
    {
        EMBED_ATOMIC_STORE(&s_pulse_ended, 1u);
    }
    Wake pause = WAKE_INIT;
    const unsigned long long last_ms = clock_milliseconds() + 10000ULL;
    while ((EMBED_ATOMIC_LOAD(&s_ask.done) == 0u) && (clock_milliseconds() < last_ms))
    {
        stepped();
        (void)EMBED_CALL(wake_internal.wake_wait_for, WakeCtx, .wake = &pause, .milliseconds_u64 = 1ULL);
    }
    while ((EMBED_ATOMIC_LOAD(&s_ask.done) == 0u) || (EMBED_ATOMIC_LOAD(&s_pulse_ended) == 0u))
    {
        (void)EMBED_CALL(wake_internal.wake_wait_for, WakeCtx, .wake = &pause, .milliseconds_u64 = 1ULL);
    }
    const int ran = (s_ask.requested > 0) && s_ask.answer.done;
    if (!ran)
    {
        // the reason the window gave, beside the check that reads it, and the pool as it is
        const SeriesCellularum *const record = platform_pool_series();
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  ask ");
            mmgr_line_put(&engine_note.line, command);
            mmgr_line_put(&engine_note.line, " refused (");
            mmgr_line_decimal_signed(&engine_note.line, s_ask.requested);
            mmgr_line_put(&engine_note.line, "): ");
            mmgr_line_put(&engine_note.line, s_ask.answer.text);
            mmgr_line_put(&engine_note.line, "; pool end ");
            mmgr_line_decimal(&engine_note.line, (unsigned long long)mmgr_series_cellularum_persistent_end(record), 1u);
            mmgr_line_put(&engine_note.line, " top ");
            mmgr_line_decimal(&engine_note.line, (unsigned long long)mmgr_series_cellularum_temporary_top(record), 1u);
            mmgr_line_put(&engine_note.line, " fragmentation ");
            mmgr_line_decimal(&engine_note.line, (unsigned long long)mmgr_series_cellularum_fragmentation(record), 1u);
            mmgr_line_put(&engine_note.line, "; steps ");
            mmgr_line_decimal(&engine_note.line, s_stepped.steps, 1u);
            mmgr_line_put(&engine_note.line, ", longest step ");
            mmgr_line_decimal(&engine_note.line, s_stepped.step_ms, 1u);
            mmgr_line_put(&engine_note.line, " ms, tick ");
            mmgr_line_decimal(&engine_note.line, s_stepped.tick_ms, 1u);
            mmgr_line_put(&engine_note.line, " ms, between steps ");
            mmgr_line_decimal(&engine_note.line, s_stepped.between_ms, 1u);
            mmgr_line_put(&engine_note.line, " ms, pulse ");
            mmgr_line_decimal(&engine_note.line, s_pulse_longest_ms, 1u);
            mmgr_line_put(&engine_note.line, " ms\n");
            engine_note_written(&engine_note);
        }
    }
    return ran;
}

// the command `command` with its word `word`, EMBED_NULL for none, asked of the window through the interface
static int asked(const char *command, const char *word)
{
    const char *const words[1] = {word};
    return asked_words(command, words, (word != EMBED_NULL) ? 1u : 0u);
}

// The tab displayed checked as the printed tab of `command`, whose command ended. Its screen holds `printed`, what the
// command wrote, and then the end of the command. The check reads `about` as its sentence
static void command_printed_checked(const char *command, const char *printed, const char *about)
{
    const TerminalPanel panel = terminal_tabs_panel();
    char label_text[LABEL_MAX_LEN];
    VerbaLinea label = {label_text, EMBED_SIZEOF(label_text), 0ULL};
    // the tab displayed is a place among the tabs, which an unsigned int counts
    const int ended = (panel.displayed >= 0) &&
                      terminal_tabs_label(&(TerminalTabsCfg){.at = (unsigned int)panel.displayed, .label_out = &label});
    (void)mmgr_line_finish(&label);
    TerminalView view = {0};
    char state[64];
    char screen_text[8192];
    VerbaLinea screen = {screen_text, EMBED_SIZEOF(screen_text), 0ULL};
    const int read = terminal_tabs_view(&(TerminalTabsCfg){.view = 0u, .out = &view}) && (view.key != EMBED_NULL) &&
                     (view.rows != 0u) &&
                     document_lines_read(&(DocumentKeyCfg){.key = view.key,
                                                           .first = view.xterm_line,
                                                           .last = view.xterm_line + view.rows - 1ULL,
                                                           .state = state,
                                                           .capacity = EMBED_SIZEOF(state),
                                                           .out = &screen});
    (void)mmgr_line_finish(&screen);
    cli_check(
        ended &&
            cellul.has(&(CatenaFinitaCfg){
                .src = label_text, .cap = EMBED_SIZEOF(label_text), .other = command, .other_cap = LABEL_MAX_LEN}) &&
            read &&
            cellul.has(&(CatenaFinitaCfg){
                .src = screen_text, .cap = EMBED_SIZEOF(screen_text), .other = printed, .other_cap = 64u}) &&
            cellul.has(&(CatenaFinitaCfg){
                .src = screen_text, .cap = EMBED_SIZEOF(screen_text), .other = "[exited ", .other_cap = 8u}),
        about);
}

// the key `name` pressed as the system passes it on
static void key_pressed(const char *name)
{
    EMBED_CALL(gui_window_input_type.input, GuiWindowInputTypeCfg, .window = &s_window, .input = KEY_INPUT(name));
    stepped();
}

// `text` typed as the system passes it on
static void typed(const char *text)
{
    EMBED_CALL(gui_window_input_type.input, GuiWindowInputTypeCfg, .window = &s_window,
               .input = TEXT_INPUT(text, cellul.len(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES})));
    stepped();
}

// the full path of the tree's file `name` into `path`, sized for PATH_MAX_LEN
static void tree_path(const char *name, char *path)
{
    VerbaLinea line = {path, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, s_root);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, name);
    (void)mmgr_line_finish(&line);
}

// the tree's file `name` written to read `text`
static void file_written(const char *name, const char *text)
{
    char path[PATH_MAX_LEN];
    tree_path(name, path);
    (void)EMBED_CALL(path_bytes_internal.file_append, PathBytesCtx, .path = path, .bytes = text,
                     .size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES}), .fresh = 1);
}

// whether the tree's file `name` reads `required` whole
static int file_reads(const char *name, const char *required)
{
    char path[PATH_MAX_LEN];
    tree_path(name, path);
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = path,
                                                  .size_pointer = &size, .owner = g_checks_owner);
    const int same = (bytes != EMBED_NULL) &&
                     (size == cellul.len(&(CatenaFinitaCfg){.src = required, .cap = POOL_BYTES})) &&
                     (memor.cmp(&(MemoriaCfg){.src = bytes, .other = required, .bytes = size}) == 0);
    g_platform_guard->buf_release((void *)(embed_word)bytes, (g_checks_owner));
    return same;
}

// Open the tree's file `name` as the tab displayed. Return 1 if the window displays it.
// Return whether the tree's file `name` is the tab displayed, after the command `command` asks it open through the
// interface.
static int tab_opened_by(const char *command, const char *name)
{
    char path[PATH_MAX_LEN];
    tree_path(name, path);
    const int opened = asked(command, path);
    const int displayed = editor_view_displayed();
    char displayed_path[PATH_MAX_LEN];
    const int is =
        opened && (displayed >= 0) &&
        view_path_at(&(ViewAtCfg){.at = (unsigned int)displayed, .path_out = displayed_path}) &&
        cellul.eq(&(CatenaFinitaCfg){.src = displayed_path, .cap = POOL_BYTES, .other = name, .other_cap = POOL_BYTES});
    if (!is)
    {
        // The window's notice says why it refused a file.
        char notice_text[PATH_MAX_LEN] = "";
        const char *const notice = notice_displayed(&(NoticesCfg){.text_out = notice_text}) ? notice_text : EMBED_NULL;
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  open ");
            mmgr_line_put(&engine_note.line, name);
            mmgr_line_put(&engine_note.line, ": displayed ");
            mmgr_line_decimal_signed(&engine_note.line, displayed);
            mmgr_line_put(&engine_note.line, ", notice ");
            mmgr_line_put(&engine_note.line, (notice != EMBED_NULL) ? notice : "none");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
    }
    return is;
}

static int tab_opened(const char *name)
{
    return tab_opened_by("file", name);
}

// whether the tab `at` has changes not saved
static int changed(unsigned int at)
{
    char key[NAME_MAX_LEN];
    return editor_view_key(&(ViewAtCfg){.at = at, .key_out = key}) &&
           EMBED_CALL(view_table.modified, ViewCfg, .key = key);
}

// every tab closed, a changed one by the second close it waits on, and the tree's files written afresh
static void tabs_closed(const char *first, const char *first_text, const char *second, const char *second_text)
{
    for (unsigned int asks = 0u; (editor_view_count() != 0u) && (asks < 16u); asks += 1u)
    {
        (void)asked("close-all", EMBED_NULL);
    }
    file_written(first, first_text);
    if (second != EMBED_NULL)
    {
        file_written(second, second_text);
    }
}

// Read the row labeled `label` of the menu titled `title` on the bar into `item`, and close the menus again. Return
// whether a press can choose the row.
static int row_chosen(const char *title, const char *label, CommandLineItem *item)
{
    unsigned int at = 0u;
    while ((at < menu_titles()) && !cellul.eq(&(CatenaFinitaCfg){.src = menu_title_text(&(MenusCfg){
                                                                     .menu = menu_title_menu(&(MenusCfg){.at = at})}),
                                                                 .cap = POOL_BYTES,
                                                                 .other = title,
                                                                 .other_cap = POOL_BYTES}))
    {
        at += 1u;
    }
    menus_bar(&(MenusCfg){.displayed = menu_titles(), .folded = 0});
    menus_title_press(&(MenusCfg){.at = at});
    int chosen = -1;
    for (unsigned int row = 0u; (menus_levels() != 0u) && (row < menus_level_rows(&(MenusCfg){.level = 0})); row += 1u)
    {
        if (menus_row(&(MenusCfg){.level = 0u, .at = row, .item = item}) &&
            cellul.eq(
                &(CatenaFinitaCfg){.src = item->label, .cap = POOL_BYTES, .other = label, .other_cap = POOL_BYTES}))
        {
            chosen = menus_selectable(&(MenusCfg){.level = 0u, .at = row});
            break;
        }
    }
    menus_close(&(MenusCfg){.level = 0u});
    cli_check(chosen != -1, label);
    return chosen == 1;
}

// Choose the row labeled `label` of the menu titled `title` on the bar as a person does. Press the title, then Down
// to the row, then Enter. Return 1 where the row came under Down, else close the menus and return 0.
static int menu_ran(const char *title, const char *label)
{
    unsigned int at = 0u;
    while ((at < menu_titles()) && !cellul.eq(&(CatenaFinitaCfg){.src = menu_title_text(&(MenusCfg){
                                                                     .menu = menu_title_menu(&(MenusCfg){.at = at})}),
                                                                 .cap = POOL_BYTES,
                                                                 .other = title,
                                                                 .other_cap = POOL_BYTES}))
    {
        at += 1u;
    }
    menus_bar(&(MenusCfg){.displayed = menu_titles(), .folded = 0});
    menus_title_press(&(MenusCfg){.at = at});
    for (unsigned int presses = 0u; (menus_levels() != 0u) && (presses <= ITEMS_MAX); presses += 1u)
    {
        const int pointed = menus_level_pointed(&(MenusCfg){.level = 0u});
        CommandLineItem item;
        if ((pointed >= 0) && menus_row(&(MenusCfg){.level = 0u, .at = (unsigned int)pointed, .item = &item}) &&
            cellul.eq(
                &(CatenaFinitaCfg){.src = item.label, .cap = POOL_BYTES, .other = label, .other_cap = POOL_BYTES}))
        {
            key_pressed("Enter");
            return 1;
        }
        key_pressed("Down");
    }
    menus_close(&(MenusCfg){.level = 0u});
    return 0;
}

// whether View's Reduce Motion shows on
static int reduce_motion_on(void)
{
    CommandLineItem item;
    (void)row_chosen("View", "Reduce Motion", &item);
    return menus_checked(&(MenusCfg){.rows = &item});
}

static void saves_checked(void)
{
    tabs_closed("saved.txt", "alpha\nbeta\n", EMBED_NULL, EMBED_NULL);
    cli_check(tab_opened("saved.txt"), "a file opened through the interface is as the tab displayed");
    cli_check(tab_opened_by("open-file", "saved.txt"), "File… with a path opens that file as the tab displayed");
    cli_check(!changed(0u), "a tab opened is the file as it is");
    typed("x");
    cli_check(changed(0u), "a tab typed in is changed");
    key_pressed("Mod+Z");
    cli_check(!changed(0u), "undo back to the text as it opened leaves it unchanged");
    key_pressed("Mod+Y");
    cli_check(changed(0u), "redo changes it again");
    cli_check(asked("save", EMBED_NULL), "Save runs through the interface");
    cli_check(file_reads("saved.txt", "xalpha\nbeta\n"), "Save writes the text to its file");
    cli_check(!changed(0u), "a tab saved is no longer changed");
    key_pressed("Mod+Z");
    cli_check(changed(0u), "the text as it opened is no longer the file's");
    key_pressed("Mod+Y");
    cli_check(!changed(0u), "redo back to the text as saved");

    tabs_closed("crlf.txt", "a\r\nb\r\n", EMBED_NULL, EMBED_NULL);
    cli_check(tab_opened("crlf.txt"), "a file whose lines end in a carriage return opens");
    typed("x");
    (void)asked("save", EMBED_NULL);
    cli_check(file_reads("crlf.txt", "xa\r\nb\r\n"), "it saves with its carriage returns");

    tabs_closed("first.txt", "one\n", "second.txt", "two\n");
    cli_check(tab_opened("first.txt"), "the first file opens");
    typed("x");
    cli_check(tab_opened("second.txt"), "the second file opens");
    typed("y");
    cli_check(asked("save-all", EMBED_NULL), "Save All runs through the interface");
    cli_check(file_reads("first.txt", "xone\n") && file_reads("second.txt", "ytwo\n"),
              "Save All writes every changed tab");
    cli_check(!changed(0u) && !changed(1u), "and neither is changed after");
}

static void closes_checked(void)
{
    tabs_closed("first.txt", "one\n", "second.txt", "two\n");
    (void)tab_opened("first.txt");
    (void)tab_opened("second.txt");
    typed("x");
    (void)asked("close-editor", EMBED_NULL);
    cli_check(editor_view_count() == 2u, "the changed tab is after the first close");
    cli_check(view_closing(&(ViewAtCfg){.at = 1u}), "and its close waits on a second");
    (void)asked("close-editor", EMBED_NULL);
    cli_check(editor_view_count() == 1u, "the second close closes it");
    (void)asked("close-editor", EMBED_NULL);
    cli_check(editor_view_count() == 0u, "the tab with no change closes at once");

    tabs_closed("first.txt", "one\n", "second.txt", "two\n");
    (void)tab_opened("first.txt");
    (void)tab_opened("second.txt");
    typed("x");
    (void)asked("close-all", EMBED_NULL);
    cli_check(editor_view_count() == 1u, "Close All closes the unchanged tabs");
    cli_check(view_closing(&(ViewAtCfg){.at = 0u}), "and marks the changed one");
}

static void save_rows_checked(void)
{
    CommandLineItem item;
    tabs_closed("first.txt", "one\n", "second.txt", "two\n");
    (void)tab_opened("first.txt");
    cli_check(!row_chosen("File", "Save", &item), "Save cannot be chosen while no text is changed");
    cli_check(!row_chosen("File", "Save All", &item), "nor Save All");
    typed("x");
    cli_check(row_chosen("File", "Save", &item), "Save can be chosen while the text displayed is changed");
    cli_check(row_chosen("File", "Save All", &item), "and Save All");
    (void)tab_opened("second.txt");
    cli_check(!row_chosen("File", "Save", &item), "Save cannot be chosen while the tab displayed is not changed");
    cli_check(row_chosen("File", "Save All", &item), "Save All can while another tab is");
}

static void failed_save_checked(void)
{
    tabs_closed("saved.txt", "one\n", EMBED_NULL, EMBED_NULL);
    (void)tab_opened("saved.txt");
    typed("x");
    // A folder stands where the file was, and no file takes its place.
    char path[PATH_MAX_LEN];
    tree_path("saved.txt", path);
    (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = path);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path);
    key_pressed("Mod+S");
    cli_check(changed(0u), "a save that cannot write leaves the tab changed");
    char notice[PATH_MAX_LEN] = "";
    const int noticed = notice_displayed(&(NoticesCfg){.text_out = notice});
    cli_check(noticed && command_line_notice_failed(), "and its failure is displayed");
    cli_check(noticed && cellul.has(&(CatenaFinitaCfg){
                             .src = notice, .cap = POOL_BYTES, .other = "saved.txt", .other_cap = 10u}),
              "naming the file");
    (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = path);
}

// Return the bytes every owner of the cellblock has in use, summed. Put each owner's own bytes into `owners` if given.
// What a closed document gives back comes off these. The sum leaves the comms owner out, because its log records each
// ask the check makes.
static unsigned long long cells_in_use(unsigned long long *owners)
{
    unsigned long long in_use = 0ULL;
    for (embed_word at = 0u; (at < mmgr_owner_table_count) && (at < MMGR_CARCER_OWNERS); at += 1u)
    {
        const int logs_asks =
            cellul.eq(&(CatenaFinitaCfg){.src = mmgr_owner_table[at].name, .other = "comms", .cap = POOL_BYTES});
        const unsigned long long own = logs_asks ? 0ULL : (unsigned long long)mmgr_owner_in_use(&mmgr_owner_table[at]);
        in_use += own;
        if (owners != EMBED_NULL)
        {
            owners[at] = own;
        }
    }
    return in_use;
}

// Step the window until no walker colors a text, or until `milliseconds` pass. Return 1 if no walker colors a text.
// A walk takes the branch's cells as it colors. A measure of the cells waits for the walk's end.
static int walk_rested(unsigned long long milliseconds)
{
    Wake pause = WAKE_INIT;
    const unsigned long long until = clock_milliseconds() + milliseconds;
    while ((document_walkers() != 0u) && (clock_milliseconds() < until))
    {
        stepped();
        (void)EMBED_CALL(wake_internal.wake_wait_for, WakeCtx, .wake = &pause, .milliseconds_u64 = 5ULL);
    }
    return (document_walkers() == 0u) ? 1 : 0;
}

// Return the cells in use after they rest. First wait until no walker colors a text, five seconds at most. Then read
// the cells again each 50 ms until two readings agree and no job of the servers waits or runs, five seconds at most. A
// release still in flight lands before a round's measure.
static unsigned long long cells_settled(unsigned long long *owners)
{
    Wake pause = WAKE_INIT;
    (void)walk_rested(5000ULL);
    unsigned long long before = cells_in_use(owners);
    const unsigned long long last_ms = clock_milliseconds() + 5000ULL;
    for (;;)
    {
        (void)EMBED_CALL(wake_internal.wake_wait_for, WakeCtx, .wake = &pause, .milliseconds_u64 = 50ULL);
        const unsigned long long now = cells_in_use(owners);
        // a job in flight, as a git read for a tab opened, keeps its temporary cells until it ends
        if (((now == before) && servers_jobs_idle()) || (clock_milliseconds() >= last_ms))
        {
            return now;
        }
        before = now;
    }
}

// the bytes of each branch of the tree's symbols into `bytes`, 0 for a place no branch uses
static void branches_read(unsigned int *bytes)
{
    for (unsigned int file = 0u; file < BRANCHES_MAX; file += 1u)
    {
        CliTreeBranch branch;
        cli_branch_read(&(CliSymbolsTreeAtCfg){.file = file, .branch_out = &branch});
        bytes[file] = branch.used ? branch.bytes : 0u;
    }
}

// Write each branch that is new after the second round, or holds other bytes than then, beside the check. Write its
// path and its bytes after each round.
static void branches_grown(const unsigned int *second, const unsigned int *sixth)
{
    for (unsigned int file = 0u; file < BRANCHES_MAX; file += 1u)
    {
        if (second[file] == sixth[file])
        {
            continue;
        }
        CliTreeBranch branch;
        cli_branch_read(&(CliSymbolsTreeAtCfg){.file = file, .branch_out = &branch});
        char path[PATH_MAX_LEN] = "";
        if (branch.used)
        {
            cli_branch_path_read(&(CliSymbolsTreeBranchPathCfg){.branch = &branch, .path_out = path});
        }
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "    branch ");
            mmgr_line_decimal(&engine_note.line, file, 1u);
            mmgr_line_put(&engine_note.line, " ");
            mmgr_line_put(&engine_note.line, path);
            mmgr_line_put(&engine_note.line, ": ");
            mmgr_line_decimal(&engine_note.line, second[file], 1u);
            mmgr_line_put(&engine_note.line, " then ");
            mmgr_line_decimal(&engine_note.line, sixth[file], 1u);
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
    }
}

// the bytes that a cell can keep past its size: under a header and one step of the pool's alignment
#define ROUND_REST (2ULL * MMGR_CARCER_ALIGN)

// the tiers' boundaries after a round, as their words hold them: the persistent end and each region's depth
typedef struct
{
    unsigned long long persistent_end;
    unsigned long long depth[MMGR_CARCER_REGION_COUNT];
} RoundTiers;

static void tiers_read(RoundTiers *tiers)
{
    const SeriesCellularum *const series = platform_pool_series();
    tiers->persistent_end = mmgr_series_cellularum_persistent_end(series);
    for (embed_word region = 0u; region < MMGR_CARCER_REGION_COUNT; region += 1u)
    {
        tiers->depth[region] = mmgr_series_cellularum_region_depth(series, region);
    }
}

// each tier boundary that differs after the sixth round from after the second, with its value after each round,
// beside the check that reads it. The persistent end names a persistent or movable cell. A region's depth names a
// temporary cell on a thread whose place selects that region, the last region the large one
static void tiers_moved(const RoundTiers *rounds)
{
    if (rounds[1].persistent_end != rounds[5].persistent_end)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "    persistent end");
            engine_note_written(&engine_note);
        }
        for (unsigned int round = 0u; round < 6u; round += 1u)
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, " ");
            mmgr_line_decimal(&engine_note.line, rounds[round].persistent_end, 1u);
            engine_note_written(&engine_note);
        }
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
    }
    for (embed_word region = 0u; region < MMGR_CARCER_REGION_COUNT; region += 1u)
    {
        if (rounds[1].depth[region] != rounds[5].depth[region])
        {
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line, "    region ");
                mmgr_line_decimal(&engine_note.line, region, 1u);
                mmgr_line_put(&engine_note.line, " depth");
                engine_note_written(&engine_note);
            }
            for (unsigned int round = 0u; round < 6u; round += 1u)
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line, " ");
                mmgr_line_decimal(&engine_note.line, rounds[round].depth[region], 1u);
                engine_note_written(&engine_note);
            }
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_ch(&engine_note.line, '\n');
                engine_note_written(&engine_note);
            }
        }
    }
}

// A document of many lines opens, changes and closes over six rounds. The cells in use after the last round are no
// more than after the second. This holds that a closed document gives its cells back. The first round fills the
// tables sized to live data, the tree's records of the file among them. The second round reads them as they stand.
static void cells_rounds_checked(void)
{
    static char s_lines[96u * 1024u];
    VerbaLinea lines = {s_lines, EMBED_SIZEOF(s_lines), 0ULL};
    for (unsigned int line = 0u; mmgr_line_ok(&lines) && (lines.at + 48ULL < EMBED_SIZEOF(s_lines)); line += 1u)
    {
        mmgr_line_put(&lines, "line ");
        mmgr_line_decimal(&lines, line, 1u);
        mmgr_line_put(&lines, " of the rounds' document, held and let go\n");
    }
    (void)mmgr_line_finish(&lines);
    tabs_closed("rounds.txt", s_lines, EMBED_NULL, EMBED_NULL);
    // The watch gives the tree each file that the checks wrote, and on macOS it can do so after the second round. The
    // rounds start once the tree holds the rounds' document, five seconds at most
    Wake pause = WAKE_INIT;
    const unsigned long long joined_ms = clock_milliseconds() + 5000ULL;
    while (!symbols_tree_has_file(&(SymbolsPathNameCfg){.path = "rounds.txt"}) && (clock_milliseconds() < joined_ms))
    {
        stepped();
        (void)EMBED_CALL(wake_internal.wake_wait_for, WakeCtx, .wake = &pause, .milliseconds_u64 = 5ULL);
    }
    cli_check(symbols_tree_has_file(&(SymbolsPathNameCfg){.path = "rounds.txt"}),
              "the tree holds the rounds' document before the rounds");
    static unsigned long long s_round_owners[6][MMGR_CARCER_OWNERS];
    static RoundTiers s_round_tiers[6];
    static unsigned int s_second_branches[BRANCHES_MAX];
    static unsigned int s_sixth_branches[BRANCHES_MAX];
    unsigned long long after_first = 0ULL;
    unsigned long long after_last = 0ULL;
    int every_round_opened = 1;
    for (unsigned int round = 0u; round < 6u; round += 1u)
    {
        every_round_opened = every_round_opened && tab_opened("rounds.txt");
        typed("x");
        for (unsigned int asks = 0u; (editor_view_count() != 0u) && (asks < 4u); asks += 1u)
        {
            (void)asked("close-all", EMBED_NULL);
        }
        after_last = cells_settled(s_round_owners[round]);
        tiers_read(&s_round_tiers[round]);
        if (round == 1u)
        {
            after_first = after_last;
            branches_read(s_second_branches);
        }
    }
    branches_read(s_sixth_branches);
    cli_check(every_round_opened && (editor_view_count() == 0u), "the rounds' document opens and closes each round");
    if (after_last > after_first)
    {
        // Write each owner that holds more after the sixth round than after the second beside the check, with its
        // bytes in use after each round.
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  cells in use after the second round ");
            mmgr_line_decimal(&engine_note.line, after_first, 1u);
            mmgr_line_put(&engine_note.line, ", after the sixth ");
            mmgr_line_decimal(&engine_note.line, after_last, 1u);
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        for (embed_word at = 0u; (at < mmgr_owner_table_count) && (at < MMGR_CARCER_OWNERS); at += 1u)
        {
            if (s_round_owners[5][at] > s_round_owners[1][at])
            {
                {
                    EngineNote engine_note;
                    engine_note_begun(&engine_note);
                    mmgr_line_put(&engine_note.line, "    ");
                    mmgr_line_put(&engine_note.line, mmgr_owner_table[at].name);
                    engine_note_written(&engine_note);
                }
                for (unsigned int round = 0u; round < 6u; round += 1u)
                {
                    EngineNote engine_note;
                    engine_note_begun(&engine_note);
                    mmgr_line_put(&engine_note.line, " ");
                    mmgr_line_decimal(&engine_note.line, s_round_owners[round][at], 1u);
                    engine_note_written(&engine_note);
                }
                {
                    EngineNote engine_note;
                    engine_note_begun(&engine_note);
                    mmgr_line_ch(&engine_note.line, '\n');
                    engine_note_written(&engine_note);
                }
            }
        }
        branches_grown(s_second_branches, s_sixth_branches);
        tiers_moved(s_round_tiers);
    }
    // An owner grew where it holds a whole cell more. The pool can move a cell into a run too short to split, and the
    // cell then keeps the rest of the run. That rest is less than a header and one step of the alignment
    unsigned long long grown = 0ULL;
    for (embed_word at = 0u; (at < mmgr_owner_table_count) && (at < MMGR_CARCER_OWNERS); at += 1u)
    {
        const unsigned long long second = s_round_owners[1][at];
        const unsigned long long sixth = s_round_owners[5][at];
        grown += (sixth >= second + ROUND_REST) ? sixth - second : 0ULL;
    }
    cli_check((after_last <= after_first) || (grown == 0ULL), "a closed document gives its cells back over six rounds");
}

// the runs the editor's frame holds for its row `row`, 0 where it holds none
static unsigned int row_runs(unsigned int row)
{
    const ViewFrame *const frame = editor_frame();
    return ((frame != EMBED_NULL) && (row < frame->count))
               ? EMBED_CALL(document_line_run_table.count, DocumentLineRunCfg, .key = frame->key,
                            .line = frame->row[row].number, .mirrored = 1)
               : 0u;
}

// the window stepped until the row `row` has runs or `milliseconds` pass: its runs
static unsigned int row_runs_waited(unsigned int row, unsigned long long milliseconds)
{
    Wake pause = WAKE_INIT;
    const unsigned long long until = clock_milliseconds() + milliseconds;
    while ((row_runs(row) == 0u) && (clock_milliseconds() < until))
    {
        stepped();
        (void)EMBED_CALL(wake_internal.wake_wait_for, WakeCtx, .wake = &pause, .milliseconds_u64 = 5ULL);
    }
    return row_runs(row);
}

static void cursor_put(unsigned long long line, unsigned long long col);
static int state_saved(const char *key, const char *required);
static void stepped_for(unsigned long long milliseconds);
static int checks_on(const char *checks);

// A C file opens and takes typed text. The walk colors the typed line again after each edit, and its runs come back
// in the frame.
static void typed_colored_checked(void)
{
    tabs_closed("typed.c", "int one(void)\n{\n    return 1;\n}\n", EMBED_NULL, EMBED_NULL);
    cli_check(tab_opened("typed.c"), "a C file opens for the typing check");
    cli_check(row_runs_waited(2u, 3000ULL) > 0u, "the walk colors the file's lines");
    cursor_put(2ULL, 4ULL);
    typed("x");
    cli_check(row_runs_waited(2u, 3000ULL) > 0u, "the line typed into is colored again after the edit");
    typed("y");
    cli_check(row_runs_waited(2u, 3000ULL) > 0u, "and after the next");
    // text typed at a line's head, a line break after it, then both undone: the window lives and the text is as it
    // was
    cursor_put(0ULL, 0ULL);
    typed("build/typed.c");
    key_pressed("Enter");
    cli_check(asked("undo", EMBED_NULL), "the line break undoes");
    cli_check(asked("undo", EMBED_NULL), "the text typed undoes");
    cli_check(asked("save", EMBED_NULL) && file_reads("typed.c", "int one(void)\n{\n    xyreturn 1;\n}\n"),
              "text typed at a line's head and a line break after it undo back to the text as it was");
    (void)asked("close-all", EMBED_NULL);
    (void)asked("close-all", EMBED_NULL);
}

// the runs of the row `row` copied into `words`, `capacity` runs at most, a column then a name a run: how many runs
static unsigned int row_runs_copied(unsigned int row, unsigned int *words, unsigned int capacity)
{
    const ViewFrame *const frame = editor_frame();
    const unsigned int runs = row_runs(row);
    if ((runs == 0u) || (runs > capacity))
    {
        return 0u;
    }
    for (unsigned int at = 0u; at < runs; at += 1u)
    {
        (void)EMBED_CALL(document_line_run_table.read, DocumentLineRunCfg, .key = frame->key,
                         .line = frame->row[row].number, .mirrored = 1, .run = at, .column = &words[2u * at],
                         .name = &words[(2u * at) + 1u]);
    }
    return runs;
}

// A C file opens while the thread holds a temporary cell of 1.5 MiB. The grammar's store takes more than the room
// left in the thread's region. The walk colors the file's lines all the same.
static void grammar_held_checked(void)
{
    const unsigned long long held_bytes = 1536ULL << 10u;
    void *const held = g_platform_guard->temporary_buf_alloc(held_bytes, g_checks_owner);
    cli_check(held != EMBED_NULL, "a cell of 1.5 MiB is taken on the thread");
    tabs_closed("held.c", "int one(void)\n{\n    return 1;\n}\n", EMBED_NULL, EMBED_NULL);
    cli_check(tab_opened("held.c"), "a C file opens beside the held cell");
    cli_check(row_runs_waited(2u, 3000ULL) > 0u, "the walk colors the file's lines while the thread holds a cell");
    g_platform_guard->buf_release(held, g_checks_owner);
    (void)asked("close-all", EMBED_NULL);
}

static unsigned long long cells_settled(unsigned long long *owners);

// A C file of seven thousand lines opens and takes its first edit. The first edit gives the branch its own cells. The
// first count waits for the walk of the whole file, which the first edit can start again. Ten more edits of one
// character leave the cells in use within 64 KiB of the first edit's count. The check writes each owner that moved
// over the ten beside it.
static void edits_cells_checked(void)
{
    const unsigned long long capacity = 512ULL << 10u;
    char *const text = g_platform_guard->temporary_buf_alloc(capacity, g_checks_owner);
    cli_check(text != EMBED_NULL, "a cell for the large text is taken");
    if (text == EMBED_NULL)
    {
        return;
    }
    VerbaLinea line = {text, capacity, 0ULL};
    for (unsigned int at = 0u; at < 7000u; at += 1u)
    {
        mmgr_line_put(&line, "static const unsigned int value_");
        mmgr_line_decimal(&line, at, 1u);
        mmgr_line_put(&line, " = ");
        mmgr_line_decimal(&line, at, 1u);
        mmgr_line_put(&line, "u; // one line of the large text\n");
    }
    (void)mmgr_line_finish(&line);
    tabs_closed("large.c", text, EMBED_NULL, EMBED_NULL);
    g_platform_guard->buf_release(text, g_checks_owner);
    cli_check(tab_opened("large.c"), "the large C file opens");
    cli_check(row_runs_waited(2u, 5000ULL) > 0u, "the walk colors it");
    cursor_put(10ULL, 0ULL);
    typed("x");
    // The window's steps send the view to the language server of the file, and that server can start after the first
    // edit. Its cells are not cells of the edits. Thus the steps go on until a server runs, 30 s at most, before the
    // first count
    Wake pause = WAKE_INIT;
    ServerListing server;
    const unsigned long long server_until = clock_milliseconds() + 30000ULL;
    while ((servers_list(&(ServersCfg){.servers = &server, .capacity = 1u}) == 0u) &&
           (clock_milliseconds() < server_until))
    {
        stepped();
        (void)EMBED_CALL(wake_internal.wake_wait_for, WakeCtx, .wake = &pause, .milliseconds_u64 = 5ULL);
    }
    unsigned long long owners_first[MMGR_CARCER_OWNERS];
    unsigned long long owners_last[MMGR_CARCER_OWNERS];
    unsigned long long first = 0ULL;
    unsigned long long last = 0ULL;
    // The server takes one copy of the text, and it can do so among the first ten edits. Where the cells grow, the
    // check makes ten more edits and counts again. One copy does not come again, and cells that the edits keep do
    for (unsigned int round = 0u; (round == 0u) || ((round == 1u) && (last > first + (64ULL << 10u))); round += 1u)
    {
        first = cells_settled(owners_first);
        for (unsigned int edit = 0u; edit < 10u; edit += 1u)
        {
            typed("x");
            (void)cells_settled(EMBED_NULL);
        }
        last = cells_settled(owners_last);
    }
    for (embed_word at = 0u; (at < mmgr_owner_table_count) && (at < MMGR_CARCER_OWNERS); at += 1u)
    {
        if (owners_last[at] != owners_first[at])
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  owner ");
            mmgr_line_put(&engine_note.line, mmgr_owner_table[at].name);
            mmgr_line_put(&engine_note.line, " ");
            mmgr_line_decimal(&engine_note.line, owners_first[at], 1u);
            mmgr_line_put(&engine_note.line, " -> ");
            mmgr_line_decimal(&engine_note.line, owners_last[at], 1u);
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
    }
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  cells after the first edit ");
        mmgr_line_decimal(&engine_note.line, first, 1u);
        mmgr_line_put(&engine_note.line, ", after ten more ");
        mmgr_line_decimal(&engine_note.line, last, 1u);
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    cli_check(last <= first + (64ULL << 10u), "ten edits leave the cells within 64 KiB");
    (void)asked("close-all", EMBED_NULL);
}

// Return the private `working set` of this process, in bytes, 0 if the system does not say.
static unsigned long long working_set(void)
{
    ProcessMemory measured;
    return EMBED_CALL(pid_internal.process_memory, PidCtx, .pid = process_own(), .memory = &measured) ? measured.working
                                                                                                      : 0ULL;
}

// A large C file opens and takes five edits, which the walk colors on its threads. The file closes. The idle pages
// of the cellblock go back, and the `working set` falls by a megabyte or more. The pages the walk's threads touched
// are no longer resident.
static void idle_pages_checked(void)
{
    const unsigned long long capacity = 512ULL << 10u;
    char *const text = g_platform_guard->temporary_buf_alloc(capacity, g_checks_owner);
    cli_check(text != EMBED_NULL, "a cell for the large text is taken");
    if (text == EMBED_NULL)
    {
        return;
    }
    VerbaLinea line = {text, capacity, 0ULL};
    for (unsigned int at = 0u; at < 7000u; at += 1u)
    {
        mmgr_line_put(&line, "static const unsigned int value_");
        mmgr_line_decimal(&line, at, 1u);
        mmgr_line_put(&line, " = ");
        mmgr_line_decimal(&line, at, 1u);
        mmgr_line_put(&line, "u; // one line of the large text\n");
    }
    (void)mmgr_line_finish(&line);
    tabs_closed("large.c", text, EMBED_NULL, EMBED_NULL);
    g_platform_guard->buf_release(text, g_checks_owner);
    cli_check(tab_opened("large.c"), "the large C file opens");
    cli_check(row_runs_waited(2u, 5000ULL) > 0u, "the walk colors it");
    for (unsigned int edit = 0u; edit < 5u; edit += 1u)
    {
        cursor_put(10ULL + (edit * 100ULL), 0ULL);
        typed("x");
        (void)cells_settled(EMBED_NULL);
    }
    (void)asked("close-all", EMBED_NULL);
    (void)cells_settled(EMBED_NULL);
    const unsigned long long before = working_set();
    pool_idle_released();
    const unsigned long long after = working_set();
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  working set ");
        mmgr_line_decimal(&engine_note.line, before, 1u);
        mmgr_line_put(&engine_note.line, " before the idle pages go back, ");
        mmgr_line_decimal(&engine_note.line, after, 1u);
        mmgr_line_put(&engine_note.line, " after");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    cli_check((before != 0ULL) && (after + (1ULL << 20u) <= before),
              "the idle pages given back lower the working set by a megabyte or more");
}

// A C file with an include opens. The check erases the include's last quote and types it back. The line's runs are
// as they were before, and the string keeps its color as a string.
static void retyped_colored_checked(void)
{
    tabs_closed("retyped.c", "#include \"a.h\"\nint one;\n", EMBED_NULL, EMBED_NULL);
    cli_check(tab_opened("retyped.c"), "a C file with an include opens for the retyping check");
    cli_check(row_runs_waited(0u, 3000ULL) > 0u, "the walk colors the include line");
    unsigned int before[64];
    const unsigned int before_runs = row_runs_copied(0u, before, 32u);
    cursor_put(0ULL, 14ULL);
    key_pressed("Backspace");
    stepped_for(400ULL);
    typed("\"");
    stepped_for(400ULL);
    cli_check(row_runs_waited(0u, 3000ULL) > 0u, "the line is colored again after the quote is typed back");
    unsigned int after[64];
    const unsigned int after_runs = row_runs_copied(0u, after, 32u);
    int same = (before_runs != 0u) && (after_runs == before_runs);
    for (unsigned int at = 0u; same && (at < (2u * before_runs)); at += 1u)
    {
        same = before[at] == after[at];
    }
    cli_check(same, "the line's runs after the quote is typed back are as they were before it was erased");
    (void)asked("close-all", EMBED_NULL);
    (void)asked("close-all", EMBED_NULL);
}

// One language's sample: the file's name, whose extension names the plugin, and its text. The text has at most
// WINDOW_SAMPLE_LINES lines. Each line's last character is a plain one, which the check erases and types back.
typedef struct
{
    const char *name;
    const char *text;
} LanguageSample;

#define WINDOW_SAMPLE_LINES 5u
#define WINDOW_SAMPLE_RUNS 32u

static const LanguageSample s_language_samples[] = {
    {"sample.apib", "FORMAT: 1A\n# One\n## Two [/two]\n+ Response 200\n"},
    {"sample.bat", "@echo off\nset ONE=two\nif \"%ONE%\"==\"two\" echo three\nrem four\n"},
    {"sample.c",
     "#include \"a.h\"\n// one\nint two(int three) { return three + 1; }\nstatic const char *four = \"five\";\n"},
    {"sample.css", ".one { color: #fff; margin: 0 auto; }\n/* two */\n#three > a:hover { width: 10px; }\n"},
    {"sample.g", "grammar One;\ntwo : THREE+ ;\nTHREE : [a-z]+ ;\n// four\n"},
    {"sample.groovy", "def one = \"two\"\n// three\nclass Four { int five = 6 }\nprintln one\n"},
    {"sample.gsm", "1,1->2\n1,0->1\n0,1->1\n0,0->0\n"},
    {"sample.html", "<html>\n<!-- one -->\n<body class=\"two\">three</body>\n</html>\n"},
    {"sample.http", "GET /one HTTP/1.1\nHost: two.three\nAccept: */*\n"},
    {"sample.js", "// one\nconst two = \"three\";\nfunction four(five) { return five + 1; }\nexport { four };\n"},
    {"sample.jenkinsfile", "pipeline { agent any }\n// one\nnode { echo 'two' }\n"},
    {"sample.json", "{\"one\": \"two\",\n \"three\": [1, 2, 3],\n \"four\": 5}\n"},
    {"sample.kt", "fun one(two: Int): Int = two + 1\n// three\nval four = \"five\"\nclass Six(val seven: Int)\n"},
    {"sample.lean", "def one (two : Nat) : Nat := two + 1\n-- three\ntheorem four : one 1 = 2 := rfl\n"},
    {"sample.asc", "Version 4\nSHEET 1 880 680\nWIRE 96 80 32 80\nSYMBOL res 80 64 R0\n"},
    {"sample.md", "# One\nTwo *three* `four`\n- five\n[six](seven)\n"},
    {"sample.m", "function one = two(three)\n% four\none = three + 1;\nend\n"},
    {"sample.cir", "* one\nR1 1 0 1k\nV1 1 0 DC 5\n.end\n"},
    {"sample.org", "* One\n** Two\n- three\n#+TITLE: four\n"},
    {"sample.txt", "one two\nthree\nfour five six\n"},
    {"sample.ps1", "# one\n$two = \"three\"\nfunction Four { param($five) $five + 1 }\nWrite-Output $two\n"},
    {"sample.py", "# one\ndef two(three):\n    return three + 1\nfour = \"five\"\n"},
    {"sample.qmd", "---\ntitle: \"One\"\n---\n# Two\n"},
    {"sample.r", "# one\ntwo <- function(three) three + 1\nfour <- \"five\"\nprint(four)\n"},
    {"sample.raml", "#%RAML 1.0\ntitle: One\n/two:\n  get:\n"},
    {"sample.rb", "# one\ndef two(three)\n  three + 1\nend\n"},
    {"sample.rs", "// one\nfn two(three: u32) -> u32 { three + 1 }\nconst FOUR: &str = \"five\";\nstruct Six;\n"},
    {"sample.asm", "// one\n.section/pm seg_pmco;\nr0 = r1 + r2;\nrts;\n"},
    {"sample.sh", "#!/bin/sh\n# one\ntwo=\"three\"\necho \"$two\"\n"},
    {"sample.sql", "-- one\nSELECT two FROM three WHERE four = 'five';\nCREATE TABLE six (seven INT);\n"},
    {"sample.stg", "group one;\ntwo(three) ::= \"<three>\"\n// four\n"},
    {"sample.tex", "\\documentclass{article}\n\\begin{document}\nOne \\textbf{two}\n\\end{document}\n"},
    {"sample.toml", "# one\n[two]\nthree = \"four\"\nfive = 6\n"},
    {"sample.tsv", "one\ttwo\tthree\n1\t2\t3\n4\t5\t6\n"},
    {"sample.vhd", "-- one\nlibrary ieee;\nentity two is end;\narchitecture three of two is begin end;\n"},
    {"sample.ans", "\x1b[31mone\x1b[0m\ntwo \x1b[1mthree\x1b[0m\nfour\n"},
    {"sample.yml", "one: two\nthree:\n  - four\n  - five\n"},
    {"sample.zig", "// one\nconst two = @import(\"std\");\npub fn three(four: u32) u32 { return four + 1; }\nconst "
                   "five = \"six\";\n"},
};

// The runs of the sample's first rows copied into `words`, WINDOW_SAMPLE_RUNS runs a row at most. Each row's count
// goes into `counts`. The result is how many rows hold runs
static unsigned int sample_runs_copied(unsigned int rows, unsigned int words[][2u * WINDOW_SAMPLE_RUNS],
                                       unsigned int *counts)
{
    unsigned int held = 0u;
    for (unsigned int row = 0u; row < rows; row += 1u)
    {
        counts[row] = row_runs_copied(row, words[row], WINDOW_SAMPLE_RUNS);
        held += (counts[row] != 0u) ? 1u : 0u;
    }
    return held;
}

// whether the sample's first rows' runs are as `before` has them
static int sample_runs_same(unsigned int rows, unsigned int before[][2u * WINDOW_SAMPLE_RUNS],
                            const unsigned int *before_counts)
{
    unsigned int after[WINDOW_SAMPLE_LINES][2u * WINDOW_SAMPLE_RUNS];
    unsigned int after_counts[WINDOW_SAMPLE_LINES];
    (void)sample_runs_copied(rows, after, after_counts);
    int same = 1;
    for (unsigned int row = 0u; same && (row < rows); row += 1u)
    {
        same = (after_counts[row] == before_counts[row]) && (before_counts[row] != 0u);
        for (unsigned int at = 0u; same && (at < (2u * before_counts[row])); at += 1u)
        {
            same = before[row][at] == after[row][at];
        }
    }
    return same;
}

// One language's sample opens and the walk colors it. The check erases each line's last character and types it
// back. The rows' runs are as they were after every character typed back.
static void language_sample_checked(const LanguageSample *sample)
{
    tabs_closed(sample->name, sample->text, EMBED_NULL, EMBED_NULL);
    if (!tab_opened(sample->name))
    {
        cli_check(0, sample->name);
        return;
    }
    // each line's length in bytes, the lines WINDOW_SAMPLE_LINES at most
    unsigned int lengths[WINDOW_SAMPLE_LINES];
    unsigned int rows = 0u;
    unsigned int length = 0u;
    for (const char *at = sample->text; (*at != '\0') && (rows < WINDOW_SAMPLE_LINES); at += 1)
    {
        if (*at == '\n')
        {
            lengths[rows] = length;
            rows += 1u;
            length = 0u;
        }
        else
        {
            length += 1u;
        }
    }
    (void)row_runs_waited(rows - 1u, 3000ULL);
    unsigned int before[WINDOW_SAMPLE_LINES][2u * WINDOW_SAMPLE_RUNS];
    unsigned int before_counts[WINDOW_SAMPLE_LINES];
    int same = sample_runs_copied(rows, before, before_counts) == rows;
    const char *line = sample->text;
    for (unsigned int row = 0u; same && (row < rows); row += 1u)
    {
        const char last[2] = {line[lengths[row] - 1u], '\0'};
        cursor_put(row, lengths[row]);
        key_pressed("Backspace");
        stepped_for(150ULL);
        typed(last);
        stepped_for(150ULL);
        (void)row_runs_waited(row, 3000ULL);
        same = sample_runs_same(rows, before, before_counts);
        if (!same)
        {
            // Write the rows' runs before and after the character typed back beside the check.
            unsigned int after[WINDOW_SAMPLE_LINES][2u * WINDOW_SAMPLE_RUNS];
            unsigned int after_counts[WINDOW_SAMPLE_LINES];
            (void)sample_runs_copied(rows, after, after_counts);
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line, "  ");
                mmgr_line_put(&engine_note.line, sample->name);
                mmgr_line_put(&engine_note.line, " row ");
                mmgr_line_decimal(&engine_note.line, row, 1u);
                mmgr_line_put(&engine_note.line, " retyped '");
                mmgr_line_put(&engine_note.line, last);
                mmgr_line_put(&engine_note.line, "'");
                mmgr_line_ch(&engine_note.line, '\n');
                engine_note_written(&engine_note);
            }
            for (unsigned int each = 0u; each < rows; each += 1u)
            {
                {
                    EngineNote engine_note;
                    engine_note_begun(&engine_note);
                    mmgr_line_put(&engine_note.line, "    row ");
                    mmgr_line_decimal(&engine_note.line, each, 1u);
                    mmgr_line_put(&engine_note.line, " before ");
                    mmgr_line_decimal(&engine_note.line, before_counts[each], 1u);
                    mmgr_line_put(&engine_note.line, ":");
                    engine_note_written(&engine_note);
                }
                for (unsigned int at = 0u; at < before_counts[each]; at += 1u)
                {
                    EngineNote engine_note;
                    engine_note_begun(&engine_note);
                    mmgr_line_put(&engine_note.line, " ");
                    mmgr_line_decimal(&engine_note.line, before[each][2u * at], 1u);
                    mmgr_line_put(&engine_note.line, ":");
                    mmgr_line_decimal(&engine_note.line, before[each][(2u * at) + 1u], 1u);
                    engine_note_written(&engine_note);
                }
                {
                    EngineNote engine_note;
                    engine_note_begun(&engine_note);
                    mmgr_line_put(&engine_note.line, " after ");
                    mmgr_line_decimal(&engine_note.line, after_counts[each], 1u);
                    mmgr_line_put(&engine_note.line, ":");
                    engine_note_written(&engine_note);
                }
                for (unsigned int at = 0u; at < after_counts[each]; at += 1u)
                {
                    EngineNote engine_note;
                    engine_note_begun(&engine_note);
                    mmgr_line_put(&engine_note.line, " ");
                    mmgr_line_decimal(&engine_note.line, after[each][2u * at], 1u);
                    mmgr_line_put(&engine_note.line, ":");
                    mmgr_line_decimal(&engine_note.line, after[each][(2u * at) + 1u], 1u);
                    engine_note_written(&engine_note);
                }
                {
                    EngineNote engine_note;
                    engine_note_begun(&engine_note);
                    mmgr_line_ch(&engine_note.line, '\n');
                    engine_note_written(&engine_note);
                }
            }
        }
        line += lengths[row] + 1u;
    }
    cli_check(same, sample->name);
    (void)asked("close-all", EMBED_NULL);
    (void)asked("close-all", EMBED_NULL);
}

// Every language plugin's sample: an edit to a line leaves every line's colors as they were.
static void languages_colored_checked(void)
{
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_language_samples) / EMBED_SIZEOF(s_language_samples[0])); at += 1u)
    {
        language_sample_checked(&s_language_samples[at]);
    }
}

// 1 where the first run of the text under `key` has a color of its own, and not that of plain text. The call waits
// for the colors for 5 s at most
static int first_run_colored(const char *key)
{
    const unsigned long long until = clock_milliseconds() + 5000ULL;
    const Palette *const palette = &gui_palette.own()->colors;
    int colored = 0;
    while (!colored && (clock_milliseconds() < until))
    {
        unsigned int column = 0u;
        unsigned int name = 0u;
        char text[NAME_MAX_LEN];
        VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
        if (EMBED_CALL(document_line_run_table.read, DocumentLineRunCfg, .key = key, .line = 0ULL, .mirrored = 0,
                       .run = 0u, .column = &column, .name = &name) &&
            EMBED_CALL(document_names.read, DocumentNamesCfg, .key = key, .name = name, .out = &line))
        {
            const unsigned long long length = mmgr_line_finish(&line);
            colored = EMBED_CALL(palette_length.token, PaletteLengthCfg, .palette = palette, .name_read = text,
                                 .length = length) != palette->editor_text;
        }
        stepped_for(20ULL);
    }
    return colored;
}

// A notebook opens as its text, with the colors of JSON. The same key then shows the notebook, and its code cells
// have the colors of the language of its kernel. As text again it has the colors of JSON again
static void notebook_colored_checked(void)
{
    tabs_closed("cells.ipynb",
                "{\"cells\":[{\"cell_type\":\"code\",\"execution_count\":null,\"metadata\":{},\"outputs\":[],"
                "\"source\":[\"import os\"]}],\"metadata\":{\"kernelspec\":{\"display_name\":\"Python 3\","
                "\"language\":\"python\",\"name\":\"python3\"}},\"nbformat\":4,\"nbformat_minor\":5}\n",
                EMBED_NULL, EMBED_NULL);
    cli_check(tab_opened("cells.ipynb"), "cells.ipynb opens as text");
    char key[NAME_MAX_LEN] = "";
    const int displayed = editor_view_displayed();
    (void)((displayed >= 0) && editor_view_key(&(ViewAtCfg){.at = (unsigned int)displayed, .key_out = key}));
    cli_check(first_run_colored(key), "the text of a notebook has the colors of JSON");
    const char *const as_notebook[2] = {key, "notebook"};
    const char *const as_text[2] = {key, "text"};
    char cell[PATH_MAX_LEN];
    cli_check(asked_words("tab-open-as", as_notebook, 2u) &&
                  EMBED_CALL(cli_notebook_cells_row.text_key, CliNotebookCellsRowCfg, .key = key, .at = 0u,
                             .output = CLI_NOTEBOOK_NONE, .key_out = cell) &&
                  first_run_colored(cell),
              "a code cell has the colors of the language of its kernel");
    cli_check(asked_words("tab-open-as", as_text, 2u) && first_run_colored(key),
              "the notebook as text again has the colors of JSON again");
    (void)asked("close-all", EMBED_NULL);
}

static void reduce_motion_checked(void)
{
    (void)asked("reduce-motion", "off");
    EMBED_CALL(gui_window_reduced.motion_wish, GuiWindowReducedCfg, .window = &s_window, .reduced = 0);
    cli_check(!reduce_motion_on(), "Reduce Motion is off while neither asks for less motion");
    EMBED_CALL(gui_window_reduced.motion_wish, GuiWindowReducedCfg, .window = &s_window, .reduced = 1);
    cli_check(reduce_motion_on(), "on while the system asks for less motion");
    (void)asked("reduce-motion", EMBED_NULL);
    cli_check(reduce_motion_on(), "turned from on, the saved setting is off and the system's wish still shows");
    EMBED_CALL(gui_window_reduced.motion_wish, GuiWindowReducedCfg, .window = &s_window, .reduced = 0);
    cli_check(!reduce_motion_on(), "the system's wish gone, it is off");
    (void)asked("reduce-motion", "on");
    cli_check(reduce_motion_on(), "its word on sets it on");
    (void)asked("reduce-motion", "on");
    cli_check(reduce_motion_on(), "on again stays on");
    (void)asked("reduce-motion", "off");
    cli_check(!reduce_motion_on(), "its word off sets it off");
    (void)asked("reduce-motion", EMBED_NULL);
    cli_check(reduce_motion_on(), "with no word it turns from what shows");
    (void)asked("reduce-motion", "off");
}

// A file opens through the interface with a line and a column after its path, each a colon and digits counted from
// 1. The cursor goes there. With a line alone, the cursor goes to the line's start.
static void place_checked(void)
{
    tabs_closed("placed.txt", "one\ntwo\nthree\n", EMBED_NULL, EMBED_NULL);
    char path[PATH_MAX_LEN];
    tree_path("placed.txt:2:3", path);
    cli_check(asked("file", path), "a path with a line and a column opens through the interface");
    const int displayed = editor_view_displayed();
    char displayed_path[PATH_MAX_LEN];
    cli_check((displayed >= 0) &&
                  view_path_at(&(ViewAtCfg){.at = (unsigned int)displayed, .path_out = displayed_path}) &&
                  cellul.eq(&(CatenaFinitaCfg){
                      .src = displayed_path, .cap = POOL_BYTES, .other = "placed.txt", .other_cap = 11u}),
              "the file of the path before the line and the column is as the tab displayed");
    const ViewFrame *const frame = editor_frame();
    cli_check((frame != EMBED_NULL) && (frame->cursor.line == 1ULL) && (frame->cursor.col == 2ULL),
              "the cursor is at the line and the column");
    tree_path("placed.txt:3", path);
    (void)asked("file", path);
    cli_check((editor_frame() != EMBED_NULL) && (editor_frame()->cursor.line == 2ULL) &&
                  (editor_frame()->cursor.col == 0ULL),
              "a line alone puts the cursor at the line's start");
}

// A table file: the frame carries the delimiter character and the column offsets. The editor positions the caret at
// a field's column offset, the second field five cells right of the first.
// Return the caret's ink as the window draws it at the moment `now_ms`.
static unsigned int caret_ink_at(unsigned long long now_ms)
{
    test_clock_set(now_ms);
    (void)EMBED_CALL(gui_window_table.caret_draw, GuiWindowCfg, .window = &s_window);
    test_clock_set(GUI_TEST_CLOCK_MACHINE);
    return gui_caret.state()->color;
}

// 1 where the window's tick at the moment `now_ms` owes a frame, with none owed before it
static int tick_owes_at(unsigned long long now_ms)
{
    EMBED_CALL(gui_redraw.drawn, GuiRedrawCfg, .whole = 0);
    test_clock_set(now_ms);
    EMBED_CALL(gui_window_table.tick, GuiWindowCfg, .window = &s_window);
    test_clock_set(GUI_TEST_CLOCK_MACHINE);
    return gui_redraw.state()->pending;
}

// A key shows the caret through the input rest. Then the caret blinks: it shows for the first half of each blink and
// hides for the second.
static void caret_checked(void)
{
    tabs_closed("first.txt", "one\n", EMBED_NULL, EMBED_NULL);
    cli_check(tab_opened("first.txt"), "a file opens for the caret");
    const unsigned long long typed_ms = clock_milliseconds();
    typed("x");
    const unsigned long long begun_ms = gui_caret.state()->blink_start_ms;
    cli_check(begun_ms >= typed_ms + GUI_CARET_INPUT_REST_MS, "a key puts the caret's blink past the input rest");
    cli_check(caret_ink_at(begun_ms - 1ULL) == 255u, "the caret is displayed through the input rest");
    cli_check(caret_ink_at(begun_ms) == 255u, "displayed as its blink begins");
    cli_check(caret_ink_at(begun_ms + (GUI_CARET_BLINK_PERIOD_MS / 2ULL) - 1ULL) == 255u,
              "displayed through the first half of the blink");
    cli_check(caret_ink_at(begun_ms + (GUI_CARET_BLINK_PERIOD_MS / 2ULL)) == 0u, "hidden from its second half");
    cli_check(caret_ink_at(begun_ms + GUI_CARET_BLINK_PERIOD_MS - 1ULL) == 0u, "hidden to the blink's end");
    cli_check(caret_ink_at(begun_ms + GUI_CARET_BLINK_PERIOD_MS) == 255u, "displayed again as the next blink begins");
    cli_check(GUI_CARET_BLINK_PERIOD_MS == 1060ULL, "a blink takes 1.06 seconds");
    EMBED_CALL(gui_window_input_type.input, GuiWindowInputTypeCfg, .window = &s_window,
               .input = &(Input){.type = INPUT_BLUR});
    cli_check(caret_ink_at(begun_ms + (GUI_CARET_BLINK_PERIOD_MS / 2ULL)) == 255u,
              "with another window holding the keys, the caret stands displayed");
    const unsigned long long focused_ms = clock_milliseconds();
    EMBED_CALL(gui_window_input_type.input, GuiWindowInputTypeCfg, .window = &s_window,
               .input = &(Input){.type = INPUT_FOCUS});
    const unsigned long long back_ms = gui_caret.state()->blink_start_ms;
    cli_check(!gui_caret.state()->blurred, "the keys come back to the window");
    cli_check(back_ms >= focused_ms + GUI_CARET_INPUT_REST_MS, "the caret's blink begins again after the input rest");
    cli_check(caret_ink_at(back_ms + (GUI_CARET_BLINK_PERIOD_MS / 2ULL)) == 0u, "and the caret blinks again");
}

// the pointer moved to x, y as the system passes it on
static void moved(int x, int y)
{
    EMBED_CALL(gui_window_input_type.input, GuiWindowInputTypeCfg, .window = &s_window, .input = MOVED_INPUT(x, y));
    stepped();
}

// The window stepped until `milliseconds` pass, and once after them. On a loaded machine a wait can last past the end,
// and the last step then sees each time that came due in it
static void stepped_for(unsigned long long milliseconds)
{
    Wake pause = WAKE_INIT;
    const unsigned long long until = clock_milliseconds() + milliseconds;
    while (clock_milliseconds() < until)
    {
        stepped();
        (void)EMBED_CALL(wake_internal.wake_wait_for, WakeCtx, .wake = &pause, .milliseconds_u64 = 5ULL);
    }
    stepped();
}

// The window stepped until its scroll comes to rest, for 5 s at most. A step eases the scroll by at most
// WINDOW_SCROLL_STEP_MAX_MS of the clock. A loaded machine steps less often, and takes more of the clock to the same
// rest
static void scroll_rested(void)
{
    const unsigned long long until = clock_milliseconds() + 5000ULL;
    do
    {
        stepped_for(WINDOW_SCROLL_STEP_MAX_MS);
    } while (gui_scroll.state()->moving && (clock_milliseconds() < until));
}

// The window stepped until the claim shows `part` and its slides rest, for 5 s at most. A loaded machine steps less
// often, and takes more of the clock to the same rest
static void displayed_waited(unsigned int part)
{
    const unsigned long long until = clock_milliseconds() + 5000ULL;
    do
    {
        stepped_for(WINDOW_SCROLL_STEP_MAX_MS);
    } while (((gui_chrome_record.state()->claim.displayed != part) ||
              EMBED_CALL(autohide.moving, AutohideCfg, .autohide_read = &gui_chrome_record.state()->claim,
                         .time_ms = clock_milliseconds())) &&
             (clock_milliseconds() < until));
}

// `command` asked for with `word`, EMBED_NULL for none, and the window stepped until the command no longer waits for
// its answer. What the ask gave
static int asked_whole_of(const char *command, const char *word)
{
    const int answer = asked(command, word);
    const unsigned long long until = clock_milliseconds() + 20000ULL;
    while (cli_symbol_commands_waits() && (clock_milliseconds() < until))
    {
        stepped_for(10ULL);
    }
    return answer;
}

static int asked_whole(const char *command)
{
    return asked_whole_of(command, EMBED_NULL);
}

// The window stepped until no comparison waits for git, for 20 s at most. A worker reads git, and a step opens the
// comparison over the editor
static void comparison_waited(void)
{
    const unsigned long long until = clock_milliseconds() + 20000ULL;
    while (cli_diff_view_reading(&(CliDiffViewSourceErrMsgCfg){.root = EMBED_NULL}) && (clock_milliseconds() < until))
    {
        stepped_for(WINDOW_SCROLL_STEP_MAX_MS);
    }
}

// The explorer stays while the pointer works in it. With the claim on, a rest in the left band brings the side_menu
// and the side. A pointer that moves from the side_menu onto the side's rows arms no hide.
static void explorer_stays_checked(void)
{
    tabs_closed("first.txt", "one\n", EMBED_NULL, EMBED_NULL);
    cli_check(tab_opened("first.txt"), "a file opens for the explorer");
    typed("x");
    cli_check(gui_chrome_record.state()->claim.autohidden, "typing claims the edges");
    moved(2, 400);
    displayed_waited(AUTOHIDE_LEFT);
    cli_check(gui_chrome_record.state()->claim.displayed == AUTOHIDE_LEFT,
              "a rest in the left band shows the left edge");
    // the side_menu's first tool, at its button's middle
    const Rect tool =
        EMBED_CALL(window_side_menu.button, SideMenuCfg, .side_menu_read = &gui_chrome_record.state()->side_menu,
                   .frame = &s_window.frame, .at = 0u);
    moved(tool.x + (tool.width / 2), tool.y + (tool.height / 2));
    stepped_for(SIDES_ICON_REST_MS + SIDES_SLIDE_MS + 100ULL);
    cli_check(s_window.frame.side_displayed, "a rest on the side_menu's tool shows its side");
    const Rect side = s_window.frame.side;
    moved(side.x + (side.width / 2), side.y + (side.height / 2));
    cli_check(gui_chrome_record.state()->claim.hide_deadline_ms == 0ULL,
              "the pointer on the side's rows arms no hide of the left edge");
    stepped_for(AUTOHIDE_HIDE_DELAY_MS + AUTOHIDE_ANIMATION_MS + 100ULL);
    cli_check((gui_chrome_record.state()->claim.displayed == AUTOHIDE_LEFT) && s_window.frame.side_displayed,
              "the left edge and the side are while the pointer rests on the side");
}

// The minimap's lines are beside the view wherever it is. A tall file opened has its map's lines taken at once. The
// view placed deep in the file has the lines of the map's rows there, with the map away or displayed.
static void minimap_lines_checked(void)
{
    static char s_tall[POOL_BYTES / 4096u];
    VerbaLinea tall = {s_tall, EMBED_SIZEOF(s_tall), 0ULL};
    for (unsigned int line = 0u; line < 3000u; line += 1u)
    {
        mmgr_line_put(&tall, "int line_");
        mmgr_line_decimal(&tall, line, 1u);
        mmgr_line_put(&tall, ";\n");
    }
    (void)mmgr_line_finish(&tall);
    tabs_closed("tall.c", s_tall, EMBED_NULL, EMBED_NULL);
    cli_check(tab_opened("tall.c"), "a tall file opens for the map");
    const GuiMinimap *const map = EMBED_CALL(gui_minimap.state, GuiMinimapCfg);
    unsigned long long held_from = 0ULL;
    unsigned int held_count = 0u;
    cli_check(map->lines && view_map_lines(&(ViewMapCfg){.from_out = &held_from, .count_out = &held_count}) &&
                  (held_from == 0u) && (held_count > 1u),
              "the map's lines are taken as the file opens, from its first line");
    char path[PATH_MAX_LEN];
    tree_path("tall.c:2500", path);
    cli_check(asked("file", path), "the view is placed deep in the file");
    unsigned long long first = 0ULL;
    unsigned long long last = 0ULL;
    cli_check(EMBED_CALL(gui_minimap_first.span, GuiMinimapFirstCfg, .first = &first, .last = &last) && (first > 0ULL),
              "the map's first row follows the view down the file");
    cli_check(map->lines && view_map_lines(&(ViewMapCfg){.from_out = &held_from, .count_out = &held_count}) &&
                  (held_from == first) && (held_from + (unsigned long long)held_count == last + 1ULL),
              "the map's lines are the lines its rows are for");
}

// The right edge comes on a rest and goes after the pointer leaves it for the text. With the claim on, a rest in the
// right band shows the map. The pointer moved into the text takes it away after the hide's rest.
static void map_collapses_checked(void)
{
    tabs_closed("first.txt", "one\n", EMBED_NULL, EMBED_NULL);
    cli_check(tab_opened("first.txt"), "a file opens for the right edge");
    typed("x");
    cli_check(gui_chrome_record.state()->claim.autohidden, "typing claims the edges");
    moved((int)s_window.frame.width - 2, 400);
    displayed_waited(AUTOHIDE_RIGHT);
    cli_check(gui_chrome_record.state()->claim.displayed == AUTOHIDE_RIGHT, "a rest in the right band shows the map");
    const Rect map = s_window.frame.map;
    moved(map.x + (map.width / 2), map.y + (map.height / 2));
    stepped_for(AUTOHIDE_HIDE_DELAY_MS + 100ULL);
    cli_check(gui_chrome_record.state()->claim.displayed == AUTOHIDE_RIGHT, "the pointer on the map retains it");
    const Rect editor = s_window.frame.editor;
    moved(editor.x + (editor.width / 2), editor.y + (editor.height / 2));
    displayed_waited(AUTOHIDE_NONE);
    cli_check(gui_chrome_record.state()->claim.displayed == AUTOHIDE_NONE,
              "the pointer moved into the text takes the map away");
}

// the button `button` pressed at x, y as the system passes it on
static void pressed_with(int x, int y, unsigned int button)
{
    EMBED_CALL(gui_window_input_type.input, GuiWindowInputTypeCfg, .window = &s_window,
               .input = &(Input){.type = INPUT_DOWN, .x = x, .y = y, .button = button});
    stepped();
}

// the button `button` let go at x, y as the system passes it on
static void released_with(int x, int y, unsigned int button)
{
    EMBED_CALL(gui_window_input_type.input, GuiWindowInputTypeCfg, .window = &s_window,
               .input = &(Input){.type = INPUT_UP, .x = x, .y = y, .button = button});
    stepped();
}

// the caret's rectangle as the editor positions it for the frame displayed, drawn or not
static Rect caret_box(void)
{
    stepped();
    return EMBED_CALL(gui_editor_position.caret_rect, GuiEditorPositionCfg, .split = editor_framed(),
                      .place = s_window.frame.editor, .scale = s_window.frame.scale);
}

// the caret's left pixel
static int caret_x(void)
{
    return caret_box().x;
}

// the pixel `cells` cells right of the line's start `start`, each `cell` pixels wide, as the editor rounds it
static int cell_x(int start, float cell, int cells)
{
    return start + (int)(((float)cells * cell) + 0.5f);
}

// whether the pixel `x` is within a pixel of `cells` cells right of `start`
static int cell_near(int x, int start, float cell, int cells)
{
    const int gap = x - cell_x(start, cell, cells);
    return (gap >= -1) && (gap <= 1);
}

// Return the pixel of the displayed line's first cell at the frame displayed, as the editor positions it. It is the
// text's edge past the gutter, moved left by the cells the view slid past. The part of a cell the scroll is past them
// moves it left as well. The editor's rectangle moves as the keys' claim slides the edges. The check reads the start
// at the caret's own frame.
static int line_start_x(float cell)
{
    const ViewFrame *const frame = editor_frame();
    const int gutter = EMBED_CALL(gui_editor_position_cell.gutter, GuiEditorPositionCellCfg, .split = editor_framed(),
                                  .cell = cell, .scale = s_window.frame.scale);
    const float slid = (float)((frame != EMBED_NULL) ? frame->left : 0ULL) * cell;
    return (int)(((float)(s_window.frame.editor.x + gutter) - slid -
                  EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->scroll_x) +
                 0.5f);
}

// Return whether the caret is `cells` cells right of the line's start, both read at the frame displayed. If it is
// not, write the cursor, the caret and the cell beside the check.
static int caret_at_cells(float cell, int cells)
{
    const int x = caret_x();
    const int start = line_start_x(cell);
    const ViewFrame *const frame = editor_frame();
    const int near = (frame != EMBED_NULL) && cell_near(x, start, cell, cells);
    if (!near)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  caret: cursor ");
        mmgr_line_decimal(&engine_note.line, (frame != EMBED_NULL) ? frame->cursor.line : 0ULL, 1u);
        mmgr_line_put(&engine_note.line, ":");
        mmgr_line_decimal(&engine_note.line, (frame != EMBED_NULL) ? frame->cursor.col : 0ULL, 1u);
        mmgr_line_put(&engine_note.line, ", x ");
        mmgr_line_decimal_signed(&engine_note.line, x);
        mmgr_line_put(&engine_note.line, ", start ");
        mmgr_line_decimal_signed(&engine_note.line, start);
        mmgr_line_put(&engine_note.line, ", cell ");
        mmgr_line_fixed(&engine_note.line, (double)((double)cell), 3u, 0u, EMBED_FALSE);
        mmgr_line_put(&engine_note.line, ", cells ");
        mmgr_line_decimal_signed(&engine_note.line, cells);
        mmgr_line_put(&engine_note.line, ", keys ");
        mmgr_line_put(&engine_note.line, gui_caret.state()->editing ? "editing" : "not editing");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    return near;
}

// the offset of the column `column` in the frame displayed, all bits set where no frame is
static unsigned long long column_offset(unsigned int column)
{
    const ViewFrame *const frame = editor_frame();
    return (frame != EMBED_NULL) ? frame->column_offset[column] : ~0ULL;
}

// The window stepped until the column `column` has the offset `cells` or `milliseconds` pass: its offset. The edit of a
// column's line goes through the CLI, and the frame that shows it comes on a later step
static unsigned long long column_offset_waited(unsigned int column, unsigned long long cells,
                                               unsigned long long milliseconds)
{
    Wake pause = WAKE_INIT;
    const unsigned long long until = clock_milliseconds() + milliseconds;
    while ((column_offset(column) != cells) && (clock_milliseconds() < until))
    {
        stepped();
        (void)EMBED_CALL(wake_internal.wake_wait_for, WakeCtx, .wake = &pause, .milliseconds_u64 = 5ULL);
    }
    return column_offset(column);
}

static void table_checked(void)
{
    tabs_closed("grid.tsv", "a\tbb\tc\nxxxx\ty\tz\n", EMBED_NULL, EMBED_NULL);
    cli_check(tab_opened("grid.tsv"), "a tsv file opens as a table");
    const ViewFrame *const frame = editor_frame();
    cli_check((frame != EMBED_NULL) && (frame->table == '\t') && (frame->table_quote == 0u) &&
                  (frame->column_count == 3u) && (frame->column_offset[1] == 5ULL) && (frame->column_offset[2] == 8ULL),
              "the frame carries the tab delimiter and three column offsets, the second at cell 5 and the third at 8");
    // a cell's width as the glyphs give it, fractional where the face's advance is
    const float cell =
        EMBED_CALL(glyphs_face_character.cell, GlyphsFaceLetterCfg,
                   .size = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                    .pixels = (int)GUI_CODE_SIZE, .scale = s_window.frame.scale));
    key_pressed("Right");
    key_pressed("Right");
    cli_check((cell > 0.0f) && caret_at_cells(cell, 5),
              "the caret at the second field's first character is five cells right of the line's start");
    key_pressed("End");
    cli_check(caret_at_cells(cell, 9), "the caret at the line's end is at cell 9");
    cli_check((editor_frame() != EMBED_NULL) && (editor_frame()->column_offset[3] == 10ULL),
              "the offset past the last column is at cell 10");
    // the first key hides the parts at the edges, and the editor moves until their slide rests
    displayed_waited(AUTOHIDE_NONE);
    // the second column's line, at cell 8, dragged to cell 10 widens the second column from 2 cells to 5
    const int first_x = line_start_x(cell);
    // a press at the top of the window brings the bar, and the line of a column goes down the whole editor
    const int row_y = s_window.frame.editor.y + (s_window.frame.editor.height / 2);
    pressed_with(cell_x(first_x, cell, 8), row_y, BUTTON_LEFT);
    cli_check(gui_press.state()->column_drag == 2u, "a press on the second column's line grips it");
    moved(cell_x(first_x, cell, 10), row_y);
    released_with(cell_x(first_x, cell, 10), row_y, BUTTON_LEFT);
    cli_check((gui_press.state()->column_drag == 0u) && (column_offset_waited(2u, 11ULL, 3000ULL) == 11ULL),
              "the line let go leaves the third column's offset at cell 11");
}

// A middle press in the text starts a scroll that follows the pointer's distance from the press point. The pointer
// below the press point scrolls the view down each frame, and one above it scrolls it back up. The next press ends
// it. A middle button let go at the press point leaves the scroll to run. One let go after a drag past the rest
// pixels, in the window or out of it, ends the scroll. The text is the tall file the map's check opened, placed deep
// in it.
static void autoscroll_checked(void)
{
    const int displayed = editor_view_displayed();
    cli_check(displayed >= 0, "the tall file is displayed for the autoscroll");
    char key[NAME_MAX_LEN];
    if ((displayed < 0) || !editor_view_key(&(ViewAtCfg){.at = (unsigned int)displayed, .key_out = key}))
    {
        return;
    }
    // the view placed deep in the file comes to rest there first
    scroll_rested();
    const unsigned long long start = editor_view_top(&(ViewAtCfg){.key = key});
    const Rect editor = s_window.frame.editor;
    const int x = editor.x + (editor.width / 2);
    const int y = editor.y + (editor.height / 2);
    pressed_with(x, y, BUTTON_MIDDLE);
    cli_check(gui_scroll.state()->autoscroll, "a middle press in the text starts the autoscroll");
    stepped_for(200ULL);
    cli_check((editor_view_top(&(ViewAtCfg){.key = key}) == start) && (s_window.pointer.shape == POINTER_MOVE),
              "the pointer still at the press point scrolls nothing, and the compass lights no arrow");
    moved(x, y + 100);
    stepped_for(300ULL);
    const unsigned long long down = editor_view_top(&(ViewAtCfg){.key = key});
    cli_check((down > start) && (s_window.pointer.shape == POINTER_GLIDE_S),
              "the pointer held below the press point scrolls the view down, the compass's south lit");
    moved(x, y - 100);
    stepped_for(300ULL);
    cli_check((editor_view_top(&(ViewAtCfg){.key = key}) < down) && (s_window.pointer.shape == POINTER_GLIDE_N),
              "the pointer held above the press point scrolls it back up, the compass's north lit");
    unsigned int ways = 0u;
    moved(x + 100, y + 100);
    ways += (s_window.pointer.shape == POINTER_GLIDE_SE) ? 1u : 0u;
    moved(x - 100, y - 100);
    ways += (s_window.pointer.shape == POINTER_GLIDE_NW) ? 1u : 0u;
    moved(x + 100, y - 100);
    ways += (s_window.pointer.shape == POINTER_GLIDE_NE) ? 1u : 0u;
    moved(x - 100, y + 100);
    ways += (s_window.pointer.shape == POINTER_GLIDE_SW) ? 1u : 0u;
    moved(x + 100, y + 30);
    ways += (s_window.pointer.shape == POINTER_GLIDE_E) ? 1u : 0u;
    moved(x - 100, y - 30);
    ways += (s_window.pointer.shape == POINTER_GLIDE_W) ? 1u : 0u;
    moved(x + 30, y - 100);
    ways += (s_window.pointer.shape == POINTER_GLIDE_N) ? 1u : 0u;
    cli_check((ways == 7u) && (gui_scroll.state()->autoscroll_pointer_x == (x + 30)),
              "each of the eight ways lights its own arrow, a way within an eighth of a half turn of north its north");
    moved(x, y - 100);
    moved(x, y + 100);
    pressed_with(x, y + 100, BUTTON_LEFT);
    cli_check(!gui_scroll.state()->autoscroll, "the next press ends the autoscroll");
    // the scroll eases to where the autoscroll last put it, then is
    scroll_rested();
    const unsigned long long ended = editor_view_top(&(ViewAtCfg){.key = key});
    stepped_for(200ULL);
    cli_check(editor_view_top(&(ViewAtCfg){.key = key}) == ended, "the view is once it ends");
    // a click: the button let go within the rest pixels of the press point leaves the scroll to run
    pressed_with(x, y, BUTTON_MIDDLE);
    moved(x, y + GUI_AUTOSCROLL_REST_PIXELS);
    released_with(x, y + GUI_AUTOSCROLL_REST_PIXELS, BUTTON_MIDDLE);
    cli_check(gui_scroll.state()->autoscroll,
              "the middle button let go at the press point leaves the autoscroll to run");
    pressed_with(x, y, BUTTON_LEFT);
    cli_check(!gui_scroll.state()->autoscroll, "the next press ends it");
    // a drag: the pointer past the rest pixels, let go below the window's bottom edge
    pressed_with(x, y, BUTTON_MIDDLE);
    moved(x, y + 100);
    stepped_for(300ULL);
    cli_check(editor_view_top(&(ViewAtCfg){.key = key}) > ended, "the drag scrolls the view down");
    // the frame's height is a pixel count well inside an int
    const int below = (int)s_window.frame.height + 40;
    moved(x, below);
    released_with(x, below, BUTTON_MIDDLE);
    cli_check(!gui_scroll.state()->autoscroll,
              "the middle button let go after a drag ends the autoscroll, outside the window too");
    scroll_rested();
    const unsigned long long dragged = editor_view_top(&(ViewAtCfg){.key = key});
    stepped_for(200ULL);
    cli_check(editor_view_top(&(ViewAtCfg){.key = key}) == dragged, "the view is once the drag ends");
    // a middle press on the minimap starts the autoscroll as a middle press in the text does
    const Rect map = s_window.frame.map;
    const int map_x = map.x + (map.width / 2);
    const int map_y = map.y + (map.height / 2);
    pressed_with(map_x, map_y, BUTTON_MIDDLE);
    cli_check((map.width > 0) && gui_scroll.state()->autoscroll, "a middle press on the minimap starts the autoscroll");
    moved(map_x, map_y + 100);
    stepped_for(300ULL);
    cli_check(editor_view_top(&(ViewAtCfg){.key = key}) > dragged,
              "the pointer held below the minimap's press point scrolls the view down");
    pressed_with(map_x, map_y + 100, BUTTON_LEFT);
    cli_check(!gui_scroll.state()->autoscroll, "the next press ends the minimap's autoscroll");
}

static int same(const char *text, const char *required)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = text, .other = required, .cap = POOL_BYTES});
}

// A rest on a button shows its tip. The pointer moved onto the first tool shows nothing at once. As TIP_REST_MS
// pass, it shows the tool's label and keys in a box under the button. Moved onto the minimize control, it shows the
// control's name. Moved into the text, the tip goes. A press on a button whose tip shows takes the tip away.
static void tips_checked(void)
{
    const Tip *const tip = EMBED_CALL(window_tip_read.state, TipCfg);
    const Rect tool =
        EMBED_CALL(window_side_menu.button, SideMenuCfg, .side_menu_read = &gui_chrome_record.state()->side_menu,
                   .frame = &s_window.frame, .at = 0u);
    moved(tool.x + (tool.width / 2), tool.y + (tool.height / 2));
    cli_check(!tip->displayed, "a tip waits for the rest on the button");
    stepped_for(TIP_REST_MS + 100ULL);
    cli_check(tip->displayed, "the rest on a tool shows its tip");
    cli_check((tip->label != EMBED_NULL) && same(tip->label, command_line_message(cli_view_tools[0].label)),
              "the tip carries the tool's label");
    cli_check((tip->keys != EMBED_NULL) && same(tip->keys, "Ctrl+Shift+E"),
              "the tip carries the keys of the catalog row of the tool's command");
    // The box's rectangle comes from a drawn frame. The check draws one to read it.
    EMBED_CALL(gui_window_table.draw, GuiWindowCfg, .window = &s_window);
    cli_check((tip->rect.width > 0) && (tip->rect.x >= tool.x + tool.width) && (tip->rect.y < tool.y + tool.height) &&
                  (tip->rect.y + tip->rect.height > tool.y),
              "a side_menu tool's tip is at the button's right, on its row");
    const Rect minimize =
        EMBED_CALL(window_controls.rect, ControlsCfg, .frame = &s_window.frame, .which = CONTROL_MINIMIZE);
    moved(minimize.x + (minimize.width / 2), minimize.y + (minimize.height / 2));
    cli_check(!tip->displayed, "the pointer moved onto another button starts the rest again");
    stepped_for(TIP_REST_MS + 100ULL);
    cli_check(tip->displayed && (tip->label != EMBED_NULL) && same(tip->label, "Minimize"),
              "the rest on the minimize control names it");
    const Rect editor = s_window.frame.editor;
    moved(editor.x + (editor.width / 2), editor.y + (editor.height / 2));
    cli_check(!tip->displayed && (tip->label == EMBED_NULL), "the tip goes as the pointer leaves the button");
    moved(tool.x + (tool.width / 2), tool.y + (tool.height / 2));
    stepped_for(TIP_REST_MS + 100ULL);
    cli_check(tip->displayed, "the tip shows again on the tool");
    pressed_with(tool.x + (tool.width / 2), tool.y + (tool.height / 2), BUTTON_LEFT);
    cli_check(!tip->displayed, "a press takes the tip away");
    released_with(tool.x + (tool.width / 2), tool.y + (tool.height / 2), BUTTON_LEFT);
    moved(editor.x + (editor.width / 2), editor.y + (editor.height / 2));
    // The window without the focus: a rest on a tool still lights it and shows its tip. The rest is long past the
    // side pane's own waits.
    EMBED_CALL(gui_window_input_type.input, GuiWindowInputTypeCfg, .window = &s_window,
               .input = &(Input){.type = INPUT_BLUR});
    stepped();
    moved(tool.x + (tool.width / 2), tool.y + (tool.height / 2));
    stepped_for(TIP_REST_MS + 100ULL);
    cli_check(tip->displayed, "the rest on a tool shows its tip while the window lacks the focus");
    stepped_for(1500ULL);
    cli_check(tip->displayed && (gui_chrome_record.state()->side_menu.pointed == 0),
              "the tip is and the tool stays lit through a longer rest without the focus");
    EMBED_CALL(gui_window_input_type.input, GuiWindowInputTypeCfg, .window = &s_window,
               .input = &(Input){.type = INPUT_FOCUS});
    moved(editor.x + (editor.width / 2), editor.y + (editor.height / 2));
    stepped();
}

// The bar's tools before the controls. The pointer on the Preferences tool lights it, and at rest names it with its
// keys. A press on it opens Preferences. The pointer off it unlights it. A press on Notifications presses the status
// bar's notice and leaves the window located.
static void bar_tools_checked(void)
{
    const Tip *const tip = EMBED_CALL(window_tip_read.state, TipCfg);
    const Rect preferences =
        EMBED_CALL(window_top_menu.tool_rect, TopMenuCfg, .frame = &s_window.frame, .which = TOP_MENU_TOOL_PREFERENCES);
    cli_check((preferences.width > 0) && (preferences.x + preferences.width < s_window.frame.controls.x),
              "the Preferences tool is before the controls");
    const int x = preferences.x + (preferences.width / 2);
    const int y = preferences.y + (preferences.height / 2);
    moved(x, y);
    cli_check(gui_chrome_record.state()->top_menu_tool_pointed == TOP_MENU_TOOL_PREFERENCES,
              "the pointer on the Preferences tool lights it");
    stepped_for(TIP_REST_MS + 100ULL);
    cli_check(tip->displayed && (tip->label != EMBED_NULL) && same(tip->label, "Preferences") &&
                  (tip->keys != EMBED_NULL) && same(tip->keys, "Ctrl+,"),
              "the rest on the Preferences tool names it with its keys");
    pressed_with(x, y, BUTTON_LEFT);
    released_with(x, y, BUTTON_LEFT);
    cli_check(gui_preferences_record.state()->preferences.displayed,
              "a press on the Preferences tool opens Preferences");
    EMBED_CALL(gui_window_table.preferences_close, GuiWindowCfg, .window = &s_window);
    stepped();
    cli_check(!gui_preferences_record.state()->preferences.displayed, "Preferences closed again");
    const Rect editor = s_window.frame.editor;
    moved(editor.x + (editor.width / 2), editor.y + (editor.height / 2));
    cli_check(gui_chrome_record.state()->top_menu_tool_pointed == TOP_MENU_TOOL_NONE,
              "the pointer off the tools lights none");
    const Rect bell = EMBED_CALL(window_top_menu.tool_rect, TopMenuCfg, .frame = &s_window.frame,
                                 .which = TOP_MENU_TOOL_NOTIFICATIONS);
    pressed_with(bell.x + (bell.width / 2), bell.y + (bell.height / 2), BUTTON_LEFT);
    released_with(bell.x + (bell.width / 2), bell.y + (bell.height / 2), BUTTON_LEFT);
    stepped();
    cli_check(!s_window.closing, "a press on Notifications leaves the window located");
    moved(editor.x + (editor.width / 2), editor.y + (editor.height / 2));
}

// View, Open Tool Window in a Window. The tool's pane goes into a window of its own, and the system sizes that window.
// The window draws the pane into its own raster. The check reads what a pixel of it is on. A press on its close mark
// puts the tool back in the side.
//
// The word jobs floats the Runs tool. The terminal floats with its tabs and screens, and a closed panel ends its float
static void floated_window_checked(void)
{
    const int side_before = gui_chrome_record.state()->side_menu.panes->displayed;
    const int foot_before = gui_chrome_record.state()->side_menu.panes->foot;
    cli_check(asked("float", "explorer") && (cli_view_panes()->floated >= 0) &&
                  cellul.eq(&(CatenaFinitaCfg){
                      .src = cli_view_tools[cli_view_panes()->floated].name, .other = "explorer", .cap = 32ULL}) &&
                  ((gui_chrome_record.state()->side_menu.panes->displayed != cli_view_panes()->floated) ||
                   gui_chrome_record.state()->side_menu.panes->collapsed),
              "float explorer takes the explorer out of the side into a window of its own");
    const int explorer = cli_view_panes()->floated;
    EMBED_CALL(gui_window_floated.resize, GuiWindowWidthCfg, .window = &s_window, .width = 380u, .height = 640u,
               .system_scale = SCALE_ONE);
    cli_check((gui_floated.state()->width == 380u) && (gui_floated.state()->height == 640u) &&
                  gui_floated.state()->pending &&
                  (EMBED_CALL(gui_floated_raster.raster, FloatedRasterCfg)->pixels != EMBED_NULL),
              "the floated window sized by the system owes a frame and has its raster");
    EMBED_CALL(gui_window_floated.draw, GuiWindowCfg, .window = &s_window);
    unsigned int drawn = 0u;
    for (unsigned int at = 0u; at < (380u * 640u); at += 97u)
    {
        drawn |=
            EMBED_CALL(gui_floated_raster.raster, FloatedRasterCfg)
                ->pixels[((at / 380u) * EMBED_CALL(gui_floated_raster.raster, FloatedRasterCfg)->width) + (at % 380u)];
    }
    cli_check(!gui_floated.state()->pending && (drawn != 0u), "the floated pane drawn into its raster owes no frame");
    Rect client[WINDOW_HIT_CLIENTS];
    ViewHits hits = {.client = client};
    EMBED_CALL(gui_window_floated.hits, GuiWindowHitsCfg, .window = &s_window, .hits = &hits);
    const Rect close = client[0];
    const int head = hits.caption.height / 2;
    cli_check((EMBED_CALL(gui_window_floated.hit, GuiWindowInputCfg, .window_read = &s_window,
                          .input = &(Input){.x = 60, .y = head}) == HIT_CAPTION) &&
                  (EMBED_CALL(gui_window_floated.hit, GuiWindowInputCfg, .window_read = &s_window,
                              .input = &(Input){.x = close.x + (close.width / 2), .y = close.y + (close.height / 2)}) ==
                   HIT_CLIENT) &&
                  (EMBED_CALL(gui_window_floated.hit, GuiWindowInputCfg, .window_read = &s_window,
                              .input = &(Input){.x = 190, .y = 320}) == HIT_CLIENT) &&
                  (EMBED_CALL(gui_window_floated.hit, GuiWindowInputCfg, .window_read = &s_window,
                              .input = &(Input){.x = 1, .y = 320}) == HIT_LEFT),
              "the floated window's title row moves it, its edge resizes it, and its close mark and body are its own");
    const int x = close.x + (close.width / 2);
    const int y = close.y + (close.height / 2);
    EMBED_CALL(gui_window_floated.input, GuiWindowInputTypeCfg, .window = &s_window,
               .input = &(Input){.type = INPUT_MOVED, .x = x, .y = y});
    cli_check(gui_floated.state()->pointer.shown, "the pointer over the floated window shows on its own surface");
    EMBED_CALL(gui_window_floated.input, GuiWindowInputTypeCfg, .window = &s_window,
               .input = &(Input){.type = INPUT_DOWN, .x = x, .y = y, .button = BUTTON_LEFT});
    // the side's rest collapses the pane at a later step, as the pointer never comes to it
    cli_check((cli_view_panes()->floated == SIDE_MENU_NONE) &&
                  (gui_chrome_record.state()->side_menu.panes->displayed == explorer) &&
                  !gui_chrome_record.state()->side_menu.panes->collapsed,
              "a press on its close mark puts the explorer back in the side");
    stepped();
    cli_check(asked("float", "jobs") && (cli_view_panes()->floated >= 0) &&
                  cellul.eq(&(CatenaFinitaCfg){
                      .src = cli_view_tools[cli_view_panes()->floated].name, .other = "runs", .cap = 32ULL}),
              "float jobs floats the Runs tool");
    cli_check(asked("float", "jobs") && (cli_view_panes()->floated == SIDE_MENU_NONE),
              "and float jobs again puts it back");
    const int panel_before = gui_terminal.state()->panel.open;
    cli_check(asked("float", "terminal") && (cli_view_panes()->floated >= 0) &&
                  cellul.eq(&(CatenaFinitaCfg){
                      .src = cli_view_tools[cli_view_panes()->floated].name, .other = "terminal", .cap = 32ULL}) &&
                  gui_terminal.state()->panel.open,
              "float terminal floats the terminal, and its panel is open for the floated window");
    EMBED_CALL(gui_window_floated.resize, GuiWindowWidthCfg, .window = &s_window, .width = 380u, .height = 640u,
               .system_scale = SCALE_ONE);
    const Rect views = gui_floated.state()->frame.terminal_views;
    cli_check((views.y > gui_floated.state()->frame.terminal.y) && (views.height > 0) && (views.width == 380),
              "the floated terminal's screens are under its title row and its tabs");
    EMBED_CALL(gui_window_floated.draw, GuiWindowCfg, .window = &s_window);
    unsigned int screen = 0u;
    for (int row = views.y; row < (views.y + views.height); row += 7)
    {
        screen |=
            EMBED_CALL(gui_floated_raster.raster, FloatedRasterCfg)
                ->pixels[((unsigned int)row * EMBED_CALL(gui_floated_raster.raster, FloatedRasterCfg)->width) + 190u];
    }
    cli_check(!gui_floated.state()->pending && (screen != 0u), "the floated terminal draws into its raster");
    cli_check(asked("float", "terminal") && (cli_view_panes()->floated == SIDE_MENU_NONE) &&
                  gui_terminal.state()->panel.open,
              "and float terminal again puts it back in the main window's panel");
    cli_check(asked("float", "terminal") && asked("toggle", EMBED_NULL) && !gui_terminal.state()->panel.open &&
                  (cli_view_panes()->floated == SIDE_MENU_NONE),
              "a closed panel ends the terminal's float");
    if (panel_before)
    {
        (void)asked("toggle", EMBED_NULL);
    }
    // the side and the panel as the check found them
    const char *const side_words[2] = {(side_before >= 0) ? cli_view_tools[side_before].name : "explorer",
                                       (side_before >= 0) ? "on" : "off"};
    (void)asked_words("pane-show", side_words, 2u);
    if (foot_before < 0)
    {
        const char *const runs_off[2] = {"runs", "off"};
        (void)asked_words("pane-show", runs_off, 2u);
    }
    // the side's slide runs to its end, and the next check finds the window at rest
    stepped_for(2000ULL);
}

// Preferences' own window. The system sizes it. It owes a frame until the window draws it into its own raster. The
// check reads what a pixel of it is on. A press on a section's tab in it shows that section.
static void preferences_window_checked(void)
{
    key_pressed("Ctrl+,");
    cli_check(gui_preferences_record.state()->preferences.displayed, "Ctrl+, opens Preferences");
    EMBED_CALL(gui_window_width.preferences_resize, GuiWindowWidthCfg, .window = &s_window, .width = 900u,
               .height = 700u, .system_scale = SCALE_ONE);
    cli_check((gui_preferences_record.state()->preferences.width == 900u) &&
                  (gui_preferences_record.state()->preferences.height == 700u) &&
                  gui_preferences_record.state()->pending &&
                  (EMBED_CALL(window_preferences_view.raster, WindowPreferencesViewCfg)->pixels != EMBED_NULL),
              "Preferences sized by the system owes a frame and has its raster");
    EMBED_CALL(gui_window_table.preferences_draw, GuiWindowCfg, .window = &s_window);
    unsigned int drawn = 0u;
    for (unsigned int at = 0u; at < (900u * 700u); at += 97u)
    {
        drawn |=
            EMBED_CALL(window_preferences_view.raster, WindowPreferencesViewCfg)
                ->pixels[((at / 900u) * EMBED_CALL(window_preferences_view.raster, WindowPreferencesViewCfg)->width) +
                         (at % 900u)];
    }
    cli_check(!gui_preferences_record.state()->pending && (drawn != 0u),
              "Preferences drawn into its raster owes no frame");
    const Rect close = EMBED_CALL(window_preferences_row.close_rect, WindowPreferencesRowCfg,
                                  .preferences_read = &gui_preferences_record.state()->preferences);
    const Rect second = EMBED_CALL(window_preferences_palette_values.section_rect, WindowPreferencesPaletteValuesCfg,
                                   .preferences_read = &gui_preferences_record.state()->preferences, .at = 1u);
    cli_check((EMBED_CALL(cli_window_input.preferences_hit, GuiWindowInputCfg, .window_read = &s_window,
                          .input = &(Input){.x = 450, .y = 1}) == HIT_TOP) &&
                  (EMBED_CALL(cli_window_input.preferences_hit, GuiWindowInputCfg, .window_read = &s_window,
                              .input = &(Input){.x = close.x + (close.width / 2), .y = close.y + (close.height / 2)}) ==
                   HIT_CLIENT) &&
                  (EMBED_CALL(cli_window_input.preferences_hit, GuiWindowInputCfg, .window_read = &s_window,
                              .input = &(Input){.x = second.x + (second.width / 2),
                                                .y = second.y + (second.height / 2)}) == HIT_CLIENT) &&
                  (EMBED_CALL(cli_window_input.preferences_hit, GuiWindowInputCfg, .window_read = &s_window,
                              .input = &(Input){.x = 450, .y = 350}) == HIT_CLIENT),
              "Preferences' top edge resizes it, and its close mark, its tabs and its body are its own");
    const int x = second.x + (second.width / 2);
    const int y = second.y + (second.height / 2);
    EMBED_CALL(gui_window_input_type.preferences_input, GuiWindowInputTypeCfg, .window = &s_window,
               .input = &(Input){.type = INPUT_DOWN, .x = x, .y = y, .button = BUTTON_LEFT});
    EMBED_CALL(gui_window_input_type.preferences_input, GuiWindowInputTypeCfg, .window = &s_window,
               .input = &(Input){.type = INPUT_UP, .x = x, .y = y, .button = BUTTON_LEFT});
    stepped();
    cli_check(gui_preferences_record.state()->preferences.section == 1u,
              "a press on the second section's tab shows that section");
    cli_check(gui_preferences_record.state()->pointer.shown,
              "the pointer over Preferences shows on Preferences' surface");
    EMBED_CALL(gui_window_table.preferences_close, GuiWindowCfg, .window = &s_window);
    stepped();
    cli_check(!gui_preferences_record.state()->preferences.displayed, "Preferences closed again");
    // a closed window sends no leave: the close itself takes its pointer off, and the main window's pointer follows
    cli_check(!gui_preferences_record.state()->pointer.shown, "Preferences closed takes its pointer off with it");
}

// the inputs the window's own pointer drove, each taken as the view's thread takes the system's own
static void driven_taken(void)
{
    for (unsigned int at = 0u; at < window_hands.state()->driven_count; at += 1u)
    {
        EMBED_CALL(gui_window_input_type.input, GuiWindowInputTypeCfg, .window = &s_window,
                   .input = &window_hands.state()->driven[at]);
    }
    EMBED_CALL(window_hands.cut, WindowHandsCfg, .count = 0u);
    stepped();
}

// whether the window's last answer reads `text` whole
static int answered_is(const char *text)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = s_ask.answer.text, .other = text, .cap = POOL_BYTES});
}

// The mouse's own motion while the window reads raw input. Each relative input adds its counts to the window's sums,
// across and down apart. No relative input moves the window's pointer.
static void raw_checked(void)
{
    const int x = s_window.pointer.x;
    const int y = s_window.pointer.y;
    (void)asked("raw", "read");
    for (unsigned int at = 0u; at < 10u; at += 1u)
    {
        EMBED_CALL(gui_window_input_type.input, GuiWindowInputTypeCfg, .window = &s_window,
                   .input = &(Input){.type = INPUT_RELATIVE, .x = 5, .y = -3});
    }
    stepped();
    cli_check(asked("raw", "read") && answered_is("50 -30") && (s_window.pointer.x == x) && (s_window.pointer.y == y),
              "ten relative inputs of 5 across and 3 up add up to 50 and -30, and the pointer stays where it is");
}

// The pointer the window draws. The checks read its shape over the text, over a tool of the bar and on the border.
// They read the sprite in the drawn frame, the pointer off the window on a leave, and the inputs the interface's
// pointer command drives.
static void pointer_checked(void)
{
    tabs_closed("pointed.txt", "one two three four five six seven eight nine ten\nsecond line of text\n", EMBED_NULL,
                EMBED_NULL);
    cli_check(tab_opened("pointed.txt"), "a file of text opens for the pointer");
    const Rect editor = s_window.frame.editor;
    const int text_x = editor.x + (editor.width / 2);
    const int text_y = editor.y + (editor.height / 2);
    moved(text_x, text_y);
    cli_check(s_window.pointer.shown && (s_window.pointer.shape == POINTER_TEXT) && (s_window.pointer.x == text_x),
              "over the text the pointer is the beam at the pointer's place");
    // The pointer is on a surface of its own, and a frame draws none of it. The frame's pixel at the beam's hot point
    // is the text's. A beam drawn over a copy of the frame changes that pixel, and the frame with the beam there does
    // not.
    EMBED_CALL(gui_window_table.draw, GuiWindowCfg, .window = &s_window);
    const unsigned int hot = ((unsigned int)text_y * s_window.raster->width) + (unsigned int)text_x;
    const Color framed = s_window.raster->pixels[hot];
    (void)EMBED_CALL(pointer_raster.draw, PointerRasterCfg, .pointer = &s_window.pointer, .raster = s_window.raster,
                     .palette = s_window.palette, .scale = s_window.frame.scale);
    const Color glassed = s_window.raster->pixels[hot];
    EMBED_CALL(gui_window_table.draw, GuiWindowCfg, .window = &s_window);
    cli_check((glassed != framed) && (s_window.raster->pixels[hot] == framed),
              "a frame draws no pointer: its pixel at the beam's hot point is the text's alone");
    const Rect tool =
        EMBED_CALL(window_top_menu.tool_rect, TopMenuCfg, .frame = &s_window.frame, .which = TOP_MENU_TOOL_PREFERENCES);
    moved(tool.x + (tool.width / 2), tool.y + (tool.height / 2));
    cli_check(s_window.pointer.shape == POINTER_HAND, "over a tool of the bar the pointer is the hand");
    moved(1, editor.y + (editor.height / 2));
    cli_check(s_window.pointer.shape == POINTER_RESIZE_EW, "on the left border the pointer is the arrow both ways");
    cli_check(asked("run-view", EMBED_NULL) && (gui_chrome_record.state()->side_menu.panes->foot != SIDE_MENU_NONE),
              "the Run tool opens its pane at the foot");
    stepped();
    const Rect foot = s_window.frame.terminal;
    moved(foot.x + (foot.width / 2), foot.y);
    cli_check((foot.height > 0) && (s_window.pointer.shape == POINTER_RESIZE_NS),
              "on the foot pane's top line the pointer is the arrow up and down");
    cli_check(asked("run-view", EMBED_NULL) && (gui_chrome_record.state()->side_menu.panes->foot == SIDE_MENU_NONE),
              "and the Run tool closes its pane again");
    stepped();
    EMBED_CALL(gui_window_input_type.input, GuiWindowInputTypeCfg, .window = &s_window, .input = LEFT_INPUT());
    cli_check(!s_window.pointer.shown, "a leave takes the pointer off the window");

    const char *const place[2] = {"300", "260"};
    cli_check(asked_words("pointer", place, 2u) && (window_hands.state()->driven_count == 1u) &&
                  (window_hands.state()->driven[0].type == INPUT_MOVED) && (window_hands.state()->driven[0].x == 300) &&
                  window_hands.state()->own,
              "the pointer command queues a move to its place, the window's own pointer on");
    const char *const click[2] = {"click", "right"};
    cli_check(asked_words("pointer", click, 2u) && (window_hands.state()->driven_count == 4u) &&
                  (window_hands.state()->driven[1].type == INPUT_DOWN) &&
                  (window_hands.state()->driven[2].type == INPUT_UP) &&
                  (window_hands.state()->driven[3].type == INPUT_MENU) &&
                  (window_hands.state()->driven[2].button == BUTTON_RIGHT) &&
                  (window_hands.state()->driven[1].button == BUTTON_RIGHT) &&
                  (window_hands.state()->driven[1].x == 300) && (window_hands.state()->driven[1].y == 260),
              "a right click queues a press, its release, then the menu's gesture, where the queued move puts the "
              "pointer");
    EMBED_CALL(window_hands.cut, WindowHandsCfg, .count = 1u);
    driven_taken();
    cli_check(s_window.pointer.shown && (s_window.pointer.x == 300) && (s_window.pointer.y == 260),
              "the queued move taken puts the pointer at its place");
    const char *const drag[5] = {"drag", "320", "280", "340", "300"};
    cli_check(asked_words("pointer", drag, 5u) && (window_hands.state()->driven_count == 4u) &&
                  (window_hands.state()->driven[0].type == INPUT_DOWN) &&
                  (window_hands.state()->driven[1].type == INPUT_MOVED) && (window_hands.state()->driven[2].x == 340) &&
                  (window_hands.state()->driven[3].type == INPUT_UP) && (window_hands.state()->driven[3].y == 300),
              "a drag queues a press, a move to each place and a release at the last");
    EMBED_CALL(window_hands.cut, WindowHandsCfg, .count = 0u);
    const char *const wheel[3] = {"wheel", "up", "2"};
    cli_check(asked_words("pointer", wheel, 3u) && (window_hands.state()->driven_count == 1u) &&
                  (window_hands.state()->driven[0].type == INPUT_WHEEL) &&
                  (window_hands.state()->driven[0].rows == -2) &&
                  (window_hands.state()->driven[0].wheel_down == (-2 * WHEEL_UNITS)),
              "the wheel up queues its notches toward the top");
    EMBED_CALL(window_hands.cut, WindowHandsCfg, .count = 0u);
    const char *const wrong[2] = {"wheel", "sideways"};
    cli_check(!asked_words("pointer", wrong, 2u) && (window_hands.state()->driven_count == 0u),
              "words the pointer command does not know queue nothing");
    cli_check(asked("pointer", "off") && !window_hands.state()->own, "off gives the pointer back to the system");

    // A move to a control by its name goes at once if the speed is 0. The checks move to the strip's Run tool, a
    // window control, a menu by its title and a tab by its name. Each move ends at the middle of the control's
    // rectangle. The window refuses a type it does not know.
    unsigned int run_tool = cli_view_tools_count;
    for (unsigned int at = 0u; at < cli_view_tools_count; at += 1u)
    {
        run_tool = same(cli_view_tools[at].name, "run") ? at : run_tool;
    }
    const Rect run_button =
        EMBED_CALL(window_side_menu.button, SideMenuCfg, .side_menu_read = &gui_chrome_record.state()->side_menu,
                   .frame = &s_window.frame, .at = run_tool);
    EMBED_CALL(window_hands.cut, WindowHandsCfg, .count = 0u);
    const char *const to_tool[5] = {"to", "tool", "run", "--speed", "0"};
    cli_check(asked_words("pointer", to_tool, 5u) && (window_hands.state()->driven_count == 1u) &&
                  (window_hands.state()->driven[0].type == INPUT_MOVED) &&
                  (window_hands.state()->driven[0].x == run_button.x + (run_button.width / 2)) &&
                  (window_hands.state()->driven[0].y == run_button.y + (run_button.height / 2)),
              "to tool run queues a move to the middle of the Run tool's button");
    const Rect close_box =
        EMBED_CALL(window_controls.rect, ControlsCfg, .frame = &s_window.frame, .which = CONTROL_CLOSE);
    EMBED_CALL(window_hands.cut, WindowHandsCfg, .count = 0u);
    const char *const to_control[5] = {"to", "control", "close", "--speed", "0"};
    cli_check(asked_words("pointer", to_control, 5u) && (window_hands.state()->driven_count == 1u) &&
                  (window_hands.state()->driven[0].x == close_box.x + (close_box.width / 2)) &&
                  (window_hands.state()->driven[0].y == close_box.y + (close_box.height / 2)),
              "to control close queues a move to the middle of the close control");
    const Rect file_title = gui_chrome_menubar.state()->title[0].rect;
    EMBED_CALL(window_hands.cut, WindowHandsCfg, .count = 0u);
    const char *const to_menu[5] = {"to", "menu", "File", "--speed", "0"};
    cli_check(asked_words("pointer", to_menu, 5u) && (window_hands.state()->driven_count == 1u) &&
                  EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = file_title,
                             .x = window_hands.state()->driven[0].x, .y = window_hands.state()->driven[0].y),
              "to menu File queues a move inside the File title");
    // An item goes by the command it runs. With no menu open, the move goes to the title of the menu that holds it
    EMBED_CALL(window_hands.cut, WindowHandsCfg, .count = 0u);
    const char *const to_title[5] = {"to", "item", "create-file", "--speed", "0"};
    cli_check(asked_words("pointer", to_title, 5u) && (window_hands.state()->driven_count == 1u) &&
                  EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = file_title,
                             .x = window_hands.state()->driven[0].x, .y = window_hands.state()->driven[0].y),
              "to item create-file with no menu open queues a move inside the File title that holds it");
    // In the open menu, the move goes to the row whose items hold it, and to an item's own row where the menu shows it
    menus_title_open(&(MenusCfg){.at = 0u, .marked = 0});
    EMBED_CALL(gui_chrome_menubar.menus_layout, WindowMenubarBarCfg, .frame = &s_window.frame);
    EMBED_CALL(window_hands.cut, WindowHandsCfg, .count = 0u);
    cli_check(asked_words("pointer", to_title, 5u) && (window_hands.state()->driven_count == 1u) &&
                  EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                             .rect = gui_chrome_menubar.state()->menu_rect[0], .x = window_hands.state()->driven[0].x,
                             .y = window_hands.state()->driven[0].y) &&
                  (window_hands.state()->driven[0].y <
                   gui_chrome_menubar.state()->menu_rect[0].y + (gui_chrome_menubar.state()->menu_rect[0].height / 4)),
              "with File open, it queues a move to the New row near the menu's top, whose items hold it");
    EMBED_CALL(window_hands.cut, WindowHandsCfg, .count = 0u);
    const char *const to_item[5] = {"to", "item", "save-all", "--speed", "0"};
    cli_check(asked_words("pointer", to_item, 5u) && (window_hands.state()->driven_count == 1u) &&
                  EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                             .rect = gui_chrome_menubar.state()->menu_rect[0], .x = window_hands.state()->driven[0].x,
                             .y = window_hands.state()->driven[0].y),
              "to item save-all queues a move inside the open File menu");
    EMBED_CALL(window_hands.cut, WindowHandsCfg, .count = 0u);
    const char *const to_shut[5] = {"to", "item", "nowhere-command", "--speed", "0"};
    cli_check(!asked_words("pointer", to_shut, 5u) && (window_hands.state()->driven_count == 0u),
              "an item no open menu holds is refused");
    menus_close(&(MenusCfg){.level = 0u});
    stepped();
    EMBED_CALL(window_hands.cut, WindowHandsCfg, .count = 0u);
    const char *const to_tab[5] = {"to", "tab", "pointed.txt", "--speed", "0"};
    cli_check(asked_words("pointer", to_tab, 5u) && (window_hands.state()->driven_count == 1u) &&
                  EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = s_window.frame.tabs,
                             .x = window_hands.state()->driven[0].x, .y = window_hands.state()->driven[0].y),
              "to tab pointed.txt queues a move inside the tabs row");
    EMBED_CALL(window_hands.cut, WindowHandsCfg, .count = 0u);
    const char *const to_nowhere[3] = {"to", "nowhere", "x"};
    cli_check(!asked_words("pointer", to_nowhere, 3u) && (window_hands.state()->driven_count == 0u),
              "a type the window does not know is refused");

    // At a speed, the pointer moves one frame at a time. Each step moves it no further than the speed covers. The
    // glide ends at the control's middle.
    const char *const far_place[2] = {"1000", "800"};
    (void)asked_words("pointer", far_place, 2u);
    driven_taken();
    const char *const to_slow[5] = {"to", "tool", "run", "--speed", "400"};
    cli_check(asked_words("pointer", to_slow, 5u) && window_hands.state()->glide[0].active &&
                  (window_hands.state()->glide[0].speed == 400u),
              "to tool run at a speed starts a glide at that speed");
    stepped_for(50ULL);
    driven_taken();
    cli_check(window_hands.state()->glide[0].active && (s_window.pointer.x < 1000) &&
                  (s_window.pointer.x > run_button.x + run_button.width),
              "the first steps move the pointer part of the way");
    for (unsigned int frame = 0u; (frame < 400u) && window_hands.state()->glide[0].active; frame += 1u)
    {
        stepped_for(10ULL);
        driven_taken();
    }
    // The step that ends the glide queues its last move after the suite takes the inputs before it.
    driven_taken();
    cli_check(!window_hands.state()->glide[0].active && (s_window.pointer.x == run_button.x + (run_button.width / 2)) &&
                  (s_window.pointer.y == run_button.y + (run_button.height / 2)),
              "the glide ends with the pointer at the middle of the Run tool's button");
    // Put the pointer back where the hands' checks expect it, and give it back to the system.
    (void)asked_words("pointer", place, 2u);
    driven_taken();
    (void)asked("pointer", "off");

    // the hands: pointers beside the window's own, each named through --as
    const char *const named[4] = {"--as", "robot", "120", "80"};
    cli_check(asked_words("pointer", named, 4u) && (window_hands.state()->driven_count == 1u) &&
                  (window_hands.state()->driven[0].hand == 1u) && (window_hands.state()->driven[0].x == 120) &&
                  window_hands.state()->hands[0].used,
              "--as names a hand: the move queues on the hand, which takes the first free record");
    driven_taken();
    cli_check(window_hands.state()->hands[0].shown && (window_hands.state()->hands[0].x == 120) &&
                  (window_hands.state()->hands[0].y == 80) && !window_hands.state()->own && (s_window.pointer.x == 300),
              "the hand's move taken puts the hand at its place and leaves the window's own pointer alone");
    const char *const other[4] = {"--as", "teacher", "200", "90"};
    cli_check(asked_words("pointer", other, 4u) && (window_hands.state()->driven[0].hand == 2u) &&
                  window_hands.state()->hands[1].used,
              "a second name takes the second hand");
    driven_taken();
    const char *const again[3] = {"--as", "robot", "click"};
    cli_check(asked_words("pointer", again, 3u) && (window_hands.state()->driven_count == 2u) &&
                  (window_hands.state()->driven[0].hand == 1u) &&
                  (window_hands.state()->driven[0].type == INPUT_DOWN) && (window_hands.state()->driven[0].x == 120) &&
                  (window_hands.state()->driven[0].y == 80),
              "a hand named again is the same hand, and its click is where that hand is");
    driven_taken();
    cli_check((window_hands.state()->hands[0].x == 120) && (window_hands.state()->hands[1].x == 200),
              "each hand keeps its own place");
    static Color marked[POINTER_PICTURE_MAX];
    static Color other_marked[POINTER_PICTURE_MAX];
    EMBED_CALL(pointer_hand.bake, PointerHandCfg, .shape = POINTER_ARROW, .scale = s_window.frame.scale,
               .palette = s_window.palette, .fill = s_window.palette->mark[0], .picture = marked);
    EMBED_CALL(pointer_hand.bake, PointerHandCfg, .shape = POINTER_ARROW, .scale = s_window.frame.scale,
               .palette = s_window.palette, .fill = s_window.palette->mark[1], .picture = other_marked);
    const Rect hand_rect = EMBED_CALL(pointer_hand.rect, PointerHandCfg, .shape = POINTER_ARROW,
                                      .scale = s_window.frame.scale, .x = 120, .y = 80);
    int differs = 0;
    for (int at = 0; at < (hand_rect.width * hand_rect.height); at += 1)
    {
        differs = differs || (marked[at] != other_marked[at]);
    }
    cli_check(differs && (hand_rect.width > 0) && (hand_rect.x <= 120) && (120 < (hand_rect.x + hand_rect.width)) &&
                  (hand_rect.y <= 80) && (80 < (hand_rect.y + hand_rect.height)),
              "a hand's picture is baked in its own mark, and its rectangle holds its hot point");
    const char *const gone[3] = {"--as", "robot", "off"};
    cli_check(asked_words("pointer", gone, 3u) && !window_hands.state()->hands[0].used &&
                  !window_hands.state()->hands[0].shown && window_hands.state()->hands[1].used,
              "off takes the named hand away and leaves the other");
    const char *const other_gone[3] = {"--as", "teacher", "off"};
    cli_check(asked_words("pointer", other_gone, 3u) && !window_hands.state()->hands[1].used,
              "the other hand goes the same way");
}

// The sessions that reach other hosts' windows, as text. With none, the list says so, and the window refuses a leave
// with why. If ORIOR_IMP names a far end of impero's, the check joins it as a host and lists it. It sends a command
// that reaches this window itself through its own door, and that answers under the host's name. Then it leaves the
// host.
static void sessions_checked(void)
{
    cli_check(asked("sessions", EMBED_NULL) && answered_is("no sessions"),
              "with no session the list answers no sessions");
    cli_check(!asked("session-leave", "nobody") && answered_is("no session is open on nobody"),
              "leaving a host with no session is refused with why");
    char imp[PATH_MAX_LEN];
    if (!EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_IMP",
                    .value_out = imp, .capacity = EMBED_SIZEOF(imp)))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  sessions: no impero is named by ORIOR_IMP, the far end is not checked");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return;
    }
    const char *const words[4] = {imp, "sessions", "relay", EMBED_NULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    cli_check(
        EMBED_CALL(cli_sessions.join_words, CliSessionsCfg, .address = "self", .words = words, .err_msg = &err_msg),
        "a far end of impero's joins as a host");
    // the join's answer, given through the module since no door command holds it
    char text[ERR_MSG_MAX_LEN];
    VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
    int done = 0;
    while (!EMBED_CALL(cli_sessions.step, CliSessionsCfg, .out = &line, .done = &done))
    {
    }
    cli_check(asked("sessions", EMBED_NULL) && answered_is("self"), "the list names the host");
    const char *const sent[3] = {"help", "telemetry", "on"};
    cli_check(
        asked_words("session-send", sent, 3u) && answered_is("self: "),
        "a command sent to every host reaches this window through its own door and answers under the host's name");
    // The door macros. The door records steps as it runs them, and the sessions replay them on the host. Each pointer
    // step goes on a hand of the sender's name.
    cli_check(!asked("door-stop", EMBED_NULL) && answered_is("no macro records"),
              "stopping with no recording is refused with why");
    cli_check(asked("door-record", "walk") && answered_is("recording walk"),
              "a door macro starts recording under its name");
    const char *const first[2] = {"130", "90"};
    const char *const second[1] = {"click"};
    cli_check(asked_words("pointer", first, 2u) && asked_words("pointer", second, 1u),
              "door commands run as the macro records them");
    cli_check(asked("door-stop", EMBED_NULL) && answered_is("walk: 2 steps"),
              "the recording stops with its steps counted");
    cli_check(asked("door-macros", EMBED_NULL) && answered_is("walk: 2 steps"),
              "the list names the macro and its steps");
    EMBED_CALL(window_hands.cut, WindowHandsCfg, .count = 0u);
    const char *const twice[2] = {"walk", "2"};
    cli_check(asked_words("door-send", twice, 2u) && answered_is("4 steps on every host"),
              "the macro replays twice on every host, each step answered before the next goes");
    char machine[PATH_MAX_LEN];
    VerbaLinea machine_line = {machine, EMBED_SIZEOF(machine), 0ULL};
    (void)platform_machine_name(&machine_line);
    (void)mmgr_line_finish(&machine_line);
    driven_taken();
    int hand_found = 0;
    for (unsigned int at = 0u; at < WINDOW_HANDS; at += 1u)
    {
        const WindowHand *const hand = &window_hands.state()->hands[at];
        hand_found =
            hand_found ||
            (hand->used && cellul.eq(&(CatenaFinitaCfg){.src = hand->name, .other = machine, .cap = POOL_BYTES}) &&
             (hand->x == 130) && (hand->y == 90));
    }
    if (!hand_found || (s_window.pointer.x == 130))
    {
        // the machine's name, each hand in use, and the window's own pointer, for the failure below
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  machine ");
        mmgr_line_put(&engine_note.line, machine);
        mmgr_line_put(&engine_note.line, ", own pointer at ");
        mmgr_line_decimal_signed(&engine_note.line, s_window.pointer.x);
        for (unsigned int at = 0u; at < WINDOW_HANDS; at += 1u)
        {
            const WindowHand *const hand = &window_hands.state()->hands[at];
            if (hand->used)
            {
                mmgr_line_put(&engine_note.line, ", hand ");
                mmgr_line_put(&engine_note.line, hand->name);
                mmgr_line_put(&engine_note.line, " at ");
                mmgr_line_decimal_signed(&engine_note.line, hand->x);
                mmgr_line_ch(&engine_note.line, ' ');
                mmgr_line_decimal_signed(&engine_note.line, hand->y);
            }
        }
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    cli_check(hand_found && (s_window.pointer.x != 130),
              "the replayed pointer steps drive a hand named for the sender, not the window's own pointer");
    cli_check(asked("door-forget", "walk") && answered_is("forgot walk") && asked("door-macros", EMBED_NULL) &&
                  answered_is("no macros"),
              "a macro forgotten leaves the list empty");
    cli_check(asked("session-leave", "self") && answered_is("left self"), "the host left answers so");
    cli_check(asked("sessions", EMBED_NULL) && answered_is("no sessions"), "the list is empty again");
}

// The window's redraws and waits. The window names the deadline that set a wait. It draws the changes again on the
// raster displayed and pays them, and pays the busy circle's step. The frame is at a stage while the claim slides,
// and at rest after.
static void redraws_checked(void)
{
    // every tab closed first: an editor with the keys holds the claim, and the slide below needs the claim free
    tabs_closed("first.txt", "one\n", EMBED_NULL, EMBED_NULL);
    stepped();
    const unsigned long long wait_ms =
        EMBED_CALL(cli_window_input.timeout_ms, GuiWindowInputCfg, .window_read = &s_window, .input = EMBED_NULL);
    const unsigned int source = gui_window_timeout_source();
    cli_check((wait_ms == 0ULL) ? (source == GUI_WINDOW_WAKES)
                                : ((source < GUI_WINDOW_WAKES) && (gui_window_wake_names[source] != EMBED_NULL)),
              "the deadline that set the wait is named, and none where the window waits on nothing");
    EMBED_CALL(gui_window_table.draw, GuiWindowCfg, .window = &s_window);
    (void)gui_redraw.damage_take();
    EMBED_CALL(gui_redraw.damage_add, GuiRedrawCfg, .rect = (Rect){10, 10, 50, 40});
    const Rect redrawn = EMBED_CALL(gui_window_table.damage_draw, GuiWindowCfg, .window = &s_window);
    cli_check((redrawn.x == 10) && (redrawn.y == 10) && (redrawn.width == 50) && (redrawn.height == 40) &&
                  EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = gui_redraw.state()->damage),
              "the changes are drawn again where they are, and paid");
    const Rect none = EMBED_CALL(gui_window_table.damage_draw, GuiWindowCfg, .window = &s_window);
    cli_check(EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = none),
              "with no changes nothing is drawn again");
    EMBED_CALL(gui_redraw.alone, GuiRedrawCfg, .busy = 1);
    (void)EMBED_CALL(gui_window_table.busy_draw, GuiWindowCfg, .window = &s_window);
    cli_check(!gui_redraw.state()->busy_alone, "the busy circle's step is paid as it is drawn again");

    const unsigned long long now_ms = clock_milliseconds();
    const unsigned long long sent_ms = now_ms - 20000ULL;
    EMBED_CALL(gui_chrome_record.claim_turn, GuiChromeCfg, .on = !gui_chrome_record.state()->claim.autohidden,
               .time_ms = sent_ms);
    EMBED_CALL(gui_window_autohide.autohide_layout, GuiWindowAutohideCfg, .window = &s_window,
               .time_ms = sent_ms + WINDOW_STAGE_MS);
    cli_check((gui_chrome_record.state()->stage != EMBED_NULL) && (gui_chrome_record.state()->stages.count != 0u) &&
                  (s_window.frame.claim.claim == gui_chrome_record.state()->stage->frame.claim.claim),
              "while the claim slides the frame is the stage located at the moment");
    EMBED_CALL(gui_chrome_record.claim_turn, GuiChromeCfg, .on = !gui_chrome_record.state()->claim.autohidden,
               .time_ms = sent_ms + 10000ULL);
    EMBED_CALL(gui_window_autohide.autohide_layout, GuiWindowAutohideCfg, .window = &s_window, .time_ms = now_ms);
    cli_check((gui_chrome_record.state()->stage == EMBED_NULL) && (gui_chrome_record.state()->stages.count == 0u) &&
                  gui_redraw.state()->pending,
              "at rest no stage is located and a frame is owed");
    stepped();
}

static void terminal_menu_checked(void)
{
    tabs_closed("first.txt", "one\n", EMBED_NULL, EMBED_NULL);
    cli_check(asked("toggle", EMBED_NULL), "the terminal opens through the interface");
    cli_check(terminal_tabs_checked(&(TerminalTabsCfg){.name = "terminal-keys"}), "and takes the keys");
    cli_check(caret_ink_at(clock_milliseconds()) == 0u, "the editor's caret is hidden while the terminal has the keys");
    key_pressed("ContextMenu");
    cli_check(menus_levels() == 1u, "the menu key opens a menu");
    cli_check(menus_open_title() == -1, "under no title of the bar");
    cli_check(menus_place() == MENU_PLACE_TERMINAL_KEYS, "at the terminal's key field");
    CommandLineItem first;
    cli_check(
        menus_row(&(MenusCfg){.level = 0u, .at = 0u, .item = &first}) &&
            cellul.eq(&(CatenaFinitaCfg){.src = first.label, .cap = POOL_BYTES, .other = "Copy", .other_cap = 5u}),
        "the terminal's menu, Copy first");
    cli_check(menus_level_pointed(&(MenusCfg){.level = 0}) == 1, "the first row that can be chosen marked");
    key_pressed("Down");
    key_pressed("ContextMenu");
    cli_check((menus_levels() == 1u) && (menus_level_pointed(&(MenusCfg){.level = 0}) == 3),
              "the menu key on a menu open does nothing");
    EMBED_CALL(gui_window_input_type.input, GuiWindowInputTypeCfg, .window = &s_window,
               .input = &(Input){.type = INPUT_MENU, .x = 700, .y = 200});
    cli_check(menus_levels() == 0u, "a right press away from it closes it");
    (void)asked("toggle", EMBED_NULL);
}

// The tab's menu on a right press is the list's Tab popup at the point. Close is first, Close others is off with one
// tab open, Close All is third, and a line follows it. It has fourteen rows in all, and Escape closes it.
static void tab_menu_checked(void)
{
    tabs_closed("first.txt", "one\n", EMBED_NULL, EMBED_NULL);
    cli_check(tab_opened("first.txt"), "a file opens for the tab's menu");
    // the tabs row is whole after the pointer rests in the head's band, with the claim on it or off
    moved(400, 2);
    stepped_for(AUTOHIDE_SHOW_DELAY_MS + AUTOHIDE_ANIMATION_MS + 100ULL);
    const Rect tabs = s_window.frame.tabs;
    EMBED_CALL(gui_window_input_type.input, GuiWindowInputTypeCfg, .window = &s_window,
               .input = &(Input){.type = INPUT_MENU, .x = tabs.x + 20, .y = tabs.y + (tabs.height / 2)});
    cli_check((menus_levels() == 1u) && (menus_open_title() == -1), "a right press on the tab opens its menu");
    CommandLineItem row;
    cli_check(menus_row(&(MenusCfg){.level = 0u, .at = 0u, .item = &row}) &&
                  cellul.eq(&(CatenaFinitaCfg){.src = row.label, .cap = POOL_BYTES, .other = "Close", .other_cap = 6u}),
              "Close first");
    cli_check(menus_row(&(MenusCfg){.level = 0u, .at = 1u, .item = &row}) &&
                  !menus_selectable(&(MenusCfg){.level = 0u, .at = 1u}),
              "Close others is off with one tab open");
    cli_check(
        menus_row(&(MenusCfg){.level = 0u, .at = 2u, .item = &row}) &&
            cellul.eq(&(CatenaFinitaCfg){.src = row.label, .cap = POOL_BYTES, .other = "Close All", .other_cap = 10u}),
        "Close All third");
    cli_check(menus_row(&(MenusCfg){.level = 0u, .at = 3u, .item = &row}) && row.line, "a line after the closes");
    cli_check(menus_level_rows(&(MenusCfg){.level = 0}) == 14u, "fourteen rows, the list's Tab popup");
    key_pressed("Escape");
    cli_check(menus_levels() == 0u, "Escape closes it");
}

// The view's menu from the keys. The menu key and Shift+F10 open the editor's menu at the caret while the editor has
// the keys, under no title of the bar. Escape closes it.
static void editor_menu_checked(void)
{
    tabs_closed("first.txt", "one\n", EMBED_NULL, EMBED_NULL);
    cli_check(tab_opened("first.txt"), "a file opens for the editor's menu");
    typed("x");
    key_pressed("ContextMenu");
    cli_check((menus_levels() == 1u) && (menus_open_title() == -1) && (menus_place() == MENU_PLACE_POINT),
              "the menu key opens the editor's menu at a point while the editor has the keys");
    key_pressed("Escape");
    cli_check(menus_levels() == 0u, "Escape closes the editor's menu");
    key_pressed("Shift+F10");
    cli_check(menus_levels() == 1u, "Shift+F10 opens the editor's menu too");
    key_pressed("Escape");
    cli_check(menus_levels() == 0u, "and Escape closes it again");
}

// the themes as the CLI holds them now, for the calls that read one
static CliThemes *themes_now(void)
{
    static CliThemes s_now;
    s_now = cli_theme_commands_state()->themes;
    return &s_now;
}

// Read the theme `at` of the CLI's into a record of the check's. Return the record, zero if `at` names none.
static CliTheme s_theme_read;
static const CliTheme *theme_at(unsigned int at)
{
    s_theme_read = (CliTheme){0};
    (void)EMBED_CALL(cli_themes_at.get, CliThemesAtCfg, .themes = themes_now(), .at = at, .theme_out = &s_theme_read);
    return &s_theme_read;
}

// whether the home's setting of the dark scheme's theme names `name`
static int choice_saved(const char *name)
{
    char folder[PATH_MAX_LEN];
    if (!EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder))
    {
        return 0;
    }
    StateEntries entries = state_entries_alloc(&(StateEntriesCfg){.folder = folder, .owner = g_view_owner});
    char chosen_text[NAME_MAX_LEN];
    const char *const chosen = state_entry_value(&(StateEntryCfg){
        .entries = &entries, .key = "theme.dark", .out = chosen_text, .capacity = EMBED_SIZEOF(chosen_text)});
    const int named = (chosen != EMBED_NULL) && same(chosen, name);
    state_entries_release(&(StateEntriesCfg){.entries = &entries});
    return named;
}

// The theme commands through the interface. The check makes a theme from the scheme's colors and chooses it. It
// renames the theme, gives it an icon the explorer's marks take, and a color the palette takes. It shares the theme to
// the clipboard, leaves it for the scheme's own colors, and chooses it again. It reads the clipboard back as a theme
// of its own, takes its icon off, and deletes it. The themes and the choice are in the home's state.
static void themes_checked(void)
{
    cli_check((themes_now()->cell != EMBED_NULL) && (themes_now()->count == 0u) &&
                  (cli_theme_commands_state()->chosen == 0u),
              "the window starts on the scheme's own colors with no themes");
    const Color accent = s_window.palette->signal;
    cli_check(asked("theme-new", EMBED_NULL), "theme-new runs through the interface");
    cli_check((themes_now()->count == 1u) && (cli_theme_commands_state()->chosen == 0u) &&
                  same(theme_at(0u)->name, "Dark 2"),
              "a theme from the scheme's colors is named after it and chosen");
    cli_check(choice_saved("Dark 2"), "the home's setting names the new theme");
    cli_check(asked("theme-rename", "Night") && same(theme_at(0u)->name, "Night") && choice_saved("Night"),
              "theme-rename renames it, and the setting names it by its new name");
    const char *const icon_words[3] = {"*.txt", "Tx", "accent"};
    cli_check(asked_words("theme-icon", icon_words, 3u) && (theme_at(0u)->icons == 1u),
              "theme-icon gives the theme an icon");
    char mark[FILE_MARK_MAX];
    Color own = 0u;
    const unsigned int marked = EMBED_CALL(window_file_rows.mark, FileMarkCfg, .name = "first.txt", .length = 9ULL,
                                           .text = mark, .palette = s_window.palette, .color_out = &own);
    cli_check((marked == FILE_MARK_OWN) && (own == accent) && same(mark, "Tx"),
              "the explorer marks a file the pattern covers with the icon in the palette's color");
    const char *const color_words[2] = {"accent", "#102030"};
    Color set = 0u;
    cli_check(asked_words("theme-color", color_words, 2u) &&
                  (s_window.palette->signal == FORMATS_RGB(0x10u, 0x20u, 0x30u)) &&
                  EMBED_CALL(cli_themes_at_color.color_get, CliThemesAtColorCfg, .themes = themes_now(), .at = 0u,
                             .name = "accent", .color_pointer = &set) &&
                  (set == FORMATS_RGB(0x10u, 0x20u, 0x30u)),
              "theme-color sets the palette's color in the theme and the window");
    cli_check(asked("theme-export", EMBED_NULL), "theme-export runs");
    char clipboard_text[8192];
    VerbaLinea clipboard = {clipboard_text, EMBED_SIZEOF(clipboard_text), 0ULL};
    (void)command_line_clipboard_text_read(&(Ctx){.text_verba_linea_pointer = &clipboard});
    (void)mmgr_line_finish(&clipboard);
    cli_check(cellul.has(&(CatenaFinitaCfg){.src = clipboard_text,
                                            .other = "\"name\": \"Night\"",
                                            .cap = EMBED_SIZEOF(clipboard_text),
                                            .other_cap = 16u}) &&
                  cellul.has(&(CatenaFinitaCfg){.src = clipboard_text,
                                                .other = "\"accent\": \"#102030\"",
                                                .cap = EMBED_SIZEOF(clipboard_text),
                                                .other_cap = 20u}),
              "the clipboard holds the theme as text");
    cli_check(asked("theme-choose", "Dark") && (cli_theme_commands_state()->chosen == 1u) &&
                  (s_window.palette->signal == accent),
              "theme-choose Dark puts the scheme's colors back");
    cli_check(asked("theme-choose", "Night") && (cli_theme_commands_state()->chosen == 0u) &&
                  (s_window.palette->signal == FORMATS_RGB(0x10u, 0x20u, 0x30u)) && choice_saved("Night"),
              "theme-choose by name positions the theme's colors again");
    cli_check(!asked("theme-choose", "Nowhere"), "a name no theme has is refused");
    cli_check(asked("theme-import", EMBED_NULL) && (themes_now()->count == 2u) &&
                  (cli_theme_commands_state()->chosen == 1u) && same(theme_at(1u)->name, "Night 2") &&
                  (theme_at(1u)->icons == 1u) &&
                  EMBED_CALL(cli_themes_at_color.color_get, CliThemesAtColorCfg, .themes = themes_now(), .at = 1u,
                             .name = "accent", .color_pointer = &set) &&
                  (set == FORMATS_RGB(0x10u, 0x20u, 0x30u)),
              "theme-import reads the clipboard's theme in under a free name and chooses it");
    cli_check(asked("theme-icon-remove", "*.txt") && (theme_at(1u)->icons == 0u),
              "theme-icon-remove takes the icon off the chosen theme");
    cli_check(asked("theme-delete", EMBED_NULL) && (themes_now()->count == 1u) &&
                  (cli_theme_commands_state()->chosen == 1u) && (s_window.palette->signal == accent),
              "theme-delete takes the chosen theme out and goes back to the scheme's colors");
    char folder[PATH_MAX_LEN];
    cli_check(EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder), "the home is known");
    StateEntries entries = state_entries_alloc(&(StateEntriesCfg){.folder = folder, .owner = g_view_owner});
    char retained_text[4096];
    char chosen_text[NAME_MAX_LEN];
    const char *const retained = state_entry_value(&(StateEntryCfg){
        .entries = &entries, .key = "themes", .out = retained_text, .capacity = EMBED_SIZEOF(retained_text)});
    const char *const chosen = state_entry_value(&(StateEntryCfg){
        .entries = &entries, .key = "theme.dark", .out = chosen_text, .capacity = EMBED_SIZEOF(chosen_text)});
    cli_check(
        (retained != EMBED_NULL) &&
            cellul.has(&(CatenaFinitaCfg){.src = retained, .other = "\"Night\"", .cap = POOL_BYTES, .other_cap = 8u}) &&
            !cellul.has(&(CatenaFinitaCfg){.src = retained, .other = "Night 2", .cap = POOL_BYTES, .other_cap = 8u}),
        "the home's state retains the themes as they are");
    cli_check((chosen != EMBED_NULL) && same(chosen, "Dark"), "and the choice");
    state_entries_release(&(StateEntriesCfg){.entries = &entries});
}

// the pixel of the window's raster near the bottom right corner of the editor, where no text is
static Color editor_corner(void)
{
    EMBED_CALL(gui_window_table.draw, GuiWindowCfg, .window = &s_window);
    const Rect editor = s_window.frame.editor;
    // the editor is inside the raster
    const unsigned long long x = (unsigned long long)(editor.x + editor.width - 4);
    const unsigned long long y = (unsigned long long)(editor.y + editor.height - 4);
    return s_window.raster->pixels[(y * s_window.raster->width) + x];
}

// The image commands through the interface. `theme-image` reads a PNG of the tree into a new theme from the scheme's
// colors and chooses it. A frame then draws the image over the editor's ground by its share. `theme-image-share` sets
// the share, and a value that does not read leaves it. The window refuses a file that is no PNG or is not there, and
// the theme keeps its image. `theme-image-remove` takes the image off and gives its pages back, and the frame draws
// the ground alone again
static void theme_image_checked(void)
{
    // a PNG 2 by 2, RGB at 8 bits, every pixel red
    static const unsigned char s_red[76] = {
        0x89u, 0x50u, 0x4eu, 0x47u, 0x0du, 0x0au, 0x1au, 0x0au, 0x00u, 0x00u, 0x00u, 0x0du, 0x49u, 0x48u, 0x44u, 0x52u,
        0x00u, 0x00u, 0x00u, 0x02u, 0x00u, 0x00u, 0x00u, 0x02u, 0x08u, 0x02u, 0x00u, 0x00u, 0x00u, 0xfdu, 0xd4u, 0x9au,
        0x73u, 0x00u, 0x00u, 0x00u, 0x13u, 0x49u, 0x44u, 0x41u, 0x54u, 0x78u, 0x9cu, 0x63u, 0xf8u, 0xcfu, 0xc0u, 0xf0u,
        0x9fu, 0x01u, 0x8cu, 0xffu, 0x33u, 0x30u, 0x00u, 0x00u, 0x1fu, 0xeeu, 0x03u, 0xfdu, 0x35u, 0x1bu, 0x00u, 0x33u,
        0x00u, 0x00u, 0x00u, 0x00u, 0x49u, 0x45u, 0x4eu, 0x44u, 0xaeu, 0x42u, 0x60u, 0x82u};
    char path[PATH_MAX_LEN];
    tree_path("red.png", path);
    (void)EMBED_CALL(path_bytes_internal.file_append, PathBytesCtx, .path = path, .bytes = s_red,
                     .size = EMBED_SIZEOF(s_red), .fresh = 1);
    file_written("not.png", "no image\n");
    const Color ground = editor_corner();
    const unsigned int before = themes_now()->count;
    cli_check(asked("theme-image", "red.png") && (themes_now()->count == before + 1u) &&
                  (cli_theme_commands_state()->chosen == before) &&
                  cellul.has(&(CatenaFinitaCfg){
                      .src = theme_at(before)->image, .other = "red.png", .cap = CLI_THEME_IMAGE, .other_cap = 8u}) &&
                  (theme_at(before)->image_share == CLI_THEME_IMAGE_SHARE) &&
                  (EMBED_CALL(gui_theme_image.raster, ThemeImageCfg)->width == 2u),
              "theme-image reads the tree's PNG into a new theme from the scheme's colors");
    const Color tenth = editor_corner();
    cli_check((RED_OF(tenth) > RED_OF(ground)) && (GREEN_OF(tenth) <= GREEN_OF(ground)) &&
                  (BLUE_OF(tenth) <= BLUE_OF(ground)),
              "the frame draws the red image over the editor's ground by its share");
    cli_check(asked("theme-image-share", "40%") && (theme_at(before)->image_share == 40u),
              "theme-image-share sets the share, with a percent sign or not");
    const Color more = editor_corner();
    cli_check(RED_OF(more) > RED_OF(tenth), "a larger share draws more of the image");
    (void)asked("theme-image-share", "most");
    (void)asked("theme-image-share", "101");
    cli_check(theme_at(before)->image_share == 40u, "a share that does not read, or past 100, leaves the share");
    cli_check(!asked("theme-image", "not.png") && !asked("theme-image", "gone.png") &&
                  cellul.has(&(CatenaFinitaCfg){
                      .src = theme_at(before)->image, .other = "red.png", .cap = CLI_THEME_IMAGE, .other_cap = 8u}) &&
                  (EMBED_CALL(gui_theme_image.raster, ThemeImageCfg)->width == 2u),
              "a file that is no PNG, or is not there, is refused and the theme keeps its image");
    cli_check(asked("theme-image-remove", EMBED_NULL) && (theme_at(before)->image[0] == '\0') &&
                  (EMBED_CALL(gui_theme_image.raster, ThemeImageCfg)->pixels == EMBED_NULL),
              "theme-image-remove takes the image off and gives its pages back");
    cli_check(editor_corner() == ground, "the frame draws the ground alone again");
    cli_check(asked("theme-delete", EMBED_NULL) && (themes_now()->count == before), "the theme of the check goes");
}

// 1 where the tab `at` has the group `name`, empty for none, and the fold `folded`
static int grouped(unsigned int at, const char *name, int folded)
{
    char group[VIEW_GROUP];
    return view_group_at(&(ViewAtCfg){.at = at, .group_out = group}) && same(group, name) &&
           (view_folded(&(ViewAtCfg){.at = at}) == folded);
}

// whether the tab `at` shows the file `name`
static int tab_is(unsigned int at, const char *name)
{
    char path[PATH_MAX_LEN];
    return view_path_at(&(ViewAtCfg){.at = at, .path_out = path}) && same(path, name);
}

// `tab-group` puts a tab after the last tab of its group, or asks for the group where it has none. The window refuses
// a name past the bound. `group-fold` folds and unfolds the group. The session keeps each tab's group and fold, and
// they come back with the tabs. `group-rename` gives the group another name, or puts its tabs into the group of that
// name. `tab-ungroup` and `group-ungroup` let tabs go, and `group-close` closes the group's tabs
static void groups_checked(void)
{
    tabs_closed("group_a.txt", "a\n", "group_b.txt", "b\n");
    file_written("group_c.txt", "c\n");
    cli_check(tab_opened("group_a.txt") && tab_opened("group_b.txt") && tab_opened("group_c.txt"),
              "three files open for the groups");
    char a[NAME_MAX_LEN];
    char b[NAME_MAX_LEN];
    char c[NAME_MAX_LEN];
    (void)editor_view_key(&(ViewAtCfg){.at = 0u, .key_out = a});
    (void)editor_view_key(&(ViewAtCfg){.at = 1u, .key_out = b});
    (void)editor_view_key(&(ViewAtCfg){.at = 2u, .key_out = c});
    const char *const a_pair[2] = {a, "pair"};
    const char *const c_pair[2] = {c, "pair"};
    cli_check(asked_words("tab-group", a_pair, 2u) && asked_words("tab-group", c_pair, 2u) &&
                  tab_is(0u, "group_a.txt") && tab_is(1u, "group_c.txt") && tab_is(2u, "group_b.txt") &&
                  grouped(0u, "pair", 0) && grouped(1u, "pair", 0) && grouped(2u, "", 0) &&
                  tab_is((unsigned int)editor_view_displayed(), "group_c.txt"),
              "tab-group puts a tab after the group's last tab, and the tab on display stays on display");
    (void)asked("tab-group", b);
    cli_check(command_line_notice_failed() &&
                  !EMBED_CALL(gui_rename.state, GuiRenameCfg, .box = GUI_RENAME_WORDS)->open && grouped(2u, "", 0),
              "tab-group with the file alone, sent with no person, says what it needs");
    const char *const b_long[2] = {b, "a-name-of-the-group-that-is-past-the-bound-of-sixty-four-bytes-with-its-end"};
    (void)asked_words("tab-group", b_long, 2u);
    cli_check(command_line_notice_failed() && grouped(2u, "", 0), "a group's name past the bound is refused");
    cli_check(asked("group-fold", "pair") && grouped(0u, "pair", 1) && grouped(1u, "pair", 1),
              "group-fold with the group alone folds it");
    const char *const pair_off[2] = {"pair", "off"};
    const char *const pair_on[2] = {"pair", "on"};
    cli_check(asked_words("group-fold", pair_off, 2u) && grouped(0u, "pair", 0) &&
                  asked_words("group-fold", pair_on, 2u) && grouped(1u, "pair", 1),
              "group-fold off and on set the fold");
    char key[PATH_MAX_LEN + 32u];
    VerbaLinea keyed = {key, EMBED_SIZEOF(key), 0ULL};
    mmgr_line_put(&keyed, "window.session.");
    mmgr_line_put(&keyed, command_line_root());
    (void)mmgr_line_finish(&keyed);
    cli_check(state_saved(key, "group_c.txt\ngroup_a.txt\tpair\t1\ngroup_c.txt\tpair\t1\ngroup_b.txt\n"),
              "the session keeps each tab's group and fold after its path");
    // the session read before the tabs close, which saves the session again with no tabs
    char folder[PATH_MAX_LEN];
    (void)EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder);
    StateEntries entries = state_entries_alloc(&(StateEntriesCfg){.folder = folder, .owner = g_view_owner});
    for (unsigned int asks = 0u; (editor_view_count() != 0u) && (asks < 16u); asks += 1u)
    {
        (void)asked("close-all", EMBED_NULL);
    }
    view_session_restore(command_line_root(), &entries, gui_given.state()->rows, gui_given.state()->columns);
    state_entries_release(&(StateEntriesCfg){.entries = &entries});
    cli_check((editor_view_count() == 3u) && tab_is(1u, "group_c.txt") && grouped(0u, "pair", 1) &&
                  grouped(1u, "pair", 1) && grouped(2u, "", 0),
              "the tabs come back from the session in their group, folded");
    (void)asked("group-fold", "pair");
    const char *const pair_duo[2] = {"pair", "duo"};
    cli_check(asked_words("group-rename", pair_duo, 2u) && grouped(0u, "duo", 0) && grouped(1u, "duo", 0),
              "group-rename gives the group another name");
    cli_check(asked("tab-ungroup", a) && tab_is(1u, "group_a.txt") && grouped(1u, "", 0) && grouped(0u, "duo", 0),
              "tab-ungroup moves the tab after its group and takes it out");
    cli_check(asked("group-ungroup", "duo") && grouped(0u, "", 0), "group-ungroup lets the group's tabs go");
    const char *const c_x[2] = {c, "x"};
    const char *const b_y[2] = {b, "y"};
    const char *const y_x[2] = {"y", "x"};
    cli_check(asked_words("tab-group", c_x, 2u) && asked_words("tab-group", b_y, 2u) &&
                  asked_words("group-rename", y_x, 2u) && tab_is(1u, "group_b.txt") && grouped(0u, "x", 0) &&
                  grouped(1u, "x", 0),
              "group-rename to a group that is there puts the tabs after that group's own");
    cli_check(asked("group-close", "x") && (editor_view_count() == 1u) && tab_is(0u, "group_a.txt"),
              "group-close closes the group's tabs");
    (void)asked("close-all", EMBED_NULL);
}

// whether the View menu's row `label` shows checked
static int view_checked_on(const char *label)
{
    CommandLineItem item;
    (void)row_chosen("View", label, &item);
    return menus_checked(&(MenusCfg){.rows = &item});
}

// the rectangle of the tab `at`, or with `header` 1 of the label or the header before it
static Rect tab_box(unsigned int at, int header)
{
    return header ? EMBED_CALL(gui_tabs_glyphs.group_rect, GuiTabsGlyphsCfg, .frame = &s_window.frame, .at = at)
                  : EMBED_CALL(gui_tabs_glyphs.tab_rect, GuiTabsGlyphsCfg, .frame = &s_window.frame, .at = at);
}

// Go, Toggle Bookmark and Bookmarks…. The toggle bookmarks the cursor's line of the displayed file, and Bookmarks…
// lists it in a menu, a row each. The toggle again lets it go, and Bookmarks… then opens no menu
static void bookmarks_checked(void)
{
    file_written("bookmarked.txt", "one\ntwo\n");
    cli_check(tab_opened("bookmarked.txt"), "the file to bookmark opens");
    cli_check(asked("bookmark", EMBED_NULL) &&
                  EMBED_CALL(cli_bookmarks.has, CliBookmarksCfg, .path = "bookmarked.txt", .line = 0u),
              "Toggle Bookmark bookmarks the cursor's line");
    cli_check(asked("bookmarks", EMBED_NULL) && (menus_levels() != 0u) && (menus_own_count() == 1u),
              "Bookmarks lists it in a menu of one row");
    menus_close(&(MenusCfg){.level = 0u});
    cli_check(asked("bookmark", EMBED_NULL) &&
                  !EMBED_CALL(cli_bookmarks.has, CliBookmarksCfg, .path = "bookmarked.txt", .line = 0u),
              "Toggle Bookmark again lets it go");
    cli_check(asked("bookmarks", EMBED_NULL) && (menus_levels() == 0u) && !command_line_notice_failed(),
              "Bookmarks with none opens no menu and says so");
}

// the folds of the frame of the view on display that it keeps closed
static unsigned int folds_closed(void)
{
    stepped();
    const ViewFrame *const frame = editor_frame();
    unsigned int closed = 0u;
    for (unsigned int at = 0u; (frame != EMBED_NULL) && (at < frame->folds); at += 1u)
    {
        closed += frame->fold[at].closed ? 1u : 0u;
    }
    return closed;
}

// View, Fold All and Unfold All. The window gives each to the view by its name, past its keys of two strokes. Fold All
// closes each fold of the file, and Unfold All opens them
static void fold_all_checked(void)
{
    file_written("folded.c", "int f(void)\n{\n    if (1)\n    {\n        g();\n    }\n}\n");
    cli_check(tab_opened("folded.c"), "the file to fold opens");
    cli_check(asked("fold-all", EMBED_NULL) && (folds_closed() != 0u), "Fold All closes the file's folds");
    cli_check(asked("unfold-all", EMBED_NULL) && (folds_closed() == 0u), "Unfold All opens them");
    // the keys of two strokes run the same commands
    key_pressed("Mod+K");
    key_pressed("Mod+0");
    cli_check(folds_closed() != 0u, "Ctrl+K Ctrl+0 runs Fold All");
    key_pressed("Mod+K");
    key_pressed("Mod+J");
    cli_check(folds_closed() == 0u, "Ctrl+K Ctrl+J runs Unfold All");
}

// Run, Attach to Address. The window takes the command. Through the door with no words, it refuses with a notice that
// names the command and the words that it needs
static void attach_address_checked(void)
{
    const int ran = asked("attach-address", EMBED_NULL);
    char notice[PATH_MAX_LEN] = "";
    const int noticed = notice_displayed(&(NoticesCfg){.text_out = notice});
    cli_check(!ran && noticed && command_line_notice_failed(), "attach-address with no words refuses with a notice");
    cli_check(
        noticed &&
            cellul.has(
                &(CatenaFinitaCfg){.src = notice, .cap = POOL_BYTES, .other = "attach-address", .other_cap = 15u}) &&
            cellul.has(&(CatenaFinitaCfg){.src = notice, .cap = POOL_BYTES, .other = "host:port", .other_cap = 10u}),
        "the notice names attach-address and its host:port");
}

// View, Tabs Down the Side. The switch puts the tabs in a column left of the editor, and the editor takes the row's
// height. The tabs stack down the column, and a group's header goes before its tabs. A marked file comes first.
//
// A fold leaves the header alone. While the editor splits, the column narrows and a tab there has no close mark. A
// press on a tab of the column finds it. The switch off puts the row back, and each state saves and shows in the menu
static void side_tabs_checked(void)
{
    tabs_closed("side_a.txt", "a\n", "side_b.txt", "b\n");
    file_written("side_c.txt", "c\n");
    cli_check(tab_opened("side_a.txt") && tab_opened("side_b.txt") && tab_opened("side_c.txt"),
              "three files open for the column");
    char b[NAME_MAX_LEN];
    char c[NAME_MAX_LEN];
    (void)editor_view_key(&(ViewAtCfg){.at = 1u, .key_out = b});
    (void)editor_view_key(&(ViewAtCfg){.at = 2u, .key_out = c});
    const char *const b_pair[2] = {b, "pair"};
    const char *const c_pair[2] = {c, "pair"};
    (void)asked_words("tab-group", b_pair, 2u);
    (void)asked_words("tab-group", c_pair, 2u);
    const WindowFrame *const frame = &s_window.frame;
    cli_check(asked("side-tabs", "on") && frame->tabs_down && view_checked_on("Tabs Down the Side") &&
                  state_saved("side-tabs", "true") && (frame->editor.x >= frame->tabs.x + frame->tabs.width) &&
                  (frame->editor.y == frame->inside.y),
              "side-tabs on puts the tabs in a column left of the editor, saves and shows checked");
    const Rect first = tab_box(0u, 0);
    const Rect header = tab_box(1u, 1);
    const Rect second = tab_box(1u, 0);
    const Rect third = tab_box(2u, 0);
    cli_check((first.x == second.x) && (second.x == third.x) && (header.height > 0) && (header.y > first.y) &&
                  (second.y > header.y) && (third.y > second.y) && (tab_box(2u, 1).height == 0),
              "the tabs stack down the column, and the group's header goes before its first tab alone");
    cli_check(asked("tab-mark", "side_c.txt") && (tab_box(2u, 0).y < tab_box(0u, 0).y),
              "a marked file comes first in the column");
    (void)asked("tab-mark", "side_c.txt");
    cli_check(asked("group-fold", "pair") && (tab_box(1u, 0).height == 0) && (tab_box(1u, 1).height > 0),
              "a fold leaves the group's header alone");
    (void)asked("group-fold", "pair");
    unsigned int at = 9u;
    int closing = 1;
    const Rect pressed = tab_box(2u, 0);
    cli_check(EMBED_CALL(gui_tabs_glyphs_frame_count.hit, GuiTabsGlyphsFrameCountCfg, .frame = frame,
                         .x = pressed.x + 4, .y = pressed.y + (pressed.height / 2), .at_pointer = &at,
                         .closing = &closing) &&
                  (at == 2u) && !closing,
              "a press on a tab of the column finds it");
    EMBED_CALL(frame_displayed.split, FrameDisplayedCfg, .frame = &s_window.frame, .displayed = FRAME_SPLIT_RIGHT);
    cli_check((frame->tabs.width < first.width) &&
                  (EMBED_CALL(gui_tabs_glyphs.tab_close_rect, GuiTabsGlyphsCfg, .frame = frame, .at = 0u).width == 0),
              "while the editor splits the column narrows, and its tabs have no close mark");
    EMBED_CALL(frame_displayed.split, FrameDisplayedCfg, .frame = &s_window.frame, .displayed = FRAME_SPLIT_OFF);
    cli_check(asked("side-tabs", "off") && !frame->tabs_down && !view_checked_on("Tabs Down the Side") &&
                  state_saved("side-tabs", "false") && (frame->editor.y == frame->tabs.y + frame->tabs.height) &&
                  (frame->editor.x == frame->tabs.x),
              "side-tabs off puts the row back over the editor");
    (void)asked("close-all", EMBED_NULL);
}

// the bar's title `at` and its menu's list
static const char *bar_title(unsigned int at)
{
    return menu_title_text(&(MenusCfg){.menu = menu_title_menu(&(MenusCfg){.at = at})});
}

// the bar's title named `title`, the count of the titles where none is
static unsigned int bar_title_at(const char *title)
{
    const unsigned int titles = menu_titles();
    for (unsigned int at = 0u; at < titles; at += 1u)
    {
        if (same(bar_title(at), title))
        {
            return at;
        }
    }
    return titles;
}

// orior's menus.json written to read `text`, or taken away where `text` is EMBED_NULL, and read again by the window
static void reader_menus_written(const char *text)
{
    char path[PATH_MAX_LEN];
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    (void)path_err_msg_type_internal.home_menus(&(PathErrMsgTypeCtx){.path_out = path, .err_msg = &err_msg});
    (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = path);
    if (text != EMBED_NULL)
    {
        (void)EMBED_CALL(path_bytes_internal.file_append, PathBytesCtx, .path = path, .bytes = text,
                         .size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES}), .fresh = 1);
    }
    // the window reads the file again as it comes back to the front
    EMBED_CALL(gui_window_input_type.input, GuiWindowInputTypeCfg, .window = &s_window,
               .input = &(Input){.type = INPUT_BLUR});
    EMBED_CALL(gui_window_input_type.input, GuiWindowInputTypeCfg, .window = &s_window,
               .input = &(Input){.type = INPUT_FOCUS});
    stepped();
}

// The reader's menus.json. A menu with the title of one of orior's takes its place, and `hide` takes Run away. The
// reader's other menu goes before Help. Its rows are a command under its own label, a line, a command under the
// reader's label, and a list. In the list, a command that the catalog has not says so, and the reader cannot choose
// it. The toolbar holds its item with its icon.
//
// A file that is no JSON says why, and orior's menus stay. With no file, orior's menus are back. File, Menus and
// Toolbar makes the file with its note and opens it in a tab
static void reader_menus_checked(void)
{
    const unsigned int before = menu_titles();
    const unsigned int help_before = bar_title_at("Help");
    reader_menus_written("{\"menus\": [{\"title\": \"Mine\", \"items\": [\"about\", \"-\", {\"label\": \"Keys Here\", "
                         "\"command\": \"keys\"}, {\"label\": \"More\", \"items\": [\"no-such-command\"]}]}, "
                         "{\"title\": \"Edit\", \"items\": [\"undo\"]}], \"hide\": [\"Run\"], \"toolbar\": "
                         "[{\"command\": \"save\", \"icon\": \"S\"}]}");
    const unsigned int mine = bar_title_at("Mine");
    const unsigned int edit = bar_title_at("Edit");
    cli_check((menu_titles() == before) && (bar_title_at("Run") == before) && (mine + 1u == bar_title_at("Help")) &&
                  (bar_title_at("Help") == help_before) && (edit < mine),
              "the reader's menu goes before Help, Edit stays in its place, and Run is hidden");
    menus_title_open(&(MenusCfg){.at = edit});
    CommandLineItem row;
    cli_check((menus_level_rows(&(MenusCfg){.level = 0u}) == 1u) &&
                  menus_row(&(MenusCfg){.level = 0u, .at = 0u, .item = &row}) && same(row.command, "undo"),
              "the reader's Edit holds its own rows alone");
    menus_title_open(&(MenusCfg){.at = mine});
    CommandLineItem first;
    CommandLineItem line;
    CommandLineItem keyed;
    CommandLineItem list;
    cli_check((menus_level_rows(&(MenusCfg){.level = 0u}) == 4u) &&
                  menus_row(&(MenusCfg){.level = 0u, .at = 0u, .item = &first}) &&
                  menus_row(&(MenusCfg){.level = 0u, .at = 1u, .item = &line}) &&
                  menus_row(&(MenusCfg){.level = 0u, .at = 2u, .item = &keyed}) &&
                  menus_row(&(MenusCfg){.level = 0u, .at = 3u, .item = &list}) && same(first.command, "about") &&
                  (first.label[0] != '\0') && line.line && same(keyed.command, "keys") &&
                  same(keyed.label, "Keys Here") && same(list.label, "More") && (list.list != 0u),
              "the reader's menu holds a command, a line, a command under the reader's label and a list");
    menus_row_open(&(MenusCfg){.level = 0u, .at = 3u});
    CommandLineItem unknown;
    cli_check((menus_levels() == 2u) && menus_row(&(MenusCfg){.level = 1u, .at = 0u, .item = &unknown}) &&
                  same(unknown.label, "no-such-command: no such command") &&
                  menus_disabled(&(MenusCfg){.rows = &unknown}),
              "a command that the catalog has not says so, and the reader cannot choose it");
    menus_close(&(MenusCfg){.level = 0u});
    CommandLineItem tool;
    const char *icon = EMBED_NULL;
    cli_check((EMBED_CALL(reader_menus.toolbar_count, ReaderMenusCfg, .at = 0u) == 1u) &&
                  EMBED_CALL(reader_menus.toolbar_item, ReaderMenusCfg, .at = 0u, .item = &tool, .icon_out = &icon) &&
                  same(tool.command, "save") && same(icon, "S"),
              "the toolbar holds its item with its icon");
    const WindowFrame *const frame = &s_window.frame;
    cli_check(frame->tool_row_shown && (frame->tool_row.height > 0) &&
                  (frame->tool_row.y == frame->top_menu.y + frame->top_menu.height) &&
                  (frame->work.y >= frame->tool_row.y + frame->tool_row.height),
              "the toolbar's row shows under the bar's titles, and the work starts under it");
    const Rect button = EMBED_CALL(gui_reader_bar.button, GuiReaderBarCfg, .frame = frame, .at = 0u);
    cli_check((button.width > 0) &&
                  (EMBED_CALL(gui_reader_bar.hit, GuiReaderBarCfg, .frame = frame, .x = button.x + (button.width / 2),
                              .y = button.y + (button.height / 2)) == 0u),
              "a press on the row's button finds its item");
    cli_check(asked("toolbar", "off") && !frame->tool_row_shown && (frame->tool_row.height == 0) &&
                  asked("toolbar", "on") && frame->tool_row_shown,
              "View, Toolbar hides the row and shows it again");
    reader_menus_written("{\"menus\": [");
    cli_check(command_line_notice_failed(), "a file that is no JSON says why");
    cli_check((bar_title_at("Run") < menu_titles()) && (bar_title_at("Mine") == menu_titles()),
              "and orior's menus stay");
    reader_menus_written(EMBED_NULL);
    cli_check((menu_titles() == before) && (bar_title_at("Run") < before) &&
                  (EMBED_CALL(reader_menus.toolbar_count, ReaderMenusCfg, .at = 0u) == 0u) && !frame->tool_row_shown,
              "with no file, orior's menus are back and the toolbar's row goes");
    // the file that File, Menus and Toolbar opens in the reader's own program, which a check does not start
    char path[PATH_MAX_LEN];
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    unsigned long long size = 0ULL;
    const int made = EMBED_CALL(reader_menus.file, ReaderMenusCfg, .path_out = path, .err_msg = &err_msg);
    const unsigned char *const bytes = made ? EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = path,
                                                         .size_pointer = &size, .owner = g_checks_owner)
                                            : EMBED_NULL;
    cli_check(
        (bytes != EMBED_NULL) &&
            (cellul.find(&(CatenaFinitaCfg){
                 .src = (const char *)bytes, .cap = size, .other = "\"toolbar\"", .other_cap = 16ULL}) != EMBED_NULL),
        "the menus' file is made with its note and its parts");
    g_platform_guard->buf_release((void *)(embed_word)bytes, g_checks_owner);
    reader_menus_written(EMBED_NULL);
}

// The sticky rows stop short of the controls' pane. The check places the view inside a long function with the edges
// claimed. A rest in the controls' corner brings the pane down over the editor's top corner. The pinned row's ground
// ends before the border's bend round the pane.
static void sticky_notch_checked(void)
{
    static char s_long[8192];
    VerbaLinea text = {s_long, EMBED_SIZEOF(s_long), 0ULL};
    mmgr_line_put(&text, "void one(void)\n{\n");
    for (unsigned int line = 0u; line < 200u; line += 1u)
    {
        mmgr_line_put(&text, "    int a_");
        mmgr_line_decimal(&text, line, 1u);
        mmgr_line_put(&text, " = 1;\n");
    }
    mmgr_line_put(&text, "}\n");
    (void)mmgr_line_finish(&text);
    tabs_closed("long.c", s_long, EMBED_NULL, EMBED_NULL);
    cli_check(tab_opened("long.c"), "a long function opens for the sticky rows");
    char path[PATH_MAX_LEN];
    tree_path("long.c:120", path);
    cli_check(asked("file", path), "the view is placed inside the function");
    typed("x");
    stepped_for(AUTOHIDE_ANIMATION_MS + 100ULL);
    cli_check(gui_chrome_record.state()->claim.autohidden && (editor_frame() != EMBED_NULL) &&
                  (editor_frame()->stickies == 1u),
              "typing claims the edges and the function's head is the one sticky row");
    cli_check(EMBED_CALL(cli_window_input.timeout_ms, GuiWindowInputCfg, .window_read = &s_window) != 0ULL,
              "the window wants a tick while the caret blinks and the claim slides");
    const int line_height =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_CODE_LINE, .scale = s_window.frame.scale);
    moved(s_window.frame.work.x + s_window.frame.work.width - 4, 4);
    stepped_for(AUTOHIDE_SHOW_DELAY_MS + AUTOHIDE_ANIMATION_MS + 200ULL);
    cli_check(s_window.frame.controls_pane_share >= FIXED_ONE, "a rest in the corner brings the controls' pane down");
    // The check draws the editor on a clear raster of its own, with the pane's notch at its top right. The sticky
    // row's ground reaches the raster's left and leaves the bend before the notch clear.
    const Color clear = FORMATS_RGB(1u, 2u, 3u);
    const Rect place = {0, 0, 640, 4 * line_height};
    const Rect notch = {place.width - 120, 0, 120, 2 * line_height};
    Raster raster;
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &raster, .width = (unsigned int)place.width,
                         .part = BLOCK_DIALOG_GROUND, .segment = 0u, .height = (unsigned int)place.height),
              "a raster for the editor is made");
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = place, .color = clear);
    EMBED_CALL(gui_editor_position_scale.draw, GuiEditorPositionScaleCfg, .split = editor_framed(), .raster = &raster,
               .palette = s_window.palette, .place = place, .notch = notch, .radius = s_window.frame.radius,
               .scale = s_window.frame.scale, .key = "long.c");
    // the probes are inside the raster, whose sides an unsigned int represents
    const unsigned int y = (unsigned int)(line_height - 3);
    const Color inside = raster.pixels[(y * raster.width) + 2u];
    const Color bend = raster.pixels[(y * raster.width) + (unsigned int)(notch.x - ((int)s_window.frame.radius / 2))];
    cli_check(inside != clear, "the sticky row's ground is at the editor's left");
    cli_check(bend == clear, "and it stops short of the bend round the controls' pane");
    // A press on the sticky row puts its line at the view's top, and the frame follows within a second. The row is
    // under the top band, where the claim reads a press in as the bar's.
    const Rect editor = s_window.frame.editor;
    const unsigned long long pinned = editor_frame()->row[editor_frame()->count].number;
    pressed_with(editor.x + 60, editor.y + line_height - 2, BUTTON_LEFT);
    released_with(editor.x + 60, editor.y + line_height - 2, BUTTON_LEFT);
    const unsigned long long scrolled_until = clock_milliseconds() + 1000ULL;
    while ((clock_milliseconds() < scrolled_until) &&
           ((editor_frame() == EMBED_NULL) || (editor_frame()->top != pinned)))
    {
        stepped_for(20ULL);
    }
    cli_check((editor_frame() != EMBED_NULL) && (editor_frame()->top == pinned),
              "a press on the sticky row puts its line at the view's top");
}

// View, Show Only a Tool Window. The explorer takes the whole inside, and the editor gets no room. The explorer stays
// past the rest that collapses a side pane. The command again gives the editor its room back. The terminal takes the
// whole inside the same way. With the word window, the tool floats, and the main window asks to minimize
static void solo_checked(void)
{
    const int side_before = gui_chrome_record.state()->side_menu.panes->displayed;
    const int foot_before = gui_chrome_record.state()->side_menu.panes->foot;
    const int panel_before = gui_terminal.state()->panel.open;
    cli_check(asked("solo", "explorer") && (s_window.frame.solo == FRAME_SOLO_SIDE) &&
                  gui_chrome_record.state()->sides.held,
              "solo explorer makes the side the solo part");
    stepped_for(SIDES_REST_MS + SIDES_SLIDE_MS + 100ULL);
    const WindowFrame *const frame = &s_window.frame;
    cli_check(!gui_chrome_record.state()->side_menu.panes->collapsed && (frame->side.width == frame->inside.width) &&
                  (frame->editor.width == 0) && (frame->terminal.height == 0),
              "the explorer takes the whole inside past the rest, and the editor and the panel get no room");
    cli_check(asked("solo", "explorer") && (frame->solo == FRAME_SOLO_OFF) && !gui_chrome_record.state()->sides.held &&
                  (frame->editor.width > 0),
              "solo explorer again gives the editor its room back");
    // the panel takes the whole inside while it arrives, as the stages of its arrival read the solo part
    cli_check(asked("solo", "terminal") && (frame->solo == FRAME_SOLO_FOOT) && gui_terminal.state()->panel.open &&
                  (frame->terminal.height == frame->inside.height) && (frame->editor.height == 0),
              "solo terminal makes the panel take the whole inside");
    cli_check(asked("solo", EMBED_NULL) && (frame->solo == FRAME_SOLO_OFF) &&
                  (frame->terminal.height < frame->inside.height),
              "solo with no word ends it");
    const unsigned int minimized = s_window.minimized_asked;
    const char *const alone[2] = {"jobs", "window"};
    cli_check(asked_words("solo", alone, 2u) && (cli_view_panes()->floated >= 0) &&
                  cellul.eq(&(CatenaFinitaCfg){
                      .src = cli_view_tools[cli_view_panes()->floated].name, .other = "runs", .cap = 32ULL}) &&
                  (s_window.minimized_asked == minimized + 1u),
              "solo jobs window floats the Runs tool and asks the main window to minimize");
    (void)asked("float", "jobs");
    // the side, the panel and the foot as the check found them
    const char *const side_words[2] = {(side_before >= 0) ? cli_view_tools[side_before].name : "explorer",
                                       (side_before >= 0) ? "on" : "off"};
    (void)asked_words("pane-show", side_words, 2u);
    if (foot_before < 0)
    {
        const char *const runs_off[2] = {"runs", "off"};
        (void)asked_words("pane-show", runs_off, 2u);
    }
    if (gui_terminal.state()->panel.open != panel_before)
    {
        (void)asked("toggle", EMBED_NULL);
    }
    stepped_for(2000ULL);
}

// View, Scheme and System Scheme. Light turns the window's ground light and Dark turns it back. The window follows the
// system's scheme where System Scheme is on, and a chosen scheme takes the place of the system's
static void scheme_checked(void)
{
    const Color dark_ground = s_window.palette->background_fill;
    cli_check(asked("toggle-light-dark-themes", "light") && (gui_palette.own()->scheme == SCHEME_LIGHT) &&
                  (s_window.palette->background_fill == window_palette_light(dark_ground)),
              "Scheme Light shows the dark ground turned light");
    cli_check(asked("toggle-light-dark-themes", "dark") && (s_window.palette->background_fill == dark_ground),
              "and Scheme Dark turns it back");
    cli_check(!asked("toggle-light-dark-themes", "grey") && (gui_palette.own()->scheme == SCHEME_DARK),
              "a word that names no scheme is refused, and the scheme stays");
    EMBED_CALL(gui_window_reduced.scheme_wish, GuiWindowReducedCfg, .window = &s_window, .light = 1);
    cli_check(gui_palette.own()->scheme == SCHEME_DARK, "the system's light scheme waits while it is off");
    cli_check(asked("auto-detect-color-scheme", "on") && cli_theme_commands_state()->follows &&
                  (gui_palette.own()->scheme == SCHEME_LIGHT) && view_checked_on("Auto Detect Color Scheme"),
              "System Scheme follows the system's light scheme, with its check mark");
    EMBED_CALL(gui_window_reduced.scheme_wish, GuiWindowReducedCfg, .window = &s_window, .light = 0);
    cli_check((gui_palette.own()->scheme == SCHEME_DARK) && (s_window.palette->background_fill == dark_ground),
              "and a change of the system's scheme shows at once");
    EMBED_CALL(gui_window_reduced.scheme_wish, GuiWindowReducedCfg, .window = &s_window, .light = 1);
    cli_check(asked("toggle-light-dark-themes", "dark") && !cli_theme_commands_state()->follows &&
                  (gui_palette.own()->scheme == SCHEME_DARK),
              "a chosen scheme turns System Scheme off");
    EMBED_CALL(gui_window_reduced.scheme_wish, GuiWindowReducedCfg, .window = &s_window, .light = 0);
}

// 1 where the rows of the frame that the window builds next show the lines `required`, each after a space
static int rows_are(const char *required)
{
    stepped_for(300ULL);
    const ViewFrame *const frame = editor_frame();
    char shown[256];
    VerbaLinea line = {shown, EMBED_SIZEOF(shown), 0ULL};
    for (unsigned int row = 0u; (frame != EMBED_NULL) && (row < frame->count); row += 1u)
    {
        mmgr_line_ch(&line, ' ');
        mmgr_line_decimal(&line, frame->row[row].number, 1u);
    }
    (void)mmgr_line_finish(&line);
    return same(shown, required);
}

// `hide-comments` takes a line of a comment and blanks alone out of the view, and keeps a line of code with a comment
// after it. The cursor moves past the hidden lines. A comment on the first line gives the first line on display
// below it. The cursor's own line stays on display. Off shows each line again, and the setting goes into the state
static void hide_comments_checked(void)
{
    tabs_closed("hidden.c", "// head\nint a;\n// one\n    /* two */\nint b; // trail\n// last\n", EMBED_NULL,
                EMBED_NULL);
    cli_check(tab_opened("hidden.c") && (row_runs_waited(5u, 3000ULL) > 0u), "a C file of comments opens, colored");
    cursor_put(1ULL, 0ULL);
    cli_check(asked("hide-comments", "on") && checks_on("hide-comments") && rows_are(" 1 4 6"),
              "hide-comments on takes the lines of a comment alone out of the view");
    cursor_put(4ULL, 0ULL);
    key_pressed("Up");
    cli_check((editor_frame() != EMBED_NULL) && (editor_frame()->cursor.line == 1ULL),
              "the cursor moves up past the hidden lines");
    // keys through the window, which builds the frame again after each
    cursor_put(2ULL, 0ULL);
    key_pressed("Right");
    key_pressed("Left");
    cli_check(rows_are(" 1 2 4 6"), "the cursor's own line stays on display");
    cursor_put(1ULL, 0ULL);
    cli_check(asked("hide-comments", EMBED_NULL) && !checks_on("hide-comments") && rows_are(" 1 2 3 4 5 6"),
              "hide-comments with no word turns it off, and each line under the top shows again");
    cli_check(asked("hide-comments", "on") && asked("hide-comments", "off") && !checks_on("hide-comments"),
              "on and off set it");
    cli_check(state_saved("hide-comments", "false"), "the switch is saved as its setting");
    (void)asked("close-all", EMBED_NULL);
}

// `word-wrap` puts a line wider than the editor on more than one row. Each row after the first starts after a blank,
// and Down moves the cursor to the next row of the same line. Off puts each line on one row again, and the setting
// goes into the state
static void word_wrap_checked(void)
{
    char text[512];
    VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
    for (unsigned int word = 0u; word < 80u; word += 1u)
    {
        mmgr_line_put(&line, "word ");
    }
    mmgr_line_put(&line, "\nend\n");
    (void)mmgr_line_finish(&line);
    tabs_closed("wrapped.txt", text, EMBED_NULL, EMBED_NULL);
    cli_check(tab_opened("wrapped.txt"), "a file with a line of 400 characters opens");
    cursor_put(0ULL, 0ULL);
    cli_check(asked("word-wrap", "on") && checks_on("word-wrap"), "word-wrap on turns it on");
    stepped_for(300ULL);
    const ViewFrame *frame = editor_frame();
    const int wrapped = (frame != EMBED_NULL) && (frame->count > 2u) && (frame->row[0].number == 0ULL) &&
                        (frame->row[1].number == 0ULL) && (frame->row[1].from != 0ULL) &&
                        ((frame->row[1].from % 5ULL) == 0ULL) && (frame->row[1].skip == frame->row[1].from) &&
                        (frame->left == 0ULL);
    cli_check(wrapped, "the long line takes more than one row, and its second row starts after a blank");
    const unsigned long long second = wrapped ? frame->row[1].from : 0ULL;
    key_pressed("Down");
    frame = editor_frame();
    cli_check((frame != EMBED_NULL) && (frame->cursor.line == 0ULL) && (frame->cursor.col == second),
              "Down moves the cursor to the start of the line's next row");
    cli_check(asked("word-wrap", EMBED_NULL) && !checks_on("word-wrap") && rows_are(" 0 1 2"),
              "word-wrap with no word turns it off, and each line takes one row again");
    cli_check(state_saved("word-wrap", "false"), "the switch is saved as its setting");
    (void)asked("close-all", EMBED_NULL);
}

// The cursor of the view displayed put one unit before `col` on `line`. Then the Right key, as the system passes it
// on, moves it to `col`. The window takes a frame for each key, and that frame places the cursor
static void cursor_shown_at(unsigned long long line, unsigned long long col)
{
    cursor_put(line, col - 1ULL);
    key_pressed("Right");
}

// Add Cursor Below puts a cursor on each next line at the same column. Text that the user types goes in at each
// cursor as one step. Undo takes the text out and puts the cursors back. Escape leaves the view's own cursor alone.
// A press with Alt adds a cursor, and takes it out again. A copy and a paste at as many cursors as lines put a line
// at each.
//
// Add Next Occurrence selects the word, then adds its next place. Select All Occurrences selects every place of it,
// and the text that the user types then writes over each of them
static void cursors_checked(void)
{
    tabs_closed("cursors.txt", "abc\nabd\nabe\n", EMBED_NULL, EMBED_NULL);
    cli_check(tab_opened("cursors.txt"), "a file of three lines opens");
    cursor_put(0ULL, 1ULL);
    cli_check(asked("cursor-below", EMBED_NULL) && asked("cursor-below", EMBED_NULL) &&
                  (editor_frame() != EMBED_NULL) && (editor_frame()->others == 2u),
              "Add Cursor Below twice gives two cursors beside the view's own");
    // The claim of the edges slides as the edit begins. Its rest sizes the view again, and that starts the blink
    // again. Thus the check waits for the rest before it reads the start of the blink
    Wake pause = WAKE_INIT;
    const unsigned long long until = clock_milliseconds() + 5000ULL;
    stepped();
    while (gui_chrome_record.state()->autohide_moving && (clock_milliseconds() < until))
    {
        (void)EMBED_CALL(wake_internal.wake_wait_for, WakeCtx, .wake = &pause, .milliseconds_u64 = 5ULL);
        stepped();
    }
    // The second half of a blink, where the caret hides. The other parts of the window come to rest at that moment
    // first. The change of the caret then owes the frame by itself
    const unsigned long long hidden_ms =
        gui_caret.state()->blink_start_ms + (GUI_CARET_BLINK_PERIOD_MS / 2ULL) + (GUI_CARET_BLINK_PERIOD_MS / 4ULL);
    (void)caret_ink_at(hidden_ms);
    int owed = 1;
    for (unsigned int at = 0u; owed && (at < 10u); at += 1u)
    {
        owed = tick_owes_at(hidden_ms);
    }
    cli_check(!owed, "with the caret already hidden, the blink owes no frame");
    (void)caret_ink_at(gui_caret.state()->blink_start_ms);
    cli_check(tick_owes_at(hidden_ms) && !gui_redraw.state()->caret_alone,
              "a flip of the blink with other cursors owes the frame whole, so that their carets blink too");
    // The keys join one step, as keys within VIEW_JOINED milliseconds do at one cursor. A save between them can take
    // longer than that, and so the one save comes after the last key
    typed("X");
    key_pressed("Right");
    typed("Y");
    (void)asked("save", EMBED_NULL);
    cli_check(file_reads("cursors.txt", "aXbYc\naXbYd\naXbYe\n"),
              "text typed goes in at each cursor, and so do a move and more text");
    key_pressed("Mod+Z");
    (void)asked("save", EMBED_NULL);
    cli_check(file_reads("cursors.txt", "abc\nabd\nabe\n") && (editor_frame() != EMBED_NULL) &&
                  (editor_frame()->others == 2u) && (editor_frame()->cursor.col == 1ULL),
              "undo takes out the text of the step at each cursor and puts the cursors back");
    key_pressed("Backspace");
    (void)asked("save", EMBED_NULL);
    cli_check(file_reads("cursors.txt", "bc\nbd\nbe\n"), "Backspace takes out the character before each cursor");
    key_pressed("Mod+Z");
    key_pressed("Escape");
    cli_check((editor_frame() != EMBED_NULL) && (editor_frame()->others == 0u) && (editor_frame()->cursor.line == 0ULL),
              "Escape leaves the view's own cursor alone");
    cli_check(asked("cursor-above", EMBED_NULL) && (editor_frame() != EMBED_NULL) && (editor_frame()->others == 0u),
              "Add Cursor Above on the first line adds none");
    cursor_shown_at(2ULL, 2ULL);
    const Rect below = caret_box();
    cursor_shown_at(0ULL, 1ULL);
    const int below_x = below.x;
    const int below_y = below.y + (below.height / 2);
    EMBED_CALL(gui_window_input_type.input, GuiWindowInputTypeCfg, .window = &s_window,
               .input = DOWN_INPUT(below_x, below_y, MOD_ALT));
    released_with(below_x, below_y, BUTTON_LEFT);
    cli_check((editor_frame() != EMBED_NULL) && (editor_frame()->others == 1u) &&
                  (editor_frame()->cursor.line == 0ULL) && (editor_frame()->other[0].cursor.line == 2ULL),
              "a press with Alt adds a cursor at the press, and the view's own cursor stays");
    EMBED_CALL(gui_window_input_type.input, GuiWindowInputTypeCfg, .window = &s_window,
               .input = DOWN_INPUT(below_x, below_y, MOD_ALT));
    released_with(below_x, below_y, BUTTON_LEFT);
    cli_check((editor_frame() != EMBED_NULL) && (editor_frame()->others == 0u),
              "a press with Alt on a cursor takes that cursor out");
    (void)asked("close-all", EMBED_NULL);

    tabs_closed("spread.txt", "a1\nb2\nc3\n", EMBED_NULL, EMBED_NULL);
    cli_check(tab_opened("spread.txt"), "a file of three short lines opens");
    cursor_put(0ULL, 0ULL);
    (void)asked("cursor-below", EMBED_NULL);
    (void)asked("cursor-below", EMBED_NULL);
    key_pressed("Shift+End");
    key_pressed("Mod+C");
    key_pressed("End");
    key_pressed("Mod+V");
    (void)asked("save", EMBED_NULL);
    cli_check(file_reads("spread.txt", "a1a1\nb2b2\nc3c3\n"),
              "a copy at three cursors and a paste at three cursors put one line at each");
    key_pressed("Mod+X");
    (void)asked("save", EMBED_NULL);
    cli_check(file_reads("spread.txt", ""), "a cut at cursors with no selection takes out each line");
    key_pressed("Mod+Z");
    (void)asked("save", EMBED_NULL);
    cli_check(file_reads("spread.txt", "a1a1\nb2b2\nc3c3\n") && (editor_frame() != EMBED_NULL) &&
                  (editor_frame()->others == 2u),
              "undo puts the lines and the cursors back");
    (void)asked("close-all", EMBED_NULL);

    tabs_closed("words.txt", "foo bar foo baz foobar foo\n", EMBED_NULL, EMBED_NULL);
    cli_check(tab_opened("words.txt"), "a file of words opens");
    cursor_put(0ULL, 1ULL);
    const ViewFrame *frame = EMBED_NULL;
    cli_check(asked("next-occurrence", EMBED_NULL) && ((frame = editor_frame()) != EMBED_NULL) &&
                  (frame->others == 0u) && (frame->anchor.col == 0ULL) && (frame->cursor.col == 3ULL),
              "Add Next Occurrence on an empty selection selects the word at the cursor");
    cli_check(asked("next-occurrence", EMBED_NULL) && ((frame = editor_frame()) != EMBED_NULL) &&
                  (frame->others == 1u) && (frame->other[0].anchor.col == 8ULL) &&
                  (frame->other[0].cursor.col == 11ULL),
              "Add Next Occurrence again selects the next place of the word");
    cli_check(asked("next-occurrence", EMBED_NULL) && ((frame = editor_frame()) != EMBED_NULL) &&
                  (frame->others == 2u) && (frame->other[1].anchor.col == 23ULL),
              "it seeks whole words, and passes the word inside another");
    key_pressed("Escape");
    key_pressed("Escape");
    cli_check(asked("all-occurrences", EMBED_NULL) && ((frame = editor_frame()) != EMBED_NULL) && (frame->others == 2u),
              "Select All Occurrences selects every place of the word");
    typed("q");
    (void)asked("save", EMBED_NULL);
    cli_check(file_reads("words.txt", "q bar q baz foobar q\n"), "typing writes over each selection");
    (void)asked("close-all", EMBED_NULL);

    // each command of the cursors runs the same by the door, by its keys and by its row of the Selection menu
    tabs_closed("ways.txt", "foo x\nfoo y\nfoo z\n", EMBED_NULL, EMBED_NULL);
    cli_check(tab_opened("ways.txt"), "a file of three lines that start with one word opens");
    static const struct
    {
        const char *command;
        const char *keys;
        const char *label;
        unsigned long long line;
        unsigned int others;
    } s_ways[] = {{"cursor-below", "Mod+Alt+Down", "Add Cursor Below", 0ULL, 1u},
                  {"cursor-above", "Mod+Alt+Up", "Add Cursor Above", 2ULL, 1u},
                  {"all-occurrences", "Mod+Shift+L", "Select All Occurrences", 0ULL, 2u}};
    for (unsigned int way = 0u; way < 3u; way += 1u)
    {
        for (unsigned int each = 0u; each < EMBED_SIZEOF(s_ways) / EMBED_SIZEOF(s_ways[0]); each += 1u)
        {
            key_pressed("Escape");
            cursor_put(s_ways[each].line, 1ULL);
            if (way == 0u)
            {
                (void)asked(s_ways[each].command, EMBED_NULL);
            }
            else if (way == 1u)
            {
                key_pressed(s_ways[each].keys);
            }
            else
            {
                (void)menu_ran("Selection", s_ways[each].label);
            }
            cli_check((editor_frame() != EMBED_NULL) && (editor_frame()->others == s_ways[each].others),
                      (way == 0u) ? s_ways[each].command : ((way == 1u) ? s_ways[each].keys : s_ways[each].label));
        }
        key_pressed("Escape");
        cursor_put(0ULL, 1ULL);
        if (way == 0u)
        {
            (void)asked("next-occurrence", EMBED_NULL);
            (void)asked("next-occurrence", EMBED_NULL);
        }
        else if (way == 1u)
        {
            key_pressed("Mod+D");
            key_pressed("Mod+D");
        }
        else
        {
            (void)menu_ran("Selection", "Add Next Occurrence");
            (void)menu_ran("Selection", "Add Next Occurrence");
        }
        cli_check((editor_frame() != EMBED_NULL) && (editor_frame()->others == 1u) &&
                      (editor_frame()->other[0].cursor.line == 1ULL),
                  (way == 0u) ? "next-occurrence" : ((way == 1u) ? "Mod+D" : "Add Next Occurrence"));
    }
    // A chord's first stroke waits for the next, and the two run the chord's command. The text of its last stroke
    // types nothing
    key_pressed("Escape");
    const unsigned int preview_was = EMBED_CALL(cli_preview.mode_get, CliPreviewCfg, .entries = EMBED_NULL);
    key_pressed("Mod+K");
    cli_check((gui_chord.first()[0] != '\0') &&
                  (EMBED_CALL(cli_preview.mode_get, CliPreviewCfg, .entries = EMBED_NULL) == preview_was),
              "Ctrl+K waits for the next stroke of its chord");
    key_pressed("V");
    typed("v");
    cli_check((gui_chord.first()[0] == '\0') &&
                  (EMBED_CALL(cli_preview.mode_get, CliPreviewCfg, .entries = EMBED_NULL) != preview_was),
              "Ctrl+K V runs Open Preview to the Side");
    key_pressed("Mod+K");
    key_pressed("V");
    cli_check(EMBED_CALL(cli_preview.mode_get, CliPreviewCfg, .entries = EMBED_NULL) == preview_was,
              "Ctrl+K V again turns the preview back");
    key_pressed("Mod+K");
    key_pressed("Mod+Shift+Alt+F12");
    cli_check(gui_chord.first()[0] == '\0', "a chord that names no command does nothing and waits no longer");
    // Ctrl+K Ctrl+V names no command, and Ctrl+V of it does not paste
    key_pressed("Mod+K");
    key_pressed("Mod+V");
    cli_check(gui_chord.first()[0] == '\0', "Ctrl+K Ctrl+V waits no longer");
    // Ctrl+K kept down comes again as the system repeats it, and the chord waits on through each repeat
    key_pressed("Mod+K");
    for (unsigned int again = 0u; again < 3u; again += 1u)
    {
        EMBED_CALL(gui_window_input_type.input, GuiWindowInputTypeCfg, .window = &s_window,
                   .input = &(Input){.type = INPUT_KEY, .name = "Mod+K", .repeat = 1u});
        stepped();
    }
    cli_check(
        cellul.eq(&(CatenaFinitaCfg){
            .src = gui_chord.first(), .cap = GUI_WINDOW_CHORD, .other = "Mod+K", .other_cap = EMBED_SIZEOF("Mod+K")}),
        "Ctrl+K held down waits on for the next stroke");
    key_pressed("Mod+V");
    cli_check(gui_chord.first()[0] == '\0', "Ctrl+K held, then Ctrl+V, waits no longer");
    // two taps of the shift key open Quick Open. A tap and then another key goes on as that key
    key_pressed("Shift");
    key_pressed("Shift");
    CliQuickView quick;
    cli_quick_view(&(CliQuickCfg){.view_out = &quick});
    cli_check(quick.open, "Shift Shift opens Quick Open");
    key_pressed("Escape");
    cursor_put(0ULL, 0ULL);
    key_pressed("Shift");
    key_pressed("End");
    cli_check((gui_chord.first()[0] == '\0') && (editor_frame() != EMBED_NULL) && (editor_frame()->cursor.col == 5ULL),
              "a tap of the shift key and then End moves to the end of the line");
    (void)asked("save", EMBED_NULL);
    cli_check(file_reads("ways.txt", "foo x\nfoo y\nfoo z\n"), "the strokes of a chord type nothing");
    key_pressed("Escape");
    cursor_put(0ULL, 0ULL);
    const ViewFrame *placed = EMBED_NULL;
    cli_check(asked_words("cursor", (const char *const[]){"1", "2:3"}, 2u) &&
                  ((placed = editor_frame()) != EMBED_NULL) && (placed->others == 1u) &&
                  (placed->other[0].cursor.line == 1ULL) && (placed->other[0].cursor.col == 2ULL),
              "cursor with a number and a place puts that cursor, by the door");
    key_pressed("Escape");
    cli_check(menu_ran("Selection", "Set Cursor Position") &&
                  EMBED_CALL(gui_rename.state, GuiRenameCfg, .box = GUI_RENAME_WORDS)->open,
              "the row of Set Cursor Position asks for its words");
    typed("1 3:1-3:4");
    key_pressed("Enter");
    cli_check(((placed = editor_frame()) != EMBED_NULL) && (placed->others == 1u) &&
                  (placed->other[0].cursor.line == 2ULL) && (placed->other[0].anchor.col == 0ULL) &&
                  (placed->other[0].cursor.col == 3ULL),
              "cursor puts that cursor with the words typed, by its row");
    cli_check(!asked_words("cursor", (const char *const[]){"3", "1:1"}, 2u),
              "cursor past one beyond the last is refused");
    cli_check(!asked("cursor", EMBED_NULL), "cursor by the door with no words is refused");
    (void)asked("close-all", EMBED_NULL);
}

// whether the hints shown are for the view displayed and hold `count` at the least, after a wait for them
static int hints_came(unsigned int count)
{
    for (unsigned int waits = 0u; waits < 200u; waits += 1u)
    {
        const HintsShown *const shown = servers_panels_hints();
        const ViewFrame *const frame = editor_frame();
        if ((frame != EMBED_NULL) && (shown->count >= count) &&
            cellul.eq(&(CatenaFinitaCfg){.src = shown->key, .other = frame->key, .cap = NAME_MAX_LEN}))
        {
            return 1;
        }
        stepped_for(50ULL);
    }
    return 0;
}

// View, Parameter Names and Inferred Types. With Parameter Names on, the tree names the parameter of each argument.
// It does so only where each declaration of the call's name gives that parameter the same name. The declarations of
// area name it side and n, and its calls get no hint. Those of cube name it side.
//
// The hint stands before the argument, and the code after it moves right by its cells. The caret goes round it, and a
// press on it puts the cursor before the argument. Off, the hints go
static void hints_checked(void)
{
    cli_check(asked("type-hints", "on") && gui_switches.state()->type_hints && view_checked_on("Inferred Types"),
              "Inferred Types turns on, with its check mark");
    cli_check(asked("type-hints", "off") && !gui_switches.state()->type_hints, "and off");
    cli_check(asked("parameter-hints", "on") && gui_switches.state()->parameter_hints &&
                  view_checked_on("Parameter Names"),
              "Parameter Names turns on, with its check mark");
    const HintsShown *const shown = servers_panels_hints();
    cli_check(tab_opened("sym/use.c"), "use.c opens for the hints");
    cli_check(hints_came(0u) && (shown->count == 0u),
              "the calls of area get no hint, as its declarations name its parameter side and n");
    cli_check(tab_opened("sym/sides.c"), "sides.c opens for the hints");
    const int came = hints_came(2u);
    const Hint *const hint = &shown->hint[1];
    cli_check(came && (shown->count == 2u) && (shown->hint[0].line == 3ULL) && (shown->hint[0].col == 17ULL) &&
                  (hint->line == 4ULL) && (hint->col == 20ULL) && (hint->type == HINT_PARAMETER) &&
                  (hint->cells == 6u) &&
                  cellul.eq(&(CatenaFinitaCfg){.src = hint->text, .other = "side:", .cap = HINT_TEXT}),
              "the hint side: that each declaration of cube gives stands before each argument of cube");
    const float cell =
        EMBED_CALL(glyphs_face_character.cell, GlyphsFaceLetterCfg,
                   .size = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                    .pixels = (int)GUI_CODE_SIZE, .scale = s_window.frame.scale));
    cursor_shown_at(4ULL, 20ULL);
    cli_check(caret_at_cells(cell, 20), "the caret before the argument stands before the hint");
    cursor_shown_at(4ULL, 21ULL);
    cli_check(caret_at_cells(cell, 27), "the caret after the argument stands six cells further right");
    const Rect caret = caret_box();
    const int start = line_start_x(cell);
    const int row_y = caret.y + (caret.height / 2);
    pressed_with(cell_x(start, cell, 23), row_y, BUTTON_LEFT);
    released_with(cell_x(start, cell, 23), row_y, BUTTON_LEFT);
    cli_check((editor_frame() != EMBED_NULL) && (editor_frame()->cursor.line == 4ULL) &&
                  (editor_frame()->cursor.col == 20ULL),
              "a press on the hint puts the cursor before the argument");
    // the first press takes the claim from the keys, and the row moves as the edges slide back
    const Rect moved = caret_box();
    const int moved_x = cell_x(line_start_x(cell), cell, 28);
    pressed_with(moved_x, moved.y + (moved.height / 2), BUTTON_LEFT);
    released_with(moved_x, moved.y + (moved.height / 2), BUTTON_LEFT);
    cli_check((editor_frame() != EMBED_NULL) && (editor_frame()->cursor.col == 22ULL),
              "a press past the hint takes its cells out of the column");
    cli_check(asked("parameter-hints", "off") && !gui_switches.state()->parameter_hints && (shown->count == 0u),
              "Parameter Names off takes the hints away");
    cursor_shown_at(4ULL, 21ULL);
    cli_check(caret_at_cells(cell, 21), "and the code goes back to its cells");
}

// View, Find the Slow Plugin. A notice tells the time of the plugins' code, or that no plugin's code ran
static void slow_plugin_checked(void)
{
    cli_check(asked("find-slow-plugin", EMBED_NULL), "find-slow-plugin runs");
    stepped();
    char notice[PATH_MAX_LEN] = "";
    const int told = notice_displayed(&(NoticesCfg){.text_out = notice});
    const char *const none = command_line_message("view.slow-plugins-none");
    const char *const slowest = command_line_message("view.slow-plugins");
    cli_check(told && (cellul.starts(&(CatenaFinitaCfg){.src = notice, .other = none, .cap = PATH_MAX_LEN}) ||
                       cellul.starts(&(CatenaFinitaCfg){.src = notice, .other = slowest, .cap = PATH_MAX_LEN})),
              "and its notice tells the time of the plugins' code");
}

// View, Memory Budget. A number past the bounds saves nothing. A number inside them goes into the setting. The pool's
// read of the setting before the pool is there then gives that budget, up to the next 32 MiB
static void memory_budget_checked(void)
{
    char folder[PATH_MAX_LEN];
    (void)EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder);
    char value_text[NAME_MAX_LEN];
    cli_check(!asked("memory-budget", "12") && (pool_budget_bytes() == POOL_BYTES),
              "a budget under the least saves nothing, and the pool keeps its own size");
    cli_check(asked("memory-budget", "500"), "a budget inside the bounds runs");
    StateEntries entries = state_entries_alloc(&(StateEntriesCfg){.folder = folder, .owner = g_view_owner});
    const char *const saved = state_entry_value(&(StateEntryCfg){
        .entries = &entries, .key = POOL_BUDGET_KEY, .out = value_text, .capacity = EMBED_SIZEOF(value_text)});
    cli_check((saved != EMBED_NULL) && same(saved, "500"), "and goes into its setting");
    state_entries_release(&(StateEntriesCfg){.entries = &entries});
    cli_check(pool_budget_bytes() == (512ULL << 20u),
              "the pool's read of the setting gives the budget up to the next 32 MiB");
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    (void)state_value_save(
        &(StateValueCfg){.folder = folder, .key = POOL_BUDGET_KEY, .value = EMBED_NULL, .err_msg = &err_msg});
    cli_check(pool_budget_bytes() == POOL_BYTES, "with no budget set, the pool keeps its own size");
}

// View, Hide Tool Strip Until Its Edge. The switch takes the side_menu away with no edit under way, and the bar and the
// status bar stay. A rest in the head's band brings nothing. A rest in the left band brings the strip, and it goes
// again after the pointer leaves it. The switch off gives the column back
static void strip_edge_checked(void)
{
    const int collapse_before = gui_chrome_record.state()->autohide_wanted;
    (void)asked("auto-collapse", "off");
    cli_check(asked("strip-edge", "on") && gui_chrome_record.state()->strip_edge &&
                  gui_chrome_record.state()->claim.autohidden && gui_chrome_record.state()->claim.left_alone &&
                  view_checked_on("Hide Tool Strip Until Its Edge"),
              "strip-edge on makes a claim of the strip alone and shows checked");
    stepped_for(AUTOHIDE_ANIMATION_MS + 100ULL);
    const WindowFrame *const frame = &s_window.frame;
    cli_check((frame->side_menu.x + frame->side_menu.width <= 0) && (frame->work.x < frame->side_menu.width) &&
                  (frame->top_menu.y == 0) && (frame->status.y + frame->status.height == (int)frame->height),
              "the strip goes off the window, the work takes its column, and the bar and the status bar stay");
    moved((int)frame->width / 2, 2);
    stepped_for(AUTOHIDE_SHOW_DELAY_MS + AUTOHIDE_ANIMATION_MS + 100ULL);
    cli_check((gui_chrome_record.state()->claim.displayed == AUTOHIDE_NONE) && (frame->top_menu.y == 0),
              "a rest in the head's band brings nothing");
    moved(2, 400);
    displayed_waited(AUTOHIDE_LEFT);
    cli_check((gui_chrome_record.state()->claim.displayed == AUTOHIDE_LEFT) && (frame->side_menu.x >= 0) &&
                  (frame->work.x >= frame->side_menu.x + frame->side_menu.width),
              "a rest in the left band brings the strip, and the work gives it room");
    moved((int)frame->width / 2, (int)frame->height / 2);
    displayed_waited(AUTOHIDE_NONE);
    cli_check((gui_chrome_record.state()->claim.displayed == AUTOHIDE_NONE) &&
                  (frame->side_menu.x + frame->side_menu.width <= 0),
              "the strip goes again after the pointer leaves it");
    cli_check(asked("strip-edge", "off") && !gui_chrome_record.state()->strip_edge &&
                  !gui_chrome_record.state()->claim.autohidden && !view_checked_on("Hide Tool Strip Until Its Edge"),
              "strip-edge off lets the claim go");
    stepped_for(AUTOHIDE_ANIMATION_MS + 100ULL);
    cli_check(frame->side_menu.x == 0, "and the strip is back in its column");
    if (collapse_before)
    {
        (void)asked("auto-collapse", "on");
    }
}

// the hit of the main window at x, y, as the system asks for it
static unsigned int main_hit(int x, int y)
{
    return EMBED_CALL(cli_window_input.hit, GuiWindowInputCfg, .window_read = &s_window,
                      .input = &(Input){.x = x, .y = y});
}

// View, System Title Bar. The switch on hides the window's own controls, and the bar's tools go to the bar's right
// end. The window's corner, its bar and the place of its close control then answer as the client. The switch off brings
// the controls, the drag of the bar and the edges back. Each state saves under its key and shows in the menu's check
static void system_title_checked(void)
{
    const WindowFrame *const frame = &s_window.frame;
    const Rect close = EMBED_CALL(window_controls.rect, ControlsCfg, .frame = frame, .which = CONTROL_CLOSE);
    const int close_x = close.x + (close.width / 2);
    const int close_y = close.y + (close.height / 2);
    const int tools_before = frame->top_menu_tools.x;
    // a place on the bar that no title, tool or mark of the window holds
    const int bar_x = frame->top_menu_tools.x - 4;
    const int bar_y = frame->top_menu.y + (frame->top_menu.height / 2);
    cli_check((main_hit(1, 1) == HIT_TOP_LEFT) && (main_hit(close_x, close_y) == HIT_CLOSE) &&
                  (main_hit(bar_x, bar_y) == HIT_CAPTION) && !view_checked_on("System Title Bar"),
              "without the system's title bar the window's corner sizes it, its bar moves it and its close closes it");
    cli_check(asked("system-title", "on") && gui_chrome_record.state()->system_title && frame->controls_hidden &&
                  view_checked_on("System Title Bar") && (frame->top_menu_tools.x > tools_before) &&
                  state_saved("system-title", "true"),
              "system-title on hides the controls, moves the bar's tools to its end, saves and shows checked");
    cli_check(
        (main_hit(1, 1) == HIT_CLIENT) && (main_hit(close_x, close_y) == HIT_CLIENT) &&
            (main_hit(bar_x, bar_y) == HIT_CLIENT) &&
            (EMBED_CALL(window_controls.hit, ControlsCfg, .frame = frame, .x = close_x, .y = close_y) == CONTROL_NONE),
        "with the system's title bar the corner, the bar and the close control's place are the client's");
    cli_check(asked("system-title", "off") && !gui_chrome_record.state()->system_title && !frame->controls_hidden &&
                  !view_checked_on("System Title Bar") && (frame->top_menu_tools.x == tools_before) &&
                  state_saved("system-title", "false") && (main_hit(1, 1) == HIT_TOP_LEFT) &&
                  (main_hit(close_x, close_y) == HIT_CLOSE),
              "system-title off brings the controls, the bar's tools, the corner and the close control back");
}

// The View menu's switches and tool views through the interface. The check turns whitespace marks, the eased scroll,
// the sticky rows and the claim off and on. Each switch saves its value under its key and shows checked in the menu. A
// tool view opens and closes the side_menu's tool.
static void view_checked(void)
{
    cli_check(asked("render-whitespace", "on") && EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->whitespace &&
                  view_checked_on("Render Whitespace"),
              "whitespace on marks spaces and tabs and shows checked");
    cli_check(asked("render-whitespace", EMBED_NULL) && !EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->whitespace,
              "render-whitespace without a word turns it off");
    cli_check(asked("smooth-scroll", "off") && !gui_scroll.state()->smooth && !view_checked_on("Smooth Scrolling"),
              "smooth-scroll off stops the ease");
    cli_check(asked("smooth-scroll", "on") && gui_scroll.state()->smooth, "and on starts it again");
    cli_check(asked("toolbar", "off") && s_window.frame.toolbar_hidden && (s_window.frame.top_menu_tools.width == 0) &&
                  !view_checked_on("Toolbar"),
              "toolbar off hides the bar's tools");
    cli_check(asked("toolbar", "on") && !s_window.frame.toolbar_hidden && (s_window.frame.top_menu_tools.width != 0) &&
                  view_checked_on("Toolbar"),
              "and on shows them again");
    cli_check(asked("sticky-scroll", "off") && !view_sticky() && !view_checked_on("Sticky Scroll"),
              "sticky-scroll off takes the sticky rows out of the frames");
    cli_check(asked("sticky-scroll", "on") && view_sticky(), "and on puts them back");
    cli_check(asked("auto-collapse", "off") && !gui_chrome_record.state()->autohide_wanted &&
                  !gui_chrome_record.state()->claim.autohidden && !view_checked_on("Auto Collapse Panes"),
              "auto-collapse off lets the claim go");
    cli_check(asked("auto-collapse", "on") && gui_chrome_record.state()->autohide_wanted, "and on allows it again");
    char folder[PATH_MAX_LEN];
    (void)EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder);
    StateEntries entries = state_entries_alloc(&(StateEntriesCfg){.folder = folder, .owner = g_view_owner});
    char retained_text[NAME_MAX_LEN];
    const char *const retained = state_entry_value(&(StateEntryCfg){.entries = &entries,
                                                                    .key = "render-whitespace",
                                                                    .out = retained_text,
                                                                    .capacity = EMBED_SIZEOF(retained_text)});
    cli_check((retained != EMBED_NULL) && same(retained, "false"), "a switch is saved as its setting");
    state_entries_release(&(StateEntriesCfg){.entries = &entries});
    int comms = -1;
    for (unsigned int at = 0u; at < cli_view_tools_count; at += 1u)
    {
        if (same(cli_view_tools[at].name, "comms"))
        {
            // the tools are fewer than an int counts
            comms = (int)at;
        }
    }
    cli_check(asked("comms-view", EMBED_NULL) && (gui_chrome_record.state()->side_menu.panes->foot == comms),
              "comms-view opens the Comms tool at the foot");
    cli_check(asked("comms-view", EMBED_NULL) && (gui_chrome_record.state()->side_menu.panes->foot == SIDE_MENU_NONE),
              "and closes it again");
    // the Containers pane's kind, read from a kubectl that is not there, and so the same on every machine
    int containers = -1;
    for (unsigned int at = 0u; at < cli_view_tools_count; at += 1u)
    {
        if (same(cli_view_tools[at].name, "containers"))
        {
            // the tools are fewer than an int counts
            containers = (int)at;
        }
    }
    cli_check(EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_KUBECTL",
                         .value = "/check/no-kubectl-here"),
              "ORIOR_KUBECTL names a program that is not there");
    static const char *const s_pods[1] = {"pods"};
    static const char *const s_boats[1] = {"boats"};
    CliContainersPaneStatus containers_status;
    const int typed = asked_words("containers-type", s_pods, 1u);
    EMBED_CALL(cli_containers_pane.status, CliContainersPaneCfg, .status_out = &containers_status);
    cli_check(typed && (gui_chrome_record.state()->side_menu.panes->foot == containers) &&
                  (containers_status.kind == CLI_CONTAINERS_PODS),
              "containers-type pods shows the Containers pane on the cluster's pods");
    cli_check(!asked_words("containers-type", s_boats, 1u), "containers-type refuses a kind that is neither");
    EMBED_CALL(cli_containers_pane.waited, CliContainersPaneCfg, .kind = 0u);
    cli_check(asked("containers-view", EMBED_NULL) &&
                  (gui_chrome_record.state()->side_menu.panes->foot == SIDE_MENU_NONE),
              "containers-view closes the Containers pane");
}

// The Run menu's test commands. The parallel switch goes off and on, by its word and from where it is. Then a stop
// with no run, and a run of the failed tests with none failed. The switch ends as it began
static void tests_menu_checked(void)
{
    const int began = EMBED_CALL(cli_tests_pane.parallel, CliTestsPaneCfg, .at = 0u);
    cli_check(asked("parallel-tests", "off") && !EMBED_CALL(cli_tests_pane.parallel, CliTestsPaneCfg, .at = 0u),
              "parallel-tests off runs the files one after another");
    cli_check(asked("parallel-tests", "on") && EMBED_CALL(cli_tests_pane.parallel, CliTestsPaneCfg, .at = 0u),
              "and on spreads them over the cores");
    cli_check(asked("parallel-tests", EMBED_NULL) && !EMBED_CALL(cli_tests_pane.parallel, CliTestsPaneCfg, .at = 0u),
              "and without a word turns it from where it is");
    cli_check(asked("cancel-test-run", EMBED_NULL) && !EMBED_CALL(cli_tests_pane.running, CliTestsPaneCfg, .at = 0u),
              "stop-tests runs with no run going on");
    cli_check(asked("rerun-failed-tests", EMBED_NULL), "rerun-failed-tests runs");
    EMBED_CALL(cli_tests_pane.stop, CliTestsPaneCfg, .at = 0u);
    (void)asked("parallel-tests", began ? "on" : "off");
    // The update of the snapshots runs on a job of the window itself. The tree has no build, and the job's notice
    // tells why
    cli_check(asked("update-snapshots", EMBED_NULL), "update-snapshots runs in the window");
    cli_build_snapshots_waited();
    stepped();
    char snapshots[PATH_MAX_LEN] = "";
    const int told = notice_displayed(&(NoticesCfg){.text_out = snapshots});
    cli_check(told && command_line_notice_failed() &&
                  cellul.has(&(CatenaFinitaCfg){
                      .src = snapshots, .cap = POOL_BYTES, .other = "No Maven or Gradle build here", .other_cap = 29u}),
              "and with no build its notice tells why");
}

// The sync's place saved for this machine in orior's own folder, the place an export or an import with none takes
static void sync_place_checked(void)
{
    cli_check(asked("sync.place", "sync_place_checked"), "sync.place runs with its file or folder");
    char folder[PATH_MAX_LEN];
    (void)EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder);
    StateEntries entries = state_entries_alloc(&(StateEntriesCfg){.folder = folder, .owner = g_view_owner});
    char saved_text[PATH_MAX_LEN];
    const char *const saved = state_entry_value(&(StateEntryCfg){
        .entries = &entries, .key = CLI_SYNC_PLACE_KEY, .out = saved_text, .capacity = EMBED_SIZEOF(saved_text)});
    cli_check((saved != EMBED_NULL) && same(saved, "sync_place_checked"), "and saves it as this machine's place");
    state_entries_release(&(StateEntriesCfg){.entries = &entries});
}

// whether the explorer has a row at `path`
static int explorer_has(const char *path)
{
    CliExplorerRow row;
    int has = 0;
    for (unsigned int at = 0u; !has && cli_files_explorer_row(&(CliFilesExplorerCfg){.at = at, .row = &row}); at += 1u)
    {
        has = cellul.eq(&(CatenaFinitaCfg){.src = row.path, .other = path, .cap = PATH_MAX_LEN});
    }
    return has;
}

// A folder and a file from beside the tree added to the window and taken away. The folder is the tree's path with
// `_added` after it, and the file is in that folder
static void added_checked(void)
{
    char folder[PATH_MAX_LEN];
    VerbaLinea line = {folder, EMBED_SIZEOF(folder), 0ULL};
    mmgr_line_put(&line, s_root);
    mmgr_line_put(&line, "_added");
    (void)mmgr_line_finish(&line);
    char file[PATH_MAX_LEN];
    VerbaLinea file_line = {file, EMBED_SIZEOF(file), 0ULL};
    mmgr_line_put(&file_line, folder);
    mmgr_line_put(&file_line, "/beside.txt");
    (void)mmgr_line_finish(&file_line);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder);
    (void)EMBED_CALL(path_bytes_internal.file_append, PathBytesCtx, .path = file, .bytes = "beside\n", .size = 7ULL,
                     .fresh = 1);
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = folder, .cap = EMBED_SIZEOF(folder)});
    const char *const base =
        folder + length - cellul.span_not_last(&(CatenaFinitaCfg){.src = folder, .cap = length, .other = "/\\"});
    char mounted[PATH_MAX_LEN];
    VerbaLinea mounted_line = {mounted, EMBED_SIZEOF(mounted), 0ULL};
    mmgr_line_ch(&mounted_line, '@');
    mmgr_line_put(&mounted_line, base);
    (void)mmgr_line_finish(&mounted_line);
    if (cli_files_explorer_rows() == 0u)
    {
        cli_files_explorer_show(&(CliFilesExplorerCfg){.root = s_root});
    }
    cli_check(asked("add-folder", folder) && explorer_has(mounted), "add-folder lists the folder in the explorer");
    const int file_asked = asked("add-file", file);
    const int file_at = editor_view_displayed();
    char file_path[PATH_MAX_LEN];
    cli_check(file_asked && (file_at >= 0) &&
                  view_path_at(&(ViewAtCfg){.at = (unsigned int)file_at, .path_out = file_path}) &&
                  cellul.eq(&(CatenaFinitaCfg){.src = file_path, .other = "@beside.txt", .cap = PATH_MAX_LEN}),
              "add-file opens the file in a tab");
    (void)asked("close-editor", EMBED_NULL);
    cli_check(asked("file-remove", mounted) && !explorer_has(mounted),
              "file-remove takes the folder out of the explorer");
    cli_check(asked("file-remove", "beside.txt") && !asked("file-remove", "beside.txt"),
              "file-remove takes the file away once, and refuses a name with no mount");
    file_written("empty.code-workspace", "{ \"folders\": [] }\n");
    char workspace[PATH_MAX_LEN];
    tree_path("empty.code-workspace", workspace);
    cli_check(!asked("open-workspace", workspace) && command_line_notice_failed(),
              "open-workspace refuses a workspace file that names no folder");
}

// A report of `count` diagnostics for the tree's file `path`, passed to the problems as a server hands one. Each is at
// the line of its place among them, from its column 0 to its column 4, with the message `x`
static void problems_reported(const char *path, unsigned int count)
{
    const embed_word path_bytes = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = POOL_BYTES}) + 1u;
    const unsigned long long path_at = SERVER_REPORT_ITEM_AT(count);
    const unsigned long long message_at = path_at + path_bytes;
    const CarcerMovableEntry *const report = g_platform_guard->movable_buf_alloc(message_at + 2u, g_servers_owner);
    if (report == EMBED_NULL)
    {
        return;
    }
    const ServerReportHead head = {count, path_at};
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = report, .offset = 0ULL, .src = &head, .bytes = EMBED_SIZEOF(head)});
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = report, .offset = path_at, .src = path, .bytes = path_bytes});
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = report, .offset = message_at, .src = "x", .bytes = 2u});
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const ServerStoredDiagnostic item = {at, 0ULL, at, 4ULL, 1u, message_at, 1u};
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = report, .offset = SERVER_REPORT_ITEM_AT(at), .src = &item, .bytes = EMBED_SIZEOF(item)});
    }
    const ServersSink sink = servers_problems_sink(&(ServersProblemsCfg){.root = s_root});
    int taken = 0;
    sink.diagnostics(
        &(ServerDiagnosticsCfg){.path = path, .item = EMBED_NULL, .count = count, .report = report, .taken = &taken});
    if (!taken)
    {
        servers_report_release(&(ServersReportCfg){.report = report});
    }
    stepped();
}

// the displayed view's cursor line, or the max where no view shows
static unsigned long long cursor_line(void)
{
    stepped();
    const ViewFrame *const frame = editor_frame();
    return (frame != EMBED_NULL) ? frame->cursor.line : 0xffffffffffffffffULL;
}

// whether the view on display shows the file `name`
static int problems_shown(const char *name)
{
    char shown[PATH_MAX_LEN];
    const int displayed = editor_view_displayed();
    // the view on display is among the views where it is not negative
    return (displayed >= 0) && view_path_at(&(ViewAtCfg){.at = (unsigned int)displayed, .path_out = shown}) &&
           cellul.eq(&(CatenaFinitaCfg){.src = shown, .other = name, .cap = PATH_MAX_LEN});
}

// F8 and Shift+F8 step through a file's diagnostics by their places, and past the last come round to the first
static void problems_go_checked(void)
{
    file_written("problems_a.txt", "a\nb\nc\nd\n");
    problems_reported("problems_a.txt", 3u);
    cli_check(tab_opened("problems_a.txt") && (cursor_line() == 0ULL), "the file with problems opens at its top");
    key_pressed("F8");
    cli_check(cursor_line() == 1ULL, "F8 goes to the next problem after the cursor");
    key_pressed("Shift+F8");
    cli_check(cursor_line() == 0ULL, "Shift+F8 goes back to the problem before the cursor");
    // Other files of the tree can hold problems of their own servers. F8 once for each problem of them all comes round
    // to the first again, through every file. A server can give or withdraw a problem while the keys go on. Thus the
    // keys go on until the first shows, and the most of them is the count of the problems and eight more
    unsigned int pressed = 0u;
    int round = 0;
    while (!round && (pressed < servers_problems_counts().items + 8u))
    {
        key_pressed("F8");
        pressed += 1u;
        round = (cursor_line() == 0ULL) && problems_shown("problems_a.txt");
    }
    cli_check(round && (pressed >= 3u), "F8 after the last problem of them all comes round to the first");
    // a problem of a file that is not there does not stop the keys, and Shift+F8 passes it too
    problems_reported("problems_a_gone.txt", 1u);
    round = 0;
    for (pressed = 0u; !round && (pressed < servers_problems_counts().items + 8u); pressed += 1u)
    {
        key_pressed("F8");
        round = (cursor_line() == 0ULL) && problems_shown("problems_a.txt");
    }
    cli_check(round, "F8 goes past the problem of a file that does not open");
    round = 0;
    for (pressed = 0u; !round && (pressed < servers_problems_counts().items + 8u); pressed += 1u)
    {
        key_pressed("Shift+F8");
        round = (cursor_line() == 0ULL) && problems_shown("problems_a.txt");
    }
    cli_check(round, "Shift+F8 goes past the problem of a file that does not open");
    problems_reported("problems_a_gone.txt", 0u);
    problems_reported("problems_a.txt", 0u);
    (void)asked("close-editor", EMBED_NULL);
}

// whether the side pane shows, after the window steps past its slide
static int side_shown(void)
{
    stepped_for(600ULL);
    return EMBED_CALL(window_sides.is, SidesCfg, .sides_read = &gui_chrome_record.state()->sides,
                      .side_menu_read = &gui_chrome_record.state()->side_menu, .time_ms = clock_milliseconds());
}

// create-file makes a file with its folders and opens it, refuses one that is there, and Ctrl+N asks for its path
static void create_file_checked(void)
{
    cli_check(asked("create-file", "made_here/new_file.txt") && tab_opened("made_here/new_file.txt") &&
                  file_reads("made_here/new_file.txt", ""),
              "create-file makes an empty file with its folder and opens it");
    cli_check(!asked("create-file", "made_here/new_file.txt") && command_line_notice_failed(),
              "create-file refuses a file that is there already");
    (void)asked("close-editor", EMBED_NULL);
    key_pressed("Ctrl+N");
    cli_check(EMBED_CALL(gui_rename.state, GuiRenameCfg, .box = GUI_RENAME_WORDS)->open,
              "Ctrl+N opens the box that asks for the file's path");
    key_pressed("Escape");
}

// Ctrl+B hides the side pane where it shows, and shows it again
static void side_bar_checked(void)
{
    const int before = side_shown();
    key_pressed("Ctrl+B");
    const int once = side_shown();
    key_pressed("Ctrl+B");
    const int twice = side_shown();
    cli_check((once != before) && (twice == before), "Ctrl+B hides the side pane and shows it again");
}

// Quick Fix at clangd's error on a line with no semicolon opens a menu of its fixes, and the fix applies. The window
// passes a C file to clangd as its language server
static void quick_fix_checked(void)
{
    // another C file open first, which clangd also gets as a slice
    file_written("other.c", "int other(void)\n{\n    return 0\n}\n");
    (void)tab_opened("other.c");
    const unsigned long long other_until = clock_milliseconds() + 30000ULL;
    int other_reported = 0;
    while (!other_reported && (clock_milliseconds() < other_until))
    {
        stepped_for(100ULL);
        ProblemRow other_row;
        for (unsigned int at = 0u;
             !other_reported && servers_problems_row(&(ServersProblemsCfg){.at = at, .row = &other_row}); at += 1u)
        {
            other_reported = other_row.is_file &&
                             cellul.has(&(CatenaFinitaCfg){
                                 .src = other_row.path, .cap = PATH_MAX_LEN, .other = "other.c", .other_cap = 7u});
        }
    }
    if (!other_reported)
    {
        // A second open of the file gives back why the server did not start, for the failure below
        char why_text[PATH_MAX_LEN] = "";
        VerbaLinea why = {why_text, EMBED_SIZEOF(why_text), 0ULL};
        char other_path[PATH_MAX_LEN];
        VerbaLinea other_line = {other_path, EMBED_SIZEOF(other_path), 0ULL};
        mmgr_line_put(&other_line, s_root);
        mmgr_line_put(&other_line, "/other.c");
        (void)mmgr_line_finish(&other_line);
        static const char s_other_text[] = "int other(void)\n{\n    return 0\n}\n";
        const ServersSink sink = servers_problems_sink(&(ServersProblemsCfg){.root = s_root});
        int served = 0;
        const int opened = EMBED_CALL(servers_root.open, ServersRootCfg, .root = s_root, .path = other_path,
                                      .language = "c", .text = s_other_text, .size = EMBED_SIZEOF(s_other_text) - 1u,
                                      .sink = &sink, .served = &served, .err_msg = &why);
        (void)mmgr_line_finish(&why);
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  clangd: open ");
        mmgr_line_decimal_signed(&engine_note.line, opened);
        mmgr_line_put(&engine_note.line, ", served ");
        mmgr_line_decimal_signed(&engine_note.line, served);
        mmgr_line_put(&engine_note.line, ", why ");
        mmgr_line_put(&engine_note.line, (why_text[0] != '\0') ? why_text : "none");
        // the diagnostics that the servers store of the file, and the rows of the problems
        unsigned long long published_size = 0ULL;
        char *const published = EMBED_CALL(servers_published_alloc, ServersPathSizeCtx, .path = other_path,
                                           .mapped_size = &published_size, .owner = g_checks_owner);
        mmgr_line_put(&engine_note.line, ", stored bytes ");
        mmgr_line_decimal(&engine_note.line, published_size, 1u);
        g_platform_guard->buf_release(published, g_checks_owner);
        unsigned int rows = 0u;
        ProblemRow problem;
        while (servers_problems_row(&(ServersProblemsCfg){.at = rows, .row = &problem}))
        {
            rows += 1u;
        }
        mmgr_line_put(&engine_note.line, ", problem rows ");
        mmgr_line_decimal(&engine_note.line, rows, 1u);
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    cli_check(other_reported, "clangd gives the error of another C file opened first");
    file_written("fixed.c", "int main(void)\n{\n    int x = 1\n    return x;\n}\n");
    if (!tab_opened("fixed.c"))
    {
        cli_check(0, "fixed.c opens for the quick fix");
        return;
    }
    // clangd's diagnostics of the file come as its reading of the file ends. Other files can have problems of their own
    const unsigned long long until = clock_milliseconds() + 30000ULL;
    int reported = 0;
    while (!reported && (clock_milliseconds() < until))
    {
        stepped_for(100ULL);
        ProblemRow row;
        for (unsigned int at = 0u; !reported && servers_problems_row(&(ServersProblemsCfg){.at = at, .row = &row});
             at += 1u)
        {
            reported = row.is_file && cellul.has(&(CatenaFinitaCfg){
                                          .src = row.path, .cap = PATH_MAX_LEN, .other = "fixed.c", .other_cap = 7u});
        }
    }
    cli_check(reported, "clangd gives the error of the line with no semicolon");
    // the servers that no tab needs stopped with the file's tab closed, and the file opened again starts its server
    (void)asked("close-editor", EMBED_NULL);
    cli_check(asked("servers-stop-idle", EMBED_NULL) && tab_opened("fixed.c"),
              "fixed.c opens again after its language server stopped with no tab that needed it");
    // the view opens in its server once it rests
    const unsigned long long served_until = clock_milliseconds() + 10000ULL;
    char served[PATH_MAX_LEN];
    int serving = 0;
    while (!serving && (clock_milliseconds() < served_until))
    {
        stepped_for(100ULL);
        char key[NAME_MAX_LEN];
        const int displayed = editor_view_displayed();
        serving = (displayed >= 0) && editor_view_key(&(ViewAtCfg){.at = (unsigned int)displayed, .key_out = key}) &&
                  EMBED_CALL(view_full_type.serve, ViewFullTypeCfg, .key = key, .full_out = served);
    }
    cli_check(serving, "the file opened again goes to its language server again");
    // the server that starts again gives its fixes once its reading of the file ends
    cursor_put(2ULL, 13ULL);
    const unsigned long long fixes_until = clock_milliseconds() + 20000ULL;
    int opened = 0;
    while (!opened && (clock_milliseconds() < fixes_until))
    {
        opened = asked_whole("quick-fix") && (menus_levels() != 0u) && (menus_own_count() != 0u);
        if (!opened)
        {
            stepped_for(500ULL);
        }
    }
    cli_check(opened, "Quick Fix at the error opens a menu of its fixes");
    // the first row's title runs the fix
    CommandLineItem first;
    char title[LABEL_MAX_LEN] = "";
    if (opened && menus_own_read(&(MenusCfg){.at = 0u, .item = &first}))
    {
        VerbaLinea line = {title, EMBED_SIZEOF(title), 0ULL};
        mmgr_line_put(&line, first.label);
        (void)mmgr_line_finish(&line);
    }
    menus_close(&(MenusCfg){.level = 0u});
    cli_check(asked_whole_of("quick-fix-apply", title) && asked("save", EMBED_NULL) &&
                  file_reads("fixed.c", "int main(void)\n{\n    int x = 1;\n    return x;\n}\n"),
              "quick-fix-apply with the fix's title writes the semicolon in");
    (void)asked("close-editor", EMBED_NULL);
}

// whether the view displayed is the tree's file `name`
static int displayed_is(const char *name)
{
    char shown[PATH_MAX_LEN];
    const int displayed = editor_view_displayed();
    return (displayed >= 0) && view_path_at(&(ViewAtCfg){.at = (unsigned int)displayed, .path_out = shown}) &&
           cellul.eq(&(CatenaFinitaCfg){.src = shown, .other = name, .cap = PATH_MAX_LEN});
}

// Back and Forward go between the places that opens jumped between
static void places_checked(void)
{
    file_written("place_one.txt", "one\n");
    file_written("place_two.txt", "two\n");
    (void)tab_opened("place_one.txt");
    (void)tab_opened("place_two.txt");
    key_pressed("Alt+Left");
    cli_check(displayed_is("place_one.txt"), "Alt+Left goes back to the file opened before");
    key_pressed("Alt+Right");
    cli_check(displayed_is("place_two.txt"), "Alt+Right goes forward to the file it came back from");
    (void)asked("close-editor", EMBED_NULL);
    (void)tab_opened("place_one.txt");
    (void)asked("close-editor", EMBED_NULL);
}

// The status bar's items hidden, moved and set back, each change saved as the settings that keep the layout
static void status_checked(void)
{
    const char *const hide[2] = {"memory", "off"};
    cli_check(asked_words("status-show", hide, 2u) && state_saved("status.hidden", "memory"),
              "status-show memory off hides the memory reading and saves it");
    const char *const lock_left[2] = {"lock", "left"};
    cli_check(
        asked_words("status-move", lock_left, 2u) &&
            state_saved("status.order", "indentation lock encoding line-ends selection cursor focus memory plugins"),
        "status-move lock left moves the lock a place from the right end and saves the order");
    cli_check(!asked("status-show", "nothing-here") && command_line_notice_failed(), "an item that is none is refused");
    cli_check(asked("status-reset", EMBED_NULL) && !state_saved("status.order", "") &&
                  !state_saved("status.hidden", ""),
              "status-reset sets the bar back as it starts, with no layout saved");
}

// whether the Database pane's run ends within ten seconds
static int sql_run_ended(void)
{
    const unsigned long long until = clock_milliseconds() + 10000ULL;
    while ((EMBED_CALL(cli_db_pane.running, CliDbPaneCfg, .at = 0u) ||
            EMBED_CALL(cli_db_pane.reading, CliDbPaneCfg, .at = 0u)) &&
           (clock_milliseconds() < until))
    {
        stepped_for(50ULL);
    }
    return !EMBED_CALL(cli_db_pane.running, CliDbPaneCfg, .at = 0u);
}

// Run SQL File runs the whole SQL file on the chosen SQLite connection, and Run Statement the statement at the cursor.
// With no connection chosen, the window refuses each with a notice
static void sql_run_checked(void)
{
    file_written("query.sql", "CREATE TABLE IF NOT EXISTS kept (a INTEGER);\nSELECT 1 AS one;\n");
    cli_check(tab_opened("query.sql") && !asked("run-sql-file", EMBED_NULL),
              "Run SQL File with no connection chosen is refused");
    char file[PATH_MAX_LEN];
    tree_path("kept.db", file);
    CliDbConnection connection;
    memor.set(&(MemoriaCfg){.dst = &connection, .val = 0, .bytes = EMBED_SIZEOF(connection)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = connection.name, .src = "lite", .cap = NAME_MAX_LEN});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = connection.type, .src = "sqlite", .cap = 16ULL});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = connection.file, .src = file, .cap = PATH_MAX_LEN});
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    (void)EMBED_CALL(cli_db_connection.save, CliDbConnectionCfg, .root = s_root, .connection = &connection,
                     .was = EMBED_NULL, .err_msg = &err_msg);
    EMBED_CALL(cli_db_pane.read, CliDbPaneCfg, .root = s_root);
    cli_check(asked("db-choose", "lite"), "the SQLite connection is chosen");
    cursor_put(0ULL, 3ULL);
    cli_check(asked("run-statement", EMBED_NULL) && sql_run_ended() &&
                  EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = file),
              "Run Statement runs the statement at the cursor, which makes the table's file");
    // the result's grid over the editor takes the keys until Escape closes it
    stepped_for(100ULL);
    key_pressed("Escape");
    cli_check(asked("run-sql-file", EMBED_NULL) && sql_run_ended(), "Run SQL File runs the whole file");
    stepped_for(100ULL);
    key_pressed("Escape");
    (void)asked("close-editor", EMBED_NULL);
}

// the zoom moved by its keys and its commands, and set back
static void zoom_checked(void)
{
    (void)asked("zoom-reset", EMBED_NULL);
    const unsigned int start = gui_preferences_record.state()->values.zoom_step;
    key_pressed("Ctrl+=");
    cli_check(gui_preferences_record.state()->values.zoom_step == start + 1u, "Ctrl+= zooms in a step");
    key_pressed("Ctrl+-");
    key_pressed("Ctrl+-");
    cli_check(gui_preferences_record.state()->values.zoom_step == start - 1u, "Ctrl+- zooms out a step");
    cli_check(asked("zoom-reset", EMBED_NULL) &&
                  (gui_preferences_record.state()->values.zoom_step == WINDOW_PREFERENCE_ZOOM_DEFAULT_STEP),
              "zoom-reset sets the zoom back to its default");
}

// The menus' commands that act at once, each run by the way a reader runs it: by its keys, its menu or its words. The
// servers' stop leaves the servers that a tab needs
static void commands_run_checked(void)
{
    zoom_checked();
    problems_go_checked();
    side_bar_checked();
    create_file_checked();
    quick_fix_checked();
    sql_run_checked();
    status_checked();
    places_checked();
    key_pressed("Ctrl+E");
    CliQuickView quick;
    cli_quick_view(&(CliQuickCfg){.view_out = &quick});
    cli_check(quick.open && (quick.mode == CLI_QUICK_FILES) && (quick.length == 0ULL),
              "Ctrl+E opens Quick Open Recent, the file box with no text, which lists the files opened last first");
    key_pressed("Escape");
    cli_check(asked("servers-stop-idle", EMBED_NULL), "servers-stop-idle runs");
    // A command that impero runs in its console runs on a job of the window itself. It prints on a tab of its own,
    // which starts no shell
    cli_check(asked("about", EMBED_NULL) && terminal_tabs_checked(&(TerminalTabsCfg){.name = "terminal-keys"}),
              "a command the command line runs, about, runs in the window, its tab with the keys");
    cli_command_job_waited();
    stepped();
    command_printed_checked("about", "imp ", "and its tab prints what it writes, then its end");
    (void)asked("terminal-close", EMBED_NULL);
    // A command that impero runs at a terminal runs the same way. Its refusal prints on its tab, and it ends with 2
    cli_check(asked("branch-delete", EMBED_NULL), "a command of the terminal, branch-delete, runs in the window");
    cli_command_job_waited();
    stepped();
    command_printed_checked("branch-delete", "[exited 2]", "and with no branch named it ends refused on its tab");
    (void)asked("terminal-close", EMBED_NULL);
    // Two rows give the name keys: Preferences' setting first, then Help's command of the console. The name alone
    // reads as the first. The row that a person chose says which one it is, and Help's runs as a job
    {
        CommandLineItem help_keys;
        (void)row_chosen("Help", "Keyboard Shortcuts", &help_keys);
        cli_check(!EMBED_CALL(cli_command_job.is, CliCommandJobCfg, .name = "keys"),
                  "keys by its name alone reads as Preferences' setting, which no job runs");
        cli_check(EMBED_CALL(cli_command_job.is, CliCommandJobCfg, .name = "keys", .item = &help_keys),
                  "Help's row of keys is a command of the console");
        // a part builds its own rows with no flags and no input, and such a row reads as its name
        const CommandLineItem built = {.label = "About", .command = "about", .keys = "", .args = ""};
        cli_check(EMBED_CALL(cli_command_job.is, CliCommandJobCfg, .name = "about", .item = &built),
                  "a row that a part builds, of about, reads the catalog by its name and is a command of the console");
        char keys_why[ERR_MSG_MAX_LEN];
        VerbaLinea keys_err = {keys_why, EMBED_SIZEOF(keys_why), 0ULL};
        cli_check(EMBED_CALL(cli_command_job.start, CliCommandJobCfg, .name = "keys", .item = &help_keys,
                             .words = EMBED_NULL, .count = 0u, .root = EMBED_NULL, .err_msg = &keys_err),
                  "and its job starts");
        cli_command_job_waited();
        stepped();
        command_printed_checked("keys", "Ctrl+S", "and its tab prints the keys, then its end");
        (void)asked("terminal-close", EMBED_NULL);
    }
    // A command that serves another process on its standard streams starts no job, and the window says why
    {
        char served_why[ERR_MSG_MAX_LEN];
        VerbaLinea served_err = {served_why, EMBED_SIZEOF(served_why), 0ULL};
        cli_check(!EMBED_CALL(cli_command_job.start, CliCommandJobCfg, .name = "relay", .words = EMBED_NULL,
                              .count = 0u, .root = EMBED_NULL, .err_msg = &served_err),
                  "relay, which serves another process on its standard streams, starts no job");
        (void)mmgr_line_finish(&served_err);
        cli_check(cellul.find(&(CatenaFinitaCfg){.src = served_why,
                                                 .cap = EMBED_SIZEOF(served_why),
                                                 .other = "serves another process",
                                                 .other_cap = 22u}) != EMBED_NULL,
                  "and the refusal says why");
    }
    cli_check(!asked("open-repository", EMBED_NULL), "open-repository without an address is refused");
    // A folder that is not a repository: the clone runs on its own thread, fails, and the window says why
    char nowhere[PATH_MAX_LEN];
    tree_path("no_repository_here", nowhere);
    const int started = asked("open-repository", nowhere);
    const unsigned long long until = clock_milliseconds() + 30000ULL;
    int said = 0;
    while (started && !said && (clock_milliseconds() < until))
    {
        stepped_for(20ULL);
        char notice_text[PATH_MAX_LEN] = "";
        const char *const notice = notice_displayed(&(NoticesCfg){.text_out = notice_text}) ? notice_text : EMBED_NULL;
        said =
            (notice != EMBED_NULL) && command_line_notice_failed() &&
            cellul.has(&(CatenaFinitaCfg){.src = notice, .cap = POOL_BYTES, .other = "cannot clone", .other_cap = 12u});
    }
    cli_check(started && said, "open-repository of a folder that is no repository fails on its thread with why");
    const int notes_asked = asked("show-release-notes", EMBED_NULL);
    const int notes_at = editor_view_displayed();
    char notes_path[PATH_MAX_LEN];
    cli_check(notes_asked && (notes_at >= 0) &&
                  view_path_at(&(ViewAtCfg){.at = (unsigned int)notes_at, .path_out = notes_path}) &&
                  cellul.has(&(CatenaFinitaCfg){
                      .src = notes_path, .cap = PATH_MAX_LEN, .other = "release_notes.md", .other_cap = 16u}),
              "whats-new opens the release notes in a tab");
    (void)asked("close-editor", EMBED_NULL);
    added_checked();
}

// The check's catalog for the Run pane holds one job with one word param.
static CatalogJob s_run_jobs[4];
static Param s_run_params[4];
static CatalogStep s_run_steps[4];
static Arg s_run_args[4];
static unsigned int s_run_lists[8];
static char s_run_text[1024];
static Catalog s_run_catalog;

// The Run pane is at the foot. A press on a job's param row through the window gives the pane the keys. The typed
// text reaches the param's value and leaves the editor as it is.
static void run_keys_checked(void)
{
    tabs_closed("run_typed.txt", "one\n", EMBED_NULL, EMBED_NULL);
    cli_check(tab_opened("run_typed.txt"), "a file of text opens for the Run pane check");
    cli_check(asked("run-view", EMBED_NULL) && (gui_chrome_record.state()->side_menu.panes->foot != SIDE_MENU_NONE),
              "the Run tool opens its pane at the foot");
    stepped();
    EMBED_CALL(catalog_jobs_max.begin, CatalogJobsMaxCfg, .catalog = &s_run_catalog, .jobs = s_run_jobs, .jobs_max = 4u,
               .params = s_run_params, .params_max = 4u, .steps = s_run_steps, .steps_max = 4u, .request = s_run_args,
               .args_max = 4u, .lists = s_run_lists, .lists_max = 8u, .text_out = s_run_text,
               .text_max = EMBED_SIZEOF(s_run_text));
    (void)EMBED_CALL(catalog_id_group.job, CatalogIdGroupCfg, .catalog = &s_run_catalog, .id = "build/alpha",
                     .group = "assemble", .title = "Alpha build", .file = "src/alpha.sh", .about = "builds the alpha",
                     .opens = "");
    EMBED_CALL(catalog_key_type.param, CatalogKeyTypeCfg, .catalog = &s_run_catalog, .key = "name", .type = "word",
               .required = 1);
    EMBED_CALL(catalog_text_program.step, CatalogTextProgramCfg, .catalog = &s_run_catalog, .text = "job.sh",
               .program = PROGRAM_BASH);
    EMBED_CALL(job_runs_root.read, JobRunsRootCfg, .root = EMBED_NULL, .catalog = &s_run_catalog);
    EMBED_CALL(gui_window_table.draw, GuiWindowCfg, .window = &s_window);
    cli_check(EMBED_CALL(job_runs_row.rows, JobRunsRowCfg, .row_at = 0u) == 1u, "the one group is listed");
    // Find a row by its text and a head action by its label, each in the foot pane.
    const Rect group_row =
        EMBED_CALL(gui_pane.row_rect, GuiPaneCfg, .table = gui_run_pane_table(),
                   .pane_number = 1u + (unsigned int)gui_chrome_record.state()->side_menu.panes->foot,
                   .frame = &s_window.frame, .row = 0u);
    EMBED_CALL(window_hands.cut, WindowHandsCfg, .count = 0u);
    const char *const to_row[5] = {"to", "row", "assemble", "--speed", "0"};
    cli_check(asked_words("pointer", to_row, 5u) && (window_hands.state()->driven_count == 1u) &&
                  EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = group_row,
                             .x = window_hands.state()->driven[0].x, .y = window_hands.state()->driven[0].y),
              "to row assemble queues a move inside the group's row");
    const int rows_top =
        EMBED_CALL(gui_pane.rows_top, GuiPaneCfg, .table = gui_run_pane_table(), .frame = &s_window.frame);
    EMBED_CALL(window_hands.cut, WindowHandsCfg, .count = 0u);
    const char *const to_start[5] = {"to", "action", "Start", "--speed", "0"};
    cli_check(asked_words("pointer", to_start, 5u) && (window_hands.state()->driven_count == 1u) &&
                  (window_hands.state()->driven[0].y < rows_top) &&
                  (window_hands.state()->driven[0].y > s_window.frame.terminal.y) &&
                  (window_hands.state()->driven[0].x < s_window.frame.terminal.x + (s_window.frame.terminal.width / 2)),
              "to action Start queues a move onto Start in the pane's head");
    EMBED_CALL(window_hands.cut, WindowHandsCfg, .count = 0u);
    // A press on the group's row at 0 opens it and puts the job's row at 1. A press on the job's row puts its file's
    // row at 2 and its param's row at 3.
    // The foot is one of the tools, and its pane number is its place plus 1.
    const unsigned int foot_number = 1u + (unsigned int)gui_chrome_record.state()->side_menu.panes->foot;
    static const unsigned int s_rows[3] = {0u, 1u, 3u};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        const Rect row = EMBED_CALL(gui_pane.row_rect, GuiPaneCfg, .table = gui_run_pane_table(),
                                    .pane_number = foot_number, .frame = &s_window.frame, .row = s_rows[at]);
        pressed_with(row.x + (row.width / 2), row.y + (row.height / 2), BUTTON_LEFT);
        released_with(row.x + (row.width / 2), row.y + (row.height / 2), BUTTON_LEFT);
    }
    cli_check(EMBED_CALL(job_runs_row.rows, JobRunsRowCfg, .row_at = 0u) == 4u,
              "the group opened and the job chosen list the job, its file and its param");
    cli_check(EMBED_CALL(gui_pane_record.state, GuiPaneCfg, .pane_number = foot_number)->keys,
              "the param's row pressed through the window gives the pane the keys");
    typed("ab");
    JobRunRow param;
    cli_check(EMBED_CALL(job_runs_row.row, JobRunsRowCfg, .row_at = 3u, .row_out = &param) &&
                  (param.second_length == 2ULL) &&
                  (memor.cmp(&(MemoriaCfg){.src = param.second, .other = "ab", .bytes = 2u}) == 0),
              "the text typed reaches the param's value");
    cli_check(asked("run-view", EMBED_NULL) && (gui_chrome_record.state()->side_menu.panes->foot == SIDE_MENU_NONE),
              "the Run tool closes its pane again");
    stepped();
}

// whether the folder at `path` is
static int folder_is(const char *path)
{
    return EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = path);
}

// `root` and `rest` joined with a slash into `out`, sized PATH_MAX_LEN
static void joined(const char *root, const char *rest, char *out)
{
    VerbaLinea line = {out, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, root);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, rest);
    (void)mmgr_line_finish(&line);
}

// whether the explorer's rows name `name`
static int explorer_lists(const char *name)
{
    CliExplorerRow row;
    for (unsigned int at = 0u; cli_files_explorer_row(&(CliFilesExplorerCfg){.at = at, .row = &row}); at += 1u)
    {
        if (same(row.name, name))
        {
            return 1;
        }
    }
    return 0;
}

// The window stepped until the explorer lists `name` where `listed` is 1, or lists it no more where it is 0. The step
// stops after `milliseconds`. The result is whether the explorer does
static int explorer_settles(const char *name, int listed, unsigned long long milliseconds)
{
    Wake pause = WAKE_INIT;
    const unsigned long long until = clock_milliseconds() + milliseconds;
    while ((explorer_lists(name) != listed) && (clock_milliseconds() < until))
    {
        stepped();
        (void)EMBED_CALL(wake_internal.wake_wait_for, WakeCtx, .wake = &pause, .milliseconds_u64 = 20ULL);
    }
    return explorer_lists(name) == listed;
}

// The File menu's commands through the interface. The check makes a folder in the tree and makes it a repository, and
// keeps the tree as a template. It turns auto save on, which saves a changed tab after the edits rest. It asks the
// trust question and keeps its answer, and saves the environment command's word.
static void file_checked(void)
{
    char path[PATH_MAX_LEN];
    joined(s_root, "made_here", path);
    cli_check(asked("create-folder", "made_here") && folder_is(path), "create-folder makes the folder in the tree");
    cli_check(!asked("create-folder", EMBED_NULL), "create-folder without a name is refused");
    // A folder made and a folder deleted on the disk, outside the window, list the explorer again as the watch reports
    // them. The folder holds a file, which the poll reads on a system that cannot watch the tree.
    char gone[PATH_MAX_LEN];
    joined(s_root, "gone_here", gone);
    if (cli_files_explorer_rows() == 0u)
    {
        cli_files_explorer_show(&(CliFilesExplorerCfg){.root = s_root});
    }
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = gone);
    file_written("gone_here/note.txt", "retained\n");
    cli_check(explorer_settles("gone_here", 1, 8000ULL),
              "a folder made on the disk comes into the explorer as the watch reports it");
    (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = gone);
    cli_check(explorer_settles("gone_here", 0, 8000ULL),
              "a folder deleted on the disk goes from the explorer as the watch reports it");
    char git[PATH_MAX_LEN];
    joined(path, ".git", git);
    const int repository = asked("create-repository", "made_here");
    const unsigned long long until = clock_milliseconds() + 20000ULL;
    while (cli_project_commands_waits() && (clock_milliseconds() < until))
    {
        stepped_for(WINDOW_SCROLL_STEP_MAX_MS);
    }
    cli_check(repository && folder_is(git), "create-repository makes the folder a repository");
    CommandLineItem item;
    (void)row_chosen("File", "Auto Save", &item);
    cli_check(asked("auto-save", "on") && cli_save_commands_settings()->autosave &&
                  menus_checked(&(MenusCfg){.rows = &item}),
              "auto-save on shows checked");
    cli_check(!asked("auto-save-delay", EMBED_NULL) && (cli_save_commands_settings()->autosave_ms == CLI_SAVE_REST_MS),
              "auto-save-delay without the seconds is refused and the rest is");
    cli_check(same(s_ask.answer.text, "the window refused auto-save-delay"),
              "a command of the window's that refuses its words is answered as refused");
    cli_check(!asked("no-such-command", EMBED_NULL) &&
                  same(s_ask.answer.text, "no-such-command is not a command of the window's"),
              "a command the window has none of is answered as none of its");
    cli_check(asked("auto-save-delay", "3") && (cli_save_commands_settings()->autosave_ms == 3000ULL),
              "auto-save-delay sets the rest in seconds");
    cli_check(asked("trim", "on") && cli_save_commands_settings()->trim, "trim on is retained");
    tabs_closed("retained.txt", "alpha  \n", EMBED_NULL, EMBED_NULL);
    cli_check(tab_opened("retained.txt"), "a file opens");
    typed("x");
    // An edit that does not reach the view fails with a report of where the text went. The report names the views
    // open, the one displayed, the dialog, the part that takes the keys, and the notice displayed.
    char edited_why[ERR_MSG_MAX_LEN];
    VerbaLinea edited_line = {edited_why, EMBED_SIZEOF(edited_why), 0ULL};
    mmgr_line_put(&edited_line, "an edit marks the tab changed and starts the rest");
    if (!changed(0u) || (cli_save_commands_settings()->edited_ms == 0ULL))
    {
        mmgr_line_put(&edited_line, ": views ");
        mmgr_line_decimal(&edited_line, editor_view_count(), 1u);
        mmgr_line_put(&edited_line, (editor_view_displayed() < 0) ? ", none displayed" : ", displayed ");
        if (editor_view_displayed() >= 0)
        {
            // Explicit cast widens the index the view count bounds
            mmgr_line_decimal(&edited_line, (embed_u64)editor_view_displayed(), 1u);
        }
        mmgr_line_put(&edited_line, EMBED_CALL(gui_dialog_window.read, DialogWindowCfg)->dialog.displayed
                                        ? ", dialog up"
                                        : ", dialog down");
        mmgr_line_put(&edited_line, terminal_tabs_checked(&(TerminalTabsCfg){.name = "terminal-keys"})
                                        ? ", terminal keys"
                                        : ", editor keys");
        mmgr_line_put(&edited_line, gui_caret.state()->editing ? ", editing" : ", not editing");
        mmgr_line_put(&edited_line, EMBED_CALL(wordmark_still_table.state, WordmarkStillCfg)->exists
                                        ? ", name's pane up"
                                        : ", name's pane down");
        char notice[PATH_MAX_LEN] = "";
        if (notice_displayed(&(NoticesCfg){.text_out = notice}))
        {
            mmgr_line_put(&edited_line, ", notice ");
            mmgr_line_put(&edited_line, notice);
        }
    }
    (void)mmgr_line_finish(&edited_line);
    cli_check(changed(0u) && (cli_save_commands_settings()->edited_ms != 0ULL), edited_why);
    test_clock_set(cli_save_commands_settings()->edited_ms + 2000ULL);
    stepped();
    cli_check(changed(0u), "before the rest is up the tab stays changed");
    test_clock_set(cli_save_commands_settings()->edited_ms + cli_save_commands_settings()->autosave_ms + 1ULL);
    stepped();
    test_clock_set(GUI_TEST_CLOCK_MACHINE);
    // a save the file writer refused leaves a failure's notice, which the check carries
    char saved_why[ERR_MSG_MAX_LEN];
    VerbaLinea saved_line = {saved_why, EMBED_SIZEOF(saved_why), 0ULL};
    mmgr_line_put(&saved_line, "the rest past, auto save clears the changed mark");
    char notice[PATH_MAX_LEN] = "";
    if (changed(0u) && notice_displayed(&(NoticesCfg){.text_out = notice}))
    {
        mmgr_line_put(&saved_line, ": ");
        mmgr_line_put(&saved_line, notice);
    }
    (void)mmgr_line_finish(&saved_line);
    cli_check(!changed(0u), saved_why);
    cli_check(file_reads("retained.txt", "xalpha  \n"),
              "the rest past, auto save writes the tab to the disk as it is, the blanks at its line's end retained");
    cli_check(asked("auto-save", "off") && !cli_save_commands_settings()->autosave, "auto-save off");
    cli_check(asked("final-newline", "on") && cli_save_commands_settings()->final_newline,
              "final-newline on is retained");
    tabs_closed("tidy.txt", "alpha  \nbeta\t\ngamma", EMBED_NULL, EMBED_NULL);
    cli_check(tab_opened("tidy.txt"),
              "a file with blanks at its lines' ends and no line end after its last line opens");
    typed("x");
    cli_check(asked("save", EMBED_NULL) && !changed(0u) && file_reads("tidy.txt", "xalpha\nbeta\ngamma\n"),
              "Save takes the blanks off the lines' ends and puts a line end after the last line");
    key_pressed("Mod+Z");
    cli_check(changed(0u), "one undo takes the tidy back whole, and the tab reads changed");
    (void)row_chosen("File", "Format On Save", &item);
    cli_check(asked("format-on-save", "on") && cli_save_commands_settings()->format_on_save &&
                  menus_checked(&(MenusCfg){.rows = &item}),
              "format-on-save on shows checked");
    cli_check(asked("save", EMBED_NULL) && file_reads("tidy.txt", "xalpha\nbeta\ngamma\n"),
              "a save with Format On Save on writes a file whose language no formatter formats, tidied");
    cli_check(asked("format-on-save", "off") && !cli_save_commands_settings()->format_on_save, "format-on-save off");
    cli_check(asked("trim", "off") && !cli_save_commands_settings()->trim, "trim off");
    cli_check(asked("final-newline", "off") && !cli_save_commands_settings()->final_newline, "final-newline off");
    char templates[PATH_MAX_LEN];
    cli_check(EMBED_CALL(cli_templates_table.folder, CliTemplatesCfg, .folder = templates),
              "the templates' folder is known");
    char retained[PATH_MAX_LEN];
    joined(templates, "retained_tree", retained);
    cli_check(asked("retain-template", "retained_tree") && folder_is(retained),
              "retain-template copies the tree under its name");
    int trusted = 0;
    cli_check(!cli_trust_answer(&(CliTrustTreeCfg){.tree = s_root, .trusted = &trusted}),
              "the tree has no trust answer yet");
    cli_check(asked("manage-workspace-trust", EMBED_NULL) &&
                  EMBED_CALL(gui_dialog_window.read, DialogWindowCfg)->dialog.displayed &&
                  gui_questions.state()->trust &&
                  same(EMBED_CALL(gui_dialog_window.read, DialogWindowCfg)->dialog.label[0], "Trust"),
              "trust-tree asks in the dialog");
    EMBED_CALL(gui_window_dialog_table.input, DialogWindowCfg, .input = &(Input){.type = INPUT_KEY, .name = "Enter"});
    stepped();
    cli_check(!gui_questions.state()->trust &&
                  cli_trust_answer(&(CliTrustTreeCfg){.tree = s_root, .trusted = &trusted}) && trusted,
              "Trust pressed, the tree's answer is retained as trusted");
    cli_check(asked("environment", "none"), "environment runs with a word");
    cli_check(!asked("environment", EMBED_NULL), "and is refused without one");
    cli_check(asked("reload-plugins", EMBED_NULL), "reload-plugins runs");
    char folder[PATH_MAX_LEN];
    (void)EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder);
    StateEntries entries = state_entries_alloc(&(StateEntriesCfg){.folder = folder, .owner = g_view_owner});
    char place_text[NAME_MAX_LEN];
    const char *const place = state_entry_value(&(StateEntryCfg){
        .entries = &entries, .key = "environment", .out = place_text, .capacity = EMBED_SIZEOF(place_text)});
    cli_check((place != EMBED_NULL) && same(place, "none"), "the environment setting is saved");
    state_entries_release(&(StateEntriesCfg){.entries = &entries});
}

// the text saved under `key` in the home's state, the same as `required`
static int state_saved(const char *key, const char *required)
{
    char folder[PATH_MAX_LEN];
    (void)EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder);
    StateEntries entries = state_entries_alloc(&(StateEntriesCfg){.folder = folder, .owner = g_view_owner});
    char retained_text[4096];
    const char *const retained = state_entry_value(&(StateEntryCfg){
        .entries = &entries, .key = key, .out = retained_text, .capacity = EMBED_SIZEOF(retained_text)});
    const int saved = (retained != EMBED_NULL) && same(retained, required);
    state_entries_release(&(StateEntriesCfg){.entries = &entries});
    return saved;
}

// whether the row whose check is `checks` shows checked
static int checks_on(const char *checks)
{
    const CommandLineItem item = {.label = "", .command = "", .keys = "", .args = "", .needs = "", .checks = checks};
    return menus_checked(&(MenusCfg){.rows = &item});
}

// The Edit menu's commands through the interface. The check fills a paragraph to the documentation margin. It records
// a macro, plays it, keeps it and plays it by name. It compares the clipboard against the displayed file, displays
// Local History's snapshot, and saves the settings.
static void edit_checked(void)
{
    cli_check(asked("doc-margin", "12") && (view_fill() == 12ULL), "doc-margin sets the fill's width");
    tabs_closed("fill.txt", "aa bb cc dd ee\nff gg\n", EMBED_NULL, EMBED_NULL);
    cli_check(tab_opened("fill.txt"), "a paragraph of two lines opens");
    cli_check(asked("fill-paragraph", EMBED_NULL) && asked("save", EMBED_NULL) &&
                  file_reads("fill.txt", "aa bb cc dd\nee ff gg\n"),
              "fill-paragraph positions the words again within the margin");
    cli_check(asked("doc-margin", "none") && (view_fill() == 0ULL) && state_saved("doc-margin", "none"),
              "doc-margin none goes back to the view's columns and is saved");
    cli_check(!asked("doc-margin", EMBED_NULL), "doc-margin without a word is refused");
    tabs_closed("macro.txt", "", EMBED_NULL, EMBED_NULL);
    cli_check(tab_opened("macro.txt"), "an empty file opens for the macro");
    cli_check(!asked("macro-play", EMBED_NULL), "macro-play with nothing recorded is refused");
    cli_check(asked("macro-record", EMBED_NULL) && cli_macro_commands_records() && checks_on("macro-recording"),
              "macro-record starts the recording and shows checked");
    typed("ab");
    key_pressed("Enter");
    cli_check(asked("macro-record", EMBED_NULL) && !cli_macro_commands_records() &&
                  same(cli_macro_commands_text(), "text ab\nkey Enter\n"),
              "macro-record again ends it with the text and the key recorded");
    cli_check(asked("macro-play", "2") && asked("save", EMBED_NULL) && file_reads("macro.txt", "ab\nab\nab\n"),
              "macro-play 2 plays the macro twice");
    cli_check(!asked("macro-retain", EMBED_NULL), "macro-retain without a name is refused");
    cli_check(asked("macro-retain", "two") && state_saved("macro.two", "text ab\nkey Enter\n"),
              "macro-retain saves the macro under its name");
    const char *const by_name[2] = {"1", "two"};
    cli_check(asked_words("macro-play", by_name, 2u) && asked("save", EMBED_NULL) &&
                  file_reads("macro.txt", "ab\nab\nab\nab\n"),
              "macro-play by name plays the retained macro");
    cli_check(!asked("macro-play", "nowhere"), "macro-play with a name none is retained under is refused");
    const char *const bound[2] = {"two", "Ctrl+Alt+F12"};
    cli_check(asked_words("macro-keys", bound, 2u) && state_saved("keys.macro.two", "Ctrl+Alt+F12"),
              "macro-keys binds the retained macro to its keys and saves them");
    key_pressed("Ctrl+Alt+F12");
    cli_check(asked("save", EMBED_NULL) && file_reads("macro.txt", "ab\nab\nab\nab\nab\n"), "and its keys play it");
    cli_check(asked("macro-keys", "two"), "macro-keys with no keys takes them off");
    key_pressed("Ctrl+Alt+F12");
    cli_check(asked("save", EMBED_NULL) && file_reads("macro.txt", "ab\nab\nab\nab\nab\n"),
              "and the keys play it no more");
    (void)command_line_clipboard_text_write(&(SizeTextCtx){.size = 3ULL, .text = "ab\n"});
    cli_check(asked("compare-clipboard", EMBED_NULL), "compare-clipboard opens the clipboard against the file");
    key_pressed("Escape");
    cli_check(asked("undo-history", EMBED_NULL), "undo-history shows the file against its newest snapshot");
    key_pressed("Escape");
    tabs_closed("fresh.txt", "x\n", EMBED_NULL, EMBED_NULL);
    cli_check(tab_opened("fresh.txt") && !asked("undo-history", EMBED_NULL), "a file never saved here has no snapshot");
    cli_check(!asked("continuation", EMBED_NULL), "continuation without words is refused");
    const char *const indents[3] = {"4", "8", "4"};
    cli_check(asked_words("continuation", indents, 3u) && state_saved("continuation", "4 8 4"),
              "continuation saves its three indents");
    cli_check(asked("operator-next-line", "on") && checks_on("operator-next-line") &&
                  state_saved("operator-next-line", "true"),
              "operator-next-line on shows checked and is saved");
    cli_check(asked("operator-next-line", EMBED_NULL) && !checks_on("operator-next-line"),
              "and without a word turns off");
}

// the line end the system's clipboard holds between lines
#if defined(_WIN32)
#define CLIPBOARD_BREAK "\r\n"
#else
#define CLIPBOARD_BREAK "\n"
#endif

static void cursor_put(unsigned long long line, unsigned long long col);

// whether the system's clipboard holds the text `expected`
static int clipboard_holds(const char *expected)
{
    static char s_held[256];
    VerbaLinea held = {s_held, EMBED_SIZEOF(s_held), 0ULL};
    (void)command_line_clipboard_text_read(&(Ctx){.text_verba_linea_pointer = &held});
    (void)mmgr_line_finish(&held);
    return same(s_held, expected);
}

// Copy, Cut and Paste in the editor, checked against the system's clipboard. Copy puts a selection on the clipboard
// with the system's line end between its lines. With no selection, it copies the cursor's line and its line end.
// Paste puts the clipboard's text in place of a selection, and at the cursor. Cut puts its text on the clipboard and
// takes it out.
static void clipboard_checked(void)
{
    tabs_closed("copy.txt", "one\ntwo\nthree\n", EMBED_NULL, EMBED_NULL);
    cli_check(tab_opened("copy.txt"), "a file of three lines opens for the clipboard");
    cursor_put(0ULL, 0ULL);
    key_pressed("Shift+Down");
    key_pressed("Shift+End");
    key_pressed("Mod+C");
    cli_check(clipboard_holds("one" CLIPBOARD_BREAK "two"), "Copy puts the selection on the clipboard");
    cursor_put(1ULL, 1ULL);
    key_pressed("Mod+C");
    cli_check(clipboard_holds("two" CLIPBOARD_BREAK), "Copy with nothing chosen puts the cursor's line");
    (void)command_line_clipboard_text_write(&(SizeTextCtx){.size = 6ULL, .text = "pasted"});
    cursor_put(2ULL, 0ULL);
    key_pressed("Shift+End");
    key_pressed("Mod+V");
    cli_check(asked("save", EMBED_NULL) && file_reads("copy.txt", "one\ntwo\npasted\n"),
              "Paste puts the clipboard's text in place of the selection");
    cursor_put(1ULL, 3ULL);
    key_pressed("Mod+V");
    cli_check(asked("save", EMBED_NULL) && file_reads("copy.txt", "one\ntwopasted\npasted\n"),
              "Paste puts the clipboard's text at the cursor");
    cursor_put(0ULL, 0ULL);
    key_pressed("Shift+End");
    key_pressed("Mod+X");
    cli_check(clipboard_holds("one") && asked("save", EMBED_NULL) && file_reads("copy.txt", "\ntwopasted\npasted\n"),
              "Cut puts the selection on the clipboard and takes it out");
}

// the cursor of the view displayed put at the line `line` and the unit `col`
static void cursor_put(unsigned long long line, unsigned long long col)
{
    const int displayed = editor_view_displayed();
    char key[NAME_MAX_LEN];
    // the view displayed is among the views
    if ((displayed >= 0) && editor_view_key(&(ViewAtCfg){.at = (unsigned int)displayed, .key_out = key}))
    {
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
        const ViewInput at = {.type = VIEW_POSITION, .row = line, .column = col};
        (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &at, .err_msg = &err_msg);
    }
    stepped();
}

// whether the view displayed is the tree's file `name` with its cursor on the line `line`
static int displayed_at(const char *name, unsigned long long line)
{
    const int displayed = editor_view_displayed();
    char path[PATH_MAX_LEN];
    char key[NAME_MAX_LEN];
    Position cursor = {0ULL, 0ULL};
    // the view displayed is among the views
    return (displayed >= 0) && view_path_at(&(ViewAtCfg){.at = (unsigned int)displayed, .path_out = path}) &&
           editor_view_key(&(ViewAtCfg){.at = (unsigned int)displayed, .key_out = key}) &&
           cellul.eq(&(CatenaFinitaCfg){.src = path, .cap = PATH_MAX_LEN, .other = name, .other_cap = PATH_MAX_LEN}) &&
           view_cursor(&(ViewCursorCfg){.key = key, .cursor = &cursor, .anchor = EMBED_NULL}) && (cursor.line == line);
}

// the place among the strip's tools of the tool `name`, the count where none is
static unsigned int tool_at(const char *name)
{
    for (unsigned int at = 0u; at < cli_view_tools_count; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = cli_view_tools[at].name, .other = name, .cap = 32ULL}))
        {
            return at;
        }
    }
    return cli_view_tools_count;
}

// Dock a Tool Window. Structure docks at the right and shows there, with the Explorer at the left. Solo gives the
// right side the whole inside. Structure docked at the bottom leaves the right side for the foot's panel. Docked at the
// left, it leaves the panel for the side. The window refuses a name that no tool has
static void tool_dock_checked(void)
{
    const int side_before = gui_chrome_record.state()->side_menu.panes->displayed;
    const int foot_before = gui_chrome_record.state()->side_menu.panes->foot;
    const unsigned int structure = tool_at("structure");
    const unsigned int explorer = tool_at("explorer");
    const WindowFrame *const frame = &s_window.frame;
    const char *const right_words[2] = {"structure", "right"};
    const char *const bottom_words[2] = {"structure", "bottom"};
    const char *const left_words[2] = {"structure", "left"};
    const char *const unknown_words[2] = {"no-such-tool", "right"};
    const char *const explorer_on[2] = {"explorer", "on"};
    const char *const structure_on[2] = {"structure", "on"};
    const char *const structure_off[2] = {"structure", "off"};
    cli_check(
        asked_words("tool-dock", right_words, 2u) &&
            (EMBED_CALL(window_side_menu.dock, SideMenuCfg, .side_menu_read = &gui_chrome_record.state()->side_menu,
                        .at = structure) == TOOL_DOCK_RIGHT),
        "tool-dock structure right docks Structure at the right");
    (void)asked_words("pane-show", explorer_on, 2u);
    cli_check(asked_words("pane-show", structure_on, 2u) &&
                  (gui_chrome_record.state()->side_menu.panes->right == (int)structure) &&
                  (gui_chrome_record.state()->side_menu.panes->displayed == (int)explorer),
              "Structure shows in the right side, and the Explorer stays the left side's tool");
    EMBED_CALL(gui_chrome_set.sides_open, GuiChromeCfg, .on = 1);
    stepped_for(SIDES_REST_MS + SIDES_SLIDE_MS + 100ULL);
    cli_check((frame->right.width > 0) && (frame->side.width > 0) &&
                  (frame->right.x >= frame->side.x + frame->side.width) &&
                  (frame->right.x + frame->right.width <= frame->inside.x + frame->inside.width),
              "the right side is in the inside, at the right of the left side");
    EMBED_CALL(gui_chrome_set.sides_open, GuiChromeCfg, .on = 0);
    cli_check(asked("solo", "structure") && (frame->solo == FRAME_SOLO_RIGHT) &&
                  (frame->right.width == frame->inside.width) && (frame->editor.width == 0),
              "solo structure gives the right side the whole inside");
    cli_check(asked("solo", EMBED_NULL) && (frame->solo == FRAME_SOLO_OFF) &&
                  (frame->right.width < frame->inside.width),
              "solo with no word gives the inside back");
    cli_check(
        asked_words("tool-dock", bottom_words, 2u) &&
            (EMBED_CALL(window_side_menu.dock, SideMenuCfg, .side_menu_read = &gui_chrome_record.state()->side_menu,
                        .at = structure) == TOOL_DOCK_BOTTOM) &&
            (gui_chrome_record.state()->side_menu.panes->right == SIDE_MENU_NONE) && (frame->right.width == 0) &&
            (gui_chrome_record.state()->side_menu.panes->foot == (int)structure),
        "tool-dock structure bottom moves the pane from the right side to the foot's panel");
    stepped_for(1000ULL);
    cli_check(frame->terminal.height > 0, "and the foot's panel has room for it");
    cli_check(
        asked_words("tool-dock", left_words, 2u) &&
            (EMBED_CALL(window_side_menu.dock, SideMenuCfg, .side_menu_read = &gui_chrome_record.state()->side_menu,
                        .at = structure) == TOOL_DOCK_LEFT) &&
            (gui_chrome_record.state()->side_menu.panes->foot != (int)structure) &&
            (gui_chrome_record.state()->side_menu.panes->displayed == (int)structure),
        "tool-dock structure left moves the pane from the foot's panel to the left side");
    cli_check(
        !asked_words("tool-dock", unknown_words, 2u) &&
            (EMBED_CALL(window_side_menu.dock, SideMenuCfg, .side_menu_read = &gui_chrome_record.state()->side_menu,
                        .at = structure) == TOOL_DOCK_LEFT),
        "tool-dock with a name that no tool has is refused, and changes no dock");
    // the side and the foot as the check found them
    (void)asked_words("pane-show", structure_off, 2u);
    const char *const side_words[2] = {(side_before >= 0) ? cli_view_tools[side_before].name : "explorer",
                                       (side_before >= 0) ? "on" : "off"};
    (void)asked_words("pane-show", side_words, 2u);
    if (foot_before >= 0)
    {
        const char *const foot_words[2] = {cli_view_tools[foot_before].name, "on"};
        (void)asked_words("pane-show", foot_words, 2u);
    }
    stepped_for(2000ULL);
}

// The view thread's map of a surface: a pixel on a border, a corner, a control, a client rectangle, the caption or
// none of them. The window stores its place for a tree in orior's home and reads it back fitted to a monitor. Orior's
// home is a folder of the run while the check stores the place, and as it was after.
static void view_thread_checked(void)
{
    Rect client = {100, 0, 200, 30};
    const ViewHits hits = {.width = 800u,
                           .height = 600u,
                           .border = 6,
                           .minimize = {650, 0, 40, 30},
                           .maximize = {700, 0, 40, 30},
                           .close = {745, 0, 40, 30},
                           .client = &client,
                           .clients = 1u,
                           .caption = {0, 0, 800, 30}};
    const ViewHits whole = {0};
    cli_check(EMBED_CALL(window_chrome.hit_of, WindowChromeCfg, .hits_read = &whole, .x = 2, .y = 2) == HIT_CLIENT,
              "a surface of no width is the client everywhere");
    cli_check(
        (EMBED_CALL(window_chrome.hit_of, WindowChromeCfg, .hits_read = &hits, .x = 2, .y = 2) == HIT_TOP_LEFT) &&
            (EMBED_CALL(window_chrome.hit_of, WindowChromeCfg, .hits_read = &hits, .x = 797, .y = 597) ==
             HIT_BOTTOM_RIGHT) &&
            (EMBED_CALL(window_chrome.hit_of, WindowChromeCfg, .hits_read = &hits, .x = 797, .y = 300) == HIT_RIGHT) &&
            (EMBED_CALL(window_chrome.hit_of, WindowChromeCfg, .hits_read = &hits, .x = 400, .y = 598) == HIT_BOTTOM),
        "a pixel within the border's width is the border or the corner it is on");
    cli_check(
        (EMBED_CALL(window_chrome.hit_of, WindowChromeCfg, .hits_read = &hits, .x = 660, .y = 15) == HIT_MINIMIZE) &&
            (EMBED_CALL(window_chrome.hit_of, WindowChromeCfg, .hits_read = &hits, .x = 710, .y = 15) ==
             HIT_MAXIMIZE) &&
            (EMBED_CALL(window_chrome.hit_of, WindowChromeCfg, .hits_read = &hits, .x = 760, .y = 15) == HIT_CLOSE),
        "a pixel on a control is that control");
    cli_check(
        (EMBED_CALL(window_chrome.hit_of, WindowChromeCfg, .hits_read = &hits, .x = 150, .y = 15) == HIT_CLIENT) &&
            (EMBED_CALL(window_chrome.hit_of, WindowChromeCfg, .hits_read = &hits, .x = 400, .y = 15) == HIT_CAPTION) &&
            (EMBED_CALL(window_chrome.hit_of, WindowChromeCfg, .hits_read = &hits, .x = 400, .y = 300) == HIT_CLIENT),
        "the caption gives way to a client rectangle over it, and a pixel on neither is the client");

    char home_before[PATH_MAX_LEN] = {0};
    (void)EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_HOME",
                     .value_out = home_before, .capacity = EMBED_SIZEOF(home_before));
    char home[PATH_MAX_LEN];
    cli_check_folder("window_home", home);
    (void)EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = home);
    const WindowArea monitor = {0, 0, 1920u, 1080u};
    WindowPosition place = {0};
    cli_check(
        !cli_view_place_saved(&(CliViewThreadCfg){.root = s_root, .areas = &monitor, .count = 1u, .place = &place}),
        "a tree with no place saved has none");
    WindowPosition stored = {120, 80, 1200u, 800u, 0};
    cli_view_place_store(&(CliViewThreadCfg){.root = s_root, .place = &stored});
    WindowPosition other = {0, 0, 1000u, 700u, 1};
    cli_view_place_store(&(CliViewThreadCfg){.root = "elsewhere", .place = &other});
    cli_check(
        cli_view_place_saved(&(CliViewThreadCfg){.root = s_root, .areas = &monitor, .count = 1u, .place = &place}) &&
            (place.x == 120) && (place.y == 80) && (place.width == 1200u) && (place.height == 800u) && !place.maximized,
        "a place stored for a tree is read back for it beside another tree's");
    WindowPosition off = {5000, 5000, 1000u, 700u, 0};
    cli_view_place_store(&(CliViewThreadCfg){.root = s_root, .place = &off});
    cli_check(
        cli_view_place_saved(&(CliViewThreadCfg){.root = s_root, .areas = &monitor, .count = 1u, .place = &place}) &&
            (place.x >= 0) && ((place.x + (int)place.width) <= 1920) && (place.y >= 0) &&
            ((place.y + (int)place.height) <= 1080),
        "a place on no monitor there is goes onto the first");
    WindowPosition small = {0, 0, 100u, 100u, 0};
    cli_view_place_store(&(CliViewThreadCfg){.root = s_root, .place = &small});
    cli_check(
        !cli_view_place_saved(&(CliViewThreadCfg){.root = s_root, .areas = &monitor, .count = 1u, .place = &place}),
        "a place below the least size is not put back");
    (void)EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = home_before);
}

// Go to Definition opens the declaration's file at its line. Find All References lists the references by file in the
// References pane. Rename Symbol opens its box over the name, and Enter renames the name in every file.
static void symbols_checked(void)
{
    cli_check(tab_opened("sym/use.c"), "use.c opens for the symbol commands");
    cursor_put(3ULL, 12ULL);
    cli_check(asked_whole("definition") && displayed_at("sym/area.c", 1ULL),
              "Go to Definition opens the declaration's file at its line");
    cursor_put(1ULL, 4ULL);
    cli_check(asked_whole("peek-call-hierarchy") && EMBED_CALL(gui_reference_peek.shown, GuiReferencePeekCfg, .x = 0),
              "Peek Call Hierarchy opens the peek with the callers of the function on the line");
    key_pressed("Escape");
    cli_check(tab_opened("sym/use.c"), "use.c is displayed again");
    cursor_put(3ULL, 12ULL);
    // the tools are fewer than an int counts
    cli_check(asked_whole("find-all-references") && (cli_references_rows() == 7u) &&
                  (gui_chrome_record.state()->side_menu.panes->displayed == (int)tool_at("references")),
              "Find All References lists the references by file in the References pane");
    cursor_put(3ULL, 12ULL);
    cli_check(asked_whole("peek-references") && EMBED_CALL(gui_reference_peek.shown, GuiReferencePeekCfg, .x = 0) &&
                  displayed_at("sym/use.c", 3ULL),
              "Peek References opens the peek over the view and keeps the view where it is");
    // the peek opens with the reference at the cursor chosen, and the next one is the call on the line after it
    key_pressed("Down");
    key_pressed("Enter");
    cli_check(!EMBED_CALL(gui_reference_peek.shown, GuiReferencePeekCfg, .x = 0) && displayed_at("sym/use.c", 4ULL),
              "Down chooses the next reference in the peek, and Enter opens its file at its line");
    cli_check(tab_opened("sym/use.c"), "use.c is displayed again after the peek");
    cursor_put(3ULL, 12ULL);
    cli_check(asked_whole("peek-references"), "Peek References opens the peek again");
    key_pressed("Escape");
    cli_check(!EMBED_CALL(gui_reference_peek.shown, GuiReferencePeekCfg, .x = 0) && displayed_at("sym/use.c", 3ULL),
              "Escape closes the peek, and the view stays where it is");
    cursor_put(3ULL, 12ULL);
    cli_check(asked_whole("peek-definition") && EMBED_CALL(gui_reference_peek.shown, GuiReferencePeekCfg, .x = 0) &&
                  displayed_at("sym/use.c", 3ULL),
              "Peek Definition opens the peek over the view");
    key_pressed("Enter");
    cli_check(!EMBED_CALL(gui_reference_peek.shown, GuiReferencePeekCfg, .x = 0) && displayed_at("sym/area.c", 1ULL),
              "Enter in the definition's peek opens the declaration's file at its line");
    cli_check(tab_opened("sym/use.c"), "use.c is displayed again after the definition's peek");
    cursor_put(3ULL, 12ULL);
    cli_check(asked("rename", EMBED_NULL) &&
                  EMBED_CALL(gui_rename.state, GuiRenameCfg, .box = GUI_RENAME_SYMBOL)->open &&
                  EMBED_CALL(gui_rename.state, GuiRenameCfg, .box = GUI_RENAME_SYMBOL)->selected,
              "Rename Symbol opens its box over the name with the name selected");
    typed("extent");
    key_pressed("Enter");
    const int renamed =
        !EMBED_CALL(gui_rename.state, GuiRenameCfg, .box = GUI_RENAME_SYMBOL)->open && asked("save-all", EMBED_NULL) &&
        file_reads("sym/use.c", "#include \"shape.h\"\nint total(int n)\n{\n    int w = extent(n) + SIDES;\n    "
                                "return w + extent(1);\n}\n") &&
        file_reads("sym/area.c", "#include \"shape.h\"\nint extent(int n)\n{\n    return n * n * SIDES;\n}\n") &&
        file_reads("sym/shape.h", "#ifndef SHAPE_H\n#define SHAPE_H\nint extent(int side);\n#define SIDES 4\n#endif\n");
    if (!renamed)
    {
        // Write the rename's notice, which says why the window refused it, beside the check.
        char notice_text[PATH_MAX_LEN] = "";
        const char *const notice = notice_displayed(&(NoticesCfg){.text_out = notice_text}) ? notice_text : EMBED_NULL;
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  rename: box open ");
            mmgr_line_decimal_signed(&engine_note.line,
                                     EMBED_CALL(gui_rename.state, GuiRenameCfg, .box = GUI_RENAME_SYMBOL)->open);
            mmgr_line_put(&engine_note.line, ", notice ");
            mmgr_line_put(&engine_note.line, (notice != EMBED_NULL) ? notice : "none");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
    }
    cli_check(renamed, "Enter renames the name in every file and Save All writes them");
}

// one declaration that the tree finds, added to the count at `context`
static void hover_declaration_counted(const EachFoundCfg *args)
{
    unsigned int *const count = (unsigned int *)args->context;
    *count += 1u;
}

// A pointer that moves from cell to cell over the text owes no frame while no panel shows. A rest on a word asks the
// tree on a worker. The hover lands through the step.
static void hover_checked(void)
{
    cli_check(tab_opened("sym/use.c"), "use.c opens for the hover");
    cursor_put(3ULL, 12ULL);
    // the check reads the caret box at a frame that places the cursor on the word
    unsigned int frames = 0u;
    while ((frames < 100u) && ((editor_frame() == EMBED_NULL) || (editor_frame()->cursor.line != 3ULL) ||
                               (editor_frame()->cursor.col != 12ULL)))
    {
        stepped_for(20ULL);
        frames += 1u;
    }
    const Rect word = caret_box();
    const int x = word.x + (word.width / 2);
    const int y = word.y + (word.height / 2);
    // the pointer comes onto the text first, so that the moves after it go from cell to cell over it
    moved(x - (word.width * 8), y);
    EMBED_CALL(gui_redraw.drawn, GuiRedrawCfg, .whole = 0);
    EMBED_CALL(gui_window_input_type.input, GuiWindowInputTypeCfg, .window = &s_window,
               .input = MOVED_INPUT(x - (word.width * 7), y));
    cli_check(!gui_redraw.state()->pending,
              "a pointer moved onto another cell of the text, with no panel displayed, owes no frame");
    EMBED_CALL(gui_window_input_type.input, GuiWindowInputTypeCfg, .window = &s_window, .input = MOVED_INPUT(x, y));
    cli_check(!gui_redraw.state()->pending, "nor does one moved onto the word's cell");
    stepped();
    unsigned int waits = 0u;
    while ((EMBED_CALL(gui_hover.shown, GuiHoverCfg) == EMBED_NULL) && (waits < 200u))
    {
        stepped_for(50ULL);
        waits += 1u;
    }
    if ((EMBED_CALL(gui_hover.shown, GuiHoverCfg) == EMBED_NULL) ||
        (EMBED_CALL(gui_hover.held, GuiHoverCfg)->line != 3ULL))
    {
        // the word's box, the pointer's rest, the waits, and the panel that landed, for the failure below
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  hover: word at ");
        mmgr_line_decimal_signed(&engine_note.line, word.x);
        mmgr_line_ch(&engine_note.line, ' ');
        mmgr_line_decimal_signed(&engine_note.line, word.y);
        mmgr_line_put(&engine_note.line, " size ");
        mmgr_line_decimal_signed(&engine_note.line, word.width);
        mmgr_line_ch(&engine_note.line, ' ');
        mmgr_line_decimal_signed(&engine_note.line, word.height);
        mmgr_line_put(&engine_note.line, ", pointer at ");
        mmgr_line_decimal_signed(&engine_note.line, s_window.pointer.x);
        mmgr_line_ch(&engine_note.line, ' ');
        mmgr_line_decimal_signed(&engine_note.line, s_window.pointer.y);
        mmgr_line_put(&engine_note.line, ", waits ");
        mmgr_line_decimal(&engine_note.line, waits, 1u);
        mmgr_line_put(&engine_note.line, ", panel ");
        mmgr_line_put(&engine_note.line, (EMBED_CALL(gui_hover.shown, GuiHoverCfg) != EMBED_NULL) ? "shown" : "none");
        mmgr_line_put(&engine_note.line, ", its line ");
        mmgr_line_decimal(&engine_note.line, EMBED_CALL(gui_hover.held, GuiHoverCfg)->line, 1u);
        mmgr_line_put(&engine_note.line, ", its bytes ");
        mmgr_line_decimal(&engine_note.line, EMBED_CALL(gui_hover.held, GuiHoverCfg)->length, 1u);
        // the tree's own count of the word's declarations, and whether its first read still runs
        unsigned int declarations = 0u;
        const int reading = code_tree_declarations_each(&(SymbolsQueryMaxCfg){
            .query = "extent", .max = 8u, .each = hover_declaration_counted, .context = &declarations});
        mmgr_line_put(&engine_note.line, ", the tree's declarations of extent ");
        mmgr_line_decimal(&engine_note.line, declarations, 1u);
        mmgr_line_put(&engine_note.line, ", reading ");
        mmgr_line_decimal_signed(&engine_note.line, reading);
        // the panels' own record of the pointer and of the hover's ask, and the window's drag
        const unsigned long long now_ms = clock_milliseconds();
        mmgr_line_put(&engine_note.line, ", dragging ");
        mmgr_line_decimal_signed(&engine_note.line, gui_press.state()->dragging);
        servers_panels_hover_noted(&engine_note.line, now_ms);
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    cli_check((EMBED_CALL(gui_hover.shown, GuiHoverCfg) != EMBED_NULL) &&
                  (EMBED_CALL(gui_hover.held, GuiHoverCfg)->line == 3ULL),
              "the pointer at rest on area brings the tree's hover of it, landed from a worker");
    EMBED_CALL(gui_redraw.drawn, GuiRedrawCfg, .whole = 0);
    EMBED_CALL(gui_window_input_type.input, GuiWindowInputTypeCfg, .window = &s_window,
               .input = MOVED_INPUT(x + word.width, y));
    cli_check(!gui_redraw.state()->pending, "a pointer moved within the hover's word owes no frame");
    // Show or Focus Hover asks the same hover at the cursor, with the pointer away from the text
    key_pressed("Escape");
    moved(0, 0);
    stepped();
    cursor_put(3ULL, 12ULL);
    const int asked_doc = asked("show-or-focus-hover", EMBED_NULL);
    waits = 0u;
    while ((EMBED_CALL(gui_hover.shown, GuiHoverCfg) == EMBED_NULL) && (waits < 200u))
    {
        stepped_for(50ULL);
        waits += 1u;
    }
    cli_check(asked_doc && (EMBED_CALL(gui_hover.shown, GuiHoverCfg) != EMBED_NULL) &&
                  (EMBED_CALL(gui_hover.held, GuiHoverCfg)->line == 3ULL),
              "Show or Focus Hover brings the hover of the word at the cursor");
    key_pressed("Escape");
    // its keys of two strokes, Ctrl+K Ctrl+I, ask the same hover
    cli_check(EMBED_CALL(gui_hover.shown, GuiHoverCfg) == EMBED_NULL, "Escape closes the hover");
    cursor_put(3ULL, 12ULL);
    key_pressed("Mod+K");
    key_pressed("Mod+I");
    waits = 0u;
    while ((EMBED_CALL(gui_hover.shown, GuiHoverCfg) == EMBED_NULL) && (waits < 200u))
    {
        stepped_for(50ULL);
        waits += 1u;
    }
    cli_check((EMBED_CALL(gui_hover.shown, GuiHoverCfg) != EMBED_NULL) &&
                  (EMBED_CALL(gui_hover.held, GuiHoverCfg)->line == 3ULL),
              "Ctrl+K Ctrl+I brings the hover of the word at the cursor");
    key_pressed("Escape");
    // Trigger Parameter Hints asks the signature of the call the cursor is in, inside its brackets. The symbols check
    // before it can rename area to extent, and the bracket then stands two columns on
    const int renamed =
        file_reads("sym/use.c", "#include \"shape.h\"\nint total(int n)\n{\n    int w = extent(n) + SIDES;\n"
                                "    return w + extent(1);\n}\n");
    cursor_put(3ULL, renamed ? 19ULL : 17ULL);
    cli_check(asked("trigger-parameter-hints", EMBED_NULL) && (servers_panels_signature() != EMBED_NULL),
              "Trigger Parameter Hints shows the signature of the call at the cursor");
    key_pressed("Escape");
}

// Return whether the check named `name` runs. Every check runs if ORIOR_WINDOW_CHECKS has no value. Otherwise those it
// names run, separated by commas.
static int check_wanted(const char *name)
{
    char named[PATH_MAX_LEN];
    if (!EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_WINDOW_CHECKS",
                    .value_out = named, .capacity = EMBED_SIZEOF(named)) ||
        (named[0] == '\0'))
    {
        return 1;
    }
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = NAME_MAX_LEN});
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = named, .cap = EMBED_SIZEOF(named)});
    unsigned long long from = 0ULL;
    while (from <= size)
    {
        const unsigned long long at = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = named,
                                                 .at = from, .size = size, .set = ",");
        if (((at - from) == length) &&
            (memor.cmp(&(MemoriaCfg){.src = named + from, .other = name, .bytes = (embed_word)length}) == 0))
        {
            return 1;
        }
        from = at + 1ULL;
    }
    return 0;
}

// A check of the window after its start, by the name ORIOR_WINDOW_CHECKS selects it by
typedef struct
{
    const char *name;
    void (*run)(void);
} WindowCheck;

// What the floated view saw: its rect at the last draw, its last key, its last press, its last move, and its releases.
// Last come its presses of the right button
typedef struct
{
    Rect rect;
    const char *key;
    unsigned int pressed;
    int moved;
    unsigned int releases;
    unsigned int right_presses;
} FloatedSeen;

static FloatedSeen s_floated_seen;

static void floated_view_draw(const WorkCfg *args)
{
    s_floated_seen.rect = args->rect;
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = args->raster, .rect = args->rect,
               .color = args->palette->text);
}

// the whole rect is the control 5
static int floated_view_hit(const WorkCfg *args)
{
    *args->index_out = 5u;
    return EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = args->rect, .x = args->x, .y = args->y);
}

static unsigned int floated_view_press(const WorkCfg *args)
{
    s_floated_seen.pressed = args->index;
    return WORK_TAKEN;
}

// the view takes F24, and each other key passes on
static unsigned int floated_view_key(const WorkCfg *args)
{
    s_floated_seen.key = args->name;
    return cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "F24", .cap = 8ULL}) ? WORK_TAKEN : WORK_PASSED;
}

static unsigned int floated_view_moved(const WorkCfg *args)
{
    s_floated_seen.moved = args->x;
    return WORK_TAKEN;
}

static void floated_view_released(const WorkCfg *args)
{
    (void)args;
    s_floated_seen.releases += 1u;
}

// the view takes each press of the right button, as the plot of the Graph does
static unsigned int floated_view_right_press(const WorkCfg *args)
{
    (void)args;
    s_floated_seen.right_presses += 1u;
    return WORK_TAKEN;
}

static const WorkTable s_floated_view = {
    .name = "floated",
    .draw = floated_view_draw,
    .hit = floated_view_hit,
    .press = floated_view_press,
    .key = floated_view_key,
    .moved = floated_view_moved,
    .released = floated_view_released,
    .right_press = floated_view_right_press,
};

// The input `type` of the right button at x, y into the main window
static void right_input(unsigned int type, int x, int y)
{
    EMBED_CALL(gui_window_input_type.input, GuiWindowInputTypeCfg, .window = &s_window,
               .input = &(Input){.type = type, .x = x, .y = y, .button = BUTTON_RIGHT});
}

// A right drag on the view over the editor of the main window, in the order of X11 and macOS, then of Windows. The
// press holds the view, each move goes to it, and the release ends the hold. The menu of the press opens nothing
static void right_drag_checked(void)
{
    const Rect editor = s_window.frame.editor;
    const int x = editor.x + (editor.width / 2);
    const int y = editor.y + (editor.height / 2);
    const unsigned int releases = s_floated_seen.releases;
    right_input(INPUT_DOWN, x, y);
    right_input(INPUT_MENU, x, y);
    EMBED_CALL(gui_window_input_type.input, GuiWindowInputTypeCfg, .window = &s_window,
               .input = &(Input){.type = INPUT_MOVED, .x = x + 30, .y = y});
    cli_check((s_floated_seen.right_presses == 2u) && (s_floated_seen.moved == x + 30) &&
                  gui_press.state()->work_dragged && gui_press.state()->work_right && (menus_levels() == 0u) &&
                  !gui_press.state()->work_menu_skipped,
              "a right press on a view that takes it holds the view, its menu opens nothing, and a move goes to it");
    right_input(INPUT_UP, x + 30, y);
    cli_check((s_floated_seen.releases == releases + 1u) && !gui_press.state()->work_dragged &&
                  !gui_press.state()->work_right,
              "the release of the right button ends the hold");
    right_input(INPUT_DOWN, x, y);
    right_input(INPUT_UP, x, y);
    right_input(INPUT_MENU, x, y);
    cli_check((s_floated_seen.right_presses == 3u) && (s_floated_seen.releases == releases + 2u) &&
                  (menus_levels() == 0u) && !gui_press.state()->work_menu_skipped && !gui_press.state()->work_dragged,
              "with the menu after the release, as Windows gives it, the menu opens nothing too");
}

// The floated window with the view over the editor in it, and then with the preview. The main window keeps the text
// while its view floats, and the floated window draws the view under its title row. A key, a press and a drag in the
// floated window go to the view. A tool that floats takes the window from the view
static void floated_parts_checked(void)
{
    cli_check(asked("float", "work") && (cli_view_panes()->part == CLI_VIEW_FLOATED_WORK) &&
                  EMBED_CALL(gui_window_floated.open, GuiWindowCfg, .window = &s_window),
              "float work floats the view over the editor");
    EMBED_CALL(window_work.open, WorkCfg, .work = gui_work.view(), .table = &s_floated_view, .frame = &s_window.frame);
    EMBED_CALL(gui_window_floated.resize, GuiWindowWidthCfg, .window = &s_window, .width = 380u, .height = 640u,
               .system_scale = SCALE_ONE);
    EMBED_CALL(gui_window_floated.draw, GuiWindowCfg, .window = &s_window);
    const Rect rect = s_floated_seen.rect;
    cli_check((rect.y > 0) && (rect.width == 380) && ((rect.y + rect.height) == 640) &&
                  (EMBED_CALL(gui_floated_raster.raster, FloatedRasterCfg)
                       ->pixels[(320u * EMBED_CALL(gui_floated_raster.raster, FloatedRasterCfg)->width) + 190u] ==
                   s_window.palette->text),
              "the floated window draws the view in its client under its title row");
    key_pressed("F24");
    cli_check(s_floated_seen.key == EMBED_NULL, "the main window gives no key to a view that floats");
    EMBED_CALL(gui_window_floated.input, GuiWindowInputTypeCfg, .window = &s_window, .input = KEY_INPUT("F24"));
    cli_check((s_floated_seen.key != EMBED_NULL) &&
                  cellul.eq(&(CatenaFinitaCfg){.src = s_floated_seen.key, .other = "F24", .cap = 8ULL}),
              "a key in the floated window goes to the view");
    EMBED_CALL(gui_window_floated.input, GuiWindowInputTypeCfg, .window = &s_window,
               .input = &(Input){.type = INPUT_DOWN, .x = 190, .y = 320, .button = BUTTON_LEFT});
    EMBED_CALL(gui_window_floated.input, GuiWindowInputTypeCfg, .window = &s_window,
               .input = &(Input){.type = INPUT_MOVED, .x = 200, .y = 320});
    EMBED_CALL(gui_window_floated.input, GuiWindowInputTypeCfg, .window = &s_window,
               .input = &(Input){.type = INPUT_UP, .x = 200, .y = 320, .button = BUTTON_LEFT});
    cli_check((s_floated_seen.pressed == 5u) && (s_floated_seen.moved == 200) && (s_floated_seen.releases == 1u) &&
                  (gui_floated.state()->dragged == 0u),
              "a press, a drag and a release in the floated window go to the view");
    EMBED_CALL(gui_window_floated.input, GuiWindowInputTypeCfg, .window = &s_window,
               .input = &(Input){.type = INPUT_DOWN, .x = 190, .y = 320, .button = BUTTON_RIGHT});
    EMBED_CALL(gui_window_floated.input, GuiWindowInputTypeCfg, .window = &s_window,
               .input = &(Input){.type = INPUT_MOVED, .x = 210, .y = 320});
    const unsigned int held = gui_floated.state()->dragged;
    EMBED_CALL(gui_window_floated.input, GuiWindowInputTypeCfg, .window = &s_window,
               .input = &(Input){.type = INPUT_UP, .x = 210, .y = 320, .button = BUTTON_LEFT});
    const unsigned int kept = gui_floated.state()->dragged;
    EMBED_CALL(gui_window_floated.input, GuiWindowInputTypeCfg, .window = &s_window,
               .input = &(Input){.type = INPUT_UP, .x = 210, .y = 320, .button = BUTTON_RIGHT});
    cli_check((s_floated_seen.right_presses == 1u) && (s_floated_seen.moved == 210) &&
                  (held == GUI_FLOATED_HELD_RIGHT) && (kept == GUI_FLOATED_HELD_RIGHT) &&
                  (s_floated_seen.releases == 2u) && (gui_floated.state()->dragged == 0u),
              "a right drag in the floated window goes to the view, and only the right release ends it");
    cli_check(asked("float", "work") && (cli_view_panes()->part == CLI_VIEW_FLOATED_TOOL) &&
                  !EMBED_CALL(gui_window_floated.open, GuiWindowCfg, .window = &s_window) &&
                  (gui_work.view()->open == &s_floated_view),
              "float work again puts the view back over the editor");
    right_drag_checked();
    cli_check(asked("float", "work") && asked("float", "explorer") &&
                  (cli_view_panes()->part == CLI_VIEW_FLOATED_TOOL) && (cli_view_panes()->floated >= 0) &&
                  asked("float", "explorer") && !EMBED_CALL(gui_window_floated.open, GuiWindowCfg, .window = &s_window),
              "a tool that floats takes the floated window from the view");
    EMBED_CALL(window_work.close, WorkCfg, .work = gui_work.view(), .frame = &s_window.frame);
    const unsigned int preview_was = EMBED_CALL(cli_preview.mode_get, CliPreviewCfg, .entries = EMBED_NULL);
    cli_check(asked("float", "preview") && (cli_view_panes()->part == CLI_VIEW_FLOATED_PREVIEW) &&
                  (EMBED_CALL(cli_preview.mode_get, CliPreviewCfg, .entries = EMBED_NULL) != CLI_PREVIEW_OFF),
              "float preview floats the preview, and turns it on where it is off");
    stepped();
    cli_check((s_window.frame.preview.width == 0) && (gui_floated.state()->frame.preview.width > 0),
              "the main window lays out no preview while the preview floats");
    cli_check(asked("float", "preview") && (cli_view_panes()->part == CLI_VIEW_FLOATED_TOOL),
              "float preview again puts the preview back");
    if (preview_was == CLI_PREVIEW_OFF)
    {
        (void)asked("open-preview-to-the-side", "off");
    }
    // the preview's layout runs to its end, and the next check finds the window at rest
    stepped_for(2000ULL);
}

// git run in the tree with `count` words of `request`: 1, or 0
static int tree_git_ran(const char *const *request, unsigned int count)
{
    char out_text[4096];
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea out = {out_text, EMBED_SIZEOF(out_text), 0ULL};
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    return EMBED_CALL(cli_git_root_out_count_err_msg.run, CliGitRootOutCountErrMsgCfg, .root = s_root, .out = &out,
                      .count = count, .err_msg = &err_msg, .request = request);
}

// The Review popup's commands through the interface, on a comment of a file that moved since its commit. The check
// makes the tree a repository, and thus it runs last. Open opens the file at the line where the comment's text moved
// to. Copy Comment puts its body on the clipboard. Resolve takes done, open, or no word, which turns it over.
//
// Show Changes opens the file's changes over the editor. Delete deletes it, and an id that no comment has says so
static void review_comments_checked(void)
{
    static const char *const s_name[3] = {"config", "user.name", "check"};
    static const char *const s_mail[3] = {"config", "user.email", "check@example.invalid"};
    static const char *const s_add[3] = {"add", "--", "review.txt"};
    static const char *const s_commit[6] = {"-c", "commit.gpgsign=false", "commit", "-q", "-m", "base"};
    file_written("review.txt", "alpha\nbeta\ngamma\n");
    char out_text[1024];
    char why_text[ERR_MSG_MAX_LEN];
    VerbaLinea out = {out_text, EMBED_SIZEOF(out_text), 0ULL};
    VerbaLinea why = {why_text, EMBED_SIZEOF(why_text), 0ULL};
    cli_check(EMBED_CALL(cli_git_out.init, CliGitOutCfg, .folder_read = s_root, .out = &out, .err_msg = &why) &&
                  tree_git_ran(s_name, 3u) && tree_git_ran(s_mail, 3u) && tree_git_ran(s_add, 3u) &&
                  tree_git_ran(s_commit, 6u),
              "the tree is a repository with review.txt committed");
    file_written("review.txt", "zero\nalpha\nbeta\ngamma\n");
    const unsigned int before = EMBED_CALL(cli_comments.count, CliCommentsCfg, .at = 0u);
    CliComment comment;
    char id[CLI_COMMENT_ID];
    cli_check(EMBED_CALL(cli_comments.add, CliCommentsCfg, .path = "review.txt", .line = 1u, .text = "beta",
                         .body = "look here", .err_msg = &why) &&
                  EMBED_CALL(cli_comments.at, CliCommentsCfg, .at = before, .comment_out = &comment),
              "a comment goes on the file's second line");
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = id, .src = comment.id, .cap = EMBED_SIZEOF(id)});
    cli_check(asked("comment-open", id) && displayed_at("review.txt", 2ULL),
              "Open opens the file at the line where the comment's text moved to");
    cli_check(asked("comment-copy", id) && clipboard_holds("look here"), "Copy Comment puts its body on the clipboard");
    const char *const done_words[2] = {id, "done"};
    const char *const open_words[2] = {id, "open"};
    cli_check(asked_words("comment-resolve", done_words, 2u) &&
                  EMBED_CALL(cli_comments.at, CliCommentsCfg, .at = before, .comment_out = &comment) && comment.done &&
                  asked("comment-resolve", id) &&
                  EMBED_CALL(cli_comments.at, CliCommentsCfg, .at = before, .comment_out = &comment) && !comment.done &&
                  asked_words("comment-resolve", open_words, 2u) &&
                  EMBED_CALL(cli_comments.at, CliCommentsCfg, .at = before, .comment_out = &comment) && !comment.done,
              "Resolve takes done and open, and with no word turns the comment over");
    const int changes = asked("comment-changes", id);
    comparison_waited();
    cli_check(changes && EMBED_CALL(window_work.is_open, WorkCfg, .work_read = gui_work.view()),
              "Show Changes opens the file's changes over the editor");
    EMBED_CALL(window_work.close, WorkCfg, .work = gui_work.view(), .frame = &s_window.frame);
    stepped();
    cli_check(asked("comment-delete", id) && (EMBED_CALL(cli_comments.count, CliCommentsCfg, .at = 0u) == before),
              "Delete deletes the comment");
    cli_check(!asked("comment-open", id) && command_line_notice_failed(), "an id that no comment has says so");
}

static const WindowCheck s_checks[] = {{"saves", saves_checked},
                                       {"closes", closes_checked},
                                       {"save_rows", save_rows_checked},
                                       {"failed_save", failed_save_checked},
                                       {"cells_rounds", cells_rounds_checked},
                                       {"typed_colored", typed_colored_checked},
                                       {"grammar_held", grammar_held_checked},
                                       {"edits_cells", edits_cells_checked},
                                       {"idle_pages", idle_pages_checked},
                                       {"retyped_colored", retyped_colored_checked},
                                       {"languages_colored", languages_colored_checked},
                                       {"notebook_colored", notebook_colored_checked},
                                       {"reduce_motion", reduce_motion_checked},
                                       {"place", place_checked},
                                       {"table", table_checked},
                                       {"caret", caret_checked},
                                       {"explorer_stays", explorer_stays_checked},
                                       {"terminal_menu", terminal_menu_checked},
                                       {"tab_menu", tab_menu_checked},
                                       {"editor_menu", editor_menu_checked},
                                       {"minimap_lines", minimap_lines_checked},
                                       {"autoscroll", autoscroll_checked},
                                       {"tips", tips_checked},
                                       {"bar_tools", bar_tools_checked},
                                       {"preferences_window", preferences_window_checked},
                                       {"floated_window", floated_window_checked},
                                       {"floated_parts", floated_parts_checked},
                                       {"redraws", redraws_checked},
                                       {"pointer", pointer_checked},
                                       {"run_keys", run_keys_checked},
                                       {"sessions", sessions_checked},
                                       {"raw", raw_checked},
                                       {"map_collapses", map_collapses_checked},
                                       {"themes", themes_checked},
                                       {"theme_image", theme_image_checked},
                                       {"groups", groups_checked},
                                       {"attach_address", attach_address_checked},
                                       {"bookmarks", bookmarks_checked},
                                       {"fold_all", fold_all_checked},
                                       {"side_tabs", side_tabs_checked},
                                       {"reader_menus", reader_menus_checked},
                                       {"sticky_notch", sticky_notch_checked},
                                       {"view", view_checked},
                                       {"strip_edge", strip_edge_checked},
                                       {"system_title", system_title_checked},
                                       {"solo", solo_checked},
                                       {"tool_dock", tool_dock_checked},
                                       {"memory_budget", memory_budget_checked},
                                       {"slow_plugin", slow_plugin_checked},
                                       {"toggle-light-dark-themes", scheme_checked},
                                       {"hide_comments", hide_comments_checked},
                                       {"word_wrap", word_wrap_checked},
                                       {"cursors", cursors_checked},
                                       {"hints", hints_checked},
                                       {"tests_menu", tests_menu_checked},
                                       {"sync_place", sync_place_checked},
                                       {"commands_run", commands_run_checked},
                                       {"edit", edit_checked},
                                       {"clipboard", clipboard_checked},
                                       {"symbols", symbols_checked},
                                       {"hover", hover_checked},
                                       {"view_thread", view_thread_checked},
                                       {"file", file_checked},
                                       {"review_comments", review_comments_checked}};

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check_folder("window_tree", s_root);
    // Write the symbol commands' files before the tree's read, which lets its walk read them.
    char sym[PATH_MAX_LEN];
    cli_check_folder("window_tree/sym", sym);
    file_written("sym/shape.h", "#ifndef SHAPE_H\n#define SHAPE_H\nint area(int side);\n#define SIDES 4\n#endif\n");
    file_written("sym/area.c", "#include \"shape.h\"\nint area(int n)\n{\n    return n * n * SIDES;\n}\n");
    file_written(
        "sym/use.c",
        "#include \"shape.h\"\nint total(int n)\n{\n    int w = area(n) + SIDES;\n    return w + area(1);\n}\n");
    file_written("sym/cube.h", "#ifndef CUBE_H\n#define CUBE_H\nint cube(int side);\n#endif\n");
    file_written("sym/cube.c", "#include \"cube.h\"\nint cube(int side)\n{\n    return side * side * side;\n}\n");
    file_written("sym/sides.c",
                 "#include \"cube.h\"\nint total(int n)\n{\n    int w = cube(n) + 4;\n    return w + cube(1);\n}\n");
    cli_check(EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_ROOT", .value = s_root),
              "the tree is set");
    char error_text[ERR_MSG_MAX_LEN];
    VerbaLinea why = {error_text, EMBED_SIZEOF(error_text), 0ULL};
    if (!EMBED_CALL(gui_window_woken.begin, GuiWindowWokenCfg, .window = &s_window, .err_msg = &why,
                    .display_width = 1440u, .display_height = 920u))
    {
        (void)mmgr_line_finish(&why);
        cli_check(0, error_text);
        return cli_on_check();
    }
    command_line_tree_begin(window_woken);
    EMBED_CALL(gui_window_table.start, GuiWindowCfg, .window = &s_window, .woken = window_woken);
    // the checks read the window's telemetry lines, which a window writes only when asked
    int turned = 0;
    (void)cli_door_commands_command(&(CliViewCommandsCfg){
        .name = "telemetry", .words = (const char *const[]){"on"}, .count = 1u, .ran_out = &turned});
    (void)EMBED_CALL(gui_window_width.resize, GuiWindowWidthCfg, .window = &s_window, .width = 1440u, .height = 920u,
                     .system_scale = 100);
    // the tree as the window began it, the name of each file the tabs show is its path from it
    memor.cpy(
        &(MemoriaCfg){.dst = s_root,
                      .src = command_line_root(),
                      .bytes = cellul.len(&(CatenaFinitaCfg){.src = command_line_root(), .cap = PATH_MAX_LEN}) + 1u});
    // Leave the name's pane, which takes every key and all text while it is, after the tree's read. Then let the
    // flight of the name to the bar and its fade end, so that no check starts while the name still owes frames.
    Wake pause = WAKE_INIT;
    const unsigned long long last_ms = clock_milliseconds() + 10000ULL;
    while ((EMBED_CALL(wordmark_still_table.state, WordmarkStillCfg)->exists ||
            (EMBED_CALL(wordmark_still_table.state, WordmarkStillCfg)->exit_start_ms != 0ULL)) &&
           (clock_milliseconds() < last_ms))
    {
        stepped();
        (void)EMBED_CALL(wake_internal.wake_wait_for, WakeCtx, .wake = &pause, .milliseconds_u64 = 5ULL);
    }
    cli_check(!EMBED_CALL(wordmark_still_table.state, WordmarkStillCfg)->exists,
              "the name's pane leaves once the tree is read");
    // the place past the folder's last slash of either type, 0 where it has none
    const unsigned long long past_slash =
        EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = s_root,
                   .at = cellul.len(&(CatenaFinitaCfg){.src = s_root, .cap = EMBED_SIZEOF(s_root)}), .set = "/\\");
    cli_check(
        (s_window.title != EMBED_NULL) &&
            cellul.eq(&(CatenaFinitaCfg){
                .src = s_window.title, .cap = PATH_MAX_LEN, .other = s_root + past_slash, .other_cap = PATH_MAX_LEN}),
        "the window's title is the tree's name, the last part of its folder");
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_checks) / EMBED_SIZEOF(s_checks[0])); at += 1u)
    {
        if (check_wanted(s_checks[at].name))
        {
            s_checks[at].run();
        }
    }
    EMBED_CALL(gui_window_table.end, GuiWindowCfg, .window = &s_window);
    command_line_tree_end();
    return cli_on_check();
}
