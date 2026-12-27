// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_servers_changed.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/servers/servers_start.c
//
// A round of changes runs over real files in a folder of the case. Stand-ins take the check's own parts: the round's
// start, the tree's files, the checkers and the check. They also take the servers, a language's spec and the store of
// published diagnostics. A stand-in guard refuses one temporary cell of a count
#include "embed_atomic.h"
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/develop/servers/servers_internal.h"
#include "includes/program/plugins/plugins.h"
#include "includes/text/keyed.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// what the parts did, each a word after a space
static char s_calls[4096];

static void called(const char *word)
{
    VerbaLinea line = {s_calls, EMBED_SIZEOF(s_calls), CLI_UNITY_LENGTH(s_calls)};
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, word);
    (void)mmgr_line_finish(&line);
}

// the language of a path by the end of its name: C, Python, Rust or Go. The case also gives a language to three
// odd names, and a path past these has none
static int language_for_given(const PluginsLanguagesPathCfg *args)
{
    static const char *const s_ends[8][2] = {{".c", "c"},   {".h", "c"}, {".py", "python"}, {".rs", "rust"},
                                             {".go", "go"}, {"/", "c"},  {"..", "c"},       {"Makefile", "c"}};
    const unsigned long long length = CLI_UNITY_LENGTH(args->path);
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        const unsigned long long end = CLI_UNITY_LENGTH(s_ends[at][0]);
        if ((length >= end) &&
            cellul.eq(&(CatenaFinitaCfg){.src = args->path + length - end, .other = s_ends[at][0], .cap = end + 1u}))
        {
            (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->id_out, .src = s_ends[at][1], .cap = NAME_MAX_LEN});
            return 1;
        }
    }
    return 0;
}

// the spec of a language's server: clangd for C and gopls for Go. Python's spec names no toolchain, and Rust has none
static int spec_given(const ServersLanguageCtx *args)
{
    const char *tool = cellul.eq(&(CatenaFinitaCfg){.src = args->language, .other = "c", .cap = 8u})    ? "clangd"
                       : cellul.eq(&(CatenaFinitaCfg){.src = args->language, .other = "go", .cap = 8u}) ? "gopls"
                       : cellul.eq(&(CatenaFinitaCfg){.src = args->language, .other = "python", .cap = 8u})
                           ? ""
                           : EMBED_NULL;
    if (tool == EMBED_NULL)
    {
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->spec->tool, .src = tool, .cap = NAME_MAX_LEN});
    return 1;
}

// whether the check takes the round, and the sink it gives
static int s_change_taken;
static ServersSink s_sink;

static int change_given(const ServersFilesCountCtx *args)
{
    called("change");
    *args->sink_out = s_sink;
    return s_change_taken;
}

// the jobs of the servers' table and of the stores, each run at once on the case's thread
static void table_run_given(void (*run)(void *context), void *context)
{
    run(context);
}

// the servers the round reaches: their references and each event's text
static unsigned int s_refs;
static unsigned int s_unrefs;
static char s_notified[4096];

static void ref_given(const LspContextCfg *args)
{
    (void)args;
    s_refs += 1u;
}

static void unref_given(const LspContextCfg *args)
{
    (void)args;
    s_unrefs += 1u;
}

static int notify_given(const LspErrMsgLengthCfg *args)
{
    VerbaLinea line = {s_notified, EMBED_SIZEOF(s_notified), CLI_UNITY_LENGTH(s_notified)};
    mmgr_line_put(&line, args->method);
    mmgr_line_ch(&line, ' ');
    mmgr_line_put_n(&line, args->params, args->length);
    mmgr_line_ch(&line, '\n');
    (void)mmgr_line_finish(&line);
    return 1;
}

static void reread_given(const ServersServerCommandCtx *args)
{
    (void)args;
    called("reread");
}

// The published diagnostics: each entry's cell holds its key, a 0, its URI and a 0. Then their count and the keys
// that the round took out
static const CarcerMovableEntry *s_entry_cell[4];
static KeyedEntry s_entry[4];
static unsigned int s_entries;
static Keyed s_test_published;
static char s_taken_out[1024];

static unsigned long long listed_size_given(const KeyedCfg *args)
{
    (void)args;
    unsigned long long size = 0ULL;
    for (unsigned int at = 0u; at < s_entries; at += 1u)
    {
        size += (unsigned long long)s_entry[at].key_size + s_entry[at].adjacent_size + 2ULL;
    }
    return size;
}

static void each_given(const KeyedEachCfg *args)
{
    for (unsigned int at = 0u; at < s_entries; at += 1u)
    {
        EMBED_CALL(args->each, EachKeyedEntryCfg, .context = args->context, .entry = s_entry[at]);
    }
}

static void remove_given(const KeyedKeyAdjacentCfg *args)
{
    VerbaLinea line = {s_taken_out, EMBED_SIZEOF(s_taken_out), CLI_UNITY_LENGTH(s_taken_out)};
    mmgr_line_put(&line, args->key);
    mmgr_line_ch(&line, '|');
    (void)mmgr_line_finish(&line);
}

// the tree's path of a file: the path as it is, or nothing where the case asks for none
static int s_tree_path_empty;

static void tree_path_given(const ServersPathErrMsgCtx *args)
{
    if (!s_tree_path_empty)
    {
        mmgr_line_put(args->out, args->path);
    }
}

// a file's checkers run, each named by its path
static void checkers_given(const ServersPathSizeRootSinkCtx *args)
{
    called("checkers");
    called(args->path + CLI_UNITY_LENGTH(s_sink.tree) + 1u);
}

// The tree's files, each followed by a 0, and their bytes; EMBED_NULL for no list. The stand-in gives them in a cell of
// the temporary tier, as the check does
static const char *s_tree;
static unsigned long long s_tree_size;

static char *tree_files_given(const ServersRootSizeCtx *args)
{
    if (s_tree == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    char *const cell = g_platform_guard->temporary_buf_alloc(s_tree_size, g_servers_owner);
    memor.cpy(&(MemoriaCfg){.dst = cell, .src = s_tree, .bytes = s_tree_size});
    *args->size_pointer = s_tree_size;
    return cell;
}

// the files the check checks again, each followed by a `|`
static char s_checked[2048];

static unsigned int check_files_given(const ServersServersFilesCtx *args)
{
    VerbaLinea line = {s_checked, EMBED_SIZEOF(s_checked), 0ULL};
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        mmgr_line_put(&line, args->files[at]);
        mmgr_line_ch(&line, '|');
    }
    (void)mmgr_line_finish(&line);
    return args->count;
}

// each file the diagnostics sink cleared, followed by a `|`
static char s_cleared[1024];

static void diagnostics_given(const ServerDiagnosticsCfg *args)
{
    VerbaLinea line = {s_cleared, EMBED_SIZEOF(s_cleared), CLI_UNITY_LENGTH(s_cleared)};
    mmgr_line_put(&line, args->path);
    mmgr_line_ch(&line, '|');
    (void)mmgr_line_finish(&line);
}

// the guard of the pool as the tree gives it, read before the test's guard takes its name
static const MinimumSecurityGuard *pool_guard(void)
{
    return g_platform_guard;
}

// The test's guard: the pool's, which refuses the temporary cell of the count `s_refused_at` that the source takes. A
// count of 0 refuses none
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *const s_test_guard = &s_guard;
static unsigned int s_refused_at;
static unsigned int s_taken;

static void *temporary_refused(embed_word size, const CellOwner *owner)
{
    s_taken += 1u;
    return (s_taken == s_refused_at) ? EMBED_NULL : pool_guard()->temporary_buf_alloc(size, owner);
}

// the servers of the case, apart from the tree's own
static ServersState s_test_servers;

static const PluginsLanguagesPathNs s_test_languages = {.language_for = language_for_given};
static const ServersLanguageNs s_test_spec = {.spec_for = spec_given};
static const ServersFilesCountNs s_test_change = {.check_files_change = change_given};
static const LspContextNs s_test_lsp = {.ref = ref_given, .unref = unref_given};
static const LspErrMsgLengthNs s_test_notify = {.notify = notify_given};
static const KeyedNs s_test_listed = {.listed_size = listed_size_given};
static const KeyedEachNs s_test_each = {.each = each_given};
static const KeyedKeyAdjacentNs s_test_remove = {.remove = remove_given};
static const ServersPathErrMsgNs s_test_tree_path = {.tree_path = tree_path_given};
static const ServersPathSizeRootSinkNs s_test_checkers = {.run_checkers = checkers_given};
static const ServersRootSizeNs s_test_tree = {.check_tree_files = tree_files_given};
static const ServersFilesNs s_test_check = {.check_files = check_files_given};

// A stand-in of a function of the source has the name of that function. The macro gives the function of the
// source another name, and the table of the source then takes the stand-in
static void(servers_reread_open)(const ServersServerCommandCtx *args);

// the source compiled here, with the test's parts of the check, servers, languages, store and guard
#define g_platform_guard s_test_guard
#define s_servers s_test_servers
#define s_servers_published s_test_published
#define plugins_languages_path s_test_languages
#define servers_language_internal s_test_spec
#define servers_files_count_internal s_test_change
#define lsp_context s_test_lsp
#define lsp_err_msg_length s_test_notify
#define keyed_table s_test_listed
#define keyed_each_table s_test_each
#define keyed_key_adjacent s_test_remove
#define servers_path_err_msg_internal s_test_tree_path
#define servers_path_size_root_sink_internal s_test_checkers
#define servers_root_size_internal s_test_tree
#define servers_files_internal s_test_check
#define servers_reread_open(args_) servers_reread_open_source(args_)
#include "ui/cli/src/servers/servers_changed.c"
#include "ui/cli/src/servers/servers_checkers.c"
#include "ui/cli/src/servers/servers_launch.c"
#include "ui/cli/src/servers/servers_messages.c"
#include "ui/cli/src/servers/servers_owners.c"
#include "ui/cli/src/servers/servers_paths.c"
#include "ui/cli/src/servers/servers_plugin_list.c"
#include "ui/cli/src/servers/servers_quiet.c"
#include "ui/cli/src/servers/servers_start.c"
#undef servers_reread_open
#undef g_platform_guard
#undef s_servers
#undef s_servers_published
#undef plugins_languages_path
#undef servers_language_internal
#undef servers_files_count_internal
#undef lsp_context
#undef lsp_err_msg_length
#undef keyed_table
#undef keyed_each_table
#undef keyed_key_adjacent
#undef servers_path_err_msg_internal
#undef servers_path_size_root_sink_internal
#undef servers_root_size_internal
#undef servers_files_internal

static void servers_reread_open(const ServersServerCommandCtx *args)
{
    reread_given(args);
}

// ---- the fixture ----

// the folder of the case, and the servers that stand for clangd and gopls
static char s_root[PATH_MAX_LEN];
static char s_server_one;
static char s_server_two;

// a file of the case's folder written with `text`, its folders made
static void file_written(const char *relative, const char *text, unsigned long long size)
{
    char path[PATH_MAX_LEN];
    char folder[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = relative, .joined = path);
    if (EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = path, .out = folder))
    {
        (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder);
    }
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                .bytes = text, .size = size));
}

// the URI of a file of the case's folder into `uri`
static void uri_of(const char *relative, char *uri)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = relative, .joined = path);
    EMBED_CALL(servers_path_uri_internal.uri_get, ServersPathUriCtx, .path = path, .uri_out = uri);
}

// a published entry of the key `key` and the URI `uri`, each `key_size` and `uri_size` bytes long as the store counts
static void entry_put(const char *key, unsigned int key_size, const char *uri, unsigned int uri_size)
{
    const unsigned int at = s_entries;
    const unsigned long long size = (unsigned long long)key_size + uri_size + 2ULL;
    s_entry_cell[at] = pool_guard()->movable_buf_alloc(size, g_servers_owner);
    TEST_ASSERT_NOT_NULL(s_entry_cell[at]);
    (void)pool_guard()->movable_buf_write(
        &(CarcerMovableCfg){.cell = s_entry_cell[at], .offset = 0u, .src = key, .bytes = key_size});
    (void)pool_guard()->movable_buf_write(&(CarcerMovableCfg){
        .cell = s_entry_cell[at], .offset = (embed_word)key_size + 1u, .src = uri, .bytes = uri_size});
    s_entry[at] = (KeyedEntry){1, 0u, s_entry_cell[at], size, key_size, uri_size, 0ULL, 0ULL};
    s_entries += 1u;
    s_test_published.entries = s_entries;
}

// the round of the `count` files at `files` run under the case's folder
static void round_run(const char *const *files, unsigned int count)
{
    servers_on_change(&(ServersRootSinkCountCfg){.root = s_root, .sink = &s_sink, .count = count, .files = files});
}

// a running server, its spec checking a file at a time where `checks` names no check
static void server_running(unsigned int at, char *lsp, const char *checks)
{
    s_test_servers.running[at].used = 1;
    s_test_servers.running[at].lsp = (Lsp *)(void *)lsp;
    (void)cellul.copy(
        &(CatenaFinitaCfg){.dst = s_test_servers.running[at].spec.checks, .src = checks, .cap = NAME_MAX_LEN});
}

// the tree of the case: a header, the source that includes it, and Python. Then a note with no language, a source
// that names nothing, and a source of bytes past UTF-8
static const char s_tree_files[] = "a/shape.h\0a/shape.c\0a/area.py\0notes.txt\0c/other.c\0c/bin.c\0c/gone.c\0";

void setUp(void)
{
    cli_unity_begun();
    s_guard = *pool_guard();
    s_guard.temporary_buf_alloc = temporary_refused;
    s_refused_at = 0u;
    s_taken = 0u;
    s_calls[0] = '\0';
    s_notified[0] = '\0';
    s_checked[0] = '\0';
    s_cleared[0] = '\0';
    s_taken_out[0] = '\0';
    s_refs = 0u;
    s_unrefs = 0u;
    s_entries = 0u;
    s_tree_path_empty = 0;
    s_change_taken = 1;
    memor.set(&(MemoriaCfg){.dst = &s_test_servers, .val = 0, .bytes = EMBED_SIZEOF(s_test_servers)});
    memor.set(&(MemoriaCfg){.dst = &s_test_published, .val = 0, .bytes = EMBED_SIZEOF(s_test_published)});
    cli_unity_folder("servers_changed", s_root);
    file_written("a/shape.h", "int area(void);\n", 16u);
    file_written("a/shape.c", "#include \"shape.h\"\r\nint area(void) { return 1; }\n", 47u);
    file_written("a/area.py", "from shape import area\n", 23u);
    file_written("notes.txt", "shape\n", 6u);
    file_written("c/other.c", "\n#include \"shapes.h\"\n", 21u);
    file_written("c/bin.c", "#include \"shape.h\"\n\xff\n", 21u);
    s_sink = (ServersSink){.diagnostics = diagnostics_given};
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_sink.tree, .src = s_root, .cap = PATH_MAX_LEN});
    s_tree = s_tree_files;
    s_tree_size = EMBED_SIZEOF(s_tree_files) - 1u;
}

void tearDown(void)
{
    for (unsigned int at = 0u; at < s_entries; at += 1u)
    {
        (void)pool_guard()->movable_buf_release(s_entry_cell[at], g_servers_owner);
    }
    s_entries = 0u;
    cli_unity_pool_emptied();
}

// whether `text` holds `part`
static int holds(const char *text, const char *part)
{
    // find takes the needle's length from other_cap. With no other_cap, the needle is empty and matches at once
    return cellul.find(&(CatenaFinitaCfg){
               .src = text, .cap = CLI_UNITY_LENGTH(text), .other = part, .other_cap = POOL_BYTES}) != EMBED_NULL;
}

// ---- a round ----

void test_a_round_the_check_refuses_reaches_no_server_and_checks_nothing(void)
{
    s_change_taken = 0;
    server_running(0u, &s_server_one, "");
    const char *const files[1] = {"a/shape.h"};
    round_run(files, 1u);
    TEST_ASSERT_EQUAL_STRING(" change", s_calls);
    TEST_ASSERT_EQUAL_STRING("", s_notified);
    TEST_ASSERT_EQUAL_STRING("", s_checked);
}

void test_a_changed_header_goes_to_each_server_and_its_includer_is_checked_again(void)
{
    server_running(0u, &s_server_one, "");
    server_running(2u, &s_server_two, "tree");
    char uri[PATH_MAX_LEN];
    uri_of("a/shape.h", uri);
    const char *const files[1] = {"a/shape.h"};
    round_run(files, 1u);
    // each server took the round, and the one of a file at a time read its open files again
    TEST_ASSERT_TRUE(holds(s_notified, "workspace/didChangeWatchedFiles {\"changes\":[{\"uri\":\""));
    TEST_ASSERT_TRUE(holds(s_notified, uri));
    TEST_ASSERT_TRUE(holds(s_notified, "\",\"type\":2}]}"));
    TEST_ASSERT_EQUAL_UINT(2u, s_refs);
    TEST_ASSERT_EQUAL_UINT(2u, s_unrefs);
    TEST_ASSERT_EQUAL_STRING(" change reread checkers a/shape.h", s_calls);
    // the check takes the header and the source that includes it again. Python's spec names no server, and the rest
    // name no changed header
    TEST_ASSERT_EQUAL_STRING("a/shape.h|a/shape.c|", s_checked);
}

void test_two_changed_files_part_their_events_and_a_file_gone_is_no_file_to_check(void)
{
    char uri[PATH_MAX_LEN];
    uri_of("c/gone.c", uri);
    const char *const files[2] = {"a/shape.h", "c/gone.c"};
    round_run(files, 2u);
    TEST_ASSERT_EQUAL_STRING("", s_notified);
    TEST_ASSERT_EQUAL_STRING(" change checkers a/shape.h", s_calls);
    TEST_ASSERT_EQUAL_STRING("a/shape.h|a/shape.c|", s_checked);
}

void test_a_round_of_no_file_and_no_entry_writes_no_event(void)
{
    server_running(0u, &s_server_one, "");
    round_run(EMBED_NULL, 0u);
    TEST_ASSERT_EQUAL_STRING("", s_notified);
    TEST_ASSERT_EQUAL_STRING("", s_checked);
}

// ---- the published diagnostics ----

void test_an_entry_whose_file_is_gone_is_taken_out_reported_and_cleared(void)
{
    server_running(0u, &s_server_one, "tree");
    char gone[PATH_MAX_LEN];
    char kept[PATH_MAX_LEN];
    char folder[PATH_MAX_LEN];
    uri_of("c/gone.c", gone);
    uri_of("a/shape.c", kept);
    uri_of("a", folder);
    entry_put("gone", 4u, gone, (unsigned int)CLI_UNITY_LENGTH(gone));
    entry_put("kept", 4u, kept, (unsigned int)CLI_UNITY_LENGTH(kept));
    entry_put("folder", 6u, folder, (unsigned int)CLI_UNITY_LENGTH(folder));
    entry_put("odd", 3u, "nope", 4u);
    round_run(EMBED_NULL, 0u);
    TEST_ASSERT_TRUE(holds(s_notified, "{\"changes\":[{\"uri\":\""));
    TEST_ASSERT_TRUE(holds(s_notified, "c/gone.c\",\"type\":3}]}"));
    TEST_ASSERT_EQUAL_STRING("gone|", s_taken_out);
    TEST_ASSERT_TRUE(holds(s_cleared, "c/gone.c|"));
}

void test_a_gone_entry_after_a_change_follows_it_and_clears_nothing_with_no_path_or_sink(void)
{
    server_running(0u, &s_server_one, "tree");
    char gone[PATH_MAX_LEN];
    uri_of("c/gone.c", gone);
    entry_put("gone", 4u, gone, (unsigned int)CLI_UNITY_LENGTH(gone));
    s_tree_path_empty = 1;
    const char *const files[1] = {"notes.txt"};
    round_run(files, 1u);
    TEST_ASSERT_TRUE(holds(s_notified, "\",\"type\":2},{\"uri\":\""));
    TEST_ASSERT_EQUAL_STRING("", s_cleared);
    // with no sink of diagnostics, the gone file goes unreported
    s_sink.diagnostics = EMBED_NULL;
    s_notified[0] = '\0';
    round_run(files, 1u);
    TEST_ASSERT_EQUAL_STRING("", s_cleared);
}

void test_a_key_and_a_uri_past_a_paths_room_are_read_cut_at_it(void)
{
    static char s_long[PATH_MAX_LEN + 8u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'k', .bytes = EMBED_SIZEOF(s_long)});
    entry_put(s_long, (unsigned int)EMBED_SIZEOF(s_long), s_long, (unsigned int)EMBED_SIZEOF(s_long));
    round_run(EMBED_NULL, 0u);
    TEST_ASSERT_EQUAL_STRING("", s_taken_out);
}

// ---- the files checked again ----

void test_a_file_of_no_name_or_the_parent_or_no_dot_names_no_stem(void)
{
    const char *const files[3] = {"a/", "a/..", "Makefile"};
    round_run(files, 3u);
    // no file of these has a stem, and so the round reads no file of the tree for its includes
    TEST_ASSERT_EQUAL_STRING("", s_checked);
}

void test_a_changed_file_of_another_toolchain_names_no_file_and_a_round_holds_its_toolchains_count(void)
{
    // a change to a Go file. The tree's C files are of another toolchain, and the round takes one toolchain at
    // most: the rest find none
    file_written("g/shape.go", "package shape\n", 14u);
    const char *const files[1] = {"g/shape.go"};
    round_run(files, 1u);
    TEST_ASSERT_EQUAL_STRING("g/shape.go|", s_checked);
}

void test_a_change_of_a_language_with_no_spec_names_no_server(void)
{
    file_written("r/lib.rs", "fn main() {}\n", 13u);
    const char *const files[1] = {"r/lib.rs"};
    round_run(files, 1u);
    TEST_ASSERT_EQUAL_STRING("r/lib.rs|", s_checked);
}

void test_a_tree_file_of_a_language_whose_spec_names_no_toolchain_is_not_read(void)
{
    // Python joins the round with the change to b/tool.py, and its spec names no toolchain. The tree's a/area.py
    // imports shape, finds Python there, and the round does not read it
    file_written("b/tool.py", "print(1)\n", 9u);
    const char *const files[2] = {"a/shape.h", "b/tool.py"};
    round_run(files, 2u);
    TEST_ASSERT_EQUAL_STRING("a/shape.h|b/tool.py|a/shape.c|", s_checked);
}

void test_two_changed_files_of_two_toolchains_each_find_their_own_includers(void)
{
    file_written("g/shape.go", "package shape\n", 14u);
    const char *const files[2] = {"g/shape.go", "a/shape.h"};
    round_run(files, 2u);
    TEST_ASSERT_EQUAL_STRING("g/shape.go|a/shape.h|a/shape.c|", s_checked);
}

// ---- the cells ----

void test_a_tree_with_no_list_ends_the_round_before_the_check(void)
{
    s_tree = EMBED_NULL;
    const char *const files[1] = {"a/shape.h"};
    round_run(files, 1u);
    TEST_ASSERT_EQUAL_STRING("", s_checked);
}

void test_each_cell_of_the_round_refused_ends_it_before_the_check(void)
{
    // the cells after the two of the events, in turn. They are the places, the files again and the files'
    // toolchains, then the toolchains' names and their languages
    for (unsigned int refused = 3u; refused <= 7u; refused += 1u)
    {
        s_refused_at = refused;
        s_taken = 0u;
        s_checked[0] = '\0';
        const char *const files[1] = {"a/shape.h"};
        round_run(files, 1u);
        TEST_ASSERT_EQUAL_STRING("", s_checked);
    }
}

void test_a_refused_cell_of_the_gone_files_clears_none_and_one_of_the_events_sends_none(void)
{
    server_running(0u, &s_server_one, "");
    char gone[PATH_MAX_LEN];
    uri_of("c/gone.c", gone);
    entry_put("gone", 4u, gone, (unsigned int)CLI_UNITY_LENGTH(gone));
    const char *const files[1] = {"a/shape.h"};
    // the first cell holds the gone files' URIs: with none, the change still goes out and the sink clears no file
    s_refused_at = 1u;
    round_run(files, 1u);
    TEST_ASSERT_TRUE(holds(s_notified, "\",\"type\":2}"));
    TEST_ASSERT_EQUAL_STRING("", s_cleared);
    // the second holds the events: with none, no event goes out
    s_refused_at = 2u;
    s_taken = 0u;
    s_notified[0] = '\0';
    round_run(files, 1u);
    TEST_ASSERT_EQUAL_STRING("", s_notified);
}

// ---- a line that names a file ----

// whether a line of `text` names the stem `stem`
static int text_names(const char *text, const char *stem)
{
    const char *line = text;
    while (line[0] != '\0')
    {
        const char *const newline = cellul.chr(&(CatenaFinitaCfg){.src = line, .cap = POOL_BYTES, .byte = '\n'});
        const char *const end = (newline != EMBED_NULL) ? newline : (line + CLI_UNITY_LENGTH(line));
        // a line's end is at or past its start
        if (EMBED_CALL(servers_size_length_internal.line_names, ServersSizeLengthCtx, .line_text = line,
                       .length = (unsigned long long)(end - line), .stem = stem, .size = CLI_UNITY_LENGTH(stem)))
        {
            return 1;
        }
        line = (end[0] != '\0') ? (end + 1) : end;
    }
    return 0;
}

void test_an_include_names_a_file(void)
{
    TEST_ASSERT_TRUE(text_names("#include \"shape.h\"\nint x;\n", "shape"));
}

void test_a_longer_name_and_a_comment_do_not_name_a_file(void)
{
    TEST_ASSERT_FALSE(text_names("#include \"shapes.h\"\n/* shape */\n", "shape"));
}

void test_an_import_names_a_module(void)
{
    TEST_ASSERT_TRUE(text_names("import os\nfrom geometry.shape import area\n", "shape"));
}

void test_a_name_set_does_not_name_a_module(void)
{
    TEST_ASSERT_FALSE(text_names("shape = 1\n", "shape"));
}

void test_a_word_bounded_by_a_letter_or_an_underscore_names_no_file(void)
{
    TEST_ASSERT_FALSE(text_names("#include \"myshape.h\"\n#include \"shape_x.h\"\n#include \"_shape.h\"\n", "shape"));
    TEST_ASSERT_TRUE(text_names("use shape", "shape"));
    TEST_ASSERT_TRUE(text_names("mod shape;\n", "shape"));
    // a stem at the line's start, and a stem of no bytes
    TEST_ASSERT_TRUE(text_names("#include x\n", "#include"));
    TEST_ASSERT_FALSE(text_names("#include x\n", ""));
}
