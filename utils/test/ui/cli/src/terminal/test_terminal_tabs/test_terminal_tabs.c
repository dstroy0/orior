// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_terminal_tabs.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/terminal/terminal_tabs.c
//
// Most cases run the tabs over a shell, a clock and a clipboard of the case. The shell records what starts it and what
// it gets, and its drain writes the case's bytes on the real xterm. The clock moves only where the case moves it. The
// clipboard keeps what a copy puts, and never reaches the system's. The texts, the views and the settings are the
// tree's own, in a home of the case. A stand-in of each lets the case refuse one call.
//
// The last seven cases come from the first suite test_terminal, and they run the tree's own shell and clock. They
// cover a tab whose shell takes what the reader types, the place stored and read back, and the panel's menu
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"
#include "ui/cli/src/command_line/cli_internal.h"
#include "ui/cli/src/command_line/pool.h"
#include "ui/cli/src/command_line/rings.h"
#include "ui/cli/src/editor/document.h"
#include "ui/cli/src/editor/pages.h"
#include "ui/cli/src/editor/view.h"
#include "ui/cli/src/machine/state.h"
#include "ui/cli/src/messages/messages.h"
#include "ui/cli/src/plugins/plugins.h"
#include "ui/cli/src/terminal/keys.h"
#include "ui/cli/src/terminal/shells.h"
#include "ui/cli/src/terminal/terminal_tabs.h"
#include "ui/cli/src/terminal/xterm.h"
#include "ui/cli/src/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// whether the case runs on the tree's own shell and clock
static int s_real;

// what the parts did, each a word after a space
static char s_calls[1024];

static void called(const char *word)
{
    VerbaLinea line = {s_calls, sizeof(s_calls), CLI_UNITY_LENGTH(s_calls)};
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, word);
    (void)mmgr_line_finish(&line);
}

// whether `text` is `other`
static int same(const char *text, const char *other)
{
    return cellul.eq(
        &(CatenaFinitaCfg){.src = text, .cap = CLI_POOL_BYTES, .other = other, .other_cap = CLI_POOL_BYTES});
}

// the clock of the case, which moves only where the case or a wait moves it
static unsigned long long s_now;

static unsigned long long clock_given(void)
{
    return s_real ? cli_clock_milliseconds() : s_now;
}

// The shell of the case. Its start fails where the case says, and records the folder and the words it got. Then the
// bytes sent to it, the bytes its next drain writes, and whether its end leaves it to run. Last, the drains left before
// a running shell ends, ~0 for none, and whether a shell that starts has a process
static int s_start_fails;
static const char *s_start_why;
static int s_marks_ended;
static char s_started[CLI_PATH_MAX_LEN];
static char s_started_words[256];
static char s_sent[4096];
static unsigned long long s_sent_size;
static const char *s_output;
static int s_end_runs;
static unsigned int s_drains_left;
static unsigned long long s_next;
static int s_process;

static int shell_start_given(const CliTerminalShellCfg *args)
{
    if (s_real)
    {
        return cli_terminal_shell.start(args);
    }
    (void)cellul.copy(&(CatenaFinitaCfg){
        .dst = s_started, .src = (args->folder != NULL) ? args->folder : "(none)", .cap = sizeof(s_started)});
    VerbaLinea words = {s_started_words, sizeof(s_started_words), 0ULL};
    for (unsigned int at = 0u; (args->words != NULL) && (args->words[at] != NULL); at += 1u)
    {
        mmgr_line_ch(&words, '|');
        mmgr_line_put(&words, args->words[at]);
    }
    (void)mmgr_line_finish(&words);
    called("start");
    if (s_start_fails)
    {
        mmgr_line_put(args->err_msg, s_start_why);
        return 0;
    }
    args->shell->state = CLI_TERMINAL_SHELL_RUNNING;
    args->shell->spawned.process = s_process ? 1ULL : 0ULL;
    return 1;
}

static void shell_write_given(const CliTerminalShellCfg *args)
{
    if (s_real)
    {
        cli_terminal_shell.write(args);
        return;
    }
    const unsigned long long room = sizeof(s_sent) - 1u - s_sent_size;
    const unsigned long long size = (args->size < room) ? args->size : room;
    memor.cpy(&(MemoriaCfg){.dst = s_sent + s_sent_size, .src = args->bytes, .bytes = size});
    s_sent_size += size;
    s_sent[s_sent_size] = '\0';
}

static void shell_resize_given(const CliTerminalShellCfg *args)
{
    if (s_real)
    {
        cli_terminal_shell.resize(args);
        return;
    }
    called("resize");
}

static void shell_end_given(const CliTerminalShellCfg *args)
{
    if (s_real)
    {
        cli_terminal_shell.end(args);
        return;
    }
    args->shell->state = (s_end_runs && (args->shell->state == CLI_TERMINAL_SHELL_RUNNING)) ? CLI_TERMINAL_SHELL_RUNNING
                                                                                            : CLI_TERMINAL_SHELL_EXITED;
}

static int shell_drain_given(const CliTerminalShellCfg *args)
{
    if (s_real)
    {
        return cli_terminal_shell.drain(args);
    }
    int wrote = 0;
    args->shell->ended = s_marks_ended;
    if ((s_output != NULL) && (args->xterm != NULL))
    {
        EMBED_CALL(cli_terminal_xterm_bytes.write, CliTerminalXtermBytesCfg, .xterm = args->xterm,
                   .bytes = (const unsigned char *)s_output, .size = CLI_UNITY_LENGTH(s_output));
        s_output = NULL;
        wrote = 1;
    }
    if ((args->shell->state == CLI_TERMINAL_SHELL_RUNNING) && (s_drains_left == 0u))
    {
        args->shell->state = CLI_TERMINAL_SHELL_EXITED;
    }
    s_drains_left -= ((s_drains_left != 0u) && (s_drains_left != ~0u)) ? 1u : 0u;
    return wrote;
}

static unsigned long long shell_next_given(const CliTerminalShellCfg *args)
{
    return s_real ? cli_terminal_shell.next_ms(args) : s_next;
}

// the waits of the case: each moves the clock past its time. A wait for a place on the full ring of the prints runs
// the case's own call, and that call makes room
static void (*s_room_made)(void);

static int ended_within_given(const PlatformProgram *program, unsigned long long microseconds)
{
    if (s_real)
    {
        return platform_program_ended_within(program, microseconds);
    }
    called("ended-within");
    s_now += microseconds / 1000ULL;
    return 0;
}

static int wake_wait_for_given(const CliWakeCtx *args)
{
    if (s_real)
    {
        return cli_wake_internal.wake_wait_for(args);
    }
    called("pause");
    s_now += args->milliseconds_u64;
    return 0;
}

static void wake_wait_seen_given(const CliWakeCtx *args)
{
    (void)args;
    called("room");
    s_room_made();
}

static unsigned int wake_read_given(const CliWakeCtx *args)
{
    return cli_wake_internal.wake_read(args);
}

static void wake_all_given(const CliWakeCtx *args)
{
    cli_wake_internal.wake_all(args);
}

// The clipboard of the case: whether a take refuses, what the copy put, and the text that a paste reads
static int s_take_refused;
static char s_copied[256];
static const char *s_clipboard;

static int units_take_given(const CliClipboardUnitsCtx *args)
{
    (void)args;
    s_copied[0] = '\0';
    return !s_take_refused;
}

static int units_append_given(const CliSizeTextCtx *args)
{
    VerbaLinea line = {s_copied, sizeof(s_copied), CLI_UNITY_LENGTH(s_copied)};
    mmgr_line_put_n(&line, args->text, args->size);
    (void)mmgr_line_finish(&line);
    return 1;
}

static int units_put_given(const CliClipboardUnitsCtx *args)
{
    (void)args;
    called("put");
    return 1;
}

static int clipboard_read_given(const CliCtx *args)
{
    mmgr_line_put(args->text_verba_linea_pointer, s_clipboard);
    return 1;
}

// The parts that a case refuses. They are orior's folder, the open and the save of a text's pages, and a text's
// first page. Then a view's open, the grammar's store, the read of a file's tail and a document's lines. Each other
// call reaches the tree's own part
static int s_home_refused;
static int s_open_refused;
static int s_save_refused;
static int s_page_refused;
static int s_view_refused;
static int s_grammar_refused;
static int s_tail_refused;
static int s_lines_refused;

static int home_given(const CliFolderCtx *args)
{
    return !s_home_refused && cli_folder_internal.home_folder(args);
}

static int open_given(const CliPagesPathCfg *args)
{
    return !s_open_refused && cli_pages_path.open(args);
}

static int save_given(const CliPagesPathCfg *args)
{
    return !s_save_refused && cli_pages_path.save(args);
}

static int page_given(const CliDocumentKeyFromCfg *args)
{
    return !s_page_refused && cli_document_key_from.page(args);
}

static int view_open_given(const CliViewCfg *args)
{
    return !s_view_refused && cli_view_table.open(args);
}

static void view_close_given(const CliViewCfg *args)
{
    cli_view_table.close(args);
}

static int grammar_given(const CliPluginsIdKeyCfg *args)
{
    return !s_grammar_refused && cli_plugins_id_key.grammar_store(args);
}

static int tail_given(const CliPathFromCtx *args)
{
    return !s_tail_refused && cli_path_from_internal.file_read_at(args);
}

static int lines_given(const CliDocumentKeyCfg *args)
{
    return !s_lines_refused && cli_document_key.lines_each(args);
}

// The cursor and the anchor of a view: the tree's own, the case's own, or a call that fails
#define CURSOR_TREE 0u
#define CURSOR_GIVEN 1u
#define CURSOR_FAILS 2u
static unsigned int s_cursor_mode;
static CliPosition s_cursor;
static CliPosition s_anchor;

static int cursor_given(const CliViewCursorCfg *args)
{
    if (s_cursor_mode == CURSOR_TREE)
    {
        return cli_view_cursor_table.cursor(args);
    }
    *args->cursor = s_cursor;
    *args->anchor = s_anchor;
    return s_cursor_mode == CURSOR_GIVEN;
}

// a path that the folder check takes as a folder, besides the tree's own folders, and the removes of a file
static const char *s_folder_given;

static int is_folder_given(const QueryPathSecondsCtx *args)
{
    return ((s_folder_given != NULL) && same(args->path, s_folder_given)) ||
           query_path_seconds_internal.is_folder(args);
}

static int remove_given(const QueryPathSecondsCtx *args)
{
    called("remove");
    return query_path_seconds_internal.remove(args);
}

// the guard of the pool as the tree gives it, read before the test's guard takes its name
static const MinimumSecurityGuard *pool_guard(void)
{
    return g_platform_guard;
}

// The test's guard: the pool's, which refuses each temporary cell of `s_refused_size` bytes, 0 for none. It refuses
// each movable cell where the case says
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *const s_test_guard = &s_guard;
static size_t s_refused_size;
static int s_movable_refused;

static void *temporary_refused(size_t size, const CellOwner *owner)
{
    return ((s_refused_size != 0u) && (size == s_refused_size)) ? NULL : pool_guard()->temporary_buf_alloc(size, owner);
}

static const CarcerMovableEntry *movable_refused(size_t size, const CellOwner *owner)
{
    return s_movable_refused ? NULL : pool_guard()->movable_buf_alloc(size, owner);
}

static const CliTerminalShellNs s_test_shell = {.start = shell_start_given,
                                                .write = shell_write_given,
                                                .resize = shell_resize_given,
                                                .end = shell_end_given,
                                                .drain = shell_drain_given,
                                                .next_ms = shell_next_given};
static const CliWakeNs s_test_wake = {.wake_all = wake_all_given,
                                      .wake_read = wake_read_given,
                                      .wake_wait_seen = wake_wait_seen_given,
                                      .wake_wait_for = wake_wait_for_given};
static const CliNs s_test_internal = {.clipboard_text_read = clipboard_read_given};
static const CliFolderNs s_test_folder = {.home_folder = home_given};
static const CliPagesPathNs s_test_pages_path = {.open = open_given, .save = save_given};
static const CliDocumentKeyFromNs s_test_key_from = {.page = page_given};
static const CliViewNs s_test_view = {.open = view_open_given, .close = view_close_given};
static const CliPluginsIdKeyNs s_test_plugins = {.grammar_store = grammar_given};
static const CliPathFromNs s_test_path_from = {.file_read_at = tail_given};
static const CliDocumentKeyNs s_test_document_key = {.lines_each = lines_given};
static const CliViewCursorNs s_test_cursor = {.cursor = cursor_given};
static const QueryPathSecondsNs s_test_path_seconds = {.is_folder = is_folder_given, .remove = remove_given};

// the source compiled here, with the test's shell, clock, waits, clipboard, guard and the parts a case refuses
#define g_platform_guard s_test_guard
#define cli_terminal_shell s_test_shell
#define cli_wake_internal s_test_wake
#define cli_internal_table s_test_internal
#define cli_folder_internal s_test_folder
#define cli_pages_path s_test_pages_path
#define cli_document_key_from s_test_key_from
#define cli_view_table s_test_view
#define cli_plugins_id_key s_test_plugins
#define cli_path_from_internal s_test_path_from
#define cli_document_key s_test_document_key
#define cli_view_cursor_table s_test_cursor
#define query_path_seconds_internal s_test_path_seconds
#define cli_clock_milliseconds clock_given
#define platform_program_ended_within ended_within_given
#define cli_clipboard_units_take units_take_given
#define cli_clipboard_units_append_text units_append_given
#define cli_clipboard_units_put units_put_given
#include "ui/cli/src/terminal/terminal_tabs.c"
#undef g_platform_guard
#undef cli_terminal_shell
#undef cli_wake_internal
#undef cli_internal_table
#undef cli_folder_internal
#undef cli_pages_path
#undef cli_document_key_from
#undef cli_view_table
#undef cli_plugins_id_key
#undef cli_path_from_internal
#undef cli_document_key
#undef cli_view_cursor_table
#undef query_path_seconds_internal
#undef cli_clock_milliseconds
#undef platform_program_ended_within
#undef cli_clipboard_units_take
#undef cli_clipboard_units_append_text
#undef cli_clipboard_units_put

// room made on the full ring of the prints: the oldest print taken off it, and its text let go
static void ring_room_made(void)
{
    TerminalPrint print;
    char *const text = terminal_print_popped(&print);
    g_platform_guard->buf_release(text, g_cli_terminal_owner);
}

// ---- the fixture ----

// orior's folder of the case, and the tree's top folder that a shell with no folder of its own starts in
static char s_home[CLI_PATH_MAX_LEN];
static const char s_root[] = "/tree/top";

// the shell that the cases of the tree's own shell start, and the command that prints the folder a shell is in
#if defined(_WIN32)
static const char s_shell[] = "cmd.exe";
static const char s_folder_command[] = "cd";
#else
static const char s_shell[] = "/bin/sh";
static const char s_folder_command[] = "pwd";
#endif

static char s_text[1024];

static void woken_given(void)
{
    called("woken");
}

void setUp(void)
{
    cli_unity_begun();
    s_guard = *pool_guard();
    s_guard.temporary_buf_alloc = temporary_refused;
    s_guard.movable_buf_alloc = movable_refused;
    s_refused_size = 0u;
    s_movable_refused = 0;
    s_real = 0;
    s_now = 1000ULL;
    s_calls[0] = '\0';
    s_start_fails = 0;
    s_start_why = "no shell here";
    s_marks_ended = 0;
    s_started[0] = '\0';
    s_started_words[0] = '\0';
    s_sent[0] = '\0';
    s_sent_size = 0ULL;
    s_output = NULL;
    s_end_runs = 0;
    s_drains_left = ~0u;
    s_next = 0ULL;
    s_process = 0;
    s_room_made = NULL;
    s_take_refused = 0;
    s_copied[0] = '\0';
    s_clipboard = "";
    s_home_refused = 0;
    s_open_refused = 0;
    s_save_refused = 0;
    s_page_refused = 0;
    s_view_refused = 0;
    s_grammar_refused = 0;
    s_tail_refused = 0;
    s_lines_refused = 0;
    s_cursor_mode = CURSOR_TREE;
    s_folder_given = NULL;
    // a tab place that a case left to a shell that never ended goes free for the next case
    memor.set(&(MemoriaCfg){.dst = s_tab_taken, .val = 0, .bytes = sizeof(s_tab_taken)});
    cli_unity_folder("terminal_home", s_home);
    TEST_ASSERT_TRUE(
        EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = s_home));
    TEST_ASSERT_TRUE(
        EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_SHELL", .value = s_shell));
}

// the terminal ended as the window ends it, every shell of the case's own ended at its next drain
void tearDown(void)
{
    s_end_runs = 0;
    s_drains_left = 0u;
    s_refused_size = 0u;
    s_movable_refused = 0;
    s_home_refused = 0;
    cli_terminal_tabs_end();
}

// the terminal read back with no place stored, its prints' ring ready
static void restored(void)
{
    cli_terminal_tabs_restore(&(CliTerminalTabsCfg){.entries = NULL, .root = s_root, .woken = woken_given});
}

// the command `name` run with `count` words at `words`: what the call returns
static int command(const char *name, const char *const *words, unsigned int count)
{
    return cli_terminal_tabs_command(&(CliTerminalTabsCfg){.name = name, .words = words, .count = count});
}

// the panel opened on its first tab, its pane `columns` by `rows`. A step follows, since a tab that stores its text
// moves its xterm, which the first step reports
static void opened(unsigned int columns, unsigned int rows)
{
    restored();
    TEST_ASSERT_TRUE(command("toggle", NULL, 0u));
    cli_terminal_tabs_size(&(CliTerminalTabsCfg){.view = 0u, .columns = columns, .rows = rows});
    (void)cli_terminal_tabs_step();
}

// `output` written by the shells' next drain, the clock past every rest: whether the step changed anything
static int drained(const char *output)
{
    s_output = output;
    s_now += 5000ULL;
    return cli_terminal_tabs_step();
}

// the clock past the output's rest, and a step: whether it changed anything
static int rested(void)
{
    s_now += 5000ULL;
    return cli_terminal_tabs_step();
}

// The key `name` pressed with the catalog read: what the call returns. A command that the key gives to the window runs
// as the window runs it, and then the call gives what the command gives
static int key(const char *name)
{
    static int s_catalog_read;
    if (!s_catalog_read)
    {
        char why[512];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        s_catalog_read = EMBED_CALL(cli_commands.read, CliCommandsCfg, .err_msg = &err_msg);
        TEST_ASSERT_TRUE(s_catalog_read);
    }
    const char *ran = NULL;
    const int taken = cli_terminal_tabs_key(&(CliTerminalTabsCfg){.name = name, .command_out = &ran});
    return taken || ((ran != NULL) && command(ran, NULL, 0u));
}

// `text`, a C string, typed where the panel takes the keys: 1 where it does
static int typed(const char *text)
{
    return cli_terminal_tabs_text(&(CliTerminalTabsCfg){.bytes = text, .length = CLI_UNITY_LENGTH(text)});
}

// the label of the tab `at` into s_text: 1 where its shell or command ended
static int tab_label(unsigned int at)
{
    VerbaLinea out = {s_text, sizeof(s_text), 0ULL};
    const int exited = cli_terminal_tabs_label(&(CliTerminalTabsCfg){.at = at, .label_out = &out});
    (void)mmgr_line_finish(&out);
    return exited;
}

// the view `view` of the panel into `pane`: 1, or 0 where no tab shows there
static int pane_of(unsigned int view, CliTerminalView *pane)
{
    return cli_terminal_tabs_view(&(CliTerminalTabsCfg){.view = view, .out = pane});
}

// the bytes of the line `line` of the paged text under `key` into s_text, as many as s_text fits and ended by a 0:
// their count
static unsigned long long line_raw(const char *key_text, unsigned long long line)
{
    const char *start = NULL;
    unsigned long long count = 0ULL;
    char *const cell = EMBED_CALL(cli_pages_from.lines_alloc, CliPagesFromCfg, .key = key_text, .from = line,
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
static unsigned long long line_bytes(const char *key_text, unsigned long long line)
{
    const unsigned long long fits = line_raw(key_text, line);
    for (unsigned long long at = 0ULL; at < fits; at += 1ULL)
    {
        // a byte read as unsigned is the same byte
        s_text[at] = ((unsigned char)s_text[at] < 128u) ? s_text[at] : '?';
    }
    return fits;
}

// the characters of the line `line` of the text under `key` into s_text, the sequences among them and the blanks at its
// end left out
static const char *line_characters(const char *key_text, unsigned long long line)
{
    // the bytes read as unsigned are the same bytes
    unsigned long long size = EMBED_CALL(cli_terminal_xterm_plain, CliTerminalXtermPlainCfg,
                                         .bytes = (unsigned char *)s_text, .size = line_bytes(key_text, line));
    while ((size > 0ULL) && (s_text[size - 1ULL] == ' '))
    {
        size -= 1ULL;
    }
    s_text[size] = '\0';
    return s_text;
}

// whether a row of the pane `view` shows `text`, a C string, among the characters of its tab's text's line
static int pane_holds(unsigned int view, const char *text)
{
    CliTerminalView displayed;
    if (!pane_of(view, &displayed) || (displayed.key == NULL))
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

// the path of the file `name` in orior's folder of the case into `path`
static void home_path(const char *name, char *path)
{
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_home, .relative = name, .joined = path);
}

// the value `value` stored under `key` in orior's folder of the case
static void setting_saved(const char *key_text, const char *value)
{
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    TEST_ASSERT_TRUE(cli_state_value_save(
        &(CliStateValueCfg){.folder = s_home, .key = key_text, .value = value, .err_msg = &err_msg}));
}

// the history of the tab of the number 1, `size` bytes of `bytes`, in the folder that the tabs' files go to at first
static void history_written(const char *bytes, unsigned long long size)
{
    char folder[CLI_PATH_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    home_path("terminals", folder);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder);
    home_path("terminals/1.log", path);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                .bytes = bytes, .size = size));
}

// the size of the tab file of the number 1, ~0 where there is none
static unsigned long long history_size(void)
{
    char path[CLI_PATH_MAX_LEN];
    home_path("terminals/1.log", path);
    unsigned long long size = ~0ULL;
    return EMBED_CALL(cli_path_size_internal.file_size, CliPathSizeCtx, .path = path, .size_pointer = &size) ? size
                                                                                                             : ~0ULL;
}

// the place `text` stored, then read back as the window starts
static void place_read(const char *text)
{
    setting_saved("terminal.place", text);
    CliStateEntries entries = cli_state_entries_alloc(&(CliStateEntriesCfg){.folder = s_home, .owner = g_checks_owner});
    cli_terminal_tabs_restore(&(CliTerminalTabsCfg){.entries = &entries, .root = s_root, .woken = woken_given});
    cli_state_entries_release(&(CliStateEntriesCfg){.entries = &entries});
}

// ---- a tab's folder ----

void test_a_tab_starts_its_shell_in_its_folder_in_the_form_of_gits_bash_and_else_in_the_trees_top(void)
{
    opened(80u, 24u);
    TEST_ASSERT_EQUAL_STRING("/tree/top", s_started);
    // a whole path that names a folder
    const char *const home[1] = {s_home};
    TEST_ASSERT_TRUE(command("new", home, 1u));
    TEST_ASSERT_EQUAL_STRING(s_home, s_started);
    // Git's bash writes d:/rest as /d/rest, and d:/ as /d
    s_folder_given = "d:/rest";
    const char *const rest[1] = {"/d/rest"};
    TEST_ASSERT_TRUE(command("new", rest, 1u));
    TEST_ASSERT_EQUAL_STRING("d:/rest", s_started);
    s_folder_given = "d:/";
    const char *const top[1] = {"/d"};
    TEST_ASSERT_TRUE(command("new", top, 1u));
    TEST_ASSERT_EQUAL_STRING("d:/", s_started);
    // no folder, and no folder in Git's form: a digit, no slash first, two letters, and a drive with no such folder
    static const char *const s_others[4] = {"/1/x", "x/y", "/dd/x", "/q/none"};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        TEST_ASSERT_TRUE(command("new", &s_others[at], 1u));
        TEST_ASSERT_EQUAL_STRING_MESSAGE("/tree/top", s_started, s_others[at]);
    }
    // a word past a folder's room leaves the tab with no folder
    static char s_long[CLI_PATH_MAX_LEN + 8u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'a', .bytes = sizeof(s_long) - 1u});
    const char *const long_word[1] = {s_long};
    TEST_ASSERT_TRUE(command("new", long_word, 1u));
    TEST_ASSERT_EQUAL_STRING("/tree/top", s_started);
}

void test_a_shell_that_does_not_start_says_why_on_its_tab(void)
{
    s_start_fails = 1;
    opened(80u, 24u);
    TEST_ASSERT_TRUE(pane_holds(0u, "no shell here"));
}

void test_a_reason_past_its_room_writes_nothing_on_the_tab(void)
{
    static char s_why[CLI_ERR_MSG_MAX_LEN + 8u];
    memor.set(&(MemoriaCfg){.dst = s_why, .val = 'w', .bytes = sizeof(s_why) - 1u});
    s_start_fails = 1;
    s_start_why = s_why;
    opened(80u, 24u);
    TEST_ASSERT_FALSE(pane_holds(0u, "www"));
}

void test_a_tabs_label_names_the_last_folder_that_its_shell_reported(void)
{
    opened(80u, 24u);
    TEST_ASSERT_TRUE(drained("\x1b]7;file://host/home/me/work\x07"));
    TEST_ASSERT_FALSE(tab_label(0u));
    TEST_ASSERT_EQUAL_STRING("1 work", s_text);
    // a folder with no name of its own
    TEST_ASSERT_TRUE(drained("\x1b]7;file://host/\x07"));
    (void)tab_label(0u);
    TEST_ASSERT_EQUAL_STRING("1 shell", s_text);
    // a place past the tabs has no label
    TEST_ASSERT_FALSE(tab_label(1u));
}

// ---- a tab's file ----

void test_a_tab_with_no_orior_folder_stores_no_text(void)
{
    s_home_refused = 1;
    opened(80u, 24u);
    CliTerminalView pane;
    TEST_ASSERT_TRUE(pane_of(0u, &pane));
    TEST_ASSERT_NULL(pane.key);
    TEST_ASSERT_EQUAL_UINT(80u, pane.columns);
    // a press in its pane, a wheel on it and a copy find no text
    cli_terminal_tabs_press(&(CliTerminalTabsPressCfg){.hit = CLI_TERMINAL_HIT_PANE, .index = 0u, .clicks = 1u});
    cli_terminal_tabs_wheel(&(CliTerminalTabsCfg){.view = 0u, .notches = -3});
    TEST_ASSERT_TRUE(command("terminal-copy", NULL, 0u));
    TEST_ASSERT_FALSE(cli_terminal_tabs_checked(&(CliTerminalTabsCfg){.name = "terminal-chosen"}));
    // a key goes to the shell with no view to take to the rows
    TEST_ASSERT_TRUE(typed("x"));
    TEST_ASSERT_EQUAL_STRING("x", s_sent);
    // its output goes on the rows with no file to go through to
    (void)drained("seen\r\n");
    (void)rested();
}

void test_the_settings_name_the_tabs_folder_and_lines_and_the_defaults_fill_an_empty_or_odd_value(void)
{
    setting_saved("terminal.folder", "");
    setting_saved("terminal.lines", "many");
    opened(80u, 24u);
    CliTerminalView pane;
    TEST_ASSERT_TRUE(pane_of(0u, &pane));
    TEST_ASSERT_NOT_NULL(pane.key);
    TEST_ASSERT_NOT_EQUAL(~0ULL, history_size());
    TEST_ASSERT_EQUAL_UINT64(10000ULL, s_terminal.tab[0]->retain);
}

void test_a_folder_setting_past_a_paths_room_stores_no_text(void)
{
    static char s_folder[CLI_PATH_MAX_LEN - 2u];
    memor.set(&(MemoriaCfg){.dst = s_folder, .val = 'f', .bytes = sizeof(s_folder) - 1u});
    s_folder[0] = '/';
    setting_saved("terminal.folder", s_folder);
    opened(80u, 24u);
    CliTerminalView pane;
    TEST_ASSERT_TRUE(pane_of(0u, &pane));
    TEST_ASSERT_NULL(pane.key);
}

void test_a_history_with_no_line_end_gets_one_and_a_long_one_is_read_by_its_tail(void)
{
    static char s_history[5000];
    memor.set(&(MemoriaCfg){.dst = s_history, .val = 'h', .bytes = sizeof(s_history)});
    s_history[99] = '\n';
    history_written(s_history, sizeof(s_history));
    opened(80u, 24u);
    // the line end that the file lacked, and the 23 more rows of the 24
    TEST_ASSERT_EQUAL_UINT64(sizeof(s_history) + 24ULL, history_size());
    CliTerminalView pane;
    TEST_ASSERT_TRUE(pane_of(0u, &pane));
    TEST_ASSERT_EQUAL_UINT64(2ULL, pane.xterm_line);
}

void test_a_tail_that_cannot_be_read_counts_as_no_empty_line(void)
{
    history_written("old\n\n", 5ULL);
    s_tail_refused = 1;
    opened(80u, 24u);
    // a line end added to the two the file holds, and the 23 more rows
    TEST_ASSERT_EQUAL_UINT64(5ULL + 1ULL + 23ULL, history_size());
}

void test_a_history_whose_empty_lines_fill_the_rows_gets_no_more_and_tall_rows_take_two_runs(void)
{
    static char s_ends[40];
    memor.set(&(MemoriaCfg){.dst = s_ends, .val = '\n', .bytes = sizeof(s_ends)});
    s_ends[0] = 'x';
    history_written(s_ends, sizeof(s_ends));
    opened(80u, 24u);
    TEST_ASSERT_EQUAL_UINT64(sizeof(s_ends), history_size());
    cli_terminal_tabs_end();
    // a tab of 100 rows, more than one run of line ends
    history_written("", 0ULL);
    opened(80u, 100u);
    TEST_ASSERT_EQUAL_UINT64(99ULL, history_size());
}

void test_each_part_of_a_store_that_refuses_leaves_the_tab_with_no_text(void)
{
    int *const refusals[3] = {&s_open_refused, &s_page_refused, &s_view_refused};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        *refusals[at] = 1;
        opened(80u, 24u);
        CliTerminalView pane;
        TEST_ASSERT_TRUE(pane_of(0u, &pane));
        TEST_ASSERT_NULL(pane.key);
        cli_terminal_tabs_end();
        *refusals[at] = 0;
    }
    // a grammar that does not store leaves the text plain
    s_grammar_refused = 1;
    opened(80u, 24u);
    CliTerminalView pane;
    TEST_ASSERT_TRUE(pane_of(0u, &pane));
    TEST_ASSERT_NOT_NULL(pane.key);
}

void test_lines_past_those_the_file_keeps_leave_it_and_the_view_goes_with_the_screen(void)
{
    setting_saved("terminal.lines", "3");
    opened(80u, 4u);
    TEST_ASSERT_EQUAL_UINT64(3ULL, s_terminal.tab[0]->retain);
    TEST_ASSERT_TRUE(drained("1\r\n2\r\n3\r\n4\r\n5\r\n6\r\n7\r\n8\r\n9\r\n"));
    (void)rested();
    CliTerminalView pane;
    TEST_ASSERT_TRUE(pane_of(0u, &pane));
    TEST_ASSERT_EQUAL_UINT64(3ULL, pane.xterm_line);
    TEST_ASSERT_EQUAL_UINT64(pane.xterm_line, cli_unity_frame(pane.key)->top);
    // a save that refuses leaves the file as it was
    s_save_refused = 1;
    const unsigned long long size = history_size();
    (void)drained("10\r\n");
    (void)rested();
    TEST_ASSERT_EQUAL_UINT64(size, history_size());
}

void test_lines_trimmed_while_the_view_is_scrolled_back_leave_the_view_off_the_rows(void)
{
    setting_saved("terminal.lines", "3");
    opened(80u, 4u);
    TEST_ASSERT_TRUE(drained("1\r\n2\r\n3\r\n4\r\n5\r\n6\r\n7\r\n8\r\n9\r\n"));
    (void)rested();
    cli_terminal_tabs_wheel(&(CliTerminalTabsCfg){.view = 0u, .notches = -2});
    TEST_ASSERT_TRUE(drained("a\r\nb\r\nc\r\n"));
    (void)rested();
    CliTerminalView pane;
    TEST_ASSERT_TRUE(pane_of(0u, &pane));
    TEST_ASSERT_TRUE(cli_unity_frame(pane.key)->top < pane.xterm_line);
}

void test_output_past_the_edits_of_a_rest_goes_through_to_the_file_at_once(void)
{
    static char s_lines[3u * 2100u + 1u];
    for (unsigned int at = 0u; at < 2100u; at += 1u)
    {
        memor.cpy(&(MemoriaCfg){.dst = s_lines + (3u * at), .src = "x\r\n", .bytes = 3u});
    }
    opened(80u, 24u);
    const unsigned long long before = history_size();
    s_output = s_lines;
    // the clock stands still, and so the edits alone send the lines through
    TEST_ASSERT_TRUE(cli_terminal_tabs_step());
    TEST_ASSERT_TRUE(history_size() > before);
}

void test_a_tab_killed_removes_its_file_and_one_closed_as_the_window_ends_keeps_it(void)
{
    opened(80u, 24u);
    TEST_ASSERT_TRUE(command("kill", NULL, 0u));
    TEST_ASSERT_TRUE(cellul.has(
        &(CatenaFinitaCfg){.src = s_calls, .cap = CLI_POOL_BYTES, .other = " remove", .other_cap = CLI_POOL_BYTES}));
    // the last tab gone, the panel closes on a fresh one
    TEST_ASSERT_FALSE(cli_terminal_tabs_panel().open);
    TEST_ASSERT_EQUAL_UINT(1u, cli_terminal_tabs_panel().tabs);
}

// ---- a copy ----

// the panel opened on a tab of two lines of output, the first with a character past the basic plane
static void copy_ready(void)
{
    opened(80u, 24u);
    TEST_ASSERT_TRUE(drained("ab\xf0\x9f\x98\x80"
                             "cd\r\nxy\r\n"));
}

void test_a_copy_writes_the_chosen_text_of_the_view_to_the_clipboard_whichever_way_it_was_chosen(void)
{
    copy_ready();
    s_cursor_mode = CURSOR_GIVEN;
    s_anchor = (CliPosition){0ULL, 1ULL};
    s_cursor = (CliPosition){1ULL, 1ULL};
    TEST_ASSERT_TRUE(cli_terminal_tabs_checked(&(CliTerminalTabsCfg){.name = "terminal-chosen"}));
    TEST_ASSERT_TRUE(command("terminal-copy", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("b\xf0\x9f\x98\x80"
                             "cd\nx",
                             s_copied);
    // the cursor before the anchor, on one line: the character past the basic plane counts two units
    s_anchor = (CliPosition){0ULL, 5ULL};
    s_cursor = (CliPosition){0ULL, 2ULL};
    TEST_ASSERT_TRUE(key("Ctrl+Shift+C"));
    TEST_ASSERT_EQUAL_STRING("\xf0\x9f\x98\x80"
                             "c",
                             s_copied);
    // Ctrl+C copies where the view holds chosen text, and sends nothing to the shell
    s_copied[0] = '\0';
    TEST_ASSERT_TRUE(key("Ctrl+C"));
    TEST_ASSERT_EQUAL_STRING("\xf0\x9f\x98\x80"
                             "c",
                             s_copied);
    TEST_ASSERT_EQUAL_STRING("", s_sent);
}

void test_a_copy_from_past_a_lines_end_copies_nothing_and_one_chosen_back_over_lines_copies_forward(void)
{
    copy_ready();
    s_cursor_mode = CURSOR_GIVEN;
    s_anchor = (CliPosition){0ULL, 50ULL};
    s_cursor = (CliPosition){1ULL, 1ULL};
    TEST_ASSERT_TRUE(command("terminal-copy", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("", s_copied);
    s_anchor = (CliPosition){1ULL, 1ULL};
    s_cursor = (CliPosition){0ULL, 1ULL};
    TEST_ASSERT_TRUE(command("terminal-copy", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("b\xf0\x9f\x98\x80"
                             "cd\nx",
                             s_copied);
    // a view that gives no cursor holds no chosen text
    s_cursor_mode = CURSOR_FAILS;
    TEST_ASSERT_FALSE(cli_terminal_tabs_checked(&(CliTerminalTabsCfg){.name = "terminal-chosen"}));
}

void test_a_copy_with_no_chosen_text_or_no_lines_or_no_clipboard_copies_nothing(void)
{
    // no tab, before the panel ever opens
    restored();
    TEST_ASSERT_TRUE(command("terminal-copy", NULL, 0u));
    TEST_ASSERT_FALSE(cli_terminal_tabs_checked(&(CliTerminalTabsCfg){.name = "terminal-chosen"}));
    copy_ready();
    // a cursor that the view does not give, and one on its anchor
    s_cursor_mode = CURSOR_FAILS;
    TEST_ASSERT_TRUE(command("terminal-copy", NULL, 0u));
    s_cursor_mode = CURSOR_GIVEN;
    s_anchor = (CliPosition){0ULL, 1ULL};
    s_cursor = (CliPosition){0ULL, 1ULL};
    TEST_ASSERT_FALSE(cli_terminal_tabs_checked(&(CliTerminalTabsCfg){.name = "terminal-chosen"}));
    // Ctrl+C with no chosen text goes to the shell as the interrupt
    TEST_ASSERT_TRUE(key("Ctrl+C"));
    TEST_ASSERT_EQUAL_STRING("\x03", s_sent);
    // lines that the document does not give, and a clipboard that refuses the take
    s_cursor = (CliPosition){1ULL, 1ULL};
    s_lines_refused = 1;
    TEST_ASSERT_TRUE(command("terminal-copy", NULL, 0u));
    s_lines_refused = 0;
    s_take_refused = 1;
    TEST_ASSERT_TRUE(command("terminal-copy", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("", s_copied);
    TEST_ASSERT_FALSE(cellul.has(
        &(CatenaFinitaCfg){.src = s_calls, .cap = CLI_POOL_BYTES, .other = " put", .other_cap = CLI_POOL_BYTES}));
}

// ---- the panes ----

void test_a_pane_sized_again_resizes_its_shell_and_one_of_no_size_or_no_tab_stays(void)
{
    opened(80u, 24u);
    s_calls[0] = '\0';
    cli_terminal_tabs_size(&(CliTerminalTabsCfg){.view = 0u, .columns = 100u, .rows = 30u});
    TEST_ASSERT_EQUAL_STRING(" resize", s_calls);
    CliTerminalView pane;
    TEST_ASSERT_TRUE(pane_of(0u, &pane));
    TEST_ASSERT_EQUAL_UINT(100u, pane.columns);
    TEST_ASSERT_EQUAL_UINT(30u, pane.rows);
    // the same size again, a pane of no columns, and a view with no tab
    s_calls[0] = '\0';
    cli_terminal_tabs_size(&(CliTerminalTabsCfg){.view = 0u, .columns = 100u, .rows = 30u});
    cli_terminal_tabs_size(&(CliTerminalTabsCfg){.view = 0u, .columns = 0u, .rows = 30u});
    cli_terminal_tabs_size(&(CliTerminalTabsCfg){.view = 0u, .columns = 100u, .rows = 0u});
    cli_terminal_tabs_size(&(CliTerminalTabsCfg){.view = 1u, .columns = 100u, .rows = 30u});
    TEST_ASSERT_EQUAL_STRING("", s_calls);
    TEST_ASSERT_FALSE(pane_of(1u, &pane));
}

void test_a_pane_scrolled_back_stays_there_as_it_resizes_and_a_key_takes_it_to_the_rows(void)
{
    history_written("a\nb\nc\nd\ne\nf\n", 12ULL);
    opened(80u, 4u);
    CliTerminalView pane;
    TEST_ASSERT_TRUE(pane_of(0u, &pane));
    TEST_ASSERT_EQUAL_UINT64(6ULL, pane.xterm_line);
    cli_terminal_tabs_wheel(&(CliTerminalTabsCfg){.view = 0u, .notches = -3});
    TEST_ASSERT_EQUAL_UINT64(3ULL, cli_unity_frame(pane.key)->top);
    cli_terminal_tabs_size(&(CliTerminalTabsCfg){.view = 0u, .columns = 80u, .rows = 5u});
    TEST_ASSERT_EQUAL_UINT64(3ULL, cli_unity_frame(pane.key)->top);
    TEST_ASSERT_TRUE(typed("k"));
    TEST_ASSERT_TRUE(pane_of(0u, &pane));
    TEST_ASSERT_EQUAL_UINT64(pane.xterm_line, cli_unity_frame(pane.key)->top);
    TEST_ASSERT_EQUAL_STRING("k", s_sent);
}

// ---- the tabs ----

void test_a_tab_takes_the_least_number_free_and_none_comes_past_the_places(void)
{
    opened(80u, 24u);
    TEST_ASSERT_TRUE(command("new", NULL, 0u));
    TEST_ASSERT_TRUE(command("new", NULL, 0u));
    cli_terminal_tabs_press(&(CliTerminalTabsPressCfg){.hit = CLI_TERMINAL_HIT_TAB_CLOSE, .index = 1u});
    TEST_ASSERT_TRUE(command("new", NULL, 0u));
    (void)tab_label(2u);
    TEST_ASSERT_EQUAL_STRING("3 shell", s_text);
    TEST_ASSERT_EQUAL_UINT(2u, s_terminal.tab[2]->number);
    while (cli_terminal_tabs_panel().tabs < TERMINAL_TABS_MAX)
    {
        TEST_ASSERT_TRUE(command("new", NULL, 0u));
    }
    TEST_ASSERT_TRUE(command("new", NULL, 0u));
    TEST_ASSERT_EQUAL_UINT(TERMINAL_TABS_MAX, cli_terminal_tabs_panel().tabs);
    const char *const words[1] = {"x"};
    TEST_ASSERT_FALSE(cli_terminal_tabs_run(&(CliTerminalTabsCfg){.name = "top", .words = words, .count = 1u}));
    unsigned int number = 0u;
    TEST_ASSERT_FALSE(cli_terminal_tabs_printed(&(CliTerminalTabsCfg){.name = "make", .number_out = &number}));
}

void test_closed_tabs_whose_shells_run_hold_their_places_until_the_shells_end(void)
{
    opened(80u, 24u);
    s_end_runs = 1;
    // the closed tabs wait for their shells, TERMINAL_CLOSING at most
    for (unsigned int at = 0u; at < TERMINAL_CLOSING; at += 1u)
    {
        TEST_ASSERT_TRUE(command("new", NULL, 0u));
        TEST_ASSERT_TRUE(command("kill", NULL, 0u));
    }
    TEST_ASSERT_EQUAL_UINT(TERMINAL_CLOSING, s_terminal.closings);
    // the tabs and the closed tabs fill the places together, and a new tab finds none
    while (cli_terminal_tabs_panel().tabs < (TERMINAL_TABS_MAX - TERMINAL_CLOSING))
    {
        TEST_ASSERT_TRUE(command("new", NULL, 0u));
    }
    const unsigned int tabs = cli_terminal_tabs_panel().tabs;
    TEST_ASSERT_TRUE(command("new", NULL, 0u));
    TEST_ASSERT_EQUAL_UINT(tabs, cli_terminal_tabs_panel().tabs);
    // the next wakes come from the shells' own and from the place's rest, the earliest first
    s_next = s_now + 5ULL;
    TEST_ASSERT_EQUAL_UINT64(s_now + 5ULL, cli_terminal_tabs_next_ms());
    s_next = s_now + 5000ULL;
    TEST_ASSERT_EQUAL_UINT64(s_terminal.place_ms, cli_terminal_tabs_next_ms());
    // a close past the closed tabs' room waits for the shell, which ends at the second drain
    s_drains_left = 1u;
    TEST_ASSERT_TRUE(command("kill", NULL, 0u));
    TEST_ASSERT_TRUE(cellul.has(
        &(CatenaFinitaCfg){.src = s_calls, .cap = CLI_POOL_BYTES, .other = " pause", .other_cap = CLI_POOL_BYTES}));
    // a shell with a process that never ends: the wait is the system's, until the window's end waits no longer
    s_drains_left = ~0u;
    s_process = 1;
    TEST_ASSERT_TRUE(command("new", NULL, 0u));
    s_calls[0] = '\0';
    TEST_ASSERT_TRUE(command("kill", NULL, 0u));
    TEST_ASSERT_TRUE(cellul.has(&(CatenaFinitaCfg){
        .src = s_calls, .cap = CLI_POOL_BYTES, .other = " ended-within", .other_cap = CLI_POOL_BYTES}));
    // a shell whose process ended while its pipe still reads: the wait is a pause
    s_marks_ended = 1;
    TEST_ASSERT_TRUE(command("new", NULL, 0u));
    s_calls[0] = '\0';
    TEST_ASSERT_TRUE(command("kill", NULL, 0u));
    TEST_ASSERT_TRUE(cellul.has(
        &(CatenaFinitaCfg){.src = s_calls, .cap = CLI_POOL_BYTES, .other = " pause", .other_cap = CLI_POOL_BYTES}));
    TEST_ASSERT_FALSE(cellul.has(&(CatenaFinitaCfg){
        .src = s_calls, .cap = CLI_POOL_BYTES, .other = " ended-within", .other_cap = CLI_POOL_BYTES}));
    // the shells end at their next drain, and their places go free
    s_drains_left = 0u;
    (void)drained(NULL);
    TEST_ASSERT_EQUAL_UINT(0u, s_terminal.closings);
}

void test_with_every_place_taken_a_split_adds_no_tab_and_keys_find_no_tab(void)
{
    opened(80u, 24u);
    // the closed tabs' room filled, then the places that closes past it leave to shells that never end
    s_end_runs = 1;
    while (s_terminal.closings < TERMINAL_CLOSING)
    {
        TEST_ASSERT_TRUE(command("new", NULL, 0u));
        TEST_ASSERT_TRUE(command("kill", NULL, 0u));
    }
    while (memor.chr(&(MemoriaCfg){.src = s_tab_taken, .bytes = TERMINAL_TABS_MAX, .val = 0u}) != NULL)
    {
        TEST_ASSERT_TRUE(command("new", NULL, 0u));
        TEST_ASSERT_TRUE(command("kill", NULL, 0u));
    }
    TEST_ASSERT_EQUAL_UINT(1u, cli_terminal_tabs_panel().tabs);
    TEST_ASSERT_TRUE(command("split", NULL, 0u));
    TEST_ASSERT_EQUAL_INT(-1, cli_terminal_tabs_panel().beside);
    // the last tab closed, and the fresh one finds no place
    TEST_ASSERT_TRUE(command("kill", NULL, 0u));
    TEST_ASSERT_EQUAL_UINT(0u, cli_terminal_tabs_panel().tabs);
    TEST_ASSERT_TRUE(command("toggle", NULL, 0u));
    TEST_ASSERT_TRUE(cli_terminal_tabs_checked(&(CliTerminalTabsCfg){.name = "terminal-keys"}));
    s_sent_size = 0ULL;
    s_sent[0] = '\0';
    TEST_ASSERT_TRUE(typed("a"));
    TEST_ASSERT_TRUE(key("Up"));
    TEST_ASSERT_EQUAL_STRING("", s_sent);
}

void test_a_tab_shown_takes_the_place_of_the_one_beside_where_that_one_takes_the_keys(void)
{
    opened(80u, 24u);
    TEST_ASSERT_TRUE(command("split", NULL, 0u));
    TEST_ASSERT_TRUE(command("new", NULL, 0u));
    CliTerminalPanel panel = cli_terminal_tabs_panel();
    TEST_ASSERT_EQUAL_INT(0, panel.displayed);
    TEST_ASSERT_EQUAL_INT(2, panel.beside);
    // the keys go to the one displayed, and a tab shown takes its place
    cli_terminal_tabs_press(&(CliTerminalTabsPressCfg){.hit = CLI_TERMINAL_HIT_PANE, .index = 0u, .clicks = 1u});
    cli_terminal_tabs_press(&(CliTerminalTabsPressCfg){.hit = CLI_TERMINAL_HIT_TAB, .index = 1u});
    panel = cli_terminal_tabs_panel();
    TEST_ASSERT_EQUAL_INT(1, panel.displayed);
    TEST_ASSERT_EQUAL_INT(2, panel.beside);
    // a tab already on the screen stays where it is, and a place past the tabs shows none
    cli_terminal_tabs_press(&(CliTerminalTabsPressCfg){.hit = CLI_TERMINAL_HIT_TAB, .index = 1u});
    cli_terminal_tabs_press(&(CliTerminalTabsPressCfg){.hit = CLI_TERMINAL_HIT_TAB, .index = 2u});
    cli_terminal_tabs_press(&(CliTerminalTabsPressCfg){.hit = CLI_TERMINAL_HIT_TAB, .index = 9u});
    cli_terminal_tabs_press(&(CliTerminalTabsPressCfg){.hit = CLI_TERMINAL_HIT_TAB_CLOSE, .index = 9u});
    panel = cli_terminal_tabs_panel();
    TEST_ASSERT_EQUAL_INT(1, panel.displayed);
    TEST_ASSERT_EQUAL_INT(2, panel.beside);
    TEST_ASSERT_EQUAL_UINT(3u, panel.tabs);
}

void test_a_close_moves_the_tabs_after_it_and_the_one_beside_takes_the_place_of_one_closed(void)
{
    opened(80u, 24u);
    TEST_ASSERT_TRUE(command("new", NULL, 0u));
    TEST_ASSERT_TRUE(command("new", NULL, 0u));
    TEST_ASSERT_TRUE(command("split", NULL, 0u));
    CliTerminalPanel panel = cli_terminal_tabs_panel();
    TEST_ASSERT_EQUAL_INT(2, panel.displayed);
    TEST_ASSERT_EQUAL_INT(0, panel.beside);
    // the first closed: the two after it move up one
    cli_terminal_tabs_press(&(CliTerminalTabsPressCfg){.hit = CLI_TERMINAL_HIT_TAB_CLOSE, .index = 0u});
    panel = cli_terminal_tabs_panel();
    TEST_ASSERT_EQUAL_UINT(2u, panel.tabs);
    TEST_ASSERT_EQUAL_INT(1, panel.displayed);
    TEST_ASSERT_EQUAL_INT(-1, panel.beside);
    // split again, and the one displayed closed: the one beside takes its place
    TEST_ASSERT_TRUE(command("split", NULL, 0u));
    panel = cli_terminal_tabs_panel();
    TEST_ASSERT_EQUAL_INT(0, panel.beside);
    cli_terminal_tabs_press(&(CliTerminalTabsPressCfg){.hit = CLI_TERMINAL_HIT_TAB_CLOSE, .index = 1u});
    panel = cli_terminal_tabs_panel();
    TEST_ASSERT_EQUAL_INT(0, panel.displayed);
    TEST_ASSERT_EQUAL_INT(-1, panel.beside);
    TEST_ASSERT_EQUAL_UINT(1u, panel.views);
}

void test_split_pressed_again_shows_one_shell_and_a_split_with_one_tab_adds_one(void)
{
    opened(80u, 24u);
    cli_terminal_tabs_press(&(CliTerminalTabsPressCfg){.hit = CLI_TERMINAL_HIT_SPLIT});
    CliTerminalPanel panel = cli_terminal_tabs_panel();
    TEST_ASSERT_EQUAL_UINT(2u, panel.tabs);
    TEST_ASSERT_EQUAL_INT(1, panel.beside);
    cli_terminal_tabs_press(&(CliTerminalTabsPressCfg){.hit = CLI_TERMINAL_HIT_SPLIT});
    panel = cli_terminal_tabs_panel();
    TEST_ASSERT_EQUAL_INT(-1, panel.beside);
    TEST_ASSERT_EQUAL_UINT(1u, panel.views);
    // the second view shows the tab beside once split
    cli_terminal_tabs_size(&(CliTerminalTabsCfg){.view = 1u, .columns = 40u, .rows = 24u});
    cli_terminal_tabs_press(&(CliTerminalTabsPressCfg){.hit = CLI_TERMINAL_HIT_SPLIT});
    CliTerminalView pane;
    TEST_ASSERT_TRUE(pane_of(1u, &pane));
    TEST_ASSERT_EQUAL_UINT(40u, pane.columns);
    TEST_ASSERT_TRUE(pane.focused);
}

// ---- what goes to a shell ----

void test_a_shell_that_ended_starts_again_at_the_next_key_and_an_empty_text_sends_nothing(void)
{
    opened(80u, 24u);
    s_drains_left = 0u;
    (void)drained(NULL);
    TEST_ASSERT_TRUE(tab_label(0u));
    s_drains_left = ~0u;
    s_calls[0] = '\0';
    TEST_ASSERT_TRUE(typed(""));
    TEST_ASSERT_EQUAL_STRING("", s_calls);
    TEST_ASSERT_TRUE(typed("ls"));
    TEST_ASSERT_EQUAL_STRING(" start", s_calls);
    TEST_ASSERT_EQUAL_STRING("ls", s_sent);
    // Clear sends Ctrl+L to a running shell, and nothing to one that ended
    TEST_ASSERT_TRUE(command("clear", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("ls\x0c", s_sent);
    s_drains_left = 0u;
    (void)drained(NULL);
    TEST_ASSERT_TRUE(command("clear", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("ls\x0c", s_sent);
}

void test_a_key_into_a_tab_with_no_size_starts_no_shell_and_goes_to_it_as_it_is(void)
{
    restored();
    TEST_ASSERT_TRUE(command("toggle", NULL, 0u));
    TEST_ASSERT_TRUE(typed("a"));
    TEST_ASSERT_TRUE(key("Up"));
    TEST_ASSERT_EQUAL_STRING("", s_started);
    TEST_ASSERT_EQUAL_STRING("a\x1b[A", s_sent);
    // a press elsewhere takes the keys, and the text goes on to the window
    cli_terminal_tabs_press(&(CliTerminalTabsPressCfg){.hit = CLI_TERMINAL_HIT_PANEL});
    TEST_ASSERT_FALSE(typed("b"));
}

void test_a_paste_ends_each_line_as_enter_does_and_marks_itself_where_the_program_asked(void)
{
    opened(80u, 24u);
    const char *const words[2] = {"one\r\ntwo\nthree\rfour", "five"};
    TEST_ASSERT_TRUE(command("terminal-paste", words, 2u));
    TEST_ASSERT_EQUAL_STRING("one\rtwo\rthree\rfour five", s_sent);
    const char *const ended[1] = {"end\r"};
    s_sent_size = 0ULL;
    TEST_ASSERT_TRUE(command("terminal-paste", ended, 1u));
    TEST_ASSERT_EQUAL_STRING("end\r", s_sent);
    static char s_word[CLI_PATH_MAX_LEN + 8u];
    memor.set(&(MemoriaCfg){.dst = s_word, .val = 'w', .bytes = sizeof(s_word) - 1u});
    const char *const long_words[1] = {s_word};
    s_sent_size = 0ULL;
    s_sent[0] = '\0';
    TEST_ASSERT_TRUE(command("terminal-paste", long_words, 1u));
    TEST_ASSERT_EQUAL_STRING("", s_sent);
    static char s_huge[TERMINAL_PASTE_MAX + 16u];
    memor.set(&(MemoriaCfg){.dst = s_huge, .val = 'p', .bytes = sizeof(s_huge) - 1u});
    s_clipboard = s_huge;
    TEST_ASSERT_TRUE(key("Ctrl+Shift+V"));
    TEST_ASSERT_EQUAL_STRING("", s_sent);
    // the program asks for a bracketed paste, and the clipboard gives the text
    TEST_ASSERT_TRUE(drained("\x1b[?2004h"));
    s_sent_size = 0ULL;
    s_clipboard = "six\n";
    TEST_ASSERT_TRUE(key("Ctrl+Shift+V"));
    TEST_ASSERT_EQUAL_STRING("\x1b[200~six\r\x1b[201~", s_sent);
    // an empty clipboard sends nothing, nor does a paste with no cell
    s_sent_size = 0ULL;
    s_sent[0] = '\0';
    s_clipboard = "";
    TEST_ASSERT_TRUE(command("terminal-paste", NULL, 0u));
    s_refused_size = TERMINAL_PASTE_MAX;
    TEST_ASSERT_TRUE(command("terminal-paste", words, 1u));
    TEST_ASSERT_EQUAL_STRING("", s_sent);
}

void test_a_paste_with_no_tab_sends_nothing(void)
{
    restored();
    TEST_ASSERT_TRUE(command("clear", NULL, 0u));
    const char *const words[1] = {"one"};
    TEST_ASSERT_TRUE(command("terminal-paste", words, 1u));
    TEST_ASSERT_TRUE(command("kill", NULL, 0u));
    TEST_ASSERT_EQUAL_UINT(0u, cli_terminal_tabs_panel().tabs);
    TEST_ASSERT_EQUAL_STRING("", s_sent);
}

void test_the_keys_read_their_modifiers_and_the_cursor_keys_mode(void)
{
    opened(80u, 24u);
    TEST_ASSERT_TRUE(key("Up"));
    TEST_ASSERT_EQUAL_STRING("\x1b[A", s_sent);
    TEST_ASSERT_TRUE(drained("\x1b[?1h"));
    s_sent_size = 0ULL;
    TEST_ASSERT_TRUE(key("Up"));
    TEST_ASSERT_EQUAL_STRING("\x1bOA", s_sent);
    // Mod+ is Control, Alt+ sends Escape first, and Shift+ goes with the rest
    s_sent_size = 0ULL;
    TEST_ASSERT_TRUE(key("Mod+A"));
    TEST_ASSERT_EQUAL_STRING("\x01", s_sent);
    s_sent_size = 0ULL;
    TEST_ASSERT_TRUE(key("Alt+Shift+Tab"));
    TEST_ASSERT_TRUE(s_sent_size != 0ULL);
    // Alt makes Ctrl+Shift+V a key of the shell, and Ctrl+CC is no key
    s_sent_size = 0ULL;
    s_clipboard = "pasted";
    TEST_ASSERT_TRUE(key("Ctrl+Alt+Shift+V"));
    TEST_ASSERT_FALSE(cellul.has(
        &(CatenaFinitaCfg){.src = s_sent, .cap = CLI_POOL_BYTES, .other = "pasted", .other_cap = CLI_POOL_BYTES}));
    // Control with Alt and a letter has no bytes, and Alt keeps the key from the window
    s_sent_size = 0ULL;
    s_sent[0] = '\0';
    TEST_ASSERT_TRUE(key("Ctrl+Alt+C"));
    TEST_ASSERT_EQUAL_STRING("", s_sent);
    TEST_ASSERT_FALSE(key("Ctrl+CC"));
    // a key that the terminal has no bytes for: one with Control goes on to the window, with Alt too it stays
    TEST_ASSERT_FALSE(key("Ctrl+Nowhere"));
    TEST_ASSERT_TRUE(key("Ctrl+Alt+Nowhere"));
    TEST_ASSERT_TRUE(key("Nowhere"));
    // Ctrl+Shift+ with another letter is a key of the shell, and a name that only starts with V pastes nothing
    s_sent_size = 0ULL;
    TEST_ASSERT_TRUE(key("Ctrl+Shift+X"));
    TEST_ASSERT_EQUAL_STRING("\x18", s_sent);
    s_clipboard = "pasted";
    TEST_ASSERT_FALSE(key("Ctrl+Shift+VV"));
    TEST_ASSERT_EQUAL_STRING("\x18", s_sent);
}

void test_a_printed_tab_takes_no_keys_and_a_closed_panel_takes_none(void)
{
    restored();
    TEST_ASSERT_FALSE(key("A"));
    TEST_ASSERT_FALSE(typed("a"));
    unsigned int number = 0u;
    TEST_ASSERT_TRUE(cli_terminal_tabs_printed(&(CliTerminalTabsCfg){.name = "make", .number_out = &number}));
    TEST_ASSERT_TRUE(typed("a"));
    TEST_ASSERT_EQUAL_STRING("", s_sent);
    TEST_ASSERT_EQUAL_STRING("", s_started);
}

// ---- a run ----

void test_a_run_starts_its_program_with_its_words_on_a_tab_of_its_own(void)
{
    restored();
    const char *const words[2] = {"-n", "5"};
    TEST_ASSERT_TRUE(cli_terminal_tabs_run(&(CliTerminalTabsCfg){.name = "top", .words = words, .count = 2u}));
    cli_terminal_tabs_size(&(CliTerminalTabsCfg){.view = 0u, .columns = 80u, .rows = 24u});
    TEST_ASSERT_EQUAL_STRING("|top|-n|5", s_started_words);
    // too many words, or words past the tab's room
    static const char *s_many[TERMINAL_RUN_WORDS];
    for (unsigned int at = 0u; at < TERMINAL_RUN_WORDS; at += 1u)
    {
        s_many[at] = "w";
    }
    TEST_ASSERT_FALSE(
        cli_terminal_tabs_run(&(CliTerminalTabsCfg){.name = "top", .words = s_many, .count = TERMINAL_RUN_WORDS}));
    static char s_long[TERMINAL_RUN_BYTES];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'w', .bytes = sizeof(s_long) - 1u});
    const char *const long_words[1] = {s_long};
    TEST_ASSERT_FALSE(cli_terminal_tabs_run(&(CliTerminalTabsCfg){.name = "top", .words = long_words, .count = 1u}));
    TEST_ASSERT_EQUAL_UINT(1u, cli_terminal_tabs_panel().tabs);
}

// ---- a printed tab ----

// a print of `text` to the tab of `number`
static void printed_text(unsigned int number, const char *text)
{
    cli_terminal_tabs_print(&(CliTerminalTabsCfg){
        .number = number, .ended = 0, .code = 0LL, .bytes = text, .length = CLI_UNITY_LENGTH(text)});
}

// the end of the command of the tab of `number`, with its code
static void printed_end(unsigned int number, long long code)
{
    cli_terminal_tabs_print(&(CliTerminalTabsCfg){.number = number, .ended = 1, .code = code});
}

void test_a_printed_tab_prints_its_commands_lines_once_it_has_a_size_and_then_its_end(void)
{
    restored();
    unsigned int number = 0u;
    TEST_ASSERT_TRUE(cli_terminal_tabs_printed(&(CliTerminalTabsCfg){.name = "make", .number_out = &number}));
    TEST_ASSERT_EQUAL_UINT(1u, number);
    s_calls[0] = '\0';
    printed_text(number, "first\nsecond");
    TEST_ASSERT_EQUAL_STRING(" woken", s_calls);
    // the tab has no rows yet, and so its prints wait
    TEST_ASSERT_FALSE(cli_terminal_tabs_step());
    cli_terminal_tabs_size(&(CliTerminalTabsCfg){.view = 0u, .columns = 80u, .rows = 24u});
    TEST_ASSERT_TRUE(cli_terminal_tabs_step());
    TEST_ASSERT_TRUE(pane_holds(0u, "first"));
    TEST_ASSERT_TRUE(pane_holds(0u, "second"));
    TEST_ASSERT_FALSE(tab_label(0u));
    TEST_ASSERT_EQUAL_STRING("1 make", s_text);
    printed_end(number, -2LL);
    TEST_ASSERT_TRUE(cli_terminal_tabs_step());
    TEST_ASSERT_TRUE(pane_holds(0u, "[exited -2]"));
    TEST_ASSERT_TRUE(tab_label(0u));
    // a print to a command that ended, or to no tab, goes nowhere
    printed_text(number, "late");
    printed_text(77u, "lost");
    TEST_ASSERT_FALSE(cli_terminal_tabs_step());
    TEST_ASSERT_FALSE(pane_holds(0u, "late"));
}

void test_a_folder_that_a_command_prints_is_its_tabs_change(void)
{
    restored();
    unsigned int number = 0u;
    TEST_ASSERT_TRUE(cli_terminal_tabs_printed(&(CliTerminalTabsCfg){.name = "make", .number_out = &number}));
    cli_terminal_tabs_size(&(CliTerminalTabsCfg){.view = 0u, .columns = 80u, .rows = 24u});
    (void)cli_terminal_tabs_step();
    printed_text(number, "\x1b]7;file://host/made\x07");
    TEST_ASSERT_TRUE(cli_terminal_tabs_step());
    TEST_ASSERT_EQUAL_STRING("/made", s_terminal.tab[0]->folder);
}

void test_a_print_that_finds_no_cell_or_comes_after_the_end_goes_nowhere(void)
{
    restored();
    unsigned int number = 0u;
    TEST_ASSERT_TRUE(cli_terminal_tabs_printed(&(CliTerminalTabsCfg){.name = "make", .number_out = &number}));
    cli_terminal_tabs_size(&(CliTerminalTabsCfg){.view = 0u, .columns = 80u, .rows = 24u});
    (void)cli_terminal_tabs_step();
    s_movable_refused = 1;
    printed_text(number, "kept out");
    s_movable_refused = 0;
    TEST_ASSERT_FALSE(cli_terminal_tabs_step());
    // the text's cell refused as the print comes off the ring
    printed_text(number, "abc");
    s_refused_size = 4u;
    TEST_ASSERT_FALSE(cli_terminal_tabs_step());
    s_refused_size = 0u;
    TEST_ASSERT_FALSE(pane_holds(0u, "abc"));
    // prints that wait as the window ends go back, and one after it goes nowhere
    printed_text(number, "waits");
    cli_terminal_tabs_end();
    s_calls[0] = '\0';
    printed_text(number, "after");
    TEST_ASSERT_EQUAL_STRING("", s_calls);
}

void test_a_print_to_a_full_ring_waits_for_room(void)
{
    restored();
    unsigned int number = 0u;
    TEST_ASSERT_TRUE(cli_terminal_tabs_printed(&(CliTerminalTabsCfg){.name = "make", .number_out = &number}));
    cli_terminal_tabs_size(&(CliTerminalTabsCfg){.view = 0u, .columns = 80u, .rows = 24u});
    s_room_made = ring_room_made;
    for (unsigned int at = 0u; at <= (1u << CLI_TERMINAL_PRINTED_SHIFT); at += 1u)
    {
        // each print wakes the window, and so the record keeps the last print's calls alone
        s_calls[0] = '\0';
        printed_text(number, "x");
    }
    TEST_ASSERT_TRUE(cellul.has(
        &(CatenaFinitaCfg){.src = s_calls, .cap = CLI_POOL_BYTES, .other = " room", .other_cap = CLI_POOL_BYTES}));
    TEST_ASSERT_TRUE(cli_terminal_tabs_step());
}

void test_a_print_with_no_wake_of_the_window_still_waits_for_the_step(void)
{
    cli_terminal_tabs_restore(&(CliTerminalTabsCfg){.entries = NULL, .root = s_root, .woken = NULL});
    unsigned int number = 0u;
    TEST_ASSERT_TRUE(cli_terminal_tabs_printed(&(CliTerminalTabsCfg){.name = "make", .number_out = &number}));
    cli_terminal_tabs_size(&(CliTerminalTabsCfg){.view = 0u, .columns = 80u, .rows = 24u});
    printed_text(number, "quiet");
    TEST_ASSERT_EQUAL_STRING("", s_calls);
    TEST_ASSERT_TRUE(cli_terminal_tabs_step());
    TEST_ASSERT_TRUE(pane_holds(0u, "quiet"));
}

void test_a_print_before_the_terminal_restores_goes_nowhere(void)
{
    EmbedTicketRingSlot *const slots = s_prints.slots;
    s_prints.slots = NULL;
    printed_text(1u, "early");
    s_prints.slots = slots;
    TEST_ASSERT_EQUAL_STRING("", s_calls);
}

void test_a_printed_tab_with_a_name_past_its_room_does_not_open(void)
{
    restored();
    static char s_name[TERMINAL_RUN_BYTES + 1u];
    memor.set(&(MemoriaCfg){.dst = s_name, .val = 'n', .bytes = sizeof(s_name) - 1u});
    unsigned int number = 0u;
    TEST_ASSERT_FALSE(cli_terminal_tabs_printed(&(CliTerminalTabsCfg){.name = s_name, .number_out = &number}));
    TEST_ASSERT_EQUAL_UINT(0u, cli_terminal_tabs_panel().tabs);
}

// ---- the commands, the menu and the presses ----

void test_the_commands_open_and_close_the_panel_and_an_unknown_one_is_no_command(void)
{
    restored();
    TEST_ASSERT_TRUE(command("terminal-view", NULL, 0u));
    TEST_ASSERT_TRUE(cli_terminal_tabs_panel().open);
    TEST_ASSERT_TRUE(command("terminal-close", NULL, 0u));
    TEST_ASSERT_FALSE(cli_terminal_tabs_panel().open);
    TEST_ASSERT_FALSE(cli_terminal_tabs_checked(&(CliTerminalTabsCfg){.name = "terminal-keys"}));
    TEST_ASSERT_FALSE(command("terminal-nowhere", NULL, 0u));
    TEST_ASSERT_FALSE(cli_terminal_tabs_checked(&(CliTerminalTabsCfg){.name = "terminal-nowhere"}));
    // the menu's rows, a line among them
    const CliItem *const rows = cli_terminal_tabs_menu();
    TEST_ASSERT_EQUAL_STRING("", rows[2].label);
    TEST_ASSERT_EQUAL_STRING("terminal-copy", rows[0].command);
}

void test_a_press_on_a_pane_gives_it_the_keys_and_a_press_elsewhere_takes_them(void)
{
    opened(80u, 24u);
    TEST_ASSERT_TRUE(command("split", NULL, 0u));
    // the pane that has the keys keeps them
    TEST_ASSERT_FALSE(
        cli_terminal_tabs_keys_follow(&(CliTerminalTabsPressCfg){.hit = CLI_TERMINAL_HIT_PANE, .index = 1u}));
    // the other pane takes them
    TEST_ASSERT_TRUE(
        cli_terminal_tabs_keys_follow(&(CliTerminalTabsPressCfg){.hit = CLI_TERMINAL_HIT_PANE, .index = 0u}));
    CliTerminalView pane;
    TEST_ASSERT_TRUE(pane_of(0u, &pane));
    TEST_ASSERT_TRUE(pane.focused);
    // a press past the panes lets them go, once
    TEST_ASSERT_TRUE(cli_terminal_tabs_keys_follow(&(CliTerminalTabsPressCfg){.hit = CLI_TERMINAL_HIT_PANEL}));
    TEST_ASSERT_FALSE(cli_terminal_tabs_keys_follow(&(CliTerminalTabsPressCfg){.hit = CLI_TERMINAL_HIT_PANEL}));
    // the second pane with nothing beside the one displayed
    TEST_ASSERT_TRUE(command("split", NULL, 0u));
    TEST_ASSERT_FALSE(
        cli_terminal_tabs_keys_follow(&(CliTerminalTabsPressCfg){.hit = CLI_TERMINAL_HIT_PANE, .index = 1u}));
    cli_terminal_tabs_press(&(CliTerminalTabsPressCfg){.hit = CLI_TERMINAL_HIT_PANE, .index = 1u});
    // the new tab's press adds a tab
    cli_terminal_tabs_press(&(CliTerminalTabsPressCfg){.hit = CLI_TERMINAL_HIT_NEW});
    TEST_ASSERT_EQUAL_UINT(3u, cli_terminal_tabs_panel().tabs);
}

void test_a_press_on_a_pane_takes_the_keys_back_where_the_panel_is_closed_or_lost_them(void)
{
    place_read("0 1 0 200\n1 a\n");
    // a size while the panel stays shut starts no shell
    cli_terminal_tabs_size(&(CliTerminalTabsCfg){.view = 0u, .columns = 80u, .rows = 24u});
    TEST_ASSERT_EQUAL_STRING("", s_started);
    TEST_ASSERT_TRUE(
        cli_terminal_tabs_keys_follow(&(CliTerminalTabsPressCfg){.hit = CLI_TERMINAL_HIT_PANE, .index = 0u}));
    TEST_ASSERT_TRUE(command("toggle", NULL, 0u));
    cli_terminal_tabs_press(&(CliTerminalTabsPressCfg){.hit = CLI_TERMINAL_HIT_PANEL});
    TEST_ASSERT_TRUE(
        cli_terminal_tabs_keys_follow(&(CliTerminalTabsPressCfg){.hit = CLI_TERMINAL_HIT_PANE, .index = 0u}));
    TEST_ASSERT_TRUE(cli_terminal_tabs_checked(&(CliTerminalTabsCfg){.name = "terminal-keys"}));
    // a wheel on the second view, which shows no tab
    cli_terminal_tabs_wheel(&(CliTerminalTabsCfg){.view = 1u, .notches = 2});
}

void test_a_drag_in_a_pane_moves_the_choice_until_the_pointer_goes_up(void)
{
    copy_ready();
    TEST_ASSERT_FALSE(cli_terminal_tabs_pointer(&(CliTerminalTabsPressCfg){.row = 0u, .column = 1u}));
    cli_terminal_tabs_press(
        &(CliTerminalTabsPressCfg){.hit = CLI_TERMINAL_HIT_PANE, .index = 0u, .row = 0u, .column = 1u, .clicks = 1u});
    TEST_ASSERT_TRUE(cli_terminal_tabs_pointer(&(CliTerminalTabsPressCfg){.row = 1u, .column = 1u}));
    TEST_ASSERT_TRUE(cli_terminal_tabs_pointer(&(CliTerminalTabsPressCfg){.row = 1u, .column = 1u, .up = 1}));
    TEST_ASSERT_FALSE(cli_terminal_tabs_pointer(&(CliTerminalTabsPressCfg){.row = 1u, .column = 1u}));
    TEST_ASSERT_TRUE(cli_terminal_tabs_checked(&(CliTerminalTabsCfg){.name = "terminal-chosen"}));
    TEST_ASSERT_TRUE(command("terminal-copy", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("b\xf0\x9f\x98\x80"
                             "cd\nx",
                             s_copied);
    // a press far below the text's lines
    cli_terminal_tabs_press(
        &(CliTerminalTabsPressCfg){.hit = CLI_TERMINAL_HIT_PANE, .index = 0u, .row = 900u, .column = 3u, .clicks = 1u});
}

// ---- the place ----

void test_the_place_goes_into_the_store_once_it_rests_and_not_before_the_terminal_reads_it_back(void)
{
    opened(80u, 24u);
    cli_terminal_tabs_height(&(CliTerminalTabsCfg){.height = 300u});
    s_now += TERMINAL_PLACE_REST_MS;
    (void)cli_terminal_tabs_step();
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_terminal.place_ms);
    CliStateEntries entries = cli_state_entries_alloc(&(CliStateEntriesCfg){.folder = s_home, .owner = g_checks_owner});
    char place[256];
    TEST_ASSERT_EQUAL_STRING(
        "1 1 0 300\n1 \n", cli_state_entry_value(&(CliStateEntryCfg){
                               .entries = &entries, .key = "terminal.place", .out = place, .capacity = sizeof(place)}));
    cli_state_entries_release(&(CliStateEntriesCfg){.entries = &entries});
    // the place with no cell, or no orior's folder, stays out of the store until the end stores it
    cli_terminal_tabs_height(&(CliTerminalTabsCfg){.height = 310u});
    s_refused_size = 64u + CLI_PATH_MAX_LEN + 16u;
    s_now += TERMINAL_PLACE_REST_MS;
    (void)cli_terminal_tabs_step();
    s_refused_size = 0u;
    s_home_refused = 1;
    cli_terminal_tabs_height(&(CliTerminalTabsCfg){.height = 320u});
    s_now += TERMINAL_PLACE_REST_MS;
    (void)cli_terminal_tabs_step();
    // after the end, before a restore, the place goes nowhere
    s_home_refused = 0;
    cli_terminal_tabs_end();
    cli_terminal_tabs_height(&(CliTerminalTabsCfg){.height = 330u});
    s_now += TERMINAL_PLACE_REST_MS;
    (void)cli_terminal_tabs_step();
    entries = cli_state_entries_alloc(&(CliStateEntriesCfg){.folder = s_home, .owner = g_checks_owner});
    TEST_ASSERT_EQUAL_STRING(
        "1 1 0 320\n1 \n", cli_state_entry_value(&(CliStateEntryCfg){
                               .entries = &entries, .key = "terminal.place", .out = place, .capacity = sizeof(place)}));
    cli_state_entries_release(&(CliStateEntriesCfg){.entries = &entries});
}

void test_a_place_read_back_skips_tabs_of_no_number_a_number_past_its_room_and_a_number_twice(void)
{
    static char s_place[CLI_PATH_MAX_LEN + 256u];
    VerbaLinea line = {s_place, sizeof(s_place), 0ULL};
    mmgr_line_put(&line, "0 9 9 99999\n0 a\n70000 b\n5 c\n5 d\n99999999999 e\n7 ");
    for (unsigned int at = 0u; at < CLI_PATH_MAX_LEN; at += 1u)
    {
        mmgr_line_ch(&line, 'f');
    }
    mmgr_line_put(&line, "\n8");
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_line_finish(&line));
    place_read(s_place);
    const CliTerminalPanel panel = cli_terminal_tabs_panel();
    TEST_ASSERT_FALSE(panel.open);
    TEST_ASSERT_EQUAL_UINT(3u, panel.tabs);
    TEST_ASSERT_EQUAL_UINT(5u, s_terminal.tab[0]->number);
    TEST_ASSERT_EQUAL_STRING("c", s_terminal.tab[0]->folder);
    TEST_ASSERT_EQUAL_UINT(7u, s_terminal.tab[1]->number);
    TEST_ASSERT_EQUAL_STRING("", s_terminal.tab[1]->folder);
    TEST_ASSERT_EQUAL_UINT(8u, s_terminal.tab[2]->number);
    // places past the tabs read as the first, and as none beside; a height past its room is the first height
    TEST_ASSERT_EQUAL_INT(0, panel.displayed);
    TEST_ASSERT_EQUAL_INT(-1, panel.beside);
    TEST_ASSERT_EQUAL_UINT(TERMINAL_HEIGHT, panel.height);
    // a tab with no size shows no text and no rows
    CliTerminalView pane;
    TEST_ASSERT_TRUE(pane_of(0u, &pane));
    TEST_ASSERT_NULL(pane.key);
    TEST_ASSERT_EQUAL_UINT(0u, pane.rows);
}

void test_a_place_read_back_with_one_tab_beside_itself_shows_it_alone(void)
{
    place_read("1 1 1 0\n1 a\n");
    const CliTerminalPanel panel = cli_terminal_tabs_panel();
    TEST_ASSERT_TRUE(panel.open);
    TEST_ASSERT_EQUAL_INT(0, panel.displayed);
    TEST_ASSERT_EQUAL_INT(-1, panel.beside);
    TEST_ASSERT_EQUAL_UINT(TERMINAL_HEIGHT, panel.height);
}

void test_a_place_read_back_with_more_tabs_than_places_keeps_those_that_fit(void)
{
    static char s_place[64u + (TERMINAL_TABS_MAX + 2u) * 8u];
    VerbaLinea line = {s_place, sizeof(s_place), 0ULL};
    mmgr_line_put(&line, "0 0 0 200\n");
    for (unsigned int at = 1u; at <= (TERMINAL_TABS_MAX + 1u); at += 1u)
    {
        mmgr_line_decimal(&line, at, 1u);
        mmgr_line_put(&line, " \n");
    }
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_line_finish(&line));
    place_read(s_place);
    TEST_ASSERT_EQUAL_UINT(TERMINAL_TABS_MAX, cli_terminal_tabs_panel().tabs);
    TEST_ASSERT_EQUAL_UINT(200u, cli_terminal_tabs_panel().height);
}

void test_a_place_with_no_cell_to_read_into_reads_back_nothing(void)
{
    setting_saved("terminal.place", "1 1 0 200\n1 a\n");
    CliStateEntries entries = cli_state_entries_alloc(&(CliStateEntriesCfg){.folder = s_home, .owner = g_checks_owner});
    s_refused_size = sizeof("1 1 0 200\n1 a\n");
    cli_terminal_tabs_restore(&(CliTerminalTabsCfg){.entries = &entries, .root = s_root, .woken = woken_given});
    s_refused_size = 0u;
    cli_state_entries_release(&(CliStateEntriesCfg){.entries = &entries});
    TEST_ASSERT_EQUAL_UINT(0u, cli_terminal_tabs_panel().tabs);
}

void test_the_next_wake_is_the_earliest_of_the_places_rest_the_shells_look_and_the_outputs_rest(void)
{
    opened(80u, 24u);
    const unsigned long long wrote = s_now + 5000ULL;
    s_next = wrote + 5000ULL;
    TEST_ASSERT_TRUE(drained("x"));
    // the place rests first, then the output, then the shell
    TEST_ASSERT_EQUAL_UINT64(wrote + TERMINAL_PLACE_REST_MS, cli_terminal_tabs_next_ms());
    s_now += TERMINAL_PLACE_REST_MS;
    TEST_ASSERT_FALSE(cli_terminal_tabs_step());
    TEST_ASSERT_EQUAL_UINT64(wrote + TERMINAL_WRITE_REST_MS, cli_terminal_tabs_next_ms());
    // no shell's own wake, and then one before the output's rest
    s_next = 0ULL;
    TEST_ASSERT_EQUAL_UINT64(wrote + TERMINAL_WRITE_REST_MS, cli_terminal_tabs_next_ms());
    s_next = wrote + 900ULL;
    TEST_ASSERT_EQUAL_UINT64(wrote + 900ULL, cli_terminal_tabs_next_ms());
}

void test_the_end_closes_the_tabs_with_shells_that_run_and_leaves_none(void)
{
    opened(80u, 24u);
    TEST_ASSERT_TRUE(command("new", NULL, 0u));
    s_end_runs = 1;
    s_drains_left = 0u;
    cli_terminal_tabs_end();
    TEST_ASSERT_EQUAL_UINT(0u, cli_terminal_tabs_panel().tabs);
    TEST_ASSERT_EQUAL_UINT(0u, s_terminal.closings);
}

// ---- the cases of the tree's own shell ----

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

// the terminal ended as the window ends it
static void terminal_ended(void)
{
    cli_terminal_tabs_end();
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
        if (cli_menus_row(&(CliMenusCfg){.level = 0u, .at = at, .item = item}) && same(item->label, label))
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
           !same(cli_menu_title_text(&(CliMenusCfg){.menu = cli_menu_title_menu(&(CliMenusCfg){.at = title})}),
                 "Terminal"))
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
        TEST_ASSERT_TRUE(command(chosen.command, NULL, 0u));
    }
}

void test_the_terminal_opens_on_a_tab_whose_shell_takes_what_is_typed_and_shows_what_it_writes(void)
{
    s_real = 1;
    cli_terminal_tabs_restore(&(CliTerminalTabsCfg){.entries = NULL, .root = NULL});
    TEST_ASSERT_TRUE(command("toggle", NULL, 0u));
    cli_terminal_tabs_size(&(CliTerminalTabsCfg){.view = 0u, .columns = 80u, .rows = 24u});
    const CliTerminalPanel opened_panel = cli_terminal_tabs_panel();
    TEST_ASSERT_TRUE(opened_panel.open);
    TEST_ASSERT_TRUE(opened_panel.keys);
    TEST_ASSERT_EQUAL_UINT(1u, opened_panel.tabs);
    TEST_ASSERT_FALSE(tab_label(0u));
    TEST_ASSERT_EQUAL_STRING("1 shell", s_text);
    TEST_ASSERT_EQUAL_UINT(1u, opened_panel.views);
    CliTerminalView pane;
    TEST_ASSERT_TRUE(pane_of(0u, &pane));
    TEST_ASSERT_EQUAL_UINT(80u, pane.columns);
    TEST_ASSERT_EQUAL_UINT(24u, pane.rows);
    // the pane is a view of the tab's text, located on the xterm's rows
    TEST_ASSERT_NOT_NULL(pane.key);
    const CliViewFrame *const frame = cli_unity_frame(pane.key);
    TEST_ASSERT_NOT_NULL(frame);
    TEST_ASSERT_EQUAL_UINT64(pane.xterm_line, frame->top);
    // Control with a character goes to the shell, a plain character comes as text, and Ctrl+` goes on to the window
    TEST_ASSERT_TRUE(key("A"));
    TEST_ASSERT_FALSE(key("Ctrl+`"));
    // the keys and their echo read `tabs^_heard` or `tabs''_heard`; only the shell's output reads `tabs_heard`
#if defined(_WIN32)
    TEST_ASSERT_TRUE(typed("echo tabs^_heard"));
#else
    TEST_ASSERT_TRUE(typed("echo tabs''_heard"));
#endif
    TEST_ASSERT_TRUE(key("Enter"));
    TEST_ASSERT_TRUE(tabs_until("tabs_heard"));
    // the Space key sends nothing of itself: the space it types comes as text
    TEST_ASSERT_TRUE(typed("echo key"));
    TEST_ASSERT_TRUE(key("Space"));
    TEST_ASSERT_TRUE(typed("_alone"));
    TEST_ASSERT_TRUE(key("Enter"));
    TEST_ASSERT_TRUE(tabs_until("key_alone"));
    TEST_ASSERT_TRUE(typed("exit"));
    TEST_ASSERT_TRUE(key("Enter"));
    TEST_ASSERT_TRUE(tabs_until("[exited 0]"));
    TEST_ASSERT_TRUE(tab_label(0u));
    terminal_ended();
}

void test_the_terminal_place_is_stored_as_the_window_ends_and_read_back_as_it_starts(void)
{
    s_real = 1;
    cli_terminal_tabs_restore(&(CliTerminalTabsCfg){.entries = NULL, .root = NULL});
    TEST_ASSERT_TRUE(command("toggle", NULL, 0u));
    TEST_ASSERT_TRUE(command("new", NULL, 0u));
    TEST_ASSERT_TRUE(command("split", NULL, 0u));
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
    s_real = 1;
    char folder[CLI_PATH_MAX_LEN];
    home_path("place_folder", folder);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder));
    // the place as the window stores it: open, the first tab displayed and none beside, the height, then a tab a line
    char place[CLI_PATH_MAX_LEN + 64u];
    VerbaLinea place_line = {place, sizeof(place), 0ULL};
    mmgr_line_put(&place_line, "1 1 0 256\n1 ");
    mmgr_line_put(&place_line, folder);
    mmgr_line_ch(&place_line, '\n');
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_line_finish(&place_line));
    setting_saved("terminal.place", place);
    history_written("line_before\n", 12ULL);
    char history_path[CLI_PATH_MAX_LEN];
    home_path("terminals/1.log", history_path);
    place_restored();
    cli_terminal_tabs_size(&(CliTerminalTabsCfg){.view = 0u, .columns = 120u, .rows = 24u});
    // the history read back is in the tab's text above the xterm's rows, its one line
    CliTerminalView restored_pane;
    TEST_ASSERT_TRUE(pane_of(0u, &restored_pane));
    TEST_ASSERT_EQUAL_UINT64(1ULL, restored_pane.xterm_line);
    // the folder the files are in and the lines each retains are among the reader's settings, the defaults written
    // there as the tab stored
    CliStateEntries settings = entries_read();
    TEST_ASSERT_NOT_NULL(settings.cell);
    char setting[CLI_PATH_MAX_LEN];
    char terminals[CLI_PATH_MAX_LEN];
    home_path("terminals", terminals);
    TEST_ASSERT_EQUAL_STRING(
        terminals, cli_state_entry_value(&(CliStateEntryCfg){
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
    TEST_ASSERT_TRUE(key("Enter"));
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
    s_real = 1;
    menus_answered();
    cli_terminal_tabs_restore(&(CliTerminalTabsCfg){.entries = NULL, .root = NULL});
    TEST_ASSERT_TRUE(command("toggle", NULL, 0u));
    terminal_menu_opened();
    CliItem split;
    CliItem toggle;
    menu_row("Split Terminal", &split);
    menu_row("Toggle Terminal", &toggle);
    TEST_ASSERT_FALSE_MESSAGE(cli_menus_checked(&(CliMenusCfg){.rows = &split}),
                              "Split Terminal is off with one shell displayed");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("", toggle.checks, "Toggle Terminal is neither on nor off");
    cli_menus_close(&(CliMenusCfg){.level = 0u});
    TEST_ASSERT_TRUE(command("split", NULL, 0u));
    terminal_menu_opened();
    menu_row("Split Terminal", &split);
    TEST_ASSERT_TRUE_MESSAGE(cli_menus_checked(&(CliMenusCfg){.rows = &split}),
                             "Split Terminal is on while a shell is beside");
    cli_menus_close(&(CliMenusCfg){.level = 0u});
    terminal_ended();
}

void test_a_menu_asked_for_on_the_terminal_opens_its_items_where_it_was_asked_the_first_it_can_choose_marked(void)
{
    s_real = 1;
    menus_answered();
    cli_terminal_tabs_restore(&(CliTerminalTabsCfg){.entries = NULL, .root = NULL});
    TEST_ASSERT_TRUE(command("toggle", NULL, 0u));
    terminal_menu_asked(300, 400);
    TEST_ASSERT_EQUAL_UINT(1u, cli_menus_levels());
    TEST_ASSERT_EQUAL_INT_MESSAGE(-1, cli_menus_open_title(), "a menu asked for is under no title of the bar");
    TEST_ASSERT_EQUAL_UINT(CLI_MENU_PLACE_POINT, cli_menus_place());
    TEST_ASSERT_EQUAL_INT(300, cli_menus_x());
    TEST_ASSERT_EQUAL_INT(400, cli_menus_y());
    static const char *const labels[7] = {"Copy", "Paste", "", "Clear", "New Terminal", "Split Terminal", "Close"};
    static const char *const keys[7] = {"Ctrl+Shift+C", "Ctrl+Shift+V", "", "", "Ctrl+Shift+`", "Ctrl+Shift+5", ""};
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
    s_real = 1;
    cli_terminal_tabs_restore(&(CliTerminalTabsCfg){.entries = NULL, .root = NULL});
    TEST_ASSERT_FALSE_MESSAGE(cli_terminal_tabs_checked(&(CliTerminalTabsCfg){.name = "terminal-keys"}),
                              "a panel closed takes no keys");
    TEST_ASSERT_TRUE(command("toggle", NULL, 0u));
    TEST_ASSERT_TRUE_MESSAGE(cli_terminal_tabs_checked(&(CliTerminalTabsCfg){.name = "terminal-keys"}),
                             "the panel opened takes the keys");
    cli_terminal_tabs_press(&(CliTerminalTabsPressCfg){.hit = 0u});
    TEST_ASSERT_FALSE_MESSAGE(cli_terminal_tabs_checked(&(CliTerminalTabsCfg){.name = "terminal-keys"}),
                              "a press elsewhere takes them away");
    TEST_ASSERT_FALSE_MESSAGE(key("A"), "a key goes on to the window");
    terminal_ended();
}

void test_the_panels_next_timer_is_its_running_shells_look_and_the_wheel_stays_on_an_empty_screen(void)
{
    static CliTerminalShell s_idle;
    s_real = 1;
    cli_terminal_tabs_restore(&(CliTerminalTabsCfg){.entries = NULL, .root = NULL});
    TEST_ASSERT_TRUE(command("toggle", NULL, 0u));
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
    TEST_ASSERT_TRUE(pane_of(0u, &pane));
    const CliViewFrame *const frame = cli_unity_frame(pane.key);
    TEST_ASSERT_NOT_NULL(frame);
    TEST_ASSERT_EQUAL_UINT64(pane.xterm_line, frame->top);
    terminal_ended();
}
