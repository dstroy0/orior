// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_servers_own.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/servers/servers_own.c
//
// The checks of a build file and of JSON are stand-ins, as are the names that a build gives a file. A job runs at once
// on the case's thread, and the findings stored land in the case's record. A file's key is its path. The stores of the
// servers are real, and so are the files of a tree, which a folder of the case holds. The bake of a skeleton is real,
// and so is the read of a game
#include "ui/cli/src/builds/builds.h"
#include "ui/cli/src/code/schema.h"
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/servers/servers_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// whether a path ends with `end`
static int ends(const char *path, const char *end)
{
    const unsigned long long size = CLI_UNITY_LENGTH(path);
    const unsigned long long length = CLI_UNITY_LENGTH(end);
    return (size >= length) &&
           (memor.cmp(&(MemoriaCfg){.src = path + size - length, .other = end, .bytes = length}) == 0);
}

// the findings of a check: `[]` for a path of `empty`, past a line's room for one of `big`, else `[1]`
static void findings_put(const char *path, VerbaLinea *out)
{
    if (ends(path, "empty.json") || ends(path, "had.json"))
    {
        mmgr_line_put(out, "[]");
        return;
    }
    if (ends(path, "seven.json"))
    {
        // 7 MiB of findings, within a file's room of 8 MiB
        static char s_seventh[1u << 20u];
        memor.set(&(MemoriaCfg){.dst = s_seventh, .val = 's', .bytes = sizeof(s_seventh) - 1u});
        s_seventh[sizeof(s_seventh) - 1u] = '\0';
        for (unsigned int at = 0u; at < 7u; at += 1u)
        {
            mmgr_line_put(out, s_seventh);
        }
        return;
    }
    if (ends(path, "big.json"))
    {
        static char s_piece[1u << 20u];
        memor.set(&(MemoriaCfg){.dst = s_piece, .val = 'b', .bytes = sizeof(s_piece) - 1u});
        s_piece[sizeof(s_piece) - 1u] = '\0';
        for (unsigned int at = 0u; (at < 10u) && mmgr_line_ok(out); at += 1u)
        {
            mmgr_line_put(out, s_piece);
        }
        return;
    }
    mmgr_line_put(out, ends(path, "CMakeLists.txt") ? "[\"build\"]" : "[1]");
}

static unsigned int build_type_get_given(const CliBuildsPathCfg *args)
{
    return ends(args->path, "CMakeLists.txt") ? 1u : 0u;
}

static void build_check_given(const CliBuildsPathCfg *args)
{
    findings_put(args->path, args->out);
}

static int schema_reads_given(const CliSchemaCfg *args)
{
    return ends(args->path, ".json");
}

static void schema_check_given(const CliSchemaCfg *args)
{
    findings_put(args->path, args->out);
}

static void input_names_given(const CliBuildsPathTextCfg *args)
{
    args->each(&(CliEachNameSizeCfg){.context = args->context, .name = "alpha", .size = 5ULL});
    args->each(&(CliEachNameSizeCfg){.context = args->context, .name = "beta", .size = 4ULL});
}

// whether a check's run is still the last of its file
static int s_last;

static unsigned long long run_count_given(const CliServersKeyCtx *args)
{
    (void)args;
    return 7ULL;
}

static int run_last_given(const CliServersKeyCtx *args)
{
    TEST_ASSERT_EQUAL_UINT64(7ULL, args->run_u64);
    return s_last;
}

static void key_get_given(const CliServersPathKeyCtx *args)
{
    memor.cpy(&(MemoriaCfg){.dst = args->key_out, .src = args->path, .bytes = CLI_UNITY_LENGTH(args->path) + 1ULL});
}

// the jobs run, and the findings stored last: their text, whether they go on always, and the tree of their sink
static unsigned int s_jobs;
static char s_found[1u << 16u];
static int s_always;
static unsigned int s_stores;

static int later_given(const CliServersRunCtx *args)
{
    s_jobs += 1u;
    args->run(&(CliServersJobCfg){.job = args->job, .size = args->size});
    return 1;
}

static void findings_store_given(const CliServersSizeCtx *args)
{
    TEST_ASSERT_EQUAL_STRING(CLI_SERVERS_OWN, args->id);
    TEST_ASSERT_EQUAL_STRING("sinktree", args->sink->tree);
    VerbaLinea line = {s_found, sizeof(s_found), 0ULL};
    mmgr_line_put_n(&line, args->found, args->size);
    (void)mmgr_line_finish(&line);
    s_always = args->always;
    s_stores += 1u;
}

// the pool's temporary cells, the one at count `s_refused` refused, none where it is 0
static unsigned int s_refused;
static unsigned int s_taken;
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *s_test_guard = &s_guard;

static void *temporary_given(size_t size, const CellOwner *owner)
{
    s_taken += 1u;
    return (s_taken == s_refused) ? NULL : g_platform_guard->temporary_buf_alloc(size, owner);
}

static const CliBuildsPathNs s_test_builds = {.build_type_get = build_type_get_given, .build_check = build_check_given};
static const CliSchemaNs s_test_schema = {.reads = schema_reads_given, .check = schema_check_given};
static const CliBuildsPathTextNs s_test_names = {.build_input_names = input_names_given};
static const CliServersKeyNs s_test_key = {.run_count = run_count_given, .run_last = run_last_given};
static const CliServersPathKeyNs s_test_key_get = {.key_get = key_get_given};
static const CliServersRunNs s_test_run = {.later = later_given};
static const CliServersSizeNs s_test_size = {.findings_store = findings_store_given};

#define cli_builds_path s_test_builds
#define cli_schema s_test_schema
#define cli_builds_path_text s_test_names
#define cli_servers_key_internal s_test_key
#define cli_servers_path_key_internal s_test_key_get
#define cli_servers_run_internal s_test_run
#define cli_servers_size_internal s_test_size
#define g_platform_guard s_test_guard
#include "ui/cli/src/servers/servers_own.c"
#undef cli_builds_path
#undef cli_schema
#undef cli_builds_path_text
#undef cli_servers_key_internal
#undef cli_servers_path_key_internal
#undef cli_servers_run_internal
#undef cli_servers_size_internal
#undef g_platform_guard

// ---- the fixture ----

static char s_root[CLI_PATH_MAX_LEN];
static CliServersSink s_sink;

// the text the store `keyed` keeps under `key`, into `out` with a 0 after it, sized 256: 1, or 0 where it keeps none
static int stored(const CliKeyed *keyed, const char *key, char *out)
{
    const unsigned int place =
        EMBED_CALL(cli_keyed_key_adjacent.find, CliKeyedKeyAdjacentCfg, .keyed = keyed, .key = key);
    if (place == CLI_KEYED_NONE)
    {
        return 0;
    }
    CliKeyedEntry one = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = keyed->page[place / CLI_KEYED_PAGE],
                            .offset = (embed_word)(place % CLI_KEYED_PAGE) * sizeof(one),
                            .dst = &one,
                            .bytes = sizeof(one)});
    TEST_ASSERT_TRUE(one.text_size < 256ULL);
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = one.cell, .offset = (embed_word)one.text_at, .dst = out, .bytes = (embed_word)one.text_size});
    out[one.text_size] = '\0';
    return 1;
}

// the checked findings of `key` stored as `text`
static void checked_put(const char *key, const char *text)
{
    TEST_ASSERT_TRUE(cli_servers_store_put(&(CliKeyedKeyAdjacentCfg){.keyed_out = &g_cli_servers_checked,
                                                                     .key = key,
                                                                     .adjacent_value = "",
                                                                     .text = text,
                                                                     .size_value = CLI_UNITY_LENGTH(text)}));
}

// the file at `path` checked as its text `text` is
static void own_checked(const char *path, const char *text, unsigned long long size)
{
    cli_servers_check_own(
        &(CliServersPathSizeRootSinkCtx){.path = path, .size = size, .root = "/tree", .sink = &s_sink, .text = text});
}

// the full path of `name` in the case's tree
static const char *full_of(const char *name)
{
    static char s_full[4][CLI_PATH_MAX_LEN];
    static unsigned int s_next;
    char *const full = s_full[s_next % 4u];
    s_next += 1u;
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_root, .relative = name, .joined = full);
    return full;
}

// the tree's files `files` checked as the disk stores them
static void tree_checked(const char *const *files, unsigned int count)
{
    cli_servers_check_tree_own(&(CliServersFilesCtx){.files = files, .count = count, .root = s_root, .sink = &s_sink});
}

void setUp(void)
{
    cli_unity_begun();
    cli_unity_folder("servers_own", s_root);
    memor.set(&(MemoriaCfg){.dst = &s_sink, .val = 0, .bytes = sizeof(s_sink)});
    memor.cpy(&(MemoriaCfg){.dst = s_sink.tree, .src = "sinktree", .bytes = 9u});
    s_last = 1;
    s_jobs = 0u;
    s_found[0] = '\0';
    s_always = -1;
    s_stores = 0u;
    s_guard = *g_platform_guard;
    s_guard.temporary_buf_alloc = temporary_given;
    s_refused = 0u;
    s_taken = 0u;
}

void tearDown(void)
{
}

// ---- cli_servers_own_reads ----

void test_orior_reads_build_files_and_json_itself(void)
{
    TEST_ASSERT_TRUE(cli_servers_own_reads(&(CliServersPathSizeRootSinkCtx){.path = "/tree/CMakeLists.txt"}));
    TEST_ASSERT_TRUE(cli_servers_own_reads(&(CliServersPathSizeRootSinkCtx){.path = "/tree/a.json"}));
    TEST_ASSERT_TRUE(cli_servers_own_reads(&(CliServersPathSizeRootSinkCtx){.path = "/tree/hero.SKELETON"}));
    TEST_ASSERT_TRUE(cli_servers_own_reads(&(CliServersPathSizeRootSinkCtx){.path = "/tree/fight.game"}));
    TEST_ASSERT_FALSE(cli_servers_own_reads(&(CliServersPathSizeRootSinkCtx){.path = "/tree/.game"}));
    TEST_ASSERT_FALSE(cli_servers_own_reads(&(CliServersPathSizeRootSinkCtx){.path = "/tree/a.py"}));
}

void test_a_skeleton_bakes_and_its_refusal_is_a_diagnostic_at_its_line(void)
{
    static const char s_bad[] = "skeleton bad\nwobble 3\n";
    own_checked("/tree/bad.skeleton", s_bad, sizeof(s_bad) - 1ULL);
    TEST_ASSERT_EQUAL_UINT(1u, s_jobs);
    TEST_ASSERT_TRUE(
        cellul.starts(&(CatenaFinitaCfg){.src = s_found,
                                         .cap = sizeof(s_found),
                                         .other = "[[\"/tree/bad.skeleton\",[{\"range\":{\"start\":{\"line\":1,"}));
    TEST_ASSERT_TRUE(
        cellul.has(&(CatenaFinitaCfg){.src = s_found, .cap = sizeof(s_found), .other = "\"code\":\"reddo2d\""}));
}

void test_a_game_reads_through_its_grammar_and_its_refusal_is_a_diagnostic_at_its_line(void)
{
    static const char s_bad[] = "game bad\nview 320 180\nwobble 3\n";
    own_checked("/tree/bad.game", s_bad, sizeof(s_bad) - 1ULL);
    TEST_ASSERT_EQUAL_UINT(1u, s_jobs);
    TEST_ASSERT_TRUE(
        cellul.starts(&(CatenaFinitaCfg){.src = s_found,
                                         .cap = sizeof(s_found),
                                         .other = "[[\"/tree/bad.game\",[{\"range\":{\"start\":{\"line\":2,"}));
    TEST_ASSERT_TRUE(
        cellul.has(&(CatenaFinitaCfg){.src = s_found, .cap = sizeof(s_found), .other = "\"code\":\"reddo2d\""}));
}

void test_a_game_that_reads_whole_has_no_diagnostics(void)
{
    static const char s_good[] = "; Two fighters meet.\ngame good\nview 320 180\nspeed 60\n";
    own_checked("/tree/good.game", s_good, sizeof(s_good) - 1ULL);
    TEST_ASSERT_EQUAL_UINT(1u, s_jobs);
    TEST_ASSERT_EQUAL_STRING("[[\"/tree/good.game\",[]]]", s_found);
}

// ---- cli_servers_check_own and own_job ----

void test_a_build_file_is_checked_as_its_text_is_and_its_names_recorded(void)
{
    own_checked("/tree/CMakeLists.txt", "project(x)", 10ULL);
    TEST_ASSERT_EQUAL_UINT(1u, s_jobs);
    TEST_ASSERT_EQUAL_STRING("[[\"/tree/CMakeLists.txt\",[\"build\"]]]", s_found);
    TEST_ASSERT_EQUAL_INT(1, s_always);
    char names[256];
    TEST_ASSERT_TRUE(stored(&g_cli_servers_input, "/tree/CMakeLists.txt", names));
    TEST_ASSERT_EQUAL_STRING("alpha\nbeta\n", names);
}

void test_json_is_checked_by_its_schema(void)
{
    own_checked("/tree/a.json", "{}", 2ULL);
    TEST_ASSERT_EQUAL_STRING("[[\"/tree/a.json\",[1]]]", s_found);
}

void test_a_check_whose_run_is_no_longer_the_last_stores_nothing(void)
{
    s_last = 0;
    own_checked("/tree/a.json", "{}", 2ULL);
    TEST_ASSERT_EQUAL_UINT(1u, s_jobs);
    TEST_ASSERT_EQUAL_UINT(0u, s_stores);
}

void test_a_file_orior_does_not_read_or_past_the_largest_is_not_checked(void)
{
    own_checked("/tree/a.py", "x", 1ULL);
    own_checked("/tree/a.json", "{}", CLI_SERVERS_LARGEST + 1ULL);
    TEST_ASSERT_EQUAL_UINT(0u, s_jobs);
}

void test_findings_past_their_room_are_not_stored(void)
{
    own_checked("/tree/big.json", "{}", 2ULL);
    TEST_ASSERT_EQUAL_UINT(1u, s_jobs);
    TEST_ASSERT_EQUAL_UINT(0u, s_stores);
}

void test_a_check_whose_names_cell_the_pool_refuses_records_no_names(void)
{
    s_refused = 1u;
    own_checked("/tree/CMakeLists.txt", "project(x)", 10ULL);
    char names[256];
    TEST_ASSERT_TRUE(stored(&g_cli_servers_input, "/tree/CMakeLists.txt", names));
    TEST_ASSERT_EQUAL_STRING("", names);
    TEST_ASSERT_EQUAL_UINT(1u, s_jobs);
}

void test_a_check_whose_job_cell_the_pool_refuses_runs_no_job(void)
{
    s_refused = 2u;
    own_checked("/tree/a.json", "{}", 2ULL);
    TEST_ASSERT_EQUAL_UINT(0u, s_jobs);
}

void test_a_job_shorter_than_its_text_does_nothing(void)
{
    static CliServersOwnJob s_job;
    memor.set(&(MemoriaCfg){.dst = &s_job, .val = 0, .bytes = sizeof(s_job)});
    s_job.size = 8ULL;
    own_job(&(CliServersJobCfg){.job = &s_job, .size = sizeof(s_job)});
    TEST_ASSERT_EQUAL_UINT(0u, s_stores);
}

// ---- cli_servers_check_tree_own, own_tree_job, own_tree_file and own_had ----

void test_the_tree_s_files_are_checked_as_the_disk_stores_them(void)
{
    cli_unity_file(s_root, "a.json", "{}");
    cli_unity_file(s_root, "empty.json", "{}");
    cli_unity_file(s_root, "had.json", "{}");
    cli_unity_file(s_root, "bad.json", "\xff\xfe");
    checked_put(full_of("had.json"), "{\"orior\":[[\"x\"]]}");
    const char *const files[6] = {"a.json", "a.py", "empty.json", "had.json", "bad.json", "gone.json"};
    tree_checked(files, 6u);
    TEST_ASSERT_EQUAL_UINT(1u, s_jobs);
    TEST_ASSERT_EQUAL_INT(0, s_always);
    char expected[2048];
    VerbaLinea line = {expected, sizeof(expected), 0ULL};
    // each path as JSON quotes it, a backslash of a Windows path written twice
    const char *const a = full_of("a.json");
    const char *const had = full_of("had.json");
    mmgr_line_put(&line, "[[");
    EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = &line,
               .text_bytes = (const unsigned char *)a, .length = CLI_UNITY_LENGTH(a));
    mmgr_line_put(&line, ",[1]],[");
    EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = &line,
               .text_bytes = (const unsigned char *)had, .length = CLI_UNITY_LENGTH(had));
    mmgr_line_put(&line, ",[]]]");
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_STRING(expected, s_found);
}

void test_a_file_had_findings_only_where_orior_s_were_a_list_of_some(void)
{
    cli_unity_file(s_root, "had.json", "{}");
    const char *const files[1] = {"had.json"};
    static const char *const s_records[5] = {"{\"orior\":[]}", "{\"orior\":[ ]}", "{\"orior\":\"x\"}",
                                             "{\"other\":[1]}", "{\"orior\":  "};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        checked_put(full_of("had.json"), s_records[at]);
        tree_checked(files, 1u);
        TEST_ASSERT_EQUAL_STRING("[]", s_found);
    }
}

void test_a_tree_with_no_file_orior_reads_or_whose_cells_the_pool_refuses_runs_no_job(void)
{
    const char *const files[1] = {"a.py"};
    tree_checked(files, 1u);
    TEST_ASSERT_EQUAL_UINT(0u, s_jobs);
    const char *const json[1] = {"a.json"};
    s_refused = 1u;
    tree_checked(json, 1u);
    TEST_ASSERT_EQUAL_UINT(0u, s_jobs);
}

void test_a_file_whose_record_cell_the_pool_refuses_had_no_findings(void)
{
    cli_unity_file(s_root, "had.json", "{}");
    checked_put(full_of("had.json"), "{\"orior\":[[\"x\"]]}");
    const char *const files[1] = {"had.json"};
    // the job's cell, then the cell of the record read
    s_refused = 2u;
    tree_checked(files, 1u);
    TEST_ASSERT_EQUAL_STRING("[]", s_found);
}

void test_a_file_s_findings_past_their_room_are_left_out(void)
{
    cli_unity_file(s_root, "big.json", "{}");
    const char *const files[1] = {"big.json"};
    tree_checked(files, 1u);
    TEST_ASSERT_EQUAL_STRING("[]", s_found);
}

void test_a_tree_s_findings_past_their_room_are_not_stored(void)
{
    // five files of 7 MiB of findings each, past the tree's room of 32 MiB
    static const char *const s_files[5] = {"1seven.json", "2seven.json", "3seven.json", "4seven.json", "5seven.json"};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        cli_unity_file(s_root, s_files[at], "{}");
    }
    tree_checked(s_files, 5u);
    TEST_ASSERT_EQUAL_UINT(1u, s_jobs);
    TEST_ASSERT_EQUAL_UINT(0u, s_stores);
}

void test_a_record_of_no_bytes_or_whose_list_never_closes_had_no_findings(void)
{
    cli_unity_file(s_root, "had.json", "{}");
    const char *const files[1] = {"had.json"};
    static const char *const s_records[3] = {"", "{\"orior\":[", "{\"orior\":[   "};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        checked_put(full_of("had.json"), s_records[at]);
        tree_checked(files, 1u);
        TEST_ASSERT_EQUAL_STRING("[]", s_found);
    }
}
