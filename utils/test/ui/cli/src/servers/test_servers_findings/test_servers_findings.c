// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_servers_findings.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/servers/servers_start.c
#include "includes/base/pool/pool.h"
#include "includes/develop/servers/servers_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- stand-ins ----
//
// Stand-ins take the emit of a file's diagnostics, a tree's reserve, and the pool's temporary cell that the case names

// the files emitted, each its key, one after another, and how many
static char s_emitted[1024];
static unsigned int s_emits;
// whether a tree's reserve fails, the temporary cells taken, and the one the pool refuses, 0 for none
static int s_reserve_refused;
static unsigned int s_temporaries;
static unsigned int s_temporary_refused;

static void emit_given(const ServersSinkKeyCtx *args)
{
    VerbaLinea line = {s_emitted, EMBED_SIZEOF(s_emitted), CLI_UNITY_LENGTH(s_emitted)};
    mmgr_line_put(&line, (line.at != 0ULL) ? " " : "");
    const char *const slash = cellul.chr_last(&(CatenaFinitaCfg){.src = args->uri, .cap = POOL_BYTES, .byte = '/'});
    mmgr_line_put(&line, (slash != EMBED_NULL) ? slash + 1 : args->uri);
    (void)mmgr_line_finish(&line);
    s_emits += 1u;
}

static int reserve_given(const JsonTreeNodesMaxCfg *args)
{
    return !s_reserve_refused && json_tree_json_reserve(args);
}

static const JsonTreeNodesMaxNs s_test_reserve = {.json_reserve = reserve_given};

// The test's guard: the pool's, which refuses the temporary cell that the case names
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *const s_test_guard = &s_guard;

static void *temporary_given(embed_word size, const CellOwner *owner)
{
    s_temporaries += 1u;
    return (s_temporaries == s_temporary_refused) ? EMBED_NULL : g_platform_guard->temporary_buf_alloc(size, owner);
}

// A stand-in of a function of the source has the name of that function. The macro gives the function of the
// source another name, and the table of the source then takes the stand-in
static void(servers_emit_file)(const ServersSinkKeyCtx *args);

// the source compiled here, with the test's emit, reserve and guard
#define json_tree_nodes_max s_test_reserve
#define g_platform_guard s_test_guard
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
#undef servers_emit_file
#undef json_tree_nodes_max
#undef g_platform_guard

static void servers_emit_file(const ServersSinkKeyCtx *args)
{
    emit_given(args);
}

void setUp(void)
{
    cli_unity_begun();
    s_guard = *g_platform_guard;
    s_guard.temporary_buf_alloc = temporary_given;
    s_emitted[0] = '\0';
    s_emits = 0u;
    s_reserve_refused = 0;
    s_temporaries = 0u;
    s_temporary_refused = 0u;
    EMBED_CALL(keyed_name.clear, KeyedNameCfg, .keyed_out = &s_servers_checked);
}

void tearDown(void)
{
    EMBED_CALL(keyed_name.clear, KeyedNameCfg, .keyed_out = &s_servers_checked);
}

// ---- the findings of each checker stored by file, and the files whose findings changed ----

// the findings `found` of the checker `id` stored, each file emitted where `always`
static void stored(const char *id, const char *found, int always)
{
    s_emitted[0] = '\0';
    s_emits = 0u;
    s_temporaries = 0u;
    servers_findings_store(
        &(ServersSizeCtx){.id = id, .found = found, .size = CLI_UNITY_LENGTH(found), .always = always});
}

// the stored findings of the file `path`, the JSON of its entry
static const char *entry_of(const char *path)
{
    static char s_entry[2048];
    char uri[PATH_MAX_LEN];
    char key[PATH_MAX_LEN];
    EMBED_CALL(servers_path_uri_internal.uri_get, ServersPathUriCtx, .path = path, .uri_out = uri);
    EMBED_CALL(lsp_length.key_get, LspLengthCfg, .uri = uri, .length = CLI_UNITY_LENGTH(uri), .key = key);
    const unsigned int place =
        EMBED_CALL(keyed_key_adjacent.find, KeyedKeyAdjacentCfg, .keyed = &s_servers_checked, .key = key);
    s_entry[0] = '\0';
    if (place == KEYED_NONE)
    {
        return s_entry;
    }
    KeyedEntry one = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_servers_checked.page[place / KEYED_PAGE],
                            .offset = (embed_word)(place % KEYED_PAGE) * EMBED_SIZEOF(one),
                            .dst = &one,
                            .bytes = EMBED_SIZEOF(one)});
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = one.cell, .offset = (embed_word)one.text_at, .dst = s_entry, .bytes = (embed_word)one.text_size});
    s_entry[one.text_size] = '\0';
    return s_entry;
}

// the entry `text` put in the store for the file `path`, as a store before this call would have it
static void entry_put(const char *path, const char *text)
{
    char uri[PATH_MAX_LEN];
    char key[PATH_MAX_LEN];
    EMBED_CALL(servers_path_uri_internal.uri_get, ServersPathUriCtx, .path = path, .uri_out = uri);
    EMBED_CALL(lsp_length.key_get, LspLengthCfg, .uri = uri, .length = CLI_UNITY_LENGTH(uri), .key = key);
    TEST_ASSERT_TRUE(EMBED_CALL(keyed_key_adjacent.put, KeyedKeyAdjacentCfg, .keyed_out = &s_servers_checked,
                                .key = key, .adjacent_value = uri, .text = text, .size_value = CLI_UNITY_LENGTH(text)));
}

void test_each_checkers_findings_go_in_their_files_entry_and_a_change_emits_the_file(void)
{
    stored("clang", "[[\"a.c\",[{\"m\":1}]],[\"b.c\",[]]]", 0);
    TEST_ASSERT_EQUAL_STRING("a.c b.c", s_emitted);
    TEST_ASSERT_EQUAL_STRING("{\"clang\":[{\"m\":1}]}", entry_of("a.c"));
    // the same findings again change nothing, unless the call emits each file all the same
    stored("clang", "[[\"a.c\",[{\"m\":1}]],[\"b.c\",[]]]", 0);
    TEST_ASSERT_EQUAL_UINT(0u, s_emits);
    stored("clang", "[[\"a.c\",[{\"m\":1}]]]", 1);
    TEST_ASSERT_EQUAL_STRING("a.c", s_emitted);
    // another checker's findings sit beside the first's, in the order of their ids
    stored("abc", "[[\"a.c\",[{\"m\":2}]]]", 0);
    TEST_ASSERT_EQUAL_STRING("{\"abc\":[{\"m\":2}],\"clang\":[{\"m\":1}]}", entry_of("a.c"));
    // the first checker's findings that change take the place of its own, and emit the file
    stored("clang", "[[\"a.c\",[{\"m\":3}]]]", 0);
    TEST_ASSERT_EQUAL_STRING("a.c", s_emitted);
    TEST_ASSERT_EQUAL_STRING("{\"abc\":[{\"m\":2}],\"clang\":[{\"m\":3}]}", entry_of("a.c"));
}

void test_findings_that_name_no_file_or_no_list_or_are_no_list_are_passed_over(void)
{
    // a pair whose findings are no list, a pair with no path, and a path past a path's room
    static char s_found[PATH_MAX_LEN + 256u];
    VerbaLinea line = {s_found, EMBED_SIZEOF(s_found), 0ULL};
    mmgr_line_put(&line, "[[\"c.c\",5],[7,[]],[\"");
    for (unsigned int at = 0u; at < PATH_MAX_LEN; at += 1u)
    {
        mmgr_line_ch(&line, 'p');
    }
    mmgr_line_put(&line, "\",[]]]");
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&line));
    stored("clang", s_found, 1);
    TEST_ASSERT_EQUAL_UINT(0u, s_emits);
    // findings that are no list name no file
    stored("clang", "{}", 1);
    TEST_ASSERT_EQUAL_UINT(0u, s_emits);
}

void test_an_entry_that_is_no_object_or_empty_becomes_one_of_the_checkers_findings(void)
{
    entry_put("a.c", "[1]");
    entry_put("b.c", "");
    stored("clang", "[[\"a.c\",[]],[\"b.c\",[]]]", 0);
    TEST_ASSERT_EQUAL_STRING("{\"clang\":[]}", entry_of("a.c"));
    TEST_ASSERT_EQUAL_STRING("{\"clang\":[]}", entry_of("b.c"));
}

void test_a_cell_or_a_tree_the_pool_refuses_stores_nothing_of_its_file(void)
{
    // the list of the files that changed, refused: the call looks at no file
    s_temporary_refused = 1u;
    stored("clang", "[[\"a.c\",[]]]", 1);
    TEST_ASSERT_EQUAL_UINT(0u, s_emits);
    TEST_ASSERT_EQUAL_STRING("", entry_of("a.c"));
    // a tree of a new entry refused: nothing changed
    s_temporary_refused = 0u;
    s_reserve_refused = 1;
    stored("clang", "[[\"a.c\",[]]]", 0);
    TEST_ASSERT_EQUAL_UINT(0u, s_emits);
    s_reserve_refused = 0;
    // the cell of the entry's write refused: the store keeps nothing, yet the file changed
    s_temporary_refused = 2u;
    stored("clang", "[[\"a.c\",[]]]", 0);
    TEST_ASSERT_EQUAL_STRING("", entry_of("a.c"));
    // the cell of the stored entry's read refused: the call reads the entry as new
    s_temporary_refused = 0u;
    stored("clang", "[[\"a.c\",[{\"m\":1}]]]", 0);
    s_temporary_refused = 2u;
    stored("abc", "[[\"a.c\",[]]]", 0);
    TEST_ASSERT_EQUAL_STRING("{\"abc\":[]}", entry_of("a.c"));
}
