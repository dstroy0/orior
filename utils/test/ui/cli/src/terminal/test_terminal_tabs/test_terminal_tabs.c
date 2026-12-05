// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_terminal_tabs.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/terminal/terminal_tabs.c
//
// Its cases come from the first suite test_terminal.
//
// test_terminal.c: an xterm reads a shell's output into a text paged over a file, a line each of its screen's rows:
// characters at the cursor, the SGR of their style before them, the cursor moved, lines erased, the lines that leave
// the main screen's top as it scrolls joining the history above it and the history cleared, the history beyond the
// lines retained taken out of the text's head, the text written through to its file, the second screen's rows after the
// main screen's, the answers to where the cursor is, the folder a shell reports, wrapping at the last column,
// characters past ASCII cut between two reads, a column's place among a line's units and a line's characters with its
// sequences left out; a shell started in a pseudo-terminal, what it writes drained onto its xterm, text typed while it
// starts sent once it settles, and its end printed; and the terminal's tabs, the panel opened on a tab whose shell
// starts as its pane is sized, the keys it takes and those it lets go to the window, the panel and its panes as they
// are, the panel's place stored as the window ends and read back as it starts, a tab's shell started in its folder, its
// file in the folder the settings name with the defaults written there, and the rows located at the end written through
// to its file; and the panel's menu, Split Terminal displayed on while a shell is beside the one displayed, opened
// where it was asked for
#include "embed_types.h"
#include "ui/cli/src/command_line/pool.h"
#include "ui/cli/src/editor/document.h"
#include "ui/cli/src/editor/pages.h"
#include "ui/cli/src/editor/view.h"
#include "ui/cli/src/machine/state.h"
#include "ui/cli/src/terminal/keys.h"
#include "ui/cli/src/terminal/shells.h"
#include "ui/cli/src/terminal/terminal_tabs.h"
#include "ui/cli/src/terminal/xterm.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_text[1024];

// the key of the text the xterm writes into, and the folder and the file the text pages over. Then whether a text
// is under the key
static const char *const s_key = "terminal-check";

static char s_folder[CLI_PATH_MAX_LEN];

static char s_path[CLI_PATH_MAX_LEN];

static int s_folder_created;

static int s_stored;

// the home the suite's tabs store their history and place under. The shell they start and the command that prints the
// folder a shell is in, each this system's
static const char s_home[] = "build/harness/terminal_home";

#if defined(_WIN32)
static const char s_shell[] = "cmd.exe";
static const char s_folder_command[] = "cd";
#else
static const char s_shell[] = "/bin/sh";
static const char s_folder_command[] = "pwd";
#endif

// the bytes of the line `line` of the paged text under `key` into s_text, as many as s_text fits and ended by a 0:
// their count
static unsigned long long line_raw(const char *key, unsigned long long line)
{
    const char *start = NULL;
    unsigned long long count = 0ULL;
    char *const cell = EMBED_CALL(cli_pages_from.lines_alloc, CliPagesFromCfg, .key = key, .from = line,
                                  .to = line + 1ULL, .line = &start, .count = &count, .owner = g_checks_owner);
    const unsigned long long size = ((cell != NULL) && (count != 0ULL))
                                        ? cellul.len(&(CatenaFinitaCfg){.src = start, .cap = CLI_POOL_BYTES})
                                        : 0ULL;
    const unsigned long long fits = (size < (sizeof(s_text) - 1u)) ? size : (sizeof(s_text) - 1u);
    memor.cpy(&(MemoriaCfg){.dst = s_text, .src = start, .bytes = fits});
    s_text[fits] = '\0';
    g_platform_guard->buf_release(cell, g_checks_owner);
    return fits;
}

// the bytes of the line `line` of the text under `key` into s_text, those past ASCII as '?'. As many as s_text
// fits, and a 0 after them: their count
static unsigned long long line_bytes(const char *key, unsigned long long line)
{
    const unsigned long long fits = line_raw(key, line);
    for (unsigned long long at = 0ULL; at < fits; at += 1ULL)
    {
        // a byte read as unsigned is the same byte
        s_text[at] = ((unsigned char)s_text[at] < 128u) ? s_text[at] : '?';
    }
    return fits;
}

// the characters of the line `line` of the text under `key` into s_text, the sequences among them and the blanks at its
// end left out
static const char *line_characters(const char *key, unsigned long long line)
{
    // the bytes read as unsigned are the same bytes
    unsigned long long size = EMBED_CALL(cli_terminal_xterm_plain, CliTerminalXtermPlainCfg,
                                         .bytes = (unsigned char *)s_text, .size = line_bytes(key, line));
    while ((size > 0ULL) && (s_text[size - 1ULL] == ' '))
    {
        size -= 1ULL;
    }
    s_text[size] = '\0';
    return s_text;
}

void setUp(void)
{
    cli_unity_begun();
    if (!s_folder_created)
    {
        s_folder_created = 1;
        cli_unity_folder("terminal", s_folder);
    }
}

// the terminal ended as the window ends it
static void terminal_ended(void)
{
    cli_terminal_tabs_end();
}

void tearDown(void)
{
    if (s_stored)
    {
        EMBED_CALL(cli_document.release, CliDocumentCfg, .key = s_key);
        EMBED_CALL(cli_pages.release, CliPagesCfg, .key = s_key);
        (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = s_path);
        s_stored = 0;
    }
}

// whether a row of the pane `view` shows `text`, a C string, among the characters of its tab's text's line
static int pane_holds(unsigned int view, const char *text)
{
    CliTerminalView displayed;
    if (!cli_terminal_tabs_view(&(CliTerminalTabsCfg){.view = view, .out = &displayed}) || (displayed.key == NULL))
    {
        return 0;
    }
    for (unsigned int y = 0u; y < displayed.rows; y += 1u)
    {
        if (cellul.has(&(CatenaFinitaCfg){.src = line_characters(displayed.key, displayed.xterm_line + y),
                                          .cap = CLI_POOL_BYTES,
                                          .other = text,
                                          .other_cap = CLI_POOL_BYTES}))
        {
            return 1;
        }
    }
    return 0;
}

// the tabs stepped until the pane displayed shows `text` or ten seconds pass: 1 where it does
static int tabs_until(const char *text)
{
    static CliWake s_pause;
    const unsigned long long last_ms = cli_clock_milliseconds() + 10000ULL;
    while (cli_clock_milliseconds() < last_ms)
    {
        (void)cli_terminal_tabs_step();
        if (pane_holds(0u, text))
        {
            return 1;
        }
        (void)EMBED_CALL(cli_wake_internal.wake_wait_for, CliWakeCtx, .wake = &s_pause,
                         .milliseconds_u64 = CLI_TERMINAL_LOOK_MS);
    }
    return 0;
}

// the label of the tab `at` into s_text: 1 where its shell ended
static int tab_label(unsigned int at)
{
    VerbaLinea out = {s_text, sizeof(s_text), 0ULL};
    const int exited = cli_terminal_tabs_label(&(CliTerminalTabsCfg){.at = at, .label_out = &out});
    (void)mmgr_line_finish(&out);
    return exited;
}

// `text`, a C string, typed where the panel takes the keys: 1 where it does
static int typed(const char *text)
{
    return cli_terminal_tabs_text(&(CliTerminalTabsCfg){
        .bytes = text, .length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = CLI_POOL_BYTES})});
}

// the values stored in orior's folder, read as the window reads them as it starts: their cell NULL where the read
// finds none
static CliStateEntries entries_read(void)
{
    char folder[CLI_PATH_MAX_LEN];
    const CliStateEntries none = {NULL, NULL, 0u};
    return EMBED_CALL(cli_folder_internal.home_folder, CliFolderCtx, .folder_out = folder)
               ? cli_state_entries_alloc(&(CliStateEntriesCfg){.folder = folder, .owner = g_checks_owner})
               : none;
}

// the tabs' place read back from what orior's folder stores, as the window reads it as it starts
static void place_restored(void)
{
    CliStateEntries entries = entries_read();
    TEST_ASSERT_NOT_NULL(entries.cell);
    cli_terminal_tabs_restore(&(CliTerminalTabsCfg){.entries = &entries, .root = NULL});
    cli_state_entries_release(&(CliStateEntriesCfg){.entries = &entries});
}

// the answers the window gives the menus, as they read for the terminal's rows. The user cannot choose an item while
// the terminal's state it needs is off. An item shows the terminal's state its `checks` names
static int menu_item_disabled(const CliItem *item)
{
    return (item->needs[0] != '\0') && !cli_terminal_tabs_checked(&(CliTerminalTabsCfg){.name = item->needs});
}

static int menu_item_checked(const CliItem *item)
{
    return cli_terminal_tabs_checked(&(CliTerminalTabsCfg){.name = item->checks});
}

// the catalog read and the menus passed the window's answers
static void menus_answered(void)
{
    char why[512];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_commands.read, CliCommandsCfg, .err_msg = &err_msg));
    cli_menus_answers(&(CliMenusOpenCfg){.disabled = menu_item_disabled, .checked = menu_item_checked});
}

// the row of the first menu open whose label is `label`, a C string, into `item`, asserted found
static void menu_row(const char *label, CliItem *item)
{
    for (unsigned int at = 0u; (cli_menus_levels() != 0u) && (at < cli_menus_level_rows(&(CliMenusCfg){.level = 0}));
         at += 1u)
    {
        if (cli_menus_row(&(CliMenusCfg){.level = 0u, .at = at, .item = item}) &&
            cellul.eq(&(CatenaFinitaCfg){
                .src = item->label, .cap = CLI_POOL_BYTES, .other = label, .other_cap = CLI_POOL_BYTES}))
        {
            return;
        }
    }
    TEST_FAIL_MESSAGE(label);
}

// the Terminal menu opened on the bar, every title displayed
static void terminal_menu_opened(void)
{
    unsigned int title = 0u;
    while ((title < cli_menu_titles()) &&
           !cellul.eq(&(CatenaFinitaCfg){
               .src = cli_menu_title_text(&(CliMenusCfg){.menu = cli_menu_title_menu(&(CliMenusCfg){.at = title})}),
               .cap = CLI_POOL_BYTES,
               .other = "Terminal",
               .other_cap = CLI_POOL_BYTES}))
    {
        title += 1u;
    }
    TEST_ASSERT_LESS_THAN_UINT(cli_menu_titles(), title);
    cli_menus_bar(&(CliMenusCfg){.displayed = cli_menu_titles(), .folded = 0});
    cli_menus_title_press(&(CliMenusCfg){.at = title});
}

// the panel's menu opened at x, y, as the window opens it where the user asks for it on the panel
static void terminal_menu_asked(int x, int y)
{
    cli_menus_own_open(&(CliMenusCfg){.rows = cli_terminal_tabs_menu(),
                                      .count = CLI_TERMINAL_MENU_ROWS,
                                      .place = CLI_MENU_PLACE_POINT,
                                      .x = x,
                                      .y = y});
}

// the key `name` taken by the menus, a row chosen run as the window runs the terminal's commands
static void menus_key(const char *name)
{
    CliItem chosen;
    int chose = 0;
    (void)cli_menus_key(&(CliMenusCfg){.name = name, .chosen = &chosen, .chose = &chose});
    if (chose)
    {
        TEST_ASSERT_TRUE(
            cli_terminal_tabs_command(&(CliTerminalTabsCfg){.name = chosen.command, .words = NULL, .count = 0u}));
    }
}

void test_the_terminal_opens_on_a_tab_whose_shell_takes_what_is_typed_and_shows_what_it_writes(void)
{
    TEST_ASSERT_TRUE(
        EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_SHELL", .value = s_shell));
    TEST_ASSERT_TRUE(
        EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = s_home));
    // the first tab's history emptied, which it reads back as it starts
    char home[CLI_PATH_MAX_LEN];
    TEST_ASSERT_TRUE(EMBED_CALL(cli_folder_internal.home_folder, CliFolderCtx, .folder_out = home));
    char history_path[CLI_PATH_MAX_LEN];
    VerbaLinea history_line = {history_path, sizeof(history_path), 0ULL};
    mmgr_line_put(&history_line, home);
    mmgr_line_put(&history_line, "/terminals/1.log");
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_line_finish(&history_line));
    (void)EMBED_CALL(cli_path_bytes_internal.file_append, CliPathBytesCtx, .path = history_path, .bytes = "",
                     .size = 0ULL, .fresh = 1);
    cli_terminal_tabs_restore(&(CliTerminalTabsCfg){.entries = NULL, .root = NULL});
    TEST_ASSERT_TRUE(cli_terminal_tabs_command(&(CliTerminalTabsCfg){.name = "toggle", .words = NULL, .count = 0u}));
    cli_terminal_tabs_size(&(CliTerminalTabsCfg){.view = 0u, .columns = 80u, .rows = 24u});
    const CliTerminalPanel opened = cli_terminal_tabs_panel();
    TEST_ASSERT_TRUE(opened.open);
    TEST_ASSERT_TRUE(opened.keys);
    TEST_ASSERT_EQUAL_UINT(1u, opened.tabs);
    TEST_ASSERT_FALSE(tab_label(0u));
    TEST_ASSERT_EQUAL_STRING("1 shell", s_text);
    TEST_ASSERT_EQUAL_UINT(1u, opened.views);
    CliTerminalView pane;
    TEST_ASSERT_TRUE(cli_terminal_tabs_view(&(CliTerminalTabsCfg){.view = 0u, .out = &pane}));
    TEST_ASSERT_EQUAL_UINT(80u, pane.columns);
    TEST_ASSERT_EQUAL_UINT(24u, pane.rows);
    // the pane is a view of the tab's text, located on the xterm's rows
    TEST_ASSERT_NOT_NULL(pane.key);
    const CliViewFrame *const frame = cli_unity_frame(pane.key);
    TEST_ASSERT_NOT_NULL(frame);
    TEST_ASSERT_EQUAL_UINT64(pane.xterm_line, frame->top);
    // Control with a character goes to the shell, a plain character comes as text, and Ctrl+` goes on to the window
    TEST_ASSERT_TRUE(cli_terminal_tabs_key(&(CliTerminalTabsCfg){.name = "A"}));
    TEST_ASSERT_FALSE(cli_terminal_tabs_key(&(CliTerminalTabsCfg){.name = "Ctrl+`"}));
    // the keys and their echo read `tabs^_heard` or `tabs''_heard`; only the shell's output reads `tabs_heard`
#if defined(_WIN32)
    TEST_ASSERT_TRUE(typed("echo tabs^_heard"));
#else
    TEST_ASSERT_TRUE(typed("echo tabs''_heard"));
#endif
    TEST_ASSERT_TRUE(cli_terminal_tabs_key(&(CliTerminalTabsCfg){.name = "Enter"}));
    TEST_ASSERT_TRUE(tabs_until("tabs_heard"));
    // the Space key sends nothing of itself: the space it types comes as text
    TEST_ASSERT_TRUE(typed("echo key"));
    TEST_ASSERT_TRUE(cli_terminal_tabs_key(&(CliTerminalTabsCfg){.name = "Space"}));
    TEST_ASSERT_TRUE(typed("_alone"));
    TEST_ASSERT_TRUE(cli_terminal_tabs_key(&(CliTerminalTabsCfg){.name = "Enter"}));
    TEST_ASSERT_TRUE(tabs_until("key_alone"));
    TEST_ASSERT_TRUE(typed("exit"));
    TEST_ASSERT_TRUE(cli_terminal_tabs_key(&(CliTerminalTabsCfg){.name = "Enter"}));
    TEST_ASSERT_TRUE(tabs_until("[exited 0]"));
    TEST_ASSERT_TRUE(tab_label(0u));
    terminal_ended();
}

void test_the_terminal_place_is_stored_as_the_window_ends_and_read_back_as_it_starts(void)
{
    TEST_ASSERT_TRUE(
        EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = s_home));
    cli_terminal_tabs_restore(&(CliTerminalTabsCfg){.entries = NULL, .root = NULL});
    TEST_ASSERT_TRUE(cli_terminal_tabs_command(&(CliTerminalTabsCfg){.name = "toggle", .words = NULL, .count = 0u}));
    TEST_ASSERT_TRUE(cli_terminal_tabs_command(&(CliTerminalTabsCfg){.name = "new", .words = NULL, .count = 0u}));
    TEST_ASSERT_TRUE(cli_terminal_tabs_command(&(CliTerminalTabsCfg){.name = "split", .words = NULL, .count = 0u}));
    cli_terminal_tabs_height(&(CliTerminalTabsCfg){.height = 300u});
    const CliTerminalPanel before = cli_terminal_tabs_panel();
    const int displayed = before.displayed;
    const int beside = before.beside;
    TEST_ASSERT_EQUAL_UINT(2u, before.tabs);
    TEST_ASSERT_TRUE((displayed >= 0) && (beside >= 0) && (displayed != beside));
    terminal_ended();
    place_restored();
    const CliTerminalPanel after = cli_terminal_tabs_panel();
    // the panel opens as it was and does not take the keys: its tabs, the one displayed, the one beside it, its height
    TEST_ASSERT_TRUE(after.open);
    TEST_ASSERT_FALSE(after.keys);
    TEST_ASSERT_EQUAL_UINT(2u, after.tabs);
    TEST_ASSERT_EQUAL_INT(displayed, after.displayed);
    TEST_ASSERT_EQUAL_INT(beside, after.beside);
    TEST_ASSERT_EQUAL_UINT(300u, after.height);
    (void)tab_label(0u);
    TEST_ASSERT_EQUAL_STRING("1 shell", s_text);
    (void)tab_label(1u);
    TEST_ASSERT_EQUAL_STRING("2 shell", s_text);
    terminal_ended();
}

void test_a_tab_read_back_starts_its_shell_in_its_folder_and_its_rows_reach_its_history_as_the_window_ends(void)
{
    TEST_ASSERT_TRUE(
        EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_SHELL", .value = s_shell));
    TEST_ASSERT_TRUE(
        EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = s_home));
    char home[CLI_PATH_MAX_LEN];
    TEST_ASSERT_TRUE(EMBED_CALL(cli_folder_internal.home_folder, CliFolderCtx, .folder_out = home));
    char folder[CLI_PATH_MAX_LEN];
    VerbaLinea folder_line = {folder, sizeof(folder), 0ULL};
    mmgr_line_put(&folder_line, home);
    mmgr_line_put(&folder_line, "/place_folder");
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_line_finish(&folder_line));
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder));
    // the place as the window stores it: open, the first tab displayed and none beside, the height, then a tab a line
    char place[CLI_PATH_MAX_LEN + 64u];
    VerbaLinea place_line = {place, sizeof(place), 0ULL};
    mmgr_line_put(&place_line, "1 1 0 256\n1 ");
    mmgr_line_put(&place_line, folder);
    mmgr_line_ch(&place_line, '\n');
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_line_finish(&place_line));
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    TEST_ASSERT_TRUE(cli_state_value_save(
        &(CliStateValueCfg){.folder = home, .key = "terminal.place", .value = place, .err_msg = &err_msg}));
    char history_path[CLI_PATH_MAX_LEN];
    VerbaLinea history_line = {history_path, sizeof(history_path), 0ULL};
    mmgr_line_put(&history_line, home);
    mmgr_line_put(&history_line, "/terminals/1.log");
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_line_finish(&history_line));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_path_bytes_internal.file_append, CliPathBytesCtx, .path = history_path,
                                .bytes = "line_before\n", .size = 12ULL, .fresh = 1));
    place_restored();
    cli_terminal_tabs_size(&(CliTerminalTabsCfg){.view = 0u, .columns = 120u, .rows = 24u});
    // the history read back is in the tab's text above the xterm's rows, its one line
    CliTerminalView restored;
    TEST_ASSERT_TRUE(cli_terminal_tabs_view(&(CliTerminalTabsCfg){.view = 0u, .out = &restored}));
    TEST_ASSERT_EQUAL_UINT64(1ULL, restored.xterm_line);
    // the folder the files are in and the lines each retains are among the reader's settings, the defaults written
    // there as the tab stored
    CliStateEntries settings = entries_read();
    TEST_ASSERT_NOT_NULL(settings.cell);
    char setting[CLI_PATH_MAX_LEN];
    VerbaLinea terminals = {s_text, sizeof(s_text), 0ULL};
    mmgr_line_put(&terminals, home);
    mmgr_line_put(&terminals, "/terminals");
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_line_finish(&terminals));
    TEST_ASSERT_EQUAL_STRING(
        s_text, cli_state_entry_value(&(CliStateEntryCfg){
                    .entries = &settings, .key = "terminal.folder", .out = setting, .capacity = sizeof(setting)}));
    TEST_ASSERT_EQUAL_STRING(
        "10000", cli_state_entry_value(&(CliStateEntryCfg){
                     .entries = &settings, .key = "terminal.lines", .out = setting, .capacity = sizeof(setting)}));
    cli_state_entries_release(&(CliStateEntriesCfg){.entries = &settings});
    // the panel opens as it was, without the keys, which a press in its pane gives it
    TEST_ASSERT_FALSE(cli_terminal_tabs_panel().keys);
    cli_terminal_tabs_press(&(CliTerminalTabsPressCfg){.hit = CLI_TERMINAL_HIT_PANE, .index = 0u, .clicks = 1u});
    TEST_ASSERT_TRUE(cli_terminal_tabs_pointer(&(CliTerminalTabsPressCfg){.hit = CLI_TERMINAL_HIT_PANE, .up = 1}));
    TEST_ASSERT_TRUE(cli_terminal_tabs_panel().keys);
    TEST_ASSERT_TRUE(typed(s_folder_command));
    TEST_ASSERT_TRUE(cli_terminal_tabs_key(&(CliTerminalTabsCfg){.name = "Enter"}));
    TEST_ASSERT_TRUE(tabs_until("place_folder"));
    terminal_ended();
    unsigned long long size = 0ULL;
    const unsigned char *const history = EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = history_path,
                                                    .size_pointer = &size, .owner = g_cli_terminal_owner);
    TEST_ASSERT_NOT_NULL(history);
    int found = 0;
    for (unsigned long long at = 0ULL; (at + 12ULL) <= size; at += 1ULL)
    {
        found = found || (memor.cmp(&(MemoriaCfg){.src = history + at, .other = "place_folder", .bytes = 12u}) == 0);
    }
    g_platform_guard->buf_release((void *)(embed_word)history, (g_cli_terminal_owner));
    TEST_ASSERT_TRUE_MESSAGE(found, "the rows located as the window ended are in the tab's history");
}

void test_the_terminal_menu_shows_split_terminal_on_while_a_shell_is_beside_the_one_displayed(void)
{
    TEST_ASSERT_TRUE(
        EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = s_home));
    menus_answered();
    cli_terminal_tabs_restore(&(CliTerminalTabsCfg){.entries = NULL, .root = NULL});
    TEST_ASSERT_TRUE(cli_terminal_tabs_command(&(CliTerminalTabsCfg){.name = "toggle", .words = NULL, .count = 0u}));
    terminal_menu_opened();
    CliItem split;
    CliItem toggle;
    menu_row("Split Terminal", &split);
    menu_row("Toggle Terminal", &toggle);
    TEST_ASSERT_FALSE_MESSAGE(cli_menus_checked(&(CliMenusCfg){.rows = &split}),
                              "Split Terminal is off with one shell displayed");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("", toggle.checks, "Toggle Terminal is neither on nor off");
    cli_menus_close(&(CliMenusCfg){.level = 0u});
    TEST_ASSERT_TRUE(cli_terminal_tabs_command(&(CliTerminalTabsCfg){.name = "split", .words = NULL, .count = 0u}));
    terminal_menu_opened();
    menu_row("Split Terminal", &split);
    TEST_ASSERT_TRUE_MESSAGE(cli_menus_checked(&(CliMenusCfg){.rows = &split}),
                             "Split Terminal is on while a shell is beside");
    cli_menus_close(&(CliMenusCfg){.level = 0u});
    terminal_ended();
}

void test_a_menu_asked_for_on_the_terminal_opens_its_items_where_it_was_asked_the_first_it_can_choose_marked(void)
{
    TEST_ASSERT_TRUE(
        EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = s_home));
    menus_answered();
    cli_terminal_tabs_restore(&(CliTerminalTabsCfg){.entries = NULL, .root = NULL});
    TEST_ASSERT_TRUE(cli_terminal_tabs_command(&(CliTerminalTabsCfg){.name = "toggle", .words = NULL, .count = 0u}));
    terminal_menu_asked(300, 400);
    TEST_ASSERT_EQUAL_UINT(1u, cli_menus_levels());
    TEST_ASSERT_EQUAL_INT_MESSAGE(-1, cli_menus_open_title(), "a menu asked for is under no title of the bar");
    TEST_ASSERT_EQUAL_UINT(CLI_MENU_PLACE_POINT, cli_menus_place());
    TEST_ASSERT_EQUAL_INT(300, cli_menus_x());
    TEST_ASSERT_EQUAL_INT(400, cli_menus_y());
    static const char *const labels[7] = {"Copy", "Paste", "", "Clear", "New Terminal", "Split Terminal", "Close"};
    static const char *const keys[7] = {"Ctrl+Shift+C", "Ctrl+Shift+V", "", "Ctrl+L", "Ctrl+Shift+`", "", "Ctrl+`"};
    TEST_ASSERT_EQUAL_UINT(7u, cli_menus_level_rows(&(CliMenusCfg){.level = 0}));
    for (unsigned int at = 0u; at < 7u; at += 1u)
    {
        CliItem row;
        TEST_ASSERT_TRUE(cli_menus_row(&(CliMenusCfg){.level = 0u, .at = at, .item = &row}));
        TEST_ASSERT_EQUAL_STRING(labels[at], row.label);
        TEST_ASSERT_EQUAL_STRING(keys[at], row.keys);
        TEST_ASSERT_EQUAL_STRING_MESSAGE((at == 5u) ? "terminal-split" : "", row.checks,
                                         "Split Terminal alone shows a state");
        TEST_ASSERT_EQUAL_INT_MESSAGE(at == 2u, row.line, "the third row is a line");
    }
    CliItem split;
    TEST_ASSERT_TRUE(cli_menus_row(&(CliMenusCfg){.level = 0u, .at = 5u, .item = &split}));
    TEST_ASSERT_FALSE_MESSAGE(cli_menus_checked(&(CliMenusCfg){.rows = &split}),
                              "Split Terminal is off with one shell");
    TEST_ASSERT_FALSE_MESSAGE(cli_menus_selectable(&(CliMenusCfg){.level = 0u, .at = 0u}),
                              "Copy cannot be chosen while nothing is chosen");
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, cli_menus_level_pointed(&(CliMenusCfg){.level = 0}),
                                  "the first row that can be chosen is marked");
    // Right opens no title of the bar from a menu asked for, Down marks the next row, and Enter chooses it
    menus_key("Right");
    menus_key("Down");
    TEST_ASSERT_EQUAL_INT(-1, cli_menus_open_title());
    TEST_ASSERT_EQUAL_UINT(1u, cli_menus_levels());
    TEST_ASSERT_EQUAL_INT(3, cli_menus_level_pointed(&(CliMenusCfg){.level = 0}));
    menus_key("Down");
    menus_key("Down");
    menus_key("Enter");
    TEST_ASSERT_EQUAL_UINT_MESSAGE(0u, cli_menus_levels(), "a row chosen closes the menu");
    TEST_ASSERT_TRUE_MESSAGE(cli_terminal_tabs_panel().beside >= 0,
                             "Split Terminal chosen shows a shell beside the one displayed");
    terminal_menu_asked(20, 30);
    TEST_ASSERT_TRUE(cli_menus_checked(&(CliMenusCfg){.rows = &split}));
    // Tab closes it
    menus_key("Tab");
    TEST_ASSERT_EQUAL_UINT(0u, cli_menus_levels());
    terminal_ended();
}

void test_the_panel_takes_the_keys_as_it_opens_and_a_press_elsewhere_takes_them_away(void)
{
    TEST_ASSERT_TRUE(
        EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = s_home));
    cli_terminal_tabs_restore(&(CliTerminalTabsCfg){.entries = NULL, .root = NULL});
    TEST_ASSERT_FALSE_MESSAGE(cli_terminal_tabs_checked(&(CliTerminalTabsCfg){.name = "terminal-keys"}),
                              "a panel closed takes no keys");
    TEST_ASSERT_TRUE(cli_terminal_tabs_command(&(CliTerminalTabsCfg){.name = "toggle", .words = NULL, .count = 0u}));
    TEST_ASSERT_TRUE_MESSAGE(cli_terminal_tabs_checked(&(CliTerminalTabsCfg){.name = "terminal-keys"}),
                             "the panel opened takes the keys");
    cli_terminal_tabs_press(&(CliTerminalTabsPressCfg){.hit = 0u});
    TEST_ASSERT_FALSE_MESSAGE(cli_terminal_tabs_checked(&(CliTerminalTabsCfg){.name = "terminal-keys"}),
                              "a press elsewhere takes them away");
    TEST_ASSERT_FALSE_MESSAGE(cli_terminal_tabs_key(&(CliTerminalTabsCfg){.name = "A"}), "a key goes on to the window");
    terminal_ended();
}

void test_the_panels_next_timer_is_its_running_shells_look_and_the_wheel_stays_on_an_empty_screen(void)
{
    static CliTerminalShell s_idle;
    TEST_ASSERT_TRUE(
        EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = s_home));
    cli_terminal_tabs_restore(&(CliTerminalTabsCfg){.entries = NULL, .root = NULL});
    TEST_ASSERT_TRUE(cli_terminal_tabs_command(&(CliTerminalTabsCfg){.name = "toggle", .words = NULL, .count = 0u}));
    cli_terminal_tabs_size(&(CliTerminalTabsCfg){.view = 0u, .columns = 80u, .rows = 24u});
    const unsigned long long now_ms = cli_clock_milliseconds();
    const unsigned long long next_ms = cli_terminal_tabs_next_ms();
    TEST_ASSERT_NOT_EQUAL(0ULL, next_ms);
    TEST_ASSERT_TRUE_MESSAGE(next_ms <= now_ms + CLI_TERMINAL_LOOK_MS + 100ULL,
                             "a running shell is drained within its look");
    TEST_ASSERT_EQUAL_UINT64(
        0ULL, EMBED_CALL(cli_terminal_shell.next_ms, CliTerminalShellCfg, .shell = &s_idle, .now_ms = now_ms));
    cli_terminal_tabs_wheel(&(CliTerminalTabsCfg){.view = 0u, .notches = 3});
    CliTerminalView pane;
    TEST_ASSERT_TRUE(cli_terminal_tabs_view(&(CliTerminalTabsCfg){.view = 0u, .out = &pane}));
    const CliViewFrame *const frame = cli_unity_frame(pane.key);
    TEST_ASSERT_NOT_NULL(frame);
    TEST_ASSERT_EQUAL_UINT64(pane.xterm_line, frame->top);
    terminal_ended();
}
