// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_remote_views.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/remote/remote_views.c
//
// The far end opens, edits and saves the files of a folder of the case with the window's own views. Stand-ins take
// the link, the queue of the mode, the language servers, the problems and the wakes
#include "includes/develop/editor/view.h"
#include "includes/develop/servers/servers.h"
#include "includes/program/command_line/command_line_base.h"
#include "includes/program/plugins/plugins.h"
#include "includes/text/messages/messages.h"
#include "ui/cli/src/remote/remote_internal.h"
#include "ui/cli/src/remote/remote_mode.h"
#include "ui/cli/src/remote/remote_views.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// The calls of the parts, each a word after a space. Then the kinds of the messages into the link and to the mode
static char s_calls[1024];
static char s_sent_kinds[512];
static char s_given_kinds[256];

// `word` put after a space at the end of `log`
static void logged(char *log, unsigned long long cap, const char *word)
{
    const unsigned long long at = cellul.len(&(CatenaFinitaCfg){.src = log, .cap = cap});
    VerbaLinea line = {log, cap, at};
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, word);
    (void)mmgr_line_finish(&line);
}

static void called(const char *word)
{
    logged(s_calls, EMBED_SIZEOF(s_calls), word);
}

// the number `kind` put after a space at the end of `log`
static void kind_logged(char *log, unsigned long long cap, unsigned int kind)
{
    char text[8];
    VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
    mmgr_line_decimal(&line, kind, 1u);
    (void)mmgr_line_finish(&line);
    logged(log, cap, text);
}

// The far end's link: what each send answers, its last message and its size
static CliRemoteLink s_link;
static unsigned int s_send_answer;
static unsigned char s_sent[8192];
static unsigned long long s_sent_size;

static unsigned int link_sent_given(const CliRemoteCfg *args)
{
    TEST_ASSERT_EQUAL_UINT(CLI_REMOTE_VIEWS, args->channel);
    kind_logged(s_sent_kinds, EMBED_SIZEOF(s_sent_kinds), args->bytes[0]);
    const unsigned long long kept = (args->size < EMBED_SIZEOF(s_sent)) ? args->size : EMBED_SIZEOF(s_sent);
    memor.cpy(&(MemoriaCfg){.dst = s_sent, .src = args->bytes, .bytes = kept});
    s_sent_size = args->size;
    return s_send_answer;
}

static const CliRemoteNs s_test_link = {.sent = link_sent_given};

// What the mode answers, what another thread does before it answers, and the last message with its size
static unsigned int s_mode_answer;
static void (*s_mode_before)(void);
static unsigned char s_given[8192];
static unsigned long long s_given_size;

static unsigned int mode_sent_given(unsigned int channel, const unsigned char *bytes, unsigned long long size,
                                    VerbaLinea *err_msg)
{
    TEST_ASSERT_EQUAL_UINT(CLI_REMOTE_VIEWS, channel);
    kind_logged(s_given_kinds, EMBED_SIZEOF(s_given_kinds), bytes[0]);
    memor.cpy(&(MemoriaCfg){.dst = s_given, .src = bytes, .bytes = size});
    s_given_size = size;
    if (s_mode_before != EMBED_NULL)
    {
        s_mode_before();
    }
    if (s_mode_answer != CLI_REMOTE_QUEUED)
    {
        mmgr_line_put(err_msg, "the mode runs no more");
    }
    return s_mode_answer;
}

// What another thread does at a wake, and at a wait in place of the sleep. A wait with nothing to do fails the case
static void (*s_at_wake)(void);
static void (*s_at_wait)(void);

static void wake_all_given(const WakeCtx *args)
{
    if (s_at_wake != EMBED_NULL)
    {
        s_at_wake();
    }
    system_calls_wake_all(args);
}

static void wait_seen_given(const WakeCtx *args)
{
    (void)args;
    called("waited");
    TEST_ASSERT_NOT_NULL_MESSAGE(s_at_wait, "a wait with no other thread to end it");
    s_at_wait();
}

static const WakeNs s_test_wake = {.wake_all = wake_all_given,
                                   .wake_read = system_calls_wake_read,
                                   .wake_wait_seen = wait_seen_given,
                                   .wake_wait_for = system_calls_wake_wait_for,
                                   .wake_wait_seen_for = system_calls_wake_wait_seen_for};

// the problems of the window: whether they keep a report, the path of the last, and whether it had a report
static int s_problems_keep;
static char s_problem_path[PATH_MAX_LEN];
static int s_problem_reported;

static void problems_given(const ServerDiagnosticsCfg *args)
{
    (void)cellul.copy(
        &(CatenaFinitaCfg){.dst = s_problem_path, .src = args->path, .cap = EMBED_SIZEOF(s_problem_path)});
    s_problem_reported = (args->report != EMBED_NULL);
    *args->taken = s_problems_keep;
    if (s_problems_keep && (args->report != EMBED_NULL))
    {
        servers_report_release(&(ServersReportCfg){.report = args->report});
    }
}

static ServersSink problems_sink_given(const ServersProblemsCfg *args)
{
    (void)args;
    ServersSink sink;
    memor.set(&(MemoriaCfg){.dst = &sink, .val = 0, .bytes = EMBED_SIZEOF(sink)});
    sink.diagnostics = problems_given;
    return sink;
}

// the language of a path: c for a path that ends in .c, else none
static int language_given(const PluginsLanguagesPathCfg *args)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = PATH_MAX_LEN});
    const int c = (length > 2ULL) && (args->path[length - 2ULL] == '.') && (args->path[length - 1ULL] == 'c');
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->id_out, .src = c ? "c" : "", .cap = NAME_MAX_LEN});
    return c;
}

static const PluginsLanguagesPathNs s_test_languages = {.language_for = language_given};

// The report that a server's open gives its sink, EMBED_NULL for none. The language and the text that the server took
static const CarcerMovableEntry *s_report;
static char s_served_language[NAME_MAX_LEN];
static char s_served_text[256];

static int servers_open_given(const ServersRootCfg *args)
{
    called("open");
    (void)cellul.copy(
        &(CatenaFinitaCfg){.dst = s_served_language, .src = args->language, .cap = EMBED_SIZEOF(s_served_language)});
    *args->served = 1;
    int taken = 0;
    args->sink->diagnostics(&(ServerDiagnosticsCfg){
        .context = args->sink->context, .path = args->path, .report = s_report, .taken = &taken});
    return 1;
}

static int servers_change_given(const ServersRootCfg *args)
{
    called("change");
    const unsigned long long size = (args->size < 255ULL) ? args->size : 255ULL;
    memor.cpy(&(MemoriaCfg){.dst = s_served_text, .src = args->text, .bytes = size});
    s_served_text[size] = '\0';
    return 1;
}

static const ServersRootNs s_test_servers = {.open = servers_open_given, .change = servers_change_given};

// whether the window refuses the view of a far file, and whether its reason passes the room of the reason
static int s_view_refused;
static int s_reason_long;

static int view_file_open_given(const char *root, const char *path, unsigned int rows, unsigned int columns,
                                const Position *place, VerbaLinea *err_msg)
{
    if (s_view_refused)
    {
        mmgr_line_put(err_msg, "the window takes no view");
        for (unsigned int at = 0u; s_reason_long && (at <= ERR_MSG_MAX_LEN); at += 1u)
        {
            mmgr_line_ch(err_msg, 'r');
        }
        return -1;
    }
    return view_file_open(root, path, rows, columns, place, err_msg);
}

// the guard of the pool as the tree gives it, read before the test's guard takes its name
static const MinimumSecurityGuard *pool_guard(void)
{
    return g_platform_guard;
}

// The test's guard: the pool's, which refuses each temporary cell of `s_refused_size` bytes and each movable cell of
// `s_movable_refused` bytes. A size of 0 refuses none
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *const s_test_guard = &s_guard;
static embed_word s_refused_size;
static embed_word s_movable_refused;

static void *temporary_refused(embed_word size, const CellOwner *owner)
{
    return ((s_refused_size != 0u) && (size == s_refused_size)) ? EMBED_NULL
                                                                : pool_guard()->temporary_buf_alloc(size, owner);
}

static const CarcerMovableEntry *movable_refused(embed_word size, const CellOwner *owner)
{
    return ((s_movable_refused != 0u) && (size == s_movable_refused)) ? EMBED_NULL
                                                                      : pool_guard()->movable_buf_alloc(size, owner);
}

// whether each stand-in below reads the tree's own part, for the cases of the first suite test_ssh. A macro's own
// name in its body stays the tree's
static int s_tree_own;

// the source compiled here, with the test's link, mode, wakes, problems, languages, servers, views and guard
#define g_platform_guard s_test_guard
#define cli_remote (*(s_tree_own ? &cli_remote : &s_test_link))
#define cli_remote_mode_sent (s_tree_own ? cli_remote_mode_sent : mode_sent_given)
#define wake_internal (*(s_tree_own ? &wake_internal : &s_test_wake))
#define servers_problems_sink (s_tree_own ? servers_problems_sink : problems_sink_given)
#define plugins_languages_path (*(s_tree_own ? &plugins_languages_path : &s_test_languages))
#define servers_root (*(s_tree_own ? &servers_root : &s_test_servers))
#define view_file_open (s_tree_own ? view_file_open : view_file_open_given)
#include "includes/codecs/chacha20/chacha20.h"
#include "includes/codecs/ed25519/x25519.h"
#include "ui/cli/src/comms/link.h"
#include "ui/cli/src/remote/remote_programs.h"
#include "ui/cli/src/remote/remote_ssh.h"
#include "ui/cli/src/remote/remote_symbols.h"
#include "ui/cli/src/remote/remote_tree.h"
#include "ui/cli/src/remote/remote_views.c"
#undef g_platform_guard
#undef cli_remote
#undef cli_remote_mode_sent
#undef wake_internal
#undef servers_problems_sink
#undef plugins_languages_path
#undef servers_root
#undef view_file_open

// what a call says of why it failed
static char s_why[ERR_MSG_MAX_LEN];
static VerbaLinea s_err = {s_why, EMBED_SIZEOF(s_why), 0ULL};

static const char *why_read(void)
{
    (void)mmgr_line_finish(&s_err);
    return s_why;
}

// the far tree of the case, and the text that the last call passed on
static char s_root[PATH_MAX_LEN];
static char s_text[256];

static void text_kept(void *context, const char *bytes, unsigned long long size)
{
    TEST_ASSERT_EQUAL_PTR(s_text, context);
    memor.cpy(&(MemoriaCfg){.dst = s_text, .src = bytes, .bytes = size});
    s_text[size] = '\0';
}

// the text of `path` asked for: what the call answers
static int text_of(const char *path)
{
    s_err.at = 0ULL;
    return cli_remote_view_text(path, text_kept, s_text, &s_err);
}

// The body of `kind` for `path` with `size` bytes of `field`, which came to the near end
static void taken(unsigned int kind, const char *path, const char *field, unsigned long long size)
{
    static unsigned char bytes[2048];
    const unsigned long long path_bytes = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = 1024u}) + 1ULL;
    bytes[0] = (unsigned char)kind;
    memor.cpy(&(MemoriaCfg){.dst = &bytes[1], .src = path, .bytes = path_bytes});
    memor.cpy(&(MemoriaCfg){.dst = &bytes[1ULL + path_bytes], .src = field, .bytes = size});
    cli_remote_views_taken(bytes, 1ULL + path_bytes + size);
}

// the body of `kind` for `path`, with no field, which came to the far end on the case's link
static void far_taken(unsigned int kind, const char *path)
{
    static unsigned char bytes[2048];
    const unsigned long long path_bytes = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = 2048u}) + 1ULL;
    bytes[0] = (unsigned char)kind;
    memor.cpy(&(MemoriaCfg){.dst = &bytes[1], .src = path, .bytes = path_bytes});
    cli_remote_views_far_taken(&s_link, s_root, bytes, 1ULL + path_bytes);
}

// the last message that went to the mode, passed to the far end on the case's link
static void far_given(void)
{
    cli_remote_views_far_taken(&s_link, s_root, s_given, s_given_size);
}

// A report of two diagnostics of a server, in a movable cell of the servers. Its path comes after its messages where
// `path_last` is 1, else before them
static const CarcerMovableEntry *report_made(int path_last)
{
    unsigned char bytes[512];
    memor.set(&(MemoriaCfg){.dst = bytes, .val = 0, .bytes = EMBED_SIZEOF(bytes)});
    static const char path[] = "/far/a.c";
    const unsigned long long items_end = SERVER_REPORT_ITEM_AT(2u);
    const unsigned long long path_at = path_last ? (items_end + 6ULL) : items_end;
    const unsigned long long messages_at = path_last ? items_end : (items_end + EMBED_SIZEOF(path));
    const ServerReportHead head = {2u, path_at};
    memor.cpy(&(MemoriaCfg){.dst = bytes, .src = &head, .bytes = EMBED_SIZEOF(head)});
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        const ServerStoredDiagnostic item = {at, 0ULL, at, 1ULL, 1u, messages_at + (3ULL * at), 2ULL};
        memor.cpy(&(MemoriaCfg){.dst = &bytes[SERVER_REPORT_ITEM_AT(at)], .src = &item, .bytes = EMBED_SIZEOF(item)});
        memor.cpy(
            &(MemoriaCfg){.dst = &bytes[messages_at + (3ULL * at)], .src = (at == 0u) ? "m0" : "m1", .bytes = 2u});
    }
    memor.cpy(&(MemoriaCfg){.dst = &bytes[path_at], .src = path, .bytes = EMBED_SIZEOF(path)});
    const unsigned long long size = path_last ? (path_at + EMBED_SIZEOF(path)) : (messages_at + 6ULL);
    const CarcerMovableEntry *const report = pool_guard()->movable_buf_alloc(size, g_servers_owner);
    TEST_ASSERT_NOT_NULL(report);
    (void)pool_guard()->movable_buf_write(
        &(CarcerMovableCfg){.cell = report, .offset = 0ULL, .src = bytes, .bytes = size});
    return report;
}

static void remote_views_set_up(void)
{
    s_tree_own = 0;
    cli_unity_begun();
    s_guard = *pool_guard();
    s_guard.temporary_buf_alloc = temporary_refused;
    s_guard.movable_buf_alloc = movable_refused;
    s_refused_size = 0u;
    s_movable_refused = 0u;
    s_calls[0] = '\0';
    s_sent_kinds[0] = '\0';
    s_given_kinds[0] = '\0';
    s_send_answer = CLI_REMOTE_QUEUED;
    s_sent_size = 0ULL;
    s_mode_answer = CLI_REMOTE_QUEUED;
    s_mode_before = EMBED_NULL;
    s_given_size = 0ULL;
    s_at_wake = EMBED_NULL;
    s_at_wait = EMBED_NULL;
    s_problems_keep = 0;
    s_problem_path[0] = '\0';
    s_problem_reported = 0;
    s_report = EMBED_NULL;
    s_served_language[0] = '\0';
    s_served_text[0] = '\0';
    s_view_refused = 0;
    s_reason_long = 0;
    s_text[0] = '\0';
    s_err.at = 0ULL;
    s_why[0] = '\0';
    cli_unity_folder("remote_views", s_root);
    cli_unity_file(s_root, "a.c", "int a;\n");
    cli_unity_file(s_root, "b.txt", "plain\n");
}

static void remote_views_tear_down(void)
{
    for (unsigned int at = 0u; at < CLI_REMOTE_VIEWS_MAX; at += 1u)
    {
        if (EMBED_ATOMIC_LOAD(&s_views.waits[at].state) != VIEW_NONE)
        {
            views_wait_freed(&s_views.waits[at]);
        }
    }
    EMBED_ATOMIC_STORE(&s_views.changed, 0u);
    EMBED_ATOMIC_STORE(&s_views.refusal_state, VIEW_REFUSAL_NONE);
    views_far_moved();
    for (unsigned int at = 0u; at < s_far.count; at += 1u)
    {
        (void)pool_guard()->movable_buf_release(s_far.queued[at].message, g_remote_owner);
    }
    s_far.count = 0u;
    while (editor_view_count() > 0u)
    {
        view_file_close(&(ViewAtCfg){.at = 0u});
    }
    if (s_report != EMBED_NULL)
    {
        servers_report_release(&(ServersReportCfg){.report = s_report});
    }
    cli_unity_pool_emptied();
}

// ---- the near end ----

void test_a_text_asked_for_sends_an_open_and_waits(void)
{
    TEST_ASSERT_EQUAL_INT(CLI_REMOTE_VIEW_WAITS, text_of("a.c"));
    TEST_ASSERT_EQUAL_STRING(" 1", s_given_kinds);
    TEST_ASSERT_EQUAL_UINT64(5ULL, s_given_size);
    TEST_ASSERT_EQUAL_STRING("a.c", (const char *)&s_given[1]);
    TEST_ASSERT_EQUAL_INT(CLI_REMOTE_VIEW_WAITS, text_of("a.c"));
    TEST_ASSERT_EQUAL_STRING(" 1", s_given_kinds);
}

void test_a_text_that_came_passes_to_the_caller_once(void)
{
    (void)text_of("b.c");
    (void)text_of("a.c");
    taken(VIEWS_TEXT, "a.c", "hello", 5ULL);
    TEST_ASSERT_TRUE(cli_remote_views_changed());
    TEST_ASSERT_FALSE(cli_remote_views_changed());
    TEST_ASSERT_EQUAL_INT(CLI_REMOTE_VIEW_CAME, text_of("a.c"));
    TEST_ASSERT_EQUAL_STRING("hello", s_text);
    TEST_ASSERT_EQUAL_UINT(VIEW_NONE, EMBED_ATOMIC_LOAD(&s_views.waits[1].state));
}

void test_a_refusal_that_came_passes_its_reason_to_the_caller(void)
{
    (void)text_of("a.c");
    taken(VIEWS_REFUSED, "a.c", "no such file", 12ULL);
    TEST_ASSERT_EQUAL_INT(CLI_REMOTE_VIEW_REFUSED, text_of("a.c"));
    TEST_ASSERT_EQUAL_STRING("no such file", why_read());
}

void test_a_text_with_no_cell_to_hold_it_comes_as_a_refusal(void)
{
    (void)text_of("a.c");
    s_movable_refused = 6u;
    taken(VIEWS_TEXT, "a.c", "hello", 5ULL);
    TEST_ASSERT_EQUAL_INT(CLI_REMOTE_VIEW_REFUSED, text_of("a.c"));
    TEST_ASSERT_EQUAL_STRING(command_line_message("remote-views.no-memory"), why_read());
}

void test_a_text_with_no_cell_for_its_copy_says_so(void)
{
    (void)text_of("a.c");
    taken(VIEWS_TEXT, "a.c", "hello", 5ULL);
    s_refused_size = 6u;
    TEST_ASSERT_EQUAL_INT(CLI_REMOTE_VIEW_REFUSED, text_of("a.c"));
    TEST_ASSERT_EQUAL_STRING(command_line_message("remote-views.not-enough-memory-text"), why_read());
    TEST_ASSERT_EQUAL_UINT(VIEW_NONE, EMBED_ATOMIC_LOAD(&s_views.waits[0].state));
}

void test_a_text_past_the_waits_that_the_near_end_holds_is_refused(void)
{
    for (unsigned int at = 0u; at < CLI_REMOTE_VIEWS_MAX; at += 1u)
    {
        EMBED_ATOMIC_STORE(&s_views.waits[at].state, VIEW_TAKING);
    }
    TEST_ASSERT_EQUAL_INT(CLI_REMOTE_VIEW_REFUSED, text_of("a.c"));
    TEST_ASSERT_EQUAL_STRING(command_line_message("remote-views.window-waits-too-many"), why_read());
}

void test_an_open_that_the_mode_refuses_or_that_finds_no_cell_is_refused(void)
{
    s_mode_answer = CLI_REMOTE_REFUSED;
    TEST_ASSERT_EQUAL_INT(CLI_REMOTE_VIEW_REFUSED, text_of("a.c"));
    TEST_ASSERT_EQUAL_STRING(command_line_message("remote-views.link-remote-host-cannot"), why_read());
    TEST_ASSERT_EQUAL_UINT(VIEW_NONE, EMBED_ATOMIC_LOAD(&s_views.waits[0].state));
    s_mode_answer = CLI_REMOTE_QUEUED;
    // the open of a.c, its kind, its path and its 0, with the byte that the cell keeps after them
    s_refused_size = 6u;
    TEST_ASSERT_EQUAL_INT(CLI_REMOTE_VIEW_REFUSED, text_of("a.c"));
}

void test_a_text_that_the_mode_fills_now_still_waits(void)
{
    (void)text_of("a.c");
    EMBED_ATOMIC_STORE(&s_views.waits[0].state, VIEW_FILLING);
    TEST_ASSERT_EQUAL_INT(CLI_REMOTE_VIEW_WAITS, text_of("a.c"));
    TEST_ASSERT_EQUAL_STRING(" 1", s_given_kinds);
}

void test_a_text_that_another_caller_names_waits_on_that_caller(void)
{
    EMBED_ATOMIC_STORE(&s_views.waits[0].state, VIEW_NAMING);
    TEST_ASSERT_EQUAL_INT(CLI_REMOTE_VIEW_WAITS, text_of("a.c"));
    TEST_ASSERT_EQUAL_STRING("", s_given_kinds);
}

// Another caller names the lower wait 0 as this call names its own. Then it holds the path `s_lower_path` once the
// call sleeps
static const char *s_lower_path;

static void lower_naming(void)
{
    s_at_wake = EMBED_NULL;
    EMBED_ATOMIC_STORE(&s_views.waits[0].state, VIEW_NAMING);
}

static void lower_named(void)
{
    (void)cellul.copy(&(CatenaFinitaCfg){
        .dst = s_views.waits[0].path, .src = s_lower_path, .cap = EMBED_SIZEOF(s_views.waits[0].path)});
    EMBED_ATOMIC_STORE(&s_views.waits[0].state, VIEW_ASKED);
}

void test_a_lower_caller_that_names_the_same_path_keeps_it(void)
{
    // a wait that another caller takes, which sends this call to the next
    EMBED_ATOMIC_STORE(&s_views.waits[0].state, VIEW_TAKING);
    s_at_wake = lower_naming;
    s_at_wait = lower_named;
    s_lower_path = "a.c";
    TEST_ASSERT_EQUAL_INT(CLI_REMOTE_VIEW_WAITS, text_of("a.c"));
    TEST_ASSERT_EQUAL_STRING(" waited", s_calls);
    TEST_ASSERT_EQUAL_STRING("", s_given_kinds);
    TEST_ASSERT_EQUAL_UINT(VIEW_NONE, EMBED_ATOMIC_LOAD(&s_views.waits[1].state));
}

void test_a_lower_caller_that_names_another_path_leaves_the_open_to_the_call(void)
{
    EMBED_ATOMIC_STORE(&s_views.waits[0].state, VIEW_TAKING);
    s_at_wake = lower_naming;
    s_at_wait = lower_named;
    s_lower_path = "b.c";
    TEST_ASSERT_EQUAL_INT(CLI_REMOTE_VIEW_WAITS, text_of("a.c"));
    TEST_ASSERT_EQUAL_STRING(" 1", s_given_kinds);
}

// the mode's thread takes the call's wait 1 as its text comes, before the call takes the wait back
static void own_filled(void)
{
    s_mode_before = EMBED_NULL;
    lower_named();
    EMBED_ATOMIC_STORE(&s_views.waits[1].state, VIEW_FILLING);
}

void test_a_wait_that_the_text_took_first_stays_with_the_text(void)
{
    EMBED_ATOMIC_STORE(&s_views.waits[0].state, VIEW_TAKING);
    s_at_wake = lower_naming;
    s_at_wait = own_filled;
    s_lower_path = "a.c";
    TEST_ASSERT_EQUAL_INT(CLI_REMOTE_VIEW_WAITS, text_of("a.c"));
    TEST_ASSERT_EQUAL_UINT(VIEW_FILLING, EMBED_ATOMIC_LOAD(&s_views.waits[1].state));
}

// the mode's thread fills the call's wait 0 as the refused open comes back, or a new ask takes its place
static void filled_first(void)
{
    s_mode_before = EMBED_NULL;
    EMBED_ATOMIC_STORE(&s_views.waits[0].state, VIEW_FILLING);
}

static void path_taken_first(void)
{
    s_mode_before = EMBED_NULL;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_views.waits[0].path, .src = "z.c", .cap = PATH_MAX_LEN});
}

void test_a_refused_open_whose_wait_moved_on_leaves_it_where_it_is(void)
{
    s_mode_answer = CLI_REMOTE_REFUSED;
    s_mode_before = filled_first;
    TEST_ASSERT_EQUAL_INT(CLI_REMOTE_VIEW_WAITS, text_of("a.c"));
    TEST_ASSERT_EQUAL_UINT(VIEW_FILLING, EMBED_ATOMIC_LOAD(&s_views.waits[0].state));
    views_wait_freed(&s_views.waits[0]);
    s_mode_before = path_taken_first;
    TEST_ASSERT_EQUAL_INT(CLI_REMOTE_VIEW_WAITS, text_of("a.c"));
    TEST_ASSERT_EQUAL_UINT(VIEW_ASKED, EMBED_ATOMIC_LOAD(&s_views.waits[0].state));
}

void test_an_input_goes_to_the_far_end_for_a_files_view_alone(void)
{
    const ViewInput typed = {.type = VIEW_REPLACE, .name = "x", .text = "yz", .length = 2ULL};
    cli_remote_view_input("terminal:1", &typed);
    TEST_ASSERT_EQUAL_STRING("", s_given_kinds);
    cli_remote_view_input(VIEW_KEY_HEAD "a.c", &typed);
    TEST_ASSERT_EQUAL_STRING(" 3", s_given_kinds);
    // the kind, the path and its 0, seventeen numbers, the name and its 0, and the text
    TEST_ASSERT_EQUAL_UINT64(1ULL + 4ULL + (VIEWS_NUMBERS * 8ULL) + 2ULL + 2ULL, s_given_size);
    const ViewInput bare = {.type = VIEW_SIZE, .rows = 3u};
    cli_remote_view_input(VIEW_KEY_HEAD "a.c", &bare);
    TEST_ASSERT_EQUAL_UINT64(1ULL + 4ULL + (VIEWS_NUMBERS * 8ULL) + 1ULL, s_given_size);
    s_refused_size = (VIEWS_NUMBERS * 8u) + 1u;
    cli_remote_view_input(VIEW_KEY_HEAD "a.c", &bare);
    TEST_ASSERT_EQUAL_STRING(" 3 3", s_given_kinds);
}

void test_a_save_goes_to_the_far_end_for_a_files_view_alone(void)
{
    TEST_ASSERT_TRUE(cli_remote_view_save(VIEW_KEY_HEAD "a.c", &s_err));
    TEST_ASSERT_EQUAL_STRING(" 4", s_given_kinds);
    TEST_ASSERT_FALSE(cli_remote_view_save("terminal:1", &s_err));
    TEST_ASSERT_EQUAL_STRING(command_line_message("remote-views.link-remote-host-cannot-2"), why_read());
    s_mode_answer = CLI_REMOTE_REFUSED;
    s_err.at = 0ULL;
    TEST_ASSERT_FALSE(cli_remote_view_save(VIEW_KEY_HEAD "a.c", &s_err));
    TEST_ASSERT_EQUAL_STRING(command_line_message("remote-views.link-remote-host-cannot-2"), why_read());
}

void test_a_refused_save_leaves_its_reason_for_one_read(void)
{
    char why[ERR_MSG_MAX_LEN];
    TEST_ASSERT_FALSE(cli_remote_views_refused(why));
    taken(VIEWS_REFUSED, "b.c", "first", 5ULL);
    taken(VIEWS_REFUSED, "b.c", "denied", 6ULL);
    TEST_ASSERT_TRUE(cli_remote_views_refused(why));
    TEST_ASSERT_EQUAL_STRING("b.c: denied", why);
    TEST_ASSERT_FALSE(cli_remote_views_refused(why));
}

// a caller reads the reason out while the mode's thread waits to write the next
static void reason_read(void)
{
    char why[ERR_MSG_MAX_LEN];
    s_at_wait = EMBED_NULL;
    EMBED_ATOMIC_STORE(&s_views.refusal_state, VIEW_REFUSAL_THERE);
    TEST_ASSERT_TRUE(cli_remote_views_refused(why));
}

void test_a_refused_save_waits_while_a_caller_reads_the_last_reason(void)
{
    EMBED_ATOMIC_STORE(&s_views.refusal_state, VIEW_REFUSAL_READING);
    s_at_wait = reason_read;
    taken(VIEWS_REFUSED, "b.c", "denied", 6ULL);
    TEST_ASSERT_EQUAL_STRING(" waited", s_calls);
    TEST_ASSERT_EQUAL_UINT(VIEW_REFUSAL_THERE, EMBED_ATOMIC_LOAD(&s_views.refusal_state));
}

void test_a_body_too_short_or_of_another_kind_changes_no_wait(void)
{
    static const unsigned char one[1] = {VIEWS_TEXT};
    cli_remote_views_taken(one, 1ULL);
    // a path with no 0 before the end of the body
    static const unsigned char open_path[4] = {VIEWS_TEXT, 'a', '.', 'c'};
    cli_remote_views_taken(open_path, EMBED_SIZEOF(open_path));
    TEST_ASSERT_FALSE(cli_remote_views_changed());
    (void)text_of("a.c");
    taken(VIEWS_SAVED, "a.c", "", 0ULL);
    taken(VIEWS_TEXT, "z.c", "hello", 5ULL);
    TEST_ASSERT_TRUE(cli_remote_views_changed());
    TEST_ASSERT_EQUAL_UINT(VIEW_ASKED, EMBED_ATOMIC_LOAD(&s_views.waits[0].state));
}

void test_a_far_report_goes_to_the_problems_of_the_window(void)
{
    taken(VIEWS_DIAGNOSTICS, "a.c", "", 0ULL);
    TEST_ASSERT_EQUAL_STRING("a.c", s_problem_path);
    TEST_ASSERT_FALSE(s_problem_reported);
    taken(VIEWS_DIAGNOSTICS, "a.c", "report", 6ULL);
    TEST_ASSERT_TRUE(s_problem_reported);
    s_problems_keep = 1;
    taken(VIEWS_DIAGNOSTICS, "a.c", "report", 6ULL);
    TEST_ASSERT_TRUE(s_problem_reported);
    s_movable_refused = 6u;
    taken(VIEWS_DIAGNOSTICS, "a.c", "report", 6ULL);
    TEST_ASSERT_FALSE(s_problem_reported);
}

void test_the_end_of_the_mode_lets_go_of_each_wait_that_no_caller_holds(void)
{
    (void)text_of("a.c");
    (void)text_of("b.c");
    (void)text_of("c.c");
    taken(VIEWS_TEXT, "b.c", "hello", 5ULL);
    taken(VIEWS_REFUSED, "c.c", "no", 2ULL);
    EMBED_ATOMIC_STORE(&s_views.waits[3].state, VIEW_TAKING);
    cli_remote_views_ended();
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        TEST_ASSERT_EQUAL_UINT(VIEW_NONE, EMBED_ATOMIC_LOAD(&s_views.waits[at].state));
    }
    TEST_ASSERT_EQUAL_UINT(VIEW_TAKING, EMBED_ATOMIC_LOAD(&s_views.waits[3].state));
    TEST_ASSERT_FALSE(cli_remote_views_changed());
}

// ---- the far end ----

void test_a_far_open_sends_the_text_and_opens_the_view_in_its_server(void)
{
    s_report = report_made(1);
    far_taken(VIEWS_OPEN, "a.c");
    TEST_ASSERT_EQUAL_STRING(" 2", s_sent_kinds);
    TEST_ASSERT_EQUAL_MEMORY("int a;\n", &s_sent[5], 7u);
    TEST_ASSERT_EQUAL_STRING(" open", s_calls);
    TEST_ASSERT_EQUAL_STRING("c", s_served_language);
    // the server's report waits for the step, which sends it with the bytes of its cell
    cli_remote_views_far_step();
    TEST_ASSERT_EQUAL_STRING(" 2 7", s_sent_kinds);
    TEST_ASSERT_EQUAL_UINT(VIEWS_DIAGNOSTICS, s_sent[0]);
}

void test_a_far_report_holds_the_bytes_of_its_cell_wherever_its_path_lies(void)
{
    for (int path_last = 0; path_last < 2; path_last += 1)
    {
        s_report = report_made(path_last);
        // either way the last byte is 15 past the diagnostics: the path's 9 and the messages' 6
        TEST_ASSERT_EQUAL_UINT64(SERVER_REPORT_ITEM_AT(2u) + 15ULL, views_report_size(s_report));
        servers_report_release(&(ServersReportCfg){.report = s_report});
        s_report = EMBED_NULL;
    }
}

void test_a_far_open_with_no_report_and_no_language_sends_the_text_alone(void)
{
    far_taken(VIEWS_OPEN, "a.c");
    cli_remote_views_far_step();
    TEST_ASSERT_EQUAL_STRING(" 2 7", s_sent_kinds);
    // the report's message holds the path alone
    TEST_ASSERT_EQUAL_UINT64(
        1ULL + cellul.len(&(CatenaFinitaCfg){.src = (const char *)&s_sent[1], .cap = 1024u}) + 1ULL, s_sent_size);
    s_calls[0] = '\0';
    far_taken(VIEWS_OPEN, "b.txt");
    TEST_ASSERT_EQUAL_STRING("", s_calls);
}

void test_a_far_open_that_fails_sends_a_refusal(void)
{
    far_taken(VIEWS_OPEN, "none.c");
    TEST_ASSERT_EQUAL_STRING(" 6", s_sent_kinds);
    s_view_refused = 1;
    far_taken(VIEWS_OPEN, "a.c");
    TEST_ASSERT_EQUAL_STRING(" 6 6", s_sent_kinds);
    TEST_ASSERT_EQUAL_UINT(0u, editor_view_count());
    // a reason past its room goes as a refusal with no reason
    s_reason_long = 1;
    far_taken(VIEWS_OPEN, "a.c");
    TEST_ASSERT_EQUAL_STRING(" 6 6 6", s_sent_kinds);
    TEST_ASSERT_EQUAL_UINT64(1ULL + 4ULL, s_sent_size);
}

void test_a_far_path_outside_the_tree_or_past_its_room_is_refused(void)
{
    far_taken(VIEWS_OPEN, "../a.c");
    TEST_ASSERT_EQUAL_STRING(" 6", s_sent_kinds);
    static char long_path[PATH_MAX_LEN + 2u];
    memor.set(&(MemoriaCfg){.dst = long_path, .val = 'p', .bytes = PATH_MAX_LEN + 1u});
    long_path[PATH_MAX_LEN + 1u] = '\0';
    far_taken(VIEWS_OPEN, long_path);
    TEST_ASSERT_EQUAL_STRING(" 6 6", s_sent_kinds);
}

void test_a_far_body_too_short_or_with_no_tree_is_dropped(void)
{
    static const unsigned char one[1] = {VIEWS_OPEN};
    cli_remote_views_far_taken(&s_link, s_root, one, 1ULL);
    static const unsigned char open_path[4] = {VIEWS_OPEN, 'a', '.', 'c'};
    cli_remote_views_far_taken(&s_link, s_root, open_path, EMBED_SIZEOF(open_path));
    static const unsigned char whole[5] = {VIEWS_OPEN, 'a', '.', 'c', 0u};
    cli_remote_views_far_taken(&s_link, EMBED_NULL, whole, EMBED_SIZEOF(whole));
    // a kind that the far end does not take
    far_taken(VIEWS_SAVED, "a.c");
    TEST_ASSERT_EQUAL_STRING("", s_sent_kinds);
}

void test_a_refusal_with_no_link_or_no_cell_goes_nowhere(void)
{
    static const unsigned char outside[8] = {VIEWS_OPEN, '.', '.', '/', 'a', '.', 'c', 0u};
    cli_remote_views_far_taken(EMBED_NULL, s_root, outside, EMBED_SIZEOF(outside));
    TEST_ASSERT_EQUAL_STRING("", s_sent_kinds);
    // the open of a file that the disk lacks, whose refusal finds no cell
    s_refused_size = 1u + 7u +
                     cellul.len(&(CatenaFinitaCfg){.src = command_line_message("remote-views.far-file-could-not"),
                                                   .cap = ERR_MSG_MAX_LEN}) +
                     1u;
    far_taken(VIEWS_OPEN, "none.c");
    TEST_ASSERT_EQUAL_STRING("", s_sent_kinds);
}

void test_a_far_input_edits_the_view_and_gives_its_server_the_new_text(void)
{
    far_taken(VIEWS_OPEN, "a.c");
    const ViewInput typed = {
        .type = VIEW_REPLACE, .text = "x", .length = 1ULL, .from = {0ULL, 0ULL}, .to = {0ULL, 0ULL}};
    cli_remote_view_input(VIEW_KEY_HEAD "a.c", &typed);
    s_calls[0] = '\0';
    far_given();
    TEST_ASSERT_EQUAL_STRING(" change", s_calls);
    TEST_ASSERT_EQUAL_STRING("xint a;\n", s_served_text);
    // an input that changes no text
    const ViewInput named = {.type = VIEW_SIZE, .name = "n", .rows = 10u, .columns = 40u};
    cli_remote_view_input(VIEW_KEY_HEAD "a.c", &named);
    far_given();
    TEST_ASSERT_EQUAL_STRING(" change", s_calls);
}

void test_a_far_input_that_breaks_its_fields_is_dropped(void)
{
    far_taken(VIEWS_OPEN, "a.c");
    const ViewInput typed = {.type = VIEW_REPLACE, .text = "x", .length = 1ULL};
    cli_remote_view_input(VIEW_KEY_HEAD "a.c", &typed);
    // the fields cut short of their numbers, and then a count of text past the body
    const unsigned long long whole = s_given_size;
    s_given_size = 1ULL + 4ULL + 8ULL;
    s_calls[0] = '\0';
    far_given();
    s_given_size = whole;
    remote_number_put(&s_given[5ULL + (16ULL * 8ULL)], 99ULL, 8u);
    far_given();
    TEST_ASSERT_EQUAL_STRING("", s_calls);
}

void test_a_far_save_writes_the_file_and_says_so(void)
{
    far_taken(VIEWS_OPEN, "a.c");
    const ViewInput typed = {.type = VIEW_REPLACE, .text = "x", .length = 1ULL};
    cli_remote_view_input(VIEW_KEY_HEAD "a.c", &typed);
    far_given();
    TEST_ASSERT_TRUE(cli_remote_view_save(VIEW_KEY_HEAD "a.c", &s_err));
    far_given();
    TEST_ASSERT_EQUAL_STRING(" 2 5", s_sent_kinds);
    char full[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "a.c", .joined = full);
    char text[32];
    unsigned long long size = 0ULL;
    TEST_ASSERT_TRUE(platform_file_read(full, text, EMBED_SIZEOF(text) - 1u, &size));
    text[size] = '\0';
    TEST_ASSERT_EQUAL_STRING("xint a;\n", text);
}

void test_a_far_save_of_no_view_sends_a_refusal(void)
{
    far_taken(VIEWS_SAVE, "b.txt");
    TEST_ASSERT_EQUAL_STRING(" 6", s_sent_kinds);
}

// ---- the far reports ----

// `count` reports of `size` bytes queued for `link`
static void reports_queued(CliRemoteLink *link, unsigned int count, unsigned long long size)
{
    static const unsigned char bytes[64] = {VIEWS_DIAGNOSTICS, 'a', 0u};
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        cli_remote_far_queued(link, CLI_REMOTE_VIEWS, bytes, size);
    }
}

void test_the_far_step_sends_the_reports_until_the_link_is_busy(void)
{
    reports_queued(&s_link, 3u, 3ULL);
    s_send_answer = CLI_REMOTE_BUSY;
    cli_remote_views_far_step();
    TEST_ASSERT_EQUAL_STRING(" 7", s_sent_kinds);
    TEST_ASSERT_EQUAL_UINT(3u, s_far.count);
    s_send_answer = CLI_REMOTE_QUEUED;
    cli_remote_views_far_step();
    TEST_ASSERT_EQUAL_STRING(" 7 7 7 7", s_sent_kinds);
    TEST_ASSERT_EQUAL_UINT(0u, s_far.count);
}

void test_the_far_step_drops_a_report_with_no_link_or_no_cell(void)
{
    static CliRemoteLink other;
    reports_queued(&s_link, 1u, 3ULL);
    reports_queued(&other, 1u, 4ULL);
    cli_remote_views_far_ended(&s_link);
    s_refused_size = 4u;
    cli_remote_views_far_step();
    TEST_ASSERT_EQUAL_STRING("", s_sent_kinds);
    TEST_ASSERT_EQUAL_UINT(0u, s_far.count);
}

void test_the_far_list_drops_the_reports_past_its_room(void)
{
    reports_queued(&s_link, VIEWS_QUEUED_MAX + 2u, 3ULL);
    views_far_moved();
    TEST_ASSERT_EQUAL_UINT(VIEWS_QUEUED_MAX, s_far.count);
}

void test_a_far_report_with_no_cell_goes_nowhere(void)
{
    s_movable_refused = EMBED_SIZEOF(RemoteViewFarHead) + 3u;
    reports_queued(&s_link, 1u, 3ULL);
    views_far_moved();
    TEST_ASSERT_EQUAL_UINT(0u, s_far.count);
    s_movable_refused = 0u;
    s_report = report_made(1);
    // the message of a report of a.c, whose cell the far step cannot take
    s_refused_size =
        1u + cellul.len(&(CatenaFinitaCfg){.src = s_root, .cap = PATH_MAX_LEN}) + 5u + views_report_size(s_report);
    far_taken(VIEWS_OPEN, "a.c");
    views_far_moved();
    TEST_ASSERT_EQUAL_UINT(0u, s_far.count);
}

// the far host's loop pops the ring as the server waits for room
static void ring_popped(void)
{
    s_at_wait = EMBED_NULL;
    views_far_moved();
}

void test_a_far_report_waits_for_room_on_the_ring(void)
{
    reports_queued(&s_link, 1u << VIEWS_FAR_SHIFT, 3ULL);
    s_at_wait = ring_popped;
    reports_queued(&s_link, 1u, 3ULL);
    TEST_ASSERT_EQUAL_STRING(" waited", s_calls);
}

// ---- the cases of the first suite test_ssh ----

static void ssh_set_up(void)
{
    s_tree_own = 1;
    cli_unity_begun();
}

static void ssh_tear_down(void)
{
}

// The far host of the live cases, `user@host`, from ORIOR_REMOTE_TEST_HOST: its user into `user` and its host into
// `host`, each sized for 256. 1, or 0 where the variable names none
static int far_host_named(char *user, char *host)
{
    char named[512];
    if (platform_environment("ORIOR_REMOTE_TEST_HOST", named, EMBED_SIZEOF(named)) == 0ULL)
    {
        return 0;
    }
    const char *const at = cellul.chr(&(CatenaFinitaCfg){.src = named, .cap = EMBED_SIZEOF(named), .byte = '@'});
    TEST_ASSERT_NOT_NULL_MESSAGE(at, "ORIOR_REMOTE_TEST_HOST names user@host");
    // the user lies before the @, within the name
    const unsigned long long user_size = (unsigned long long)(at - named);
    memor.cpy(&(MemoriaCfg){.dst = user, .src = named, .bytes = user_size});
    user[user_size] = '\0';
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = host, .src = at + 1, .cap = 256u});
    return 1;
}

// the output of `spawned` read to its end into `out`, sized for `capacity`, ended by a 0: its count
static unsigned long long output_read(PlatformProgram *spawned, char *out, unsigned long long capacity)
{
    unsigned long long size = 0ULL;
    for (;;)
    {
        const unsigned long long got =
            EMBED_CALL(capacity_pipe_handle_internal.spawn_read, CapacityPipeHandleCtx, .pipe_handle = spawned->out,
                       .piece = &out[size], .capacity = capacity - 1u - size);
        if (got == 0ULL)
        {
            break;
        }
        size += got;
    }
    out[size] = '\0';
    return size;
}

// What a shell line run on the far host wrote, into `out`, sized for `capacity`, with its exit code
static long long far_line_run(const char *line, char *out, unsigned long long capacity)
{
    const char *const shell[4] = {"sh", "-c", line, EMBED_NULL};
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const PlatformStart start = {.words = shell, .err_msg = &err_msg};
    PlatformProgram spawned;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_remote_program_started, CliRemoteProgramsCfg, .start = &start, .program = &spawned,
                                .err_msg = &err_msg));
    (void)output_read(&spawned, out, capacity);
    const long long code = EMBED_CALL(cli_remote_program_waited, CliRemoteProgramsCfg, .program_read = &spawned);
    EMBED_CALL(cli_remote_program_closed, CliRemoteProgramsCfg, .program = &spawned);
    return code;
}

// the text of a far file copied into the buffer that `context` names, with a 0 after it
static void far_text_copied(void *context, const char *bytes, unsigned long long size)
{
    char *const out = context;
    const unsigned long long retained = (size < 255ULL) ? size : 255ULL;
    memor.cpy(&(MemoriaCfg){.dst = out, .src = bytes, .bytes = retained});
    out[retained] = '\0';
}

void test_in_the_remote_mode_a_far_file_opens_here_and_each_keystroke_and_the_save_edit_it_there(void)
{
    char user[256];
    char host[256];
    char imp[PATH_MAX_LEN];
    char tree[PATH_MAX_LEN];
    if (!far_host_named(user, host) ||
        (platform_environment("ORIOR_REMOTE_TEST_IMP", imp, EMBED_SIZEOF(imp)) == 0ULL) ||
        (platform_environment("ORIOR_REMOTE_TEST_TREE", tree, EMBED_SIZEOF(tree)) == 0ULL))
    {
        TEST_IGNORE_MESSAGE(
            "ORIOR_REMOTE_TEST_HOST, ORIOR_REMOTE_TEST_IMP and ORIOR_REMOTE_TEST_TREE name no far tree");
    }
    char command[(PATH_MAX_LEN * 2u) + 32u];
    VerbaLinea line = {command, EMBED_SIZEOF(command), 0ULL};
    mmgr_line_put(&line, imp);
    mmgr_line_put(&line, " sessions remote-serve ");
    mmgr_line_put(&line, tree);
    (void)mmgr_line_finish(&line);
    char why[512];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(cli_remote_mode_begun, CliRemoteModeCfg, .host = host, .user = user,
                                        .command = command, .err_msg = &err_msg),
                             why);
    // a file of the far tree that the case makes, and takes away at its end
    char shell_line[PATH_MAX_LEN + 96u];
    VerbaLinea made = {shell_line, EMBED_SIZEOF(shell_line), 0ULL};
    mmgr_line_put(&made, "printf 'one\\n' > ");
    mmgr_line_put(&made, tree);
    mmgr_line_put(&made, "/remote_views_case.txt");
    (void)mmgr_line_finish(&made);
    static char s_out[4096];
    TEST_ASSERT_EQUAL_INT64(0LL, far_line_run(shell_line, s_out, EMBED_SIZEOF(s_out)));
    // the far file's text comes to the near end
    char text[256];
    text[0] = '\0';
    int answer = CLI_REMOTE_VIEW_WAITS;
    for (unsigned int wait = 0u; (answer == CLI_REMOTE_VIEW_WAITS) && (wait < 400u); wait += 1u)
    {
        err_msg.at = 0ULL;
        answer = cli_remote_view_text("remote_views_case.txt", far_text_copied, text, &err_msg);
        if (answer == CLI_REMOTE_VIEW_WAITS)
        {
            EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 25u);
        }
    }
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_EQUAL_INT_MESSAGE(CLI_REMOTE_VIEW_CAME, answer, why);
    TEST_ASSERT_EQUAL_STRING("one\n", text);
    // a keystroke goes to the far view, and the save writes the far file
    const ViewInput typed = {.type = VIEW_TEXT, .text = "x", .length = 1ULL};
    cli_remote_view_input(VIEW_KEY_HEAD "remote_views_case.txt", &typed);
    err_msg.at = 0ULL;
    TEST_ASSERT_TRUE(cli_remote_view_save(VIEW_KEY_HEAD "remote_views_case.txt", &err_msg));
    VerbaLinea read = {shell_line, EMBED_SIZEOF(shell_line), 0ULL};
    mmgr_line_put(&read, "cat ");
    mmgr_line_put(&read, tree);
    mmgr_line_put(&read, "/remote_views_case.txt");
    (void)mmgr_line_finish(&read);
    int edited = 0;
    for (unsigned int wait = 0u; !edited && (wait < 100u); wait += 1u)
    {
        (void)far_line_run(shell_line, s_out, EMBED_SIZEOF(s_out));
        edited = cellul.eq(&(CatenaFinitaCfg){.src = s_out, .other = "xone\n", .cap = EMBED_SIZEOF(s_out)});
        if (!edited)
        {
            EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 50u);
        }
    }
    TEST_ASSERT_EQUAL_STRING("xone\n", s_out);
    VerbaLinea gone = {shell_line, EMBED_SIZEOF(shell_line), 0ULL};
    mmgr_line_put(&gone, "rm -f ");
    mmgr_line_put(&gone, tree);
    mmgr_line_put(&gone, "/remote_views_case.txt");
    (void)mmgr_line_finish(&gone);
    (void)far_line_run(shell_line, s_out, EMBED_SIZEOF(s_out));
    cli_remote_mode_ended();
}

// ---- each first suite's fixture, by the cases that came from it ----

static const char *const s_fixture_remote_views[] = {
    "test_a_body_too_short_or_of_another_kind_changes_no_wait",
    "test_a_far_body_too_short_or_with_no_tree_is_dropped",
    "test_a_far_input_edits_the_view_and_gives_its_server_the_new_text",
    "test_a_far_input_that_breaks_its_fields_is_dropped",
    "test_a_far_open_sends_the_text_and_opens_the_view_in_its_server",
    "test_a_far_open_that_fails_sends_a_refusal",
    "test_a_far_open_with_no_report_and_no_language_sends_the_text_alone",
    "test_a_far_path_outside_the_tree_or_past_its_room_is_refused",
    "test_a_far_report_goes_to_the_problems_of_the_window",
    "test_a_far_report_holds_the_bytes_of_its_cell_wherever_its_path_lies",
    "test_a_far_report_waits_for_room_on_the_ring",
    "test_a_far_report_with_no_cell_goes_nowhere",
    "test_a_far_save_of_no_view_sends_a_refusal",
    "test_a_far_save_writes_the_file_and_says_so",
    "test_a_lower_caller_that_names_another_path_leaves_the_open_to_the_call",
    "test_a_lower_caller_that_names_the_same_path_keeps_it",
    "test_a_refusal_that_came_passes_its_reason_to_the_caller",
    "test_a_refusal_with_no_link_or_no_cell_goes_nowhere",
    "test_a_refused_open_whose_wait_moved_on_leaves_it_where_it_is",
    "test_a_refused_save_leaves_its_reason_for_one_read",
    "test_a_refused_save_waits_while_a_caller_reads_the_last_reason",
    "test_a_save_goes_to_the_far_end_for_a_files_view_alone",
    "test_a_text_asked_for_sends_an_open_and_waits",
    "test_a_text_past_the_waits_that_the_near_end_holds_is_refused",
    "test_a_text_that_another_caller_names_waits_on_that_caller",
    "test_a_text_that_came_passes_to_the_caller_once",
    "test_a_text_that_the_mode_fills_now_still_waits",
    "test_a_text_with_no_cell_for_its_copy_says_so",
    "test_a_text_with_no_cell_to_hold_it_comes_as_a_refusal",
    "test_a_wait_that_the_text_took_first_stays_with_the_text",
    "test_an_input_goes_to_the_far_end_for_a_files_view_alone",
    "test_an_open_that_the_mode_refuses_or_that_finds_no_cell_is_refused",
    "test_the_end_of_the_mode_lets_go_of_each_wait_that_no_caller_holds",
    "test_the_far_list_drops_the_reports_past_its_room",
    "test_the_far_step_drops_a_report_with_no_link_or_no_cell",
    "test_the_far_step_sends_the_reports_until_the_link_is_busy",
    EMBED_NULL};
static const char *const s_fixture_ssh[] = {
    "test_in_the_remote_mode_a_far_file_opens_here_and_each_keystroke_and_the_save_edit_it_there", EMBED_NULL};

// whether the case that runs is among `cases`
static int fixture_holds(const char *const *cases)
{
    for (unsigned int at = 0u; cases[at] != EMBED_NULL; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = Unity.CurrentTestName, .other = cases[at], .cap = POOL_BYTES}))
        {
            return 1;
        }
    }
    return 0;
}

void setUp(void)
{
    if (fixture_holds(s_fixture_remote_views))
    {
        remote_views_set_up();
    }
    if (fixture_holds(s_fixture_ssh))
    {
        ssh_set_up();
    }
}

void tearDown(void)
{
    if (fixture_holds(s_fixture_remote_views))
    {
        remote_views_tear_down();
    }
    if (fixture_holds(s_fixture_ssh))
    {
        ssh_tear_down();
    }
}
