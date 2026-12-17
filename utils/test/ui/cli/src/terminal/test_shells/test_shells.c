// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_shells.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/terminal/shells.c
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

static CliTerminalXterm s_xterm;

static char s_text[1024];

// the key of the text the xterm writes into, and the folder and the file the text pages over. Then whether a text
// is under the key
static const char *const s_key = "terminal-check";

static char s_folder[CLI_PATH_MAX_LEN];

static char s_path[CLI_PATH_MAX_LEN];

static int s_folder_created;

static int s_stored;

#if defined(_WIN32)
static const char s_shell[] = "cmd.exe";
static const char s_folder_command[] = "cd";
#else
static const char s_shell[] = "/bin/sh";
static const char s_folder_command[] = "pwd";
#endif

// the lines the text under s_key holds, as the pages count them
static unsigned long long text_lines(void)
{
    unsigned long long lines = 0ULL;
    int whole = 0;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_pages.count, CliPagesCfg, .key = s_key, .lines = &lines, .whole = &whole));
    return lines;
}

// the xterm opened `columns` wide and `rows` tall. It writes into a text of `rows` empty lines and no history. The
// text pages over a file of the suite's folder, and its key is s_key
static void xterm_open(unsigned int columns, unsigned int rows)
{
    char lines[64];
    TEST_ASSERT_LESS_OR_EQUAL_UINT(sizeof(lines), rows);
    for (unsigned int at = 0u; (at + 1u) < rows; at += 1u)
    {
        lines[at] = '\n';
    }
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_folder, .relative = "xterm.log", .joined = s_path);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = s_path,
                                .bytes = lines, .size = rows - 1u));
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    char shape_text[128];
    VerbaLinea shape = {shape_text, sizeof(shape_text), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_pages_path.open, CliPagesPathCfg, .key = s_key, .path = s_path, .out = &shape,
                                .err_msg = &err_msg));
    s_stored = 1;
    // the index of so small a file is whole at once or soon after. A wait past ten seconds is a failure, not a hang
    int whole = 0;
    unsigned long long counted = 0ULL;
    static CliWake s_index_pause;
    const unsigned long long index_last_ms = cli_clock_milliseconds() + 10000ULL;
    while (EMBED_CALL(cli_pages.count, CliPagesCfg, .key = s_key, .lines = &counted, .whole = &whole) && !whole &&
           (cli_clock_milliseconds() < index_last_ms))
    {
        (void)EMBED_CALL(cli_wake_internal.wake_wait_for, CliWakeCtx, .wake = &s_index_pause, .milliseconds_u64 = 1ULL);
    }
    TEST_ASSERT_TRUE_MESSAGE(whole, "the index of the xterm's file is whole within ten seconds");
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_document_key_from.page, CliDocumentKeyFromCfg, .key = s_key, .from = 0ULL, .to = ~0ULL));
    TEST_ASSERT_EQUAL_UINT64(rows, text_lines());
    TEST_ASSERT_TRUE(EMBED_CALL(cli_terminal_xterm_size.init, CliTerminalXtermSizeCfg, .xterm = &s_xterm,
                                .columns = columns, .rows = rows, .key = s_key, .paged = 1, .history = 0ULL));
}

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

// the characters of row `y` of the screen drawn on, the sequences among them and the blanks at its end left out
static const char *xterm_row_text(unsigned int y)
{
    return line_characters(s_key, s_xterm.base + y);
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

// the shell `words` started on an 80 by 24 xterm, and `typed` typed into it at once where it is not NULL. The xterm
// drains the shell until the shell exits or ten seconds pass. Then the call hangs up on the shell and drains it
// until it ends. Returns 1 where the shell ended of itself
static int shell_run(const char *const *words, const char *typed)
{
    static CliTerminalShell s_shell;
    static CliWake s_pause;
    xterm_open(80u, 24u);
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int started = EMBED_CALL(cli_terminal_shell.start, CliTerminalShellCfg, .shell = &s_shell, .xterm = &s_xterm,
                                   .words = words, .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_TRUE_MESSAGE(started, why);
    const unsigned long long typed_size =
        (typed != NULL) ? cellul.len(&(CatenaFinitaCfg){.src = typed, .cap = CLI_POOL_BYTES}) : 0ULL;
    EMBED_CALL(cli_terminal_shell.write, CliTerminalShellCfg, .shell = &s_shell, .bytes = (const unsigned char *)typed,
               .size = typed_size);
    const unsigned long long last_ms = cli_clock_milliseconds() + 10000ULL;
    while ((s_shell.state == CLI_TERMINAL_SHELL_RUNNING) && (cli_clock_milliseconds() < last_ms))
    {
        (void)EMBED_CALL(cli_terminal_shell.drain, CliTerminalShellCfg, .shell = &s_shell, .xterm = &s_xterm,
                         .now_ms = cli_clock_milliseconds());
        (void)EMBED_CALL(cli_wake_internal.wake_wait_for, CliWakeCtx, .wake = &s_pause, .milliseconds_u64 = 5ULL);
    }
    const int ended = s_shell.state == CLI_TERMINAL_SHELL_EXITED;
    EMBED_CALL(cli_terminal_shell.end, CliTerminalShellCfg, .shell = &s_shell, .now_ms = cli_clock_milliseconds());
    // a shell hung up on ends within the hang-up's wait and its kill; past ten seconds the wait is a failure, not a
    // hang
    const unsigned long long end_last_ms = cli_clock_milliseconds() + 10000ULL;
    while ((s_shell.state == CLI_TERMINAL_SHELL_RUNNING) && (cli_clock_milliseconds() < end_last_ms))
    {
        (void)EMBED_CALL(cli_terminal_shell.drain, CliTerminalShellCfg, .shell = &s_shell, .xterm = NULL,
                         .now_ms = cli_clock_milliseconds());
        (void)EMBED_CALL(cli_wake_internal.wake_wait_for, CliWakeCtx, .wake = &s_pause, .milliseconds_u64 = 5ULL);
    }
    TEST_ASSERT_EQUAL_INT_MESSAGE(CLI_TERMINAL_SHELL_EXITED, s_shell.state,
                                  "the shell hung up on ends within ten seconds");
    return ended;
}

// whether a row of the screen drawn on shows `text`, a C string
static int xterm_holds(const char *text)
{
    for (unsigned int y = 0u; y < s_xterm.rows; y += 1u)
    {
        if (cellul.has(&(CatenaFinitaCfg){
                .src = xterm_row_text(y), .cap = CLI_POOL_BYTES, .other = text, .other_cap = CLI_POOL_BYTES}))
        {
            return 1;
        }
    }
    return 0;
}

// `text`, a C string, typed where the panel takes the keys: 1 where it does
static int typed(const char *text)
{
    return cli_terminal_tabs_text(&(CliTerminalTabsCfg){
        .bytes = text, .length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = CLI_POOL_BYTES})});
}

void test_what_a_shell_writes_reaches_its_xterm_and_its_end_is_printed_after_it(void)
{
#if defined(_WIN32)
    const char *const words[4] = {"cmd.exe", "/c", "echo shell_heard", NULL};
#else
    const char *const words[4] = {"/bin/sh", "-c", "printf shell_heard", NULL};
#endif
    TEST_ASSERT_TRUE(shell_run(words, NULL));
    TEST_ASSERT_TRUE(xterm_holds("shell_heard"));
    TEST_ASSERT_TRUE(xterm_holds("[exited 0]"));
}

void test_text_typed_while_a_shell_starts_reaches_it_once_the_shell_settles(void)
{
#if defined(_WIN32)
    const char *const words[5] = {"cmd.exe", "/v:on", "/c", "set /p line=? & echo got !line!", NULL};
#else
    const char *const words[4] = {"/bin/sh", "-c", "printf '? '; read line; printf 'got %s' \"$line\"", NULL};
#endif
    TEST_ASSERT_TRUE(shell_run(words, "abc\r"));
    TEST_ASSERT_TRUE(xterm_holds("got abc"));
    TEST_ASSERT_TRUE(xterm_holds("[exited 0]"));
}
