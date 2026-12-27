// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_servers_check_one.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/servers/servers_start.c
//
// Stand-ins take the language server, its requests and its slices, the store, the clock and the waits. A wait moves the
// clock or lands a wake, and no case sleeps. The files of a folder of the case, the keys, the JSON and the jobs of the
// received ring stay the tree's own
#include "includes/develop/servers/servers_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the calls of the parts, each a word after a space
static char s_calls[2048];

static void called(const char *word)
{
    VerbaLinea line = {s_calls, EMBED_SIZEOF(s_calls), CLI_UNITY_LENGTH(s_calls)};
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, word);
    (void)mmgr_line_finish(&line);
}

// a cell of the servers that holds `text` and its 0, with its size into `size`, EMBED_NULL for no text
static char *cell_of(const char *text, unsigned long long *size)
{
    if (text == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    const unsigned long long length = CLI_UNITY_LENGTH(text);
    char *const cell = g_platform_guard->temporary_buf_alloc(length + 1ULL, g_servers_owner);
    memor.cpy(&(MemoriaCfg){.dst = cell, .src = text, .bytes = length + 1ULL});
    *size = length;
    return cell;
}

// The server of the case, a token that no call reads, and the process that runs it
static int s_server_token;
static Lsp *const s_server = (Lsp *)&s_server_token;
static unsigned long long s_pid;

// whether the editor has the file open, and whether a send of it, a change, a cut and an open work
static int s_editor_has;
static int s_sends;

static int has_given(const LspPathOutCfg *args)
{
    (void)args;
    return s_editor_has;
}

static int open_given(const LspErrMsgTextCfg *args)
{
    called("open");
    return s_sends;
}

static int change_given(const LspErrMsgTextCfg *args)
{
    (void)args;
    called("change");
    return s_sends;
}

static int read_again_given(const LspErrMsgTextCfg *args)
{
    called(args->path);
    return 1;
}

static int close_given(const LspErrMsgTextCfg *args)
{
    (void)args;
    called("close");
    return 1;
}

static unsigned long long pid_given(const LspSizeTypeCfg *args)
{
    (void)args;
    return s_pid;
}

// the URIs that the server has open, each with its 0, EMBED_NULL for none
static const char *s_open_uris;
static unsigned long long s_open_uris_size;

static char *open_uris_given(const LspSizeCfg *args)
{
    if (s_open_uris == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    char *const cell = g_platform_guard->temporary_buf_alloc(s_open_uris_size, g_servers_owner);
    memor.cpy(&(MemoriaCfg){.dst = cell, .src = s_open_uris, .bytes = s_open_uris_size});
    *args->size = s_open_uris_size;
    return cell;
}

// a URI's path: /f/ and its last part, none for a URI that ends in .x
static int path_get_given(const LspLengthUriCfg *args)
{
    if ((args->length > 2ULL) && (args->uri[args->length - 1ULL] == 'x'))
    {
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->path_out, .src = args->uri, .cap = PATH_MAX_LEN});
    return 1;
}

// What a request for the diagnostics answers, EMBED_NULL for a refusal, whether a refusal timed out, and what another
// thread does as the server answers
static const char *s_answer;
static int s_timed_out;
static void (*s_at_request)(void);

static int request_given(const ServersErrMsgCtx *args)
{
    called("request");
    if (s_at_request != EMBED_NULL)
    {
        s_at_request();
    }
    args->answer->timed_out = s_timed_out;
    args->answer->message = cell_of(s_answer, &args->answer->size);
    args->answer->text = args->answer->message;
    return s_answer != EMBED_NULL;
}

// whether the server gets the file in slices, the diagnostics that it moves to the file's lines, EMBED_NULL for none
static int s_slicing;
static const char *s_mapped;

static int slice_given(const ServersPathLspCtx *args)
{
    (void)args;
    return s_slicing;
}

static void slice_close_given(const ServersPathLspCtx *args)
{
    (void)args;
    called("slice-close");
}

// the diagnostics of each window in turn where the case gives them, in place of `s_mapped`
static const char *s_mapped_each[2];
static unsigned int s_mapped_turn;

static char *slice_diagnostics_given(const ServersPathSizeCtx *args)
{
    const char *const mapped = (s_mapped_each[0] != EMBED_NULL) ? s_mapped_each[(s_mapped_turn++) % 2u] : s_mapped;
    return cell_of(mapped, args->mapped_size);
}

static int slicing_given(const ServersCtx *args)
{
    (void)args;
    return s_slicing;
}

static void request_begin_given(const ServersCtx *args)
{
    (void)args;
}

// The windows that a cut gives, their first and last lines, their count, whether the cut works, and whether a window
// stops it
static unsigned int s_windows;
static int s_cut_works;
static int s_window_answers[4];
static int s_cut_token;

static int slices_cut_given(const ServersPathSizeRootErrMsgCtx *args)
{
    for (unsigned int at = 0u; at < s_windows; at += 1u)
    {
        s_window_answers[at] = args->window(&(ServersWindowCfg){.context = args->context,
                                                                .cut = (const ServersCut *)&s_cut_token,
                                                                .first = at * 10u,
                                                                .last = (at * 10u) + 9u});
        if (!s_window_answers[at])
        {
            break;
        }
    }
    return s_cut_works;
}

static int cut_send_given(const ServersErrMsgServerCtx *args)
{
    called((args->id != EMBED_NULL) ? "cut-open" : "cut-change");
    return s_sends;
}

// the diagnostics that the store took, and the files that went to the sink
static char s_stored[4096];

static int store_put_given(const KeyedKeyAdjacentCfg *args)
{
    const unsigned long long size = (args->size_value < 4095ULL) ? args->size_value : 4095ULL;
    memor.cpy(&(MemoriaCfg){.dst = s_stored, .src = args->text, .bytes = size});
    s_stored[size] = '\0';
    return 1;
}

static void emit_file_given(const ServersSinkKeyCtx *args)
{
    (void)args;
    called("emit");
}

// whether the cell of the file's diagnostics finds no room
static int s_text_refused;

static void text_begun_given(PlatformText *text, unsigned long long max, unsigned int place, int tier)
{
    if (s_text_refused)
    {
        memor.set(&(MemoriaCfg){.dst = text, .val = 0, .bytes = EMBED_SIZEOF(*text)});
        return;
    }
    platform_text_begun(text, max, place, tier);
}

// the clock, and what another thread does at a wait, which moves the clock past the wait where it does none
static unsigned long long s_now;
static void (*s_at_wait)(void);

static unsigned long long clock_given(void)
{
    return s_now;
}

static int wait_seen_for_given(const WakeCtx *args)
{
    void (*const at_wait)(void) = s_at_wait;
    s_at_wait = EMBED_NULL;
    if (at_wait != EMBED_NULL)
    {
        at_wait();
        return 1;
    }
    s_now += args->milliseconds_u64;
    return 0;
}

static const LspPathOutNs s_test_has = {.has = has_given};
static const LspErrMsgTextNs s_test_text = {
    .open = open_given, .change = change_given, .read_again = read_again_given, .close = close_given};
static const LspSizeTypeNs s_test_pid = {.pid = pid_given};
static const LspSizeNs s_test_open_uris = {.open_uris_alloc = open_uris_given};
static const LspLengthUriNs s_test_path_get = {.path_get = path_get_given};
static const ServersErrMsgNsTable s_test_request = {.request = request_given};
static const ServersPathLspNs s_test_slice = {.slice = slice_given, .slice_close = slice_close_given};
static const ServersPathSizeNsTable s_test_mapped = {.slice_diagnostics = slice_diagnostics_given};
static const ServersNsTable s_test_servers = {
    .slicing = slicing_given, .request_begin = request_begin_given, .request_end = request_begin_given};
static const ServersPathSizeRootErrMsgNs s_test_cut = {.slices_cut = slices_cut_given};
static const WakeNs s_test_wake = {.wake_all = system_calls_wake_all,
                                   .wake_read = system_calls_wake_read,
                                   .wake_wait_seen = system_calls_wake_wait_seen,
                                   .wake_wait_for = system_calls_wake_wait_for,
                                   .wake_wait_seen_for = wait_seen_for_given};

// the guard of the pool as the tree gives it, read before the test's guard takes its name
static const MinimumSecurityGuard *pool_guard(void)
{
    return g_platform_guard;
}

// The test's guard: the pool's, which refuses each temporary cell of `s_refused_size` bytes. A size of 0 refuses none
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *const s_test_guard = &s_guard;
static embed_word s_refused_size;

static void *temporary_refused(embed_word size, const CellOwner *owner)
{
    return ((s_refused_size != 0u) && (size == s_refused_size)) ? EMBED_NULL
                                                                : pool_guard()->temporary_buf_alloc(size, owner);
}

// whether each stand-in below reads the tree's own part, for the cases of the first suite test_servers. A macro's own
// name in its body stays the tree's
static int s_tree_own;

// the send of a cut of the case, or the tree's own
static int cut_send_chosen(const ServersErrMsgServerCtx *args)
{
    return s_tree_own ? servers_cut_send(args) : cut_send_given(args);
}

// A stand-in of a function of the source has the name of that function. The macro gives the function of the
// source another name, and the table of the source then takes the stand-in
static void(servers_emit_file)(const ServersSinkKeyCtx *args);

// the source compiled here, with the test's server, store, sink, clock, waits and guard
#define g_platform_guard s_test_guard
#define lsp_path_out (*(s_tree_own ? &lsp_path_out : &s_test_has))
#define lsp_err_msg_text (*(s_tree_own ? &lsp_err_msg_text : &s_test_text))
#define lsp_size_type (*(s_tree_own ? &lsp_size_type : &s_test_pid))
#define lsp_size (*(s_tree_own ? &lsp_size : &s_test_open_uris))
#define lsp_length_uri (*(s_tree_own ? &lsp_length_uri : &s_test_path_get))
#define servers_err_msg_internal (*(s_tree_own ? &servers_err_msg_internal : &s_test_request))
#define servers_path_lsp_internal (*(s_tree_own ? &servers_path_lsp_internal : &s_test_slice))
#define servers_path_size_internal (*(s_tree_own ? &servers_path_size_internal : &s_test_mapped))
#define servers_internal (*(s_tree_own ? &servers_internal : &s_test_servers))
#define servers_path_size_root_err_msg_internal (*(s_tree_own ? &servers_path_size_root_err_msg_internal : &s_test_cut))
#define platform_text_begun (s_tree_own ? platform_text_begun : text_begun_given)
#define clock_milliseconds (s_tree_own ? clock_milliseconds : clock_given)
#define wake_internal (*(s_tree_own ? &wake_internal : &s_test_wake))
#define keyed_append (s_tree_own ? keyed_append : store_put_given)
#include "embed_atomic.h"
#include "includes/base/callback_cfg/callback_cfg.h"
#define servers_cut_send cut_send_chosen
#define servers_emit_file(args_) servers_emit_file_source(args_)
#include "ui/cli/src/servers/servers_changed.c"
#include "ui/cli/src/servers/servers_checkers.c"
#include "ui/cli/src/servers/servers_launch.c"
#include "ui/cli/src/servers/servers_messages.c"
#include "ui/cli/src/servers/servers_owners.c"
#include "ui/cli/src/servers/servers_paths.c"
#include "ui/cli/src/servers/servers_plugin_list.c"
#include "ui/cli/src/servers/servers_quiet.c"
#include "ui/cli/src/servers/servers_start.c"
#undef servers_cut_send
#undef servers_emit_file
#undef g_platform_guard
#undef lsp_path_out
#undef lsp_err_msg_text
#undef lsp_size_type
#undef lsp_size
#undef lsp_length_uri
#undef servers_err_msg_internal
#undef servers_path_lsp_internal
#undef servers_path_size_internal
#undef servers_internal
#undef servers_path_size_root_err_msg_internal
#undef platform_text_begun
#undef clock_milliseconds
#undef wake_internal
#undef keyed_append

static void servers_emit_file(const ServersSinkKeyCtx *args)
{
    if (s_tree_own)
    {
        servers_emit_file_source(args);
        return;
    }
    emit_file_given(args);
}

// the checker `checker` set to wait on the file of `key`, as a check of a file it does not gather sets it
static void waiting_set(const char *key, unsigned int checker)
{
    ReceivedWait waited = {checker, key, 0, {EMBED_NULL, 0u, 0u}, EMBED_NULL, 0ULL, 0};
    received_run(received_waited_job, &waited);
}

// the folder of the case, the file checked, its URI and its key, and the server and the sink of the check
static char s_root[PATH_MAX_LEN];
static char s_path[PATH_MAX_LEN];
static char s_uri[PATH_MAX_LEN];
static char s_key[PATH_MAX_LEN];
static ServersWaiting s_one;
static ServersSink s_sink;

// the file `name` of the case with `text`, made the file checked
static void file_made(const char *name, const char *text)
{
    cli_unity_file(s_root, name, text);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = name, .joined = s_path);
    EMBED_CALL(servers_path_uri_internal.uri_get, ServersPathUriCtx, .path = s_path, .uri_out = s_uri);
    EMBED_CALL(lsp_length.key_get, LspLengthCfg, .uri = s_uri, .length = CLI_UNITY_LENGTH(s_uri), .key = s_key);
}

// the file checked by the checker 0
static void checked(void)
{
    servers_check_one(
        &(ServersPathSinkCtx){.path = s_path, .sink = &s_sink, .checker = 0u, .one_servers_waiting_pointer = &s_one});
}

// the file's diagnostics woken in, as the server's reader gives them
static void woken_in(void)
{
    servers_wake(&(ServersKeyCheckerCtx){.key = s_key});
}

// whether the check holds the file open
static int ours(void)
{
    return servers_check_open(&(ServersUriCtx){.uri = s_uri});
}

static void servers_check_one_set_up(void)
{
    s_tree_own = 0;
    cli_unity_begun();
    s_guard = *pool_guard();
    s_guard.temporary_buf_alloc = temporary_refused;
    s_refused_size = 0u;
    s_calls[0] = '\0';
    s_pid = 41ULL;
    s_editor_has = 0;
    s_sends = 1;
    s_open_uris = EMBED_NULL;
    s_open_uris_size = 0ULL;
    s_answer = "{\"kind\":\"full\",\"type\":\"full\",\"items\":[{\"message\":\"m\"}]}";
    s_timed_out = 0;
    s_at_request = EMBED_NULL;
    s_slicing = 0;
    s_mapped = EMBED_NULL;
    s_mapped_each[0] = EMBED_NULL;
    s_mapped_each[1] = EMBED_NULL;
    s_mapped_turn = 0u;
    s_windows = 0u;
    s_cut_works = 1;
    s_stored[0] = '\0';
    s_text_refused = 0;
    s_now = 1000ULL;
    s_at_wait = EMBED_NULL;
    memor.set(&(MemoriaCfg){.dst = &s_one, .val = 0, .bytes = EMBED_SIZEOF(s_one)});
    s_one.server = s_server;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_one.id, .src = "c", .cap = EMBED_SIZEOF(s_one.id)});
    memor.set(&(MemoriaCfg){.dst = &s_sink, .val = 0, .bytes = EMBED_SIZEOF(s_sink)});
    cli_unity_folder("servers_check_one", s_root);
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_sink.tree, .src = s_root, .cap = EMBED_SIZEOF(s_sink.tree)});
    file_made("a.c", "int a;\n");
}

static void servers_check_one_tear_down(void)
{
    servers_check_open_clear();
    servers_let_go_clear(&(ServersKeyCheckerCtx){.key = s_key});
    s_refusing = 0u;
    for (unsigned int at = 0u; at < SERVERS_CHECKING; at += 1u)
    {
        s_wait[at].waiting = 0;
        s_wait[at].gathering = 0;
        s_wait[at].signals = 0u;
        s_wait[at].key[0] = '\0';
    }
    cli_unity_pool_emptied();
}

// ---- the files open for the check, and let go ----

void test_the_check_keeps_the_files_that_it_opens_until_it_clears_them(void)
{
    TEST_ASSERT_FALSE(ours());
    servers_check_open_set(&(ServersUriCtx){.uri = s_uri, .open = 1});
    TEST_ASSERT_TRUE(ours());
    servers_check_open_set(&(ServersUriCtx){.uri = s_uri, .open = 0});
    TEST_ASSERT_FALSE(ours());
    servers_check_open_set(&(ServersUriCtx){.uri = s_uri, .open = 1});
    servers_check_open_clear();
    TEST_ASSERT_FALSE(ours());
}

void test_a_file_let_go_is_known_once(void)
{
    const ServersKeyCheckerCtx key = {.key = s_key};
    TEST_ASSERT_FALSE(servers_letting_go(&key));
    servers_let_go_get(&key);
    TEST_ASSERT_TRUE(servers_letting_go(&key));
    TEST_ASSERT_FALSE(servers_letting_go(&key));
    servers_let_go_get(&key);
    servers_let_go_clear(&key);
    TEST_ASSERT_FALSE(servers_letting_go(&key));
}

void test_a_wake_reaches_the_checker_that_waits_on_its_file(void)
{
    waiting_set(s_key, 2u);
    servers_wake(&(ServersKeyCheckerCtx){.key = "other"});
    TEST_ASSERT_FALSE(servers_was_wake(&(ServersKeyCheckerCtx){.checker = 2u}));
    waiting_set(s_key, 2u);
    woken_in();
    TEST_ASSERT_TRUE(servers_was_wake(&(ServersKeyCheckerCtx){.checker = 2u}));
    // a checker that waits no more takes no wake
    woken_in();
    TEST_ASSERT_FALSE(servers_was_wake(&(ServersKeyCheckerCtx){.checker = 2u}));
}

void test_a_gather_reaches_the_checker_that_gathers_its_file(void)
{
    static char line[64];
    ReceivedWait lined = {1u, s_key, 1, {line, EMBED_SIZEOF(line), 0ULL}, EMBED_NULL, 0ULL, 0};
    received_run(received_line_job, &lined);
    received_run(received_waited_job, &lined);
    TEST_ASSERT_FALSE(servers_gather(&(ServersSizeKeyCtx){.key = "other", .all = "[1]", .size = 3ULL}));
    TEST_ASSERT_TRUE(servers_gather(&(ServersSizeKeyCtx){.key = s_key, .all = "[1]", .size = 3ULL}));
    TEST_ASSERT_EQUAL_MEMORY("[1]", line, 3u);
    servers_gathering_end(&(ServersKeyCheckerCtx){.key = "other"});
    servers_gathering_end(&(ServersKeyCheckerCtx){.key = s_key});
    TEST_ASSERT_FALSE(servers_gather(&(ServersSizeKeyCtx){.key = s_key, .all = "[2]", .size = 3ULL}));
    ReceivedWait unlined = {1u, EMBED_NULL, 0, {EMBED_NULL, 0u, 0u}, EMBED_NULL, 0ULL, 0};
    received_run(received_line_job, &unlined);
}

void test_a_reread_asks_again_for_each_file_that_the_editor_opens(void)
{
    servers_reread_open(&(ServersServerCommandCtx){.server = s_server});
    TEST_ASSERT_EQUAL_STRING("", s_calls);
    // the editor's file, the check's own, and one whose URI names no path
    static const char uris[] = "file:///e\0file:///c\0file:///p.x";
    s_open_uris = uris;
    s_open_uris_size = EMBED_SIZEOF(uris);
    servers_check_open_set(&(ServersUriCtx){.uri = "file:///c", .open = 1});
    servers_reread_open(&(ServersServerCommandCtx){.server = s_server});
    TEST_ASSERT_EQUAL_STRING(" file:///e", s_calls);
}

// ---- one file, whole ----

void test_a_file_goes_to_its_server_and_its_diagnostics_to_the_sink(void)
{
    checked();
    TEST_ASSERT_EQUAL_STRING(" open request emit close", s_calls);
    TEST_ASSERT_EQUAL_STRING("[{\"message\":\"m\"}]", s_stored);
    TEST_ASSERT_FALSE(ours());
    TEST_ASSERT_TRUE(servers_letting_go(&(ServersKeyCheckerCtx){.key = s_key}));
}

void test_a_file_that_the_editor_opens_goes_as_a_change_or_not_at_all(void)
{
    s_editor_has = 1;
    checked();
    TEST_ASSERT_EQUAL_STRING("", s_calls);
    servers_check_open_set(&(ServersUriCtx){.uri = s_uri, .open = 1});
    checked();
    TEST_ASSERT_EQUAL_STRING(" change request emit close", s_calls);
}

void test_a_file_that_its_server_refuses_ends_the_check_of_it(void)
{
    s_sends = 0;
    checked();
    TEST_ASSERT_EQUAL_STRING(" open", s_calls);
    TEST_ASSERT_FALSE(ours());
}

// the editor opens the file while its server answers, and takes it from the check
static void editor_opened(void)
{
    servers_check_open_set(&(ServersUriCtx){.uri = s_uri, .open = 0});
    s_editor_has = 1;
}

void test_a_file_that_the_editor_took_during_the_request_stays_open(void)
{
    s_at_request = editor_opened;
    checked();
    TEST_ASSERT_EQUAL_STRING(" open request emit", s_calls);
}

void test_a_file_that_cannot_be_checked_is_let_go_where_the_check_opened_it(void)
{
    file_made("bad.c", "\xff\xfe");
    checked();
    TEST_ASSERT_EQUAL_STRING("", s_calls);
    servers_check_open_set(&(ServersUriCtx){.uri = s_uri, .open = 1});
    checked();
    TEST_ASSERT_EQUAL_STRING(" close", s_calls);
    TEST_ASSERT_FALSE(ours());
    // a file that the disk lacks, and a file past the largest that a server takes
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "none.c", .joined = s_path);
    s_calls[0] = '\0';
    checked();
    static char big[SERVERS_LARGEST + 2u];
    memor.set(&(MemoriaCfg){.dst = big, .val = 'b', .bytes = SERVERS_LARGEST + 1u});
    big[SERVERS_LARGEST + 1u] = '\0';
    file_made("big.c", big);
    checked();
    TEST_ASSERT_EQUAL_STRING("", s_calls);
}

void test_an_answer_that_is_no_full_report_passes_nothing_on(void)
{
    static const char *const answers[3] = {"{\"kind\":\"x\"}", "{\"type\":\"unchanged\"}",
                                           "{\"type\":\"a type past its room\"}"};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        s_answer = answers[at];
        s_calls[0] = '\0';
        checked();
        TEST_ASSERT_EQUAL_STRING(" open request close", s_calls);
    }
}

void test_an_answer_with_no_list_of_items_passes_an_empty_list(void)
{
    s_answer = "{\"type\":\"full\"}";
    checked();
    TEST_ASSERT_EQUAL_STRING("[]", s_stored);
    s_answer = "{\"type\":\"full\",\"items\":5}";
    checked();
    TEST_ASSERT_EQUAL_STRING("[]", s_stored);
}

// ---- the waits ----

void test_a_server_that_refuses_the_query_is_waited_on_for_its_diagnostics(void)
{
    s_answer = EMBED_NULL;
    s_at_wait = woken_in;
    checked();
    TEST_ASSERT_EQUAL_STRING(" open request close", s_calls);
    TEST_ASSERT_EQUAL_UINT(1u, s_refusing);
    // the next check of the server waits with no request, and a wake before the wait ends it at once
    s_calls[0] = '\0';
    s_at_wait = EMBED_NULL;
    const unsigned long long before = s_now;
    checked();
    TEST_ASSERT_EQUAL_STRING(" open close", s_calls);
    TEST_ASSERT_EQUAL_UINT64(before + SERVERS_PATIENCE, s_now);
}

void test_a_server_that_did_not_answer_in_time_is_not_refused(void)
{
    s_answer = EMBED_NULL;
    s_timed_out = 1;
    checked();
    TEST_ASSERT_EQUAL_UINT(0u, s_refusing);
}

void test_the_servers_that_refuse_keep_their_room(void)
{
    s_answer = EMBED_NULL;
    for (unsigned int at = 0u; at <= CLI_SERVERS_REFUSED; at += 1u)
    {
        s_pid = 100ULL + at;
        checked();
    }
    TEST_ASSERT_EQUAL_UINT(CLI_SERVERS_REFUSED, s_refusing);
}

// ---- one file, a window at a time ----

void test_a_sliced_file_gathers_the_diagnostics_of_each_window_s_own_lines(void)
{
    s_slicing = 1;
    s_windows = 2u;
    s_mapped = "[{\"range\":{\"start\":{\"line\":3,\"character\":0}}},"
               "{\"range\":{\"start\":{\"line\":15,\"character\":0}}}]";
    checked();
    TEST_ASSERT_EQUAL_STRING(" cut-open request cut-open request close slice-close emit", s_calls);
    TEST_ASSERT_EQUAL_STRING("[{\"range\":{\"start\":{\"line\":3,\"character\":0}}},"
                             "{\"range\":{\"start\":{\"line\":15,\"character\":0}}}]",
                             s_stored);
}

void test_a_sliced_window_with_no_diagnostics_passes_an_empty_list(void)
{
    s_slicing = 1;
    s_windows = 1u;
    checked();
    TEST_ASSERT_EQUAL_STRING("[]", s_stored);
    s_mapped = "5";
    checked();
    TEST_ASSERT_EQUAL_STRING("[]", s_stored);
}

void test_a_sliced_file_that_the_editor_takes_or_its_server_refuses_stops(void)
{
    s_slicing = 1;
    s_windows = 2u;
    s_editor_has = 1;
    checked();
    TEST_ASSERT_FALSE(s_window_answers[0]);
    TEST_ASSERT_EQUAL_STRING("", s_calls);
    s_editor_has = 0;
    s_sends = 0;
    checked();
    TEST_ASSERT_EQUAL_STRING(" cut-open", s_calls);
    TEST_ASSERT_FALSE(ours());
    // the editor's own file, whose change its server refuses
    s_editor_has = 1;
    servers_check_open_set(&(ServersUriCtx){.uri = s_uri, .open = 1});
    s_calls[0] = '\0';
    checked();
    TEST_ASSERT_EQUAL_STRING(" cut-change close slice-close", s_calls);
}

void test_a_sliced_file_whose_cut_fails_or_finds_no_cell_passes_nothing_on(void)
{
    s_slicing = 1;
    s_cut_works = 0;
    checked();
    TEST_ASSERT_EQUAL_STRING("", s_stored);
    s_cut_works = 1;
    s_refused_size = CLI_SERVERS_GATHERED_CAPACITY;
    checked();
    s_refused_size = 0u;
    s_text_refused = 1;
    checked();
    TEST_ASSERT_EQUAL_STRING("", s_stored);
}

void test_a_sliced_file_that_the_editor_took_during_the_cut_keeps_its_diagnostics_back(void)
{
    s_slicing = 1;
    s_windows = 1u;
    s_at_request = editor_opened;
    s_editor_has = 0;
    checked();
    TEST_ASSERT_EQUAL_STRING(" cut-open request", s_calls);
    // the editor now has the file, and the check passes its diagnostics on no more
    s_calls[0] = '\0';
    s_at_request = EMBED_NULL;
    s_editor_has = 1;
    servers_check_open_set(&(ServersUriCtx){.uri = s_uri, .open = 1});
    s_at_request = editor_opened;
    checked();
    TEST_ASSERT_EQUAL_STRING(" cut-change request", s_calls);
    TEST_ASSERT_EQUAL_STRING("", s_stored);
}

void test_a_sliced_window_whose_copy_finds_no_cell_saves_nothing(void)
{
    s_slicing = 1;
    s_windows = 1u;
    s_mapped = "[{\"range\":{\"start\":{\"line\":3,\"character\":0}}}]";
    s_refused_size = CLI_UNITY_LENGTH(s_mapped);
    checked();
    TEST_ASSERT_EQUAL_STRING("[]", s_stored);
}

// The diagnostics of a window: one on `line` with a message of `size` bytes, in the cell `which` of two
static const char *big_report(unsigned int which, unsigned int line, unsigned long long size)
{
    static char cells[2][(5u << 20u) + 128u];
    VerbaLinea text = {cells[which], EMBED_SIZEOF(cells[which]), 0ULL};
    mmgr_line_put(&text, "[{\"range\":{\"start\":{\"line\":");
    mmgr_line_decimal(&text, line, 1u);
    mmgr_line_put(&text, ",\"character\":0}},\"message\":\"");
    for (unsigned long long at = 0ULL; at < size; at += 1ULL)
    {
        mmgr_line_ch(&text, 'm');
    }
    mmgr_line_put(&text, "\"}]");
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_line_finish(&text));
    return cells[which];
}

void test_a_gather_past_its_room_saves_nothing_of_the_window(void)
{
    s_slicing = 1;
    s_windows = 1u;
    s_mapped = big_report(0u, 3u, 5ULL << 20u);
    checked();
    TEST_ASSERT_EQUAL_STRING("[]", s_stored);
}

void test_a_sliced_file_whose_diagnostics_pass_their_room_passes_none_on(void)
{
    s_slicing = 1;
    s_windows = 2u;
    s_mapped_each[0] = big_report(0u, 3u, 3ULL << 20u);
    s_mapped_each[1] = big_report(1u, 15u, 3ULL << 20u);
    checked();
    TEST_ASSERT_EQUAL_STRING(" cut-open request cut-open request close slice-close", s_calls);
}

// wakes that come twice, once in the patience and once in the quiet
static void woken_twice(void)
{
    s_at_wait = woken_in;
    woken_in();
}

void test_a_wake_inside_the_quiet_starts_the_quiet_again(void)
{
    s_answer = EMBED_NULL;
    s_at_wait = woken_twice;
    const unsigned long long before = s_now;
    checked();
    // the quiet after the second wake runs out, and the clock moves by that quiet alone
    TEST_ASSERT_EQUAL_UINT64(before + SERVERS_QUIET, s_now);
}

// another checker records the server's refusal while this one's request waits
static void refused_elsewhere(void)
{
    (void)check_one_reject(&(ServersCheckOneCtx){.pid = s_pid, .record = 1});
}

void test_a_refusal_that_another_checker_recorded_counts_once(void)
{
    s_answer = EMBED_NULL;
    s_at_request = refused_elsewhere;
    checked();
    TEST_ASSERT_EQUAL_UINT(1u, s_refusing);
}

// ---- the cases of the first suite test_servers ----

static char s_out[1u << 16u];

static char s_events[16][4096];

static unsigned int s_event_count;

static ServersSink servers_s_sink;

static char s_passed_on[256];

static unsigned long long s_passed_on_at;

static unsigned int s_check_moves;

static unsigned long long s_check_done;

static unsigned long long s_check_total;

static int s_release_run_result;

static int s_release_woken;

static char s_passed_on_after_clear[256];

static unsigned int s_release_items;

static char s_passed_on_final[256];

// an event received recorded as `event json`
static void event_recorded(const EachEventJsonSizeCfg *args)
{
    if (s_event_count < 16u)
    {
        VerbaLinea line = {s_events[s_event_count], EMBED_SIZEOF(s_events[0]), 0ULL};
        mmgr_line_put(&line, args->event);
        mmgr_line_ch(&line, ' ');
        mmgr_line_put_n(&line, args->json, args->size);
        (void)mmgr_line_finish(&line);
        s_event_count += 1u;
    }
}

// a file's diagnostics passed on, how many counted after those passed on before, a comma between
static void diagnostics_counted(const ServerDiagnosticsCfg *args)
{
    VerbaLinea line = {s_passed_on, EMBED_SIZEOF(s_passed_on), s_passed_on_at};
    mmgr_line_put(&line, (line.at > 0ULL) ? "," : "");
    mmgr_line_decimal(&line, args->count, 1u);
    s_passed_on_at = line.at;
    (void)mmgr_line_finish(&line);
}

// how far the tree's check went, as it last moved
static void check_counted(const ServerCheckCfg *args)
{
    s_check_moves += 1u;
    s_check_done = args->done;
    s_check_total = args->total;
}

// what a server sends on its own received, its answer in s_out
static const char *server_requested(const char *method, const char *params)
{
    VerbaLinea answer = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    EMBED_CALL(lsp_recv.recv, LspRecvCfg, .context = (void *)&servers_s_sink, .method = method, .params = params,
               .size = CLI_UNITY_LENGTH(params), .answer = &answer);
    (void)mmgr_line_finish(&answer);
    return s_out;
}

// a file's diagnostics published, `items` of them
static void diagnostics_published(const char *uri, unsigned int items)
{
    static char s_params[1024];
    VerbaLinea line = {s_params, EMBED_SIZEOF(s_params), 0ULL};
    mmgr_line_put(&line, "{\"uri\":\"");
    mmgr_line_put(&line, uri);
    mmgr_line_put(&line, "\",\"diagnostics\":[");
    for (unsigned int at = 0u; at < items; at += 1u)
    {
        mmgr_line_put(&line, (at > 0u) ? "," : "");
        mmgr_line_put(&line, "{\"range\":{\"start\":{\"line\":0,\"character\":0},\"end\":{\"line\":0,\"character\":1}},"
                             "\"severity\":1,\"message\":\"no\"}");
    }
    mmgr_line_put(&line, "]}");
    (void)mmgr_line_finish(&line);
    (void)server_requested("textDocument/publishDiagnostics", s_params);
}

// a file's checker woken, the file released, and its diagnostics published again, what each passed on recorded once for
// the process
static void release_run_result(void)
{
#if defined(_WIN32)
    static const char s_uri[] = "file:///C:/t/a.c";
    static const char s_written[] = "file:///c%3A/t/a.c";
#else
    static const char s_uri[] = "file:///t/a.c";
    static const char s_written[] = "file:///t/a.c";
#endif
    char key[PATH_MAX_LEN];
    if (s_release_run_result)
    {
        return;
    }
    s_release_run_result = 1;
    EMBED_CALL(lsp_length.key_get, LspLengthCfg, .uri = s_uri, .length = EMBED_SIZEOF(s_uri) - 1u, .key = key);
    s_passed_on_at = 0ULL;
    s_passed_on[0] = '\0';
    waiting_set(key, 0u);
    diagnostics_published(s_uri, 1u);
    s_release_woken = EMBED_CALL(servers_key_checker_internal.was_wake, ServersKeyCheckerCtx, .checker = 0u);
    EMBED_CALL(servers_key_checker_internal.let_go_get, ServersKeyCheckerCtx, .key = key);
    diagnostics_published(s_uri, 1u);
    diagnostics_published(s_written, 0u);
    memor.cpy(&(MemoriaCfg){.dst = s_passed_on_after_clear, .src = s_passed_on, .bytes = EMBED_SIZEOF(s_passed_on)});
    const unsigned int place =
        EMBED_CALL(keyed_key_adjacent.find, KeyedKeyAdjacentCfg, .keyed = &s_servers_published, .key = key);
    if (place != KEYED_NONE)
    {
        // the diagnostics published read out of their cell into the check's own bytes for the parse
        static char s_published[1u << 16u];
        KeyedEntry one = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_servers_published.page[place / KEYED_PAGE],
                                .offset = (embed_word)(place % KEYED_PAGE) * EMBED_SIZEOF(one),
                                .dst = &one,
                                .bytes = EMBED_SIZEOF(one)});
        TEST_ASSERT_TRUE(one.text_size < EMBED_SIZEOF(s_published));
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = one.cell,
                                                                     .offset = (embed_word)one.text_at,
                                                                     .dst = s_published,
                                                                     .bytes = (embed_word)one.text_size});
        unsigned int read = JSON_NONE;
        const Json *const json = cli_unity_parsed(s_published, one.text_size, &read);
        s_release_items = json->node[read].count;
    }
    diagnostics_published(s_uri, 0u);
    memor.cpy(&(MemoriaCfg){.dst = s_passed_on_final, .src = s_passed_on, .bytes = EMBED_SIZEOF(s_passed_on)});
}

static void servers_set_up(void)
{
    s_tree_own = 1;
    cli_unity_begun();
    servers_s_sink =
        (ServersSink){.emit = event_recorded, .diagnostics = diagnostics_counted, .check_moved = check_counted};
    s_event_count = 0u;
    s_check_moves = 0u;
}

static void servers_tear_down(void)
{
}

void test_a_files_diagnostics_wake_the_checker_waiting_on_it(void)
{
    release_run_result();
    TEST_ASSERT_TRUE(s_release_woken);
}

void test_diagnostics_after_a_release_pass_on_and_its_clearing_does_not_however_its_uri_is_written(void)
{
    release_run_result();
    TEST_ASSERT_EQUAL_STRING("1,1", s_passed_on_after_clear);
}

void test_a_released_files_diagnostics_are_stored(void)
{
    release_run_result();
    TEST_ASSERT_EQUAL_UINT(1u, s_release_items);
}

void test_a_clearing_after_the_release_ends_passes_on(void)
{
    release_run_result();
    TEST_ASSERT_EQUAL_STRING("1,1,0", s_passed_on_final);
}

// ---- each first suite's fixture, by the cases that came from it ----

static const char *const s_fixture_servers_check_one[] = {
    "test_a_file_goes_to_its_server_and_its_diagnostics_to_the_sink",
    "test_a_file_let_go_is_known_once",
    "test_a_file_that_cannot_be_checked_is_let_go_where_the_check_opened_it",
    "test_a_file_that_its_server_refuses_ends_the_check_of_it",
    "test_a_file_that_the_editor_opens_goes_as_a_change_or_not_at_all",
    "test_a_file_that_the_editor_took_during_the_request_stays_open",
    "test_a_gather_past_its_room_saves_nothing_of_the_window",
    "test_a_gather_reaches_the_checker_that_gathers_its_file",
    "test_a_refusal_that_another_checker_recorded_counts_once",
    "test_a_reread_asks_again_for_each_file_that_the_editor_opens",
    "test_a_server_that_did_not_answer_in_time_is_not_refused",
    "test_a_server_that_refuses_the_query_is_waited_on_for_its_diagnostics",
    "test_a_sliced_file_gathers_the_diagnostics_of_each_window_s_own_lines",
    "test_a_sliced_file_that_the_editor_takes_or_its_server_refuses_stops",
    "test_a_sliced_file_that_the_editor_took_during_the_cut_keeps_its_diagnostics_back",
    "test_a_sliced_file_whose_cut_fails_or_finds_no_cell_passes_nothing_on",
    "test_a_sliced_file_whose_diagnostics_pass_their_room_passes_none_on",
    "test_a_sliced_window_whose_copy_finds_no_cell_saves_nothing",
    "test_a_sliced_window_with_no_diagnostics_passes_an_empty_list",
    "test_a_wake_inside_the_quiet_starts_the_quiet_again",
    "test_a_wake_reaches_the_checker_that_waits_on_its_file",
    "test_an_answer_that_is_no_full_report_passes_nothing_on",
    "test_an_answer_with_no_list_of_items_passes_an_empty_list",
    "test_the_check_keeps_the_files_that_it_opens_until_it_clears_them",
    "test_the_servers_that_refuse_keep_their_room",
    EMBED_NULL};
static const char *const s_fixture_servers[] = {
    "test_a_files_diagnostics_wake_the_checker_waiting_on_it",
    "test_diagnostics_after_a_release_pass_on_and_its_clearing_does_not_however_its_uri_is_written",
    "test_a_released_files_diagnostics_are_stored", "test_a_clearing_after_the_release_ends_passes_on", EMBED_NULL};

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
    if (fixture_holds(s_fixture_servers_check_one))
    {
        servers_check_one_set_up();
    }
    if (fixture_holds(s_fixture_servers))
    {
        servers_set_up();
    }
}

void tearDown(void)
{
    if (fixture_holds(s_fixture_servers_check_one))
    {
        servers_check_one_tear_down();
    }
    if (fixture_holds(s_fixture_servers))
    {
        servers_tear_down();
    }
}
